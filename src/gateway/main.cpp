// Gateway firmware, step b: referees Tic-Tac-Toe between two player nodes
// over ESP-NOW (spec: doc/espnow-protocol.md). Nodes find the gateway by
// broadcast at boot; every TICK (an hour) the gateway runs a tournament,
// asks each node for its moves, checks them, and tells both nodes whose
// turn it is and how each game and the tournament ended.
//
// Two builds (platformio.ini):
//   env:gateway           board on the ILI9341 + XPT2046 touch (step a)
//   env:gateway_headless  serial only, for a bare N16R8
// Serial (115200) logs everything and takes one-letter commands; send h.
// Without player nodes, `l` adds stand-in players that run inside the
// gateway (StandIns.h); src/fake_node is a stand-in for a spare board.
// Step f (first part): a voice clip plays when a new node joins (Sound.h).

// Firmware version <project>.<step>.<n>, see CHANGELOG.md. Raise n with each
// merged change to this firmware; n restarts at 0 on a new step.
#define FW_VERSION "1.6.9"

#include <Arduino.h>
#include <Gateway.h>
#include <GatewaySound.h>
#include <GatewayUi.h>
#include <TicTacToe.h>
#if __has_include(<esp_random.h>)
#include <esp_random.h>
#endif

#include "Config.h"
#include "Screen.h"
#include "Sound.h"
#include "StandIns.h"

static GatewayRadio radio;               // ESP-NOW plus the stand-in players (StandIns.h)
static tttgw::Gateway* gw = nullptr;     // gw = the gateway logic (lib/TttGateway), made in setup()
static sound::GatewaySpeaker speaker;    // the speaker picked by GW_SOUND (Sound.h)
static gwsound::Announcer announcer(speaker);   // plays the clips one after another

static const char* macText(const tttlink::Mac& m) {
    static char buf[18];
    snprintf(buf, sizeof buf, "%02X:%02X:%02X:%02X:%02X:%02X", m.b[0], m.b[1], m.b[2], m.b[3], m.b[4], m.b[5]);
    return buf;
}

// One line on the radio's sending and the internal RAM, to find the cause of
// the refused sends ("out of memory", 2026-12-09 and 2026-12-11). Printed
// after each tournament, in `s`, and when a streak of refused sends begins.
// Read it as: in flight high and stuck = the radio stopped sending packets;
// in flight near 0 with low free RAM = memory ran out; free RAM falling from
// one tournament to the next = a leak.
static void printRadioLine(const char* tag) {
    EspNowRadio::Heap h = EspNowRadio::internalHeap();
    uint32_t now = millis();
    Serial.printf("[radio] %s: sent %lu, done %lu (not acked %lu), in flight %lu, last done %lu ms ago, refused %lu (last code %d); "
                  "RAM free %lu KB, lowest %lu KB, largest block %lu KB; up %lu s\n",
                  tag, (unsigned long)EspNowRadio::accepted(), (unsigned long)EspNowRadio::done(),
                  (unsigned long)EspNowRadio::undelivered(), (unsigned long)EspNowRadio::inFlight(),
                  (unsigned long)(now - EspNowRadio::lastDoneMs()), (unsigned long)EspNowRadio::sendErrors(),
                  EspNowRadio::lastSendError(), (unsigned long)(h.freeNow >> 10), (unsigned long)(h.minEver >> 10),
                  (unsigned long)(h.largest >> 10), (unsigned long)(now / 1000));
    // Pacing (1.6.9): waiting = packets queued now, peak = most ever queued,
    // late = sent on the 20 ms deadline because a callback was late or lost,
    // dropped = queue full (should stay 0; the protocol resends them).
    const tttlink::SendPacer& p = radio.pacer();
    Serial.printf("[radio] pacing %s: waiting %d, peak %d, late %lu, refused %lu, dropped %lu\n",
                  radio.paced() ? "on" : "off", p.waiting(), p.peak(), (unsigned long)p.late(),
                  (unsigned long)p.refused(), (unsigned long)p.dropped());
}

