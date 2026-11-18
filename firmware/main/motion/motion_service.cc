#include "motion_service.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <esp_log.h>
#include <esp_timer.h>

#include "board/config.h"

#define TAG "Motion"

namespace {

constexpr uint32_t kPeriodMs = 50;
constexpr uint32_t kLogPeriodMs = 5000;
// Silent servos: a few quiet cycles tell it is not a lost frame.
constexpr nb_bus_backoff_cfg_t kBackoff = {5, 500};
// A waypoint is given a little more than its travel time before the next.
constexpr uint32_t kStepMarginMs = 60;

uint32_t NowMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

const char* AxisName(int axis) {
    return axis == NB_MOTION_SAFETY_AXIS_PAN ? "pan" : "tilt";
}

bool Reached(uint32_t now, uint32_t due) {
    return static_cast<int32_t>(now - due) >= 0;
}

// Signed degrees to counts from the centre (nb_scs_deg_to_counts takes only
// positive angles).
int DegToCounts(float deg) {
    const int counts = static_cast<int>(nb_scs_deg_to_counts(std::fabs(deg)));
    return deg < 0.0f ? -counts : counts;
}

// One axis's safe range from degrees around its centre; the sign says which
// way the servo turns, so the lower count may be either end.
void SetLimit(nb_motion_safety_cfg_t* cfg, nb_motion_safety_axis_t axis, int center, int sign,
              float low_deg, float high_deg) {
    const int a = center + sign * DegToCounts(low_deg);
    const int b = center + sign * DegToCounts(high_deg);
    const int top = static_cast<int>(NB_SCS_POSITION_MAX);
    cfg->pos_min[axis] = static_cast<uint16_t>(std::clamp(std::min(a, b), 0, top));
    cfg->pos_max[axis] = static_cast<uint16_t>(std::clamp(std::max(a, b), 0, top));
}

}  // namespace

MotionService::MotionService(uint8_t pan_id, uint8_t tilt_id, SoundBank* sounds)
    : bus_(SERVO_UART_PORT, SERVO_UART_TX, SERVO_UART_RX, SERVO_UART_BAUD),
      sounds_(sounds) {
    ids_[NB_MOTION_SAFETY_AXIS_PAN] = pan_id;
    ids_[NB_MOTION_SAFETY_AXIS_TILT] = tilt_id;
    nb_motion_safety_cfg_t cfg = nb_motion_safety_default_cfg();
    SetLimit(&cfg, NB_MOTION_SAFETY_AXIS_PAN, SERVO_PAN_CENTER, SERVO_PAN_SIGN,
             -SERVO_PAN_LIMIT_DEG, SERVO_PAN_LIMIT_DEG);
    SetLimit(&cfg, NB_MOTION_SAFETY_AXIS_TILT, SERVO_TILT_CENTER, SERVO_TILT_SIGN,
             -SERVO_TILT_DOWN_LIMIT_DEG, SERVO_TILT_UP_LIMIT_DEG);
    nb_motion_safety_init(&safety_, &cfg);
    nb_bus_backoff_init(&backoff_, &kBackoff);
    // The head's limits are the safety's: a plan never asks what the veto
    // would refuse.
    geometry_ = {SERVO_PAN_CENTER,
                 SERVO_TILT_CENTER,
                 cfg.pos_min[NB_MOTION_SAFETY_AXIS_PAN],
                 cfg.pos_max[NB_MOTION_SAFETY_AXIS_PAN],
                 cfg.pos_min[NB_MOTION_SAFETY_AXIS_TILT],
                 cfg.pos_max[NB_MOTION_SAFETY_AXIS_TILT],
                 SERVO_PAN_SIGN,
                 SERVO_TILT_SIGN,
                 1.0f / nb_scs_counts_to_deg(1)};
    if (!bus_.ok()) {
        state_ = NB_MOTION_SAFETY_STATE_FAULT;
        return;
    }
    if (xTaskCreate(TaskEntry, "nb_motion", 4096, this, 5, &task_) != pdPASS) {
        task_ = nullptr;
        state_ = NB_MOTION_SAFETY_STATE_FAULT;
        ESP_LOGE(TAG, "task not created: no servos");
    }
}

MotionService::~MotionService() {
    if (task_ != nullptr) {
        vTaskDelete(task_);
    }
}

