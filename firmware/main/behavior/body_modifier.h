#ifndef NB3_BODY_MODIFIER_H
#define NB3_BODY_MODIFIER_H

#include "behavior/behavior_modifier.h"
#include "behavior/expression_arbiter.h"
#include "core/nb_imu.h"

// Turns the base IMU's events into behavior (core/nb_body): lying down
// sleeps, lifting or standing up wakes, a shake or a drop shows as a short
// reflex on the face. Called from the IMU task.
class BodyModifier {
public:
    BodyModifier(ExpressionArbiter& arbiter, BehaviorModifier& behavior)
        : arbiter_(arbiter), behavior_(behavior) {}

    BodyModifier(const BodyModifier&) = delete;
    BodyModifier& operator=(const BodyModifier&) = delete;

    void OnImu(nb_imu_event_t event, bool lying);

private:
    ExpressionArbiter& arbiter_;
    BehaviorModifier& behavior_;
};

#endif  // NB3_BODY_MODIFIER_H
