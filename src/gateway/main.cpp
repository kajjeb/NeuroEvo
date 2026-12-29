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
#define FW_VERSION "1.9.4"

#include <Arduino.h>
#include <Gateway.h>
#include <GatewaySound.h>
#include <GatewayUi.h>
#include <Journal.h>
#include <TicTacToe.h>
#include <PowerReport.h>
#include <ScreenModel.h>
#include <TournamentReport.h>
#if __has_include(<esp_random.h>)
#include <esp_random.h>
#endif

#include "Config.h"
#include "Screen.h"
#include "Sound.h"
#include "StandIns.h"
#include "Upload.h"

static GatewayRadio radio;               // ESP-NOW plus the stand-in players (StandIns.h)
static tttgw::Gateway* gw = nullptr;     // gw = the gateway logic (lib/TttGateway), made in setup()
static sound::GatewaySpeaker speaker;    // the speaker picked by GW_SOUND (Sound.h)
static gwsound::Announcer announcer(speaker);   // plays the clips one after another

// Step 1g: the tournament result file for the site. Log fills `rec` while games
// are played; when the tournament ends it is queued in `pending` and sent from
// loop() (sendReport) once the nodes are training again.
static ttreport::Recorder rec;
static ttreport::PowerRecorder powerRec;   // the same for a Tournament of Power (three or more players)
static upload::Config netCfg;
static struct Pending {
    bool on = false;
    ttreport::Recorder rec;     // copy of the finished tournament (small: about 0.5 KB)
    ttreport::PowerRecorder power;   // or the copy of a Tournament of Power (about 2 KB)
    bool isPower = false;
    uint32_t startMs = 0, endMs = 0;   // millis() at start and end, turned into clock time once the internet gives it
    uint32_t nextTryMs = 0;
    int tries = 0;
} pending;
static constexpr int kUploadTries = 4;
static constexpr uint32_t kRetryMs = 5UL * 60000;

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

// ---------------------------------------------------------------------------
// The screen. Tournaments run at full speed and the screen shows where they are a few times a
// second. Tapping the board slows the game down for a while so people can follow it.

static constexpr uint32_t kFrameMs = 150;
static constexpr uint32_t kWatchMs = 60000;   // slow play ends by itself, so it cannot eat the time limit
static constexpr uint32_t kWatchMoveGapMs = 600, kWatchGameGapMs = 2500;
static constexpr uint32_t kMoveGapMs = 0, kGameGapMs = 100;
static uint32_t watchUntilMs = 0;   // 0 = full speed
static gwui::View champion;         // the result screen, kept until a tap or the next tournament
static bool showChampion = false;

static void setWatch(bool on) {
    watchUntilMs = on ? (millis() + kWatchMs) | 1 : 0;
    gw->settings().moveGapMs = on ? kWatchMoveGapMs : kMoveGapMs;
    gw->settings().gameGapMs = on ? kWatchGameGapMs : kGameGapMs;
}

// The header's second line and the text under the progress bar.
static void fillTexts(gwui::View& v) {
    snprintf(v.version, sizeof v.version, "fw " FW_VERSION);
    snprintf(v.status, sizeof v.status, "nodes %d/%d  ch%u", gw->nodeCount(), gw->settings().maxPlayers, (unsigned)GW_CHANNEL);
    if (watchUntilMs) snprintf(v.speed, sizeof v.speed, "WATCH %lus (tap: max)", (unsigned long)((int32_t)(watchUntilMs - millis()) / 1000));
    else snprintf(v.speed, sizeof v.speed, "tap board to watch");
    if (v.screen == gwui::View::kLobby) {
        int32_t left = (int32_t)(gw->nextTickMs() - millis()) / 60000;
        snprintf(v.speed, sizeof v.speed, "next in %ld min", (long)(left < 0 ? 0 : left + 1));
    }
}

static void updateScreen(uint32_t now) {
    static uint32_t lastMs = 0;
    if (watchUntilMs && (int32_t)(now - watchUntilMs) >= 0) setWatch(false);
    if (now - lastMs < kFrameMs) return;
    lastMs = now;
    if (showChampion && gw->phase() == tttgw::Phase::Idle) {
        screen::draw(champion);
        return;
    }
    static gwui::View v;
    tttgw::fillView(*gw, v);
    fillTexts(v);
    screen::draw(v);
}

