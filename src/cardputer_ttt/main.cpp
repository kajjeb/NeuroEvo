// Tic-Tac-Toe trainer for the M5Stack Cardputer, on the NeuroEvo library.
// Same behaviour as reference/TicTacToe_ANN_M5StackV3_learning.ino: the
// training itself lives in lib/TicTacToe; this file is only screen, keys and flash.
//
// Keys:  W = toggle TRAIN / WATCH   B = run sampled benchmark   S = save now
//        T = time one generation's fitness and the forward pass inside it
//        D = time one generation's fitness on one core, then split over both cores
//        C = switch training between two cores and one (compare the speed)
//        T, D, B, S and C also work as characters sent over the serial port
//        R = reset training (press twice to confirm; wipes the saved champion,
//            the stall snapshot and the stall mode)
//        Stall-breakers (stall = generations since the champion improved):
//        M = cycle the stall mode: off -> A (bigger mutation steps) -> B (restart
//            the other parents around the champion) -> off. Kept in flash.
//            A is the default (it broke stalls fastest in the PC tests, PR 24).
//        K = keep the current champion as the stall snapshot (also done on its
//            own the first time the stall reaches 10000)
//        L = load the stall snapshot and train on from it (press twice), so
//            off, A and B can each be tried from the same starting point
//        X = print the champion and the snapshot on serial as NEVO text lines
//        M, K, X and L (twice) also work over serial
//
// Short names used here (rndW, mm, gensRate10, ctx2...) are explained in
// doc/glossary.md. Units at the end of a name: Ms = milliseconds,
// Us = microseconds; a trailing 10 means "times 10" (one decimal, no float).

// Firmware version <project>.<step>.<n>, see CHANGELOG.md. Raise n with each
// merged change to this firmware. Not kDataVersion, which is the saved format.
#define FW_VERSION "0.0.4"

#include <M5Cardputer.h>
#include <NeuroEvo.h>
#include <Preferences.h>
#include <PreferencesStorage.h>
#include <TicTacToe.h>
#if __has_include(<esp_random.h>)
#include <esp_random.h>   // ESP-IDF 5 (Arduino core 3); core 2 declares esp_random() via Arduino.h
#endif
#include <stdarg.h>

#include <atomic>

// 1 = score each generation's children on both cores (about 1.7x faster, same
// results; costs a second 59 KB Context). 0 = one core, as before.
#ifndef TTT_DUAL_CORE
#define TTT_DUAL_CORE 1
#endif

// Cardputer is 240x135 in landscape. 0 is right on this unit (checked on the device).
#define DISPLAY_ROTATION 0

// Where the champion lives in NVS (the ESP32's key-value flash area):
// namespace = a named drawer, key = the entry's name inside it.
static const char* kNamespace = "ttt_v4";   // v4: library record format (v3 was the sketch)
static const uint16_t kDataVersion = 4;     // saved-data format, not the firmware version
static const char* kKey = "champ";
static const char* kStallKey = "stall";     // stall snapshot: same record format as the champion
static const char* kModeKey = "smode";      // stall mode, one byte: 0 off, 1 A, 2 B
// The first time the stall reaches this, the champion is kept as the stall
// snapshot. It is also the stall count given to a loaded snapshot, so modes A
// and B act from its first generation.
static const uint32_t kStallSnapshotGens = 10000;

// At most one automatic flash write per 15 minutes, to spare the flash (see Persistence.h).
static const uint32_t kSaveMinIntervalMs = neuroevo::kAutoSaveMinIntervalMs;
static const uint32_t kPanelRefreshMs = 500;   // training screen redraw
static const uint32_t kWatchMoveMs = 450;      // pause between moves in WATCH mode
static const uint32_t kWatchEndMs = 1400;      // pause on the final board
static const uint32_t kBatteryReadMs = 10000;  // battery changes slowly: read it every 10 s, not every redraw
static const int kBenchGamesPerSide = 100;     // benchmark: games as X, then as O, per opponent

static ttt::Context ctx;   // ctx = context: solved table and DP scratch, about 59 KB
static neuroevo::Rng rng;
static neuroevo::PreferencesStorage storage(kNamespace);
static void pollInput(void*);
static void setStatus(const char* msg);
static ttt::Evo evo(ttt::fitness, &ctx, rng, ttt::randomInit);   // the population and its evolution loop

// Benchmark counts (B key): the champion plays sampled games against each opponent.
// Prefix = opponent: rnd = random, heu = heuristic (win, else block, else
// random), mm = minimax (the perfect player). Suffix = result for the network:
// W = win, D = draw, L = loss. So heuL = games lost to the heuristic player.
// There is no mmW: the perfect player cannot be beaten.
struct BenchResult {
    bool valid;   // false until the first benchmark has run
    uint16_t rndW, rndD, rndL, heuW, heuD, heuL, mmD, mmL, games;   // games = per opponent
};

// WATCH mode (W key): the champion plays one game at a time on screen.
struct WatchState {
    int8_t board[9];
    int player;   // whose turn: +1 = X (moves first), -1 = O
    bool netFirst;   // true: the network plays X
    ttt::Opponent opp;   // opponent this game
    bool over;
    int8_t result;   // +1 net won, 0 draw, -1 net lost
    uint16_t w, d, l;   // wins, draws, losses so far
    uint32_t gameNo;
};

