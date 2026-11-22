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
// restarts as evidence of when and why each conversation opened, above all
// one that opened without the wake word. Read top to bottom it is a
// timeline: what asked for the conversation and what it measured (wake
// score and mic level, button press length, reminder text), how it started
// (core/nb_talk_origin), what the server heard and the first sentence of
// each reply (a TV or another person in the room shows up here), what closed
// it and how long it lasted. Pure core: time and texts come in as values.
//
//   2026-11-22 23:14:05  up     612 s  wake     score 241/255, mic 38%, while rest
//   2026-11-22 23:14:05  up     612 s  start    from wake (rest -> connecting)
//   2026-11-22 23:14:08  up     615 s  heard    "que horas são"
//   2026-11-22 23:14:09  up     616 s  said     "São onze e catorze."
//   2026-11-22 23:14:26  up     633 s  close    no voice for 15 s
//   2026-11-22 23:14:27  up     634 s  end      from wake, 22.0 s, 1 replies

#define NB_TALK_LOG_TEXT_MAX 80u    // bytes of quoted text kept, terminator included
#define NB_TALK_LOG_LINE_MAX 160u   // with the newline and the terminator

typedef enum {
    NB_TALK_LOG_BOOT = 0,      // text: the reset reason
    NB_TALK_LOG_WAKE,          // score, level_pct, during
    NB_TALK_LOG_WAKE_IGNORED,  // same, fired on the robot's own voice
    NB_TALK_LOG_BUTTON,        // press_ms, during
    NB_TALK_LOG_REMINDER,      // text
    NB_TALK_LOG_START,         // talk
    NB_TALK_LOG_HEARD,         // text: what the server recognized
    NB_TALK_LOG_SAID,          // text: first sentence of a reply
    NB_TALK_LOG_CLOSE,         // text: why the device closed the conversation
    NB_TALK_LOG_SYSTEM,        // text: a system message (network, server errors)
    NB_TALK_LOG_END,           // talk
} nb_talk_log_kind_t;

typedef struct {
    nb_talk_log_kind_t kind;
    bool wall_known;       // the clock is synced
    int64_t wall_s;        // local time, as seconds since 1970 read as UTC
    uint32_t uptime_ms;
    nb_talk_event_t talk;  // START and END
    nb_talk_phase_t during;  // WAKE, WAKE_IGNORED, BUTTON: what the robot was doing
    uint8_t score;         // WAKE: detector average, 0..255
    uint8_t level_pct;     // WAKE: mic level, 0..100
    uint32_t press_ms;     // BUTTON
    char text[NB_TALK_LOG_TEXT_MAX];
} nb_talk_log_entry_t;

// Copies text into entry->text, cut on a UTF-8 boundary to fit, with line
// breaks, tabs and other control bytes turned into spaces so one event stays
// one line. NULL is empty.
void nb_talk_log_set_text(nb_talk_log_entry_t *entry, const char *text);

// Writes the line, newline included, into out. Returns its length without
// the terminator, or 0 if cap is under NB_TALK_LOG_LINE_MAX.
size_t nb_talk_log_format(const nb_talk_log_entry_t *entry, char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif  // NB_TALK_LOG_H
