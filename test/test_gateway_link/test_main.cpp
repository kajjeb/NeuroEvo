// Gateway and node protocol logic end to end over a simulated ESP-NOW link:
// discovery, tournaments, refereeing, lost and duplicated packets, silent
// and buggy nodes. No radio, no hardware.
#include <initializer_list>

#include <Gateway.h>
#include <MemoryStorage.h>
#include <TicTacToe.h>
#include <TttLink.h>
#include <TttNode.h>
#include <unity.h>

using namespace tttlink;
using tttgw::Gateway;
using tttgw::Phase;
using tttgw::Settings;

void setUp() {}
void tearDown() {}

// --- Simulated air --------------------------------------------------------------

struct Air;

struct SimRadio : Radio {
    Air* air;
    Mac self;
    bool deaf = false;   // drops everything sent to this station
    bool mute = false;   // sends nothing: a radio that is wedged
    bool send(const Mac& to, const uint8_t* buf, size_t len) override;
};

// Packets wait in a queue and are handed out on the next step, so no handler
// runs inside another. Loss and duplication follow a fixed pattern, so a
// failing test fails the same way every run.
struct Air {
    struct InFlight { Mac from, to; Frame p; };
    InFlight q[256];
    int n = 0;
    int dropEvery = 0;   // drop every n-th packet (0: none)
    bool duplicate = false;
    uint32_t count = 0, dropped = 0;

    void push(const Mac& from, const Mac& to, const uint8_t* buf, size_t len) {
        count++;
        if (dropEvery && count % dropEvery == 0) { dropped++; return; }
        for (int k = 0; k < (duplicate ? 2 : 1); k++) {
            if (n >= 256) return;
            q[n].from = from;
            q[n].to = to;
            q[n].p.set(to, buf, len);
            n++;
        }
    }
};

bool SimRadio::send(const Mac& to, const uint8_t* buf, size_t len) {
    if (mute) return false;
    air->push(self, to, buf, len);
    return true;
}

static Mac macOf(uint8_t last) { return Mac{{0x02, 0, 0, 0, 0, last}}; }

// --- Players ----------------------------------------------------------------------

struct Player {
    neuroevo::Rng rng{1};
    bool cheat = false;   // picks a taken cell: a buggy node
};

static int heuristicPick(const int8_t* board, int8_t you, void* ctx) {
    Player* p = static_cast<Player*>(ctx);
    if (p->cheat)
        for (int i = 0; i < 9; i++)
            if (board[i] != 0) return i;
    return ttt::heuristicPickMove(board, you, p->rng);
}

// Checks every move the gateway accepts is legal and counts what happened.
struct Recorder : tttgw::Events {
    int joined = 0, refused = 0, started = 0, ended = 0, games = 0, forfeits = 0, refusedMoves = 0, skipped = 0;
    int moves = 0, illegalAccepted = 0, wipeAcked = 0, wipeLost = 0;
    bool lastCompleted = false;
    int8_t board[9] = {};
    void nodeJoined(int, const tttgw::Node&) override { joined++; }
    void nodeRefused(const Mac&) override { refused++; }
    void wipeAnswered(int, bool acked) override { acked ? wipeAcked++ : wipeLost++; }
    void tournamentStarted(uint16_t) override { started++; }
    void tournamentSkipped(const char*) override { skipped++; }
    void gameStarted(const gwui::Match&) override { memset(board, 0, 9); }
    void moved(const gwui::Match& m, int) override {
        moves++;
        int c = m.lastMove();
        if (c < 0 || board[c] != 0) illegalAccepted++;
        else board[c] = m.board()[c];
        if (memcmp(board, m.board(), 9) != 0) illegalAccepted++;
    }
    void rejected(int, AckCode) override { refusedMoves++; }
    void gameEnded(const gwui::Match& m) override {
        games++;
        forfeits += m.forfeited();
    }
    void tournamentEnded(uint16_t, bool completed) override {
        ended++;
        lastCompleted = completed;
    }
};

