#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "nb_boot_render.h"
#include "nb_boot_seq.h"
#include "nb_test.h"

#define W 296
#define H 240

// ---------------------------------------------------------------------------
// Timeline.

static nb_boot_frame_t at(nb_boot_seq_t *seq, uint32_t now) {
    nb_boot_frame_t f;
    nb_boot_seq_update(seq, now, &f);
    return f;
}

static void test_intro_then_name_waits_for_the_server(void) {
    nb_boot_seq_t seq;
    nb_boot_seq_init(&seq, 1000, false);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_INTRO, at(&seq, 1000).phase);
    nb_boot_frame_t f = at(&seq, 1000 + 700);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_INTRO, f.phase);
    NB_CHECK(f.intro_s > 0.69f && f.intro_s < 0.71f);

    f = at(&seq, 1000 + NB_BOOT_INTRO_MS + 100);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_NAME, f.phase);
    NB_CHECK(f.name_s > 0.09f && f.name_s < 0.11f);

    // No server: the name stays and breathes, dimming but never going out.
    float lowest = 1.0f;
    for (uint32_t t = 4000; t < 12000; t += 50) {
        f = at(&seq, 1000 + t);
        NB_CHECK_EQ_INT(NB_BOOT_PHASE_NAME, f.phase);
        if (f.level < lowest) {
            lowest = f.level;
        }
    }
    NB_CHECK(lowest < 0.8f && lowest > 0.7f);

    nb_boot_seq_stage(&seq, NB_BOOT_STAGE_SERVER, 1000 + 12000);
    f = at(&seq, 1000 + 12000);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_FINALE, f.phase);
    NB_CHECK(f.level >= 0.7f && f.level <= 1.0f);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_FINALE, at(&seq, 1000 + 12000 + NB_BOOT_FINALE_MS - 1).phase);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_DONE, at(&seq, 1000 + 12000 + NB_BOOT_FINALE_MS).phase);
    NB_CHECK(nb_boot_seq_done(&seq));
}

static void test_early_server_still_shows_the_whole_intro(void) {
    nb_boot_seq_t seq;
    nb_boot_seq_init(&seq, 0, false);
    nb_boot_seq_stage(&seq, NB_BOOT_STAGE_SERVER, 300);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_INTRO, at(&seq, NB_BOOT_INTRO_MS - 1).phase);
    nb_boot_frame_t f = at(&seq, NB_BOOT_INTRO_MS);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_FINALE, f.phase);
    NB_CHECK(f.level == 1.0f);
}

static void test_waiting_has_a_limit(void) {
    nb_boot_seq_t seq;
    nb_boot_seq_init(&seq, 0xFFFFF000u, false);  // across the wrap of the clock
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_NAME, at(&seq, 0xFFFFF000u + NB_BOOT_WAIT_MAX_MS - 1).phase);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_FINALE, at(&seq, 0xFFFFF000u + NB_BOOT_WAIT_MAX_MS).phase);
}

static void test_release_and_skip(void) {
    nb_boot_seq_t seq;
    nb_boot_seq_init(&seq, 0, false);
    nb_boot_seq_release(&seq);  // e.g. Wi-Fi setup must be shown
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_FINALE, at(&seq, NB_BOOT_INTRO_MS).phase);

    nb_boot_seq_init(&seq, 0, false);
    at(&seq, 1000);
    nb_boot_seq_skip(&seq, 1000);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_DONE, at(&seq, 1001).phase);

    // After a crash there is no show at all: no picture, no sound.
    nb_boot_seq_init(&seq, 0, true);
    NB_CHECK(nb_boot_seq_done(&seq));
    nb_boot_frame_t f = at(&seq, 10);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_DONE, f.phase);
    NB_CHECK_EQ_INT(0, (int)f.sounds);
}

static void test_each_sound_once_on_its_cue(void) {
    nb_boot_seq_t seq;
    nb_boot_seq_init(&seq, 0, false);
    const uint32_t server = 4000;
    uint32_t when[3] = {0, 0, 0};
    int count[3] = {0, 0, 0};
    for (uint32_t t = 0; t < 8000; t += 33) {
        if (t >= server) {
            nb_boot_seq_stage(&seq, NB_BOOT_STAGE_SERVER, t);
        }
        const nb_boot_frame_t f = at(&seq, t);
        for (int k = 0; k < 3; ++k) {
            if (f.sounds & (1u << k)) {
                count[k]++;
                when[k] = t;
            }
        }
    }
    for (int k = 0; k < 3; ++k) {
        NB_CHECK_EQ_INT(1, count[k]);
    }
    NB_CHECK_EQ_INT(0, (int)when[0]);  // the hum with the first frame
    NB_CHECK(when[1] >= NB_BOOT_CHORD_MS && when[1] < NB_BOOT_CHORD_MS + 33);
    // The finale starts on the first update at or after the server (4026).
    NB_CHECK(when[2] >= 4026 + NB_BOOT_HELLO_MS && when[2] < 4026 + NB_BOOT_HELLO_MS + 33);
}

