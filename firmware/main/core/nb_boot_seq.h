#ifndef NB_BOOT_SEQ_H
#define NB_BOOT_SEQ_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The boot screen's timeline, "Despertar" (docs/README.md D-037). A line of
// light grows from the centre and opens into the name (INTRO); while the
// server has not answered, the name breathes (NAME); then it folds back into a
// line that splits into the eyes, which open and blink once (FINALE), and the
// avatar takes over (DONE). Four status dots under the name follow the real
// stages of the boot. The head LEDs ("ears") and three short sounds follow
// the same clock. Drawing is nb_boot_render's job; this only says what is on
// the screen, on the ears and in the speaker at a given time.
//
// The name waits for the server, so the eyes only open on a robot that can
// talk. Something the user has to see (Wi-Fi setup, an activation code, an
// error) or the waiting limit releases it anyway, and a touch skips the rest.

typedef enum {
    NB_BOOT_STAGE_SCREEN = 0,  // the first frame is on the screen
    NB_BOOT_STAGE_SAFETY,      // motion_safety guards the servos
    NB_BOOT_STAGE_WIFI,        // the network is up
    NB_BOOT_STAGE_SERVER,      // the server answered: ready to talk
    NB_BOOT_STAGES,
} nb_boot_stage_t;

typedef enum {
    NB_BOOT_PHASE_INTRO = 0,
    NB_BOOT_PHASE_NAME,
    NB_BOOT_PHASE_FINALE,
    NB_BOOT_PHASE_DONE,
} nb_boot_phase_t;

// Sounds, as bits of nb_boot_frame_t.sounds; each plays once.
typedef enum {
    NB_BOOT_SOUND_HUM = 1 << 0,    // a low hum under the line of light
    NB_BOOT_SOUND_CHORD = 1 << 1,  // a bell chord as the name opens
    NB_BOOT_SOUND_HELLO = 1 << 2,  // two rising notes as the eyes open
} nb_boot_sound_t;

#define NB_BOOT_INTRO_MS 1900u      // line, opening into the name, highlight sweep
#define NB_BOOT_FINALE_MS 1750u     // fold, line to the eyes, eyes open, glow out, one blink
#define NB_BOOT_WAIT_MAX_MS 15000u  // from the start: the face comes without the server
#define NB_BOOT_CHORD_MS 1120u      // from the start: the name has just opened
#define NB_BOOT_HELLO_MS 850u       // into the finale: the eyes start to open
#define NB_BOOT_DOT_STEP_MS 350u    // a dot never lights before k steps from the start
#define NB_BOOT_DOT_RAMP_MS 200u
#define NB_BOOT_BREATH_MS 2600u     // one breath of the waiting name
#define NB_BOOT_BREATH_DEPTH 0.22f  // how far the name dims at the bottom of a breath

typedef struct {
    uint32_t start_ms;
    nb_boot_phase_t phase;
    uint32_t phase_ms;  // when the current phase began
    bool stage_seen[NB_BOOT_STAGES];
    uint32_t stage_ms[NB_BOOT_STAGES];
    bool released;      // the name may give way to the eyes
    uint32_t sounds_told;
    float level_at_fold;  // the name's brightness when the fold began
    float last_level;
    float ears_at_fold[2];
    float last_ears[2];
} nb_boot_seq_t;

// What to show now. Times are in seconds from the start of their phase.
typedef struct {
    nb_boot_phase_t phase;
    float intro_s;   // INTRO
    float name_s;    // NAME
    float finale_s;  // FINALE
    // The name's brightness: 1 when whole, lower while it breathes. In the
    // FINALE, the level it had when the fold began (the fold brings it to 1).
    float level;
    float dots[NB_BOOT_STAGES];  // each status dot, 0 dim .. 1 lit
    float dots_alpha;            // the row of dots, 1 until it fades in the finale
    uint32_t sounds;             // nb_boot_sound_t bits due on this update
    // The ears, mirrored left and right: the upper LED (a) and the lower one
    // (b), 0 off .. 1 full, and how far their colour has gone from the name's
    // ice to the mood's (0 .. 1).
    float ear_a;
    float ear_b;
    float ear_mood;
} nb_boot_frame_t;

// `skip` (the boot after a crash or a brownout) starts DONE: the face comes
// back at once.
void nb_boot_seq_init(nb_boot_seq_t *seq, uint32_t now_ms, bool skip);

// A stage of the boot was reached, at or after the start; later calls for the
// same stage are ignored. SERVER also releases the name.
void nb_boot_seq_stage(nb_boot_seq_t *seq, nb_boot_stage_t stage, uint32_t now_ms);

// Something the user must see needs the face now (it still folds, quickly).
void nb_boot_seq_release(nb_boot_seq_t *seq);

// A touch: straight to the face.
void nb_boot_seq_skip(nb_boot_seq_t *seq, uint32_t now_ms);

// Advances the timeline (wraparound-safe) and fills `out`.
void nb_boot_seq_update(nb_boot_seq_t *seq, uint32_t now_ms, nb_boot_frame_t *out);

static inline bool nb_boot_seq_done(const nb_boot_seq_t *seq) {
    return seq->phase == NB_BOOT_PHASE_DONE;
}

#ifdef __cplusplus
}
#endif

#endif  // NB_BOOT_SEQ_H
