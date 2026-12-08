#include "NodeTrainer.h"

namespace tttnode {

NodeTrainer::NodeTrainer(neuroevo::Storage& storage, uint32_t seed)
    : storage_(storage), rng_(seed), playRng_(seed ^ 0x9E3779B9u), evo_(ttt::fitness, &ctx_, rng_, ttt::randomInit) {
    // Stall-breaker A (bigger mutation steps once the champion has not improved
    // for 10000 generations), the Cardputer trainer's default since PR 24.
    neuroevo::StallConfig stall;
    stall.mode = neuroevo::StallMode::kBigSteps;
    evo_.setStall(stall);
}

bool NodeTrainer::begin() {
    ttt::setup(ctx_);
    ttt::Genome saved;
    neuroevo::ChampionMeta meta = {};
    bool loaded = neuroevo::loadChampion(storage_, kChampionKey, kDataVersion, saved, meta);
    if (loaded) {
        ctx_.phase = meta.phase == 2 ? 2 : 1;
        evo_.setGenerations(meta.generations);
        evo_.init(&saved);
    } else {
        evo_.init();
    }
    scoresStale_ = true;
    return loaded;
}

bool NodeTrainer::step(uint32_t nowMs) {
    bool improved = evo_.step();
    if (improved) {
        unsaved_ = true;
        scoresStale_ = true;
    }
    if (ttt::maybeAdvancePhase(evo_, ctx_)) {
        scoresStale_ = true;
        save(nowMs);   // a phase change is costly to redo: keep it at once
    } else if (unsaved_ && nowMs - lastSaveMs_ >= kSaveMinIntervalMs) {
        save(nowMs);
    }
    return improved;
}

int NodeTrainer::pick(const int8_t* board, int8_t you) {
    int8_t mv[9];
    int32_t score[9];
    int n = ttt::netRankedMoves(evo_.champion(), board, you, mv, score);
    if (n == 0) return -1;
    int best = 1;   // moves tied for the best score
    while (best < n && score[best] == score[0]) best++;
    if (best < n && variety_ > 0 && playRng_.range(0, 100) < variety_) {
        // second choice: the next score down, at random among equal ones
        int second = best + 1;
        while (second < n && score[second] == score[best]) second++;
        secondChoices_++;
        return mv[best + playRng_.range(0, second - best)];
    }
    return mv[playRng_.range(0, best)];
}

tttlink::NodeLink::Training NodeTrainer::training(uint16_t freeHeapKb) {
    if (scoresStale_) {
        defence_ = uint16_t(ttt::defenceScore(evo_.champion(), ctx_));
        randomScore_ = ctx_.phase == 2 ? uint16_t(ttt::randomScore(evo_.champion(), ctx_)) : 0;   // spec: 0 in phase 1
        scoresStale_ = false;
    }
    tttlink::NodeLink::Training t;
    t.phase = uint8_t(ctx_.phase);
    t.generation = evo_.generations();
    t.defence = defence_;
    t.randomScore = randomScore_;
    t.freeHeapKb = freeHeapKb;
    return t;
}

void NodeTrainer::save(uint32_t nowMs) {
    neuroevo::ChampionMeta meta = {evo_.generations(), uint8_t(ctx_.phase), {0, 0, 0}};
    if (neuroevo::saveChampion(storage_, kChampionKey, kDataVersion, evo_.champion(), meta)) saves_++;
    lastSaveMs_ = nowMs;
    unsaved_ = false;
}

void NodeTrainer::reset() {
    storage_.clear();
    ctx_.phase = 1;
    evo_.setGenerations(0);
    evo_.init();
    unsaved_ = false;
    scoresStale_ = true;
}

}  // namespace tttnode
