#include "link_monitor.h"

#include <esp_log.h>
#include <esp_netif.h>

#include <string>

#include "application.h"

#define TAG "Link"

namespace {

constexpr uint64_t kTickPeriodUs = 1000 * 1000;
constexpr uint32_t kRepeatMs = 20 * 1000;
constexpr uint32_t kReminderMs = 5 * 60 * 1000;
constexpr int kBannerMs = 10000;
constexpr uint32_t kProbeEveryMs = 60 * 1000;

uint32_t NowMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

bool WifiUp() {
    esp_netif_t* netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip = {};
    return netif != nullptr && esp_netif_is_netif_up(netif) &&
           esp_netif_get_ip_info(netif, &ip) == ESP_OK && ip.ip.addr != 0;
}

}  // namespace

LinkMonitor::LinkMonitor(FaceDisplay* display, SoundBank* sounds, NetDiag* net)
    : display_(display), sounds_(sounds), net_(net) {
    nb_link_init(&link_, NowMs());
    if (display_ != nullptr) {
        errors_seen_ = display_->ErrorsSeen();
    }
    esp_timer_create_args_t args = {};
    args.callback = OnTimer;
    args.arg = this;
    args.name = "nb_link";
    if (esp_timer_create(&args, &timer_) != ESP_OK ||
        esp_timer_start_periodic(timer_, kTickPeriodUs) != ESP_OK) {
        ESP_LOGE(TAG, "timer not running: offline is never announced");
    }
}

LinkMonitor::~LinkMonitor() {
    if (timer_ != nullptr) {
        esp_timer_stop(timer_);
        esp_timer_delete(timer_);
    }
}

void LinkMonitor::OnTimer(void* arg) {
    static_cast<LinkMonitor*>(arg)->Tick();
}

void LinkMonitor::Announce(nb_link_state_t state) {
    if (display_ == nullptr) {
        return;
    }
    switch (state) {
        case NB_LINK_NO_WIFI: {
            const char* why = net_ != nullptr
                                  ? nb_wifi_cause_text(nb_wifi_cause_from_reason(net_->LastReason()))
                                  : "";
            if (why[0] != '\0') {
                display_->ShowNotification(std::string("Sem Wi-Fi: ") + why, kBannerMs);
            } else {
                display_->ShowNotification("Sem Wi-Fi: toque, lembretes e cabeça continuam",
                                           kBannerMs);
            }
            break;
        }
        case NB_LINK_NO_SERVER: {
            const char* why = nb_net_verdict_text(verdict_said_);
            if (why[0] != '\0') {
                display_->ShowNotification(std::string("Sem servidor: ") + why, kBannerMs);
            } else {
                display_->ShowNotification("Sem conexão com o servidor: o resto continua",
                                           kBannerMs);
            }
            break;
        }
        case NB_LINK_ONLINE:
            display_->ShowNotification("Conectado de novo", kBannerMs / 2);
            break;
        default:
            break;
    }
}

// Never connected since boot: xiaozhi keeps retrying and later opens its own
// Wi-Fi setup, so only a cause a person can fix is said, once per cause. One
// failed attempt is not enough: a router often misses the first scan.
void LinkMonitor::ExplainStarting() {
    if (net_ == nullptr || display_ == nullptr || net_->Disconnects() < 2) {
        return;
    }
    const nb_wifi_cause_t cause = nb_wifi_cause_from_reason(net_->LastReason());
    if (cause == starting_cause_said_ || cause == NB_WIFI_CAUSE_OTHER ||
        nb_wifi_cause_text(cause)[0] == '\0') {
        return;
    }
    starting_cause_said_ = cause;
    display_->ShowNotification(std::string("Wi-Fi: ") + nb_wifi_cause_text(cause), kBannerMs);
}

// No server with the Wi-Fi up: probe now and every minute; a new finding is
// said at once, without counting as one of the repeats.
void LinkMonitor::FollowProbe(uint32_t now_ms) {
    if (net_ == nullptr) {
        return;
    }
    if (!probe_asked_ || now_ms - probe_asked_ms_ >= kProbeEveryMs) {
        net_->RequestProbe();
        probe_asked_ = true;
        probe_asked_ms_ = now_ms;
    }
    const NetDiag::Snapshot snap = net_->Read();
    if (snap.probe_revision == probe_seen_ || snap.probe_done_ms < probe_asked_ms_) {
        return;  // nothing new, or a result from before this episode
    }
    probe_seen_ = snap.probe_revision;
    if (snap.verdict != verdict_said_) {
        verdict_said_ = snap.verdict;
        Announce(NB_LINK_NO_SERVER);
    }
}

void LinkMonitor::Tick() {
    const uint32_t now = NowMs();
    const DeviceState device = Application::GetInstance().GetDeviceState();
    const bool talking = device == kDeviceStateListening || device == kDeviceStateSpeaking;
    const bool server_ok = talking && !was_talking_;  // a conversation got going
    was_talking_ = talking;
    bool server_error = false;
    if (display_ != nullptr) {
        const uint32_t errors = display_->ErrorsSeen();
        server_error = errors != errors_seen_;
        errors_seen_ = errors;
    }
    const nb_link_state_t before = link_.state;
    if (nb_link_update(&link_, WifiUp(), server_ok, server_error, now)) {
        state_ = link_.state;
        ESP_LOGI(TAG, "%s -> %s", nb_link_state_name(before), nb_link_state_name(link_.state));
        if (link_.state == NB_LINK_ONLINE) {
            if (offline_announced_) {
                Announce(NB_LINK_ONLINE);
                if (sounds_ != nullptr) {
                    sounds_->Play(SoundBank::kOnline);
                }
            }
            offline_announced_ = false;
            offline_notices_ = 0;
        } else {
            offline_notices_ = 0;
        }
        if (link_.state != NB_LINK_NO_SERVER) {
            probe_asked_ = false;
            verdict_said_ = NB_NET_VERDICT_UNKNOWN;
        }
    }
    if (link_.state == NB_LINK_STARTING) {
        ExplainStarting();
    } else if (link_.state == NB_LINK_NO_SERVER) {
        FollowProbe(now);
    }
    if (display_ != nullptr) {
        display_->SetNetDown(link_.state == NB_LINK_NO_WIFI || link_.state == NB_LINK_NO_SERVER);
    }
    // Offline: said now, again a little later (boot notices tend to cover
    // the first one), then every few minutes.
    if (link_.state == NB_LINK_NO_WIFI || link_.state == NB_LINK_NO_SERVER) {
        const uint32_t gap = offline_notices_ < 2 ? kRepeatMs : kReminderMs;
        if (offline_notices_ == 0 || now - last_notice_ms_ >= gap) {
            Announce(link_.state);
            if (offline_notices_ == 0 && sounds_ != nullptr) {
                sounds_->Play(SoundBank::kOffline);  // once: the repeats are silent
            }
            offline_notices_++;
            offline_announced_ = true;
            last_notice_ms_ = now;
        }
    }
}
