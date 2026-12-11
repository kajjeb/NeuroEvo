// Player node trainer tests: training, saving and resuming the champion,
// move picking and status scores. No radio, no flash (in-memory storage).
#include <stdio.h>
#include <string.h>

#include <MemoryStorage.h>
#include <TttNode.h>
#include <unity.h>

using tttnode::NodeTrainer;

void setUp() {}
void tearDown() {}

// The trainer holds about 60 KB, so tests allocate it instead of using the stack.
struct Fixture {
    neuroevo::MemoryStorage storage;
    NodeTrainer* t;
    explicit Fixture(uint32_t seed = 7) : t(new NodeTrainer(storage, seed)) {}
    ~Fixture() { delete t; }
};

static void test_a_new_node_starts_from_scratch() {
    Fixture f;
    TEST_ASSERT_FALSE(f.t->begin());
    TEST_ASSERT_EQUAL(1, f.t->phase());
    TEST_ASSERT_EQUAL_UINT32(0, f.t->generations());
}

static void test_training_improves_and_autosaves_at_most_every_interval() {
    Fixture f;
    f.t->begin();
    int32_t before = f.t->champion().fitness;
    uint32_t now = 0;
    for (int i = 0; i < 30; i++) f.t->step(now += 10);   // 300 ms: too soon for an automatic save
    TEST_ASSERT_TRUE(f.t->champion().fitness > before);
    TEST_ASSERT_EQUAL_UINT32(30, f.t->generations());
    TEST_ASSERT_EQUAL_UINT32(0, f.t->saves());
    TEST_ASSERT_TRUE(f.t->unsaved());
    // keep stepping past the save interval until an improvement comes, which saves it
    for (int i = 0; i < 200 && f.t->unsaved(); i++) f.t->step(now += tttnode::kSaveMinIntervalMs);
    TEST_ASSERT_EQUAL_UINT32(1, f.t->saves());
}

static void test_a_rebooted_node_resumes_its_champion() {
    Fixture f;
    f.t->begin();
    for (int i = 0; i < 20; i++) f.t->step(i);
    f.t->save(100);
    NodeTrainer* again = new NodeTrainer(f.storage, 99);   // reboot: new object, same flash
    TEST_ASSERT_TRUE(again->begin());
    TEST_ASSERT_EQUAL_INT8_ARRAY(f.t->champion().w, again->champion().w, ttt::Net::kParams);
    TEST_ASSERT_EQUAL_UINT32(20, again->generations());
    TEST_ASSERT_EQUAL(f.t->champion().fitness, again->champion().fitness);
    delete again;
}

static void test_reset_forgets_the_champion() {
    Fixture f;
    f.t->begin();
    for (int i = 0; i < 5; i++) f.t->step(i);
    f.t->save(10);
    f.t->reset();
    TEST_ASSERT_EQUAL_UINT32(0, f.t->generations());
    NodeTrainer* again = new NodeTrainer(f.storage, 3);
    TEST_ASSERT_FALSE(again->begin());
    delete again;
}

static void test_picks_are_always_empty_cells() {
    Fixture f;
    f.t->begin();
    neuroevo::Rng rng(5);
    for (int game = 0; game < 200; game++) {
        int8_t b[9] = {0};
        int8_t side = 1;
        while (ttt::status(b) == ttt::kPlaying) {
            int cell = side == 1 ? f.t->pick(b, side) : ttt::randomPickMove(b, rng);
            TEST_ASSERT_TRUE(cell >= 0 && cell < 9);
            TEST_ASSERT_EQUAL_INT8(0, b[cell]);
            b[cell] = side;
            side = -side;
        }
    }
}

static void test_status_scores_follow_the_champion() {
    Fixture f;
    f.t->begin();
    tttlink::NodeLink::Training t = f.t->training(123);
    TEST_ASSERT_EQUAL(1, t.phase);
    TEST_ASSERT_EQUAL_UINT16(0, t.randomScore);   // spec: 0 in phase 1
    TEST_ASSERT_EQUAL_UINT16(123, t.freeHeapKb);
    // phase 1 fitness is the defence score itself
    TEST_ASSERT_EQUAL(f.t->champion().fitness, t.defence);
    uint32_t now = 0;
    while (!f.t->step(now += 10)) {}
    t = f.t->training(0);
    TEST_ASSERT_EQUAL(f.t->champion().fitness, t.defence);
    TEST_ASSERT_EQUAL_UINT32(f.t->generations(), t.generation);
}