void MotionService::TaskEntry(void* arg) {
    static_cast<MotionService*>(arg)->Run();
}

// --- Requests from other tasks ---------------------------------------------

bool MotionService::Play(const nb_head_plan_t& plan) {
    if (task_ == nullptr || State() == NB_MOTION_SAFETY_STATE_FAULT || plan.count <= 0) {
        return false;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    pending_plan_ = plan;
    plan_pending_ = true;
    return true;
}

void MotionService::Relax() {
    relax_asked_ = true;
}

void MotionService::RequestGoal(nb_motion_safety_axis_t axis, uint16_t position,
                                uint16_t time_ms) {
    if (static_cast<int>(axis) < 0 || static_cast<int>(axis) >= NB_MOTION_SAFETY_AXIS_COUNT) {
        return;
    }
    // The other axis stays where it is.
    const Status s = Read();
    nb_head_plan_t plan = {};
    plan.count = 1;
    plan.points[0].pan = axis == NB_MOTION_SAFETY_AXIS_PAN ? position
                                                           : s.position[NB_MOTION_SAFETY_AXIS_PAN];
    plan.points[0].tilt = axis == NB_MOTION_SAFETY_AXIS_TILT
                              ? position
                              : s.position[NB_MOTION_SAFETY_AXIS_TILT];
    plan.points[0].time_ms = time_ms;
    plan.total_ms = time_ms;
    Play(plan);
}

nb_motion_safety_state_t MotionService::State() {
    return static_cast<nb_motion_safety_state_t>(state_.load());
}

nb_motion_safety_fault_t MotionService::Fault() {
    return static_cast<nb_motion_safety_fault_t>(fault_.load());
}

MotionService::Status MotionService::Read() {
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

MotionService::RecoverResult MotionService::Recover() {
    recover_result_ = kRecoverPending;
    recover_asked_ = true;
    for (int i = 0; i < 50 && recover_result_ == kRecoverPending; i++) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    const int r = recover_result_.exchange(kRecoverPending);
    return r == kRecoverPending ? RecoverResult::kNoAnswer : static_cast<RecoverResult>(r);
}

// --- Motion task -------------------------------------------------------------

// Pings the configured ids; if one is silent, lists who is on the bus.
void MotionService::FindServos() {
    bool all = true;
    for (int a = 0; a < NB_MOTION_SAFETY_AXIS_COUNT; a++) {
        const bool found = bus_.Ping(ids_[a]);
        ESP_LOGI(TAG, "%s id %u: %s", AxisName(a), ids_[a], found ? "answers" : "silent");
        all = all && found;
    }
    if (all) {
        return;
    }
    int count = 0;
    for (int id = 0; id < NB_SCS_ID_BROADCAST; id++) {
        if (bus_.Ping(static_cast<uint8_t>(id))) {
            ESP_LOGW(TAG, "servo found at id %d", id);
            count++;
        }
    }
    ESP_LOGW(TAG, "bus scan: %d servo(s) answer (timeouts %lu, bad frames %lu)", count,
             static_cast<unsigned long>(bus_.timeouts()),
             static_cast<unsigned long>(bus_.bad_frames()));
}

void MotionService::LogReadings() {
    ESP_LOGI(TAG, "bus: %lu timeouts, %lu bad frames, %lu rejected readings",
             static_cast<unsigned long>(bus_.timeouts()),
             static_cast<unsigned long>(bus_.bad_frames()),
             static_cast<unsigned long>(bus_.rejected()));
    for (int a = 0; a < NB_MOTION_SAFETY_AXIS_COUNT; a++) {
        if (!seen_[a]) {
            ESP_LOGW(TAG, "%s: no reading (%lu misses)", AxisName(a),
                     static_cast<unsigned long>(misses_[a]));
            continue;
        }
        const nb_scs_feedback_t& f = last_[a];
        ESP_LOGI(TAG, "%s: pos %u (seen %u..%u), load %d, %.1f V, %u C, error 0x%02x, %lu misses",
                 AxisName(a), f.position, min_[a], max_[a], f.load,
                 nb_scs_voltage_mv(f.voltage_dv) / 1000.0, f.temperature_c, last_error_[a],
                 static_cast<unsigned long>(misses_[a]));
    }
    switch (nb_motion_safety_get_state(&safety_)) {
        case NB_MOTION_SAFETY_STATE_INIT: ESP_LOGI(TAG, "safety: not armed"); break;
        case NB_MOTION_SAFETY_STATE_OK:
            ESP_LOGI(TAG, "safety: armed, %s", torque_on_ ? "holding" : "free");
            break;
        default:
            ESP_LOGW(TAG, "safety: FAULT %s on %s",
                     nb_motion_safety_fault_name(nb_motion_safety_get_fault(&safety_)),
                     AxisName(nb_motion_safety_get_fault_axis(&safety_)));
            break;
    }
}

// Servos power up holding their position, and Relax() lets go too. Only a
// release confirmed on both servos tells the safety no goal is held.
bool MotionService::Release() {
    bool all_free = true;
    for (int a = 0; a < NB_MOTION_SAFETY_AXIS_COUNT; a++) {
        if (!nb_motion_safety_torque_allowed(&safety_, false, NowMs())) {
            all_free = false;
            continue;
        }
        const bool written = bus_.WriteTorque(ids_[a], false);
        bool enabled = true;
        const bool read = bus_.ReadTorque(ids_[a], &enabled);
        const bool free = written && read && !enabled;
        all_free = all_free && free;
        ESP_LOGI(TAG, "%s torque off: %s", AxisName(a),
                 !written ? "write failed" : !read ? "not confirmed" : enabled ? "still on" : "free");
    }
    if (all_free) {
        nb_motion_safety_released(&safety_);
    }
    return all_free;
}

// Ready to move: the safety armed and both servos holding where they are.
bool MotionService::Hold(uint32_t now_ms) {
    if (torque_on_ && nb_motion_safety_get_state(&safety_) == NB_MOTION_SAFETY_STATE_OK) {
        return true;
    }
    // A free servo turned by hand past its limits is not a fault: holding it
    // there would be, so this waits until it is put back.
    for (int a = 0; a < NB_MOTION_SAFETY_AXIS_COUNT; a++) {
        const auto axis = static_cast<nb_motion_safety_axis_t>(a);
        const uint16_t here = last_[a].position;
        if (nb_motion_safety_clamp_position(&safety_, axis, here) != here) {
            ESP_LOGW(TAG, "not holding: %s at %u is outside its safe range %u..%u: put it back "
                     "by hand", AxisName(a), here, safety_.cfg.pos_min[a], safety_.cfg.pos_max[a]);
            return false;
        }
    }
    if (nb_motion_safety_get_state(&safety_) == NB_MOTION_SAFETY_STATE_INIT &&
        !nb_motion_safety_arm(&safety_, now_ms)) {
        return false;  // readings not fresh yet
    }
    for (int a = 0; a < NB_MOTION_SAFETY_AXIS_COUNT; a++) {
        const auto axis = static_cast<nb_motion_safety_axis_t>(a);
        const uint16_t here = last_[a].position;
        const nb_motion_safety_cmd_result_t r = nb_motion_safety_command(&safety_, axis, here, now_ms);
        if (r != NB_MOTION_SAFETY_CMD_OK) {
            ESP_LOGW(TAG, "not holding: %s at %u refused (%d)", AxisName(a), here, r);
            return false;
        }
        const nb_scs_goal_t goal = {ids_[a], here, 0, 0};
        if (!bus_.WriteGoal(goal)) {
            // Armed but unable to hold: leave OK the only way there is.
            ESP_LOGW(TAG, "not holding: %s goal preload failed", AxisName(a));
            nb_motion_safety_trip(&safety_, NB_MOTION_SAFETY_FAULT_FEEDBACK_LOST, axis);
            return false;
        }
    }
    for (int a = 0; a < NB_MOTION_SAFETY_AXIS_COUNT; a++) {
        if (!nb_motion_safety_torque_allowed(&safety_, true, now_ms) ||
            !bus_.WriteTorque(ids_[a], true)) {
            ESP_LOGW(TAG, "not holding: %s torque on refused or failed", AxisName(a));
            nb_motion_safety_trip(&safety_, NB_MOTION_SAFETY_FAULT_FEEDBACK_LOST,
                                  static_cast<nb_motion_safety_axis_t>(a));
            torque_on_ = true;  // the fault path releases both
            return false;
        }
    }
    torque_on_ = true;
    ESP_LOGI(TAG, "holding: pan %u, tilt %u", last_[NB_MOTION_SAFETY_AXIS_PAN].position,
             last_[NB_MOTION_SAFETY_AXIS_TILT].position);
    return true;
}

// Takes a new plan if one came, and sends the next waypoint when it is due.
void MotionService::PlayStep(uint32_t now_ms) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (plan_pending_) {
            plan_ = pending_plan_;
            plan_pending_ = false;
            release_after_plan_ = false;  // a new move cancels a pending relax
            plan_step_ = 0;
            step_due_ms_ = now_ms;
        }
    }
    if (plan_step_ >= plan_.count || !Reached(now_ms, step_due_ms_)) {
        return;
    }
    if (!Hold(now_ms)) {
        plan_ = {};  // dropped: asking again is the caller's choice
        return;
    }
    const nb_head_waypoint_t& w = plan_.points[plan_step_++];
    const uint16_t target[NB_MOTION_SAFETY_AXIS_COUNT] = {w.pan, w.tilt};
    for (int a = 0; a < NB_MOTION_SAFETY_AXIS_COUNT; a++) {
        const auto axis = static_cast<nb_motion_safety_axis_t>(a);
        const nb_motion_safety_cmd_result_t r =
            nb_motion_safety_command(&safety_, axis, target[a], now_ms);
        if (r != NB_MOTION_SAFETY_CMD_OK) {
            ESP_LOGW(TAG, "%s to %u refused (%d)", AxisName(a), target[a], r);
            continue;
        }
        const nb_scs_goal_t goal = {ids_[a], target[a], w.time_ms, 0};
        if (!bus_.WriteGoal(goal)) {
            ESP_LOGW(TAG, "%s to %u: write failed", AxisName(a), target[a]);
        }
    }
    step_due_ms_ = now_ms + w.time_ms + kStepMarginMs;
}

