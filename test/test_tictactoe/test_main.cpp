// Tic-Tac-Toe on the engine: rules, solver, opponents, exact fitness, curriculum.
#include <stdio.h>
#include <string.h>

#include <NeuroEvo.h>
#include <TicTacToe.h>
#include <unity.h>

using neuroevo::Rng;

static ttt::Context ctx;   // 59 KB: static, as on the device

void setUp() { ctx.phase = 1; }
void tearDown() {}

static void test_status() {
    int8_t row[9] = {1, 1, 1, -1, -1, 0, 0, 0, 0};
    int8_t diag[9] = {-1, 1, 1, 0, -1, 1, 0, 0, -1};
    int8_t draw[9] = {1, -1, 1, 1, -1, -1, -1, 1, 1};
    int8_t open[9] = {1, 0, 0, 0, -1, 0, 0, 0, 0};
    TEST_ASSERT_EQUAL(ttt::kXWins, ttt::status(row));
    TEST_ASSERT_EQUAL(ttt::kOWins, ttt::status(diag));
    TEST_ASSERT_EQUAL(ttt::kDraw, ttt::status(draw));
    TEST_ASSERT_EQUAL(ttt::kPlaying, ttt::status(open));
}

static void test_solver_values() {
    int8_t empty[9] = {0};
    TEST_ASSERT_EQUAL_INT8(0, ctx.solved[ttt::boardCode(empty)]);   // perfect play draws
    // X in a corner, O on an edge: X (to move) wins with perfect play.
    int8_t b[9] = {1, -1, 0, 0, 0, 0, 0, 0, 0};
    TEST_ASSERT_EQUAL_INT8(1, ctx.solved[ttt::boardCode(b)]);
    // O to move must block at 2 or lose.
    int8_t threat[9] = {1, 1, 0, 0, -1, 0, 0, 0, 0};
    Rng r(1);
    for (int i = 0; i < 20; i++) TEST_ASSERT_EQUAL_INT8(2, ttt::perfectPickMove(ctx, threat, -1, r));
}

static void test_heuristic_wins_then_blocks() {
    Rng r(2);
    int8_t canWin[9] = {-1, -1, 0, 1, 1, 0, 0, 0, 0};   // X to move: win at 5 beats blocking at 2
    TEST_ASSERT_EQUAL_INT8(5, ttt::heuristicPickMove(canWin, 1, r));
    int8_t mustBlock[9] = {-1, -1, 0, 1, 0, 0, 0, 0, 1};
    TEST_ASSERT_EQUAL_INT8(2, ttt::heuristicPickMove(mustBlock, 1, r));
}

static void test_net_never_picks_an_occupied_square() {
    Rng r(4);
    ttt::Genome g;
    ttt::Net::randomize(g, r);
    for (int game = 0; game < 200; game++) {
        int8_t b[9] = {0};
        int player = 1;
        while (ttt::status(b) == ttt::kPlaying) {
            int8_t mv = ttt::netPickMove(g, b, player, r);
            TEST_ASSERT_TRUE(mv >= 0 && mv < 9);
            TEST_ASSERT_EQUAL_INT8(0, b[mv]);
            b[mv] = player;
            player = -player;
        }
    }
}

static void test_scores_are_in_range() {
    Rng r(5);
    for (int k = 0; k < 20; k++) {
        ttt::Genome g;
        ttt::Net::randomize(g, r);
        int d = ttt::defenceScore(g, ctx), a = ttt::randomScore(g, ctx);
        TEST_ASSERT_TRUE(d >= 0 && d <= ttt::kDefenceScale);
        TEST_ASSERT_TRUE(a >= 0 && a <= 1000);
        TEST_ASSERT_EQUAL_INT32(d, ttt::fitness(g, &ctx));
        ctx.phase = 2;
        TEST_ASSERT_EQUAL_INT32(d + a, ttt::fitness(g, &ctx));
        ctx.phase = 1;
    }
}

