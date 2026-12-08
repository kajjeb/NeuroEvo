# NeuroEvo

Neuroevolution of small integer neural networks on ESP32, starting from a Tic-Tac-Toe player that learns on the device.

## Projects
Numbered from 0; firmware versions start with this number (see "Firmware versions").

0. **Engine**: the hardware-free library in `lib/NeuroEvo/`, with the Cardputer trainer as its test bench.
1. **Tic-Tac-Toe nodes**: one player per ESP32-S3 SuperMini, a gateway (ESP32-S3 N16R8) that referees and displays the board, talking over ESP-NOW. Weights stay on each node; only small messages go over the air.
2. **Bobiverse probes**: a 9-6-3 network per probe (explore, travel, replicate), with a BobNet gateway feeding some inputs and a website showing the travel.
3. **RT ADR** (automated defect recognition on X-ray radiographs): an offline, portable aid that flags possible defects for a qualified inspector. A small int8 CNN trained on the PC by backpropagation (not neuroevolution), first prototyped on an ESP32-S3 N16R8 with the 2.8" touch screen, then tried on an M5Stack CoreP4X. Separate track.
4. **UT ADR** (ultrasonic testing: PAUT / TFM encoded scans from FMC data): the same CNN approach as project 3, run on reduced inputs (TFM frames or C-scan strips treated as images). Separate track.
5. **3D UT viewer** (PC): shows an encoded UT scan as a transparent "glass" part with every indication in full 3D, like industrial CT does for X-rays. Reads the same scan files as project 4 and builds the same 3D volume, which then feeds both the viewer and the project 4 model. Runs on the PC, not on an ESP32.

Projects 3, 4 and 5 are summarised here at plan level only. The code and data of projects 3 and 4 live in private repositories with no open license; the licence for project 5 is still open (see "Licensing and confidentiality" under projects 3 and 4 below).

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
  lib/GatewaySound/src/ gateway voice clips: WAV reader and clip queue (hardware-free)
  data/sounds/          voice clips built into the gateway firmware
  tools/                helper scripts: hype_voices.sh (announcer clips), launcher_bin.py (M5Launcher file), stall_compare.py (stall-breaker bench)
  doc/                  specs (espnow-protocol.md, gateway-display.md, gateway-espnow.md, player-node.md, gateway-sound.md), ideas-from-related-repos.md, microcontroland-notes.md, steam-deck-setup.md (building on the Steam Deck), repo-move.md (re-cloning after the move out of Tic-tac-toe)
  src/cardputer_ttt/    Cardputer trainer firmware on the library
  src/gateway/          N16R8 gateway firmware (one firmware per board type)
  src/node/             SuperMini player node firmware
  src/fake_node/        stand-in player node for testing the gateway, any ESP32-S3
  src/native/           placeholder program, so `pio run` on the PC builds without ESP32 headers
  test/                 native (PC) tests: test_engine, test_tictactoe, test_reference_match, test_link, test_gateway, test_gateway_link, test_node, test_gateway_sound
  test/mocks/           PC stand-ins for Arduino (incl. ESP, Serial), M5Cardputer and Preferences
  reference/
    TicTacToe_ANN_M5StackV3_learning.ino    the working Cardputer sketch
