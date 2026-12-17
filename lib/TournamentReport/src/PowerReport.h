#pragma once
// The result file of a "Tournament of Power" (step 1h: three to five players, prelim rounds, then
// a playoff bracket). Same site format as TournamentReport.h (format 1, fields added, nothing
// removed, so the page keeps working) with `kind` "bracket": every player, the matches, places.
// Hardware-free: the firmware feeds in matches and games and gets text back.
//
// Players are numbered by the gateway's slot (0 to kMaxPlayers - 1); a slot with no player is
// left out of the file.
//
// Size: the file keeps the first kGamesPerMatch games of each match move by move (the site
// replays those) up to kMaxGames; everything else is counted in the standings and the matches.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include <Journal.h>
#include <TournamentReport.h>

namespace ttreport {

constexpr int kPowerPlayers = 5;     // same as tttgw::kMaxPlayers (this library does not depend on the gateway)
constexpr int kMaxMatches = 16;      // 10 prelim matches and 4 playoff matches for five players
constexpr int kMaxPowerGames = 32;   // games kept move by move
constexpr int kGamesPerMatch = 2;    // of them, at most this many per match

class PowerRecorder {
public:
    void begin(uint16_t tournament, const char* firmware) {
        *this = PowerRecorder();
        tournament_ = tournament;
        snprintf(firmware_, sizeof firmware_, "%s", firmware);
    }
    // Adds a player (slot 0..4). Call for every node that takes part.
    void addPlayer(int slot, const Player& p) {
        p_[slot] = p;
        used_[slot] = true;
    }

    // A match between slots a and b begins. stage 0 = prelims (round counts from 1), 1 = playoffs.
    void matchStarted(int stage, int round, int a, int b, uint16_t games) {
        if (nMatches_ >= kMaxMatches) { cur_ = -1; return; }
        cur_ = nMatches_++;
        Match& m = matches_[cur_];
        m = Match();
        m.stage = (uint8_t)stage;
        m.round = (uint8_t)round;
        m.a = (uint8_t)a;
        m.b = (uint8_t)b;
        m.games = games;
    }
    // winner = the slot that went through (playoffs), or -1.
    void matchEnded(int winner) {
        if (cur_ >= 0) matches_[cur_].winner = (int8_t)winner;
    }
    // The same, for the match between slots a and b: needed when two matches run at the same time
    // (gateway parallelMatches), where "the current match" is not enough.
    void matchEnded(int a, int b, int winner) {
        int i = find(a, b);
        if (i >= 0) matches_[i].winner = (int8_t)winner;
    }

    // One finished game of the current match. slotX/slotO = the players (X moved first);
    // winner = a slot, or -1 for a draw; forfeit = the side to move did not (or could not) play.
    void addGame(int slotX, int slotO, const uint8_t* moves, int n, int winner, bool forfeit) {
        // The match these two players are playing (with one match at a time that is the current one).
        int cur = find(slotX, slotO);
        if (cur >= 0 && matches_[cur].stored < kGamesPerMatch && stored_ < kMaxPowerGames) {
            Game& g = games_[stored_++];
            g.match = (uint8_t)(cur + 1);   // 1-based match number
            g.x = (uint8_t)slotX;
            g.o = (uint8_t)slotO;
            g.n = (uint8_t)(n > 9 ? 9 : n);
            memcpy(g.moves, moves, g.n);
            g.winner = (int8_t)winner;
            matches_[cur].stored++;
        }
        if (n > 0 && moves[0] < 9) opening_[slotX][moves[0]]++;
        if (winner >= 0 && n >= 5 && (quick_[winner] == 0 || n < quick_[winner])) quick_[winner] = (uint8_t)n;
        played_++;
        int loser = winner == slotX ? slotO : slotX;
        Stat& sx = st_[slotX];
        Stat& so = st_[slotO];
        sx.games++;
        so.games++;
        if (winner < 0) {
            sx.drawn++; so.drawn++;
            sx.points += 1; so.points += 1;
            if (cur >= 0) matches_[cur].drawn++;
        } else {
            st_[winner].won++;
            st_[winner].points += 2;
            st_[loser].lost++;
            if (forfeit) st_[loser].missed++;
        }
        if (cur >= 0) {
            // points per side of the match, in the match's own a / b order
            Match& m = matches_[cur];
            m.pointsA += winner < 0 ? 1 : winner == m.a ? 2 : 0;
            m.pointsB += winner < 0 ? 1 : winner == m.b ? 2 : 0;
            m.played++;
        }
    }

