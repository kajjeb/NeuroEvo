// Step 1h: tournaments with 3 to 5 nodes over a simulated ESP-NOW link: prelim rounds, playoff
// bracket, points, ranks, nodes that go silent. No radio, no hardware. The two-node behaviour is
// covered by test_gateway_link.
#include <string.h>
#include <Gateway.h>
#include <ScreenModel.h>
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

constexpr int kNodes = 6;   // one more than the gateway accepts, to test the refusal

struct Air;
struct SimRadio : Radio {
    Air* air;
    Mac self;
    bool deaf = false;   // drops everything sent to this station
    bool send(const Mac& to, const uint8_t* buf, size_t len) override;
};

struct Air {
    struct InFlight { Mac from, to; Frame p; };
    InFlight q[512];
    int n = 0;
    void push(const Mac& from, const Mac& to, const uint8_t* buf, size_t len) {
        if (n >= 512) return;
        q[n].from = from;
        q[n].to = to;
        q[n].p.set(to, buf, len);
        n++;
    }
};

bool SimRadio::send(const Mac& to, const uint8_t* buf, size_t len) {
    air->push(self, to, buf, len);
    return true;
}

static Mac macOf(uint8_t last) { return Mac{{0x02, 0, 0, 0, 0, last}}; }

struct Player { neuroevo::Rng rng{1}; };
static int heuristicPick(const int8_t* board, int8_t you, void* ctx) {
    return ttt::heuristicPickMove(board, you, static_cast<Player*>(ctx)->rng);
}

struct Recorder : tttgw::Events {
    struct M { int stage, round, a, b, winner; uint16_t games; };
    M matches[32];
    int nMatches = 0, refused = 0, ended = 0, games = 0, withdrawn = 0, illegal = 0;
    int withdrawnSlot = -1, powerModes = 0, powerPlayers = 0;
    bool completed = false;
    int active = 0, maxActive = 0;   // games on at the same moment
    void gameStarted(const gwui::Match&) override { if (++active > maxActive) maxActive = active; }
    void nodeRefused(const Mac&) override { refused++; }
    void powerModeStarted(int players) override { powerModes++; powerPlayers = players; }
    void matchStarted(int stage, int round, int a, int b, uint16_t g) override {
        if (nMatches < 32) matches[nMatches++] = {stage, round, a, b, -2, g};
    }
    void matchEnded(int, int, int winner) override { matches[nMatches - 1].winner = winner; }
    void nodeWithdrawn(int slot) override { withdrawn++; withdrawnSlot = slot; }
    void gameEnded(const gwui::Match&) override { games++; active--; }
    void rejected(int, AckCode) override { illegal++; }
    void tournamentEnded(uint16_t, bool c) override { ended++; completed = c; }
};

struct World {
    Air air;
    SimRadio gwRadio, radio[kNodes];
    Player pl[kNodes];
    Recorder rec;
    Settings settings;
    Gateway* gw;
    NodeLink* node[kNodes] = {};
    int count;
    uint32_t now = 0;

    World(int nodes, Settings s) : settings(s), count(nodes) {
        gwRadio.air = &air;
        gwRadio.self = macOf(99);
        for (int i = 0; i < kNodes; i++) { radio[i].air = &air; radio[i].self = macOf(uint8_t(i)); pl[i].rng.reseed(uint32_t(i + 1)); }
        gw = new Gateway(gwRadio, rec, settings, 1000);
        static const char* names[kNodes] = {"Vegeta", "Goku", "Krillin", "Piccolo", "Gohan", "Yamcha"};
        for (int i = 0; i < nodes; i++) node[i] = new NodeLink(radio[i], names[i], heuristicPick, &pl[i], uint16_t(100 + i * 50));
    }
    ~World() { delete gw; for (NodeLink* n : node) delete n; }

