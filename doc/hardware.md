# Hardware list

Every board, part and machine used in the NeuroEvo projects. Keep it up to date as parts are bought.

**How to edit:** change the row, or copy a row and fill it in. Status is one of `owned`, `ordered`, `planned`, `maybe`.
Leave a cell empty when you don't know it. Prices in the currency you paid in, shipping included if you like (say so in Notes).
Projects are numbered as in the README: 0 engine, 1 Tic-Tac-Toe, 2 Bobiverse, 3 NDT.

## Boards

| Item | Role / project | Qty | Status | Where bought | Price | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| M5Stack Cardputer ADV (ESP32-S3) | 0: trainer and test bench (`cardputer_ttt`, `gateway_cardputer`) | 1 | owned | | | Runs the reference sketch. COM22 on the PC. Built-in screen 240x135, keyboard, speaker |
| ESP32-S3 N16R8 dev board | 1 and 2: gateway; 3: NDT prototype | 5 | ordered | AliExpress | | 16 MB flash, 8 MB PSRAM. Keep GPIO 35-37 free (used by the PSRAM) |
| ESP32-S3 SuperMini (S3FH4R2) | 1: player nodes (2 needed); 2: Bobiverse probes | 5 | owned | AliExpress | | 4 MB flash, 2 MB PSRAM, no screen |
| M5Stack CoreP4X (ESP32-P4X) | 3: NDT, after the S3 prototype | | planned | | | 32 MB PSRAM, 480x480 touch, no radio. Not for nodes or gateways (no ESP-NOW with official firmware) |
| Raspberry Pi 5 | 3: NDT, step g | | maybe | | | Only if the ESP32 boards fall short |

## Displays, audio and other parts

| Item | Role / project | Qty | Status | Where bought | Price | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| 2.8" ILI9341 TFT with XPT2046 touch | 1: gateway screen; 3: NDT prototype screen | 1 | ordered | [AliExpress](https://a.aliexpress.com/_mtYurcJ) | | Screen and touch on separate SPI buses. Wiring in `doc/gateway-display.md` |
| Board to mount the display on the ESP32-S3 N16R8 | 1: gateway; 3: NDT prototype | 1 | ordered | [AliExpress](https://a.aliexpress.com/_mr98y0F) | | |
| MAX98357A I2S amplifier breakout | 1f: gateway arrival sound | | ordered | [AliExpress](https://a.aliexpress.com/_mP9VDx5) | | Wiring in `doc/gateway-sound.md` (BCLK GPIO 4, LRC 5, DIN 6) |
| Speaker, 1 W | 1f: gateway arrival sound | 1 | ordered | [AliExpress](https://a.aliexpress.com/_mM6gVP5) | | Neither speaker wire goes to GND |
| Speaker, 3 W | 1f: gateway arrival sound | 1 | ordered | [AliExpress](https://a.aliexpress.com/_mM6gVP5) | | Same listing as the 1 W one |
| M5Stack Glass2 Unit (1.51" transparent OLED) | not assigned yet | 1 | ordered | [AliExpress](https://a.aliexpress.com/_mMLk7yB) | | Official M5Stack unit |
| Breadboards | prototyping (for example the I2S amp) | 2 | owned | | | [Same kind on AliExpress](https://a.aliexpress.com/_mKoI6iJ). Quantity "a couple" |
| USB hub | powers and connects the boards | 1 | owned | | | [Similar one on AliExpress](https://a.aliexpress.com/_m01Z7A3) |
| microSD card | 0: M5Launcher apps on the Cardputer | 1 | owned | | | See COMMANDS.md, "Cardputer with M5Launcher" |
| Raspberry Pi AI HAT+ (or AI HAT+ 2) | 3: NDT, step g | | maybe | | | Goes with the Raspberry Pi 5 |
| Raspberry Pi Touch Display 2 (7") | 3: NDT, step g | | maybe | | | |
| SmartiPi Touch Pro 3 Large case | 3: NDT, step g | | maybe | | | Holds the Pi 5 and the 7" display |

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
