#pragma once
// The gateway's side of the protocol, hardware-free: discovers the player
// nodes (2 to 5, step 1h), runs tournaments at the TICK, referees every move with gwui::Match,
// and tells the nodes whose turn it is and how each game and tournament
// ended. Spec: doc/espnow-protocol.md. The firmware hands in received
// packets and the time; the radio is behind tttlink::Radio.
#include <stdint.h>

#include <Match.h>
#include <Schedule.h>
#include <TttLink.h>

namespace tttgw {

using tttlink::Mac;

struct Settings {
    // fuller = send the extra messages; false = "minimal" (spec: end-of-game messages)
    bool fuller = true;                   // end-of-game notices + summary in ModeCommand(train)
    // Games per tournament. kajjeb (2026-12-08): play for 15 minutes, so the
    // learning nodes (step 1e) see many games; the time limit ends it first.
    // With two players: one match of this many games (as before step 1h).
    uint16_t games = 1000;
    // Time limit for the whole tournament (checked between games). 3000 games with five players
    // take about 9 minutes at today's pace (doc/step1h-options.md).
    uint32_t timeLimitMs = 20UL * 60000;
    uint32_t tickMs = 60UL * 60000;       // a tournament every TICK
    bool autoTick = true;                 // false: only startTournament() starts one
    uint32_t moveGapMs = 0;               // pause between moves, so a screen can be followed
    uint32_t gameGapMs = 0;               // pause between games
    uint8_t maxMissedInRow = 3;           // games lost by silence in a row: the node is withdrawn
    // Step 1h, three or more players. Prelims: every pair plays one match of gamesPerMatch games,
    // in rounds where the players not resting play together. Then a playoff bracket from the
    // prelim ranking, gamesPerPlayoffMatch games a match. Win = 2 points, draw = 1.
    // With two nodes the old setup stays (one match of `games` games). With three or more the gateway
    // enters "Tournament of Power" mode by itself: prelims, then the playoff bracket.
    uint8_t maxPlayers = kMaxPlayers;     // how many nodes may join (2..kMaxPlayers)
    uint16_t gamesPerMatch = 100;
    uint16_t gamesPerPlayoffMatch = 500;
    bool playoffs = true;                 // false: prelims only
    // Step 1h traffic test: in a prelim round the two matches are played at the same time (two "lanes",
    // each with its own game). Playoffs stay one match at a time. Off by default; with off the
    // behaviour is exactly the old one-game-at-a-time schedule. Meant to measure how ESP-NOW copes
    // with two conversations at once (doc/step1h-options.md, "Later test").
    bool parallelMatches = false;
};

// Counters for the traffic test, per tournament (reset when one starts). Cheap to keep always on.
struct Traffic {
    uint32_t sends = 0;          // every packet the gateway handed to the radio
    uint32_t retries = 0;        // of those: a repeat of a message that was not answered in time
    uint32_t moveRequests = 0;   // MoveRequests posted (a move to ask for, or an end-of-game notice)
    uint32_t games = 0;          // games finished
    uint32_t forfeits = 0;       // games lost by silence
    uint32_t rejected = 0;       // move replies refused (stale, wrong mode, illegal)
    uint8_t maxGamesAtOnce = 0;  // most games on at the same time (2 = parallel lanes were used)
    uint32_t parallelRounds = 0; // prelim rounds played with two lanes
    uint32_t firstMs = 0, lastMs = 0;   // time of the first and the last game ended (for games per second)
};

// One of the player places ("slots": 0 = player 1, 1 = player 2, ...), held
// by the first nodes heard (up to Settings::maxPlayers). A slot is a place, not a board: whoever holds it.
struct Node {
    bool used = false;   // a node holds this slot
    Mac mac = {};
    char name[13] = {};                   // from the StatusReport, NUL-terminated here
    tttlink::StatusReport last = {};      // latest status
    uint32_t lastSeenMs = 0;
    uint16_t games = 0, wins = 0, draws = 0, losses = 0;   // this tournament
    uint8_t rank = 0;                     // 1 = best; with 2 players a tie shares rank 1
    uint16_t points = 0;                  // this tournament: win 2, draw 1
    uint16_t missedTotal = 0;             // games lost by not answering, this tournament
    bool withdrawn = false;               // went silent: out of the rest of this tournament
    uint8_t missedInRow = 0;              // games lost by not answering, in a row
    tttlink::Outbox out;   // our message to this node, until it is answered
    tttlink::Inbox in;     // this node's last message and our answer, to repeat on a retry
};

// Where the gateway is in the tournament cycle. Not the curriculum phase of training. With two lanes
// (parallelMatches) Gateway::phase() shows lane 0's phase while it has a match, else Playing.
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
    virtual void nodeRefused(const Mac& /*mac*/) {}   // one more node than maxPlayers
    virtual void statusReceived(int /*slot*/, const Node& /*n*/) {}
    virtual void tournamentStarted(uint16_t /*id*/) {}
    virtual void tournamentSkipped(const char* /*why*/) {}
    // Step 1h: a match between two nodes begins (stage 0 = prelims, 1 = playoffs; round counts from 1) and ends.
    virtual void powerModeStarted(int /*players*/) {}   // a tournament with three or more players begins: Tournament of Power
    virtual void matchStarted(int /*stage*/, int /*round*/, int /*slotA*/, int /*slotB*/, uint16_t /*games*/) {}
    virtual void matchEnded(int /*slotA*/, int /*slotB*/, int /*winnerSlot*/) {}   // winner -1: prelim match, no winner needed
    virtual void wipeAnswered(int /*slot*/, bool /*acked*/) {}   // a wipe order got its Ack, or ran out of tries
    virtual void nodeWithdrawn(int /*slot*/) {}   // silent for maxMissedInRow games in a row, or its mode command failed
    virtual void gameStarted(const gwui::Match& /*m*/) {}
    virtual void moved(const gwui::Match& /*m*/, int /*previousLastMove*/) {}
    virtual void rejected(int /*slot*/, tttlink::AckCode /*code*/) {}   // a move reply that was refused
    virtual void gameEnded(const gwui::Match& /*m*/) {}
    virtual void tournamentEnded(uint16_t /*id*/, bool /*completed*/) {}
};

