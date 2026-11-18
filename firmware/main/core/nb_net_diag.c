#include "nb_net_diag.h"

#include <string.h>

nb_wifi_cause_t nb_wifi_cause_from_reason(uint16_t reason) {
    switch (reason) {
        case 0:
            return NB_WIFI_CAUSE_NONE;
        case NB_WIFI_REASON_NO_AP_FOUND:
            return NB_WIFI_CAUSE_NOT_FOUND;
        case NB_WIFI_REASON_AUTH_FAIL:
        case NB_WIFI_REASON_802_1X_AUTH_FAILED:
        case NB_WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case NB_WIFI_REASON_HANDSHAKE_TIMEOUT:
        case NB_WIFI_REASON_MIC_FAILURE:
            // A wrong WPA2 password shows up as a handshake that never
            // completes more often than as an explicit refusal.
            return NB_WIFI_CAUSE_PASSWORD;
        case NB_WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
        case NB_WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
        case NB_WIFI_REASON_GROUP_CIPHER_INVALID:
        case NB_WIFI_REASON_PAIRWISE_CIPHER_INVALID:
        case NB_WIFI_REASON_AKMP_INVALID:
        case NB_WIFI_REASON_CIPHER_SUITE_REJECTED:
            return NB_WIFI_CAUSE_SECURITY;
        case NB_WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD:
        case NB_WIFI_REASON_BEACON_TIMEOUT:
            return NB_WIFI_CAUSE_WEAK_SIGNAL;
        case NB_WIFI_REASON_ASSOC_TOOMANY:
            return NB_WIFI_CAUSE_ROUTER_FULL;
        case NB_WIFI_REASON_ASSOC_FAIL:
        case NB_WIFI_REASON_DISASSOC_DUE_TO_INACTIVITY:
            return NB_WIFI_CAUSE_REJECTED;
        case NB_WIFI_REASON_AUTH_EXPIRE:
        case NB_WIFI_REASON_CONNECTION_FAIL:
        case NB_WIFI_REASON_TIMEOUT:
            return NB_WIFI_CAUSE_TIMEOUT;
        case NB_WIFI_REASON_AUTH_LEAVE:
        case NB_WIFI_REASON_ASSOC_LEAVE:
        case NB_WIFI_REASON_STA_LEAVING:
        case NB_WIFI_REASON_ROAMING:
            return NB_WIFI_CAUSE_LEFT;
        default:
            return NB_WIFI_CAUSE_OTHER;
    }
}

const char *nb_wifi_cause_name(nb_wifi_cause_t cause) {
    switch (cause) {
        case NB_WIFI_CAUSE_NONE: return "none";
        case NB_WIFI_CAUSE_NOT_FOUND: return "network_not_found";
        case NB_WIFI_CAUSE_PASSWORD: return "password_refused";
        case NB_WIFI_CAUSE_SECURITY: return "unsupported_security";
        case NB_WIFI_CAUSE_WEAK_SIGNAL: return "weak_signal";
        case NB_WIFI_CAUSE_ROUTER_FULL: return "router_full";
        case NB_WIFI_CAUSE_REJECTED: return "rejected_by_router";
        case NB_WIFI_CAUSE_TIMEOUT: return "router_timeout";
        case NB_WIFI_CAUSE_LEFT: return "normal_leave";
        case NB_WIFI_CAUSE_OTHER: return "other";
    }
    return "other";
}

const char *nb_wifi_cause_text(nb_wifi_cause_t cause) {
    switch (cause) {
        case NB_WIFI_CAUSE_NOT_FOUND:
            return "rede não encontrada (nome, alcance ou só 5 GHz)";
        case NB_WIFI_CAUSE_PASSWORD: return "o roteador recusou a senha";
        case NB_WIFI_CAUSE_SECURITY: return "segurança do roteador incompatível (use WPA2)";
        case NB_WIFI_CAUSE_WEAK_SIGNAL: return "sinal fraco demais";
        case NB_WIFI_CAUSE_ROUTER_FULL: return "roteador cheio de aparelhos";
        case NB_WIFI_CAUSE_REJECTED: return "o roteador recusou a conexão";
        case NB_WIFI_CAUSE_TIMEOUT: return "o roteador não terminou a conexão";
        case NB_WIFI_CAUSE_OTHER: return "falha do Wi-Fi";
        case NB_WIFI_CAUSE_NONE:
        case NB_WIFI_CAUSE_LEFT:
            break;
    }
    return "";
}

nb_signal_t nb_signal_from_rssi(int rssi_dbm) {
    if (rssi_dbm >= -60) return NB_SIGNAL_STRONG;
    if (rssi_dbm >= -70) return NB_SIGNAL_GOOD;
    if (rssi_dbm >= -80) return NB_SIGNAL_WEAK;
    return NB_SIGNAL_VERY_WEAK;
}

