#ifndef NB3_TOUCH_MODIFIER_H
#define NB3_TOUCH_MODIFIER_H

#include <functional>

#include <driver/touch_sens.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "behavior/arc_modifier.h"
#include "behavior/behavior_modifier.h"
#include "behavior/expression_arbiter.h"
#include "behavior/head_behavior.h"
#include "behavior/mood_modifier.h"
#include "core/nb_touch.h"
#include "memory/memory_service.h"

// Body touch. Its task is the only owner of the touch peripheral: it samples
// the pad, runs nb_touch and turns taps and petting into face proposals and
// mood stimuli (petting keeps warming the mood in pulses while it lasts).
// A petting session, once over, becomes an episode of the memory. Taps and
// petting also feed the arcs (sulking after quick taps, making up) and the
// head (a nod for a tap, leaning in while petted).
class TouchModifier {
public:
    TouchModifier(int channel, ExpressionArbiter& arbiter, MoodModifier& mood,
                  BehaviorModifier& behavior, MemoryService& memory, ArcModifier& arcs,
                  HeadBehavior& head);
    ~TouchModifier();

    TouchModifier(const TouchModifier&) = delete;
    TouchModifier& operator=(const TouchModifier&) = delete;

    // Told on every touch (tap or the start of petting), from the touch task,
    // before the face reacts. Set once, right after construction.
    void SetTouchListener(std::function<void()> listener) { touch_listener_ = std::move(listener); }

private:
    static void TaskEntry(void* arg);
    void Run();
    void OnEvent(nb_touch_event_t event);

    ExpressionArbiter& arbiter_;
    MoodModifier& mood_;
    BehaviorModifier& behavior_;
    MemoryService& memory_;
    ArcModifier& arcs_;
    HeadBehavior& head_;
    uint32_t last_pet_pulse_ms_ = 0;
    uint32_t pet_start_ms_ = 0;
    touch_sensor_handle_t sensor_ = nullptr;
    std::function<void()> touch_listener_;
    touch_channel_handle_t channel_ = nullptr;
    TaskHandle_t task_ = nullptr;
    nb_touch_t touch_;
};

#endif  // NB3_TOUCH_MODIFIER_H