// The exact numbers must agree with plain sampled games (the cross-check from the handoff).
static void test_exact_scores_match_sampled_games() {
    Rng r(6);
    ttt::Evo evo(ttt::fitness, &ctx, r, ttt::randomInit);
    evo.init();
    for (int i = 0; i < 40; i++) evo.step();   // a partly trained net is a better check than a random one
    const ttt::Genome& g = evo.champion();
    int defence = ttt::defenceScore(g, ctx), attack = ttt::randomScore(g, ctx);

    const int games = 20000;   // per side
    long lost = 0, points = 0;
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < games; i++) {
            if (ttt::playGame(g, side == 0, ttt::kPerfect, ctx, r) < 0) lost++;
            points += 500 + 500 * ttt::playGame(g, side == 0, ttt::kRandom, ctx, r);
        }
    }
    int sampledDefence = ttt::kDefenceScale - (int)(lost * ttt::kDefenceScale / (2 * games));
    int sampledAttack = (int)(points / (2 * games));
    char msg[96];
    snprintf(msg, sizeof msg, "defence exact %d sampled %d, attack exact %d sampled %d", defence, sampledDefence,
             attack, sampledAttack);
    TEST_MESSAGE(msg);
    TEST_ASSERT_INT_WITHIN_MESSAGE(150, defence, sampledDefence, msg);   // about 4 standard errors
    TEST_ASSERT_INT_WITHIN_MESSAGE(15, attack, sampledAttack, msg);
}

struct FakeFitness {
    static int32_t low(const ttt::Genome&, void*) { return 100; }
    static int32_t high(const ttt::Genome&, void*) { return ttt::kPhase2Threshold; }
};

static void test_phase_two_starts_after_a_stall() {
    Rng r(8);
    ttt::Evo evo(FakeFitness::low, &ctx, r, ttt::randomInit);   // flat and low: never improves
    evo.init();
    for (uint32_t i = 0; i + 1 < ttt::kPhase2StallGens; i++) evo.step();
    TEST_ASSERT_FALSE(ttt::maybeAdvancePhase(evo, ctx));
    evo.step();
    TEST_ASSERT_TRUE(ttt::maybeAdvancePhase(evo, ctx));
    TEST_ASSERT_EQUAL(2, ctx.phase);
    TEST_ASSERT_EQUAL_UINT32(0, evo.generationsSinceImprovement());   // tracking restarts in phase 2
    TEST_ASSERT_FALSE(ttt::maybeAdvancePhase(evo, ctx));              // only once
}

static void test_phase_two_starts_at_the_threshold() {
    Rng r(9);
    ttt::Evo evo(FakeFitness::high, &ctx, r, ttt::randomInit);
    evo.init();
    TEST_ASSERT_TRUE(ttt::maybeAdvancePhase(evo, ctx));
    TEST_ASSERT_EQUAL(2, ctx.phase);
}

static void test_short_training_run_learns_defence() {
    Rng r(3);
    ttt::Evo evo(ttt::fitness, &ctx, r, ttt::randomInit);
    evo.init();
    int start = evo.champion().fitness;
    for (int i = 0; i < 300; i++) {
        evo.step();
        ttt::maybeAdvancePhase(evo, ctx);
    }
    char msg[64];
    snprintf(msg, sizeof msg, "defence %d -> %d after 300 generations", start, evo.champion().fitness);
    TEST_MESSAGE(msg);
    TEST_ASSERT_TRUE_MESSAGE(evo.champion().fitness > start + 1000, msg);
}

// The profile key on the Cardputer relies on this count.
static void test_fitness_counts_net_evaluations() {
    neuroevo::Rng r(5);
    ttt::Genome g;
    ttt::Net::randomize(g, r);
    uint32_t before = ctx.netEvals;
    ttt::fitness(g, &ctx);
    TEST_ASSERT_GREATER_THAN_UINT32(0, ctx.netEvals - before);
}

// Two-core training gives each core its own Context copy. Scoring with two
// copies, alternating, must give the same run as one Context.
static ttt::Context ctxB;
static void twoContextBatch(ttt::Genome* c, int n, void*) {
    ctxB.phase = ctx.phase;
    for (int i = n - 1; i >= 0; i--) c[i].fitness = ttt::fitness(c[i], (i & 1) ? &ctxB : &ctx);
}

