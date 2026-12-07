#pragma once
#include <stddef.h>
#include <stdint.h>

#include "Rng.h"

namespace neuroevo {

// int8 is enough for these networks; the limit is symmetric so negation never overflows.
constexpr int kWeightLimit = 127;

inline int8_t clampWeight(int v) {
    if (v > kWeightLimit) return kWeightLimit;
    if (v < -kWeightLimit) return -kWeightLimit;
    return (int8_t)v;
}

// A genome is one network's weights and biases as a flat list of N bytes,
// plus its fitness (its score: higher is better). The engine never looks
// inside: the meaning of each byte belongs to whoever decodes it (e.g. Mlp).
// Genome<N> is a template: N is fixed at compile time, e.g. Genome<81> for 9-6-3.
template <size_t N>
struct Genome {
    static constexpr size_t kSize = N;
    int8_t w[N];       // w = weights (biases included)
    int32_t fitness;
};

// Mutation = changing a few weights of a child by a small random amount.
// Each child picks one step size and one mutation rate, so the population
// mixes small tweaks with large jumps. Step size 1 made results worse in the
// Tic-Tac-Toe runs, so it is not in the default set.
struct MutationConfig {
    const int* steps;          // how far a changed weight moves, +-step
    int numSteps;              // how many entries in steps
    const int* permille;       // share of weights changed, per thousand (5 = 0.5 %)
    int numPermille;           // how many entries in permille
};

inline const MutationConfig& defaultMutation() {
    static const int kSteps[] = {2, 4, 8, 16};
    static const int kPermille[] = {5, 10, 20, 50, 100};
    static const MutationConfig cfg = {kSteps, 4, kPermille, 5};
    return cfg;
}

// Bigger jumps for stall mode A (see Evolution.h, StallMode): steps up to 64
// and up to 20 % of the weights, to climb out of a spot where the normal
// small changes no longer find anything better.
inline const MutationConfig& bigMutation() {
    static const int kSteps[] = {8, 16, 32, 64};
    static const int kPermille[] = {20, 50, 100, 200};
    static const MutationConfig cfg = {kSteps, 4, kPermille, 4};
    return cfg;
}

// Walks the genome in order. The random draws are made in a fixed sequence,
// so a run is reproducible from its seed.
template <size_t N>
void mutate(Genome<N>& g, Rng& rng, const MutationConfig& cfg = defaultMutation()) {
    int r = cfg.steps[rng.range(0, cfg.numSteps)];         // step size for this child
    int pm = cfg.permille[rng.range(0, cfg.numPermille)];  // share changed, per thousand
    for (size_t i = 0; i < N; i++)
        if (rng.range(0, 1000) < pm) g.w[i] = clampWeight(g.w[i] + rng.range(-r, r + 1));
    g.fitness = 0;   // stale once the weights change
}

// Random starting weights in -limit..limit.
template <size_t N>
void randomize(Genome<N>& g, Rng& rng, int limit = 16) {
    for (size_t i = 0; i < N; i++) g.w[i] = (int8_t)rng.range(-limit, limit + 1);
    g.fitness = 0;
}

}  // namespace neuroevo