    SimRadio* radioAt(const Mac& m) {
        if (m == gwRadio.self) return &gwRadio;
        for (int i = 0; i < kNodes; i++) if (radio[i].self == m) return &radio[i];
        return nullptr;
    }
    NodeLink* nodeAt(const Mac& m) {
        for (int i = 0; i < kNodes; i++) if (radio[i].self == m) return node[i];
        return nullptr;
    }
    void deliver(const Air::InFlight& f) {
        SimRadio* r = radioAt(f.to);
        if (r && r->deaf) return;
        if (f.to == gwRadio.self) gw->onReceive(f.from, f.p.data, f.p.len, now);
        else if (NodeLink* nl = nodeAt(f.to)) nl->onReceive(f.from, f.p.data, f.p.len, now);
    }
    void step() {
        static Air::InFlight batch[512];
        int n = air.n;
        memcpy(batch, air.q, sizeof(Air::InFlight) * n);
        air.n = 0;
        for (int i = 0; i < n; i++) {
            const Air::InFlight& f = batch[i];
            if (f.to.isBroadcast()) {
                Air::InFlight g = f;
                if (!(gwRadio.self == f.from)) { g.to = gwRadio.self; deliver(g); }
                for (int k = 0; k < kNodes; k++)
                    if (!(radio[k].self == f.from)) { g.to = radio[k].self; deliver(g); }
            } else {
                deliver(f);
            }
        }
        gw->poll(now);
        for (NodeLink* nl : node) if (nl) nl->poll(now);
        now++;
    }
    void run(uint32_t ms) { for (uint32_t i = 0; i < ms; i++) step(); }
    bool runUntilEnded(uint32_t maxMs) {
        for (uint32_t i = 0; i < maxMs; i++) {
            if (rec.ended >= 1 && gw->phase() == Phase::Idle) return true;
            step();
        }
        return false;
    }
};

static Settings small(int players, uint16_t perMatch, uint16_t perPlayoff) {
    Settings s;
    s.autoTick = false;
    s.maxPlayers = uint8_t(players);
    s.gamesPerMatch = perMatch;
    s.gamesPerPlayoffMatch = perPlayoff;
    return s;
}

static int pairKey(int a, int b) { return a < b ? a * 10 + b : b * 10 + a; }

// --- Tests -------------------------------------------------------------------------

static void test_five_nodes_join_and_a_sixth_is_refused() {
    World w(6, small(5, 4, 6));
    w.run(4000);
    TEST_ASSERT_EQUAL(5, w.gw->nodeCount());
    TEST_ASSERT_TRUE(w.rec.refused > 0);
    TEST_ASSERT_FALSE(w.node[5]->connected());
}

static void test_a_five_player_tournament_runs_prelims_then_playoffs() {
    World w(5, small(5, 4, 6));
    w.run(500);
    TEST_ASSERT_EQUAL(5, w.gw->nodeCount());
    TEST_ASSERT_TRUE(w.gw->startTournament(w.now));
    TEST_ASSERT_TRUE(w.runUntilEnded(2000000));
    TEST_ASSERT_TRUE(w.rec.completed);
    // 10 prelim matches in 5 rounds, then 4 playoff matches
    TEST_ASSERT_EQUAL(14, w.rec.nMatches);
    int met[100] = {};
    int perRound[6] = {};
    for (int i = 0; i < 10; i++) {
        TEST_ASSERT_EQUAL(0, w.rec.matches[i].stage);
        TEST_ASSERT_EQUAL(4, w.rec.matches[i].games);
        met[pairKey(w.rec.matches[i].a, w.rec.matches[i].b)]++;
        perRound[w.rec.matches[i].round]++;
    }
    for (int a = 0; a < 5; a++)
        for (int b = a + 1; b < 5; b++) TEST_ASSERT_EQUAL(1, met[a * 10 + b]);
    for (int r = 1; r <= 5; r++) TEST_ASSERT_EQUAL(2, perRound[r]);
    for (int i = 10; i < 14; i++) {
        TEST_ASSERT_EQUAL(1, w.rec.matches[i].stage);
        TEST_ASSERT_EQUAL(6, w.rec.matches[i].games);
        TEST_ASSERT_TRUE(w.rec.matches[i].winner >= 0);
    }
    TEST_ASSERT_EQUAL(10 * 4 + 4 * 6, w.rec.games);
    TEST_ASSERT_EQUAL(w.rec.games, w.gw->gamesPlayed());
    TEST_ASSERT_EQUAL(0, w.rec.illegal);
    TEST_ASSERT_EQUAL(0, w.rec.withdrawn);
}