static void test_two_contexts_give_the_same_run() {
    memcpy(&ctxB, &ctx, sizeof ctx);
    ctx.phase = 2;   // phase 2 uses the DP scratch, the part that must not be shared
    neuroevo::Rng r1(21), r2(21);
    ttt::Evo plain(ttt::fitness, &ctx, r1, ttt::randomInit), batched(ttt::fitness, &ctx, r2, ttt::randomInit);
    batched.setBatchScorer(twoContextBatch);
    plain.init();
    batched.init();
    for (int gen = 0; gen < 15; gen++) {
        plain.step();
        batched.step();
    }
    for (int i = 0; i < ttt::kMu; i++) {
        TEST_ASSERT_EQUAL_INT32(plain.parent(i).fitness, batched.parent(i).fitness);
        TEST_ASSERT_EQUAL_MEMORY(plain.parent(i).w, batched.parent(i).w, ttt::Net::kParams);
    }
}

// Ranked moves: every empty cell once, best score first, and the top of the
// list is exactly the set the network's own picker chooses from.
static void test_ranked_moves_agree_with_the_picker() {
    Rng rng(21);
    ttt::Genome g;
    ttt::Net::randomize(g, rng);
    for (int t = 0; t < 300; t++) {
        int8_t b[9] = {0};
        int pieces = rng.range(0, 8);
        for (int k = 0, side = 1; k < pieces; k++, side = -side) b[ttt::randomPickMove(b, rng)] = side;
        int player = pieces % 2 == 0 ? 1 : -1;
        int8_t mv[9], tied[9];
        int32_t score[9];
        int n = ttt::netRankedMoves(g, b, player, mv, score);
        TEST_ASSERT_EQUAL(9 - pieces, n);
        for (int k = 0; k < n; k++) {
            TEST_ASSERT_EQUAL_INT8(0, b[mv[k]]);
            if (k > 0) TEST_ASSERT_TRUE(score[k - 1] >= score[k]);
        }
        int nt = ttt::netTiedMoves(g, b, player, tied);
        for (int k = 0; k < nt; k++) TEST_ASSERT_EQUAL_INT8(tied[k], mv[k]);   // both in cell order
        if (nt < n) TEST_ASSERT_TRUE(score[nt] < score[0]);
    }
}

// --- Rival model and score (step 1e) ---

static void test_rival_counts_fade_and_make_room() {
    static ttt::Rival r;
    r.clear();
    TEST_ASSERT_NULL(r.find(5));
    r.add(5, 4);
    r.add(5, 4);
    r.add(5, 0);
    const ttt::Rival::Slot* s = r.find(5);
    TEST_ASSERT_NOT_NULL(s);
    TEST_ASSERT_EQUAL(2, s->count[4]);
    TEST_ASSERT_EQUAL(3, s->total());
    // seen more than kFadeAbove times: the counts are halved, the habit stays
    for (int i = 0; i < ttt::Rival::kFadeAbove; i++) r.add(5, 4);
    TEST_ASSERT_TRUE(r.find(5)->total() <= ttt::Rival::kFadeAbove);
    TEST_ASSERT_TRUE(r.find(5)->count[4] > r.find(5)->count[0]);
    // full: the least-seen position makes room, the well-known one stays
    for (int k = 0; k < ttt::Rival::kSlots; k++) r.add(100 + k, 1);
    TEST_ASSERT_EQUAL(ttt::Rival::kSlots, r.used);
    TEST_ASSERT_NOT_NULL(r.find(5));
    TEST_ASSERT_NULL(r.find(100));
}

static void test_rival_score_with_an_empty_model_is_the_score_against_perfect_play() {
    static ttt::Rival r;
    r.clear();
    ctx.rival = &r;
    neuroevo::Rng rng(21);
    ttt::Genome g;
    for (int i = 0; i < 5; i++) {
        ttt::randomInit(g, rng, &ctx);
        int s = ttt::rivalScore(g, ctx);
        TEST_ASSERT_TRUE(s >= 0 && s <= 500);   // a perfect player is never beaten
    }
    ctx.rival = nullptr;
}

