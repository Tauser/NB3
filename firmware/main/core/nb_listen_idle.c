#include "nb_listen_idle.h"

void nb_listen_idle_init(nb_listen_idle_t *t, uint32_t timeout_ms) {
    t->timeout_ms = timeout_ms;
    t->listening = false;
    t->voice = false;
    t->fired = false;
    t->since_ms = 0;
}

void nb_listen_idle_report(nb_listen_idle_t *t, bool listening, bool voice, uint32_t now_ms) {
    if (!listening) {
        t->listening = false;
        return;
    }
    if (!t->listening || voice != t->voice) {
        t->since_ms = now_ms;
        t->fired = false;
    }
    t->listening = true;
    t->voice = voice;
}

bool nb_listen_idle_due(nb_listen_idle_t *t, uint32_t now_ms) {
    if (t->timeout_ms == 0 || !t->listening || t->voice || t->fired) {
        return false;
    }
    // Unsigned difference survives the millisecond clock wrapping.
    if ((uint32_t)(now_ms - t->since_ms) < t->timeout_ms) {
        return false;
    }
    t->fired = true;
    return true;
}
