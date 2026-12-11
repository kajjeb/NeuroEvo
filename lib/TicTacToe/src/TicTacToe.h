#pragma once
// Tic-Tac-Toe on top of the NeuroEvo engine: rules, solver, opponents,
// exact fitness and the two-phase curriculum. Hardware-free, shared by the
// Cardputer trainer, the ESP-NOW nodes and the PC tests.
// Terms (solver, negamax, DP, ply...) are explained in doc/glossary.md.
#include <stdint.h>

#include <NeuroEvo.h>

#include "Rival.h"

namespace ttt {

// 18 inputs: 9 "my pieces" + 9 "opponent pieces", seen from the player to
// move, so one network plays either side.
// 9 outputs: one score (logit) per square; the highest empty square is played.
using Net = neuroevo::Mlp<18, 16, 9>;
using Genome = Net::G;
constexpr int kMu = 8;       // parents kept per generation
constexpr int kLambda = 32;  // children made per generation
using Evo = neuroevo::Evolution<Net::kParams, kMu, kLambda>;

// Board: 9 cells, +1 = X (always moves first), -1 = O, 0 = empty.
enum Status : int8_t { kPlaying = 0, kXWins = 1, kOWins = 2, kDraw = 3 };
// Random: any empty square. Heuristic: rule of thumb (win, else block, else
// random). Perfect: always a best move from the solver, so it never loses
// (also called minimax, "mm" in the Cardputer benchmark).
enum Opponent : uint8_t { kRandom = 0, kHeuristic = 1, kPerfect = 2 };

// Every board as a number: 9 cells, 3 states each (empty, X, O) = 3^9 codes.
constexpr int kPositions = 19683;           // 3^9
constexpr int kDefenceScale = 10000;        // 10000 = never loses to perfect play
constexpr int kPhase2Threshold = 9500;      // start phase 2 at 95% defence...
constexpr uint32_t kPhase2StallGens = 3000; // ...or when phase 1 has stalled this long

// About 59 KB. Allocate one statically; it is the bulk of the RAM use.
struct Context {
    int8_t solved[kPositions];   // value for the player to move: +1 win, 0 draw, -1 loss
    // Scratch for the random-opponent score. DP = dynamic programming and
    // memo = memory: each position's score is stored once worked out.
    int16_t dpMemo[kPositions];
    int phase;                   // 1 = defence only, 2 = defence + random-opponent score
    // Network evaluations made by fitness calls with this Context. Only for
    // profiling. Per Context, so two cores never write the same counter.
    uint32_t netEvals;
    // Step 1e: the opponent seen in real games, or nullptr (Cardputer trainer,
    // or a node that has not played yet). setup() sets it to nullptr.
    const Rival* rival;
    // Percent of moves the network plays as its second choice (a node's
    // `vary`). 0 = the scores look only at its best moves, as before; above 0
    // they also count its second choices, as the node really plays.
    // setup() sets it to 0.
    uint8_t vary;
};

// b = board, 9 cells row by row (cells 0 1 2 on top).
Status status(const int8_t* b);
int boardCode(const int8_t* b);   // board as one number 0..19682, a table index
// Two-core training scores children on a second Context. The solved table is
// copied once (memcpy of the whole Context after setup); before each
// generation this copies what scoring reads from the first one: the phase, the
// variety (vary) and the rival model pointer.
inline void syncScoring(const Context& from, Context& to) {
    to.phase = from.phase;
    to.vary = from.vary;
    to.rival = from.rival;
}
// Solves the game and sets phase 1. Run once before anything below that takes a Context.
void setup(Context& c);

// Every legal move tied for the highest logit (the network's raw score for
// a square); returns the count. player: +1 X, -1 O. mv receives the cells.
int netTiedMoves(const Genome& g, const int8_t* b, int player, int8_t* mv);
int8_t netPickMove(const Genome& g, const int8_t* b, int player, neuroevo::Rng& rng);
// Every legal move, best first by the network's score (logit); returns the
// count. score receives the matching scores. Equal scores keep cell order.
int netRankedMoves(const Genome& g, const int8_t* b, int player, int8_t* mv, int32_t* score);
int8_t randomPickMove(const int8_t* b, neuroevo::Rng& rng);
int8_t heuristicPickMove(const int8_t* b, int player, neuroevo::Rng& rng);  // win, else block, else random
int8_t perfectPickMove(Context& c, const int8_t* b, int player, neuroevo::Rng& rng);

// Exact scores, no sampling: every possible game is counted, so there is no luck in them.
int defenceScore(const Genome& g, Context& c);  // 0..10000 vs a perfect player, both sides averaged
int randomScore(const Genome& g, Context& c);   // 0..1000 expected score vs a random player
// 0..1000 expected score vs the rival model (c.rival must be set): where the
// model has seen the rival's choice it plays those moves, as often as seen;
// elsewhere it plays perfectly, so only the rival's real mistakes pay off.
int rivalScore(const Genome& g, Context& c);
// True when phase 2 adds the rival score: a model is set and holds a position.
bool usesRival(const Context& c);

// Engine callbacks. ctx is a Context*.
int32_t fitness(const Genome& g, void* ctx);
void randomInit(Genome& g, neuroevo::Rng& rng, void* ctx);

// Moves to phase 2 when the phase-1 conditions are met; re-scores the
// parents. Returns true if the phase changed.
bool maybeAdvancePhase(Evo& evo, Context& c);

// +1 network won, 0 draw, -1 network lost.
int8_t playGame(const Genome& g, bool netFirst, Opponent opp, Context& c, neuroevo::Rng& rng);

}  // namespace ttt
