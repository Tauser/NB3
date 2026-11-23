#include "nb_web_search.h"

#include <string.h>

static const char *const kRangeNames[] = {"", "day", "week", "month", "year"};

bool nb_ws_range_from_name(const char *name, nb_ws_range_t *out) {
    if (name == NULL || out == NULL) {
        return false;
    }
    if (name[0] == '\0' || strcmp(name, "any") == 0) {
        *out = NB_WS_ANY_TIME;
        return true;
    }
    for (int r = NB_WS_DAY; r <= NB_WS_YEAR; r++) {
        if (strcmp(name, kRangeNames[r]) == 0) {
            *out = (nb_ws_range_t)r;
            return true;
        }
    }
    return false;
}

static bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

nb_ws_status_t nb_ws_build_request(const nb_ws_request_t *req, char *out, size_t cap,
                                   size_t *len) {
    if (req == NULL || req->query == NULL) {
        return NB_WS_EMPTY_QUERY;
    }
    const char *start = req->query;
    while (is_space(*start)) {
        start++;
    }
    size_t qlen = strlen(start);
    while (qlen > 0 && is_space(start[qlen - 1])) {
        qlen--;
    }
    if (qlen == 0) {
        return NB_WS_EMPTY_QUERY;
    }
    if (qlen > NB_WS_QUERY_MAX) {
        return NB_WS_QUERY_TOO_LONG;
    }
    char query[NB_WS_QUERY_MAX + 1];
    memcpy(query, start, qlen);
    query[qlen] = '\0';

    int max_results = req->max_results;
    if (max_results <= 0) {
        max_results = NB_WS_RESULTS_DEFAULT;
    } else if (max_results > NB_WS_RESULTS_MAX) {
        max_results = NB_WS_RESULTS_MAX;
    }

    nb_json_writer_t w;
    nb_jw_init(&w, out, cap);
    nb_jw_object_begin(&w);
    nb_jw_key(&w, "query");
    nb_jw_string(&w, query);
    nb_jw_key(&w, "topic");
    nb_jw_string(&w, req->news ? "news" : "general");
    nb_jw_key(&w, "search_depth");
    nb_jw_string(&w, "basic");  // 1 credit; "advanced" costs 2
    nb_jw_key(&w, "max_results");
    nb_jw_int(&w, max_results);
    nb_jw_key(&w, "include_answer");
    nb_jw_bool(&w, true);
    nb_jw_key(&w, "include_raw_content");
    nb_jw_bool(&w, false);
    nb_jw_key(&w, "include_images");
    nb_jw_bool(&w, false);
    if (req->range > NB_WS_ANY_TIME && req->range <= NB_WS_YEAR) {
        nb_jw_key(&w, "time_range");
        nb_jw_string(&w, kRangeNames[req->range]);
    }
    nb_jw_object_end(&w);
    const size_t n = nb_jw_finish(&w);
    if (n == 0) {
        return NB_WS_NO_ROOM;
    }
    if (len != NULL) {
        *len = n;
    }
    return NB_WS_OK;
}

void nb_ws_source_from_url(const char *url, char *out, size_t cap) {
    if (out == NULL || cap == 0) {
        return;
    }
    out[0] = '\0';
    if (url == NULL) {
        return;
    }
    const char *p = strstr(url, "://");
    p = p != NULL ? p + 3 : url;
    if (strncmp(p, "www.", 4) == 0) {
        p += 4;
    }
    size_t n = 0;
    while (p[n] != '\0' && p[n] != '/' && p[n] != '?' && p[n] != '#' && p[n] != ':' &&
           n + 1 < cap) {
        out[n] = p[n];
        n++;
    }
    out[n] = '\0';
}

static nb_ws_status_t status_from_http(int http_status) {
    if (http_status == 200) {
        return NB_WS_OK;
    }
    if (http_status == 400) {
        return NB_WS_BAD_REQUEST;
    }
    if (http_status == 401 || http_status == 403) {
        return NB_WS_BAD_KEY;
    }
    if (http_status == 429) {
        return NB_WS_RATE_LIMITED;
    }
    if (http_status == 432 || http_status == 433) {
        return NB_WS_QUOTA;
    }
    if (http_status >= 500 && http_status <= 599) {
        return NB_WS_SERVER_ERROR;
    }
    return NB_WS_BAD_RESPONSE;
}

