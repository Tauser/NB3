#include "nb_boot_render.h"

#include <math.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Timing inside the phases, in seconds (the mockup's numbers).

static const float kLineFor = 0.5f;     // the line grows to the name's width
static const float kOpenFor = 0.6f;     // then opens into the name
static const float kLineFadeFor = 0.3f; // while the line itself fades
static const float kGlowFrom = 0.6f;    // the name's glow eases from strong to resting
static const float kGlowFor = 0.8f;
static const float kSweepFrom = 1.2f;   // the highlight crosses the name
static const float kSweepFor = 0.6f;
static const float kGlowStrong = 8.0f;  // the glow while the name opens and folds
static const float kGlowRest = 2.8f;    // the glow while it waits

static const float kFold = 0.42f;       // the name folds into a line
static const float kMoveEnd = 0.85f;    // the line has split and reached the eyes
static const float kEyesFor = 0.4f;     // the eyes open
static const float kSettleFor = 0.25f;  // their glow goes out and they turn avatar white
static const float kBlinkFrom = 1.5f;   // one blink before the avatar takes over
static const float kBlinkFor = 0.22f;
static const float kBlinkDepth = 0.92f;

// ---------------------------------------------------------------------------
// Colours.

typedef struct {
    float r, g, b;
} rgb_t;

static const rgb_t kNameTop = {233, 248, 253};
static const rgb_t kNameBottom = {116, 205, 238};
static const rgb_t kIce = {191, 239, 255};
static const rgb_t kIce2 = {127, 216, 245};   // glow
static const rgb_t kWhite = {255, 255, 255};
static const rgb_t kLine = {240, 252, 255};
static const rgb_t kEyeGlowing = {242, 251, 255};
static const rgb_t kEyeRim = {122, 122, 122};  // the avatar's rim: its white at 48%

// ---------------------------------------------------------------------------
// Small maths.

static float clamp01(float x) {
    return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
}
static float lerpf(float a, float b, float u) {
    return a + (b - a) * u;
}
static float prog(float t, float from, float length) {
    return clamp01((t - from) / length);
}
static float in_out_cubic(float x) {
    if (x < 0.5f) {
        return 4.0f * x * x * x;
    }
    const float f = -2.0f * x + 2.0f;
    return 1.0f - f * f * f * 0.5f;
}
static float out_cubic(float x) {
    const float f = 1.0f - x;
    return 1.0f - f * f * f;
}
// Dips a little below zero first: the name grows ~5% before folding, and
// that anticipation is what makes the fold read as meant.
static float in_back(float x) {
    return 2.2f * x * x * x - 1.2f * x * x;
}
static float out_back(float x) {
    const float c1 = 1.4f;
    const float c3 = c1 + 1.0f;
    const float f = x - 1.0f;
    return 1.0f + c3 * f * f * f + c1 * f * f;
}
static rgb_t mix(rgb_t a, rgb_t b, float u) {
    rgb_t out = {lerpf(a.r, b.r, u), lerpf(a.g, b.g, u), lerpf(a.b, b.b, u)};
    return out;
}

// ---------------------------------------------------------------------------
// The frame: RGB565, every write widens the box of what was drawn.

typedef struct {
    uint16_t *px;
    int w, h;
    nb_boot_box_t *box;  // grows to cover what is drawn
} canvas_t;

// Pixels are mixed in integers: this runs tens of thousands of times a frame.
// A channel is 0..255 with 4 fractional bits (0..4080) until it is rounded to
// RGB565, so faint additions are not lost to rounding twice.
#define CH_MAX 4080
static int from5(int v) {
    return ((v << 3) | (v >> 2)) << 4;
}
static int from6(int v) {
    return ((v << 2) | (v >> 4)) << 4;
}
static int ch_clamp(int v) {
    return v > CH_MAX ? CH_MAX : v;
}
// round(v / 16 * 31 / 255) and round(v / 16 * 63 / 255), but at exact halves.
static uint16_t pack(int r, int g, int b) {
    return (uint16_t)((((r * 249 + 16224) >> 15) << 11) | (((g * 253 + 8080) >> 14) << 5) |
                      ((b * 249 + 16224) >> 15));
}