    // The gateway's final place for a player (1 = best), and whether it was withdrawn. Not called
    // for a tournament cut short (no places then).
    void setPlace(int slot, int rank, bool withdrawn) {
        st_[slot].rank = (uint8_t)rank;
        st_[slot].withdrawn = withdrawn;
        placed_ = true;
    }
    void setWithdrawn(int slot) { st_[slot].withdrawn = true; }
    void setStreak(int slot, uint8_t s) { streak_[slot] = s; }
    void setMood(int slot, int8_t m) { mood_[slot] = m; moodSet_[slot] = true; }

    uint16_t tournament() const { return tournament_; }
    uint16_t gamesPlayed() const { return played_; }
    int players() const {
        int c = 0;
        for (bool u : used_) c += u;
        return c;
    }
    // The tournament winner's slot: rank 1, or -1 when there are no places.
    int champion() const {
        for (int i = 0; i < kPowerPlayers; i++)
            if (used_[i] && st_[i].rank == 1) return i;
        return -1;
    }
    // The player the champion beat in the final: the other side of the last match.
    int runnerUp() const {
        for (int i = 0; i < kPowerPlayers; i++)
            if (used_[i] && st_[i].rank == 2) return i;
        return -1;
    }
    uint16_t won(int slot) const { return st_[slot].won; }
    uint16_t lost(int slot) const { return st_[slot].lost; }
    uint16_t gamesOf(int slot) const { return st_[slot].games; }

