#include <math.h>
#include <stdlib.h>

#include "nb_led_anim.h"
#include "nb_test.h"

#define FRAME_MS 4u

static const nb_rgbf_t kWhite = {255.0f, 255.0f, 255.0f};
static const nb_rgbf_t kRed = {255.0f, 0.0f, 0.0f};

static void run(nb_led_anim_t *a, nb_led_mode_t mode, nb_rgbf_t c, float voice, float master,
                uint32_t *now, int frames, nb_rgb_t out[NB_LED_ANIM_LEDS]) {
    for (int i = 0; i < frames; i++) {
        nb_led_anim_render(a, mode, c, voice, master, *now, out);
        *now += FRAME_MS;
    }
}

static void test_dither_keeps_the_average(void) {
    nb_led_anim_t a;
    uint32_t now = 1000;
    nb_led_anim_init(&a, now, false);
    nb_rgb_t out[NB_LED_ANIM_LEDS];
    // Speaking with no voice: a steady level, a = b = floor^2.
    const float master = 6.0f / 255.0f;
    run(&a, NB_LED_MODE_SPEAK, kRed, 0.0f, master, &now, 200, out);
    long sum = 0;
    const int n = 2000;
    for (int i = 0; i < n; i++) {
        nb_led_anim_render(&a, NB_LED_MODE_SPEAK, kRed, 0.0f, master, now, out);
        now += FRAME_MS;
        sum += out[0].r;
    }
    const float want = 255.0f * 0.35f * 0.35f * master;  // ~0.74 of a step
    NB_CHECK(fabsf((float)sum / n - want) < 0.02f);
    NB_CHECK_EQ_INT(0, out[0].g);
}

static void test_master_zero_is_black(void) {
    nb_led_anim_t a;
    uint32_t now = 0;
    nb_led_anim_init(&a, now, false);
    nb_rgb_t out[NB_LED_ANIM_LEDS];
    int lit = 0;
    for (int i = 0; i < 300; i++) {
        nb_led_anim_render(&a, NB_LED_MODE_SPIN, kWhite, 1.0f, 0.0f, now, out);
        now += FRAME_MS;
        for (int k = 0; k < NB_LED_ANIM_LEDS; k++) lit += out[k].r + out[k].g + out[k].b;
    }
    NB_CHECK_EQ_INT(0, lit);
}

static void test_sides_mirror(void) {
    const nb_led_mode_t modes[] = {NB_LED_MODE_MOOD, NB_LED_MODE_LISTEN, NB_LED_MODE_THINK,
                                   NB_LED_MODE_SPEAK};
    for (unsigned m = 0; m < sizeof(modes) / sizeof(modes[0]); m++) {
        nb_led_anim_t a;
        uint32_t now = 0;
        nb_led_anim_init(&a, now, false);
        nb_rgb_t out[NB_LED_ANIM_LEDS];
        for (int i = 0; i < 400; i++) {
            nb_led_anim_render(&a, modes[m], kWhite, (i % 50) / 50.0f, 0.3f, now, out);
            now += FRAME_MS;
            NB_CHECK_EQ_INT(out[0].r, out[2].r);
            NB_CHECK_EQ_INT(out[1].b, out[3].b);
        }
    }
}

static void test_think_glides_between_a_and_b(void) {
    nb_led_anim_t a;
    nb_led_anim_init(&a, 0, false);
    nb_rgb_t out[NB_LED_ANIM_LEDS];
    // Past the crossfade, at the start of a period the light sits on a ...
    uint32_t now = 1300 * 3;
    nb_led_anim_render(&a, NB_LED_MODE_THINK, kWhite, 0.0f, 1.0f, 0, out);
    nb_led_anim_render(&a, NB_LED_MODE_THINK, kWhite, 0.0f, 1.0f, now, out);
    NB_CHECK(out[0].r > 3 * out[1].r);
    // ... and half a period later on b.
    nb_led_anim_render(&a, NB_LED_MODE_THINK, kWhite, 0.0f, 1.0f, now + 650, out);
    NB_CHECK(out[1].r > 3 * out[0].r);
}

static void test_speak_b_trails_a(void) {
    nb_led_anim_t a;
    uint32_t now = 0;
    nb_led_anim_init(&a, now, false);
    nb_rgb_t out[NB_LED_ANIM_LEDS];
    run(&a, NB_LED_MODE_SPEAK, kWhite, 0.0f, 1.0f, &now, 150, out);
    const int quiet = out[0].r;
    run(&a, NB_LED_MODE_SPEAK, kWhite, 1.0f, 1.0f, &now, 50, out);  // a word
    NB_CHECK(out[0].r > quiet + 150);
    run(&a, NB_LED_MODE_SPEAK, kWhite, 0.0f, 1.0f, &now, 40, out);  // 160 ms of pause
    NB_CHECK(out[1].r > out[0].r + 20);  // the echo lingers on b
}

