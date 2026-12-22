// The Tournament of Power result file (lib/TournamentReport/src/PowerReport.h): tallies, JSON shape. PC only.
#include <string>

#include <PowerReport.h>
#include <unity.h>

using namespace ttreport;

void setUp() {}
void tearDown() {}

static bool has(const std::string& s, const char* t) { return s.find(t) != std::string::npos; }

// A small checker that the text is one well-formed JSON value (objects, arrays, strings, numbers, words).
struct Json {
    const char* p;
    bool ok = true;
    void ws() { while (*p == ' ' || *p == '\n') p++; }
    void value() {
        ws();
        if (*p == '{') {
            p++; ws();
            if (*p == '}') { p++; return; }
            for (;;) { ws(); string(); ws(); if (*p++ != ':') { ok = false; return; } value(); ws(); if (*p == ',') { p++; continue; } if (*p++ != '}') ok = false; return; }
        } else if (*p == '[') {
            p++; ws();
            if (*p == ']') { p++; return; }
            for (;;) { value(); ws(); if (*p == ',') { p++; continue; } if (*p++ != ']') ok = false; return; }
        } else if (*p == '"') {
            string();
        } else if (!strncmp(p, "true", 4)) p += 4;
        else if (!strncmp(p, "false", 5)) p += 5;
        else if (!strncmp(p, "null", 4)) p += 4;
        else if (*p == '-' || (*p >= '0' && *p <= '9')) { while (*p == '-' || (*p >= '0' && *p <= '9') || *p == '.') p++; }
        else ok = false;
    }
    void string() {
        if (*p != '"') { ok = false; return; }
        p++;
        while (*p && *p != '"') { if (*p == '\\') p++; p++; }
        if (*p != '"') { ok = false; return; }
        p++;
    }
};
static bool wellFormed(const std::string& s) {
    Json j{s.c_str()};
    j.value();
    j.ws();
    return j.ok && *j.p == 0;
}

static void addPlayers(PowerRecorder& r) {
    static const char* ids[5] = {"1b88", "1024", "1434", "6374", "0a0a"};
    static const char* names[5] = {"vegeta", "goku", "krillin", "piccolo", "gohan"};
    for (int i = 0; i < 5; i++) {
        Player p;
        strcpy(p.id, ids[i]);
        strcpy(p.name, names[i]);
        p.generation = 1000 + i;
        if (i == 0) { strcpy(p.fw, "1.5.6"); p.vary = 20; }
        r.addPlayer(i, p);
    }
}

// Two prelim matches (3 v 4 and 2 v 5 in the picture's numbering) and one playoff match, small and fixed.
static PowerRecorder make() {
    PowerRecorder r;
    r.begin(12, "1.8.0");
    addPlayers(r);
    uint8_t m[] = {4, 0, 1, 7, 8};
    r.matchStarted(0, 1, 2, 3, 3);
    r.addGame(2, 3, m, 5, 2, false);    // slot 2 wins as X
    r.addGame(3, 2, m, 5, -1, false);   // draw
    r.addGame(2, 3, m, 5, 3, true);     // slot 3 wins, slot 2 forfeited
    r.matchEnded(-1);
    r.matchStarted(1, 0, 0, 3, 2);
    r.addGame(0, 3, m, 5, 0, false);
    r.addGame(3, 0, m, 5, 0, false);
    r.matchEnded(0);
    return r;
}

void test_tallies() {
    PowerRecorder r = make();
    TEST_ASSERT_EQUAL(5, r.gamesPlayed());
    TEST_ASSERT_EQUAL(1, r.won(2));
    TEST_ASSERT_EQUAL(1, r.lost(2));
    TEST_ASSERT_EQUAL(1, r.won(3));
    TEST_ASSERT_EQUAL(3, r.lost(3));   // one prelim loss and the two playoff games
    TEST_ASSERT_EQUAL(r.gamesPlayed() * 2, r.gamesOf(0) + r.gamesOf(1) + r.gamesOf(2) + r.gamesOf(3) + r.gamesOf(4));
    TEST_ASSERT_EQUAL(2, r.won(0));
    TEST_ASSERT_EQUAL(5, r.players());
    TEST_ASSERT_EQUAL(-1, r.champion());   // no places yet
}

// Gateway parallelMatches: games of two matches arrive mixed; each must land in its own match.
void test_two_matches_at_once_keep_their_own_points_and_games() {
    PowerRecorder r;
    r.begin(13, "1.9.0");
    addPlayers(r);
    uint8_t m[] = {4, 0, 1, 7, 8};
    r.matchStarted(0, 1, 2, 3, 2);   // lane 0
    r.matchStarted(0, 1, 1, 4, 2);   // lane 1, started right after
    r.addGame(2, 3, m, 5, 2, false);     // lane 0: slot 2 wins
    r.addGame(1, 4, m, 5, -1, false);    // lane 1: draw
    r.addGame(3, 2, m, 5, 3, false);     // lane 0: slot 3 wins
    r.addGame(4, 1, m, 5, 4, false);     // lane 1: slot 4 wins
    r.matchEnded(2, 3, -1);
    r.matchEnded(1, 4, -1);
    TEST_ASSERT_EQUAL(4, r.gamesPlayed());
    std::string j;
    r.build("2026-12-16T18:00:00Z", "2026-12-16T18:10:00Z", j);
    TEST_ASSERT_TRUE(wellFormed(j));
    // lane 0's match: 2 points each; lane 1's match: slot 1 one point, slot 4 three points
    TEST_ASSERT_TRUE(has(j, "\"games\":2,\"pointsA\":2,\"pointsB\":2"));
    TEST_ASSERT_TRUE(has(j, "\"games\":2,\"pointsA\":1,\"pointsB\":3"));
}

