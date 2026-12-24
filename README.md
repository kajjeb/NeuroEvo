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
A one-screen map. Open items are under "Next steps" below; what is done, with dates, board tests and PR numbers, is in [doc/status-history.md](doc/status-history.md).

| Part | State | Next thing to do |
| --- | --- | --- |
| 0. Engine | Done. 101 native tests pass; Cardputer trainer at 0.0.5. | Three ideas to try, none built ("Next steps", step 0). |
| 1a. Gateway display | Done. Tested on N16R8 ADAC with the 2.8 inch screen on 2026-12-23 (gateway 1.9.1): right way up at rotation 1, touch and both buttons work. | Screen layout for 5 players ([doc/gateway-display.md](doc/gateway-display.md)). |
| 1b. Gateway ESP-NOW | Done. Gateway 1.8.5 on N16R8 BAD4. Paced sends settled the NO_MEM wedge: a 36 h log review was clean (36 tournaments, 666,278 sends, 0 refused), and the first full 5-node tournament had 0 refused, 0 dropped, 0 send errors. | Nothing planned ([doc/gateway-espnow.md](doc/gateway-espnow.md), [doc/espnow-stress.md](doc/espnow-stress.md)). |
| 1c, 1d. Nodes and their ESP-NOW | Done. Five SuperMini nodes on 1.5.6: Ibby (1B88), Loza (1024), Laea (1434), Geta (6374), Geza (6324). Loza (1024) broke on 2026-12-21 (USB connector torn off the board), so four nodes are in use. | Nothing planned; Loza comes back only if the board is repaired. |
| 1e. Nodes learn between games | Done, marked 2026-12-15 ([doc/step1e-board-test.md](doc/step1e-board-test.md)). | Optional follow-ups under "Done: step 1e". |
| 1f. Sound, retro display, journal | Journal part done and live: gateway 1.7.12 on BAD4 writes the winner's interview with a mood (sentence pools of 8 openers and 8 closers per mood) and uploads work; the stadium site shows them as newspaper articles. Arrival clip done on the Cardputer. Amp and speakers arrived, not soldered. The carrier board for the retro display is here (ADAC). | Solder the MAX98357A and test on the N16R8 ([doc/gateway-sound.md](doc/gateway-sound.md)); then the retro display. |
| 1g. Stadium site | Site live, gateway upload works (first HTTP 201 on 2026-12-14). Interviews appear as newspaper-style boxes from `data/journal.json`, apart from the 3D replay (stadium PRs 10 to 14). | Check hourly uploads over a few days ([doc/gateway-site-upload.md](doc/gateway-site-upload.md)). |
| 1h. More nodes, pyramid tournament | First full 5-node Tournament of Power ran clean on 2026-12-16 (gateway 1.8.5, nodes 1.5.6): 3000 games in 8 min 28 s, final places Geta, Geza, Loza, Ibby, Laea, 0 refused or dropped, upload HTTP 201, the site shows each node's firmware. The wipe command (all nodes forget everything) was verified on the boards, and board nicknames are live. | Gateway screen for 5 players (on ADAC); the two-matches-at-once traffic test (`parallelMatches`: written, to flash and run); decide the 1000-game cap for 2-node tournaments. |
| 2a to 2j. Bobiverse | Plan, 23 models and first site on sample data live; no firmware yet. | Step 2a, the PC simulator, in the [Bobiverse repo](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-). |
| 3, 4, 5. NDT | Moved to the separate NDT project on 2026-12-18; plans only, in the private repo. | Not tracked here. See the private repo's README ("Next steps"). |

Suggested order from here: the two-matches-at-once test (1h), solder the sound parts (1f), then start 2a. Step 1a passed on ADAC (2026-12-23), so the retro display (1f) can follow the sound.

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
  doc/                  specs (espnow-protocol.md, gateway-display.md, gateway-espnow.md, player-node.md, gateway-sound.md), ideas-from-related-repos.md, microcontroland-notes.md, steam-deck-setup.md (building on the Steam Deck), repo-move.md (re-cloning after the move out of Tic-tac-toe), status-history.md (done steps and board tests, moved out of this README)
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
- **step**: the step letter as a number, a = 1, b = 2 ... h = 8. So the gateway display (step a) is 1.1.n, gateway ESP-NOW (step b) 1.2.n, the nodes (step c) 1.3.n. Bobiverse has steps a to j, so its BobNet radio (step c) will be 2.3.n. The engine has no lettered steps, so the trainer is 0.0.n.
- **n**: starts at 0 and goes up by one with each merged change to that firmware. When a firmware moves on to a new step, its step number changes and n starts again at 0.

| Firmware | Folder | Version now |
| --- | --- | --- |
| Cardputer trainer | `src/cardputer_ttt/` | 0.0.5 |
| Gateway | `src/gateway/` | 1.9.0 (on the board) |
| Player node | `src/node/` | 1.5.6 (on the boards) |
| Fake node (test tool) | `src/fake_node/` | 1.2.3 |
| ESP-NOW stress test | `src/espnow_stress/` | 1.2.3 |

