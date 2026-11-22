#ifndef NB_TALK_ORIGIN_H
#define NB_TALK_ORIGIN_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Says what took the robot out of rest into a conversation, so a log of a
// conversation nobody asked for tells which path opened it.
//
// The device only reports its state, so the origin comes from the transition
// plus marks left by the paths that can be told apart locally:
// - The wake word, the BOOT click and the reminder mark themselves just
//   before asking for a conversation; a mark is used by the next start
//   within `mark_window_ms`.
// - Rest -> connecting with no mark is UNMARKED: no local path asked for it,
//   so a wake word nobody said cannot hide behind the wake word's name.
// - Rest -> speaking, notifying or listening skips connecting: the server
//   pushed it (tts start or notify on a channel left open).
// A conversation lasts until rest; its end reports how long it took and how
// many replies the robot gave, because after each reply the robot listens
// again and a reply to someone else in the room looks like a new start.

typedef enum {
    NB_TALK_REST = 0,  // idle, and every state outside a conversation
    NB_TALK_CONNECTING,
    NB_TALK_LISTENING,
    NB_TALK_SPEAKING,
    NB_TALK_NOTIFYING,
} nb_talk_phase_t;

typedef enum {
    NB_TALK_FROM_NONE = 0,
    NB_TALK_FROM_WAKE,
    NB_TALK_FROM_BUTTON,
    NB_TALK_FROM_REMINDER,
    NB_TALK_FROM_SERVER,
    NB_TALK_FROM_UNMARKED,  // through connecting, with no local path's mark
} nb_talk_from_t;

typedef enum {
    NB_TALK_EVENT_NONE = 0,
    NB_TALK_EVENT_START,
    NB_TALK_EVENT_END,
} nb_talk_event_kind_t;

typedef struct {
    nb_talk_event_kind_t kind;
    nb_talk_from_t from;      // START and END
    nb_talk_phase_t entered;  // START: the phase that left rest
    uint32_t duration_ms;     // END
    uint16_t replies;         // END: times the robot started speaking
} nb_talk_event_t;

typedef struct {
    uint32_t mark_window_ms;
    nb_talk_phase_t phase;
    nb_talk_from_t from;
    uint32_t start_ms;
    uint16_t replies;
    nb_talk_from_t mark;
    uint32_t mark_ms;
} nb_talk_origin_t;

void nb_talk_origin_init(nb_talk_origin_t *t, uint32_t mark_window_ms);

// A local path is about to ask for a conversation (WAKE, BUTTON or REMINDER).
void nb_talk_origin_mark(nb_talk_origin_t *t, nb_talk_from_t from, uint32_t now_ms);

// Every reported state; repeats of the same phase return NONE.
nb_talk_event_t nb_talk_origin_on_phase(nb_talk_origin_t *t, nb_talk_phase_t phase,
                                        uint32_t now_ms);

const char *nb_talk_from_name(nb_talk_from_t from);
const char *nb_talk_phase_name(nb_talk_phase_t phase);

#ifdef __cplusplus
}
#endif

#endif  // NB_TALK_ORIGIN_H
