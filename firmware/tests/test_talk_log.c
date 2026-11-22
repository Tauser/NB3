#include <string.h>

#include "nb_talk_log.h"
#include "nb_test.h"

static void format(const nb_talk_log_entry_t *e, char *out) {
    NB_CHECK(nb_talk_log_format(e, out, NB_TALK_LOG_LINE_MAX) > 0);
}

static void test_wake_line_with_the_time(void) {
    nb_talk_log_entry_t e = {0};
    e.kind = NB_TALK_LOG_WAKE;
    e.wall_known = true;
    e.wall_s = 1795389245;  // 2026-11-22 23:14:05
    e.uptime_ms = 612400;
    e.score = 241;
    char line[NB_TALK_LOG_LINE_MAX];
    format(&e, line);
    NB_CHECK_EQ_STR("2026-11-22 23:14:05  up     612 s  wake     score 241/255\n", line);
}

static void test_start_and_end_say_the_origin(void) {
    nb_talk_log_entry_t e = {0};
    e.kind = NB_TALK_LOG_START;
    e.uptime_ms = 3000;
    e.talk.from = NB_TALK_FROM_UNMARKED;
    e.talk.entered = NB_TALK_CONNECTING;
    char line[NB_TALK_LOG_LINE_MAX];
    format(&e, line);
    NB_CHECK_EQ_STR("---------- --:--:--  up       3 s  start    from unmarked (rest -> connecting)\n",
                    line);
    e.kind = NB_TALK_LOG_END;
    e.talk.from = NB_TALK_FROM_SERVER;
    e.talk.duration_ms = 42050;
    e.talk.replies = 3;
    format(&e, line);
    NB_CHECK(strstr(line, "end      from server, 42.0 s, 3 replies\n") != NULL);
}

static void test_boot_and_ignored_wake(void) {
    nb_talk_log_entry_t e = {0};
    e.kind = NB_TALK_LOG_BOOT;
    e.reason = "task watchdog";
    char line[NB_TALK_LOG_LINE_MAX];
    format(&e, line);
    NB_CHECK(strstr(line, "boot     reset: task watchdog\n") != NULL);
    e.kind = NB_TALK_LOG_WAKE_IGNORED;
    e.score = 230;
    format(&e, line);
    NB_CHECK(strstr(line, "ignored  score 230/255") != NULL);
}

static void test_dates_across_years(void) {
    nb_talk_log_entry_t e = {0};
    e.kind = NB_TALK_LOG_WAKE;
    e.wall_known = true;
    char line[NB_TALK_LOG_LINE_MAX];
    e.wall_s = 0;
    format(&e, line);
    NB_CHECK(strncmp(line, "1970-01-01 00:00:00", 19) == 0);
    e.wall_s = 1709164800 + 86399;  // 2024-02-29 23:59:59, leap day
    format(&e, line);
    NB_CHECK(strncmp(line, "2024-02-29 23:59:59", 19) == 0);
    e.wall_s = 4102444800;  // 2100-01-01, not a leap year before it
    format(&e, line);
    NB_CHECK(strncmp(line, "2100-01-01 00:00:00", 19) == 0);
}

static void test_longest_line_fits(void) {
    nb_talk_log_entry_t e = {0};
    e.kind = NB_TALK_LOG_END;
    e.wall_known = true;
    e.wall_s = 4102444800;
    e.uptime_ms = UINT32_MAX;
    e.talk.from = NB_TALK_FROM_UNMARKED;
    e.talk.duration_ms = UINT32_MAX;
    e.talk.replies = UINT16_MAX;
    char line[NB_TALK_LOG_LINE_MAX];
    const size_t n = nb_talk_log_format(&e, line, sizeof(line));
    NB_CHECK(n > 0 && n == strlen(line));
    NB_CHECK(line[n - 1] == '\n');
    e.kind = NB_TALK_LOG_BOOT;
    e.reason = "a reason far longer than any reset reason name the board would ever give";
    NB_CHECK(nb_talk_log_format(&e, line, sizeof(line)) == strlen(line));
    NB_CHECK(line[strlen(line) - 1] == '\n');
}

static void test_small_buffer_is_refused(void) {
    nb_talk_log_entry_t e = {0};
    char line[16];
    NB_CHECK_EQ_INT(0, (int)nb_talk_log_format(&e, line, sizeof(line)));
}

int main(void) {
    NB_RUN(test_wake_line_with_the_time);
    NB_RUN(test_start_and_end_say_the_origin);
    NB_RUN(test_boot_and_ignored_wake);
    NB_RUN(test_dates_across_years);
    NB_RUN(test_longest_line_fits);
    NB_RUN(test_small_buffer_is_refused);
    NB_TEST_MAIN_END();
}