// The panel's extra lines: mode, nodes and channel ("ch"), firmware version.
static gwui::PanelExtras extras() {
    static char footer[24];
    snprintf(footer, sizeof footer, "nodes: %d/2 ch %u", gw->nodeCount(), (unsigned)GW_CHANNEL);
    bool on = gw->phase() != tttgw::Phase::Idle;
    return {on ? "PLAY" : "TRAIN", footer, "fw " FW_VERSION};
}

// ---------------------------------------------------------------------------
// Serial log and screen, driven by what the gateway reports

// Fills in tttgw::Events: each function runs when the gateway reports that event.
class Log : public tttgw::Events {
public:
    void nodeJoined(int slot, const tttgw::Node& n) override {
        Serial.printf("[node] %s joined as player %d (%s)\n", n.name, slot + 1, macText(n.mac));
        // "A legendary Champion has entered the arena!" Only for a new node: one
        // that reboots keeps its slot and is not announced again.
        announcer.play(gwsound::Clip::Arrival);
        screen::drawAll(gw->match(), extras());
    }
    void nodeRefused(const tttlink::Mac& mac) override {
        if (refusedOnce_) return;   // a third node keeps broadcasting: say it once
        refusedOnce_ = true;
        Serial.printf("[node] %s refused: both player slots are taken\n", macText(mac));
    }
    void statusReceived(int, const tttgw::Node& n) override {
        const tttlink::StatusReport& s = n.last;
        Serial.printf("[status] %s %s phase %u gen %lu defence %.2f%% random %.1f%% heap %u KB up %lu s\n", n.name,
                      s.mode ? "play" : "train", s.phase, (unsigned long)s.generation, s.defence / 100.0,
                      s.randomScore / 10.0, s.freeHeapKb, (unsigned long)s.uptimeS);
    }
    void tournamentStarted(uint16_t id) override {
        errorsAtStart_ = EspNowRadio::sendErrors();
        const gwui::Match& m = gw->match();
        Serial.printf("[tournament %u] start, tick %lu: %s vs %s, up to %u games or %lu min\n", id,
                      (unsigned long)gw->tick(), m.name(0), m.name(1), gw->settings().games,
                      (unsigned long)(gw->settings().timeLimitMs / 60000));
    }
    void tournamentSkipped(const char* why) override {
        Serial.printf("[tick %lu] no tournament: %s\n", (unsigned long)gw->tick(), why);
    }
    void gameStarted(const gwui::Match& m) override {
        len_ = snprintf(moves_, sizeof moves_, "[game %u] X %s, O %s:", m.gameId(), m.name(m.playerOf(1)),
                        m.name(m.playerOf(-1)));
        screen::drawAll(m, extras());
    }
    void moved(const gwui::Match& m, int previousLastMove) override {
        if (len_ < (int)sizeof moves_ - 4) len_ += snprintf(moves_ + len_, sizeof moves_ - len_, " %d", m.lastMove());
        screen::drawMove(m, previousLastMove, extras());
    }
    void rejected(int slot, tttlink::AckCode code) override {
        static const char* names[] = {"ok", "illegal move", "stale", "wrong mode"};
        Serial.printf("[referee] move from %s refused: %s\n", gw->node(slot).name, names[uint8_t(code) & 3]);
    }
    void gameEnded(const gwui::Match& m) override {
        ttt::Status st = m.status();
        const char* why = m.forfeited() ? " (forfeit)" : "";
        if (st == ttt::kDraw) Serial.printf("%s -> draw\n", moves_);
        else Serial.printf("%s -> %s wins%s\n", moves_, m.name(m.playerOf(st == ttt::kXWins ? 1 : -1)), why);
        screen::drawAll(m, extras());
    }
    void tournamentEnded(uint16_t id, bool completed) override {
        const tttgw::Node& a = gw->node(0);
        const tttgw::Node& b = gw->node(1);
        Serial.printf("[tournament %u] %s after %u games: %s %u wins, %s %u wins, %u draws", id,
                      completed ? "over" : "stopped", gw->gamesPlayed(), a.name, a.wins, b.name, b.wins, a.draws);
        if (completed) {
            if (a.rank == b.rank) Serial.print(" -> tie\n");
            else Serial.printf(" -> %s wins the tournament\n", (a.rank == 1 ? a : b).name);
        } else {
            Serial.print(" (a node stopped answering)\n");
        }
        Serial.printf("[tournament %u] nodes back to training; next in %lu min\n", id,
                      (unsigned long)((gw->nextTickMs() - millis()) / 60000));
        printRadioLine("after tournament");
        // Radio stall guard (gateway 1.6.5): on 2026-12-09 nothing was heard from
        // either node for 5 hours, so one tournament stopped after 773 games and
        // every later one stopped at once with 0 games. After
        // kStopsBeforeRestart stopped tournaments in a row (a node stopped
        // answering), restart: the players are forgotten, the nodes find the
        // gateway again, and no tournament starts until two nodes have joined.
        if (!completed) stopsInRow_++;
        else stopsInRow_ = 0;
        if (stopsInRow_ > 0) {
            Serial.printf("[gateway] radio check: send errors %lu (last code %d), %s last heard %lu s ago, %s last heard %lu s ago\n",
                          (unsigned long)EspNowRadio::sendErrors(), EspNowRadio::lastSendError(), a.name,
                          (unsigned long)((millis() - a.lastSeenMs) / 1000), b.name,
                          (unsigned long)((millis() - b.lastSeenMs) / 1000));
        }
        // 2026-12-11: the radio wedged mid-tournament (43 sends refused with
        // "out of memory" in 5 seconds). Waiting for a second stopped tournament
        // would idle an hour for nothing, so a stop with many refused sends
        // restarts at once. The nodes now rejoin by themselves (NodeLink play timeout).
        uint32_t refused = EspNowRadio::sendErrors() - errorsAtStart_;
        bool wedged = !completed && refused >= kRefusedForQuickRestart;
        if (stopsInRow_ >= kStopsBeforeRestart || wedged) {
            if (wedged) Serial.printf("[gateway] %lu sends refused during the tournament: restarting the gateway\n", (unsigned long)refused);
            else Serial.printf("[gateway] %d tournaments in a row stopped: restarting the gateway\n", stopsInRow_);
            Serial.flush();
            delay(200);
            ESP.restart();
        }
        screen::drawAll(gw->match(), extras());
    }

private:
    char moves_[96];   // this game's moves as text, printed when it ends
    int len_ = 0;
    bool refusedOnce_ = false;
    int stopsInRow_ = 0;   // tournaments in a row that stopped because a node stopped answering
    static constexpr int kStopsBeforeRestart = 2;
    uint32_t errorsAtStart_ = 0;   // EspNowRadio::sendErrors() when the tournament began
    static constexpr uint32_t kRefusedForQuickRestart = 10;
};