static void touch_box(canvas_t *c, int x, int y) {
    nb_boot_box_t *b = c->box;
    if (b->x1 < b->x0) {
        b->x0 = b->x1 = x;
        b->y0 = b->y1 = y;
        return;
    }
    if (x < b->x0) b->x0 = x;
    if (x > b->x1) b->x1 = x;
    if (y < b->y0) b->y0 = y;
    if (y > b->y1) b->y1 = y;
}

// Adds `color * alpha` (the canvas "lighter" mode).
static void px_add(canvas_t *c, int x, int y, rgb_t color, float alpha) {
    if (x < 0 || y < 0 || x >= c->w || y >= c->h || alpha <= 0.002f) {
        return;
    }
    uint16_t *p = &c->px[y * c->w + x];
    const int v = *p;
    const float k = alpha * 16.0f;
    *p = pack(ch_clamp(from5(v >> 11) + (int)(color.r * k + 0.5f)),
              ch_clamp(from6((v >> 5) & 63) + (int)(color.g * k + 0.5f)),
              ch_clamp(from5(v & 31) + (int)(color.b * k + 0.5f)));
    touch_box(c, x, y);
}

// Paints `color` with coverage `alpha` over what is there ("source-over").
static void px_over(canvas_t *c, int x, int y, rgb_t color, float alpha) {
    if (x < 0 || y < 0 || x >= c->w || y >= c->h || alpha <= 0.002f) {
        return;
    }
    const int a = alpha >= 1.0f ? 256 : (int)(alpha * 256.0f + 0.5f);
    uint16_t *p = &c->px[y * c->w + x];
    const int v = *p;
    const int keep = 256 - a;
    *p = pack((from5(v >> 11) * keep + (int)(color.r * 16.0f + 0.5f) * a + 128) >> 8,
              (from6((v >> 5) & 63) * keep + (int)(color.g * 16.0f + 0.5f) * a + 128) >> 8,
              (from5(v & 31) * keep + (int)(color.b * 16.0f + 0.5f) * a + 128) >> 8);
    touch_box(c, x, y);
}

// fminf and fmaxf are library calls on the ESP32-S3; these inline.
static float min_f(float a, float b) {
    return a < b ? a : b;
}
static float max_f(float a, float b) {
    return a > b ? a : b;
}

// How much of a box `2 * half` wide, centred on 0, a gaussian blur of
// `sigma` leaves at `u`: the canvas shadow of a rectangle is the product of
// this across and along it.
static float blurred_box(float u, float half, float sigma) {
    const float k = 1.0f / (sigma * 1.41421356f);
    return 0.5f * (erff((u + half) * k) - erff((u - half) * k));
}

// Signed distance from a pixel centre to a rounded box (negative inside). The
// square root is only needed beyond a corner.
static float round_box_distance(float px, float py, float cx, float cy, float half_w,
                                float half_h, float radius) {
    const float qx = fabsf(px - cx) - (half_w - radius);
    const float qy = fabsf(py - cy) - (half_h - radius);
    if (qx <= 0.0f || qy <= 0.0f) {
        return max_f(qx, qy) - radius;
    }
    return sqrtf(qx * qx + qy * qy) - radius;
}

// Columns of a glow worked out at a time: the blur across a box is the same
// on every row, so it is computed once per column of a strip.
#define GLOW_STRIP 64