// Plays random positions and counts how often the pick is not one of the
// champion's best moves (when another move exists).
static int countSecondChoices(NodeTrainer& t, int positions) {
    neuroevo::Rng rng(8);
    int seconds = 0;
    for (int p = 0; p < positions;) {
        int8_t b[9] = {0};
        int pieces = rng.range(0, 7);
        for (int k = 0, side = 1; k < pieces; k++, side = -side) b[ttt::randomPickMove(b, rng)] = side;
        if (ttt::status(b) != ttt::kPlaying) continue;
        int8_t you = pieces % 2 == 0 ? 1 : -1;
        int8_t tied[9];
        int nt = ttt::netTiedMoves(t.champion(), b, you, tied);
        if (nt == 9 - pieces) continue;   // every move ties: no second choice exists
        int cell = t.pick(b, you);
        TEST_ASSERT_EQUAL_INT8(0, b[cell]);
        bool best = false;
        for (int k = 0; k < nt; k++) best |= tied[k] == cell;
        seconds += !best;
        p++;
    }
    return seconds;
}

static void test_variety_zero_always_plays_the_best_move() {
    Fixture f;
    f.t->begin();
    f.t->setVariety(0);
    TEST_ASSERT_EQUAL(0, countSecondChoices(*f.t, 500));
    TEST_ASSERT_EQUAL_UINT32(0, f.t->secondChoices());
}

static void test_variety_sets_the_share_of_second_choices() {
    Fixture f;
    f.t->begin();
    f.t->setVariety(100);
    TEST_ASSERT_EQUAL(500, countSecondChoices(*f.t, 500));
    f.t->setVariety(tttnode::kDefaultVariety);
    int seconds = countSecondChoices(*f.t, 2000);
    TEST_ASSERT_INT_WITHIN(120, 2000 * tttnode::kDefaultVariety / 100, seconds);   // 20% of 2000 = 400
}

// --- GameRecorder: the opponent's moves, worked out from the boards sent ---

static void test_recorder_finds_each_opponent_move_when_the_node_plays_x() {
    tttnode::GameRecorder r;
    tttnode::OpponentMove m;
    int8_t b[9] = {0};
    TEST_ASSERT_FALSE(r.seen(b, 1, false, m));   // empty board: nothing played yet
    b[4] = 1;
    r.played(b, 4, 1);
    b[0] = -1;                                   // opponent takes a corner
    TEST_ASSERT_TRUE(r.seen(b, 1, false, m));
    TEST_ASSERT_EQUAL_UINT8(0, m.cell);
    TEST_ASSERT_EQUAL_INT8(1, m.before[4]);
    TEST_ASSERT_EQUAL_INT8(0, m.before[0]);
}

static void test_recorder_sees_the_first_move_when_the_node_plays_o() {
    tttnode::GameRecorder r;
    tttnode::OpponentMove m;
    int8_t b[9] = {0};
    b[8] = 1;
    TEST_ASSERT_TRUE(r.seen(b, -1, false, m));
    TEST_ASSERT_EQUAL_UINT8(8, m.cell);
    for (int i = 0; i < 9; i++) TEST_ASSERT_EQUAL_INT8(0, m.before[i]);
}

static void test_recorder_takes_the_winning_move_from_the_end_notice() {
    tttnode::GameRecorder r;
    tttnode::OpponentMove m;
    int8_t b[9] = {1, 1, 0, -1, -1, 0, 0, 0, 0};   // node is O, X to move and wins at 2
    r.played(b, 5, -1);                             // node blocks... the wrong row
    b[5] = -1;
    int8_t end[9];
    memcpy(end, b, 9);
    end[2] = 1;
    TEST_ASSERT_TRUE(r.seen(end, -1, true, m));
    TEST_ASSERT_EQUAL_UINT8(2, m.cell);
    TEST_ASSERT_EQUAL_INT8(-1, m.before[5]);
    // the next game starts afresh, even with the same side
    int8_t fresh[9] = {0, 0, 0, 0, 1, 0, 0, 0, 0};
    TEST_ASSERT_TRUE(r.seen(fresh, -1, false, m));
    TEST_ASSERT_EQUAL_UINT8(4, m.cell);
}

