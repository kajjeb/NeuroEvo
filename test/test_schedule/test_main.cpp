// The prelim rounds and the playoff bracket (lib/TttGateway/src/Schedule.h): pure logic, no radio.
#include <Schedule.h>
#include <unity.h>

using namespace tttgw;

void setUp() {}
void tearDown() {}

// Every pair meets exactly once, nobody plays twice in a round, and with an odd count everyone rests once.
static void check_round_robin(int n) {
    int met[kMaxPlayers][kMaxPlayers] = {};
    int rests[kMaxPlayers] = {};
    for (int r = 0; r < roundCount(n); r++) {
        Round rd = roundOf(n, r);
        TEST_ASSERT_EQUAL(n / 2, rd.count);
        bool busy[kMaxPlayers] = {};
        for (int i = 0; i < rd.count; i++) {
            Pair p = rd.pairs[i];
            TEST_ASSERT_TRUE(p.a < p.b && p.b < n);
            TEST_ASSERT_FALSE(busy[p.a] || busy[p.b]);
            busy[p.a] = busy[p.b] = true;
            met[p.a][p.b]++;
        }
        if (n % 2) {
            TEST_ASSERT_TRUE(rd.bye >= 0 && rd.bye < n);
            TEST_ASSERT_FALSE(busy[rd.bye]);
            rests[rd.bye]++;
        } else {
            TEST_ASSERT_EQUAL(-1, rd.bye);
        }
    }
    for (int a = 0; a < n; a++) {
        if (n % 2) TEST_ASSERT_EQUAL(1, rests[a]);
        for (int b = a + 1; b < n; b++) TEST_ASSERT_EQUAL(1, met[a][b]);
    }
}

void test_round_robin_for_every_size() {
    for (int n = 2; n <= kMaxPlayers; n++) check_round_robin(n);
}

void test_five_players_follow_the_picture() {
    // Team 1..5 = players 0..4: R1 3v4 2v5 bye 1; R2 1v5 2v3 bye 4; R3 1v4 3v5 bye 2; R4 1v3 2v4 bye 5; R5 1v2 4v5 bye 3.
    TEST_ASSERT_EQUAL(5, roundCount(5));
    Round r1 = roundOf(5, 0);
    TEST_ASSERT_EQUAL(0, r1.bye);
    TEST_ASSERT_EQUAL(2, r1.pairs[0].a);
    TEST_ASSERT_EQUAL(3, r1.pairs[0].b);
    TEST_ASSERT_EQUAL(1, r1.pairs[1].a);
    TEST_ASSERT_EQUAL(4, r1.pairs[1].b);
    TEST_ASSERT_EQUAL(1, roundOf(5, 2).bye);   // round 3: team 2 rests
    TEST_ASSERT_EQUAL(2, roundOf(5, 4).bye);   // round 5: team 3 rests
}

static void play_all(Bracket& b, int seedOrderWins[], int n, int matchesExpected) {
    // The lower seed number (better seed) always wins.
    (void)seedOrderWins; (void)n;
    int played = 0;
    Pair p;
    while (b.next(p)) {
        b.report(p.a);
        played++;
        TEST_ASSERT_TRUE(played <= 8);
    }
    TEST_ASSERT_EQUAL(matchesExpected, played);
}

void test_bracket_for_five_players() {
    Bracket b;
    b.start(5);
    Pair p;
    TEST_ASSERT_TRUE(b.next(p));   // quarterfinal: 4th v 5th (seeds 3 v 4)
    TEST_ASSERT_EQUAL(3, p.a);
    TEST_ASSERT_EQUAL(4, p.b);
    b.report(4);                   // the 5th seed wins
    TEST_ASSERT_TRUE(b.next(p));   // semifinal: 1st v the winner
    TEST_ASSERT_EQUAL(0, p.a);
    TEST_ASSERT_EQUAL(4, p.b);
    b.report(0);
    TEST_ASSERT_TRUE(b.next(p));   // semifinal: 2nd v 3rd
    TEST_ASSERT_EQUAL(1, p.a);
    TEST_ASSERT_EQUAL(2, p.b);
    b.report(2);
    TEST_ASSERT_TRUE(b.next(p));   // final
    TEST_ASSERT_EQUAL(0, p.a);
    TEST_ASSERT_EQUAL(2, p.b);
    b.report(2);
    TEST_ASSERT_FALSE(b.next(p));
    TEST_ASSERT_TRUE(b.finished());
    TEST_ASSERT_EQUAL(2, b.champion());
    TEST_ASSERT_EQUAL(3, b.lostInRound(0));   // lost the final (round 3)
    TEST_ASSERT_EQUAL(2, b.lostInRound(1));   // lost a semifinal
    TEST_ASSERT_EQUAL(2, b.lostInRound(4));
    TEST_ASSERT_EQUAL(1, b.lostInRound(3));   // out in the quarterfinal
}

void test_bracket_sizes() {
    int dummy[1] = {0};
    Bracket b;
    b.start(3); play_all(b, dummy, 3, 2); TEST_ASSERT_EQUAL(0, b.champion());   // 2v3, then 1 v winner
    b.start(4); play_all(b, dummy, 4, 3); TEST_ASSERT_EQUAL(0, b.champion());
    b.start(5); play_all(b, dummy, 5, 4); TEST_ASSERT_EQUAL(0, b.champion());
    Pair p;
    b.start(4);
    TEST_ASSERT_TRUE(b.next(p));   // 1 v 4 first
    TEST_ASSERT_EQUAL(0, p.a);
    TEST_ASSERT_EQUAL(3, p.b);
    b.start(3);
    TEST_ASSERT_TRUE(b.next(p));   // seed 1 has a bye; 2 v 3
    TEST_ASSERT_EQUAL(1, p.a);
    TEST_ASSERT_EQUAL(2, p.b);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_round_robin_for_every_size);
    RUN_TEST(test_five_players_follow_the_picture);
    RUN_TEST(test_bracket_for_five_players);
    RUN_TEST(test_bracket_sizes);
    return UNITY_END();
}