// A rounded box with a soft glow under it. `rim` paints the avatar's one
// pixel grey edge around it, for the last frames before the hand-off.
static void glow_box(canvas_t *c, float cx, float cy, float w, float h, float radius, rgb_t fill,
                     float alpha, float glow_alpha, float sigma, float rim) {
    const float half_w = w * 0.5f, half_h = h * 0.5f;
    radius = min_f(radius, min_f(half_w, half_h));
    const bool glow = glow_alpha > 0.0f;
    const float reach = glow ? 3.0f * sigma : 0.0f;
    int x0 = (int)floorf(cx - half_w - reach - 2.0f);
    int x1 = (int)ceilf(cx + half_w + reach + 2.0f);
    int y0 = (int)floorf(cy - half_h - reach - 2.0f);
    int y1 = (int)ceilf(cy + half_h + reach + 2.0f);
    x0 = x0 < 0 ? 0 : x0;
    y0 = y0 < 0 ? 0 : y0;
    x1 = x1 >= c->w ? c->w - 1 : x1;
    y1 = y1 >= c->h ? c->h - 1 : y1;
    // The box and its rim cover nothing 1.5 px or more past its sides.
    const float edge_x = half_w + 1.5f, edge_y = half_h + 1.5f;
    for (int sx = x0; sx <= x1; sx += GLOW_STRIP) {
        const int ex = sx + GLOW_STRIP - 1 < x1 ? sx + GLOW_STRIP - 1 : x1;
        float gx[GLOW_STRIP];
        if (glow) {
            for (int x = sx; x <= ex; ++x) {
                gx[x - sx] = blurred_box((float)x + 0.5f - cx, half_w, sigma);
            }
        }
        for (int y = y0; y <= y1; ++y) {
            const float py = (float)y + 0.5f;
            const float gy = glow ? glow_alpha * blurred_box(py - cy, half_h, sigma) : 0.0f;
            const bool near_row = fabsf(py - cy) < edge_y;
            for (int x = sx; x <= ex; ++x) {
                const float px = (float)x + 0.5f;
                if (glow) {
                    px_add(c, x, y, kIce2, gy * gx[x - sx]);
                }
                if (!near_row || fabsf(px - cx) >= edge_x) {
                    continue;
                }
                if (rim > 0.0f) {
                    const float d = round_box_distance(px, py, cx, cy, half_w + 1.0f,
                                                       half_h + 1.0f, radius + 1.0f);
                    px_over(c, x, y, kEyeRim, rim * alpha * clamp01(0.5f - d));
                }
                const float d = round_box_distance(px, py, cx, cy, half_w, half_h, radius);
                px_over(c, x, y, fill, alpha * clamp01(0.5f - d));
            }
        }
    }
}

// The canvas glowLine: a 2.5 px bar with a wide soft glow.
static void glow_line(canvas_t *c, float x0, float x1, float y, float alpha) {
    if (x1 <= x0 || alpha <= 0.0f) {
        return;
    }
    glow_box(c, (x0 + x1) * 0.5f, y, x1 - x0, 2.5f, 0.0f, kLine, alpha, alpha, 5.0f, 0.0f);
}

// ---------------------------------------------------------------------------
// The name.

static rgb_t name_color(const nb_boot_glyph_t *g, float row) {
    return mix(kNameTop, kNameBottom, clamp01((row - g->em_center_y) / g->em + 0.5f));
}

static float glyph_alpha(const nb_boot_glyph_t *g, int x, int y) {
    if (x < 0 || y < 0 || x >= g->width || y >= g->height) {
        return 0.0f;
    }
    return (float)g->alpha[y * g->width + x] * (1.0f / 255.0f);
}


// The name's glow: the blurred name in the shadow colour. `rows` squeezes
// it vertically about its middle, as the fold does with the name.
static void draw_glow(const nb_boot_scene_t *s, canvas_t *c, float amount, float rows) {
    const float strength = 0.75f * min_f(1.4f, amount / 8.0f);
    if (strength <= 0.002f) {
        return;
    }
    const int gw = s->glyph->width + 2 * NB_BOOT_GLOW_PAD;
    const int gh = s->glyph->height + 2 * NB_BOOT_GLOW_PAD;
    const float mid = (float)s->name_top + s->glyph->height * 0.5f;
    const float half = gh * 0.5f * rows;
    const int left = s->name_left - NB_BOOT_GLOW_PAD;
    for (int y = (int)floorf(mid - half); y <= (int)ceilf(mid + half); ++y) {
        const int gy = (int)floorf(((float)y + 0.5f - mid) / rows + gh * 0.5f);
        if (gy < 0 || gy >= gh) {
            continue;
        }
        const uint8_t *row = &s->glow[gy * gw];
        for (int gx = 0; gx < gw; ++gx) {
            if (row[gx] != 0) {
                px_add(c, left + gx, y, kIce2, strength * row[gx] * (1.0f / 255.0f));
            }
        }
    }
}

