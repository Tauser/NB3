#ifndef NB3_BOOT_EARS_H
#define NB3_BOOT_EARS_H

#include <atomic>

// The head LEDs while the boot screen plays: the screen's timeline
// (nb_boot_seq) says how bright they are, MoodLights still owns the strip and
// draws them. Written by the LVGL task, read by the lights' task; a frame
// that mixes two updates is invisible at a few milliseconds apart.
class BootEars {
public:
    struct Levels {
        bool active = false;
        float a = 0.0f;     // upper LED, 0..1
        float b = 0.0f;     // lower LED, 0..1
        float mood = 0.0f;  // colour: 0 the name's ice .. 1 the mood's
    };

    void Set(float a, float b, float mood) {
        a_.store(a, std::memory_order_relaxed);
        b_.store(b, std::memory_order_relaxed);
        mood_.store(mood, std::memory_order_relaxed);
        active_.store(true, std::memory_order_release);
    }
    // The boot screen ended or was skipped: the lights go back to the mood.
    void Finish() { active_.store(false, std::memory_order_release); }

    Levels Get() const {
        Levels l;
        l.active = active_.load(std::memory_order_acquire);
        l.a = a_.load(std::memory_order_relaxed);
        l.b = b_.load(std::memory_order_relaxed);
        l.mood = mood_.load(std::memory_order_relaxed);
        return l;
    }

private:
    std::atomic<bool> active_{false};
    std::atomic<float> a_{0.0f};
    std::atomic<float> b_{0.0f};
    std::atomic<float> mood_{0.0f};
};

#endif  // NB3_BOOT_EARS_H
