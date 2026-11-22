#include "nb_talk_log.h"

#include <stdio.h>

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

size_t nb_talk_log_format(const nb_talk_log_entry_t *e, char *out, size_t cap) {
    if (cap < NB_TALK_LOG_LINE_MAX) {
        return 0;
    }
    int n = format_time(e, out, cap);
    n += snprintf(out + n, cap - (size_t)n, "  up %7lu s  ",
                  (unsigned long)(e->uptime_ms / 1000u));
    char *at = out + n;
    const size_t left = cap - (size_t)n;
    int k = 0;
    switch (e->kind) {
    case NB_TALK_LOG_BOOT:
        k = snprintf(at, left, "boot     reset: %.40s\n", e->reason != NULL ? e->reason : "?");
        break;
    case NB_TALK_LOG_WAKE:
        k = snprintf(at, left, "wake     score %u/255\n", (unsigned)e->score);
        break;
    case NB_TALK_LOG_WAKE_IGNORED:
        k = snprintf(at, left, "ignored  score %u/255, the robot was saying it\n",
                     (unsigned)e->score);
        break;
    case NB_TALK_LOG_START:
        k = snprintf(at, left, "start    from %s (rest -> %s)\n", nb_talk_from_name(e->talk.from),
                     nb_talk_phase_name(e->talk.entered));
        break;
    case NB_TALK_LOG_END:
        k = snprintf(at, left, "end      from %s, %lu.%lu s, %u replies\n",
                     nb_talk_from_name(e->talk.from),
                     (unsigned long)(e->talk.duration_ms / 1000u),
                     (unsigned long)(e->talk.duration_ms % 1000u / 100u),
                     (unsigned)e->talk.replies);
        break;
    default:
        k = snprintf(at, left, "?\n");
        break;
    }
    if (k < 0) {
        out[0] = '\0';
        return 0;
    }
    const size_t total = (size_t)n + (size_t)k;
    return total < cap ? total : cap - 1;
}
