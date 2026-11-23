#include <stdint.h>
#include <stdlib.h>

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

static void test_build_then_name_waits_for_the_server(void) {
    nb_boot_seq_t seq;
    nb_boot_seq_init(&seq, 1000, false);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_BUILD, at(&seq, 1000).phase);
    nb_boot_frame_t f = at(&seq, 1000 + 1400);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_BUILD, f.phase);
    NB_CHECK(f.build_s > 1.39f && f.build_s < 1.41f);

    f = at(&seq, 1000 + NB_BOOT_BUILD_MS + 100);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_NAME, f.phase);
    NB_CHECK(f.name_s > 0.09f && f.name_s < 0.11f);
    NB_CHECK(f.level == 1.0f);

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

static void test_early_server_still_shows_the_whole_name(void) {
    nb_boot_seq_t seq;
    nb_boot_seq_init(&seq, 0, false);
    nb_boot_seq_stage(&seq, NB_BOOT_STAGE_SERVER, 500);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_BUILD, at(&seq, 2000).phase);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_NAME, at(&seq, NB_BOOT_BUILD_MS + 10).phase);
    // The sweep across the name always plays.
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_NAME, at(&seq, NB_BOOT_BUILD_MS + NB_BOOT_NAME_MIN_MS - 1).phase);
    nb_boot_frame_t f = at(&seq, NB_BOOT_BUILD_MS + NB_BOOT_NAME_MIN_MS);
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
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_FINALE, at(&seq, NB_BOOT_BUILD_MS + NB_BOOT_NAME_MIN_MS).phase);

    nb_boot_seq_init(&seq, 0, false);
    at(&seq, 1000);
    nb_boot_seq_skip(&seq, 1000);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_DONE, at(&seq, 1001).phase);

    // After a crash there is no show at all.
    nb_boot_seq_init(&seq, 0, true);
    NB_CHECK(nb_boot_seq_done(&seq));
    nb_boot_frame_t f = at(&seq, 10);
    NB_CHECK_EQ_INT(NB_BOOT_PHASE_DONE, f.phase);
    NB_CHECK(!f.chord);
}

static void test_chord_once_as_the_name_locks(void) {
    nb_boot_seq_t seq;
    nb_boot_seq_init(&seq, 0, false);
    int chords = 0;
    uint32_t when = 0;
    for (uint32_t t = 0; t < 6000; t += 33) {
        if (at(&seq, t).chord) {
            chords++;
            when = t;
        }
    }
    NB_CHECK_EQ_INT(1, chords);
    NB_CHECK(when >= NB_BOOT_CHORD_MS && when < NB_BOOT_CHORD_MS + 33);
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
    f = at(&seq, 4200);
    NB_CHECK(f.dots[3] == 1.0f);
    NB_CHECK(f.dots_alpha == 1.0f);
    f = at(&seq, 4000 + 1200);  // fading with the eyes opening
    NB_CHECK(f.dots_alpha > 0.0f && f.dots_alpha < 1.0f);
    f = at(&seq, 4000 + 1450);
    NB_CHECK(f.dots_alpha == 0.0f);
}

// ---------------------------------------------------------------------------
// Rendering, with a plain block as the name.

#define GW 60
#define GH 20
static uint8_t g_alpha[GW * GH];
static const nb_boot_glyph_t kGlyph = {GW, GH, 10.0f, 26.0f, g_alpha};
static uint16_t g_px[W * H];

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

static uint32_t frame_hash(void) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < W * H; ++i) {
        h = (h ^ g_px[i]) * 16777619u;
    }
    return h;
}

static nb_boot_frame_t frame(nb_boot_phase_t phase, float s) {
    nb_boot_frame_t f = {0};
    f.phase = phase;
    f.level = 1.0f;
    f.dots_alpha = 1.0f;
    if (phase == NB_BOOT_PHASE_BUILD) f.build_s = s;
    if (phase == NB_BOOT_PHASE_NAME) f.name_s = s;
    if (phase == NB_BOOT_PHASE_FINALE) f.finale_s = s;
    return f;
}

static void test_scene_rejects_what_does_not_fit(void) {
    static nb_boot_scene_t scene;
    nb_boot_layout_t l = layout();
    static uint8_t big[NB_BOOT_GLYPH_MAX_W + 1];
    const nb_boot_glyph_t wide = {NB_BOOT_GLYPH_MAX_W + 1, 1, 0.5f, 10.0f, big};
    NB_CHECK(!nb_boot_scene_init(&scene, &l, &wide, 1));
    NB_CHECK(!nb_boot_scene_init(&scene, &l, NULL, 1));
    NB_CHECK(nb_boot_scene_init(&scene, &l, &kGlyph, 1));
}

