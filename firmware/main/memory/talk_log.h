#ifndef NB3_TALK_LOG_H
#define NB3_TALK_LOG_H

#include <atomic>
#include <cstdint>
#include <string>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include "core/nb_talk_log.h"
#include "memory/clock_service.h"
#include "memory/store_service.h"

// The conversation log on the card (core/nb_talk_log): the evidence of when
// and why each conversation opened and what happened in it, one text line
// per event, kept across restarts. Callers only stamp the event and queue
// it, so the audio and main tasks never wait on the card; this log's task
// writes it. Two fixed-size files take turns (memory/store_service): when
// the current one fills up the other is cleared and takes over, so the
// newest file's worth of history before it always survives. Without a card
// the lines only reach the console.
class TalkLog {
public:
    TalkLog(StoreService& store, ClockService& clock);
    ~TalkLog();

    TalkLog(const TalkLog&) = delete;
    TalkLog& operator=(const TalkLog&) = delete;

    // Any task.
    void Boot(const char* reason);
    void Wake(uint8_t score, bool ignored, nb_talk_phase_t during, float mic_level);
    void Button(uint32_t press_ms, nb_talk_phase_t during);
    // REMINDER, HEARD, SAID, CLOSE or SYSTEM.
    void Text(nb_talk_log_kind_t kind, const char* text);
    void Talk(const nb_talk_event_t& event);

    // Both files as text, oldest line first. Not from the store task.
    bool ReadText(std::string* out);

private:
    static void TaskEntry(void* arg);
    void Run();
    void Queue(nb_talk_log_entry_t& entry);
    bool Open();
    // Writes the last lines of the history to the console once the card opens.
    void PrintTail(int lines);
    void Write(const char* line, size_t length);

    StoreService& store_;
    ClockService& clock_;
    QueueHandle_t queue_ = nullptr;
    TaskHandle_t task_ = nullptr;
    // This log's task only.
    bool open_ = false;
    int current_ = 0;  // index of the file being written
    uint32_t seq_ = 0;  // last frame written, across both files
    std::atomic<uint32_t> dropped_{0};
};

#endif  // NB3_TALK_LOG_H
