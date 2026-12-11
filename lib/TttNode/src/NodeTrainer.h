#pragma once
// The player node's own network, hardware-free: trains it with the engine
// (same two-phase curriculum as the Cardputer trainer), keeps the champion
// (the best network so far) in storage, and picks moves with it when the
// gateway asks. The firmware (src/node/) adds the radio, serial and timing.
#include <stdint.h>

#include <NeuroEvo.h>
#include <TicTacToe.h>
#include <TttLink.h>

#include "GameRecorder.h"

namespace tttnode {

// Saved-data format (kDataVersion in the README), not the firmware version.
// Same record layout as the Cardputer trainer's version 4.
constexpr uint16_t kDataVersion = 4;
constexpr const char* kChampionKey = "champ";
// The rival model (step 1e) has its own record and version.
constexpr const char* kRivalKey = "rival";
constexpr uint16_t kRivalVersion = 1;
// Flash wears out with writes, so improvements are saved at most every 15 minutes.
constexpr uint32_t kSaveMinIntervalMs = neuroevo::kAutoSaveMinIntervalMs;
// kajjeb's choice (2026-12-07): nodes vary their play by sometimes taking their
// second-best move. 20 percent is a first guess, changed over serial ("vary 30").
constexpr uint8_t kDefaultVariety = 20;

class NodeTrainer {
public:
    // About 60 KB (the solved table and scratch in ttt::Context), so keep the
    // trainer in static memory, not on the stack.
    NodeTrainer(neuroevo::Storage& storage, uint32_t seed);

    // Solves the game (a second or two on the board), then resumes the saved
    // champion or starts from random networks. Returns true if one was loaded.
    bool begin();

    // One generation. Moves to phase 2 when ready and saves the champion
    // when it improved (at most every kSaveMinIntervalMs) or the phase changed.
    // Returns true when the champion improved.
    bool step(uint32_t nowMs);

    // The champion's move for `you` (+1 X, -1 O); taken cells are never picked.
    // With variety above 0, that percent of moves is the champion's
    // second-ranked move instead of its best, so tournament games differ
    // (a fixed network would otherwise play the same game every time).
    // Also records the opponent's move that led to this board (step 1e).
    int pick(const int8_t* board, int8_t you);
    // The final board of a game (end-of-game notice): records the opponent's
    // last move, often the one that decided the game.
    void gameOver(const int8_t* board, int8_t you);

    // Step 1e, learning the rival's habits. With learning on, phase 2 adds the
    // rival score (ttt::rivalScore) to the fitness once a move has been seen.
    // Moves are recorded either way, so turning it on later uses them at once.
    void setLearning(bool on);
    bool learning() const { return learn_; }
    const ttt::Rival& rival() const { return rival_; }
    uint32_t rivalMovesSeen() const { return rivalMoves_; }   // since boot
    // The champion's score against the rival model, 0..1000 (0 when no model yet).
    uint16_t rivalScore();

    // Percent of moves played as the second choice, 0..100 (0 = always the best).
    void setVariety(uint8_t percent) {
        variety_ = percent > 100 ? 100 : percent;
        if (scoreAsPlayed_) rivalChanged_ = true;   // the fitness counts the second choices: re-score
    }
    // Score networks as the node really plays: the fitness also counts the
    // second choices it makes `variety` percent of the time (ttt::Context::vary).
    void setScoreAsPlayed(bool on) {
        if (on != scoreAsPlayed_) rivalChanged_ = true;
        scoreAsPlayed_ = on;
    }
    bool scoreAsPlayed() const { return scoreAsPlayed_; }
    uint8_t variety() const { return variety_; }
    uint32_t secondChoices() const { return secondChoices_; }   // moves played as second choice so far

    // The champion's scores for the status report. Worked out again only
    // after the champion changed (each call to the scorers costs about one
    // fitness evaluation).
    tttlink::NodeLink::Training training(uint16_t freeHeapKb);

    void save(uint32_t nowMs);   // the champion only
    // The rival model, about 1 KB. Call once per tournament (when it ends),
    // not after every game, to spare the flash. Writes only if it changed.
    void saveRival();
    void reset();   // forget the champion and the rival model: random networks, phase 1, nothing saved

    ttt::Evo& evo() { return evo_; }
    // The scoring Context, for the loop core of a two-core scorer; a second
    // core gets its own copy (ttt::syncScoring keeps it in step).
    ttt::Context& context() { return ctx_; }
    const ttt::Genome& champion() const { return evo_.champion(); }
    int phase() const { return ctx_.phase; }
    uint32_t generations() const { return evo_.generations(); }
    bool unsaved() const { return unsaved_; }
    uint32_t saves() const { return saves_; }

private:
    neuroevo::Storage& storage_;
    neuroevo::Rng rng_;       // evolution
    neuroevo::Rng playRng_;   // ties between equally scored moves in real games
    ttt::Context ctx_;
    ttt::Evo evo_;
    uint32_t lastSaveMs_ = 0, saves_ = 0;
    bool unsaved_ = false, scoresStale_ = true;
    uint16_t defence_ = 0, randomScore_ = 0;
    uint8_t variety_ = kDefaultVariety;
    uint32_t secondChoices_ = 0;
    GameRecorder recorder_;
    ttt::Rival rival_;
    bool learn_ = true;
    // On by default: in the PC simulation (900-game tournaments, two node
    // pairs) it cut a node's losses from about 32-37 to 24-28 percent.
    bool scoreAsPlayed_ = true;
    bool rivalChanged_ = false;   // the fitness changed (rival, learning, vary): re-score before the next generation
    bool rivalUnsaved_ = false;
    uint32_t rivalMoves_ = 0;
    uint16_t rivalScore_ = 0;

    int choose(const int8_t* board, int8_t you);   // the move itself, see pick()
    void record(const int8_t* board, int8_t you, bool over);
    void useRival();   // point the fitness at the model (or not) and re-score
    void loadRival();
};

}  // namespace tttnode
