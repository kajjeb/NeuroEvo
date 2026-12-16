#pragma once
// Long-press detector for a button, no Arduino includes (so it is tested on the PC).
// The firmware reads the pin and calls update() every loop with "pressed or not"
// and the time; the helper says when the button has been held long enough.
//
// Two safety rules:
//  - A press that is already on when the helper starts does not count until the
//    button has been released once. On an ESP32-S3 the BOOT button (GPIO 0) held
//    at power-up means "download mode", and a pin that always reads "pressed"
//    (a wiring clash) must never trigger anything either.
//  - A gap shorter than kBounceMs is contact bounce, not a release.
#include <stdint.h>

namespace tttlink {

class HoldButton {
public:
    enum class Event : uint8_t {
        None,      // nothing new
        Pressed,   // a (counted) press just began
        Warning,   // still held, one more warning step passed (the firmware prints a countdown)
        Fired,     // held for the full time: do the action (once per press)
        Released,  // let go before the full time: cancelled
    };

    // holdMs: how long to hold. warnEveryMs: gap between Warning events while holding.
    explicit HoldButton(uint32_t holdMs = 5000, uint32_t warnEveryMs = 1000) : holdMs_(holdMs), warnMs_(warnEveryMs) {}

    // pressed: true while the button is down. nowMs: a millisecond clock (may wrap).
    Event update(bool pressed, uint32_t nowMs) {
        if (!started_) {   // first call: remember if the button was already down
            started_ = true;
            mustRelease_ = pressed;
        }
        if (mustRelease_) {
            if (!pressed) mustRelease_ = false;
            return Event::None;
        }
        if (pressed) {
            lastDownMs_ = nowMs;
            if (!down_) {
                down_ = true;
                fired_ = false;
                downSinceMs_ = nowMs;
                warned_ = 0;
                return Event::Pressed;
            }
            uint32_t held = nowMs - downSinceMs_;
            if (!fired_ && held >= holdMs_) {
                fired_ = true;
                return Event::Fired;
            }
            if (!fired_ && warnMs_ && held / warnMs_ > warned_) {
                warned_ = held / warnMs_;
                return Event::Warning;
            }
            return Event::None;
        }
        if (!down_) return Event::None;
        if (nowMs - lastDownMs_ < kBounceMs) return Event::None;   // a short contact bounce, not a release
        down_ = false;
        return fired_ ? Event::None : Event::Released;
    }

    // Time the current press has lasted so far (0 when not pressed).
    uint32_t heldMs(uint32_t nowMs) const { return down_ ? nowMs - downSinceMs_ : 0; }

    static constexpr uint32_t kBounceMs = 30;   // contact bounce: gaps shorter than this are ignored

private:
    uint32_t holdMs_, warnMs_;
    uint32_t downSinceMs_ = 0, lastDownMs_ = 0, warned_ = 0;
    bool started_ = false, mustRelease_ = false, down_ = false, fired_ = false;
};

}  // namespace tttlink
