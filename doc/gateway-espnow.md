# Gateway ESP-NOW (project 1, step b)

The gateway referees Tic-Tac-Toe between two player nodes over ESP-NOW. Protocol: `doc/espnow-protocol.md`.

## Where the code is

| Part | Where | Runs on |
|---|---|---|
| Gateway side: discovery, TICK, tournaments, refereeing | `lib/TttGateway/src/Gateway.h/.cpp` | PC and ESP32 |
| Node side: discovery, status timer, moves, acks | `lib/TttLink/src/NodeLink.h` | PC and ESP32 |
| Radio interface (`tttlink::Radio`, `Mac`, `Frame`) | `lib/TttLink/src/Radio.h` | PC and ESP32 |
| ESP-NOW behind that interface | `lib/EspNowRadio/src/EspNowRadio.h` | ESP32 only |
| Gateway firmware: serial log, commands, screen, stand-ins | `src/gateway/` | N16R8 |
| Fake node firmware | `src/fake_node/` | any ESP32-S3 |
| Tests over a simulated lossy link | `test/test_gateway_link/` | PC |

The protocol logic never touches the radio or the clock: the firmware passes in each received packet and `millis()`. So the PC tests run the real gateway against two real `NodeLink`s, with packets lost, duplicated or never answered.

## Builds

| Env | What |
|---|---|
| `gateway` | Screen and touch on (step a), plus ESP-NOW. Moves are paced (0.6 s per move, 2.5 s between games) so the board can be followed. |
| `gateway_headless` | No screen code at all (`GW_DISPLAY=0`), serial only, no pacing. For a bare N16R8. |
| `gateway_cardputer` | The headless gateway on the Cardputer (no PSRAM, 8 MB flash), for testing before the N16R8 is ready. |
| `fake_node` | A stand-in player node for any ESP32-S3. |

The screen is chosen at build time, not detected: an XPT2046 with nothing wired reads random pressure, which would start touch calibration at boot and wait forever.

## Testing without the player nodes

Three ways, from least to most hardware. All need only USB serial at 115200.

1. **Gateway alone.** Flash `gateway_headless` (or `gateway_cardputer` on the Cardputer), open the serial monitor, send `l` twice (two stand-in players join, "Heuristic" and "Random"), then `t` (tournament now). The stand-ins run inside the gateway on the same `NodeLink` code a node runs; their packets go through memory instead of the air, so this tests the referee and the tournament flow, not the radio.
2. **Gateway plus one spare board** (the Cardputer, a SuperMini or another S3). Flash `fake_node` on it: it scans channels, finds the gateway and joins as a player. Send `l` once on the gateway for the second player, then `t`. This puts real ESP-NOW packets on the air for one player.
3. **Gateway plus two spare boards**, both with `fake_node`: the full radio path for both players, as the real nodes will use it.

The fake node plays the heuristic (win, else block, else random); send `r` on its serial to switch it to random moves, `s` for its status. Its name is `Fake-` plus the last four hex digits of its MAC.

Stand-ins cannot be removed without a reboot, and once both player slots are taken a third node is refused (logged once). So add stand-ins only for slots no board will fill.

## Gateway serial commands

| Key | Does |
|---|---|
| `t` | start a tournament now (also restarts the hourly TICK from now) |
| `x` | stop the tournament after the current game |
| `l` | add a stand-in player (at most two, only into free slots) |
| `f` | switch fuller / minimal end-of-game and end-of-tournament messages |
| `s` | status: MAC, channel, phase, players, next TICK |
| `h` | help |

With the screen: NEW starts a tournament, MODE adds a stand-in player.

## What the log looks like (written by hand from the code, not yet seen on a board)

