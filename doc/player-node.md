# Player node (project 1, steps c, d and e)

Firmware `src/node/` (env `node`) for the two ESP32-S3 SuperMini player nodes. Each node trains its own network and plays for it when the gateway runs a tournament. Weights never leave the board.

## How it works

- **Training** (`lib/TttNode/NodeTrainer`): the same engine and two-phase curriculum as the Cardputer trainer: defence against perfect play first, then the score against a random player is added. The champion is saved in flash (NVS namespace `ttt_node`, data version 4) at most every 15 minutes after an improvement (to spare the flash), and at once on the phase change. A rebooted node resumes where it was. Stall-breaker A (bigger mutation steps after 10000 generations without improvement) is on, as in the Cardputer trainer.
- **Link** (`lib/TttLink/NodeLink`, written in step b): at boot the node broadcasts its status, trying channels 1 to 13 until the gateway answers, and remembers the channel that worked. It reports status every 30 s while training.
- **Playing**: the gateway's ModeCommand(play) pauses training; each move request is answered with the champion's move. Taken cells are never picked. ModeCommand(train) resumes training and carries the tournament result.
- **Varied play** (kajjeb's choice, 2026-12-07): a fixed network plays the same move in the same position, so a tournament between two trained nodes repeated the same two games 20 times. Now each move is, with a set chance (20 percent by default, `vary` on serial), the champion's second-ranked move instead of its best. Games differ, at the cost of a slightly weaker player; `vary 0` turns it off.
- **Learning the rival's habits** (step e, kajjeb's choice 2026-12-08): the node works out each opponent move from the boards it is sent (`GameRecorder`) and keeps a rival model: for each position, how often the rival chose each cell (`lib/TicTacToe/Rival.h`). Back in training, phase 2 adds a third exact score, 0..1000, for play against that model (`ttt::rivalScore`): where the model has seen the rival's choices it plays them, as often as seen; elsewhere it plays perfectly. So defence still weighs about 10 times more, and only the rival's real mistakes pay off. The model is saved (key `rival`, about 1.4 KB) once per tournament, when it ends. No message changed: the boards already carry everything.
- **Scored as played** (step e, kajjeb's go 2026-12-08): in phase 2 the fitness also counts the moves the node plays as its second choice (its `vary` share), exactly as `pick()` chooses them (`ttt::Context::vary`). The network learns to keep its second choices safe too. Phase 1 (defence first) still scores the best moves only. The status report and `s` still show best-move scores, so they compare with earlier versions, but the fitness in the `[train]` line is lower in phase 2 (losses from second choices count).
- **Answering while training**: the radio is checked between two fitness evaluations (a few ms apart), not only between generations, so a move request or the switch to play never waits for a whole generation.

## Choices made (say if any should change)

- **Two cores** for training since node 1.5.2, the same scheme as the Cardputer trainer: both cores score the children of a generation from a shared counter (a worker task on core 0 with its own 59 KB Context; the loop core also serves the radio between children). The results are the same as on one core (a test checks it), only faster. Core 0 also runs the WiFi task, which preempts the worker, so the real gain is measured on the board with `cores 1` and `cores 2`. One small race is accepted: a move request that arrives while the last children of a generation are still being scored can add to the rival model while the worker reads it; it can only nudge one child's score.
- **Names**: `Node-` plus the last 4 hex digits of the MAC until set over serial (`name Vegeta`), kept in flash. Names are 11 letters at most (the message has 12 bytes).
- **Fresh networks**: a new node starts untrained, so the first tournaments are close to random play. Phase 1 took a few minutes on the Cardputer.
- **Flash wear**: automatic champion saves at most every 15 minutes, the rival model once per tournament; `s` shows the flash writes since boot.
- **Rival model size**: 128 positions (two trained nodes showed about 100 in 900 simulated games); when full, the least-seen position makes room.

## PC simulation of step e (`src/rival_sim`, 2026-12-08)

Two nodes start from PC-trained phase 2 champions (`stall_bench make`), both with `vary 20`. They play a tournament, then each trains 6750 generations (45 minutes at 2.5 generations/s, as on the SuperMini), six times. Node A learns its rival's habits, node B never does. The same run with learning off on A is the control. Tournaments 2 to 6 counted (A's view):

