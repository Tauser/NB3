#include "nb_talk_origin.h"

#include <stddef.h>

void nb_talk_origin_init(nb_talk_origin_t *t, uint32_t mark_window_ms) {
    t->mark_window_ms = mark_window_ms;
    t->phase = NB_TALK_REST;
    t->from = NB_TALK_FROM_NONE;
    t->start_ms = 0;
    t->replies = 0;
    t->mark = NB_TALK_FROM_NONE;
    t->mark_ms = 0;
}

void nb_talk_origin_mark(nb_talk_origin_t *t, nb_talk_from_t from, uint32_t now_ms) {
    t->mark = from;
    t->mark_ms = now_ms;
}

static nb_talk_from_t take_mark(nb_talk_origin_t *t, uint32_t now_ms) {
    const nb_talk_from_t mark = t->mark;
    t->mark = NB_TALK_FROM_NONE;
    // Unsigned difference survives the millisecond clock wrapping.
    if (mark != NB_TALK_FROM_NONE && (uint32_t)(now_ms - t->mark_ms) <= t->mark_window_ms) {
        return mark;
    }
    return NB_TALK_FROM_NONE;
}

nb_talk_event_t nb_talk_origin_on_phase(nb_talk_origin_t *t, nb_talk_phase_t phase,
                                        uint32_t now_ms) {
    nb_talk_event_t event = {NB_TALK_EVENT_NONE, NB_TALK_FROM_NONE, NB_TALK_REST, 0, 0};
    if (phase == t->phase) {
        return event;
    }
    const nb_talk_phase_t previous = t->phase;
    t->phase = phase;

    if (previous == NB_TALK_REST) {
        nb_talk_from_t from = take_mark(t, now_ms);
        if (from == NB_TALK_FROM_NONE) {
            from = phase == NB_TALK_CONNECTING ? NB_TALK_FROM_UNMARKED : NB_TALK_FROM_SERVER;
        }
        t->from = from;
        t->start_ms = now_ms;
        t->replies = phase == NB_TALK_SPEAKING ? 1 : 0;
        event.kind = NB_TALK_EVENT_START;
        event.from = from;
        event.entered = phase;
        return event;
    }

    if (phase == NB_TALK_REST) {
        event.kind = NB_TALK_EVENT_END;
        event.from = t->from;
        event.duration_ms = now_ms - t->start_ms;
        event.replies = t->replies;
        t->from = NB_TALK_FROM_NONE;
        // A mark left during the conversation (BOOT to interrupt) does not
        // name the next one.
        t->mark = NB_TALK_FROM_NONE;
        return event;
    }

    if (phase == NB_TALK_SPEAKING && t->replies < UINT16_MAX) {
        t->replies++;
    }
    return event;
}

const char *nb_talk_from_name(nb_talk_from_t from) {
    switch (from) {
    case NB_TALK_FROM_WAKE: return "wake";
    case NB_TALK_FROM_BUTTON: return "button";
    case NB_TALK_FROM_REMINDER: return "reminder";
    case NB_TALK_FROM_SERVER: return "server";
    case NB_TALK_FROM_UNMARKED: return "unmarked";
    case NB_TALK_FROM_NONE: break;
    }
    return "none";
}

const char *nb_talk_phase_name(nb_talk_phase_t phase) {
    switch (phase) {
    case NB_TALK_CONNECTING: return "connecting";
    case NB_TALK_LISTENING: return "listening";
    case NB_TALK_SPEAKING: return "speaking";
    case NB_TALK_NOTIFYING: return "notifying";
    case NB_TALK_REST: break;
    }
    return "rest";
}