```
[boot] gateway 1.2.0
[gateway] fw 1.2.0  mac 34:85:18:..  channel 1  idle (nodes train)
[node] Fake-1A2B joined as player 1 (34:85:18:..:1A:2B)
[status] Fake-1A2B train phase 1 gen 52 defence 0.00% random 0.0% heap 290 KB up 5 s
[stand-in] added Heuristic; it joins like a node
[node] Heuristic joined as player 2 (02:00:5A:00:00:01)
[tournament 1] start, tick 0: Fake-1A2B vs Heuristic, up to 20 games or 15 min
[game 1] X Heuristic, O Fake-1A2B: 4 0 8 2 1 6 3 5 7 -> draw
...
[tournament 1] over after 20 games: Fake-1A2B 3 wins, Heuristic 4 wins, 13 draws -> Heuristic wins the tournament
```

## Settings and defaults

In `tttgw::Settings` (`lib/TttGateway/src/Gateway.h`): 1000 games or 15 minutes per tournament, whichever comes first (since gateway 1.6.4, so the step e nodes see many games; with the screen's pauses about 7 s per game, 15 minutes is roughly 120 games), TICK every 60 minutes (the first one an hour after boot), fuller messages on, a tournament stops when a node misses 3 games in a row. The ESP-NOW channel is fixed at 1 (`GW_CHANNEL` in `src/gateway/Config.h`) until the router join comes with the hourly upload in step g; the nodes scan channels 1 to 13, so moving it later needs no node change.

## Choices made in this step (say if any should change)

- **A move reply from the node not on move** (right game and move number): refused with Ack code 1 (illegal) and ignored; the game waits for the node that is on move. The spec could be read as "the mover loses"; that would punish the node that did nothing wrong. A taken cell from the mover still loses the game.
- **Rank**: both nodes play every game, so the best win percentage is the most wins; a tie gives both rank 1.
- **A node that reboots mid-tournament** keeps its slot (the gateway knows it by MAC). The game it was asked to move in is lost once the 5 tries run out; after it rejoins it answers the next move requests, since nodes answer in either mode. If it stays away for 3 games in a row the tournament stops.
- **Fake node in training mode still answers move requests**: the network is always there to pick with; the real node may do the same.
- **Time limit**: checked between games, so a game in progress always finishes.

## On the board: checklist

For the N16R8 gateway, when it arrives. The referee and tournament flow already ran on the Cardputer (`gateway_cardputer`) with both SuperMini nodes on 2026-12-07 (see `doc/player-node.md`); the boot log now shows the current version (1.6.3 or later).

- [ ] Boot log shows `[boot] gateway 1.2.0`, flash 16 MB, PSRAM 8192 KB, display on or off as built.
- [ ] Two stand-ins (`l`, `l`, `t`): 1000 games or 15 minutes, a winner, both back in training.
- [ ] `fake_node` finds the gateway: `found the gateway on channel 1` on the fake node, `[node] Fake-.... joined` on the gateway.
- [ ] One fake node and one stand-in: a tournament completes with no `[referee]` lines and no forfeits.
- [ ] Unplug the fake node during a tournament: it loses 3 games by forfeit and the tournament stops; plug it back in and it joins the same slot.
- [ ] Status reports every 30 s while training.
- [ ] `s` shows `rx overflows 0` after a tournament.
- [ ] Round trip time: note how long a 20-game headless tournament takes; the retry interval (100 ms) is a guess to check against it.

## Incident 2026-12-11: radio wedge mid-tournament

During tournament 4 (game 583, 02:25 Toronto) every send of the gateway was refused with `ESP_ERR_ESPNOW_NO_MEM` (code 12391; 43 in 5 seconds) and both nodes stopped hearing it. The nodes stayed in play mode for hours; the 1.6.5 guard restarted the gateway an hour later, but the nodes never rejoined. Same pattern as 2026-12-09, 16:00. Not tied to uptime (gateway up 28 h, nodes 3.7 h). The cause of the refused sends is still unknown. Fixes: gateway 1.6.7 restarts at once when a stopped tournament had 10 or more refused sends; node 1.5.3 leaves play mode after 2 minutes of silence and searches again. The send-error counter and `[gateway] radio check` lines stay in the log to catch the next one.
