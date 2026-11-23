#ifndef NB_WEB_SEARCH_H
#define NB_WEB_SEARCH_H

#include <stdbool.h>
#include <stddef.h>

#include "nb_json.h"

#ifdef __cplusplus
extern "C" {
#endif

// Web search through the Tavily search API, as text to be spoken: the
// request body the robot sends and the short digest it hands the LLM. The
// HTTP call itself lives in the shell (mcp/web_search_tools).

#define NB_WS_QUERY_MAX 400  // bytes; Tavily refuses longer queries
#define NB_WS_RESULTS_MAX 5
#define NB_WS_RESULTS_DEFAULT 3
// Caps sized for a spoken reply: the answer reads in ~30 s, each snippet in
// a few seconds. Bytes, terminator included.
#define NB_WS_ANSWER_CAP 640
#define NB_WS_TITLE_CAP 128
#define NB_WS_SOURCE_CAP 64
#define NB_WS_SNIPPET_CAP 360

typedef enum {
    NB_WS_ANY_TIME = 0,
    NB_WS_DAY,
    NB_WS_WEEK,
    NB_WS_MONTH,
    NB_WS_YEAR,
} nb_ws_range_t;

typedef struct {
    const char *query;
    bool news;            // Tavily's "news" topic instead of "general"
    nb_ws_range_t range;  // only results published within it
    int max_results;      // clamped to 1..NB_WS_RESULTS_MAX; 0 = default
} nb_ws_request_t;

typedef enum {
    NB_WS_OK = 0,
    NB_WS_EMPTY_QUERY,
    NB_WS_QUERY_TOO_LONG,
    NB_WS_NO_RESULTS,
    NB_WS_BAD_REQUEST,   // 400: the service did not accept the parameters
    NB_WS_BAD_KEY,       // 401/403
    NB_WS_RATE_LIMITED,  // 429
    NB_WS_QUOTA,         // 432/433: the plan's monthly credits are used up
    NB_WS_SERVER_ERROR,  // 5xx
    NB_WS_BAD_RESPONSE,  // anything else, or a body that is not the expected JSON
    NB_WS_NO_ROOM,       // the caller's buffer is too small
} nb_ws_status_t;

typedef struct {
    char title[NB_WS_TITLE_CAP];
    char source[NB_WS_SOURCE_CAP];  // host of the page, without "www."
    char snippet[NB_WS_SNIPPET_CAP];
} nb_ws_item_t;

typedef struct {
    char answer[NB_WS_ANSWER_CAP];  // Tavily's own summary; may be empty
    nb_ws_item_t items[NB_WS_RESULTS_MAX];
    int count;
} nb_ws_result_t;

// "", "any", "day", "week", "month" or "year". False for anything else.
bool nb_ws_range_from_name(const char *name, nb_ws_range_t *out);

// JSON body for POST /search. The query is trimmed; *len gets its length.
nb_ws_status_t nb_ws_build_request(const nb_ws_request_t *req, char *out, size_t cap,
                                   size_t *len);

// Reads the HTTP status and body of the reply. toks is scratch for the
// parser (256 is plenty for 5 results).
nb_ws_status_t nb_ws_parse_response(int http_status, const char *body, size_t len,
                                    nb_json_tok_t *toks, int max_toks, nb_ws_result_t *out);

// Compact JSON for the LLM: {"answer":...,"results":[{title,source,snippet}]}.
// Returns its length, or 0 if it does not fit.
size_t nb_ws_format(const nb_ws_result_t *res, char *out, size_t cap);

// Host of a URL without scheme, "www.", port or path.
void nb_ws_source_from_url(const char *url, char *out, size_t cap);

const char *nb_ws_status_name(nb_ws_status_t status);

#ifdef __cplusplus
}
#endif

#endif  // NB_WEB_SEARCH_H
