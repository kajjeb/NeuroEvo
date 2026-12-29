# Gateway display, project 1 step a

Firmware: `src/gateway/` (env `gateway`). Screen logic: `lib/GatewayUi/` (tested on the PC in `test/test_gateway/`).

## What it does
Retro arcade look (steps 1f and 1h, gateway 1.9.3), 320x240 landscape, drawn by `lib/GatewayUi/src/RetroView.cpp` from a plain `View` that `lib/TttGateway/src/ScreenModel.h` fills.
- **Header:** title, what is on ("PRELIM ROUND 3/5", "SEMIFINAL", "STANDBY"), nodes joined, ESP-NOW channel, firmware version.
- **Top:** the board on the left (3 x 44 px cells, X green, O magenta, winning three in yellow) and the two fighters of the match on the right, with a bar and number for their match points (win 2, draw 1) and the games played.
- **Bottom:** standings of up to five players, with the one resting; during the playoffs, the bracket.
- **After a tournament** that ran to its end: the champion screen, until a tap or the next tournament.
- **Speed:** tournaments run at full speed and the screen is repainted about 7 times a second, so not every move is seen. **Tap the board** to slow play down (0.6 s a move) for one minute, or tap again to stop. The minute limit keeps a slow spell from eating the tournament's 20-minute limit.
- With `parallelMatches` on, the screen follows the first of the two matches.
- Two touch buttons at the bottom right: **START** (tournament now; needs two players) and **+BOT** (adds a stand-in player that runs inside the gateway, two at most).
- Tournaments with stand-in players are not uploaded to the results site.
- Touch calibration: on the first boot (or when you hold a finger on the screen while it starts) the gateway shows three crosses, top-left, top-right and bottom-left. Tap the centre of each. It works out which touch axis is which and saves the result in flash (NVS namespace `gw_touch`). Taps that cannot be right (the same spot twice, a diagonal slip) are refused and it asks again.
- Serial (115200, native USB port) prints every tap with raw and screen coordinates, the calibration, and every result.

## Pins
From the buyer comment in [`Artificial Neural Network/ESP32-S3/README.md`](https://github.com/kajjeb/Tic-tac-toe/blob/main/Artificial%20Neural%20Network/ESP32-S3/README.md) in the Tic-tac-toe repo; the same pins are in androidcrypto's TFT_eSPI setup and sketches for this board (`Setup802_ESP32_S3_DEV_ILI9341_240x320.h` in AndroidCrypto/ESP32_S3_Development_Board_Ultimate_Guide).

| Display (SPI2, LovyanGFX) | GPIO | Touch (bit-banged, own pins) | GPIO |
|---|---|---|---|
| SCLK | 3 | T_CLK | 42 |
| MOSI | 45 | T_CS | 1 |
| MISO | 46 | T_DIN | 2 |
| CS | 14 | T_DO | 41 |
| DC | 47 | T_IRQ | not connected (polled) |
| RST | 21 | | |
| Backlight | 9 (high = on) | | |

## What the references confirmed
androidcrypto's guide and calibration sketch for this exact board ([AndroidCrypto/ESP32_S3_Development_Board_Ultimate_Guide](https://github.com/AndroidCrypto/ESP32_S3_Development_Board_Ultimate_Guide); the Medium article itself could not be fetched here):
- Display and touch pins: same as above.
- Colours: no inversion, default colour order. Now set that way rather than guessed.
- Touch raw range measured there: X about 408..3741, Y about 365..3860, finger pressure about 400..2500. Used as the defaults before calibration; pressure threshold lowered from 400 to 300.
- They drive the touch with the XPT2046_Touchscreen library on a second hardware SPI port; the buyer comment used bit-bang. Both are separate from the display bus. This firmware bit-bangs, which needs no second SPI port.
- Their sketches run portrait with rotation 2, so the screen's "up" for this board is known: landscape is rotation 1 or 3.
- Backlight: the guide wires the display's LED pin to 3.3 V (always on) and its TFT_eSPI setup has no backlight pin; the buyer comment says GPIO 9, high = on. The firmware still drives GPIO 9, which does no harm if the backlight is wired to 3.3 V on your board.
- Pin clash warning from the guide: the board's DHT11 and potentiometer headers use GPIO 2 and GPIO 1, which are also T_DIN and T_CS, and the OLED header uses GPIO 41 and 42 (T_DO, T_CLK). Leave those headers unused (or move them by jumper, as the guide does) or the touch stops working.

## Checked on the board (ADAC, 2026-12-23)
1. **Rotation** 1 is the right way up (`DISPLAY_ROTATION` in `src/gateway/Screen.cpp`). Each rotation keeps its own calibration.
2. **Touch pressure** threshold 300 (`Xpt2046::read`). Missed taps: lower it. Taps with no finger: raise it. Every tap prints its z value.
3. **Serial port**: `ARDUINO_USB_CDC_ON_BOOT=1` sends Serial to the port labelled USB (androidcrypto also enables USB CDC on boot). On the COM/UART port use env `gateway_uart` (CDC off), as board 8870 does.
