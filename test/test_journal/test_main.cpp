// Winner's interview: facts decide the words, never random invention. PC only.
#include <string>

#include <Journal.h>
#include <TournamentReport.h>
#include <unity.h>

using namespace ttjournal;

void setUp() {}
void tearDown() {}

static Facts base() {
    Facts f;
    f.name = "Vegeta"; f.rival = "Goku";
    f.games = 1000; f.won = 400; f.drawn = 300; f.lost = 300;
    f.streak = 1; f.opening = 4; f.quickestWin = 5; f.seed = 7;
    return f;
}
static bool has(const std::string& s, const char* t) { return s.find(t) != std::string::npos; }

void test_tone_follows_streak_and_margin() {
    Facts f = base();
    TEST_ASSERT_EQUAL((int)Tone::Calm, (int)toneFor(f));
    f.streak = 3;
    TEST_ASSERT_EQUAL((int)Tone::Boastful, (int)toneFor(f));
    f = base(); f.won = 700; f.lost = 100; f.drawn = 200;
    TEST_ASSERT_EQUAL((int)Tone::Boastful, (int)toneFor(f));
    f = base(); f.won = 330; f.lost = 320; f.drawn = 350;   // 1 point apart
    TEST_ASSERT_EQUAL((int)Tone::Humble, (int)toneFor(f));
}

void test_facts_line_is_exact() {
    char en[300], fr[300];
    TEST_ASSERT_TRUE(writeInterview(base(), en, sizeof en, fr, sizeof fr));
    TEST_ASSERT_TRUE(has(en, "400 wins, 300 draws and 300 losses in 1000 games."));
    TEST_ASSERT_TRUE(has(en, "open in the centre"));
    TEST_ASSERT_TRUE(has(en, "Quickest win: 5 moves."));
    TEST_ASSERT_TRUE(has(fr, "400 victoires, 300 nuls et 300 défaites en 1000 parties."));
    TEST_ASSERT_TRUE(has(fr, "ouvrir par le centre"));
    TEST_ASSERT_FALSE(has(en, "in a row"));   // no streak, no streak claim
}

void test_streak_and_rival_name_appear() {
    Facts f = base(); f.streak = 4;
    char en[300], fr[300];
    TEST_ASSERT_TRUE(writeInterview(f, en, sizeof en, fr, sizeof fr));
    TEST_ASSERT_TRUE(has(en, "4 tournaments in a row"));
    TEST_ASSERT_TRUE(has(fr, "4 tournois d'affilée"));
    // every opener of every tone names the rival
    for (uint16_t seed = 0; seed < 9; seed++) {
        f.seed = seed;
        writeInterview(f, en, sizeof en, fr, sizeof fr);
        TEST_ASSERT_TRUE(has(en, "Goku"));
        TEST_ASSERT_TRUE(has(fr, "Goku"));
    }
}

void test_no_interview_for_tie_or_loss() {
    char en[300], fr[300];
    Facts f = base(); f.won = 300;
    TEST_ASSERT_FALSE(writeInterview(f, en, sizeof en, fr, sizeof fr));
    f.won = 200;
    TEST_ASSERT_FALSE(writeInterview(f, en, sizeof en, fr, sizeof fr));
}

void test_small_buffer_is_safe() {
    char en[20], fr[20];
    TEST_ASSERT_TRUE(writeInterview(base(), en, sizeof en, fr, sizeof fr));
    TEST_ASSERT_EQUAL(19, strlen(en));   // cut, still terminated
}

void test_streaks_count_and_reset() {
    Streaks s;
    TEST_ASSERT_EQUAL(1, s.update("1b88", true));
    TEST_ASSERT_EQUAL(2, s.update("1b88", true));
    TEST_ASSERT_EQUAL(0, s.update("1024", false));
    TEST_ASSERT_EQUAL(0, s.update("1b88", false));
    TEST_ASSERT_EQUAL(1, s.update("1b88", true));
}

void test_report_rows_in_file() {
    ttreport::Player a, b;
    strcpy(a.id, "1b88"); strcpy(a.name, "Vegeta");
    strcpy(b.id, "1024"); strcpy(b.name, "Goku");
    ttreport::Recorder r;
    r.begin(7, "1.7.9", a, b);
    uint8_t quick[] = {4, 0, 3, 1, 5};    // X wins in 5 moves
    uint8_t slow[] = {0, 1, 2, 4, 3, 5, 7};
    r.addGame(0, quick, 5, 0, false);     // Vegeta (X) wins fast, opened centre
    r.addGame(1, slow, 7, 0, false);      // Vegeta (O) wins slower
    r.addGame(0, quick, 5, -1, false);
    r.setStreaks(2, 0);
    std::string j;
    r.build("2026-12-16T19:00:00Z", "2026-12-16T19:10:00Z", j);
    TEST_ASSERT_TRUE(has(j, "\"reports\":[{\"id\":\"1b88\",\"mood\":null,\"streak\":2,\"text\":{\"en\":\"Phew") ||
                     has(j, "\"reports\":[{\"id\":\"1b88\",\"mood\":null,\"streak\":2,\"text\":{\"en\":"));
    TEST_ASSERT_TRUE(has(j, "{\"id\":\"1024\",\"mood\":null,\"streak\":0,\"text\":null}"));
    TEST_ASSERT_TRUE(has(j, "Quickest win: 5 moves."));
    TEST_ASSERT_TRUE(has(j, "2 tournaments in a row"));
}

void test_tie_has_no_interview_in_file() {
    ttreport::Player a, b;
    strcpy(a.id, "1b88"); strcpy(a.name, "V");
    strcpy(b.id, "1024"); strcpy(b.name, "G");
    ttreport::Recorder r;
    r.begin(1, "1.7.9", a, b);
    uint8_t m[] = {4, 0, 1, 7, 8};
    r.addGame(0, m, 5, 0, false);
    r.addGame(0, m, 5, 1, false);
    std::string j;
    r.build("", "", j);
    TEST_ASSERT_TRUE(has(j, "\"reports\":[{\"id\":\"1b88\",\"mood\":null,\"streak\":0,\"text\":null},{\"id\":\"1024\",\"mood\":null,\"streak\":0,\"text\":null}]"));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_tone_follows_streak_and_margin);
    RUN_TEST(test_facts_line_is_exact);
    RUN_TEST(test_streak_and_rival_name_appear);
    RUN_TEST(test_no_interview_for_tie_or_loss);
    RUN_TEST(test_small_buffer_is_safe);
    RUN_TEST(test_streaks_count_and_reset);
    RUN_TEST(test_report_rows_in_file);
    RUN_TEST(test_tie_has_no_interview_in_file);
    return UNITY_END();
}
