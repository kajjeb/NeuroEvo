# NeuroEvo

Neuroevolution of small integer neural networks on ESP32, starting from a Tic-Tac-Toe player that learns on the device.

## Projects
Numbered from 0; firmware versions start with this number (see "Firmware versions").

0. **Engine**: the hardware-free library in `lib/NeuroEvo/`, with the Cardputer trainer as its test bench.
1. **Tic-Tac-Toe nodes**: one player per ESP32-S3 SuperMini, a gateway (ESP32-S3 N16R8) that referees and displays the board, talking over ESP-NOW. Weights stay on each node; only small messages go over the air.
2. **Bobiverse probes**: a 9-6-3 network per probe (explore, travel, replicate), with a BobNet gateway feeding some inputs and a website showing the travel. Planned and built in its own repository, [kajjeb/Von-Neumann-probe-Bobiverse-](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-).
3. **RT ADR** (automated defect recognition on X-ray radiographs): an offline, portable aid that flags possible defects for a qualified inspector. A small int8 CNN trained on the PC by backpropagation (not neuroevolution), first prototyped on an ESP32-S3 N16R8 with the 2.8" touch screen, then tried on an M5Stack CoreP4X. Separate track.
4. **UT ADR** (ultrasonic testing: PAUT / TFM encoded scans from FMC data): the same CNN approach as project 3, run on reduced inputs (TFM frames or C-scan strips treated as images). Separate track.
5. **3D UT viewer** (PC): shows an encoded UT scan as a transparent "glass" part with every indication in full 3D, like industrial CT does for X-rays. Reads the same scan files as project 4 and builds the same 3D volume, which then feeds both the viewer and the project 4 model. Runs on the PC, not on an ESP32.

