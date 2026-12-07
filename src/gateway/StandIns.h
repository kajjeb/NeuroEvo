#pragma once
// Stand-in players that live inside the gateway, for testing without player
// nodes. Each one is a real tttlink::NodeLink, the same protocol code a node
// runs, but its packets go through memory instead of the air: the gateway
// cannot tell it from a node. The first plays the heuristic (win, block,
// else random), the second plays at random. Fill both slots for a gateway
// alone, or one slot next to one real node (for example the fake_node
// firmware on a Cardputer).
#include <Arduino.h>
#include <EspNowRadio.h>
#include <NeuroEvo.h>
#include <TicTacToe.h>
#include <TttLink.h>

// The gateway's radio: ESP-NOW, except packets for a stand-in's address,
// which go to that stand-in.
class GatewayRadio : public EspNowRadio {
public:
    static constexpr int kMax = 2;

    struct StandIn : tttlink::Radio {
        GatewayRadio* hub = nullptr;   // the gateway's radio, where this stand-in's packets go
        tttlink::Mac mac;
        tttlink::NodeLink* link = nullptr;
        neuroevo::Rng rng;
        bool random = false;
        tttlink::Frame inbox[8];   // gateway -> stand-in, emptied every loop
        int count = 0;
        // stand-in -> gateway: straight into the gateway's receive queue
        bool send(const tttlink::Mac&, const uint8_t* buf, size_t len) override {
            hub->inject(mac, buf, len);
            return true;
        }
    };

    bool send(const tttlink::Mac& to, const uint8_t* buf, size_t len) override {
        for (int i = 0; i < used_; i++) {
            StandIn& s = standIns_[i];
            if (s.mac != to) continue;
            if (s.count < 8) s.inbox[s.count++].set(to, buf, len);
            return true;
        }
        return EspNowRadio::send(to, buf, len);
    }

    void addPeer(const tttlink::Mac& mac) override {
        for (int i = 0; i < used_; i++)
            if (standIns_[i].mac == mac) return;   // not on the air
        EspNowRadio::addPeer(mac);
    }

    // Adds one stand-in; false when both have been added. It joins the
    // gateway like a node, by broadcast, within a few ms.
    bool addStandIn(uint32_t seed) {
        if (used_ >= kMax) return false;
        StandIn& s = standIns_[used_];
        s.hub = this;
        // A made-up address: 02 as the first byte marks it "locally administered",
        // a range no real board ships with, so it never clashes with a node.
        s.mac = tttlink::Mac{{0x02, 0x00, 0x5A, 0x00, 0x00, uint8_t(used_ + 1)}};   // locally administered
        s.random = used_ == 1;
        s.rng.reseed(seed);
        s.link = new tttlink::NodeLink(s, s.random ? "Random" : "Heuristic", pick, &s, uint16_t(seed));
        used_++;
        return true;
    }

    // Call every loop: delivers the gateway's packets and lets the stand-ins
    // send their retries and status reports.
    void pollStandIns(uint32_t nowMs) {
        for (int i = 0; i < used_; i++) {
            StandIn& s = standIns_[i];
            for (int k = 0; k < s.count; k++) s.link->onReceive(gatewayMac_, s.inbox[k].data, s.inbox[k].len, nowMs);
            s.count = 0;
            s.link->poll(nowMs);
        }
    }

    void setGatewayMac(const tttlink::Mac& m) { gatewayMac_ = m; }
    int standIns() const { return used_; }

private:
    static int pick(const int8_t* board, int8_t you, void* ctx) {
        StandIn* s = static_cast<StandIn*>(ctx);
        return s->random ? ttt::randomPickMove(board, s->rng) : ttt::heuristicPickMove(board, you, s->rng);
    }

    StandIn standIns_[kMax];
    int used_ = 0;
    tttlink::Mac gatewayMac_ = {};
};