// Keeps the final places on screen after a tournament that ran to its end.
static void keepResult() {
    tttgw::fillView(*gw, champion);
    champion.screen = gwui::View::kChampion;
    champion.nRows = 0;
    for (int i = 0; i < tttgw::kMaxPlayers; i++) {
        const tttgw::Node& n = gw->node(i);
        if (!n.used || !n.rank) continue;
        gwui::Row& r = champion.rows[champion.nRows++];
        tttgw::copyName(r.name, sizeof r.name, n.name);
        r.rank = n.rank;
    }
    snprintf(champion.title, sizeof champion.title, "FINAL RESULT");
    fillTexts(champion);
    snprintf(champion.status, sizeof champion.status, "%u games played", (unsigned)gw->gamesPlayed());
    showChampion = true;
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
    }
    void nodeRefused(const tttlink::Mac& mac) override {
        if (refusedOnce_) return;   // a third node keeps broadcasting: say it once
        refusedOnce_ = true;
        Serial.printf("[node] %s refused: all player slots are taken\n", macText(mac));
    }
    void statusReceived(int, const tttgw::Node& n) override {
        const tttlink::StatusReport& s = n.last;
        Serial.printf("[status] %s %s phase %u gen %lu defence %.2f%% random %.1f%% heap %u KB up %lu s\n", n.name,
                      s.mode ? "play" : "train", s.phase, (unsigned long)s.generation, s.defence / 100.0,
                      s.randomScore / 10.0, s.freeHeapKb, (unsigned long)s.uptimeS);
    }
    // Three or more players: Tournament of Power (step 1h). Prelims in rounds, then the playoff bracket.
    void powerModeStarted(int players) override {
        Serial.printf("[power] *** TOURNAMENT OF POWER! *** %d players: prelims in %d rounds (%u games a match), then the playoff bracket (%u games a match)\n",
                      players, tttgw::roundCount(players), gw->settings().gamesPerMatch, gw->settings().gamesPerPlayoffMatch);
    }
    void matchStarted(int stage, int round, int slotA, int slotB, uint16_t games) override {
        powerRec.matchStarted(stage, round, slotA, slotB, games);
        if (!gw->powerMode()) return;   // two players: the old setup, nothing to announce
        if (stage == 0) Serial.printf("[power] prelim round %d: %s vs %s, %u games\n", round, gw->node(slotA).name, gw->node(slotB).name, games);
        else Serial.printf("[power] playoff: %s vs %s, %u games\n", gw->node(slotA).name, gw->node(slotB).name, games);
    }
    void matchEnded(int slotA, int slotB, int winnerSlot) override {
        powerRec.matchEnded(slotA, slotB, winnerSlot);   // by pair: with parallelMatches two matches are on at once
        if (!gw->powerMode()) return;
        const tttgw::Node& a = gw->node(slotA);
        const tttgw::Node& b = gw->node(slotB);
        Serial.printf("[power] match over: %s %u pts, %s %u pts (totals so far)", a.name, a.points, b.name, b.points);
        if (winnerSlot >= 0) Serial.printf(" -> %s goes through", gw->node(winnerSlot).name);
        Serial.println();
    }
    void wipeAnswered(int slot, bool acked) override {
        const tttgw::Node& n = gw->node(slot);
        if (acked) Serial.printf("[wipe] %s confirmed: it wipes itself and restarts, then joins again from scratch\n", n.name);
        else Serial.printf("[wipe] %s did not answer (5 tries): not wiped; try W W again\n", n.name);
    }
    void nodeWithdrawn(int slot) override {
        powerRec.setWithdrawn(slot);
        Serial.printf("[power] %s stopped answering: withdrawn from this tournament\n", gw->node(slot).name);
    }
    void tournamentStarted(uint16_t id) override {
        startMs_ = millis();
        showChampion = false;
        if (gw->powerMode()) {   // the site file has its own recorder for this
            powerRec.begin(id, FW_VERSION);
            for (int i = 0; i < tttgw::kMaxPlayers; i++) {
                const tttgw::Node& n = gw->node(i);
                if (!n.used) continue;
                ttreport::Player p;
                snprintf(p.id, sizeof p.id, "%s", pId(i));
                snprintf(p.name, sizeof p.name, "%s", n.name);
                p.generation = n.last.generation;
                snprintf(p.fw, sizeof p.fw, "%.7s", n.last.fw);
                p.vary = n.last.vary;
                powerRec.addPlayer(i, p);
            }
            errorsAtStart_ = EspNowRadio::sendErrors();
            Serial.printf("[tournament %u] start, tick %lu, %d players, up to %lu min\n", id, (unsigned long)gw->tick(),
                          gw->nodeCount(), (unsigned long)(gw->settings().timeLimitMs / 60000));
            return;
        }
        ttreport::Player p[2];
        for (int i = 0; i < 2; i++) {
            const tttgw::Node& n = gw->node(i);
            snprintf(p[i].id, sizeof p[i].id, "%02x%02x", n.mac.b[4], n.mac.b[5]);   // last 4 hex digits of the MAC
            snprintf(p[i].name, sizeof p[i].name, "%s", n.name);
            p[i].generation = n.last.generation;
            snprintf(p[i].fw, sizeof p[i].fw, "%.7s", n.last.fw);   // fw is not always NUL-terminated
            p[i].vary = n.last.vary;
        }
        rec.begin(id, FW_VERSION, p[0], p[1]);
        errorsAtStart_ = EspNowRadio::sendErrors();
        const gwui::Match& m = gw->match();
        Serial.printf("[tournament %u] start, tick %lu: %s vs %s, up to %u games or %lu min\n", id,
                      (unsigned long)gw->tick(), m.name(0), m.name(1), gw->settings().games,
                      (unsigned long)(gw->settings().timeLimitMs / 60000));
    }
    void tournamentSkipped(const char* why) override {
        Serial.printf("[tick %lu] no tournament: %s\n", (unsigned long)gw->tick(), why);
    }
    // With parallelMatches two games are on at once: each lane keeps its own move list (cells_, moves_).
    void gameStarted(const gwui::Match& m) override {
        int l = lane(m);
        nMoves_[l] = 0;
        len_[l] = snprintf(moves_[l], sizeof moves_[l], "%s[game %u] X %s, O %s:", l ? "[lane 2] " : "", m.gameId(),
                           m.name(m.playerOf(1)), m.name(m.playerOf(-1)));
    }
    void moved(const gwui::Match& m, int previousLastMove) override {
        int l = lane(m);
        if (nMoves_[l] < 9) cells_[l][nMoves_[l]++] = (uint8_t)m.lastMove();
        if (len_[l] < (int)sizeof moves_[l] - 4)
            len_[l] += snprintf(moves_[l] + len_[l], sizeof moves_[l] - len_[l], " %d", m.lastMove());
    }
    void rejected(int slot, tttlink::AckCode code) override {
        static const char* names[] = {"ok", "illegal move", "stale", "wrong mode"};
        Serial.printf("[referee] move from %s refused: %s\n", gw->node(slot).name, names[uint8_t(code) & 3]);
    }
    void gameEnded(const gwui::Match& m) override {
        ttt::Status st = m.status();
        int l = lane(m);
        int winnerSlot = st == ttt::kDraw ? -1 : m.playerOf(st == ttt::kXWins ? 1 : -1);
        if (gw->powerMode())   // seats (0 or 1 in this match) become node slots for the site file
            powerRec.addGame(gw->slotOfSeat(l, m.playerOf(1)), gw->slotOfSeat(l, m.playerOf(-1)), cells_[l], nMoves_[l],
                             winnerSlot < 0 ? -1 : gw->slotOfSeat(l, winnerSlot), m.forfeited());
        else rec.addGame(m.playerOf(1), cells_[l], nMoves_[l], winnerSlot, m.forfeited());
        const char* why = m.forfeited() ? " (forfeit)" : "";
        if (st == ttt::kDraw) Serial.printf("%s -> draw\n", moves_[l]);
        else Serial.printf("%s -> %s wins%s\n", moves_[l], m.name(m.playerOf(st == ttt::kXWins ? 1 : -1)), why);
    }
    // Traffic test counters of the tournament that just ended (doc/step1h-options.md, "Later test").
    void printTraffic() {
        const tttgw::Traffic& t = gw->traffic();
        uint32_t span = t.lastMs - t.firstMs;
        Serial.printf("[traffic] parallel %s: %lu games, %lu sends (%lu repeats), %lu move requests, %lu forfeits, %lu refused replies, "
                      "most games at once %u, parallel rounds %lu, %.2f games/s, send errors since start %lu\n",
                      gw->settings().parallelMatches ? "ON" : "off", (unsigned long)t.games, (unsigned long)t.sends,
                      (unsigned long)t.retries, (unsigned long)t.moveRequests, (unsigned long)t.forfeits, (unsigned long)t.rejected,
                      t.maxGamesAtOnce, (unsigned long)t.parallelRounds, span ? 1000.0 * t.games / span : 0.0,
                      (unsigned long)(EspNowRadio::sendErrors() - errorsAtStart_));
    }
    void tournamentEnded(uint16_t id, bool completed) override {
        if (completed) keepResult();
        const tttgw::Node& a = gw->node(0);
        const tttgw::Node& b = gw->node(1);
        if (gw->powerMode()) {
            Serial.printf("[tournament %u] %s after %u games\n", id, completed ? "over" : "stopped", gw->gamesPlayed());
            for (int rank = 1; completed && rank <= tttgw::kMaxPlayers; rank++)
                for (int i = 0; i < tttgw::kMaxPlayers; i++) {
                    const tttgw::Node& n = gw->node(i);
                    if (n.used && n.rank == rank)
                        Serial.printf("[power] %d. %s: %u points, %u wins, %u draws, %u losses%s\n", rank, n.name, n.points,
                                      n.wins, n.draws, n.losses, n.withdrawn ? " (withdrawn)" : "");
                }
            Serial.printf("[tournament %u] nodes back to training; next in %lu min\n", id,
                          (unsigned long)((gw->nextTickMs() - millis()) / 60000));
            printRadioLine("after tournament");
            printTraffic();
            if (!completed) stopsInRow_++;
            else stopsInRow_ = 0;
            queuePowerReport(completed);
            uint32_t refused = EspNowRadio::sendErrors() - errorsAtStart_;
            bool wedged = !completed && refused >= kRefusedForQuickRestart;
            if (stopsInRow_ >= kStopsBeforeRestart || wedged) {
                Serial.println("[gateway] radio trouble during Tournament of Power: restarting the gateway");
                Serial.flush();
                delay(200);
                ESP.restart();
            }
            return;
        }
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
        queueReport(completed);
        uint32_t refused = EspNowRadio::sendErrors() - errorsAtStart_;
        bool wedged = !completed && refused >= kRefusedForQuickRestart;
        if (stopsInRow_ >= kStopsBeforeRestart || wedged) {
            if (wedged) Serial.printf("[gateway] %lu sends refused during the tournament: restarting the gateway\n", (unsigned long)refused);
            else Serial.printf("[gateway] %d tournaments in a row stopped: restarting the gateway\n", stopsInRow_);
            Serial.flush();
            delay(200);
            ESP.restart();
        }
    }

    // Tournament of Power: places, streaks and moods for every player, then the file waits for the upload.
    void queuePowerReport(bool completed) {
        if (powerRec.gamesPlayed() == 0) return;
        if (radio.standIns() > 0) return;   // test players: keep them off the public site
        if (completed) {   // same rules as queueReport: only a tournament that ran to its end counts
            for (int i = 0; i < tttgw::kMaxPlayers; i++) {
                const tttgw::Node& n = gw->node(i);
                if (!n.used) continue;
                powerRec.setPlace(i, n.rank, n.withdrawn);
                uint8_t streak = streaks_.update(pId(i), n.rank == 1);
                powerRec.setStreak(i, streak);
                powerRec.setMood(i, moods_.update(pId(i), n.wins, n.losses, n.games, streak));
            }
        }
        pending.on = true;
        pending.isPower = true;
        pending.power = powerRec;
        pending.startMs = startMs_;
        pending.endMs = millis();
        pending.nextTryMs = millis();
        pending.tries = 0;
    }

    // Called at the end of tournamentEnded, before any restart.
    void queueReport(bool completed) {
        if (rec.gamesPlayed() == 0) return;   // nothing to show
        if (radio.standIns() > 0) return;     // test players: keep them off the public site
        // Step 1f: tournaments won in a row, for the winner's interview. Only a tournament
        // that ran to its end counts; one cut short by a silent node leaves the streaks alone.
        if (completed) {
            int w = rec.winner();
            uint8_t s0 = streaks_.update(pId(0), w == 0), s1 = streaks_.update(pId(1), w == 1);
            rec.setStreaks(s0, s1);
            // Job C: mood from this tournament's margin and streak, faded from the last one.
            rec.setMoods(moods_.update(pId(0), rec.won(0), rec.lost(0), rec.gamesPlayed(), s0),
                         moods_.update(pId(1), rec.won(1), rec.lost(1), rec.gamesPlayed(), s1));
        }
        pending.on = true;
        pending.isPower = false;
        pending.rec = rec;
        pending.startMs = startMs_;
        pending.endMs = millis();
        pending.nextTryMs = millis();
        pending.tries = 0;
    }

