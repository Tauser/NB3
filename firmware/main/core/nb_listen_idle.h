#ifndef NB_LISTEN_IDLE_H
#define NB_LISTEN_IDLE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Ends a conversation nobody is continuing. After each reply the robot
// listens again, and only the server closes that turn: about 70 s of silence
// and a goodbye. This says when the local voice detector has stayed quiet
// for `timeout_ms` of listening, so the device can close it sooner.
// Any voice-activity change restarts the count: someone talking, and the
// wait for the reply right after they stop, both keep the turn open. A
// detector stuck on voice (steady noise) never fires, leaving the close to
// the server as before.

typedef struct {
    uint32_t timeout_ms;  // 0 = never
    bool listening;
    bool voice;
    bool fired;
    uint32_t since_ms;
} nb_listen_idle_t;

void nb_listen_idle_init(nb_listen_idle_t *t, uint32_t timeout_ms);

// Every reported device state, with the voice detector's current answer.
void nb_listen_idle_report(nb_listen_idle_t *t, bool listening, bool voice, uint32_t now_ms);

// True once per quiet stretch, when it reaches the timeout.
bool nb_listen_idle_due(nb_listen_idle_t *t, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif  // NB_LISTEN_IDLE_H
