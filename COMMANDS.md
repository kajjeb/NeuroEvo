# Terminal commands

PlatformIO commands to test, build, flash and watch each firmware. Run them in the repository root (the VS Code terminal opens there). The same commands work on the Windows PC and on the Steam Deck (inside the Distrobox box).

## Common commands
```
pio run -e ENV                      # build only
pio run -e ENV -t upload            # build and flash
pio run -e ENV -t upload -t monitor # build, flash, then open the serial log
pio device monitor -e ENV           # serial log only (uses the env's 115200 baud); Ctrl+C to quit
pio run -e ENV -t clean             # delete that env's build files
pio run -e ENV -t erase             # wipe the whole flash, NVS included (saved champions and touch calibration are lost)
pio device list                     # show the serial ports and which board is on each
```

### Choosing the port
PlatformIO picks the port on its own when only one board is plugged in. With two or more boards (gateway and nodes), always name it:
```
pio run -e ENV -t upload --upload-port PORT
pio device monitor -e ENV --port PORT
```
- **Windows PC:** `PORT` is a COM port, for example `COM22` (the Cardputer). Find the others with `pio device list` or Device Manager.
- **Steam Deck:** `/dev/ttyACM0` is the Deck's own controller, so never flash it. Use the board's fixed name from `ls /dev/serial/by-id/`, or `/dev/serial/by-id/usb-Espressif*` while only one Espressif board is plugged in. See `doc/steam-deck-setup.md`.

### Commands per board (Steam Deck / Linux)
Each board has a fixed port name under `/dev/serial/by-id/` built from its MAC address, so it stays the same when you replug (the `ttyACMx` number does not). Check what is plugged in with:
```
ls -l /dev/serial/by-id/
```
On 2026-12-07 it showed: `ttyACM0` = Steam Deck controller (never flash), `ttyACM1` = Cardputer E170, `ttyACM2` = node 1B88, `ttyACM3` = node 1024. Those numbers can change; the names below do not. To find a new board: run `ls /dev/serial/by-id/` with it unplugged, then plugged in; the new line is that board. Labels and MACs are listed in `doc/hardware.md`, "Identified boards".

If a command says "permission denied": `sudo chmod a+rw /dev/ttyACM*`.

**N16R8 gateway BAD4** (since 2026-12-09; plug it in by the port marked **USB**, not COM)
```
P=/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_F8:5B:1B:8B:BA:D4-if00
# without the screen (serial only), until the 2.8" screen is wired:
pio run -e gateway_headless -t upload --upload-port $P
pio device monitor -e gateway_headless --port $P
# with the screen and touch:
pio run -e gateway -t upload --upload-port $P
pio device monitor -e gateway --port $P
# monitor + log to a fixed folder (~/dev/NeuroEvo-logs/gateway), no searching for files:
~/dev/NeuroEvo/tools/monitor.sh gateway
# tournament summary of everything logged there:
python3 ~/dev/NeuroEvo/tools/tournament_log.py ~/dev/NeuroEvo-logs/gateway
```
Same for the nodes: `tools/monitor.sh vegeta` and `tools/monitor.sh goku` (logs in `~/dev/NeuroEvo-logs/vegeta` and `.../goku`). Gateway 1.6.5 prints send errors in `s` and restarts itself after 2 stopped tournaments in a row.
Serial keys: `s` status, `t` start a tournament now, `l` add a stand-in player, `a` play the arrival clip, `m` mute, `r` restart, `h` help. Boot log to check: `[boot] gateway <version>` and `flash 16 MB, PSRAM 8192 KB`. Only one gateway may be on at a time, or a node may join the wrong one: switch the Cardputer off or flash it back to the trainer.