private:
    // The player's id as the site file writes it: last 4 hex digits of the MAC address.
    const char* pId(int slot) {
        const tttlink::Mac& m = gw->node(slot).mac;
        snprintf(idBuf_[slot], sizeof idBuf_[slot], "%02x%02x", m.b[4], m.b[5]);
        return idBuf_[slot];
    }
    ttjournal::Moods moods_;       // same: lost on a reboot, every mood restarts at 0 (calm)
    ttjournal::Streaks streaks_;   // lost on a reboot, so the first tournament after one counts as 1
    char idBuf_[tttgw::kMaxPlayers][5];
    int lane(const gwui::Match& m) const { int l = gw->laneOf(m); return l < 0 ? 0 : l; }
    uint8_t cells_[2][9];   // each lane's game: its moves, for the site file
    int nMoves_[2] = {0, 0};
    uint32_t startMs_ = 0;
    char moves_[2][110];   // each lane's game as text, printed when it ends
    int len_[2] = {0, 0};
    bool refusedOnce_ = false;
    int stopsInRow_ = 0;   // tournaments in a row that stopped because a node stopped answering
    static constexpr int kStopsBeforeRestart = 2;
    uint32_t errorsAtStart_ = 0;   // EspNowRadio::sendErrors() when the tournament began
    static constexpr uint32_t kRefusedForQuickRestart = 10;
};

