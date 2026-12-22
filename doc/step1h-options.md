# Step 1h: more player nodes, prelims and playoffs

Status (2026-12-17): built and run on five boards. Rules decided 2026-12-16; the first full 5-node Tournament of Power ran clean the same evening (see "First run on five boards"). Still open: gateway screen for 5 players, two-matches-at-once test, 1000-game cap for 2-node tournaments.

Goal: put up to 5 ESP32-S3 SuperMini boards on the gateway as physical players (today: 1B88 and 1024 on gateway BAD4). Project 2 will use 5 SuperMini nodes too, so this is also the radio and scaling test for it. Terms are in [glossary.md](glossary.md) under "Step 1h".

## Decided by kajjeb (2026-12-16)

- **Prelims: round robin in 5 rounds.** Five players is odd, so one rests ("bye") every round. Each round has 2 matches between the 4 players who are on court. Every pair meets exactly once, so 5 rounds is 10 matches. A match is `gamesPerMatch` games, **default 100, a setting in the code** (`Settings`, next to `games`), so a round is 200 games and the prelims 1000 games.
- **Schedule** (the circle method; it matches gamegridtech.com's 5-team table, "Team 1..5" = the players by seed or join order). Each player rests once, and plays every other player once:

| Round | Match 1 | Match 2 | Rests (bye) |
|---|---|---|---|
| 1 | 3 v 4 | 2 v 5 | 1 |
| 2 | 1 v 5 | 2 v 3 | 4 |
| 3 | 1 v 4 | 3 v 5 | 2 |
| 4 | 1 v 3 | 2 v 4 | 5 |
| 5 | 1 v 2 | 4 v 5 | 3 |

  The gateway plays the two matches of a round one after the other (it refs one game at a time). The resting player stays in training. For 3 or 4 players the same circle method works (a dummy player makes the count even), so the code is not tied to 5.
- **Points: win 2, draw 1, loss 0**, per game. Every player plays the same number of games in the prelims, so total points rank them. Tie-break: points in the games between the tied players (head-to-head), then more wins, then fewer games lost by silence, then the younger network, then a repeatable coin flip. A withdrawn player (see below) is ranked on points per game played.
- **Dropouts: withdraw and carry on** (as recommended).
- **Rival model: option a** (one blended table) for the first test; compare the loss rate with the 22 % measured with two nodes.
- **Playoffs: a single-elimination bracket from the prelim seeds** (picture below), fresh every tournament, **500 games a match** (`gamesPerPlayoffMatch`, a setting in the code, default 500).
- **The fifth board:** connected at home later. Until then everything is tested on the PC with fake nodes.

### The playoff bracket (from kajjeb's picture, 2026-12-16)

The prelim ranking seeds a single-elimination bracket for 5 players, like the bracket-maker page kajjeb shared: seeds 1, 2 and 3 get a bye in the first round (the top seeds' reward for the prelims).

```
Quarterfinal   Semifinals            Final        Champion
4th v 5th  -----+
                +--- 1st v (winner) ---+
1st (bye) ------+                      |
                                       +--- final --- champion
2nd (bye) ------+                      |
                +--- 2nd v 3rd --------+
3rd (bye) ------+
```

1. **Quarterfinal:** 4th v 5th (the only match in round 1; seeds 1 to 3 wait).
2. **Semifinals:** 1st v the quarterfinal winner, and 2nd v 3rd. Ran one after the other.
3. **Final:** the two semifinal winners. The winner is the champion.

Four matches, each `gamesPerPlayoffMatch` games (**default 500**, a setting in the code; "playoffs"), so 2000 games, and with the prelims about 3000 games per tournament: about 9 minutes at today's pace of 5.5 games a second with no gap between games. A 500 ms gap would make it about 25 minutes, so keep the gap at 0 and raise the time limit from 15 to 20 minutes. 500 games also cuts the noise to about +-2 points, so a playoff result means something.

- **A drawn match** (equal points after the games) goes to the higher seed. (Alternative: extra blocks of 20 games until one leads; more code, and 500 games make exact draws rare.)
- **Third place:** not played; the two beaten semifinalists share third, ranked by prelim seed.
- **Final ranking for the file and site:** champion, runner-up, then the others by playoff round reached and prelim seed.
- **A withdrawn player** (silent for 3 games in a row) loses its current match 0-0 on forfeit: the opponent advances. A bye is never reused if a player withdraws before round 1: the bracket is rebuilt for 4 players (semifinals and final).
- **Starts fresh every tournament:** each hour's prelims set the seeds; nothing carries over.
- **Fewer players:** 4 players = semifinals and final (1 v 4, 2 v 3); 3 players = 2 v 3 and then the final vs 1; 2 players = the existing single match.

On the site, the bracket is drawn like the picture, with the champion box; the stadium file gets `kind: "bracket"` and a list of matches (see section 4).

### Rival model, explained
Since step 1e each node watches the opponent's moves and keeps a small table: "in this board position, this opponent played cell X, this many times" (96 positions). In phase 2 it trains against that table as well, so it learns the opponent's habits. It forgets slowly: once a position has more than 12 counts they fade, so the table follows recent games.

With two nodes there is only ever one opponent, so the table is that opponent's habits. With five nodes there are four opponents. Choices:
- **a) Leave it as one table (recommended first).** It then mixes habits: where Goku opens in a corner and Vegeta in the centre, the table holds both, so it is blurrier. Because of the fade, in a 100-game match it mostly follows the opponent of the last few matches. No code change, no extra memory. We see whether the loss rate still falls.
- **b) One table per opponent.** Sharper, but four tables (about 4 times the memory for this part), and the node must be told who the opponent is. Today the node cannot know that: a MoveRequest has no opponent field, only the sender's MAC. That would mean a protocol change (version 2).
- **c) Switch it off in prelims,** train only on the perfect-play and random parts. Safe, but throws away the step 1e gain.

