#include "TicTacToe.h"

#include <limits.h>
#include <string.h>

namespace ttt {

using neuroevo::Rng;

// The 8 lines of three cells: 3 rows, 3 columns, 2 diagonals.
static const int8_t kWinLines[8][3] = {
    {0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6}, {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};

Status status(const int8_t* b) {
    for (int i = 0; i < 8; i++) {
        // s = sum of the line: +3 means three X, -3 three O
        int s = b[kWinLines[i][0]] + b[kWinLines[i][1]] + b[kWinLines[i][2]];
        if (s == 3) return kXWins;
        if (s == -3) return kOWins;
    }
    for (int i = 0; i < 9; i++)
        if (b[i] == 0) return kPlaying;
    return kDraw;
}

// Reads the board as a base-3 number: empty = 0, X = 1, O = 2 per cell.
int boardCode(const int8_t* b) {
    int k = 0;
    for (int i = 0; i < 9; i++) k = k * 3 + (b[i] == 0 ? 0 : (b[i] == 1 ? 1 : 2));
    return k;
}

// ---------------------------------------------------------------------------
// Solver: memoised negamax over all 3^9 codes (unreachable ones stay unused).
// Negamax is the classic game solver: my best result is minus my opponent's
// best result after my move, tried for every move. Memoised = each board's
// answer is stored in c.solved the first time and reused after that.
// k = board code, v = value (+1 win, 0 draw, -1 loss), r = value of one move.

static constexpr int8_t kUnsolved = 127;   // marks "not worked out yet"

static int8_t solve(Context& c, int8_t* b, int player) {
    int k = boardCode(b);
    if (c.solved[k] != kUnsolved) return c.solved[k];
    Status st = status(b);
    int8_t v;
    if (st == kDraw) v = 0;
    else if (st != kPlaying) v = -1;   // the previous mover just won
    else {
        v = -2;
        for (int i = 0; i < 9; i++) {
            if (b[i] != 0) continue;
            b[i] = player;
            int8_t r = -solve(c, b, -player);
            b[i] = 0;
            if (r > v) v = r;
        }
    }
    c.solved[k] = v;
    return v;
}

void setup(Context& c) {
    memset(c.solved, kUnsolved, sizeof(c.solved));
    c.netEvals = 0;
    c.rival = nullptr;
    c.vary = 0;
    int8_t b[9] = {0};
    solve(c, b, 1);
    c.phase = 1;
}

// All moves that keep the best achievable result for `player` (what the
// perfect player picks from). vals = each move's value, -9 = cell taken.
static int perfectMoves(Context& c, int8_t* b, int player, int8_t* mv) {
    int vals[9];
    int best = -2;
    for (int i = 0; i < 9; i++) {
        vals[i] = -9;
        if (b[i] != 0) continue;
        b[i] = player;
        vals[i] = -solve(c, b, -player);
        b[i] = 0;
        if (vals[i] > best) best = vals[i];
    }
    int n = 0;
    for (int i = 0; i < 9; i++)
        if (b[i] == 0 && vals[i] == best) mv[n++] = i;
    return n;
}

// ---------------------------------------------------------------------------
// Move pickers

int netTiedMoves(const Genome& g, const int8_t* b, int player, int8_t* mv) {
    uint8_t active[9];   // inputs that are 1: j for my piece on j, 9 + j for the opponent's
    int na = 0;          // number of active inputs
    uint32_t empty = 0;  // bit j set = cell j is empty
    for (int j = 0; j < 9; j++) {
        if (b[j] == player) active[na++] = j;
        else if (b[j] == -player) active[na++] = 9 + j;
        else empty |= 1u << j;
    }
    int32_t out[9];
    Net::forwardBinary(g, active, na, out, empty);   // occupied squares are not computed
    int32_t best = INT32_MIN;
    int n = 0;   // how many moves tie for best so far
    for (int o = 0; o < 9; o++) {
        if (!(empty & (1u << o))) continue;
        if (out[o] > best) { best = out[o]; n = 0; mv[n++] = o; }
        else if (out[o] == best) mv[n++] = o;
    }
    return n;
}

int netRankedMoves(const Genome& g, const int8_t* b, int player, int8_t* mv, int32_t* score) {
    uint8_t active[9];   // same input encoding as netTiedMoves
    int na = 0;
    uint32_t empty = 0;
    for (int j = 0; j < 9; j++) {
        if (b[j] == player) active[na++] = j;
        else if (b[j] == -player) active[na++] = 9 + j;
        else empty |= 1u << j;
    }
    int32_t out[9];
    Net::forwardBinary(g, active, na, out, empty);
    int n = 0;
    for (int o = 0; o < 9; o++) {
        if (!(empty & (1u << o))) continue;
        // insertion sort, highest score first; ">" keeps equal scores in cell order
        int k = n++;
        while (k > 0 && out[o] > score[k - 1]) { mv[k] = mv[k - 1]; score[k] = score[k - 1]; k--; }
        mv[k] = int8_t(o);
        score[k] = out[o];
    }
    return n;
}

// Ties are broken at random; otherwise the lowest index would always win.
int8_t netPickMove(const Genome& g, const int8_t* b, int player, Rng& rng) {
    int8_t mv[9];
    int n = netTiedMoves(g, b, player, mv);
    return n ? mv[rng.range(0, n)] : -1;
}

// The network's moves as a node with variety `vary` plays them
// (NodeTrainer::pick): the moves tied for best share (100 - vary) percent,
// the next score group shares vary percent; with no second group the best
// moves get it all. weight[k] / total is move k's share. With vary 0 this is
// netTiedMoves with equal weights, so the scores are exactly as before.
static int netPlayedMoves(const Genome& g, const int8_t* b, int player, uint8_t vary, int8_t* mv, int32_t* weight,
                          int32_t& total) {
    if (vary == 0) {
        int n = netTiedMoves(g, b, player, mv);
        for (int k = 0; k < n; k++) weight[k] = 1;
        total = n;
        return n;
    }
    int32_t score[9];
    int n = netRankedMoves(g, b, player, mv, score);
    int best = 1;
    while (best < n && score[best] == score[0]) best++;
    if (best == n) {   // no second choice exists
        for (int k = 0; k < n; k++) weight[k] = 1;
        total = n;
        return n;
    }
    int second = best + 1;
    while (second < n && score[second] == score[best]) second++;
    int nb = best, ns = second - best;
    for (int k = 0; k < nb; k++) weight[k] = (100 - vary) * ns;   // common denominator 100 * nb * ns
    for (int k = nb; k < second; k++) weight[k] = vary * nb;
    total = 100 * nb * ns;
    return second;
}

int8_t randomPickMove(const int8_t* b, Rng& rng) {
    int8_t e[9];   // the empty cells
    int n = 0;
    for (int i = 0; i < 9; i++)
        if (b[i] == 0) e[n++] = i;
    return n ? e[rng.range(0, n)] : -1;
}

int8_t heuristicPickMove(const int8_t* board, int player, Rng& rng) {
    int8_t b[9];
    memcpy(b, board, 9);
    for (int pass = 0; pass < 2; pass++) {
        int who = pass == 0 ? player : -player;   // first try to win, then to block
        for (int i = 0; i < 9; i++) {
            if (b[i] != 0) continue;
            b[i] = who;
            Status st = status(b);
            b[i] = 0;
            if ((who == 1 && st == kXWins) || (who == -1 && st == kOWins)) return i;
        }
    }
    return randomPickMove(board, rng);
}

int8_t perfectPickMove(Context& c, const int8_t* board, int player, Rng& rng) {
    int8_t b[9];
    memcpy(b, board, 9);
    int8_t mv[9];
    int n = perfectMoves(c, b, player, mv);
    return n ? mv[rng.range(0, n)] : -1;
}

// ---------------------------------------------------------------------------
// Exact fitness

// Probabilities are counted in whole numbers: kUnit (2^24) stands for 100 %.
// No floating point, and the same result on every chip.
static constexpr uint32_t kUnit = 1u << 24;

// Probability mass (out of w) of games the network loses to a perfect player
// that picks uniformly among its optimal moves; network ties branch uniformly too.
// "Mass" = share of all games. w is the share that reached this board; it is
// split evenly over the n moves (wc each), and the losing shares are added up.
static uint32_t lossMass(const Genome& g, Context& c, int8_t* b, int player, bool netFirst, uint32_t w) {
    bool netTurn = (player == 1) == netFirst;
    int8_t mv[9];
    int32_t weight[9], total;
    int n;
    if (netTurn) {
        c.netEvals++;
        n = netPlayedMoves(g, b, player, c.vary, mv, weight, total);
    } else {
        n = perfectMoves(c, b, player, mv);
        for (int k = 0; k < n; k++) weight[k] = 1;
        total = n;
    }
    uint32_t loss = 0;
    for (int k = 0; k < n; k++) {
        uint32_t wc = uint32_t((uint64_t)w * weight[k] / total);   // this move's share of w
        b[mv[k]] = player;
        Status st = status(b);
        if (st == kDraw) {
        } else if (st != kPlaying) {
            bool netWon = (st == kXWins) == netFirst;
            if (!netWon) loss += wc;
        } else {
            loss += lossMass(g, c, b, -player, netFirst, wc);
        }
        b[mv[k]] = 0;
    }
    return loss;
}

// The same loss, as a share out of kOne that is remembered per board. Used when vary > 0,
// where the tree is much bigger. (vary 0 keeps the exact sum above.)
// Share of games the network loses to a perfect player that picks uniformly
// among its optimal moves (network ties branch uniformly too), from this board
// on. The share is a whole number out of kOne (65534 = 100 %), so there is no
// floating point and every chip gets the same result. Each board is worked
// out once and remembered in c.dpMemo (read as unsigned; 0xFFFF = "not worked
// out yet"): the same board is reached by several move orders, and with the
// network's second choices (vary) there are many more orders. Rounding to the
// nearest whole number keeps the memo's error far below one fitness point.
static constexpr uint32_t kOne = 65534;

static uint32_t lossShare(const Genome& g, Context& c, int8_t* b, int player, bool netFirst) {
    uint16_t* memo = reinterpret_cast<uint16_t*>(c.dpMemo);
    int key = boardCode(b);
    if (memo[key] != 0xFFFF) return memo[key];
    bool netTurn = (player == 1) == netFirst;
    int8_t mv[9];
    int32_t weight[9], total;
    int n;
    if (netTurn) {
        c.netEvals++;
        n = netPlayedMoves(g, b, player, c.vary, mv, weight, total);
    } else {
        n = perfectMoves(c, b, player, mv);
        for (int k = 0; k < n; k++) weight[k] = 1;
        total = n;
    }
    uint64_t sum = 0;   // sum of weight * child share; divided by total below
    for (int k = 0; k < n; k++) {
        b[mv[k]] = player;
        Status st = status(b);
        uint32_t child;
        if (st == kDraw) {
            child = 0;
        } else if (st != kPlaying) {
            bool netWon = (st == kXWins) == netFirst;
            child = netWon ? 0 : kOne;
        } else {
            child = lossShare(g, c, b, -player, netFirst);
        }
        b[mv[k]] = 0;
        sum += (uint64_t)child * weight[k];
    }
    uint32_t share = uint32_t((sum + total / 2) / total);
    memo[key] = (uint16_t)share;   // never 0xFFFF: share <= kOne
    return share;
}

int defenceScore(const Genome& g, Context& c) {
    int8_t b[9] = {0};
    if (c.vary == 0) {   // the original exact sum, which the sketch comparison test pins down
        uint32_t l1 = lossMass(g, c, b, 1, true, kUnit);    // network plays X
        uint32_t l2 = lossMass(g, c, b, 1, false, kUnit);   // network plays O
        uint32_t lost = (uint32_t)(((uint64_t)(l1 + l2) * kDefenceScale) >> 25);   // / (2 * kUnit)
        return kDefenceScale - (int)lost;
    }
    uint32_t l[2];
    for (int side = 0; side < 2; side++) {   // side 0: network plays X, side 1: O
        memset(c.dpMemo, 0xff, sizeof(c.dpMemo));
        l[side] = lossShare(g, c, b, 1, side == 0);
    }
    uint32_t lost = (uint32_t)(((uint64_t)(l[0] + l[1]) * kDefenceScale + kOne) / (2 * kOne));
    return kDefenceScale - (int)lost;
}

// Expected score x1000 (win 1000, draw 500, loss 0), by dynamic programming over positions.
static int randomDp(const Genome& g, Context& c, int8_t* b, int player, bool netFirst) {
    int k = boardCode(b);
    if (c.dpMemo[k] >= 0) return c.dpMemo[k];
    bool netTurn = (player == 1) == netFirst;
    int8_t mv[9];
    int32_t weight[9], total = 0;
    int n = 0;
    if (netTurn) {
        c.netEvals++;
        n = netPlayedMoves(g, b, player, c.vary, mv, weight, total);
    } else {
        for (int i = 0; i < 9; i++)
            if (b[i] == 0) { weight[n] = 1; mv[n++] = i; }
        total = n;
    }
    long sum = 0;
    for (int m = 0; m < n; m++) {
        b[mv[m]] = player;
        Status st = status(b);
        int v;
        if (st == kDraw) v = 500;
        else if (st != kPlaying) v = ((st == kXWins) == netFirst) ? 1000 : 0;
        else v = randomDp(g, c, b, -player, netFirst);
        b[mv[m]] = 0;
        sum += (long)weight[m] * v;
    }
    c.dpMemo[k] = (int16_t)(sum / total);
    return c.dpMemo[k];
}

// Always scores the network's best moves only (vary 0), even on a node that
// varies its play: this score is the small attack bonus (0..1000), and counting
// second choices here made it 3.5 times slower for no visible gain. The PC
// simulation (doc/player-node.md) had the same losses with and without it.
int randomScore(const Genome& g, Context& c) {
    struct KeepVary {   // put c.vary back when this function ends
        Context& c;
        uint8_t v;
        ~KeepVary() { c.vary = v; }
    } keep{c, c.vary};
    c.vary = 0;
    int8_t b[9] = {0};
    int total = 0;
    for (int side = 0; side < 2; side++) {   // side 0: network plays X, side 1: O
        memset(c.dpMemo, 0xff, sizeof(c.dpMemo));   // every entry = -1, "not worked out yet"
        total += randomDp(g, c, b, 1, side == 0);
    }
    return total / 2;
}

// Expected score x1000 vs the rival model, from this board on. A board's value
// does not depend on how it was reached, so it is worked out once and kept in
// c.dpMemo (-1 = not yet), as in randomDp. The result is exactly the same as
// without the memo.
static int rivalPlay(const Genome& g, Context& c, int8_t* b, int player, bool netFirst) {
    int key = boardCode(b);
    if (c.dpMemo[key] >= 0) return c.dpMemo[key];
    bool netTurn = (player == 1) == netFirst;
    int8_t mv[9];
    int32_t weight[9], netTotal;
    int n;
    if (netTurn) {
        c.netEvals++;
        n = netPlayedMoves(g, b, player, c.vary, mv, weight, netTotal);
    } else if (const Rival::Slot* s = c.rival->find(boardCode(b))) {
        n = 0;
        for (int i = 0; i < 9; i++) {
            if (s->count[i] && b[i] == 0) {   // b[i] check: a damaged model never plays a taken cell
                mv[n] = int8_t(i);
                weight[n++] = s->count[i];
            }
        }
    } else {
        n = 0;
    }
    if (!netTurn && n == 0) {   // position not in the model: the rival plays perfectly
        n = perfectMoves(c, b, player, mv);
        for (int k = 0; k < n; k++) weight[k] = 1;
    }
    int32_t sum = 0, total = 0;
    for (int k = 0; k < n; k++) {
        b[mv[k]] = player;
        Status st = status(b);
        int v;
        if (st == kDraw) v = 500;
        else if (st != kPlaying) v = (st == kXWins) == netFirst ? 1000 : 0;
        else v = rivalPlay(g, c, b, -player, netFirst);
        b[mv[k]] = 0;
        sum += weight[k] * v;
        total += weight[k];
    }
    c.dpMemo[key] = (int16_t)(sum / total);
    return c.dpMemo[key];
}

int rivalScore(const Genome& g, Context& c) {
    int8_t b[9] = {0};
    int total = 0;
    for (int side = 0; side < 2; side++) {   // side 0: network plays X, side 1: O
        memset(c.dpMemo, 0xff, sizeof(c.dpMemo));
        total += rivalPlay(g, c, b, 1, side == 0);
    }
    return total / 2;
}

bool usesRival(const Context& c) { return c.rival && c.rival->used > 0; }

// The curriculum: phase 1 scores defence only (learn not to lose). Phase 2
// adds 0..1000 for attack on top of 0..10000 for defence, so defence
// stays weighted about 10x and is not traded away. On a node that has met
// its rival (step 1e), phase 2 also adds 0..1000 for play against it.
int32_t fitness(const Genome& g, void* ctx) {
    Context& c = *(Context*)ctx;
    int32_t f = defenceScore(g, c);
    if (c.phase == 2) {
        f += randomScore(g, c);
        if (usesRival(c)) f += rivalScore(g, c);
    }
    return f;
}

void randomInit(Genome& g, Rng& rng, void*) { Net::randomize(g, rng); }

bool maybeAdvancePhase(Evo& evo, Context& c) {
    if (c.phase != 1) return false;
    if (evo.champion().fitness < kPhase2Threshold && evo.generationsSinceImprovement() < kPhase2StallGens)
        return false;
    c.phase = 2;
    evo.reevaluate();
    return true;
}

int8_t playGame(const Genome& g, bool netFirst, Opponent opp, Context& c, Rng& rng) {
    int8_t b[9] = {0};
    int player = 1;
    for (;;) {
        bool netTurn = (player == 1) == netFirst;
        int8_t mv;
        if (netTurn) mv = netPickMove(g, b, player, rng);
        else if (opp == kRandom) mv = randomPickMove(b, rng);
        else if (opp == kHeuristic) mv = heuristicPickMove(b, player, rng);
        else mv = perfectPickMove(c, b, player, rng);
        if (mv < 0) return 0;
        b[mv] = player;
        Status st = status(b);
        if (st == kDraw) return 0;
        if (st == kXWins) return netFirst ? 1 : -1;
        if (st == kOWins) return netFirst ? -1 : 1;
        player = -player;
    }
}

}  // namespace ttt