    void build(const char* start, const char* end, std::string& out) const {
        out.clear();
        out += "{\"format\":1,\"firmware\":";
        jsonStr(out, firmware_);
        out += ",\"tournament\":" + std::to_string(tournament_) + ",\"start\":";
        jsonStrOrNull(out, start);
        out += ",\"end\":";
        jsonStrOrNull(out, end);
        out += ",\"kind\":\"bracket\",\"gameCount\":" + std::to_string(played_) + ",\"players\":[";
        bool first = true;
        for (int i = 0; i < kPowerPlayers; i++) {
            if (!used_[i]) continue;
            if (!first) out += ',';
            first = false;
            out += "{\"id\":";
            jsonStr(out, p_[i].id);
            out += ",\"name\":";
            jsonStr(out, p_[i].name);
            out += ",\"fw\":";
            if (p_[i].fw[0]) jsonStr(out, p_[i].fw);
            else out += "null";
            out += ",\"generation\":";
            if (p_[i].generation) out += std::to_string(p_[i].generation);
            else out += "null";
            out += ",\"vary\":";
            if (p_[i].vary >= 0) out += std::to_string(p_[i].vary);
            else out += "null";
            out += "}";
        }
        out += "],\"games\":[";
        for (int i = 0; i < stored_; i++) {
            const Game& g = games_[i];
            if (i) out += ',';
            const Match& m = matches_[g.match - 1];
            out += "{\"round\":" + std::to_string(g.match) + ",\"stage\":\"" + (m.stage ? "playoff" : "prelim") + "\",\"x\":";
            jsonStr(out, p_[g.x].id);
            out += ",\"o\":";
            jsonStr(out, p_[g.o].id);
            out += ",\"moves\":[";
            for (int k = 0; k < g.n; k++) {
                if (k) out += ',';
                out += (char)('0' + g.moves[k]);
            }
            out += "],\"winner\":";
            if (g.winner < 0) out += "null";
            else jsonStr(out, p_[g.winner].id);
            out += '}';
        }
        out += "],\"matches\":[";
        for (int i = 0; i < nMatches_; i++) {
            const Match& m = matches_[i];
            if (i) out += ',';
            out += "{\"n\":" + std::to_string(i + 1) + ",\"stage\":\"" + (m.stage ? "playoff" : "prelim") + "\",\"round\":" +
                   (m.stage ? std::string("null") : std::to_string(m.round)) + ",\"a\":";
            jsonStr(out, p_[m.a].id);
            out += ",\"b\":";
            jsonStr(out, p_[m.b].id);
            out += ",\"games\":" + std::to_string(m.played) + ",\"pointsA\":" + std::to_string(m.pointsA) +
                   ",\"pointsB\":" + std::to_string(m.pointsB) + ",\"winner\":";
            if (m.winner < 0) out += "null";
            else jsonStr(out, p_[m.winner].id);
            out += '}';
        }
        out += "],\"standings\":[";
        int order[kPowerPlayers], n = 0;
        for (int i = 0; i < kPowerPlayers; i++)
            if (used_[i]) order[n++] = i;
        for (int x = 1; x < n; x++)   // best first: by place when there are places, else by points
            for (int y = x; y > 0 && above(order[y], order[y - 1]); y--) { int t = order[y]; order[y] = order[y - 1]; order[y - 1] = t; }
        for (int j = 0; j < n; j++) {
            const Stat& s = st_[order[j]];
            if (j) out += ',';
            out += "{\"id\":";
            jsonStr(out, p_[order[j]].id);
            out += ",\"rank\":";
            if (placed_) out += std::to_string(s.rank);
            else out += "null";
            out += ",\"points\":" + std::to_string(s.points) + ",\"won\":" + std::to_string(s.won) + ",\"drawn\":" +
                   std::to_string(s.drawn) + ",\"lost\":" + std::to_string(s.lost) + ",\"missed\":" + std::to_string(s.missed) +
                   ",\"withdrawn\":" + (s.withdrawn ? "true" : "false") + "}";
        }
        out += "],\"winner\":";
        int champ = champion();
        if (champ < 0) out += "null";
        else jsonStr(out, p_[champ].id);
        out += ",\"reports\":[";
        first = true;
        for (int i = 0; i < kPowerPlayers; i++) {
            if (!used_[i]) continue;
            if (!first) out += ',';
            first = false;
            report(out, i, i == champ);
        }
        out += "],\"story\":";
        story(out, champ);
        out += ",\"notes\":[";
        first = true;
        if (played_ > stored_) {
            out += "\"Only the first " + std::to_string(kGamesPerMatch) + " games of each match are listed move by move; the standings and matches count all " +
                   std::to_string(played_) + ".\"";
            first = false;
        }
        for (int i = 0; i < kPowerPlayers; i++) {
            if (!used_[i] || !st_[i].withdrawn) continue;
            if (!first) out += ',';
            first = false;
            out += "\"";
            out += p_[i].name;
            out += " stopped answering and was withdrawn.\"";
        }
        if (!placed_) {
            if (!first) out += ',';
            out += "\"The tournament was cut short: no places.\"";
        }
        out += "]}";
    }

private:
    struct Stat {
        uint16_t games = 0, won = 0, drawn = 0, lost = 0, missed = 0, points = 0;
        uint8_t rank = 0;
        bool withdrawn = false;
    };
    struct Match {
        uint8_t stage = 0, round = 0, a = 0, b = 0;
        uint16_t games = 0, played = 0, pointsA = 0, pointsB = 0, drawn = 0;
        uint8_t stored = 0;   // games of this match kept move by move
        int8_t winner = -1;
    };
    struct Game {
        uint8_t match = 1, x = 0, o = 0, n = 0;
        uint8_t moves[9] = {};
        int8_t winner = -1;
    };

    bool above(int i, int j) const {
        if (placed_ && st_[i].rank != st_[j].rank) return st_[i].rank < st_[j].rank;
        if (!placed_ && st_[i].points != st_[j].points) return st_[i].points > st_[j].points;
        return i < j;
    }

