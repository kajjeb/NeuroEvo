# ESP-NOW stress test (step 1b)

Why: twice the gateway's sends were all refused with "out of memory" (`ESP_ERR_ESPNOW_NO_MEM`) until a restart
(`doc/gateway-espnow.md`). This test, apart from the game, tells whether the **number** of sends or their **speed**
causes it, and what send rate is safe. Firmware: `src/espnow_stress` (env `espnow_stress`, version 1.2.0).

## Boards
Two spare ESP32-S3 boards, for example the second N16R8 and the Cardputer, so the game (gateway and nodes) can keep
running. The test uses WiFi channel 6 by default, away from the game on channel 1. Flash the same firmware on both:

```
pio run -e espnow_stress -t upload --upload-port $P     # P = the board's port, once per board
pio device monitor -b 115200 -p $P                      # one terminal per board
```

Only two boards may run `espnow_stress` at a time: each one pairs with the first hello it hears, so a third board
(for example the gateway left on the stress firmware) steals the pairing. Reflash the gateway with
`tools/flash.sh BAD4` when the test is over.

Each board prints `[stress] peer found: ...` within a second or two of the other one starting. The board you type a
run command on becomes the sender; the other one receives and prints a `[rx ...]` line every 10,000 packets.
To keep a log, use `tools/monitor.sh` as for the game boards, or `pio device monitor ... | tee stress.log`.

## Commands (on the sender)
| Command | What it does |
|---|---|
| `fast [N]` | Sends as fast as the radio takes them. |
| `gap <ms> [N]` | One send every `<ms>` milliseconds. |
| `paced [N]` | Next send only after the previous one's send callback (one packet in flight); 20 ms deadline if a callback never comes. |
| `stop` | Ends the run. |
| `s` | Status: counts, RAM, peer. |
| `ch <1..13>` | Changes the channel; type it on both boards. |

N = sends in the run, default 1,000,000. Every 10,000 sends the sender prints a `[tx ...]` line: sends, rate, refusals,
callbacks, packets not acked, in flight, sends since boot and since WiFi last started, internal RAM.

## Suggested runs
Restart both boards (reset button) between runs, so each run starts from a fresh radio.

1. `fast` : the real top speed, and whether and when it wedges.
2. `paced` : Espressif's advice. Rate close to `fast`? Does it wedge?
3. `gap 10` : 100 a second, about the gateway's tournament rate (90 a second).
4. `gap 100 200000` : 10 a second, a slow run (about 5.5 hours); good for overnight.

## Reading the result
A wedge prints `[wedge] sends refused for ... ms after X sends this run, Y since boot, Z since WiFi start`, then the
cures it tries (ESP-NOW restart, WiFi restart, board restart) and `[radio] sends accepted again ... (cure: ...)`.

- **Wedge after about the same number of sends at every speed**: the number is the problem (a leak per send, as in
  [esp-idf issue 18682](https://github.com/espressif/esp-idf/issues/18682)). Fix: fewer sends per tournament, and a
  WiFi restart between tournaments if that is the cure that works.
- **Only `fast` (or `gap 10`) wedges, `paced` and slow runs never**: speed is the problem. Fix: pacing in the gateway,
  at a rate below the fastest one that stayed clean.
- **No wedge at all**: the trigger is something the game does and this test does not (bursts of 3, two peers,
  replies coming back at the same time). Next test: a game-like pattern.
- On the receiver, `lost` above a few percent means the air is busy (home WiFi, or the game on the same channel).

Post the `[tx]`, `[rx]` and `[wedge]` lines in the thread.

## First results (2026-12-11, SuperMini 1434 sending to SuperMini 6374, channel 6)

| Run | Sends | Rate | Refused | In flight | Lost at the receiver | RAM |
|---|---|---|---|---|---|---|
| `fast` | 270,000 in 6.6 min | about 680/s | 37 per accepted send, in short streaks | 36 all the time | 0 | 250 KB free, steady |
| `gap 20` | 6,700 | 49/s | 0 | 0 | 0 | 257 KB |
| `paced` | 41,000 in 73 s | about 540/s | 0 | 1 | 0 | 256 KB; 9 callbacks later than 20 ms (run too short to hit the 1.2.1 bug below) |

No wedge in 325,000 sends since boot.

Second session (20:18 to 20:38, 1434 sending to LA86): `fast` 205,000 sends at about 580/s, same picture, 31 not acked.
The `paced` runs there are not valid: after 36 late callbacks (more than 20 ms) the 1.2.1 code wrote them off,
counted wrong when they arrived, and from then on sent like `fast` ("deadlines missed 36", "in flight 0" while
refusals climbed). Fixed in 1.2.2. LA86's own lines were not seen: the firmware prints on the board's native USB
port, and LA86 was logged on its CH340 (UART) port, which only shows the boot messages. Read: the radio holds about 36 packets; when that queue is full,
`esp_now_send` answers "out of memory" until a packet goes out, and recovers within milliseconds. So the refusal
itself is normal flow control; the game's wedge is a queue that never drains. Paced sending costs only about 20 %
of the top speed and is never refused. Not yet tested: an N16R8 sender built like the gateway (PSRAM on, env
`espnow_stress_n16r8`), and two-way traffic like the game (the gateway receives replies while it sends).

## Overnight paced run (2026-12-11 20:49 to 12-12 12:23, N16R8 C2E8 sending to SuperMini 1434, 1.2.2)

| Sends | Rate | Refused | In flight | Lost at the receiver | RAM |
|---|---|---|---|---|---|
| 18.5 million in 15.6 h | 290 to 415/s (receiver 330/s) | 0 | 1 | 0 | 271 KB free, largest block 227 KB, flat |

About 112,000 callbacks (0.6 %) came later than 20 ms; each was waited for. No real stall. The run ended with the
power cycle of all boards around 12:30. The `[wedge] no send callback for 4294967295 ms with 0 in flight` lines in
that log are false alarms from the 1.2.2 detector (a callback landed between two reads); fixed in 1.2.3.

Same night, gateway BAD4 on 1.6.8 (no pacing) ran 16 tournaments of 1000 games: 297,064 sends, all with a callback,
0 refused, internal RAM flat at 256 to 257 KB. So no wedge anywhere that night, paced or not. Paced sending is proven
safe for a long run; whether it prevents the gateway wedge can only be shown by a gateway that paces and runs for days.
