#include "face_display.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <misc/cache/lv_cache.h>

#include "application.h"
#include "assets/lang_config.h"
#include "board/config.h"
#include "core/nb_face_link.h"
#include "core/nb_overlay_anchor.h"
#include "display/lvgl_display/lvgl_theme.h"
#include "face/boot_glyph.h"

#define TAG "FaceDisplay"

namespace {

// System banner layout. It sits at the bottom edge; four lines of text is the
// most it may grow to so the eyes stay clear for typical messages.
// Clears the rounded corners of the glass: a 10 px banner corner fits inside a
// DISPLAY_CORNER_RADIUS curve once the box is about 0.3 * (radius - 10) in.
constexpr int kBannerMargin = 10;
constexpr int kBannerPad = 6;
constexpr int kBannerRadius = 10;
constexpr int kBannerMaxLines = 4;
constexpr lv_opa_t kBannerOpacity = 200;  // of 255
constexpr uint32_t kAlertNoticeMs = 6000;  // server alerts and upgrade messages

constexpr uint32_t kFramePeriodMs = 33;
// Boot screen layout: the name sits a little above the eyes it becomes, the
// status dots near the bottom edge, clear of the rounded corners.
constexpr float kBootNameAboveEyes = 8.0f;
constexpr int kBootDotsFromBottom = 18;
constexpr uint32_t kFullRefreshMs = 10 * 1000;
constexpr float kPi = 3.14159265358979323846f;

// The avatar's 1000x1000 design space is scaled onto the 320x240 screen.
// 0.30 gives the eyes room to read while leaving margin for the vertical
// looks of the idle choreography.
constexpr float kDesignScale = 0.30f;

const lv_color_t kEyeColor = lv_color_hex(0xFFFFFF);
const lv_color_t kEdgeColor = lv_color_hex(0x7A7A7A);  // eye color at 48%: soft rim
const lv_color_t kBackground = lv_color_black();
// The only colours on the screen besides white (docs/FACE.md).
const lv_color_t kCheekColor = lv_color_hex(0xE8907A);  // salmon pills
const lv_color_t kHeartColor = lv_color_hex(0xFF7AAE);
const lv_color_t kAngryColor = lv_color_hex(0xFF3B30);
const lv_color_t kAngryEdgeColor = lv_color_hex(0x7A1D18);  // the red at 48%
const lv_color_t kTechColor = lv_color_hex(0xF0B35A);       // amber: a technical warning

// Overlay placement, in screen pixels from the eyes' rest centre, taken from
// the face V2 mocks (a 320x240 screen centred at 160,120). The painter moves
// and shrinks them with the eyes (core/nb_overlay_anchor).
constexpr float kBarsLeft = -35.5f;   // first bar's left edge
constexpr float kBarsStep = 11.0f;
constexpr float kBarsCentreY = 82.0f;
constexpr float kBarsMaxHeight = 32.0f;
constexpr float kHandLeft = -32.0f;   // hand image top-left, once in place
constexpr float kHandTop = 47.0f;
constexpr float kBubbleCentre[2] = {108.0f, -80.0f};
constexpr float kTechSize = 32.0f;    // channel T's mark, tucked into the top right corner
constexpr float kAudibleLevel = 0.03f;  // the speaker is playing, for the bubble without a sentence
constexpr float kArcFrom = 0.3f;   // crescent depth from which an eye is drawn as an arc
constexpr int kHeartSteps = 28;
constexpr float kHeartsY = -60.0f;    // where a heart starts rising
constexpr float kHeartsRise = 36.0f;
constexpr float kZStart[2] = {70.0f, -58.0f};  // where a Z appears, beside the eyes
constexpr float kZDrift[2] = {38.0f, -52.0f};  // how far it travels up and out

// What each channel draws, in the same units, for keeping it on the screen and
// clear of the banner. The hand image is 54x50 (hand_think_image.c).
constexpr float kHandW = 54.0f;
constexpr float kHandH = 50.0f;
constexpr nb_overlay_rect_t kBarsExtent = {kBarsLeft, kBarsCentreY - kBarsMaxHeight * 0.5f,
                                           kBarsLeft + (NB_OVERLAY_BARS - 1) * kBarsStep + 5.0f,
                                           kBarsCentreY + kBarsMaxHeight * 0.5f};
constexpr nb_overlay_rect_t kBubbleExtent = {kBubbleCentre[0] - 34.0f, kBubbleCentre[1] - 22.0f,
                                             kBubbleCentre[0] + 36.0f, kBubbleCentre[1] + 36.0f};
constexpr nb_overlay_rect_t kHandExtent = {kHandLeft, kHandTop, kHandLeft + kHandW,
                                           kHandTop + kHandH};
constexpr nb_overlay_rect_t kHeartsExtent = {-20.0f, kHeartsY - kHeartsRise - 14.0f, 22.0f,
                                             kHeartsY + 20.0f};
constexpr nb_overlay_rect_t kZsExtent = {kZStart[0] - 9.0f, kZStart[1] + kZDrift[1] - 9.0f,
                                         kZStart[0] + kZDrift[0] + 9.0f, kZStart[1] + 9.0f};
}  // namespace

// Generated from the user's hand drawing by tools/design/svg_to_lvgl.py.
extern "C" {
LV_IMAGE_DECLARE(nb_hand_think_image);
}