static void test_ears_fill_breathe_and_pulse(void) {
    nb_boot_seq_t seq;
    nb_boot_seq_init(&seq, 0, false);
    nb_boot_frame_t f = at(&seq, 250);  // the line: dim
    NB_CHECK(f.ear_a > 0.0f && f.ear_a < 0.15f && f.ear_a == f.ear_b);
    f = at(&seq, 900);  // the name opening: the lower LED fills first
    NB_CHECK(f.ear_b > f.ear_a);
    NB_CHECK(f.ear_mood == 0.0f);

    // Waiting: between 0.35 and 0.65, with the name.
    float lo = 1.0f, hi = 0.0f;
    for (uint32_t t = 2200; t < 6000; t += 50) {
        f = at(&seq, t);
        lo = f.ear_a < lo ? f.ear_a : lo;
        hi = f.ear_a > hi ? f.ear_a : hi;
    }
    NB_CHECK(lo > 0.33f && lo < 0.4f && hi > 0.6f && hi < 0.67f);

    nb_boot_seq_stage(&seq, NB_BOOT_STAGE_SERVER, 6000);
    at(&seq, 6000);
    f = at(&seq, 6000 + 750);  // dimmed while the name folds
    NB_CHECK(f.ear_a < 0.3f);
    f = at(&seq, 6000 + 900);  // the pulse as the eyes open
    NB_CHECK(f.ear_a > 0.85f);
    NB_CHECK(f.ear_mood > 0.0f && f.ear_mood < 0.2f);
    f = at(&seq, 6000 + NB_BOOT_FINALE_MS - 10);  // settled in the mood's colour
    NB_CHECK(f.ear_a > 0.49f && f.ear_a < 0.56f);
    NB_CHECK(f.ear_mood == 1.0f);
}

static void test_dots_follow_the_stages(void) {
    nb_boot_seq_t seq;
    nb_boot_seq_init(&seq, 0, false);
    // Screen and safety are up before the first frame; they still light in turn.
    nb_boot_seq_stage(&seq, NB_BOOT_STAGE_SCREEN, 0);
    nb_boot_seq_stage(&seq, NB_BOOT_STAGE_SAFETY, 0);
    nb_boot_frame_t f = at(&seq, 100);
    NB_CHECK(f.dots[0] > 0.4f && f.dots[0] < 0.6f);
    NB_CHECK(f.dots[1] == 0.0f);
    f = at(&seq, NB_BOOT_DOT_STEP_MS + NB_BOOT_DOT_RAMP_MS);
    NB_CHECK(f.dots[0] == 1.0f && f.dots[1] == 1.0f);
    NB_CHECK(f.dots[2] == 0.0f && f.dots[3] == 0.0f);
    NB_CHECK(f.dots_alpha == 1.0f);

    // Wi-Fi comes late: its dot waits for it, not for its slot.
    f = at(&seq, 3000);
    NB_CHECK(f.dots[2] == 0.0f);
    nb_boot_seq_stage(&seq, NB_BOOT_STAGE_WIFI, 3000);
    nb_boot_seq_stage(&seq, NB_BOOT_STAGE_WIFI, 9000);  // ignored
    f = at(&seq, 3100);
    NB_CHECK(f.dots[2] > 0.4f && f.dots[2] < 0.6f);

    nb_boot_seq_stage(&seq, NB_BOOT_STAGE_SERVER, 4000);
    f = at(&seq, 4000);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_FINALE, f.phase);
    NB_CHECK(f.dots[3] == 0.0f);
    NB_CHECK(f.dots_alpha == 1.0f);
    f = at(&seq, 4000 + 300);  // fading as the name folds
    NB_CHECK(f.dots[3] == 1.0f);
    NB_CHECK(f.dots_alpha > 0.0f && f.dots_alpha < 1.0f);
    f = at(&seq, 4000 + 550);
    NB_CHECK(f.dots_alpha == 0.0f);
}

// ---------------------------------------------------------------------------
// Rendering, with a plain block as the name.

