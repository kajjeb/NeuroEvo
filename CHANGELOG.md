# Changelog

Two parts:
1. **Firmware versions**: one line per version, `version  date  firmware: what changed`. The scheme is in the README under "Firmware versions".
2. **Project history**: every merged pull request, oldest first, so the whole story is in one place. Pull requests that changed a firmware also have a version line above.

Dates are the owner's local date (Eastern time). Tags in the history: `[sketch]` the original Arduino sketches, `[trainer]` the Cardputer trainer firmware, `[gateway]` the gateway firmware, `[node]` the player node firmware, `[engine]` the library and tests, `[docs]` documentation and tooling only.

## Firmware versions

### 0: engine and Cardputer trainer (`src/cardputer_ttt`)
- 0.0.0  2026-12-06  cardputer_ttt: first numbered version. Library engine, two-core training (C key), -O2 build, champion saved at once on the phase change, timing keys T and D. Version shown in the screen header and on serial at boot.
- 0.0.1  2026-12-06  cardputer_ttt: M5Cardputer library at 1.1.1 or newer (finds the Cardputer ADV keyboard), and each build also writes `launcher/NeuroEvo-TTT-<version>.bin` for installing from M5Launcher's SD menu (NeuroEvo #16). Game and training unchanged.
- 0.0.2  2026-12-07  cardputer_ttt: battery level after the version in the screen header (`BAT 87%`, read every 10 s), also on serial at boot and in each `[mem]` line. Header shortened to `TRAIN PH1 DEFENCE` so it fits. Game and training unchanged.
- 0.0.3  2026-12-07  cardputer_ttt: stall-breakers. `M` cycles the stall mode off / A (bigger mutation steps once the stall reaches 10000) / B (restart the other parents around the champion), kept in flash; A is the default (fastest stall-breaker in the PC tests) and shown as `[A*]` on the STALL line. Stall snapshot: kept on its own the first time phase 2 stalls for 10000 generations, or with `K`; `L L` trains on from it. `X` prints the champion and the snapshot as NEVO text lines on serial. Autosave now only writes a champion better than the one in flash. Until the stall reaches 10000, training is unchanged; the saved champion loads as before.
- 0.0.4  2026-12-08  cardputer_ttt: automatic champion saves at most every 15 minutes (was 30 s), to spare the flash. Keys and training unchanged.
- 0.0.5  2026-12-10  cardputer_ttt: rebuilt with the faster scoring library; scores and behaviour unchanged (vary 0).

