#include <string.h>

#include "nb_talk_log.h"
#include "nb_test.h"

static void format(const nb_talk_log_entry_t *e, char *out) {
    NB_CHECK(nb_talk_log_format(e, out, NB_TALK_LOG_LINE_MAX) > 0);
}

static void test_wake_line_with_the_time_and_context(void) {
    nb_talk_log_entry_t e = {0};
    e.kind = NB_TALK_LOG_WAKE;
    e.wall_known = true;
    e.wall_s = 1795389245;  // 2026-11-22 23:14:05
    e.uptime_ms = 612400;
    e.score = 241;
    e.level_pct = 38;
    e.during = NB_TALK_REST;
    char line[NB_TALK_LOG_LINE_MAX];
    format(&e, line);
    NB_CHECK_EQ_STR("2026-11-22 23:14:05  up     612 s  wake     score 241/255, mic 38%, while rest\n",
                    line);
    e.kind = NB_TALK_LOG_WAKE_IGNORED;
    e.during = NB_TALK_SPEAKING;
    format(&e, line);
    NB_CHECK(strstr(line, "ignored  score 241/255, mic 38%, while speaking: the robot's own voice\n") !=
             NULL);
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

static void test_each_evidence_line(void) {
    nb_talk_log_entry_t e = {0};
    char line[NB_TALK_LOG_LINE_MAX];
    e.kind = NB_TALK_LOG_BOOT;
    nb_talk_log_set_text(&e, "task watchdog");
    format(&e, line);
    NB_CHECK(strstr(line, "boot     reset: task watchdog\n") != NULL);
    e.kind = NB_TALK_LOG_BUTTON;
    e.press_ms = 105;
    e.during = NB_TALK_REST;
    format(&e, line);
    NB_CHECK(strstr(line, "button   click 105 ms, while rest\n") != NULL);
    e.kind = NB_TALK_LOG_REMINDER;
    nb_talk_log_set_text(&e, "tomar remédio");
    format(&e, line);
    NB_CHECK(strstr(line, "reminder \"tomar remédio\"\n") != NULL);
    e.kind = NB_TALK_LOG_HEARD;
    nb_talk_log_set_text(&e, "que horas são");
    format(&e, line);
    NB_CHECK(strstr(line, "heard    \"que horas são\"\n") != NULL);
    e.kind = NB_TALK_LOG_SAID;
    nb_talk_log_set_text(&e, "São onze.");
    format(&e, line);
    NB_CHECK(strstr(line, "said     \"São onze.\"\n") != NULL);
    e.kind = NB_TALK_LOG_CLOSE;
    nb_talk_log_set_text(&e, "no voice for 15 s");
    format(&e, line);
    NB_CHECK(strstr(line, "close    no voice for 15 s\n") != NULL);
    e.kind = NB_TALK_LOG_SYSTEM;
    nb_talk_log_set_text(&e, "Servidor indisponível");
    format(&e, line);
    NB_CHECK(strstr(line, "system   \"Servidor indisponível\"\n") != NULL);
}

static void test_text_stays_one_line_and_whole_characters(void) {
    nb_talk_log_entry_t e = {0};
    nb_talk_log_set_text(&e, "linha um\nlinha\tdois");
    NB_CHECK_EQ_STR("linha um linha dois", e.text);
    // 78 ASCII bytes then a two-byte "ã": the cut falls inside it and backs off.
    char text[200];
    memset(text, 'a', 78);
    strcpy(text + 78, "\xc3\xa3 e mais");
    nb_talk_log_set_text(&e, text);
    NB_CHECK_EQ_INT(78, (int)strlen(e.text));
    nb_talk_log_set_text(&e, NULL);
    NB_CHECK_EQ_STR("", e.text);
}

static void test_dates_across_years(void) {
    nb_talk_log_entry_t e = {0};
    e.kind = NB_TALK_LOG_BUTTON;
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

static void test_longest_lines_fit(void) {
    char longest[200];
    memset(longest, 'x', sizeof(longest) - 1);
    longest[sizeof(longest) - 1] = '\0';
    const nb_talk_log_kind_t kinds[] = {NB_TALK_LOG_BOOT,   NB_TALK_LOG_WAKE_IGNORED,
                                        NB_TALK_LOG_BUTTON, NB_TALK_LOG_HEARD,
                                        NB_TALK_LOG_SYSTEM, NB_TALK_LOG_END};
    for (unsigned i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++) {
        nb_talk_log_entry_t e = {0};
        e.kind = kinds[i];
        e.wall_known = true;
        e.wall_s = 4102444800;
        e.uptime_ms = UINT32_MAX;
        e.score = 255;
        e.level_pct = 100;
        e.during = NB_TALK_CONNECTING;
        e.press_ms = UINT32_MAX;
        e.talk.from = NB_TALK_FROM_UNMARKED;
        e.talk.duration_ms = UINT32_MAX;
        e.talk.replies = UINT16_MAX;
        nb_talk_log_set_text(&e, longest);
        char line[NB_TALK_LOG_LINE_MAX];
        const size_t n = nb_talk_log_format(&e, line, sizeof(line));
        NB_CHECK(n > 0 && n == strlen(line));
        NB_CHECK(line[n - 1] == '\n');
        NB_CHECK(strchr(line, '\n') == line + n - 1);
    }
}

static void test_small_buffer_is_refused(void) {
    nb_talk_log_entry_t e = {0};
    char line[16];
    NB_CHECK_EQ_INT(0, (int)nb_talk_log_format(&e, line, sizeof(line)));
}

int main(void) {
    NB_RUN(test_wake_line_with_the_time_and_context);
    NB_RUN(test_start_and_end_say_the_origin);
    NB_RUN(test_each_evidence_line);
    NB_RUN(test_text_stays_one_line_and_whole_characters);
    NB_RUN(test_dates_across_years);
    NB_RUN(test_longest_lines_fit);
    NB_RUN(test_small_buffer_is_refused);
    NB_TEST_MAIN_END();
}
