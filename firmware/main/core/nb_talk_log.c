#include "nb_talk_log.h"

#include <stdio.h>
#include <string.h>

// Days since 1970-01-01 to a civil date (proleptic Gregorian), so the core
// needs no gmtime.
static void civil_from_days(int64_t z, int *year, int *month, int *day) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const int64_t doe = z - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153;
    const int64_t d = doy - (153 * mp + 2) / 5 + 1;
    const int64_t m = mp < 10 ? mp + 3 : mp - 9;
    *year = (int)(yoe + era * 400 + (m <= 2 ? 1 : 0));
    *month = (int)m;
    *day = (int)d;
}

void nb_talk_log_set_text(nb_talk_log_entry_t *entry, const char *text) {
    size_t n = 0;
    if (text != NULL) {
        const size_t room = sizeof(entry->text) - 1;
        n = strlen(text);
        if (n > room) {
            n = room;
            // Back off continuation bytes so a character is never cut in half.
            while (n > 0 && ((unsigned char)text[n] & 0xC0u) == 0x80u) {
                n--;
            }
        }
        memcpy(entry->text, text, n);
        for (size_t i = 0; i < n; i++) {
            if ((unsigned char)entry->text[i] < 0x20u || entry->text[i] == 0x7F) {
                entry->text[i] = ' ';
            }
        }
    }
    entry->text[n] = '\0';
}

static int format_time(const nb_talk_log_entry_t *e, char *out, size_t cap) {
    if (!e->wall_known || e->wall_s < 0) {
        return snprintf(out, cap, "---------- --:--:--");
    }
    const int64_t days = e->wall_s / 86400;
    const int64_t secs = e->wall_s % 86400;
    int year, month, day;
    civil_from_days(days, &year, &month, &day);
    return snprintf(out, cap, "%04d-%02d-%02d %02d:%02d:%02d", year, month, day,
                    (int)(secs / 3600), (int)(secs / 60 % 60), (int)(secs % 60));
}

static int format_body(const nb_talk_log_entry_t *e, char *at, size_t left) {
    // The text is bounded by its array; the copy keeps it terminated.
    char text[NB_TALK_LOG_TEXT_MAX];
    memcpy(text, e->text, sizeof(text));
    text[sizeof(text) - 1] = '\0';
    const char *during = nb_talk_phase_name(e->during);
    switch (e->kind) {
    case NB_TALK_LOG_BOOT:
        return snprintf(at, left, "boot     reset: %s\n", text);
    case NB_TALK_LOG_WAKE:
        return snprintf(at, left, "wake     score %u/255, mic %u%%, while %s\n",
                        (unsigned)e->score, (unsigned)e->level_pct, during);
    case NB_TALK_LOG_WAKE_IGNORED:
        return snprintf(at, left, "ignored  score %u/255, mic %u%%, while %s: the robot's own voice\n",
                        (unsigned)e->score, (unsigned)e->level_pct, during);
    case NB_TALK_LOG_BUTTON:
        return snprintf(at, left, "button   click %lu ms, while %s\n", (unsigned long)e->press_ms,
                        during);
    case NB_TALK_LOG_REMINDER:
        return snprintf(at, left, "reminder \"%s\"\n", text);
    case NB_TALK_LOG_START:
        return snprintf(at, left, "start    from %s (rest -> %s)\n", nb_talk_from_name(e->talk.from),
                        nb_talk_phase_name(e->talk.entered));
    case NB_TALK_LOG_HEARD:
        return snprintf(at, left, "heard    \"%s\"\n", text);
    case NB_TALK_LOG_SAID:
        return snprintf(at, left, "said     \"%s\"\n", text);
    case NB_TALK_LOG_CLOSE:
        return snprintf(at, left, "close    %s\n", text);
    case NB_TALK_LOG_SYSTEM:
        return snprintf(at, left, "system   \"%s\"\n", text);
    case NB_TALK_LOG_END:
        return snprintf(at, left, "end      from %s, %lu.%lu s, %u replies\n",
                        nb_talk_from_name(e->talk.from),
                        (unsigned long)(e->talk.duration_ms / 1000u),
                        (unsigned long)(e->talk.duration_ms % 1000u / 100u),
                        (unsigned)e->talk.replies);
    }
    return snprintf(at, left, "?\n");
}

size_t nb_talk_log_format(const nb_talk_log_entry_t *e, char *out, size_t cap) {
    if (cap < NB_TALK_LOG_LINE_MAX) {
        return 0;
    }
    int n = format_time(e, out, cap);
    n += snprintf(out + n, cap - (size_t)n, "  up %7lu s  ",
                  (unsigned long)(e->uptime_ms / 1000u));
    const int k = format_body(e, out + n, cap - (size_t)n);
    if (k < 0) {
        out[0] = '\0';
        return 0;
    }
    const size_t total = (size_t)n + (size_t)k;
    if (total >= cap) {
        // Cannot happen with the bounds above; keep the line a line anyway.
        out[cap - 2] = '\n';
        out[cap - 1] = '\0';
        return cap - 1;
    }
    return total;
}