static void read_text(const char *body, const nb_json_tok_t *toks, int obj, const char *key,
                      char *out, size_t cap) {
    out[0] = '\0';
    const int v = nb_json_find(body, toks, obj, key);
    if (v >= 0 && !nb_json_text(body, &toks[v], out, cap, NULL)) {
        out[0] = '\0';
    }
}

nb_ws_status_t nb_ws_parse_response(int http_status, const char *body, size_t len,
                                    nb_json_tok_t *toks, int max_toks, nb_ws_result_t *out) {
    if (out == NULL) {
        return NB_WS_NO_ROOM;
    }
    memset(out, 0, sizeof(*out));
    const nb_ws_status_t from_http = status_from_http(http_status);
    if (from_http != NB_WS_OK) {
        return from_http;
    }
    if (body == NULL || toks == NULL) {
        return NB_WS_BAD_RESPONSE;
    }
    const int ntok = nb_json_parse(body, len, toks, max_toks);
    if (ntok < 1 || toks[0].type != NB_JSON_OBJECT) {
        return NB_WS_BAD_RESPONSE;
    }
    read_text(body, toks, 0, "answer", out->answer, sizeof(out->answer));

    const int results = nb_json_find(body, toks, 0, "results");
    if (results >= 0 && toks[results].type == NB_JSON_ARRAY) {
        int item = results + 1;
        for (uint32_t k = 0; k < toks[results].size && out->count < NB_WS_RESULTS_MAX; k++) {
            if (toks[item].type == NB_JSON_OBJECT) {
                nb_ws_item_t *it = &out->items[out->count];
                read_text(body, toks, item, "title", it->title, sizeof(it->title));
                read_text(body, toks, item, "content", it->snippet, sizeof(it->snippet));
                char url[256];
                read_text(body, toks, item, "url", url, sizeof(url));
                nb_ws_source_from_url(url, it->source, sizeof(it->source));
                if (it->title[0] != '\0' || it->snippet[0] != '\0') {
                    out->count++;
                } else {
                    memset(it, 0, sizeof(*it));
                }
            }
            item = (int)toks[item].next;
        }
    }
    if (out->count == 0 && out->answer[0] == '\0') {
        return NB_WS_NO_RESULTS;
    }
    return NB_WS_OK;
}

size_t nb_ws_format(const nb_ws_result_t *res, char *out, size_t cap) {
    if (res == NULL || out == NULL || cap == 0) {
        return 0;
    }
    nb_json_writer_t w;
    nb_jw_init(&w, out, cap);
    nb_jw_object_begin(&w);
    if (res->answer[0] != '\0') {
        nb_jw_key(&w, "answer");
        nb_jw_string(&w, res->answer);
    }
    nb_jw_key(&w, "results");
    nb_jw_array_begin(&w);
    for (int i = 0; i < res->count && i < NB_WS_RESULTS_MAX; i++) {
        const nb_ws_item_t *it = &res->items[i];
        nb_jw_object_begin(&w);
        nb_jw_key(&w, "title");
        nb_jw_string(&w, it->title);
        nb_jw_key(&w, "source");
        nb_jw_string(&w, it->source);
        nb_jw_key(&w, "snippet");
        nb_jw_string(&w, it->snippet);
        nb_jw_object_end(&w);
    }
    nb_jw_array_end(&w);
    nb_jw_object_end(&w);
    return nb_jw_finish(&w);
}

const char *nb_ws_status_name(nb_ws_status_t status) {
    switch (status) {
        case NB_WS_OK: return "ok";
        case NB_WS_EMPTY_QUERY: return "empty_query";
        case NB_WS_QUERY_TOO_LONG: return "query_too_long";
        case NB_WS_NO_RESULTS: return "no_results";
        case NB_WS_BAD_REQUEST: return "bad_request";
        case NB_WS_BAD_KEY: return "bad_key";
        case NB_WS_RATE_LIMITED: return "rate_limited";
        case NB_WS_QUOTA: return "quota_used_up";
        case NB_WS_SERVER_ERROR: return "server_error";
        case NB_WS_BAD_RESPONSE: return "bad_response";
        case NB_WS_NO_ROOM: return "no_room";
    }
    return "unknown";
}