static bool unsavedImprovement = false, savedOnce = false;
// Fitness of the champion in flash. Autosave only writes a better one, so
// loading the (weaker) stall snapshot never overwrites a better saved champion.
static int32_t savedFitness = INT32_MIN;
static bool haveSnapshot = false;   // a stall snapshot is in flash
static neuroevo::StallConfig stallCfg;
// Used until M picks another mode, and after a reset. A broke stalls fastest
// in the PC comparison (PR 24); kajjeb is checking it over longer runs.
static const neuroevo::StallMode kDefaultStallMode = neuroevo::StallMode::kBigSteps;
static uint32_t lastSaveMs = 0;
static bool watchMode = false;
static BenchResult lastBench = {};
static WatchState watch;

// Keyboard sets flags (cmd = command); they run at safe points between generations.
static bool cmdToggle = false, cmdBench = false, cmdSave = false, cmdReset = false, cmdProfile = false, cmdDual = false, cmdCores = false;
static bool cmdMode = false, cmdKeep = false, cmdLoad = false, cmdExport = false;
static uint32_t resetArmedMs = 0, loadArmedMs = 0;   // when R / L was pressed once (0 = not armed)
static char statusMsg[40] = "";
static uint32_t statusUntil = 0;

// Speed reading: generation count and time at the last reading ("mark"), and
// generations per second times 10 (25 = 2.5 gens/s).
static uint32_t lastPanelMs = 0, rateMarkGens = 0, rateMarkMs = 0, gensRate10 = 0;

// ---------------------------------------------------------------------------
// Persistence

static void saveChampion() {
    neuroevo::ChampionMeta meta = {evo.generations(), (uint8_t)ctx.phase, {0, 0, 0}};
    neuroevo::saveChampion(storage, kKey, kDataVersion, evo.champion(), meta);
    lastSaveMs = millis();
    unsavedImprovement = false;
    savedOnce = true;
    savedFitness = evo.champion().fitness;
}

// Weights trained by the v3 sketch: separate keys, layout w1[16][18], b1, w2[9][16], b2.
static bool loadLegacyV3(ttt::Genome& g, neuroevo::ChampionMeta& meta) {
    Preferences p;
    if (!p.begin("ttt_v3", true)) return false;
    int8_t w1[16][18], b1[16], w2[9][16], b2[9];
    bool ok = p.isKey("w1") && p.getUChar("ver", 0) == 3 && p.getBytes("w1", w1, sizeof w1) == sizeof w1 &&
              p.getBytes("b1", b1, sizeof b1) == sizeof b1 && p.getBytes("w2", w2, sizeof w2) == sizeof w2 &&
              p.getBytes("b2", b2, sizeof b2) == sizeof b2;
    if (ok) {
        for (int h = 0; h < 16; h++) {
            for (int i = 0; i < 18; i++) ttt::Net::hiddenWeight(g, h, i) = w1[h][i];
            ttt::Net::hiddenBias(g, h) = b1[h];
        }
        for (int o = 0; o < 9; o++) {
            for (int h = 0; h < 16; h++) ttt::Net::outWeight(g, o, h) = w2[o][h];
            ttt::Net::outBias(g, o) = b2[o];
        }
        meta.phase = p.getUChar("phase", 1) == 2 ? 2 : 1;
        meta.generations = p.getUInt("gens", 0);
    }
    p.end();
    return ok;
}

static void maybeAutosave() {
    if (!unsavedImprovement || millis() - lastSaveMs < kSaveMinIntervalMs) return;
    if (evo.champion().fitness > savedFitness) saveChampion();
    else unsavedImprovement = false;   // improved since the snapshot, but flash already holds better
}

// ---------------------------------------------------------------------------
// Stall-breakers and the stall snapshot

static const char* stallModeName(neuroevo::StallMode m) {
    return m == neuroevo::StallMode::kBigSteps ? "A" : m == neuroevo::StallMode::kRestart ? "B" : "off";
}

// Prints one genome as a NEVO line (GenomeText.h), to copy into the PC bench.
static void printGenome(const char* label, const ttt::Genome& g, const neuroevo::ChampionMeta& meta) {
    static char line[27 + 2 * ttt::Net::kParams];
    if (!neuroevo::genomeToText(g, kDataVersion, meta, line, sizeof line)) return;
    Serial.printf("[%s] ", label);
    Serial.println(line);
}

static void keepSnapshot(const char* why) {
    neuroevo::ChampionMeta meta = {evo.generations(), (uint8_t)ctx.phase, {0, 0, 0}};
    haveSnapshot = neuroevo::saveChampion(storage, kStallKey, kDataVersion, evo.champion(), meta);
    Serial.printf("[stall] snapshot kept (%s) at gen %lu, stall %lu, fitness %ld\n", why,
                  (unsigned long)evo.generations(), (unsigned long)evo.generationsSinceImprovement(),
                  (long)evo.champion().fitness);
    printGenome("snapshot", evo.champion(), meta);
    setStatus(haveSnapshot ? "stall snapshot kept" : "snapshot NOT saved");
}

// The first long stall is kept on its own, so there is always a fair start point.
static void maybeAutoSnapshot() {
    if (!haveSnapshot && ctx.phase == 2 && evo.generationsSinceImprovement() >= kStallSnapshotGens) keepSnapshot("auto");
}