static Log events;

// ---------------------------------------------------------------------------
// Upload to the site (step 1g)

// Tries once to send the pending tournament file. Blocks for up to about 40 s
// (WiFi join, clock, HTTPS), so loop() only calls it while the nodes train.
static void sendReport() {
    pending.tries++;
    pending.nextTryMs = millis() + kRetryMs;
    int64_t now = upload::connectAndSync(netCfg);
    bool ok = false;
    if (now) {
        // Times for the file: now minus how long ago the tournament started and ended.
        uint32_t t = millis();
        int64_t start = now - (int64_t)((t - pending.startMs) / 1000), end = now - (int64_t)((t - pending.endMs) / 1000);
        char startIso[21], endIso[21], path[32];
        ttreport::isoTime(start, startIso);
        ttreport::isoTime(end, endIso);
        std::string json, body;
        if (pending.isPower) pending.power.build(startIso, endIso, json);
        else pending.rec.build(startIso, endIso, json);
        char msg[48];
        snprintf(msg, sizeof msg, "Tournament %u", (unsigned)(pending.isPower ? pending.power.tournament() : pending.rec.tournament()));
        // One file per hour: a second tournament in the same hour gets HHMM.json instead.
        for (int attempt = 0; attempt < 2 && !ok; attempt++) {
            ttreport::filePath(start, attempt == 1, path);
            upload::makeBody(netCfg, json, msg, body);
            String answer;
            int code = upload::put(netCfg, path, body, answer);
            Serial.printf("[upload] PUT %s: HTTP %d, %u bytes of JSON\n", path, code, (unsigned)json.size());
            if (code == 200 || code == 201) ok = true;
            else if (code != 422) { Serial.printf("[upload] %.200s\n", answer.c_str()); break; }   // 422 = name taken: try the minute name
        }
    }
    upload::disconnect();
    radio.setChannel(GW_CHANNEL);   // back to the players' channel
    Serial.printf("[upload] %s; ESP-NOW back on channel %u\n", ok ? "done" : "failed", radio.channel());
    if (ok) pending.on = false;
    else if (pending.tries >= kUploadTries) {
        pending.on = false;
        Serial.println("[upload] giving up on this tournament: its file is dropped (the next one will be sent)");
    } else Serial.printf("[upload] retry %d of %d in %lu min\n", pending.tries + 1, kUploadTries, (unsigned long)(kRetryMs / 60000));
}

