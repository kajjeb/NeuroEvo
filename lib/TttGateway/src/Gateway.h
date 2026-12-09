#pragma once
// The gateway's side of the protocol, hardware-free: discovers the two player
// nodes, runs tournaments at the TICK, referees every move with gwui::Match,
// and tells the nodes whose turn it is and how each game and tournament
// ended. Spec: doc/espnow-protocol.md. The firmware hands in received
// packets and the time; the radio is behind tttlink::Radio.
#include <stdint.h>

#include <Match.h>
#include <TttLink.h>

namespace tttgw {

using tttlink::Mac;

struct Settings {
    // fuller = send the extra messages; false = "minimal" (spec: end-of-game messages)
    bool fuller = true;                   // end-of-game notices + summary in ModeCommand(train)
    // Games per tournament. kajjeb (2026-12-08): play for 15 minutes, so the
    // learning nodes (step 1e) see many games; the time limit ends it first.
    uint16_t games = 1000;
    uint32_t timeLimitMs = 15UL * 60000;  // or stop after this long (checked between games)
    uint32_t tickMs = 60UL * 60000;       // a tournament every TICK
    bool autoTick = true;                 // false: only startTournament() starts one
    uint32_t moveGapMs = 0;               // pause between moves, so a screen can be followed
    uint32_t gameGapMs = 0;               // pause between games
    uint8_t maxMissedInRow = 3;           // games lost by silence in a row that stop the tournament
};

// One of the two player places ("slots": 0 = player 1, 1 = player 2), held
// by the first two nodes heard. A slot is a place, not a board: whoever holds it.
struct Node {
    bool used = false;   // a node holds this slot
    Mac mac = {};
    char name[13] = {};                   // from the StatusReport, NUL-terminated here
    tttlink::StatusReport last = {};      // latest status
    uint32_t lastSeenMs = 0;
    uint16_t games = 0, wins = 0, draws = 0, losses = 0;   // this tournament
    uint8_t rank = 0;
    uint8_t missedInRow = 0;              // games lost by not answering, in a row
    tttlink::Outbox out;   // our message to this node, until it is answered
    tttlink::Inbox in;     // this node's last message and our answer, to repeat on a retry
};

// Where the gateway is in the tournament cycle. Not the curriculum phase of training.
enum class Phase : uint8_t {
    Idle,      // nodes train; waiting for the TICK
    Starting,  // ModeCommand(play) sent, waiting for both acks
    Playing,   // a game is on
    GameOver,  // end-of-game notices in flight, or the pause between games
    Ending,    // ModeCommand(train) sent, waiting for both acks
};

// What happened, for the serial log and the screen. All optional: each
// function has an empty body, and the firmware overrides the ones it wants.
// /*slot*/ is a parameter name left in a comment, so the compiler does not
// warn that the empty body never uses it.
class Events {
public:
    virtual ~Events() {}
    virtual void nodeJoined(int /*slot*/, const Node& /*n*/) {}
    virtual void nodeRefused(const Mac& /*mac*/) {}   // a third node: both slots taken
    virtual void statusReceived(int /*slot*/, const Node& /*n*/) {}
    virtual void tournamentStarted(uint16_t /*id*/) {}
    virtual void tournamentSkipped(const char* /*why*/) {}
    virtual void gameStarted(const gwui::Match& /*m*/) {}
    virtual void moved(const gwui::Match& /*m*/, int /*previousLastMove*/) {}
    virtual void rejected(int /*slot*/, tttlink::AckCode /*code*/) {}   // a move reply that was refused
    virtual void gameEnded(const gwui::Match& /*m*/) {}
    virtual void tournamentEnded(uint16_t /*id*/, bool /*completed*/) {}
};

class Gateway {
public:
    Gateway(tttlink::Radio& radio, Events& events, const Settings& settings, uint16_t firstSeq);

    // Call for every packet the radio delivers, and poll() often.
    void onReceive(const Mac& from, const uint8_t* buf, size_t len, uint32_t nowMs);
    void poll(uint32_t nowMs);

    // Starts a tournament now (also restarts the TICK). False if one is on or
    // a player is missing.
    bool startTournament(uint32_t nowMs);
    // Stops after the current game, as if the time limit had passed.
    void stopTournament() { stopRequested_ = true; }

    Settings& settings() { return settings_; }
    Phase phase() const { return phase_; }
    const gwui::Match& match() const { return match_; }
    const Node& node(int slot) const { return nodes_[slot]; }
    int nodeCount() const { return nodes_[0].used + nodes_[1].used; }
    uint16_t tournamentId() const { return tournamentId_; }
    uint32_t tick() const { return tick_; }
    uint16_t gamesPlayed() const { return gamesThisTournament_; }
    uint32_t nextTickMs() const { return nextTickMs_; }

private:
    int slotOf(const Mac& mac) const;
    void onStatus(int slot, const tttlink::StatusReport& s);
    void onMoveReply(int slot, const tttlink::MoveReply& r);
    void sendAck(int slot, uint16_t seq, tttlink::Type type, tttlink::AckCode code, uint8_t game, int8_t nextTurn);
    template <typename T> void post(int slot, const T& msg);
    void postMoveRequest(int slot);
    void postMode(tttlink::Mode mode, bool withSummary);
    void startGame();
    void finishGame();
    void endTournament(bool completed);
    void rankNodes();
    bool bothIdle() const { return !nodes_[0].out.busy() && !nodes_[1].out.busy(); }
    int moverSlot() const { return match_.playerOf(match_.toMove()); }

    // Names ending in _ are this class's private variables. Times ending in Ms
    // are millis() values; "next...Ms" is when something is due.
    tttlink::Radio& radio_;
    Events& events_;
    Settings settings_;
    Node nodes_[2];
    gwui::Match match_;
    Phase phase_ = Phase::Idle;
    uint32_t now_ = 0;
    uint32_t nextTickMs_ = 0, tournamentStartMs_ = 0, nextActionMs_ = 0;
    uint32_t tick_ = 0;
    uint16_t tournamentId_ = 0, gamesThisTournament_ = 0;
    uint16_t ackSeq_;              // seq for our own Acks, counted apart from the Outbox seqs
    bool awaitingMove_ = false;    // a MoveRequest is out, waiting for its MoveReply
    bool requestPending_ = false;  // the next MoveRequest goes out at nextActionMs_
    bool stopRequested_ = false, completed_ = false;
};

}  // namespace tttgw
