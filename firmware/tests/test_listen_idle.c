#include "nb_listen_idle.h"
#include "nb_test.h"

#define TIMEOUT 15000

static void test_quiet_listening_fires_once(void) {
    nb_listen_idle_t t;
    nb_listen_idle_init(&t, TIMEOUT);
    nb_listen_idle_report(&t, true, false, 1000);
    NB_CHECK(!nb_listen_idle_due(&t, 1000 + TIMEOUT - 1));
    NB_CHECK(nb_listen_idle_due(&t, 1000 + TIMEOUT));
    NB_CHECK(!nb_listen_idle_due(&t, 1000 + TIMEOUT + 5000));
}

static void test_repeated_report_does_not_restart(void) {
    nb_listen_idle_t t;
    nb_listen_idle_init(&t, TIMEOUT);
    nb_listen_idle_report(&t, true, false, 1000);
    nb_listen_idle_report(&t, true, false, 9000);
    NB_CHECK(nb_listen_idle_due(&t, 1000 + TIMEOUT));
}

static void test_voice_holds_it_open(void) {
    nb_listen_idle_t t;
    nb_listen_idle_init(&t, TIMEOUT);
    nb_listen_idle_report(&t, true, false, 0);
    nb_listen_idle_report(&t, true, true, 10000);
    NB_CHECK(!nb_listen_idle_due(&t, 60000));  // talking for a long time
    nb_listen_idle_report(&t, true, false, 60000);
    NB_CHECK(!nb_listen_idle_due(&t, 60000 + TIMEOUT - 1));  // waiting for the reply
    NB_CHECK(nb_listen_idle_due(&t, 60000 + TIMEOUT));
}

static void test_not_listening_never_fires(void) {
    nb_listen_idle_t t;
    nb_listen_idle_init(&t, TIMEOUT);
    NB_CHECK(!nb_listen_idle_due(&t, 100000));
    nb_listen_idle_report(&t, true, false, 0);
    nb_listen_idle_report(&t, false, false, 5000);  // the reply started
    NB_CHECK(!nb_listen_idle_due(&t, 100000));
}

static void test_new_listening_turn_restarts(void) {
    nb_listen_idle_t t;
    nb_listen_idle_init(&t, TIMEOUT);
    nb_listen_idle_report(&t, true, false, 0);
    NB_CHECK(nb_listen_idle_due(&t, TIMEOUT));
    nb_listen_idle_report(&t, false, false, TIMEOUT + 100);
    nb_listen_idle_report(&t, true, false, 40000);
    NB_CHECK(!nb_listen_idle_due(&t, 40000 + TIMEOUT - 1));
    NB_CHECK(nb_listen_idle_due(&t, 40000 + TIMEOUT));
}

static void test_zero_timeout_is_off(void) {
    nb_listen_idle_t t;
    nb_listen_idle_init(&t, 0);
    nb_listen_idle_report(&t, true, false, 0);
    NB_CHECK(!nb_listen_idle_due(&t, 1000000));
}

static void test_clock_wraparound(void) {
    nb_listen_idle_t t;
    nb_listen_idle_init(&t, TIMEOUT);
    nb_listen_idle_report(&t, true, false, 0xFFFFF000u);
    NB_CHECK(!nb_listen_idle_due(&t, 0x1000u));
    NB_CHECK(nb_listen_idle_due(&t, 0xFFFFF000u + TIMEOUT));
}

int main(void) {
    NB_RUN(test_quiet_listening_fires_once);
    NB_RUN(test_repeated_report_does_not_restart);
    NB_RUN(test_voice_holds_it_open);
    NB_RUN(test_not_listening_never_fires);
    NB_RUN(test_new_listening_turn_restarts);
    NB_RUN(test_zero_timeout_is_off);
    NB_RUN(test_clock_wraparound);
    NB_TEST_MAIN_END();
}