static void test_points_ranks_and_summaries_add_up() {
    World w(5, small(5, 4, 6));
    w.run(500);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntilEnded(2000000));
    int pts = 0, games = 0, seen[6] = {};
    for (int i = 0; i < 5; i++) {
        const tttgw::Node& n = w.gw->node(i);
        TEST_ASSERT_EQUAL(n.games, n.wins + n.draws + n.losses);
        TEST_ASSERT_EQUAL(n.points, 2 * n.wins + n.draws);   // win 2, draw 1
        TEST_ASSERT_TRUE(n.games >= 16);                     // four prelim matches of 4 games
        pts += n.points;
        games += n.games;
        TEST_ASSERT_TRUE(n.rank >= 1 && n.rank <= 5);
        seen[n.rank]++;
    }
    for (int r = 1; r <= 5; r++) TEST_ASSERT_EQUAL(1, seen[r]);   // ranks are 1..5, no ties
    TEST_ASSERT_EQUAL(w.rec.games * 2, games);                    // two nodes play each game
    TEST_ASSERT_EQUAL(w.rec.games * 2, pts);                      // every game hands out 2 points
    // every node got its own result and is back in training
    for (int i = 0; i < 5; i++) {
        int slot = -1;
        for (int s = 0; s < 5; s++) if (w.gw->node(s).mac == w.radio[i].self) slot = s;
        TEST_ASSERT_TRUE(slot >= 0);
        TEST_ASSERT_TRUE(w.node[i]->hasSummary());
        TEST_ASSERT_EQUAL(w.gw->node(slot).rank, w.node[i]->summary().rank);
        TEST_ASSERT_EQUAL(w.gw->node(slot).wins, w.node[i]->summary().wins);
        TEST_ASSERT_EQUAL(Mode::Train, w.node[i]->mode());
    }
}

static void test_the_champion_has_rank_one_and_won_the_final() {
    World w(5, small(5, 4, 6));
    w.run(500);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntilEnded(2000000));
    const Recorder::M& fin = w.rec.matches[13];
    TEST_ASSERT_EQUAL(1, w.gw->node(fin.winner).rank);
    TEST_ASSERT_EQUAL(2, w.gw->node(fin.winner == fin.a ? fin.b : fin.a).rank);
}

static void test_nodes_off_court_keep_training() {
    World w(5, small(5, 40, 40));
    w.run(500);
    w.gw->startTournament(w.now);
    w.run(50);
    int playing = 0, training = 0;
    for (int i = 0; i < 5; i++) (w.node[i]->mode() == Mode::Play ? playing : training)++;
    TEST_ASSERT_EQUAL(2, playing);   // only the two on court play
    TEST_ASSERT_EQUAL(3, training);
    TEST_ASSERT_TRUE(w.runUntilEnded(10000000));
}

static void test_power_mode_only_with_more_than_two_players() {
    World w3(3, small(5, 4, 6));
    w3.run(500);
    w3.gw->startTournament(w3.now);
    TEST_ASSERT_TRUE(w3.gw->powerMode());
    TEST_ASSERT_EQUAL(1, w3.rec.powerModes);
    TEST_ASSERT_EQUAL(3, w3.rec.powerPlayers);
    TEST_ASSERT_TRUE(w3.runUntilEnded(2000000));
    World w2(2, small(5, 4, 6));
    w2.settings.games = 6;
    w2.run(500);
    w2.gw->settings().games = 6;
    w2.gw->startTournament(w2.now);
    TEST_ASSERT_FALSE(w2.gw->powerMode());
    TEST_ASSERT_TRUE(w2.runUntilEnded(2000000));
    TEST_ASSERT_EQUAL(0, w2.rec.powerModes);
    TEST_ASSERT_EQUAL(1, w2.rec.nMatches);    // the old setup: one match, no playoffs
    TEST_ASSERT_EQUAL(6, w2.rec.games);
}

static void test_three_and_four_players() {
    World w3(3, small(3, 4, 6));
    w3.run(500);
    w3.gw->startTournament(w3.now);
    TEST_ASSERT_TRUE(w3.runUntilEnded(2000000));
    TEST_ASSERT_EQUAL(3 + 2, w3.rec.nMatches);   // 3 prelim matches, then 2 v 3 and the final
    TEST_ASSERT_TRUE(w3.rec.completed);
    World w4(4, small(4, 4, 6));
    w4.run(500);
    w4.gw->startTournament(w4.now);
    TEST_ASSERT_TRUE(w4.runUntilEnded(2000000));
    TEST_ASSERT_EQUAL(6 + 3, w4.rec.nMatches);   // 6 prelim matches in 3 rounds, then two semifinals and a final
    int seen[5] = {};
    for (int i = 0; i < 4; i++) seen[w4.gw->node(i).rank]++;
    for (int r = 1; r <= 4; r++) TEST_ASSERT_EQUAL(1, seen[r]);
}