```

## Status

### Step 0: engine (done)
- [x] Cardputer sketch trains to about 4-10 percent loss against a perfect player and about 87-93 percent expected score against random (simulated; about 1.4 generations/s on the device).
- [x] Engine extracted into `lib/NeuroEvo/` (Tic-Tac-Toe rules and fitness in `lib/TicTacToe/`).
- [x] Native tests pass on the PC: 88 in all after the step f arrival sound (engine 17, Tic-Tac-Toe 12, sketch comparison 3, ESP-NOW link 10, gateway screen 12, gateway and nodes over a simulated link 17, player node 8, gateway sound 9).
- [x] `src/cardputer_ttt/` is bit-identical to the sketch for a given seed.
- [x] Runs on the Cardputer at about 7.4 generations/s in phase 1 (defence) and about 2.5 in phase 2 (the sketch did about 1.4). Screen layout correct with `DISPLAY_ROTATION` 0. Keys: W train/watch, B benchmark, S save, R R reset.
- [x] Champion saved to NVS (namespace `ttt_v4`) at most every 30 s after an improvement and at once on the phase change; a v3 sketch champion is imported on first boot.
- [x] Free RAM at run time (training, before any benchmark): heap 302 KB total, 257 KB free, lowest 251 KB, largest block 208 KB; loop task stack 4.0 KB of 8 KB never used. Logged as `[mem]` on USB serial every 10 s (needs `-DARDUINO_USB_CDC_ON_BOOT=1`, set in platformio.ini).

### Tooling and repository (done)
- [x] Own repository [kajjeb/NeuroEvo](https://github.com/kajjeb/NeuroEvo) since 2026-12-05, moved out of the `NeuroEvo/` subfolder of kajjeb/Tic-tac-toe with its history. Re-clone steps in `doc/repo-move.md`.
- [x] Steam Deck as a second dev machine: Distrobox Ubuntu box with VS Code, PlatformIO and Claude desktop. Guide in `doc/steam-deck-setup.md`; checks T1 to T8 passed on 2026-12-05 (native tests, both builds, flash and serial monitor of the Cardputer, git, Claude folder access).

### Project 1: Tic-Tac-Toe nodes and gateway
Steps follow [`Artificial Neural Network/ESP32-S3/README.md`](https://github.com/kajjeb/Tic-tac-toe/blob/main/Artificial%20Neural%20Network/ESP32-S3/README.md) in the Tic-tac-toe repo.
- [x] ESP-NOW message spec: `doc/espnow-protocol.md`, code in `lib/TttLink/` (5 message types, sequence numbers and retries, tested over a simulated lossy link). Decided with Karl: nodes found by broadcast at boot; an illegal or missing move loses the game; status reports on a timer; end-of-game notices and the tournament summary on by default (a gateway setting can turn them off). Still to check on the boards: retry timing, channel scan, ESP-NOW after the hourly WiFi upload.
- [ ] a. Gateway display: board and stats on the 2.8" ILI9341 screen with XPT2046 touch (display and touch on separate SPI buses). Written (`src/gateway/`, `lib/GatewayUi/`, `doc/gateway-display.md`) with DEMO and TOUCH stand-in players; not yet checked on the board (rotation and touch pressure still to check; touch is calibrated on the device).
- [x] b. Gateway ESP-NOW: receive moves, reply with next turn and result (`lib/TttGateway/`, `src/gateway/`, `doc/gateway-espnow.md`): discovery by broadcast, tournaments at the hourly TICK, refereeing, fuller end-of-game and end-of-tournament messages, a headless build, stand-in players and a `fake_node` firmware. Checked on the boards 2026-12-07 on the Cardputer (`gateway_cardputer`) with the two SuperMini nodes; the N16R8 gateway is still to be tried.
- [x] c. Two SuperMini player nodes running the NeuroEvo library (`lib/TttNode/`, `src/node/`, `doc/player-node.md`): each node trains its own network with the same curriculum as the Cardputer trainer, saves its champion in flash and plays it in tournaments. Checked on the boards 2026-12-07: both nodes reached phase 2 at about 2.5 generations/s on one core, 175 KB heap free.
- [x] d. Node ESP-NOW: send moves to the gateway (sequence numbers and retries). Checked on the boards 2026-12-07 with the Cardputer as gateway (`gateway_cardputer`): both nodes found it by channel scan, a 20-game tournament ran with no refused moves and no forfeits. All 20 games were draws, and the same two games repeated, because both networks play the same move in the same position. Since then each node plays its second-best move 20 percent of the time (`vary` on serial, Karl's choice), so games differ: the next 20-game tournament ended 2-2 with 16 draws.
- [ ] e. Nodes keep learning between games: in progress in [PR 32](https://github.com/kajjeb/NeuroEvo/pull/32) (open, not merged). Karl's choice: each node learns its rival's habits from the moves it sees and adds a rival score to its fitness (node 1.5.0, `learn on|off`). Tournaments run for the 15-minute limit (gateway 1.6.4), and automatic champion saves happen at most every 15 minutes to spare the flash. In the PC simulation, learning is not reliably better yet.
- [x] f (first part). Arrival announcement (`lib/GatewaySound/`, `src/gateway/Sound.h`, `doc/gateway-sound.md`): a voice clip plays when a new node joins, on a MAX98357A I2S amplifier (or the Cardputer's speaker). Checked on the Cardputer 2026-12-08 (`a`, boot and node joins). Clip: the stadium announcer, "Ladies and gentlemen! A legendary Champion has entered the arena!" (gateway 1.6.3, public-domain Piper voice `en_US-ljspeech-high`, made with `tools/hype_voices.sh`). Serial `r` restarts the gateway (1.6.1). Still to try: the N16R8 with the MAX98357A and a speaker, when the parts arrive.
- [ ] f. Retro-style gateway display and hourly journal-style reports (planned: each node sends a post-tournament report; the winner's becomes a post-match interview). Ideas: prewritten sentences picked by the results (as in microcontroland) and a mood score that rises with win streaks (as in M5PORKCHOP).
- [ ] g. Results site, **Tic Tac Toe Stadium**: GitHub only, no server (Karl's choice; options compared in `doc/results-site-options.md`). Separate public repo [kajjeb/Tic-tac-toe-stadium](https://github.com/kajjeb/Tic-tac-toe-stadium), live at https://kajjeb.github.io/Tic-tac-toe-stadium/; its first version is up. English first, French added as we go. Still to do: the GitHub Action that keeps the index and RSS feed current, the French text, and the gateway upload (one JSON file per tournament). The "intranet café" now belongs to BobNet (project 2), with its own repo and site later.
- [ ] h. More player nodes in a pyramid-style tournament, after step g. The bracket rules are still open.

### Project 2: Bobiverse probes
- [ ] 9-6-3 probe network and simulator (two inputs still to be chosen). Roadmap in the Von-Neumann-probe-Bobiverse- repo; the bobiverse-map fork is a possible BobNet site base.

### Projects 3 and 4: ADR for NDT (shared approach)
ADR = automated defect recognition; NDT = nondestructive testing. Both projects build a portable device that **flags zones for a qualified inspector, who makes the final call**. It never replaces the inspector. A missed defect costs far more than a false call, so the model is tuned for high sensitivity and results are shown as "look here" hints with a confidence, not as a pass/fail verdict.

**Approach.** Neuroevolution suits tasks with only a reward; with labelled images, backpropagation wins. So:
1. **Train on the PC** ("Eli", AMD Radeon RX 9070 XT 16 GB): PyTorch on ROCm (AMD's counterpart of CUDA; smoothest on Linux). Colab or Kaggle are the free fallback.
2. **Model:** fine-tune a small pretrained CNN (convolutional neural network, e.g. MobileNet) first. Later train or distill a smaller one for the edge (distillation: a big PC model teaches a small device model, which needs fewer real labels).
3. **Shrink:** quantise to int8, a few hundred KB.
4. **Deploy:** ESP32-S3 N16R8 with Espressif's ESP-DL or TFLite Micro, both official libraries (no hand-written assembly). Later the CoreP4X, then possibly a Pi 5 with an AI HAT.
5. **No training on the device.** Backpropagation on a microcontroller is not practical; the device only runs the model.

**How much data.**
- **Count flaws, not files or frames.** Split training and test sets **by weld or part**, never by frame, so the test never sees a neighbour of a training image.
- **Proof (test set):** the 29/29 rule from MIL-HDBK-1823A: finding 29 of 29 flaws of one type and size range shows 90 % probability of detection with 95 % confidence (90/95 POD). By the "rule of three", 0 misses in n flaws means the miss rate is probably under 3/n. Aim for at least 30 flaws per type and size range held out of training, plus a few hundred clean areas to count false calls. A level 3 inspector confirms the test set.
- **Training (rough guide):**

| Approach | Flaws per class |
| --- | --- |
| Pretrained model, accept/reject | 100-300 |
| Detection with boxes, few types | 300-1,000 |
| Small CNN from scratch | 1,000+ |
| Robust across sites, probes and operators | several thousand |

- **Stretchers:** augmentation (shift, flip, gain, noise) gives 5-10x. Simulation (CIVA, k-Wave) and known-flaw test pieces fill in rare types. Validate on real flaws only.
- **Shortcut check:** heatmaps (e.g. Grad-CAM) confirm the model looks at the indication, not at film IDs or technique artefacts.

**Boards.**
| Phase | Board | Why |
| --- | --- | --- |
| Prototype | ESP32-S3 N16R8 with the 2.8" ILI9341 + XPT2046 touch screen (the gateway hardware) | Already wired; 8 MB PSRAM and 16 MB flash fit a small int8 CNN; ESP-DL and TFLite Micro both support the S3 |
| Next | M5Stack CoreP4X (ESP32-P4X, 2 x 400 MHz RISC-V, 32 MB PSRAM, 16 MB flash, 2.64" 480x480 touch screen, Ethernet, microSD) | Faster for ESP-DL, room for bigger images and models, sharper screen. No radio unless the Stamp-AddOn C6 is fitted, which suits an offline device |
| Possible later | Raspberry Pi 5 + AI HAT+ (Hailo) + 7" Touch Display 2 in a SmartiPi Touch Pro 3 case | Only if the ESP32 boards fall short on image size or accuracy. Trade-off: full Linux is much harder to lock down offline. Details in `doc/ideas-from-related-repos.md` |

Keep the model and the pre-processing board-independent (as `lib/NeuroEvo/` is), so moving from the S3 to the P4 means a new firmware folder, not new model code.

**Offline is not secure.** The device must also protect the files it holds: flash encryption, secure boot, disabled JTAG/USB debug, and no WiFi or Bluetooth started. These burn one-way eFuses, so they are tried on a spare board first and only at the end of a phase.

**Licensing and confidentiality.** Projects 3 and 4 use permissive libraries only (MIT, BSD, Apache-2.0): no GPL, LGPL or AGPL. So the firmware uses ESP-IDF rather than the Arduino core, and Ultralytics YOLO is out. NDT data stays confidential and never goes in a public repository: names, contracts and identifying metadata (file headers, burned-in text) are stripped.

**Suggested order across both projects**
1. PyTorch on ROCm working on the PC.
2. RT prototype (project 3): accept/reject, tested with 29/29.
3. FMC reader, TFM rebuild and data exploration (project 4).
4. UT model on the PC.
5. Quantise and deploy to the S3 N16R8.

### Project 3: RT ADR (X-ray radiographs)
**Data per image:** full bit-depth raw (DICONDE, or 16-bit TIFF), never JPEG. Also pixel size, technique (kV, SFD, single or double wall), material and thickness, IQI result (image quality indicator) and the acceptance code.

**Labels, in rising quality:** accept/reject per image (weak supervision), then boxes with indication types (porosity, lack of fusion, crack...), then outlines. Include clean and borderline-acceptable images.

**Reference:** a CINDE conference talk described about 100 X-rays with only accept/reject reports giving 0 misses and 1 false call. Plausible with a pretrained model, but statistically weak; repeating it on our own data is the first milestone.

**Steps**
- [ ] a. Feasibility and first goal: fine-tune a pretrained CNN for accept/reject on one weld type, then test with 29/29. Still open: defect classes, amount of labelled data, required accuracy. Borrow from Karl's [ESP32-RT-ANN-ndt-evaluation](https://github.com/kajjeb/ESP32-RT-ANN-ndt-evaluation) and the papers in `doc/ideas-from-related-repos.md`.
- [ ] b. PC pipeline: dataset preparation, training, int8 quantisation and export, with a native test that the device code gives the same output as the PC model for a few fixed images.
- [ ] c. Comparison, NeuroEvo vs CNN: on the same images and the same train/test split, evolve a small int8 network with `lib/NeuroEvo/` (on downscaled image patches or simple extracted features, since a fully connected net cannot take whole images) and set it against the CNN. Compare missed defects (the key number), false calls, overall accuracy, model size, training time and time per image on the S3. PC first, then the board. The CNN stays the main route unless the numbers say otherwise.
- [ ] d. S3 N16R8 prototype: load an image (route to decide: microSD on the screen module or USB serial), run the model, show the image, the flagged zones and the confidence on the 2.8" screen; touch to step through files. Measure time per image and PSRAM use on the board.
- [ ] e. Security on a spare S3: flash encryption, secure boot, debug ports off; check the device still updates the way we plan.
- [ ] f. CoreP4X: port the firmware, compare speed and accuracy with the S3, and decide which board the portable device uses.
- [ ] g. (Possible) Raspberry Pi 5 with an AI HAT+: only if steps a to f show the ESP32 boards are too small. Reuses the step b PC pipeline; needs its own offline hardening plan.

### Project 4: UT ADR (PAUT / TFM encoded scans)
PAUT = phased-array ultrasonic testing; FMC = full matrix capture (every transmit-receive A-scan); TFM = total focusing method (the image rebuilt from FMC).

**Data needed:**
- Raw instrument files (.nde, which is HDF5-based and easy in Python; .opd; Zetec or Eddyfi files through export). Ideally FMC, otherwise TFM frames.
- Setup: probe (pitch, frequency, elements), wedge, velocity, TFM mode (TT, TT-T...), grid, gain, part geometry and thickness.
- Encoder position per frame, to build the 3D volume and the C-scan and B-scan views.
- Calibration scans (side-drilled holes, notches).
- Labels per indication: encoder start and stop, depth, height, amplitude, type and verdict.
- Variety across probes, operators, parts and couplant.

**On the device:** a raw FMC volume is far too big for an ESP32, so the device runs on reduced inputs (TFM frames or C-scan strips) treated as images. The same CNN approach as project 3 carries over.

**Steps**
- [ ] a. Data: settle the data terms, then gather raw files with setup and labels as above.
- [ ] b. FMC reader, TFM rebuild and data exploration on the PC.
- [ ] c. UT/TFM model on the PC (same pipeline as project 3 step b).
- [ ] d. Quantise and deploy to the S3 N16R8, then follow project 3's board path.

### Project 5: 3D viewer for encoded UT scans (PC)
**Goal:** show the part as transparent "glass", with every indication in full 3D. Commercial UT software has 3D views, but each is tied to its own file format and fixed geometries. The same 3D volume feeds this viewer and the project 4 model.

**How**
1. Read the file: `.nde` (HDF5) opens with `h5py` in Python; other formats through export.
2. Stack the encoded TFM frames by encoder position into a NumPy 3D amplitude grid (a voxel volume).
3. Correct the geometry: wedge offset, skew and bevel. Flat plate first; curved parts and nozzles later.
4. Render: volume rendering with low amplitudes transparent; isosurfaces at a threshold such as -6 dB; the part's CAD model (STL) drawn as glass. Tools, all free: PyVista/VTK for a custom viewer, or ParaView / 3D Slicer with no code.
5. Extras: click-to-size an indication, web or 3D PDF export, overlay of the zones the project 4 model flags.

**Instrument on hand:** a phased-array flaw detector with TFM and an encoder. To check: that it (or its PC software) can save or export `.nde`, and whether it can save raw FMC or only TFM frames. TFM frames are enough for a first viewer.

**Platforms**
| Platform | Role |
| --- | --- |
| PC ("Eli", RX 9070 XT) | Main platform: reading files, building the volume, 3D rendering, model training. Volumes of hundreds of MB to GB need PC RAM and a GPU |
| Laptop or tablet in the field | Same Python viewer, or a web viewer (three.js / vtk.js) |
| Raspberry Pi 5 (+ Touch Display 2) | Possible light viewer of pre-reduced volumes or isosurfaces, and display of the AI flags; limited GPU |
| ESP32-S3 / P4 | Not for 3D (too little RAM). Can show 2D C-scan or B-scan strips or the flags on the LCD, run the small edge model, or act as an encoder interface or remote display |

**Steps**
- [ ] a. First experiment: encoded TFM scan of a block with known flaws (side-drilled holes, notches, a weld sample), saved as `.nde`, built into a volume and viewed in 3D. Check that the flaw positions match. This also becomes the first labelled UT data for project 4.
- [ ] b. `.nde` reader and volume builder (flat plate, with wedge offset, skew and bevel).
- [ ] c. Viewer: volume rendering, isosurfaces, STL part as glass (PyVista/VTK; ParaView or 3D Slicer to try first with no code).
- [ ] d. Extras: click-to-size, web or 3D PDF export, overlay of the project 4 flags; then curved parts and nozzles.

## Ideas and references
`doc/ideas-from-related-repos.md` maps Karl's related GitHub repos, forks and saved bookmarks to each step, with what to borrow. Highlights:
- **microcontroland** is the closest existing model: an N16R8 gateway and S3 nodes over ESP-NOW, an hourly TICK, small networks on each node, and a nightly newspaper the gateway publishes to GitHub Pages.
- **ESP-NOW** (steps b, d): encrypted unicast and chunked transfers with CRC32 and ACK, from M5PORKCHOP's PigSync.
- **Gateway display** (step a): androidcrypto's dev board guide uses the same pins; keep its potentiometer and DHT11 jumpers off GPIO 1 and 2.
- These are ideas only. Each is decided when its step starts.

## Firmware versions
Each firmware has a version `<project>.<step>.<n>`, set by `FW_VERSION` at the top of its `main.cpp`, printed on serial at boot (`[boot] ...`) and shown on its screen.
- **project**: the number used in this README. 0 = engine (step 0) and the Cardputer trainer, 1 = Tic-Tac-Toe, 2 = Bobiverse, 3 = RT ADR, 4 = UT ADR, 5 = 3D UT viewer (a PC program, so its version is the program's, not a firmware's).
- **step**: the step letter as a number, a = 1, b = 2 ... h = 8. So the gateway display (step a) is 1.1.n, gateway ESP-NOW (step b) 1.2.n, the nodes (step c) 1.3.n. The engine has no lettered steps, so the trainer is 0.0.n.
- **n**: starts at 0 and goes up by one with each merged change to that firmware. When a firmware moves on to a new step, its step number changes and n starts again at 0.

| Firmware | Folder | Version now |
| --- | --- | --- |
| Cardputer trainer | `src/cardputer_ttt/` | 0.0.3 |
| Gateway | `src/gateway/` | 1.6.3 |
| Player node | `src/node/` | 1.3.0 |
| Fake node (test tool) | `src/fake_node/` | 1.2.0 |

Branch names use the same numbers: `step0-<topic>` for the engine, `step1a-<topic>` to `step1h-<topic>` for Tic-Tac-Toe, `step2-<topic>` for Bobiverse, `step3-<topic>` for RT ADR, `step4-<topic>` for UT ADR, `step5-<topic>` for the 3D UT viewer, and `misc-<topic>` for anything else. Branches made before 2026-12-06 counted from 1 (for example `step1-dual-core` was engine work) and keep their names; so does `step4-ndt-plan` (PR 9), which was RT work under the old numbering.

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
Updated 2026-12-08 (evening). Steps b, c and d work on the boards (Cardputer as gateway, nodes Vegeta and Goku); the arrival announcement plays on the Cardputer. Step 1e is in review (PR 32) and the step 1g site is live.

### Now: step 1e, nodes keep learning between games ([PR 32](https://github.com/kajjeb/NeuroEvo/pull/32), open)
Karl chose: nodes learn their rival's habits. Written and tested on the PC (100 native tests); not yet built with `pio` or flashed.
- [ ] Run `pio test -e native` and build `node`, `gateway_cardputer` and `cardputer_ttt`.
- [ ] Flash node 1.5.0 on Vegeta and Goku and gateway 1.6.4 on the Cardputer; `learn off` on Goku; compare over several 15-minute tournaments.
- [ ] Look into why learning is not reliably better in the PC simulation yet (likely cause: with `vary 20`, a node's own second-choice moves decide most games, and the fitness never scores them).
- [ ] Later: train on both cores on the SuperMini (measure first, since the WiFi task shares the second core).

### Step 1g: Tic Tac Toe Stadium site
GitHub only, no server: the gateway writes one JSON file per tournament to the [Tic-tac-toe-stadium](https://github.com/kajjeb/Tic-tac-toe-stadium) repo and GitHub Pages shows it (https://kajjeb.github.io/Tic-tac-toe-stadium/). Options and the recommendation: `doc/results-site-options.md`. First version of the site is up.
- [ ] GitHub Action that keeps the index and the RSS feed current.
- [ ] French text (English first, French added as we go).
- [ ] Gateway upload: one JSON file per tournament, with a token limited to the site repo.

### Waiting for parts (N16R8 boards, 2.8" screen, MAX98357A, speakers: ordered, not yet received)
- [ ] 1a on the N16R8: flash `gateway`, check the boot log (16 MB flash, 8 MB PSRAM), touch calibration and pressure threshold. Open: screen rotation 1 or 3 (`doc/gateway-display.md`, "Guesses to check on the board").
- [ ] 1b on the N16R8: the radio test with the real gateway and both nodes (checklist in `doc/gateway-espnow.md`): retry timing, channel scan, round trip time.
- [ ] 1f sound on the N16R8: MAX98357A on GPIO 4/5/6 with the 2 W or 3 W speaker (`doc/gateway-sound.md`).
- [ ] Fill in the N16R8 rows in `doc/hardware.md` ("How to identify a board").

### Later in project 1
- [ ] 1f: retro-style gateway display and hourly journal-style reports: each node sends a post-tournament report, the winner's becomes a journal entry with bravado (new message type, protocol v2, several packets).
- [ ] 1h: more player nodes in a pyramid-style tournament (after 1g).
- [ ] Check ESP-NOW after the hourly WiFi upload (the gateway joins the router, so ESP-NOW moves to the router's channel).

### Projects 2 to 5
- Project 2, Bobiverse: starts after project 1. First the environment simulator, then the 9-6-3 network. The "intranet café" site moves here: BobNet gets its own repo and site later.
- Projects 3 and 4, ADR: first get PyTorch on ROCm working on the PC, then the RT accept/reject prototype (project 3 step a). Project 4 starts with the FMC reader once data terms are settled. Project 5 can start any time with its first experiment (an encoded TFM scan of a known-flaw block, viewed in 3D), which also gives project 4 its first labelled data. See the open questions below.

### Open questions (not decided)
- Bobiverse: the two missing inputs (seven are named: ambition, ego, fear, curiosity, probe brotherhood, space anomaly, extra-terrestrial encounter), and which personality inputs are fixed at birth and which change over time.
- Whether the gateway only needs to send nodes an end-of-tournament message (for now both the end-of-game and end-of-tournament messages are sent, fuller by default).
- Projects 3 and 4: defect classes, amount of labelled data, required accuracy, and the project 4 data terms.
- Project 5: its licence (public or private), and whether the instrument can export `.nde` and save raw FMC.
- Step 1a: screen rotation 1 or 3 on the N16R8.
- Step 1h: the bracket rules of the pyramid-style tournament with more player nodes.
- Gateway sound: a "welcome back" clip when a node reboots (not asked yet); the Project 2 clip (`data/sounds/arrival_bob.wav`).
