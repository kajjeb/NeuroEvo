# Hardware list

Every board, part and machine used in the NeuroEvo projects. Keep it up to date as parts are bought.

**How to edit:** change the row, or copy a row and fill it in. Status is one of `owned`, `ordered`, `planned`, `maybe`.
Leave a cell empty when you don't know it. Prices in the currency you paid in, shipping included if you like (say so in Notes).
Projects are numbered as in the README: 0 engine, 1 Tic-Tac-Toe, 2 Bobiverse, 3 RT ADR (X-ray), 4 UT ADR (PAUT / TFM), 5 3D UT viewer (PC). "NDT" in a row means projects 3 and 4. Projects 3 to 5 moved to their own project on 2026-12-18; their rows stay here as a record and are no longer updated in this list.

## Boards

| Item | Role / project | Qty | Status | Where bought | Price | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| M5Stack Cardputer ADV (ESP32-S3) | 0: trainer and test bench (`cardputer_ttt`, `gateway_cardputer`) | 1 | owned | | | Runs the reference sketch. COM22 on the PC. Built-in screen 240x135, keyboard, speaker |
| ESP32-S3 N16R8 dev board | 1 and 2: gateway; 3, 4: NDT prototype | 5 | ordered | AliExpress | | 16 MB flash, 8 MB PSRAM. Keep GPIO 35-37 free (used by the PSRAM) |
| ESP32-S3 SuperMini (S3FH4R2) | 1: player nodes (2 needed); 2: Bobiverse probes | 5 | owned | AliExpress | | 4 MB flash, 2 MB PSRAM, no screen |
| M5Stack CoreP4X (ESP32-P4X) | 3, 4: NDT, after the S3 prototype | | planned | | | 32 MB PSRAM, 480x480 touch, no radio. Not for nodes or gateways (no ESP-NOW with official firmware) |
| Raspberry Pi 5 | 3, 4: NDT, step g | | maybe | | | Only if the ESP32 boards fall short |

## Identified boards

