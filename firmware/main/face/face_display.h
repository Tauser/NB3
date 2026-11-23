#ifndef NB3_FACE_DISPLAY_H
#define NB3_FACE_DISPLAY_H

#include <atomic>
#include <memory>
#include <functional>
#include <mutex>
#include <string>

#include <lvgl.h>

#include "behavior/expression_arbiter.h"
#include "behavior/mood_modifier.h"
#include "core/nb_overlay.h"
#include "core/nb_overlay_anchor.h"
#include "core/nb_turn.h"
#include "face/audio_levels.h"
#include "face/boot_ears.h"
#include "core/nb_avatar.h"
#include "core/nb_gaze.h"
#include "core/nb_banner.h"
#include "core/nb_boot_render.h"
#include "core/nb_boot_seq.h"
#include "display/lcd_display.h"
#include "display/lvgl_display/lvgl_font.h"

// The parts of a frame that are tracked apart for redrawing: only the parts
// that changed are invalidated, so a speech bubble that animates does not
// repaint the eyes under its box.
enum DrawGroup : int {
    kGroupEyes = 0,
    kGroupTech,
    kGroupActivity,
    kGroupGesture,
    kGroupDizzy,
    kDrawGroups,
};

// Where each overlay channel is drawn this frame: the anchor follows the eyes
// and is kept on the screen, and a channel the banner covers is not drawn.
struct ChannelLayout {
    nb_overlay_anchor_t activity = {};
    nb_overlay_anchor_t gesture = {};
    float tech_left = 0.0f;  // screen position of the technical mark's top left
    float tech_top = 0.0f;
    bool activity_visible = true;
    bool gesture_visible = true;
};

// The NB3 screen on the ST7789. SpiLcdDisplay is used only for the panel,
// LVGL port and display lock; none of xiaozhi's layout is created. Every UI
// call xiaozhi makes lands here: emotions become arbiter proposals, system
// messages (Wi-Fi setup, activation code, errors, notifications) go to the
// banner, and the rest (status bar, chat subtitles, previews) is not shown.
//
// The face is the NB avatar (core/nb_avatar), redrawn every frame from the
// expression the arbiter resolves, with three overlay channels on top
// (core/nb_overlay): activity (listening bars or speech bubble), gesture (hand,
// hearts or Zs) and technical condition. Cheeks belong to the pose.
class FaceDisplay : public SpiLcdDisplay {
public:
    FaceDisplay(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_handle_t panel, int width,
                int height, int offset_x, int offset_y, bool mirror_x, bool mirror_y, bool swap_xy,
                ExpressionArbiter& arbiter, MoodModifier& mood, const AudioLevels& levels);

    void SetupUI() override;
    void SetEmotion(const char* emotion) override;

    // xiaozhi UI hooks that NB3 does not render.
    void SetStatus(const char* status) override;
    void ShowNotification(const char* notification, int duration_ms = 3000) override;
    void ShowNotification(const std::string& notification, int duration_ms = 3000) override;
    void SetChatMessage(const char* role, const char* content) override;
    void ClearChatMessages() override {}
    void SetPreviewImage(std::unique_ptr<LvglImage>) override {}
    void UpdateStatusBar(bool = false) override {}
    void SetHideSubtitle(bool) override {}
    void SetTheme(Theme* theme) override;

    // The boot screen (core/nb_boot_seq, D-037) plays from SetupUI() until the
    // server answers, then the avatar takes over. The board sets these before
    // SetupUI(): whether to play it at all (not after a crash: the face comes
    // back at once), what to do once the first frame is on the panel (the
    // backlight, so the panel's power-on garbage is never seen) and how to play
    // its sounds (nb_boot_sound_t bits, each told once, on its cue). Both run
    // on the LVGL task. The head LEDs follow the screen through `ears`.
    void SetBootShow(bool show) { boot_show_ = show; }
    void SetFirstFrameListener(std::function<void()> listener) {
        first_frame_listener_ = std::move(listener);
    }
    void SetBootSounds(std::function<void(uint32_t sounds)> play) {
        boot_sounds_ = std::move(play);
    }
    void SetBootEars(BootEars* ears) { boot_ears_ = ears; }
    // A stage of the boot was reached (the status dots). Any task, any time.
    void SetBootStage(nb_boot_stage_t stage) { boot_stages_ |= 1u << stage; }
    // A touch: the rest of the boot screen is skipped. Any task.
    void SkipBootScreen() { boot_skip_ = true; }

    // From the energy: the calmest arousal the gaze may show.
    void SetEnergy(float arousal);
    // From the behavior, on entering or leaving sleep (eyes nearly shut, no
    // looking around, Zs). Any task.
    void SetSleeping(bool sleeping) { sleeping_ = sleeping; }
    // Told every non-empty chat message (role "user", "assistant" or
    // "system"), for the conversation log. Set once at boot, before the
    // protocol starts; runs in the caller's task.
    void SetChatSink(std::function<void(const char* role, const char* content)> sink) {
        chat_sink_ = std::move(sink);
    }
    // The technical marks of channel T: the last try to reach the server failed
    // (LinkMonitor) and the motion safety stopped the servos (MotionService).
    // They stay while the condition lasts. Any task.
    void SetNetDown(bool down) { net_down_ = down; }
    void SetSafetyStop(bool stopped) { safety_stop_ = stopped; }
    // From the arc: where to look and how open the eyes are, used while the
    // arc's face wins the arbiter.
    void SetArc(bool active, const nb_avatar_look_t& look, float eye_open);

