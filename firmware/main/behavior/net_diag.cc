#include "net_diag.h"

#include <cerrno>
#include <cstring>
#include <string>

#include <esp_log.h>
#include <esp_netif.h>
#include <esp_timer.h>
#include <esp_wifi.h>
#include <fcntl.h>
#include <lwip/netdb.h>
#include <lwip/sockets.h>

#include "settings.h"

#define TAG "NetDiag"

// The core keeps the driver's reason codes as plain numbers.
static_assert(NB_WIFI_REASON_AUTH_EXPIRE == WIFI_REASON_AUTH_EXPIRE);
static_assert(NB_WIFI_REASON_AUTH_LEAVE == WIFI_REASON_AUTH_LEAVE);
static_assert(NB_WIFI_REASON_DISASSOC_DUE_TO_INACTIVITY == WIFI_REASON_DISASSOC_DUE_TO_INACTIVITY);
static_assert(NB_WIFI_REASON_ASSOC_TOOMANY == WIFI_REASON_ASSOC_TOOMANY);
static_assert(NB_WIFI_REASON_ASSOC_LEAVE == WIFI_REASON_ASSOC_LEAVE);
static_assert(NB_WIFI_REASON_MIC_FAILURE == WIFI_REASON_MIC_FAILURE);
static_assert(NB_WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT);
static_assert(NB_WIFI_REASON_GROUP_CIPHER_INVALID == WIFI_REASON_GROUP_CIPHER_INVALID);
static_assert(NB_WIFI_REASON_PAIRWISE_CIPHER_INVALID == WIFI_REASON_PAIRWISE_CIPHER_INVALID);
static_assert(NB_WIFI_REASON_AKMP_INVALID == WIFI_REASON_AKMP_INVALID);
static_assert(NB_WIFI_REASON_802_1X_AUTH_FAILED == WIFI_REASON_802_1X_AUTH_FAILED);
static_assert(NB_WIFI_REASON_CIPHER_SUITE_REJECTED == WIFI_REASON_CIPHER_SUITE_REJECTED);
static_assert(NB_WIFI_REASON_STA_LEAVING == WIFI_REASON_STA_LEAVING);
static_assert(NB_WIFI_REASON_TIMEOUT == WIFI_REASON_TIMEOUT);
static_assert(NB_WIFI_REASON_BEACON_TIMEOUT == WIFI_REASON_BEACON_TIMEOUT);
static_assert(NB_WIFI_REASON_NO_AP_FOUND == WIFI_REASON_NO_AP_FOUND);
static_assert(NB_WIFI_REASON_AUTH_FAIL == WIFI_REASON_AUTH_FAIL);
static_assert(NB_WIFI_REASON_ASSOC_FAIL == WIFI_REASON_ASSOC_FAIL);
static_assert(NB_WIFI_REASON_HANDSHAKE_TIMEOUT == WIFI_REASON_HANDSHAKE_TIMEOUT);
static_assert(NB_WIFI_REASON_CONNECTION_FAIL == WIFI_REASON_CONNECTION_FAIL);
static_assert(NB_WIFI_REASON_ROAMING == WIFI_REASON_ROAMING);
static_assert(NB_WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY ==
              WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY);
static_assert(NB_WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD ==
              WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD);
static_assert(NB_WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD ==
              WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD);

namespace {

constexpr int kConnectTimeoutMs = 4000;
constexpr uint16_t kMqttDefaultPort = 8883;

uint32_t NowMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

bool WifiUp() {
    esp_netif_t* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip = {};
    return netif != nullptr && esp_netif_is_netif_up(netif) &&
           esp_netif_get_ip_info(netif, &ip) == ESP_OK && ip.ip.addr != 0;
}

// The same settings xiaozhi reads: the OTA URL, and the conversation server
// the OTA answer configured (MQTT wins over websocket, as in
// Application::InitializeProtocol).
void Configure(NetDiag::Server& ota, NetDiag::Server& chat) {
    std::strcpy(ota.role, "ota");
    std::strcpy(chat.role, "chat");
    std::string url = Settings("wifi", false).GetString("ota_url");
    if (url.empty()) {
        url = CONFIG_OTA_URL;
    }
    if (!nb_url_host_port(url.c_str(), ota.host, sizeof ota.host, &ota.port)) {
        ota.host[0] = '\0';
    }
    const std::string mqtt = Settings("mqtt", false).GetString("endpoint");
    const std::string ws = Settings("websocket", false).GetString("url");
    const bool ok = !mqtt.empty()
                        ? nb_endpoint_host_port(mqtt.c_str(), kMqttDefaultPort, chat.host,
                                                sizeof chat.host, &chat.port)
                        : nb_url_host_port(ws.c_str(), chat.host, sizeof chat.host, &chat.port);
    if (!ok) {
        chat.host[0] = '\0';
    }
}

// Resolves and opens a TCP connection, closing it right away: enough to tell
// a DNS failure from a server that does not answer, without TLS.
void Reach(NetDiag::Server& s) {
    s.reach = {};
    s.dns_ms = -1;
    s.connect_ms = -1;
    if (s.host[0] == '\0') {
        return;
    }
    s.reach.tried = true;
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found = nullptr;
    const int64_t dns_start = esp_timer_get_time();
    if (getaddrinfo(s.host, nullptr, &hints, &found) != 0 || found == nullptr) {
        return;
    }
    s.dns_ms = static_cast<int>((esp_timer_get_time() - dns_start) / 1000);
    s.reach.dns_ok = true;
    sockaddr_in addr = *reinterpret_cast<sockaddr_in*>(found->ai_addr);
    freeaddrinfo(found);
    addr.sin_port = htons(s.port);

    const int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0) {
        return;
    }
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    const int64_t tcp_start = esp_timer_get_time();
    int r = connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr);
    if (r != 0 && errno == EINPROGRESS) {
        fd_set writable;
        FD_ZERO(&writable);
        FD_SET(fd, &writable);
        timeval tv = {kConnectTimeoutMs / 1000, (kConnectTimeoutMs % 1000) * 1000};
        r = -1;
        if (select(fd + 1, nullptr, &writable, nullptr, &tv) == 1) {
            int error = 0;
            socklen_t len = sizeof error;
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &len) == 0 && error == 0) {
                r = 0;
            }
        }
    }
    if (r == 0) {
        s.connect_ms = static_cast<int>((esp_timer_get_time() - tcp_start) / 1000);
        s.reach.tcp_ok = true;
    }
    close(fd);
}

}  // namespace