My suggestion: run a) first, compare the loss rate against the 22 % we measured with two nodes, and only do b) if the rate gets worse.

## What is true today (read from the code, 2026-12-16)

- The gateway holds exactly two player places: `Node nodes_[2]` in `lib/TttGateway/src/Gateway.h`. The first two nodes that broadcast get them; a third gets `nodeRefused` and nothing else. The screen code, `gwui::Match` and the mood list are also two-player.
- Nothing in the protocol is two-player: the sender is the MAC, a StatusReport and a ModeCommand are per node, and `rank` is a number. Protocol version 1 can stay. The site file format already says "any number of players" and has `kind` and `round` fields reserved for step 1h.
- A tournament is 1000 games or 15 minutes, played at about 5 games a second (1000 games in about 3 minutes), one packet in flight, about 90 gateway sends a second at the peak (`doc/gateway-espnow.md`).
- Training sends 2 packets per node per 30 s. A node in play mode with no packet for 2 minutes goes back to training.
- Boards owned: 5 SuperMinis (1024 broke on 2026-12-21: USB connector torn off, so four are usable; Tournament of Power runs with four). Four have a label: 1B88, 1024 (players), 1434 and 6374 (stress-test pair, `tools/boards.sh`). The fifth is 6324 (Geza), a player node.
- Each node keeps one rival model (96 positions, step 1e) built from "the opponent". With several opponents this model would blend them all.

## 1. Bracket rules (the options considered; the decision is above)

Budget: the gateway plays one game at a time, so a bracket only changes which pair plays next. With 5 players, 1000 games at today's pace is still about 3 minutes (10 minutes with a 500 ms game gap).

| | A. Round robin | B. Knockout | C. Pyramid ladder | D. Round robin, then knockout |
|---|---|---|---|---|
| Shape | Every pair plays: 10 matches for 5 players | 4 play, 1 bye, then semifinals, final: 4 matches in 3 rounds | Players sit in rows 1-2-2. A player may challenge someone in the row above; the winner takes the higher place. The places carry over from one tournament to the next. | Qualifying round robin, top 4 play semifinals and a final |
| Games per match | 100 (1000 divided by 10) | 250 | 100 to 250 | 60 qualifying, 150 knockout |
| Fair to all | Yes, everyone plays 4 matches | No: the bye and a bad draw decide a lot | Slowly: only challenges are played | Mostly |
| Story for the site | A league table | One winner per tournament | A long saga: who holds the top of the pyramid today | League table plus a final |
| Fits the hourly TICK | Yes | Yes | Yes, and it is the only option that remembers yesterday | Yes, but longer |
| Code change | Smallest: a pair scheduler | Pair scheduler plus bracket | Pair scheduler plus a saved ladder | Both |

