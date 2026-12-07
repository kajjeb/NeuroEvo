#pragma once
// The radio as the protocol code sees it: send bytes to a MAC address. The
// firmware wraps ESP-NOW behind this; the PC tests use a simulated link, so
// the gateway and node logic run without a board. Received packets are
// handed in by the caller (onReceive), never pulled from here.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "TttMessages.h"

namespace tttlink {

// MAC address: a board's 6-byte radio address, written like 24:6F:28:AA:BB:CC.
// ESP-NOW names every sender by it. FF:FF:FF:FF:FF:FF (broadcast) reaches every board on the channel.
struct Mac {
    uint8_t b[6];   // b = bytes
    bool operator==(const Mac& o) const { return memcmp(b, o.b, 6) == 0; }
    bool operator!=(const Mac& o) const { return !(*this == o); }
    bool isBroadcast() const { return *this == broadcast(); }
    static Mac broadcast() { return Mac{{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}}; }
    static Mac from(const uint8_t* p) { Mac m; memcpy(m.b, p, 6); return m; }
};

// An interface ("virtual ... = 0"): EspNowRadio fills it in on the boards,
// the PC tests fill it in with a simulated, lossy link.
class Radio {
public:
    virtual ~Radio() {}
    // Fire and forget: a true return only means the packet was queued.
    // Delivery is confirmed by the protocol (Outbox/Inbox), not here.
    virtual bool send(const Mac& to, const uint8_t* buf, size_t len) = 0;
    // Unicast = to one board (the opposite of broadcast). A peer is a board we talk to.
    // ESP-NOW needs a peer entry before unicast; the simulation does not.
    virtual void addPeer(const Mac& mac) { (void)mac; }
};

// One received or queued packet, small enough to copy through a FreeRTOS queue.
struct Frame {
    Mac peer;   // sender on receive, destination on send
    uint8_t len;
    uint8_t data[kMaxMessage];
    bool set(const Mac& m, const uint8_t* buf, size_t n) {
        if (n > sizeof(data)) return false;
        peer = m;
        len = (uint8_t)n;
        memcpy(data, buf, n);
        return true;
    }
};

}  // namespace tttlink