static void loadSnapshot() {
    ttt::Genome snap;
    neuroevo::ChampionMeta meta = {};
    if (!neuroevo::loadChampion(storage, kStallKey, kDataVersion, snap, meta)) {
        setStatus("no stall snapshot (K)");
        return;
    }
    ctx.phase = meta.phase == 2 ? 2 : 1;
    evo.setGenerations(meta.generations);
    evo.init(&snap);
    evo.markStalled(kStallSnapshotGens);
    unsavedImprovement = false;
    rateMarkGens = evo.generations();
    rateMarkMs = millis();
    Serial.printf("[stall] snapshot loaded: gen %lu, fitness %ld, mode %s\n", (unsigned long)meta.generations,
                  (long)evo.champion().fitness, stallModeName(stallCfg.mode));
    setStatus("snapshot loaded");
}

static void setStallMode(neuroevo::StallMode m, bool store) {
    stallCfg.mode = m;
    evo.setStall(stallCfg);
    if (store) {
        uint8_t b = (uint8_t)m;
        storage.write(kModeKey, &b, 1);
    }
}

// ---------------------------------------------------------------------------
// Benchmark: sampled games, an independent check of the exact scores

static void runBenchmark() {
    BenchResult r = {};
    r.valid = true;
    const ttt::Genome& g = evo.champion();
    for (int side = 0; side < 2; side++) {
        for (int k = 0; k < kBenchGamesPerSide; k++) {
            int8_t x = ttt::playGame(g, side == 0, ttt::kRandom, ctx, rng);
            if (x > 0) r.rndW++; else if (x == 0) r.rndD++; else r.rndL++;
            x = ttt::playGame(g, side == 0, ttt::kHeuristic, ctx, rng);
            if (x > 0) r.heuW++; else if (x == 0) r.heuD++; else r.heuL++;
            x = ttt::playGame(g, side == 0, ttt::kPerfect, ctx, rng);
            if (x < 0) r.mmL++; else r.mmD++;
            pollInput(nullptr);
        }
    }
    r.games = 2 * kBenchGamesPerSide;
    lastBench = r;
}

// ---------------------------------------------------------------------------
// Two-core training. Core 0 runs a worker with its own Context copy (the solved
// table is read-only after setup; the DP scratch must not be shared). Both cores
// take the next unscored child from a shared counter, so the faster core simply
// does more. Each child's fitness does not depend on who scores it.

// FreeRTOS words: a task is a thread; a semaphore is a signal one core waits
// on (Take) until the other sends it (Give); std::atomic lets both cores bump
// the same counter without losing a count.
static ttt::Context* ctx2 = nullptr;   // core 0's Context; nullptr = one core
static bool dualOn = false;            // C toggles, to compare speeds without reflashing
static SemaphoreHandle_t workStart = nullptr, workDone = nullptr;
static ttt::Genome* workChildren = nullptr;   // this generation's children to score
static int workCount = 0;
static std::atomic<int> workNext(0);          // index of the next unscored child

static void scoreShared(ttt::Context* c, bool tick) {
    for (int i; (i = workNext.fetch_add(1)) < workCount;) {
        workChildren[i].fitness = ttt::fitness(workChildren[i], c);
        if (tick) pollInput(nullptr);
    }
}

static void trainWorker(void*) {
    for (;;) {
        xSemaphoreTake(workStart, portMAX_DELAY);
        scoreShared(ctx2, false);
        xSemaphoreGive(workDone);
    }
}

static void scoreTwoCores(ttt::Genome* children, int count, void*) {
    ctx2->phase = ctx.phase;
    workChildren = children;
    workCount = count;
    workNext.store(0);
    xSemaphoreGive(workStart);
    scoreShared(&ctx, true);   // the loop core keeps polling the keyboard
    xSemaphoreTake(workDone, portMAX_DELAY);
}

// Called after ttt::setup(). Falls back to one core if memory or the task is missing.
static void startDualCore() {
// Single-core chips (ESP32-S2, C3, C6) keep the plain loop: a second task would
// only share the one core and cost 59 KB.
#if TTT_DUAL_CORE && portNUM_PROCESSORS > 1
    ctx2 = (ttt::Context*)malloc(sizeof(ttt::Context));
    workStart = xSemaphoreCreateBinary();
    workDone = xSemaphoreCreateBinary();
    if (ctx2 && workStart && workDone) {
        memcpy(ctx2, &ctx, sizeof(ttt::Context));
        // Stack: fitness recursion is at most 9 moves deep with small frames.
        if (xTaskCreatePinnedToCore(trainWorker, "train0", 8192, nullptr, 1, nullptr, 0) == pdPASS) {
            evo.setBatchScorer(scoreTwoCores);
            dualOn = true;
            Serial.println("[boot] training on two cores");
            return;
        }
    }
    free(ctx2);
    ctx2 = nullptr;
    Serial.println("[boot] two cores unavailable, training on one");
#endif
}

// ---------------------------------------------------------------------------
// Profile (= measure where the time goes): is the forward pass worth speeding
// up (esp-nn)? On-device numbers only, because PC timings have misled us
// before. Prints to Serial and the status line.
// fwd = forward pass (running the network), mem = clearing memory (memset),
// Pct = percent, fitUs = time spent in fitness, in microseconds.

