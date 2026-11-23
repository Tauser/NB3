#include "web_search_tools.h"

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_timer.h>

#include <memory>
#include <string>

#include "board.h"
#include "core/nb_web_search.h"
#include "mcp_server.h"

namespace {

constexpr const char* TAG = "web_search";

#ifdef NB3_TAVILY_API_KEY
constexpr const char* kApiKey = NB3_TAVILY_API_KEY;
#else
constexpr const char* kApiKey = "";
#endif

constexpr const char* kUrl = "https://api.tavily.com/search";
// Tools run on xiaozhi's main loop (McpServer::DoToolCall schedules them
// there), so a slow reply holds it: give up well before the user wonders.
// The limit is per wait (connect, then each chunk), not for the whole call;
// a cold first search (DNS + TLS) took 5.8 s on the board.
constexpr int kTimeoutMs = 8000;
// A basic search with 5 results and no raw content is a few KB; anything
// far larger is not what we asked for.
constexpr size_t kBodyMax = 32 * 1024;
constexpr int kMaxTokens = 384;
constexpr size_t kRequestCap = 1024;
constexpr size_t kOutputCap = 4096;

struct PsramFree {
    void operator()(void* p) const { heap_caps_free(p); }
};
template <typename T>
using PsramPtr = std::unique_ptr<T, PsramFree>;

template <typename T>
PsramPtr<T> PsramAlloc(size_t bytes) {
    return PsramPtr<T>(static_cast<T*>(
        heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
}

std::string Failure(const char* why) {
    return std::string("Search failed (") + why + "). ";
}

// What the LLM should tell the user for each failure.
std::string Explain(nb_ws_status_t status) {
    switch (status) {
        case NB_WS_EMPTY_QUERY:
            return Failure("empty_query") + "Call again with a search phrase.";
        case NB_WS_QUERY_TOO_LONG:
            return Failure("query_too_long") + "Call again with a shorter phrase.";
        case NB_WS_NO_RESULTS:
            return "No results. Say nothing was found; maybe try once with other words.";
        case NB_WS_BAD_KEY:
            return Failure("bad_key") + "Tell the user the search key was refused and the "
                                        "firmware needs a new Tavily key.";
        case NB_WS_QUOTA:
            return Failure("quota_used_up") + "Tell the user this month's search credits "
                                              "are used up.";
        case NB_WS_RATE_LIMITED:
            return Failure("rate_limited") + "Tell the user to ask again in a minute.";
        case NB_WS_SERVER_ERROR:
            return Failure("server_error") + "The search service is having trouble; say so.";
        default:
            return Failure(nb_ws_status_name(status)) + "Tell the user the search did not work.";
    }
}

ReturnValue Search(const std::string& query, bool news, const std::string& range_name,
                   int max_results) {
    nb_ws_request_t req = {};
    req.query = query.c_str();
    req.news = news;
    req.max_results = max_results;
    if (!nb_ws_range_from_name(range_name.c_str(), &req.range)) {
        return std::string("Bad time_range: use day, week, month, year or leave it empty.");
    }
    std::string request(kRequestCap, '\0');
    size_t request_len = 0;
    const nb_ws_status_t built = nb_ws_build_request(&req, request.data(), request.size(),
                                                     &request_len);
    if (built != NB_WS_OK) {
        return Explain(built);
    }
    request.resize(request_len);
    ESP_LOGI(TAG, "search \"%s\"%s%s%s, %d results", query.c_str(), news ? ", news" : "",
             range_name.empty() ? "" : ", last ", range_name.c_str(), max_results);

    const int64_t started_us = esp_timer_get_time();
    auto http = Board::GetInstance().GetNetwork()->CreateHttp(0);
    http->SetTimeout(kTimeoutMs);
    http->SetHeader("Content-Type", "application/json");
    http->SetHeader("Authorization", std::string("Bearer ") + kApiKey);
    http->SetContent(std::move(request));
    if (auto opened = http->Open("POST", kUrl); !opened) {
        ESP_LOGW(TAG, "open failed");
        return Failure("no_connection") + "Tell the user the robot could not reach the "
                                          "search service; the internet may be down.";
    }
    const auto status_code = http->GetStatusCode();
    if (!status_code) {
        http->Close();
        return Failure("no_reply") + "Tell the user the search service did not answer.";
    }

    auto body = PsramAlloc<char>(kBodyMax);
    if (!body) {
        http->Close();
        return Failure("no_memory") + "Tell the user the search did not work.";
    }
    size_t body_len = 0;
    bool too_large = false;
    while (true) {
        if (body_len == kBodyMax) {
            too_large = true;
            break;
        }
        auto got = http->Read(body.get() + body_len, kBodyMax - body_len);
        if (!got || *got <= 0) {
            break;  // end of body, or a timeout between chunks
        }
        body_len += static_cast<size_t>(*got);
    }
    http->Close();
    const int elapsed_ms = static_cast<int>((esp_timer_get_time() - started_us) / 1000);
    ESP_LOGI(TAG, "HTTP %d, %u bytes in %d ms, internal free %u (min %u)", *status_code,
             static_cast<unsigned>(body_len), elapsed_ms,
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)));
    if (too_large) {
        return Explain(NB_WS_BAD_RESPONSE);
    }

    auto toks = PsramAlloc<nb_json_tok_t>(sizeof(nb_json_tok_t) * kMaxTokens);
    auto result = PsramAlloc<nb_ws_result_t>(sizeof(nb_ws_result_t));
    auto output = PsramAlloc<char>(kOutputCap);
    if (!toks || !result || !output) {
        return Failure("no_memory") + "Tell the user the search did not work.";
    }
    const nb_ws_status_t parsed = nb_ws_parse_response(*status_code, body.get(), body_len,
                                                       toks.get(), kMaxTokens, result.get());
    if (parsed != NB_WS_OK) {
        ESP_LOGW(TAG, "search: %s", nb_ws_status_name(parsed));
        return Explain(parsed);
    }
    const size_t out_len = nb_ws_format(result.get(), output.get(), kOutputCap);
    if (out_len == 0) {
        return Explain(NB_WS_NO_ROOM);
    }
    ESP_LOGI(TAG, "%d results%s", result->count, result->answer[0] ? " + answer" : "");
    return std::string(output.get(), out_len);
}

}  // namespace

