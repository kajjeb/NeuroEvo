// Player node firmware, steps c, d and e, for the
// ESP32-S3 SuperMini. Each node trains its own network with the NeuroEvo
// engine (lib/TttNode, same curriculum as the Cardputer trainer) and plays
// for it when the gateway runs a tournament. Weights never leave the board:
// only the board and the chosen cell go over the air (doc/espnow-protocol.md).
//
// Train mode: evolve, report status to the gateway every 30 s.
// Play mode (gateway's ModeCommand): stop evolving, answer move requests
// with the champion (the best network so far), until told to train again.
// Move requests are answered in either mode, between two fitness
// evaluations (every few ms), so a node never makes the gateway wait.
//
// Step e: the node works out its opponent's moves from the boards it is sent
// and keeps them in a rival model. Back in training, phase 2 also scores the
// networks against that model, so the node learns to punish the rival's
// habits. The model is saved once per tournament, when it ends.
//
// Serial (115200), type a command and press Enter:
//   s            status            save    save the champion now
//   name Vegeta  set the player name (kept in flash; 11 letters at most)
//   vary 20      percent of moves played as the second choice (0 = always the best), kept in flash
//   learn off    stop (or "learn on": start) training against the rival model, kept in flash;
//                off on one node gives a fair comparison. Moves are recorded either way.
//   cores 1|2    train on one or two cores (to compare speeds; two is the default)
//   reset        twice within 5 s: forget the champion and start over (keeps name and settings)
//
// Full wipe: the gateway can order every node to forget everything (champion, rival model,
// name, channel, settings) and restart as a brand-new node (gateway key W, see src/gateway).

// Firmware version <project>.<step>.<n>, see CHANGELOG.md.
#define FW_VERSION "1.5.6"

#include <Arduino.h>
#include <EspNowRadio.h>
#include <Preferences.h>
#include <PreferencesStorage.h>
#include <TttNode.h>
#include <atomic>
#if __has_include(<esp_random.h>)
#include <esp_random.h>
#endif

// 1 = score each generation's children on both cores (same results as one
// core, only faster; costs a second 59 KB Context). 0 = one core. The serial
// command `cores 1` / `cores 2` switches at run time to compare speeds.
#ifndef NODE_DUAL_CORE
#define NODE_DUAL_CORE 1
#endif

// NVS (flash key-value) namespaces. The champion has its own, because
// reset clears the whole namespace and must keep the name and channel.
static const char* kChampNamespace = "ttt_node";
static const char* kLinkNamespace = "ttt_link";   // keys: "name", "ch" (last channel that worked), "vary", "learn"
static const uint32_t kLogEveryMs = 10000;

static neuroevo::PreferencesStorage storage(kChampNamespace);
static tttnode::NodeTrainer* trainer = nullptr;   // ~60 KB, allocated once in setup()
static EspNowRadio radio;
static tttlink::NodeLink* nodeLink = nullptr;
static char name[12];
static uint8_t channel = 1;

static int pick(const int8_t* board, int8_t you, void*) { return trainer->pick(board, you); }
static void gameOver(const int8_t* board, int8_t you, tttlink::Game, void*) { trainer->gameOver(board, you); }

static uint16_t freeHeapKb() { return uint16_t(ESP.getFreeHeap() >> 10); }

// ---------------------------------------------------------------------------
// Name and channel, kept in flash

static void loadLinkSettings() {
    tttlink::Mac m = EspNowRadio::ownMac();
    snprintf(name, sizeof name, "Node-%02X%02X", m.b[4], m.b[5]);   // until a name is set
    Preferences p;
    if (!p.begin(kLinkNamespace, true)) return;
    if (p.isKey("name")) p.getString("name", name, sizeof name);
    uint8_t ch = p.getUChar("ch", 1);
    channel = ch >= 1 && ch <= 13 ? ch : 1;
    trainer->setVariety(p.getUChar("vary", tttnode::kDefaultVariety));
    trainer->setLearning(p.getUChar("learn", 1) != 0);
    p.end();
}

static void saveLinkSetting(const char* key, const char* text, uint8_t number) {
    Preferences p;
    if (!p.begin(kLinkNamespace, false)) return;
    if (text) p.putString(key, text);
    else p.putUChar(key, number);
    p.end();
}