// Where the band of light is along its way across the name, for a pixel:
// 0 none .. 1 its brightest line. The band leans like the mockup's gradient.
static float sweep_light(const nb_boot_scene_t *s, float sweep, float px, float py) {
    if (sweep <= 0.0f || sweep >= 1.0f) {
        return 0.0f;
    }
    const float left = (float)s->name_left, right = (float)(s->name_left + s->glyph->width);
    const float top = (float)s->name_top, bottom = (float)(s->name_top + s->glyph->height);
    const float bx = lerpf(left - 50.0f, right + 50.0f, sweep);
    const float dx = 40.0f, dy = top - bottom;
    const float q = ((px - (bx - 26.0f)) * dx + (py - bottom) * dy) / (dx * dx + dy * dy);
    if (q <= 0.0f || q >= 1.0f) {
        return 0.0f;
    }
    return q < 0.5f ? 2.0f * q : 2.0f * (1.0f - q);
}

static void draw_name(const nb_boot_scene_t *s, canvas_t *c, float level, float sweep,
                      float glow) {
    draw_glow(s, c, glow * level, 1.0f);
    const nb_boot_glyph_t *g = s->glyph;
    for (int y = 0; y < g->height; ++y) {
        const rgb_t base = name_color(g, (float)y);
        for (int x = 0; x < g->width; ++x) {
            const float a = glyph_alpha(g, x, y);
            if (a <= 0.0f) {
                continue;
            }
            const int sx = s->name_left + x, sy = s->name_top + y;
            const float light = sweep_light(s, sweep, (float)sx + 0.5f, (float)sy + 0.5f);
            px_over(c, sx, sy, light > 0.0f ? mix(base, kWhite, light) : base, a * level);
        }
    }
}

// The name squeezed to `rows` of its height about its middle (the fold);
// every screen row averages the glyph rows it covers, so it does not flicker.
static void draw_name_squeezed(const nb_boot_scene_t *s, canvas_t *c, float rows, float level) {
    const nb_boot_glyph_t *g = s->glyph;
    const float nh = (float)g->height;
    const float hh = max_f(1.0f, nh * rows);
    const float k = hh / nh;
    const float mid = (float)s->name_top + nh * 0.5f;
    const float top = mid - hh * 0.5f;
    const int samples = k >= 1.0f ? 1 : (int)ceilf(1.0f / k);
    for (int y = (int)floorf(top); y <= (int)ceilf(top + hh); ++y) {
        const float from = ((float)y - top) / k;
        const float to = ((float)y + 1.0f - top) / k;
        const rgb_t color = name_color(g, (from + to) * 0.5f);
        for (int x = 0; x < g->width; ++x) {
            float a = 0.0f;
            for (int i = 0; i < samples; ++i) {
                const float row = from + (to - from) * ((float)i + 0.5f) / (float)samples;
                if (row >= 0.0f && row < nh) {
                    a += glyph_alpha(g, x, (int)row);
                }
            }
            px_over(c, s->name_left + x, y, color, level * a / (float)samples);
        }
    }
}

// ---------------------------------------------------------------------------
// The intro: a line of light that opens into the name.

