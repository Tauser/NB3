#include <math.h>

#include "nb_imu.h"
#include "nb_test.h"

#define PERIOD_MS 20u

typedef struct {
    nb_imu_t imu;
    uint32_t now;
    int counts[NB_IMU_FREE_FALL + 1];
    nb_imu_event_t last;
} rig_t;

static const float kUpright[3] = {0.0f, 0.0f, 1.0f};
static const float kNoGyro[3] = {0.0f, 0.0f, 0.0f};

static void feed(rig_t *r, const float acc[3], const float gyro[3], int samples) {
    for (int i = 0; i < samples; i++) {
        nb_imu_event_t e = nb_imu_update(&r->imu, acc, gyro, r->now);
        r->now += PERIOD_MS;
        if (e != NB_IMU_NONE) {
            r->counts[e]++;
            r->last = e;
        }
    }
}

static void rig_init(rig_t *r) {
    memset(r, 0, sizeof(*r));
    nb_imu_config_t cfg = nb_imu_default_config();
    nb_imu_init(&r->imu, &cfg);
    r->now = 1000;
    feed(r, kUpright, kNoGyro, 60);  // 1.2 s standing still: reference learned
}

static int total(const rig_t *r) {
    int n = 0;
    for (int i = 1; i <= NB_IMU_FREE_FALL; i++) n += r->counts[i];
    return n;
}

// Gravity tilted by `deg` around the x axis.
static void tilted(float deg, float out[3]) {
    const float rad = deg * 3.14159265f / 180.0f;
    out[0] = 0.0f;
    out[1] = sinf(rad);
    out[2] = cosf(rad);
}

// Hand motion: rotating at 60 deg/s with a little acceleration on top.
static void carry(rig_t *r, int samples) {
    const float gyro[3] = {60.0f, 0.0f, 0.0f};
    const float acc[3] = {0.1f, 0.15f, 1.05f};
    feed(r, acc, gyro, samples);
}

static void test_learns_reference_without_events(void) {
    rig_t r;
    rig_init(&r);
    NB_CHECK(nb_imu_has_reference(&r.imu));
    NB_CHECK_EQ_INT(0, total(&r));
    NB_CHECK(nb_imu_tilt_deg(&r.imu) < 1.0f);
}

static void test_no_reference_while_moving_at_start(void) {
    rig_t r;
    memset(&r, 0, sizeof(r));
    nb_imu_config_t cfg = nb_imu_default_config();
    nb_imu_init(&r.imu, &cfg);
    carry(&r, 100);
    NB_CHECK(!nb_imu_has_reference(&r.imu));
    NB_CHECK_EQ_INT(0, total(&r));
}

static void test_pick_up_then_put_down(void) {
    rig_t r;
    rig_init(&r);
    carry(&r, 20);
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_PICKED_UP]);
    feed(&r, kUpright, kNoGyro, 60);
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_PUT_DOWN]);
    NB_CHECK_EQ_INT(2, total(&r));
}

static void test_knock_is_not_a_pick_up(void) {
    rig_t r;
    rig_init(&r);
    const float gyro[3] = {80.0f, 0.0f, 0.0f};
    const float acc[3] = {0.0f, 0.4f, 1.3f};
    feed(&r, acc, gyro, 3);  // 60 ms jolt, below move_ms
    feed(&r, kUpright, kNoGyro, 60);
    NB_CHECK_EQ_INT(0, total(&r));
}

static void test_lay_down_and_stand_up(void) {
    rig_t r;
    rig_init(&r);
    float side[3];
    tilted(90.0f, side);
    carry(&r, 20);
    feed(&r, side, kNoGyro, 80);
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_LAID_DOWN]);
    NB_CHECK_EQ_INT(0, r.counts[NB_IMU_PUT_DOWN]);
    NB_CHECK(nb_imu_tilt_deg(&r.imu) > 80.0f);
    NB_CHECK(nb_imu_is_lying(&r.imu));
    carry(&r, 20);
    NB_CHECK(nb_imu_is_lying(&r.imu));  // still lying while carried
    feed(&r, kUpright, kNoGyro, 80);
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_STOOD_UP]);
    NB_CHECK(!nb_imu_is_lying(&r.imu));
}

static void test_small_tilt_is_put_down(void) {
    rig_t r;
    rig_init(&r);
    float slight[3];
    tilted(20.0f, slight);
    carry(&r, 20);
    feed(&r, slight, kNoGyro, 80);
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_PUT_DOWN]);
    NB_CHECK_EQ_INT(0, r.counts[NB_IMU_LAID_DOWN]);
}

static void test_lying_hysteresis(void) {
    rig_t r;
    rig_init(&r);
    float side[3], half[3];
    tilted(90.0f, side);
    tilted(45.0f, half);  // between upright_deg and lie_deg
    carry(&r, 20);
    feed(&r, side, kNoGyro, 80);
    carry(&r, 20);
    feed(&r, half, kNoGyro, 80);
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_LAID_DOWN]);
    NB_CHECK_EQ_INT(0, r.counts[NB_IMU_STOOD_UP]);
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_PUT_DOWN]);
}

static void shake_cycle(rig_t *r, int cycles) {
    const float gyro[3] = {200.0f, 0.0f, 0.0f};
    const float hi[3] = {0.0f, 1.5f, 1.4f};   // ~2.05 g
    const float lo[3] = {0.0f, -0.6f, 0.3f};  // ~0.67 g
    for (int i = 0; i < cycles; i++) {
        feed(r, hi, gyro, 3);
        feed(r, lo, gyro, 3);
    }
}

