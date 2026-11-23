#include "nb_boot_render.h"

#include <math.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Timing inside the phases, in seconds (the mockup's numbers).

static const float kFillFrom = 1.95f;  // the name fades in over the grains
static const float kFillFor = 0.5f;
static const float kRippleFrom = 2.0f;
static const float kRippleFor = 0.7f;
static const float kFold = 0.42f;      // the name folds into a line
static const float kMoveEnd = 0.92f;   // the line has split and reached the eyes
static const float kOpenFor = 0.45f;   // the eyes open
static const float kSettleFor = 0.23f; // their glow goes out and they turn avatar white

// ---------------------------------------------------------------------------
// Colours.

typedef struct {
    float r, g, b;
} rgb_t;

static const rgb_t kNameTop = {233, 248, 253};
static const rgb_t kNameBottom = {116, 205, 238};
static const rgb_t kIce = {191, 239, 255};
static const rgb_t kIce2 = {127, 216, 245};   // glow and ripple
static const rgb_t kGrainWait = {154, 166, 171};
static const rgb_t kWhite = {255, 255, 255};
static const rgb_t kLine = {240, 252, 255};
static const rgb_t kEyeGlowing = {242, 251, 255};
static const rgb_t kEyeRim = {122, 122, 122};  // the avatar's rim: its white at 48%
// The three copies of a grain. Added together they are white-ish ice.
static const rgb_t kChannels[3] = {{200, 0, 0}, {0, 230, 0}, {0, 0, 255}};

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

// mulberry32: small, fast and the same on every platform.
static float next_random(uint32_t *state) {
    uint32_t t = (*state += 0x6D2B79F5u);
    t = (t ^ (t >> 15)) * (t | 1u);
    t ^= t + (t ^ (t >> 7)) * (t | 61u);
    return (float)((t ^ (t >> 14)) >> 8) / 16777216.0f;
}

// ---------------------------------------------------------------------------
// The frame: RGB565, every write widens the box of what was drawn.

typedef struct {
    uint16_t *px;
    int w, h;
    nb_boot_box_t box;
} canvas_t;

static void unpack(uint16_t p, float *r, float *g, float *b) {
    const int r5 = (p >> 11) & 31, g6 = (p >> 5) & 63, b5 = p & 31;
    *r = (float)((r5 << 3) | (r5 >> 2));
    *g = (float)((g6 << 2) | (g6 >> 4));
    *b = (float)((b5 << 3) | (b5 >> 2));
}

static uint16_t pack(float r, float g, float b) {
    int ri = (int)(r * (31.0f / 255.0f) + 0.5f);
    int gi = (int)(g * (63.0f / 255.0f) + 0.5f);
    int bi = (int)(b * (31.0f / 255.0f) + 0.5f);
    ri = ri < 0 ? 0 : (ri > 31 ? 31 : ri);
    gi = gi < 0 ? 0 : (gi > 63 ? 63 : gi);
    bi = bi < 0 ? 0 : (bi > 31 ? 31 : bi);
    return (uint16_t)((ri << 11) | (gi << 5) | bi);
}

static void touch_box(canvas_t *c, int x, int y) {
    nb_boot_box_t *b = &c->box;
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
    float r, g, b;
    unpack(*p, &r, &g, &b);
    *p = pack(r + color.r * alpha, g + color.g * alpha, b + color.b * alpha);
    touch_box(c, x, y);
}

// Paints `color` with coverage `alpha` over what is there ("source-over").
static void px_over(canvas_t *c, int x, int y, rgb_t color, float alpha) {
    if (x < 0 || y < 0 || x >= c->w || y >= c->h || alpha <= 0.002f) {
        return;
    }
    if (alpha > 1.0f) {
        alpha = 1.0f;
    }
    uint16_t *p = &c->px[y * c->w + x];
    float r, g, b;
    unpack(*p, &r, &g, &b);
    *p = pack(lerpf(r, color.r, alpha), lerpf(g, color.g, alpha), lerpf(b, color.b, alpha));
    touch_box(c, x, y);
}

// An axis-aligned rectangle at sub-pixel position, added with the share of
// each pixel it covers.
static void add_rect(canvas_t *c, float x0, float y0, float w, float h, rgb_t color, float alpha) {
    if (alpha <= 0.002f) {
        return;
    }
    const float x1 = x0 + w, y1 = y0 + h;
    for (int y = (int)floorf(y0); y < (int)ceilf(y1); ++y) {
        const float cy = fminf((float)y + 1.0f, y1) - fmaxf((float)y, y0);
        for (int x = (int)floorf(x0); x < (int)ceilf(x1); ++x) {
            const float cx = fminf((float)x + 1.0f, x1) - fmaxf((float)x, x0);
            px_add(c, x, y, color, alpha * cx * cy);
        }
    }
}

