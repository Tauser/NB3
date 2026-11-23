#ifndef NB_LED_ANIM_H
#define NB_LED_ANIM_H

#include <stdbool.h>
#include <stdint.h>

#include "nb_mood.h"

#ifdef __cplusplus
extern "C" {
#endif

// Frame renderer for the four head LEDs, two on each side ("ears"). Output is
// in logical order: left a, left b, right a, right b; the two sides always
// mirror each other, so the face reads symmetric from the front.
//
// The owner's brightness sits near 6/255, where a fade has only a handful of
// steps. Frames are computed in float and quantized with per-channel error
// diffusion, so a fast frame rate (a few ms) turns the fractions into smooth
// fades instead of visible steps. That only holds while a channel asks for a
// good part of a step: far below one step the pulses come so seldom (tens of
// ms apart at a 4 ms frame) that the eye sees them blink, each channel at its
// own rate, so the color jumps too. Below NB_LED_ANIM_DARK_ON a dark channel
// stays dark, and a lit one goes dark below NB_LED_ANIM_DARK_OFF; the gap
// keeps a level that hovers on the edge from blinking in and out. Mode
// changes crossfade.

#define NB_LED_ANIM_LEDS 4
#define NB_LED_ANIM_FADE_MS 400u   // crossfade between modes
#define NB_LED_ANIM_INTRO_MS 1400u // fill at power-up
#define NB_LED_ANIM_DARK_ON 0.40f  // of a step: a dark channel lights from here
#define NB_LED_ANIM_DARK_OFF 0.30f // of a step: a lit channel goes dark below

typedef enum {
    NB_LED_MODE_MOOD = 0,  // at rest: the mood color, a slow shimmer between a and b
    NB_LED_MODE_LISTEN,    // attentive glow that swells with the user's voice
    NB_LED_MODE_THINK,     // a soft light gliding a -> b -> a on both sides
    NB_LED_MODE_SPEAK,     // follows the robot's voice; b trails a like an echo
    NB_LED_MODE_SPIN,      // dizzy: hues turning around the head
    NB_LED_MODE_LEVELS,    // set from outside (nb_led_anim_render_levels): the boot screen
    NB_LED_MODE_COUNT
} nb_led_mode_t;

typedef struct {
    float r, g, b;  // 0..255
} nb_rgbf_t;

typedef struct {
    nb_led_mode_t mode;
    uint32_t mode_since_ms;
    nb_rgbf_t from[NB_LED_ANIM_LEDS];  // frame at the last mode change
    nb_rgbf_t last[NB_LED_ANIM_LEDS];  // latest frame, before the master scale
    float env_fast;  // voice envelope, quick release
    float env_slow;  // voice envelope, the trailing echo
    float err[NB_LED_ANIM_LEDS][3];
    bool lit[NB_LED_ANIM_LEDS][3];  // channel is dithering, not held dark
    uint32_t start_ms;
    uint32_t last_ms;
    bool intro;  // power-up fill still running
} nb_led_anim_t;

void nb_led_anim_init(nb_led_anim_t *anim, uint32_t now_ms, bool intro);

// Renders one frame. color: the base color at full scale (for MOOD it already
// carries the mood's breathing). voice: 0..1, the user's voice while
// listening and the robot's while speaking. master: 0..1, the owner's
// brightness; 0 is black. out: NB_LED_ANIM_LEDS pixels in logical order.
void nb_led_anim_render(nb_led_anim_t *anim, nb_led_mode_t mode, nb_rgbf_t color, float voice,
                        float master, uint32_t now_ms, nb_rgb_t *out);

// Renders one frame whose levels someone else animates (the boot screen's
// ears): `color` at `level_a` on both upper LEDs and `level_b` on both lower
// ones, 0..1, linear. No crossfade into it and no power-up fill, since the
// levels already start dark; the next nb_led_anim_render crossfades out of it.
void nb_led_anim_render_levels(nb_led_anim_t *anim, nb_rgbf_t color, float level_a, float level_b,
                               float master, uint32_t now_ms, nb_rgb_t *out);

#ifdef __cplusplus
}
#endif

#endif  // NB_LED_ANIM_H
