#ifndef NB3_LISTEN_TIMEOUT_H
#define NB3_LISTEN_TIMEOUT_H

#include <mutex>

#include <esp_timer.h>

#include "core/nb_listen_idle.h"
#include "device_state.h"
#include "memory/talk_log.h"

// Closes a conversation once the robot has listened to silence for
// `timeout_s` (core/nb_listen_idle), instead of waiting ~70 s for the server
// to give up. States arrive from the main task; a 1 s timer checks the
// count and asks the main task to close, which closes only if the robot is
// still listening and nobody is talking by then.
class ListenTimeout {
public:
    ListenTimeout(uint32_t timeout_s, TalkLog& log);
    ~ListenTimeout();

    ListenTimeout(const ListenTimeout&) = delete;
    ListenTimeout& operator=(const ListenTimeout&) = delete;

    // Every device state xiaozhi reports, with the voice detector's answer.
    void OnState(DeviceState state, bool voice);

private:
    static void OnTimer(void* arg);
    void Check();

    TalkLog& log_;
    std::mutex mutex_;
    nb_listen_idle_t idle_;
    uint32_t timeout_s_;
    esp_timer_handle_t timer_ = nullptr;
};

#endif  // NB3_LISTEN_TIMEOUT_H