static void draw_intro(const nb_boot_scene_t *s, canvas_t *c, float t) {
    const float width = (float)s->glyph->width;
    const float left = (float)s->name_left, right = left + width;
    const float mid_x = s->layout.screen_w * 0.5f;
    const float mid_y = (float)s->name_top + s->glyph->height * 0.5f;
    if (t < kLineFor) {
        const float half = max_f(1.0f, width * 0.5f * out_cubic(t / kLineFor));
        glow_line(c, mid_x - half, mid_x + half, mid_y, min_f(1.0f, t * 5.0f));
        return;
    }
    const float open = prog(t, kLineFor, kOpenFor);
    const float glow = lerpf(kGlowStrong, kGlowRest, prog(t, kGlowFrom, kGlowFor));
    if (open < 1.0f) {
        // Opening overshoots a little, like the eyes do.
        const float rows = max_f(0.02f, out_back(open));
        draw_glow(s, c, glow, rows);
        draw_name_squeezed(s, c, rows, 1.0f);
    } else {
        draw_name(s, c, 1.0f, prog(t, kSweepFrom, kSweepFor), glow);
    }
    glow_line(c, left, right, mid_y, 1.0f - prog(t, kLineFor, kLineFadeFor));
}

// ---------------------------------------------------------------------------
// The finale: fold, line, eyes.

static void eye_center(const nb_boot_eye_t *e, float *cx, float *cy) {
    *cx = (float)e->left + e->width * 0.5f;
    *cy = (float)e->top + e->height * 0.5f;
}

static void draw_finale(const nb_boot_scene_t *s, canvas_t *c, float ft, float level) {
    const nb_boot_glyph_t *g = s->glyph;
    const float left = (float)s->name_left, right = (float)(s->name_left + g->width);
    const float mid_y = (float)s->name_top + g->height * 0.5f;
    const float mid_x = s->layout.screen_w * 0.5f;
    // Left eye first, whatever order the layout gives.
    const nb_boot_eye_t *le = &s->layout.eyes[0], *re = &s->layout.eyes[1];
    if (re->left < le->left) {
        const nb_boot_eye_t *swap = le;
        le = re;
        re = swap;
    }
    float lx, ly, rx, ry;
    eye_center(le, &lx, &ly);
    eye_center(re, &rx, &ry);

    if (ft < kFold) {
        const float sq = in_back(ft / kFold);
        const float bright = lerpf(level, 1.0f, clamp01(ft / 0.2f));
        draw_glow(s, c, lerpf(kGlowRest, kGlowStrong, ft / kFold) * bright,
                  max_f(0.3f, 1.0f - sq));
        draw_name_squeezed(s, c, 1.0f - sq, bright);
        if (sq > 0.5f) {
            glow_line(c, left, right, mid_y, (sq - 0.5f) * 2.0f);
        }
        return;
    }
    if (ft < kMoveEnd) {
        const float u = in_out_cubic(prog(ft, kFold, kMoveEnd - kFold));
        glow_line(c, lerpf(left, (float)le->left, u), lerpf(mid_x - 2.0f, (float)(le->left + le->width), u),
                  lerpf(mid_y, ly, u), 1.0f);
        glow_line(c, lerpf(mid_x + 2.0f, (float)re->left, u), lerpf(right, (float)(re->left + re->width), u),
                  lerpf(mid_y, ry, u), 1.0f);
        return;
    }
    const float open = out_back(prog(ft, kMoveEnd, kEyesFor));
    const float settle = prog(ft, kMoveEnd + kEyesFor, kSettleFor);
    const float blink = ft > kBlinkFrom && ft < kBlinkFrom + kBlinkFor
                            ? sinf(3.14159265f * (ft - kBlinkFrom) / kBlinkFor)
                            : 0.0f;
    const rgb_t fill = mix(kEyeGlowing, kWhite, settle);
    const nb_boot_eye_t *eyes[2] = {le, re};
    const float centers[2][2] = {{lx, ly}, {rx, ry}};
    for (int i = 0; i < 2; ++i) {
        const float h =
            lerpf(2.5f, (float)eyes[i]->height, open) * (1.0f - kBlinkDepth * blink);
        glow_box(c, centers[i][0], centers[i][1], (float)eyes[i]->width, max_f(2.5f, h),
                 (float)eyes[i]->radius, fill, 1.0f, 0.6f * (1.0f - settle), 6.0f, settle);
    }
}