static void test_prelims_only() {
    Settings s = small(5, 4, 6);
    s.playoffs = false;
    World w(5, s);
    w.run(500);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntilEnded(2000000));
    TEST_ASSERT_EQUAL(10, w.rec.nMatches);
    TEST_ASSERT_TRUE(w.rec.completed);
    int seen[6] = {};
    for (int i = 0; i < 5; i++) seen[w.gw->node(i).rank]++;
    for (int r = 1; r <= 5; r++) TEST_ASSERT_EQUAL(1, seen[r]);
}

// A node dies during the prelims: it is withdrawn, its remaining matches are skipped and the
// other four finish the tournament, with the playoff bracket built for four.
static void test_a_node_that_goes_silent_is_withdrawn_and_the_rest_carry_on() {
    World w(5, small(5, 6, 6));
    w.run(500);
    w.gw->startTournament(w.now);
    // round 1 of the picture's table is Team 3 v Team 4 and Team 2 v Team 5, Team 1 rests;
    // kill the node that holds the join-order slot of Team 3
    w.run(30);
    int victimSlot = w.gw->slotOfSeat(0);
    int victim = -1;
    for (int i = 0; i < 5; i++) if (w.radio[i].self == w.gw->node(victimSlot).mac) victim = i;
    w.radio[victim].deaf = true;
    TEST_ASSERT_TRUE(w.runUntilEnded(20000000));
    TEST_ASSERT_TRUE(w.rec.completed);
    TEST_ASSERT_EQUAL(1, w.rec.withdrawn);
    TEST_ASSERT_EQUAL(victimSlot, w.rec.withdrawnSlot);
    TEST_ASSERT_TRUE(w.gw->node(victimSlot).withdrawn);
    TEST_ASSERT_EQUAL(5, w.gw->node(victimSlot).rank);   // withdrawn players are placed last
    int seen[6] = {};
    for (int i = 0; i < 5; i++) seen[w.gw->node(i).rank]++;
    for (int r = 1; r <= 5; r++) TEST_ASSERT_EQUAL(1, seen[r]);
    // no match after the withdrawal involves the victim
    bool after = false;
    for (int i = 0; i < w.rec.nMatches; i++) {
        if (after) TEST_ASSERT_TRUE(w.rec.matches[i].a != victimSlot && w.rec.matches[i].b != victimSlot);
        if (w.rec.matches[i].a == victimSlot || w.rec.matches[i].b == victimSlot) after = true;
    }
    TEST_ASSERT_TRUE(w.rec.nMatches >= 6 + 3);   // 6 prelim matches among the four survivors (some may have run), plus a 4-player bracket
}

static void test_the_time_limit_stops_a_big_tournament_without_places() {
    Settings s = small(5, 100, 100);
    s.timeLimitMs = 3000;
    World w(5, s);
    w.run(500);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntilEnded(2000000));
    TEST_ASSERT_FALSE(w.rec.completed);
    for (int i = 0; i < 5; i++) TEST_ASSERT_EQUAL(0, w.gw->node(i).rank);
    TEST_ASSERT_TRUE(w.node[0]->mode() == Mode::Train);
}

static void test_the_tick_starts_a_big_tournament() {
    Settings s = small(5, 2, 2);
    s.autoTick = true;
    s.tickMs = 2000;
    World w(5, s);
    TEST_ASSERT_TRUE(w.runUntilEnded(2000000));
    TEST_ASSERT_TRUE(w.rec.completed);
    TEST_ASSERT_EQUAL(14, w.rec.nMatches);
}

// --- Step 1h traffic test: the two matches of a prelim round at the same time --------------

static Settings parallel(int players, uint16_t perMatch, uint16_t perPlayoff) {
    Settings s = small(players, perMatch, perPlayoff);
    s.parallelMatches = true;
    return s;
}

