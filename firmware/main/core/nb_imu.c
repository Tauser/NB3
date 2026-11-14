#include "nb_imu.h"

#include <math.h>
#include <string.h>

#define NB_IMU_PI 3.14159265f

nb_imu_config_t nb_imu_default_config(void) {
    nb_imu_config_t cfg = {
        .still_gyro_dps = 6.0f,
        .still_acc_g = 0.05f,
        .rest_ms = 800,
        .move_gyro_dps = 25.0f,
        .move_acc_g = 0.12f,
        .move_ms = 120,
        .lie_deg = 55.0f,
        .upright_deg = 30.0f,
        .shake_g = 0.8f,
        .shake_peaks = 3,
        .shake_window_ms = 1200,
        .shake_cooldown_ms = 2000,
        .fall_g = 0.35f,
        .fall_ms = 60,
        .fall_rearm_g = 0.8f,
        .fall_after_peak_ms = 400,
        .lowpass_alpha = 0.1f,
    };
    return cfg;
}

void nb_imu_init(nb_imu_t *imu, const nb_imu_config_t *cfg) {
    memset(imu, 0, sizeof(*imu));
    imu->cfg = *cfg;
    if (imu->cfg.shake_peaks > NB_IMU_MAX_SHAKE_PEAKS) {
        imu->cfg.shake_peaks = NB_IMU_MAX_SHAKE_PEAKS;
    }
    if (imu->cfg.shake_peaks == 0) {
        imu->cfg.shake_peaks = 1;
    }
    imu->state = NB_IMU_SETTLING;
    imu->fall_armed = true;
}

static float norm3(const float v[3]) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

static float dist3(const float a[3], const float b[3]) {
    const float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    return norm3(d);
}

static float angle_deg(const float a[3], const float unit_b[3]) {
    const float n = norm3(a);
    if (n < 1e-6f) {
        return 0.0f;
    }
    float c = (a[0] * unit_b[0] + a[1] * unit_b[1] + a[2] * unit_b[2]) / n;
    if (c > 1.0f) c = 1.0f;
    if (c < -1.0f) c = -1.0f;
    return acosf(c) * 180.0f / NB_IMU_PI;
}

// Free fall and shake look at the raw magnitude, before the rest/motion
// machine, so they fire whatever the robot was doing.
static nb_imu_event_t check_fall(nb_imu_t *imu, float mag, uint32_t now_ms) {
    const nb_imu_config_t *c = &imu->cfg;
    if (mag > c->fall_rearm_g) {
        imu->fall_armed = true;
    }
    if (mag >= c->fall_g) {
        imu->falling = false;
        return NB_IMU_NONE;
    }
    if (!imu->falling) {
        imu->falling = true;
        imu->fall_since_ms = now_ms;
    }
    // Each swing of a shake dips near 0 g right after a peak; a drop starts
    // from a hand or a table, not from a hard jolt.
    if (imu->have_peak && now_ms - imu->last_peak_ms < c->fall_after_peak_ms) {
        return NB_IMU_NONE;
    }
    if (imu->fall_armed && now_ms - imu->fall_since_ms >= c->fall_ms) {
        imu->fall_armed = false;
        return NB_IMU_FREE_FALL;
    }
    return NB_IMU_NONE;
}

static nb_imu_event_t check_shake(nb_imu_t *imu, float mag, uint32_t now_ms) {
    const nb_imu_config_t *c = &imu->cfg;
    const bool above = mag > 1.0f + c->shake_g;
    const bool rising = above && !imu->above_peak;
    imu->above_peak = above;
    if (!rising || (int32_t)(now_ms - imu->shake_quiet_until_ms) < 0) {
        return NB_IMU_NONE;
    }
    // Keep only the peaks inside the window, then add this one.
    uint8_t kept = 0;
    for (uint8_t i = 0; i < imu->peak_count; i++) {
        if (now_ms - imu->peaks_ms[i] <= c->shake_window_ms) {
            imu->peaks_ms[kept++] = imu->peaks_ms[i];
        }
    }
    if (kept == NB_IMU_MAX_SHAKE_PEAKS) {
        memmove(imu->peaks_ms, imu->peaks_ms + 1, (kept - 1) * sizeof(imu->peaks_ms[0]));
        kept--;
    }
    imu->peaks_ms[kept++] = now_ms;
    imu->peak_count = kept;
    if (kept >= c->shake_peaks) {
        imu->peak_count = 0;
        imu->shake_quiet_until_ms = now_ms + c->shake_cooldown_ms;
        return NB_IMU_SHAKEN;
    }
    return NB_IMU_NONE;
}