struct World {
    Air air;
    SimRadio gwRadio, radioA, radioB, radioC;
    Player pa, pb, pc;
    Recorder rec;
    Settings settings;
    Gateway* gw;
    NodeLink* a;
    NodeLink* b;
    NodeLink* c = nullptr;   // a third node, only when a test adds one
    uint32_t now = 0;

    explicit World(Settings s = Settings()) : settings(s) {
        SimRadio* rs[4] = {&gwRadio, &radioA, &radioB, &radioC};
        for (int i = 0; i < 4; i++) { rs[i]->air = &air; rs[i]->self = macOf(uint8_t(i)); }
        pb.rng.reseed(2);
        pc.rng.reseed(3);
        gw = new Gateway(gwRadio, rec, settings, 1000);
        a = new NodeLink(radioA, "Vegeta", heuristicPick, &pa, 100);
        b = new NodeLink(radioB, "Goku", heuristicPick, &pb, 200);
    }
    ~World() { delete gw; delete a; delete b; delete c; }

    NodeLink* nodeAt(const Mac& m) {
        if (m == radioA.self) return a;
        if (m == radioB.self) return b;
        if (m == radioC.self) return c;
        return nullptr;
    }
    SimRadio* radioAt(const Mac& m) {
        SimRadio* rs[4] = {&gwRadio, &radioA, &radioB, &radioC};
        for (SimRadio* r : rs) if (r->self == m) return r;
        return nullptr;
    }
    void deliver(const Air::InFlight& f) {
        SimRadio* r = radioAt(f.to);
        if (r && r->deaf) return;
        if (f.to == gwRadio.self) gw->onReceive(f.from, f.p.data, f.p.len, now);
        else if (NodeLink* nl = nodeAt(f.to)) nl->onReceive(f.from, f.p.data, f.p.len, now);
    }
    // 1 ms per step: deliver what is in the air, then let everyone poll.
    void step() {
        Air::InFlight batch[256];
        int n = air.n;
        memcpy(batch, air.q, sizeof(Air::InFlight) * n);
        air.n = 0;
        for (int i = 0; i < n; i++) {
            const Air::InFlight& f = batch[i];
            if (f.to.isBroadcast()) {   // everyone but the sender hears it
                Air::InFlight g = f;
                SimRadio* rs[4] = {&gwRadio, &radioA, &radioB, &radioC};
                for (SimRadio* r : rs)
                    if (r->self != f.from) { g.to = r->self; deliver(g); }
            } else {
                deliver(f);
            }
        }
        gw->poll(now);
        a->poll(now);
        b->poll(now);
        if (c) c->poll(now);
        now++;
    }
    void run(uint32_t ms) { for (uint32_t i = 0; i < ms; i++) step(); }
    bool runUntil(bool (*done)(World&), uint32_t maxMs) {
        for (uint32_t i = 0; i < maxMs; i++) {
            if (done(*this)) return true;
            step();
        }
        return done(*this);
    }
};

static Settings manual(uint16_t games) {
    Settings s;
    s.autoTick = false;
    s.games = games;
    return s;
}

static bool idleAfterOne(World& w) { return w.rec.ended >= 1 && w.gw->phase() == Phase::Idle; }

// Both nodes' view of the tournament matches the gateway's count.
static void checkSummaries(World& w, uint16_t games) {
    const tttgw::Node& n0 = w.gw->node(0);
    const tttgw::Node& n1 = w.gw->node(1);
    TEST_ASSERT_EQUAL(games, n0.games);
    TEST_ASSERT_EQUAL(games, n0.wins + n0.draws + n0.losses);
    TEST_ASSERT_EQUAL(n0.wins, n1.losses);
    TEST_ASSERT_EQUAL(n0.draws, n1.draws);
    NodeLink* byslot[2] = {n0.mac == w.radioA.self ? w.a : w.b, n0.mac == w.radioA.self ? w.b : w.a};
    for (int i = 0; i < 2; i++) {
        const tttgw::Node& n = w.gw->node(i);
        TEST_ASSERT_TRUE(byslot[i]->hasSummary());
        TEST_ASSERT_EQUAL(n.wins, byslot[i]->summary().wins);
        TEST_ASSERT_EQUAL(n.draws, byslot[i]->summary().draws);
        TEST_ASSERT_EQUAL(n.losses, byslot[i]->summary().losses);
        TEST_ASSERT_EQUAL(n.rank, byslot[i]->summary().rank);
        // the end-of-game notices add up to the same result
        TEST_ASSERT_EQUAL(n.wins, byslot[i]->wins());
        TEST_ASSERT_EQUAL(n.draws, byslot[i]->draws());
        TEST_ASSERT_EQUAL(n.losses, byslot[i]->losses());
        TEST_ASSERT_EQUAL(Mode::Train, byslot[i]->mode());
    }
}

