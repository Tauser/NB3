#ifndef NB3_TALK_ORIGIN_H
#define NB3_TALK_ORIGIN_H

#include <mutex>

#include "core/nb_talk_origin.h"
#include "device_state.h"
#include "memory/talk_log.h"

// Says where each conversation came from (core/nb_talk_origin) and, when it
// ends, how long it took and how many replies the robot gave, into the
// conversation log on the card (memory/talk_log), along with what the server
// heard and the first sentence of each reply. One line per start answers
// "who opened this one?" for a conversation nobody asked for; the heard
// lines say whether it answered a TV or someone else. States arrive from the
// main task; marks from the wake word, button and reminder tasks; chat text
// from the display.
class TalkOrigin {
public:
    explicit TalkOrigin(TalkLog& log);

    TalkOrigin(const TalkOrigin&) = delete;
    TalkOrigin& operator=(const TalkOrigin&) = delete;

    // Just before a local path asks for a conversation. A reminder's text
    // goes into the log as its evidence.
    void Mark(nb_talk_from_t from, const char* detail = nullptr);
    // Where the conversation is (REST outside one), for the evidence lines.
    nb_talk_phase_t Phase();
    // Every device state xiaozhi reports.
    void OnState(DeviceState state);
    // Every chat message xiaozhi shows: "user" is what the server heard,
    // "assistant" a sentence of the reply, "system" a status or an error.
    void OnChat(const char* role, const char* content);

private:
    TalkLog& log_;
    std::mutex mutex_;
    nb_talk_origin_t origin_;
    bool reply_unsaid_ = false;  // a reply began and its first sentence is not logged yet
};

#endif  // NB3_TALK_ORIGIN_H