static Log events;

// ---------------------------------------------------------------------------
// Commands

static void printHelp() {
    Serial.println("commands: t start a tournament now   x stop after this game   l add a stand-in player");
    Serial.println("          f fuller/minimal messages  s status   h help");
    Serial.println("          a play the arrival clip    m sound on/off             r restart the gateway");
    Serial.println("          p pacing on/off (one radio send at a time; on at boot)");
}

static void printStatus() {
    static const char* phases[] = {"idle (nodes train)", "starting", "playing", "between games", "ending"};
    tttgw::Settings& s = gw->settings();
    Serial.printf("[gateway] fw %s  mac %s  channel %u  %s\n", FW_VERSION, macText(EspNowRadio::ownMac()),
                  radio.channel(), phases[uint8_t(gw->phase())]);
    Serial.printf("[gateway] %u games or %lu min per tournament, %s messages, next tick in %ld s, rx overflows %lu, send errors %lu (last code %d)\n",
                  s.games, (unsigned long)(s.timeLimitMs / 60000), s.fuller ? "fuller" : "minimal",
                  (long)(int32_t)(gw->nextTickMs() - millis()) / 1000, (unsigned long)EspNowRadio::overflows(),
                  (unsigned long)EspNowRadio::sendErrors(), EspNowRadio::lastSendError());
    printRadioLine("status");
    for (int i = 0; i < 2; i++) {
        const tttgw::Node& n = gw->node(i);
        if (!n.used) Serial.printf("[gateway] player %d: none yet\n", i + 1);
        else Serial.printf("[gateway] player %d: %s %s, last heard %lu s ago\n", i + 1, n.name, macText(n.mac),
                           (unsigned long)((millis() - n.lastSeenMs) / 1000));
    }
}