static void profilePhase(uint32_t& fwdPctOut, uint32_t& memPctOut) {
    const int kChildren = ttt::kLambda;   // one generation's worth of fitness calls
    const ttt::Genome& g = evo.champion();

    uint32_t evals0 = ctx.netEvals;
    uint32_t t0 = micros();
    // sink: results are added here so the compiler cannot skip the timed work.
    volatile int32_t sink = 0;
    for (int i = 0; i < kChildren; i++) sink = sink + ttt::fitness(g, &ctx);
    uint32_t fitUs = micros() - t0;
    uint32_t evals = ctx.netEvals - evals0;

    // The same number of forward passes alone, on a typical mid-game input:
    // 5 pieces on the board, 4 empty squares scored (averages seen in training).
    uint8_t active[5] = {0, 4, 9 + 2, 9 + 6, 8};
    const uint32_t mask = (1u << 1) | (1u << 3) | (1u << 5) | (1u << 7);
    int32_t out[9];
    t0 = micros();
    for (uint32_t i = 0; i < evals; i++) {
        active[0] = (uint8_t)(i & 1);   // vary the input a little
        ttt::Net::forwardBinary(g, active, 5, out, mask);
        asm volatile("" ::: "memory");  // keep the call inside the loop
        sink = sink + out[3];
    }
    uint32_t fwdUs = micros() - t0;

    // Phase 2 clears the DP table twice per child.
    uint32_t memUs = 0;
    if (ctx.phase == 2) {
        t0 = micros();
        for (int i = 0; i < 2 * kChildren; i++) {
            memset(ctx.dpMemo, 0xff, sizeof(ctx.dpMemo));
            asm volatile("" ::: "memory");
        }
        memUs = micros() - t0;
    }

    uint32_t fwdPct = fitUs ? (uint32_t)((uint64_t)fwdUs * 100 / fitUs) : 0;
    uint32_t memPct = fitUs ? (uint32_t)((uint64_t)memUs * 100 / fitUs) : 0;
    Serial.printf("[prof] phase %d  fitness x%d %lu us  net evals %lu  forward %lu us (%lu%%, %lu ns each)"
                  "  memset %lu us (%lu%%)\n",
                  ctx.phase, kChildren, (unsigned long)fitUs, (unsigned long)evals, (unsigned long)fwdUs,
                  (unsigned long)fwdPct, (unsigned long)(evals ? (uint64_t)fwdUs * 1000 / evals : 0),
                  (unsigned long)memUs, (unsigned long)memPct);
    fwdPctOut = fwdPct;
    memPctOut = memPct;
}

// Times both curriculum phases on the current champion by switching the
// phase for the test only, so no reset (and no lost champion) is needed.
static void runProfile() {
    int saved = ctx.phase;
    uint32_t f1, m1, f2, m2;
    ctx.phase = 1;
    profilePhase(f1, m1);
    ctx.phase = 2;
    profilePhase(f2, m2);
    ctx.phase = saved;
    char msg[40];
    snprintf(msg, sizeof msg, "fwd P1 %lu%% P2 %lu%% mem %lu%%", (unsigned long)f1, (unsigned long)f2,
             (unsigned long)m2);
    setStatus(msg);
    statusUntil = millis() + 10000;
}

// Dual-core retry. The old fast.ino split fitness over two cores and ran 14x
// slower on the device (cause never found). This times the same 32 fitness
// calls on one core, then 16 on each core, with the second core using its own
// copy of the Context so the cores share no writable memory. Same fitness sums
// on both runs check that the split is correct.

struct DualJob {
    const ttt::Genome* g;
    ttt::Context* ctx;
    int count;
    int64_t sum;
    uint32_t us;
    SemaphoreHandle_t done;
};

static int64_t fitnessBatch(const ttt::Genome& g, ttt::Context* c, int count) {
    int64_t sum = 0;
    for (int i = 0; i < count; i++) sum += ttt::fitness(g, c);
    return sum;
}

static void dualWorker(void* arg) {
    DualJob& j = *(DualJob*)arg;
    uint32_t t0 = micros();
    j.sum = fitnessBatch(*j.g, j.ctx, j.count);
    j.us = micros() - t0;
    xSemaphoreGive(j.done);
    vTaskDelete(NULL);
}

static void dualPhase(char* msg, size_t msgLen) {
    const int kChildren = ttt::kLambda;
    const ttt::Genome& g = evo.champion();

    // Internal RAM, not PSRAM: the Cardputer has none, and PSRAM would be slower.
    // Reuse the training worker's Context when there is one (training is paused
    // while this runs); otherwise borrow 59 KB for the test.
    bool own = ctx2 == nullptr;
    ttt::Context* c2 = own ? (ttt::Context*)malloc(sizeof(ttt::Context)) : ctx2;
    SemaphoreHandle_t done = xSemaphoreCreateBinary();
    if (!c2 || !done) {
        if (own) free(c2);
        if (done) vSemaphoreDelete(done);
        snprintf(msg, msgLen, "no memory ");
        return;
    }
    if (own) memcpy(c2, &ctx, sizeof(ttt::Context));   // solved table is read-only after setup
    c2->phase = ctx.phase;

    uint32_t t0 = micros();
    int64_t oneSum = fitnessBatch(g, &ctx, kChildren);
    uint32_t oneUs = micros() - t0;

    DualJob job = {&g, c2, kChildren / 2, 0, 0, done};
    t0 = micros();
    // Same priority as the loop task (1). Core 0 is otherwise idle: WiFi is off.
    bool started = xTaskCreatePinnedToCore(dualWorker, "fit0", 8192, &job, 1, NULL, 0) == pdPASS;
    int64_t mySum = fitnessBatch(g, &ctx, kChildren - job.count);
    uint32_t myUs = micros() - t0;
    if (started) xSemaphoreTake(done, portMAX_DELAY);
    uint32_t twoUs = micros() - t0;

    vSemaphoreDelete(done);
    if (own) free(c2);
    if (!started) {
        snprintf(msg, msgLen, "no task ");
        return;
    }

    bool same = mySum + job.sum == oneSum;
    uint32_t speedup10 = twoUs ? oneUs * 10 / twoUs : 0;
    Serial.printf("[dual] phase %d  1 core x%d %lu us  2 cores %lu us (core1 %lu us, core0 %lu us)"
                  "  speedup x%lu.%lu  results %s\n",
                  ctx.phase, kChildren, (unsigned long)oneUs, (unsigned long)twoUs, (unsigned long)myUs,
                  (unsigned long)job.us, (unsigned long)(speedup10 / 10), (unsigned long)(speedup10 % 10),
                  same ? "same" : "DIFFER");
    snprintf(msg, msgLen, "P%d x%lu.%lu%s ", ctx.phase, (unsigned long)(speedup10 / 10),
             (unsigned long)(speedup10 % 10), same ? "" : " BAD");
}