// ---------------------------------------------------------------------------
// Radio: called from loop() and between fitness evaluations (the engine's tick)

static void reportChanges() {
    static uint32_t rounds = 0;
    static bool wasConnected = false;
    static tttlink::Mode lastMode = tttlink::Mode::Train;
    static uint16_t lastGames = 0, lastTournament = 0;
    static uint32_t lastTimeouts = 0;

    // Play mode and no word from the gateway for 2 minutes: the node went back to
    // training by itself and is searching for the gateway again.
    if (nodeLink->playTimeouts() != lastTimeouts) {
        lastTimeouts = nodeLink->playTimeouts();
        Serial.println("[link] no word from the gateway for 2 minutes in play mode: back to training, searching again");
    }

    // No answer from a gateway on this channel: try the next (spec: WiFi channel).
    if (nodeLink->searchRounds() != rounds) {
        rounds = nodeLink->searchRounds();
        channel = channel % 13 + 1;
        radio.setChannel(channel);
        Serial.printf("[link] no gateway heard, trying channel %u\n", channel);
    }
    if (nodeLink->connected() != wasConnected) {
        wasConnected = nodeLink->connected();
        Serial.printf("[link] %s on channel %u\n", wasConnected ? "found the gateway" : "lost the gateway", channel);
        if (wasConnected) saveLinkSetting("ch", nullptr, channel);   // try this one first next boot
    }
    if (nodeLink->mode() != lastMode) {
        lastMode = nodeLink->mode();
        Serial.printf("[link] mode %s\n", lastMode == tttlink::Mode::Play ? "play: tournament on, training paused"
                                                                          : "train: tournament over, training");
        if (lastMode == tttlink::Mode::Train) {
            trainer->saveRival();   // once per tournament, to spare the flash
            Serial.printf("[rival] %u positions known, %lu rival moves seen since boot, champion scores %.1f%% against it (learning %s)\n",
                          trainer->rival().used, (unsigned long)trainer->rivalMovesSeen(), trainer->rivalScore() / 10.0,
                          trainer->learning() ? "on" : "off");
        }
    }
    if (nodeLink->gamesSeen() != lastGames) {
        lastGames = nodeLink->gamesSeen();
        Serial.printf("[game] over: %u wins, %u draws, %u losses since boot\n", nodeLink->wins(), nodeLink->draws(),
                      nodeLink->losses());
    }
    if (nodeLink->hasSummary() && nodeLink->summary().tournamentId != lastTournament) {
        const tttlink::ModeCommand& s = nodeLink->summary();
        lastTournament = s.tournamentId;
        Serial.printf("[tournament %u] %u games: %u wins, %u draws, %u losses, rank %u\n", s.tournamentId, s.games,
                      s.wins, s.draws, s.losses, s.rank);
    }
}

static void serviceRadio() {
    uint32_t now = millis();
    tttlink::Frame f;
    while (radio.receive(f)) nodeLink->onReceive(f.peer, f.data, f.len, now);
    nodeLink->setTraining(trainer->training(freeHeapKb()));
    nodeLink->setFirmware(FW_VERSION);
    nodeLink->poll(now);
    reportChanges();
}

// The engine calls this between two fitness evaluations, with its own
// context pointer, which is not needed here.
static void tick(void*) { serviceRadio(); }

// ---------------------------------------------------------------------------
// Two-core training, the same scheme as the Cardputer trainer. A worker task
// on core 0 scores children with its own Context copy (the solved table is
// read-only after setup, the DP scratch must not be shared). Both cores take
// the next unscored child from a shared counter, so the faster core does more,
// and a child's fitness does not depend on who scores it. The loop core keeps
// serving the radio between children, so a node never makes the gateway wait.
// Words: a task is a thread; a semaphore is a signal one core waits on (Take)
// until the other sends it (Give); std::atomic lets both cores bump one
// counter without losing a count.
static ttt::Context* ctx2 = nullptr;   // core 0's Context; nullptr = one core only
static SemaphoreHandle_t workStart = nullptr, workDone = nullptr;
static ttt::Genome* workChildren = nullptr;   // this generation's children
static int workCount = 0;
static std::atomic<int> workNext(0);          // index of the next unscored child
static bool dualOn = false;

