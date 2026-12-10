# Step 1e board test: does a learning node win more?

Goal: check on the real boards what the PC simulation showed (`doc/player-node.md`, "PC simulation of step e"). There, a node scored as it plays lost 24-28% of its games instead of 32-37%.

Setup: Vegeta runs the new node 1.5.0 (step e), Goku keeps the old node 1.3.0, and the N16R8 runs gateway 1.6.4 (15-minute tournaments; `gateway_headless` until the screen is wired, the Cardputer's `gateway_cardputer` also works). Both nodes use `vary 20`. The gateway's serial log is saved to a file, and `tools/tournament_log.py` adds up the results.

Two parts:
- **A. Baseline** (optional, recommended): both nodes on 1.3.0 for 2 or 3 tournaments. This shows how the two champions compare before either learns, so a later gain isn't just "Vegeta was already stronger".
- **B. Test**: Vegeta on 1.5.0 for as many hourly tournaments as you can leave it (6 or more is good, overnight is better).

Commands are for the Steam Deck in the `dev` box, from `~/dev/NeuroEvo`. On the PC, use the COM ports instead.

## 0. Ports and branches

```bash
cd ~/dev/NeuroEvo
git fetch origin
GW=/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_F8:5B:1B:8B:BA:D4-if00   # N16R8 gateway BAD4 (its "USB" port)
VEGETA=/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_8C:45:98:0C:1B:88-if00  # node 1B88
GOKU=/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_8C:45:98:0C:10:24-if00    # node 1024
ls -l $GW $VEGETA $GOKU    # all three must exist; if not, check the hub and `ls /dev/serial/by-id/`
```

The variables only live in that terminal. Set them again in each new terminal.

## 1. Flash the old node 1.3.0

Step e is merged into `main` (PR 32), so `main` now builds node 1.5.0. The old node 1.3.0 is the commit just before that merge, `f73f870`:

```bash
git checkout f73f870      # node 1.3.0 ("detached HEAD" is normal here)
pio run -e node -t upload --upload-port $GOKU
pio run -e node -t upload --upload-port $VEGETA     # only for the baseline (part A)
```

Flashing keeps the champion, name and `vary` (they are in NVS), so both nodes resume where they were. If an upload needed BOOT held, press reset afterwards.

## 2. Flash gateway 1.6.4 (from main)

Already done on 2026-12-09: the N16R8 BAD4 runs `gateway_headless` 1.6.4 (16 MB flash, 8 MB PSRAM). Skip this step unless it was flashed with something else since.

Only one gateway may be on at a time: switch the Cardputer off, or flash it back to the trainer, or the nodes may join the wrong one.

```bash
git checkout main && git pull
pio run -e gateway_headless -t upload --upload-port $GW    # or -e gateway once the screen is wired
```

## 3. Check each node's settings

Open each node's monitor, type the command and press Enter, then quit with Ctrl+C:

```bash
pio device monitor -p $GOKU -b 115200      # type: s
```

- The first `[node]` line must say `fw 1.3.0` for Goku.
- The second line must end with `vary 20%)`. If not, type `vary 20`.

Do the same for Vegeta (`fw 1.3.0` for the baseline, or `fw 1.5.0` after step 5).

## 4. Start logging the gateway

Keep the logs out of the repository folder:

```bash
mkdir -p ~/dev/NeuroEvo-logs && cd ~/dev/NeuroEvo-logs
pio device monitor -p $GW -b 115200 -f time -f log2file
```

- `-f time` puts the time at the start of each line. `-f log2file` also writes everything to a log file. Which folder and name depends on the PlatformIO version: newer ones write `logs/device-monitor-<date>-<time>.log` inside the folder where you started the monitor (this is what happened on 2026-12-09), older ones write `platformio-device-monitor-<date>-<time>.log` there. Find it with `find ~/dev/NeuroEvo-logs -name '*device-monitor*.log'`.
- Leave this terminal open for the whole test. Turn off the Deck's sleep in desktop mode (System Settings > Power Management, or Energy Saving) while it runs, or the log stops.
- In the monitor, type `s` to see the gateway status. It must say `1000 games or 15 min per tournament` and list Vegeta and Goku as player 1 and player 2. Type `t` to start a tournament now, instead of waiting for the first hourly TICK, which comes an hour after the gateway boots.
- A tournament runs 15 minutes (or 1000 games) and ends with a line like `[tournament 1] over after 812 games: Vegeta 300 wins, Goku 250 wins, 262 draws`. After that, the nodes train until the next TICK, an hour later.

For the baseline (part A), let 2 or 3 tournaments run, then stop the monitor with Ctrl+C and copy or rename the log to `baseline.log` (use the name `find` showed).

## 5. Flash the new node 1.5.0 on Vegeta (part B)

```bash
cd ~/dev/NeuroEvo && git checkout main && git pull
pio run -e node -t upload --upload-port $VEGETA
```

Check `s` on Vegeta. It should show `fw 1.5.0` and a third line, `rival: learning on, ...`. Then start a new gateway log (step 4), type `t` for the first tournament, and leave it running.

Vegeta's first tournament on 1.5.0 is still almost a baseline: its scoring changes only as it trains, which happens between tournaments. The gain should show from the second tournament on.

## 6. Watch it (optional)

- Vegeta prints a `[rival]` line after each tournament (positions known, its score against the rival model). To see it, open its monitor in a second terminal: `pio device monitor -p $VEGETA -b 115200 -f time -f log2file`.
- Vegeta's `[train]` fitness drops when it resumes training in phase 2. That is expected: its own second-choice mistakes now count.

## 7. Compare

From `~/dev/NeuroEvo-logs`:

```bash
cp logs/device-monitor-<date>-<time>.log test.log     # the part B gateway log (name from find)
python3 ~/dev/NeuroEvo/tools/tournament_log.py baseline.log test.log
```

The script prints each tournament and, per node, the share of wins, draws and losses, plus the net (wins minus losses). What to look for:
- **Vegeta's losses** in `test.log` (leaving out its first tournament) compared with `baseline.log`. The simulation predicts a drop of about 7 to 9 points.
- **Luck**: in a tournament of about 800 games, the net swings by about ±25 on luck alone. Differences of 50 or more per tournament, repeated over several tournaments, are real.

Paste the script's output in the thread and I'll read it with you.

## 8. Afterwards

- To give Goku the same learning, flash 1.5.0 on it too (step 5 with `$GOKU`).
- To check the other way round, flash Goku 1.5.0 and Vegeta 1.3.0 and repeat part B. If Goku now wins more, the gain comes from the firmware, not from Vegeta's champion.