static void runDualProfile() {
    int saved = ctx.phase;
    char m1[48], m2[48], msg[104];   // roomy so gcc sees no truncation; setStatus keeps 39 chars
    ctx.phase = 1;
    dualPhase(m1, sizeof m1);
    ctx.phase = 2;
    dualPhase(m2, sizeof m2);
    ctx.phase = saved;
    snprintf(msg, sizeof msg, "2 cores %s%s", m1, m2);
    setStatus(msg);
    statusUntil = millis() + 10000;
}

// ---------------------------------------------------------------------------
// Battery
//
// The Cardputer (and ADV) measures its battery through a voltage divider on an
// ADC pin (ADC = analog-to-digital converter: turns a voltage into a number).
// M5Unified's Power class reads it: getBatteryVoltage() in mV (millivolts),
// getBatteryLevel() as 0..100 %, worked out from the voltage (about 3.3 V = 0 %,
// 4.15 V = 100 %), or a negative number when there is no reading.
// The board has no charger status line, so "charging" cannot be shown; while USB
// is plugged in the voltage rises and the level reads high (often 100 %).

static int32_t batteryPct = -1;    // last level, -1 = not read yet / no reading
static int32_t batteryMv = 0;      // last voltage in millivolts
static uint32_t batteryReadMs = 0; // when it was last read

// Reads the battery at most every kBatteryReadMs; cheap to call on every redraw.
static void updateBattery(bool force = false) {
    uint32_t now = millis();
    if (!force && batteryReadMs != 0 && now - batteryReadMs < kBatteryReadMs) return;
    batteryReadMs = now;
    batteryPct = M5.Power.getBatteryLevel();
    batteryMv = M5.Power.getBatteryVoltage();
}

// Writes the battery as text, e.g. "BAT 87%", or "BAT --" when there is no reading.
static const char* batteryText() {
    static char buf[12];
    if (batteryPct < 0) snprintf(buf, sizeof buf, "BAT --");
    else snprintf(buf, sizeof buf, "BAT %d%%", (int)batteryPct);
    return buf;
}

// ---------------------------------------------------------------------------
// Display

static void setStatus(const char* msg) {
    strncpy(statusMsg, msg, sizeof(statusMsg) - 1);
    statusMsg[sizeof(statusMsg) - 1] = 0;
    statusUntil = millis() + 3000;
}

// Overwrites a line in place (black background, padded) so there is no flicker.
static void drawLine(int x, int y, uint16_t color, const char* fmt, ...) {
    char buf[48];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    M5Cardputer.Display.setTextColor(color, BLACK);
    M5Cardputer.Display.setCursor(x, y);
    M5Cardputer.Display.print(buf);
    int padTo = (240 - x) / 6 - 1;
    for (int n = (int)strlen(buf); n < padTo; n++) M5Cardputer.Display.print(' ');
}

