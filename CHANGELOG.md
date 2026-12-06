# Changelog

One line per firmware version: `version  date  firmware: what changed`. The scheme is in the README under "Firmware versions".

## 0: engine and Cardputer trainer (`src/cardputer_ttt`)
- 0.0.0  2026-12-06  cardputer_ttt: first numbered version. Library engine, two-core training (C key), -O2 build, champion saved at once on the phase change, timing keys T and D. Version shown in the screen header and on serial at boot.

## 1: Tic-Tac-Toe gateway (`src/gateway`)
- 1.1.0  2026-12-06  gateway: first numbered version. Step a: board and score on the ILI9341, XPT2046 touch with 3-tap calibration, DEMO and TOUCH stand-in players. Not yet checked on the board. Version shown under the panel and on serial at boot.
