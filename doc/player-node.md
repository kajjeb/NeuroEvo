# Player node (project 1, steps c and d)

Firmware `src/node/` (env `node`) for the two ESP32-S3 SuperMini player nodes. Each node trains its own network and plays for it when the gateway runs a tournament. Weights never leave the board.

## How it works

- **Training** (`lib/TttNode/NodeTrainer`): the same engine and two-phase curriculum as the Cardputer trainer: defence against perfect play first, then the score against a random player is added. The champion is saved in flash (NVS namespace `ttt_node`, data version 4) at most every 30 s after an improvement, and at once on the phase change. A rebooted node resumes where it was. Stall-breaker A (bigger mutation steps after 10000 generations without improvement) is on, as in the Cardputer trainer.
- **Link** (`lib/TttLink/NodeLink`, written in step b): at boot the node broadcasts its status, trying channels 1 to 13 until the gateway answers, and remembers the channel that worked. It reports status every 30 s while training.
- **Playing**: the gateway's ModeCommand(play) pauses training; each move request is answered with the champion's move. Taken cells are never picked. ModeCommand(train) resumes training and carries the tournament result.
- **Varied play** (kajjeb's choice, 2026-12-07): a fixed network plays the same move in the same position, so a tournament between two trained nodes repeated the same two games 20 times. Now each move is, with a set chance (20 percent by default, `vary` on serial), the champion's second-ranked move instead of its best. Games differ, at the cost of a slightly weaker player; `vary 0` turns it off.
- **Answering while training**: the radio is checked between two fitness evaluations (a few ms apart), not only between generations, so a move request or the switch to play never waits for a whole generation.

## Choices made (say if any should change)

- **One core** for training in this version. The Cardputer trainer runs about twice as fast on two cores; the node can do the same once the link is proven on the boards (the second core also runs the WiFi task, so it needs measuring).
- **Names**: `Node-` plus the last 4 hex digits of the MAC until set over serial (`name Vegeta`), kept in flash. Names are 11 letters at most (the message has 12 bytes).
- **Fresh networks**: a new node starts untrained, so the first tournaments are close to random play. Phase 1 took a few minutes on the Cardputer.
- Step e (learning from real games) is not in this version: the game results are counted and logged, but training still uses only the fixed opponents. It is the next step; the questions to settle first are in the README, "Next steps".

## Serial commands (115200, type and press Enter)

| Command | Does |
|---|---|
| `s` | status: name, MAC, channel, mode, generation, scores |
| `save` | save the champion now |
| `name Vegeta` | set the player name |
| `vary 20` | percent of moves played as the second choice, 0..100 (0 = always the best); kept in flash |
| `reset` | twice within 5 s: forget the champion and train from scratch |

Every 10 s a `[train]` line shows the generation, phase, fitness, speed and free heap.

## On the boards: checklist

Checked 2026-12-07 with the Cardputer as gateway (`gateway_cardputer`, flashed over USB) and nodes 1B88 "Vegeta" and 1024 "Goku" (see `doc/hardware.md`). Still to do with the N16R8 gateway when it arrives.

- [x] `pio run -e node -t upload` on each SuperMini (hold BOOT while plugging in if the upload does not start; after an upload in download mode, press reset). Boot log: `[boot] node 1.3.0`.
- [x] Name them: `name Vegeta` on one, `name Goku` on the other.
- [x] Gateway (`gateway_cardputer` on the Cardputer; later `gateway_headless` or `gateway` on the N16R8): both nodes join as players 1 and 2 on channel 1.
- [x] `t` on the gateway: a 20-game tournament completes, no refused moves, no forfeits. (First run: 20 draws, the same two games; with `vary 20`: 2-2 and 16 draws.)
- [x] Training speed and free heap on the SuperMini: about 2.5 generations/s in phase 2 on one core, 175 KB heap free.
- [ ] Unplug one node and plug it back in: it rejoins the same player slot and resumes its champion.
