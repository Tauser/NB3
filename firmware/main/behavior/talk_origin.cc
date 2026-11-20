#include "behavior/talk_origin.h"

#include <esp_log.h>
#include <esp_timer.h>

#define TAG "TalkOrigin"

namespace {

// A click or a reminder reaches the connecting state within milliseconds;
// the margin covers a busy main task.
constexpr uint32_t kMarkWindowMs = 2000;

uint32_t NowMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

nb_talk_phase_t PhaseOf(DeviceState state) {
    switch (state) {
        case kDeviceStateConnecting: return NB_TALK_CONNECTING;
        case kDeviceStateListening: return NB_TALK_LISTENING;
        case kDeviceStateSpeaking: return NB_TALK_SPEAKING;
        case kDeviceStateNotifying: return NB_TALK_NOTIFYING;
        default: return NB_TALK_REST;
    }
}

}  // namespace

TalkOrigin::TalkOrigin() {
    nb_talk_origin_init(&origin_, kMarkWindowMs);
}

void TalkOrigin::Mark(nb_talk_from_t from) {
    std::lock_guard<std::mutex> lock(mutex_);
    nb_talk_origin_mark(&origin_, from, NowMs());
}

void TalkOrigin::OnState(DeviceState state) {
    nb_talk_event_t event;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        event = nb_talk_origin_on_phase(&origin_, PhaseOf(state), NowMs());
    }
    switch (event.kind) {
        case NB_TALK_EVENT_START:
            ESP_LOGI(TAG, "Conversation from %s (rest -> %s)", nb_talk_from_name(event.from),
                     nb_talk_phase_name(event.entered));
            break;
        case NB_TALK_EVENT_END:
            ESP_LOGI(TAG, "Conversation from %s ended after %lu.%lu s, %u replies",
                     nb_talk_from_name(event.from),
                     static_cast<unsigned long>(event.duration_ms / 1000),
                     static_cast<unsigned long>(event.duration_ms % 1000 / 100),
                     static_cast<unsigned>(event.replies));
            break;
        case NB_TALK_EVENT_NONE:
            break;
    }
}