// ":wifi <name> <password>", ":token <github token>", ":repo owner/name",
// ":branch name", ":net" (show what is set; secrets are hidden).
static void handleLine(String line) {
    line.trim();
    int sp = line.indexOf(' ');
    String cmd = sp < 0 ? line : line.substring(0, sp), arg = sp < 0 ? "" : line.substring(sp + 1);
    arg.trim();
    if (cmd == "wifi" && upload::hasBuiltInSsid()) {
        // The name is built in (Secrets.h): everything after :wifi is the password, spaces included.
        upload::save("pass", arg);
        Serial.printf("[net] wifi password saved (%u characters) for the built-in name\n", (unsigned)arg.length());
    } else if (cmd == "wifi") {
        // A name with spaces goes in double quotes: :wifi "My Network" password
        int s2 = arg.startsWith("\"") ? arg.indexOf('"', 1) + 1 : arg.indexOf(' ');
        if (s2 < 0) s2 = -1;
        String name = s2 <= 0 ? arg : arg.substring(0, s2), pass = s2 <= 0 ? "" : arg.substring(s2 + 1);
        if (name.startsWith("\"") && name.endsWith("\"") && name.length() >= 2) name = name.substring(1, name.length() - 1);
        pass.trim();
        upload::save("ssid", name);
        upload::save("pass", pass);
        Serial.printf("[net] wifi saved: %s (%u password characters)\n", name.c_str(), (unsigned)pass.length());
    } else if (cmd == "token") {
        upload::save("token", arg);
        Serial.printf("[net] token saved (%u characters)\n", (unsigned)arg.length());
    } else if (cmd == "repo") {
        upload::save("repo", arg);
        Serial.printf("[net] repo saved: %s\n", arg.c_str());
    } else if (cmd == "branch") {
        upload::save("branch", arg);
        Serial.printf("[net] branch saved: %s\n", arg.c_str());
    } else if (cmd != "net") {
        Serial.println("[net] commands: :wifi <name> <password>  :token <t>  :repo owner/name  :branch name  :net");
        return;
    }
    netCfg = upload::load();
    Serial.printf("[net] wifi %s, token %s, repo %s, branch %s, report waiting: %s\n",
                  netCfg.ssid.length() ? netCfg.ssid.c_str() : "(none)", netCfg.token.length() ? "set" : "(none)",
                  netCfg.repo.c_str(), netCfg.branch.c_str(), pending.on ? "yes" : "no");
}

