#ifndef NB3_TALK_ORIGIN_H
#define NB3_TALK_ORIGIN_H

#include <mutex>

#include "core/nb_talk_origin.h"
#include "device_state.h"
#include "memory/talk_log.h"

// Says where each conversation came from (core/nb_talk_origin) and, when it
// ends, how long it took and how many replies the robot gave, into the
// conversation log on the card (memory/talk_log). One line per start answers
// "who opened this one?" for a conversation nobody asked for. States arrive
// from the main task; marks from the wake word, button and reminder tasks.
class TalkOrigin {
public:
    explicit TalkOrigin(TalkLog& log);

    TalkOrigin(const TalkOrigin&) = delete;
    TalkOrigin& operator=(const TalkOrigin&) = delete;

    // Just before a local path asks for a conversation.
    void Mark(nb_talk_from_t from);
    // Every device state xiaozhi reports.
    void OnState(DeviceState state);

private:
    TalkLog& log_;
    std::mutex mutex_;
    nb_talk_origin_t origin_;
};

#endif  // NB3_TALK_ORIGIN_H
