#ifndef NB_BODY_H
#define NB_BODY_H

#include <stdbool.h>
#include <stdint.h>

#include "nb_expression.h"
#include "nb_imu.h"

#ifdef __cplusplus
extern "C" {
#endif

// What the robot does when its body is handled (nb_imu events). Lying down
// puts it to sleep and lifting or standing it up wakes it; a shake or a drop
// shows on the face. Sleeping itself is the behavioral state's decision: it
// only happens from rest, so a conversation is never cut by lying down.

#define NB_BODY_PICKUP_MS 1500u
#define NB_BODY_DIZZY_MS 2500u
#define NB_BODY_FALL_MS 1500u

typedef struct {
    bool wake;
    bool sleep;
    bool show;                   // propose `expression` for `ttl_ms`
    nb_expression_t expression;
    uint32_t ttl_ms;
} nb_body_action_t;

// `lying` is the posture after the event (nb_imu_is_lying), `sleeping`
// whether the robot was asleep when it happened.
nb_body_action_t nb_body_react(nb_imu_event_t event, bool lying, bool sleeping);

#ifdef __cplusplus
}
#endif

#endif  // NB_BODY_H
