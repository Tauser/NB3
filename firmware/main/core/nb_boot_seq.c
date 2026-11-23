#include "nb_boot_seq.h"

#include <math.h>
#include <string.h>

static const float kPi = 3.14159265358979f;

// The dots fade out as the name folds, over this part of the finale.
static const float kDotFadeFrom = 0.1f;
static const float kDotFadeFor = 0.4f;

// The ears in the intro: dim while the line grows, then filling from the
// bottom LED up as the name opens, then settling into the breath.
static const float kEarDim = 0.12f;
static const float kEarFillB = 0.5f, kEarFillA = 0.8f, kEarFillFor = 0.7f;
static const float kEarSettleFrom = 1.5f, kEarSettleFor = 0.6f;
// In the finale: they dim while the name folds (an in-breath), pulse as the
// eyes open and decay into the mood's colour.
static const float kEarLow = 0.2f, kEarLowFrom = 0.3f, kEarLowFor = 0.5f;
static const float kEarPulseAt = 0.85f, kEarPulseDecay = 5.0f, kEarMoodFor = 0.75f;

static float clamp01(float x) {
    return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
}

static float lerpf(float a, float b, float u) {
    return a + (b - a) * u;
}

static float prog(float t, float from, float length) {
    return clamp01((t - from) / length);
}

static float out_cubic(float x) {
    const float f = 1.0f - x;
    return 1.0f - f * f * f;
}

static float seconds(uint32_t ms) {
    return (float)ms * 0.001f;
}

static void enter(nb_boot_seq_t *seq, nb_boot_phase_t phase, uint32_t now_ms) {
    seq->phase = phase;
    seq->phase_ms = now_ms;
}

void nb_boot_seq_init(nb_boot_seq_t *seq, uint32_t now_ms, bool skip) {
    memset(seq, 0, sizeof(*seq));
    seq->start_ms = now_ms;
    seq->last_level = 1.0f;
    seq->level_at_fold = 1.0f;
    enter(seq, skip ? NB_BOOT_PHASE_DONE : NB_BOOT_PHASE_INTRO, now_ms);
}

void nb_boot_seq_stage(nb_boot_seq_t *seq, nb_boot_stage_t stage, uint32_t now_ms) {
    if ((int)stage < 0 || stage >= NB_BOOT_STAGES || seq->stage_seen[stage]) {
        return;
    }
    seq->stage_seen[stage] = true;
    seq->stage_ms[stage] = now_ms;
    if (stage == NB_BOOT_STAGE_SERVER) {
        seq->released = true;
    }
}

void nb_boot_seq_release(nb_boot_seq_t *seq) {
    seq->released = true;
}

void nb_boot_seq_skip(nb_boot_seq_t *seq, uint32_t now_ms) {
    if (seq->phase != NB_BOOT_PHASE_DONE) {
        enter(seq, NB_BOOT_PHASE_DONE, now_ms);
    }
}

// The name's brightness while it waits: a slow cosine breath from full.
static float breath(uint32_t waited_ms) {
    const float phase = (float)(waited_ms % NB_BOOT_BREATH_MS) / (float)NB_BOOT_BREATH_MS;
    return 1.0f - NB_BOOT_BREATH_DEPTH * 0.5f * (1.0f - cosf(2.0f * kPi * phase));
}

// The ears breathe with the name, between 0.35 and 0.65.
static float ear_breath(float level) {
    return 0.35f + 0.3f * (level - (1.0f - NB_BOOT_BREATH_DEPTH)) / NB_BOOT_BREATH_DEPTH;
}

static void tell(nb_boot_seq_t *seq, nb_boot_frame_t *out, uint32_t sound, bool due) {
    if (due && !(seq->sounds_told & sound)) {
        seq->sounds_told |= sound;
        out->sounds |= sound;
    }
}

