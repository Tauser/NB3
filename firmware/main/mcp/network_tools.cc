#include "network_tools.h"

#include <cJSON.h>
#include <esp_timer.h>

#include "mcp_server.h"

namespace {

// A probe younger than this is answered as is; an older one is redone.
constexpr uint32_t kFreshMs = 30 * 1000;

uint32_t NowMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

cJSON* ServerJson(const NetDiag::Server& s) {
    cJSON* o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "role", s.role);
    cJSON_AddStringToObject(o, "host", s.host);
    cJSON_AddNumberToObject(o, "port", s.port);
    cJSON_AddBoolToObject(o, "name_resolves", s.reach.dns_ok);
    cJSON_AddBoolToObject(o, "connection_opens", s.reach.tcp_ok);
    if (s.dns_ms >= 0) cJSON_AddNumberToObject(o, "dns_ms", s.dns_ms);
    if (s.connect_ms >= 0) cJSON_AddNumberToObject(o, "connect_ms", s.connect_ms);
    return o;
}

cJSON* NetworkJson(NetDiag& net) {
    NetDiag::Snapshot s = net.Read();
    const uint32_t now = NowMs();
    const bool stale = s.probe_revision == 0 || now - s.probe_done_ms >= kFreshMs;
    if (stale && !s.probe_running) {
        net.RequestProbe();
        s.probe_running = true;
    }
    cJSON* o = cJSON_CreateObject();
    cJSON* wifi = cJSON_AddObjectToObject(o, "wifi");
    cJSON_AddBoolToObject(wifi, "connected", s.wifi_up);
    if (s.wifi_up) {
        cJSON_AddNumberToObject(wifi, "signal_dbm", s.rssi_dbm);
        cJSON_AddStringToObject(wifi, "signal", nb_signal_name(nb_signal_from_rssi(s.rssi_dbm)));
        cJSON_AddNumberToObject(wifi, "channel", s.channel);
    }
    cJSON_AddNumberToObject(wifi, "disconnects_since_boot", s.disconnects);
    if (s.disconnects > 0) {
        cJSON_AddStringToObject(wifi, "last_disconnect_cause",
                                nb_wifi_cause_name(nb_wifi_cause_from_reason(s.last_reason)));
        cJSON_AddNumberToObject(wifi, "last_disconnect_reason_code", s.last_reason);
        cJSON_AddNumberToObject(wifi, "last_disconnect_seconds_ago",
                                (now - s.last_disconnect_ms) / 1000);
    }
    cJSON* probe = cJSON_AddObjectToObject(o, "servers");
    if (s.probe_revision == 0) {
        cJSON_AddStringToObject(probe, "verdict", "not_checked_yet");
    } else {
        cJSON_AddStringToObject(probe, "verdict", nb_net_verdict_name(s.verdict));
        cJSON_AddNumberToObject(probe, "checked_seconds_ago", (now - s.probe_done_ms) / 1000);
        cJSON* list = cJSON_AddArrayToObject(probe, "checked");
        for (const NetDiag::Server& server : s.servers) {
            if (server.reach.tried) {
                cJSON_AddItemToArray(list, ServerJson(server));
            }
        }
    }
    cJSON_AddBoolToObject(probe, "fresh_check_running", s.probe_running);
    return o;
}

}  // namespace

void RegisterNetworkTools(NetDiag& net) {
    McpServer::GetInstance().AddTool(
        "self.network.status",
        "Explain the robot's own network connection. Use it when the user asks how the "
        "connection is (\"como está o Wi-Fi?\", \"o sinal está bom?\", \"por que você "
        "caiu?\", \"a internet está lenta?\") or after a conversation dropped. Returns wifi: "
        "connected, signal in dBm and as strong, good, weak or very_weak (weak or very_weak "
        "means conversations may stutter or drop: suggest moving the robot or the router), "
        "channel, how many times it disconnected since boot and the cause of the last one "
        "(network_not_found, password_refused, unsupported_security, weak_signal, "
        "router_full, rejected_by_router, router_timeout, normal_leave, other). Returns "
        "servers: a verdict from the last check of the update and conversation servers "
        "(reachable, partly_reachable, dns_failing, server_unreachable, no_wifi), how long "
        "ago it ran, and per server whether its name resolved and a connection opened, with "
        "the times in ms. When the last check is old a new one starts in the background "
        "(fresh_check_running); the answer does not wait for it, so call again after about "
        "ten seconds if the user wants the new result. It changes nothing. Say only what "
        "answers the question, in plain words, without host names unless asked.",
        PropertyList(), [&net](const PropertyList&) -> ReturnValue { return NetworkJson(net); });
}