Notes common to all:
- **Match length:** with `vary` 20 the games are not identical, but 100 games still carries about +-5 points of noise on a win rate. That is fine for a league, too noisy for a knockout, so knockout matches get 250 games.
- **Who plays X:** alternate within a match (as today).
- **Points, ranking and tie-breaks (all options):** superseded: kajjeb chose win 2, draw 1, loss 0 (see "Decided"). Rank by points per game (so a node that played fewer games is not punished). Ties: head-to-head points between the tied players, then more wins, then fewer lost-by-silence games, then lower generation count (the younger network wins, as the underdog), then a coin flip by tournament number so it is repeatable. A tie for first is still reported as `winner: null`, as today.
- **Match tie in a knockout or ladder challenge:** play extra blocks of 20 games until one side leads, at most 3 blocks, then the higher-ranked player keeps the place.
- **Byes:** with 5 players one sits out each knockout round 1; in a round robin nobody does. The bye goes to the previous tournament's best player.
- **Nodes off court keep training.** Only the two nodes in a match get ModeCommand(play). The others stay in training, which is more learning time per hour than today. Cost: more ModeCommands (two per node per match, about 40 small packets in a round robin, nothing next to the games themselves).
- **Rival model:** step 1e's single rival model blends all opponents once there are more than two. Choices: leave it (cheap, probably still helps), or key it by opponent id (the model is 128 slots; 4 opponents would need 4 models, about 4 times the flash and RAM for it). Recommended: leave it for the first test and watch whether the loss rate still falls.

**Outcome:** kajjeb chose A for the prelims, with a single-elimination playoff bracket (a variant of B/D) on top. The ladder (C) was dropped.

## 2. Join, drop out, rejoin

Joining already works by broadcast. What changes is the bookkeeping.

- **Slots:** replace the two places by a table of up to 5, keyed by MAC. A rebooting node finds its own row (as now) and keeps its place and its ladder position. A sixth node is refused with a log line and shown on the screen. Roster is kept in RAM only for the first version; the ladder (option C) is saved in NVS with MACs.
- **Joining mid-tournament:** the newcomer trains until the next TICK and takes part in the next tournament. Nothing is rescheduled mid-run. (The alternative, adding its matches to the running schedule, is more code for little gain.)
- **Silent at the TICK:** a node not heard for 3 status periods (90 s) is left out of the schedule, and `notes` says so.
- **Dropping out mid-tournament:** today 5 failed tries lose a game and 3 in a row stop the tournament. New rule: after 3 in a row the node is **withdrawn**: its unplayed matches are voided (not counted as wins for the others), the games it already played stay in the table, ranking uses points per game, and the file says `withdrawn`. The tournament goes on with the rest. Alternative: count forfeits as 3-0 losses; fairer to nobody and it could hand a title to the node that was lucky enough to be scheduled against a dead one.
- **Rejoin:** the node's play-mode timeout (2 minutes) already returns it to training and it rebroadcasts. At the next TICK it is back in the schedule.
- **Duplicate names:** two nodes with the same display name would be confusing on the site. The gateway appends the id (`vegeta-1b88`) if a name is taken.

## 3. ESP-NOW load with 5 nodes

