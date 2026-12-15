// ESP-NOW stress test (step 1b), apart from the game: is the "out of memory"
// wedge (ESP_ERR_ESPNOW_NO_MEM, 2026-12-09 and 2026-12-11) caused by the
// NUMBER of sends or by their SPEED? See doc/espnow-stress.md.
//
// Flash the same firmware on two spare ESP32-S3 boards (SuperMini, N16R8,
// Cardputer). Both listen and count what they receive; each says "hello" by
// broadcast once a second, so each learns the other's address. Type a run
// command on one board's serial port: that board becomes the sender and
// sends 20-byte unicast packets to the other until the count is reached or
// the radio wedges (sends refused for 1 s).
//
// Serial (115200), one command per line:
//   fast [N]        send as fast as the radio takes them
//   gap <ms> [N]    one send every <ms> milliseconds (for example 10 or 100)
//   paced [N]       next send only after the previous one's send callback
//                   (one packet in flight); if a callback is 20 ms late, send
//                   anyway, but never more than 4 packets waiting
//   stop            end the run now
//   s               status: counts, RAM, peer
//   ch <1..13>      WiFi channel for both boards (default 6, away from the game on 1)
//   h               help
// N = sends in the run (default 1000000).
//
// On a wedge the sender tries the cures in order (RadioWatch: ESP-NOW
// restart, WiFi restart, board restart) and logs which one worked, so a run
// also tests the cure ladder of gateway 1.6.8.

// Firmware version <project>.<step>.<n>, see CHANGELOG.md.
#define FW_VERSION "1.2.3"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_idf_version.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <atomic>

#include <TttLink.h>   // only for tttlink::RadioWatch (the wedge detector, tested on the PC)

using tttlink::RadioWatch;

// ---------------------------------------------------------------------------
// Packets

// 'S' 'T' = stress data, 'S' 'H' = hello. Neither starts with the game's
// magic byte (0x54), so a game board on the same channel ignores them.
struct __attribute__((packed)) StressPacket {
    uint8_t tag[2];   // 'S','T'
    uint8_t run;      // run number, so the receiver restarts its counts per run
    uint8_t pad;
    uint32_t seq;     // seq = sequence number, 0, 1, 2, ... within a run
    uint8_t fill[12]; // brings the packet to 20 bytes, about the game's move request
};
static_assert(sizeof(StressPacket) == 20, "20-byte packets, like the game's messages");

static const uint8_t kBroadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// ---------------------------------------------------------------------------
// Counters written in the WiFi task (callbacks), read in loop(): atomic.

static std::atomic<uint32_t> cbDone{0};          // send callbacks received (cb = callback)
static std::atomic<uint32_t> cbNotAcked{0};      // of those, packets the peer's radio never acked
static std::atomic<uint32_t> cbLastMs{0};        // millis() of the last send callback
static std::atomic<uint32_t> rxPackets{0};       // stress packets received this run
static std::atomic<uint32_t> rxLost{0};          // gaps in seq = packets that never arrived
static std::atomic<uint32_t> rxExpected{0};      // next seq we expect
static std::atomic<uint8_t> rxRun{0};
static std::atomic<uint32_t> rxFirstMs{0};
static std::atomic<bool> peerKnown{false};
static uint8_t peerMac[6];                       // written once, before peerKnown is set
static uint8_t pendingPeer[6];                   // hello sender, handed to loop() to add as a peer
static std::atomic<bool> pendingPeerNew{false};

// ---------------------------------------------------------------------------
// Sender state (loop() only)