Projects 3, 4 and 5 moved on 2026-12-18 to their own, separate project ("NDT automated defect recognition"), run apart from this one. Their plans and code stay in the private repository [kajjeb/ESP32-RT-ADR-ndt-evaluation](https://github.com/kajjeb/ESP32-RT-ADR-ndt-evaluation); this README only lists them. Status and next steps for 3 to 5 are tracked there, not here.

## Where things stand (2026-12-17)
A one-screen map. Detail for each line is further down under "Status" and "Next steps".

| Part | State | Next thing to do |
| --- | --- | --- |
| 0. Engine | Done. 101 native tests pass; Cardputer trainer at 0.0.5. | Nothing planned. |
| 1a. Gateway display | Code written, on hold: the N16R8 board 8870 does not fit the display carrier. | Wait for the right board or carrier, then test rotation and touch ([doc/gateway-display.md](doc/gateway-display.md)). |
| 1b. Gateway ESP-NOW | Done. Gateway 1.8.5 on N16R8 BAD4. Paced sends settled the NO_MEM wedge: a 36 h log review was clean (36 tournaments, 666,278 sends, 0 refused), and the first full 5-node tournament had 0 refused, 0 dropped, 0 send errors. | Nothing planned ([doc/gateway-espnow.md](doc/gateway-espnow.md), [doc/espnow-stress.md](doc/espnow-stress.md)). |
| 1c, 1d. Nodes and their ESP-NOW | Done. Five SuperMini nodes on 1.5.6: Ibby (1B88), Loza (1024), Laea (1434), Geta (6374), Geza (6324). | Nothing planned. |
| 1e. Nodes learn between games | Done, marked 2026-12-15 ([doc/step1e-board-test.md](doc/step1e-board-test.md)). | Optional follow-ups under "Done: step 1e". |
| 1f. Sound, retro display, journal | Journal part done and live: gateway 1.7.12 on BAD4 writes the winner's interview with a mood (sentence pools of 8 openers and 8 closers per mood) and uploads work; the stadium site shows them as newspaper articles. Arrival clip done on the Cardputer. Amp and speakers arrived, not soldered. Retro display waits for a carrier-compatible N16R8. | Solder the MAX98357A and test on the N16R8 ([doc/gateway-sound.md](doc/gateway-sound.md)); retro display when the board arrives. |
| 1g. Stadium site | Site live, gateway upload works (first HTTP 201 on 2026-12-14). Interviews appear as newspaper-style boxes from `data/journal.json`, apart from the 3D replay (stadium PRs 10 to 14). | Check hourly uploads over a few days ([doc/gateway-site-upload.md](doc/gateway-site-upload.md)). |
| 1h. More nodes, pyramid tournament | First full 5-node Tournament of Power ran clean on 2026-12-16 (gateway 1.8.5, nodes 1.5.6): 3000 games in 8 min 28 s, final places Geta, Geza, Loza, Ibby, Laea, 0 refused or dropped, upload HTTP 201, the site shows each node's firmware. The wipe command (all nodes forget everything) was verified on the boards, and board nicknames are live. | Gateway screen for 5 players (waits for a carrier-compatible N16R8); the two-matches-at-once traffic test (`parallelMatches`, next); decide the 1000-game cap for 2-node tournaments. |
| 2a to 2i. Bobiverse | Plan, 23 models and first site on sample data live; no firmware yet. | Step 2a, the PC simulator, in the [Bobiverse repo](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-). |
| 3, 4, 5. NDT | Moved to the separate NDT project on 2026-12-18; plans only, in the private repo. | Not tracked here. See the private repo's README ("Next steps"). |

Suggested order from here: the two-matches-at-once test (1h), solder the sound parts (1f), then start 2a. Steps 1a and the retro display (1f) wait on hardware.

## Getting the code
```bash
git clone https://github.com/kajjeb/NeuroEvo.git
```
Open the cloned `NeuroEvo` folder in VS Code (it is the repository root). Until 2026-12-05 this code lived in the `NeuroEvo/` subfolder of [kajjeb/Tic-tac-toe](https://github.com/kajjeb/Tic-tac-toe); its history came along. The older sketches stay in Tic-tac-toe under `Artificial Neural Network/`.

New to the code? [doc/glossary.md](doc/glossary.md) explains the short names (`kHiddenStride`, `rndW`, `mm`...), the C++ habits (`kName`, `name_`, templates) and the neural-network and evolution words used in the source.

Boards and parts on hand or planned, with prices: [doc/hardware.md](doc/hardware.md).

## Folder layout
```
NeuroEvo/               repository root
  README.md
  COMMANDS.md           terminal commands to test, build, flash and monitor, per board
  CHANGELOG.md          one line per firmware version (see "Firmware versions")
  Handoff.md            full background and decisions (export of the handoff doc)
  platformio.ini
  lib/NeuroEvo/src/     engine: Rng.h, Genome.h, Mlp.h, Evolution.h, Persistence.h/.cpp
  lib/TicTacToe/src/    rules, solver, exact fitness, curriculum (hardware-free)
  lib/TttLink/src/      ESP-NOW messages for project 1, retry helpers, radio interface, node side of the protocol (hardware-free)
  lib/TttGateway/src/   gateway side of the protocol: discovery, tournaments, refereeing (hardware-free)
  lib/TttNode/src/      player node: trains its own network, saves the champion, picks moves (hardware-free)
  lib/GatewayUi/src/    gateway screen: referee state, board layout and drawing, touch mapping (hardware-free)
  lib/EspNowRadio/src/  the radio interface over ESP-NOW (ESP32 only)
  lib/Journal/src/      the winner's interview: facts in, English and French text out (hardware-free)
  lib/GatewaySound/src/ gateway voice clips: WAV reader and clip queue (hardware-free)
  data/sounds/          voice clips built into the gateway firmware
  tools/                helper scripts: hype_voices.sh (announcer clips), launcher_bin.py (M5Launcher file), stall_compare.py (stall-breaker bench)
  doc/                  specs (espnow-protocol.md, gateway-display.md, gateway-espnow.md, player-node.md, gateway-sound.md), ideas-from-related-repos.md, microcontroland-notes.md, steam-deck-setup.md (building on the Steam Deck), repo-move.md (re-cloning after the move out of Tic-tac-toe)
  src/cardputer_ttt/    Cardputer trainer firmware on the library
  src/gateway/          N16R8 gateway firmware (one firmware per board type)
  src/node/             SuperMini player node firmware
  src/fake_node/        stand-in player node for testing the gateway, any ESP32-S3
  src/native/           placeholder program, so `pio run` on the PC builds without ESP32 headers
  test/                 native (PC) tests: test_engine, test_tictactoe, test_reference_match, test_link, test_gateway, test_gateway_link, test_gateway_tourney, test_schedule, test_power_report, test_node, test_gateway_sound, test_report, test_journal
  test/mocks/           PC stand-ins for Arduino (incl. ESP, Serial), M5Cardputer and Preferences
  reference/
    TicTacToe_ANN_M5StackV3_learning.ino    the working Cardputer sketch
```

## Status

### Step 0: engine (done)
- [x] Cardputer sketch trains to about 4-10 percent loss against a perfect player and about 87-93 percent expected score against random (simulated; about 1.4 generations/s on the device).
- [x] Engine extracted into `lib/NeuroEvo/` (Tic-Tac-Toe rules and fitness in `lib/TicTacToe/`).
- [x] Native tests pass on the PC: 101 in all after step e (engine 17, Tic-Tac-Toe 15, sketch comparison 3, ESP-NOW link 10, gateway screen 12, gateway and nodes over a simulated link 18, player node 17, gateway sound 9).
- [x] `src/cardputer_ttt/` is bit-identical to the sketch for a given seed.
- [x] Runs on the Cardputer at about 7.4 generations/s in phase 1 (defence) and about 2.5 in phase 2 (the sketch did about 1.4). Screen layout correct with `DISPLAY_ROTATION` 0. Keys: W train/watch, B benchmark, S save, R R reset.
- [x] Champion saved to NVS (namespace `ttt_v4`) at most every 15 minutes after an improvement (30 s until 0.0.4; changed to spare the flash) and at once on the phase change; a v3 sketch champion is imported on first boot.
- [x] Free RAM at run time (training, before any benchmark): heap 302 KB total, 257 KB free, lowest 251 KB, largest block 208 KB; loop task stack 4.0 KB of 8 KB never used. Logged as `[mem]` on USB serial every 10 s (needs `-DARDUINO_USB_CDC_ON_BOOT=1`, set in platformio.ini).

### Tooling and repository (done)
- [x] Own repository [kajjeb/NeuroEvo](https://github.com/kajjeb/NeuroEvo) since 2026-12-05, moved out of the `NeuroEvo/` subfolder of kajjeb/Tic-tac-toe with its history. Re-clone steps in `doc/repo-move.md`.
- [x] Steam Deck as a second dev machine: Distrobox Ubuntu box with VS Code, PlatformIO and Claude desktop. Guide in `doc/steam-deck-setup.md`; checks T1 to T8 passed on 2026-12-05 (native tests, both builds, flash and serial monitor of the Cardputer, git, Claude folder access).
- [x] GitHub account cleanup (2026-12-09): all forks and practice repos deleted; what each fork was for, with links to the original repos, is logged in `doc/ideas-from-related-repos.md` (PR 38).

### Project 1: Tic-Tac-Toe nodes and gateway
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

### Project 2: Bobiverse probes
Project 2 now lives in [kajjeb/Von-Neumann-probe-Bobiverse-](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-): its plan (`doc/plan.md`), Meshy prompts, 23 web-ready 3D models (BobNet signs and relays, star-chart table, map pins and scenery, probes in four states, four probe avatars), a list of 26 real stars for the map, and a first **BobNet site** (3D star chart, fleet, avatars, journal) running on sample data, live on GitHub Pages since 2026-12-09. It uses this repo's engine (`Mlp<9,6,3>`).
Its plan has lettered steps like project 1 (Bobiverse PR 5), each in that repo's README:
- [ ] a. Simulator on the PC (seeded scenarios, real star distances).
- [ ] b. Probe brain: the 9-6-3 network evolved in the simulator, then on a SuperMini (two inputs still to be chosen).
- [ ] c. BobNet radio: the N16R8 gateway over ESP-NOW (TICK, environment events, position reports).
- [ ] d. Probe nodes: 5 SuperMinis, each growing a population from one founder probe by replication on the node.
- [ ] e. BobNet screen: 2D fleet map with flight-path tails, arrival sound.
- [ ] f. BobNet site live: gateway uploads, probes on the 3D star chart, journal.
- [ ] g. More fleets. h. Helpers ("guppies"): mining, trade, drones. i. Planets and a 3D universe from Earth.

### Projects 3, 4 and 5: NDT (separate project, private repository)
These three moved on 2026-12-18 to their own project, so this README no longer follows them. The plans, steps, data rules and code for projects 3, 4 and 5 live in the private repository [kajjeb/ESP32-RT-ADR-ndt-evaluation](https://github.com/kajjeb/ESP32-RT-ADR-ndt-evaluation). In short:
- **3. RT ADR:** a small int8 CNN, trained on the PC, flags possible defects in X-ray images for a qualified inspector. ESP32-S3 N16R8 first, then CoreP4X. Includes a NeuroEvo vs CNN comparison step.
- **4. UT ADR:** the same approach on PAUT / TFM encoded scans, using reduced inputs (TFM frames or C-scan strips).
- **5. 3D UT viewer:** a PC program that shows encoded UT scans in 3D and shares its data with project 4.

## Ideas and references
`doc/ideas-from-related-repos.md` maps kajjeb's related GitHub repos, forks and saved bookmarks to each step, with what to borrow. Highlights:
- **microcontroland** is the closest existing model: an N16R8 gateway and S3 nodes over ESP-NOW, an hourly TICK, small networks on each node, and a nightly newspaper the gateway publishes to GitHub Pages.
- **ESP-NOW** (steps b, d): encrypted unicast and chunked transfers with CRC32 and ACK, from M5PORKCHOP's PigSync.
- **Gateway display** (step a): androidcrypto's dev board guide uses the same pins; keep its potentiometer and DHT11 jumpers off GPIO 1 and 2.
- **Tiny LLM on the S3** (project 2, to look at): a 28.9M-parameter language model runs at about 9.5 tokens/s on an ESP32-S3 with 8 MB PSRAM and 16 MB flash, the same class as the N16R8. Each Bobiverse probe could write its own journal and bravado entries on board instead of the gateway. A learning reference only, not a dependency: it is custom inference code (not ESP-DL or TFLite Micro) and its licence is unchecked. Details in `doc/ideas-from-related-repos.md`.
- These are ideas only. Each is decided when its step starts.

## Firmware versions
Each firmware has a version `<project>.<step>.<n>`, set by `FW_VERSION` at the top of its `main.cpp`, printed on serial at boot (`[boot] ...`) and shown on its screen.
- **project**: the number used in this README. 0 = engine (step 0) and the Cardputer trainer, 1 = Tic-Tac-Toe, 2 = Bobiverse, 3 = RT ADR, 4 = UT ADR, 5 = 3D UT viewer (a PC program).
- **step**: the step letter as a number, a = 1, b = 2 ... h = 8. So the gateway display (step a) is 1.1.n, gateway ESP-NOW (step b) 1.2.n, the nodes (step c) 1.3.n. Bobiverse has steps a to i, so its BobNet radio (step c) will be 2.3.n. The engine has no lettered steps, so the trainer is 0.0.n.
- **n**: starts at 0 and goes up by one with each merged change to that firmware. When a firmware moves on to a new step, its step number changes and n starts again at 0.

| Firmware | Folder | Version now |
| --- | --- | --- |
| Cardputer trainer | `src/cardputer_ttt/` | 0.0.5 |
| Gateway | `src/gateway/` | 1.8.5 (on the board) |
| Player node | `src/node/` | 1.5.6 (on the boards) |
| Fake node (test tool) | `src/fake_node/` | 1.2.3 |
| ESP-NOW stress test | `src/espnow_stress/` | 1.2.3 |

Branch names use the same numbers: `step0-<topic>` for the engine, `step1a-<topic>` to `step1h-<topic>` for Tic-Tac-Toe, `step2a-<topic>` to `step2i-<topic>` for Bobiverse (`step2-<topic>` for plan work across its steps), `step3-<topic>` for RT ADR, `step4-<topic>` for UT ADR, `step5-<topic>` for the 3D UT viewer, and `misc-<topic>` for anything else. Branches made before 2026-12-06 counted from 1 (for example `step1-dual-core` was engine work) and keep their names; so does `step4-ndt-plan` (PR 9), which was RT work under the old numbering.

`CHANGELOG.md` has one line per version: date and what changed. Raise `FW_VERSION` and add the line in the same pull request. `kDataVersion` is separate: it numbers the format of the data saved in flash (NVS) and changes only when that format does.

## Build and test
```
pio test -e native                  # PC tests (VS Code: the flask "Test" button)
pio test -e native -f test_link     # one test folder only
pio run -e cardputer_ttt -t upload  # build and flash the Cardputer
pio run -e gateway -t upload        # build and flash the N16R8 gateway (screen + touch)
pio run -e gateway_headless -t upload   # the same gateway, serial only (no screen attached)
pio run -e gateway_cardputer -t upload  # the headless gateway on the Cardputer, for testing
pio run -e node -t upload           # a SuperMini player node
pio run -e fake_node -t upload      # a stand-in player node on any ESP32-S3
pio device monitor                  # USB serial log
```
`native` is the default environment. A plain `pio run` (the VS Code Build button) only builds the placeholder in `src/native/`; it does not run the tests. Pick `env:cardputer_ttt` in the status bar to build or flash the Cardputer.

All commands per board (Cardputer, N16R8 gateway, SuperMini nodes), with port options for the Windows PC and the Steam Deck: [COMMANDS.md](COMMANDS.md).

## Next steps
Updated 2026-12-17. Step 1h ran its first full 5-node Tournament of Power on 2026-12-16 (see "Step 1h" below). The journal part of step 1f is live (gateway 1.7.12: interviews and moods, see [doc/gateway-journal.md](doc/gateway-journal.md)). Step 1g works live: the gateway (1.7.8) uploads a JSON file per tournament to the stadium repo and the first upload was accepted (HTTP 201) on 2026-12-14. Paced ESP-NOW sends are written (gateway 1.6.9, [PR 59](https://github.com/kajjeb/NeuroEvo/pull/59)) and waiting for a log review. The 2.8" screen is on hold (see "Waiting for parts").

### Done: step 1e, nodes keep learning between games (merged in [PR 32](https://github.com/kajjeb/NeuroEvo/pull/32), marked done 2026-12-15)
Node 1.5.0: in phase 2 each node is scored as it really plays (its `vary` second choices count), and it learns its rival's habits from the boards it is sent (kajjeb's choice). Tournaments: 1000 games or 15 minutes (gateway 1.6.4). Saves to flash at most every 15 minutes on every board. PC simulation in `doc/player-node.md`; board test steps in `doc/step1e-board-test.md` (`tools/tournament_log.py`).
- [x] Gateway 1.6.4 flashed on the N16R8 (`gateway_headless`), 2026-12-09.
- [x] Baseline, both nodes on 1.3.0: two tournaments, Goku 374 wins, Vegeta 329, 297 draws; then 337, 331, 332 (Vegeta: 33.0% wins, 31.5% draws, 35.6% losses).
- [x] Vegeta on 1.5.0 against Goku on 1.3.0, one night (2026-12-09, 16 tournaments of 1000 games): Vegeta's losses fell from 35.5% to 22.2% (the PC simulation predicted 7 to 9 points), draws rose from 31.4% to 39.9% (`doc/player-node.md`, "Board test of step e"). One pair and one night only: next, flash 1.5.0 on Goku too, or swap the versions, to rule out a stronger Vegeta champion.
- [ ] Follow-up: both nodes went silent at once after about 17 hours (gateway kept running; every tournament after that stopped with 0 games), and all three boards restarted together at about 21:16 with nobody touching them. Probably shared USB or hub power, not firmware; confirm, and use a powered hub with the Deck's sleep off.
- [ ] Follow-up: two-node tournaments hit the 1000-game cap in about 3 minutes, not the 15-minute limit: keep the cap (more training time per hour) or raise it. Still undecided; a 5-node Tournament of Power plays about 3000 games in 8 to 9 minutes, so it fits the 20-minute limit.
- [ ] Later: train on both cores on the SuperMini (measure first, since the WiFi task shares the second core).

### Done: ESP-NOW "out of memory" wedge (step 1b, PRs 48, 49, 57, 59)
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

### Step 1h: five nodes, Tournament of Power (first full run 2026-12-16)
Rules and settings: `doc/step1h-options.md`. Gateway 1.8.5 on BAD4, nodes 1.5.6 on Ibby (1B88), Loza (1024), Laea (1434), Geta (6374) and Geza (6324).
- [x] Gateway logic for 2 to 5 nodes, prelim rounds and playoff bracket (gateway 1.8.0 to 1.8.1); site file and stadium page draw the bracket.
- [x] Wipe command (gateway 1.8.3, node 1.5.5), verified on the boards: serial `W` twice, or the BOOT button held 5 s; refused during a tournament.
- [x] Board nicknames shown as player names (gateway 1.8.2): Ibby, Loza, Laea, Geta, Geza (also Czeb, Eseven, Babito for other boards).
- [x] Nodes report firmware and `vary` (node 1.5.6, gateway 1.8.4); the site shows a Firmware column.
- [x] First full 5-node tournament: 3000 games in 8 min 28 s; places Geta, Geza, Loza, Ibby, Laea; 0 refused, 0 dropped, 0 send errors; upload HTTP 201.
- [ ] Gateway screen for 5 players (needs a carrier-compatible N16R8).
- [ ] Two-matches-at-once traffic test (`parallelMatches`, written next).
- [ ] 1000-game cap decision for 2-node tournaments.

### Step 1g: Tic Tac Toe Stadium site
GitHub only, no server: the gateway writes one JSON file per tournament to the [Tic-tac-toe-stadium](https://github.com/kajjeb/Tic-tac-toe-stadium) repo and GitHub Pages shows it (https://kajjeb.github.io/Tic-tac-toe-stadium/). Options and the recommendation: `doc/results-site-options.md`. The site is up and the gateway upload works on the board.
- [x] 3D arena from the warrior's view, with kajjeb's Meshy AI fighters (idle, victory and defeat animations) and seven crowd fan types; stand-in shapes hidden while the models load (stadium PRs 2 to 6).
- [x] GitHub Action keeps the index, `data/journal.json` and the RSS feeds current; English and French switch on the page (stadium PR 9).
- [x] Interviews: newspaper-style boxes fed by `data/journal.json`, separate from the 3D replay, with a mood tag in each box's kicker line and the stadium colours (stadium PRs 10 to 14). Format: the stadium repo's `doc/data-format.md`.
- [x] Gateway upload (gateway 1.7.0 to 1.7.8, `doc/gateway-site-upload.md`, [PR 50](https://github.com/kajjeb/NeuroEvo/pull/50)): one JSON file per tournament, token limited to the site repo. Works on the board: first upload HTTP 201 on 2026-12-14, after fixes for the WiFi join, DNS and NTP time, and pinned GitHub root certificates (1.7.8).
- [x] Hourly upload checked 2026-12-16: one file every hour since 2026-12-15 02:06 UTC, no gaps, Action and Pages builds succeed. Data is CC BY 4.0 (code stays MIT).
- [x] ESP-NOW after the upload: confirmed in the 36 h pacing log review (2026-12-16) and again in the 5-node run (0 refused, 0 dropped, upload HTTP 201).

### Waiting for parts (N16R8 gateway received 2026-12-09; MAX98357A and speakers received 2026-12-11, still to solder)
- [ ] **On hold:** the N16R8 board 8870 is not compatible with the owner's display board (carrier), so the step 1a display test waits for the right board or carrier. The `gateway_uart` env ([PR 58](https://github.com/kajjeb/NeuroEvo/pull/58)) stays valid for any N16R8 on the COM/UART socket.
- [ ] 1a on the N16R8: flash `gateway`, check the boot log (16 MB flash, 8 MB PSRAM), touch calibration and pressure threshold. Open: screen rotation 1 or 3 (`doc/gateway-display.md`, "Guesses to check on the board").
- [x] 1b on the N16R8 (2026-12-09): `gateway_headless` 1.6.4 on N16R8 BAD4 boots with 16 MB flash and 8 MB PSRAM; both nodes joined and a 20-game tournament ran cleanly on the first try. Still to note: retry timing and round trip time (checklist in `doc/gateway-espnow.md`).
- [ ] 1f sound on the N16R8: MAX98357A on GPIO 4/5/6 with the 2 W or 3 W speaker (`doc/gateway-sound.md`).
- [x] N16R8 BAD4 row in `doc/hardware.md` (2026-12-09).

### Later in project 1
- [x] 1f journal, first part (gateway 1.7.9): the winner's interview with bravado, written by the gateway from the games it refereed (`lib/Journal`, sentences in advance, EN and FR). No new radio message: the gateway already knows every move, so the protocol stays at version 1. A node report (favourite move, node firmware, `vary`) can still be added later.
- [x] 1f: gateway 1.7.12 flashed on BAD4 (2026-12-16); `reports` and interviews arrive in the uploaded files.
- [ ] 1f: retro-style gateway display (waits for a carrier-compatible N16R8).
- [ ] 1f: sound on the N16R8: solder the MAX98357A, then test (see "Waiting for parts").
- [ ] 1h: more player nodes in a pyramid-style tournament (after 1g; rules decided, see `doc/step1h-options.md`).
- [ ] Job B (own thread): cleanup, and measure the speed of training and play on the boards.
- [x] Job C: moods (gateway 1.7.10, retuned in 1.7.11, live on the board). A mood score per node (Porkchop-style: win margin on decisive games and streak raise it, a fade pulls it back) picks one of three sentence pools: boastful from 15, humble at -5 or less, calm between. Gateway 1.7.12 gives each mood 8 openers and 8 closers (EN and FR), including a few short homage one-liners the owner approved. Still open: a mood that also moves during a tournament (needs nodes to send signals; not now).
- [x] Check ESP-NOW after the hourly WiFi upload: clean (see step 1g).

### Projects 2 to 5
- Project 2, Bobiverse: starts after project 1, with step 2a (the environment simulator), then 2b (the 9-6-3 network). Plan, site assets and next steps are in [its repository](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-); the "intranet café" look moves to its BobNet site.
  - [x] Own repo, Meshy prompts, 23 models, real star list (Bobiverse PRs 1, 2).
  - [x] First BobNet site on sample data: 3D star chart, fleet, avatars, journal (Bobiverse PR 3).
  - [x] GitHub Pages on for the BobNet site (2026-12-09).
- Projects 3, 4 and 5: moved to the separate NDT project (2026-12-18). Next steps and open questions are in the private repository's README.

### Open questions (not decided)
- Bobiverse: the two missing inputs (seven are named: ambition, ego, fear, curiosity, probe brotherhood, space anomaly, extra-terrestrial encounter), and which personality inputs are fixed at birth and which change over time. Decided 2026-12-09: probes replicate inside their own node (5 SuperMini nodes, one founder each, drift in the fixed-at-birth inputs), so no networks go over ESP-NOW; how many probes fit per node is still to measure. Probes pick a name at birth from a geek-lore list (`data/names.json` in the Bobiverse repo), the one closest to their personality. Factions (and later faction conflicts) and events that shift the probes' inputs are future ideas.
- Whether the gateway only needs to send nodes an end-of-tournament message (for now both the end-of-game and end-of-tournament messages are sent, fuller by default).
- Step 1a: screen rotation 1 or 3 on the N16R8.
- Step 1h: names for the three new nodes and the label of the fifth board (rules are decided, `doc/step1h-options.md`).
- Gateway sound: a "welcome back" clip when a node reboots (not asked yet); the Project 2 clip (`data/sounds/arrival_bob.wav`).
