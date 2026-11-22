#include "memory/talk_log.h"

#include <esp_log.h>
#include <esp_timer.h>

#define TAG "TalkLog"

namespace {

constexpr const char* kLog = "conversas.log";
// A burst (boot, wake, start within a second) fits; a card stuck for long
// drops lines rather than blocking the caller.
constexpr UBaseType_t kQueueLength = 16;

bool Append(uint32_t, const uint8_t* payload, uint32_t length, void* ctx) {
    static_cast<std::string*>(ctx)->append(reinterpret_cast<const char*>(payload), length);
    return true;
}

}  // namespace

TalkLog::TalkLog(StoreService& store, ClockService& clock) : store_(store), clock_(clock) {
    queue_ = xQueueCreate(kQueueLength, sizeof(nb_talk_log_entry_t));
    if (queue_ == nullptr ||
        xTaskCreate(TaskEntry, "nb_talk_log", 4096, this, 2, &task_) != pdPASS) {
        task_ = nullptr;
        ESP_LOGE(TAG, "task not created: conversations reach only the console");
    }
}

TalkLog::~TalkLog() {
    if (task_ != nullptr) {
        vTaskDelete(task_);
    }
    if (queue_ != nullptr) {
        vQueueDelete(queue_);
    }
}

void TalkLog::Boot(const char* reason) {
    nb_talk_log_entry_t entry = {};
    entry.kind = NB_TALK_LOG_BOOT;
    entry.reason = reason;
    Queue(entry);
}

void TalkLog::Wake(uint8_t score, bool ignored) {
    nb_talk_log_entry_t entry = {};
    entry.kind = ignored ? NB_TALK_LOG_WAKE_IGNORED : NB_TALK_LOG_WAKE;
    entry.score = score;
    Queue(entry);
}

void TalkLog::Talk(const nb_talk_event_t& event) {
    if (event.kind == NB_TALK_EVENT_NONE) {
        return;
    }
    nb_talk_log_entry_t entry = {};
    entry.kind = event.kind == NB_TALK_EVENT_START ? NB_TALK_LOG_START : NB_TALK_LOG_END;
    entry.talk = event;
    Queue(entry);
}

// Stamped here, at the event, not when the card gets to it.
void TalkLog::Queue(nb_talk_log_entry_t entry) {
    nb_clock_t clock;
    uint64_t now_ms = 0;
    clock_.Snapshot(&clock, &now_ms);
    entry.uptime_ms = static_cast<uint32_t>(esp_timer_get_time() / 1000);
    entry.wall_known = nb_clock_now_s(&clock, now_ms, &entry.wall_s);
    if (queue_ == nullptr || xQueueSend(queue_, &entry, 0) != pdTRUE) {
        dropped_++;
    }
}

void TalkLog::TaskEntry(void* arg) {
    static_cast<TalkLog*>(arg)->Run();
}

void TalkLog::Run() {
    nb_talk_log_entry_t entry;
    char line[NB_TALK_LOG_LINE_MAX];
    while (true) {
        if (xQueueReceive(queue_, &entry, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        const size_t length = nb_talk_log_format(&entry, line, sizeof(line));
        if (length == 0) {
            continue;
        }
        // The console gets it without the newline.
        ESP_LOGI(TAG, "%.*s", static_cast<int>(length - 1), line);
        Write(line, length);
        const uint32_t dropped = dropped_.exchange(0);
        if (dropped > 0) {
            ESP_LOGW(TAG, "%lu lines dropped: queue full", static_cast<unsigned long>(dropped));
        }
    }
}

void TalkLog::Write(const char* line, size_t length) {
    if (!store_.Available()) {
        return;
    }
    if (!seq_known_) {
        nb_log_scan_t scan = {};
        if (!store_.ReadLog(kLog, nullptr, nullptr, &scan)) {
            return;
        }
        seq_ = scan.last_seq;
        seq_known_ = true;
    }
    if (store_.AppendFrame(kLog, seq_ + 1, line, static_cast<uint32_t>(length))) {
        seq_++;
        return;
    }
    // With the card still there the log is full: start over.
    if (store_.Available() && store_.ClearLog(kLog)) {
        ESP_LOGI(TAG, "%s full: started over", kLog);
        if (store_.AppendFrame(kLog, seq_ + 1, line, static_cast<uint32_t>(length))) {
            seq_++;
        }
    }
}

bool TalkLog::ReadText(std::string* out) {
    out->clear();
    return store_.ReadLog(kLog, Append, out, nullptr);
}
