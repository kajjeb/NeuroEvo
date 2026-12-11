#pragma once
// RadioWatch: notices when the radio keeps refusing to send, and says what to
// try next. Hardware-free (time is passed in), so it is tested on the PC.
//
// Why: on 2026-12-09 and 2026-12-11 every esp_now_send() of the gateway was
// refused with ESP_ERR_ESPNOW_NO_MEM ("out of memory") until a restart. A
// short refusal is normal when sends come faster than the radio puts them
// on the air (Espressif: "delay a while before sending the next data"); a
// refusal that lasts seconds means something is stuck. The ladder below tries
// the cheapest cure first and logs which one worked, which tells us where the
// fault is:
//   1. wait          refusals stop by themselves: just a burst (queue full for a moment)
//   2. reinit        restart ESP-NOW only (esp_now_deinit/init): its own send buffers were stuck
//   3. WiFi restart  stop and start the whole WiFi driver (esp_wifi_deinit/init): its
//                    send buffer pool was stuck. Others hit the same wedge on the
//                    ESP32-S3 (esp-idf issue 18682, still open): there only this cured it.
//   4. restart       restart the board: none of the above helped (memory?)
#include <stdint.h>

namespace tttlink {

class RadioWatch {
public:
    enum class Action : uint8_t {
        None,
        FirstRefusal,   // a streak of refused sends began: log a snapshot (once per streak)
        Reinit,         // refused for kReinitAfterMs: restart ESP-NOW
        WifiRestart,    // still refused kNextStepMs after the reinit: restart the WiFi driver
        Restart,        // still refused kNextStepMs after the WiFi restart: restart the board
        Recovered,      // a send went through again after a streak: log how long it lasted
    };

    // Long enough that a burst (a few ms) never triggers it; short enough to
    // act well before a node's 3 missed games (3 x 5 tries x 100 ms) stop a tournament.
    static constexpr uint32_t kReinitAfterMs = 1000;
    static constexpr uint32_t kNextStepMs = 2000;   // wait after each cure before the next one

    // After every esp_now_send(): ok = it was accepted.
    void onSend(bool ok, uint32_t nowMs) {
        if (ok) {
            if (streak_ > 0) {
                lastStreak_ = streak_;
                lastStreakMs_ = nowMs - firstMs_;
                recoveredBy_ = Cure(step_);
                pendingRecovered_ = true;
            }
            streak_ = 0;
            step_ = 0;
            return;
        }
        if (streak_ == 0) {
            firstMs_ = nowMs;
            pendingFirst_ = true;
        }
        streak_++;
    }

    // Call often (each loop). Returns at most one action per call.
    Action poll(uint32_t nowMs) {
        if (pendingFirst_) {
            pendingFirst_ = false;
            return Action::FirstRefusal;
        }
        if (pendingRecovered_) {
            pendingRecovered_ = false;
            return Action::Recovered;
        }
        if (streak_ == 0) return Action::None;
        if (step_ == 0 && nowMs - firstMs_ >= kReinitAfterMs) {
            step_ = 1;
            stepMs_ = nowMs;
            return Action::Reinit;
        }
        if (step_ == 1 && nowMs - stepMs_ >= kNextStepMs) {
            step_ = 2;
            stepMs_ = nowMs;
            return Action::WifiRestart;
        }
        if (step_ == 2 && nowMs - stepMs_ >= kNextStepMs) return Action::Restart;
        return Action::None;
    }

    // The last cure tried before sends went through again (its number = ladder step).
    enum class Cure : uint8_t { Wait = 0, Reinit = 1, WifiRestart = 2 };
    uint32_t streak() const { return streak_; }            // refused sends in a row now
    uint32_t streakMs(uint32_t nowMs) const { return streak_ ? nowMs - firstMs_ : 0; }
    // About the streak that just ended (read when poll() says Recovered):
    uint32_t lastStreak() const { return lastStreak_; }    // how many sends it refused
    uint32_t lastStreakMs() const { return lastStreakMs_; }
    Cure recoveredBy() const { return recoveredBy_; }

private:
    uint32_t streak_ = 0;
    uint32_t firstMs_ = 0;   // time of the streak's first refused send
    uint32_t stepMs_ = 0;   // when the last cure was tried
    uint8_t step_ = 0;      // cures tried in this streak: 0 none, 1 reinit, 2 WiFi restart
    bool pendingFirst_ = false;
    bool pendingRecovered_ = false;
    uint32_t lastStreak_ = 0;
    uint32_t lastStreakMs_ = 0;
    Cure recoveredBy_ = Cure::Wait;
};

}  // namespace tttlink