// One game stream: a pair of nodes, the game they are playing and the match it belongs to. With
// Settings::parallelMatches off only lane 0 is used.
struct Lane {
    gwui::Match match = gwui::Match("player 1", "player 2");
    Phase phase = Phase::Idle;           // Idle: no match on this lane (not used, or finished and waiting for the other lane)
    int seat[2] = {0, 1};                // slots of the two players in this lane's match
    Pair cur = {0, 1};                   // the match, in participant numbers (a = better seed in playoffs)
    uint32_t nextActionMs = 0;
    bool awaitingMove = false;           // a MoveRequest is out, waiting for its MoveReply
    bool requestPending = false;         // the next MoveRequest goes out at nextActionMs
    uint16_t matchGames = 0, matchTarget = 0;
    uint16_t matchPts[2] = {0, 0};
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

    // Orders every joined node to wipe itself (champion, rival model, name, settings) and restart from
    // scratch. Only while idle (no tournament). Returns how many nodes were sent the order, or -1 if a
    // tournament is on. Each node's answer arrives through Events::wipeAnswered.
    int wipeNodes(uint32_t nowMs);

    Settings& settings() { return settings_; }
    Phase phase() const { return phase_; }
    const gwui::Match& match() const { return lane_[0].match; }
    const Node& node(int slot) const { return nodes_[slot]; }
    int nodeCount() const {
        int c = 0;
        for (const Node& n : nodes_) c += n.used;
        return c;
    }
    // The node in a seat of the current match (seat 0 or 1, as gwui::Match counts players).
    int slotOfSeat(int seat) const { return lane_[0].seat[seat]; }
    int slotOfSeat(int lane, int seat) const { return lane_[lane].seat[seat]; }
    // Which lane a match belongs to (the events hand out the lane's Match), -1 if none.
    int laneOf(const gwui::Match& m) const { return &m == &lane_[0].match ? 0 : &m == &lane_[1].match ? 1 : -1; }
    int lanesInUse() const { return lanes_; }
    // For the screen: a lane's match and score, where the prelims are, and the playoff bracket.
    const Lane& lane(int l) const { return lane_[l]; }
    int prelimRound() const { return roundIdx_ + 1; }   // counts from 1
    int prelimRounds() const { return roundCount(np_); }
    int restingSlot() const { return round_.bye < 0 ? -1 : part_[round_.bye]; }   // -1: nobody rests
    const Bracket& bracket() const { return bracket_; }
    int slotOfSeed(int seed) const { return part_[seedPart_[seed]]; }   // seed 0 = best, playoffs only
    const Traffic& traffic() const { return traffic_; }
    bool inPlayoffs() const { return stage_ == Stage::Playoff; }
    // True during and after a tournament with three or more players ("Tournament of Power").
    bool powerMode() const { return np_ > 2; }
    uint16_t tournamentId() const { return tournamentId_; }
    uint32_t tick() const { return tick_; }
    uint16_t gamesPlayed() const { return gamesThisTournament_; }
    uint32_t nextTickMs() const { return nextTickMs_; }

private:
    int slotOf(const Mac& mac) const;
    void onStatus(int slot, const tttlink::StatusReport& s);
    void onMoveReply(int slot, const tttlink::MoveReply& r);
    int laneOfSlot(int slot) const;   // the active lane this node plays in, or -1
    void sendRadio(int slot);         // (re)send a node's outbox message, counted
    void sendAck(int slot, uint16_t seq, tttlink::Type type, tttlink::AckCode code, uint8_t game, int8_t nextTurn);
    template <typename T> void post(int slot, const T& msg);
    static void setName(Node& n, const tttlink::StatusReport& s);   // nickname or reported name
    void postMoveRequest(int slot, int lane);
    void postMode(tttlink::Mode mode, bool withSummary);
    void startGame(int lane);
    void finishGame(int lane);
    void laneMatchOver(int lane, int winnerSlot);
    void endTournament(bool completed);
    void rankNodes();
    bool pairIdle(int l) const { return !nodes_[lane_[l].seat[0]].out.busy() && !nodes_[lane_[l].seat[1]].out.busy(); }
    bool allIdle() const;
    int moverSlot(int l) const { return lane_[l].seat[lane_[l].match.playerOf(lane_[l].match.toMove())]; }
    int seatOf(int l, int slot) const { return lane_[l].seat[0] == slot ? 0 : 1; }
    // Step 1h: schedule and matches
    int activeCount() const;
    void beginNextMatch();
    bool pickMatch(Pair& p, uint16_t& games);
    void startPlayoffs();
    void finishMatch(int lane, int winnerSlot);
    void withdraw(int slot);
    void setModes();
    bool better(int i, int j) const;
    void placeAll();

