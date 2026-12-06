#pragma once
#include <stddef.h>
#include <stdint.h>

#include "Genome.h"
#include "Rng.h"

namespace neuroevo {

// MLP = Multi-Layer Perceptron, the classic small neural network. "Perceptron"
// is the old name for one artificial neuron; "multi-layer" because there is a
// hidden layer between the inputs and the outputs:
//
//   IN inputs  ->  HIDDEN neurons (ReLU)  ->  OUT outputs
//
// Each neuron adds up (input x weight) for every input, adds its own bias, and
// passes the total on. ReLU (Rectified Linear Unit) is the hidden neurons'
// rule: a negative total becomes 0. That bend is what lets the network learn
// more than a straight-line rule. Outputs have no ReLU: the raw totals
// ("logits") are compared and the highest wins.
//
// Mlp<IN, HIDDEN, OUT> is a template: the sizes in the angle brackets are
// filled in at compile time, e.g. Mlp<18, 16, 9> for Tic-Tac-Toe or
// Mlp<9, 6, 3> for a Bobiverse probe. Weights and biases are int8 (-127..127);
// sums are int32 so they cannot overflow.
//
// Order of the numbers in the genome (neuron by neuron, "neuron-major"):
//   hidden neuron 0: IN weights, bias | hidden neuron 1: IN weights, bias | ...
//   output neuron 0: HIDDEN weights, bias | output neuron 1: ...
// Mutation walks the genome in that order, which keeps the random-draw sequence of the
// original Tic-Tac-Toe sketch (and so its results for a given seed).
template <int IN, int HIDDEN, int OUT>
struct Mlp {
    static constexpr int kIn = IN, kHidden = HIDDEN, kOut = OUT;
    // "Stride" = how many numbers one neuron takes in the genome, i.e. the
    // jump from the start of one neuron's block to the next: its weights + 1 bias.
    static constexpr size_t kHiddenStride = IN + 1;
    static constexpr size_t kOutStride = HIDDEN + 1;
    // Where the output neurons start: right after all the hidden neurons.
    static constexpr size_t kOutBase = (size_t)HIDDEN * kHiddenStride;
    // Total weights and biases: 457 for 18-16-9, 81 for 9-6-3.
    static constexpr size_t kParams = kOutBase + (size_t)OUT * kOutStride;
    using G = Genome<kParams>;   // the genome type that fits this network

    // Worst case with int8 inputs and weights must fit in int32; int16 overflowed in the original sketch.
    static constexpr int64_t kMaxHidden = (int64_t)IN * 127 * 127 + 127;
    static_assert(kMaxHidden * HIDDEN * 127 + 127 < INT32_MAX,
                  "network too wide for int32 sums: scale the hidden layer down");
    static_assert(OUT <= 32, "outMask is 32 bits");

    // Named access to one number in the genome. Letters used throughout:
    // i = input, h = hidden neuron, o = output neuron.
    // hiddenWeight(g, h, i) = weight from input i into hidden neuron h.
    static int8_t& hiddenWeight(G& g, int h, int i) { return g.w[h * kHiddenStride + i]; }
    static int8_t& hiddenBias(G& g, int h) { return g.w[h * kHiddenStride + IN]; }
    static int8_t& outWeight(G& g, int o, int h) { return g.w[kOutBase + o * kOutStride + h]; }
    static int8_t& outBias(G& g, int o) { return g.w[kOutBase + o * kOutStride + HIDDEN]; }

    // Fills out[OUT]. Outputs whose bit is clear in outMask are skipped (left
    // untouched), e.g. occupied squares, which saves work on small chips.
    static void forward(const G& g, const int8_t* in, int32_t* out, uint32_t outMask = 0xFFFFFFFFu) {
        int32_t hidden[HIDDEN];
        // p walks through the genome one neuron block at a time; s is the running sum.
        const int8_t* p = g.w;
        for (int h = 0; h < HIDDEN; h++, p += kHiddenStride) {
            int32_t s = p[IN];   // start from the bias, which sits after the IN weights
            for (int i = 0; i < IN; i++)
                if (in[i]) s += (int32_t)p[i] * in[i];   // inputs are often sparse 0/1
            hidden[h] = s > 0 ? s : 0;   // ReLU
        }
        for (int o = 0; o < OUT; o++, p += kOutStride) {
            if (!(outMask & (1u << o))) continue;
            int32_t s = p[HIDDEN];
            for (int h = 0; h < HIDDEN; h++) s += hidden[h] * (int32_t)p[h];
            out[o] = s;
        }
    }

    // Same result as forward() when every input is 0 or 1, given only the
    // indices of the inputs that are 1. Board games have few pieces on the
    // board, so this skips most of the first layer: the evaluation is the
    // inner loop of training.
    static void forwardBinary(const G& g, const uint8_t* active, int numActive, int32_t* out,
                              uint32_t outMask = 0xFFFFFFFFu) {
        int32_t hidden[HIDDEN];
        const int8_t* p = g.w;
        for (int h = 0; h < HIDDEN; h++, p += kHiddenStride) {
            int32_t s = p[IN];
            // input x weight is just the weight when the input is 1
            for (int k = 0; k < numActive; k++) s += p[active[k]];
            hidden[h] = s > 0 ? s : 0;
        }
        for (int o = 0; o < OUT; o++, p += kOutStride) {
            if (!(outMask & (1u << o))) continue;
            int32_t s = p[HIDDEN];
            for (int h = 0; h < HIDDEN; h++) s += hidden[h] * (int32_t)p[h];
            out[o] = s;
        }
    }

    // Weights in +-weightLimit, biases in +-biasLimit, drawn in layout order.
    static void randomize(G& g, Rng& rng, int weightLimit = 16, int biasLimit = 8) {
        for (int h = 0; h < HIDDEN; h++) {
            for (int i = 0; i < IN; i++) hiddenWeight(g, h, i) = (int8_t)rng.range(-weightLimit, weightLimit + 1);
            hiddenBias(g, h) = (int8_t)rng.range(-biasLimit, biasLimit + 1);
        }
        for (int o = 0; o < OUT; o++) {
            for (int h = 0; h < HIDDEN; h++) outWeight(g, o, h) = (int8_t)rng.range(-weightLimit, weightLimit + 1);
            outBias(g, o) = (int8_t)rng.range(-biasLimit, biasLimit + 1);
        }
        g.fitness = 0;
    }
};

}  // namespace neuroevo