static void scoreShared(ttt::Context* c, bool loopCore) {
    for (int i; (i = workNext.fetch_add(1)) < workCount;) {
        workChildren[i].fitness = ttt::fitness(workChildren[i], c);
        if (loopCore) serviceRadio();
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
    ttt::syncScoring(trainer->context(), *ctx2);
    workChildren = children;
    workCount = count;
    workNext.store(0);
    xSemaphoreGive(workStart);
    scoreShared(&trainer->context(), true);
    xSemaphoreTake(workDone, portMAX_DELAY);
}

static void setCores(bool two) {
    if (two && ctx2) {
        trainer->evo().setBatchScorer(scoreTwoCores);
        trainer->evo().setTick(nullptr);   // the batch scorer serves the radio itself
    } else {
        trainer->evo().setBatchScorer(nullptr);
        trainer->evo().setTick(tick);
    }
    dualOn = two && ctx2;
}

static void startDualCore() {
#if NODE_DUAL_CORE && portNUM_PROCESSORS > 1
    ctx2 = (ttt::Context*)malloc(sizeof(ttt::Context));
    workStart = xSemaphoreCreateBinary();
    workDone = xSemaphoreCreateBinary();
    if (ctx2 && workStart && workDone) {
        memcpy(ctx2, &trainer->context(), sizeof(ttt::Context));
        // Stack: the fitness recursion is at most 9 moves deep with small frames.
        if (xTaskCreatePinnedToCore(trainWorker, "train0", 8192, nullptr, 1, nullptr, 0) == pdPASS) {
            setCores(true);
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
// Serial commands

static void printStatus() {
    tttlink::Mac m = EspNowRadio::ownMac();
    tttlink::NodeLink::Training t = trainer->training(freeHeapKb());
    Serial.printf("[node] %s fw %s mac %02X:%02X:%02X:%02X:%02X:%02X channel %u, %s, mode %s\n", name, FW_VERSION,
                  m.b[0], m.b[1], m.b[2], m.b[3], m.b[4], m.b[5], channel,
                  nodeLink->connected() ? "connected" : "searching for the gateway",
                  nodeLink->mode() == tttlink::Mode::Play ? "play" : "train");
    Serial.printf("[node] gen %lu phase %u defence %.2f%% random %.1f%% %s, moves played %u (%lu as second choice, vary %u%%)\n",
                  (unsigned long)t.generation, t.phase, t.defence / 100.0, t.randomScore / 10.0,
                  trainer->unsaved() ? "unsaved" : "saved", nodeLink->movesPlayed(),
                  (unsigned long)trainer->secondChoices(), trainer->variety());
    Serial.printf("[node] training on %s\n", dualOn ? "two cores" : "one core");
    Serial.printf("[node] rival: learning %s, %u positions known, champion scores %.1f%% against it; flash writes since boot %lu\n",
                  trainer->learning() ? "on" : "off", trainer->rival().used, trainer->rivalScore() / 10.0,
                  (unsigned long)trainer->saves());
}

// The gateway ordered a full wipe (already acknowledged). Forget the champion and rival model
// (trainer->reset clears that namespace), the name and settings, then restart.
static void fullWipe() {
    Serial.println("[wipe] the gateway ordered a full wipe: forgetting champion, rival model, name and settings");
    Serial.flush();
    trainer->reset();
    Preferences p;   // name, channel, vary, learn
    if (p.begin(kLinkNamespace, false)) {
        p.clear();
        p.end();
    }
    Serial.println("[wipe] done, restarting as a new node");
    Serial.flush();
    ESP.restart();
}

static void runCommand(char* line) {
    static uint32_t resetArmedMs = 0;
    if (strcmp(line, "s") == 0) {
        printStatus();
    } else if (strcmp(line, "save") == 0) {
        trainer->save(millis());
        trainer->saveRival();
        Serial.println("[node] champion and rival model saved");
    } else if (strncmp(line, "name ", 5) == 0 && line[5]) {
        strncpy(name, line + 5, sizeof name - 1);
        name[sizeof name - 1] = 0;
        nodeLink->setName(name);
        saveLinkSetting("name", name, 0);
        Serial.printf("[node] name is now %s (the gateway sees it with the next status report)\n", name);
    } else if (strncmp(line, "vary ", 5) == 0) {
        int pct = atoi(line + 5);
        trainer->setVariety(uint8_t(pct < 0 ? 0 : pct > 100 ? 100 : pct));
        saveLinkSetting("vary", nullptr, trainer->variety());
        Serial.printf("[node] %u%% of moves will be the second choice\n", trainer->variety());
    } else if (strcmp(line, "learn on") == 0 || strcmp(line, "learn off") == 0) {
        trainer->setLearning(line[7] == 'n');
        saveLinkSetting("learn", nullptr, trainer->learning() ? 1 : 0);
        Serial.printf("[node] learning the rival's habits: %s\n", trainer->learning() ? "on" : "off");
    } else if (strcmp(line, "reset") == 0) {
        if (resetArmedMs && millis() - resetArmedMs < 5000) {
            trainer->reset();
            resetArmedMs = 0;
            Serial.println("[node] champion and rival model forgotten, training from scratch");
        } else {
            resetArmedMs = millis();
            Serial.println("[node] type reset again within 5 s to forget the champion");
        }
    } else if (strcmp(line, "cores 1") == 0 || strcmp(line, "cores 2") == 0) {
        setCores(line[6] == '2');
        Serial.printf("[node] training on %s\n", dualOn ? "two cores" : "one core");
    } else if (line[0]) {
        Serial.println("[node] commands: s, save, name <name>, vary <percent>, learn on|off, cores 1|2, reset");
    }
}

static void handleSerial() {
    static char line[24];
    static int len = 0;
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\r' || c == '\n') {
            line[len] = 0;
            runCommand(line);
            len = 0;
        } else if (len < (int)sizeof line - 1) {
            line[len++] = c;
        }
    }
}

// ---------------------------------------------------------------------------

void setup() {
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 1500) delay(10);   // give the USB serial a moment to open
    Serial.println("[boot] node " FW_VERSION);

    trainer = new tttnode::NodeTrainer(storage, esp_random());
    Serial.println("[boot] solving the game table...");
    bool resumed = trainer->begin();
    trainer->evo().setTick(tick);
    startDualCore();
    Serial.printf("[boot] %s, gen %lu, phase %d\n", resumed ? "champion loaded from flash" : "no champion saved: new networks",
                  (unsigned long)trainer->generations(), trainer->phase());

    if (!radio.begin(1)) Serial.println("[boot] ESP-NOW failed to start");
    loadLinkSettings();   // after WiFi starts: the default name uses the MAC
    radio.setChannel(channel);
    nodeLink = new tttlink::NodeLink(radio, name, pick, nullptr, uint16_t(esp_random()));
    nodeLink->setGameOver(gameOver);
    Serial.printf("[boot] %s, heap free %u KB; searching for the gateway from channel %u\n", name, freeHeapKb(),
                  channel);
    printStatus();
}

void loop() {
    static uint32_t lastLogMs = 0, lastGens = 0;
    serviceRadio();
    handleSerial();
    if (nodeLink->wipeRequested()) {
        delay(300);   // let our acknowledgement leave the radio first
        fullWipe();
    }
    if (nodeLink->mode() == tttlink::Mode::Train) {
        trainer->step(millis());
    } else {
        delay(1);   // play mode: no training, just answer the gateway
    }

    uint32_t now = millis();
    if (now - lastLogMs >= kLogEveryMs) {
        uint32_t gens = trainer->generations();
        // gens < lastGens after a reset: the counter went back to 0, so show 0 once instead of a huge number
        uint32_t rate10 = lastLogMs && gens >= lastGens ? (gens - lastGens) * 10000 / (now - lastLogMs) : 0;   // gens/s x10
        Serial.printf("[train] gen %lu phase %d fitness %ld  %lu.%lu gens/s  heap free %u KB  min %u KB\n",
                      (unsigned long)gens, trainer->phase(), (long)trainer->champion().fitness,
                      (unsigned long)(rate10 / 10), (unsigned long)(rate10 % 10), freeHeapKb(),
                      (unsigned)(ESP.getMinFreeHeap() >> 10));
        lastLogMs = now;
        lastGens = gens;
    }
}