- **Games:** unchanged. Only two nodes talk during a game and the gateway still has at most one packet in flight (paced sends, 1.6.9 and later). Peak load is the same as today, about 90 sends a second.
- **Training reports:** 5 nodes x 2 packets per 30 s = 20 packets a minute. Negligible.
- **ModeCommands:** 4 per match (play and train for two nodes). 10 matches = 40 packets. Negligible.
- **Boot:** after a power cut five nodes broadcast at once, and every start-up draws up to about 730 mA. The staggered start from Bobiverse PR 15 (1.5 s plus 0 to 3 s random) goes into the node firmware if it is not already there; check before flashing. Use a powered hub (5 V, at least 3 A) for 6 boards and the Deck's sleep off.
- **Receiver side:** the gateway has 20 ESP-NOW peers available (6 are used: 5 nodes and broadcast); the encrypted limit does not matter because we do not encrypt.
- **The no-memory wedge (esp-idf issue 18682):** the 18.5 million paced sends on an N16R8 never wedged, so pacing is the cure. The risk with 5 nodes is not volume but a burst: the gateway answering a rejoining node while a game is on. Keep the ladder of cures (wait, ESP-NOW restart, WiFi restart, board restart) and add the number of nodes to the `[radio]` line.
- **TICK pacing:** if tournaments run back to back with the hourly WiFi upload, the upload (up to 10 s) falls after the last match, as now.
- **First measurement to take:** round trip time per move with 5 nodes joined and 2 playing, and the not-acked count. If it matches today, there is no problem.

## 4. What changes in gateway, protocol and site

| Area | Change | Size |
|---|---|---|
| `lib/TttGateway` | `Node nodes_[kMaxNodes = 5]`, slot search by MAC, a scheduler that returns the next pair, per-match counters and a per-tournament table, withdrawn nodes, ModeCommand only to the pair on court | medium |
| `lib/Journal` | Mood per node already exists; make the array 5 long; the interview is still the tournament winner's | small |
| Protocol | None. Version stays 1. Optional later: a "stand by" flag in ModeCommand so a waiting node does not time out its training (not needed: off-court nodes stay in training) | none |
| Screen (`GatewayUi`, `Screen.cpp`) | Shows the current match plus a small table of 5. Waiting on the display hardware anyway | small, later |
| Serial log and `tournament_log.py` | Per-pair lines; the script reads a results table | small |
| Stadium file (`doc/data-format.md` in the stadium repo) | `kind`: `round-robin` (as now, with N players) then `bracket` (prelims plus playoffs). `players` any length, `games[].round` used as the match number, `standings` N rows, new optional `matches` list (pair, games, points, result) and `withdrawn` ids. `format` goes to 2 only if a field changes meaning; added fields keep it at 1. File size: keep only the first 2 games of each match, so about 20 games and 3-4 KB as now | medium |
| Stadium page | The 3D arena shows two fighters. With 5 players each player id picks one of the existing fighter models (there are two fighter files and nine others, so some need a character swap) and the page replays a chosen match. Standings table with N rows and a league grid | medium (own PR in the stadium repo) |
| Names | kajjeb's nodes are `vegeta` and `goku`. Three more are needed (set with the serial `name` command, saved in NVS). Suggest picking names that suit the fighter models; kajjeb chooses | none |

The site's journal and RSS already read `players` generically, so only the arena replay is two-player.

## 5. Hardware and flashing

- **Boards:** 5 SuperMinis owned. Needs: the fifth one's MAC and label (read with `esptool.py chip_id` or from the by-id port name; the table in `doc/hardware.md` and `tools/boards.sh` each get one line per board). A USB hub with enough current (see section 3), 6 cables, a sticker with the 4-digit label on each board.
- **Flashing steps, per new board:** plug in, find the label (`ls /dev/serial/by-id/`), add a line to `tools/boards.sh` (`ID MAC node SuperMini player node`), run `tools/flash.sh <ID>` (builds, uploads, waits for reset, starts the monitor, log in `~/dev/NeuroEvo-logs/<ID>/`), then in the serial monitor `name <name>` and check that it appears on the gateway. After an upload with BOOT held, press reset once.
- **1434 and 6374 are the stress-test pair** (`espnow_stress`): flash `node` on them for 1h and flash `espnow_stress` back later if needed (`tools/flash.sh 1434 --env espnow_stress`).
- **Gateway:** nothing to flash until the code exists, then `tools/flash.sh BAD4`.
- **Logging:** one terminal per board gets crowded on the Deck; log the gateway and one node, and let the others report through the gateway's log (it prints each node's status).