// ---------------------------------------------------------------------------
// Commands

static void printHelp() {
    Serial.println("commands: t start a tournament now   x stop after this game   l add a stand-in player");
    Serial.println("          f fuller/minimal messages  s status   h help");
    Serial.println("          a play the arrival clip    m sound on/off             r restart the gateway");
    Serial.println("          W wipe all nodes (twice within 10 s; also: hold BOOT for 5 s): champion, rival, name, settings");
    Serial.println("          p pacing on/off (one radio send at a time; on at boot)");
    Serial.println("          q parallel matches on/off (traffic test: two prelim matches at once; off at boot)");
    Serial.println("          u upload the last report now   :net shows the site upload settings (lines starting with a colon)");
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
    for (int i = 0; i < gw->settings().maxPlayers; i++) {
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

// Full wipe of every node. Two steps against accidents: the first W (or button press) only arms it
// and says what will happen; the second W within 10 s sends it. The button needs a 5 s hold instead.
static void sendWipe() {
    int n = gw->wipeNodes(millis());
    if (n < 0) Serial.println("[wipe] refused: a tournament is on (wait for it to end, or x to stop it)");
    else if (n == 0) Serial.println("[wipe] no node to wipe (none joined, or an order is still in flight)");
    else Serial.printf("[wipe] order sent to %d node(s): champion, rival model, name and settings are erased, then they restart\n", n);
}

static void wipeKey() {
    static uint32_t armedMs = 0;
    if (armedMs && millis() - armedMs < 10000) {
        armedMs = 0;
        sendWipe();
    } else {
        armedMs = millis();
        Serial.printf("[wipe] this erases EVERYTHING the %d joined node(s) have learned. Press W again within 10 s to confirm\n",
                      gw->nodeCount());
    }
}

static void handleCommand(char c) {
    tttgw::Settings& s = gw->settings();
    switch (c) {
        case 'W': wipeKey(); break;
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
        case 'u':
            if (!pending.on) Serial.println("[upload] nothing waiting");
            else pending.nextTryMs = millis();   // loop() sends it as soon as the nodes train
            break;
        case 'q':
            s.parallelMatches = !s.parallelMatches;
            Serial.printf("[gateway] parallel matches %s (from the next tournament; needs 4 or 5 players to have two pairs)\n",
                          s.parallelMatches ? "ON: two prelim matches at once" : "off: one game at a time");
            break;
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
    if (GW_WIPE_BUTTON_PIN >= 0) pinMode(GW_WIPE_BUTTON_PIN, INPUT_PULLUP);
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
    s.moveGapMs = kMoveGapMs;   // link speed; a tap on the board slows it for a while (setWatch)
    s.gameGapMs = kGameGapMs;
    gw = new tttgw::Gateway(radio, events, s, uint16_t(esp_random()));

    // The pio env is based on the 8 MB DevKitC board definition; these show the N16R8 settings took.
    Serial.printf("[boot] flash %u MB, PSRAM %u KB, display %s\n", (unsigned)(ESP.getFlashChipSize() >> 20),
                  (unsigned)(ESP.getPsramSize() >> 10), GW_DISPLAY ? "on" : "off (headless)");
    netCfg = upload::load();
    Serial.printf("[boot] site upload: %s\n", netCfg.ready() ? "wifi and token set" : "not set up (:net)");
    printStatus();
    printHelp();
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

    // A line starting with ":" is a settings line (read to the Enter key); anything else is a one-letter command.
    static String line;
    static bool inLine = false;
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (inLine) {
            if (c == '\n' || c == '\r') { inLine = false; handleLine(line); line = ""; }
            else if (line.length() < 200) line += c;
        } else if (c == ':') {
            inLine = true;
            line = "";
        } else {
            handleCommand(c);
        }
    }
    // The report goes out between tournaments, while nodes train; never mid-tournament.
    if (pending.on && gw->phase() == tttgw::Phase::Idle && (int32_t)(millis() - pending.nextTryMs) >= 0) {
        if (netCfg.ready()) sendReport();
        else {
            Serial.println("[upload] not set up: send :wifi <name> <password> and :token <token>, then u");
            pending.nextTryMs = millis() + kRetryMs;
        }
    }
    if (GW_WIPE_BUTTON_PIN >= 0) {
        static tttlink::HoldButton wipeButton(GW_WIPE_HOLD_MS, 1000);
        switch (wipeButton.update(digitalRead(GW_WIPE_BUTTON_PIN) == LOW, now)) {
            case tttlink::HoldButton::Event::Pressed:
                Serial.printf("[wipe] button down: hold for %u s to wipe ALL nodes, let go to cancel\n", GW_WIPE_HOLD_MS / 1000);
                break;
            case tttlink::HoldButton::Event::Warning:
                Serial.printf("[wipe] still holding... %lu of %u s\n", (unsigned long)(wipeButton.heldMs(now) / 1000), GW_WIPE_HOLD_MS / 1000);
                break;
            case tttlink::HoldButton::Event::Fired: sendWipe(); break;
            case tttlink::HoldButton::Event::Released: Serial.println("[wipe] button released early: nothing wiped"); break;
            default: break;
        }
    }
    int x, y;
    if (screen::pollTap(now, x, y)) {
        if (showChampion && gw->phase() == tttgw::Phase::Idle) showChampion = false;   // any tap leaves the result
        else if (gwui::RetroView::buttonAt(x, y) == gwui::Button::kNew) handleCommand('t');    // START: tournament now
        else if (gwui::RetroView::buttonAt(x, y) == gwui::Button::kMode) handleCommand('l');   // +BOT: add a stand-in player
        else if (gwui::RetroView::cellAt(x, y) >= 0) setWatch(!watchUntilMs);
    }
    updateScreen(now);
    delay(1);
}