### 1: Tic-Tac-Toe (`src/gateway`, `src/node`, `src/fake_node`)
- 1.1.0  2026-12-06  gateway: first numbered version. Step a: board and score on the ILI9341, XPT2046 touch with 3-tap calibration, DEMO and TOUCH stand-in players. Not yet checked on the board. Version shown under the panel and on serial at boot.
- 1.2.0  2026-12-06  gateway: step b, ESP-NOW. Nodes found by broadcast, tournament every hour (or `t` on serial), each move refereed and acked with the result and next turn, fuller end-of-game and end-of-tournament messages, 3 missed games in a row stop a tournament. New `gateway_headless` build (serial only), stand-in players inside the gateway (`l`), serial commands. The DEMO and TOUCH players of 1.1.0 are replaced by the stand-ins (NEW starts a tournament, MODE adds a stand-in). Not yet checked on the board.
- 1.6.0  2026-12-07  gateway: step f begins. A voice clip plays when a new node joins (not when a node reboots): MAX98357A I2S amplifier on GPIO 4/5/6 on the N16R8, the Cardputer's own speaker in `gateway_cardputer`. Clip built into the firmware from `data/sounds/arrival_ttt.wav` (placeholder fanfare until kajjeb's recording). Serial `a` plays it, `m` mutes. Not yet checked on the board.
- 1.6.1  2026-12-08  gateway: serial `r` restarts the gateway (instead of the Cardputer's small reset button); players are forgotten and join again. Arrival clip checked on the Cardputer (`a` and node joins).
- 1.6.2  2026-12-08  gateway: the arrival clip is now a voice, "A legendary Champion has entered the arena!" (3.3 s), made by kajjeb with the public-domain Piper voice `en_US-ljspeech-high` and an announcer filter; replaces the placeholder fanfare. The sound path was checked on the Cardputer with an earlier clip.
- 1.6.3  2026-12-08  gateway: arrival clip is now the hyped stadium version ("Ladies and gentlemen! A legendary Champion has entered the arena!", 4.4 s, crowd roar), kajjeb's pick from `tools/hype_voices.sh`; same public-domain voice (`en_US-ljspeech-high`).
- 1.7.8  2026-12-14  gateway: HTTPS to GitHub checks the certificate against five pinned root certificates (src/gateway/GithubRoots.h) instead of the built-in bundle, which failed at once on the board (TLS error 1).
- 1.7.9  2026-12-16  gateway: step f, winner's interview. The site file's `reports` now carries each player's tournament-win streak and, for the tournament winner, a short interview in English and French (boastful, calm or humble by streak and margin; sentences written in advance, picked by the facts). Streaks are kept in RAM, so a reboot starts them again. Not built on the board yet.
- 1.7.11  2026-12-16  gateway: moods retuned after the first live tournament (209 wins, 594 draws, 197 losses gave a mood of only +2): the margin is now measured on decisive games (not draws) times 6, capped at +40; boastful from 15, humble at -5 or less; unknown mood is 5. Same file format.
- 1.7.10  2026-12-16  gateway: job C, moods. Each player gets a mood score (-100 to +100) after every finished tournament, faded by half from the last one and pushed by the win margin and the tournament streak (`ttjournal::Moods`, idea from M5PORKCHOP). The site file's `reports[].mood` is now a number (it was `null`), and the winner's interview tone comes from it: boastful at 15 or more, humble at -5 or less, calm between. Moods are kept in RAM, so a reboot starts them at 0. Not built on the board yet.
- 1.7.12  2026-12-16  gateway: interview sentences grow to 8 openers and 8 closers per mood (English and French), in geek-lore voices with a few short well-known one-liners as homage. Facts line, mood model and file format unchanged.
- 1.8.0  2026-12-16  gateway: step 1h, the gateway logic handles 2 to 5 nodes (`Settings::maxPlayers`, default 5). With two nodes the old setup stays (one match of `games` games, no playoffs). With three or more the gateway enters "Tournament of Power" mode by itself: prelims in rounds (one player rests each round, `gamesPerMatch` games a match, default 100, win 2 / draw 1), then a single-elimination playoff bracket from the prelim ranking (`gamesPerPlayoffMatch`, default 500); a silent node is withdrawn and the tournament goes on; nodes off court keep training. Time limit 15 to 20 minutes. Serial log shows the rounds, matches and places; the site file is not written in that mode and the screen is not changed (next PR). Flashed on BAD4 on 2026-12-16 and run with 2 nodes only; Tournament of Power not yet on boards (`doc/step1h-options.md`).
- 1.8.1  2026-12-16  gateway: the site file for a Tournament of Power (`lib/TournamentReport/src/PowerReport.h`, format 1 with added fields: `kind` bracket, all players, `matches`, places, points, per-player mood and streak, the champion's interview) is built and uploaded like the two-player one. Two-player tournaments are unchanged. The screen still shows one match. Flashed on BAD4 on 2026-12-16: 2-player tournament of 1000 games clean, upload HTTP 201, 0 send errors.
- 1.9.0  2026-12-17  gateway: step 1h traffic test. `Settings::parallelMatches` (serial `q`, off at boot): in a prelim round with two pairs (4 or 5 players) both matches run at once, each on its own lane (own game, own referee, own move list); playoffs and rounds with one pair stay one game at a time; a lane that loses a player does not stop the other. New `Traffic` counters (sends, repeats, move requests, forfeits, refused replies, most games at once, games per second) printed as a `[traffic]` line after each Tournament of Power. The site file attributes games to their match by player pair. Not yet flashed.
- 1.9.1  2026-12-23  gateway: screen fixes after the first test on the 2.8 inch screen: the node and channel footer fits the panel, the buttons are labelled by what they do (START, +BOT), and tournaments with stand-in players are not uploaded to the site.
- 1.9.2  2026-12-27  gateway: the site upload works with GitHub's new certificate chain again: the Let's Encrypt roots (ISRG Root X1 and X2) are added to the pinned ones. Uploads had failed since the evening of 2026-12-25 (TLS error -9984).
- 1.9.4  2026-12-28  gateway: removed a WiFi debug line that did not belong in public code. Nothing else changes; not flashed yet.
- 1.9.3  2026-12-28  gateway: retro arcade screen (steps 1f and 1h): fighters with point bars, standings for up to five players, the playoff bracket and a champion screen. Tournaments now run at full speed with the screen on; a tap on the board slows play for a minute.
- 1.8.4  2026-12-16  gateway: the site file shows each node's firmware and second-choice percent (read from the node's status report). ESP-NOW protocol version 2: nodes and gateway must be flashed together. Flashed 2026-12-16 with nodes 1.5.6; the site's Firmware column is filled.
- 1.8.3  2026-12-16  gateway: wipe all nodes. Serial `W` twice within 10 s (or holding the BOOT button, GPIO 0, for 5 s) sends every node a wipe order (ModeCommand mode 2 with a key; retried and acknowledged like any command). Refused during a tournament. Log lines `[wipe]` show each node's answer. `GW_WIPE_BUTTON_PIN` (-1 = off) and `GW_WIPE_HOLD_MS` in `Config.h`. Verified on the boards 2026-12-16 (serial `W` twice and the BOOT hold).
- 1.8.5  2026-12-16  gateway: nickname table gets the fifth SuperMini, 6324 Geza. Nodes need no reflash. Flashed on BAD4 2026-12-16; ran the first full 5-node Tournament of Power (3000 games in 8 min 28 s, 0 refused, 0 dropped, upload HTTP 201).
- 1.8.2  2026-12-16  gateway: boards in the nickname table (1B88 Ibby, 1024 Loza, E170 Eseven, 1434 Laea, 6374 Geta, C2E8 Czeb) show under their nickname on the screen, in the journal and on the site, whatever name the node sends. Other boards keep their own name. Nodes need no reflash. Live on the boards since 2026-12-16.
- 1.7.7  2026-12-14  gateway: after the WiFi join, prints the board's IP, router, DNS server and whether pool.ntp.org and api.github.com resolve; waits 20 s for NTP and tries three time servers.
- 1.7.6  2026-12-14  gateway: an upload that fails before any HTTP answer prints the TLS error, a DNS check and a plain TCP check on port 443.
- 1.7.5  2026-12-14  gateway: `Secrets.h` can also hold `GW_WIFI_PASS` and `GW_GITHUB_TOKEN`, so nothing has to be typed on serial.
- 1.7.4  2026-12-14  gateway: the WiFi name can be built in through an uncommitted `src/gateway/Secrets.h` (`#define GW_WIFI_SSID "..."`); then `:wifi <password>` takes only the password.
- 1.7.3  2026-12-14  gateway: a failed join prints the bytes of the saved WiFi name and of similar names seen (to find hidden or odd characters).
- 1.7.2  2026-12-14  gateway: a failed WiFi join also prints the router's reason code, and the network scan now runs after the join is stopped (it returned -2 before).
- 1.7.1  2026-12-14  gateway: a failed WiFi join now lists the networks the board can see and says whether the name is among them; `:wifi "Name With Spaces" password` accepts quotes. (First board run: join failed with status 6.)
- 1.7.0  2026-12-11  gateway: step g begins. After each tournament the gateway joins the router and sends one result file (JSON, first 20 games move by move plus standings and a short story) to the site repo through the GitHub Contents API, then returns to the ESP-NOW channel. WiFi name, password and token are set over serial (`:wifi`, `:token`, `:net`); `u` retries. New lib/TournamentReport with PC tests. Not yet checked on the board.
- 1.6.9  2026-12-14  gateway: paced sends: packets wait in a 16-slot queue and go on the air one at a time, the next after the radio's send callback for the last one (or after 20 ms if the callback is late). The stress test was never refused this way (18.5 million sends). `p` turns pacing off and on for a comparison (on at boot); a second `[radio] pacing` line shows waiting, peak, late, refused and dropped packets.
- 1.6.8  2026-12-11  gateway: hunts the cause of the refused sends ("out of memory"). Counts every send the radio accepts and every send callback (in flight = waiting inside the radio), and logs internal RAM (free, lowest, largest block) in `s`, after each tournament and when sends start being refused. A streak of refused sends is acted on at once (`RadioWatch`): wait 1 s, then restart ESP-NOW only, then the whole WiFi driver 2 s later, then the board 2 s after that, and the log says which cure worked (esp-idf issue 18682 reports the same wedge on the S3). Nodes unchanged.
- 1.6.7  2026-12-11  gateway: a tournament that stops with 10 or more refused sends restarts the gateway at once (the overnight stall of 2026-12-11), instead of waiting for a second stopped tournament.
- 1.6.6  2026-12-10  gateway: the `g` key is gone; every tournament plays 1000 games or 15 minutes (a stray `g` press had turned the overnight swap test into 6-game tournaments).
- 1.6.5  2026-12-10  gateway: counts ESP-NOW send errors (shown in `s`), logs a radio check after a stopped tournament and restarts itself after 2 stopped tournaments in a row (guard against a radio stall, step 1e overnight test).
- 1.6.4  2026-12-08  gateway: tournaments play for the 15-minute limit by default (games cap 1000), so the step e nodes see many games; `g` cycles 6, 20, 100, 1000.
- 1.2.3  2026-12-14  espnow_stress: the `[wedge] no send callback` line no longer fires falsely ("4294967295 ms with 0 in flight"): a callback landing between two reads made the time go negative; values are now read once and compared signed. Seen in the 12-11 overnight paced run on the N16R8 (18.5 million sends, no real stall).
- 1.2.2  2026-12-11  espnow_stress: `paced` fixed: in 1.2.1 a late callback was written off and, after 36 of them, paced quietly became fast; now late callbacks are waited for, with at most 4 packets waiting. New `[wedge] no send callback` line when packets wait 1 s with no callback. `h` prints the help without "unknown command"; new env `espnow_stress_n16r8` builds the test like the gateway (PSRAM on) for an N16R8 sender.
- 1.2.1  2026-12-11  espnow_stress: commands work when pasted (terminal escape codes skipped, CR or LF ends a line, upper case accepted); an unknown command is echoed before the help. In 1.2.0 every typed or pasted command on the boards only printed the help.
- 1.2.0  2026-12-11  espnow_stress: first version. ESP-NOW stress test for two spare boards (channel 6): `fast`, `gap <ms>` and `paced` runs count sends until a wedge, log rate, refusals, callbacks, RAM, then try the cure ladder (doc/espnow-stress.md).
- 1.2.0  2026-12-06  fake_node: first version. Stand-in player node for any ESP32-S3: scans channels for the gateway, heuristic or random moves, status every 30 s.
- 1.3.0  2026-12-06  node: first version, steps c and d. SuperMini player node: trains its own network (same curriculum as the Cardputer trainer, stall-breaker A, one core), champion in flash (`ttt_node`), finds the gateway by channel scan, status every 30 s, plays the champion in tournaments, varied play (20 percent of moves are the second choice, `vary` to change), serial commands s, save, name, vary, reset. Checked on the boards 2026-12-07 with the Cardputer gateway (before varied play was added).
- 1.5.6  2026-12-16  node: status report carries the firmware version and `vary` (protocol version 2; flash with gateway 1.8.4).
- 1.5.5  2026-12-16  node: obeys the gateway's full-wipe order: forgets champion, rival model, name, channel and settings, then restarts as a new node. Verified on the boards 2026-12-16.
- 1.5.4  2026-12-14  node: rebuilt with the paced-send code in EspNowRadio (off on nodes); behaviour unchanged.
- 1.5.3  2026-12-11  node: after 2 minutes without a word from the gateway in play mode the node goes back to training and searches again (it used to sit in play mode for ever when the gateway stalled or restarted).
- 1.5.2  2026-12-10  node: trains on two cores, and the gens/s line no longer shows a huge number after `reset` (children scored on both, same results, about 1.7 times faster expected; serial `cores 1|2` to compare).
- 1.5.1  2026-12-10  node: phase 2 scoring about 2.3 times faster (positions are remembered, the attack score skips `vary`); same behaviour, same losses in the simulation.
- 1.5.0  2026-12-08  node: step e. The node works out its opponent's moves from the boards it is sent and keeps a rival model (128 positions, saved once per tournament); phase 2 adds a score against that model to the fitness, and the fitness counts the node's own second-choice moves as it really plays them (cut losses by 7 to 9 points in the PC simulation). `learn on/off` (kept in flash), a `[rival]` line after each tournament, flash writes in `s`. Champion autosave at most every 15 minutes (was 30 s) to spare the flash. Not yet checked on the boards.
- 1.2.4  2026-12-16  fake_node: sends its firmware in the status report (protocol version 2).
- 1.2.3  2026-12-16  fake_node: restarts when the gateway orders a full wipe (it holds nothing to forget); lets the wipe order be tested without touching a real champion.
- 1.2.2  2026-12-14  fake_node: rebuilt with the paced-send code in EspNowRadio (off here); behaviour unchanged.
- 1.2.1  2026-12-08  fake_node: rebuilt with the NodeLink end-of-game callback (step e); behaviour unchanged.

## Project history

### kajjeb/Tic-tac-toe (until 2026-12-05)
The project started here as Arduino sketches; the NeuroEvo code lived in its `NeuroEvo/` subfolder until it moved to this repository.
- 2026-11-30  Tic-tac-toe #1   `[sketch]` See mutations on screen.
- 2026-12-01  Tic-tac-toe #2   `[sketch]` Population array update.
- 2026-12-01  Tic-tac-toe #3   `[sketch]` Save the highest-fitness genome; alternate the starting player to force varied play; telemetry shows starting-player bias.
- 2026-12-01  Tic-tac-toe #4   `[sketch]` V2 built on the Diwa libraries (`ANN with Diwa Librairies/`), V3 added, folder structure.
- 2026-12-03  Tic-tac-toe #5   `[sketch]` Bug fixes: Cardputer sketch V4, and the ESP32-S3 plan (`Artificial Neural Network/ESP32-S3/README.md`: nodes, gateway, steps a to g).
- 2026-12-04  Tic-tac-toe #6   `[sketch]` Training algorithm rework, the "it actually learns" sketch (`TicTacToe_ANN_M5StackV3_learning.ino`): relative input encoding, exact fitness against fixed opponents, stall recovery, headless training, watch mode, benchmark panel; HANDOFF.md.
- 2026-12-04  Tic-tac-toe #7   `[engine]` `[trainer]` NeuroEvo PlatformIO project: engine library (Rng, Genome, Mlp, Evolution, Persistence), TicTacToe library, Cardputer trainer bit-identical to the sketch, 24 native tests.
- 2026-12-04  Tic-tac-toe #8   `[docs]` NeuroEvo README roadmap and status.
- 2026-12-04  Tic-tac-toe #9   `[trainer]` Free-RAM readout on screen and as `[mem]` on USB serial, champion saved at once on the phase change.
- 2026-12-04  Tic-tac-toe #10  `[docs]` Merge of the NeuroEvo branch into main (README, platformio.ini and trainer catch-up).
- 2026-12-04  Tic-tac-toe #11  `[engine]` ESP-NOW message spec (`doc/espnow-protocol.md`) and the TttLink library: 5 message types, sequence numbers, retries, 10 tests.
- 2026-12-04  Tic-tac-toe #12  `[docs]` Native env builds a stub instead of the Cardputer firmware.
- 2026-12-04  Tic-tac-toe #13  `[docs]` Mock ESP and Serial so VS Code shows no false errors.
- 2026-12-04  Tic-tac-toe #14  `[docs]` README refresh.
- 2026-12-04  Tic-tac-toe #15  `[gateway]` Gateway display on the ILI9341 with XPT2046 touch (step a): GatewayUi library, 9 tests, DEMO and TOUCH players, touch calibration in NVS.
- 2026-12-04  Tic-tac-toe #16  `[docs]` Ideas from related repos in README and doc.
- 2026-12-05  Tic-tac-toe #17  `[docs]` Notes on the microcontroland data.
- 2026-12-05  Tic-tac-toe #18  `[docs]` Steam Deck setup guide.
- 2026-12-05  Tic-tac-toe #19  `[docs]` Steam Deck guide port tip fix.
- 2026-12-05  Tic-tac-toe #20  `[docs]` Remove `NeuroEvo/`, now in kajjeb/NeuroEvo.

### kajjeb/NeuroEvo (from 2026-12-05)
- 2026-12-05  NeuroEvo #1  `[docs]` Own repository: paths, docs and re-clone steps (`doc/repo-move.md`), history carried over.
- 2026-12-05  NeuroEvo #2  `[docs]` README status: own repo and Steam Deck setup done.
- 2026-12-05  NeuroEvo #3  `[docs]` Ideas from kajjeb's AI bookmarks.
- 2026-12-05  NeuroEvo #4  `[trainer]` Measure the forward pass (T key) and retry dual-core (D key) on the device; esp-nn judged a poor fit.
- 2026-12-05  NeuroEvo #5  `[engine]` `[trainer]` Train on both ESP32-S3 cores (C key), 2.2x generations per second.
- 2026-12-05  NeuroEvo #6  `[trainer]` Build with -O2 for real (the framework's -Os was winning): about 5 generations/s in phase 2.
- 2026-12-05  NeuroEvo #7  `[engine]` Two-core training skipped on single-core chips; no hand-written assembly recorded as a rule.
- 2026-12-06  NeuroEvo #9  `[docs]` Project 3 NDT plan: S3 N16R8 prototype, then CoreP4X, plus the NeuroEvo vs CNN comparison.
- 2026-12-06  NeuroEvo #10  `[docs]` Firmware version numbering (`FW_VERSION`, this changelog).
- 2026-12-06  NeuroEvo #12  `[docs]` Project 3: Raspberry Pi 5 + AI HAT+ as a possible step after the CoreP4X.
- 2026-12-06  NeuroEvo #13  `[docs]` COMMANDS.md: terminal commands per board.
- 2026-12-06  NeuroEvo #14  `[docs]` Short names and terms explained in comments and `doc/glossary.md`.
- 2026-12-06  NeuroEvo #15  `[docs]` Bilingual note offering NeuroEvo to the microcontroland author.
- 2026-12-06  NeuroEvo #16  `[docs]` M5Launcher: each Cardputer build also writes `launcher/NeuroEvo-TTT-<version>.bin` for the SD card; install steps in COMMANDS.md.
- 2026-12-06  NeuroEvo #17  `[trainer]` cardputer_ttt version 0.0.1 for the PR 16 build changes.
- 2026-12-06  NeuroEvo #11  `[gateway]` Gateway ESP-NOW (step 1b): referee, tournaments, headless build, stand-ins, `fake_node` (gateway 1.2.0, fake_node 1.2.0).
- 2026-12-06  NeuroEvo #19  `[docs]` Short names explained in the gateway radio code.
- 2026-12-07  NeuroEvo #21  `[docs]` Hardware list (`doc/hardware.md`).
- 2026-12-07  NeuroEvo #22  `[docs]` Hardware list: new parts and orders.
- 2026-12-07  NeuroEvo #23  `[trainer]` Battery level in the Cardputer header after the version (cardputer_ttt 0.0.2).
- 2026-12-07  NeuroEvo #24  `[trainer]` Stall-breakers A and B with a stall snapshot; A is the default (cardputer_ttt 0.0.3).
- 2026-12-07  NeuroEvo #25  `[docs]` Hardware list: identified boards (MAC labels) and how to identify one.
- 2026-12-07  NeuroEvo #18  `[node]` Player node on the SuperMini (steps 1c, 1d), varied play; checked on the boards with the Cardputer gateway (node 1.3.0).
- 2026-12-07  NeuroEvo #20  `[gateway]` Voice clip when a new node joins (step 1f begins, gateway 1.6.0).
- 2026-12-07  NeuroEvo #26  `[docs]` COMMANDS.md: flash the Cardputer over USB; M5Launcher no longer used.
- 2026-12-07  NeuroEvo #27  `[gateway]` Serial `r` restarts the gateway (gateway 1.6.1).
- 2026-12-07  NeuroEvo #28  `[gateway]` kajjeb's Champion voice clip, `tools/hype_voices.sh` (gateway 1.6.2).
- 2026-12-07  NeuroEvo #29  `[gateway]` Stadium announcer clip (gateway 1.6.3).
- 2026-12-07  NeuroEvo #30  `[docs]` README "Next steps" section; CHANGELOG lists every merged PR.
- 2026-12-07  NeuroEvo #31  `[docs]` Step 1g: Tic Tac Toe Stadium site options (`doc/results-site-options.md`); GitHub-only site chosen.
- 2026-12-07  NeuroEvo #33  `[docs]` README: next steps with 1e in review, the stadium site and step 1h.
- 2026-12-08  NeuroEvo #34  `[docs]` Project numbering 0-5: 3 RT ADR (X-ray), 4 UT ADR (PAUT / TFM), 5 PC 3D viewer for encoded UT scans; their plans live in the private repo ESP32-RT-ADR-ndt-evaluation.
- 2026-12-08  NeuroEvo #35  `[docs]` Idea for project 2: a tiny LLM on the S3 as an on-board journal writer (learning reference only).
- 2026-12-08  NeuroEvo #36  `[docs]` Project 2 moves to its own repository, Von-Neumann-probe-Bobiverse- (plan, Meshy prompts, star list, site models); NeuroEvo links to it.
- 2026-12-08  NeuroEvo #37  `[docs]` COMMANDS.md: N16R8 gateway BAD4 commands per board; hardware.md row.
- 2026-12-08  NeuroEvo #38  `[docs]` Former forks logged in doc/ideas-from-related-repos.md; doc links point to the original repos.

- 2026-12-08  NeuroEvo #39  `[docs]` README: N16R8 gateway running, step 1e board test, stadium 3D characters, BobNet site, GitHub cleanup.

- 2026-12-08  NeuroEvo #40  `[docs]` Project 2 gets lettered steps a-i (with Bobiverse PR 5); branch names step2a- to step2i-.

- 2026-12-08  NeuroEvo #41  `[docs]` Project 2 answers: BobNet site live, replication inside each node, geek-lore name list (with Bobiverse PR 6).

- 2026-12-09  NeuroEvo #42  `[docs]` Public repos show only the handle kajjeb (with Tic-tac-toe PR 21, Stadium PR 7, Bobiverse PR 10).
- 2026-12-10  `[gateway]` Gateway 1.6.5: send-error count, radio check and self-restart after 2 stopped tournaments; `tools/monitor.sh` logs each board to a fixed folder, `tournament_log.py` reads folders.
- 2026-12-10  `[gateway]` Gateway 1.6.6: `g` key removed, tournaments always play 1000 games or 15 minutes.
- 2026-12-11  `[fix]` Gateway 1.6.7 and node 1.5.3: nodes leave play mode after 2 minutes of silence from the gateway and rejoin; the gateway restarts at once when sends are refused during a stopped tournament (overnight stall, tournament 4).
- 2026-12-11  `[docs]` ESP-NOW stress test firmware `espnow_stress` 1.2.0 (number of sends vs speed), doc/espnow-stress.md.
- 2026-12-11  `[gateway]` Gateway 1.6.8: send callback and in-flight count, internal RAM in the log, `RadioWatch` cure ladder (wait, ESP-NOW restart, WiFi restart, board restart); traffic per mode and slower-tournament and pacing plans in doc/gateway-espnow.md and the README to find where the refused sends come from.
- 2026-12-10  `[node]` Node 1.5.2: two-core training (second Context 59 KB, worker task on core 0, serial `cores 1|2`).
- 2026-12-10  `[node]` Node 1.5.1: faster phase 2 scoring (remembered positions, attack score without `vary`), PC profile and simulation in doc/player-node.md; cardputer_ttt 0.0.5 rebuilt.
- 2026-12-09  NeuroEvo #32  `[node]` Step 1e: nodes scored as they play and learn their rival's habits (node 1.5.0), 1000-game tournaments with a 15-minute limit (gateway 1.6.4), autosaves at most every 15 minutes (cardputer_ttt 0.0.4), PC simulation `rival_sim`, board test steps.
- 2026-12-10  NeuroEvo #43  `[docs]` Step 1e board test results, log file names, tournament_log.py totals.
- 2026-12-11  `[docs]` Tooling: `tools/flash.sh <ID>` (build, flash, reset prompt, monitor with logs) and `tools/boards.sh` board table; `tools/monitor.sh` takes the 4-digit ids, logs in `~/dev/NeuroEvo-logs/<ID>/`. No firmware change, no version bump.
- 2026-12-14  `[gateway]` Gateway 1.6.9: paced ESP-NOW sends (`tttlink::SendPacer`, one packet in flight, `p` key); espnow_stress 1.2.3 false stall alarm fixed (PR 57); node 1.5.4 and fake_node 1.2.2 rebuilt only.
- 2026-12-14  `[docs]` Board 8870 (N16R8 with the screen, on its COM/UART port): new env `gateway_uart` (same firmware, Serial on UART instead of native USB), row in `tools/boards.sh` and `doc/hardware.md`, COMMANDS.md explains which port needs which env. No firmware change, no version bump.
- 2026-12-16  `[gateway]` Step 1f, hardware-free part: `lib/Journal` writes the winner's interview from the tournament facts (EN and FR, 3 tones), `TournamentReport` fills `reports` (gateway 1.7.9), `test/test_journal`. Nodes unchanged: the gateway already knows every game, so no new radio message was needed.
- 2026-12-16  `[gateway]` Job C: `ttjournal::Moods` replaces the streak-and-margin tone rule; `reports[].mood` filled (gateway 1.7.10; retuned in 1.7.11), tests in `test/test_journal`.

Not merged: NeuroEvo #8 (serial training log for long runs; used for the 2-hour stability run, then closed).

- 2026-12-16  `[gateway]` `[node]` Wipe all nodes from the gateway (gateway 1.8.3, node 1.5.5, fake_node 1.2.3): `ModeCommand` mode 2 + key, `HoldButton`, tests in `test_link` and `test_gateway_link`.
- 2026-12-16  `[gateway]` Board nicknames as player names (gateway 1.8.2): `lib/TttGateway/src/Nicknames.h`, test in `test_gateway_link`.
- 2026-12-16  `[gateway]` `[node]` Nodes send their firmware and `vary` in the status report (protocol 2); gateway 1.8.4 writes them to the site file, node 1.5.6 (PR 74).
- 2026-12-16  `[docs]` Step 1h docs brought up to date after the first flash and the bracket drawing (PR 71); board nicknames (PRs 69, 70).
- 2026-12-16  `[docs]` Fifth SuperMini 6324 (Geza) added to the boards table and nickname table, gateway 1.8.5 (PR 76); Geta (6374) flashes on env `node` (PR 77); README note that the ESP-NOW wedge is settled by pacing (PR 75).
- 2026-12-16  `[gateway]` First full 5-node Tournament of Power on the boards (gateway 1.8.5, nodes 1.5.6): 3000 games in 8 min 28 s, places Geta, Geza, Loza, Ibby, Laea, 0 refused, 0 dropped, 0 send errors, upload HTTP 201. Docs update: README, step 1h page, glossary (this PR).
- 2026-12-17  `[gateway]` Step 1h: parallelMatches, two lanes in the gateway logic (gateway 1.9.0): 7 new tests in `test_gateway_tourney`, one in `test_power_report`; stale protocol-version byte fixed in `test_link`.
- 2026-12-18  `[docs]` Projects 3, 4 and 5 (NDT) now run as a separate project; README, hardware list and changelog point to it, plans stay in the private repo (this PR).
- 2026-12-21  `[docs]` Board 1024 (Loza) broken: USB connector torn off; four nodes in use. No firmware change.
- 2026-12-21  `[gateway]` Gateway 1.9.0 flashed on BAD4 and the parallelMatches traffic test run with 4 nodes: 7.3 games/s parallel against 6.3 one at a time, no refused or dropped sends (doc/step1h-options.md).
- 2026-12-23  `[gateway]` `[docs]` Step 1a display test passed on the new N16R8 ADAC (gateway 1.9.1): footer fits, buttons labelled START and +BOT, stand-in games stay off the site; ADAC added to the boards table and COMMANDS.md (this PR).
- 2026-12-24  `[docs]` New ideas added as steps: three engine ideas (step 0), drone formation flight as a later idea, and step 2j (creature brains) for Bobiverse (this PR).
- 2026-12-24  `[docs]` Bobiverse step 2j defined (mood score per probe, journal on BobNet); tiny LLM notes now point to slvDev/esp32-ai, MIT (this PR).
- 2026-12-27  `[gateway]` `[docs]` Step 1f sound works on the N16R8 ADAC (gateway 1.9.1, MAX98357A on the display carrier); carrier wiring added to doc/gateway-sound.md.
- 2026-12-27  `[gateway]` Gateway 1.9.2: add the Let's Encrypt roots so the site upload works again (this PR); not flashed yet.
- 2026-12-28  `[gateway]` Gateway 1.9.3: retro screen with the five-player Tournament of Power layout (this PR).
- 2026-12-28  `[docs]` Project 2 started: step 2a (PC simulator) is in the Bobiverse repository (PR 18 there); glossary terms added here (this PR).
- 2026-12-28  `[docs]` Bobiverse inputs decided: ore and mood are inputs 8 and 9; four personality traits fixed at birth (this PR).
- 2026-12-28  `[docs]` Bobiverse step 2b, PC part (Bobiverse PR 20): glossary term BobBrain (this PR).
- 2026-12-28  `[gateway]` Gateway 1.9.4: removed a WiFi debug line (this PR).
