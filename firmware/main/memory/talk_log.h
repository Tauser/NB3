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

// The conversation log on the card, conversas.log (core/nb_talk_log): each
// boot, each wake word the detector fired and each conversation's start and
// end with its origin, one text line each, kept across restarts to find
// conversations that opened without the wake word. Callers only stamp the
// event and queue it, so the audio and main tasks never wait on the card;
// this log's task writes it. The file has a fixed size like the other logs
// (memory/store_service); when it fills up it starts over. Without a card
// the lines only reach the console.
class TalkLog {
public:
    TalkLog(StoreService& store, ClockService& clock);
    ~TalkLog();

    TalkLog(const TalkLog&) = delete;
    TalkLog& operator=(const TalkLog&) = delete;

    // Any task. reason must outlive the call (a literal).
    void Boot(const char* reason);
    void Wake(uint8_t score, bool ignored);
    void Talk(const nb_talk_event_t& event);

    // The whole log as text, oldest line first. Not from the store task.
    bool ReadText(std::string* out);

private:
    static void TaskEntry(void* arg);
    void Run();
    void Queue(nb_talk_log_entry_t entry);
    void Write(const char* line, size_t length);

    StoreService& store_;
    ClockService& clock_;
    QueueHandle_t queue_ = nullptr;
    TaskHandle_t task_ = nullptr;
    uint32_t seq_ = 0;          // this log's task only
    bool seq_known_ = false;    // this log's task only
    std::atomic<uint32_t> dropped_{0};
};

#endif  // NB3_TALK_LOG_H
