#pragma once
// Builds one tournament's result file for the Tic Tac Toe Stadium site.
// The format is described in the site repo, doc/data-format.md (format 1).
// Hardware-free: the firmware feeds in the games and the time, and gets
// text back, so everything here is tested on the PC.
//
// Size choice: the file keeps only the first kMaxGames games move by move
// (the site replays those). All other games are counted in the standings.
// Reason: 1000 games with moves would be about 75 KB a tournament, 24 a
// day, which would fill the 1 GB limit of GitHub Pages within a year.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include <Journal.h>

namespace ttreport {

constexpr int kMaxGames = 20;   // games kept move by move

// A JSON text value: quoted, with quote, backslash and control characters escaped.
// Shared by Recorder and PowerRecorder (PowerReport.h).
inline void jsonStr(std::string& out, const char* s) {
    out += '"';
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { out += '\\'; out += (char)c; }
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); out += b; }
        else out += (char)c;   // UTF-8 passes through
    }
    out += '"';
}
inline void jsonStrOrNull(std::string& out, const char* s) {
    if (!s || !*s) out += "null";
    else jsonStr(out, s);
}

// One of the two players, as the gateway knows it.
struct Player {
    char id[5] = "";          // last 4 hex digits of the MAC address, lower case
    char name[13] = "";       // display name, lower case is shown as sent
    uint32_t generation = 0;  // 0 = unknown, written as null
    char fw[8] = "";          // node firmware version, "" = unknown, written as null
    int vary = -1;            // second-choice percent, -1 = unknown, written as null
};

class Recorder {
public:
    // Starts a new tournament. Clears everything from the one before.
    void begin(uint16_t tournament, const char* firmware, const Player& a, const Player& b) {
        *this = Recorder();
        tournament_ = tournament;
        snprintf(firmware_, sizeof firmware_, "%s", firmware);
        p_[0] = a;
        p_[1] = b;
    }

    // One finished game. slotX = 0 or 1, the player who had X (moved first).
    // winner = 0 or 1 for the winning player, -1 for a draw.
    // forfeit = the game ended because the side to move did not (or could not) play.
    void addGame(int slotX, const uint8_t* moves, int n, int winner, bool forfeit) {
        if (stored_ < kMaxGames) {
            Game& g = games_[stored_++];
            g.slotX = (uint8_t)slotX;
            g.n = (uint8_t)(n > 9 ? 9 : n);
            memcpy(g.moves, moves, g.n);
            g.winner = (int8_t)winner;
        }
        // Facts for the winner's interview (step 1f): what each player opens with as X,
        // and its quickest win. Counted over every game, not only the stored ones.
        if (n > 0 && moves[0] < 9) opening_[slotX][moves[0]]++;
        if (winner >= 0 && n >= 5 && (quick_[winner] == 0 || n < quick_[winner])) quick_[winner] = (uint8_t)n;
        played_++;
        if (winner < 0) {
            drawn_++;
        } else {
            won_[winner]++;
            lost_[1 - winner]++;
            if (forfeit) missed_[1 - winner]++;
        }
    }

    uint16_t tournament() const { return tournament_; }
    uint16_t gamesPlayed() const { return played_; }
    uint16_t won(int slot) const { return won_[slot]; }
    uint16_t drawn() const { return drawn_; }
    uint16_t lost(int slot) const { return lost_[slot]; }
    uint16_t missed(int slot) const { return missed_[slot]; }
    // Tournaments won in a row by each player, this one included (0 = did not win it).
    // The firmware keeps the counts between tournaments (ttjournal::Streaks) and sets them here.
    void setStreaks(uint8_t a, uint8_t b) { streak_[0] = a; streak_[1] = b; }
    // Mood scores (-100..100, ttjournal::Moods) after this tournament. Until set, `mood` is null.
    void setMoods(int8_t a, int8_t b) { mood_[0] = a; mood_[1] = b; moodSet_ = true; }
    // 0 or 1 = tournament winner, -1 = tie at the top.
    int winner() const { return won_[0] > won_[1] ? 0 : won_[1] > won_[0] ? 1 : -1; }