#define GW 60
#define GH 20
static uint8_t g_alpha[GW * GH];
static const nb_boot_glyph_t kGlyph = {GW, GH, 10.0f, 26.0f, g_alpha};
static uint16_t g_px[W * H];
static nb_boot_box_t g_boxes[NB_BOOT_REGIONS];

static nb_boot_box_t union_box(const nb_boot_box_t *boxes) {
    nb_boot_box_t u = {0, 0, -1, -1};
    for (int k = 0; k < NB_BOOT_REGIONS; ++k) {
        const nb_boot_box_t b = boxes[k];
        if (b.x1 < b.x0) {
            continue;
        }
        if (u.x1 < u.x0) {
            u = b;
            continue;
        }
        if (b.x0 < u.x0) u.x0 = b.x0;
        if (b.y0 < u.y0) u.y0 = b.y0;
        if (b.x1 > u.x1) u.x1 = b.x1;
        if (b.y1 > u.y1) u.y1 = b.y1;
    }
    return u;
}

// A frame on a clean screen; the box around all it drew.
static nb_boot_box_t draw(const nb_boot_scene_t *scene, const nb_boot_frame_t *f) {
    nb_boot_clear_all(g_boxes, W, H);
    nb_boot_render(scene, f, g_px, g_boxes);
    return union_box(g_boxes);
}

static nb_boot_layout_t layout(void) {
    nb_boot_layout_t l = {W, H, 100.0f, {{94, 90, 36, 60, 18}, {166, 90, 36, 60, 18}}, 220};
    return l;
}

static void make_glyph(void) {
    for (int y = 0; y < GH; ++y) {
        for (int x = 0; x < GW; ++x) {
            // Two blocks with a gap, edges half covered.
            const int inside = (x >= 2 && x < 26) || (x >= 34 && x < 58);
            const int edge = x == 1 || x == 26 || x == 33 || x == 58;
            g_alpha[y * GW + x] = inside ? 255 : (edge ? 128 : 0);
        }
    }
}

static void rgb(uint16_t p, int *r, int *g, int *b) {
    *r = ((p >> 11) & 31) << 3;
    *g = ((p >> 5) & 63) << 2;
    *b = (p & 31) << 3;
}

static int count_lit(nb_boot_box_t *box_out, nb_boot_box_t box) {
    int n = 0;
    nb_boot_box_t seen = {0, 0, -1, -1};
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            if (g_px[y * W + x] == 0) {
                continue;
            }
            n++;
            if (seen.x1 < seen.x0) {
                seen.x0 = seen.x1 = x;
                seen.y0 = seen.y1 = y;
            }
            if (x < seen.x0) seen.x0 = x;
            if (x > seen.x1) seen.x1 = x;
            if (y < seen.y0) seen.y0 = y;
            if (y > seen.y1) seen.y1 = y;
        }
    }
    // Everything lit is inside the box the renderer reported.
    if (n > 0) {
        NB_CHECK(seen.x0 >= box.x0 && seen.x1 <= box.x1 && seen.y0 >= box.y0 && seen.y1 <= box.y1);
    }
    if (box_out) {
        *box_out = seen;
    }
    return n;
}

static nb_boot_frame_t frame(nb_boot_phase_t phase, float s) {
    nb_boot_frame_t f = {0};
    f.phase = phase;
    f.level = 1.0f;
    f.dots_alpha = 0.0f;  // the dots have their own test
    if (phase == NB_BOOT_PHASE_INTRO) f.intro_s = s;
    if (phase == NB_BOOT_PHASE_NAME) f.name_s = s;
    if (phase == NB_BOOT_PHASE_FINALE) f.finale_s = s;
    return f;
}

static void test_scene_rejects_what_does_not_fit(void) {
    static nb_boot_scene_t scene;
    nb_boot_layout_t l = layout();
    static uint8_t big[NB_BOOT_GLYPH_MAX_W + 1];
    const nb_boot_glyph_t wide = {NB_BOOT_GLYPH_MAX_W + 1, 1, 0.5f, 10.0f, big};
    NB_CHECK(!nb_boot_scene_init(&scene, &l, &wide));
    NB_CHECK(!nb_boot_scene_init(&scene, &l, NULL));
    NB_CHECK(nb_boot_scene_init(&scene, &l, &kGlyph));
    NB_CHECK_EQ_INT((W - GW) / 2, scene.name_left);
    NB_CHECK_EQ_INT(90, scene.name_top);
}