namespace {

uint32_t NowMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

float Clamp(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

lv_color_t Dim(lv_color_t color, float alpha) {
    return lv_color_make(static_cast<uint8_t>(color.red * alpha),
                         static_cast<uint8_t>(color.green * alpha),
                         static_cast<uint8_t>(color.blue * alpha));
}

// What a frame would draw, without drawing it: the box that holds every
// primitive and a hash of their parameters. The face is invalidated only
// where two consecutive frames differ, so LVGL redraws and flushes a part of
// the screen instead of all of it. Running the same painting code in
// recording mode keeps the box in step with what is really drawn.
struct Recorder {
    struct Group {
        bool any = false;
        lv_area_t box = {0, 0, -1, -1};
        uint32_t hash = 2166136261u;
    };
    Group groups[kDrawGroups];
    int group = kGroupEyes;  // the part being painted

    void Mix(int32_t v) {
        uint32_t& hash = groups[group].hash;
        hash = (hash ^ static_cast<uint32_t>(v)) * 16777619u;
    }
    void MixColor(lv_color_t c) {
        Mix(c.red);
        Mix(c.green);
        Mix(c.blue);
    }
    static int32_t Q(float v) { return static_cast<int32_t>(lroundf(v * 16.0f)); }
    void Box(int x0, int y0, int x1, int y1) {
        Group& g = groups[group];
        lv_area_t& box = g.box;
        if (!g.any) {
            box = {x0, y0, x1, y1};
            g.any = true;
            return;
        }
        box.x1 = std::min<int32_t>(box.x1, x0);
        box.y1 = std::min<int32_t>(box.y1, y0);
        box.x2 = std::max<int32_t>(box.x2, x1);
        box.y2 = std::max<int32_t>(box.y2, y1);
    }
};

// Where an eye lands on the screen: its centre, box and corner radius, with
// the face's design-space origin at (cx, cy). The boot screen opens its eyes
// into these same boxes, so the avatar takes over without a jump.
struct EyePlace {
    float x;
    float y;
    int left;
    int top;
    int width;
    int height;
    int radius;
};

EyePlace PlaceEye(const nb_avatar_eye_pose_t& eye, const nb_avatar_pose_t& pose, float cx,
                  float cy, float blink) {
    const float scale = kDesignScale * pose.face_scale;
    EyePlace place;
    place.x = cx + (pose.face_x + eye.x) * scale;
    place.y = cy + (pose.face_y + eye.y) * scale;
    place.width = static_cast<int>(fmaxf(4.0f, roundf(eye.width * scale)));
    place.height = static_cast<int>(
        fmaxf(4.0f, roundf(eye.height * scale * Clamp(blink, 0.08f, 1.0f))));
    place.left = static_cast<int>(roundf(place.x - place.width * 0.5f));
    place.top = static_cast<int>(roundf(place.y - place.height * 0.5f));
    place.radius = static_cast<int>(fmaxf(
        2.0f, roundf(fminf(place.width, place.height) * 0.5f * Clamp(eye.roundness, 0.0f, 1.0f))));
    return place;
}

// Thin wrappers over the LVGL draw API, in screen pixels. With a recorder
// they only record.
struct Painter {
    lv_layer_t* layer;
    float cx;  // screen position of the design-space origin
    float cy;
    Recorder* rec = nullptr;
    lv_color_t eye_color = kEyeColor;    // angry turns the eyes red
    lv_color_t edge_color = kEdgeColor;  // and their rim dark red

    // Starts a part of the frame, for the recorder to track apart.
    void In(DrawGroup group) const {
        if (rec != nullptr) {
            rec->group = group;
        }
    }

    void RoundRect(int x, int y, int w, int h, int radius, lv_color_t color) const {
        if (rec != nullptr) {
            rec->Box(x, y, x + w - 1, y + h - 1);
            rec->Mix(x);
            rec->Mix(y);
            rec->Mix(w);
            rec->Mix(h);
            rec->Mix(radius);
            rec->MixColor(color);
            return;
        }
        lv_draw_rect_dsc_t dsc;
        lv_draw_rect_dsc_init(&dsc);
        dsc.bg_color = color;
        dsc.bg_opa = LV_OPA_COVER;
        dsc.radius = radius;
        lv_area_t area = {x, y, x + w - 1, y + h - 1};
        lv_draw_rect(layer, &dsc, &area);
    }

    void Circle(float x, float y, int r, lv_color_t color) const {
        const int ix = static_cast<int>(lroundf(x));
        const int iy = static_cast<int>(lroundf(y));
        RoundRect(ix - r, iy - r, 2 * r + 1, 2 * r + 1, LV_RADIUS_CIRCLE, color);
    }

    void Line(float x0, float y0, float x1, float y1, float width, lv_color_t color,
              bool round = true) const {
        if (rec != nullptr) {
            const float pad = width * 0.5f + 2.0f;
            rec->Box(static_cast<int>(floorf(fminf(x0, x1) - pad)),
                     static_cast<int>(floorf(fminf(y0, y1) - pad)),
                     static_cast<int>(ceilf(fmaxf(x0, x1) + pad)),
                     static_cast<int>(ceilf(fmaxf(y0, y1) + pad)));
            rec->Mix(Recorder::Q(x0));
            rec->Mix(Recorder::Q(y0));
            rec->Mix(Recorder::Q(x1));
            rec->Mix(Recorder::Q(y1));
            rec->Mix(static_cast<int32_t>(lroundf(width)));
            rec->Mix(round ? 1 : 0);
            rec->MixColor(color);
            return;
        }
        lv_draw_line_dsc_t dsc;
        lv_draw_line_dsc_init(&dsc);
        dsc.color = color;
        dsc.width = static_cast<int32_t>(lroundf(width));
        dsc.round_start = round;
        dsc.round_end = round;
        dsc.p1.x = x0;
        dsc.p1.y = y0;
        dsc.p2.x = x1;
        dsc.p2.y = y1;
        lv_draw_line(layer, &dsc);
    }

    void Triangle(float x0, float y0, float x1, float y1, float x2, float y2,
                  lv_color_t color) const {
        if (rec != nullptr) {
            rec->Box(static_cast<int>(floorf(fminf(x0, fminf(x1, x2)) - 2.0f)),
                     static_cast<int>(floorf(fminf(y0, fminf(y1, y2)) - 2.0f)),
                     static_cast<int>(ceilf(fmaxf(x0, fmaxf(x1, x2)) + 2.0f)),
                     static_cast<int>(ceilf(fmaxf(y0, fmaxf(y1, y2)) + 2.0f)));
            for (const float v : {x0, y0, x1, y1, x2, y2}) {
                rec->Mix(Recorder::Q(v));
            }
            rec->MixColor(color);
            return;
        }
        lv_draw_triangle_dsc_t dsc;
        lv_draw_triangle_dsc_init(&dsc);
        dsc.color = color;
        dsc.opa = LV_OPA_COVER;
        dsc.p[0].x = x0;
        dsc.p[0].y = y0;
        dsc.p[1].x = x1;
        dsc.p[1].y = y1;
        dsc.p[2].x = x2;
        dsc.p[2].y = y2;
        lv_draw_triangle(layer, &dsc);
    }

    void Eye(const nb_avatar_eye_pose_t& eye, const nb_avatar_pose_t& pose, float blink) const {
        const EyePlace place = PlaceEye(eye, pose, cx, cy, blink);
        const float scale = kDesignScale * pose.face_scale;
        const float eye_x = place.x;
        const float eye_y = place.y;
        const int width = place.width;
        const int height = place.height;
        if (eye.heart > 0.5f) {
            // Loving: the eye is a heart.
            Heart(eye_x, eye_y, fmaxf(width, height) * 1.3f, kHeartColor);
            return;
        }
        const int left = place.left;
        const int top = place.top;
        if (fabsf(eye.crescent) >= kArcFrom) {
            ArcEye(eye_x, static_cast<float>(top), static_cast<float>(width),
                   static_cast<float>(height), eye.crescent);
            return;
        }
        const int radius = place.radius;

        // Rotated eyes are only drawn for plain round capsules; lids and
        // brows assume an upright eye.
        const bool rotated = fabsf(eye.angle) > 0.25f && eye.upper_lid < 0.01f &&
                             eye.lower_lid < 0.01f && eye.brow_opacity < 0.01f &&
                             fabsf(eye.crescent) < 0.01f && eye.roundness > 0.92f;
        if (rotated) {
            const float angle = eye.angle * kPi / 180.0f;
            const bool vertical = height >= width;
            const float major = static_cast<float>(vertical ? height : width);
            const float minor = static_cast<float>(vertical ? width : height);
            const float half_line = fmaxf(0.0f, major - minor) * 0.5f;
            const float axis_x = vertical ? -sinf(angle) : cosf(angle);
            const float axis_y = vertical ? cosf(angle) : sinf(angle);
            if (half_line < 0.5f) {
                const int r = static_cast<int>(fmaxf(2.0f, roundf(minor * 0.5f)));
                Circle(eye_x, eye_y, r + 1, edge_color);
                Circle(eye_x, eye_y, r, eye_color);
            } else {
                // A capsule is a line with round caps as wide as the eye.
                const float x0 = eye_x - axis_x * half_line;
                const float y0 = eye_y - axis_y * half_line;
                const float x1 = eye_x + axis_x * half_line;
                const float y1 = eye_y + axis_y * half_line;
                Line(x0, y0, x1, y1, minor + 2.4f, edge_color);
                Line(x0, y0, x1, y1, minor, eye_color);
            }
        } else {
            RoundRect(left - 1, top - 1, width + 2, height + 2, radius + 1, edge_color);
            RoundRect(left, top, width, height, radius, eye_color);
        }

        const int upper_cover =
            static_cast<int>(roundf(Clamp(eye.upper_lid, 0.0f, 1.0f) * height));
        if (upper_cover > 0) {
            RoundRect(left - 1, top - 1, width + 2, upper_cover + 1, 0, kBackground);
        }
        const float upper_tilt = roundf(fabsf(eye.upper_lid_tilt) * height * 0.34f);
        if (upper_tilt > 0.0f) {
            const float lid_y = static_cast<float>(top + upper_cover);
            const float l = static_cast<float>(left);
            const float r = static_cast<float>(left + width);
            if (eye.upper_lid_tilt > 0.0f) {
                Triangle(l, lid_y, r, lid_y, r, lid_y + upper_tilt, kBackground);
                Line(l, lid_y, r, lid_y + upper_tilt, 1.0f, edge_color, false);
            } else {
                Triangle(l, lid_y + upper_tilt, l, lid_y, r, lid_y, kBackground);
                Line(l, lid_y + upper_tilt, r, lid_y, 1.0f, edge_color, false);
            }
        }
        const int lower_cover =
            static_cast<int>(roundf(Clamp(eye.lower_lid, 0.0f, 1.0f) * height));
        if (lower_cover > 0) {
            RoundRect(left - 1, top + height - lower_cover, width + 2, lower_cover + 1, 0,
                      kBackground);
        }

        // Crescent: a background circle flatter than the eye's own curve eats
        // the eye from below (a happy arc) or from above (a sleepy arc). The
        // eye keeps 1 - |crescent| of its height at the middle and thins out
        // to the sides. The circle stays clear of the other eye.
        const float crescent = Clamp(eye.crescent, -1.0f, 1.0f);
        if (fabsf(crescent) > 0.01f) {
            const int cut_r = static_cast<int>(roundf(fmaxf(width * 0.9f, width * 0.5f + 2.0f)));
            const int keep = static_cast<int>(roundf(height * (1.0f - fabsf(crescent))));
            if (crescent > 0.0f) {
                const int cut_top = top + keep;
                Circle(eye_x, static_cast<float>(cut_top + cut_r), cut_r, kBackground);
                const int rest = top + height + 2 - (cut_top + cut_r);
                if (rest > 0) {
                    RoundRect(left - 2, cut_top + cut_r, width + 4, rest, 0, kBackground);
                }
            } else {
                const int cut_bottom = top + height - keep;
                Circle(eye_x, static_cast<float>(cut_bottom - cut_r), cut_r, kBackground);
                const int rest = cut_bottom - cut_r - (top - 2);
                if (rest > 0) {
                    RoundRect(left - 2, top - 2, width + 4, rest, 0, kBackground);
                }
            }
        }

        const float brow_opacity = Clamp(eye.brow_opacity, 0.0f, 1.0f);
        if (brow_opacity > 0.01f) {
            const float length = eye.width * scale * 0.88f;
            const float radians = eye.brow_tilt * kPi / 180.0f;
            const float dx = cosf(radians) * length * 0.5f;
            const float dy = sinf(radians) * length * 0.5f;
            const float brow_y = eye_y + eye.brow_y * scale;
            const float thickness = fmaxf(2.0f, fminf(eye.width, eye.height) * scale * 0.04f);
            Line(eye_x - dx, brow_y - dy, eye_x + dx, brow_y + dy, thickness * 2.0f,
                 Dim(eye_color, 0.63f + 0.37f * brow_opacity));
        }
    }

    // A deep crescent is drawn as a thick arc with round ends (the happy arch, the
    // closed sleeping eye) instead of a capsule with a circle cut out of it, whose
    // ends would be sharp. The thickness is what the cut leaves at the middle.
    void ArcEye(float eye_x, float top, float width, float height, float crescent) const {
        const float thickness = fmaxf(3.0f, height * (1.0f - fabsf(crescent)));
        const float chord = fmaxf(1.0f, width - thickness);
        const float sag = fmaxf(1.0f, fminf(0.25f * width, height - thickness) * 0.9f);
        const float radius = (chord * chord * 0.25f + sag * sag) / (2.0f * sag);
        const float half_angle = asinf(fminf(1.0f, chord * 0.5f / radius));
        const bool arch = crescent > 0.0f;
        const float apex = arch ? top + thickness * 0.5f : top + height - thickness * 0.5f;
        const float centre_y = arch ? apex + radius : apex - radius;
        for (int pass = 0; pass < 2; ++pass) {
            const float w = pass == 0 ? thickness + 2.4f : thickness;
            Arc(eye_x, centre_y, radius, half_angle, arch, w, pass == 0 ? edge_color : eye_color);
        }
    }

    // One arc of `half_angle` radians to each side of the top (`up`) or the
    // bottom of a circle, `width` thick along its centre line, with round ends.
    // A single primitive: a chain of thick round-capped lines overdrew the same
    // pixels dozens of times.
    void Arc(float x, float y, float radius, float half_angle, bool up, float width,
             lv_color_t color) const {
        const int outer = static_cast<int>(lroundf(radius + width * 0.5f));
        const int iw = std::min(static_cast<int>(lroundf(width)), outer);
        if (rec != nullptr) {
            const float reach = width * 0.5f + 2.0f;
            const float half_chord = radius * sinf(half_angle);
            const float sag = radius * (1.0f - cosf(half_angle));
            const float apex_y = up ? y - radius : y + radius;
            const float end_y = up ? apex_y + sag : apex_y - sag;
            rec->Box(static_cast<int>(floorf(x - half_chord - reach)),
                     static_cast<int>(floorf(fminf(apex_y, end_y) - reach)),
                     static_cast<int>(ceilf(x + half_chord + reach)),
                     static_cast<int>(ceilf(fmaxf(apex_y, end_y) + reach)));
            rec->Mix(Recorder::Q(x));
            rec->Mix(Recorder::Q(y));
            rec->Mix(Recorder::Q(radius));
            rec->Mix(Recorder::Q(half_angle));
            rec->Mix(up ? 1 : 0);
            rec->Mix(iw);
            rec->MixColor(color);
            return;
        }
        const int32_t centre_deg = up ? 270 : 90;  // LVGL: 0 at 3 o'clock, clockwise
        const int32_t half_deg = static_cast<int32_t>(lroundf(half_angle * 180.0f / kPi));
        lv_draw_arc_dsc_t dsc;
        lv_draw_arc_dsc_init(&dsc);
        dsc.color = color;
        dsc.width = iw;
        dsc.rounded = 1;
        dsc.opa = LV_OPA_COVER;
        dsc.center.x = static_cast<int32_t>(lroundf(x));
        dsc.center.y = static_cast<int32_t>(lroundf(y));
        dsc.radius = static_cast<uint16_t>(outer);
        dsc.start_angle = centre_deg - half_deg;
        dsc.end_angle = centre_deg + half_deg;
        lv_draw_arc(layer, &dsc);
    }

    // A heart centred on (x, y), `size` wide: the classic parametric curve
    // (x = 16 sin^3 t, y = 13 cos t - 5 cos 2t - 2 cos 3t - cos 4t) filled as a
    // fan of triangles from its middle, so the lobes and the point are smooth; thin
    // lines along the fan's seams cover the gaps the rasterizer leaves between them.
    void Heart(float x, float y, float size, lv_color_t color) const {
        const float k = size / 32.0f;
        float px = 0.0f;
        float py = 0.0f;
        for (int i = 0; i <= kHeartSteps; ++i) {
            const float t = 2.0f * kPi * static_cast<float>(i) / kHeartSteps;
            const float s = sinf(t);
            const float cx_ = 16.0f * s * s * s;
            const float cy_ = 13.0f * cosf(t) - 5.0f * cosf(2.0f * t) - 2.0f * cosf(3.0f * t) -
                              cosf(4.0f * t);
            const float hx = x + cx_ * k;
            const float hy = y - (cy_ + 2.5f) * k;  // +2.5: centre of the curve's height
            if (i > 0) {
                Triangle(x, y, px, py, hx, hy, color);
            }
            if (i > 0 && i < kHeartSteps) {
                // The triangle rasterizer leaves hairline gaps along the shared edges.
                Line(x, y, hx, hy, 2.0f, color, false);
            }
            px = hx;
            py = hy;
        }
    }

    // A small salmon pill under the outer corner of an eye, tilted.
    void Cheek(const nb_avatar_eye_pose_t& eye, const nb_avatar_pose_t& pose, float side,
               float size) const {
        const float scale = kDesignScale * pose.face_scale;
        const float x = cx + (pose.face_x + eye.x) * scale + side * (eye.width * scale * 0.5f - 2.0f);
        const float y = cy + (pose.face_y + eye.y) * scale + eye.height * scale * 0.3f;
        Line(x - 11.0f * size, y - 3.0f * size, x + 11.0f * size, y + 3.0f * size, 9.0f * size,
             kCheekColor);
    }

    void HandImage(float left, float top, float opacity, float angle, float scale) const {
        if (rec != nullptr) {
            // Turning around the pivot, the image stays within the farthest
            // corner's distance from it.
            const float w = static_cast<float>(nb_hand_think_image.header.w);
            const float h = static_cast<float>(nb_hand_think_image.header.h);
            const float px = left + w / 5.0f;
            const float py = top + h * 3.0f / 10.0f;
            const float reach =
                hypotf(fmaxf(px - left, left + w - px), fmaxf(py - top, top + h - py)) * scale + 2.0f;
            rec->Box(static_cast<int>(floorf(px - reach)), static_cast<int>(floorf(py - reach)),
                     static_cast<int>(ceilf(px + reach)), static_cast<int>(ceilf(py + reach)));
            rec->Mix(Recorder::Q(left));
            rec->Mix(Recorder::Q(top));
            rec->Mix(Recorder::Q(opacity));
            rec->Mix(Recorder::Q(angle));
            rec->Mix(Recorder::Q(scale));
            return;
        }
        lv_draw_image_dsc_t dsc;
        lv_draw_image_dsc_init(&dsc);
        dsc.src = &nb_hand_think_image;
        dsc.opa = static_cast<lv_opa_t>(Clamp(opacity, 0.0f, 1.0f) * 255.0f);
        dsc.rotation = static_cast<int32_t>(lroundf(angle * 10.0f));
        dsc.pivot.x = nb_hand_think_image.header.w / 5;  // the knuckles on the chin
        dsc.pivot.y = nb_hand_think_image.header.h * 3 / 10;
        dsc.scale_x = dsc.scale_y = static_cast<int32_t>(lroundf(scale * LV_SCALE_NONE));
        // LVGL scales around the pivot, so the knuckles stay at `left` + w/5.
        const int x = static_cast<int>(lroundf(left));
        const int y = static_cast<int>(lroundf(top));
        lv_area_t area = {x, y, x + static_cast<int>(nb_hand_think_image.header.w) - 1,
                          y + static_cast<int>(nb_hand_think_image.header.h) - 1};
        lv_draw_image(layer, &dsc, &area);
    }

    // A "Z" of the given height centred on (x, y): two bars and a diagonal.
    void Zee(float x, float y, float size, lv_color_t color) const {
        const float h = size * 0.5f;
        const float w = size * 0.45f;
        const float stroke = fmaxf(2.0f, size * 0.16f);
        Line(x - w, y - h, x + w, y - h, stroke, color);
        Line(x + w, y - h, x - w, y + h, stroke, color);
        Line(x - w, y + h, x + w, y + h, stroke, color);
    }

    // The technical mark of channel T, fixed on the screen (not following the
    // eyes), 32x32 in the top right corner: a struck-through Wi-Fi symbol for
    // the network, a shield with a pause for the safety stop.
    void TechMark(nb_tech_kind_t kind, float x0, float y0) const {
        const int ix = static_cast<int>(lroundf(x0));
        const int iy = static_cast<int>(lroundf(y0));
        if (kind == NB_TECH_NET) {
            // Wi-Fi: a dot and three arcs fanning up from it, struck through.
            Circle(x0 + 16.0f, y0 + 27.0f, 3, kTechColor);
            for (int ring = 0; ring < 3; ++ring) {
                const float r = 8.0f + 7.0f * ring;
                float px = 0.0f;
                float py = 0.0f;
                for (int i = 0; i <= 6; ++i) {
                    const float a = (-45.0f + 15.0f * i) * kPi / 180.0f;
                    const float x = x0 + 16.0f + r * sinf(a);
                    const float y = y0 + 27.0f - r * cosf(a);
                    if (i > 0) {
                        Line(px, py, x, y, 3.0f, kTechColor);
                    }
                    px = x;
                    py = y;
                }
            }
            Line(x0 + 3.0f, y0 + 30.0f, x0 + 29.0f, y0 + 3.0f, 6.0f, kBackground, false);
            Line(x0 + 3.0f, y0 + 30.0f, x0 + 29.0f, y0 + 3.0f, 3.0f, kTechColor);
        } else if (kind == NB_TECH_SAFETY) {
            RoundRect(ix + 3, iy + 2, 26, 16, 3, kTechColor);
            Triangle(x0 + 3.0f, y0 + 17.0f, x0 + 29.0f, y0 + 17.0f, x0 + 16.0f, y0 + 31.0f,
                     kTechColor);
            RoundRect(ix + 11, iy + 8, 3, 13, 1, kBackground);
            RoundRect(ix + 18, iy + 8, 3, 13, 1, kBackground);
        }
    }

    // The face V2 overlay channels (docs/FACE.md): activity, then gesture, then
    // the technical mark. Fades are dims toward the
    // black background. Activity marks get a 1 px black outline so they stay
    // legible when they pass over an eye.
    void Overlay(const nb_overlay_frame_t& o, const ChannelLayout& layout,
                 const nb_avatar_pose_t& pose) const {
        nb_overlay_anchor_t pose_anchor;
        nb_overlay_anchor_from_pose(&pose, kDesignScale, &pose_anchor);
        In(kGroupTech);
        TechMark(o.tech, layout.tech_left, layout.tech_top);
        In(kGroupEyes);  // the cheeks follow the eyes
        if (o.cheeks) {
            Cheek(pose.left_eye, pose, -1.0f, pose_anchor.scale);
            Cheek(pose.right_eye, pose, 1.0f, pose_anchor.scale);
        }
        In(kGroupActivity);
        if (layout.activity_visible) {
            const float s0 = layout.activity.scale;
            const float ox = cx + layout.activity.dx;  // origin of the overlay layout
            const float oy = cy + layout.activity.dy;
            if (o.activity == NB_ACTIVITY_BARS) {
                for (int i = 0; i < NB_OVERLAY_BARS; ++i) {
                    const float h = fmaxf(4.0f, kBarsMaxHeight * o.bars[i] * s0);
                    const int x = static_cast<int>(lroundf(ox + (kBarsLeft + i * kBarsStep) * s0));
                    const int y = static_cast<int>(lroundf(oy + kBarsCentreY * s0 - h * 0.5f));
                    const int w = std::max(3, static_cast<int>(lroundf(5.0f * s0)));
                    const int ih = static_cast<int>(lroundf(h));
                    RoundRect(x - 1, y - 1, w + 2, ih + 2, 3, kBackground);
                    RoundRect(x, y, w, ih, 2, kEyeColor);
                }
            } else if (o.activity == NB_ACTIVITY_SPEECH && o.bubble >= 0.02f) {
                const float s = o.bubble * s0;
                const float bx = ox + kBubbleCentre[0] * s0;
                const float by = oy + kBubbleCentre[1] * s0;
                const int w = static_cast<int>(lroundf(72.0f * s));
                const int h = static_cast<int>(lroundf(44.0f * s));
                const int left = static_cast<int>(lroundf(bx - w * 0.5f));
                const int top = static_cast<int>(lroundf(by - h * 0.5f));
                const int radius = static_cast<int>(lroundf(16.0f * s));
                RoundRect(left - 1, top - 1, w + 2, h + 2, radius + 1, kBackground);
                Triangle(bx - 25.5f * s, by + 17.0f * s, bx - 36.5f * s, by + 38.0f * s,
                         bx - 4.5f * s, by + 20.0f * s, kBackground);
                RoundRect(left, top, w, h, radius, kEyeColor);
                // Tail pointing down-left toward the face.
                Triangle(bx - 24.0f * s, by + 18.0f * s, bx - 34.0f * s, by + 36.0f * s,
                         bx - 6.0f * s, by + 20.0f * s, kEyeColor);
                for (int i = 0; i < 3; ++i) {
                    Circle(bx + (i - 1) * 16.0f * s, by - o.dots[i] * 5.0f * s,
                           static_cast<int>(fmaxf(1.0f, roundf(5.0f * s))), kBackground);
                }
            }
        }
        In(kGroupGesture);
        if (layout.gesture_visible) {
            const float s0 = layout.gesture.scale;
            const float ox = cx + layout.gesture.dx;
            const float oy = cy + layout.gesture.dy;
            switch (o.gesture) {
                case NB_GESTURE_HAND:
                    if (o.hand > 0.01f) {
                        // The knuckles on the chin are the anchor point of the hand.
                        const float pivot_x =
                            static_cast<float>(nb_hand_think_image.header.w) / 5.0f;
                        const float pivot_y =
                            static_cast<float>(nb_hand_think_image.header.h) * 0.3f;
                        const float knuckle_x = ox + (kHandLeft + pivot_x) * s0;
                        const float knuckle_y =
                            oy + (kHandTop + (1.0f - o.hand) * 20.0f + pivot_y) * s0;
                        HandImage(knuckle_x - pivot_x, knuckle_y - pivot_y, o.hand, o.hand_angle,
                                  s0);
                    }
                    break;
                case NB_GESTURE_HEARTS:
                    // Loving shows its hearts as the eyes themselves (Eye()); the rising
                    // pair would only repeat them.
                    break;
                case NB_GESTURE_ZS:
                    for (int i = 0; i < NB_OVERLAY_ZS; ++i) {
                        const float p = o.zs[i];
                        if (p <= 0.0f) {
                            continue;
                        }
                        const float fade =
                            p < 0.2f ? p / 0.2f : (p > 0.7f ? (1.0f - p) / 0.3f : 1.0f);
                        Zee(ox + (kZStart[0] + kZDrift[0] * p) * s0,
                            oy + (kZStart[1] + kZDrift[1] * p) * s0, (9.0f + 9.0f * p) * s0,
                            Dim(kEyeColor, Clamp(fade, 0.0f, 1.0f)));
                    }
                    break;
                default:
                    break;
            }
        }
    }

    // Spinning rings over each eye plus a small zigzag, for DIZZY.
    void Dizzy(const nb_avatar_eye_pose_t& eye, const nb_avatar_pose_t& pose, int side,
               uint32_t now_ms) const {
        static constexpr float kRadiusScale[] = {0.74f, 0.58f, 0.43f, 0.29f, 0.14f};
        const float scale = kDesignScale * pose.face_scale;
        const float eye_x = cx + (pose.face_x + eye.x) * scale;
        const float eye_y = cy + (pose.face_y + eye.y) * scale;
        const float radius = fminf(eye.width, eye.height) * scale * 0.5f;
        if (radius < 8.0f) {
            return;
        }
        const float phase = (now_ms / 1000.0f) * 3.0f + (side > 0 ? kPi : 0.0f);
        for (int i = 0; i < 5; ++i) {
            const float orbit = radius * (0.025f + i * 0.014f);
            const float layer_phase = phase + i * 0.82f;
            const float x = eye_x + cosf(layer_phase) * orbit;
            const float y = eye_y + sinf(layer_phase) * orbit;
            const int r = static_cast<int>(fmaxf(2.0f, roundf(radius * kRadiusScale[i])));
            Circle(x, y, r + 1, kEdgeColor);
            Circle(x, y, r, (i % 2 == 0) ? kBackground : kEyeColor);
        }

        const uint32_t slot = (now_ms / 85u + (side > 0 ? 6u : 0u)) % 12u;
        if (slot > 1u) {
            return;
        }
        const float dir = side < 0 ? -1.0f : 1.0f;
        const float outer = fmaxf(eye.width, eye.height) * scale * 0.5f;
        const float x0 = eye_x + dir * outer * 0.72f;
        const float y0 = eye_y - outer * 0.48f;
        const float x1 = x0 + dir * 9, y1 = y0 - 8;
        const float x2 = x1 - dir * 4, y2 = y1 - 9;
        const float x3 = x2 + dir * 11, y3 = y2 - 9;
        Line(x0, y0, x1, y1, 2.0f, kEyeColor);
        Line(x1, y1, x2, y2, 2.0f, kEyeColor);
        Line(x2, y2, x3, y3, 2.0f, kEyeColor);
    }
};

// One frame of the face: for drawing, and again in recording mode to know
// where it will draw.
void PaintFace(const Painter& painter, const nb_avatar_render_frame_t& frame,
               const nb_overlay_frame_t& overlay, const ChannelLayout& channels) {
    if (!frame.enabled) {
        return;
    }
    // Red for as long as angry is the face on screen, not only at its entrance.
    Painter eyes = painter;
    if (frame.expression == NB_AVATAR_EXPR_ANGRY) {
        eyes.eye_color = kAngryColor;
        eyes.edge_color = kAngryEdgeColor;
    }
    eyes.In(kGroupEyes);
    eyes.Eye(frame.pose.left_eye, frame.pose, frame.blink_scale);
    eyes.Eye(frame.pose.right_eye, frame.pose, frame.blink_scale);
    painter.Overlay(overlay, channels, frame.pose);
    if (frame.dizzy_overlay) {
        painter.In(kGroupDizzy);
        painter.Dizzy(frame.pose.left_eye, frame.pose, -1, frame.animation_ms);
        painter.Dizzy(frame.pose.right_eye, frame.pose, 1, frame.animation_ms);
    }
}

}  // namespace

FaceDisplay::FaceDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel,
                         int width, int height, int offset_x, int offset_y, bool mirror_x,
                         bool mirror_y, bool swap_xy, ExpressionArbiter& arbiter,
                         MoodModifier& mood, const AudioLevels& levels)
    : SpiLcdDisplay(panel_io, panel, width, height, offset_x, offset_y, mirror_x, mirror_y,
                    swap_xy),
      arbiter_(arbiter),
      mood_(mood),
      levels_(levels) {
    nb_overlay_init(&overlay_);
    nb_turn_init(&turn_);
    nb_banner_init(&banner_);
    nb_avatar_core_init(&avatar_, esp_random());
    nb_gaze_init(&gaze_, esp_random());
    nb_avatar_core_get_frame(&avatar_, &frame_);
}

