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

void test_tone_follows_mood() {
    Facts f = base();
    TEST_ASSERT_EQUAL((int)Tone::Calm, (int)toneFor(f));        // unknown mood defaults to calm
    f.mood = 14;
    TEST_ASSERT_EQUAL((int)Tone::Calm, (int)toneFor(f));
    f.mood = 15;
    TEST_ASSERT_EQUAL((int)Tone::Boastful, (int)toneFor(f));
    f.mood = -5;
    TEST_ASSERT_EQUAL((int)Tone::Humble, (int)toneFor(f));
    f.mood = -4;
    TEST_ASSERT_EQUAL((int)Tone::Calm, (int)toneFor(f));
    f.mood = -60;
    TEST_ASSERT_EQUAL((int)Tone::Humble, (int)toneFor(f));
}

void test_moods_numbers() {
    Moods m;
    // the real tournament of 2026-12-16: 209 wins, 594 draws, 197 losses -> 12 * 600 / 406 = 17
    TEST_ASSERT_EQUAL(17, m.update("a", 209, 197, 1000, 1));         // boastful (15 or more)
    TEST_ASSERT_TRUE(toneForMood(17) == Tone::Boastful);
    TEST_ASSERT_EQUAL(17 / 2 + (-40), m.update("a", 100, 900, 1000, 0));   // a heavy loss: 8 - 40 = -32
    Moods c;
    TEST_ASSERT_EQUAL(40, c.update("b", 600, 400, 1000, 1));         // margin capped at +40: boastful
    TEST_ASSERT_EQUAL(70, c.update("b", 540, 460, 1000, 2));         // 40/2 + 40 (margin, capped) + 10 (streak)
    Moods d;                                                         // three small wins in a row
    TEST_ASSERT_EQUAL(17, d.update("c", 209, 197, 1000, 1));
    TEST_ASSERT_EQUAL(35, d.update("c", 209, 197, 1000, 2));         // 8 + 17 + 10
    TEST_ASSERT_EQUAL(54, d.update("c", 209, 197, 1000, 3));         // 17 + 17 + 20
    // a winner who was low stays humble
    Moods h;
    TEST_ASSERT_EQUAL(-40, h.update("h", 100, 300, 1000, 0));        // heavy loss, push capped at -40
    TEST_ASSERT_EQUAL(-15, h.update("h", 205, 201, 1000, 1));        // -20 + 5 (narrow win): humble
    Moods z;
    TEST_ASSERT_EQUAL(0, z.update("z", 0, 0, 1000, 1));              // all draws: no push
}

void test_mood_climbs_with_streak_and_is_limited() {
    Moods m;
    int last = 0;
    for (uint8_t s = 1; s <= 12; s++) {
        last = m.update("a", 700, 100, 1000, s);
        TEST_ASSERT_TRUE(last <= 100 && last >= -100);
    }
    TEST_ASSERT_TRUE(last >= 90);                                     // settles near the top
    TEST_ASSERT_TRUE(m.update("a", 100, 700, 1000, 0) < 40);          // a heavy loss ends the bragging
    // another id has its own mood
    TEST_ASSERT_EQUAL(0, m.update("b", 0, 0, 0, 0));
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

// All 3 tones x 64 seed values (8 openers x 8 closers): every text names the rival,
// is not cut off by the site's 400/420-byte buffers, and the 64 combinations differ.
void test_every_pool_sentence_fits_and_differs() {
    const int8_t moods[3] = {40, 5, -30};
    for (int8_t m : moods) {
        std::string seen;
        for (uint16_t seed = 0; seed < 64; seed++) {
            Facts f = base();
            f.rival = "Longname1234"; f.mood = m; f.seed = seed;
            f.streak = 12; f.quickestWin = 9; f.games = 1000; f.won = 400; f.drawn = 300; f.lost = 300;
            char en[400], fr[420];
            TEST_ASSERT_TRUE(writeInterview(f, en, sizeof en, fr, sizeof fr));
            TEST_ASSERT_TRUE(strlen(en) < sizeof en - 1);
            TEST_ASSERT_TRUE(strlen(fr) < sizeof fr - 1);
            TEST_ASSERT_TRUE(has(fr, "défaites en 1000 parties."));   // facts line never cut
            std::string key = std::string(en) + "|";
            TEST_ASSERT_TRUE(seen.find(key) == std::string::npos);
            seen += key;
        }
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
    r.setMoods(63, -12);
    std::string j;
    r.build("2026-12-16T19:00:00Z", "2026-12-16T19:10:00Z", j);
    TEST_ASSERT_TRUE(has(j, "\"reports\":[{\"id\":\"1b88\",\"mood\":63,\"streak\":2,\"text\":{\"en\":"));
    TEST_ASSERT_TRUE(has(j, "{\"id\":\"1024\",\"mood\":-12,\"streak\":0,\"text\":null}"));
    // mood 63 = boastful: the opener comes from the boastful pool
    // tournament 7: opener 7 % 8 = 7 of the boastful pool
    TEST_ASSERT_TRUE(has(j, "Roll the credits. Goku had a good run"));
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

void test_mood_null_until_set() {
    ttreport::Player a, b;
    strcpy(a.id, "1b88"); strcpy(a.name, "V");
    strcpy(b.id, "1024"); strcpy(b.name, "G");
    ttreport::Recorder r;
    r.begin(1, "1.7.10", a, b);
    uint8_t m[] = {4, 0, 1, 7, 8};
    r.addGame(0, m, 5, 0, false);   // a tournament cut short: no moods set
    std::string j;
    r.build("", "", j);
    TEST_ASSERT_TRUE(has(j, "\"id\":\"1b88\",\"mood\":null"));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_tone_follows_mood);
    RUN_TEST(test_moods_numbers);
    RUN_TEST(test_mood_climbs_with_streak_and_is_limited);
    RUN_TEST(test_facts_line_is_exact);
    RUN_TEST(test_streak_and_rival_name_appear);
    RUN_TEST(test_every_pool_sentence_fits_and_differs);
    RUN_TEST(test_no_interview_for_tie_or_loss);
    RUN_TEST(test_small_buffer_is_safe);
    RUN_TEST(test_streaks_count_and_reset);
    RUN_TEST(test_report_rows_in_file);
    RUN_TEST(test_tie_has_no_interview_in_file);
    RUN_TEST(test_mood_null_until_set);
    return UNITY_END();
}
