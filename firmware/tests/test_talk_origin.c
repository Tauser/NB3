#include "nb_talk_origin.h"
#include "nb_test.h"

#define WINDOW 2000

static void test_connecting_without_mark_is_unmarked(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    nb_talk_event_t e = nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 1000);
    NB_CHECK_EQ_INT(NB_TALK_EVENT_START, e.kind);
    NB_CHECK_EQ_INT(NB_TALK_FROM_UNMARKED, e.from);
    NB_CHECK_EQ_INT(NB_TALK_CONNECTING, e.entered);
}

static void test_wake_mark_names_the_start(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    nb_talk_origin_mark(&t, NB_TALK_FROM_WAKE, 1000);
    nb_talk_event_t e = nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 1150);
    NB_CHECK_EQ_INT(NB_TALK_FROM_WAKE, e.from);
}

static void test_button_mark_names_the_start(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    nb_talk_origin_mark(&t, NB_TALK_FROM_BUTTON, 1000);
    nb_talk_event_t e = nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 1020);
    NB_CHECK_EQ_INT(NB_TALK_FROM_BUTTON, e.from);
}

static void test_reminder_mark_names_the_start(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    nb_talk_origin_mark(&t, NB_TALK_FROM_REMINDER, 5000);
    nb_talk_event_t e = nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 5000 + WINDOW);
    NB_CHECK_EQ_INT(NB_TALK_FROM_REMINDER, e.from);
}

static void test_stale_mark_is_ignored(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    nb_talk_origin_mark(&t, NB_TALK_FROM_BUTTON, 1000);
    nb_talk_event_t e = nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 1000 + WINDOW + 1);
    NB_CHECK_EQ_INT(NB_TALK_FROM_UNMARKED, e.from);
}

static void test_mark_is_used_once(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    nb_talk_origin_mark(&t, NB_TALK_FROM_BUTTON, 1000);
    nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 1010);
    nb_talk_origin_on_phase(&t, NB_TALK_REST, 1500);
    nb_talk_event_t e = nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 1600);
    NB_CHECK_EQ_INT(NB_TALK_FROM_UNMARKED, e.from);
}

static void test_mark_inside_conversation_is_dropped(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 1000);
    nb_talk_origin_on_phase(&t, NB_TALK_SPEAKING, 2000);
    nb_talk_origin_mark(&t, NB_TALK_FROM_BUTTON, 2500);  // BOOT to interrupt
    nb_talk_origin_on_phase(&t, NB_TALK_REST, 2600);
    nb_talk_event_t e = nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 2700);
    NB_CHECK_EQ_INT(NB_TALK_FROM_UNMARKED, e.from);
}

static void test_skipping_connecting_is_server(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    nb_talk_event_t e = nb_talk_origin_on_phase(&t, NB_TALK_SPEAKING, 1000);
    NB_CHECK_EQ_INT(NB_TALK_FROM_SERVER, e.from);
    NB_CHECK_EQ_INT(NB_TALK_SPEAKING, e.entered);

    nb_talk_origin_on_phase(&t, NB_TALK_REST, 2000);
    e = nb_talk_origin_on_phase(&t, NB_TALK_NOTIFYING, 3000);
    NB_CHECK_EQ_INT(NB_TALK_FROM_SERVER, e.from);
}

static void test_end_counts_replies_and_time(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 1000);
    nb_talk_origin_on_phase(&t, NB_TALK_LISTENING, 1500);
    nb_talk_origin_on_phase(&t, NB_TALK_LISTENING, 1600);  // repeat, no event
    nb_talk_origin_on_phase(&t, NB_TALK_SPEAKING, 3000);
    nb_talk_origin_on_phase(&t, NB_TALK_LISTENING, 6000);
    nb_talk_origin_on_phase(&t, NB_TALK_SPEAKING, 9000);
    nb_talk_origin_on_phase(&t, NB_TALK_LISTENING, 12000);
    nb_talk_event_t e = nb_talk_origin_on_phase(&t, NB_TALK_REST, 41000);
    NB_CHECK_EQ_INT(NB_TALK_EVENT_END, e.kind);
    NB_CHECK_EQ_INT(NB_TALK_FROM_UNMARKED, e.from);
    NB_CHECK_EQ_INT(40000, e.duration_ms);
    NB_CHECK_EQ_INT(2, e.replies);
}

static void test_failed_connect_ends_without_replies(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 1000);
    nb_talk_event_t e = nb_talk_origin_on_phase(&t, NB_TALK_REST, 4000);
    NB_CHECK_EQ_INT(NB_TALK_EVENT_END, e.kind);
    NB_CHECK_EQ_INT(0, e.replies);
}

static void test_repeated_rest_is_quiet(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    NB_CHECK_EQ_INT(NB_TALK_EVENT_NONE, nb_talk_origin_on_phase(&t, NB_TALK_REST, 0).kind);
    NB_CHECK_EQ_INT(NB_TALK_EVENT_NONE, nb_talk_origin_on_phase(&t, NB_TALK_REST, 100).kind);
}

static void test_clock_wraparound(void) {
    nb_talk_origin_t t;
    nb_talk_origin_init(&t, WINDOW);
    nb_talk_origin_mark(&t, NB_TALK_FROM_BUTTON, 0xFFFFFF00u);
    nb_talk_event_t e = nb_talk_origin_on_phase(&t, NB_TALK_CONNECTING, 0x100u);
    NB_CHECK_EQ_INT(NB_TALK_FROM_BUTTON, e.from);
    e = nb_talk_origin_on_phase(&t, NB_TALK_REST, 0x300u);
    NB_CHECK_EQ_INT(0x200, e.duration_ms);
}

static void test_names(void) {
    NB_CHECK_EQ_STR("wake", nb_talk_from_name(NB_TALK_FROM_WAKE));
    NB_CHECK_EQ_STR("server", nb_talk_from_name(NB_TALK_FROM_SERVER));
    NB_CHECK_EQ_STR("unmarked", nb_talk_from_name(NB_TALK_FROM_UNMARKED));
    NB_CHECK_EQ_STR("notifying", nb_talk_phase_name(NB_TALK_NOTIFYING));
}

int main(void) {
    NB_RUN(test_connecting_without_mark_is_unmarked);
    NB_RUN(test_wake_mark_names_the_start);
    NB_RUN(test_button_mark_names_the_start);
    NB_RUN(test_reminder_mark_names_the_start);
    NB_RUN(test_stale_mark_is_ignored);
    NB_RUN(test_mark_is_used_once);
    NB_RUN(test_mark_inside_conversation_is_dropped);
    NB_RUN(test_skipping_connecting_is_server);
    NB_RUN(test_end_counts_replies_and_time);
    NB_RUN(test_failed_connect_ends_without_replies);
    NB_RUN(test_repeated_rest_is_quiet);
    NB_RUN(test_clock_wraparound);
    NB_RUN(test_names);
    NB_TEST_MAIN_END();
}
