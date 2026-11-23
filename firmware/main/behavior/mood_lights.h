#ifndef NB3_MOOD_LIGHTS_H
#define NB3_MOOD_LIGHTS_H

#include <driver/gpio.h>
#include <mutex>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_timer.h>
#include <led_strip.h>

#include "behavior/expression_arbiter.h"
#include "face/audio_levels.h"
#include "face/boot_ears.h"
#include "core/nb_conv_led.h"
#include "core/nb_led_anim.h"
#include "core/nb_led_settings.h"
#include "core/nb_mood.h"

// Head LEDs, two on each side, that follow the face. Its task is the only
// owner of the strip: every few milliseconds it reads the arbiter's winning
// expression and the conversation state and renders a frame with
// nb_led_anim (mood shimmer, listening glow that swells with the user's
// voice, thinking glide, speech that follows the robot's voice, a hue spin
// when dizzy). While the boot screen plays, `boot_ears` sets the levels
// instead, in the name's ice turning to the mood's colour.
class MoodLights {
public:
    MoodLights(gpio_num_t gpio, uint32_t count, uint8_t max_brightness,
               ExpressionArbiter& arbiter, const AudioLevels& levels,
               const BootEars* boot_ears = nullptr);
    ~MoodLights();

    MoodLights(const MoodLights&) = delete;
    MoodLights& operator=(const MoodLights&) = delete;

    // Any task. The owner's choices (web panel): on or off, brightness within the
    // ceiling of nb_led_settings, a fixed color or the mood's. Kept across restarts.
    nb_led_settings_t Settings();
    void Apply(const nb_led_settings_t& settings);

private:
    static void TaskEntry(void* arg);
    void Run();

    ExpressionArbiter& arbiter_;
    const AudioLevels& levels_;
    const BootEars* boot_ears_;
    led_strip_handle_t strip_ = nullptr;
    esp_timer_handle_t frame_timer_ = nullptr;
    uint32_t count_;
    TaskHandle_t task_ = nullptr;
    nb_mood_t mood_;
    nb_conv_led_t conversation_;
    nb_led_anim_t anim_;
    std::mutex settings_mutex_;
    nb_led_settings_t settings_;  // under settings_mutex_
};

#endif  // NB3_MOOD_LIGHTS_H
