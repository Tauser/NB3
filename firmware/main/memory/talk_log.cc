#include "memory/talk_log.h"

#include <esp_log.h>
#include <esp_timer.h>

#define TAG "TalkLog"

namespace {

constexpr const char* kFiles[2] = {"conversas.log", "conversas_2.log"};
// A burst (wake, start, heard, said within a second or two) fits; a card
// stuck for long drops lines rather than blocking the caller.
constexpr UBaseType_t kQueueLength = 24;
// Enough to cover the last few conversations when reading the console after a
// reset, without the panel or pulling the card.
constexpr int kBootTailLines = 80;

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
    nb_talk_log_set_text(&entry, reason);
    Queue(entry);
}

void TalkLog::Wake(uint8_t score, bool ignored, nb_talk_phase_t during, float mic_level) {
    nb_talk_log_entry_t entry = {};
    entry.kind = ignored ? NB_TALK_LOG_WAKE_IGNORED : NB_TALK_LOG_WAKE;
    entry.score = score;
    entry.during = during;
    const float pct = mic_level * 100.0f + 0.5f;
    entry.level_pct = static_cast<uint8_t>(pct < 0.0f ? 0.0f : (pct > 100.0f ? 100.0f : pct));
    Queue(entry);
}

void TalkLog::Button(uint32_t press_ms, nb_talk_phase_t during) {
    nb_talk_log_entry_t entry = {};
    entry.kind = NB_TALK_LOG_BUTTON;
    entry.press_ms = press_ms;
    entry.during = during;
    Queue(entry);
}

void TalkLog::Text(nb_talk_log_kind_t kind, const char* text) {
    nb_talk_log_entry_t entry = {};
    entry.kind = kind;
    nb_talk_log_set_text(&entry, text);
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
void TalkLog::Queue(nb_talk_log_entry_t& entry) {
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

// The file with the newest frame is the current one; frame numbers run on
// across both, so the order survives the switch.
bool TalkLog::Open() {
    nb_log_scan_t scans[2] = {};
    for (int i = 0; i < 2; i++) {
        if (!store_.ReadLog(kFiles[i], nullptr, nullptr, &scans[i])) {
            return false;
        }
    }
    current_ = scans[1].last_seq > scans[0].last_seq ? 1 : 0;
    seq_ = scans[current_].last_seq;
    open_ = true;
    PrintTail(kBootTailLines);
    return true;
}

void TalkLog::PrintTail(int lines) {
    std::string text;
    if (!ReadText(&text) || text.empty()) {
        return;
    }
    // Walk back to the start of the wanted first line.
    size_t start = text.size();
    int found = 0;
    while (start > 0) {
        if (text[start - 1] == '\n' && start < text.size() && ++found == lines) {
            break;
        }
        start--;
    }
    ESP_LOGI(TAG, "--- last lines of the card log ---");
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        ESP_LOGI(TAG, "| %.*s", static_cast<int>(end - start), text.c_str() + start);
        start = end + 1;
    }
    ESP_LOGI(TAG, "--- end of the card log ---");
}

void TalkLog::Write(const char* line, size_t length) {
    if (!store_.Available() || (!open_ && !Open())) {
        return;
    }
    const uint32_t size = static_cast<uint32_t>(length);
    if (store_.AppendFrame(kFiles[current_], seq_ + 1, line, size)) {
        seq_++;
        return;
    }
    // With the card still there the current file is full: the other one,
    // the oldest history, is cleared and takes over.
    const int next = 1 - current_;
    if (store_.Available() && store_.ClearLog(kFiles[next])) {
        ESP_LOGI(TAG, "%s full: going on in %s", kFiles[current_], kFiles[next]);
        current_ = next;
        if (store_.AppendFrame(kFiles[current_], seq_ + 1, line, size)) {
            seq_++;
        }
    }
}

bool TalkLog::ReadText(std::string* out) {
    out->clear();
    nb_log_scan_t scans[2] = {};
    std::string texts[2];
    for (int i = 0; i < 2; i++) {
        if (!store_.ReadLog(kFiles[i], Append, &texts[i], &scans[i])) {
            return false;
        }
    }
    const int newest = scans[1].last_seq > scans[0].last_seq ? 1 : 0;
    *out = texts[1 - newest] + texts[newest];
    return true;
}
