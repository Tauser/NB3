#include <stdio.h>
#include <string.h>

#include "nb_json.h"
#include "nb_test.h"
#include "nb_web_search.h"

static nb_json_tok_t toks[256];
static nb_ws_result_t res;

static nb_ws_status_t parse(int status, const char *body) {
    return nb_ws_parse_response(status, body, strlen(body), toks, 256, &res);
}

static void test_request_body(void) {
    char buf[1024];
    size_t len = 0;
    nb_ws_request_t req = {.query = "  quem ganhou o jogo do \"Flamengo\"?\n", .news = true,
                           .range = NB_WS_DAY, .max_results = 0};
    NB_CHECK_EQ_INT(NB_WS_OK, nb_ws_build_request(&req, buf, sizeof(buf), &len));
    NB_CHECK_EQ_INT(strlen(buf), len);
    NB_CHECK_EQ_STR("{\"query\":\"quem ganhou o jogo do \\\"Flamengo\\\"?\",\"topic\":\"news\","
                    "\"search_depth\":\"basic\",\"max_results\":3,\"include_answer\":true,"
                    "\"include_raw_content\":false,\"include_images\":false,"
                    "\"time_range\":\"day\"}",
                    buf);

    req = (nb_ws_request_t){.query = "clima", .max_results = 9};
    NB_CHECK_EQ_INT(NB_WS_OK, nb_ws_build_request(&req, buf, sizeof(buf), &len));
    NB_CHECK(strstr(buf, "\"topic\":\"general\"") != NULL);
    NB_CHECK(strstr(buf, "\"max_results\":5") != NULL);
    NB_CHECK(strstr(buf, "time_range") == NULL);
}

static void test_request_rejects(void) {
    char buf[1024];
    nb_ws_request_t req = {.query = " \t\n"};
    NB_CHECK_EQ_INT(NB_WS_EMPTY_QUERY, nb_ws_build_request(&req, buf, sizeof(buf), NULL));
    req.query = NULL;
    NB_CHECK_EQ_INT(NB_WS_EMPTY_QUERY, nb_ws_build_request(&req, buf, sizeof(buf), NULL));

    char longq[NB_WS_QUERY_MAX + 2];
    memset(longq, 'a', sizeof(longq) - 1);
    longq[sizeof(longq) - 1] = '\0';
    req.query = longq;
    NB_CHECK_EQ_INT(NB_WS_QUERY_TOO_LONG, nb_ws_build_request(&req, buf, sizeof(buf), NULL));
    longq[NB_WS_QUERY_MAX] = '\0';  // exactly the limit
    NB_CHECK_EQ_INT(NB_WS_OK, nb_ws_build_request(&req, buf, sizeof(buf), NULL));

    req.query = "clima";
    NB_CHECK_EQ_INT(NB_WS_NO_ROOM, nb_ws_build_request(&req, buf, 20, NULL));
}

static void test_ranges(void) {
    nb_ws_range_t r = NB_WS_DAY;
    NB_CHECK(nb_ws_range_from_name("", &r));
    NB_CHECK_EQ_INT(NB_WS_ANY_TIME, r);
    NB_CHECK(nb_ws_range_from_name("week", &r));
    NB_CHECK_EQ_INT(NB_WS_WEEK, r);
    NB_CHECK(nb_ws_range_from_name("any", &r));
    NB_CHECK_EQ_INT(NB_WS_ANY_TIME, r);
    NB_CHECK(!nb_ws_range_from_name("hour", &r));
    NB_CHECK(!nb_ws_range_from_name(NULL, &r));
}

static void test_source(void) {
    char out[NB_WS_SOURCE_CAP];
    nb_ws_source_from_url("https://www.ge.globo.com/futebol/?x=1", out, sizeof(out));
    NB_CHECK_EQ_STR("ge.globo.com", out);
    nb_ws_source_from_url("http://example.org:8080/a", out, sizeof(out));
    NB_CHECK_EQ_STR("example.org", out);
    nb_ws_source_from_url("g1.globo.com", out, sizeof(out));
    NB_CHECK_EQ_STR("g1.globo.com", out);
    nb_ws_source_from_url("https://abcdefghij.com", out, 6);
    NB_CHECK_EQ_STR("abcde", out);
    nb_ws_source_from_url(NULL, out, sizeof(out));
    NB_CHECK_EQ_STR("", out);
}

// The shape Tavily answers with, extra fields included.
static const char kReply[] =
    "{\"query\":\"jogo\",\"follow_up_questions\":null,"
    "\"answer\":\"O Flamengo venceu por 2 a 1.\",\"images\":[],"
    "\"results\":["
    "{\"url\":\"https://www.ge.globo.com/a\",\"title\":\"Flamengo vence\","
    "\"content\":\"Gols de Pedro\\ne Arrascaeta.\\u00a0Fim.\",\"score\":0.98,"
    "\"raw_content\":null,\"favicon\":\"https://x/f.ico\"},"
    "{\"url\":\"https://lance.com.br/b\",\"title\":\"\",\"content\":\"\",\"score\":0.5},"
    "{\"url\":\"https://uol.com.br/c\",\"title\":\"Resumo\",\"content\":\"Caf\\u00e9 \\ud83d\\ude00\","
    "\"score\":0.4}],"
    "\"response_time\":1.23,\"usage\":{\"credits\":1},\"request_id\":\"abc\"}";