    // The whole file as text. start and end are ISO 8601 UTC ("2026-12-08T14:00:00Z"),
    // or null / "" when the gateway had no clock; "" is written as null.
    void build(const char* start, const char* end, std::string& out) const {
        out.clear();
        out += "{\"format\":1,\"firmware\":";
        str(out, firmware_);
        out += ",\"tournament\":" + std::to_string(tournament_) + ",\"start\":";
        strOrNull(out, start);
        out += ",\"end\":";
        strOrNull(out, end);
        out += ",\"kind\":\"round-robin\",\"gameCount\":" + std::to_string(played_) + ",\"players\":[";
        for (int i = 0; i < 2; i++) {
            if (i) out += ',';
            out += "{\"id\":";
            str(out, p_[i].id);
            out += ",\"name\":";
            str(out, p_[i].name);
            out += ",\"fw\":";
            if (p_[i].fw[0]) str(out, p_[i].fw);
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
            out += "{\"round\":1,\"x\":";
            str(out, p_[g.slotX].id);
            out += ",\"o\":";
            str(out, p_[1 - g.slotX].id);
            out += ",\"moves\":[";
            for (int k = 0; k < g.n; k++) {
                if (k) out += ',';
                out += (char)('0' + g.moves[k]);
            }
            out += "],\"winner\":";
            if (g.winner < 0) out += "null";
            else str(out, p_[g.winner].id);
            out += '}';
        }
        out += "],\"standings\":[";
        int first = won_[1] > won_[0] ? 1 : 0;   // best first; a tie keeps player 1 first
        for (int j = 0; j < 2; j++) {
            int i = j == 0 ? first : 1 - first;
            if (j) out += ',';
            out += "{\"id\":";
            str(out, p_[i].id);
            out += ",\"won\":" + std::to_string(won_[i]) + ",\"drawn\":" + std::to_string(drawn_) +
                   ",\"lost\":" + std::to_string(lost_[i]) + ",\"missed\":" + std::to_string(missed_[i]) + "}";
        }
        out += "],\"winner\":";
        if (winner() < 0) out += "null";
        else str(out, p_[winner()].id);
        out += ",\"reports\":";
        reports(out);
        out += ",\"story\":";
        story(out);
        out += ",\"notes\":[";
        if (played_ > stored_)
            out += "\"Only the first " + std::to_string(stored_) + " games are listed move by move; the standings count all " +
                   std::to_string(played_) + ".\"";
        out += "]}";
    }

private:
    struct Game {
        uint8_t slotX = 0, n = 0;
        uint8_t moves[9] = {};
        int8_t winner = -1;
    };

    // One row per player. Only the tournament winner gets an interview text (null for the other).
    // mood is null until setMoods() was called (a tournament cut short leaves it null).
    void reports(std::string& out) const {
        out += '[';
        for (int i = 0; i < 2; i++) {
            if (i) out += ',';
            out += "{\"id\":";
            str(out, p_[i].id);
            out += moodSet_ ? ",\"mood\":" + std::to_string((int)mood_[i]) : std::string(",\"mood\":null");
            out += ",\"streak\":" + std::to_string(streak_[i]) + ",\"text\":";
            char en[400], fr[420];
            ttjournal::Facts f;
            f.name = p_[i].name;
            f.rival = p_[1 - i].name;
            f.games = played_;
            f.won = won_[i];
            f.lost = lost_[i];
            f.drawn = drawn_;
            f.streak = streak_[i] ? streak_[i] : 1;
            if (moodSet_) f.mood = mood_[i];   // else Facts' default (calm)
            f.opening = favouriteOpening(i);
            f.quickestWin = quick_[i];
            f.seed = tournament_;
            if (ttjournal::writeInterview(f, en, sizeof en, fr, sizeof fr)) {
                out += "{\"en\":";
                str(out, en);
                out += ",\"fr\":";
                str(out, fr);
                out += '}';
            } else {
                out += "null";
            }
            out += '}';
        }
        out += ']';
    }

    // The cell this player opened with most often as X (first mover); 255 if it never had X.
    uint8_t favouriteOpening(int slot) const {
        uint8_t best = 255;
        uint16_t top = 0;
        for (int c = 0; c < 9; c++)
            if (opening_[slot][c] > top) { top = opening_[slot][c]; best = (uint8_t)c; }
        return best;
    }