## 6. Recommendation and what to test first

**Plan:** prelims as decided (5 rounds, 100 games a match), then the playoff bracket (500 games a match). Withdraw-and-continue for dropouts. Nodes off court keep training. Rival model a) as is.

Order of work:
1. **PC first (no hardware):** extend the simulated link tests (`test/test_gateway_link`) to 5 fake nodes, a node that dies mid-match, a node that joins mid-tournament, a sixth that is refused. Gateway 1.8.0.
2. **Three boards:** 1B88, 1024 and one more. Ten tournaments, then read the `[radio]` lines and `tools/tournament_log.py` for refusals and stalls (the pacing log review is still open, so this also helps that).
3. **Five boards:** same, plus pull a cable mid-tournament and put it back. Measure round trip and not-acked counts.
4. **Stadium:** format additions and the standings table first; the multi-fighter replay after.
5. **Playoff bracket** after the prelims run stable on 3 boards (the PC tests cover it from the start).

## Later test: the two matches of a round at the same time

Idea from kajjeb (2026-12-16). Not built now: the default stays the sequential schedule (one game at a time). It is meant as an ESP-NOW traffic test for later projects (Project 2 will have 5 nodes talking at once).

**What it is:** in a prelim round, the 4 players on court play their two matches together. The gateway referees two games at the same time (A v B and C v D), so all 4 nodes are in play mode at once.

**How the gateway would do it:** two referee streams ("lanes"), each with its own `Match`, its own game counter and its own pair of nodes. The messaging is already per node (one Outbox and Inbox each), so nothing in the protocol changes: a MoveRequest still goes to one node and its reply comes back from that node. What must change: `Gateway` holds a list of lanes instead of one `match_`; a lane is chosen from the sender's MAC; the one-packet-in-flight pacing is shared, so the two lanes take turns on one send queue (a single send queue, the next send after the previous callback), which also tells us the real cost of pacing for two games. A late reply in one lane must not block the other.

