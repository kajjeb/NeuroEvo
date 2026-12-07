# Terminal commands

PlatformIO commands to test, build, flash and watch each firmware. Run them in the repository root (the VS Code terminal opens there). The same commands work on the Windows PC and on the Steam Deck (inside the Distrobox box).

Envs marked **(PR 11)** exist only on branch `step1b-gateway-espnow` until PR 11 merges into main.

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

If an upload cannot connect, hold **BOOT** (G0 on the Cardputer) while plugging the board in, then upload again.

## PC (native tests)
```
pio test -e native                  # all PC tests (VS Code: the flask "Test" button)
pio test -e native -f test_link     # one test folder only
pio test -e native -v               # also show the tests' printed output
```
Test folders: `test_engine`, `test_tictactoe`, `test_reference_match`, `test_link`, `test_gateway`, `test_gateway_link`, `test_gateway_sound`.

`native` is the default environment. A plain `pio run` (the VS Code Build button) only builds the placeholder in `src/native/`; it does not run the tests.

## M5Stack Cardputer
Shows up as COM22 on the Windows PC.
```
pio run -e cardputer_ttt -t upload      # Tic-Tac-Toe trainer (keys: W train/watch, B benchmark, S save, R R reset)
pio run -e gateway_cardputer -t upload  # (PR 11) headless gateway on the Cardputer, serial only, for testing
pio run -e fake_node -t upload          # (PR 11) stand-in player node; runs on any ESP32-S3
pio device monitor -e cardputer_ttt     # serial log ([mem] line every 10 s)
```

## Cardputer with M5Launcher (several firmwares side by side)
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

**Do not flash over USB while Launcher is on the Cardputer.** `pio run -e cardputer_ttt -t upload` writes our own bootloader and partition table, which removes Launcher and every installed app (the NVS data stays). `-t erase` wipes everything, NVS included. To go back to Launcher after a USB flash, reinstall it from M5Burner or https://bmorcelli.github.io/Launcher/.

## ESP32-S3 N16R8 gateway
Plug into the port labelled **USB** (not COM/UART): serial runs over the native USB port.
```
pio run -e gateway -t upload            # gateway with 2.8" ILI9341 screen and XPT2046 touch
pio run -e gateway_headless -t upload   # (PR 11) same gateway without a screen: everything on serial
pio device monitor -e gateway
```
The firmware prints the flash and PSRAM sizes at boot. Touch calibration is saved in NVS, so `-t erase` makes it ask again.
Sound: on the serial monitor, `a` plays the arrival clip and `m` turns sound on/off. Wiring and making clips: `doc/gateway-sound.md`.

## ESP32-S3 SuperMini player nodes
The real node firmware (env `node`, folder `src/node/`) comes in step 1c. Until then, flash the stand-in node:
```
pio run -e fake_node -t upload --upload-port PORT   # (PR 11)
pio device monitor -e fake_node --port PORT
```
With two nodes and a gateway plugged in, name the port every time (see "Choosing the port").

## Before a pull request
```
pio test -e native
pio run -e cardputer_ttt -e gateway     # build several envs in one go
```
