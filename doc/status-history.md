# NeuroEvo: status history

Moved out of README.md on 2026-12-20 so the README stays short. The text below is unchanged from the README as it was then ("this README" means the README of that date). Open items are also listed in the README's "Next steps".

### Status

#### Step 0: engine (done)
- [x] Cardputer sketch trains to about 4-10 percent loss against a perfect player and about 87-93 percent expected score against random (simulated; about 1.4 generations/s on the device).
- [x] Engine extracted into `lib/NeuroEvo/` (Tic-Tac-Toe rules and fitness in `lib/TicTacToe/`).
- [x] Native tests pass on the PC: 101 in all after step e (engine 17, Tic-Tac-Toe 15, sketch comparison 3, ESP-NOW link 10, gateway screen 12, gateway and nodes over a simulated link 18, player node 17, gateway sound 9).
- [x] `src/cardputer_ttt/` is bit-identical to the sketch for a given seed.
- [x] Runs on the Cardputer at about 7.4 generations/s in phase 1 (defence) and about 2.5 in phase 2 (the sketch did about 1.4). Screen layout correct with `DISPLAY_ROTATION` 0. Keys: W train/watch, B benchmark, S save, R R reset.
- [x] Champion saved to NVS (namespace `ttt_v4`) at most every 15 minutes after an improvement (30 s until 0.0.4; changed to spare the flash) and at once on the phase change; a v3 sketch champion is imported on first boot.
- [x] Free RAM at run time (training, before any benchmark): heap 302 KB total, 257 KB free, lowest 251 KB, largest block 208 KB; loop task stack 4.0 KB of 8 KB never used. Logged as `[mem]` on USB serial every 10 s (needs `-DARDUINO_USB_CDC_ON_BOOT=1`, set in platformio.ini).