    // Mood and streak for every player; the interview text only for the champion.
    void report(std::string& out, int i, bool champion) const {
        out += "{\"id\":";
        jsonStr(out, p_[i].id);
        out += moodSet_[i] ? ",\"mood\":" + std::to_string((int)mood_[i]) : std::string(",\"mood\":null");
        out += ",\"streak\":" + std::to_string(streak_[i]) + ",\"text\":";
        if (!champion) { out += "null}"; return; }
        char en[400], fr[420];
        ttjournal::Facts f;
        int rival = runnerUp();
        f.name = p_[i].name;
        f.rival = rival >= 0 ? p_[rival].name : "the field";
        f.games = st_[i].games;
        f.won = st_[i].won;
        f.lost = st_[i].lost;
        f.drawn = st_[i].drawn;
        f.streak = streak_[i] ? streak_[i] : 1;
        if (moodSet_[i]) f.mood = mood_[i];
        f.opening = favouriteOpening(i);
        f.quickestWin = quick_[i];
        f.seed = tournament_;
        if (ttjournal::writeInterview(f, en, sizeof en, fr, sizeof fr)) {
            out += "{\"en\":";
            jsonStr(out, en);
            out += ",\"fr\":";
            jsonStr(out, fr);
            out += "}}";
        } else {
            out += "null}";
        }
    }

    uint8_t favouriteOpening(int slot) const {
        uint8_t best = 255;
        uint16_t top = 0;
        for (int c = 0; c < 9; c++)
            if (opening_[slot][c] > top) { top = opening_[slot][c]; best = (uint8_t)c; }
        return best;
    }

    void story(std::string& out, int champ) const {
        char en[240], fr[260];
        int n = players();
        if (champ < 0) {
            snprintf(en, sizeof en, "Tournament of Power %u: %d players, %u games, cut short before a champion could be crowned.",
                     (unsigned)tournament_, n, (unsigned)played_);
            snprintf(fr, sizeof fr, "Tournoi de la Puissance %u : %d joueurs, %u parties, interrompu avant le sacre d'un champion.",
                     (unsigned)tournament_, n, (unsigned)played_);
        } else {
            int r = runnerUp();
            const char* second = r >= 0 ? p_[r].name : "the field";
            bool playoff = false;
            for (int i = 0; i < nMatches_; i++) playoff = playoff || matches_[i].stage == 1;
            if (playoff) {
                snprintf(en, sizeof en, "Tournament of Power %u: %s is the champion after %u games among %d players, beating %s in the final.",
                         (unsigned)tournament_, p_[champ].name, (unsigned)played_, n, second);
                snprintf(fr, sizeof fr, "Tournoi de la Puissance %u : %s est sacré champion après %u parties entre %d joueurs, en battant %s en finale.",
                         (unsigned)tournament_, p_[champ].name, (unsigned)played_, n, second);
            } else {
                snprintf(en, sizeof en, "Tournament of Power %u: %s tops the table after %u games among %d players, ahead of %s.",
                         (unsigned)tournament_, p_[champ].name, (unsigned)played_, n, second);
                snprintf(fr, sizeof fr, "Tournoi de la Puissance %u : %s termine en tête après %u parties entre %d joueurs, devant %s.",
                         (unsigned)tournament_, p_[champ].name, (unsigned)played_, n, second);
            }
        }
        out += "{\"en\":";
        jsonStr(out, en);
        out += ",\"fr\":";
        jsonStr(out, fr);
        out += '}';
    }

    uint16_t tournament_ = 0, played_ = 0;
    char firmware_[12] = "";
    Player p_[kPowerPlayers];
    bool used_[kPowerPlayers] = {};
    Stat st_[kPowerPlayers];
    uint16_t opening_[kPowerPlayers][9] = {};
    uint8_t quick_[kPowerPlayers] = {};
    uint8_t streak_[kPowerPlayers] = {};
    int8_t mood_[kPowerPlayers] = {};
    bool moodSet_[kPowerPlayers] = {};
    bool placed_ = false;
    Match matches_[kMaxMatches];
    int nMatches_ = 0;
    // The latest match between these two slots (either order), or -1. A pair never meets twice in one
    // tournament, so this finds the right match even with two on at once.
    int find(int a, int b) const {
        for (int i = nMatches_ - 1; i >= 0; i--)
            if ((matches_[i].a == a && matches_[i].b == b) || (matches_[i].a == b && matches_[i].b == a)) return i;
        return -1;
    }
    int cur_ = -1;   // index of the match being played, -1 = none (or the match table is full)
    Game games_[kMaxPowerGames];
    int stored_ = 0;
};

}  // namespace ttreport
