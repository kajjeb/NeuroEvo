# NeuroEvo

Neuroevolution of small integer neural networks on ESP32-S3: a hardware-free C++ engine (`lib/NeuroEvo/`) and
Project 1, Tic-Tac-Toe player nodes and a gateway that talk over ESP-NOW. Project 2 (Bobiverse probes) lives in
[kajjeb/Von-Neumann-probe-Bobiverse-](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-).

`README.md` has the layout, status and next steps, `doc/glossary.md` the short names.

## Build, test, flash

PlatformIO, from the repository root. [COMMANDS.md](COMMANDS.md) has every board, port and serial key.

```
pio test -e native                  # all PC tests
pio test -e native -f test_link     # one test folder
pio run -e cardputer_ttt -e gateway -e gateway_uart -e gateway_cardputer -e node -e fake_node -e espnow_stress
tools/flash.sh <ID>                 # build, flash and monitor one board (Linux; IDs in tools/boards.sh)
```

Run the first and third before a pull request: this repository has no CI. A plain `pio run` only builds the PC
placeholder. Flashing needs the board plugged in, so the owner does it.

## Rules to check in a review

**Public repository**
- Refer to the owner as "kajjeb" or "the author", never by real name: in files, commit messages and pull requests.
- No secrets. WiFi details and the GitHub token stay in `src/gateway/Secrets.h` (git-ignored) or on the board.
- MIT licence.

**Code**
- `lib/` is hardware-free (no Arduino or M5 includes), so it runs in the PC tests. Hardware sits behind small
  interfaces; the exceptions are `lib/EspNowRadio/` and `PreferencesStorage.h`.
- No hand-written assembly. Standard code and official libraries, so it runs on any board.
- Keep files small and readable. Comments say why, not what.
- A short name or abbreviation gets a plain-language comment where it is declared, and a new term goes in
  `doc/glossary.md`.
- Logic gets a PC test in `test/`. Speed and memory claims come from a measurement on the board, not the PC.
- The Bobiverse repository builds against these `lib/` folders: `NeuroEvo`, `TttLink`, `EspNowRadio`,
  `GatewayUi`, `GatewaySound`, `TicTacToe`. A change to their interface must not break it.

**Network and training**
- Weights are trained on each node and never sent over ESP-NOW, only small messages (250 bytes at most).
- One ESP-NOW send in flight: send the next only after the send callback. Keep traffic low; fast unpaced sends
  wedged the S3 with `ESP_ERR_ESPNOW_NO_MEM`.
- Weights are int8 clamped to +-127, scores use int32 arithmetic.

**Versions and branches**
- A firmware change raises `FW_VERSION` in its `main.cpp` (`<project>.<step>.<n>`) and adds a line to
  `CHANGELOG.md`, in the same pull request.
- `kDataVersion` changes only when the format of the data saved in flash changes.
- Branches: `step<number><letter>-<topic>` (`step0-`, `step1a-` to `step1h-`), or `misc-<topic>`.