**Cardputer ADV E170**
```
P=/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_B8:1F:3F:6F:E1:70-if00
# as a stand-in gateway (before the N16R8; only if the N16R8 gateway is off): a = arrival clip, s = status, r = restart
pio run -e gateway_cardputer -t upload --upload-port $P
pio device monitor -e gateway_cardputer --port $P
# the trainer
pio run -e cardputer_ttt -t upload --upload-port $P
pio device monitor -e cardputer_ttt --port $P
```
If the monitor hangs after a reset, press Ctrl+C and run the monitor command again (the board's USB port disappears for a moment while it restarts).
Without `-t upload`, `pio run` only builds: the Cardputer keeps its old firmware (check with `s`, which shows the `fw` version).
Flashing over USB removes M5Launcher if it is installed (NVS and the champion stay). To install from Launcher's SD menu instead, see "Cardputer with M5Launcher" below.

**SuperMini node 1B88** Vegeta
```
P=/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_8C:45:98:0C:1B:88-if00
pio run -e node -t upload --upload-port $P        # player node
pio device monitor -e node --port $P
# or: pio run -e fake_node -t upload --upload-port $P   (stand-in player, no network)
```
Node serial: `s` status, `save`, `name Vegeta`, `vary 20`, `learn on|off` (from node 1.5.0), `reset` twice. Press reset after flashing so it looks for the gateway again.

**SuperMini node 1024** Goku
```
P=/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_8C:45:98:0C:10:24-if00
pio run -e node -t upload --upload-port $P        # player node
pio device monitor -e node --port $P
# or: pio run -e fake_node -t upload --upload-port $P   (stand-in player, no network)
```

**Read a board's chip, flash, PSRAM and MAC** (with `P` set as above):
```
pio pkg exec -p tool-esptoolpy -- esptool.py --port $P flash_id
```

`P=...` only lasts for that terminal; set it again in a new one. Each board's `P` is set in its own terminal, so you can monitor two boards side by side.

If an upload cannot connect, hold **BOOT** (G0 on the Cardputer) while plugging the board in, then upload again. A board flashed this way stays in download mode afterwards: press its reset button (or unplug and replug it) to start the new firmware. Until then its serial log stays silent.

## PC (native tests)
```
pio test -e native                  # all PC tests (VS Code: the flask "Test" button)
pio test -e native -f test_link     # one test folder only
pio test -e native -v               # also show the tests' printed output
```
Test folders: `test_engine`, `test_tictactoe`, `test_reference_match`, `test_link`, `test_gateway`, `test_gateway_link`, `test_node`, `test_gateway_sound`.

`native` is the default environment. A plain `pio run` (the VS Code Build button) only builds the placeholder in `src/native/`; it does not run the tests.

## M5Stack Cardputer
Shows up as COM22 on the Windows PC.
```
pio run -e cardputer_ttt -t upload      # Tic-Tac-Toe trainer (keys: W train/watch, B benchmark, S save, R R reset)
pio run -e gateway_cardputer -t upload  # headless gateway on the Cardputer, serial only, for testing
pio run -e fake_node -t upload          # stand-in player node; runs on any ESP32-S3
pio device monitor -e cardputer_ttt     # serial log ([mem] line every 10 s)
```

## Cardputer with M5Launcher (not used now)
Not in use since 2026-12-08: the Cardputer is flashed over USB with the commands above. Kept for reference, in case Launcher is wanted again.

[M5Launcher](https://github.com/bmorcelli/Launcher) stays on the Cardputer and keeps several firmwares installed at once, each in its own slot. You pick one at power-on.

**Build the file.** `pio run -e cardputer_ttt` (or the Build button with env `cardputer_ttt`) also writes `launcher/NeuroEvo-TTT-<version>.bin` in the repository folder, for example `launcher/NeuroEvo-TTT-0.0.0.bin`. It is the same file as `.pio/build/cardputer_ttt/firmware.bin`, renamed: the name (before `.bin`, max 20 characters) is what Launcher shows in its list.

Use this app-only file, not a merged image. Launcher keeps its own bootloader and partition table and only needs the app.

**Install it.**
1. Copy the `.bin` onto the SD card (FAT32), for example into a `bins/` folder.
2. Put the card in the Cardputer and switch it on. Press Enter on the Launcher start screen.
3. Choose **SD**, go to the file, press Enter and choose **Install**. Launcher writes it into a free app slot and restarts into it.
4. Later: switch on, press Enter during the Launcher start screen, and pick the app (or another one) from the list.

On the Cardputer ADV, Launcher's keys are: `;` up, `.` down, `,` left, `/` right, Enter select, `` ` `` or Backspace back.

**The saved champion survives.** All apps share one NVS area (the ESP32's key-value flash store). Launcher only clears its own entries and the Wi-Fi ones (`nvs.net80211`), so the champion in `ttt_v4` is kept when you install, update or switch apps. Other firmwares use their own names in the same 20 KB area.

**Updating.** Installing again adds a second copy if there is room. Delete the old one in Launcher's app list first (select it, then Delete), or pick "Use <slot> partition" when Launcher asks where to put it.

**The gateway on the Cardputer.** `pio run -e gateway_cardputer` writes `launcher/NeuroEvo-GW-<version>.bin` the same way. Install it like the trainer. It keeps no data of its own in NVS, so the trainer's champion is untouched.

**Do not flash over USB while Launcher is on the Cardputer.** `pio run -e cardputer_ttt -t upload` writes our own bootloader and partition table, which removes Launcher and every installed app (the NVS data stays). `-t erase` wipes everything, NVS included. To go back to Launcher after a USB flash, reinstall it from M5Burner or https://bmorcelli.github.io/Launcher/.

## ESP32-S3 N16R8 gateway
Plug into the port labelled **USB** (not COM/UART): serial runs over the native USB port.
```
pio run -e gateway -t upload            # gateway with 2.8" ILI9341 screen and XPT2046 touch
pio run -e gateway_headless -t upload   # same gateway without a screen: everything on serial
pio device monitor -e gateway
```
The firmware prints the flash and PSRAM sizes at boot. Touch calibration is saved in NVS, so `-t erase` makes it ask again.
Sound: on the serial monitor, `a` plays the arrival clip and `m` turns sound on/off. `r` restarts the gateway (players join again). Wiring and making clips: `doc/gateway-sound.md`.

## ESP32-S3 SuperMini player nodes
The node firmware (env `node`, folder `src/node/`) trains its own network and plays for the gateway. On its serial: `s` status, `save`, `name Vegeta`, `reset` (twice). Details: `doc/player-node.md`.
```
pio run -e node -t upload --upload-port PORT
pio device monitor -e node --port PORT
pio run -e fake_node -t upload --upload-port PORT   # stand-in player instead (heuristic moves, no network)
```
With two nodes and a gateway plugged in, name the port every time (see "Choosing the port").

## ESP-NOW stress test (two spare boards)
```
pio run -e espnow_stress -t upload --upload-port $P   # once per board (second N16R8, Cardputer, ...)
pio device monitor -b 115200 -p $P                    # one terminal per board; then type: fast, paced, gap 10, s, stop
```
Steps and how to read the result: `doc/espnow-stress.md`.

## Before a pull request
```
pio test -e native
pio run -e cardputer_ttt -e gateway -e gateway_cardputer -e node -e fake_node -e espnow_stress   # build several envs in one go
```
