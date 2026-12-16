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

// The rival record: a small header, then the model. FNV-1a checksum
// (Fowler-Noll-Vo, a simple byte hash) so a damaged record is ignored.
struct RivalRecord {
    uint16_t version;
    uint16_t size;   // sizeof(ttt::Rival): a firmware with another model size ignores it
    uint32_t checksum;
    ttt::Rival rival;
};

static uint32_t fnv1a(const void* data, size_t n) {
    const uint8_t* p = (const uint8_t*)data;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

void NodeTrainer::loadRival() {
    rival_.clear();
    static RivalRecord r;   // about 1 KB: static, not on the stack
    if (storage_.read(kRivalKey, &r, sizeof r) != sizeof r) return;
    if (r.version != kRivalVersion || r.size != sizeof(ttt::Rival)) return;
    if (r.checksum != fnv1a(&r.rival, sizeof r.rival) || r.rival.used > ttt::Rival::kSlots) return;
    rival_ = r.rival;
}

void NodeTrainer::useRival() {
    ctx_.rival = learn_ ? &rival_ : nullptr;
    // Phase 1 (defence first) keeps scoring the best moves only.
    ctx_.vary = scoreAsPlayed_ && ctx_.phase == 2 ? variety_ : 0;
    rivalChanged_ = false;
    scoresStale_ = true;
}

bool NodeTrainer::begin() {
    ttt::setup(ctx_);
    loadRival();
    ttt::Genome saved;
    neuroevo::ChampionMeta meta = {};
    bool loaded = neuroevo::loadChampion(storage_, kChampionKey, kDataVersion, saved, meta);
    if (loaded) ctx_.phase = meta.phase == 2 ? 2 : 1;
    useRival();   // after the phase, before init(): the first scores already count the rival
    if (loaded) {
        evo_.setGenerations(meta.generations);
        evo_.init(&saved);
    } else {
        evo_.init();
    }
    scoresStale_ = true;
    return loaded;
}

bool NodeTrainer::step(uint32_t nowMs) {
    if (rivalChanged_) {
        // New games seen (or learning switched): the fitness changed, so the
        // parents' old scores no longer compare with their children's.
        useRival();
        evo_.reevaluate();
    }
    bool improved = evo_.step();
    if (improved) {
        unsaved_ = true;
        scoresStale_ = true;
    }
    if (ttt::maybeAdvancePhase(evo_, ctx_)) {
        scoresStale_ = true;
        if (scoreAsPlayed_) rivalChanged_ = true;   // phase 2 counts the second choices too
        save(nowMs);   // a phase change is costly to redo: keep it at once
    } else if (unsaved_ && nowMs - lastSaveMs_ >= kSaveMinIntervalMs) {
        save(nowMs);
    }
    return improved;
}

void NodeTrainer::record(const int8_t* board, int8_t you, bool over) {
    OpponentMove m;
    if (!recorder_.seen(board, you, over, m)) return;
    rival_.add(ttt::boardCode(m.before), m.cell);
    rivalMoves_++;
    rivalChanged_ = true;
    rivalUnsaved_ = true;
}

void NodeTrainer::gameOver(const int8_t* board, int8_t you) { record(board, you, true); }

void NodeTrainer::setLearning(bool on) {
    if (on != learn_) rivalChanged_ = true;
    learn_ = on;
}

uint16_t NodeTrainer::rivalScore() {
    if (rival_.used == 0) return 0;
    const ttt::Rival* before = ctx_.rival;
    ctx_.rival = &rival_;   // scored even with learning off, to compare the nodes
    uint16_t s = uint16_t(ttt::rivalScore(evo_.champion(), ctx_));
    ctx_.rival = before;
    return s;
}

int NodeTrainer::pick(const int8_t* board, int8_t you) {
    record(board, you, false);
    int cell = choose(board, you);
    recorder_.played(board, cell, you);
    return cell;
}

int NodeTrainer::choose(const int8_t* board, int8_t you) {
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
        // The status shows best-move scores, comparable with the Cardputer
        // and with earlier versions; the fitness may also count second choices.
        uint8_t vary = ctx_.vary;
        ctx_.vary = 0;
        defence_ = uint16_t(ttt::defenceScore(evo_.champion(), ctx_));
        randomScore_ = ctx_.phase == 2 ? uint16_t(ttt::randomScore(evo_.champion(), ctx_)) : 0;   // spec: 0 in phase 1
        ctx_.vary = vary;
        scoresStale_ = false;
    }
    tttlink::NodeLink::Training t;
    t.phase = uint8_t(ctx_.phase);
    t.generation = evo_.generations();
    t.defence = defence_;
    t.randomScore = randomScore_;
    t.freeHeapKb = freeHeapKb;
    t.vary = variety_;
    return t;
}

void NodeTrainer::save(uint32_t nowMs) {
    neuroevo::ChampionMeta meta = {evo_.generations(), uint8_t(ctx_.phase), {0, 0, 0}};
    if (neuroevo::saveChampion(storage_, kChampionKey, kDataVersion, evo_.champion(), meta)) saves_++;
    lastSaveMs_ = nowMs;
    unsaved_ = false;
}

void NodeTrainer::saveRival() {
    if (!rivalUnsaved_) return;
    static RivalRecord r;   // about 1 KB: static, not on the stack
    r.version = kRivalVersion;
    r.size = sizeof(ttt::Rival);
    r.rival = rival_;
    r.checksum = fnv1a(&r.rival, sizeof r.rival);
    if (storage_.write(kRivalKey, &r, sizeof r)) saves_++;
    rivalUnsaved_ = false;
}

void NodeTrainer::reset() {
    storage_.clear();
    rival_.clear();
    rivalUnsaved_ = false;
    useRival();
    ctx_.phase = 1;
    evo_.setGenerations(0);
    evo_.init();
    unsaved_ = false;
    scoresStale_ = true;
}

}  // namespace tttnode