// --- Tests --------------------------------------------------------------------------

static void test_nodes_find_the_gateway_by_broadcast() {
    World w(manual(4));
    w.run(50);
    TEST_ASSERT_TRUE(w.a->connected());
    TEST_ASSERT_TRUE(w.b->connected());
    TEST_ASSERT_TRUE(w.a->gateway() == w.gwRadio.self);
    TEST_ASSERT_EQUAL(2, w.gw->nodeCount());
    TEST_ASSERT_EQUAL(2, w.rec.joined);
    const char* n0 = w.gw->node(0).name;
    TEST_ASSERT_TRUE(strcmp(n0, "Vegeta") == 0 || strcmp(n0, "Goku") == 0);
    TEST_ASSERT_EQUAL_STRING(w.gw->node(0).name, w.gw->match().name(0));
}

// The gateway's full-wipe order reaches every node, each acknowledges it, and a node that was
// never told does not ask for a wipe. Over a lossy link the retries still get it through.
static void test_wipe_order_reaches_every_node() {
    World w(manual(4));
    w.run(50);
    TEST_ASSERT_FALSE(w.a->wipeRequested());
    TEST_ASSERT_EQUAL(2, w.gw->wipeNodes(w.now));
    w.run(500);
    TEST_ASSERT_TRUE(w.a->wipeRequested());
    TEST_ASSERT_TRUE(w.b->wipeRequested());
    TEST_ASSERT_EQUAL(2, w.rec.wipeAcked);
    TEST_ASSERT_EQUAL(0, w.rec.wipeLost);
    TEST_ASSERT_TRUE(w.a->mode() == Mode::Train);   // wiping is not a mode change
}

static void test_wipe_order_survives_packet_loss() {
    World w(manual(4));
    w.run(50);
    w.air.dropEvery = 3;
    TEST_ASSERT_EQUAL(2, w.gw->wipeNodes(w.now));
    w.run(1500);
    TEST_ASSERT_TRUE(w.a->wipeRequested());
    TEST_ASSERT_TRUE(w.b->wipeRequested());
    TEST_ASSERT_EQUAL(2, w.rec.wipeAcked);
}

static void test_wipe_is_refused_during_a_tournament() {
    World w(manual(50));
    w.run(50);
    TEST_ASSERT_TRUE(w.gw->startTournament(w.now));
    w.run(300);
    TEST_ASSERT_EQUAL(-1, w.gw->wipeNodes(w.now));
    TEST_ASSERT_FALSE(w.a->wipeRequested());
    TEST_ASSERT_FALSE(w.b->wipeRequested());
}

static void test_a_silent_node_reports_the_wipe_as_lost() {
    World w(manual(4));
    w.run(50);
    w.radioB.deaf = true;
    TEST_ASSERT_EQUAL(2, w.gw->wipeNodes(w.now));
    w.run(1000);
    TEST_ASSERT_EQUAL(1, w.rec.wipeAcked);
    TEST_ASSERT_EQUAL(1, w.rec.wipeLost);
    TEST_ASSERT_TRUE(w.a->wipeRequested() != w.b->wipeRequested());
    TEST_ASSERT_TRUE(w.gw->startTournament(w.now));   // no stuck state: the gateway is free again
}