static void test_parse_reply(void) {
    NB_CHECK_EQ_INT(NB_WS_OK, parse(200, kReply));
    NB_CHECK_EQ_STR("O Flamengo venceu por 2 a 1.", res.answer);
    NB_CHECK_EQ_INT(2, res.count);  // the empty result is dropped
    NB_CHECK_EQ_STR("Flamengo vence", res.items[0].title);
    NB_CHECK_EQ_STR("ge.globo.com", res.items[0].source);
    NB_CHECK_EQ_STR("Gols de Pedro e Arrascaeta.\xC2\xA0" "Fim.", res.items[0].snippet);
    NB_CHECK_EQ_STR("uol.com.br", res.items[1].source);
    NB_CHECK_EQ_STR("Caf\xC3\xA9 \xF0\x9F\x98\x80", res.items[1].snippet);

    char out[2048];
    const size_t n = nb_ws_format(&res, out, sizeof(out));
    NB_CHECK(n > 0);
    NB_CHECK_EQ_STR("{\"answer\":\"O Flamengo venceu por 2 a 1.\",\"results\":["
                    "{\"title\":\"Flamengo vence\",\"source\":\"ge.globo.com\","
                    "\"snippet\":\"Gols de Pedro e Arrascaeta.\xC2\xA0" "Fim.\"},"
                    "{\"title\":\"Resumo\",\"source\":\"uol.com.br\","
                    "\"snippet\":\"Caf\xC3\xA9 \xF0\x9F\x98\x80\"}]}",
                    out);
    NB_CHECK_EQ_INT(0, nb_ws_format(&res, out, 40));
}

static void test_parse_null_answer_and_limits(void) {
    NB_CHECK_EQ_INT(NB_WS_OK, parse(200, "{\"answer\":null,\"results\":[{\"title\":\"a\"},"
                                         "{\"title\":\"b\"},{\"title\":\"c\"},{\"title\":\"d\"},"
                                         "{\"title\":\"e\"},{\"title\":\"f\"}]}"));
    NB_CHECK_EQ_STR("", res.answer);
    NB_CHECK_EQ_INT(NB_WS_RESULTS_MAX, res.count);
    NB_CHECK_EQ_STR("e", res.items[4].title);

    char out[512];
    NB_CHECK(nb_ws_format(&res, out, sizeof(out)) > 0);
    NB_CHECK(strstr(out, "answer") == NULL);
}

static void test_parse_long_snippet_is_cut(void) {
    char body[2048];
    char content[1200];
    size_t n = 0;
    while (n + 6 < sizeof(content) - 1) {
        memcpy(content + n, "ação ", 7);  // "ç" and "ã" are 2 bytes each
        n += 7;
    }
    content[n] = '\0';
    snprintf(body, sizeof(body), "{\"results\":[{\"title\":\"t\",\"content\":\"%s\"}]}", content);
    NB_CHECK_EQ_INT(NB_WS_OK, parse(200, body));
    const char *s = res.items[0].snippet;
    const size_t len = strlen(s);
    NB_CHECK(len < NB_WS_SNIPPET_CAP);
    NB_CHECK(len > NB_WS_SNIPPET_CAP / 2);
    NB_CHECK(strcmp(s + len - 3, "\xE2\x80\xA6") == 0);   // ends in …
    NB_CHECK(strcmp(s + len - 3 - 6, "a\xC3\xA7\xC3\xA3o\xE2\x80\xA6") == 0);  // a whole word
}

static void test_http_errors(void) {
    NB_CHECK_EQ_INT(NB_WS_BAD_KEY, parse(401, "{\"detail\":{\"error\":\"Unauthorized\"}}"));
    NB_CHECK_EQ_INT(NB_WS_BAD_KEY, parse(403, ""));
    NB_CHECK_EQ_INT(NB_WS_BAD_REQUEST, parse(400, ""));
    NB_CHECK_EQ_INT(NB_WS_RATE_LIMITED, parse(429, ""));
    NB_CHECK_EQ_INT(NB_WS_QUOTA, parse(432, ""));
    NB_CHECK_EQ_INT(NB_WS_QUOTA, parse(433, ""));
    NB_CHECK_EQ_INT(NB_WS_SERVER_ERROR, parse(502, "<html>"));
    NB_CHECK_EQ_INT(NB_WS_BAD_RESPONSE, parse(302, ""));
    NB_CHECK_EQ_STR("quota_used_up", nb_ws_status_name(NB_WS_QUOTA));
}

static void test_bad_bodies(void) {
    NB_CHECK_EQ_INT(NB_WS_BAD_RESPONSE, parse(200, "<html>oops</html>"));
    NB_CHECK_EQ_INT(NB_WS_BAD_RESPONSE, parse(200, "[1,2]"));
    NB_CHECK_EQ_INT(NB_WS_BAD_RESPONSE, parse(200, "{\"answer\":\"cut"));
    NB_CHECK_EQ_INT(NB_WS_NO_RESULTS, parse(200, "{\"answer\":\"\",\"results\":[]}"));
    NB_CHECK_EQ_INT(NB_WS_NO_RESULTS, parse(200, "{\"results\":\"nope\"}"));
    NB_CHECK_EQ_INT(NB_WS_BAD_RESPONSE,
                    nb_ws_parse_response(200, "{}", 2, toks, 0, &res));  // no scratch
}

int main(void) {
    NB_RUN(test_request_body);
    NB_RUN(test_request_rejects);
    NB_RUN(test_ranges);
    NB_RUN(test_source);
    NB_RUN(test_parse_reply);
    NB_RUN(test_parse_null_answer_and_limits);
    NB_RUN(test_parse_long_snippet_is_cut);
    NB_RUN(test_http_errors);
    NB_RUN(test_bad_bodies);
    NB_TEST_MAIN_END();
}