static void test_listen_swells_with_voice(void) {
    nb_led_anim_t a;
    uint32_t now = 0;
    nb_led_anim_init(&a, now, false);
    nb_rgb_t quiet[NB_LED_ANIM_LEDS], loud[NB_LED_ANIM_LEDS];
    run(&a, NB_LED_MODE_LISTEN, kWhite, 0.0f, 1.0f, &now, 200, quiet);
    // Same point of the slow wave, with a voice.
    nb_led_anim_t b;
    uint32_t now_b = 0;
    nb_led_anim_init(&b, now_b, false);
    run(&b, NB_LED_MODE_LISTEN, kWhite, 1.0f, 1.0f, &now_b, 200, loud);
    NB_CHECK(loud[0].r > quiet[0].r + 60);
}

static void test_mode_change_crossfades(void) {
    nb_led_anim_t a;
    uint32_t now = 0;
    nb_led_anim_init(&a, now, false);
    nb_rgb_t out[NB_LED_ANIM_LEDS];
    run(&a, NB_LED_MODE_MOOD, kRed, 0.0f, 1.0f, &now, 300, out);
    const int red_before = out[0].r;
    nb_led_anim_render(&a, NB_LED_MODE_LISTEN, kWhite, 0.0f, 1.0f, now, out);
    // The first frame of the new mode is still the old one.
    NB_CHECK(abs(out[0].r - red_before) <= 2);
    NB_CHECK(out[0].g <= 2);
    now += NB_LED_ANIM_FADE_MS / 2;
    nb_led_anim_render(&a, NB_LED_MODE_LISTEN, kWhite, 0.0f, 1.0f, now, out);
    NB_CHECK(out[0].g > 20);  // halfway: white is coming in
    now += NB_LED_ANIM_FADE_MS;
    nb_led_anim_render(&a, NB_LED_MODE_LISTEN, kWhite, 0.0f, 1.0f, now, out);
    NB_CHECK(abs(out[0].r - out[0].g) <= 1);  // all white now
}

static void test_intro_fills_a_then_b(void) {
    nb_led_anim_t a;
    nb_led_anim_init(&a, 0, true);
    nb_rgb_t out[NB_LED_ANIM_LEDS];
    nb_led_anim_render(&a, NB_LED_MODE_MOOD, kWhite, 0.0f, 1.0f, 0, out);
    NB_CHECK(out[0].r <= 1 && out[1].r <= 1);
    nb_led_anim_render(&a, NB_LED_MODE_MOOD, kWhite, 0.0f, 1.0f, NB_LED_ANIM_INTRO_MS * 4 / 10,
                       out);
    NB_CHECK(out[0].r > out[1].r + 30);  // a opens first
    nb_led_anim_render(&a, NB_LED_MODE_MOOD, kWhite, 0.0f, 1.0f, NB_LED_ANIM_INTRO_MS + 10, out);
    NB_CHECK(!a.intro);
    NB_CHECK(out[1].r > 200);
}

static void test_spin_turns_hues_around(void) {
    nb_led_anim_t a;
    uint32_t now = 0;
    nb_led_anim_init(&a, now, false);
    nb_rgb_t out[NB_LED_ANIM_LEDS];
    run(&a, NB_LED_MODE_SPIN, kWhite, 0.0f, 1.0f, &now, 150, out);
    // Four LEDs a quarter turn apart: no two the same.
    for (int i = 0; i < NB_LED_ANIM_LEDS; i++) {
        for (int k = i + 1; k < NB_LED_ANIM_LEDS; k++) {
            NB_CHECK(out[i].r != out[k].r || out[i].g != out[k].g || out[i].b != out[k].b);
        }
    }
}

static void test_survives_clock_wrap(void) {
    nb_led_anim_t a;
    uint32_t now = 0xFFFFFF00u;
    nb_led_anim_init(&a, now, false);
    nb_rgb_t out[NB_LED_ANIM_LEDS];
    run(&a, NB_LED_MODE_THINK, kWhite, 0.0f, 0.5f, &now, 200, out);  // crosses zero
    NB_CHECK(out[0].r + out[1].r > 0);
}

// Speaking with no voice gives a steady a = b = 0.35^2 of the color: a red
// that asks for `steps` of a step on out[0].r at full master.
static nb_rgbf_t red_at(float steps) {
    nb_rgbf_t c = {steps / (0.35f * 0.35f), 0.0f, 0.0f};
    return c;
}