// A board in the nickname table shows under its nickname, whatever name the
// node sends; a board not in the table keeps the name it sends.
static void test_known_boards_show_their_nickname() {
    World w(manual(4));
    w.radioA.self = Mac{{0x8c, 0x45, 0x98, 0x0c, 0x1b, 0x88}};   // label 1B88 = Ibby
    w.run(50);
    TEST_ASSERT_EQUAL(2, w.gw->nodeCount());
    for (int i = 0; i < 2; i++) {
        const char* n = w.gw->node(i).name;
        if (w.gw->node(i).mac == w.radioA.self) TEST_ASSERT_EQUAL_STRING("Ibby", n);
        else TEST_ASSERT_EQUAL_STRING("Goku", n);
    }
    TEST_ASSERT_EQUAL_STRING(w.gw->node(0).name, w.gw->match().name(0));
}

static void test_a_third_node_is_refused() {
    Settings two = manual(4);
    two.maxPlayers = 2;   // the default accepts up to five (step 1h)
    World w(two);
    w.c = new NodeLink(w.radioC, "Krillin", heuristicPick, &w.pc, 300);
    w.run(3000);
    TEST_ASSERT_EQUAL(2, w.gw->nodeCount());
    TEST_ASSERT_TRUE(w.rec.refused > 0);
    TEST_ASSERT_FALSE(w.c->connected());
    TEST_ASSERT_TRUE(w.c->searchRounds() > 0);   // the firmware would try the next channel
}

static void test_a_tournament_plays_every_game_and_reports_results() {
    World w(manual(10));
    w.run(50);
    TEST_ASSERT_TRUE(w.gw->startTournament(w.now));
    TEST_ASSERT_TRUE(w.runUntil(idleAfterOne, 60000));
    TEST_ASSERT_TRUE(w.rec.lastCompleted);
    TEST_ASSERT_EQUAL(10, w.rec.games);
    TEST_ASSERT_EQUAL(0, w.rec.forfeits);
    TEST_ASSERT_EQUAL(0, w.rec.illegalAccepted);
    TEST_ASSERT_EQUAL(0, w.rec.refusedMoves);
    TEST_ASSERT_EQUAL(w.rec.moves, w.a->movesPlayed() + w.b->movesPlayed());   // each move asked once
    checkSummaries(w, 10);
}

static void test_players_swap_sides_every_game() {
    World w(manual(2));
    w.run(50);
    gwui::Match m = w.gw->match();
    int8_t first = m.markOf(0);
    w.gw->startTournament(w.now);
    w.run(5);
    TEST_ASSERT_EQUAL(-first, w.gw->match().markOf(0));   // game 1
    TEST_ASSERT_TRUE(w.runUntil(idleAfterOne, 60000));
    TEST_ASSERT_EQUAL(first, w.gw->match().markOf(0));    // game 2
}

static void test_lossy_link_still_plays_each_move_once() {
    for (int every : {3, 4, 5}) {
        World w(manual(8));
        w.air.dropEvery = every;
        w.run(3000);   // discovery may need a few broadcast rounds
        TEST_ASSERT_EQUAL(2, w.gw->nodeCount());
        TEST_ASSERT_TRUE(w.gw->startTournament(w.now));
        TEST_ASSERT_TRUE(w.runUntil(idleAfterOne, 120000));
        TEST_ASSERT_TRUE(w.air.dropped > 0);
        TEST_ASSERT_TRUE(w.rec.lastCompleted);
        TEST_ASSERT_EQUAL(8, w.rec.games);
        TEST_ASSERT_EQUAL(0, w.rec.forfeits);
        TEST_ASSERT_EQUAL(0, w.rec.illegalAccepted);
        checkSummaries(w, 8);
    }
}

static void test_duplicated_packets_are_not_acted_on_twice() {
    World w(manual(6));
    w.air.duplicate = true;
    w.run(50);
    TEST_ASSERT_TRUE(w.gw->startTournament(w.now));
    TEST_ASSERT_TRUE(w.runUntil(idleAfterOne, 60000));
    TEST_ASSERT_EQUAL(6, w.rec.games);
    TEST_ASSERT_EQUAL(0, w.rec.illegalAccepted);
    TEST_ASSERT_EQUAL(w.rec.moves, w.a->movesPlayed() + w.b->movesPlayed());
    checkSummaries(w, 6);
}