static void test_recorder_ignores_a_board_that_does_not_follow_on() {
    tttnode::GameRecorder r;
    tttnode::OpponentMove m;
    int8_t b[9] = {0};
    b[4] = 1;
    r.played(b, 4, 1);
    int8_t jump[9] = {1, 0, 0, 0, 1, 0, -1, -1, 0};   // two opponent moves: one board was missed
    jump[0] = 1;
    TEST_ASSERT_FALSE(r.seen(jump, 1, false, m));
    // ...but it follows on from the board it just saw
    jump[8] = -1;
    TEST_ASSERT_TRUE(r.seen(jump, 1, false, m));
    TEST_ASSERT_EQUAL_UINT8(8, m.cell);
    // the node's own end-of-game notice after its own winning move: no opponent move
    int8_t mine[9];
    memcpy(mine, jump, 9);
    r.played(mine, 2, 1);
    mine[2] = 1;
    TEST_ASSERT_FALSE(r.seen(mine, 1, true, m));
}

// --- Learning the rival's habits (step 1e) ---

// Plays games against a random player through pick() and gameOver(), as the
// radio would deliver them.
static void playRandomGames(NodeTrainer& t, int games, uint32_t seed) {
    neuroevo::Rng rng(seed);
    for (int g = 0; g < games; g++) {
        int8_t b[9] = {0};
        int8_t me = g % 2 == 0 ? 1 : -1, side = 1;
        while (ttt::status(b) == ttt::kPlaying) {
            int cell = side == me ? t.pick(b, me) : ttt::randomPickMove(b, rng);
            b[cell] = side;
            side = -side;
        }
        t.gameOver(b, me);
    }
}

static void test_games_fill_the_rival_model() {
    Fixture f;
    f.t->begin();
    TEST_ASSERT_EQUAL(0, f.t->rival().used);
    TEST_ASSERT_EQUAL_UINT16(0, f.t->rivalScore());
    playRandomGames(*f.t, 10, 4);
    TEST_ASSERT_TRUE(f.t->rival().used > 5);
    TEST_ASSERT_TRUE(f.t->rivalMovesSeen() >= 20);   // at least 2 opponent moves per game
    TEST_ASSERT_TRUE(f.t->rivalScore() > 0);
}

static void test_the_rival_model_survives_a_reboot_and_reset_forgets_it() {
    Fixture f;
    f.t->begin();
    playRandomGames(*f.t, 10, 5);
    f.t->step(1);
    f.t->save(2);
    f.t->saveRival();
    NodeTrainer* again = new NodeTrainer(f.storage, 6);
    again->begin();
    TEST_ASSERT_EQUAL(f.t->rival().used, again->rival().used);
    TEST_ASSERT_EQUAL_MEMORY(&f.t->rival(), &again->rival(), sizeof(ttt::Rival));
    again->reset();
    TEST_ASSERT_EQUAL(0, again->rival().used);
    delete again;
    NodeTrainer* fresh = new NodeTrainer(f.storage, 7);
    fresh->begin();
    TEST_ASSERT_EQUAL(0, fresh->rival().used);
    delete fresh;
}

static void test_a_damaged_rival_record_is_ignored() {
    Fixture f;
    f.t->begin();
    playRandomGames(*f.t, 5, 6);
    f.t->saveRival();
    (*f.storage.raw(tttnode::kRivalKey))[20] ^= 0x5A;
    NodeTrainer* again = new NodeTrainer(f.storage, 6);
    again->begin();
    TEST_ASSERT_EQUAL(0, again->rival().used);
    delete again;
}

static void test_the_rival_model_is_saved_only_when_asked_and_changed() {
    Fixture f;
    f.t->begin();
    uint32_t before = f.t->saves();
    f.t->saveRival();   // nothing seen yet: no write
    TEST_ASSERT_EQUAL_UINT32(before, f.t->saves());
    playRandomGames(*f.t, 3, 7);
    f.t->saveRival();
    TEST_ASSERT_EQUAL_UINT32(before + 1, f.t->saves());
    f.t->saveRival();   // unchanged since: no second write
    TEST_ASSERT_EQUAL_UINT32(before + 1, f.t->saves());
}