Branch names use the same numbers: `step0-<topic>` for the engine, `step1a-<topic>` to `step1h-<topic>` for Tic-Tac-Toe, `step2a-<topic>` to `step2j-<topic>` for Bobiverse (`step2-<topic>` for plan work across its steps), `step3-<topic>` for RT ADR, `step4-<topic>` for UT ADR, `step5-<topic>` for the 3D UT viewer, and `misc-<topic>` for anything else. Branches made before 2026-12-06 counted from 1 (for example `step1-dual-core` was engine work) and keep their names; so does `step4-ndt-plan` (PR 9), which was RT work under the old numbering.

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
Open items only (moved 2026-12-20; the full step lists, done items and board tests are in [doc/status-history.md](doc/status-history.md)).

### Step 0: engine ideas (added 2026-12-24, none built or tested here)
Each is tried on the PC first and kept only if it measures better.
- [ ] **Stop a child early** once it can no longer reach the 8 parents, with the hardest opponents first. It should keep the same survivors. A small separate test script, not this engine, played about 7% fewer games when the bar was close.
- [ ] **Score the parents again every generation, for noisy tasks only** (random starts, random opponents), so one lucky first score does not last for ever. In a toy test on another problem it helped with noise and hurt without it, so exact Tic-Tac-Toe scoring stays as it is.
- [ ] **A fixed Tic-Tac-Toe exam:** score networks on the 431 board positions where the move matters (count not yet checked against this code), after removing rotations and mirrors. No luck and no opponent. Keep part of the positions aside to tell learning from memorising, and keep the tournament as the final check.

### Later idea (no project number yet)
- [ ] **Drone formation flight, simulation only at first:** five simulated drones settle into a pentagon, all flown by the same small int8 network (about 8 inputs, 16 hidden, 2 outputs). It must beat a plain proportional controller on starting positions it has never seen, with no collisions. Nothing built.

### Step 1h: five nodes, Tournament of Power
- [ ] Gateway screen for 5 players (ADAC fits the carrier).
- [x] Two-matches-at-once traffic test done 2026-12-21 (gateway 1.9.0, 4 nodes, 3 tournaments each way): 7.3 games/s in parallel against 6.3 one at a time (+17 percent, not 2x), no refused sends, no forfeits, no send errors either way; it stays off by default. Details in `doc/step1h-options.md`.
- [ ] Follow-up: two-node tournaments hit the 1000-game cap in about 3 minutes, not the 15-minute limit: keep the cap (more training time per hour) or raise it. Still undecided; a 5-node Tournament of Power plays about 3000 games in 8 to 9 minutes, so it fits the 20-minute limit.

### Waiting for parts
- [ ] 1f sound on the N16R8: MAX98357A on GPIO 4/5/6 with the 2 W or 3 W speaker (`doc/gateway-sound.md`).
- [ ] 1f: retro-style gateway display (on ADAC).
- [ ] Display option for 1a, 1f and 2e: the Waveshare ESP32-S3-Touch-LCD-1.54 (240x240 touch, 16 MB flash, 8 MB PSRAM) is one board with screen, speaker and microphones, so it avoids the carrier-fit problem. Expected week of 2026-12-21; see `doc/hardware.md`. Nothing built yet.

### Follow-ups and later
- [ ] Follow-up: both nodes went silent at once after about 17 hours (gateway kept running; every tournament after that stopped with 0 games), and all three boards restarted together at about 21:16 with nobody touching them. Probably shared USB or hub power, not firmware; confirm, and use a powered hub with the Deck's sleep off.
- [ ] Later: train on both cores on the SuperMini (measure first, since the WiFi task shares the second core).
- [ ] Slower tournaments: about 1000 games in 10 minutes (500 ms between games) instead of 3 minutes. Not needed so far: pacing alone kept 5 nodes clean at full speed (see the 1000-game cap question in step 1e).
- [ ] Staggered radio start: every board waits 1.5 s plus a random 0 to 3 s before starting WiFi, so boards on one power supply do not all draw their start-up peak (about 730 mA on an S3) at once after a power cut (idea from the microcontroland author; may explain the restart of all three boards on 2026-12-09).
- [ ] Job B (own thread): cleanup, and measure the speed of training and play on the boards.

### Projects 2 to 5
- Project 2, Bobiverse: starts after project 1, with step 2a (the environment simulator), then 2b (the 9-6-3 network). Plan, site assets and next steps are in [its repository](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-); the "intranet café" look moves to its BobNet site. New: step 2j, small local language models as creature brains (untested idea).
- Projects 3, 4 and 5: moved to the separate NDT project (2026-12-18). Next steps and open questions are in the private repository's README.

### Open questions (not decided)
- Bobiverse: the two missing inputs (seven are named: ambition, ego, fear, curiosity, probe brotherhood, space anomaly, extra-terrestrial encounter), and which personality inputs are fixed at birth and which change over time. Decided 2026-12-09: probes replicate inside their own node (5 SuperMini nodes, one founder each, drift in the fixed-at-birth inputs), so no networks go over ESP-NOW; how many probes fit per node is still to measure. Probes pick a name at birth from a geek-lore list (`data/names.json` in the Bobiverse repo), the one closest to their personality. Factions (and later faction conflicts) and events that shift the probes' inputs are future ideas.
- Whether the gateway only needs to send nodes an end-of-tournament message (for now both the end-of-game and end-of-tournament messages are sent, fuller by default).
- Step 1h: names for the three new nodes and the label of the fifth board (rules are decided, `doc/step1h-options.md`).
- Gateway sound: a "welcome back" clip when a node reboots (not asked yet); the Project 2 clip (`data/sounds/arrival_bob.wav`).