One row per physical board, read with esptool. **Label** = last 4 hex digits of the MAC (MAC = the board's hardware network address, also its ESP-NOW address); write it on a sticker on the board.

| Label | Board | Role | Chip | Flash | PSRAM | MAC | Read on | Port name on Linux / Steam Deck (`/dev/serial/by-id/...`) |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1B88 | ESP32-S3 SuperMini | 1: player node "Vegeta" | ESP32-S3 (QFN56) rev v0.2 | 4 MB embedded (XMC) | 2 MB embedded (AP_3v3) | `8c:45:98:0c:1b:88` | 2026-12-07 | `usb-Espressif_USB_JTAG_serial_debug_unit_8C:45:98:0C:1B:88-if00` |
| 1024 | ESP32-S3 SuperMini | 1: player node "Goku"; **broken 2026-12-21**: USB connector torn off, board out of use | ESP32-S3 (QFN56) rev v0.2 | 4 MB embedded (XMC) | 2 MB embedded (AP_3v3) | `8c:45:98:0c:10:24` | 2026-12-07 | `usb-Espressif_USB_JTAG_serial_debug_unit_8C:45:98:0C:10:24-if00` |
| BAD4 | ESP32-S3 N16R8 dev board | 1: gateway | ESP32-S3 | 16 MB (boot log) | 8 MB (boot log, 8192 KB) | `f8:5b:1b:8b:ba:d4` | 2026-12-09 | `usb-Espressif_USB_JTAG_serial_debug_unit_F8:5B:1B:8B:BA:D4-if00` (the port marked USB) |
| E170 | M5Stack Cardputer ADV | 0: trainer and test bench; 1: gateway for tests (`gateway_cardputer`) | ESP32-S3 rev v0.2 | 8 MB | none | `b8:1f:3f:6f:e1:70` | 2026-12-07 | `usb-Espressif_USB_JTAG_serial_debug_unit_B8:1F:3F:6F:E1:70-if00` |
| 6324 | ESP32-S3 SuperMini | 1: player node (fifth SuperMini) | not yet read with esptool | not yet read | not yet read | `8c:45:98:0d:63:24` | 2026-12-17 (from port name) | `usb-Espressif_USB_JTAG_serial_debug_unit_8C:45:98:0D:63:24-if00` |
| 1434 | ESP32-S3 SuperMini | 1: player node (third); was ESP-NOW stress test pair with 6374 (test finished) | not yet read with esptool | not yet read | not yet read | `8c:45:98:08:14:34` | 2026-12-12 (from port name) | `usb-Espressif_USB_JTAG_serial_debug_unit_8C:45:98:08:14:34-if00` |
| 6374 | ESP32-S3 SuperMini | 1: player node (sixth); was ESP-NOW stress test pair with 1434 (test finished, env `node` now) | not yet read with esptool | not yet read | not yet read | `8c:45:98:0d:63:74` | 2026-12-12 (from port name) | `usb-Espressif_USB_JTAG_serial_debug_unit_8C:45:98:0D:63:74-if00` |
| C2E8 | ESP32-S3 N16R8 dev board (second one) | ESP-NOW stress test sender only, env `espnow_stress_n16r8` (not a project gateway) | ESP32-S3 (not read yet) | 16 MB (N16R8 spec, not read yet) | 8 MB (N16R8 spec, not read yet) | `f8:5b:1b:8b:c2:e8` | 2026-12-12 (from port name) | `usb-Espressif_USB_JTAG_serial_debug_unit_F8:5B:1B:8B:C2:E8-if00` |
| 8870 | ESP32-S3 N16R8 dev board (the one with the screen) | 1: gateway with the 2.8 inch ILI9341 screen (env `gateway_uart`). The 8870 is the last four digits of its CH340/CH343 chip's serial number (`5CF7038870`), not a MAC | ESP32-S3 (not read yet) | 16 MB (N16R8 spec, not read yet) | 8 MB (N16R8 spec, not read yet) | not read yet (its by-id name has none) | 2026-12-14 (from port name) | `usb-1a86_USB_Single_Serial_5CF7038870-if00` (the port marked COM/UART) |
| ADAC | ESP32-S3 N16R8 dev board (new, for the screen) | 2: BobNet, the Bobiverse gateway (env `gateway` in the Bobiverse repository, from step 2c); its screen comes at step 2e. BAD4 stays the Project 1 gateway. 2.8 inch ILI9341, screen and touch tested 2026-12-23 with env `gateway` | ESP32-S3 rev v0.2 (esptool) | 16 MB (esptool) | 8 MB embedded (esptool) | `dc:0a:69:4d:ad:ac` | 2026-12-23 | `usb-Espressif_USB_JTAG_serial_debug_unit_DC:0A:69:4D:AD:AC-if00` (the port marked USB) |

### Board nicknames

Each board can have a short nickname close to its label, made by reading the digits as look-alike letters (3=E, 4=A, 1=I or L, 6=G, 7=T, 0=O, 8=B, 2=Z), in the style of Star Wars names (Finn from "FN-2187"). The label stays the real id in commands, logs and sticker; the nickname is only for talking about the board. **These names were chosen by kajjeb on 2026-12-16.** Since gateway 1.8.2 the gateway shows a known board under its nickname as the player name (screen, journal, stadium site), whatever name the node sends; the table is `lib/TttGateway/src/Nicknames.h` (matched on the last two MAC bytes = the label). A board not in the table keeps the name set with `name` on the node (see `doc/player-node.md`). Add a row to both when a new node arrives.

| Label | Nickname | Letters | Note |
| --- | --- | --- | --- |
| BAD4 | BAD4 | BADA | the Project 1 gateway referee; keeps its label and its job |
| 1B88 | Ibby | IBB | was "vegeta" (player name, unchanged) |
| 1024 | Loza | LOZA | was "goku" (player name, unchanged); board broken 2026-12-21 (USB connector torn off) |
| E170 | Eseven | E-17 | Cardputer |
| 8870 | Babito | BBTO | gateway with the screen; label is a chip serial, not a MAC |
| 1434 | Laea | LAEA | player node |
| 6374 | Geta | GETA | player node |
| C2E8 | Czeb | CZEB | second N16R8, stress-test sender |
| 6324 | Geza | GEZA | fifth SuperMini; 6=G, 3=E, 2=Z, 4=A; played the first 5-node tournament 2026-12-16 |


### How to identify a board

1. Plug the board in with a USB cable that carries data. A charge-only or bad cable gives "write timeout" or no port at all (a bad cable caused the timeouts on 2026-12-07).
2. Find its port.
   - **Linux and the Steam Deck:** `ls -l /dev/serial/by-id/`. Each ESP32-S3 shows up as `usb-Espressif_USB_JTAG_serial_debug_unit_<MAC>-if00`, pointing at a `ttyACMx` number. The by-id name never changes; the `ttyACMx` number can change every time you replug, so use the by-id path in commands. **On the Deck, `/dev/ttyACM0` is the Deck's own controller (`usb-Valve_Software_Steam_Deck_Controller...`): never flash it.**
   - **Windows:** `COMx` (Device Manager, or `pio device list`, which also shows the MAC in the hardware ID).
3. Read chip, flash, PSRAM and MAC (esptool = Espressif's flashing tool, shipped with PlatformIO):

   ```
   pio pkg exec -p tool-esptoolpy -- esptool.py --port /dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_8C:45:98:0C:1B:88-if00 flash_id
   ```

4. On the Steam Deck, if it says "permission denied", run `sudo chmod a+rw /dev/ttyACM*` (lasts until the board is unplugged).
5. Add a row above and stick the label on the board. Ready-to-copy flash and monitor commands per board are in `COMMANDS.md`, "Commands per board".

## Displays, audio and other parts

| Item | Role / project | Qty | Status | Where bought | Price | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| 2.8" ILI9341 TFT with XPT2046 touch | 1: gateway screen; 3, 4: NDT prototype screen | 1 | ordered | [AliExpress](https://a.aliexpress.com/_mtYurcJ) | | Screen and touch on separate SPI buses. Wiring in `doc/gateway-display.md` |
| Board to mount the display on the ESP32-S3 N16R8 | 1: gateway; 3, 4: NDT prototype | 1 | ordered | [AliExpress](https://a.aliexpress.com/_mr98y0F) | | |
| MAX98357A I2S amplifier breakout | 1f: gateway arrival sound | 1 | owned | [AliExpress](https://a.aliexpress.com/_mP9VDx5) | | Wiring in `doc/gateway-sound.md` (BCLK GPIO 4, LRC 5, DIN 6) |
| Speaker, 2 W | 1f: gateway arrival sound | 1 | owned | [AliExpress](https://a.aliexpress.com/_mM6gVP5) | | Neither speaker wire goes to GND |
| Speaker, 3 W | 1f: gateway arrival sound | 1 | owned | [AliExpress](https://a.aliexpress.com/_mM6gVP5) | | Same listing as the 2 W one |
| M5Stack Glass2 Unit (1.51" transparent OLED) | not assigned yet | 1 | ordered | [AliExpress](https://a.aliexpress.com/_mMLk7yB) | | Official M5Stack unit |
| Breadboards, 400-point | prototyping (for example the I2S amp) | 2 | owned | | | [Same kind on AliExpress](https://a.aliexpress.com/_mKoI6iJ). Quantity "a couple" |
| Jumper wire kit, 240 pieces (male-female, male-male, female-female; 10 and 20 cm) | prototyping; 1f: I2S amp to the display carrier (5 male-female) | 1 kit | owned | [Amazon.ca](https://www.amazon.ca/dp/B0BTT48V7P) | CA$15.99 | |
| Male pin header strips | soldering headers onto boards and breakouts | a bag | owned | | | |
| USB hub | powers and connects the boards | 1 | owned | | | [Similar one on AliExpress](https://a.aliexpress.com/_m01Z7A3) |
| microSD card | 0: M5Launcher apps on the Cardputer | 1 | owned | | | See COMMANDS.md, "Cardputer with M5Launcher" |
| Raspberry Pi AI HAT+ (or AI HAT+ 2) | 3, 4: NDT, step g | | maybe | | | Goes with the Raspberry Pi 5 |
| Raspberry Pi Touch Display 2 (7") | 3, 4: NDT, step g | | maybe | | | |
| SmartiPi Touch Pro 3 Large case | 3, 4: NDT, step g | | maybe | | | Holds the Pi 5 and the 7" display |

## Pinouts and compatibility

Pinout drawings and per-board notes live in the private `kajjeb/lab-notebook` repo, folder `hardware/pinouts/` (SuperMini, N16R8 DevKitC-1 in both layouts, the 2.8" display expansion board, Lonely Binary N16R8 and base). Link only; the facts below are the ones that matter for this project.

- **Display carrier fit.** The carrier takes the N16R8 clone layout with 21 pins per side. The Espressif DevKitC-1 layout has 22 pins per side in a different order and will not line up. The Lonely Binary N16R8 is also the 22-pin layout. This is the likely reason board 8870 was "not compatible" on 2026-12-14; count its pins per side to confirm.
- **Carrier wiring** (from the androidcrypto guide, matches PR 15, not yet metered): TFT CS 14, RST 21, DC 47, MOSI 45, SCK 3, MISO 46, backlight tied to 3.3 V; touch CLK 42, CS 1, DIN 2, DO 41. The OLED header shares GPIO 41/42 with touch, and the DHT11 and potentiometer default to GPIO 2/1, which clash with touch. The guide's DHT11 workaround uses GPIO 36, which is octal PSRAM on the N16R8: do not use it. The S1-S4 servo and KEY pins are not shown in any image.
- **Pins to avoid:** GPIO 35-37 on the N16R8 (octal PSRAM; free on the SuperMini), GPIO 19/20 (native USB), GPIO 43/44 (UART0), strapping pins 0, 3, 45, 46 (GPIO 45 must be low at reset), GPIO 48 (RGB LED), and ADC2 (GPIO 11-20), which cannot be read while ESP-NOW/Wi-Fi is on.
- **Waveshare ESP32-S3-Touch-LCD-1.54** (expected the week of 2026-12-21, not tested): ESP32-S3R8 with 16 MB flash and 8 MB PSRAM, 240x240 ST7789 touch screen (CST816), IMU, dual microphones and speaker codec, microSD, battery charging. Only I2C (GPIO 41/42) and UART (GPIO 43/44) pads are free; GPIO 48 is touch interrupt, not an RGB LED. A candidate all-in-one display for the gateway (1a, 1f) and for the BobNet gateway (2e). Full pinout in the private lab-notebook, `hardware/pinouts/waveshare-esp32-s3-touch-lcd-1.54.md` (written from Waveshare's docs; verify on the board).

## Development machines

| Item | Role / project | Qty | Status | Where bought | Price | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| Windows PC "Eli" | all: VS Code + PlatformIO, flashing | 1 | owned | | | |
| Steam Deck | all: second dev machine (Distrobox Ubuntu) | 1 | owned | | | With USB hub, monitor, keyboard and mouse. Setup in `doc/steam-deck-setup.md` |

## Totals

Add up the Price column by hand when you want a figure:

| Currency | Spent so far |
| --- | --- |
| | |