void nb_boot_seq_update(nb_boot_seq_t *seq, uint32_t now_ms, nb_boot_frame_t *out) {
    memset(out, 0, sizeof(*out));
    const uint32_t since_start = now_ms - seq->start_ms;
    if (since_start >= NB_BOOT_WAIT_MAX_MS) {
        seq->released = true;
    }

    if (seq->phase == NB_BOOT_PHASE_INTRO && now_ms - seq->phase_ms >= NB_BOOT_INTRO_MS) {
        enter(seq, NB_BOOT_PHASE_NAME, seq->phase_ms + NB_BOOT_INTRO_MS);
    }
    if (seq->phase == NB_BOOT_PHASE_NAME && seq->released) {
        // The fold starts from what the name and the ears show now.
        seq->level_at_fold = seq->last_level;
        seq->ears_at_fold[0] = seq->last_ears[0];
        seq->ears_at_fold[1] = seq->last_ears[1];
        enter(seq, NB_BOOT_PHASE_FINALE, now_ms);
    }
    if (seq->phase == NB_BOOT_PHASE_FINALE && now_ms - seq->phase_ms >= NB_BOOT_FINALE_MS) {
        enter(seq, NB_BOOT_PHASE_DONE, now_ms);
    }

    out->phase = seq->phase;
    if (seq->phase == NB_BOOT_PHASE_DONE) {
        return;
    }
    const uint32_t in_phase = now_ms - seq->phase_ms;
    const float t = seconds(since_start);
    out->level = 1.0f;
    if (seq->phase == NB_BOOT_PHASE_FINALE) {
        const float ft = seconds(in_phase);
        out->finale_s = ft;
        out->level = seq->level_at_fold;
        float ears[2];
        for (int k = 0; k < 2; ++k) {
            ears[k] = lerpf(seq->ears_at_fold[k], kEarLow, prog(ft, kEarLowFrom, kEarLowFor));
            if (ft >= kEarPulseAt) {
                ears[k] = 0.5f + 0.5f * expf(-(ft - kEarPulseAt) * kEarPulseDecay);
            }
        }
        out->ear_a = ears[0];
        out->ear_b = ears[1];
        out->ear_mood = prog(ft, kEarPulseAt, kEarMoodFor);
    } else {
        float waiting = 1.0f;  // the name's level and the ears' breath
        if (seq->phase == NB_BOOT_PHASE_INTRO) {
            out->intro_s = seconds(in_phase);
        } else {
            out->name_s = seconds(in_phase);
            waiting = breath(in_phase);
            out->level = waiting;
        }
        seq->last_level = out->level;
        if (t < kEarFillB) {
            out->ear_a = out->ear_b = kEarDim * t / kEarFillB;
        } else {
            const float fill_a = lerpf(kEarDim, 1.0f, out_cubic(prog(t, kEarFillA, kEarFillFor)));
            const float fill_b = lerpf(kEarDim, 1.0f, out_cubic(prog(t, kEarFillB, kEarFillFor)));
            const float settle = prog(t, kEarSettleFrom, kEarSettleFor);
            out->ear_a = lerpf(fill_a, ear_breath(waiting), settle);
            out->ear_b = lerpf(fill_b, ear_breath(waiting), settle);
        }
        seq->last_ears[0] = out->ear_a;
        seq->last_ears[1] = out->ear_b;
    }

    tell(seq, out, NB_BOOT_SOUND_HUM, true);
    tell(seq, out, NB_BOOT_SOUND_CHORD, since_start >= NB_BOOT_CHORD_MS);
    tell(seq, out, NB_BOOT_SOUND_HELLO,
         seq->phase == NB_BOOT_PHASE_FINALE && in_phase >= NB_BOOT_HELLO_MS);

    out->dots_alpha =
        seq->phase == NB_BOOT_PHASE_FINALE ? 1.0f - prog(out->finale_s, kDotFadeFrom, kDotFadeFor)
                                           : 1.0f;
    for (int k = 0; k < NB_BOOT_STAGES; ++k) {
        if (!seq->stage_seen[k]) {
            continue;
        }
        // Stages done before the screen came up still light one by one.
        const uint32_t slot = (uint32_t)k * NB_BOOT_DOT_STEP_MS;
        const uint32_t reached = seq->stage_ms[k] - seq->start_ms;
        const uint32_t lit_at = reached > slot ? reached : slot;
        const float lit = since_start <= lit_at
                              ? 0.0f
                              : clamp01((float)(since_start - lit_at) / (float)NB_BOOT_DOT_RAMP_MS);
        out->dots[k] = lit;
    }
}