enum class Mode : uint8_t { Idle, Fast, Gap, Paced };
static Mode mode = Mode::Idle;
static uint32_t runTarget = 0;      // sends to make in this run
static uint32_t gapUs = 0;          // Gap mode: microseconds between sends (Us = microseconds)
static uint8_t runId = 0;
static uint32_t seq = 0;            // next seq to send
static uint32_t accepted = 0;       // sends esp_now_send took, this run
static uint32_t refused = 0;        // sends it refused, this run
static uint32_t streaks = 0;        // refusal streaks this run (each "FirstRefusal")
static uint32_t deadlines = 0;      // Paced: callbacks that never came within 20 ms
static uint32_t cbAtStart = 0;      // cbDone when the run began
static uint32_t runStartMs = 0;
static uint32_t lastSendUs = 0;
static uint32_t nextReport = 0;
static uint32_t lastReportMs = 0, lastReportSent = 0;
static uint32_t totalSinceBoot = 0;      // accepted sends since boot, all runs
static uint32_t sentAll = 0;             // every accepted send, hellos too (each gets one callback)
static uint32_t totalSinceWifiStart = 0; // accepted sends since WiFi last started (the bug may count these)
static uint8_t channel = 6;
static RadioWatch watch;
static uint32_t lastProbeMs = 0;
static constexpr uint32_t kReportEvery = 10000;
static constexpr uint32_t kPacedDeadlineUs = 20000;
// Paced: after a missed deadline, send anyway, but never with more than this
// many packets waiting for their callback. 1.2.1 wrote a late callback off as
// done; when it then arrived the count went wrong and, after 36 late callbacks,
// paced mode quietly turned into fast mode (2026-12-11 evening logs).
static constexpr uint32_t kPacedMaxInFlight = 4;
static constexpr uint32_t kCallbackStallMs = 1000;   // packets waiting and no callback this long = stuck
static bool callbackStallLogged = false;

static const char* modeName(Mode m) {
    switch (m) {
        case Mode::Fast: return "fast";
        case Mode::Gap: return "gap";
        case Mode::Paced: return "paced";
        default: return "idle";
    }
}

// ---------------------------------------------------------------------------
// Radio

static void onRecvData(const uint8_t* mac, const uint8_t* data, int len) {
    if (len >= 2 && data[0] == 'S' && data[1] == 'H') {   // hello
        if (!peerKnown.load() && !pendingPeerNew.load()) {
            memcpy(pendingPeer, mac, 6);
            pendingPeerNew.store(true);
        }
        return;
    }
    if (len != sizeof(StressPacket) || data[0] != 'S' || data[1] != 'T') return;
    StressPacket p;
    memcpy(&p, data, sizeof p);
    if (p.run != rxRun.load() || rxPackets.load() == 0) {   // a new run: start counting again
        rxRun.store(p.run);
        rxPackets.store(0);
        rxLost.store(0);
        rxExpected.store(p.seq);
        rxFirstMs.store(millis());
    }
    uint32_t exp = rxExpected.load();
    if (p.seq > exp) rxLost.fetch_add(p.seq - exp);   // skipped seqs never arrived
    if (p.seq >= exp) rxExpected.store(p.seq + 1);    // (a smaller seq = a late duplicate: ignored)
    rxPackets.fetch_add(1);
}

#if ESP_IDF_VERSION_MAJOR >= 5   // Arduino-ESP32 3.x
static void onRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) { onRecvData(info->src_addr, data, len); }
#else
static void onRecv(const uint8_t* mac, const uint8_t* data, int len) { onRecvData(mac, data, len); }
#endif

static void sentStatus(bool delivered) {
    cbDone.fetch_add(1);
    if (!delivered) cbNotAcked.fetch_add(1);
    cbLastMs.store(millis());
}
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)   // Arduino-ESP32 3.3 and later
static void onSent(const wifi_tx_info_t*, esp_now_send_status_t st) { sentStatus(st == ESP_NOW_SEND_SUCCESS); }
#else
static void onSent(const uint8_t*, esp_now_send_status_t st) { sentStatus(st == ESP_NOW_SEND_SUCCESS); }
#endif

static void addPeer(const uint8_t* mac) {
    if (esp_now_is_peer_exist(mac)) return;
    esp_now_peer_info_t p = {};
    memcpy(p.peer_addr, mac, 6);
    p.channel = 0;              // 0 = the channel the radio is on now
    p.ifidx = WIFI_IF_STA;      // send from the station interface
    p.encrypt = false;
    esp_now_add_peer(&p);
}

static void setChannel(uint8_t ch) {
    esp_wifi_set_promiscuous(true);   // the channel can only be set in promiscuous mode without a router
    esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
    esp_wifi_set_promiscuous(false);
}

static bool startEspNow() {
    if (esp_now_init() != ESP_OK) return false;
    esp_now_register_recv_cb(onRecv);
    esp_now_register_send_cb(onSent);
    addPeer(kBroadcast);
    if (peerKnown.load()) addPeer(peerMac);
    return true;
}

static bool startWifi() {
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    setChannel(channel);
    totalSinceWifiStart = 0;
    return startEspNow();
}

