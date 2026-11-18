#ifndef NB_NET_DIAG_H
#define NB_NET_DIAG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Why the network is not working, in words a person can act on. The shell
// feeds it the Wi-Fi driver's disconnect reason, the signal strength and the
// result of trying to reach the servers; this decides what that means.

// --- Wi-Fi disconnect reason ---------------------------------------------------
// Reason codes as the ESP-IDF Wi-Fi driver reports them (wifi_err_reason_t).
// Kept as numbers so the core has no IDF dependency; the shell checks them
// against the IDF enum at compile time.
#define NB_WIFI_REASON_AUTH_EXPIRE 2u
#define NB_WIFI_REASON_AUTH_LEAVE 3u
#define NB_WIFI_REASON_DISASSOC_DUE_TO_INACTIVITY 4u
#define NB_WIFI_REASON_ASSOC_TOOMANY 5u
#define NB_WIFI_REASON_ASSOC_LEAVE 8u
#define NB_WIFI_REASON_MIC_FAILURE 14u
#define NB_WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT 15u
#define NB_WIFI_REASON_GROUP_CIPHER_INVALID 18u
#define NB_WIFI_REASON_PAIRWISE_CIPHER_INVALID 19u
#define NB_WIFI_REASON_AKMP_INVALID 20u
#define NB_WIFI_REASON_802_1X_AUTH_FAILED 23u
#define NB_WIFI_REASON_CIPHER_SUITE_REJECTED 24u
#define NB_WIFI_REASON_STA_LEAVING 36u
#define NB_WIFI_REASON_TIMEOUT 39u
#define NB_WIFI_REASON_BEACON_TIMEOUT 200u
#define NB_WIFI_REASON_NO_AP_FOUND 201u
#define NB_WIFI_REASON_AUTH_FAIL 202u
#define NB_WIFI_REASON_ASSOC_FAIL 203u
#define NB_WIFI_REASON_HANDSHAKE_TIMEOUT 204u
#define NB_WIFI_REASON_CONNECTION_FAIL 205u
#define NB_WIFI_REASON_ROAMING 207u
#define NB_WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY 210u
#define NB_WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD 211u
#define NB_WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD 212u

typedef enum {
    NB_WIFI_CAUSE_NONE = 0,     // no disconnect seen
    NB_WIFI_CAUSE_NOT_FOUND,    // the network is not visible (name, range, 5 GHz only)
    NB_WIFI_CAUSE_PASSWORD,     // the router refused the password
    NB_WIFI_CAUSE_SECURITY,     // security mode the robot cannot use
    NB_WIFI_CAUSE_WEAK_SIGNAL,  // signal too weak or the router stopped answering
    NB_WIFI_CAUSE_ROUTER_FULL,  // the router has too many devices
    NB_WIFI_CAUSE_REJECTED,     // the router refused or dropped the connection
    NB_WIFI_CAUSE_TIMEOUT,      // the router did not finish the connection
    NB_WIFI_CAUSE_LEFT,         // a normal leave (roaming, restart, the robot's own)
    NB_WIFI_CAUSE_OTHER,
} nb_wifi_cause_t;

nb_wifi_cause_t nb_wifi_cause_from_reason(uint16_t reason);
// Stable English key, for logs and tool replies.
const char *nb_wifi_cause_name(nb_wifi_cause_t cause);
// Short PT-BR text for the banner, starting in lower case so it reads after
// "Sem Wi-Fi: ". Empty for NONE and LEFT, which explain nothing.
const char *nb_wifi_cause_text(nb_wifi_cause_t cause);

// --- Signal strength ---------------------------------------------------------
typedef enum {
    NB_SIGNAL_STRONG = 0,  // >= -60 dBm
    NB_SIGNAL_GOOD,        // >= -70 dBm
    NB_SIGNAL_WEAK,        // >= -80 dBm: conversations may stutter
    NB_SIGNAL_VERY_WEAK,   // below: expect drops
} nb_signal_t;

nb_signal_t nb_signal_from_rssi(int rssi_dbm);
const char *nb_signal_name(nb_signal_t signal);

// --- Server reachability -----------------------------------------------------
// One server the robot needs, as the probe found it.
typedef struct {
    bool tried;    // a host was configured and the probe ran
    bool dns_ok;   // its name resolved
    bool tcp_ok;   // a TCP connection to its port opened
} nb_reach_t;

typedef enum {
    NB_NET_VERDICT_UNKNOWN = 0,  // nothing tried yet
    NB_NET_VERDICT_NO_WIFI,      // no address on the Wi-Fi
    NB_NET_VERDICT_NO_DNS,       // the Wi-Fi is up but names do not resolve
    NB_NET_VERDICT_NO_ROUTE,     // names resolve but no server opens a connection
    NB_NET_VERDICT_PARTIAL,      // some servers answer, some do not
    NB_NET_VERDICT_REACHABLE,    // every tried server opens a connection
} nb_net_verdict_t;

nb_net_verdict_t nb_net_verdict(bool wifi_up, const nb_reach_t *servers, size_t count);
const char *nb_net_verdict_name(nb_net_verdict_t verdict);
// Short PT-BR text for the banner, reading after "Sem servidor: ". Empty for
// UNKNOWN and REACHABLE.
const char *nb_net_verdict_text(nb_net_verdict_t verdict);

// --- Server address ----------------------------------------------------------
// Host and port of an http, https, ws or wss URL ("wss://host:8443/path").
// Without a port, the scheme's default. False for another scheme, an empty
// or too long host, a bad port, or an IPv6 literal.
bool nb_url_host_port(const char *url, char *host, size_t host_size, uint16_t *port);
// Host and port of a bare "host[:port]" endpoint (the MQTT broker setting).
// Same rules as above; a scheme is refused.
bool nb_endpoint_host_port(const char *endpoint, uint16_t default_port, char *host,
                           size_t host_size, uint16_t *port);

#ifdef __cplusplus
}
#endif

#endif  // NB_NET_DIAG_H
