#include "nb_boot_seq.h"

#include <math.h>
#include <string.h>

static const float kPi = 3.14159265358979f;

// The dots fade out while the eyes open, over this part of the finale.
static const float kDotFadeFrom = 0.9f;
static const float kDotFadeFor = 0.5f;

static float clamp01(float x) {
    return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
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
    enter(seq, skip ? NB_BOOT_PHASE_DONE : NB_BOOT_PHASE_BUILD, now_ms);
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

void nb_boot_seq_update(nb_boot_seq_t *seq, uint32_t now_ms, nb_boot_frame_t *out) {
    memset(out, 0, sizeof(*out));
    const uint32_t since_start = now_ms - seq->start_ms;
    if (since_start >= NB_BOOT_WAIT_MAX_MS) {
        seq->released = true;
    }

    if (seq->phase == NB_BOOT_PHASE_BUILD && now_ms - seq->phase_ms >= NB_BOOT_BUILD_MS) {
        enter(seq, NB_BOOT_PHASE_NAME, seq->phase_ms + NB_BOOT_BUILD_MS);
    }
    if (seq->phase == NB_BOOT_PHASE_NAME && seq->released &&
        now_ms - seq->phase_ms >= NB_BOOT_NAME_MIN_MS) {
        // The fold starts from the brightness the name has now.
        seq->level_at_fold = seq->last_level;
        enter(seq, NB_BOOT_PHASE_FINALE, now_ms);
    }
    if (seq->phase == NB_BOOT_PHASE_FINALE && now_ms - seq->phase_ms >= NB_BOOT_FINALE_MS) {
        enter(seq, NB_BOOT_PHASE_DONE, now_ms);
    }

    out->phase = seq->phase;
    const uint32_t in_phase = now_ms - seq->phase_ms;
    out->level = 1.0f;
    switch (seq->phase) {
        case NB_BOOT_PHASE_BUILD:
            out->build_s = seconds(in_phase);
            break;
        case NB_BOOT_PHASE_NAME:
            out->name_s = seconds(in_phase);
            if (in_phase > NB_BOOT_NAME_MIN_MS) {
                out->level = breath(in_phase - NB_BOOT_NAME_MIN_MS);
            }
            seq->last_level = out->level;
            break;
        case NB_BOOT_PHASE_FINALE:
            out->finale_s = seconds(in_phase);
            out->level = seq->level_at_fold;
            break;
        case NB_BOOT_PHASE_DONE:
            return;
    }

    if (!seq->chord_told && since_start >= NB_BOOT_CHORD_MS) {
        seq->chord_told = true;
        out->chord = true;
    }

    out->dots_alpha =
        seq->phase == NB_BOOT_PHASE_FINALE
            ? 1.0f - clamp01((out->finale_s - kDotFadeFrom) / kDotFadeFor)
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