static void test_line_grows_then_opens_into_the_name(void) {
    static nb_boot_scene_t scene;
    nb_boot_layout_t l = layout();
    nb_boot_scene_init(&scene, &l, &kGlyph);
    const int mid = W / 2;

    // The line: thin, centred on the name's row, shorter than the name.
    nb_boot_frame_t f = frame(NB_BOOT_PHASE_INTRO, 0.25f);
    nb_boot_box_t seen, box = draw(&scene, &f);
    NB_CHECK(count_lit(&seen, box) > 0);
    int r, g, b;
    rgb(g_px[100 * W + mid], &r, &g, &b);
    NB_CHECK(r > 200 && g > 200 && b > 200);  // its bright core
    NB_CHECK_EQ_INT(0, g_px[100 * W + scene.name_left - 12]);  // not yet past the name's edge
    int r_off, g_off, b_off;  // a line with a halo, not the name: dim a few rows away
    rgb(g_px[(scene.name_top + 2) * W + mid], &r_off, &g_off, &b_off);
    NB_CHECK(b_off < b / 3);

    // Fully grown: as wide as the name.
    f = frame(NB_BOOT_PHASE_INTRO, 0.49f);
    draw(&scene, &f);
    NB_CHECK(g_px[100 * W + scene.name_left + 1] != 0);

    // Opening: the name squeezed about its middle, its top rows still dark.
    f = frame(NB_BOOT_PHASE_INTRO, 0.65f);
    draw(&scene, &f);
    NB_CHECK(g_px[(scene.name_top + 9) * W + scene.name_left + 10] != 0);
    rgb(g_px[scene.name_top * W + scene.name_left + 10], &r, &g, &b);
    NB_CHECK(r < 64);  // only the glow reaches there

    // Open: the whole name, coloured by the gradient, the rest dark.
    f = frame(NB_BOOT_PHASE_INTRO, 1.15f);
    draw(&scene, &f);
    rgb(g_px[(scene.name_top + 1) * W + scene.name_left + 10], &r, &g, &b);  // near the top
    NB_CHECK(r > 200 && g > 230 && b > 230);
    int r2, g2, b2;
    rgb(g_px[(scene.name_top + GH - 2) * W + scene.name_left + 10], &r2, &g2, &b2);
    NB_CHECK(r2 < r - 40);  // deeper blue at the bottom
    NB_CHECK(b2 > 200);
    NB_CHECK_EQ_INT(0, g_px[20 * W + 20]);
}

static void test_name_sweep_and_breath(void) {
    static nb_boot_scene_t scene;
    nb_boot_layout_t l = layout();
    nb_boot_scene_init(&scene, &l, &kGlyph);
    const int probe = (scene.name_top + 10) * W + scene.name_left + 12;

    nb_boot_frame_t f = frame(NB_BOOT_PHASE_NAME, 1.0f);
    draw(&scene, &f);
    int r_full, g_full, b_full;
    rgb(g_px[probe], &r_full, &g_full, &b_full);

    f.level = 0.78f;
    draw(&scene, &f);
    int r_dim, g_dim, b_dim;
    rgb(g_px[probe], &r_dim, &g_dim, &b_dim);
    NB_CHECK(r_dim < r_full && g_dim < g_full);
    NB_CHECK(r_dim > r_full / 2);

    // Somewhere along the intro's sweep the probe turns whiter.
    int whitest = r_full;
    for (float s = 1.2f; s < 1.8f; s += 0.02f) {
        f = frame(NB_BOOT_PHASE_INTRO, s);
        draw(&scene, &f);
        int r, g, b;
        rgb(g_px[probe], &r, &g, &b);
        if (r > whitest) {
            whitest = r;
        }
    }
    NB_CHECK(whitest > r_full + 10);
}