// How much of a box `2 * half` wide, centred on 0, a gaussian blur of
// `sigma` leaves at `u`: the canvas shadow of a rectangle is the product of
// this across and along it.
static float blurred_box(float u, float half, float sigma) {
    const float k = 1.0f / (sigma * 1.41421356f);
    return 0.5f * (erff((u + half) * k) - erff((u - half) * k));
}

// Signed distance from a pixel centre to a rounded box (negative inside).
static float round_box_distance(float px, float py, float cx, float cy, float half_w,
                                float half_h, float radius) {
    const float qx = fabsf(px - cx) - (half_w - radius);
    const float qy = fabsf(py - cy) - (half_h - radius);
    const float ox = fmaxf(qx, 0.0f), oy = fmaxf(qy, 0.0f);
    return sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0.0f) - radius;
}

// A rounded box with a soft glow under it. `rim` paints the avatar's one
// pixel grey edge around it, for the last frames before the hand-off.
static void glow_box(canvas_t *c, float cx, float cy, float w, float h, float radius, rgb_t fill,
                     float alpha, float glow_alpha, float sigma, float rim) {
    const float half_w = w * 0.5f, half_h = h * 0.5f;
    radius = fminf(radius, fminf(half_w, half_h));
    const float reach = glow_alpha > 0.0f ? 3.0f * sigma : 0.0f;
    const int x0 = (int)floorf(cx - half_w - reach - 2.0f);
    const int x1 = (int)ceilf(cx + half_w + reach + 2.0f);
    const int y0 = (int)floorf(cy - half_h - reach - 2.0f);
    const int y1 = (int)ceilf(cy + half_h + reach + 2.0f);
    for (int y = y0; y <= y1; ++y) {
        const float py = (float)y + 0.5f;
        const float gy = glow_alpha > 0.0f ? blurred_box(py - cy, half_h, sigma) : 0.0f;
        for (int x = x0; x <= x1; ++x) {
            const float px = (float)x + 0.5f;
            if (glow_alpha > 0.0f) {
                px_add(c, x, y, kIce2, glow_alpha * gy * blurred_box(px - cx, half_w, sigma));
            }
            if (rim > 0.0f) {
                const float d = round_box_distance(px, py, cx, cy, half_w + 1.0f, half_h + 1.0f,
                                                   radius + 1.0f);
                px_over(c, x, y, kEyeRim, rim * alpha * clamp01(0.5f - d));
            }
            const float d = round_box_distance(px, py, cx, cy, half_w, half_h, radius);
            px_over(c, x, y, fill, alpha * clamp01(0.5f - d));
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

// The coverage at a sub-pixel position along a row.
static float glyph_alpha_x(const nb_boot_glyph_t *g, float x, int y) {
    const float fx = floorf(x);
    const float u = x - fx;
    const int ix = (int)fx;
    return glyph_alpha(g, ix, y) * (1.0f - u) + glyph_alpha(g, ix + 1, y) * u;
}

// The name's glow: the blurred name in the shadow colour. `rows` squeezes
// it vertically about its middle, as the fold does with the name.
static void draw_glow(const nb_boot_scene_t *s, canvas_t *c, float amount, float rows) {
    const float strength = 0.75f * fminf(1.4f, amount / 8.0f);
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

// The name as its three colour channels, red pulled left and blue right by
// `offset` pixels; at 0 they add up to the name itself.
static void draw_name_channels(const nb_boot_scene_t *s, canvas_t *c, float offset, float alpha) {
    const nb_boot_glyph_t *g = s->glyph;
    const int reach = (int)ceilf(offset) + 1;
    for (int y = 0; y < g->height; ++y) {
        const rgb_t base = name_color(g, (float)y);
        const rgb_t red = {base.r, 0, 0}, green = {0, base.g, 0}, blue = {0, 0, base.b};
        for (int x = -reach; x < g->width + reach; ++x) {
            const int sx = s->name_left + x, sy = s->name_top + y;
            px_add(c, sx, sy, red, alpha * glyph_alpha_x(g, (float)x + offset, y));
            px_add(c, sx, sy, green, alpha * glyph_alpha(g, x, y));
            px_add(c, sx, sy, blue, alpha * glyph_alpha_x(g, (float)x - offset, y));
        }
    }
}

// The name squeezed to `rows` of its height about its middle (the fold);
// every screen row averages the glyph rows it covers, so it does not flicker.
static void draw_name_squeezed(const nb_boot_scene_t *s, canvas_t *c, float rows, float level) {
    const nb_boot_glyph_t *g = s->glyph;
    const float nh = (float)g->height;
    const float hh = fmaxf(1.0f, nh * rows);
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

static void draw_ripple(const nb_boot_scene_t *s, canvas_t *c, float rp) {
    if (rp <= 0.0f || rp >= 1.0f) {
        return;
    }
    const float rx = 20.0f + 130.0f * out_cubic(rp), ry = rx * 0.42f;
    const float cx = s->layout.screen_w * 0.5f;
    const float cy = (float)s->name_top + s->glyph->height * 0.5f;
    const float alpha = (1.0f - rp) * 0.45f;
    const float perimeter = 6.2831853f * sqrtf((rx * rx + ry * ry) * 0.5f);
    const int steps = (int)(perimeter / 0.8f);
    for (int i = 0; i < steps; ++i) {
        const float a = 6.2831853f * (float)i / (float)steps;
        add_rect(c, cx + rx * cosf(a) - 0.5f, cy + ry * sinf(a) - 0.5f, 1.0f, 1.0f, kIce2,
                 alpha * 0.8f);
    }
}

// ---------------------------------------------------------------------------
// Grains.

static void grain_at(const nb_boot_part_t *p, float u, float *x, float *y) {
    const float e = in_out_cubic(u), iu = 1.0f - e;
    *x = iu * iu * p->sx + 2.0f * iu * e * p->cx + e * e * p->tx;
    *y = iu * iu * p->sy + 2.0f * iu * e * p->cy + e * e * p->ty;
}

static void draw_build(const nb_boot_scene_t *s, canvas_t *c, float t) {
    const float fill = prog(t, kFillFrom, kFillFor);

    // Each grain lights up out of the black only just before it flies, so the
    // screen never fills up with dots.
    for (int i = 0; i < s->part_count; ++i) {
        const nb_boot_part_t *p = &s->parts[i];
        if (t >= p->start) {
            continue;
        }
        const float a = prog(t, p->start - 0.4f, 0.35f) * (0.45f + 0.2f * sinf(t * 9.0f + p->phase));
        add_rect(c, p->sx, p->sy, 1.0f, 1.0f, kGrainWait, a);
    }

    for (int k = -1; k <= 1; ++k) {
        const rgb_t color = kChannels[k + 1];
        for (int i = 0; i < s->part_count; ++i) {
            const nb_boot_part_t *p = &s->parts[i];
            const float raw = (t - p->start) / p->flight;
            if (raw <= 0.0f) {
                continue;
            }
            const float u = clamp01(raw);
            float x, y;
            grain_at(p, u, &x, &y);
            if (raw < 1.0f) {
                const float apart = (float)k * 7.0f * (1.0f - u) * (1.0f - u);
                float tx, ty;
                grain_at(p, clamp01(u - 0.06f), &tx, &ty);
                add_rect(c, tx + apart * 1.3f, ty, 1.0f, 1.0f, color, 0.3f * (1.0f - fill));
                add_rect(c, x + apart, y, 1.0f, 1.0f, color, 0.95f * (1.0f - fill));
            } else {
                if (p->stub) {
                    x += sinf(t * 55.0f + p->phase) * 2.2f * (1.0f - prog(t, 2.15f, 0.4f));
                }
                const float a = (0.55f + 0.45f * (1.0f - prog(t, p->start + p->flight, 0.3f))) *
                                (1.0f - fill * 0.85f);
                add_rect(c, x, y, 1.0f, 1.0f, color, a);
            }
        }
    }

    // A small flash where each grain lands.
    for (int i = 0; i < s->part_count; ++i) {
        const nb_boot_part_t *p = &s->parts[i];
        const float landed = prog(t, p->start + p->flight, 0.25f);
        if (landed > 0.0f && landed < 1.0f) {
            add_rect(c, p->tx - 0.5f, p->ty - 0.5f, 2.0f, 2.0f, kWhite, (1.0f - landed) * 0.45f);
        }
    }

    if (fill > 0.0f) {
        const float glow = 6.0f * fill * (1.0f - prog(t, 2.5f, 0.3f));
        if (fill < 1.0f) {
            draw_glow(s, c, glow * fill, 1.0f);
            draw_name_channels(s, c, 3.5f * (1.0f - out_cubic(fill)), fill);
        } else {
            draw_name(s, c, 1.0f, -1.0f, glow);
        }
    }
    draw_ripple(s, c, prog(t, kRippleFrom, kRippleFor));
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
        draw_glow(s, c, (6.0f + 10.0f * sq) * bright, fmaxf(0.3f, 1.0f - sq));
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
    const float open = out_back(prog(ft, kMoveEnd, kOpenFor));
    const float settle = prog(ft, kMoveEnd + kOpenFor, kSettleFor);
    const rgb_t fill = mix(kEyeGlowing, kWhite, settle);
    const nb_boot_eye_t *eyes[2] = {le, re};
    const float centers[2][2] = {{lx, ly}, {rx, ry}};
    for (int i = 0; i < 2; ++i) {
        const float h = lerpf(2.5f, (float)eyes[i]->height, open);
        glow_box(c, centers[i][0], centers[i][1], (float)eyes[i]->width, fmaxf(2.5f, h),
                 (float)eyes[i]->radius, fill, 1.0f, 0.6f * (1.0f - settle), 6.0f, settle);
    }
}

static void draw_dots(const nb_boot_scene_t *s, canvas_t *c, const nb_boot_frame_t *f) {
    if (f->dots_alpha <= 0.0f) {
        return;
    }
    const float r = 1.6f, sigma = 3.0f;
    const float peak = r * r / (2.0f * sigma * sigma);  // a small disc blurred is about a point
    for (int k = 0; k < NB_BOOT_STAGES; ++k) {
        const float cx = s->layout.screen_w * 0.5f + ((float)k - 1.5f) * 12.0f;
        const float cy = (float)s->layout.dots_y;
        const float lit = f->dots[k];
        for (int y = (int)(cy - 9.0f); y <= (int)(cy + 9.0f); ++y) {
            for (int x = (int)(cx - 9.0f); x <= (int)(cx + 9.0f); ++x) {
                const float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy;
                const float d2 = dx * dx + dy * dy;
                const float cover = clamp01(r + 0.5f - sqrtf(d2));
                if (lit > 0.0f) {
                    px_add(c, x, y, kIce2,
                           f->dots_alpha * lit * peak * expf(-d2 / (2.0f * sigma * sigma)));
                }
                px_over(c, x, y, kIce2, f->dots_alpha * 0.16f * cover);
                px_over(c, x, y, kIce, f->dots_alpha * lit * cover);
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
                        const nb_boot_glyph_t *glyph, uint32_t seed) {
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

    int lit = 0;
    for (int i = 0; i < glyph->width * glyph->height; ++i) {
        lit += glyph->alpha[i] > 120;
    }
    if (lit == 0) {
        return true;
    }
    const float keep = fminf(1.0f, (float)NB_BOOT_PARTS_MAX / (float)lit);
    uint32_t rng = seed;
    const float span = (float)(glyph->width > 1 ? glyph->width - 1 : 1);
    for (int y = 0; y < glyph->height; ++y) {
        for (int x = 0; x < glyph->width; ++x) {
            if (glyph->alpha[y * glyph->width + x] <= 120 || next_random(&rng) >= keep ||
                scene->part_count >= NB_BOOT_PARTS_MAX) {
                continue;
            }
            nb_boot_part_t *p = &scene->parts[scene->part_count++];
            p->tx = (float)(scene->name_left + x);
            p->ty = (float)(scene->name_top + y);
            // From anywhere on the screen, along a curve bowed to one side.
            p->sx = next_random(&rng) * (float)layout->screen_w;
            p->sy = next_random(&rng) * (float)layout->screen_h;
            const float dx = p->tx - p->sx, dy = p->ty - p->sy;
            float len = sqrtf(dx * dx + dy * dy);
            if (len < 1.0f) {
                len = 1.0f;
            }
            const float bow = (next_random(&rng) - 0.5f) * 0.9f * len;
            p->cx = (p->sx + p->tx) * 0.5f - dy / len * bow;
            p->cy = (p->sy + p->ty) * 0.5f + dx / len * bow;
            // The name fills from left to right, loosely.
            const float jitter = next_random(&rng);
            p->start = 0.5f + ((float)x / span) * 0.45f + jitter * 0.25f;
            p->flight = 0.75f + jitter * 0.3f;
            p->phase = next_random(&rng) * 6.28f;
            p->stub = next_random(&rng) < 0.06f;
        }
    }
    return true;
}

void nb_boot_render(const nb_boot_scene_t *scene, const nb_boot_frame_t *frame,
                    uint16_t *pixels, nb_boot_box_t *drawn) {
    canvas_t c = {pixels, scene->layout.screen_w, scene->layout.screen_h, {0, 0, -1, -1}};
    memset(pixels, 0, sizeof(uint16_t) * (size_t)c.w * (size_t)c.h);
    switch (frame->phase) {
        case NB_BOOT_PHASE_BUILD:
            if (scene->glyph != NULL) {
                draw_build(scene, &c, frame->build_s);
            }
            break;
        case NB_BOOT_PHASE_NAME:
            if (scene->glyph != NULL) {
                draw_name(scene, &c, frame->level, prog(frame->name_s, 0.05f, 0.6f),
                          8.0f * prog(frame->name_s, 0.0f, 0.3f));
            }
            break;
        case NB_BOOT_PHASE_FINALE:
            if (scene->glyph != NULL) {
                draw_finale(scene, &c, frame->finale_s, frame->level);
            }
            break;
        case NB_BOOT_PHASE_DONE:
            *drawn = c.box;
            return;
    }
    draw_dots(scene, &c, frame);
    *drawn = c.box;
}