NetDiag::NetDiag() {
    // The board is built before the Wi-Fi starts; the Wi-Fi manager accepts an
    // event loop that already exists.
    const esp_err_t loop = esp_event_loop_create_default();
    if (loop != ESP_OK && loop != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "no event loop (%s): disconnect reasons are not kept",
                 esp_err_to_name(loop));
    } else if (esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED,
                                                   OnWifiEvent, this, &wifi_handler_) != ESP_OK) {
        ESP_LOGE(TAG, "disconnect handler not registered");
        wifi_handler_ = nullptr;
    }
    if (xTaskCreate(TaskEntry, "nb_netdiag", 4096, this, 1, &task_) != pdPASS) {
        task_ = nullptr;
        ESP_LOGE(TAG, "task not created: no server probe");
    }
}

NetDiag::~NetDiag() {
    if (wifi_handler_ != nullptr) {
        esp_event_handler_instance_unregister(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED,
                                              wifi_handler_);
    }
    if (task_ != nullptr) {
        vTaskDelete(task_);
    }
}

void NetDiag::OnWifiEvent(void* arg, esp_event_base_t, int32_t, void* data) {
    auto* self = static_cast<NetDiag*>(arg);
    const auto* event = static_cast<const wifi_event_sta_disconnected_t*>(data);
    if (event == nullptr) {
        return;
    }
    self->last_reason_ = event->reason;
    self->last_disconnect_ms_ = NowMs();
    self->disconnects_++;
    const nb_wifi_cause_t cause = nb_wifi_cause_from_reason(event->reason);
    ESP_LOGW(TAG, "Wi-Fi disconnected: reason %u (%s), rssi %d", event->reason,
             nb_wifi_cause_name(cause), event->rssi);
}

void NetDiag::RequestProbe() {
    if (task_ == nullptr || running_.exchange(true)) {
        return;  // one at a time
    }
    xTaskNotifyGive(task_);
}

NetDiag::Snapshot NetDiag::Read() {
    Snapshot s;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        s = result_;
    }
    s.wifi_up = WifiUp();
    wifi_ap_record_t ap = {};
    if (s.wifi_up && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        s.rssi_dbm = ap.rssi;
        s.channel = ap.primary;
    }
    s.last_reason = last_reason_;
    s.last_disconnect_ms = last_disconnect_ms_;
    s.disconnects = disconnects_;
    s.probe_running = running_;
    return s;
}

void NetDiag::TaskEntry(void* arg) {
    static_cast<NetDiag*>(arg)->Run();
}

void NetDiag::Run() {
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        Probe();
        running_ = false;
    }
}

void NetDiag::Probe() {
    Server servers[kServerCount];
    Configure(servers[0], servers[1]);
    const bool wifi_up = WifiUp();
    nb_reach_t reach[kServerCount] = {};
    for (int i = 0; i < kServerCount; i++) {
        if (wifi_up) {
            Reach(servers[i]);
        }
        reach[i] = servers[i].reach;
    }
    const nb_net_verdict_t verdict = nb_net_verdict(wifi_up, reach, kServerCount);
    for (const Server& s : servers) {
        if (s.reach.tried) {
            ESP_LOGI(TAG, "%s %s:%u: dns %s (%d ms), tcp %s (%d ms)", s.role, s.host, s.port,
                     s.reach.dns_ok ? "ok" : "failed", s.dns_ms, s.reach.tcp_ok ? "ok" : "failed",
                     s.connect_ms);
        }
    }
    ESP_LOGI(TAG, "probe: %s", nb_net_verdict_name(verdict));
    std::lock_guard<std::mutex> lock(mutex_);
    for (int i = 0; i < kServerCount; i++) {
        result_.servers[i] = servers[i];
    }
    result_.verdict = verdict;
    result_.probe_done_ms = NowMs();
    result_.probe_revision++;
}
