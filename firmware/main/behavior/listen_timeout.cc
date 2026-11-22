#include "behavior/listen_timeout.h"

#include <cstdio>

#include <esp_log.h>

#include "application.h"

#define TAG "ListenTimeout"

namespace {

constexpr uint64_t kCheckPeriodUs = 1000 * 1000;

uint32_t NowMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

}  // namespace

ListenTimeout::ListenTimeout(uint32_t timeout_s, TalkLog& log)
    : log_(log), timeout_s_(timeout_s) {
    nb_listen_idle_init(&idle_, timeout_s * 1000);
    if (timeout_s == 0) {
        return;  // the server ends every turn
    }
    esp_timer_create_args_t args = {};
    args.callback = OnTimer;
    args.arg = this;
    args.name = "nb_listen_idle";
    if (esp_timer_create(&args, &timer_) != ESP_OK ||
        esp_timer_start_periodic(timer_, kCheckPeriodUs) != ESP_OK) {
        ESP_LOGE(TAG, "timer not running: the server ends every silent turn");
    }
}

ListenTimeout::~ListenTimeout() {
    if (timer_ != nullptr) {
        esp_timer_stop(timer_);
        esp_timer_delete(timer_);
    }
}

void ListenTimeout::OnState(DeviceState state, bool voice) {
    std::lock_guard<std::mutex> lock(mutex_);
    nb_listen_idle_report(&idle_, state == kDeviceStateListening, voice, NowMs());
}

void ListenTimeout::OnTimer(void* arg) {
    static_cast<ListenTimeout*>(arg)->Check();
}

void ListenTimeout::Check() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!nb_listen_idle_due(&idle_, NowMs())) {
            return;
        }
    }
    auto& app = Application::GetInstance();
    const uint32_t timeout_s = timeout_s_;
    TalkLog& log = log_;
    app.Schedule([&app, &log, timeout_s]() {
        if (app.GetDeviceState() != kDeviceStateListening || app.IsVoiceDetected()) {
            return;
        }
        ESP_LOGI(TAG, "No voice for %lu s while listening: closing the conversation",
                 static_cast<unsigned long>(timeout_s));
        char why[32];
        snprintf(why, sizeof(why), "no voice for %lu s", static_cast<unsigned long>(timeout_s));
        log.Text(NB_TALK_LOG_CLOSE, why);
        // While listening, this closes the audio channel; the channel's close
        // brings the robot back to idle.
        app.WakeWordInvoke("");
    });
}