static void test_sequential_is_still_one_game_at_a_time() {
    World w(5, small(5, 4, 6));
    w.run(500);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntilEnded(2000000));
    TEST_ASSERT_EQUAL(1, w.rec.maxActive);
    TEST_ASSERT_EQUAL(1, w.gw->traffic().maxGamesAtOnce);
    TEST_ASSERT_EQUAL(0, w.gw->traffic().parallelRounds);
}

static void test_parallel_rounds_play_two_games_at_once_and_the_same_schedule() {
    World w(5, parallel(5, 4, 6));
    w.run(500);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntilEnded(2000000));
    TEST_ASSERT_TRUE(w.rec.completed);
    TEST_ASSERT_EQUAL(2, w.rec.maxActive);                   // two games really overlapped
    TEST_ASSERT_EQUAL(2, w.gw->traffic().maxGamesAtOnce);
    TEST_ASSERT_EQUAL(5, w.gw->traffic().parallelRounds);    // every prelim round had two pairs
    TEST_ASSERT_EQUAL(14, w.rec.nMatches);                   // same 10 prelim + 4 playoff matches as one at a time
    int met[100] = {}, perRound[6] = {};
    for (int i = 0; i < 10; i++) {
        TEST_ASSERT_EQUAL(0, w.rec.matches[i].stage);
        met[pairKey(w.rec.matches[i].a, w.rec.matches[i].b)]++;
        perRound[w.rec.matches[i].round]++;
    }
    for (int a = 0; a < 5; a++)
        for (int b = a + 1; b < 5; b++) TEST_ASSERT_EQUAL(1, met[a * 10 + b]);
    for (int r = 1; r <= 5; r++) TEST_ASSERT_EQUAL(2, perRound[r]);
    TEST_ASSERT_EQUAL(10 * 4 + 4 * 6, w.rec.games);          // no game lost or played twice
    TEST_ASSERT_EQUAL(w.rec.games, w.gw->traffic().games);
    TEST_ASSERT_EQUAL(0, w.rec.illegal);
    TEST_ASSERT_EQUAL(0, w.rec.withdrawn);
    TEST_ASSERT_EQUAL(0, w.gw->traffic().forfeits);
    TEST_ASSERT_TRUE(w.gw->traffic().sends > 0);
}

static void test_parallel_points_and_ranks_add_up() {
    World w(5, parallel(5, 4, 6));
    w.run(500);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntilEnded(2000000));
    int pts = 0, games = 0, seen[6] = {};
    for (int i = 0; i < 5; i++) {
        const tttgw::Node& n = w.gw->node(i);
        TEST_ASSERT_EQUAL(n.games, n.wins + n.draws + n.losses);
        TEST_ASSERT_EQUAL(n.points, 2 * n.wins + n.draws);
        pts += n.points;
        games += n.games;
        seen[n.rank]++;
    }
    for (int r = 1; r <= 5; r++) TEST_ASSERT_EQUAL(1, seen[r]);
    TEST_ASSERT_EQUAL(w.rec.games * 2, games);
    TEST_ASSERT_EQUAL(w.rec.games * 2, pts);
}

static void test_parallel_four_nodes_play_in_play_mode_together() {
    World w(5, parallel(5, 30, 30));
    w.run(500);
    w.gw->startTournament(w.now);
    int playing = 0, training = 0;
    for (int i = 0; i < 400 && w.rec.maxActive < 2; i++) w.step();
    for (int k = 0; k < 5; k++) (w.node[k]->mode() == Mode::Play ? playing : training)++;
    TEST_ASSERT_EQUAL(4, playing);    // two pairs on court
    TEST_ASSERT_EQUAL(1, training);   // the player who rests keeps training
    TEST_ASSERT_TRUE(w.runUntilEnded(20000000));
    TEST_ASSERT_TRUE(w.rec.completed);
}

static void test_parallel_with_three_players_uses_one_lane() {
    World w(3, parallel(3, 4, 6));
    w.run(500);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntilEnded(2000000));
    TEST_ASSERT_TRUE(w.rec.completed);
    TEST_ASSERT_EQUAL(1, w.rec.maxActive);   // a round has one pair: nothing to run beside it
    TEST_ASSERT_EQUAL(3 + 2, w.rec.nMatches);
}