// Same cures as gateway 1.6.8 (EspNowRadio::reinit and wifiRestart).
static bool restartEspNow() {
    esp_now_deinit();
    cbDone.store(sentAll);   // sends dropped with the old session never get a callback
    return startEspNow();
}
static bool restartWifi() {
    esp_now_deinit();
    cbDone.store(sentAll);
    WiFi.mode(WIFI_OFF);   // stops and de-initialises the WiFi driver
    delay(50);
    return startWifi();
}

static uint32_t inFlight();   // below, with the reports

static bool sendOne() {
    if (inFlight() == 0) cbLastMs.store(millis());   // queue empty: the stall clock starts now
    StressPacket p = {};
    p.tag[0] = 'S';
    p.tag[1] = 'T';
    p.run = runId;
    p.seq = seq;
    esp_err_t err = esp_now_send(peerMac, reinterpret_cast<const uint8_t*>(&p), sizeof p);
    bool ok = err == ESP_OK;
    watch.onSend(ok, millis());
    lastSendUs = micros();
    if (ok) {
        sentAll++;
        accepted++;
        totalSinceBoot++;
        totalSinceWifiStart++;
        seq++;
    } else {
        refused++;
    }
    return ok;
}

static void probe() {   // a hello: tests whether the radio takes sends again
    const uint8_t hello[2] = {'S', 'H'};
    bool ok = esp_now_send(kBroadcast, hello, 2) == ESP_OK;
    if (ok) sentAll++;
    watch.onSend(ok, millis());
}

// ---------------------------------------------------------------------------
// Reports

// Sends still waiting for their callback (every accepted send, hello or data,
// gets exactly one). Negative only for a moment after an ESP-NOW restart.
static uint32_t inFlight() {
    int32_t n = int32_t(sentAll - cbDone.load());
    return n > 0 ? uint32_t(n) : 0;
}

static void printRam() {
    Serial.printf("RAM free %u KB, lowest %u KB, largest block %u KB",
                  unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) >> 10),
                  unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) >> 10),
                  unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) >> 10));
}

static void printSender(const char* tag) {
    uint32_t now = millis();
    uint32_t secs = (now - runStartMs) / 1000;
    uint32_t dt = now - lastReportMs;
    uint32_t rate = dt ? uint32_t(uint64_t(accepted - lastReportSent) * 1000 / dt) : 0;
    Serial.printf("[tx %s %s] sent %lu in %lu s (%lu/s now), refused %lu in %lu streaks, callbacks %lu (not acked %lu), "
                  "in flight %lu, deadlines missed %lu, since boot %lu, since WiFi start %lu, ",
                  modeName(mode), tag, (unsigned long)accepted, (unsigned long)secs, (unsigned long)rate,
                  (unsigned long)refused, (unsigned long)streaks, (unsigned long)(cbDone.load() - cbAtStart),
                  (unsigned long)cbNotAcked.load(), (unsigned long)inFlight(), (unsigned long)deadlines,
                  (unsigned long)totalSinceBoot, (unsigned long)totalSinceWifiStart);
    printRam();
    Serial.println();
    lastReportMs = now;
    lastReportSent = accepted;
}

static void printReceiver() {
    uint32_t got = rxPackets.load();
    uint32_t secs = (millis() - rxFirstMs.load()) / 1000;
    Serial.printf("[rx run %u] got %lu, lost %lu (%.2f%%), %lu/s\n", rxRun.load(), (unsigned long)got,
                  (unsigned long)rxLost.load(), got + rxLost.load() ? 100.0 * rxLost.load() / (got + rxLost.load()) : 0.0,
                  (unsigned long)(secs ? got / secs : got));
}

static void printStatus() {
    uint8_t m[6];
    esp_wifi_get_mac(WIFI_IF_STA, m);
    Serial.printf("[stress] fw %s mac %02X:%02X:%02X:%02X:%02X:%02X channel %u, ", FW_VERSION, m[0], m[1], m[2], m[3],
                  m[4], m[5], channel);
    if (peerKnown.load())
        Serial.printf("peer %02X:%02X:%02X:%02X:%02X:%02X\n", peerMac[0], peerMac[1], peerMac[2], peerMac[3],
                      peerMac[4], peerMac[5]);
    else
        Serial.println("no peer yet (waiting for its hello)");
    if (mode != Mode::Idle || accepted) printSender("status");
    printReceiver();
}

static void printHelp() {
    Serial.println("commands: fast [N] | gap <ms> [N] | paced [N] | stop | s | ch <1..13> | h   (N default 1000000)");
}

