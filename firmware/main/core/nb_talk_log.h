#ifndef NB_TALK_LOG_H
#define NB_TALK_LOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "nb_talk_origin.h"

#ifdef __cplusplus
extern "C" {
#endif

// One text line per event of the conversation log on the card, kept across
// restarts to find out when and why a conversation opened without the wake
// word: each boot, each wake word the detector fired (taken or ignored) and
// each conversation's start and end with its origin (core/nb_talk_origin).
// A start from "unmarked" or "server" with no wake line just before it is
// the case to look at. Pure core: the time comes in as numbers.
//
//   2026-11-22 23:14:05  up     612 s  wake     score 241/255
//   2026-11-22 23:14:05  up     612 s  start    from wake (rest -> connecting)
//   2026-11-22 23:14:47  up     654 s  end      from wake, 42.0 s, 3 replies
//   ---------- --:--:--  up       3 s  boot     reset: power on

#define NB_TALK_LOG_LINE_MAX 112u  // with the newline and the terminator

typedef enum {
    NB_TALK_LOG_BOOT = 0,
    NB_TALK_LOG_WAKE,          // the detector fired and the robot woke
    NB_TALK_LOG_WAKE_IGNORED,  // the detector fired on the robot's own voice
    NB_TALK_LOG_START,
    NB_TALK_LOG_END,
} nb_talk_log_kind_t;

typedef struct {
    nb_talk_log_kind_t kind;
    bool wall_known;     // the clock is synced
    int64_t wall_s;      // local time, as seconds since 1970 read as UTC
    uint32_t uptime_ms;
    nb_talk_event_t talk;  // START and END
    uint8_t score;         // WAKE and WAKE_IGNORED, 0..255
    const char *reason;    // BOOT: the reset reason
} nb_talk_log_entry_t;

// Writes the line, newline included, into out. Returns its length without
// the terminator, or 0 if cap is under NB_TALK_LOG_LINE_MAX.
size_t nb_talk_log_format(const nb_talk_log_entry_t *entry, char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif  // NB_TALK_LOG_H
