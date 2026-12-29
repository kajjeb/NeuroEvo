#pragma once
// Who plays whom in a tournament (step 1h), hardware-free: the prelim rounds
// and the playoff bracket. Players are numbered 0..n-1 in seed order (0 = best).
// Plan and reasons: doc/step1h-options.md.
#include <stdint.h>

namespace tttgw {

// Most players one gateway handles (ESP-NOW peers, RAM, and the schedule tables below).
constexpr int kMaxPlayers = 5;

// Prelims: a round robin (everyone plays everyone once), split into rounds so
// nobody plays two matches at once. With an odd number of players one rests
// ("bye") every round. For 5 players the rounds are the ones from gamegridtech's
// 5-team table, so each player rests once.
struct Pair { uint8_t a, b; };

struct Round {
    Pair pairs[kMaxPlayers / 2 + 1] = {};
    uint8_t count = 0;   // matches in this round
    int8_t bye = -1;     // the player who rests, or -1
};

// Number of rounds for n players (2..kMaxPlayers): n if n is odd, else n-1.
inline int roundCount(int n) { return n < 2 ? 0 : (n % 2 ? n : n - 1); }

// Round r (0-based) for n players. Players are 0-based here: "Team 1" is player 0.
inline Round roundOf(int n, int r) {
    Round out;
    if (n == 5) {
        // The table from the picture, 1-based, as {pair, pair, bye}.
        static const uint8_t t[5][5] = {{3, 4, 2, 5, 1}, {1, 5, 2, 3, 4}, {1, 4, 3, 5, 2}, {1, 3, 2, 4, 5}, {1, 2, 4, 5, 3}};
        const uint8_t* x = t[r];
        out.pairs[0] = {uint8_t(x[0] - 1), uint8_t(x[1] - 1)};
        out.pairs[1] = {uint8_t(x[2] - 1), uint8_t(x[3] - 1)};
        out.count = 2;
        out.bye = int8_t(x[4] - 1);
        return out;
    }
    // Circle method for the other sizes: one place stays, the rest turn around it.
    // An odd count gets a dummy player; whoever meets the dummy rests.
    int m = n % 2 ? n + 1 : n;   // even number of seats; seat n is the dummy when n is odd
    int seat[kMaxPlayers + 2];
    for (int i = 0; i < m; i++) seat[i] = i;
    for (int k = 0; k < r; k++) {   // turn the ring r times (seat 0 fixed)
        int last = seat[m - 1];
        for (int i = m - 1; i > 1; i--) seat[i] = seat[i - 1];
        seat[1] = last;
    }
    for (int i = 0; i < m / 2; i++) {
        int p = seat[i], q = seat[m - 1 - i];
        if (p >= n) out.bye = int8_t(q);
        else if (q >= n) out.bye = int8_t(p);
        else out.pairs[out.count++] = {uint8_t(p < q ? p : q), uint8_t(p < q ? q : p)};
    }
    return out;
}

// Playoffs: single elimination from the prelim seeds. Seeds that do not fit a
// full tree get a bye, best seeds first (5 players: 4 v 5, then 1 v winner and
// 2 v 3, then the final).
//
//   Bracket b; b.start(5);
//   while (b.next(p)) { ... play p.a v p.b ...; b.report(winner); }
//   b.champion(), b.place(seed)
class Bracket {
public:
    void start(int n) {
        n_ = n;
        p_ = 1;
        while (p_ < n) p_ *= 2;
        int order[2 * 8];   // seeds in tree order for p_ places, 0-based
        order[0] = 0;
        int sz = 1;
        while (sz < p_) {   // standard seeding: each seed s gets the partner (2*sz-1-s)
            for (int i = sz - 1; i >= 0; i--) {
                order[2 * i + 1] = 2 * sz - 1 - order[i];
                order[2 * i] = order[i];
            }
            sz *= 2;
        }
        for (int k = 0; k < 2 * p_; k++) who_[k] = kUndecided;
        for (int i = 0; i < p_; i++) who_[p_ + i] = order[i] < n ? int8_t(order[i]) : kEmpty;
        for (int s = 0; s < kMaxPlayers; s++) out_[s] = 0;
        node_ = 0;
        done_ = false;
        champion_ = -1;
        advance();
    }
    // The next match to play (a = the better seed), or false when the bracket is done.
    bool next(Pair& m) const {
        if (done_ || node_ == 0) return false;
        int x = who_[2 * node_], y = who_[2 * node_ + 1];
        m = {uint8_t(x < y ? x : y), uint8_t(x < y ? y : x)};
        return true;
    }
    // Tell the bracket who won the match next() returned.
    void report(int winner) {
        if (node_ == 0) return;
        int x = who_[2 * node_], y = who_[2 * node_ + 1];
        int loser = winner == x ? y : x;
        out_[loser] = round_;   // the round it went out in (1 = first round of the tree)
        who_[node_] = int8_t(winner);
        advance();
    }
    // The tree, for drawing it: place 1 is the champion, the two places under k are 2k and 2k+1,
    // and places size()..2*size()-1 are the start. at(k) = seed there, -1 = empty, -2 = not decided yet.
    int size() const { return p_; }
    int at(int k) const { return who_[k]; }
    int node() const { return done_ ? 0 : node_; }   // place the match being played feeds, 0 = none
    bool finished() const { return done_; }
    int champion() const { return champion_; }
    // How far a seed got: 0 = still in or champion, otherwise the round it lost in (the bigger, the further).
    int lostInRound(int seed) const { return out_[seed]; }

private:
    static constexpr int8_t kEmpty = -1, kUndecided = -2;
    // Finds the first match still to play, settling byes on the way. Round by
    // round from the leaves up, top to bottom inside a round.
    void advance() {
        int levels = 0;
        for (int t = p_; t > 1; t /= 2) levels++;
        node_ = 0;
        for (int lv = levels - 1; lv >= 0; lv--) {
            for (int k = 1 << lv; k < (2 << lv); k++) {
                if (who_[k] != kUndecided) continue;
                int x = who_[2 * k], y = who_[2 * k + 1];
                if (x == kUndecided || y == kUndecided) continue;
                if (x == kEmpty || y == kEmpty) {   // a bye: the other side goes through
                    who_[k] = x == kEmpty ? int8_t(y) : int8_t(x);
                    continue;
                }
                node_ = k;
                round_ = uint8_t(levels - lv);   // 1 = the tree's first round, levels = the final
                return;
            }
        }
        done_ = true;
        if (who_[1] >= 0) champion_ = who_[1];
    }
    int n_ = 0, p_ = 1;
    int8_t who_[2 * 8];
    uint8_t out_[kMaxPlayers];
    int node_ = 0;
    uint8_t round_ = 1;
    bool done_ = true;
    int champion_ = -1;
};

}  // namespace tttgw