// Scoring as the node plays (ttt::Context::vary): the exact scores match
// games actually played through pick() with the same variety.
static void test_scores_as_played_match_sampled_games() {
    Fixture f;
    f.t->begin();
    for (int i = 0; i < 40; i++) f.t->step(i);   // a partly trained net
    f.t->setVariety(30);
    static ttt::Context c;
    ttt::setup(c);
    c.vary = 30;
    int defence = ttt::defenceScore(f.t->champion(), c), attack = ttt::randomScore(f.t->champion(), c);
    c.vary = 0;
    int bestOnly = ttt::defenceScore(f.t->champion(), c);

    neuroevo::Rng rng(12);
    const int games = 20000;   // per side
    long lost = 0, points = 0;
    for (int side = 0; side < 2; side++) {
        int8_t me = side == 0 ? 1 : -1;
        for (int i = 0; i < games; i++) {
            for (int opp = 0; opp < 2; opp++) {   // 0 perfect, 1 random
                int8_t b[9] = {0};
                int8_t turn = 1;
                while (ttt::status(b) == ttt::kPlaying) {
                    int cell = turn == me ? f.t->pick(b, me)
                                          : opp == 0 ? ttt::perfectPickMove(c, b, turn, rng) : ttt::randomPickMove(b, rng);
                    b[cell] = turn;
                    turn = -turn;
                }
                ttt::Status st = ttt::status(b);
                int result = st == ttt::kDraw ? 0 : ((st == ttt::kXWins) == (me == 1) ? 1 : -1);
                if (opp == 0) lost += result < 0;
                else points += 500 + 500 * result;
            }
        }
    }
    int sampledDefence = ttt::kDefenceScale - (int)(lost * ttt::kDefenceScale / (2 * games));
    int sampledAttack = (int)(points / (2 * games));
    char msg[120];
    snprintf(msg, sizeof msg, "defence exact %d sampled %d (best moves only %d), attack exact %d sampled %d", defence,
             sampledDefence, bestOnly, attack, sampledAttack);
    TEST_MESSAGE(msg);
    TEST_ASSERT_INT_WITHIN_MESSAGE(150, defence, sampledDefence, msg);
    TEST_ASSERT_INT_WITHIN_MESSAGE(15, attack, sampledAttack, msg);
}

// Two-core training scores children on a second Context (src/node/main.cpp).
// Here the "second core" is the same thread, taking every other child: the run
// must match the one-core run exactly, also in phase 2 with the rival model.
static ttt::Context* secondCtx = nullptr;
static void scoreAlternating(ttt::Genome* children, int count, void* user) {
    NodeTrainer* t = static_cast<NodeTrainer*>(user);
    ttt::syncScoring(t->context(), *secondCtx);
    for (int i = 0; i < count; i++)
        children[i].fitness = ttt::fitness(children[i], i % 2 ? secondCtx : &t->context());
}

static void test_two_context_scoring_gives_the_same_run_as_one() {
    Fixture one, two;
    one.t->begin();
    two.t->begin();
    for (Fixture* f : {&one, &two}) {
        playRandomGames(*f->t, 4, 9);   // some rival moves, so phase 2 scores the rival too
        f->t->setVariety(20);
        f->t->setScoreAsPlayed(true);
    }
    secondCtx = new ttt::Context;
    ttt::setup(*secondCtx);
    two.t->evo().setBatchScorer(scoreAlternating, two.t);
    ttt::Context& c1 = one.t->context();
    ttt::Context& c2 = two.t->context();
    c1.phase = c2.phase = 2;   // start straight in phase 2: that is where vary and the rival count
    for (int i = 0; i < 40; i++) {
        one.t->step(i * 1000);
        two.t->step(i * 1000);
    }
    TEST_ASSERT_EQUAL_INT32(one.t->champion().fitness, two.t->champion().fitness);
    TEST_ASSERT_EQUAL_MEMORY(&one.t->champion(), &two.t->champion(), sizeof(ttt::Genome));
    delete secondCtx;
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_a_new_node_starts_from_scratch);
    RUN_TEST(test_two_context_scoring_gives_the_same_run_as_one);
    RUN_TEST(test_training_improves_and_autosaves_at_most_every_interval);
    RUN_TEST(test_a_rebooted_node_resumes_its_champion);
    RUN_TEST(test_reset_forgets_the_champion);
    RUN_TEST(test_picks_are_always_empty_cells);
    RUN_TEST(test_status_scores_follow_the_champion);
    RUN_TEST(test_variety_zero_always_plays_the_best_move);
    RUN_TEST(test_variety_sets_the_share_of_second_choices);
    RUN_TEST(test_recorder_finds_each_opponent_move_when_the_node_plays_x);
    RUN_TEST(test_recorder_sees_the_first_move_when_the_node_plays_o);
    RUN_TEST(test_recorder_takes_the_winning_move_from_the_end_notice);
    RUN_TEST(test_recorder_ignores_a_board_that_does_not_follow_on);
    RUN_TEST(test_games_fill_the_rival_model);
    RUN_TEST(test_the_rival_model_survives_a_reboot_and_reset_forgets_it);
    RUN_TEST(test_a_damaged_rival_record_is_ignored);
    RUN_TEST(test_the_rival_model_is_saved_only_when_asked_and_changed);
    RUN_TEST(test_scores_as_played_match_sampled_games);
    return UNITY_END();
}
