#include "nb_body.h"

static nb_body_action_t show(nb_expression_t expression, uint32_t ttl_ms) {
    nb_body_action_t a = {false, false, true, expression, ttl_ms};
    return a;
}

nb_body_action_t nb_body_react(nb_imu_event_t event, bool lying, bool sleeping) {
    nb_body_action_t a = {false, false, false, NB_EXPR_NEUTRAL, 0};
    switch (event) {
        case NB_IMU_PICKED_UP:
            // Lifted out of sleep it startles; awake, it wonders what's up.
            a = show(sleeping ? NB_EXPR_SURPRISED : NB_EXPR_CURIOUS, NB_BODY_PICKUP_MS);
            a.wake = true;
            break;
        case NB_IMU_LAID_DOWN:
            a.sleep = true;
            break;
        case NB_IMU_PUT_DOWN:
            // Lifted and laid back on its side: the posture never left lying,
            // so this is the only event that says so.
            a.sleep = lying;
            break;
        case NB_IMU_STOOD_UP:
            a.wake = true;
            break;
        case NB_IMU_SHAKEN:
            a = show(NB_EXPR_DIZZY, NB_BODY_DIZZY_MS);
            a.wake = true;
            break;
        case NB_IMU_FREE_FALL:
            a = show(NB_EXPR_SURPRISED, NB_BODY_FALL_MS);
            a.wake = true;
            break;
        default:
            break;
    }
    return a;
}
