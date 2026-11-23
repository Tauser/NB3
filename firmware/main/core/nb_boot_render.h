#ifndef NB_BOOT_RENDER_H
#define NB_BOOT_RENDER_H

#include <stdbool.h>
#include <stdint.h>

#include "nb_boot_seq.h"

#ifdef __cplusplus
extern "C" {
#endif

// Draws the boot screen ("Despertar", docs/design/boot-2026-11-23) into an
// RGB565 frame. A line of light grows from the centre to the name's width and
// opens vertically into the name, which a highlight then crosses; while it
// waits, the name breathes. At the end it folds back into the line, the line
// splits and travels to the eyes, and the eyes open, lose their glow and blink
// once, ending exactly as the avatar draws them (white, grey rim, no glow) so
// the hand-off does not show. Everything happens in the band of the name or
// of the eyes, so a frame is cheap to draw and to send.

#define NB_BOOT_GLYPH_MAX_W 220
#define NB_BOOT_GLYPH_MAX_H 64
#define NB_BOOT_GLOW_PAD 10  // the glow reaches this far around the name
#define NB_BOOT_GLOW_W (NB_BOOT_GLYPH_MAX_W + 2 * NB_BOOT_GLOW_PAD)
#define NB_BOOT_GLOW_H (NB_BOOT_GLYPH_MAX_H + 2 * NB_BOOT_GLOW_PAD)
#define NB_BOOT_DOT_SPAN 19  // a status dot with its glow, in pixels across

// A frame draws into two boxes, so the black between the name and the status
// dots is never repainted.
typedef enum {
    NB_BOOT_REGION_SCENE = 0,  // line, name, eyes
    NB_BOOT_REGION_DOTS,
    NB_BOOT_REGIONS,
} nb_boot_region_t;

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
    nb_boot_layout_t layout;
    const nb_boot_glyph_t *glyph;
    int name_left;  // the glyph's top left on the screen
    int name_top;
    uint8_t glow[NB_BOOT_GLOW_W * NB_BOOT_GLOW_H];  // the blurred name, padded
    // Every status dot sits at the same sub-pixel offset, so their glow and
    // edge are worked out once.
    float dot_glow[NB_BOOT_DOT_SPAN * NB_BOOT_DOT_SPAN];
    float dot_cover[NB_BOOT_DOT_SPAN * NB_BOOT_DOT_SPAN];
} nb_boot_scene_t;

// A box of pixels (inclusive), empty when x1 < x0.
typedef struct {
    int x0, y0, x1, y1;
} nb_boot_box_t;

// Lays the name out. False when the glyph is larger than
// NB_BOOT_GLYPH_MAX_W x NB_BOOT_GLYPH_MAX_H or does not fit the screen.
bool nb_boot_scene_init(nb_boot_scene_t *scene, const nb_boot_layout_t *layout,
                        const nb_boot_glyph_t *glyph);

// Sets `boxes` so the next nb_boot_render clears the whole screen: for the
// first frame, or when `pixels` holds anything else.
void nb_boot_clear_all(nb_boot_box_t boxes[NB_BOOT_REGIONS], int screen_w, int screen_h);

// Draws `frame` into `pixels` (screen_w * screen_h, RGB565 in the CPU's byte
// order). On entry `boxes` says what the last call drew there, and only that
// is cleared; on return, what this one drew. The screen needs those boxes
// from before and after repainted. A DONE frame is all black.
void nb_boot_render(const nb_boot_scene_t *scene, const nb_boot_frame_t *frame, uint16_t *pixels,
                    nb_boot_box_t boxes[NB_BOOT_REGIONS]);

#ifdef __cplusplus
}
#endif

#endif  // NB_BOOT_RENDER_H