// Called when a rest has lasted rest_ms: sets the reference on the first one
// and classifies the posture on the others.
static nb_imu_event_t settle(nb_imu_t *imu) {
    memcpy(imu->rest_acc, imu->lp, sizeof(imu->lp));
    const nb_imu_state_t from = imu->state;
    imu->state = NB_IMU_REST;
    if (from == NB_IMU_SETTLING) {
        const float n = norm3(imu->lp);
        if (n > 1e-6f) {
            for (int i = 0; i < 3; i++) imu->upright[i] = imu->lp[i] / n;
        }
        imu->lying = false;
        return NB_IMU_NONE;
    }
    if (from != NB_IMU_MOVING) {
        return NB_IMU_NONE;
    }
    const float tilt = angle_deg(imu->lp, imu->upright);
    if (!imu->lying && tilt > imu->cfg.lie_deg) {
        imu->lying = true;
        return NB_IMU_LAID_DOWN;
    }
    if (imu->lying && tilt < imu->cfg.upright_deg) {
        imu->lying = false;
        return NB_IMU_STOOD_UP;
    }
    return NB_IMU_PUT_DOWN;
}

nb_imu_event_t nb_imu_update(nb_imu_t *imu, const float acc[3], const float gyro[3],
                             uint32_t now_ms) {
    const nb_imu_config_t *c = &imu->cfg;
    const float mag = norm3(acc);
    const float gyro_norm = norm3(gyro);

    if (!imu->have_lowpass) {
        memcpy(imu->lp, acc, sizeof(imu->lp));
        imu->have_lowpass = true;
    } else {
        for (int i = 0; i < 3; i++) imu->lp[i] += c->lowpass_alpha * (acc[i] - imu->lp[i]);
    }

    // The first readings after power-up are zeros until the sensor has data;
    // a fall before the first rest would be that, not a drop.
    if (mag > 1.0f + c->shake_g) {
        imu->have_peak = true;
        imu->last_peak_ms = now_ms;
    }
    nb_imu_event_t fast = check_fall(imu, mag, now_ms);
    if (imu->state == NB_IMU_SETTLING && fast == NB_IMU_FREE_FALL) {
        fast = NB_IMU_NONE;
    }
    const nb_imu_event_t shake = check_shake(imu, mag, now_ms);
    if (fast == NB_IMU_NONE) {
        fast = shake;
    }

    const bool still = gyro_norm < c->still_gyro_dps && dist3(acc, imu->lp) < c->still_acc_g;
    if (still && !imu->still) {
        imu->still_since_ms = now_ms;
    }
    imu->still = still;

    nb_imu_event_t event = NB_IMU_NONE;
    if (imu->state == NB_IMU_REST) {
        const bool moving = gyro_norm > c->move_gyro_dps || dist3(acc, imu->rest_acc) > c->move_acc_g;
        if (moving && !imu->moving) {
            imu->moving_since_ms = now_ms;
        }
        imu->moving = moving;
        if (moving && now_ms - imu->moving_since_ms >= c->move_ms) {
            imu->state = NB_IMU_MOVING;
            imu->moving = false;
            event = NB_IMU_PICKED_UP;
        }
    } else if (still && now_ms - imu->still_since_ms >= c->rest_ms) {
        event = settle(imu);
    }

    // A drop or a shake outranks a posture event in the same sample. Both at
    // once needs a shake peak inside a rest, which the rest test excludes.
    return fast != NB_IMU_NONE ? fast : event;
}

float nb_imu_tilt_deg(const nb_imu_t *imu) {
    if (imu->state == NB_IMU_SETTLING) {
        return 0.0f;
    }
    return angle_deg(imu->lp, imu->upright);
}

bool nb_imu_has_reference(const nb_imu_t *imu) { return imu->state != NB_IMU_SETTLING; }

bool nb_imu_is_lying(const nb_imu_t *imu) { return imu->lying; }

const char *nb_imu_event_name(nb_imu_event_t event) {
    switch (event) {
        case NB_IMU_PICKED_UP: return "picked up";
        case NB_IMU_PUT_DOWN: return "put down";
        case NB_IMU_LAID_DOWN: return "laid down";
        case NB_IMU_STOOD_UP: return "stood up";
        case NB_IMU_SHAKEN: return "shaken";
        case NB_IMU_FREE_FALL: return "free fall";
        default: return "none";
    }
}