static void addStandIn() {
    if (gw->nodeCount() + 1 > 2 || !radio.addStandIn(esp_random())) {
        Serial.println("[stand-in] no free player slot");
        return;
    }
    Serial.printf("[stand-in] added %s; it joins like a node\n", radio.standIns() == 1 ? "Heuristic" : "Random");
}

static void handleCommand(char c) {
    tttgw::Settings& s = gw->settings();
    switch (c) {
        case 't':
            if (!gw->startTournament(millis())) Serial.println("[gateway] cannot start: need two players and no tournament on");
            break;
        case 'x': gw->stopTournament(); Serial.println("[gateway] stopping after this game"); break;
        case 'l': addStandIn(); break;
        case 'f':
            s.fuller = !s.fuller;
            Serial.printf("[gateway] %s messages\n", s.fuller ? "fuller" : "minimal");
            break;
        case 'a':
            if (!announcer.play(gwsound::Clip::Arrival)) Serial.println("[sound] not queued: muted or queue full");
            break;
        case 'm':
            announcer.setMuted(!announcer.muted());
            Serial.printf("[sound] %s\n", announcer.muted() ? "off" : "on");
            break;
        case 's': printStatus(); break;
        case 'p':
            radio.setPaced(!radio.paced());
            Serial.printf("[radio] pacing %s\n", radio.paced() ? "on: one send at a time" : "off: sends go out at once");
            break;
        case 'r':
            // Same as the reset button: players are forgotten and join again (with
            // their fanfare). The USB serial port drops for a moment; the monitor reconnects.
            Serial.println("[gateway] restarting...");
            Serial.flush();
            delay(100);
            ESP.restart();
            break;
        case 'h': case '?': printHelp(); break;
        default: break;
    }
}

// Starts the speaker and says on serial what it found.
static void startSound() {
    if (GW_SOUND == 0) {
        Serial.println("[boot] sound off (GW_SOUND=0)");
        return;
    }
    gwsound::WavInfo w;
    if (!sound::clipWav(gwsound::Clip::Arrival, w)) {
        Serial.println("[boot] sound: arrival clip is not a 16-bit PCM WAV; it will not play");
    } else {
        Serial.printf("[boot] sound: arrival clip %lu ms, %lu Hz, %s\n", (unsigned long)w.durationMs(),
                      (unsigned long)w.sampleRate, w.channels == 1 ? "mono" : "stereo");
    }
    if (!speaker.begin(GW_VOLUME)) Serial.println("[boot] sound: speaker failed to start");
}

// Gateway 1.6.8: acts on a streak of refused sends at once (RadioWatch.h):
// wait, then restart ESP-NOW, then WiFi, then the board, and logs which cure
// worked. The log lines are what tells where the fault is.
static const char* cureName(tttlink::RadioWatch::Cure c) {
    switch (c) {
        case tttlink::RadioWatch::Cure::Reinit: return "ESP-NOW restart";
        case tttlink::RadioWatch::Cure::WifiRestart: return "WiFi restart";
        default: return "waiting";
    }
}