static void drawTrainPanel() {
    M5Cardputer.Display.setTextSize(1);
    const ttt::Genome& champ = evo.champion();
    int mm = ttt::defenceScore(champ, ctx);   // vs the minimax (perfect) player, 0..10000
    int rs = ttt::randomScore(champ, ctx);    // vs the random player, 0..1000
    int loss = ttt::kDefenceScale - mm;       // in 1/100 of a percent

    updateBattery();
    // Header: mode, firmware version, then battery. "PH" = phase, kept short so
    // everything fits the 39 characters of one line.
    drawLine(5, 5, ORANGE, "TRAIN PH%d %s  v" FW_VERSION "  %s", ctx.phase,
             ctx.phase == 1 ? "DEFENCE" : "ATTACK", batteryText());
    M5Cardputer.Display.drawFastHLine(0, 17, 240, DARKGREY);
    drawLine(5, 22, CYAN, "GEN   : %lu", (unsigned long)evo.generations());
    drawLine(5, 33, CYAN, "SPEED : %lu.%lu gens/s  %s", (unsigned long)(gensRate10 / 10),
             (unsigned long)(gensRate10 % 10), dualOn ? "2 cores" : "1 core");
    // Heap now and its low-water mark since boot: the build report only counts static RAM.
    // [A*] = stall mode A, * while it is acting (stall at or past the trigger).
    drawLine(5, 44, CYAN, "STALL : %lu [%s%s] RAM %luK/%luK", (unsigned long)evo.generationsSinceImprovement(),
             stallModeName(stallCfg.mode), evo.stallBreakerActive() ? "*" : "",
             (unsigned long)(ESP.getFreeHeap() / 1024), (unsigned long)(ESP.getMinFreeHeap() / 1024));
    drawLine(5, 58, GREEN, "vs PERFECT : lose %d.%02d%%", loss / 100, loss % 100);
    drawLine(5, 69, GREEN, "vs RANDOM  : score %d.%d%%", rs / 10, rs % 10);

    if (savedOnce && !unsavedImprovement) drawLine(5, 80, DARKGREY, "SAVED (flash is up to date)");
    else if (savedOnce) drawLine(5, 80, YELLOW, "improved since last save");
    else drawLine(5, 80, YELLOW, "NOT SAVED yet");

    if (lastBench.valid) {
        int g = lastBench.games ? lastBench.games : 1;
        drawLine(5, 91, LIGHTGREY, "BENCH %d games each (W/D/L %%)", lastBench.games);
        drawLine(5, 102, GREEN, "RND %d/%d/%d  HEU %d/%d/%d", lastBench.rndW * 100 / g, lastBench.rndD * 100 / g,
                 lastBench.rndL * 100 / g, lastBench.heuW * 100 / g, lastBench.heuD * 100 / g,
                 lastBench.heuL * 100 / g);
        drawLine(5, 113, YELLOW, "PERFECT: lose %d%% draw %d%%", lastBench.mmL * 100 / g, lastBench.mmD * 100 / g);
    } else {
        drawLine(5, 91, DARKGREY, "BENCH: press B to run");
        drawLine(5, 102, DARKGREY, "");
        drawLine(5, 113, DARKGREY, "");
    }

    if ((int32_t)(statusUntil - millis()) > 0) drawLine(5, 124, WHITE, "%s", statusMsg);
    else drawLine(5, 124, DARKGREY, "[W]atch [B]ench [S]ave [R]eset TDC MKLX");
}

static void watchNewGame() {
    memset(watch.board, 0, sizeof(watch.board));
    watch.player = 1;
    watch.over = false;
    watch.result = 0;
    // cycle opponents random, heuristic, perfect; swap who moves first every 3 games
    watch.opp = (ttt::Opponent)(watch.gameNo % 3);
    watch.netFirst = ((watch.gameNo / 3) % 2) == 0;
    watch.gameNo++;
}

static void watchStep() {
    bool netTurn = (watch.player == 1) == watch.netFirst;
    int8_t mv;
    if (netTurn) mv = ttt::netPickMove(evo.champion(), watch.board, watch.player, rng);
    else if (watch.opp == ttt::kRandom) mv = ttt::randomPickMove(watch.board, rng);
    else if (watch.opp == ttt::kHeuristic) mv = ttt::heuristicPickMove(watch.board, watch.player, rng);
    else mv = ttt::perfectPickMove(ctx, watch.board, watch.player, rng);
    if (mv < 0) { watch.over = true; watch.result = 0; watch.d++; return; }
    watch.board[mv] = watch.player;
    ttt::Status st = ttt::status(watch.board);
    if (st != ttt::kPlaying) {
        watch.over = true;
        if (st == ttt::kDraw) { watch.result = 0; watch.d++; }
        else {
            bool netWon = (st == ttt::kXWins) == watch.netFirst;
            watch.result = netWon ? 1 : -1;
            if (netWon) watch.w++; else watch.l++;
        }
    }
    watch.player = -watch.player;
}

static void drawWatch() {
    M5Cardputer.Display.fillScreen(BLACK);
    M5Cardputer.Display.setTextSize(1);
    drawLine(5, 5, ORANGE, "WATCH  champion plays");
    M5Cardputer.Display.drawFastHLine(0, 17, 240, DARKGREY);

    const int ox = 15, oy = 28, cs = 28;   // board origin x, y and cell size, in pixels
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            int idx = i * 3 + j, x = ox + j * cs, y = oy + i * cs;
            M5Cardputer.Display.drawRect(x, y, cs, cs, WHITE);
            M5Cardputer.Display.setCursor(x + 11, y + 10);
            if (watch.board[idx] == 1) { M5Cardputer.Display.setTextColor(GREEN); M5Cardputer.Display.print("X"); }
            else if (watch.board[idx] == -1) { M5Cardputer.Display.setTextColor(RED); M5Cardputer.Display.print("O"); }
        }
    }
    static const char* oppName[3] = {"RANDOM", "HEURISTIC", "PERFECT"};
    drawLine(110, 28, CYAN, "OPP: %s", oppName[watch.opp]);
    drawLine(110, 40, watch.netFirst ? GREEN : RED, "NET plays %s", watch.netFirst ? "X (1st)" : "O (2nd)");
    if (!watch.over) drawLine(110, 56, WHITE, "thinking...");
    else if (watch.result > 0) drawLine(110, 56, GREEN, "NET WINS");
    else if (watch.result < 0) drawLine(110, 56, RED, "NET LOSES");
    else drawLine(110, 56, YELLOW, "DRAW");
    drawLine(110, 76, LIGHTGREY, "W %u  D %u  L %u", (unsigned)watch.w, (unsigned)watch.d, (unsigned)watch.l);
    drawLine(110, 88, DARKGREY, "gen %lu  ph %d", (unsigned long)evo.generations(), ctx.phase);
    drawLine(5, 124, DARKGREY, "[W] back to training");
}

