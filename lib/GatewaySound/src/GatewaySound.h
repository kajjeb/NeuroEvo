#pragma once
// Voice clips on the gateway, hardware-free: which clips exist, what a speaker
// must be able to do, and a short queue so clips play one after another.
//
// The ESP32 speakers (I2S amplifier, Cardputer speaker) live in src/gateway/Sound.h.
// I2S ("I-squared-S") is a 3-wire digital audio link built into the ESP32.

#include <stdint.h>

#include "Wav.h"

namespace gwsound {

// The clips the gateway can play. Each firmware decides which sound file goes
// with each clip (the Tic-Tac-Toe gateway: "A legendary Champion has entered
// the arena!"; later the BobNet gateway: "A Bob is born!").
enum class Clip : uint8_t {
    Arrival,   // a new node joined the gateway
};

// What the gateway needs from a speaker. An *interface*: the ESP32 code fills it in.
class Speaker {
public:
    virtual ~Speaker() {}
    // Start playing `c` in the background and return at once. Returns false if
    // this speaker has no sound for `c`. busy() must be true as soon as it returns.
    virtual bool start(Clip c) = 0;
    // True while a clip is still playing.
    virtual bool busy() const = 0;
};

// Plays clips one after another, so two nodes joining a second apart get two
// full announcements instead of the second one cutting off the first.
class Announcer {
public:
    static const int kQueueSize = 4;   // clips waiting; more than this in a burst are dropped

    explicit Announcer(Speaker& s) : speaker_(s) {}

    // Ask for a clip. Returns false if it was not queued (muted or queue full).
    bool play(Clip c) {
        if (muted_ || count_ == kQueueSize) return false;
        queue_[(head_ + count_) % kQueueSize] = c;
        count_++;
        return true;
    }

    // Call often (every loop): starts the next clip once the speaker is free.
    void poll() {
        if (count_ == 0 || speaker_.busy()) return;
        Clip c = queue_[head_];
        head_ = (head_ + 1) % kQueueSize;
        count_--;
        speaker_.start(c);   // a clip with no sound is simply skipped
    }

    // Muting also drops the clips that were waiting.
    void setMuted(bool m) {
        muted_ = m;
        if (m) count_ = 0;
    }
    bool muted() const { return muted_; }
    int waiting() const { return count_; }

private:
    Speaker& speaker_;
    Clip queue_[kQueueSize] = {};
    int head_ = 0;    // index of the next clip to play
    int count_ = 0;   // clips waiting
    bool muted_ = false;
};

}  // namespace gwsound