#define DOT_RADIUS 1.6f
#define DOT_SIGMA 3.0f

static float dot_x(const nb_boot_scene_t *s, int k) {
    return s->layout.screen_w * 0.5f + ((float)k - 1.5f) * 12.0f;
}

// The top left of a dot's square and the dot's offset in it are the same for
// every dot (12 px apart), so its glow and edge are one table each.
static void build_dots(nb_boot_scene_t *s) {
    const float cx = dot_x(s, 0), cy = (float)s->layout.dots_y;
    const int left = (int)(cx - (float)(NB_BOOT_DOT_SPAN / 2));
    const int top = (int)(cy - (float)(NB_BOOT_DOT_SPAN / 2));
    for (int j = 0; j < NB_BOOT_DOT_SPAN; ++j) {
        for (int i = 0; i < NB_BOOT_DOT_SPAN; ++i) {
            const float dx = (float)(left + i) + 0.5f - cx, dy = (float)(top + j) + 0.5f - cy;
            const float d2 = dx * dx + dy * dy;
            s->dot_glow[j * NB_BOOT_DOT_SPAN + i] = expf(-d2 / (2.0f * DOT_SIGMA * DOT_SIGMA));
            s->dot_cover[j * NB_BOOT_DOT_SPAN + i] = clamp01(DOT_RADIUS + 0.5f - sqrtf(d2));
        }
    }
}