// ---------------------------------------------------------------------------
// Input

static void handleKey(char c) {
    if (c == 'w' || c == 'W') cmdToggle = true;
    else if (c == 'b' || c == 'B') cmdBench = true;
    else if (c == 's' || c == 'S') cmdSave = true;
    else if (c == 't' || c == 'T') cmdProfile = true;
    else if (c == 'd' || c == 'D') cmdDual = true;
    else if (c == 'c' || c == 'C') cmdCores = true;
    else if (c == 'm' || c == 'M') cmdMode = true;
    else if (c == 'k' || c == 'K') cmdKeep = true;
    else if (c == 'x' || c == 'X') cmdExport = true;
    else if (c == 'l' || c == 'L') {
        if (loadArmedMs != 0 && millis() - loadArmedMs < 3000) { cmdLoad = true; loadArmedMs = 0; }
        else { loadArmedMs = millis(); setStatus("L again = load stall snapshot"); }
    }
    else if (c == 'r' || c == 'R') {
        if (resetArmedMs != 0 && millis() - resetArmedMs < 3000) { cmdReset = true; resetArmedMs = 0; }
        else { resetArmedMs = millis(); setStatus("R again = wipe & restart"); }
    }
}

static void handleKeyboard() {
    if (!(M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed())) return;
    Keyboard_Class::KeysState ks = M5Cardputer.Keyboard.keysState();
    for (char c : ks.word) handleKey(c);
}

// The timing tests can also be started from the serial monitor (or a script on
// the PC), so they run without touching the device. Reset stays keyboard-only.
static void handleSerial() {
    while (Serial.available() > 0) {
        int c = Serial.read();
        if (c == 't' || c == 'T' || c == 'd' || c == 'D' || c == 'b' || c == 'B' || c == 's' || c == 'S' ||
            c == 'c' || c == 'C' || c == 'm' || c == 'M' || c == 'k' || c == 'K' || c == 'x' || c == 'X' ||
            c == 'l' || c == 'L')
            handleKey((char)c);
    }
}

// Also the engine's tick: runs between child evaluations so key taps are not missed.
static void pollInput(void*) {
    M5Cardputer.update();
    handleKeyboard();
    handleSerial();
    yield();
}

static void waitMs(uint32_t ms) {
    uint32_t t0 = millis();
    do { pollInput(nullptr); delay(10); } while (millis() - t0 < ms);
}

static void resetTraining() {
    storage.clear();
    ctx.phase = 1;
    evo.setGenerations(0);
    savedOnce = false;
    unsavedImprovement = false;
    savedFitness = INT32_MIN;
    haveSnapshot = false;
    setStallMode(kDefaultStallMode, false);   // the stored mode was wiped with the rest
    lastBench.valid = false;
    evo.init();
    rateMarkGens = 0;
    rateMarkMs = millis();
    gensRate10 = 0;
    setStatus("training reset");
}

static void processCommands() {
    if (cmdToggle) {
        cmdToggle = false;
        watchMode = !watchMode;
        if (watchMode) {
            memset(&watch, 0, sizeof(watch));
            watchNewGame();
            drawWatch();
        } else {
            M5Cardputer.Display.fillScreen(BLACK);
            drawTrainPanel();
        }
    }
    if (cmdBench) {
        cmdBench = false;
        setStatus("benchmarking...");
        if (!watchMode) drawTrainPanel();
        runBenchmark();
        setStatus("benchmark done");
        if (!watchMode) drawTrainPanel();
    }
    if (cmdProfile) {
        cmdProfile = false;
        runProfile();
        if (!watchMode) drawTrainPanel();
    }
    if (cmdDual) {
        cmdDual = false;
        setStatus("dual-core test...");
        if (!watchMode) drawTrainPanel();
        runDualProfile();
        if (!watchMode) drawTrainPanel();
    }
    if (cmdCores) {
        cmdCores = false;
        if (ctx2) {
            dualOn = !dualOn;
            evo.setBatchScorer(dualOn ? scoreTwoCores : nullptr);
            Serial.printf("[cores] training on %d core(s)\n", dualOn ? 2 : 1);
            setStatus(dualOn ? "training on 2 cores" : "training on 1 core");
        } else {
            setStatus("two cores not available");
        }
        rateMarkGens = evo.generations();   // restart the speed reading
        rateMarkMs = millis();
        if (!watchMode) drawTrainPanel();
    }
    if (cmdSave) {
        cmdSave = false;
        saveChampion();
        setStatus("champion saved");
        if (!watchMode) drawTrainPanel();
    }
    if (cmdMode) {
        cmdMode = false;
        int next = ((int)stallCfg.mode + 1) % 3;
        setStallMode((neuroevo::StallMode)next, true);
        Serial.printf("[stall] mode %s\n", stallModeName(stallCfg.mode));
        char msg[40];
        snprintf(msg, sizeof msg, "stall mode %s", stallModeName(stallCfg.mode));
        setStatus(msg);
        if (!watchMode) drawTrainPanel();
    }
    if (cmdKeep) {
        cmdKeep = false;
        keepSnapshot("K key");
        if (!watchMode) drawTrainPanel();
    }
    if (cmdLoad) {
        cmdLoad = false;
        loadSnapshot();
        if (!watchMode) drawTrainPanel();
    }
    if (cmdExport) {
        cmdExport = false;
        neuroevo::ChampionMeta meta = {evo.generations(), (uint8_t)ctx.phase, {0, 0, 0}};
        printGenome("champion", evo.champion(), meta);
        ttt::Genome snap;
        if (neuroevo::loadChampion(storage, kStallKey, kDataVersion, snap, meta)) printGenome("snapshot", snap, meta);
        else Serial.println("[snapshot] none yet");
        setStatus("NEVO lines sent to serial");
        if (!watchMode) drawTrainPanel();
    }
    if (cmdReset) {
        cmdReset = false;
        resetTraining();
        if (!watchMode) drawTrainPanel();
    }
}

