#include "nb_led_anim.h"

#include <math.h>
#include <string.h>

#define TWO_PI 6.28318530718f

// Pattern timings, tuned by eye on the head.
#define SHIMMER_MS 3100.0f
#define SHIMMER_DEPTH 0.10f
#define LISTEN_MS 1800.0f
#define THINK_MS 1300.0f
#define THINK_WIDTH 0.42f
#define THINK_FLOOR 0.18f
#define SPEAK_FLOOR 0.35f
#define SPIN_MS 1100.0f
#define ATTACK_MS 25.0f
#define RELEASE_FAST_MS 160.0f
#define RELEASE_SLOW_MS 380.0f

void nb_led_anim_init(nb_led_anim_t *anim, uint32_t now_ms, bool intro) {
    memset(anim, 0, sizeof(*anim));
    anim->mode = NB_LED_MODE_MOOD;
    anim->mode_since_ms = now_ms;
    anim->start_ms = now_ms;
    anim->last_ms = now_ms;
    anim->intro = intro;
}

static float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

static float smoothstep(float t) {
    t = clamp01(t);
    return t * t * (3.0f - 2.0f * t);
}

// Seconds-scale phase in [0, 1) without float trouble on a long uptime.
static float phase(uint32_t now_ms, float period_ms) {
    const uint32_t p = (uint32_t)period_ms;
    return (float)(now_ms % p) / period_ms;
}

static void hue_to_rgb(float hue, nb_rgbf_t *c) {
    const float h = (hue - floorf(hue)) * 6.0f;
    const float x = 1.0f - fabsf(fmodf(h, 2.0f) - 1.0f);
    float r = 0, g = 0, b = 0;
    if (h < 1) { r = 1; g = x; }
    else if (h < 2) { r = x; g = 1; }
    else if (h < 3) { g = 1; b = x; }
    else if (h < 4) { g = x; b = 1; }
    else if (h < 5) { r = x; b = 1; }
    else { r = 1; b = x; }
    c->r = r * 255.0f;
    c->g = g * 255.0f;
    c->b = b * 255.0f;
}

static void follow(float *env, float target, float dt_ms, float release_ms) {
    const float tau = target > *env ? ATTACK_MS : release_ms;
    *env += (target - *env) * (1.0f - expf(-dt_ms / tau));
}

// Perceived level to drive level: the eye reads light roughly as its square
// root, so a linear ramp of `x` looks even once squared.
static float perceptual(float x) {
    x = clamp01(x);
    return x * x;
}

static nb_rgbf_t scaled(nb_rgbf_t c, float k) {
    nb_rgbf_t o = {c.r * k, c.g * k, c.b * k};
    return o;
}

// One side's two LEDs (a, b) for a mode; the other side mirrors it. SPIN is
// the exception and fills all four itself.
static void pattern(const nb_led_anim_t *anim, nb_led_mode_t mode, nb_rgbf_t color,
                    uint32_t now_ms, nb_rgbf_t frame[NB_LED_ANIM_LEDS]) {
    float a = 1.0f, b = 1.0f;
    switch (mode) {
        case NB_LED_MODE_MOOD: {
            const float w = TWO_PI * phase(now_ms, SHIMMER_MS);
            a = 1.0f - SHIMMER_DEPTH * (0.5f + 0.5f * sinf(w));
            b = 1.0f - SHIMMER_DEPTH * (0.5f + 0.5f * sinf(w + TWO_PI * 0.25f));
            break;
        }
        case NB_LED_MODE_LISTEN: {
            const float w = TWO_PI * phase(now_ms, LISTEN_MS);
            const float base = 0.62f + 0.38f * anim->env_fast;
            a = perceptual(base + 0.10f * sinf(w));
            b = perceptual(base + 0.10f * sinf(w - TWO_PI * 0.2f));
            break;
        }
        case NB_LED_MODE_THINK: {
            // Eased ping-pong: lingers at each end like a glance.
            const float pos = 0.5f - 0.5f * cosf(TWO_PI * phase(now_ms, THINK_MS));
            const float da = pos / THINK_WIDTH, db = (1.0f - pos) / THINK_WIDTH;
            a = THINK_FLOOR + (1.0f - THINK_FLOOR) * expf(-0.5f * da * da);
            b = THINK_FLOOR + (1.0f - THINK_FLOOR) * expf(-0.5f * db * db);
            a = perceptual(a);
            b = perceptual(b);
            break;
        }
        case NB_LED_MODE_SPEAK:
            a = perceptual(SPEAK_FLOOR + (1.0f - SPEAK_FLOOR) * anim->env_fast);
            b = perceptual(SPEAK_FLOOR + (1.0f - SPEAK_FLOOR) * anim->env_slow);
            break;
        case NB_LED_MODE_SPIN: {
            // Around the head: left a, left b, right b, right a.
            static const int kRing[NB_LED_ANIM_LEDS] = {0, 1, 3, 2};
            const float h = phase(now_ms, SPIN_MS);
            for (int i = 0; i < NB_LED_ANIM_LEDS; i++) {
                hue_to_rgb(h + 0.25f * (float)i, &frame[kRing[i]]);
            }
            return;
        }
        default:
            break;
    }
    frame[0] = scaled(color, a);
    frame[1] = scaled(color, b);
    frame[2] = frame[0];
    frame[3] = frame[1];
}