// ---------------------------------------------------------------------------
// Runs

static void startRun(Mode m, uint32_t n, uint32_t gapMs) {
    if (!peerKnown.load()) {
        Serial.println("[stress] no peer yet: flash the other board and wait for its hello (1 s)");
        return;
    }
    mode = m;
    runTarget = n;
    gapUs = gapMs * 1000;
    runId++;
    seq = accepted = refused = streaks = deadlines = 0;
    cbAtStart = cbDone.load();
    cbNotAcked.store(0);
    runStartMs = lastReportMs = millis();
    lastReportSent = 0;
    nextReport = kReportEvery;
    lastSendUs = micros() - gapUs;
    Serial.printf("[tx %s] run %u: %lu sends", modeName(m), runId, (unsigned long)n);
    if (m == Mode::Gap) Serial.printf(", one every %lu ms", (unsigned long)gapMs);
    Serial.println();
}

static void endRun(const char* why) {
    if (mode == Mode::Idle) return;
    printSender(why);
    mode = Mode::Idle;
}

static void runStep() {
    if (mode == Mode::Idle || (watch.streak() > 0 && watch.streakMs(millis()) >= RadioWatch::kReinitAfterMs)) return;
    uint32_t nowUs = micros();
    switch (mode) {
        case Mode::Fast:
            for (int i = 0; i < 16 && accepted < runTarget; i++)   // a few per loop, then let loop() breathe
                if (!sendOne()) break;
            break;
        case Mode::Gap:
            if (nowUs - lastSendUs >= gapUs) sendOne();
            break;
        case Mode::Paced:
            if (inFlight() == 0) {
                sendOne();
            } else if (nowUs - lastSendUs >= kPacedDeadlineUs && inFlight() < kPacedMaxInFlight) {
                deadlines++;   // the callback is late: send anyway (a dead-man timer), up to the cap
                sendOne();
            }
            break;
        default:
            break;
    }
    // Packets waiting and no callback for a second: the send path is stuck even
    // though sends are not refused (the symptom in esp-idf issue 19269).
    // Read each value once: the callback runs on the WiFi task and can move
    // cbLastMs past nowMs between two reads (1.2.2 then printed 4294967295 ms
    // with 0 in flight). A signed difference treats "callback just now" as 0.
    uint32_t nowMs = millis();
    uint32_t waiting = inFlight();
    int32_t sinceCbMs = (int32_t)(nowMs - cbLastMs.load());
    if (waiting > 0 && sinceCbMs >= (int32_t)kCallbackStallMs) {
        if (!callbackStallLogged) {
            Serial.printf("[wedge] no send callback for %ld ms with %lu in flight, after %lu sends this run\n",
                          (long)sinceCbMs, (unsigned long)waiting, (unsigned long)accepted);
            callbackStallLogged = true;
        }
    } else if (waiting == 0 || sinceCbMs < 0) {
        callbackStallLogged = false;
    }
    if (accepted >= nextReport) {
        printSender("progress");
        nextReport += kReportEvery;
    }
    if (accepted >= runTarget) endRun("done");
}

// The cure ladder, as in gateway 1.6.8 (src/gateway/main.cpp, watchRadio).
static void watchRadio(uint32_t now) {
    using A = RadioWatch::Action;
    switch (watch.poll(now)) {
        case A::FirstRefusal:
            streaks++;
            break;
        case A::Reinit:
            Serial.printf("[wedge] sends refused for %lu ms after %lu sends this run, %lu since boot, %lu since WiFi start\n",
                          (unsigned long)watch.streakMs(now), (unsigned long)accepted, (unsigned long)totalSinceBoot,
                          (unsigned long)totalSinceWifiStart);
            endRun("wedged");
            Serial.println("[wedge] trying cure 1: ESP-NOW restart");
            if (!restartEspNow()) Serial.println("[wedge] ESP-NOW failed to restart");
            probe();
            lastProbeMs = now;
            break;
        case A::WifiRestart:
            Serial.println("[wedge] still refused: trying cure 2: WiFi restart");
            if (!restartWifi()) Serial.println("[wedge] ESP-NOW failed to start after the WiFi restart");
            probe();
            lastProbeMs = now;
            break;
        case A::Restart:
            Serial.println("[wedge] still refused after the WiFi restart: restarting the board (cure 3)");
            Serial.flush();
            delay(200);
            ESP.restart();
            break;
        case A::Recovered:
            if (watch.recoveredBy() != RadioWatch::Cure::Wait || watch.lastStreakMs() >= 100)
                Serial.printf("[radio] sends accepted again after %lu refused in %lu ms (cure: %s)\n",
                              (unsigned long)watch.lastStreak(), (unsigned long)watch.lastStreakMs(),
                              watch.recoveredBy() == RadioWatch::Cure::Reinit        ? "ESP-NOW restart"
                              : watch.recoveredBy() == RadioWatch::Cure::WifiRestart ? "WiFi restart"
                                                                                     : "waiting");
            break;
        case A::None:
            break;
    }
    if (watch.streak() > 0 && mode == Mode::Idle && now - lastProbeMs >= 200) {   // test the radio after a wedge
        probe();
        lastProbeMs = now;
    }
}

