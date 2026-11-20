#ifndef NB3_TALK_ORIGIN_H
#define NB3_TALK_ORIGIN_H

#include <mutex>

#include "core/nb_talk_origin.h"
#include "device_state.h"

// Logs where each conversation came from (core/nb_talk_origin) and, when it
// ends, how long it took and how many replies the robot gave. One line per
// start answers "who opened this one?" for a conversation nobody asked for:
//   Conversation from wake (rest -> connecting)
//   Conversation from wake ended after 42.0 s, 3 replies
// States arrive from the main task; marks from the button and reminder tasks.
class TalkOrigin {
public:
    TalkOrigin();

    TalkOrigin(const TalkOrigin&) = delete;
    TalkOrigin& operator=(const TalkOrigin&) = delete;

    // Just before a local path asks for a conversation.
    void Mark(nb_talk_from_t from);
    // Every device state xiaozhi reports.
    void OnState(DeviceState state);

private:
    std::mutex mutex_;
    nb_talk_origin_t origin_;
};

#endif  // NB3_TALK_ORIGIN_H