static float lerp(float x, float y, float t) { return x + (y - x) * t; }

static uint8_t quantize(float v, float *err, bool *lit) {
    // True black and levels too faint to dither without a visible blink stay
    // dark, with no error carried into the next frame.
    *lit = v >= (*lit ? NB_LED_ANIM_DARK_OFF : NB_LED_ANIM_DARK_ON);
    if (!*lit) {
        *err = 0.0f;
        return 0;
    }
    float want = v + *err;
    if (want < 0.0f) want = 0.0f;
    if (want > 255.0f) want = 255.0f;
    const uint8_t q = (uint8_t)want;  // floor
    *err = want - (float)q;
    return q;
}

static void output(nb_led_anim_t *anim, const nb_rgbf_t frame[NB_LED_ANIM_LEDS], float master,
                   nb_rgb_t *out) {
    memcpy(anim->last, frame, sizeof(anim->last));
    master = clamp01(master);
    for (int i = 0; i < NB_LED_ANIM_LEDS; i++) {
        out[i].r = quantize(frame[i].r * master, &anim->err[i][0], &anim->lit[i][0]);
        out[i].g = quantize(frame[i].g * master, &anim->err[i][1], &anim->lit[i][1]);
        out[i].b = quantize(frame[i].b * master, &anim->err[i][2], &anim->lit[i][2]);
    }
}

void nb_led_anim_render_levels(nb_led_anim_t *anim, nb_rgbf_t color, float level_a, float level_b,
                               float master, uint32_t now_ms, nb_rgb_t *out) {
    anim->last_ms = now_ms;
    anim->intro = false;
    if (anim->mode != NB_LED_MODE_LEVELS) {
        anim->mode = NB_LED_MODE_LEVELS;
        anim->mode_since_ms = now_ms;
    }
    nb_rgbf_t frame[NB_LED_ANIM_LEDS];
    frame[0] = scaled(color, clamp01(level_a));
    frame[1] = scaled(color, clamp01(level_b));
    frame[2] = frame[0];
    frame[3] = frame[1];
    output(anim, frame, master, out);
}

void nb_led_anim_render(nb_led_anim_t *anim, nb_led_mode_t mode, nb_rgbf_t color, float voice,
                        float master, uint32_t now_ms, nb_rgb_t *out) {
    if ((int)mode < 0 || mode >= NB_LED_MODE_LEVELS) {
        mode = NB_LED_MODE_MOOD;
    }
    const float dt = (float)(now_ms - anim->last_ms);
    anim->last_ms = now_ms;
    voice = clamp01(voice);
    follow(&anim->env_fast, voice, dt, RELEASE_FAST_MS);
    follow(&anim->env_slow, voice, dt, RELEASE_SLOW_MS);

    if (mode != anim->mode) {
        memcpy(anim->from, anim->last, sizeof(anim->from));
        anim->mode = mode;
        anim->mode_since_ms = now_ms;
    }

    nb_rgbf_t frame[NB_LED_ANIM_LEDS];
    pattern(anim, mode, color, now_ms, frame);

    const float fade = smoothstep((float)(now_ms - anim->mode_since_ms) / NB_LED_ANIM_FADE_MS);
    if (fade < 1.0f) {
        for (int i = 0; i < NB_LED_ANIM_LEDS; i++) {
            frame[i].r = lerp(anim->from[i].r, frame[i].r, fade);
            frame[i].g = lerp(anim->from[i].g, frame[i].g, fade);
            frame[i].b = lerp(anim->from[i].b, frame[i].b, fade);
        }
    }

    // Power-up: each side fills a then b, like eyes opening.
    if (anim->intro) {
        const float t = (float)(now_ms - anim->start_ms) / NB_LED_ANIM_INTRO_MS;
        if (t >= 1.0f) {
            anim->intro = false;
        } else {
            const float ka = perceptual(smoothstep(t / 0.6f));
            const float kb = perceptual(smoothstep((t - 0.3f) / 0.6f));
            frame[0] = scaled(frame[0], ka);
            frame[2] = scaled(frame[2], ka);
            frame[1] = scaled(frame[1], kb);
            frame[3] = scaled(frame[3], kb);
        }
    }

    output(anim, frame, master, out);
}
