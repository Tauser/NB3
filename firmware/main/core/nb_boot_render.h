#ifndef NB_BOOT_RENDER_H
#define NB_BOOT_RENDER_H

#include <stdbool.h>
#include <stdint.h>

#include "nb_boot_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

// Draws the boot screen ("Sintonia", docs/design/boot-2026-11-23) into an
// RGB565 frame. Each lit pixel of the name is a grain that lights up somewhere
// on the black, flies to its place in a curve with its red, green and blue
// copies apart and lands with them together; the name then fades in from the
// same three channels closing their last offset, under a ripple. After it:
// a highlight sweep, the fold into a line and the line opening into the
// avatar's eyes, which end exactly as the avatar draws them (white, grey rim,
// no glow) so the hand-off does not show.
//
// Everything is computed from the name's coverage mask and a seed, so the
// same inputs always give the same frame.

#define NB_BOOT_PARTS_MAX 1400
#define NB_BOOT_GLYPH_MAX_W 220
#define NB_BOOT_GLYPH_MAX_H 64
#define NB_BOOT_GLOW_PAD 10  // the glow reaches this far around the name
#define NB_BOOT_GLOW_W (NB_BOOT_GLYPH_MAX_W + 2 * NB_BOOT_GLOW_PAD)
#define NB_BOOT_GLOW_H (NB_BOOT_GLYPH_MAX_H + 2 * NB_BOOT_GLOW_PAD)

// The name's coverage, 0..255 per pixel, row by row (tools/design/gen_boot_glyph.ps1).
typedef struct {
    int width;
    int height;
    float em_center_y;  // row of the font's em-box centre: the colour gradient's middle
    float em;           // font size in pixels: the gradient's height
    const uint8_t *alpha;
} nb_boot_glyph_t;

// An eye as the avatar draws it at rest: its box in screen pixels and corner radius.
typedef struct {
    int left;
    int top;
    int width;
    int height;
    int radius;
} nb_boot_eye_t;

typedef struct {
    int screen_w;
    int screen_h;
    float name_center_y;  // the name is centred across the screen at this height
    nb_boot_eye_t eyes[2];
    int dots_y;           // the status dots' row
} nb_boot_layout_t;

typedef struct {
    float sx, sy;  // where the grain lights up
    float cx, cy;  // the curve's control point
    float tx, ty;  // its pixel in the name
    float start;   // seconds into the build when it leaves
    float flight;  // seconds in the air
    float phase;   // its flicker while it waits
    bool stub;     // one of the few that keep shivering a moment after landing
} nb_boot_part_t;

typedef struct {
    nb_boot_layout_t layout;
    const nb_boot_glyph_t *glyph;
    int name_left;  // the glyph's top left on the screen
    int name_top;
    int part_count;
    nb_boot_part_t parts[NB_BOOT_PARTS_MAX];
    uint8_t glow[NB_BOOT_GLOW_W * NB_BOOT_GLOW_H];  // the blurred name, padded
} nb_boot_scene_t;

// The box of what a frame drew (inclusive), empty when x1 < x0.
typedef struct {
    int x0, y0, x1, y1;
} nb_boot_box_t;

// Lays the name out and picks its grains. False when the glyph is larger
// than NB_BOOT_GLYPH_MAX_W x NB_BOOT_GLYPH_MAX_H or does not fit the screen.
bool nb_boot_scene_init(nb_boot_scene_t *scene, const nb_boot_layout_t *layout,
                        const nb_boot_glyph_t *glyph, uint32_t seed);

// Draws `frame` over the whole `pixels` (screen_w * screen_h, RGB565 in the
// CPU's byte order, cleared first) and says where something was drawn. A DONE
// frame is all black.
void nb_boot_render(const nb_boot_scene_t *scene, const nb_boot_frame_t *frame,
                    uint16_t *pixels, nb_boot_box_t *drawn);

#ifdef __cplusplus
}
#endif

#endif  // NB_BOOT_RENDER_H