// ---------------------------------------------------------------------------
// Memory report on the serial monitor, so the run-time numbers can be logged.
// Heap = RAM handed out while running; "min free" is its lowest point since boot.
// Largest block matters for later allocations (ESP-NOW buffers); stack left is the
// loop task's 8 KB minus the deepest use so far (the "high-water mark").

static void logMemory() {
    static uint32_t lastLogMs = 0;
    uint32_t now = millis();
    if (lastLogMs != 0 && now - lastLogMs < 10000) return;
    lastLogMs = now;
    Serial.printf("[mem] gen %lu  %lu.%lu gens/s on %d core(s)  heap free %lu  min free %lu  largest block %lu  of %lu  loop stack left %lu  battery %ld%% %ld mV\n",
                  (unsigned long)evo.generations(), (unsigned long)(gensRate10 / 10),
                  (unsigned long)(gensRate10 % 10), dualOn ? 2 : 1, (unsigned long)ESP.getFreeHeap(),
                  (unsigned long)ESP.getMinFreeHeap(), (unsigned long)ESP.getMaxAllocHeap(),
                  (unsigned long)ESP.getHeapSize(), (unsigned long)uxTaskGetStackHighWaterMark(NULL),
                  (long)batteryPct, (long)batteryMv);
}

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    Serial.begin(115200);   // USB serial (CDC on boot); not left to M5Unified
    Serial.println("[boot] cardputer_ttt " FW_VERSION);
    updateBattery(true);
    Serial.printf("[boot] battery %ld%%  %ld mV\n", (long)batteryPct, (long)batteryMv);
    M5Cardputer.Display.setRotation(DISPLAY_ROTATION);
    M5Cardputer.Display.fillScreen(BLACK);
    M5Cardputer.Display.setTextSize(1);
    drawLine(5, 5, ORANGE, "Solving minimax...  v" FW_VERSION "  %s", batteryText());

    rng.reseed(esp_random());
    ttt::setup(ctx);
    evo.setTick(pollInput);
    startDualCore();

    ttt::Genome saved;
    neuroevo::ChampionMeta meta = {};
    bool loaded = neuroevo::loadChampion(storage, kKey, kDataVersion, saved, meta);
    bool legacy = !loaded && loadLegacyV3(saved, meta);
    if (loaded || legacy) {
        ctx.phase = meta.phase == 2 ? 2 : 1;
        evo.setGenerations(meta.generations);
        evo.init(&saved);
        savedOnce = loaded;
        if (loaded) savedFitness = ttt::fitness(saved, &ctx);
        if (legacy) {
            saveChampion();   // carry the v3 champion into the new format; the old keys are left alone
            setStatus("imported v3 champion");
        }
    } else {
        evo.init();
    }

    uint8_t storedMode = 0;
    if (storage.read(kModeKey, &storedMode, 1) == 1 && storedMode <= 2) setStallMode((neuroevo::StallMode)storedMode, false);
    else setStallMode(kDefaultStallMode, false);
    ttt::Genome probe;
    neuroevo::ChampionMeta probeMeta;
    haveSnapshot = neuroevo::loadChampion(storage, kStallKey, kDataVersion, probe, probeMeta);
    Serial.printf("[boot] stall mode %s, snapshot %s\n", stallModeName(stallCfg.mode), haveSnapshot ? "yes" : "none");

    rateMarkGens = evo.generations();
    rateMarkMs = millis();
    lastPanelMs = 0;
    logMemory();   // baseline after the tables and population are set up
    M5Cardputer.Display.fillScreen(BLACK);
    drawTrainPanel();
}

void loop() {
    processCommands();

    if (watchMode) {
        waitMs(watch.over ? kWatchEndMs : kWatchMoveMs);
        if (cmdToggle || cmdBench || cmdSave || cmdReset || cmdProfile || cmdDual || cmdCores || cmdMode || cmdKeep ||
            cmdLoad || cmdExport)
            return;   // handled next loop
        if (watch.over) watchNewGame();
        else watchStep();
        drawWatch();
        return;
    }

    if (evo.step()) unsavedImprovement = true;
    // Save a phase change at once: waiting for the 30 s autosave let a quick reset lose it.
    if (ttt::maybeAdvancePhase(evo, ctx)) saveChampion();
    maybeAutosave();
    maybeAutoSnapshot();

    uint32_t now = millis();
    if (now - lastPanelMs >= kPanelRefreshMs) {
        uint32_t dt = now - rateMarkMs;
        if (dt > 0) gensRate10 = (uint32_t)(((uint64_t)(evo.generations() - rateMarkGens) * 10000ULL) / dt);
        rateMarkGens = evo.generations();
        rateMarkMs = now;
        lastPanelMs = now;
        drawTrainPanel();
    }
    logMemory();
}