// A rival that, as O, always answers a corner opening with the edge next to
// it: a known losing mistake. The rival score joins the phase 2 fitness only
// when a model is set, and training against it does not lower the score.
static void test_rival_score_rewards_punishing_a_habit() {
    static ttt::Rival r;
    r.clear();
    int8_t b[9] = {1, 0, 0, 0, 0, 0, 0, 0, 0};   // X in a corner, O (the rival) to move
    for (int i = 0; i < 5; i++) r.add(ttt::boardCode(b), 1);   // ...answers with the edge next to it
    ctx.rival = &r;
    ctx.phase = 2;
    neuroevo::Rng rng(3);
    ttt::Genome g;
    ttt::randomInit(g, rng, &ctx);
    int32_t without = ttt::defenceScore(g, ctx) + ttt::randomScore(g, ctx);
    TEST_ASSERT_EQUAL(without + ttt::rivalScore(g, ctx), ttt::fitness(g, &ctx));
    ctx.rival = nullptr;   // no model: phase 2 fitness as before step 1e
    TEST_ASSERT_EQUAL(without, ttt::fitness(g, &ctx));
    ctx.phase = 1;

    // A short run: an X that opens in a corner can now win, so the score should not fall.
    ctx.rival = &r;
    ctx.phase = 2;
    neuroevo::Rng erng(9);
    ttt::Evo evo(ttt::fitness, &ctx, erng, ttt::randomInit);
    evo.init();
    int before = ttt::rivalScore(evo.champion(), ctx);
    for (int i = 0; i < 150; i++) evo.step();
    TEST_ASSERT_TRUE(ttt::rivalScore(evo.champion(), ctx) >= before);
    ctx.rival = nullptr;
    ctx.phase = 1;
}

// vary > 0 scores each board once and remembers it (c.dpMemo). Running a score
// twice, on the same Context or on a fresh one, must give the same number,
// and a leftover memo from another score must never leak in.
static void test_remembered_scores_do_not_depend_on_leftovers() {
    Rng r(21);
    static ttt::Context fresh;
    ttt::setup(fresh);
    for (int k = 0; k < 5; k++) {
        ttt::Genome g;
        ttt::Net::randomize(g, r);
        ctx.vary = fresh.vary = 25;
        ctx.phase = fresh.phase = 2;
        int first = ttt::fitness(g, &ctx);
        ttt::randomScore(g, ctx);   // dirties the memo with another score
        TEST_ASSERT_EQUAL_INT32(first, ttt::fitness(g, &ctx));
        TEST_ASSERT_EQUAL_INT32(first, ttt::fitness(g, &fresh));
        ctx.vary = fresh.vary = 0;
        ctx.phase = fresh.phase = 1;
    }
}

// The random-opponent (attack) score always looks at the best moves only,
// and hands c.vary back unchanged.
static void test_random_score_ignores_vary_and_restores_it() {
    Rng r(22);
    ttt::Genome g;
    ttt::Net::randomize(g, r);
    ctx.vary = 0;
    int best = ttt::randomScore(g, ctx);
    ctx.vary = 30;
    TEST_ASSERT_EQUAL_INT32(best, ttt::randomScore(g, ctx));
    TEST_ASSERT_EQUAL_UINT8(30, ctx.vary);
    ctx.vary = 0;
}

int main() {
    ttt::setup(ctx);
    UNITY_BEGIN();
    RUN_TEST(test_status);
    RUN_TEST(test_solver_values);
    RUN_TEST(test_heuristic_wins_then_blocks);
    RUN_TEST(test_net_never_picks_an_occupied_square);
    RUN_TEST(test_scores_are_in_range);
    RUN_TEST(test_exact_scores_match_sampled_games);
    RUN_TEST(test_phase_two_starts_after_a_stall);
    RUN_TEST(test_phase_two_starts_at_the_threshold);
    RUN_TEST(test_short_training_run_learns_defence);
    RUN_TEST(test_fitness_counts_net_evaluations);
    RUN_TEST(test_two_contexts_give_the_same_run);
    RUN_TEST(test_ranked_moves_agree_with_the_picker);
    RUN_TEST(test_rival_counts_fade_and_make_room);
    RUN_TEST(test_rival_score_with_an_empty_model_is_the_score_against_perfect_play);
    RUN_TEST(test_rival_score_rewards_punishing_a_habit);
    RUN_TEST(test_remembered_scores_do_not_depend_on_leftovers);
    RUN_TEST(test_random_score_ignores_vary_and_restores_it);
    return UNITY_END();
}