static void test_finale_blinks_and_ends_on_the_avatar_eyes(void) {
    static nb_boot_scene_t scene;
    nb_boot_layout_t l = layout();
    nb_boot_scene_init(&scene, &l, &kGlyph);
    nb_boot_box_t box;

    // Mid-move: two short lines, nothing left of the name in the middle.
    nb_boot_frame_t f = frame(NB_BOOT_PHASE_FINALE, 0.7f);
    box = draw(&scene, &f);
    NB_CHECK(count_lit(NULL, box) > 0);

    // Mid-blink: the eyes nearly shut, their top dark.
    const nb_boot_eye_t *eye = &l.eyes[0];
    const int mid_row = eye->top + eye->height / 2, mid_col = eye->left + eye->width / 2;
    f = frame(NB_BOOT_PHASE_FINALE, 1.61f);
    draw(&scene, &f);
    NB_CHECK(g_px[mid_row * W + mid_col] != 0);
    NB_CHECK_EQ_INT(0, g_px[(eye->top + 8) * W + mid_col]);

    // The end: white eyes with the grey rim, no glow, black around.
    f = frame(NB_BOOT_PHASE_FINALE, NB_BOOT_FINALE_MS / 1000.0f);
    draw(&scene, &f);
    for (int e = 0; e < 2; ++e) {
        eye = &l.eyes[e];
        int r, g, b;
        rgb(g_px[(eye->top + eye->height / 2) * W + eye->left + eye->width / 2], &r, &g, &b);
        NB_CHECK(r >= 248 && g >= 248 && b >= 248);
        rgb(g_px[(eye->top + eye->height / 2) * W + eye->left - 1], &r, &g, &b);
        NB_CHECK(r > 60 && r < 160 && r == b);  // the rim
        NB_CHECK_EQ_INT(0, g_px[(eye->top + eye->height / 2) * W + eye->left - 6]);
        // Rounded corners: the box's very corner stays dark.
        NB_CHECK_EQ_INT(0, g_px[eye->top * W + eye->left]);
    }
}

static void test_frames_stay_in_the_name_band(void) {
    static nb_boot_scene_t scene;
    nb_boot_layout_t l = layout();
    nb_boot_scene_init(&scene, &l, &kGlyph);
    // Until the fold, nothing is drawn far from the name: frames stay cheap.
    for (float s = 0.0f; s < NB_BOOT_INTRO_MS / 1000.0f; s += 0.1f) {
        nb_boot_frame_t f = frame(NB_BOOT_PHASE_INTRO, s);
        nb_boot_box_t seen;
        const nb_boot_box_t box = draw(&scene, &f);
        if (count_lit(&seen, box) > 0) {
            NB_CHECK(seen.y0 >= scene.name_top - 2 * NB_BOOT_GLOW_PAD);
            NB_CHECK(seen.y1 <= scene.name_top + GH + 2 * NB_BOOT_GLOW_PAD);
        }
    }
    nb_boot_frame_t f = frame(NB_BOOT_PHASE_DONE, 0.0f);
    const nb_boot_box_t box = draw(&scene, &f);
    NB_CHECK_EQ_INT(0, count_lit(NULL, box));
    NB_CHECK(box.x1 < box.x0);
}

// Clearing only what the last frame drew leaves the same screen as clearing
// it all, across every phase.
static void test_each_frame_clears_only_the_last(void) {
    static nb_boot_scene_t scene;
    static uint16_t kept_px[W * H];
    nb_boot_layout_t l = layout();
    nb_boot_scene_init(&scene, &l, &kGlyph);
    nb_boot_box_t kept[NB_BOOT_REGIONS];
    nb_boot_clear_all(kept, W, H);
    for (int i = 0; i < 4; ++i) {
        kept_px[i * 997] = 0xFFFF;  // whatever was there before the first frame
    }
    const nb_boot_phase_t phases[] = {NB_BOOT_PHASE_INTRO, NB_BOOT_PHASE_NAME,
                                      NB_BOOT_PHASE_FINALE, NB_BOOT_PHASE_DONE};
    int checked = 0;
    for (int p = 0; p < 4; ++p) {
        for (float s = 0.0f; s < 1.9f; s += 0.13f) {
            nb_boot_frame_t f = frame(phases[p], s);
            f.dots_alpha = 1.0f;
            f.dots[0] = s / 1.9f;
            draw(&scene, &f);
            nb_boot_render(&scene, &f, kept_px, kept);
            NB_CHECK(memcmp(kept_px, g_px, sizeof(kept_px)) == 0);
            checked++;
        }
    }
    NB_CHECK(checked > 40);
}

int main(void) {
    make_glyph();
    NB_RUN(test_intro_then_name_waits_for_the_server);
    NB_RUN(test_early_server_still_shows_the_whole_intro);
    NB_RUN(test_waiting_has_a_limit);
    NB_RUN(test_release_and_skip);
    NB_RUN(test_each_sound_once_on_its_cue);
    NB_RUN(test_ears_fill_breathe_and_pulse);
    NB_RUN(test_dots_follow_the_stages);
    NB_RUN(test_scene_rejects_what_does_not_fit);
    NB_RUN(test_line_grows_then_opens_into_the_name);
    NB_RUN(test_name_sweep_and_breath);
    NB_RUN(test_finale_blinks_and_ends_on_the_avatar_eyes);
    NB_RUN(test_frames_stay_in_the_name_band);
    NB_RUN(test_each_frame_clears_only_the_last);
    NB_TEST_MAIN_END();
}