#### Tooling and repository (done)
- [x] Own repository [kajjeb/NeuroEvo](https://github.com/kajjeb/NeuroEvo) since 2026-12-05, moved out of the `NeuroEvo/` subfolder of kajjeb/Tic-tac-toe with its history. Re-clone steps in `doc/repo-move.md`.
- [x] Steam Deck as a second dev machine: Distrobox Ubuntu box with VS Code, PlatformIO and Claude desktop. Guide in `doc/steam-deck-setup.md`; checks T1 to T8 passed on 2026-12-05 (native tests, both builds, flash and serial monitor of the Cardputer, git, Claude folder access).
- [x] GitHub account cleanup (2026-12-09): all forks and practice repos deleted; what each fork was for, with links to the original repos, is logged in `doc/ideas-from-related-repos.md` (PR 38).

#### Project 1: Tic-Tac-Toe nodes and gateway
Steps follow [`Artificial Neural Network/ESP32-S3/README.md`](https://github.com/kajjeb/Tic-tac-toe/blob/main/Artificial%20Neural%20Network/ESP32-S3/README.md) in the Tic-tac-toe repo.
- [x] ESP-NOW message spec: `doc/espnow-protocol.md`, code in `lib/TttLink/` (5 message types, sequence numbers and retries, tested over a simulated lossy link). Decided with kajjeb: nodes found by broadcast at boot; an illegal or missing move loses the game; status reports on a timer; end-of-game notices and the tournament summary on by default (a gateway setting can turn them off). Still to check on the boards: retry timing, channel scan, ESP-NOW after the hourly WiFi upload.
- [ ] a. Gateway display: board and stats on the 2.8" ILI9341 screen with XPT2046 touch (display and touch on separate SPI buses). Written (`src/gateway/`, `lib/GatewayUi/`, `doc/gateway-display.md`) with DEMO and TOUCH stand-in players; not yet checked on the board (rotation and touch pressure still to check; touch is calibrated on the device).
- [x] b. Gateway ESP-NOW: receive moves, reply with next turn and result (`lib/TttGateway/`, `src/gateway/`, `doc/gateway-espnow.md`): discovery by broadcast, tournaments at the hourly TICK, refereeing, fuller end-of-game and end-of-tournament messages, a headless build, stand-in players and a `fake_node` firmware. Checked on the boards 2026-12-07 on the Cardputer (`gateway_cardputer`) with the two SuperMini nodes, then on 2026-12-09 on the real N16R8 gateway (board BAD4, `gateway_headless` 1.6.4, 16 MB flash and 8 MB PSRAM confirmed): both nodes joined and a 20-game tournament ran cleanly on the first try. The Cardputer is free again for training.
- [x] c. Two SuperMini player nodes running the NeuroEvo library (`lib/TttNode/`, `src/node/`, `doc/player-node.md`): each node trains its own network with the same curriculum as the Cardputer trainer, saves its champion in flash and plays it in tournaments. Checked on the boards 2026-12-07: both nodes reached phase 2 at about 2.5 generations/s on one core, 175 KB heap free.
- [x] d. Node ESP-NOW: send moves to the gateway (sequence numbers and retries). Checked on the boards 2026-12-07 with the Cardputer as gateway (`gateway_cardputer`): both nodes found it by channel scan, a 20-game tournament ran with no refused moves and no forfeits. All 20 games were draws, and the same two games repeated, because both networks play the same move in the same position. Since then each node plays its second-best move 20 percent of the time (`vary` on serial, kajjeb's choice), so games differ: the next 20-game tournament ended 2-2 with 16 draws.
- [x] e. Nodes keep learning between games (`doc/player-node.md`, node 1.5.0): each node records its opponent's moves from the boards it is sent and, in phase 2, also trains against that rival model (kajjeb's choice). Tournaments now play for 15 minutes (gateway 1.6.4). In phase 2 the fitness also counts the node's own second-choice moves (`vary`), which cut losses by 7 to 9 points in the PC simulation; the rival model alone was not reliable (+4 and -2 points). Merged 2026-12-09 and checked on the boards (`doc/step1e-board-test.md`); marked done 2026-12-15.
- [x] f (first part). Arrival announcement (`lib/GatewaySound/`, `src/gateway/Sound.h`, `doc/gateway-sound.md`): a voice clip plays when a new node joins, on a MAX98357A I2S amplifier (or the Cardputer's speaker). Checked on the Cardputer 2026-12-08 (`a`, boot and node joins). Clip: the stadium announcer, "Ladies and gentlemen! A legendary Champion has entered the arena!" (gateway 1.6.3, public-domain Piper voice `en_US-ljspeech-high`, made with `tools/hype_voices.sh`). Serial `r` restarts the gateway (1.6.1). Still to try: the N16R8 with the MAX98357A and a speaker, when the parts arrive.
- [ ] f. Retro-style gateway display and hourly journal-style reports (planned: each node sends a post-tournament report; the winner's becomes a post-match interview). Ideas: prewritten sentences picked by the results (as in microcontroland) and a mood score that rises with win streaks (as in M5PORKCHOP).
- [ ] g. Results site, **Tic Tac Toe Stadium**: GitHub only, no server (kajjeb's choice; options compared in `doc/results-site-options.md`). Separate public repo [kajjeb/Tic-tac-toe-stadium](https://github.com/kajjeb/Tic-tac-toe-stadium), live at https://kajjeb.github.io/Tic-tac-toe-stadium/; its first version is up, with a 3D arena (three.js) and original Meshy AI characters: two rigged fighters with idle, victory and defeat animations and seven crowd fan types (stadium PRs 2 to 6). English first, French added as we go. Still to do: the GitHub Action that keeps the index and RSS feed current, the French text, and the gateway upload (one JSON file per tournament). The "intranet café" now belongs to BobNet (project 2), with its own repo and site later.
- [x] h (mostly). More player nodes in a pyramid-style tournament, after step g (added to the plan 2026-12-08). Built and run on five boards 2026-12-16: 3000 games in 8 min 28 s, clean (details in `doc/step1h-options.md`). Still open: gateway screen for 5 players, the two-matches-at-once test, the 1000-game cap for 2-node tournaments. Decided 2026-12-16 (`doc/step1h-options.md`): up to 5 players; prelims in 5 rounds (one player rests each round, 100 games a match, win 2, draw 1); then a single-elimination playoff bracket from the seeds (500 games a match); a silent node is withdrawn and the tournament goes on; fresh every tournament; one blended rival model.

#### Project 2: Bobiverse probes
Project 2 now lives in [kajjeb/Von-Neumann-probe-Bobiverse-](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-): its plan (`doc/plan.md`), Meshy prompts, 23 web-ready 3D models (BobNet signs and relays, star-chart table, map pins and scenery, probes in four states, four probe avatars), a list of 26 real stars for the map, and a first **BobNet site** (3D star chart, fleet, avatars, journal) running on sample data, live on GitHub Pages since 2026-12-09. It uses this repo's engine (`Mlp<9,6,3>`).
Its plan has lettered steps like project 1 (Bobiverse PR 5), each in that repo's README:
- [ ] a. Simulator on the PC (seeded scenarios, real star distances).
- [ ] b. Probe brain: the 9-6-3 network evolved in the simulator, then on a SuperMini (two inputs still to be chosen).
- [ ] c. BobNet radio: the N16R8 gateway over ESP-NOW (TICK, environment events, position reports).
- [ ] d. Probe nodes: 5 SuperMinis, each growing a population from one founder probe by replication on the node.
- [ ] e. BobNet screen: 2D fleet map with flight-path tails, arrival sound.
- [ ] f. BobNet site live: gateway uploads, probes on the 3D star chart, journal.
- [ ] g. More fleets. h. Helpers ("guppies"): mining, trade, drones. i. Planets and a 3D universe from Earth.

#### Projects 3, 4 and 5: NDT (separate project, private repository)
These three moved on 2026-12-18 to their own project, so this README no longer follows them. The plans, steps, data rules and code for projects 3, 4 and 5 live in the private repository [kajjeb/ESP32-RT-ADR-ndt-evaluation](https://github.com/kajjeb/ESP32-RT-ADR-ndt-evaluation). In short:
- **3. RT ADR:** a small int8 CNN, trained on the PC, flags possible defects in X-ray images for a qualified inspector. ESP32-S3 N16R8 first, then CoreP4X. Includes a NeuroEvo vs CNN comparison step.
- **4. UT ADR:** the same approach on PAUT / TFM encoded scans, using reduced inputs (TFM frames or C-scan strips).
- **5. 3D UT viewer:** a PC program that shows encoded UT scans in 3D and shares its data with project 4.

### Next steps
Updated 2026-12-17. Step 1h ran its first full 5-node Tournament of Power on 2026-12-16 (see "Step 1h" below). The journal part of step 1f is live (gateway 1.7.12: interviews and moods, see [doc/gateway-journal.md](gateway-journal.md)). Step 1g works live: the gateway (1.7.8) uploads a JSON file per tournament to the stadium repo and the first upload was accepted (HTTP 201) on 2026-12-14. Paced ESP-NOW sends are written (gateway 1.6.9, [PR 59](https://github.com/kajjeb/NeuroEvo/pull/59)) and waiting for a log review. The 2.8" screen is on hold (see "Waiting for parts").

#### Done: step 1e, nodes keep learning between games (merged in [PR 32](https://github.com/kajjeb/NeuroEvo/pull/32), marked done 2026-12-15)
Node 1.5.0: in phase 2 each node is scored as it really plays (its `vary` second choices count), and it learns its rival's habits from the boards it is sent (kajjeb's choice). Tournaments: 1000 games or 15 minutes (gateway 1.6.4). Saves to flash at most every 15 minutes on every board. PC simulation in `doc/player-node.md`; board test steps in `doc/step1e-board-test.md` (`tools/tournament_log.py`).
- [x] Gateway 1.6.4 flashed on the N16R8 (`gateway_headless`), 2026-12-09.
- [x] Baseline, both nodes on 1.3.0: two tournaments, Goku 374 wins, Vegeta 329, 297 draws; then 337, 331, 332 (Vegeta: 33.0% wins, 31.5% draws, 35.6% losses).
- [x] Vegeta on 1.5.0 against Goku on 1.3.0, one night (2026-12-09, 16 tournaments of 1000 games): Vegeta's losses fell from 35.5% to 22.2% (the PC simulation predicted 7 to 9 points), draws rose from 31.4% to 39.9% (`doc/player-node.md`, "Board test of step e"). One pair and one night only: next, flash 1.5.0 on Goku too, or swap the versions, to rule out a stronger Vegeta champion.
- [ ] Follow-up: both nodes went silent at once after about 17 hours (gateway kept running; every tournament after that stopped with 0 games), and all three boards restarted together at about 21:16 with nobody touching them. Probably shared USB or hub power, not firmware; confirm, and use a powered hub with the Deck's sleep off.
- [ ] Follow-up: two-node tournaments hit the 1000-game cap in about 3 minutes, not the 15-minute limit: keep the cap (more training time per hour) or raise it. Still undecided; a 5-node Tournament of Power plays about 3000 games in 8 to 9 minutes, so it fits the 20-minute limit.
- [ ] Later: train on both cores on the SuperMini (measure first, since the WiFi task shares the second core).

#### Done: ESP-NOW "out of memory" wedge (step 1b, PRs 48, 49, 57, 59)
Settled 2026-12-16: pacing fixed it. Gateway 1.7.8 ran 36 h (36 tournaments of 1000 games, 666,278 sends, 36 site uploads) with 0 refused sends; later firmware (1.7.9 to 1.8.3, 3 players) also 0 refused.
Twice (2026-12-09 and 2026-12-11) every gateway send was refused with `ESP_ERR_ESPNOW_NO_MEM` until a restart. It matches an open ESP-IDF bug on the ESP32-S3 ([issue 18682](https://github.com/espressif/esp-idf/issues/18682)). Traffic per mode and the analysis: `doc/gateway-espnow.md`.
- [x] Gateway 1.6.7 and node 1.5.3: restart and rejoin after a wedge (PR 48).
- [x] Gateway 1.6.8: log sends, send callbacks and RAM; cure ladder wait, ESP-NOW restart, WiFi restart, board restart (PR 49). Flash the gateway, run overnight, read the `[radio]` lines after the next wedge.
- [x] ESP-NOW stress test, apart from the game (`espnow_stress` firmware, written; steps in `doc/espnow-stress.md`): one board sends to another as fast as it can and counts sends until the first refusal, then the same with a fixed gap (for example 10 and 50 per second), then paced (one in flight). If the wedge comes after about the same number of sends at every speed, the number of sends is the issue; if only the fast runs wedge, speed is. Also tells the real send rate limit.
- [x] Pacing: one packet in flight, the next after the send callback (deadline 20 ms). Stress test (`espnow_stress` 1.2.3, [PR 57](https://github.com/kajjeb/NeuroEvo/pull/57)): never refused in 18.5 million paced sends on an N16R8, 0 lost. Written in gateway 1.6.9 (`p` toggles it), nodes 1.5.4 rebuilt with it.
- [x] Pacing log review: gateway 1.7.8 on BAD4 with nodes 1B88 and 1024, 2026-12-14 21:41 to 12-16 09:45: 0 refused, 0 dropped, at most 2 packets waiting, 257 sends on the 20 ms deadline (about 7 per tournament), RAM steady (dips to 184 KB during the HTTPS upload, back to 251 KB).
- [ ] Slower tournaments: about 1000 games in 10 minutes (500 ms between games) instead of 3 minutes. Not needed so far: pacing alone kept 5 nodes clean at full speed (see the 1000-game cap question in step 1e).
- [ ] Staggered radio start: every board waits 1.5 s plus a random 0 to 3 s before starting WiFi, so boards on one power supply do not all draw their start-up peak (about 730 mA on an S3) at once after a power cut (idea from the microcontroland author; may explain the restart of all three boards on 2026-12-09).
- [x] ~~Optional: more WiFi send buffers~~: not needed, pacing was enough.
- [x] Carry the lessons to Project 2 step c (BobNet radio): pacing, the cure ladder, and a TICK that still gets through when packets are lost (Bobiverse PRs 14 and 15).

#### Step 1h: five nodes, Tournament of Power (first full run 2026-12-16)
Rules and settings: `doc/step1h-options.md`. Gateway 1.8.5 on BAD4, nodes 1.5.6 on Ibby (1B88), Loza (1024), Laea (1434), Geta (6374) and Geza (6324).
- [x] Gateway logic for 2 to 5 nodes, prelim rounds and playoff bracket (gateway 1.8.0 to 1.8.1); site file and stadium page draw the bracket.
- [x] Wipe command (gateway 1.8.3, node 1.5.5), verified on the boards: serial `W` twice, or the BOOT button held 5 s; refused during a tournament.
- [x] Board nicknames shown as player names (gateway 1.8.2): Ibby, Loza, Laea, Geta, Geza (also Czeb, Eseven, Babito for other boards).
- [x] Nodes report firmware and `vary` (node 1.5.6, gateway 1.8.4); the site shows a Firmware column.
- [x] First full 5-node tournament: 3000 games in 8 min 28 s; places Geta, Geza, Loza, Ibby, Laea; 0 refused, 0 dropped, 0 send errors; upload HTTP 201.
- [ ] Gateway screen for 5 players (needs a carrier-compatible N16R8).
- [ ] Two-matches-at-once traffic test (`parallelMatches`, written next).
- [ ] 1000-game cap decision for 2-node tournaments.

#### Step 1g: Tic Tac Toe Stadium site
GitHub only, no server: the gateway writes one JSON file per tournament to the [Tic-tac-toe-stadium](https://github.com/kajjeb/Tic-tac-toe-stadium) repo and GitHub Pages shows it (https://kajjeb.github.io/Tic-tac-toe-stadium/). Options and the recommendation: `doc/results-site-options.md`. The site is up and the gateway upload works on the board.
- [x] 3D arena from the warrior's view, with kajjeb's Meshy AI fighters (idle, victory and defeat animations) and seven crowd fan types; stand-in shapes hidden while the models load (stadium PRs 2 to 6).
- [x] GitHub Action keeps the index, `data/journal.json` and the RSS feeds current; English and French switch on the page (stadium PR 9).
- [x] Interviews: newspaper-style boxes fed by `data/journal.json`, separate from the 3D replay, with a mood tag in each box's kicker line and the stadium colours (stadium PRs 10 to 14). Format: the stadium repo's `doc/data-format.md`.
- [x] Gateway upload (gateway 1.7.0 to 1.7.8, `doc/gateway-site-upload.md`, [PR 50](https://github.com/kajjeb/NeuroEvo/pull/50)): one JSON file per tournament, token limited to the site repo. Works on the board: first upload HTTP 201 on 2026-12-14, after fixes for the WiFi join, DNS and NTP time, and pinned GitHub root certificates (1.7.8).
- [x] Hourly upload checked 2026-12-16: one file every hour since 2026-12-15 02:06 UTC, no gaps, Action and Pages builds succeed. Data is CC BY 4.0 (code stays MIT).
- [x] ESP-NOW after the upload: confirmed in the 36 h pacing log review (2026-12-16) and again in the 5-node run (0 refused, 0 dropped, upload HTTP 201).

#### Waiting for parts (N16R8 gateway received 2026-12-09; MAX98357A and speakers received 2026-12-11, still to solder)
- [ ] **On hold:** the N16R8 board 8870 is not compatible with the owner's display board (carrier), so the step 1a display test waits for the right board or carrier. The `gateway_uart` env ([PR 58](https://github.com/kajjeb/NeuroEvo/pull/58)) stays valid for any N16R8 on the COM/UART socket.
- [ ] 1a on the N16R8: flash `gateway`, check the boot log (16 MB flash, 8 MB PSRAM), touch calibration and pressure threshold. Open: screen rotation 1 or 3 (`doc/gateway-display.md`, "Guesses to check on the board").
- [x] 1b on the N16R8 (2026-12-09): `gateway_headless` 1.6.4 on N16R8 BAD4 boots with 16 MB flash and 8 MB PSRAM; both nodes joined and a 20-game tournament ran cleanly on the first try. Still to note: retry timing and round trip time (checklist in `doc/gateway-espnow.md`).
- [ ] 1f sound on the N16R8: MAX98357A on GPIO 4/5/6 with the 2 W or 3 W speaker (`doc/gateway-sound.md`).
- [x] N16R8 BAD4 row in `doc/hardware.md` (2026-12-09).

#### Later in project 1
- [x] 1f journal, first part (gateway 1.7.9): the winner's interview with bravado, written by the gateway from the games it refereed (`lib/Journal`, sentences in advance, EN and FR). No new radio message: the gateway already knows every move, so the protocol stays at version 1. A node report (favourite move, node firmware, `vary`) can still be added later.
- [x] 1f: gateway 1.7.12 flashed on BAD4 (2026-12-16); `reports` and interviews arrive in the uploaded files.
- [ ] 1f: retro-style gateway display (waits for a carrier-compatible N16R8).
- [ ] 1f: sound on the N16R8: solder the MAX98357A, then test (see "Waiting for parts").
- [ ] 1h: more player nodes in a pyramid-style tournament (after 1g; rules decided, see `doc/step1h-options.md`).
- [ ] Job B (own thread): cleanup, and measure the speed of training and play on the boards.
- [x] Job C: moods (gateway 1.7.10, retuned in 1.7.11, live on the board). A mood score per node (Porkchop-style: win margin on decisive games and streak raise it, a fade pulls it back) picks one of three sentence pools: boastful from 15, humble at -5 or less, calm between. Gateway 1.7.12 gives each mood 8 openers and 8 closers (EN and FR), including a few short homage one-liners the owner approved. Still open: a mood that also moves during a tournament (needs nodes to send signals; not now).
- [x] Check ESP-NOW after the hourly WiFi upload: clean (see step 1g).

#### Projects 2 to 5
- Project 2, Bobiverse: starts after project 1, with step 2a (the environment simulator), then 2b (the 9-6-3 network). Plan, site assets and next steps are in [its repository](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-); the "intranet café" look moves to its BobNet site.
  - [x] Own repo, Meshy prompts, 23 models, real star list (Bobiverse PRs 1, 2).
  - [x] First BobNet site on sample data: 3D star chart, fleet, avatars, journal (Bobiverse PR 3).
  - [x] GitHub Pages on for the BobNet site (2026-12-09).
- Projects 3, 4 and 5: moved to the separate NDT project (2026-12-18). Next steps and open questions are in the private repository's README.