void FaceDisplay::SetupUI() {
    // Skip LcdDisplay::SetupUI(): the screen layout is NB3's alone.
    Display::SetupUI();

    DisplayLockGuard lock(this);
    lv_obj_t* screen = lv_screen_active();
    lv_obj_clean(screen);
    lv_obj_set_style_bg_color(screen, kBackground, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    face_ = lv_obj_create(screen);
    lv_obj_remove_style_all(face_);
    lv_obj_set_size(face_, LV_PCT(100), LV_PCT(100));
    lv_obj_remove_flag(face_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(face_, OnDraw, LV_EVENT_DRAW_MAIN, this);
    // Created after the face so it draws on top; hidden until a message comes.
    banner_box_ = lv_obj_create(screen);
    lv_obj_remove_style_all(banner_box_);
    lv_obj_set_width(banner_box_, lv_display_get_horizontal_resolution(nullptr) - 2 * kBannerMargin);
    lv_obj_set_height(banner_box_, LV_SIZE_CONTENT);
    lv_obj_align(banner_box_, LV_ALIGN_BOTTOM_MID, 0, -kBannerMargin);
    lv_obj_set_style_bg_color(banner_box_, kBackground, 0);
    lv_obj_set_style_bg_opa(banner_box_, kBannerOpacity, 0);
    lv_obj_set_style_radius(banner_box_, kBannerRadius, 0);
    lv_obj_set_style_pad_all(banner_box_, kBannerPad, 0);
    lv_obj_remove_flag(banner_box_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(banner_box_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(banner_box_, LV_OBJ_FLAG_HIDDEN);

    banner_label_ = lv_label_create(banner_box_);
    lv_obj_set_width(banner_label_, LV_PCT(100));
    lv_label_set_long_mode(banner_label_, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_color(banner_label_, kEyeColor, 0);
    lv_obj_set_style_text_align(banner_label_, LV_TEXT_ALIGN_CENTER, 0);

    // The backlight waits for the first frame on the panel.
    lv_display_add_event_cb(lv_obj_get_display(screen), OnRefreshStart, LV_EVENT_REFR_START,
                            this);
    lv_display_add_event_cb(lv_obj_get_display(screen), OnRefreshReady, LV_EVENT_REFR_READY,
                            this);
    boot_active_ = boot_show_ && StartBoot();
    last_tick_ms_ = NowMs();
    lv_timer_create(OnTimer, kFramePeriodMs, this);
}

bool FaceDisplay::StartBoot() {
    const int width = lv_display_get_horizontal_resolution(nullptr);
    const int height = lv_display_get_vertical_resolution(nullptr);
    boot_scene_ = static_cast<nb_boot_scene_t*>(
        heap_caps_malloc(sizeof(nb_boot_scene_t), MALLOC_CAP_SPIRAM));
    boot_pixels_ = static_cast<uint16_t*>(
        heap_caps_malloc(sizeof(uint16_t) * width * height, MALLOC_CAP_SPIRAM));

    nb_boot_layout_t layout = {};
    layout.screen_w = width;
    layout.screen_h = height;
    const nb_avatar_eye_pose_t* poses[2] = {&frame_.pose.left_eye, &frame_.pose.right_eye};
    float eyes_y = 0.0f;
    for (int i = 0; i < 2; ++i) {
        const EyePlace place = PlaceEye(*poses[i], frame_.pose, width * 0.5f, height * 0.5f, 1.0f);
        layout.eyes[i] = {place.left, place.top, place.width, place.height, place.radius};
        eyes_y += place.y * 0.5f;
    }
    layout.name_center_y = eyes_y - kBootNameAboveEyes;
    layout.dots_y = height - kBootDotsFromBottom;

    if (boot_scene_ == nullptr || boot_pixels_ == nullptr ||
        !nb_boot_scene_init(boot_scene_, &layout, &kBootGlyph)) {
        ESP_LOGW(TAG, "Boot screen skipped: no memory or the name does not fit");
        heap_caps_free(boot_scene_);
        heap_caps_free(boot_pixels_);
        boot_scene_ = nullptr;
        boot_pixels_ = nullptr;
        return false;
    }
    boot_image_ = {};
    boot_image_.header.magic = LV_IMAGE_HEADER_MAGIC;
    boot_image_.header.cf = LV_COLOR_FORMAT_RGB565;
    boot_image_.header.w = width;
    boot_image_.header.h = height;
    boot_image_.header.stride = width * sizeof(uint16_t);
    boot_image_.data_size = sizeof(uint16_t) * width * height;
    boot_image_.data = reinterpret_cast<const uint8_t*>(boot_pixels_);
    nb_boot_clear_all(boot_boxes_, width, height);
    nb_boot_seq_init(&boot_seq_, NowMs(), false);
    boot_last_ms_ = boot_seq_.start_ms;
    return true;
}

// The device state says how far the boot is: Activating once the network is
// up, Idle (or anything after it) once the server answered. Wi-Fi setup, an
// upgrade or a message the user must read need the face now.
void FaceDisplay::BootTick(uint32_t now) {
    nb_boot_seq_stage(&boot_seq_, NB_BOOT_STAGE_SCREEN, now);
    const uint32_t stages = boot_stages_;
    for (int k = 0; k < NB_BOOT_STAGES; ++k) {
        if (stages & (1u << k)) {
            nb_boot_seq_stage(&boot_seq_, static_cast<nb_boot_stage_t>(k), now);
        }
    }
    switch (Application::GetInstance().GetDeviceState()) {
        case kDeviceStateUnknown:
        case kDeviceStateStarting:
            break;
        case kDeviceStateActivating:
            nb_boot_seq_stage(&boot_seq_, NB_BOOT_STAGE_WIFI, now);
            break;
        case kDeviceStateWifiConfiguring:
        case kDeviceStateUpgrading:
        case kDeviceStateAudioTesting:
        case kDeviceStateFatalError:
            nb_boot_seq_release(&boot_seq_);
            break;
        default:
            nb_boot_seq_stage(&boot_seq_, NB_BOOT_STAGE_WIFI, now);
            nb_boot_seq_stage(&boot_seq_, NB_BOOT_STAGE_SERVER, now);
            break;
    }
    {
        std::lock_guard<std::mutex> lock(banner_mutex_);
        if (banner_.kind >= NB_BANNER_ERROR) {
            nb_boot_seq_release(&boot_seq_);
        }
    }
    if (boot_skip_.exchange(false)) {
        nb_boot_seq_skip(&boot_seq_, now);
    }

    nb_boot_frame_t frame;
    nb_boot_seq_update(&boot_seq_, now, &frame);
    if (frame.sounds != 0 && boot_sounds_) {
        boot_sounds_(frame.sounds);
    }
    if (nb_boot_seq_done(&boot_seq_)) {
        EndBoot(now);
        return;
    }

    if (boot_ears_ != nullptr) {
        boot_ears_->Set(frame.ear_a, frame.ear_b, frame.ear_mood);
    }

    BootStats& stats = boot_stats_[frame.phase];
    stats.wall_ms += now - boot_last_ms_;
    boot_last_ms_ = now;
    nb_boot_box_t before[NB_BOOT_REGIONS];
    for (int k = 0; k < NB_BOOT_REGIONS; ++k) {
        before[k] = boot_boxes_[k];
    }
    const int64_t started = esp_timer_get_time();
    nb_boot_render(boot_scene_, &frame, boot_pixels_, boot_boxes_);
    stats.render_us += static_cast<uint32_t>(esp_timer_get_time() - started);
    // The pixels changed under the same pointer.
    lv_image_cache_drop(&boot_image_);

    // Repaint, per region, what this frame drew and what the last one did.
    if (!first_frame_queued_) {
        lv_obj_invalidate(face_);
        stats.repaint_px += boot_image_.header.w * boot_image_.header.h;
    } else {
        for (int k = 0; k < NB_BOOT_REGIONS; ++k) {
            nb_boot_box_t dirty = boot_boxes_[k];
            const nb_boot_box_t& old = before[k];
            if (old.x1 >= old.x0) {
                if (dirty.x1 < dirty.x0) {
                    dirty = old;
                } else {
                    dirty.x0 = std::min(dirty.x0, old.x0);
                    dirty.y0 = std::min(dirty.y0, old.y0);
                    dirty.x1 = std::max(dirty.x1, old.x1);
                    dirty.y1 = std::max(dirty.y1, old.y1);
                }
            }
            if (dirty.x1 >= dirty.x0) {
                const lv_area_t area = {dirty.x0, dirty.y0, dirty.x1, dirty.y1};
                lv_obj_invalidate_area(face_, &area);
                stats.repaint_px += (dirty.x1 - dirty.x0 + 1) * (dirty.y1 - dirty.y0 + 1);
            }
        }
    }
    stats.frames++;
    first_frame_queued_ = true;
}

void FaceDisplay::EndBoot(uint32_t now) {
    boot_active_ = false;
    if (boot_ears_ != nullptr) {
        boot_ears_->Finish();
    }
    lv_image_cache_drop(&boot_image_);
    heap_caps_free(boot_pixels_);
    heap_caps_free(boot_scene_);
    boot_pixels_ = nullptr;
    boot_scene_ = nullptr;
    ESP_LOGI(TAG, "Boot screen done: %lu ms",
             static_cast<unsigned long>(now - boot_seq_.start_ms));
    static const char* const kPhaseNames[NB_BOOT_PHASE_DONE] = {"intro", "name", "finale"};
    for (int k = 0; k < NB_BOOT_PHASE_DONE; ++k) {
        const BootStats& s = boot_stats_[k];
        if (s.frames == 0) {
            continue;
        }
        ESP_LOGI(TAG,
                 "  %-6s %4lu frames in %5lu ms (%.1f fps), %lu us to render, "
                 "%lu px and %lu us to repaint",
                 kPhaseNames[k], static_cast<unsigned long>(s.frames),
                 static_cast<unsigned long>(s.wall_ms),
                 s.wall_ms > 0 ? s.frames * 1000.0f / s.wall_ms : 0.0f,
                 static_cast<unsigned long>(s.render_us / s.frames),
                 static_cast<unsigned long>(s.repaint_px / s.frames),
                 static_cast<unsigned long>(s.refreshes > 0 ? s.refresh_us / s.refreshes : 0));
    }
    // The avatar starts from the frame the boot screen ended on.
    have_drawn_ = false;
    last_tick_ms_ = now;
}

void FaceDisplay::OnRefreshStart(lv_event_t* event) {
    auto* self = static_cast<FaceDisplay*>(lv_event_get_user_data(event));
    self->refresh_started_us_ = esp_timer_get_time();
}

void FaceDisplay::OnRefreshReady(lv_event_t* event) {
    auto* self = static_cast<FaceDisplay*>(lv_event_get_user_data(event));
    if (self->boot_active_ && self->boot_seq_.phase < NB_BOOT_PHASE_DONE) {
        BootStats& stats = self->boot_stats_[self->boot_seq_.phase];
        stats.refreshes++;
        stats.refresh_us += static_cast<uint32_t>(esp_timer_get_time() - self->refresh_started_us_);
    }
    if (!self->first_frame_queued_ || self->first_frame_told_) {
        return;
    }
    self->first_frame_told_ = true;
    if (self->first_frame_listener_) {
        self->first_frame_listener_();
    }
}

void FaceDisplay::SetEmotion(const char* emotion) {
    // The emoji is never drawn: the emotion becomes a proposal like any other,
    // and a push on the mood.
    // xiaozhi sends "neutral" on most state changes to mean "no emotion", so
    // it withdraws the proposal instead of masking the state's expression.
    nb_expression_t expression = nb_expression_from_emotion(emotion);
    if (expression == NB_EXPR_NEUTRAL) {
        arbiter_.Withdraw(NB_SOURCE_EMOTION);
        return;
    }
    nb_proposal_t proposal = {expression, priority::kEmotion, 0, true};
    arbiter_.Propose(NB_SOURCE_EMOTION, proposal);
    mood_.OnEmotion(expression);
}

void FaceDisplay::ShowBanner(nb_banner_kind_t kind, const char* text, uint32_t timeout_ms) {
    std::lock_guard<std::mutex> lock(banner_mutex_);
    nb_banner_show(&banner_, kind, text, timeout_ms, NowMs());
}

// Application::Alert() calls SetStatus(title), SetEmotion, then
// SetChatMessage("system", message), so the status text says what kind of
// message the next system chat line is. Entering standby/listening/speaking
// means normal operation: whatever banner was up is no longer true.
void FaceDisplay::SetStatus(const char* status) {
    if (status == nullptr) {
        return;
    }
    ESP_LOGI(TAG, "Status: %s", status);
    std::lock_guard<std::mutex> lock(banner_mutex_);
    last_status_ = status;
    if (strcmp(status, Lang::Strings::STANDBY) == 0 ||
        strcmp(status, Lang::Strings::LISTENING) == 0 ||
        strcmp(status, Lang::Strings::SPEAKING) == 0) {
        nb_banner_clear(&banner_);
    }
}

void FaceDisplay::ShowNotification(const char* notification, int duration_ms) {
    if (notification == nullptr) {
        return;
    }
    ESP_LOGI(TAG, "Notification: %s", notification);
    ShowBanner(NB_BANNER_NOTICE, notification, duration_ms > 0 ? duration_ms : 0);
}

void FaceDisplay::ShowNotification(const std::string& notification, int duration_ms) {
    ShowNotification(notification.c_str(), duration_ms);
}

// Only "system" text is a banner candidate; what the user and the assistant
// say is conversation, not shown. A system message before the first status
// (the boot user-agent line) is not worth the screen either.
void FaceDisplay::SetChatMessage(const char* role, const char* content) {
    if (role == nullptr || content == nullptr || content[0] == '\0') {
        return;
    }
    ESP_LOGI(TAG, "%s: %s", role, content);
    if (chat_sink_) {
        chat_sink_(role, content);
    }
    // What the user and the assistant say is not shown, but the turn follows it:
    // the text means the server has the question, the first sentence that it answers.
    if (strcmp(role, "user") == 0) {
        uint32_t id = 2166136261u;  // FNV-1a of the text, to tell a repeat from a new turn
        for (const char* c = content; *c != '\0'; ++c) {
            id = (id ^ static_cast<uint8_t>(*c)) * 16777619u;
        }
        std::lock_guard<std::mutex> lock(turn_mutex_);
        nb_turn_user_text(&turn_, id, NowMs());
    } else if (strcmp(role, "assistant") == 0 && !nb_turn_is_tool_call(content)) {
        std::lock_guard<std::mutex> lock(turn_mutex_);
        nb_turn_sentence(&turn_);
    }
    if (strcmp(role, "system") != 0) {
        return;
    }

    std::lock_guard<std::mutex> lock(banner_mutex_);
    if (last_status_.empty()) {
        return;
    }
    const char* status = last_status_.c_str();
    if (strcmp(status, Lang::Strings::ACTIVATION) == 0) {
        nb_banner_show(&banner_, NB_BANNER_ACTIVATION, content, 0, NowMs());
    } else if (strcmp(status, Lang::Strings::WIFI_CONFIG_MODE) == 0) {
        nb_banner_show(&banner_, NB_BANNER_WIFI_SETUP, content, 0, NowMs());
    } else if (strcmp(status, Lang::Strings::ERROR) == 0) {
        nb_banner_show(&banner_, NB_BANNER_ERROR, content, 0, NowMs());
        errors_seen_++;
    } else {
        nb_banner_show(&banner_, NB_BANNER_NOTICE, content, kAlertNoticeMs, NowMs());
    }
}

void FaceDisplay::SetTheme(Theme* theme) {
    // The banner takes its text font from the theme (PT-BR accents); colors
    // and the rest of the theme are unused. xiaozhi swaps themes when assets
    // reload and may free the old fonts, so only a shared reference is taken
    // here; the LVGL task adopts it in UpdateBanner() while banner_font_
    // still keeps the previous font alive.
    // Replacing pending_font_ may drop the last reference to a font, whose
    // destructor calls lv_free; LVGL's heap has no lock of its own, so this
    // runs under the display lock (recursive: xiaozhi's callers may hold it).
    // Lock order is display, then banner_mutex_, as on the LVGL task.
    DisplayLockGuard display_lock(this);
    current_theme_ = theme;
    if (theme == nullptr) {
        return;
    }
    auto font = static_cast<LvglTheme*>(theme)->text_font();
    if (font != nullptr) {
        std::lock_guard<std::mutex> lock(banner_mutex_);
        pending_font_ = std::move(font);
    }
}

void FaceDisplay::SetEnergy(float arousal) {
    energy_arousal_ = arousal;
}

bool FaceDisplay::FaceLook(float* yaw, float* pitch) const {
    *yaw = look_yaw_;
    *pitch = look_pitch_;
    return look_own_;
}

void FaceDisplay::SetArc(bool active, const nb_avatar_look_t& look, float eye_open) {
    std::lock_guard<std::mutex> lock(arc_mutex_);
    arc_active_ = active;
    arc_look_ = look;
    arc_eye_open_ = eye_open;
}

void FaceDisplay::OnTimer(lv_timer_t* timer) {
    static_cast<FaceDisplay*>(lv_timer_get_user_data(timer))->Tick();
}

void FaceDisplay::Tick() {
    if (boot_active_) {
        BootTick(NowMs());
        ticks_++;
        return;
    }
    nb_source_t winner = NB_SOURCE_COUNT;
    nb_expression_t expression = arbiter_.Resolve(&winner);
    if (expression != shown_) {
        ESP_LOGI(TAG, "Expression: %s", nb_expression_name(expression));
        shown_ = expression;
        nb_face_link_show(&avatar_, expression);
    }
    const uint32_t now = NowMs();
    // At rest (nothing proposed, or only the mood) the robot looks around in
    // the manner of its mood; any reaction brings the eyes back to the user.
    // A tired robot looks around as calmly as its energy, whatever the mood.
    const nb_affect_vec_t mood = mood_.Mood();
    const bool sleeping = sleeping_;
    nb_gaze_set_mood(&gaze_, mood.valence, std::min(mood.arousal, energy_arousal_.load()));
    nb_gaze_tick(&gaze_, now - last_tick_ms_);
    const bool wander = !sleeping && (winner == NB_SOURCE_COUNT || winner == NB_SOURCE_MOOD ||
                                      winner == NB_SOURCE_ENERGY);
    nb_avatar_core_set_eyes_closed(&avatar_, sleeping);
    // An arc that wins brings its own look and slow blink.
    bool arc;
    nb_avatar_look_t arc_look;
    float arc_eye_open;
    {
        std::lock_guard<std::mutex> lock(arc_mutex_);
        arc = arc_active_ && winner == NB_SOURCE_ARC;
        arc_look = arc_look_;
        arc_eye_open = arc_eye_open_;
    }
    const nb_avatar_look_t look = arc ? arc_look : nb_gaze_look(&gaze_);
    nb_avatar_core_set_look(&avatar_, &look, wander || arc);
    look_yaw_ = look.yaw;
    look_pitch_ = look.pitch;
    look_own_ = wander || arc;
    nb_avatar_core_set_blink_pace(&avatar_, wander ? nb_gaze_blink_pace(&gaze_) : 1.0f);
    nb_avatar_core_set_blink_override(&avatar_, arc_eye_open, arc && arc_eye_open < 1.0f);
    nb_avatar_core_tick(&avatar_, now - last_tick_ms_);
    last_tick_ms_ = now;
    nb_avatar_core_get_frame(&avatar_, &frame_);
    // The banner first, so the channels are placed around where it really is.
    UpdateBanner();
    const DeviceState device = Application::GetInstance().GetDeviceState();
    nb_overlay_input_t channels_in = {};
    channels_in.winner = expression;
    channels_in.listening = device == kDeviceStateListening;
    channels_in.voice = Application::GetInstance().GetAudioService().IsVoiceDetected();
    channels_in.sleeping = sleeping;
    channels_in.net_down = net_down_;
    channels_in.safety_stop = safety_stop_;
    // The turn says whether the server has the question (the hand) and whether the
    // answer has really begun (the bubble), which Speaking alone does not: it starts
    // before any sentence or sound.
    nb_turn_out_t turn_out;
    {
        std::lock_guard<std::mutex> lock(turn_mutex_);
        nb_turn_device_t turn_device = NB_TURN_DEVICE_OTHER;
        if (device == kDeviceStateIdle) {
            turn_device = NB_TURN_DEVICE_IDLE;
        } else if (device == kDeviceStateListening) {
            turn_device = NB_TURN_DEVICE_LISTENING;
        } else if (device == kDeviceStateSpeaking) {
            turn_device = NB_TURN_DEVICE_SPEAKING;
        }
        nb_turn_device(&turn_, turn_device);
        nb_turn_update(&turn_, levels_.Speaker(now) > kAudibleLevel, now, &turn_out);
    }
    if (turn_out.stalled_now) {
        ShowNotification("Demorando para responder", 4000);
    }
    channels_in.wait_confirmed = turn_out.wait_confirmed;
    channels_in.speaking = device == kDeviceStateSpeaking && turn_out.speech_started;
    channels_in.audio_level = channels_in.speaking ? levels_.Speaker(now) : levels_.Mic(now);
    nb_overlay_update(&overlay_, &channels_in, now, &overlay_frame_);
    PlaceChannels();
    InvalidateChanged(now);
    first_frame_queued_ = true;
    ticks_++;
}

// Anchors each channel to the eyes, keeps it inside the visible glass and
// hides it where the banner (its real height, measured by LVGL) covers it.
void FaceDisplay::PlaceChannels() {
    const float screen_w = static_cast<float>(lv_display_get_horizontal_resolution(nullptr));
    const float screen_h = static_cast<float>(lv_display_get_vertical_resolution(nullptr));
    const nb_overlay_screen_t screen = {screen_w, screen_h, DISPLAY_CORNER_RADIUS,
                                        DISPLAY_SAFE_MARGIN};
    float banner_top = screen_h;
    if (banner_shown_) {
        lv_obj_update_layout(banner_box_);
        lv_area_t area;
        lv_obj_get_coords(banner_box_, &area);
        banner_top = static_cast<float>(area.y1);
    }
    nb_overlay_anchor_t pose_anchor;
    nb_overlay_anchor_from_pose(&frame_.pose, kDesignScale, &pose_anchor);

    const nb_overlay_rect_t* activity_extent = nullptr;
    if (overlay_frame_.activity == NB_ACTIVITY_BARS) {
        activity_extent = &kBarsExtent;
    } else if (overlay_frame_.activity == NB_ACTIVITY_SPEECH) {
        activity_extent = &kBubbleExtent;
    }
    channels_.activity = pose_anchor;
    channels_.activity_visible = true;
    if (activity_extent != nullptr) {
        nb_overlay_clamp_anchor(activity_extent, &screen, &channels_.activity);
        channels_.activity_visible = !nb_overlay_hidden_by_banner(
            activity_extent, &channels_.activity, screen_h, banner_top);
    }

    const nb_overlay_rect_t* gesture_extent = nullptr;
    switch (overlay_frame_.gesture) {
        case NB_GESTURE_HAND: gesture_extent = &kHandExtent; break;
        case NB_GESTURE_HEARTS: gesture_extent = &kHeartsExtent; break;
        case NB_GESTURE_ZS: gesture_extent = &kZsExtent; break;
        default: break;
    }
    channels_.gesture = pose_anchor;
    channels_.gesture_visible = true;
    if (gesture_extent != nullptr) {
        nb_overlay_clamp_anchor(gesture_extent, &screen, &channels_.gesture);
        channels_.gesture_visible = !nb_overlay_hidden_by_banner(
            gesture_extent, &channels_.gesture, screen_h, banner_top);
    }

    // The mark starts flush in the top right corner of the rectangle and is
    // pushed in until the curve no longer cuts it.
    const nb_overlay_rect_t tech = {screen_w * 0.5f - kTechSize, -screen_h * 0.5f,
                                    screen_w * 0.5f, -screen_h * 0.5f + kTechSize};
    nb_overlay_anchor_t tech_anchor = {0.0f, 0.0f, 1.0f};
    nb_overlay_clamp_anchor(&tech, &screen, &tech_anchor);
    channels_.tech_left = screen_w * 0.5f + tech_anchor.dx + tech.x0;
    channels_.tech_top = screen_h * 0.5f + tech_anchor.dy + tech.y0;
}

// Runs on the LVGL task. Takes the lock only to expire the banner and copy
// its text out, and touches the objects only when something changed.
void FaceDisplay::UpdateBanner() {
    char text[NB_BANNER_TEXT_MAX];
    bool visible;
    uint32_t revision;
    std::shared_ptr<LvglFont> new_font;
    {
        std::lock_guard<std::mutex> lock(banner_mutex_);
        new_font = std::move(pending_font_);
        pending_font_.reset();
        visible = nb_banner_update(&banner_, NowMs());
        revision = banner_.revision;
        if (visible && (!banner_shown_ || revision != banner_shown_revision_)) {
            memcpy(text, banner_.text, sizeof(text));
        } else {
            text[0] = '\0';
        }
    }

    // The label's style holds a raw lv_font_t*, so the font object must stay
    // alive for as long as the style points at it: banner_font_ owns it, and
    // the previous owner is released only after the style points at the new
    // font (the old reference drops when new_font replaces it below).
    if (new_font != nullptr && new_font != banner_font_ && new_font->font() != nullptr) {
        const lv_font_t* font = new_font->font();
        lv_obj_set_style_text_font(banner_label_, font, 0);
        lv_obj_set_style_max_height(
            banner_box_, lv_font_get_line_height(font) * kBannerMaxLines + 2 * kBannerPad, 0);
        banner_font_ = std::move(new_font);
    }

    if (!visible) {
        if (banner_shown_) {
            lv_obj_add_flag(banner_box_, LV_OBJ_FLAG_HIDDEN);
            banner_shown_ = false;
        }
        return;
    }
    if (text[0] == '\0') {
        return;  // already showing this revision
    }

    lv_label_set_text(banner_label_, text);
    lv_obj_remove_flag(banner_box_, LV_OBJ_FLAG_HIDDEN);
    banner_shown_ = true;
    banner_shown_revision_ = revision;
}

void FaceDisplay::OnDraw(lv_event_t* event) {
    auto* self = static_cast<FaceDisplay*>(lv_event_get_user_data(event));
    if (self->boot_active_) {
        lv_area_t area;
        lv_obj_get_coords(self->face_, &area);
        lv_draw_image_dsc_t dsc;
        lv_draw_image_dsc_init(&dsc);
        dsc.src = &self->boot_image_;
        lv_draw_image(lv_event_get_layer(event), &dsc, &area);
        return;
    }
    if (!self->frame_.enabled) {
        return;
    }
    const int64_t started = esp_timer_get_time();
    lv_area_t area;
    lv_obj_get_coords(self->face_, &area);
    const Painter painter = {lv_event_get_layer(event), (area.x1 + area.x2 + 1) * 0.5f,
                             (area.y1 + area.y2 + 1) * 0.5f};
    PaintFace(painter, self->frame_, self->overlay_frame_, self->channels_);
    const uint32_t us = static_cast<uint32_t>(esp_timer_get_time() - started);
    self->draw_frames_++;
    self->draw_us_sum_ += us;
    uint32_t seen = self->draw_us_max_;
    while (us > seen && !self->draw_us_max_.compare_exchange_weak(seen, us)) {
    }
}

// Asks LVGL to redraw only where this frame differs from the one on the
// screen: the box of what it will draw together with the box of the last one
// (to wipe what has moved away). Nothing at all when the frame draws the same
// thing. Every few seconds the whole face is redrawn anyway, so a mistake in
// the boxes could only ever show as a short-lived smudge.
void FaceDisplay::InvalidateChanged(uint32_t now) {
    lv_area_t face;
    lv_obj_get_coords(face_, &face);
    Recorder rec;
    const Painter painter = {nullptr, (face.x1 + face.x2 + 1) * 0.5f, (face.y1 + face.y2 + 1) * 0.5f,
                             &rec};
    PaintFace(painter, frame_, overlay_frame_, channels_);

    const bool refresh = !have_drawn_ || now - last_full_ms_ >= kFullRefreshMs;
    if (refresh) {
        lv_obj_invalidate(face_);
        last_full_ms_ = now;
    } else {
        // Each part is invalidated on its own: the pixels outside the parts that
        // changed are the same as on the screen, and LVGL repaints the changed
        // areas from the whole frame in z-order, so overlaps stay right.
        for (int g = 0; g < kDrawGroups; ++g) {
            const Recorder::Group& now_g = rec.groups[g];
            const bool same = now_g.any == drawn_any_[g] && now_g.hash == drawn_hash_[g] &&
                              (!now_g.any || (now_g.box.x1 == drawn_box_[g].x1 &&
                                              now_g.box.y1 == drawn_box_[g].y1 &&
                                              now_g.box.x2 == drawn_box_[g].x2 &&
                                              now_g.box.y2 == drawn_box_[g].y2));
            if (same) {
                continue;
            }
            lv_area_t dirty = now_g.box;
            bool any = now_g.any;
            if (drawn_any_[g]) {
                if (any) {
                    dirty.x1 = std::min<int32_t>(dirty.x1, drawn_box_[g].x1);
                    dirty.y1 = std::min<int32_t>(dirty.y1, drawn_box_[g].y1);
                    dirty.x2 = std::max<int32_t>(dirty.x2, drawn_box_[g].x2);
                    dirty.y2 = std::max<int32_t>(dirty.y2, drawn_box_[g].y2);
                } else {
                    dirty = drawn_box_[g];
                    any = true;
                }
            }
            if (any) {
                lv_obj_invalidate_area(face_, &dirty);
            }
        }
    }
    have_drawn_ = true;
    for (int g = 0; g < kDrawGroups; ++g) {
        drawn_any_[g] = rec.groups[g].any;
        drawn_box_[g] = rec.groups[g].box;
        drawn_hash_[g] = rec.groups[g].hash;
    }
}

FaceDisplay::DrawStats FaceDisplay::TakeDrawStats() {
    DrawStats s;
    s.ticks = ticks_.exchange(0);
    s.frames = draw_frames_.exchange(0);
    const uint32_t sum = draw_us_sum_.exchange(0);
    s.avg_us = s.frames > 0 ? sum / s.frames : 0;
    s.max_us = draw_us_max_.exchange(0);
    return s;
}
