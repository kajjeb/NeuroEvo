#pragma once
// The player node's own network, hardware-free: trains it with the engine
// (same two-phase curriculum as the Cardputer trainer), keeps the champion
// (the best network so far) in storage, and picks moves with it when the
// gateway asks. The firmware (src/node/) adds the radio, serial and timing.
#include <stdint.h>

#include <NeuroEvo.h>
#include <TicTacToe.h>
#include <TttLink.h>

namespace tttnode {

// Saved-data format (kDataVersion in the README), not the firmware version.
// Same record layout as the Cardputer trainer's version 4.
constexpr uint16_t kDataVersion = 4;
constexpr const char* kChampionKey = "champ";
// Flash wears out with writes, so improvements are saved at most every 30 s.
constexpr uint32_t kSaveMinIntervalMs = 30000;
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
    int pick(const int8_t* board, int8_t you);

    // Percent of moves played as the second choice, 0..100 (0 = always the best).
    void setVariety(uint8_t percent) { variety_ = percent > 100 ? 100 : percent; }
    uint8_t variety() const { return variety_; }
    uint32_t secondChoices() const { return secondChoices_; }   // moves played as second choice so far

    // The champion's scores for the status report. Worked out again only
    // after the champion changed (each call to the scorers costs about one
    // fitness evaluation).
    tttlink::NodeLink::Training training(uint16_t freeHeapKb);

    void save(uint32_t nowMs);
    void reset();   // forget the champion: random networks, phase 1, nothing saved

    ttt::Evo& evo() { return evo_; }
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
};

}  // namespace tttnode