void MotionService::HandleRecover(uint32_t now_ms) {
    if (!recover_asked_.exchange(false)) {
        return;
    }
    if (nb_motion_safety_get_state(&safety_) != NB_MOTION_SAFETY_STATE_FAULT) {
        recover_result_ = static_cast<int>(RecoverResult::kNotFaulted);
        return;
    }
    const nb_motion_safety_fault_t was = nb_motion_safety_get_fault(&safety_);
    if (torque_on_ || !nb_motion_safety_reset_fault(&safety_, now_ms)) {
        ESP_LOGW(TAG, "recover refused: %s still present", nb_motion_safety_fault_name(was));
        recover_result_ = static_cast<int>(RecoverResult::kRefused);
        return;
    }
    ESP_LOGI(TAG, "recovered from %s: the next move holds again", nb_motion_safety_fault_name(was));
    fault_logged_ = false;
    recover_result_ = static_cast<int>(RecoverResult::kRecovered);
}

void MotionService::PublishStatus() {
    Status s;
    s.state = nb_motion_safety_get_state(&safety_);
    s.fault = nb_motion_safety_get_fault(&safety_);
    s.fault_axis = nb_motion_safety_get_fault_axis(&safety_);
    s.holding = torque_on_;
    s.moving = plan_step_ < plan_.count;
    for (int a = 0; a < NB_MOTION_SAFETY_AXIS_COUNT; a++) {
        s.answering[a] = seen_[a] && misses_[a] == last_misses_[a];
        s.position[a] = last_[a].position;
        s.out_of_range[a] =
            seen_[a] && nb_motion_safety_clamp_position(
                            &safety_, static_cast<nb_motion_safety_axis_t>(a), last_[a].position) !=
                            last_[a].position;
        s.temperature_c[a] = last_[a].temperature_c;
        s.voltage_mv[a] = static_cast<uint16_t>(nb_scs_voltage_mv(last_[a].voltage_dv));
        last_misses_[a] = misses_[a];
    }
    state_ = s.state;
    fault_ = s.fault;
    std::lock_guard<std::mutex> lock(mutex_);
    status_ = s;
}

