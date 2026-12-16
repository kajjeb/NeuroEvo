// Fake player node, for testing the gateway before the real nodes (steps c-d)
// exist. Runs on any ESP32-S3: a SuperMini, the Cardputer, a spare N16R8.
// It speaks the full node side of the protocol (tttlink::NodeLink): finds
// the gateway by broadcast, scanning WiFi channels 1..13, reports status
// every 30 s while "training", and answers move requests with the heuristic
// player (win, block, else random) or a random one. No network, no training.
// Serial (115200): r switches heuristic/random, s prints status.

// Same version as the gateway step it tests; see CHANGELOG.md.
#define FW_VERSION "1.2.4"

#include <Arduino.h>
#include <EspNowRadio.h>
#include <NeuroEvo.h>
#include <TicTacToe.h>
#include <TttLink.h>
#if __has_include(<esp_random.h>)
#include <esp_random.h>
#endif

static EspNowRadio radio;
static tttlink::NodeLink* node = nullptr;
static neuroevo::Rng rng;
static bool randomPlayer = false;
static char name[12];
static uint8_t channel = 1;

// NodeLink calls this when the gateway asks for a move: return a cell 0..8.
// you = the side this node plays: +1 X, -1 O.
static int pick(const int8_t* board, int8_t you, void*) {
    return randomPlayer ? ttt::randomPickMove(board, rng) : ttt::heuristicPickMove(board, you, rng);
}

static void printStatus() {
    tttlink::Mac m = EspNowRadio::ownMac();
    Serial.printf("[fake] %s fw %s mac %02X:%02X:%02X:%02X:%02X:%02X ch %u, %s player, %s, mode %s\n", name,
                  FW_VERSION, m.b[0], m.b[1], m.b[2], m.b[3], m.b[4], m.b[5], radio.channel(),
                  randomPlayer ? "random" : "heuristic", node->connected() ? "connected" : "searching",
                  node->mode() == tttlink::Mode::Play ? "play" : "train");
    Serial.printf("[fake] moves %u, games seen %u: %u wins, %u draws, %u losses\n", node->movesPlayed(),
                  node->gamesSeen(), node->wins(), node->draws(), node->losses());
}

void setup() {
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 1500) delay(10);
    Serial.println("[boot] fake_node " FW_VERSION);
    if (!radio.begin(channel)) Serial.println("[boot] ESP-NOW failed to start");
    tttlink::Mac m = EspNowRadio::ownMac();
    snprintf(name, sizeof name, "Fake-%02X%02X", m.b[4], m.b[5]);   // tells two fake nodes apart
    rng.reseed(esp_random());
    node = new tttlink::NodeLink(radio, name, pick, nullptr, uint16_t(esp_random()));
    printStatus();
}

void loop() {
    static uint32_t rounds = 0;
    static bool wasConnected = false;
    static tttlink::Mode lastMode = tttlink::Mode::Train;
    static uint16_t lastGames = 0;
    static uint16_t lastTournament = 0;

    uint32_t now = millis();
    tttlink::Frame f;
    while (radio.receive(f)) node->onReceive(f.peer, f.data, f.len, now);

    tttlink::NodeLink::Training t;
    t.generation = now / 100;   // made-up progress, so the gateway log shows the reports change
    t.freeHeapKb = uint16_t(ESP.getFreeHeap() >> 10);
    node->setTraining(t);
    node->setFirmware(FW_VERSION);
    // vary stays 0 here: a fake node plays no network moves
    node->poll(now);
    if (node->wipeRequested()) {   // the gateway's full-wipe order: a fake node holds nothing, so it only restarts
        Serial.println("[fake] the gateway ordered a full wipe: restarting as a new node");
        Serial.flush();
        delay(300);   // let the acknowledgement leave first
        ESP.restart();
    }

    // No answer on this channel: try the next one (spec: WiFi channel).
    // channel % 13 + 1 counts 1, 2, ... 13, then back to 1.
    if (node->searchRounds() != rounds) {
        rounds = node->searchRounds();
        channel = channel % 13 + 1;
        radio.setChannel(channel);
        Serial.printf("[fake] no gateway heard, trying channel %u\n", channel);
    }
    if (node->connected() != wasConnected) {
        wasConnected = node->connected();
        Serial.printf("[fake] %s on channel %u\n", wasConnected ? "found the gateway" : "lost the gateway",
                      radio.channel());
    }
    if (node->mode() != lastMode) {
        lastMode = node->mode();
        Serial.printf("[fake] mode %s\n", lastMode == tttlink::Mode::Play ? "play" : "train");
    }
    if (node->gamesSeen() != lastGames) {
        lastGames = node->gamesSeen();
        Serial.printf("[fake] game over: %u wins, %u draws, %u losses so far\n", node->wins(), node->draws(),
                      node->losses());
    }
    if (node->hasSummary() && node->summary().tournamentId != lastTournament) {
        const tttlink::ModeCommand& s = node->summary();
        lastTournament = s.tournamentId;
        Serial.printf("[fake] tournament %u: %u games, %u wins, %u draws, %u losses, rank %u\n", s.tournamentId,
                      s.games, s.wins, s.draws, s.losses, s.rank);
    }

    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == 'r') {
            randomPlayer = !randomPlayer;
            Serial.printf("[fake] now a %s player\n", randomPlayer ? "random" : "heuristic");
        } else if (c == 's') {
            printStatus();
        }
    }
    delay(1);
}
