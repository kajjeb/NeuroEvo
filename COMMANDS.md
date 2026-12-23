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
On 2026-12-07 it showed: `ttyACM0` = Steam Deck controller (never flash), `ttyACM1` = Cardputer E170, `ttyACM2` = node 1B88, `ttyACM3` = node 1024. Those numbers can change; the names below do not. To find a new board: run `ls /dev/serial/by-id/` with it unplugged, then plugged in; the new line is that board. Labels and MACs are listed in `doc/hardware.md`, "Identified boards"; nicknames in "Board nicknames" (the scripts still take the label).

If a command says "permission denied": `sudo chmod a+rw /dev/ttyACM*`.

**One command per board: `tools/flash.sh <ID>`**
The ID is the last 4 hex digits of the board's MAC (the label on the board): `BAD4` N16R8 gateway (keeps its label as its nickname), `1B88` (nickname Ibby) and `1024` (Loza) player nodes (their player names Vegeta and Goku are only set over serial, the scripts do not use them), `E170` (Eseven) Cardputer, `1434` (Laea) a third player node, `6374` (Geta) a fourth SuperMini (ESP-NOW stress test partner of 1434, env `espnow_stress`), `6324` (Geza) a fifth SuperMini, player node, `C2E8` (Czeb) a second N16R8 board, used only as the ESP-NOW stress-test sender (env `espnow_stress_n16r8`, needs PR 55), `8870` (Babito) the N16R8 gateway with the 2.8 inch screen (env `gateway_uart`, plugged into the port marked **COM/UART**, see "ESP32-S3 N16R8 gateway" below), `ADAC` a new N16R8 for the 2.8 inch screen (env `gateway`, port marked **USB**). The script builds the current code (a build error stops it before anything is flashed), uploads it to that board's fixed port, asks you to press the board's RESET button (a freshly flashed board can stay in download mode), then starts the serial monitor and logs to `~/dev/NeuroEvo-logs/<ID>/`.

The Deck has four terminals, one board each, run from the repo root (`~/dev/NeuroEvo`, inside the `dev` box):
```
tools/flash.sh 1B88     # Ibby (player name "Vegeta")
tools/flash.sh 1024     # Loza (player name "Goku")
tools/flash.sh BAD4     # terminal "Gateway"  (gateway_headless; add --env gateway for the screen build)
                        # terminal "Commands": for git, pio test, tournament_log.py
tools/flash.sh 1434     # Laea, third node (node)
tools/flash.sh 6324     # Geza, fifth SuperMini, player node (env node)
tools/flash.sh 6374     # Geta, sixth SuperMini, player node (env node)
tools/flash.sh C2E8     # Czeb, second N16R8: ESP-NOW stress-test sender only (espnow_stress_n16r8, needs PR 55)
tools/flash.sh 8870     # Babito, N16R8 with the screen, on its COM/UART port (gateway_uart)
tools/flash.sh ADAC     # new N16R8 for the screen (gateway), see the channel note below before flashing
tools/flash.sh E170     # Eseven, Cardputer (cardputer_ttt; add --env gateway_cardputer for the stand-in gateway)
```
Options: `--env ENV` another PlatformIO env, `--no-monitor` stop after flashing, `--dry-run` print the commands without running them. Only the monitor, no flashing: `tools/monitor.sh <ID>` (the old names gateway, vegeta, goku still work there). Summary of a board's logs: `python3 tools/tournament_log.py ~/dev/NeuroEvo-logs/<ID>`. Older logs stay in the folders named gateway, vegeta and goku.
The table of boards is in `tools/boards.sh`: a new board is one new line there (and a row in `doc/hardware.md`).
If it says "port missing": check `ls /dev/serial/by-id/`; for permission errors run on the host (not in the box) `sudo chmod a+rw /dev/ttyACM*`.