    // The gateway's own words, English and French. Facts stay in the fields above.
    void story(std::string& out) const {
        int w = winner();
        char en[200], fr[220];
        if (w < 0) {
            snprintf(en, sizeof en, "Tournament %u: %s and %s finished level at %u wins each, with %u draws in %u games.",
                     (unsigned)tournament_, p_[0].name, p_[1].name, (unsigned)won_[0], (unsigned)drawn_, (unsigned)played_);
            snprintf(fr, sizeof fr, "Tournoi %u : %s et %s terminent à égalité avec %u victoires chacun, et %u nuls en %u parties.",
                     (unsigned)tournament_, p_[0].name, p_[1].name, (unsigned)won_[0], (unsigned)drawn_, (unsigned)played_);
        } else {
            int l = 1 - w;
            snprintf(en, sizeof en, "Tournament %u: %s beat %s by %u wins to %u, with %u draws in %u games.",
                     (unsigned)tournament_, p_[w].name, p_[l].name, (unsigned)won_[w], (unsigned)won_[l], (unsigned)drawn_,
                     (unsigned)played_);
            snprintf(fr, sizeof fr, "Tournoi %u : %s bat %s par %u victoires à %u, avec %u nuls en %u parties.",
                     (unsigned)tournament_, p_[w].name, p_[l].name, (unsigned)won_[w], (unsigned)won_[l], (unsigned)drawn_,
                     (unsigned)played_);
        }
        out += "{\"en\":";
        str(out, en);
        out += ",\"fr\":";
        str(out, fr);
        out += '}';
    }

    static void str(std::string& out, const char* s) { jsonStr(out, s); }
    static void strOrNull(std::string& out, const char* s) { jsonStrOrNull(out, s); }

    uint16_t tournament_ = 0, played_ = 0, drawn_ = 0;
    uint16_t won_[2] = {}, lost_[2] = {}, missed_[2] = {};
    uint16_t opening_[2][9] = {};   // first cell played as X, per player
    uint8_t quick_[2] = {};         // fewest moves in a win, 0 = none
    uint8_t streak_[2] = {};
    int8_t mood_[2] = {};
    bool moodSet_ = false;
    char firmware_[12] = "";
    Player p_[2];
    Game games_[kMaxGames];
    int stored_ = 0;
};

// Base64 (standard alphabet, with = padding), the form the GitHub Contents API wants.
inline void base64(const uint8_t* in, size_t n, std::string& out) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)in[i] << 16;
        if (i + 1 < n) v |= (uint32_t)in[i + 1] << 8;
        if (i + 2 < n) v |= in[i + 2];
        out += t[(v >> 18) & 63];
        out += t[(v >> 12) & 63];
        out += i + 1 < n ? t[(v >> 6) & 63] : '=';
        out += i + 2 < n ? t[v & 63] : '=';
    }
}

// Unix time (seconds since 1970-01-01 UTC) to "YYYY-MM-DDTHH:MM:SSZ" (out: 21 bytes)
// and to the site's file path "data/YYYY/MM/DD/HH.json" (out: 32 bytes).
// Civil-from-days is Howard Hinnant's public-domain date algorithm.
struct Utc { int y, mo, d, h, mi, s; };
inline Utc toUtc(int64_t t) {
    int64_t days = t / 86400;
    int64_t rem = t % 86400;
    if (rem < 0) { rem += 86400; days--; }
    days += 719468;
    int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    int64_t doe = days - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    Utc u;
    u.d = int(doy - (153 * mp + 2) / 5 + 1);
    u.mo = int(mp < 10 ? mp + 3 : mp - 9);
    u.y = int(yoe + era * 400 + (u.mo <= 2));
    u.h = int(rem / 3600);
    u.mi = int(rem % 3600 / 60);
    u.s = int(rem % 60);
    return u;
}
inline void isoTime(int64_t t, char* out) {
    Utc u = toUtc(t);
    snprintf(out, 21, "%04d-%02d-%02dT%02d:%02d:%02dZ", u.y, u.mo, u.d, u.h, u.mi, u.s);
}
// withMinute: the fallback name "HHMM.json" for a second tournament in the same hour.
inline void filePath(int64_t t, bool withMinute, char* out) {
    Utc u = toUtc(t);
    if (withMinute) snprintf(out, 32, "data/%04d/%02d/%02d/%02d%02d.json", u.y, u.mo, u.d, u.h, u.mi);
    else snprintf(out, 32, "data/%04d/%02d/%02d/%02d.json", u.y, u.mo, u.d, u.h);
}

}  // namespace ttreport
