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
| `gateway` | Screen and touch on (step a), plus ESP-NOW. Play runs at link speed; a tap on the board slows it to 0.6 s a move for a minute (gateway 1.9.3). |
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
| `p` | pacing on/off (1.6.9; on at boot): one radio send at a time, the next after the send callback |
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

### Finding the cause (gateway 1.6.8)

What the code tells us, before any new log:

- It looks like a sudden wedge, not a slow build-up: from one moment on every send failed until the restart (43 in 5 s is simply the 100 ms retry rate). A normal "queue full for a moment" refusal clears in milliseconds; this one lasted until the restart. So something stopped freeing the radio's send buffers, or the memory they come from ran out.
- The gateway never waited for ESP-NOW's send callback and did not even register one, so nobody could see whether packets were still leaving. Espressif's guide recommends sending the next packet only after the previous one's callback, and says `ESP_ERR_ESPNOW_NO_MEM` means "delay a while before sending the next data". A headless tournament sends about 50 packets a second, with bursts of three in the same millisecond at the end of each game (final ack plus two end-of-game notices). That is busy but should not wedge the radio for good; it is the first suspect only if the new log shows short bursts of refusals.
- The gateway did not log its own memory, so a leak could not be ruled out.
- A restart cures it (the 3-hour run after PR 48 was clean), so the fault lives in the gateway's RAM or driver state, not in the room's radio traffic.

**A known ESP-IDF bug matches.** [esp-idf issue 18682](https://github.com/espressif/esp-idf/issues/18682) (open, no fix yet) reports the same wedge on the ESP32-S3: after tens of thousands to over a million sends, every `esp_now_send` returns `ESP_ERR_ESPNOW_NO_MEM` for good, because the WiFi driver's send buffers are never handed back. An ESP-NOW restart did not reliably cure it there; a full WiFi stop and start (or `WiFi.mode` off and on) did. One reporter made it practically disappear by keeping one packet in flight (send the next only after the send callback). A related report ([issue 19269](https://github.com/espressif/esp-idf/issues/19269)) shows sends that are accepted but never go out and never get a callback; after 20 to 30 of those the driver runs out of buffers. Our numbers fit: about 17,000 gateway sends per tournament (below), so the two wedges came after very roughly 60,000 and 290,000 gateway sends since boot (estimated from the tournament and game numbers). Espressif could not reproduce it and suggested bigger send buffers.

Three possible causes, and the log line that tells them apart (`[radio] sends refused: ...`, printed at the first refusal):

| Cause | in flight | RAM free / largest block | Cured by |
|---|---|---|---|
| Burst: sends faster than the air | a few, falling | normal | waiting (`cure: waiting`, a few ms) |
| ESP-NOW or WiFi send path stuck (callbacks stop; the known bug) | high and stuck; `last done` many seconds ago | normal | ESP-NOW restart if the fault is in ESP-NOW; WiFi restart if it is in the WiFi driver (what issue 18682 found) |
| Memory: leak or fragmentation | near 0 | low, or largest block small; falling from one `after tournament` line to the next | board restart only |

The ladder in 1.6.8 has four steps: wait (1 s), ESP-NOW restart, WiFi restart (2 s later), board restart (2 s later). The `cure:` word in the `recovered` line names the step that worked.

Leave `tools/monitor.sh gateway` running as before; after the next incident, `grep '\[radio\]'` in the gateway log shows the snapshot, the cure tried and whether it worked. Fixes then depend on the answer: pacing sends to the callbacks (one packet in flight at a time) for bursts, the ESP-NOW restart kept as the cure for a stuck send path, or finding the leak.

### How much the boards send (from the code, gateway 1.6.8, node 1.5.3)

Every message is a small ESP-NOW packet (12 to 25 bytes). An answer that does not come within 100 ms brings a resend, up to 5 tries; the counts below assume no losses.

| Mode | Who sends | Packets |
|---|---|---|
| Training (between tournaments) | each node: a status report every 30 s (the `[status]` line on the gateway); the gateway acks it | 2 per node per 30 s, about 8 a minute in all |
| Tournament start and end | gateway: a mode command to each node; each node acks | 4 |
| Each move | gateway: move request to the mover; node: move reply; gateway: ack with the result and next turn | 3 (gateway 2, node 1) |
| End of each game (fuller messages) | gateway: end-of-game notice to both nodes, in the same millisecond as the last move's ack; each node acks | 4 (gateway 2, nodes 2) |

A game has 5 to 9 moves (about 8 on average, with many draws), so about 18 gateway sends and 28 packets on the air per game. Headless, 1000 games take about 3 min 12 s (100 ms pause between games, no pause between moves): about 5 games a second, so **about 90 gateway sends a second and 150 packets a second on the air, with bursts of 3 sends at once at each game end**, for about 17,000 gateway sends per tournament. Between tournaments the radio is almost silent. At ESP-NOW's default 1 Mbit/s a packet with its radio ack takes about 1 ms of air, so the channel is about 15 % busy during a tournament (more if the home WiFi shares channel 1).

Two ways to lower the load, and what each does to the wedge:
- **Slower tournaments** (kajjeb, 2026-12-11: 1000 games in about 10 minutes is plenty): a 500 ms pause between games (`gameGapMs`) gives about 600 ms per game, so about 30 sends a second. Fewer sends per second, but the same 17,000 per tournament; if the bug is "after N sends", it comes as late in tournaments as before, only later in minutes.
- **Pacing** (Espressif's advice and the cure reported in issue 18682): send the next packet only after the previous one's send callback, with a short deadline (about 20 ms) in case a callback never comes. There is no published "best delay": the callback is the signal. A unicast callback normally arrives 1 to 3 ms after the send. Plan: measure it in the `[radio]` lines, then test pacing on and off against the refusal count.

**Stress test (kajjeb, 2026-12-11), to separate "number of sends" from "speed":** a small firmware apart from the game, on two spare boards (or the gateway and one node between runs). The sender sends 20-byte unicast packets to the receiver and logs every 10,000 sends: count, refusals, send callbacks, in flight, RAM. Runs: (1) as fast as possible, (2) fixed gaps such as 10 ms and 100 ms, (3) paced, one packet in flight. Each run goes until the first lasting refusal streak or a set count (for example 500,000). Same sends count at the wedge in every run = the number is the issue (a leak per send, as in issue 18682); only fast runs wedge = speed is the issue, and the fastest safe rate is the pacing target.

### Pacing (gateway 1.6.9)
The gateway no longer hands packets straight to `esp_now_send()`. They wait in a small queue
(`tttlink::SendPacer`, 16 packets) and go on the air one at a time: the next one leaves when the
send callback for the last one has come, or 20 ms later if it has not. At about 90 sends a second
during a tournament the queue is nearly always empty, so games are not slowed down. Why: the stress
test (doc/espnow-stress.md) was refused all the time when sending flat out (the radio holds about
36 packets) and never when paced, over 18.5 million sends. The RadioWatch ladder stays as a safety
net. After each tournament and in `s`, a second line shows the pacing:

    [radio] pacing on: waiting 0, peak 3, late 12, refused 0, dropped 0

waiting = in the queue now; peak = most at once (3 at a game end is normal); late = sent on the
20 ms deadline because a callback was late (a few per tournament is normal; climbing fast means the
callbacks stopped, as in esp-idf issue 19269); refused should stay 0; dropped = queue full, should stay 0.
Test: run for several days with pacing on; `p` turns it off for a comparison. Nodes keep sending at
once (they send little, and their loop is busy training).