static void draw_dots(const nb_boot_scene_t *s, canvas_t *c, const nb_boot_frame_t *f) {
    if (f->dots_alpha <= 0.0f) {
        return;
    }
    // A small disc blurred is about a point of this height.
    const float peak = DOT_RADIUS * DOT_RADIUS / (2.0f * DOT_SIGMA * DOT_SIGMA);
    const float cy = (float)s->layout.dots_y;
    const int top = (int)(cy - (float)(NB_BOOT_DOT_SPAN / 2));
    for (int k = 0; k < NB_BOOT_STAGES; ++k) {
        const int left = (int)(dot_x(s, k) - (float)(NB_BOOT_DOT_SPAN / 2));
        const float lit = f->dots[k];
        for (int j = 0; j < NB_BOOT_DOT_SPAN; ++j) {
            for (int i = 0; i < NB_BOOT_DOT_SPAN; ++i) {
                const int x = left + i, y = top + j;
                const float cover = s->dot_cover[j * NB_BOOT_DOT_SPAN + i];
                if (lit > 0.0f) {
                    px_add(c, x, y, kIce2,
                           f->dots_alpha * lit * peak * s->dot_glow[j * NB_BOOT_DOT_SPAN + i]);
                }
                if (cover > 0.0f) {
                    px_over(c, x, y, kIce2, f->dots_alpha * 0.16f * cover);
                    px_over(c, x, y, kIce, f->dots_alpha * lit * cover);
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------

// Three box passes come close to a gaussian, done in place one line at a time.
static void blur_line(uint8_t *data, int count, int stride, int radius) {
    uint8_t line[NB_BOOT_GLOW_W > NB_BOOT_GLOW_H ? NB_BOOT_GLOW_W : NB_BOOT_GLOW_H];
    for (int i = 0; i < count; ++i) {
        line[i] = data[i * stride];
    }
    const int width = 2 * radius + 1;
    int sum = 0;
    for (int i = -radius; i <= radius; ++i) {
        sum += (i >= 0 && i < count) ? line[i] : 0;
    }
    for (int i = 0; i < count; ++i) {
        data[i * stride] = (uint8_t)((sum + width / 2) / width);
        const int out = i - radius, in = i + radius + 1;
        sum -= (out >= 0) ? line[out] : 0;
        sum += (in < count) ? line[in] : 0;
    }
}

static void build_glow(nb_boot_scene_t *s) {
    const nb_boot_glyph_t *g = s->glyph;
    const int gw = g->width + 2 * NB_BOOT_GLOW_PAD, gh = g->height + 2 * NB_BOOT_GLOW_PAD;
    memset(s->glow, 0, sizeof(s->glow));
    for (int y = 0; y < g->height; ++y) {
        memcpy(&s->glow[(y + NB_BOOT_GLOW_PAD) * gw + NB_BOOT_GLOW_PAD], &g->alpha[y * g->width],
               (size_t)g->width);
    }
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < gh; ++y) {
            blur_line(&s->glow[y * gw], gw, 1, 3);
        }
        for (int x = 0; x < gw; ++x) {
            blur_line(&s->glow[x], gh, gw, 3);
        }
    }
}

bool nb_boot_scene_init(nb_boot_scene_t *scene, const nb_boot_layout_t *layout,
                        const nb_boot_glyph_t *glyph) {
    memset(scene, 0, sizeof(*scene));
    if (glyph == NULL || glyph->alpha == NULL || glyph->width <= 0 || glyph->height <= 0 ||
        glyph->width > NB_BOOT_GLYPH_MAX_W || glyph->height > NB_BOOT_GLYPH_MAX_H ||
        glyph->width > layout->screen_w || glyph->height > layout->screen_h || glyph->em <= 0.0f) {
        return false;
    }
    scene->layout = *layout;
    scene->glyph = glyph;
    scene->name_left = (layout->screen_w - glyph->width) / 2;
    scene->name_top = (int)lroundf(layout->name_center_y - glyph->height * 0.5f);
    build_glow(scene);
    build_dots(scene);
    return true;
}

void nb_boot_clear_all(nb_boot_box_t boxes[NB_BOOT_REGIONS], int screen_w, int screen_h) {
    for (int k = 0; k < NB_BOOT_REGIONS; ++k) {
        boxes[k] = (nb_boot_box_t){0, 0, -1, -1};
    }
    boxes[NB_BOOT_REGION_SCENE] = (nb_boot_box_t){0, 0, screen_w - 1, screen_h - 1};
}

static void clear_box(uint16_t *pixels, int w, int h, nb_boot_box_t b) {
    b.x0 = b.x0 < 0 ? 0 : b.x0;
    b.y0 = b.y0 < 0 ? 0 : b.y0;
    b.x1 = b.x1 >= w ? w - 1 : b.x1;
    b.y1 = b.y1 >= h ? h - 1 : b.y1;
    if (b.x1 < b.x0) {
        return;
    }
    for (int y = b.y0; y <= b.y1; ++y) {
        memset(&pixels[y * w + b.x0], 0, sizeof(uint16_t) * (size_t)(b.x1 - b.x0 + 1));
    }
}

void nb_boot_render(const nb_boot_scene_t *scene, const nb_boot_frame_t *frame, uint16_t *pixels,
                    nb_boot_box_t boxes[NB_BOOT_REGIONS]) {
    const int w = scene->layout.screen_w, h = scene->layout.screen_h;
    for (int k = 0; k < NB_BOOT_REGIONS; ++k) {
        clear_box(pixels, w, h, boxes[k]);
        boxes[k] = (nb_boot_box_t){0, 0, -1, -1};
    }
    canvas_t c = {pixels, w, h, &boxes[NB_BOOT_REGION_SCENE]};
    switch (frame->phase) {
        case NB_BOOT_PHASE_INTRO:
            if (scene->glyph != NULL) {
                draw_intro(scene, &c, frame->intro_s);
            }
            break;
        case NB_BOOT_PHASE_NAME:
            if (scene->glyph != NULL) {
                draw_name(scene, &c, frame->level, -1.0f, kGlowRest);
            }
            break;
        case NB_BOOT_PHASE_FINALE:
            if (scene->glyph != NULL) {
                draw_finale(scene, &c, frame->finale_s, frame->level);
            }
            break;
        case NB_BOOT_PHASE_DONE:
            return;
    }
    c.box = &boxes[NB_BOOT_REGION_DOTS];
    draw_dots(scene, &c, frame);
}
