#pragma once
// The player node's side of the protocol, hardware-free: finds the gateway
// by broadcast, answers move requests with a pick from a callback, acks mode
// commands and end-of-game notices, and reports status on a timer while
// training. The fake-node firmware and the PC tests use it now; the real
// node (step c/d) plugs its network in as the pick callback.
#include <stdint.h>
#include <string.h>

#include "Radio.h"
#include "Reliable.h"
#include "TttMessages.h"

namespace tttlink {

// Spec guesses (doc/espnow-protocol.md): status every 30 s while training,
// and after 3 messages in a row run out of tries the gateway counts as lost.
constexpr uint32_t kStatusEveryMs = 30000;
constexpr uint8_t kLostAfterFailures = 3;
constexpr uint32_t kSearchPauseMs = 500;
// In play mode a node sends nothing of its own, so a dead gateway would never
// show. If nothing at all arrives from the gateway for this long, the node
// goes back to training and searches for it again. A tournament never goes
// quiet this long: moves arrive every few milliseconds.
constexpr uint32_t kPlayTimeoutMs = 120000;

class NodeLink {
public:
    // Returns a cell 0..8 for `you` (+1 X, -1 O) on board. ctx is passed back.
    using PickFn = int (*)(const int8_t* board, int8_t you, void* ctx);
    // Optional: told the final board of each game (from the end-of-game
    // notice, fuller messages only), so the node can see the opponent's last move.
    using GameOverFn = void (*)(const int8_t* board, int8_t you, Game result, void* ctx);

    struct Training {   // what the StatusReport says about the node's training
        uint8_t phase = 1;
        uint32_t generation = 0;
        uint16_t defence = 0, randomScore = 0, freeHeapKb = 0;
        uint8_t vary = 0;   // percent of second-choice moves
    };

    NodeLink(Radio& radio, const char* name, PickFn pick, void* ctx, uint16_t firstSeq)
        : radio_(radio), pick_(pick), ctx_(ctx), out_(firstSeq), ackSeq_(uint16_t(firstSeq + 0x8000)) {
        setName(name);
    }

    void setTraining(const Training& t) { training_ = t; }
    // Firmware version text sent in every StatusReport (so the results site can show it).
    void setFirmware(const char* fw) {
        memset(fw_, 0, sizeof fw_);
        if (fw) strncpy(fw_, fw, sizeof fw_ - 1);
    }
    void setGameOver(GameOverFn fn) { gameOver_ = fn; }
    // Takes effect with the next status report; the gateway picks it up from there.
    void setName(const char* name) {
        memset(name_, 0, sizeof name_);
        strncpy(name_, name, sizeof name_);
    }

    // Call often. Sends due retries, searches for the gateway, reports status.
    void poll(uint32_t nowMs) {
        now_ = nowMs;
        if (mode_ == Mode::Play && connected_ && (int32_t)(nowMs - lastHeardMs_) >= (int32_t)kPlayTimeoutMs) {
            mode_ = Mode::Train;   // the gateway is gone (stalled, restarted, lost): train and search again
            connected_ = false;
            failuresInRow_ = 0;
            out_.cancel();
            nextStatusMs_ = nowMs;
            playTimeouts_++;
        }
        if (out_.due(nowMs)) {
            radio_.send(outTo_, out_.buf(), out_.len());
        } else if (!out_.busy() && out_.failed() && !failSeen_) {
            failSeen_ = true;   // count each failed message once
            if (!connected_) {
                searchRounds_++;
                nextStatusMs_ = nowMs + kSearchPauseMs;
            } else if (++failuresInRow_ >= kLostAfterFailures) {
                connected_ = false;   // spec: rescan, the gateway may have moved channel
                failuresInRow_ = 0;
                nextStatusMs_ = nowMs;
            }
        }
        bool statusTime = (int32_t)(nowMs - nextStatusMs_) >= 0;
        if (!out_.busy() && statusTime && (!connected_ || mode_ == Mode::Train)) postStatus();
    }

    void onReceive(const Mac& from, const uint8_t* buf, size_t len, uint32_t nowMs) {
        now_ = nowMs;
        Header h;
        if (!peekHeader(buf, len, h)) return;
        if (h.type == uint8_t(Type::Ack)) {
            Ack a;
            if (decode(buf, len, a)) {
                if (connected_ && from == gateway_) lastHeardMs_ = nowMs;
                onAck(from, a);
            }
            return;
        }
        if (!connected_ || from != gateway_) return;   // only the gateway gives orders
        lastHeardMs_ = nowMs;
        if (inbox_.isRepeat(h.seq)) {
            radio_.send(gateway_, inbox_.answer(), inbox_.answerLen());
            return;
        }
        MoveRequest r;
        ModeCommand m;
        if (decode(buf, len, r)) onMoveRequest(r);
        else if (decode(buf, len, m)) onModeCommand(m);
    }