**What is measured** (run the same round both ways on the same boards, 5 rounds each):
- Game rate: games per second, sequential v parallel (expect up to about 2 times if the nodes' thinking time dominates, less if the one send queue is the limit).
- Send errors and refused sends (`ESP_ERR_ESPNOW_NO_MEM`, 12391), and the send callback counters from gateway 1.6.8 (accepted, done, in flight, not acked).
- In-flight limit: how many packets wait in the queue at once (the stress test found the radio holds about 36), and how often the 20 ms callback deadline is missed.
- Retries and lost games: Outbox retries, games lost by silence.
- Internal RAM and the `[radio]` line, and whether the wedge (esp-idf issue 18682) shows up earlier than in sequential play.
- Round trip time per move, with the spread, in each lane.

**Link to the stress findings** (`doc/espnow-stress.md`): the stress test showed paced sending never fails (18.5 million sends) and that the refusals under `fast` are ordinary flow control when the queue is full. Parallel lanes are the first game-like traffic with two conversations at once, which the stress test did not cover ("not yet tested: two-way traffic like the game"). If it stays clean, the same pattern (one shared paced send queue, per-peer retries) is the design for Project 2's BobNet, where one gateway talks to 5 nodes within a TICK. If it fails, we learn the safe number of conversations at once before Project 2 depends on it.

**Safety:** a setting `parallelMatches` (default off); with 3 or 5 players the odd match out still runs alone; a lane that stalls is cancelled without stopping the other lane.

Built in gateway 1.9.0: see "Built: parallelMatches" at the end of this page.

## Built so far (2026-12-16, PR 67; gateway 1.8.0)

- `lib/TttGateway/src/Schedule.h`: the prelim rounds (the picture's table for 5 players, the circle method for 3, 4 and 6) and the playoff bracket for 3 to 8 players, tested in `test/test_schedule`.
- `lib/TttGateway/src/Gateway.cpp`: up to 5 nodes (`Settings::maxPlayers`, **default 5**; with two nodes the old setup stays, with three or more the gateway enters "Tournament of Power" mode by itself and the serial log says so), matches and rounds, points (win 2, draw 1), tie-breaks, withdrawal, playoffs, places, off-court nodes keep training. Tested over a simulated link with 3 to 6 nodes in `test/test_gateway_tourney` (the two-node tests are unchanged and still pass).
- Site file (gateway 1.8.1): `PowerReport.h` writes it (see "The site file" below).
- Stadium page (stadium PRs 17 and 18): the replay shows the two players of each game with names and the match score, and the bracket is drawn as a vertical pyramid with the preliminary grid under it.
- On the boards (2026-12-16): gateway BAD4 flashed with 1.8.1 and nodes 1B88 and 1024 with 1.5.4. With two nodes the old setup ran as before (1000 games, upload HTTP 201, no send errors). The Tournament of Power itself ran on five boards the same evening (gateway 1.8.5, nodes 1.5.6), see "First run on five boards".

## First run on five boards (2026-12-16)

Gateway 1.8.5 on N16R8 BAD4, nodes 1.5.6 on Ibby (1B88), Loza (1024), Laea (1434), Geta (6374) and Geza (6324), all `vary` 20, generations 1257 to 1340.
- **Size and speed:** 3000 games (1000 prelim, 2000 playoff) in 8 min 28 s, from 00:56:50 to 01:05:18 UTC on 2026-12-17 (about 6 games a second, no game gap). Fits the 20-minute limit with room to spare.
- **Radio:** 0 refused, 0 dropped, 0 send errors; upload HTTP 201.
- **Total points over all 3000 games (win 2, draw 1):** Geta 1573, Loza 1401, Geza 1354, Ibby 868, Laea 804. The places follow the playoff result, not these totals (Geza beat Ibby and then lost the final to Geta; Loza lost the semifinal to Geta).
- **Final places:** 1 Geta, 2 Geza, 3 Loza, 4 Ibby, 5 Laea.
- **Site file:** `kind` `bracket`, 14 matches (10 prelim, 4 playoff), each player's `fw` and `vary` filled, shown in the Firmware column on the stadium page.
- **Also verified on boards the same day:** the wipe command (gateway 1.8.3, node 1.5.5), board nicknames (1.8.2) and the 36 h pacing log review (36 tournaments, 666,278 sends, 0 refused; the ESP-NOW wedge is settled by pacing).
- Names are decided: the five nodes use their nicknames (`doc/hardware.md`, "Board nicknames").

### Still open
- The gateway screen for 5 players (it shows one match) and the serial summary; waits for a carrier-compatible N16R8.
- `parallelMatches` (the two-matches-at-once traffic test) is written (gateway 1.9.0) and tested on the PC; the board run is still to do (see "Built: parallelMatches").
- The 1000-game cap for 2-node tournaments (keep it for more training time, or raise it).

## The site file for a Tournament of Power (gateway 1.8.1)

Same file format 1 as before, with fields added and nothing removed, so the page and the index builder keep working (the stadium repo's `doc/data-format.md` gets the same description):
- `kind`: `bracket`. `players`: every player (2 to 5 in the file for 3 to 5 nodes).
- `matches`: one row per match: `n`, `stage` (`prelim` or `playoff`), `round` (prelims only), `a`, `b`, `games`, `pointsA`, `pointsB`, `winner` (playoffs).
- `games`: the first 2 games of each match move by move, at most 32 in all; `round` is the match number, `stage` added.
- `standings`: one row per player in place order, with `rank`, `points` and `withdrawn` added to `won`, `drawn`, `lost`, `missed`.
- `winner`: the champion (rank 1). A tournament cut short has `rank` null and no winner. `reports`: `mood` and `streak` for every player, the interview text only for the champion.
- A full 5-player tournament is about 5 KB. The two-player files stay as they are (`kind` `round-robin`).

## Still open
Nothing here: the names and the fifth board's label are settled (see "First run on five boards"). The list under "Built so far" has the open items.

## Built: parallelMatches (gateway 1.9.0, 2026-12-17)

- **Setting:** `Settings::parallelMatches`, off at boot; serial `q` toggles it (from the next tournament). With it off the code plays exactly as before (the old tests pass unchanged).
- **Lanes:** a `Lane` holds one pair of nodes, its game (`gwui::Match`), its match score and its timers. With 4 or 5 players every prelim round has two pairs, so both start together, after every node's mode command is answered (5 parallel rounds with five players). A round with one pair (3 players) and all playoff matches use one lane. The next round starts when both lanes have finished their match. A lane that finishes early waits; its nodes stay in play mode until the round ends (far less than the node's 2-minute play timeout).
- **Failures:** a node that stays silent loses its game and is withdrawn after 3 in a row; its lane ends and the other lane plays on. The time limit ends the tournament at the first lane's game end (the other lane's game in progress is cut off, as when a tournament is stopped).
- **Events and screen:** the events carry the lane's `Match`; the screen follows lane 0 only. `gw->laneOf(match)` says which lane. The site file attributes each game to its match by the pair of players (`PowerReport`), so mixed games land in the right match.
- **Counters** (`Traffic`, reset per tournament, printed as a `[traffic]` line after each Tournament of Power): sends, repeats, move requests, forfeits, refused replies, most games at once, parallel rounds, games per second, send errors since start. The `[radio]` line (accepted, callbacks, in flight, RAM) prints as before.
- **PC tests:** `test_gateway_tourney` (parallel plays the same 14 matches and 64 games as sequential, two games really overlap, four nodes play while one trains, three players use one lane, a silent node does not stop the other lane, the time limit ends cleanly) and `test_power_report` (games of two matches arriving mixed). Not built with PlatformIO here: the firmware file `src/gateway/main.cpp` was changed but only the hardware-free libraries were compiled and tested (g++ with Unity); build it with `pio run -e gateway_headless` before flashing.
- **Board run (2026-12-21):** gateway 1.9.0 on BAD4, nodes Ibby (1B88), Laea (1434), Geta (6374), Geza (6324) on 1.5.6 (Loza was broken). Tournaments 2 to 6 of that boot, 2100 games each; tournament 1 had only 3 nodes and is left out.

| Run | Games/s | Time | Sends | Repeats | Move requests | Refused / forfeits / send errors |
|---|---|---|---|---|---|---|
| One at a time, T2 | 6.27 | 5 min 35 s | 38,586 | 8 | 21,358 | 0 / 0 / 0 |
| One at a time, T3 | 6.28 | 5 min 34 s | 38,783 | 6 | 21,458 | 0 / 0 / 0 |
| Parallel, T4 | 7.37 | 4 min 45 s | 38,305 | 5 | 21,232 | 0 / 0 / 0 |
| Parallel, T5 | 7.30 | 4 min 48 s | 38,649 | 13 | 21,400 | 0 / 0 / 0 |
| Parallel, T6 | 7.36 | 4 min 45 s | 38,634 | 0 | 21,399 | 0 / 0 / 0 |

- **Speed:** parallel is about 17 percent faster (7.34 against 6.28 games a second), not 2 times. So the nodes' thinking time is not the main cost; the radio and the gateway's one-at-a-time send queue are. It saves about 50 s on a 4-node tournament.
- **Load:** about 18 sends per game in both modes, so parallel does not add traffic per game, it only packs it tighter. Repeats stay in the single digits (0 to 13 of about 38,000), the same as sequential.
- **Health:** 0 refused sends, 0 forfeits, 0 refused replies, 0 send errors in all five runs; RAM lowest 184 KB (during the HTTPS upload, as before); at most 2 packets not acked in total. The wedge did not show up in parallel play.
- **Upload:** every tournament uploaded (HTTP 201); the first PUT of each answered 422 because the hour's file name was taken, and the gateway retried with a new name, as designed.
- **Conclusion:** parallel play is safe on this radio at this load, and a modest speed-up. Keep it off by default (sequential keeps the screen and logs simple); turn it on with `q` when a faster tournament is wanted. Project 2 can count on two conversations at once being fine with paced sends.