static void watchRadio(uint32_t now) {
    using A = tttlink::RadioWatch::Action;
    tttlink::RadioWatch& w = radio.watch();
    static uint32_t lastProbeMs = 0;
    switch (w.poll(now)) {
        case A::FirstRefusal:
            printRadioLine("sends refused");
            break;
        case A::Reinit:
            Serial.printf("[radio] sends refused for %lu ms (%lu in a row): restarting ESP-NOW\n",
                          (unsigned long)w.streakMs(now), (unsigned long)w.streak());
            printRadioLine("before ESP-NOW restart");
            if (!radio.reinit()) Serial.println("[radio] ESP-NOW failed to restart");
            radio.probe();
            lastProbeMs = now;
            break;
        case A::WifiRestart:
            Serial.printf("[radio] still refused after the ESP-NOW restart (%lu ms): restarting WiFi\n",
                          (unsigned long)w.streakMs(now));
            printRadioLine("before WiFi restart");
            if (!radio.wifiRestart()) Serial.println("[radio] ESP-NOW failed to start after the WiFi restart");
            radio.probe();
            lastProbeMs = now;
            break;
        case A::Restart:
            Serial.printf("[radio] still refused after the WiFi restart (%lu ms, %lu sends in all): restarting the gateway\n",
                          (unsigned long)w.streakMs(now), (unsigned long)w.streak());
            printRadioLine("before restart");
            Serial.flush();
            delay(200);
            ESP.restart();
            break;
        case A::Recovered:
            Serial.printf("[radio] sends accepted again after %lu refused in %lu ms (cure: %s)\n",
                          (unsigned long)w.lastStreak(), (unsigned long)w.lastStreakMs(),
                          cureName(w.recoveredBy()));
            printRadioLine("recovered");
            break;
        case A::None:
            break;
    }
    // While refused, test the radio every 200 ms even when the protocol has
    // nothing to send (between tournaments), so a cure is noticed.
    if (w.streak() > 0 && now - lastProbeMs >= 200) {
        radio.probe();
        lastProbeMs = now;
    }
}

// ---------------------------------------------------------------------------

void setup() {
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 1500) delay(10);   // give the USB serial a moment to open
    Serial.println("[boot] gateway " FW_VERSION);
    screen::begin();
    startSound();

    if (!radio.begin(GW_CHANNEL)) Serial.println("[boot] ESP-NOW failed to start");
    radio.setGatewayMac(EspNowRadio::ownMac());
    // One send in flight at a time: never refused in the stress test (doc/espnow-stress.md).
    radio.setPaced(true);

    tttgw::Settings s;
    // With a screen, slow down so people can follow; headless, play at link speed.
    s.moveGapMs = GW_DISPLAY ? 600 : 0;
    s.gameGapMs = GW_DISPLAY ? 2500 : 100;
    gw = new tttgw::Gateway(radio, events, s, uint16_t(esp_random()));

    // The pio env is based on the 8 MB DevKitC board definition; these show the N16R8 settings took.
    Serial.printf("[boot] flash %u MB, PSRAM %u KB, display %s\n", (unsigned)(ESP.getFlashChipSize() >> 20),
                  (unsigned)(ESP.getPsramSize() >> 10), GW_DISPLAY ? "on" : "off (headless)");
    printStatus();
    printHelp();
    screen::drawAll(gw->match(), extras());
}

void loop() {
    uint32_t now = millis();
    tttlink::Frame f;
    while (radio.receive(f)) gw->onReceive(f.peer, f.data, f.len, now);
    radio.pollStandIns(now);
    gw->poll(now);
    radio.poll(now);   // paced sends: the next waiting packet, once the last one is reported
    watchRadio(now);
    announcer.poll();

    while (Serial.available()) handleCommand((char)Serial.read());
    switch (screen::pollTap(now)) {
        case gwui::Button::kNew: handleCommand('t'); break;    // NEW: tournament now
        case gwui::Button::kMode: handleCommand('l'); break;   // MODE: add a stand-in player
        default: break;
    }
    delay(1);
}