const char *nb_signal_name(nb_signal_t signal) {
    switch (signal) {
        case NB_SIGNAL_STRONG: return "strong";
        case NB_SIGNAL_GOOD: return "good";
        case NB_SIGNAL_WEAK: return "weak";
        case NB_SIGNAL_VERY_WEAK: return "very_weak";
    }
    return "very_weak";
}

nb_net_verdict_t nb_net_verdict(bool wifi_up, const nb_reach_t *servers, size_t count) {
    if (!wifi_up) {
        return NB_NET_VERDICT_NO_WIFI;
    }
    size_t tried = 0, resolved = 0, reached = 0;
    for (size_t i = 0; servers != NULL && i < count; i++) {
        if (!servers[i].tried) continue;
        tried++;
        if (servers[i].dns_ok) resolved++;
        if (servers[i].dns_ok && servers[i].tcp_ok) reached++;
    }
    if (tried == 0) return NB_NET_VERDICT_UNKNOWN;
    if (reached == tried) return NB_NET_VERDICT_REACHABLE;
    if (reached > 0) return NB_NET_VERDICT_PARTIAL;
    if (resolved == 0) return NB_NET_VERDICT_NO_DNS;
    return NB_NET_VERDICT_NO_ROUTE;
}

const char *nb_net_verdict_name(nb_net_verdict_t verdict) {
    switch (verdict) {
        case NB_NET_VERDICT_UNKNOWN: return "unknown";
        case NB_NET_VERDICT_NO_WIFI: return "no_wifi";
        case NB_NET_VERDICT_NO_DNS: return "dns_failing";
        case NB_NET_VERDICT_NO_ROUTE: return "server_unreachable";
        case NB_NET_VERDICT_PARTIAL: return "partly_reachable";
        case NB_NET_VERDICT_REACHABLE: return "reachable";
    }
    return "unknown";
}

const char *nb_net_verdict_text(nb_net_verdict_t verdict) {
    switch (verdict) {
        case NB_NET_VERDICT_NO_WIFI: return "Wi-Fi sem endereço";
        case NB_NET_VERDICT_NO_DNS: return "a internet não resolve nomes (DNS)";
        case NB_NET_VERDICT_NO_ROUTE: return "o servidor não atende (internet ou servidor fora)";
        case NB_NET_VERDICT_PARTIAL: return "parte dos servidores não atende";
        case NB_NET_VERDICT_UNKNOWN:
        case NB_NET_VERDICT_REACHABLE:
            break;
    }
    return "";
}

static bool starts_with(const char *s, const char *prefix, size_t *len) {
    *len = strlen(prefix);
    return strncmp(s, prefix, *len) == 0;
}

// "[user@]host[:port]" up to the first '/', '?' or '#'.
static bool parse_authority(const char *authority, uint16_t default_port, char *host,
                            size_t host_size, uint16_t *port) {
    size_t end = strcspn(authority, "/?#");
    // Drop "user:pass@" if present: only the last '@' before the path counts.
    for (size_t i = end; i > 0; i--) {
        if (authority[i - 1] == '@') {
            authority += i;
            end -= i;
            break;
        }
    }
    if (end > 0 && authority[0] == '[') {
        return false;  // IPv6 literals are not used by the servers NB3 talks to
    }
    size_t host_len = end;
    uint32_t value = default_port;
    const char *colon = memchr(authority, ':', end);
    if (colon != NULL) {
        host_len = (size_t)(colon - authority);
        const char *digits = colon + 1;
        const size_t ndigits = end - host_len - 1;
        if (ndigits == 0 || ndigits > 5) return false;
        value = 0;
        for (size_t i = 0; i < ndigits; i++) {
            if (digits[i] < '0' || digits[i] > '9') return false;
            value = value * 10u + (uint32_t)(digits[i] - '0');
        }
        if (value == 0 || value > 65535u) return false;
    }
    if (host_len == 0 || host_len >= host_size) {
        return false;
    }
    memcpy(host, authority, host_len);
    host[host_len] = '\0';
    *port = (uint16_t)value;
    return true;
}

bool nb_url_host_port(const char *url, char *host, size_t host_size, uint16_t *port) {
    if (url == NULL || host == NULL || host_size == 0 || port == NULL) {
        return false;
    }
    size_t skip = 0;
    uint16_t default_port;
    if (starts_with(url, "https://", &skip) || starts_with(url, "wss://", &skip)) {
        default_port = 443;
    } else if (starts_with(url, "http://", &skip) || starts_with(url, "ws://", &skip)) {
        default_port = 80;
    } else {
        return false;
    }
    return parse_authority(url + skip, default_port, host, host_size, port);
}

bool nb_endpoint_host_port(const char *endpoint, uint16_t default_port, char *host,
                           size_t host_size, uint16_t *port) {
    if (endpoint == NULL || host == NULL || host_size == 0 || port == NULL ||
        strstr(endpoint, "://") != NULL) {
        return false;
    }
    return parse_authority(endpoint, default_port, host, host_size, port);
}
