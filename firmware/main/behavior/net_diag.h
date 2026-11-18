#ifndef NB3_NET_DIAG_H
#define NB3_NET_DIAG_H

#include <atomic>
#include <cstdint>
#include <mutex>

#include <esp_event.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "core/nb_net_diag.h"

// Why the network fails (core/nb_net_diag). Two sources:
// - the Wi-Fi driver's reason for each disconnect, kept as it arrives;
// - a probe of the servers NB3 talks to (the OTA URL and the conversation
//   server, websocket or MQTT): does the name resolve, does a TCP connection
//   open, and how long each took.
// The probe runs in its own low-priority task because a DNS lookup can block
// for seconds; asking for one never waits. Read() returns the last result.
class NetDiag {
public:
    static constexpr int kServerCount = 2;  // OTA, conversation

    struct Server {
        char role[8] = {};    // "ota" or "chat"
        char host[64] = {};   // empty when not configured
        uint16_t port = 0;
        nb_reach_t reach = {};
        int dns_ms = -1;      // -1: not tried or failed
        int connect_ms = -1;
    };

    struct Snapshot {
        bool wifi_up = false;
        int rssi_dbm = 0;     // valid while wifi_up
        int channel = 0;
        uint16_t last_reason = 0;          // last disconnect, 0 = none since boot
        uint32_t last_disconnect_ms = 0;
        uint32_t disconnects = 0;
        bool probe_running = false;
        uint32_t probe_revision = 0;       // bumped when a probe finishes
        uint32_t probe_done_ms = 0;
        nb_net_verdict_t verdict = NB_NET_VERDICT_UNKNOWN;
        Server servers[kServerCount];
    };

    NetDiag();
    ~NetDiag();

    NetDiag(const NetDiag&) = delete;
    NetDiag& operator=(const NetDiag&) = delete;

    // Any task. Starts a probe unless one is already running.
    void RequestProbe();
    // Any task.
    Snapshot Read();
    uint16_t LastReason() const { return last_reason_; }
    uint32_t Disconnects() const { return disconnects_; }

private:
    static void OnWifiEvent(void* arg, esp_event_base_t base, int32_t id, void* data);
    static void TaskEntry(void* arg);
    void Run();
    void Probe();

    std::atomic<uint16_t> last_reason_{0};
    std::atomic<uint32_t> last_disconnect_ms_{0};
    std::atomic<uint32_t> disconnects_{0};
    std::atomic<bool> running_{false};
    std::mutex mutex_;  // result_
    Snapshot result_;
    esp_event_handler_instance_t wifi_handler_ = nullptr;
    TaskHandle_t task_ = nullptr;
};

#endif  // NB3_NET_DIAG_H