void MotionService::Run() {
    FindServos();
    torque_on_ = !Release();
    uint32_t last_log = NowMs();
    TickType_t wake = xTaskGetTickCount();
    while (true) {
        const uint32_t now = NowMs();
        // Armed, the safety needs every reading: it trips by itself when they
        // stop. Otherwise a bus nobody answers on is only probed now and then.
        const bool use_bus = nb_motion_safety_get_state(&safety_) == NB_MOTION_SAFETY_STATE_OK ||
                             nb_bus_backoff_due(&backoff_, now);
        bool answered = false;
        for (int a = 0; use_bus && a < NB_MOTION_SAFETY_AXIS_COUNT; a++) {
            nb_scs_feedback_t f;
            uint8_t error = 0;
            if (!bus_.ReadFeedback(ids_[a], &f, &error)) {
                misses_[a]++;
                continue;
            }
            answered = true;
            if (!seen_[a] || f.position < min_[a]) {
                min_[a] = f.position;
            }
            if (!seen_[a] || f.position > max_[a]) {
                max_[a] = f.position;
            }
            seen_[a] = true;
            last_[a] = f;
            last_error_[a] = error;
            const nb_motion_safety_feedback_t fb = {
                f.position, static_cast<uint16_t>(std::abs(f.load)), f.temperature_c,
                static_cast<uint16_t>(nb_scs_voltage_mv(f.voltage_dv))};
            nb_motion_safety_update(&safety_, static_cast<nb_motion_safety_axis_t>(a), &fb, now);
        }
        if (use_bus) {
            switch (nb_bus_backoff_report(&backoff_, answered, now)) {
                case NB_BUS_BACKOFF_ENTERED:
                    ESP_LOGW(TAG, "servos silent: trying the bus every %lu ms until one answers",
                             static_cast<unsigned long>(backoff_.cfg.probe_period_ms));
                    break;
                case NB_BUS_BACKOFF_LEFT:
                    ESP_LOGI(TAG, "servos answer again: back to the full rate");
                    break;
                case NB_BUS_BACKOFF_NO_CHANGE:
                    break;
            }
        }
        nb_motion_safety_heartbeat(&safety_, now);
        nb_motion_safety_tick(&safety_, now);
        const bool faulted = nb_motion_safety_get_state(&safety_) == NB_MOTION_SAFETY_STATE_FAULT;
        if (faulted != safety_told_) {
            safety_told_ = faulted;
            if (safety_sink_) {
                safety_sink_(faulted);
            }
        }
        if (faulted) {
            plan_ = {};
            {
                // A plan queued just before the trip was planned from where the
                // head was then; after a recover it would move unasked.
                std::lock_guard<std::mutex> lock(mutex_);
                plan_pending_ = false;
            }
            if (torque_on_ && use_bus) {
                torque_on_ = !Release();  // tried again every cycle until both are free
            }
            if (!fault_logged_) {
                fault_logged_ = true;
                ESP_LOGE(TAG, "FAULT %s on %s: servos released until recovered",
                         nb_motion_safety_fault_name(nb_motion_safety_get_fault(&safety_)),
                         AxisName(nb_motion_safety_get_fault_axis(&safety_)));
                LogReadings();
                if (sounds_ != nullptr) {
                    sounds_->Play(SoundBank::kSafetyStop);
                }
            }
            relax_asked_ = false;
            release_after_plan_ = false;
            HandleRecover(now);
        } else {
            HandleRecover(now);
            // A relax asked while the bus is being spared waits for its next try.
            if (use_bus && relax_asked_.exchange(false)) {
                // Back to center first, then let go: a head is not dropped
                // wherever it was turned.
                nb_head_plan_t center;
                if (torque_on_ &&
                    nb_head_plan(&geometry_, NB_HEAD_CENTER, 0.0f, 0.0f, 1,
                                 last_[NB_MOTION_SAFETY_AXIS_PAN].position,
                                 last_[NB_MOTION_SAFETY_AXIS_TILT].position, &center)) {
                    plan_ = center;
                    plan_step_ = 0;
                    step_due_ms_ = now;
                    release_after_plan_ = true;
                } else {
                    plan_ = {};
                    torque_on_ = !Release();
                }
            }
            PlayStep(now);
            if (release_after_plan_ && plan_step_ >= plan_.count && Reached(now, step_due_ms_)) {
                release_after_plan_ = false;
                plan_ = {};
                torque_on_ = !Release();
            }
        }
        PublishStatus();
        if (now - last_log >= kLogPeriodMs) {
            LogReadings();
            last_log = now;
        }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(kPeriodMs));
    }
}