    bool connected() const { return connected_; }
    const Mac& gateway() const { return gateway_; }
    Mode mode() const { return mode_; }
    // Failed broadcast rounds since boot: the firmware moves to the next WiFi
    // channel each time this goes up.
    uint32_t searchRounds() const { return searchRounds_; }
    // Times the node gave up on a silent gateway in play mode (kPlayTimeoutMs) since boot.
    uint32_t playTimeouts() const { return playTimeouts_; }
    uint16_t movesPlayed() const { return moves_; }
    // From end-of-game notices (fuller messages only).
    uint16_t gamesSeen() const { return games_; }
    uint16_t wins() const { return wins_; }
    uint16_t draws() const { return draws_; }
    uint16_t losses() const { return losses_; }
    // Last ModeCommand with hasSummary = 1 (fuller messages only).
    bool hasSummary() const { return summary_.hasSummary != 0; }
    const ModeCommand& summary() const { return summary_; }
    AckCode lastVerdict() const { return verdict_; }
    // True once the gateway has ordered a full wipe (and the node has acknowledged it). The firmware
    // then forgets everything and restarts; this class changes nothing by itself.
    bool wipeRequested() const { return wipeRequested_; }

private:
    void postStatus() {
        StatusReport s = {};
        s.mode = uint8_t(mode_);
        s.phase = training_.phase;
        memcpy(s.name, name_, sizeof s.name);
        s.generation = training_.generation;
        s.defence = training_.defence;
        s.randomScore = training_.randomScore;
        s.uptimeS = now_ / 1000;
        s.freeHeapKb = training_.freeHeapKb;
        memcpy(s.fw, fw_, sizeof s.fw);
        s.vary = training_.vary;
        post(s);
        nextStatusMs_ = now_ + kStatusEveryMs;
    }

    template <typename T>
    void post(const T& msg) {
        out_.cancel();
        outTo_ = connected_ ? gateway_ : Mac::broadcast();
        out_.post(msg);
        failSeen_ = false;
        radio_.send(outTo_, out_.buf(), out_.len());   // first try at once; retries from poll()
        out_.due(now_);
    }

    void sendAck(uint16_t seq, Type type, AckCode code) {
        Ack a = {};
        a.ackSeq = seq;
        a.ackType = uint8_t(type);
        a.code = uint8_t(code);
        uint8_t buf[sizeof(Ack)];
        size_t n = encode(a, ackSeq_++, buf, sizeof buf);
        inbox_.remember(seq, buf, n);
        radio_.send(gateway_, buf, n);
    }

    void onAck(const Mac& from, const Ack& a) {
        if (!out_.answered(a.ackSeq)) return;
        failuresInRow_ = 0;
        if (!connected_ && a.ackType == uint8_t(Type::StatusReport)) {
            connected_ = true;   // discovery: whoever answered the broadcast is the gateway
            gateway_ = from;
            radio_.addPeer(from);
            inbox_.forget();
        }
        if (a.ackType == uint8_t(Type::MoveReply)) verdict_ = AckCode(a.code);
    }

    void onMoveRequest(const MoveRequest& r) {
        if (r.game != uint8_t(Game::Playing)) {   // end-of-game notice
            games_++;
            int8_t winner = r.game == uint8_t(Game::XWins) ? 1 : r.game == uint8_t(Game::OWins) ? -1 : 0;
            if (winner == 0) draws_++;
            else if (winner == r.you) wins_++;
            else losses_++;
            if (gameOver_) gameOver_(r.board, r.you, Game(r.game), ctx_);
            sendAck(r.h.seq, Type::MoveRequest, AckCode::Ok);
            return;
        }
        // A new request confirms the previous reply (spec), so stop retrying it.
        // Answered in either mode: the network is always there to pick with.
        MoveReply m = {};
        m.reqSeq = r.h.seq;
        m.gameId = r.gameId;
        m.ply = r.ply;
        m.cell = uint8_t(pick_(r.board, r.you, ctx_));
        moves_++;
        post(m);
        inbox_.remember(r.h.seq, out_.buf(), out_.len());
    }

    void onModeCommand(const ModeCommand& m) {
        if (m.mode == kModeWipe) {   // acknowledged, then the firmware does the wiping (it sees wipeRequested())
            lastHeardMs_ = now_;
            wipeRequested_ = true;
            sendAck(m.h.seq, Type::ModeCommand, AckCode::Ok);
            return;
        }
        Mode before = mode_;
        mode_ = Mode(m.mode);
        lastHeardMs_ = now_;   // the play timeout counts from the last word of the gateway
        if (m.hasSummary) summary_ = m;
        if (mode_ == Mode::Play) out_.cancel();   // no status reports during a tournament
        sendAck(m.h.seq, Type::ModeCommand, AckCode::Ok);
        if (mode_ == Mode::Train && before != Mode::Train) nextStatusMs_ = now_;   // spec: status after a mode change
    }

    Radio& radio_;
    PickFn pick_;
    GameOverFn gameOver_ = nullptr;
    void* ctx_;
    char name_[12] = {};
    char fw_[8] = {};
    Training training_;
    Outbox out_;
    Inbox inbox_;
    Mac outTo_ = Mac::broadcast();
    Mac gateway_ = Mac::broadcast();
    uint16_t ackSeq_;
    uint32_t now_ = 0, nextStatusMs_ = 0, searchRounds_ = 0, lastHeardMs_ = 0, playTimeouts_ = 0;
    uint8_t failuresInRow_ = 0;
    bool connected_ = false, failSeen_ = true, wipeRequested_ = false;
    Mode mode_ = Mode::Train;
    uint16_t moves_ = 0, games_ = 0, wins_ = 0, draws_ = 0, losses_ = 0;
    ModeCommand summary_ = {};
    AckCode verdict_ = AckCode::Ok;
};

}  // namespace tttlink
