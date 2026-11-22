#include "behavior/talk_origin.h"

#include <cstring>

#include <esp_timer.h>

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

TalkOrigin::TalkOrigin(TalkLog& log) : log_(log) {
    nb_talk_origin_init(&origin_, kMarkWindowMs);
}

void TalkOrigin::Mark(nb_talk_from_t from, const char* detail) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        nb_talk_origin_mark(&origin_, from, NowMs());
    }
    if (from == NB_TALK_FROM_REMINDER && detail != nullptr) {
        log_.Text(NB_TALK_LOG_REMINDER, detail);
    }
}

nb_talk_phase_t TalkOrigin::Phase() {
    std::lock_guard<std::mutex> lock(mutex_);
    return origin_.phase;
}

void TalkOrigin::OnState(DeviceState state) {
    nb_talk_event_t event;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const nb_talk_phase_t phase = PhaseOf(state);
        if (phase != origin_.phase && phase == NB_TALK_SPEAKING) {
            reply_unsaid_ = true;
        }
        event = nb_talk_origin_on_phase(&origin_, phase, NowMs());
    }
    log_.Talk(event);
}

void TalkOrigin::OnChat(const char* role, const char* content) {
    if (role == nullptr || content == nullptr || content[0] == '\0') {
        return;
    }
    if (strcmp(role, "user") == 0) {
        log_.Text(NB_TALK_LOG_HEARD, content);
    } else if (strcmp(role, "assistant") == 0) {
        bool first;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            first = reply_unsaid_;
            reply_unsaid_ = false;
        }
        if (first) {
            log_.Text(NB_TALK_LOG_SAID, content);
        }
    } else if (strcmp(role, "system") == 0) {
        log_.Text(NB_TALK_LOG_SYSTEM, content);
    }
}
