#include "nb_body.h"
#include "nb_test.h"

static void test_lying_down_sleeps(void) {
    nb_body_action_t a = nb_body_react(NB_IMU_LAID_DOWN, true, false);
    NB_CHECK(a.sleep);
    NB_CHECK(!a.wake);
    NB_CHECK(!a.show);
}

static void test_standing_up_wakes(void) {
    nb_body_action_t a = nb_body_react(NB_IMU_STOOD_UP, false, true);
    NB_CHECK(a.wake);
    NB_CHECK(!a.sleep);
}

static void test_pick_up_wakes_and_startles_a_sleeper(void) {
    nb_body_action_t a = nb_body_react(NB_IMU_PICKED_UP, true, true);
    NB_CHECK(a.wake);
    NB_CHECK(a.show);
    NB_CHECK_EQ_INT(NB_EXPR_SURPRISED, a.expression);
    NB_CHECK_EQ_INT(NB_BODY_PICKUP_MS, a.ttl_ms);
}

static void test_pick_up_awake_is_curious(void) {
    nb_body_action_t a = nb_body_react(NB_IMU_PICKED_UP, false, false);
    NB_CHECK_EQ_INT(NB_EXPR_CURIOUS, a.expression);
}

static void test_put_back_on_its_side_sleeps_again(void) {
    NB_CHECK(nb_body_react(NB_IMU_PUT_DOWN, true, false).sleep);
    nb_body_action_t upright = nb_body_react(NB_IMU_PUT_DOWN, false, false);
    NB_CHECK(!upright.sleep);
    NB_CHECK(!upright.wake);
    NB_CHECK(!upright.show);
}

static void test_shake_is_dizzy(void) {
    nb_body_action_t a = nb_body_react(NB_IMU_SHAKEN, false, true);
    NB_CHECK(a.wake);
    NB_CHECK_EQ_INT(NB_EXPR_DIZZY, a.expression);
    NB_CHECK_EQ_INT(NB_BODY_DIZZY_MS, a.ttl_ms);
}

static void test_fall_is_a_fright(void) {
    nb_body_action_t a = nb_body_react(NB_IMU_FREE_FALL, false, false);
    NB_CHECK(a.wake);
    NB_CHECK_EQ_INT(NB_EXPR_SURPRISED, a.expression);
}

static void test_none_does_nothing(void) {
    nb_body_action_t a = nb_body_react(NB_IMU_NONE, true, true);
    NB_CHECK(!a.wake && !a.sleep && !a.show);
}

int main(void) {
    test_lying_down_sleeps();
    test_standing_up_wakes();
    test_pick_up_wakes_and_startles_a_sleeper();
    test_pick_up_awake_is_curious();
    test_put_back_on_its_side_sleeps_again();
    test_shake_is_dizzy();
    test_fall_is_a_fright();
    test_none_does_nothing();
    NB_TEST_MAIN_END();
}
