#include "mood_lights.h"

#include <esp_log.h>
#include <esp_timer.h>

#include "application.h"
#include "board/config.h"
#include "settings.h"

#define TAG "MoodLights"

namespace {

// Fast enough that the dithering of nb_led_anim reads as steady light even at
// the lowest brightness (one step lit every few frames).
constexpr uint64_t kFramePeriodUs = 4000;

constexpr const char* kNamespace = "nb3_led";

// The boot screen's name colour (core/nb_boot_render), for the ears beside it.
constexpr nb_rgbf_t kBootIce = {127.0f, 216.0f, 245.0f};

void Save(const nb_led_settings_t& s) {
    Settings store(kNamespace, true);
    store.SetBool("on", s.on);
    store.SetInt("bright", s.brightness);
    store.SetBool("fixed", s.fixed_color);
    store.SetInt("rgb", (s.color.r << 16) | (s.color.g << 8) | s.color.b);
}

nb_led_settings_t Load(uint8_t default_brightness) {
    nb_led_settings_t s;
    nb_led_settings_default(&s, default_brightness);
    Settings store(kNamespace, false);
    s.on = store.GetBool("on", s.on);
    s.brightness = static_cast<uint8_t>(store.GetInt("bright", s.brightness));
    s.fixed_color = store.GetBool("fixed", s.fixed_color);
    const int32_t rgb = store.GetInt("rgb", 0xFFFFFF);
    s.color.r = static_cast<uint8_t>(rgb >> 16);
    s.color.g = static_cast<uint8_t>(rgb >> 8);
    s.color.b = static_cast<uint8_t>(rgb);
    nb_led_settings_clamp(&s);
    return s;
}

uint32_t NowMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

nb_conv_state_t ConversationOf(DeviceState state) {
    switch (state) {
    case kDeviceStateConnecting: return NB_CONV_WAITING;
    case kDeviceStateListening: return NB_CONV_LISTENING;
    case kDeviceStateSpeaking: return NB_CONV_SPEAKING;
    default: return NB_CONV_REST;
    }
}

}  // namespace

MoodLights::MoodLights(gpio_num_t gpio, uint32_t count, uint8_t max_brightness,
                       ExpressionArbiter& arbiter, const AudioLevels& levels,
                       const BootEars* boot_ears)
    : arbiter_(arbiter), levels_(levels), boot_ears_(boot_ears), count_(count) {
    settings_ = Load(max_brightness);
    nb_mood_init(&mood_, settings_.brightness, NowMs());
    nb_conv_led_init(&conversation_, NB_CONV_HOLD_MS);
    nb_led_anim_init(&anim_, NowMs(), true);

    led_strip_config_t strip_cfg = {};
    strip_cfg.strip_gpio_num = gpio;
    strip_cfg.max_leds = count;
    strip_cfg.led_model = LED_MODEL_WS2812;
    strip_cfg.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;
    led_strip_rmt_config_t rmt_cfg = {};
    rmt_cfg.clk_src = RMT_CLK_SRC_DEFAULT;
    rmt_cfg.resolution_hz = 10 * 1000 * 1000;
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &strip_));
    led_strip_clear(strip_);

    if (xTaskCreate(TaskEntry, "nb_mood", 3072, this, 3, &task_) != pdPASS) {
        task_ = nullptr;
        ESP_LOGE(TAG, "task not created: the body lights stay off");
        return;
    }
    // The tick is 10 ms; a timer paces the frames and wakes the task.
    esp_timer_create_args_t timer_args = {};
    timer_args.callback = [](void* arg) { xTaskNotifyGive(static_cast<TaskHandle_t>(arg)); };
    timer_args.arg = task_;
    timer_args.name = "nb_mood_frame";
    if (esp_timer_create(&timer_args, &frame_timer_) != ESP_OK ||
        esp_timer_start_periodic(frame_timer_, kFramePeriodUs) != ESP_OK) {
        ESP_LOGE(TAG, "frame timer not started: the body lights stay off");
    }
}