    // Where the eyes look (degrees, screen convention: yaw > 0 = the robot's
    // left, pitch > 0 = down), for the head to follow. False when they look
    // at the user rather than on their own. Any task.
    bool FaceLook(float* yaw, float* pitch) const;

    // How many errors xiaozhi has reported (server or network failures shown
    // as an error banner), for telling when the cloud is out of reach.
    uint32_t ErrorsSeen() const { return errors_seen_; }

    // For the CPU report, since the last call: face updates (ticks), calls of
    // the draw callback (LVGL draws a frame in several slices, so there are
    // more of them than ticks) and what each took. Only the callback's time,
    // not the rasterizing LVGL does afterwards nor the flush to the panel.
    struct DrawStats {
        uint32_t ticks = 0;
        uint32_t frames = 0;
        uint32_t avg_us = 0;
        uint32_t max_us = 0;
    };
    DrawStats TakeDrawStats();

private:
    static void OnTimer(lv_timer_t* timer);
    static void OnDraw(lv_event_t* event);
    static void OnRefreshStart(lv_event_t* event);
    static void OnRefreshReady(lv_event_t* event);
    bool StartBoot();
    void BootTick(uint32_t now);
    void EndBoot(uint32_t now);
    void Tick();
    void InvalidateChanged(uint32_t now);
    void ShowBanner(nb_banner_kind_t kind, const char* text, uint32_t timeout_ms);
    void UpdateBanner();
    void PlaceChannels();

    ExpressionArbiter& arbiter_;
    MoodModifier& mood_;
    const AudioLevels& levels_;
    std::atomic<float> energy_arousal_{1.0f};
    std::function<void(const char*, const char*)> chat_sink_;
    std::atomic<bool> sleeping_{false};
    std::mutex turn_mutex_;  // held for a copy: events come from the main task
    nb_turn_t turn_;
    std::atomic<bool> net_down_{false};
    std::atomic<bool> safety_stop_{false};
    std::mutex arc_mutex_;  // held for a copy
    bool arc_active_ = false;
    nb_avatar_look_t arc_look_ = {};
    float arc_eye_open_ = 1.0f;
    std::atomic<float> look_yaw_{0.0f};
    std::atomic<float> look_pitch_{0.0f};
    std::atomic<bool> look_own_{false};
    std::atomic<uint32_t> errors_seen_{0};
    std::atomic<uint32_t> ticks_{0};
    std::atomic<uint32_t> draw_frames_{0};
    std::atomic<uint32_t> draw_us_sum_{0};
    std::atomic<uint32_t> draw_us_max_{0};

    // Owned by the LVGL task.
    lv_obj_t* face_ = nullptr;
    nb_avatar_core_state_t avatar_;
    nb_gaze_t gaze_;  // LVGL task only
    nb_avatar_render_frame_t frame_;
    nb_expression_t shown_ = NB_EXPR_NEUTRAL;
    uint32_t last_tick_ms_ = 0;
    nb_overlay_t overlay_;
    nb_overlay_frame_t overlay_frame_ = {};
    ChannelLayout channels_ = {};
    // What the last invalidated frame draws (LVGL task only).
    bool have_drawn_ = false;
    bool drawn_any_[kDrawGroups] = {};
    lv_area_t drawn_box_[kDrawGroups] = {};
    uint32_t drawn_hash_[kDrawGroups] = {};
    uint32_t last_full_ms_ = 0;

    // Boot screen. boot_scene_ and boot_pixels_ live in PSRAM only while it
    // plays (LVGL task, after SetupUI()).
    bool boot_show_ = true;
    std::function<void()> first_frame_listener_;
    std::function<void(uint32_t)> boot_sounds_;
    BootEars* boot_ears_ = nullptr;
    std::atomic<uint32_t> boot_stages_{0};
    std::atomic<bool> boot_skip_{false};
    bool boot_active_ = false;
    bool first_frame_queued_ = false;  // a frame was invalidated: the next refresh shows it
    bool first_frame_told_ = false;
    // Per phase (INTRO, NAME, FINALE), for the summary logged at the end.
    struct BootStats {
        uint32_t frames = 0;
        uint32_t wall_ms = 0;
        uint32_t render_us = 0;
        uint32_t repaint_px = 0;
        uint32_t refreshes = 0;   // LVGL refreshes: drawing and sending to the panel
        uint32_t refresh_us = 0;
    };
    BootStats boot_stats_[NB_BOOT_PHASE_DONE] = {};
    uint32_t boot_last_ms_ = 0;
    int64_t refresh_started_us_ = 0;
    nb_boot_seq_t boot_seq_ = {};
    nb_boot_scene_t* boot_scene_ = nullptr;
    uint16_t* boot_pixels_ = nullptr;
    lv_image_dsc_t boot_image_ = {};
    nb_boot_box_t boot_boxes_[NB_BOOT_REGIONS] = {};  // what the last frame drew

    // System banner. xiaozhi calls arrive from other tasks and only touch
    // banner_ and last_status_ under banner_mutex_ (held for microseconds);
    // the LVGL task copies the result out in Tick() and is the only one to
    // touch the objects below.
    std::mutex banner_mutex_;
    nb_banner_t banner_;
    std::string last_status_;  // last SetStatus text: says what a "system" message is
    std::shared_ptr<LvglFont> pending_font_;  // from SetTheme, under banner_mutex_
    std::shared_ptr<LvglFont> banner_font_;   // LVGL task only: the font the label points at
    lv_obj_t* banner_box_ = nullptr;
    lv_obj_t* banner_label_ = nullptr;
    uint32_t banner_shown_revision_ = 0;
    bool banner_shown_ = false;
};

#endif  // NB3_FACE_DISPLAY_H