static void test_a_taken_cell_loses_the_game() {
    World w(manual(2));
    w.pa.cheat = true;   // Vegeta names a taken cell whenever there is one
    w.run(50);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntil(idleAfterOne, 60000));
    TEST_ASSERT_EQUAL(2, w.rec.forfeits);
    TEST_ASSERT_EQUAL(0, w.rec.illegalAccepted);
    TEST_ASSERT_EQUAL(AckCode::IllegalMove, w.a->lastVerdict());
    int vegeta = w.gw->node(0).mac == w.radioA.self ? 0 : 1;
    TEST_ASSERT_EQUAL(2, w.gw->node(vegeta).losses);
    TEST_ASSERT_EQUAL(1, w.gw->node(1 - vegeta).rank);
    TEST_ASSERT_EQUAL(2, w.gw->node(vegeta).rank);
}

static void test_a_silent_node_loses_and_the_tournament_stops() {
    World w(manual(20));
    w.run(50);
    w.gw->startTournament(w.now);
    w.run(5);   // both are in play mode now
    w.radioB.deaf = true;
    TEST_ASSERT_TRUE(w.runUntil(idleAfterOne, 60000));
    TEST_ASSERT_FALSE(w.rec.lastCompleted);
    TEST_ASSERT_TRUE(w.rec.games < 20);
    TEST_ASSERT_EQUAL(w.settings.maxMissedInRow, w.rec.forfeits);
    TEST_ASSERT_EQUAL(Mode::Train, w.a->mode());   // the live node goes back to training
}

// The overnight failure of 2026-12-11: the gateway's radio wedged in the middle
// of a tournament (every send refused), so the nodes sat in play mode for ever.
// A node must give up after kPlayTimeoutMs, train again, and rejoin a gateway
// that has been restarted.
static void test_a_node_leaves_play_mode_when_the_gateway_goes_silent_and_rejoins() {
    World w(manual(1000));
    w.run(50);
    w.gw->startTournament(w.now);
    w.run(200);
    TEST_ASSERT_EQUAL(Mode::Play, w.a->mode());
    w.gwRadio.mute = true;   // the gateway wedges
    w.run(kPlayTimeoutMs - 1000);
    TEST_ASSERT_EQUAL(Mode::Play, w.a->mode());   // not yet
    TEST_ASSERT_EQUAL_UINT32(0, w.a->playTimeouts());
    w.run(3000);
    TEST_ASSERT_EQUAL(Mode::Train, w.a->mode());
    TEST_ASSERT_EQUAL(Mode::Train, w.b->mode());
    TEST_ASSERT_FALSE(w.a->connected());
    TEST_ASSERT_EQUAL_UINT32(1, w.a->playTimeouts());
    // the gateway restarts (a new Gateway object, empty player list) and the radio works again
    w.rec = Recorder();
    delete w.gw;
    w.gw = new Gateway(w.gwRadio, w.rec, w.settings, 1000);
    w.gwRadio.mute = false;
    w.run(2000);
    TEST_ASSERT_TRUE(w.a->connected());
    TEST_ASSERT_TRUE(w.b->connected());
    TEST_ASSERT_EQUAL(2, w.gw->nodeCount());
}

// A radio that sends nothing: the node is switched on but never heard.
struct MuteRadio : Radio {
    bool send(const Mac&, const uint8_t*, size_t) override { return true; }
};

static void test_a_tournament_needs_both_nodes() {
    World w(manual(4));
    MuteRadio mute;
    delete w.b;
    w.b = new NodeLink(mute, "Goku", heuristicPick, &w.pb, 200);
    w.run(50);
    TEST_ASSERT_EQUAL(1, w.gw->nodeCount());
    TEST_ASSERT_FALSE(w.gw->startTournament(w.now));
    TEST_ASSERT_EQUAL(Phase::Idle, w.gw->phase());
}

