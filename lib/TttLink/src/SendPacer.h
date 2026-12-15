#pragma once
// SendPacer: holds outgoing packets and lets them onto the radio one at a time.
// Hardware-free (time and the radio's "in flight" count are passed in), so it
// is tested on the PC.
//
// Why: the gateway's sends were refused with ESP_ERR_ESPNOW_NO_MEM ("out of
// memory") and once stayed refused for hours (2026-12-09, 2026-12-11). The
// stress test (doc/espnow-stress.md) showed that sending as fast as possible
// fills the radio's queue (about 36 packets) and gets refused all the time,
// while "paced" sending (the next packet only after the radio's send callback
// for the last one) was never refused in 18.5 million sends. Espressif's
// guide says the same: wait for the send callback before the next send. One
// reporter of esp-idf issue 18682 (the same wedge on the ESP32-S3) also said
// one-in-flight sending helped.
//
// How: send() puts the packet in a small queue (FIFO: first in, first out).
// The firmware calls ready() every loop and sends the front packet when
// nothing is in flight, or when the last send is kDeadlineMs old (a late or
// lost callback must not block the gateway forever).
#include <stdint.h>

#include "Radio.h"

namespace tttlink {

class SendPacer {
public:
    // 16 packets: a game end is a burst of 3, a tournament start a few more.
    // Any more means the radio stopped taking packets; the protocol's own
    // retries (Reliable.h) cover a dropped one.
    static constexpr int kCapacity = 16;
    // Wait this long for a send callback before sending anyway. A callback
    // normally comes in 1 to 3 ms; the stress test saw 0.6 % later than 20 ms.
    static constexpr uint32_t kDeadlineMs = 20;

    // Adds a packet at the back. False (and counted) when the queue is full.
    bool push(const Mac& to, const uint8_t* buf, size_t len) {
        if (count_ >= kCapacity) {
            dropped_++;
            return false;
        }
        if (!q_[(head_ + count_) % kCapacity].set(to, buf, len)) return false;
        count_++;
        if (count_ > peak_) peak_ = count_;
        return true;
    }

    // May the front packet go on the air now? inFlight = sends the radio
    // accepted and has not yet reported back (accepted - callbacks).
    bool ready(uint32_t inFlight, uint32_t nowMs) const {
        if (count_ == 0) return false;
        if (inFlight == 0) return true;
        return nowMs - lastSendMs_ >= kDeadlineMs;
    }

    const Frame& front() const { return q_[head_]; }

    // After esp_now_send() for front(): accepted = it took the packet.
    // A refused packet stays at the front and is tried again on a later call.
    void sent(bool accepted, uint32_t inFlight, uint32_t nowMs) {
        lastSendMs_ = nowMs;
        if (!accepted) {
            refused_++;
            return;
        }
        if (inFlight > 0) late_++;   // went on the deadline, not on a callback
        head_ = (head_ + 1) % kCapacity;
        count_--;
    }

    void clear() { head_ = count_ = 0; }

    int waiting() const { return count_; }       // packets in the queue now
    int peak() const { return peak_; }           // most ever waiting at once
    uint32_t dropped() const { return dropped_; }   // lost because the queue was full
    uint32_t late() const { return late_; }      // sent on the deadline (callback late or lost)
    uint32_t refused() const { return refused_; }   // esp_now_send() refusals while pacing

private:
    Frame q_[kCapacity];
    int head_ = 0;    // index of the front packet
    int count_ = 0;
    int peak_ = 0;
    uint32_t lastSendMs_ = 0;
    uint32_t dropped_ = 0;
    uint32_t late_ = 0;
    uint32_t refused_ = 0;
};

}  // namespace tttlink