static void test_shake(void) {
    rig_t r;
    rig_init(&r);
    shake_cycle(&r, 4);  // 4 peaks in under a second
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_SHAKEN]);
}

static void test_shake_cooldown(void) {
    rig_t r;
    rig_init(&r);
    shake_cycle(&r, 8);  // ~960 ms of shaking: one report, then quiet
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_SHAKEN]);
    feed(&r, kUpright, kNoGyro, 60);
    shake_cycle(&r, 4);
    NB_CHECK_EQ_INT(2, r.counts[NB_IMU_SHAKEN]);
}

static void test_slow_peaks_are_not_a_shake(void) {
    rig_t r;
    rig_init(&r);
    const float hi[3] = {0.0f, 1.5f, 1.4f};
    for (int i = 0; i < 4; i++) {
        feed(&r, hi, kNoGyro, 2);
        feed(&r, kUpright, kNoGyro, 40);  // 800 ms between peaks
    }
    NB_CHECK_EQ_INT(0, r.counts[NB_IMU_SHAKEN]);
}

static void test_free_fall_once_per_drop(void) {
    rig_t r;
    rig_init(&r);
    const float zero_g[3] = {0.0f, 0.02f, 0.05f};
    feed(&r, zero_g, kNoGyro, 10);  // 200 ms falling
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_FREE_FALL]);
    const float impact[3] = {0.0f, 0.5f, 2.5f};
    feed(&r, impact, kNoGyro, 2);
    feed(&r, zero_g, kNoGyro, 10);  // bounce right after the impact: same drop
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_FREE_FALL]);
    feed(&r, kUpright, kNoGyro, 30);
    feed(&r, zero_g, kNoGyro, 10);  // dropped again: re-armed by the impact
    NB_CHECK_EQ_INT(2, r.counts[NB_IMU_FREE_FALL]);
}

static void test_deep_shake_is_not_a_fall(void) {
    // Hard shaking: each swing dips to ~0.1 g for 80 ms after its peak.
    rig_t r;
    rig_init(&r);
    const float gyro[3] = {300.0f, 0.0f, 0.0f};
    const float hi[3] = {0.0f, 1.8f, 1.6f};   // ~2.4 g
    const float lo[3] = {0.0f, 0.05f, 0.08f};  // ~0.1 g
    for (int i = 0; i < 5; i++) {
        feed(&r, hi, gyro, 2);
        feed(&r, lo, gyro, 4);
    }
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_SHAKEN]);
    NB_CHECK_EQ_INT(0, r.counts[NB_IMU_FREE_FALL]);
}

static void test_brief_low_g_is_not_a_fall(void) {
    rig_t r;
    rig_init(&r);
    const float low[3] = {0.0f, 0.0f, 0.2f};
    feed(&r, low, kNoGyro, 2);  // 40 ms
    feed(&r, kUpright, kNoGyro, 20);
    NB_CHECK_EQ_INT(0, r.counts[NB_IMU_FREE_FALL]);
}

static void test_any_mounting_orientation(void) {
    // Sensor mounted on its side: gravity on -y while the robot stands.
    rig_t r;
    memset(&r, 0, sizeof(r));
    nb_imu_config_t cfg = nb_imu_default_config();
    nb_imu_init(&r.imu, &cfg);
    r.now = 1000;
    const float stand[3] = {0.0f, -1.0f, 0.0f};
    const float lie[3] = {1.0f, 0.0f, 0.0f};
    feed(&r, stand, kNoGyro, 60);
    carry(&r, 20);
    feed(&r, lie, kNoGyro, 80);
    NB_CHECK_EQ_INT(1, r.counts[NB_IMU_LAID_DOWN]);
}

static void test_zero_readings_at_start_are_not_a_fall(void) {
    rig_t r;
    memset(&r, 0, sizeof(r));
    nb_imu_config_t cfg = nb_imu_default_config();
    nb_imu_init(&r.imu, &cfg);
    const float zero[3] = {0.0f, 0.0f, 0.0f};
    feed(&r, zero, kNoGyro, 5);
    // The gravity average climbs from zero first (~0.6 s), then the rest.
    feed(&r, kUpright, kNoGyro, 100);
    NB_CHECK_EQ_INT(0, total(&r));
    NB_CHECK(nb_imu_has_reference(&r.imu));
}

static void test_event_names(void) {
    NB_CHECK_EQ_STR("picked up", nb_imu_event_name(NB_IMU_PICKED_UP));
    NB_CHECK_EQ_STR("free fall", nb_imu_event_name(NB_IMU_FREE_FALL));
    NB_CHECK_EQ_STR("none", nb_imu_event_name(NB_IMU_NONE));
}

int main(void) {
    test_learns_reference_without_events();
    test_no_reference_while_moving_at_start();
    test_pick_up_then_put_down();
    test_knock_is_not_a_pick_up();
    test_lay_down_and_stand_up();
    test_small_tilt_is_put_down();
    test_lying_hysteresis();
    test_shake();
    test_shake_cooldown();
    test_slow_peaks_are_not_a_shake();
    test_free_fall_once_per_drop();
    test_brief_low_g_is_not_a_fall();
    test_deep_shake_is_not_a_fall();
    test_any_mounting_orientation();
    test_zero_readings_at_start_are_not_a_fall();
    test_event_names();
    NB_TEST_MAIN_END();
}
