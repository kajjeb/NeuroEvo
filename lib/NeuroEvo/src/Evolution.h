#pragma once
#include <stddef.h>
#include <stdint.h>

#include "Genome.h"
#include "Rng.h"

namespace neuroevo {

// Elitist (MU + LAMBDA) evolution strategy: each generation mutates random
// parents into LAMBDA children, scores them, and keeps the best MU of
// parents and children together. On equal fitness a child beats a parent,
// so the search can drift across flat regions instead of freezing.
//
// Words: MU (the Greek letter mu) = number of parents kept, 8 by default.
// LAMBDA (lambda) = number of children made per generation, 32 by default.
// "(mu + lambda)" is the textbook name: parents and children compete together.
// "Elitist" = the best genome is never lost, only replaced by a better one.
// Generation = one round of make children, score them, keep the best.
// Champion = the best genome so far (parent 0).
//
// Evolution<N, MU, LAMBDA> is a template: N is the genome size (Mlp's kParams).
//
// Stall = generations since the champion last improved. Two optional
// "stall-breakers" kick in once the stall reaches StallConfig::triggerGens:
//   A (kBigSteps): children are mutated with bigger steps (bigMutation) for
//      as long as the stall lasts. Back to normal steps once the champion improves.
//   B (kRestart): parents 1..MU-1 are thrown away and replaced by far-off
//      copies of the champion (mutated three times with big steps), then again
//      every restartEvery stalled generations. The champion itself is kept.
// Off (the default) behaves exactly as before: same random draws, same results.
//
// The engine knows nothing about the task. Fitness is a callback; anything it
// needs (solved tables, scenarios, curriculum phase) travels in `ctx`.
enum class StallMode : uint8_t { kOff = 0, kBigSteps = 1, kRestart = 2 };

struct StallConfig {
    StallMode mode = StallMode::kOff;
    uint32_t triggerGens = 10000;    // stall length that switches the stall-breaker on
    uint32_t restartEvery = 2000;    // mode B: stalled generations between restarts
    const MutationConfig* big = &bigMutation();   // the bigger steps used by A and B
};

template <size_t N, int MU = 8, int LAMBDA = 32>
class Evolution {
public:
    using G = Genome<N>;
    using FitnessFn = int32_t (*)(const G&, void* ctx);
    using InitFn = void (*)(G&, Rng&, void* ctx);   // random start for one genome
    // Not the gateway's hourly TICK: just a "let the firmware breathe" call.
    using TickFn = void (*)(void* ctx);              // called between evaluations (keyboard, watchdog)
    // Scores children[0..count) by setting each one's fitness, e.g. spread over
    // two cores. Every child must get the score the fitness callback would give.
    using BatchFn = void (*)(G* children, int count, void* user);

    Evolution(FitnessFn fitness, void* ctx, Rng& rng, InitFn init = nullptr)
        : fitness_(fitness), ctx_(ctx), rng_(rng), init_(init) {}

    void setMutation(const MutationConfig& cfg) { mutation_ = &cfg; }
    void setStall(const StallConfig& cfg) { stall_ = cfg; }
    const StallConfig& stallConfig() const { return stall_; }
    // True while a stall-breaker is acting (stall at or past the trigger).
    bool stallBreakerActive() const {
        return stall_.mode != StallMode::kOff && generationsSinceImprovement() >= stall_.triggerGens;
    }
    uint32_t restarts() const { return restarts_; }   // mode B restarts done so far
    void setTick(TickFn tick) { tick_ = tick; }
    // nullptr = score children one by one with the fitness callback (the default).
    // With a batch scorer the tick is not called; the scorer may call it itself.
    void setBatchScorer(BatchFn fn, void* user = nullptr) { batch_ = fn; batchUser_ = user; }

    // seed == nullptr: random start. Otherwise parent 0 is the seed and the
    // other parents are mutated copies of it (resume from a saved champion).
    void init(const G* seed = nullptr) {
        for (int i = 0; i < MU; i++) {
            if (seed) {
                parents_[i] = *seed;
                if (i > 0) mutate(parents_[i], rng_, *mutation_);
            } else if (init_) {
                init_(parents_[i], rng_, ctx_);
            } else {
                randomize(parents_[i], rng_);
            }
        }
        reevaluate();
    }

    // Re-score the parents, e.g. after the fitness function changed (curriculum phase).
    // Resets the improvement tracking, since old and new scores are not comparable.
    void reevaluate() {
        for (int i = 0; i < MU; i++) parents_[i].fitness = fitness_(parents_[i], ctx_);
        sortParents();
        bestEver_ = parents_[0].fitness;
        lastImproveGen_ = gens_;
    }

