// Tournament file builder: JSON shape, tallies, Base64, UTC time. PC only.
#include <string>

#include <TournamentReport.h>
#include <unity.h>

using namespace ttreport;

void setUp() {}
void tearDown() {}

static Recorder make() {
    Recorder r;
    Player a, b;
    strcpy(a.id, "1b88"); strcpy(a.name, "Vegeta"); a.generation = 1000; strcpy(a.fw, "1.5.6"); a.vary = 20;
    strcpy(b.id, "1024"); strcpy(b.name, "Goku");
    r.begin(7, "1.7.0", a, b);
    return r;
}

static bool has(const std::string& s, const char* t) { return s.find(t) != std::string::npos; }

void test_tallies_and_winner() {
    Recorder r = make();
    uint8_t m[] = {4, 0, 1, 7, 8};
    r.addGame(0, m, 5, 0, false);    // Vegeta wins as X
    r.addGame(1, m, 5, 0, true);     // Vegeta wins, Goku forfeited
    r.addGame(0, m, 5, -1, false);   // draw
    TEST_ASSERT_EQUAL(3, r.gamesPlayed());
    TEST_ASSERT_EQUAL(2, r.won(0));
    TEST_ASSERT_EQUAL(2, r.lost(1));
    TEST_ASSERT_EQUAL(1, r.drawn());
    TEST_ASSERT_EQUAL(1, r.missed(1));
    TEST_ASSERT_EQUAL(0, r.winner());
}

void test_tie_has_no_winner() {
    Recorder r = make();
    uint8_t m[] = {4};
    r.addGame(0, m, 1, 0, false);
    r.addGame(1, m, 1, 1, false);
    TEST_ASSERT_EQUAL(-1, r.winner());
    std::string j;
    r.build("a", "b", j);
    TEST_ASSERT_TRUE(has(j, "\"winner\":null,\"reports\""));
    TEST_ASSERT_TRUE(has(j, "finished level"));
}

void test_json_shape_matches_format() {
    Recorder r = make();
    uint8_t m[] = {4, 2, 5, 3, 0, 8, 1, 7, 6};
    r.addGame(0, m, 9, -1, false);
    std::string j;
    r.build("2026-12-11T19:00:00Z", "", j);
    TEST_ASSERT_TRUE(has(j, "{\"format\":1,\"firmware\":\"1.7.0\",\"tournament\":7,\"start\":\"2026-12-11T19:00:00Z\",\"end\":null"));
    TEST_ASSERT_TRUE(has(j, "{\"id\":\"1b88\",\"name\":\"Vegeta\",\"fw\":\"1.5.6\",\"generation\":1000,\"vary\":20}"));
    TEST_ASSERT_TRUE(has(j, "\"fw\":null,\"generation\":null,\"vary\":null"));   // Goku: nothing reported   // Goku: unknown, not 0
    TEST_ASSERT_TRUE(has(j, "{\"round\":1,\"x\":\"1b88\",\"o\":\"1024\",\"moves\":[4,2,5,3,0,8,1,7,6],\"winner\":null}"));
    TEST_ASSERT_TRUE(has(j, "\"standings\":[{\"id\":\"1b88\",\"won\":0,\"drawn\":1,\"lost\":0,\"missed\":0}"));
    TEST_ASSERT_EQUAL('}', j.back());
}

void test_only_first_games_kept_but_all_counted() {
    Recorder r = make();
    uint8_t m[] = {4, 0, 1, 7, 8};
    for (int i = 0; i < 1000; i++) r.addGame(i & 1, m, 5, 1 - (i & 1), false);
    std::string j;
    r.build("", "", j);
    TEST_ASSERT_EQUAL(500, r.won(0));
    TEST_ASSERT_TRUE(j.size() < 6000);   // not 75 KB
    TEST_ASSERT_TRUE(has(j, "\"gameCount\":1000"));
    TEST_ASSERT_TRUE(has(j, "Only the first 20 games"));
    size_t n = 0, pos = 0;
    while ((pos = j.find("\"round\"", pos)) != std::string::npos) { n++; pos++; }
    TEST_ASSERT_EQUAL(kMaxGames, n);
}

void test_names_are_escaped() {
    Recorder r;
    Player a, b;
    strcpy(a.id, "aaaa"); strcpy(a.name, "Ba\"d\\");
    strcpy(b.id, "bbbb"); strcpy(b.name, "ok");
    r.begin(1, "1", a, b);
    std::string j;
    r.build("", "", j);
    TEST_ASSERT_TRUE(has(j, "\"name\":\"Ba\\\"d\\\\\""));
}

void test_base64() {
    std::string o;
    base64((const uint8_t*)"Man", 3, o);
    TEST_ASSERT_EQUAL_STRING("TWFu", o.c_str());
    o.clear(); base64((const uint8_t*)"Ma", 2, o);
    TEST_ASSERT_EQUAL_STRING("TWE=", o.c_str());
    o.clear(); base64((const uint8_t*)"M", 1, o);
    TEST_ASSERT_EQUAL_STRING("TQ==", o.c_str());
    o.clear(); base64((const uint8_t*)"", 0, o);
    TEST_ASSERT_EQUAL_STRING("", o.c_str());
}

void test_time() {
    char s[21], p[32];
    isoTime(0, s);
    TEST_ASSERT_EQUAL_STRING("1970-01-01T00:00:00Z", s);
    isoTime(1796929200, s);   // 2026-12-10T19:00:00Z
    TEST_ASSERT_EQUAL_STRING("2026-12-10T19:00:00Z", s);
    filePath(1796929200, false, p);
    TEST_ASSERT_EQUAL_STRING("data/2026/12/10/19.json", p);
    isoTime(1709210096, s);   // leap day 2024-02-29T12:34:56Z
    TEST_ASSERT_EQUAL_STRING("2024-02-29T12:34:56Z", s);
    filePath(1709210096, true, p);
    TEST_ASSERT_EQUAL_STRING("data/2024/02/29/1234.json", p);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_tallies_and_winner);
    RUN_TEST(test_tie_has_no_winner);
    RUN_TEST(test_json_shape_matches_format);
    RUN_TEST(test_only_first_games_kept_but_all_counted);
    RUN_TEST(test_names_are_escaped);
    RUN_TEST(test_base64);
    RUN_TEST(test_time);
    return UNITY_END();
}