// ---------------------------------------------------------------------------
// Serial commands

static void handleLine(char* line) {
    char cmd[8] = {0};
    unsigned long a = 0, b = 0;
    int n = sscanf(line, "%7s %lu %lu", cmd, &a, &b);
    if (n < 1) return;
    if (!strcmp(cmd, "fast")) startRun(Mode::Fast, n >= 2 ? a : 1000000, 0);
    else if (!strcmp(cmd, "paced")) startRun(Mode::Paced, n >= 2 ? a : 1000000, 0);
    else if (!strcmp(cmd, "gap") && n >= 2) startRun(Mode::Gap, n >= 3 ? b : 1000000, a);
    else if (!strcmp(cmd, "stop")) endRun("stopped");
    else if (!strcmp(cmd, "s")) printStatus();
    else if (!strcmp(cmd, "h")) printHelp();
    else if (!strcmp(cmd, "ch") && n >= 2 && a >= 1 && a <= 13) {
        channel = uint8_t(a);
        setChannel(channel);
        Serial.printf("[stress] channel %u (set the same on the other board)\n", channel);
    } else {
        Serial.printf("[stress] unknown command '%s'\n", line);
        printHelp();
    }
}

// Reads one command line. Terminals can add invisible bytes: a pasted line
// arrives wrapped in "bracketed paste" escape codes (ESC [200~ ... ESC [201~),
// which made every pasted command unknown in 1.2.0. So escape sequences are
// skipped, CR or LF ends a line, letters are made lower case.
static void readSerial() {
    static char line[40];
    static int len = 0;
    static bool inEscape = false;   // inside an ESC [ ... sequence
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (inEscape) {   // a sequence ends with a letter or '~'
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '~') inEscape = false;
            continue;
        }
        if (c == 0x1b) {
            inEscape = true;
            continue;
        }
        if (c == '\r' || c == '\n') {
            line[len] = 0;
            if (len > 0) handleLine(line);   // CR LF gives one line, not two
            len = 0;
        } else if (c >= ' ' && c < 127 && len < (int)sizeof line - 1) {
            line[len++] = (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
        }
    }
}

// ---------------------------------------------------------------------------

void setup() {
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 1500) delay(10);
    Serial.println("[boot] espnow_stress " FW_VERSION);
    if (!startWifi()) Serial.println("[boot] ESP-NOW failed to start");
    printStatus();
    printHelp();
}

void loop() {
    uint32_t now = millis();
    if (pendingPeerNew.load()) {   // first hello heard: this is the peer
        memcpy(peerMac, pendingPeer, 6);
        addPeer(peerMac);
        peerKnown.store(true);
        pendingPeerNew.store(false);
        Serial.printf("[stress] peer found: %02X:%02X:%02X:%02X:%02X:%02X\n", peerMac[0], peerMac[1], peerMac[2],
                      peerMac[3], peerMac[4], peerMac[5]);
    }
    static uint32_t lastHelloMs = 0;
    if (mode == Mode::Idle && now - lastHelloMs >= 1000) {   // say hello, except while sending
        lastHelloMs = now;
        if (watch.streak() == 0) probe();
    }
    readSerial();
    runStep();
    watchRadio(now);

    static uint32_t lastRxReport = 0;   // receiver: a line every 10,000 packets
    uint32_t got = rxPackets.load();
    if (got / kReportEvery != lastRxReport / kReportEvery) printReceiver();
    lastRxReport = got;
    if (mode != Mode::Fast) delay(0);   // yield; Fast mode keeps the loop as tight as it can
}