    // One generation. Returns true when the champion improved on the best seen so far.
    bool step() {
        const MutationConfig* mc = mutation_;
        if (stallBreakerActive()) {
            if (stall_.mode == StallMode::kBigSteps) mc = stall_.big;
            else if ((generationsSinceImprovement() - stall_.triggerGens) % stall_.restartEvery == 0) restartOthers();
        }
        if (batch_) {
            // All mutations first, then all scoring. The random draws happen in
            // the same order as below, so as long as fitness draws no random
            // numbers from rng_ the result is identical.
            for (int i = 0; i < LAMBDA; i++) {
                pool_[i] = parents_[rng_.range(0, MU)];
                mutate(pool_[i], rng_, *mc);
            }
            batch_(pool_, LAMBDA, batchUser_);
        } else {
            for (int i = 0; i < LAMBDA; i++) {
                pool_[i] = parents_[rng_.range(0, MU)];
                mutate(pool_[i], rng_, *mc);
                pool_[i].fitness = fitness_(pool_[i], ctx_);
                if (tick_) tick_(ctx_);
            }
        }
        for (int i = 0; i < MU; i++) pool_[LAMBDA + i] = parents_[i];

        // Stable sort of indices (idx) instead of moving whole genomes; children
        // come first in the pool so they win ties.
        int idx[LAMBDA + MU];
        for (int i = 0; i < LAMBDA + MU; i++) idx[i] = i;
        for (int i = 1; i < LAMBDA + MU; i++) {
            int x = idx[i], j = i - 1;
            while (j >= 0 && pool_[idx[j]].fitness < pool_[x].fitness) { idx[j + 1] = idx[j]; j--; }
            idx[j + 1] = x;
        }
        for (int i = 0; i < MU; i++) parents_[i] = pool_[idx[i]];
        gens_++;

        if (parents_[0].fitness > bestEver_) {
            bestEver_ = parents_[0].fitness;
            lastImproveGen_ = gens_;
            return true;
        }
        return false;
    }

    const G& champion() const { return parents_[0]; }
    const G& parent(int i) const { return parents_[i]; }
    uint32_t generations() const { return gens_; }
    void setGenerations(uint32_t g) { gens_ = g; lastImproveGen_ = g; }   // when resuming from flash
    // Pretend the champion has not improved for `gens` generations, e.g. when
    // restarting from a snapshot that was saved during a long stall.
    // Unsigned subtraction wraps around, so the stall reads `gens` even when
    // fewer generations than that have run.
    void markStalled(uint32_t gens) { lastImproveGen_ = gens_ - gens; }
    uint32_t generationsSinceImprovement() const { return gens_ - lastImproveGen_; }
    int32_t bestFitness() const { return bestEver_; }

private:
    // Mode B: replace every parent but the champion with a far-off copy of it.
    // The champion and the best-so-far score are untouched, so nothing is lost.
    void restartOthers() {
        for (int i = 1; i < MU; i++) {
            parents_[i] = parents_[0];
            for (int k = 0; k < 3; k++) mutate(parents_[i], rng_, *stall_.big);
            parents_[i].fitness = fitness_(parents_[i], ctx_);
        }
        sortParents();
        restarts_++;
    }

    void sortParents() {   // descending, stable
        for (int i = 1; i < MU; i++) {
            G x = parents_[i];
            int j = i - 1;
            while (j >= 0 && parents_[j].fitness < x.fitness) { parents_[j + 1] = parents_[j]; j--; }
            parents_[j + 1] = x;
        }
    }

    // Names ending in _ are this class's private variables.
    FitnessFn fitness_;
    void* ctx_;          // the application's data, handed back to fitness_ untouched
    Rng& rng_;
    InitFn init_;
    TickFn tick_ = nullptr;
    BatchFn batch_ = nullptr;
    void* batchUser_ = nullptr;
    const MutationConfig* mutation_ = &defaultMutation();

    G parents_[MU];         // sorted best first: parents_[0] is the champion
    G pool_[LAMBDA + MU];   // scratch: this generation's children, then the parents, for sorting
    uint32_t gens_ = 0;     // generations run so far
    uint32_t lastImproveGen_ = 0;   // generation of the last champion improvement (for the stall count)
    int32_t bestEver_ = 0;
    StallConfig stall_;       // stall-breaker settings, off by default
    uint32_t restarts_ = 0;   // mode B restarts so far
};

}  // namespace neuroevo