void RegisterWebSearchTools() {
    if (kApiKey[0] == '\0') {
        ESP_LOGI(TAG, "no NB3_TAVILY_API_KEY in firmware/.env: web search not offered");
        return;
    }
    McpServer::GetInstance().AddTool(
        "self.web.search",
        "Search the internet for current information the robot cannot know by itself: news, "
        "sports results, weather forecasts, prices, opening hours, recent events, facts that "
        "change over time, or anything the user asks to look up (\"pesquisa na internet "
        "...\", \"quem ganhou o jogo ontem?\", \"vai chover amanhã em Curitiba?\", \"qual a "
        "cotação do dólar hoje?\"). ALWAYS use this for the weather of a city or place the "
        "user names: the built-in weather tool only knows the robot's own region and answers "
        "for the wrong city. Do not use it for what the robot's own tools do (face, "
        "head, reminders, memory, its network) or for general knowledge you are sure of. "
        "query: a short search phrase in the user's language, with the place and date when "
        "they matter (\"previsão do tempo Curitiba amanhã\"). news: true for news and "
        "sports. time_range: day, week, month or year to keep only recent pages; empty "
        "otherwise. max_results: 1 to 5, default 3. Returns answer (a summary, may be "
        "missing) and results with title, source site and snippet. The search takes a few "
        "seconds and each call spends one credit of a monthly quota: search once per "
        "question and do not repeat a search that already answered it. Reply briefly, in "
        "spoken Portuguese and in your own words; name the source site when it matters; "
        "never read URLs aloud. If it returns a failure, say in one sentence that the search "
        "did not work and why.",
        PropertyList({Property("query", kPropertyTypeString),
                      Property("news", kPropertyTypeBoolean, false),
                      Property("time_range", kPropertyTypeString, std::string("")),
                      Property("max_results", kPropertyTypeInteger, NB_WS_RESULTS_DEFAULT, 1,
                               NB_WS_RESULTS_MAX)}),
        [](const PropertyList& p) -> ReturnValue {
            return Search(p["query"].value<std::string>(), p["news"].value<bool>(),
                          p["time_range"].value<std::string>(), p["max_results"].value<int>());
        });
    ESP_LOGI(TAG, "web search offered");
}