static void test_grains_start_on_black_and_build_the_name(void) {
    static nb_boot_scene_t scene;
    nb_boot_layout_t l = layout();
    NB_CHECK(nb_boot_scene_init(&scene, &l, &kGlyph, 11));
    // Every solid pixel of the block is a grain (fewer than the cap).
    NB_CHECK_EQ_INT((2 * 24 + 4) * GH, scene.part_count);  // the half-covered edges count too
    NB_CHECK_EQ_INT((W - GW) / 2, scene.name_left);
    NB_CHECK_EQ_INT(90, scene.name_top);

    // At the start only the dim dots are there: no grain lights before it is due.
    nb_boot_box_t box;
    nb_boot_frame_t f = frame(NB_BOOT_PHASE_BUILD, 0.0f);
    nb_boot_render(&scene, &f, g_px, &box);
    nb_boot_box_t seen;
    NB_CHECK(count_lit(&seen, box) > 0);
    NB_CHECK(seen.y0 >= l.dots_y - 3);

    // In flight, the grains are spread over the screen, not just the name.
    f = frame(NB_BOOT_PHASE_BUILD, 0.9f);
    nb_boot_render(&scene, &f, g_px, &box);
    count_lit(&seen, box);
    NB_CHECK(seen.y0 < 60 || seen.x0 < 60 || seen.x1 > W - 60);

    // Built: the name is whole and coloured by the gradient, the rest dark.
    f = frame(NB_BOOT_PHASE_BUILD, 2.79f);
    nb_boot_render(&scene, &f, g_px, &box);
    int r, g, b;
    rgb(g_px[(scene.name_top + 1) * W + scene.name_left + 10], &r, &g, &b);  // near the top
    NB_CHECK(r > 200 && g > 230 && b > 230);
    int r2, g2, b2;
    rgb(g_px[(scene.name_top + GH - 2) * W + scene.name_left + 10], &r2, &g2, &b2);
    NB_CHECK(r2 < r - 40);  // deeper blue at the bottom
    NB_CHECK(b2 > 200);
    NB_CHECK_EQ_INT(0, g_px[20 * W + 20]);
    NB_CHECK_EQ_INT(0, g_px[(scene.name_top + 10) * W + 10]);
}

static void test_name_sweep_and_breath(void) {
    static nb_boot_scene_t scene;
    nb_boot_layout_t l = layout();
    nb_boot_scene_init(&scene, &l, &kGlyph, 11);
    nb_boot_box_t box;
    const int probe = (scene.name_top + 10) * W + scene.name_left + 12;

    nb_boot_frame_t f = frame(NB_BOOT_PHASE_NAME, 1.0f);  // after the sweep
    nb_boot_render(&scene, &f, g_px, &box);
    int r_full, g_full, b_full;
    rgb(g_px[probe], &r_full, &g_full, &b_full);

    f.level = 0.78f;
    nb_boot_render(&scene, &f, g_px, &box);
    int r_dim, g_dim, b_dim;
    rgb(g_px[probe], &r_dim, &g_dim, &b_dim);
    NB_CHECK(r_dim < r_full && g_dim < g_full);
    NB_CHECK(r_dim > r_full / 2);

    // Somewhere along the sweep the probe turns whiter.
    int whitest = r_full;
    for (float s = 0.05f; s < 0.65f; s += 0.02f) {
        f = frame(NB_BOOT_PHASE_NAME, s);
        nb_boot_render(&scene, &f, g_px, &box);
        int r, g, b;
        rgb(g_px[probe], &r, &g, &b);
        if (r > whitest) {
            whitest = r;
        }
    }
    NB_CHECK(whitest > r_full + 10);
}

static void test_finale_ends_on_the_avatar_eyes(void) {
    static nb_boot_scene_t scene;
    nb_boot_layout_t l = layout();
    nb_boot_scene_init(&scene, &l, &kGlyph, 11);
    nb_boot_box_t box;

    // Mid-move: two short lines, nothing left of the name in the middle.
    nb_boot_frame_t f = frame(NB_BOOT_PHASE_FINALE, 0.8f);
    nb_boot_render(&scene, &f, g_px, &box);
    NB_CHECK(count_lit(NULL, box) > 0);

    // The end: white eyes with the grey rim, no glow, black around.
    f = frame(NB_BOOT_PHASE_FINALE, NB_BOOT_FINALE_MS / 1000.0f);
    nb_boot_render(&scene, &f, g_px, &box);
    for (int e = 0; e < 2; ++e) {
        const nb_boot_eye_t *eye = &l.eyes[e];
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

static void test_same_inputs_same_frame(void) {
    static nb_boot_scene_t a, b;
    nb_boot_layout_t l = layout();
    nb_boot_scene_init(&a, &l, &kGlyph, 7);
    nb_boot_scene_init(&b, &l, &kGlyph, 7);
    nb_boot_box_t box;
    nb_boot_frame_t f = frame(NB_BOOT_PHASE_BUILD, 1.3f);
    nb_boot_render(&a, &f, g_px, &box);
    const uint32_t first = frame_hash();
    nb_boot_render(&b, &f, g_px, &box);
    NB_CHECK(first == frame_hash());

    nb_boot_scene_init(&b, &l, &kGlyph, 8);
    nb_boot_render(&b, &f, g_px, &box);
    NB_CHECK(first != frame_hash());

    f = frame(NB_BOOT_PHASE_DONE, 0.0f);
    nb_boot_render(&a, &f, g_px, &box);
    NB_CHECK_EQ_INT(0, count_lit(NULL, box));
    NB_CHECK(box.x1 < box.x0);
}

int main(void) {
    make_glyph();
    NB_RUN(test_build_then_name_waits_for_the_server);
    NB_RUN(test_early_server_still_shows_the_whole_name);
    NB_RUN(test_waiting_has_a_limit);
    NB_RUN(test_release_and_skip);
    NB_RUN(test_chord_once_as_the_name_locks);
    NB_RUN(test_dots_follow_the_stages);
    NB_RUN(test_scene_rejects_what_does_not_fit);
    NB_RUN(test_grains_start_on_black_and_build_the_name);
    NB_RUN(test_name_sweep_and_breath);
    NB_RUN(test_finale_ends_on_the_avatar_eyes);
    NB_RUN(test_same_inputs_same_frame);
    NB_TEST_MAIN_END();
}
