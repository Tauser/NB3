#ifndef NB_IMU_H
#define NB_IMU_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Body events from an accelerometer + gyroscope in the robot's base. Samples
// come in g and degrees per second at a steady rate; the caller supplies the
// time. "Upright" is learned from the first rest after start, so the sensor
// can be mounted in any orientation as long as the robot boots standing.
//
// A rest is a stretch where the gyro is quiet and the acceleration does not
// change. Leaving a rest with sustained motion is a pick-up; a short knock on
// the table is not. Reaching a rest again is a put-down, reported as
// lying down or standing up when the gravity direction moved far enough from
// upright. Shakes and free fall are detected in any state.
typedef enum {
    NB_IMU_NONE = 0,
    NB_IMU_PICKED_UP,   // left a rest with sustained motion
    NB_IMU_PUT_DOWN,    // came to rest in the same posture class as before
    NB_IMU_LAID_DOWN,   // came to rest tilted far from upright
    NB_IMU_STOOD_UP,    // came to rest upright again after lying
    NB_IMU_SHAKEN,      // several strong acceleration peaks in a short window
    NB_IMU_FREE_FALL,   // near-zero acceleration long enough to be a drop
} nb_imu_event_t;

typedef struct {
    float still_gyro_dps;    // rest: gyro norm below this
    float still_acc_g;       // rest: acceleration within this of its average
    uint32_t rest_ms;        // rest: stillness held this long
    float move_gyro_dps;     // motion: gyro norm above this
    float move_acc_g;        // motion: acceleration this far from the rest one
    uint32_t move_ms;        // motion held this long counts as a pick-up
    float lie_deg;           // tilt from upright that is lying down
    float upright_deg;       // tilt back under this is upright again
    float shake_g;           // shake peak: |a| above 1 g + this
    uint8_t shake_peaks;     // peaks needed inside shake_window_ms
    uint32_t shake_window_ms;
    uint32_t shake_cooldown_ms;
    float fall_g;            // free fall: |a| below this
    uint32_t fall_ms;        // ... for this long
    float fall_rearm_g;      // |a| above this arms the next free fall
    uint32_t fall_after_peak_ms;  // no fall this soon after a shake peak
    float lowpass_alpha;     // weight of each sample in the gravity average
} nb_imu_config_t;

typedef enum {
    NB_IMU_SETTLING = 0,  // no upright reference yet
    NB_IMU_REST,
    NB_IMU_MOVING,
} nb_imu_state_t;

#define NB_IMU_MAX_SHAKE_PEAKS 8

typedef struct {
    nb_imu_config_t cfg;
    nb_imu_state_t state;
    bool have_lowpass;
    float lp[3];           // running average of the acceleration (gravity)
    float rest_acc[3];     // gravity at the last rest
    float upright[3];      // gravity when standing, unit vector
    bool lying;
    bool still;
    uint32_t still_since_ms;
    bool moving;
    uint32_t moving_since_ms;
    bool above_peak;
    uint8_t peak_count;
    uint32_t peaks_ms[NB_IMU_MAX_SHAKE_PEAKS];
    uint32_t shake_quiet_until_ms;
    bool falling;
    bool fall_armed;
    uint32_t fall_since_ms;
    bool have_peak;
    uint32_t last_peak_ms;  // latest |a| above 1 + shake_g
} nb_imu_t;

// Defaults for a 50 Hz stream from a sensor bolted to the robot's base.
nb_imu_config_t nb_imu_default_config(void);

void nb_imu_init(nb_imu_t *imu, const nb_imu_config_t *cfg);

// Feeds one sample (acc in g, gyro in deg/s) and returns at most one event.
nb_imu_event_t nb_imu_update(nb_imu_t *imu, const float acc[3], const float gyro[3],
                             uint32_t now_ms);

// Angle between the current gravity average and upright, in degrees; 0
// before the first rest.
float nb_imu_tilt_deg(const nb_imu_t *imu);

bool nb_imu_has_reference(const nb_imu_t *imu);

// Posture after the latest rest: lying since a LAID_DOWN, until a STOOD_UP.
bool nb_imu_is_lying(const nb_imu_t *imu);

const char *nb_imu_event_name(nb_imu_event_t event);

#ifdef __cplusplus
}
#endif

#endif // NB_IMU_H