// One lane loses a player; the other lane's match carries on and the tournament finishes.
static void test_parallel_a_silent_node_does_not_stop_the_other_lane() {
    World w(5, parallel(5, 6, 6));
    w.run(500);
    w.gw->startTournament(w.now);
    w.run(30);
    int victimSlot = w.gw->slotOfSeat(0, 0);
    int victim = -1;
    for (int i = 0; i < 5; i++) if (w.radio[i].self == w.gw->node(victimSlot).mac) victim = i;
    w.radio[victim].deaf = true;
    TEST_ASSERT_TRUE(w.runUntilEnded(20000000));
    TEST_ASSERT_TRUE(w.rec.completed);
    TEST_ASSERT_EQUAL(1, w.rec.withdrawn);
    TEST_ASSERT_EQUAL(victimSlot, w.rec.withdrawnSlot);
    int seen[6] = {};
    for (int i = 0; i < 5; i++) seen[w.gw->node(i).rank]++;
    for (int r = 1; r <= 5; r++) TEST_ASSERT_EQUAL(1, seen[r]);
    TEST_ASSERT_TRUE(w.gw->traffic().forfeits > 0);
}

static void test_parallel_time_limit_ends_cleanly() {
    Settings s = parallel(5, 100, 100);
    s.timeLimitMs = 3000;
    World w(5, s);
    w.run(500);
    w.gw->startTournament(w.now);
    TEST_ASSERT_TRUE(w.runUntilEnded(2000000));
    TEST_ASSERT_FALSE(w.rec.completed);
    for (int i = 0; i < 5; i++) TEST_ASSERT_TRUE(w.node[i]->mode() == Mode::Train);
}

// The screen's view follows a whole tournament: standings in the prelims, then the bracket.
static void test_the_screen_view_follows_a_tournament() {
    World w(5, small(5, 4, 4));
    w.run(100);
    gwui::View v;
    tttgw::fillView(*w.gw, v);
    TEST_ASSERT_EQUAL(gwui::View::kLobby, v.screen);
    TEST_ASSERT_EQUAL(5, v.nRows);
    TEST_ASSERT_TRUE(w.gw->startTournament(w.now));
    bool prelim = false, quarter = false, final_ = false;
    for (int i = 0; i < 200000 && w.rec.ended == 0; i++) {
        w.step();
        tttgw::fillView(*w.gw, v);
        if (v.screen == gwui::View::kPrelim) {
            prelim = true;
            TEST_ASSERT_EQUAL(5, v.nRows);
            TEST_ASSERT_TRUE(v.resting[0]);
            TEST_ASSERT_EQUAL(4, v.games);
        }
        if (v.screen == gwui::View::kPlayoff) {
            TEST_ASSERT_EQUAL(8, v.treeSize);
            quarter = quarter || strcmp(v.title, "QUARTERFINAL") == 0;
            final_ = final_ || strcmp(v.title, "FINAL") == 0;
        }
    }
    TEST_ASSERT_TRUE(prelim && quarter && final_);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_five_nodes_join_and_a_sixth_is_refused);
    RUN_TEST(test_a_five_player_tournament_runs_prelims_then_playoffs);
    RUN_TEST(test_points_ranks_and_summaries_add_up);
    RUN_TEST(test_the_champion_has_rank_one_and_won_the_final);
    RUN_TEST(test_nodes_off_court_keep_training);
    RUN_TEST(test_power_mode_only_with_more_than_two_players);
    RUN_TEST(test_three_and_four_players);
    RUN_TEST(test_prelims_only);
    RUN_TEST(test_a_node_that_goes_silent_is_withdrawn_and_the_rest_carry_on);
    RUN_TEST(test_the_time_limit_stops_a_big_tournament_without_places);
    RUN_TEST(test_the_tick_starts_a_big_tournament);
    RUN_TEST(test_sequential_is_still_one_game_at_a_time);
    RUN_TEST(test_parallel_rounds_play_two_games_at_once_and_the_same_schedule);
    RUN_TEST(test_parallel_points_and_ranks_add_up);
    RUN_TEST(test_parallel_four_nodes_play_in_play_mode_together);
    RUN_TEST(test_parallel_with_three_players_uses_one_lane);
    RUN_TEST(test_parallel_a_silent_node_does_not_stop_the_other_lane);
    RUN_TEST(test_parallel_time_limit_ends_cleanly);
    RUN_TEST(test_the_screen_view_follows_a_tournament);
    return UNITY_END();
}