static void test_the_tick_starts_tournaments_on_its_own() {
    Settings s;
    s.games = 2;
    s.tickMs = 20000;
    World w(s);
    TEST_ASSERT_TRUE(w.runUntil(idleAfterOne, 60000));
    TEST_ASSERT_EQUAL(1, w.rec.started);
    TEST_ASSERT_TRUE(w.gw->tick() >= 1);
    w.run(20000);
    TEST_ASSERT_EQUAL(2, w.rec.started);   // one per TICK
}

static void test_the_tick_waits_for_two_nodes() {
    Settings s;
    s.tickMs = 1000;
    World w(s);
    MuteRadio mute;
    delete w.b;
    w.b = new NodeLink(mute, "Goku", heuristicPick, &w.pb, 200);
    w.run(2500);
    TEST_ASSERT_EQUAL(0, w.rec.started);
    TEST_ASSERT_EQUAL(2, w.rec.skipped);
}

static void test_minimal_messages_skip_notices_and_summary() {
    Settings s = manual(4);
    s.fuller = false;
    World w(s);
    w.run(50);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntil(idleAfterOne, 60000));
    TEST_ASSERT_EQUAL(4, w.rec.games);
    TEST_ASSERT_EQUAL(0, w.a->gamesSeen());
    TEST_ASSERT_FALSE(w.a->hasSummary());
    TEST_ASSERT_EQUAL(Mode::Train, w.a->mode());
}

static void test_the_time_limit_ends_a_tournament_between_games() {
    Settings s = manual(1000);
    s.timeLimitMs = 3000;
    s.moveGapMs = 100;
    World w(s);
    w.run(50);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntil(idleAfterOne, 60000));
    TEST_ASSERT_TRUE(w.rec.lastCompleted);
    TEST_ASSERT_TRUE(w.rec.games > 0 && w.rec.games < 1000);
    checkSummaries(w, uint16_t(w.rec.games));
}

static void test_a_late_reply_for_an_old_move_is_stale() {
    World w(manual(1));
    w.run(50);
    w.gw->startTournament(w.now);
    w.run(3);
    // A move reply for a game that is not on, from a known node.
    MoveReply r = {};
    r.reqSeq = 1;
    r.gameId = uint16_t(w.gw->match().gameId() + 5);
    r.ply = 0;
    r.cell = 4;
    uint8_t buf[sizeof r];
    size_t n = encode(r, 0x7777, buf, sizeof buf);
    int8_t before[9];
    memcpy(before, w.gw->match().board(), 9);
    w.gw->onReceive(w.radioA.self, buf, n, w.now);
    TEST_ASSERT_EQUAL(1, w.rec.refusedMoves);
    TEST_ASSERT_EQUAL_INT8_ARRAY(before, w.gw->match().board(), 9);
}

static void test_a_rebooted_node_keeps_its_slot() {
    World w(manual(2));
    w.run(50);
    int slotA = w.gw->node(0).mac == w.radioA.self ? 0 : 1;
    delete w.a;
    w.a = new NodeLink(w.radioA, "Vegeta2", heuristicPick, &w.pa, 4321);
    w.run(50);
    TEST_ASSERT_TRUE(w.a->connected());
    TEST_ASSERT_EQUAL(2, w.gw->nodeCount());
    TEST_ASSERT_EQUAL_STRING("Vegeta2", w.gw->node(slotA).name);
    TEST_ASSERT_EQUAL(2, w.rec.joined);   // not a new arrival: the gateway does not announce it again
}

// A node that picks with a network, as the real node does (untrained here:
// random weights). Taken cells are masked, so it never loses by an illegal move.
struct NetPlayer {
    ttt::Genome g;
    neuroevo::Rng rng{11};
};
static int netPick(const int8_t* board, int8_t you, void* ctx) {
    NetPlayer* p = static_cast<NetPlayer*>(ctx);
    return ttt::netPickMove(p->g, board, you, p->rng);
}

