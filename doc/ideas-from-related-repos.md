# Ideas from related repos

Survey of kajjeb's GitHub repos and of repos he once forked (December 2026), grouped by project step.
Links point to the original repos: kajjeb's forks held no changes of his own and are being removed (see "Former forks" at the end).
These are ideas to borrow, not decisions: each one still gets decided when its step starts.
Read the other repos at `raw.githubusercontent.com/<owner>/<repo>/HEAD/<file>`.

## Closest model: microcontroland
branbriere's [microcontroland](https://github.com/branbriere/microcontroland) (site) and
[microcontroland-data](https://github.com/branbriere/microcontroland-data) (raw data and docs, see `documentation/architecture.en.md`).
It already runs much of our plan:
- An ESP32-S3 N16R8 gateway and 6 ESP32-S3 nodes over ESP-NOW. Each node runs 20 small neural networks (81 connections each).
- The gateway keeps the clock: every hour it sends a TICK, and each node answers with its state.
- The core logic is in a hardware-free `lib/mcl_core`, tested on the PC (multi-year simulation). The same split as our `lib/`.
- Every evening the gateway writes a newspaper (French and English) and publishes it to GitHub Pages in one commit through the GitHub Git Data API. There is no backend server.
- Its firmware is not published. Only the docs and data are.
- Deeper notes from its data (9-6-3 int8 citizens, measured radio and failure rates, daily file format): `doc/microcontroland-notes.md`.

## Step 2a: gateway display
- [ESP32_S3_Development_Board_Ultimate_Guide](https://github.com/AndroidCrypto/ESP32_S3_Development_Board_Ultimate_Guide) (androidcrypto): same pins as `doc/gateway-display.md`.
  Caution: GPIO 1 (T_CS) and 2 (T_DIN) are shared with the board's potentiometer and DHT11 jumpers. Leave those jumpers off.
  Its sketch `Esp32_S3_DevBoard_Tft_Ili9341_TouchCalibration_v02` gives raw touch min/max to compare with our calibration.
- [XPT2046_Touchscreen](https://github.com/PaulStoffregen/XPT2046_Touchscreen): library option if the bit-banged touch driver gives trouble. `ts.begin(SPI1)` runs it on a second SPI bus.
- [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI): has `Setup70b_ESP32_S3_ILI9341.h`, but needs its setup files edited. We stay with LovyanGFX unless it misbehaves.
- [ESP32_S3_ST7789_Starter](https://github.com/AndroidCrypto/ESP32_S3_ST7789_Starter): wiring for a 2" ST7789 screen on a SuperMini (HSPI, pins 9-14), if the nodes ever get a screen.

## Steps 2b and 2d: ESP-NOW
From M5PORKCHOP's "PigSync" (a Cardputer project; take the sync design only, the rest is a WiFi attack tool):
- Encrypted unicast (ESP-NOW PMK/LMK keys), so no other device can spoof a move or a result.
- Chunked transfer for larger messages: 238-byte pieces, each with a sequence number, a CRC32 check and an ACK, 5 retries. This fits the planned post-tournament log report (protocol v2).
- Idle "beacon" packets with status (battery, mood, uptime). Similar to our timed status reports.
- A HELLO handshake that hands out a session token, so a node that reboots mid-tournament is noticed.

From microcontroland:
- The gateway sets the tempo with a TICK, which matches our plan.
- It saves each hour to flash so a restart loses nothing, and uses a watchdog plus a weekly reboot.
- Missing data is stored as `null`, never as 0. A lost packet stays visible.

## Steps 2c and 2e: node learning
- [diwa](https://github.com/nthnn/diwa): float networks trained by backpropagation. It does not fit our int8 evolution, but could serve as a supervised baseline (for example, trained on solver moves).
- [esp32-ai](https://github.com/slvDev/esp32-ai): puts each part of a model in SRAM, PSRAM or flash, depending on how often it is read. Idea: keep big tables, such as the phase-2 random-score tables, in the N16R8 gateway's PSRAM.

## Step 2f: retro display and journal with bravado
- microcontroland: all sentences are written in advance, and the day's results pick which ones get printed. Four "journalist" citizens sign articles in a style that follows their mood that day. That gives emotional bravado on the device itself, with no LLM.
- M5PORKCHOP mood system: a mood score from -100 to +100 and a short-term momentum that fades within about 30 s. It drives 7 avatar states (neutral, happy, excited, hunting, sleepy, sad, angry) and on-screen weather. Model for a node's swagger: win streaks raise it, losses lower it. It sets the journal's tone and the retro display.

## Step 2g: "intranet café" results site
microcontroland's site is a possible pattern:
- A static GitHub Pages site: daily issue, archives, RSS feed, plain-text `journal.txt`, French and English.
- The gateway commits straight to the site repo (GitHub Git Data API, one commit per issue). This may replace the Render/Railway/Supabase backend. The catch: a GitHub token has to live on the gateway.
- A separate data repo holds the raw daily files, with a manifest of SHA-256 checksums.
- Facts (raw data) and the story told about them (the journal) are always kept apart.
- GitHub's [skills/github-pages](https://github.com/skills/github-pages) course: the Pages exercise kajjeb did.

## Project 2: Bobiverse probes
Since 2026-12-08 Project 2 is planned in its own repository; [its `doc/plan.md`](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-/blob/main/doc/plan.md) gathers the points below. The site's star map uses its own list of real stars (`data/stars.json` there), not the bobiverse-map data, so the CC BY-SA licence is not needed.
- [Von-Neumann-probe-Bobiverse-](https://github.com/kajjeb/Von-Neumann-probe-Bobiverse-) (kajjeb's own): the full roadmap. A 2D space sim, a fleet over ESP-NOW, a genetic algorithm, Preferences saves, BobNet's hourly web map with flight trails on GitHub Pages, the 9-6-3 explore/travel/replicate network, then guppies, planets and trade.
- [bobiverse-map](https://github.com/thunfischtoast/bobiverse-map): a single HTML file with a canvas star map on real coordinates, a timeline slider, Bobs moving between stars and colours by lineage. A ready-made base for the BobNet site. Its licence is CC BY-SA 4.0, so anything built on it must use the same licence.
- microcontroland's citizens report fear, anger and satisfaction. Similar to the Bob personality inputs.
- Decided 2026-12-28: the last two inputs are ore and mood; ambition, ego, curiosity and brotherhood are fixed at birth.
- Planned for step 2j (first noted 2026-12-08): a tiny LLM on the ESP32-S3 as an on-board journal writer. A 28.9M-parameter language model runs at about 10 tokens/s on an S3 with 8 MB PSRAM and 16 MB flash (the N16R8 class): [slvDev/esp32-ai](https://github.com/slvDev/esp32-ai) (MIT), [Hackster news](https://hackster.io/news/running-a-28-9m-parameter-llm-on-an-8-microcontroller-173f1f370708).
  - How it fits: 4-bit weights (about 15 MB in all); per-layer embeddings, a big lookup table left in flash and read in pieces of about 450 bytes per token; work split between the fast internal SRAM and the PSRAM.
  - Use for project 2: BobNet writes the journal entries on board, after retraining on probe journal entries (untested). The SuperMini probes are too small for it. The author has run it on an N16R8, including a copy they trained themselves.
  - Rule check: MIT licence, but custom inference code, not ESP-DL or TFLite Micro. To check first: whether the model fits in flash beside BobNet's own firmware.

## Projects 3 and 4: NDT defect recognition
- kajjeb's early stub ESP32-RT-ANN-ndt-evaluation is no longer public. NDT work lives in a separate private repo (see the README).
- [yolov5](https://github.com/ultralytics/yolov5): training on the PC, with export to int8 TFLite. A small classifier fits the ESP32-S3 better than YOLO detection. Not usable as is: Ultralytics YOLO is AGPL, and projects 3 and 4 take permissive licences only.
- esp32-ai (above): the memory split for models larger than SRAM.

## From kajjeb's Chrome bookmarks (AI folder)
Links saved in Chrome that the repo survey above did not cover. Microcontrôland, the androidcrypto guide and the Bobiverse map are in there too, and already covered above.
- Step 1, engine: [espressif/esp-nn](https://github.com/espressif/esp-nn) has Espressif's int8 kernels optimised for the S3 (fully connected layers included). They might speed up the `Mlp` forward pass. Measure on the board first: our PC speed tests have misled us before.
- Steps 2b and 2d, ESP-NOW: the official [ESP_NOW_Serial example](https://github.com/espressif/arduino-esp32/blob/master/libraries/ESP_NOW/examples/ESP_NOW_Serial/ESP_NOW_Serial.ino) uses the `ESP_NOW` class from arduino-esp32 v3. Check `lib/TttLink` against that API before writing the node firmware. Also see the [ESP-IDF ESP-NOW reference](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/network/esp_now.html).
- Every hardware step: [GPIOViewer](https://www.hackster.io/news/charles-giguere-s-gpioviewer-library-gives-you-x-ray-vision-into-espressif-esp32-based-proj) shows live pin states in a browser over WiFi. It helps when touch or SPI pins misbehave on the gateway. Use it only in a debug build, because it needs WiFi.
- Project 3, NDT:
  - [Hena et al. 2023, Sensors](https://pmc.ncbi.nlm.nih.gov/articles/PMC10181732/): U-Net on 512x512 crops of digital X-rays of aluminium plates, about 2,700 images, mean IoU around 0.95. The model worked less well on image quality it had not been trained on, so the training data must cover the image quality seen in the field.
  - [arXiv 2506.22513](https://arxiv.org/abs/2506.22513): a modified U-Net trained on 223 aircraft weld radiographs plus synthetic defects. Small datasets can work if they are augmented.
  - [espressif/esp-dl](https://github.com/espressif/esp-dl): Espressif's int8 deep-learning runtime. It is the alternative to TFLite Micro for running the small CNN.
  - Both papers segment the whole image on a PC. On the S3, a small classifier on tiles fits better. The open questions (image size, classes, labelled data) still decide this.
- Project 3, possible step after the CoreP4X (2026-12-06, not decided): a Raspberry Pi 5 build, if the ESP32 boards are too small for the images or the accuracy needed.
  - No single package has a Pi 5, an AI HAT+ 2 and a screen. Closest: the [AI HAT+ 2 Starter Kit](https://www.pishop.us/product/raspberry-pi-ai-hat-2-starter-kit/) (Pi 5 8 GB, AI HAT+ 2, case, PSU, cooler, camera, card; about US$462, no screen). Add the official 7" Touch Display 2.
  - Case: [SmartiPi Touch Pro 3](https://smarticase.com/products/smartipi-touch-pro-3) with the Large 45 mm back cover (US$44.99), made for the Pi 5 and Touch Display 2, with room and mounts for a HAT. No page confirms the AI HAT+ by name; the Pi 5 + Active Cooler + 16 mm stacking header + HAT should fit, but check the CAD files or ask SmartiPi first. The display takes power from the GPIO pins, so an extended GPIO header is needed with a HAT.
  - [AI HAT+ 2](https://www.raspberrypi.com/products/ai-hat-plus-2/) (Hailo-10H, 8 GB, US$200) mainly adds RAM for generative AI; for vision it performs about like the cheaper 26 TOPS AI HAT+, which is probably enough for NDT.
  - Gains: far more RAM and speed, same Python/ONNX/TFLite tools as the PC, room for a U-Net like the papers above. Costs: Pi prices rose several times in 2026; full Linux needs its own offline hardening (disk encryption, WiFi and Bluetooth off), with no ESP32-style secure boot out of the box.
- Not used: VeerDev-hub/Play-Tic-Tac-Toe-ESP32 (one board serving phones over WiFi, with no ESP-NOW and no network), FrozenAssassine/NeuralNetwork-Arduino and Diwa (float networks trained by backpropagation), voice and LLM robots (ElatoAI, Project_Emily, tiny-engineer, ScriptO, PycoClaw).

## Not used
[jetpax/pycoclaw](https://github.com/jetpax/pycoclaw) (LLM agents that need a cloud model), GitHub's hello-world and communicate-using-markdown exercises.

## Former forks
kajjeb forked these repos in late 2026 to keep track of them. None of the forks held commits of his own (checked 2026-12-09: 0 commits ahead of the original), so the original is the place to read them. Starring the original keeps it in kajjeb's GitHub Stars list.

| Fork | Original | Licence | Why it was kept |
|---|---|---|---|
| microcontroland | [branbriere/microcontroland](https://github.com/branbriere/microcontroland) | none stated | Site of the closest model to our plan (gateway + S3 nodes, hourly TICK, nightly journal) |
| microcontroland-data | [branbriere/microcontroland-data](https://github.com/branbriere/microcontroland-data) | MIT | Its raw data and architecture docs; notes in `doc/microcontroland-notes.md` |
| ESP32_S3_Development_Board_Ultimate_Guide | [AndroidCrypto/ESP32_S3_Development_Board_Ultimate_Guide](https://github.com/AndroidCrypto/ESP32_S3_Development_Board_Ultimate_Guide) | MIT | Pins and touch calibration of the gateway board (step 1a) |
| ESP32_S3_ST7789_Starter | [AndroidCrypto/ESP32_S3_ST7789_Starter](https://github.com/AndroidCrypto/ESP32_S3_ST7789_Starter) | MIT | ST7789 screen wiring on a SuperMini, if nodes get a screen |
| TFT_eSPI | [Bodmer/TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) | FreeBSD + MIT parts | Fallback display library (we use LovyanGFX) |
| XPT2046_Touchscreen | [PaulStoffregen/XPT2046_Touchscreen](https://github.com/PaulStoffregen/XPT2046_Touchscreen) | none stated | Fallback touch driver |
| M5PORKCHOP | [0ct0sec/M5PORKCHOP](https://github.com/0ct0sec/M5PORKCHOP) | MIT | PigSync ESP-NOW design and mood system ideas (steps 1b, 1d, 1f) |
| diwa | [nthnn/diwa](https://github.com/nthnn/diwa) | MIT | Float backprop network, possible supervised baseline |
| esp32-ai | [slvDev/esp32-ai](https://github.com/slvDev/esp32-ai) | MIT | SRAM/PSRAM/flash split for models |
| pycoclaw-Jetpax | [jetpax/pycoclaw](https://github.com/jetpax/pycoclaw) | none stated | MicroPython LLM agents (not used) |
| bobiverse-map | [thunfischtoast/bobiverse-map](https://github.com/thunfischtoast/bobiverse-map) | CC BY-SA 4.0 | Star map + timeline idea for the BobNet site (Project 2) |
| yolov5 | [ultralytics/yolov5](https://github.com/ultralytics/yolov5) | AGPL-3.0 | PC training reference; not usable for Projects 3-4 (AGPL) |

## Direction
A "living world on cheap boards": many small networks on S3 nodes, a gateway that keeps the clock and turns raw results into stories with personality, and a static website that tells those stories.