MoodLights::~MoodLights() {
    if (frame_timer_ != nullptr) {
        esp_timer_stop(frame_timer_);
        esp_timer_delete(frame_timer_);
    }
    if (task_ != nullptr) {
        vTaskDelete(task_);
    }
    if (strip_ != nullptr) {
        led_strip_clear(strip_);
        led_strip_del(strip_);
    }
}

nb_led_settings_t MoodLights::Settings() {
    std::lock_guard<std::mutex> lock(settings_mutex_);
    return settings_;
}

void MoodLights::Apply(const nb_led_settings_t& settings) {
    nb_led_settings_t clamped = settings;
    nb_led_settings_clamp(&clamped);
    {
        std::lock_guard<std::mutex> lock(settings_mutex_);
        settings_ = clamped;
    }
    Save(clamped);  // outside the lock: NVS can take a while
}

void MoodLights::TaskEntry(void* arg) {
    static_cast<MoodLights*>(arg)->Run();
}

void MoodLights::Run() {
    // Logical order of nb_led_anim (left a, left b, right a, right b) to the chain.
    const uint32_t kChain[NB_LED_ANIM_LEDS] = {MOOD_LED_LEFT_FIRST, MOOD_LED_LEFT_FIRST + 1,
                                               MOOD_LED_RIGHT_FIRST, MOOD_LED_RIGHT_FIRST + 1};
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        const uint32_t now = NowMs();
        nb_led_settings_t settings = Settings();
        const float master = settings.on ? settings.brightness / 255.0f : 0.0f;

        // Colors at full scale; the brightness is applied once, in the renderer.
        const nb_expression_t expression = arbiter_.Resolve();
        mood_.max_brightness = 255;
        nb_mood_set_expression(&mood_, expression);
        nb_rgb_t color = nb_mood_step(&mood_, now);
        const nb_conv_state_t conversation = nb_conv_led_step(
            &conversation_, ConversationOf(Application::GetInstance().GetDeviceState()), now);
        nb_led_mode_t mode = expression == NB_EXPR_DIZZY ? NB_LED_MODE_SPIN : NB_LED_MODE_MOOD;
        float voice = 0.0f;
        if (conversation != NB_CONV_REST) {
            color = nb_conv_led_color(conversation, 255);
            settings.fixed_color = false;  // the conversation's colors say what the robot is doing
            switch (conversation) {
                case NB_CONV_LISTENING:
                    mode = NB_LED_MODE_LISTEN;
                    voice = levels_.Mic(now);
                    break;
                case NB_CONV_SPEAKING:
                    mode = NB_LED_MODE_SPEAK;
                    voice = levels_.Speaker(now);
                    break;
                default:
                    mode = NB_LED_MODE_THINK;
                    break;
            }
        }
        // Only the color comes from the settings here; on/off and brightness are master.
        settings.on = true;
        settings.brightness = 255;
        color = nb_led_settings_resolve(&settings, color);
        const nb_rgbf_t base = {static_cast<float>(color.r), static_cast<float>(color.g),
                                static_cast<float>(color.b)};

        nb_rgb_t frame[NB_LED_ANIM_LEDS];
        const BootEars::Levels ears =
            boot_ears_ != nullptr ? boot_ears_->Get() : BootEars::Levels{};
        if (ears.active) {
            const float k = ears.mood;
            const nb_rgbf_t tint = {kBootIce.r + (base.r - kBootIce.r) * k,
                                    kBootIce.g + (base.g - kBootIce.g) * k,
                                    kBootIce.b + (base.b - kBootIce.b) * k};
            nb_led_anim_render_levels(&anim_, tint, ears.a, ears.b, master, now, frame);
        } else {
            nb_led_anim_render(&anim_, mode, base, voice, master, now, frame);
        }
        for (uint32_t i = 0; i < NB_LED_ANIM_LEDS; i++) {
            if (kChain[i] < count_) {
                led_strip_set_pixel(strip_, kChain[i], frame[i].r, frame[i].g, frame[i].b);
            }
        }
        if (led_strip_refresh(strip_) != ESP_OK) {
            ESP_LOGW(TAG, "refresh failed");
        }
    }
}
