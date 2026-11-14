#include "behavior/body_modifier.h"

#include <esp_log.h>

#include "core/nb_body.h"

#define TAG "Body"

void BodyModifier::OnImu(nb_imu_event_t event, bool lying) {
    const nb_behavior_state_t before = behavior_.State();
    const nb_body_action_t action =
        nb_body_react(event, lying, before == NB_BEHAVIOR_SLEEPING);
    if (action.show) {
        // A reflex: short, and dropped when the device returns to IDLE.
        nb_proposal_t face = {action.expression, priority::kReflex, action.ttl_ms, true};
        arbiter_.Propose(NB_SOURCE_REFLEX, face);
    }
    if (action.wake) {
        behavior_.Wake();
    }
    if (action.sleep) {
        behavior_.Sleep();  // only from rest: a conversation goes on
    }
    const nb_behavior_state_t after = behavior_.State();
    if (after != before) {
        ESP_LOGI(TAG, "%s: %s -> %s", nb_imu_event_name(event), nb_behavior_state_name(before),
                 nb_behavior_state_name(after));
    }
}