| Games per tournament | Pair | A learns | A wins | A losses | Net | Control net |
|---|---|---|---|---|---|---|
| 20 | 11 vs 22 | yes | 40 | 26 | +14 | -1 |
| 100 | 11 vs 22 | yes | 188 | 178 | +10 | -3 |
| 900 | 11 vs 22 | yes | 1732 | 1451 | +281 | -113 |
| 900 | 33 vs 44 | yes | 1385 | 1496 | -111 | +29 |

Second round (kajjeb's go, same setup, 900 games): node A's fitness also counts its own second choices ("scored as played", see below), with and without the rival model.

| Pair | Rival model | A wins | A draws | A losses | Net | Losses |
|---|---|---|---|---|---|---|
| 11 vs 22 | none (first round's control) | 1555 | 1277 | 1668 | -113 | 37.1% |
| 11 vs 22 | as played | 1709 | 1532 | 1259 | +450 | 28.0% |
| 11 vs 22 | as played + rival | 1701 | 1515 | 1284 | +417 | 28.5% |
| 33 vs 44 | none (first round's control) | 1467 | 1595 | 1438 | +29 | 32.0% |
| 33 vs 44 | as played | 1391 | 1980 | 1129 | +262 | 25.1% |
| 33 vs 44 | as played + rival | 1454 | 1948 | 1098 | +356 | 24.4% |

- **Games per tournament**: 20 games cannot show anything; one tournament swings by about plus or minus 4 wins on luck alone. Around 900 games, a tournament's result is good to about plus or minus 25, so a few percent becomes visible. The model also fills: about 100 different rival positions in 900 games, so the model holds 128.
- **Does the rival model pay?** Not reliably on its own: one pair gained about 4 points of win rate, the other lost about 2.
- **Scoring as played pays clearly**: with `vary 20` most games were decided by a node's own second-choice moves, which the fitness never saw. Counting them cut A's losses on both pairs by 7 to 9 points. The rival model on top changes little (-33 and +94 net). So node 1.5.0 scores as played by default, with the rival model on.
- Run it: `pio run -e rival_sim`, then `.pio/build/rival_sim/program 900 1 6 6750 11 22 c11.txt c22.txt` (see the top of `src/rival_sim/main.cpp`).

## Speed of the step e scoring (profile, 2026-12-10)

On the boards Goku (node 1.5.0) trained at 0.6 generations per second against 3.6 for Vegeta (node 1.3.0). The PC profile of one phase 2 fitness call (same champion, rival model of 119 positions) shows where the time went:

| Scoring | Time (PC) | Network evaluations |
|---|---|---|
| 1.3.0 (no `vary`, no rival) | 152 us | 692 |
| `vary` 20 only | 791 us | 2219 |
| `vary` 0 + rival | 220 us | 1000 |
| 1.5.0 (`vary` 20 + rival) | 1135 us (7.5x) | 3057 |
| 1.5.1 (same, remembered positions, attack score without `vary`) | 505 us (3.3x) | 1159 |

- Counting second choices (`vary`) makes the game tree branch, and the same board is reached by many move orders. The defence and rival scores now remember each board once (`c.dpMemo`), as the random-opponent score already did. The rival score is exactly the same as before. The defence score with `vary` above 0 is rounded to 1/65534, which moves it by at most about 1 point of 10000. With `vary` 0 the original exact sum is kept, because the test against the original sketch pins it down.
- The attack score (0..1000, against a random opponent) no longer counts second choices. In the PC simulation (900 games per tournament, two champion pairs, node learning on) A's losses were 27.7% and 27.6% with that change, 30.1% and 26.7% with it counting second choices (unfinished runs), and 39.4% and 29.6% without any as-played scoring. So nothing visible was lost.
- Two-core training came next (node 1.5.2).

## Board test of step e (2026-12-09)

Vegeta on node 1.5.0 (learning), Goku on node 1.3.0, both `vary 20`, gateway 1.6.4 on the N16R8, 1000-game tournaments, one per hour (`doc/step1e-board-test.md`). Vegeta's losses are Goku's wins.

| Run | Tournaments | Vegeta wins | Draws | Vegeta losses |
|---|---|---|---|---|
| Baseline, both on 1.3.0 | 2 | 33.0% | 31.4% | 35.5% |
| First 3 tournaments after flashing Vegeta | 3 | 38.1%, 40.0%, 42.7% | 26.2%, 34.6%, 37.6% | 35.7%, 25.4%, 19.7% |
| Overnight (about 17 h) | 16 | 37.9% | 39.9% | 22.2% |

- **Losses fell from 35.5% to about 22%**, 13 points, more than the 7 to 9 the PC simulation predicted. Goku kept training the whole time and still lost more. Draws rose to about 40%: both nodes defend perfectly (defence 100.00% in the status reports; random score Vegeta 95.0%, Goku 97.6%).
- **Caveat**: one pair of nodes and one night. To be sure the gain comes from the firmware and not from Vegeta's champion, flash 1.5.0 on Goku too (or swap the versions) and repeat.
- **Both nodes went silent at once** at 16:00:14 (uptime about 17 h, tournament 17, game 16773): five forfeits, then every later tournament stopped at once with 0 games ("a node stopped answering") until the log ends at 20:58. The gateway log kept running (no node messages arrive, so it prints nothing between ticks). Then, at about 21:16:22, all three boards restarted at the same second: both nodes report an uptime of 545 s at 21:25:28, and the gateway's "next tick in 3196 s" at 21:23:06 also points to a boot at 21:16:22. Nobody pressed reset. Three different boards (two firmware versions) restarting together points to shared power or USB (hub or Deck power), not a firmware bug; the cause is still to be confirmed. No training was lost: a node saves only when its champion improves, so after the restart the generation counter shows the last improvement (Goku about 100k, was 325k; Vegeta about 98.8k, was 99.3k).

## Serial commands (115200, type and press Enter)

| Command | Does |
|---|---|
| `s` | status: name, MAC, channel, mode, generation, scores |
| `save` | save the champion and the rival model now |
| `name Vegeta` | set the player name |
| `vary 20` | percent of moves played as the second choice, 0..100 (0 = always the best); kept in flash |
| `learn off` / `learn on` | train against the rival model or not (on by default); kept in flash. Moves are recorded either way. |
| `cores 1` / `cores 2` | train on one or two cores (two is the default); not saved. For comparing speeds: the `[train]` line shows gens/s. |
| `reset` | twice within 5 s: forget the champion and the rival model, train from scratch |

After each tournament a `[rival]` line shows the positions known and the champion's score against the model. Every 10 s a `[train]` line shows the generation, phase, fitness, speed and free heap.

## On the boards: checklist

Checked 2026-12-07 with the Cardputer as gateway (`gateway_cardputer`, flashed over USB) and nodes 1B88 "Vegeta" and 1024 "Goku" (see `doc/hardware.md`). Still to do with the N16R8 gateway when it arrives.

- [x] `pio run -e node -t upload` on each SuperMini (hold BOOT while plugging in if the upload does not start; after an upload in download mode, press reset). Boot log: `[boot] node 1.3.0`.
- [x] Name them: `name Vegeta` on one, `name Goku` on the other.
- [x] Gateway (`gateway_cardputer` on the Cardputer; later `gateway_headless` or `gateway` on the N16R8): both nodes join as players 1 and 2 on channel 1.
- [x] `t` on the gateway: a 20-game tournament completes, no refused moves, no forfeits. (First run: 20 draws, the same two games; with `vary 20`: 2-2 and 16 draws.)
- [x] Training speed and free heap on the SuperMini: about 2.5 generations/s in phase 2 on one core, 175 KB heap free.
- [ ] Unplug one node and plug it back in: it rejoins the same player slot and resumes its champion.