// Mean of out[0].r over n frames and the longest run of dark frames.
static float steady_red(nb_led_anim_t *a, float steps, uint32_t *now, int n, int *longest_dark) {
    nb_rgb_t out[NB_LED_ANIM_LEDS];
    long sum = 0;
    int dark = 0;
    *longest_dark = 0;
    for (int i = 0; i < n; i++) {
        nb_led_anim_render(a, NB_LED_MODE_SPEAK, red_at(steps), 0.0f, 1.0f, *now, out);
        *now += FRAME_MS;
        sum += out[0].r;
        dark = out[0].r == 0 ? dark + 1 : 0;
        if (dark > *longest_dark) *longest_dark = dark;
    }
    return (float)sum / n;
}

static void test_too_faint_to_dither_stays_dark(void) {
    // The trough of the sleepy breath at the owner's brightness: a tenth of
    // a step would be one pulse every 40 ms, a visible blink.
    nb_led_anim_t a;
    uint32_t now = 0;
    nb_led_anim_init(&a, now, false);
    int longest_dark;
    steady_red(&a, 0.10f, &now, 200, &longest_dark);  // past the crossfade
    NB_CHECK_EQ_INT(0, (int)(steady_red(&a, 0.10f, &now, 1000, &longest_dark) * 1000));
}

static void test_dark_edge_has_hysteresis(void) {
    nb_led_anim_t a;
    uint32_t now = 0;
    nb_led_anim_init(&a, now, false);
    int longest_dark;
    steady_red(&a, 0.35f, &now, 200, &longest_dark);
    // Between the two edges a dark channel stays dark ...
    NB_CHECK(steady_red(&a, 0.35f, &now, 500, &longest_dark) == 0.0f);
    // ... lights above the upper one ...
    NB_CHECK(fabsf(steady_red(&a, 0.50f, &now, 1000, &longest_dark) - 0.50f) < 0.02f);
    // ... and, once lit, keeps dithering between them, with no gap long
    // enough to read as a blink.
    NB_CHECK(fabsf(steady_red(&a, 0.35f, &now, 1000, &longest_dark) - 0.35f) < 0.02f);
    NB_CHECK(longest_dark * (int)FRAME_MS <= 12);
    // Below the lower edge it goes dark.
    NB_CHECK(steady_red(&a, 0.25f, &now, 500, &longest_dark) == 0.0f);
}

// The boot screen drives the levels itself: no power-up fill on top, the
// sides still mirror, and the mood crossfades in when it lets go.
static void test_levels_from_outside_then_crossfade(void) {
    nb_led_anim_t a;
    uint32_t now = 0;
    nb_led_anim_init(&a, now, true);
    nb_rgb_t out[NB_LED_ANIM_LEDS];
    nb_led_anim_render_levels(&a, kWhite, 0.4f, 0.8f, 1.0f, now, out);
    NB_CHECK(!a.intro);
    NB_CHECK(abs(out[0].r - 102) <= 1 && abs(out[1].r - 204) <= 1);
    NB_CHECK_EQ_INT(out[0].g, out[2].g);
    NB_CHECK_EQ_INT(out[1].b, out[3].b);
    now += FRAME_MS;
    nb_led_anim_render_levels(&a, kRed, 0.4f, 0.4f, 1.0f, now, out);
    NB_CHECK_EQ_INT(0, out[1].g);  // no fade inside: it follows at once

    now += FRAME_MS;
    nb_led_anim_render(&a, NB_LED_MODE_MOOD, kWhite, 0.0f, 1.0f, now, out);
    NB_CHECK(abs(out[0].r - 102) <= 2 && out[0].g <= 2);  // still the last level
    now += NB_LED_ANIM_FADE_MS + FRAME_MS;
    nb_led_anim_render(&a, NB_LED_MODE_MOOD, kWhite, 0.0f, 1.0f, now, out);
    NB_CHECK(out[0].g > 200);  // the mood took over

    // An out-of-range mode passed to the normal renderer is the mood.
    nb_led_anim_render(&a, NB_LED_MODE_LEVELS, kWhite, 0.0f, 1.0f, now + FRAME_MS, out);
    NB_CHECK_EQ_INT(NB_LED_MODE_MOOD, a.mode);
}

int main(void) {
    test_levels_from_outside_then_crossfade();
    test_dither_keeps_the_average();
    test_master_zero_is_black();
    test_sides_mirror();
    test_think_glides_between_a_and_b();
    test_speak_b_trails_a();
    test_listen_swells_with_voice();
    test_mode_change_crossfades();
    test_intro_fills_a_then_b();
    test_spin_turns_hues_around();
    test_survives_clock_wrap();
    test_too_faint_to_dither_stays_dark();
    test_dark_edge_has_hysteresis();
    NB_TEST_MAIN_END();
}