    // Names ending in _ are this class's private variables. Times ending in Ms
    // are millis() values; "next...Ms" is when something is due.
    tttlink::Radio& radio_;
    Events& events_;
    Settings settings_;
    enum class Stage : uint8_t { Prelim, Playoff };
    Node nodes_[kMaxPlayers];
    Lane lane_[2];
    int lanes_ = 1;                // lanes in use in the current round (2 only with parallelMatches)
    Traffic traffic_;
    Phase phase_ = Phase::Idle;
    uint32_t now_ = 0;
    uint32_t nextTickMs_ = 0, tournamentStartMs_ = 0;
    uint32_t tick_ = 0;
    uint16_t tournamentId_ = 0, gamesThisTournament_ = 0;
    uint16_t ackSeq_;              // seq for our own Acks, counted apart from the Outbox seqs
    bool stopRequested_ = false, completed_ = false;
    // The tournament's cast and schedule. A "participant" is a node that was joined when the tournament
    // began; part_[i] is its slot. Prelim rounds and the bracket speak in participant numbers.
    int np_ = 0;
    int part_[kMaxPlayers] = {};
    Stage stage_ = Stage::Prelim;
    int roundIdx_ = 0, pairIdx_ = -1;
    Round round_;
    uint16_t h2h_[kMaxPlayers][kMaxPlayers] = {};   // points participant i took from j in the prelims
    Bracket bracket_;
    int seedPart_[kMaxPlayers] = {};      // playoff seed -> participant
    int partSeed_[kMaxPlayers] = {};      // participant -> playoff seed (-1: not in the bracket)
    bool inPlay_[kMaxPlayers] = {};       // node is in play mode
    bool wipePosted_[kMaxPlayers] = {};   // a wipe order is out to this node
    bool posted_[kMaxPlayers] = {};       // a mode command went to this node in the last setModes()
};

}  // namespace tttgw
