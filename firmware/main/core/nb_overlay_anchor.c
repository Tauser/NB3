#include "nb_overlay_anchor.h"

#include <math.h>

// The face scale breathes and leans with the head pitch; the overlay follows
// it only partly, so a pulse of the face does not make the adornment throb.
#define FOLLOW_SCALE 0.5f

void nb_overlay_anchor_from_pose(const nb_avatar_pose_t *pose, float design_scale,
                                 nb_overlay_anchor_t *out) {
    const float mid_x = 0.5f * (pose->left_eye.x + pose->right_eye.x);
    const float mid_y = 0.5f * (pose->left_eye.y + pose->right_eye.y);
    const float face = pose->face_scale;
    out->dx = (pose->face_x + mid_x) * design_scale * face;
    out->dy = (pose->face_y + mid_y) * design_scale * face;
    out->scale = NB_OVERLAY_SIZE * (1.0f + (face - 1.0f) * FOLLOW_SCALE);
}

// Pushes the point (px, py) inside the arc of radius r centred at (ax, ay),
// when it lies beyond that centre on both axes (sx, sy: which way is outward).
static void fit_corner(float px, float py, float ax, float ay, float sx, float sy, float r,
                       float *shift_x, float *shift_y) {
    const float ox = (px - ax) * sx;
    const float oy = (py - ay) * sy;
    if (ox <= 0.0f || oy <= 0.0f) {
        return;
    }
    const float d = sqrtf(ox * ox + oy * oy);
    if (d <= r) {
        return;
    }
    const float k = (d - r) / d;
    *shift_x -= ox * k * sx;
    *shift_y -= oy * k * sy;
}

void nb_overlay_clamp_anchor(const nb_overlay_rect_t *extent, const nb_overlay_screen_t *screen,
                             nb_overlay_anchor_t *anchor) {
    const float m = screen->margin;
    const float x_lo = m, y_lo = m;
    const float x_hi = screen->w - m, y_hi = screen->h - m;
    const float cx = screen->w * 0.5f;
    const float cy = screen->h * 0.5f;
    const float s = anchor->scale;
    // Pull back from the right and bottom edges first, then push in from the
    // left and top, so an extent too big for the screen keeps its top left.
    float shift_x = 0.0f;
    float shift_y = 0.0f;
    const float right = cx + anchor->dx + extent->x1 * s;
    const float bottom = cy + anchor->dy + extent->y1 * s;
    if (right > x_hi) {
        shift_x = x_hi - right;
    }
    if (bottom > y_hi) {
        shift_y = y_hi - bottom;
    }
    const float left = cx + anchor->dx + shift_x + extent->x0 * s;
    const float top = cy + anchor->dy + shift_y + extent->y0 * s;
    if (left < x_lo) {
        shift_x += x_lo - left;
    }
    if (top < y_lo) {
        shift_y += y_lo - top;
    }

    // The curve inset by the margin is an arc of corner_r - margin around the
    // same centre as the glass's own corner.
    const float r = screen->corner_r - m;
    const float w = (extent->x1 - extent->x0) * s;
    const float h = (extent->y1 - extent->y0) * s;
    if (r > 0.0f && w <= x_hi - x_lo && h <= y_hi - y_lo) {
        const float c = screen->corner_r;
        const float x0 = cx + anchor->dx + shift_x + extent->x0 * s;
        const float y0 = cy + anchor->dy + shift_y + extent->y0 * s;
        const float x1 = x0 + w, y1 = y0 + h;
        // At most one corner of the extent reaches each corner of the screen,
        // and pushing one in only moves the extent toward the centre.
        float sx = 0.0f, sy = 0.0f;
        fit_corner(x0, y0, c, c, -1.0f, -1.0f, r, &sx, &sy);
        fit_corner(x1, y0, screen->w - c, c, 1.0f, -1.0f, r, &sx, &sy);
        fit_corner(x0, y1, c, screen->h - c, -1.0f, 1.0f, r, &sx, &sy);
        fit_corner(x1, y1, screen->w - c, screen->h - c, 1.0f, 1.0f, r, &sx, &sy);
        shift_x += sx;
        shift_y += sy;
    }
    anchor->dx += shift_x;
    anchor->dy += shift_y;
}

bool nb_overlay_hidden_by_banner(const nb_overlay_rect_t *extent, const nb_overlay_anchor_t *anchor,
                                 float screen_h, float banner_top) {
    const float bottom = screen_h * 0.5f + anchor->dy + extent->y1 * anchor->scale;
    return bottom > banner_top;
}