**Raw commands (fallback, what the script runs).** Set `P` to the board's port, then:
```
P=/dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_<MAC>-if00
pio run -e ENV -t upload --upload-port $P
pio device monitor -e ENV --port $P
```
`<MAC>` and the default ENV per board: BAD4 `F8:5B:1B:8B:BA:D4` with `gateway_headless` (or `gateway` with screen; plug it into the port marked **USB**); 1B88 `8C:45:98:0C:1B:88` and 1024 `8C:45:98:0C:10:24` with `node` (or `fake_node`, a stand-in player); E170 `B8:1F:3F:6F:E1:70` with `cardputer_ttt` or `gateway_cardputer`; 1434 `8C:45:98:08:14:34` with `node`; 6374 `8C:45:98:0D:63:74` with `node`; 6324 `8C:45:98:0D:63:24` with `node`; C2E8 `F8:5B:1B:8B:C2:E8` with `espnow_stress_n16r8` (needs PR 55) (N16R8, native USB-JTAG like BAD4, the port marked **USB**); 8870 `P=/dev/serial/by-id/usb-1a86_USB_Single_Serial_5CF7038870-if00` with `gateway_uart` (N16R8 with the screen on its COM/UART port; a CH340/CH343 chip, so no MAC in the name, and the 8870 is the last four digits of that chip's serial number, not a MAC); ADAC `DC:0A:69:4D:AD:AC` with `gateway` (N16R8, port marked **USB**).
Only one gateway may be on at a time, or a node may join the wrong one: switch the Cardputer off or flash it back to the trainer.
Gateway serial keys: `s` status, `t` start a tournament now, `l` add a stand-in player, `a` play the arrival clip, `m` mute, `r` restart, `p` pacing on/off (1.6.9, on at boot), `q` parallel matches on/off (1.9.0, off at boot; two prelim matches at once, a traffic test), `W` then `W` again within 10 s: wipe every node (champion, rival model, name, settings; they restart from scratch; 1.8.3; holding BOOT for 5 s does the same), `h` help. Boot log to check: `[boot] gateway <version>` and `flash 16 MB, PSRAM 8192 KB`. Node serial: `s` status, `save`, `name Vegeta`, `vary 20`, `learn on|off`, `reset` twice. Cardputer: if the monitor hangs after a reset, Ctrl+C and start it again; without `-t upload`, `pio run` only builds. Flashing over USB removes M5Launcher if installed (NVS and the champion stay).

**Read a board's chip, flash, PSRAM and MAC** (with `P` set as above):
```
pio pkg exec -p tool-esptoolpy -- esptool.py --port $P flash_id
```

If an upload cannot connect, hold **BOOT** (G0 on the Cardputer) while plugging the board in, then upload again. A board flashed this way stays in download mode afterwards: press its reset button (or unplug and replug it) to start the new firmware. Until then its serial log stays silent.

## PC (native tests)
```
pio test -e native                  # all PC tests (VS Code: the flask "Test" button)
pio test -e native -f test_link     # one test folder only
pio test -e native -v               # also show the tests' printed output
```
Test folders: `test_engine`, `test_tictactoe`, `test_reference_match`, `test_link`, `test_gateway`, `test_gateway_link`, `test_gateway_tourney`, `test_schedule`, `test_power_report`, `test_node`, `test_gateway_sound`.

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
The board has two USB sockets, and the serial output goes out through only one of them, chosen when the firmware is built:
- **Port marked USB** (the chip's own USB, `usb-Espressif...` name, boards BAD4, C2E8 and ADAC): build `gateway` or `gateway_headless`. Serial runs over native USB (`ARDUINO_USB_CDC_ON_BOOT=1`).
- **Port marked COM/UART** (a CH340/CH343 chip, `usb-1a86...` name, board 8870): build `gateway_uart`. The same gateway with the screen, but Serial runs on the UART pins this socket is wired to. With the `gateway` build on this socket the upload works, but the monitor shows only the boot messages and then nothing.
```
pio run -e gateway -t upload            # gateway with 2.8" ILI9341 screen and XPT2046 touch (USB port)
pio run -e gateway_uart -t upload       # the same, for the COM/UART port (board 8870)
pio run -e gateway_headless -t upload   # gateway without a screen: everything on serial (USB port)
pio device monitor -e gateway
```
**Screen test while another gateway is running.** Two gateways on the same channel would both talk to the nodes. Build the test board on a channel the nodes don't use (they use 1):
```
PLATFORMIO_BUILD_FLAGS=-DGW_CHANNEL=11 tools/flash.sh ADAC
```
Flash it again without the variable to make it a real gateway, with the other gateway switched off.

Board 8870 on the Steam Deck: `tools/flash.sh 8870` (builds `gateway_uart`, uploads, waits for RESET, monitors and logs to `~/dev/NeuroEvo-logs/8870/`). Raw: `pio run -e gateway_uart -t upload --upload-port /dev/serial/by-id/usb-1a86_USB_Single_Serial_5CF7038870-if00`.

The firmware prints the flash and PSRAM sizes at boot (expect `flash 16 MB, PSRAM 8192 KB`). Touch calibration is saved in NVS, so `-t erase` makes it ask again; at the first start tap the three crosses. To calibrate again, hold a finger on the screen while the board starts.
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
pio run -e cardputer_ttt -e gateway -e gateway_uart -e gateway_cardputer -e node -e fake_node -e espnow_stress   # build several envs in one go
```
