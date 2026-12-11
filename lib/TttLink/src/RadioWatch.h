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
//   3. restart       restart the board: something below ESP-NOW (WiFi driver, memory) was stuck
#include <stdint.h>

namespace tttlink {

class RadioWatch {
public:
    enum class Action : uint8_t {
        None,
        FirstRefusal,   // a streak of refused sends began: log a snapshot (once per streak)
        Reinit,         // refused for kReinitAfterMs: restart ESP-NOW
        Restart,        // still refused kRestartAfterMs after the reinit: restart the board
        Recovered,      // a send went through again after a streak: log how long it lasted
    };

    // Long enough that a burst (a few ms) never triggers it; short enough to
    // act well before a node's 3 missed games (3 x 5 tries x 100 ms) stop a tournament.
    static constexpr uint32_t kReinitAfterMs = 1000;
    static constexpr uint32_t kRestartAfterMs = 3000;   // counted from the reinit

    // After every esp_now_send(): ok = it was accepted.
    void onSend(bool ok, uint32_t nowMs) {
        if (ok) {
            if (streak_ > 0) {
                lastStreak_ = streak_;
                lastStreakMs_ = nowMs - firstMs_;
                recoveredBy_ = reinitDone_ ? Cure::Reinit : Cure::Wait;
                pendingRecovered_ = true;
            }
            streak_ = 0;
            reinitDone_ = false;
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
        if (!reinitDone_ && nowMs - firstMs_ >= kReinitAfterMs) {
            reinitDone_ = true;
            reinitMs_ = nowMs;
            return Action::Reinit;
        }
        if (reinitDone_ && nowMs - reinitMs_ >= kRestartAfterMs) return Action::Restart;
        return Action::None;
    }

    enum class Cure : uint8_t { Wait, Reinit };
    uint32_t streak() const { return streak_; }            // refused sends in a row now
    uint32_t streakMs(uint32_t nowMs) const { return streak_ ? nowMs - firstMs_ : 0; }
    // About the streak that just ended (read when poll() says Recovered):
    uint32_t lastStreak() const { return lastStreak_; }    // how many sends it refused
    uint32_t lastStreakMs() const { return lastStreakMs_; }
    Cure recoveredBy() const { return recoveredBy_; }

private:
    uint32_t streak_ = 0;
    uint32_t firstMs_ = 0;   // time of the streak's first refused send
    uint32_t reinitMs_ = 0;
    bool reinitDone_ = false;
    bool pendingFirst_ = false;
    bool pendingRecovered_ = false;
    uint32_t lastStreak_ = 0;
    uint32_t lastStreakMs_ = 0;
    Cure recoveredBy_ = Cure::Wait;
};

}  // namespace tttlink