void test_json_is_well_formed_and_has_the_new_fields() {
    PowerRecorder r = make();
    r.setPlace(0, 1, false); r.setPlace(3, 2, false); r.setPlace(1, 3, false); r.setPlace(2, 4, false); r.setPlace(4, 5, true);
    r.setStreak(0, 2);
    r.setMood(0, 20);
    std::string j;
    r.build("2026-12-16T18:00:00Z", "2026-12-16T18:10:00Z", j);
    TEST_ASSERT_TRUE(wellFormed(j));
    TEST_ASSERT_TRUE(has(j, "\"format\":1"));
    TEST_ASSERT_TRUE(has(j, "\"kind\":\"bracket\""));
    TEST_ASSERT_TRUE(has(j, "\"gameCount\":5"));
    TEST_ASSERT_TRUE(has(j, "\"matches\":[{\"n\":1,\"stage\":\"prelim\",\"round\":1,\"a\":\"1434\",\"b\":\"6374\",\"games\":3,"));
    TEST_ASSERT_TRUE(has(j, "\"stage\":\"playoff\",\"round\":null"));
    TEST_ASSERT_TRUE(has(j, "\"winner\":\"1b88\",\"reports\""));          // the champion
    TEST_ASSERT_TRUE(has(j, "\"withdrawn\":true"));
    TEST_ASSERT_TRUE(has(j, "stopped answering and was withdrawn"));
    TEST_ASSERT_TRUE(has(j, "\"streak\":2"));
    TEST_ASSERT_TRUE(has(j, "\"mood\":20"));
    TEST_ASSERT_TRUE(has(j, "beating goku in the final") || has(j, "beating piccolo in the final"));
    // standings in place order: the champion first
    size_t a = j.find("\"standings\":[{\"id\":\"1b88\",\"rank\":1");
    TEST_ASSERT_TRUE(a != std::string::npos);
}

void test_only_the_champion_gets_an_interview() {
    PowerRecorder r = make();
    r.setPlace(0, 1, false); r.setPlace(3, 2, false); r.setPlace(1, 3, false); r.setPlace(2, 4, false); r.setPlace(4, 5, false);
    std::string j;
    r.build("", "", j);
    TEST_ASSERT_TRUE(wellFormed(j));
    TEST_ASSERT_TRUE(has(j, "\"start\":null,\"end\":null"));
    int texts = 0;
    for (size_t pos = 0; (pos = j.find("\"text\":{\"en\":", pos)) != std::string::npos; pos++) texts++;
    TEST_ASSERT_EQUAL(1, texts);
    TEST_ASSERT_TRUE(has(j, "\"id\":\"1024\",\"mood\":null,\"streak\":0,\"text\":null"));
}

void test_a_tournament_cut_short_has_no_places_and_no_winner() {
    PowerRecorder r = make();
    std::string j;
    r.build("a", "b", j);
    TEST_ASSERT_TRUE(wellFormed(j));
    TEST_ASSERT_TRUE(has(j, "\"winner\":null,\"reports\""));
    TEST_ASSERT_TRUE(has(j, "\"rank\":null"));
    TEST_ASSERT_TRUE(has(j, "cut short"));
}

void test_games_are_capped_per_match() {
    PowerRecorder r;
    r.begin(1, "1.8.0");
    addPlayers(r);
    uint8_t m[] = {4, 0, 1, 7, 8};
    r.matchStarted(0, 1, 0, 1, 100);
    for (int i = 0; i < 100; i++) r.addGame(i % 2, 1 - i % 2, m, 5, -1, false);
    r.matchEnded(-1);
    std::string j;
    r.build("a", "b", j);
    int stored = 0;
    for (size_t pos = 0; (pos = j.find("\"moves\":[", pos)) != std::string::npos; pos++) stored++;
    TEST_ASSERT_EQUAL(kGamesPerMatch, stored);
    TEST_ASSERT_EQUAL(100, r.gamesPlayed());
    TEST_ASSERT_TRUE(has(j, "\"games\":100,\"pointsA\":100,\"pointsB\":100"));
    TEST_ASSERT_TRUE(wellFormed(j));
}

void test_a_full_five_player_file_stays_small() {
    PowerRecorder r;
    r.begin(1, "1.8.0");
    addPlayers(r);
    uint8_t m[] = {4, 0, 1, 7, 8};
    for (int k = 0; k < 14; k++) {
        r.matchStarted(k < 10 ? 0 : 1, k < 10 ? k / 2 + 1 : 0, k % 5, (k + 1) % 5, 100);
        for (int i = 0; i < 100; i++) r.addGame(k % 5, (k + 1) % 5, m, 5, -1, false);
        r.matchEnded(-1);
    }
    for (int i = 0; i < 5; i++) r.setPlace(i, i + 1, false);
    std::string j;
    r.build("2026-12-16T18:00:00Z", "2026-12-16T18:10:00Z", j);
    TEST_ASSERT_TRUE(wellFormed(j));
    TEST_ASSERT_TRUE(j.size() < 8000);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_tallies);
    RUN_TEST(test_two_matches_at_once_keep_their_own_points_and_games);
    RUN_TEST(test_json_is_well_formed_and_has_the_new_fields);
    RUN_TEST(test_only_the_champion_gets_an_interview);
    RUN_TEST(test_a_tournament_cut_short_has_no_places_and_no_winner);
    RUN_TEST(test_games_are_capped_per_match);
    RUN_TEST(test_a_full_five_player_file_stays_small);
    return UNITY_END();
}