static void test_a_network_player_never_forfeits() {
    World w(manual(20));
    NetPlayer np;
    ttt::Net::randomize(np.g, np.rng);
    delete w.a;
    w.a = new NodeLink(w.radioA, "Net", netPick, &np, 100);
    w.run(50);
    TEST_ASSERT_TRUE(w.gw->startTournament(w.now));
    TEST_ASSERT_TRUE(w.runUntil(idleAfterOne, 60000));
    TEST_ASSERT_EQUAL(20, w.rec.games);
    TEST_ASSERT_EQUAL(0, w.rec.forfeits);
    checkSummaries(w, 20);
}

static void test_status_reports_come_on_a_timer_while_training() {
    World w(manual(2));
    w.run(50);
    uint32_t seen = w.gw->node(0).last.uptimeS;
    w.run(kStatusEveryMs + 50);
    TEST_ASSERT_TRUE(w.gw->node(0).last.uptimeS >= seen + kStatusEveryMs / 1000);
}

// Step 1e: a node that records its rival over the real protocol sees every
// one of the opponent's moves (move requests plus the end-of-game notices).
static int trainerPick(const int8_t* board, int8_t you, void* ctx) {
    return ((tttnode::NodeTrainer*)ctx)->pick(board, you);
}
static void trainerGameOver(const int8_t* board, int8_t you, tttlink::Game, void* ctx) {
    ((tttnode::NodeTrainer*)ctx)->gameOver(board, you);
}

static void test_a_node_sees_every_opponent_move() {
    static neuroevo::MemoryStorage storage;
    static tttnode::NodeTrainer* trainer = nullptr;
    if (!trainer) {
        trainer = new tttnode::NodeTrainer(storage, 11);
        trainer->begin();
    }
    World w(manual(10));
    delete w.a;
    w.a = new NodeLink(w.radioA, "Learner", trainerPick, trainer, 100);
    w.a->setGameOver(trainerGameOver);
    w.run(50);
    TEST_ASSERT_TRUE(w.gw->startTournament(w.now));
    TEST_ASSERT_TRUE(w.runUntil(idleAfterOne, 60000));
    TEST_ASSERT_EQUAL(10, w.rec.games);
    TEST_ASSERT_EQUAL_UINT32(w.b->movesPlayed(), trainer->rivalMovesSeen());
    TEST_ASSERT_TRUE(trainer->rival().used > 0);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_nodes_find_the_gateway_by_broadcast);
    RUN_TEST(test_a_third_node_is_refused);
    RUN_TEST(test_a_tournament_plays_every_game_and_reports_results);
    RUN_TEST(test_players_swap_sides_every_game);
    RUN_TEST(test_lossy_link_still_plays_each_move_once);
    RUN_TEST(test_duplicated_packets_are_not_acted_on_twice);
    RUN_TEST(test_a_taken_cell_loses_the_game);
    RUN_TEST(test_a_silent_node_loses_and_the_tournament_stops);
    RUN_TEST(test_a_tournament_needs_both_nodes);
    RUN_TEST(test_the_tick_starts_tournaments_on_its_own);
    RUN_TEST(test_the_tick_waits_for_two_nodes);
    RUN_TEST(test_minimal_messages_skip_notices_and_summary);
    RUN_TEST(test_the_time_limit_ends_a_tournament_between_games);
    RUN_TEST(test_a_late_reply_for_an_old_move_is_stale);
    RUN_TEST(test_a_rebooted_node_keeps_its_slot);
    RUN_TEST(test_a_network_player_never_forfeits);
    RUN_TEST(test_a_node_leaves_play_mode_when_the_gateway_goes_silent_and_rejoins);
    RUN_TEST(test_status_reports_come_on_a_timer_while_training);
    RUN_TEST(test_a_node_sees_every_opponent_move);
    RUN_TEST(test_known_boards_show_their_nickname);
    RUN_TEST(test_wipe_order_reaches_every_node);
    RUN_TEST(test_wipe_order_survives_packet_loss);
    RUN_TEST(test_wipe_is_refused_during_a_tournament);
    RUN_TEST(test_a_silent_node_reports_the_wipe_as_lost);
    return UNITY_END();
}
