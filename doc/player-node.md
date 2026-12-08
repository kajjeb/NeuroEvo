# Player node (project 1, steps c, d and e)

Firmware `src/node/` (env `node`) for the two ESP32-S3 SuperMini player nodes. Each node trains its own network and plays for it when the gateway runs a tournament. Weights never leave the board.

## How it works

- **Training** (`lib/TttNode/NodeTrainer`): the same engine and two-phase curriculum as the Cardputer trainer: defence against perfect play first, then the score against a random player is added. The champion is saved in flash (NVS namespace `ttt_node`, data version 4) at most every 5 minutes after an improvement (to spare the flash), and at once on the phase change. A rebooted node resumes where it was. Stall-breaker A (bigger mutation steps after 10000 generations without improvement) is on, as in the Cardputer trainer.
- **Link** (`lib/TttLink/NodeLink`, written in step b): at boot the node broadcasts its status, trying channels 1 to 13 until the gateway answers, and remembers the channel that worked. It reports status every 30 s while training.
- **Playing**: the gateway's ModeCommand(play) pauses training; each move request is answered with the champion's move. Taken cells are never picked. ModeCommand(train) resumes training and carries the tournament result.
- **Varied play** (Karl's choice, 2026-12-07): a fixed network plays the same move in the same position, so a tournament between two trained nodes repeated the same two games 20 times. Now each move is, with a set chance (20 percent by default, `vary` on serial), the champion's second-ranked move instead of its best. Games differ, at the cost of a slightly weaker player; `vary 0` turns it off.
- **Learning the rival's habits** (step e, Karl's choice 2026-12-08): the node works out each opponent move from the boards it is sent (`GameRecorder`) and keeps a rival model: for each position, how often the rival chose each cell (`lib/TicTacToe/Rival.h`). Back in training, phase 2 adds a third exact score, 0..1000, for play against that model (`ttt::rivalScore`): where the model has seen the rival's choices it plays them, as often as seen; elsewhere it plays perfectly. So defence still weighs about 10 times more, and only the rival's real mistakes pay off. The model is saved (key `rival`, about 1.4 KB) once per tournament, when it ends. No message changed: the boards already carry everything.
- **Answering while training**: the radio is checked between two fitness evaluations (a few ms apart), not only between generations, so a move request or the switch to play never waits for a whole generation.

## Choices made (say if any should change)

- **One core** for training in this version. The Cardputer trainer runs about twice as fast on two cores; the node can do the same once the link is proven on the boards (the second core also runs the WiFi task, so it needs measuring).
- **Names**: `Node-` plus the last 4 hex digits of the MAC until set over serial (`name Vegeta`), kept in flash. Names are 11 letters at most (the message has 12 bytes).
- **Fresh networks**: a new node starts untrained, so the first tournaments are close to random play. Phase 1 took a few minutes on the Cardputer.
- **Flash wear**: automatic champion saves at most every 5 minutes, the rival model once per tournament; `s` shows the flash writes since boot.
- **Rival model size**: 128 positions (two trained nodes showed about 100 in 900 simulated games); when full, the least-seen position makes room.

## Serial commands (115200, type and press Enter)

| Command | Does |
|---|---|
| `s` | status: name, MAC, channel, mode, generation, scores |
| `save` | save the champion and the rival model now |
| `name Vegeta` | set the player name |
| `vary 20` | percent of moves played as the second choice, 0..100 (0 = always the best); kept in flash |
| `learn off` / `learn on` | train against the rival model or not (on by default); kept in flash. Moves are recorded either way. |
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
