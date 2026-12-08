# Glossary: the words and short names used in the code

The code uses short names and a few C++ habits that are hard to guess if you
have not seen them before. This page explains them in plain words. The source
files also explain their own names in comments, so you can read either.

## How names are built (C++ habits used here)

| You see | It means |
|---|---|
| `kSomething` | A constant: a value fixed when the code is compiled, never changed while running. The `k` is only a naming habit (from Google's C++ style). `kMu`, `kDataVersion`, `kWinLines`. |
| `something_` (ends with `_`) | A private variable inside a class. Only that class's own functions touch it. `parents_`, `buf_`, `busy_`. |
| `Thing<A, B, C>` | A *template*: one piece of code written once, then built for the sizes in the angle brackets. `Mlp<18, 16, 9>` is the network code built for 18 inputs, 16 hidden neurons and 9 outputs. Each size makes its own copy at compile time, so there is no cost at run time. |
| `namespace neuroevo { ... }` | A family name for a group of functions and types, so two libraries can both have a `Genome` without a clash. You write `neuroevo::Genome` or `ttt::Genome` to say which one. Families here: `neuroevo` (engine), `ttt` (Tic-Tac-Toe), `tttlink` (ESP-NOW messages and the node side of the link), `tttgw` (gateway side of the link), `tttnode` (player node), `gwui` (gateway screen). |
| `constexpr` | "Work this out at compile time." Used for constants and small sizes. |
| `static` in front of a function or variable in a `.cpp` file | Visible only inside that file. |
| `static` inside a class | Belongs to the class itself, not to one object. `Mlp::forward()` is called as `Net::forward(...)` without making an `Mlp`. |
| `struct` / `class` | Both make a new type with fields. By habit, `struct` is used for plain data and `class` when the data is private and reached through functions. |
| `void* ctx` | A pointer to "anything". The engine passes it back to your fitness function untouched, and your function turns it back into what it really is (`*(Context*)ctx`). This keeps the engine free of game knowledge. |
| callback | A function you hand to another piece of code, which calls it later. The fitness function is a callback: the engine calls it to score each child. |
| `virtual ... = 0` | An *interface*: a list of functions with no body. Another class fills them in. `Storage` is filled in by `PreferencesStorage` (ESP32 flash) and `MemoryStorage` (PC tests). That is how the engine stays hardware-free. |
| `override` | "This function fills in one from the interface." The compiler checks the spelling. |
| `int8_t`, `int16_t`, `int32_t`, `uint32_t` | Integers with a fixed size: 8, 16 or 32 bits. `u` means unsigned (no negative values). `int8_t` holds -128..127. |
| `size_t` | An unsigned integer for sizes and counts. |
| `std::atomic<int>` | A number two CPU cores can update at the same time without losing a count. |

## Units and number suffixes

| Suffix | Meaning |
|---|---|
| `Ms` / `ms` | milliseconds (`kRetryMs`, `lastSaveMs`) |
| `Us` / `us` | microseconds (`fitUs`) |
| `S` | seconds (`uptimeS`) |
| `Kb` | kilobytes (`freeHeapKb`) |
| `Pct` | percent |
| `Mv` / `mV` | millivolts, 1/1000 of a volt (`batteryMv = 3900` is 3.9 V) |
| `10` at the end, like `gensRate10` | the value times 10, so one decimal can be shown without floating point. `gensRate10 = 25` means 2.5 generations per second. |
| `Permille` | per thousand (1/1000). 5 permille = 0.5 percent. |

## The network (Mlp.h)

| Name | Meaning |
|---|---|
| **MLP** | *Multi-Layer Perceptron*: the classic small neural network. Inputs feed a layer of hidden neurons, which feed the output neurons. Every neuron is connected to every neuron of the layer before. "Perceptron" is the old name for one artificial neuron. |
| `IN`, `HIDDEN`, `OUT` | How many inputs, hidden neurons and outputs. Written as IN-HIDDEN-OUT: tic-tac-toe is 18-16-9, the Bobiverse probe and the microcontroland citizen are 9-6-3. |
| neuron | Adds up each input times its weight, adds its bias, and passes the total on. |
| weight | How strongly one input pushes a neuron, up (positive) or down (negative). |
| bias | A neuron's own offset, added whatever the inputs are. |
| ReLU | *Rectified Linear Unit*: the hidden neurons' rule "if the total is negative, output 0, otherwise output the total." It is what lets the network learn more than a straight-line rule. |
| logit | The raw score an output neuron gives a move, before any choice. The move with the highest logit is played. |
| forward pass (`forward`) | Running the network once: inputs in, outputs out. |
| `forwardBinary` | The same, faster, for inputs that are only 0 or 1: it receives the list of inputs that are 1 and skips the rest. |
| `outMask` | One bit per output: 1 = compute it, 0 = skip it. Tic-tac-toe skips squares that are already taken. |
| layout, neuron-major | The order of the numbers in the genome: first neuron's weights then its bias, then the next neuron, and so on. microcontroland uses the same order. |
| `kHiddenStride` | How many numbers one hidden neuron takes in the genome (its IN weights + 1 bias). "Stride" means the step to jump from one neuron's block to the next. |
| `kOutStride` | Same for one output neuron (HIDDEN weights + 1 bias). |
| `kOutBase` | Where the output neurons' block starts in the genome (right after all the hidden neurons). |
| `kParams` | The total count of numbers (weights and biases) in the network. 18-16-9 has 457; 9-6-3 has 81. |
| `hiddenWeight(g, h, i)` | The weight from input `i` to hidden neuron `h`. `outWeight(g, o, h)`: from hidden neuron `h` to output `o`. |

Loop letters used everywhere: `i` = input, `h` = hidden neuron, `o` = output, `p` = pointer walking through the weights, `s` = running sum.

## Evolution (Genome.h, Evolution.h)

| Name | Meaning |
|---|---|
| **neuroevolution** | Training a network by evolution instead of by calculus: make slightly changed copies, keep the ones that do best, repeat. |
| genome (`Genome<N>`) | One network's numbers as a flat list of N bytes, plus its fitness. The engine never looks inside; `Mlp` knows what each byte means. |
| `w` | The genome's array of weights (and biases). |
| fitness | The score of one genome. Higher is better. |
| population | All the genomes alive in one generation. |
| parent / child | A child is a copy of a parent with a few weights changed (mutated). |
| `MU` (μ) | How many parents are kept each generation: 8. |
| `LAMBDA` (λ) | How many children are made each generation: 32. "(μ + λ)" is the textbook name for this scheme: parents and children compete together and the best μ survive. |
| elitist | The best genomes are never lost: a parent survives until a better (or equal) child replaces it. |
| generation (`gens`) | One round of: make children, score them, keep the best. |
| champion | The best genome so far (`parents_[0]`). This is what gets saved and played. |
| mutation (`mutate`) | Changing a few weights of a child by a small random amount. |
| `steps` / step size `r` | How far a changed weight moves: up to ±2, 4, 8 or 16. |
| `permille` / `pm` | How many weights are changed, per thousand: 5, 10, 20, 50 or 100 (0.5 to 10 percent). |
| `clampWeight` | Keeps a weight within -127..127. |
| `randomize` | Gives a genome random small starting weights. |
| stall (`generationsSinceImprovement`) | How many generations since the champion last got better. |
| stall-breaker, stall mode (`StallMode`, `StallConfig`) | Something the engine tries once the stall is long (10000 generations by default, `triggerGens`). Mode A (`kBigSteps`): children get bigger mutation steps (`bigMutation`: ±8 to ±64, 2 to 20 percent of the weights) until the champion improves. Mode B (`kRestart`): all parents but the champion are replaced by far-off copies of it, then again every 2000 stalled generations (`restartEvery`). Off (`kOff`) is the old behaviour and the engine's default. On the Cardputer A is the default (`kDefaultStallMode`); `M` key, shown as `[A*]` next to STALL (`*` = acting now). |
| `markStalled` | Sets the stall count by hand, e.g. to 10000 when training restarts from a stall snapshot. |
| `restarts` | How many mode B restarts have happened. |
| stall snapshot | A copy of a stalled champion kept in flash under its own key (`stall`), so off, A and B can each be tried from the same starting point (`K` keeps one, `L L` loads it). |
| NEVO line (`GenomeText.h`) | A champion written as one line of text, `NEVO <dataVersion> <phase> <generations> <hex>`, to copy it from the board's serial port into the PC bench (`X` key). hex = each weight byte as two hexadecimal digits (0-9, a-f). |
| stall bench (`src/stall_bench`) | A PC program that starts from a NEVO line and runs off, A or B for a fixed number of generations, to compare them with the same seeds. |
| `reevaluate` | Score the parents again, used when the fitness rule changes. |
| `pool_` | Scratch space holding children and parents together while they are sorted. |
| `tick` (in Evolution) | A function the engine calls between children, so the firmware can read the keyboard. Not the same as the gateway's hourly TICK. |
| batch scorer | Scores all 32 children in one go, e.g. split over the two cores. |

## Random numbers (Rng.h)

| Name | Meaning |
|---|---|
| RNG | Random Number Generator. |
| seed | The starting number. Same seed = same sequence of "random" numbers, which lets the PC tests replay a run exactly. |
| xoshiro128\*\* | The name of the generator used (by Blackman and Vigna). Fast, small, good quality. |
| splitmix32 | A small mixer that turns one seed into the generator's four internal numbers. |
| `range(lo, hi)` | A random whole number from `lo` up to `hi - 1`, like Arduino's `random(lo, hi)`. |
| `below(n)` | A random whole number from 0 to n - 1. |
| `rotl` | "Rotate left": shift the bits left, and the bits that fall off come back on the right. |

## Saving (Persistence.h)

| Name | Meaning |
|---|---|
| NVS | *Non-Volatile Storage*: the ESP32's small key-value area in flash that survives power-off. The Arduino `Preferences` library writes to it. |
| namespace (NVS) | A named drawer in NVS, e.g. `ttt_v4`. Not the same thing as a C++ namespace. |
| record | What is saved: a header, then the weights. |
| magic (`kMagic`) | A fixed number at the start of a record ("NEVO" in ASCII), to recognise our own data. |
| `version` / `kDataVersion` | The saved-data format number. Change it when the network shape changes, so old weights are refused instead of loaded wrong. Not the firmware version. |
| checksum, FNV-1a | A number computed from all the saved bytes. If it does not match on load, the record is damaged and refused. FNV-1a (Fowler-Noll-Vo) is the simple recipe used. |
| `ChampionMeta` | The small extras saved with the champion: generation count and curriculum phase. "Meta" = data about the data. |
| `detail` | A namespace for helper code that users of the library should not call directly. |

## Tic-Tac-Toe (lib/TicTacToe)

| Name | Meaning |
|---|---|
| `b` / board | 9 cells, row by row. +1 = X, -1 = O, 0 = empty. X always moves first. |
| `player` | Whose turn: +1 (X) or -1 (O). `-player` is the other side. |
| `mv` / moves | A list of move cells (0..8). |
| `n` | How many entries the list holds. |
| `st` / `Status` | Game state: playing, X wins, O wins, draw. |
| `boardCode` | Turns a board into one number from 0 to 19682 (3 to the power 9), so it can be used as a table index. |
| solver, `solve`, `solved[]` | Works out once, for every board, the best result the player to move can force: +1 win, 0 draw, -1 loss. |
| negamax / minimax | The classic way to solve a two-player game: my best result is the worst of my opponent's best replies. Negamax is the same idea written with one sign flip instead of two cases. |
| memoised (memo) | Each answer is stored the first time it is worked out and reused after that. |
| DP (`dpMemo`, `randomDp`) | *Dynamic programming*: the same "work it out once and store it" idea, used for the expected score against a random player. |
| perfect player / `perfectPickMove` | Always plays a best move from the solver. Cannot be beaten, only drawn. Also called "minimax player" (`mm` in the benchmark). |
| heuristic player / `heuristicPickMove` | A rule-of-thumb player: win if it can, else block, else play at random. |
| random player | Picks any empty square. |
| `defenceScore` | 0..10000. 10000 = never loses against the perfect player. |
| `randomScore` | 0..1000. Expected score against the random player (win 1000, draw 500, loss 0). |
| `lossMass`, `kUnit` | How likely the network is to lose against the perfect player, counted as a share of `kUnit` (2 to the power 24) instead of a fraction, so it stays in whole numbers. |
| exact fitness | Every possible game is counted, so the score has no luck in it. |
| curriculum, phase | Training in two stages. Phase 1: learn not to lose (defence only). Phase 2: defence plus winning against the random player. |
| `kPhase2Threshold`, `kPhase2StallGens` | Phase 2 starts when the defence score reaches 9500, or when phase 1 has not improved for 3000 generations. |
| `netEvals` | How many times the network was run. Only for speed measurements. |
| `Context` | Everything the fitness function needs that is not the genome: the solved table, the DP scratch table, the phase. |
| `tied moves` | All moves that share the highest logit. One is picked at random. |
| `active` | The list of inputs that are 1 for `forwardBinary`: cell `j` for my piece on `j`, `9 + j` for the opponent's piece on `j`. |
| `empty` | A bit mask of empty cells (bit `j` set = cell `j` is empty). |

## Cardputer trainer (src/cardputer_ttt)

| Name | Meaning |
|---|---|
| `BenchResult` fields | Benchmark counts. Prefix = opponent: `rnd` random, `heu` heuristic, `mm` minimax (perfect). Suffix = result for the network: `W` win, `D` draw, `L` loss. So `heuL` = games lost to the heuristic player. There is no `mmW`: the perfect player cannot be beaten. `games` = games per opponent. |
| `w`, `d`, `l` in `WatchState` | Wins, draws, losses of the champion while you watch. |
| `opp` | Opponent. |
| `cmdToggle`, `cmdBench`... | Flags set by a key press, acted on later between generations. `cmd` = command. |
| `ctx2` | The second core's own copy of the `Context`. |
| `fwd`, `mem` | Share of time spent in the forward pass, and in clearing memory (`memset`). |
| `profile` | Measuring where the time goes. |
| `sink` | A dummy variable the results are added to, so the compiler cannot skip the work being timed. |
| `ox`, `oy`, `cs` | Board origin x and y on screen, and cell size in pixels. |
| `rateMark...` | Generation count and time at the last speed reading. |
| semaphore (`xSemaphoreTake`/`Give`) | A FreeRTOS signal between the two cores: one waits until the other gives. |
| task, `xTaskCreatePinnedToCore` | A FreeRTOS thread, here pinned to core 0 to score children while core 1 does the same. |
| heap, `getMinFreeHeap` | Free RAM now, and the lowest it has been since boot. |
| `batteryPct`, `batteryMv`, `updateBattery` | Battery level in percent and voltage in millivolts, read by `updateBattery` at most every 10 s (`kBatteryReadMs`). |
| ADC | Analog-to-digital converter: turns a voltage on a pin into a number. The Cardputer reads its battery voltage this way. |
| `M5.Power` | M5Unified's power helper. `getBatteryLevel()` gives 0..100 % (negative = no reading), `getBatteryVoltage()` gives mV. |
| `BAT 87%`, `BAT --` | Battery shown in the header after the version. `--` = no reading. On USB power it reads high: the board cannot tell charging from full. |
| `PH1`, `PH2` | Training phase 1 (defence) or 2 (attack), shortened in the header so the battery fits. |
| stack high-water mark | How much of a task's stack was never used. |

## ESP-NOW messages (lib/TttLink)

| Name | Meaning |
|---|---|
| `seq` | Sequence number: each message gets the next number, so a repeat can be recognised. |
| `reqSeq`, `ackSeq` | The `seq` of the message being answered or confirmed. |
| Ack | *Acknowledgement*: "I got your message." |
| retry, `kMaxTries` | Sending again when no answer came back, up to 5 times. |
| stop-and-wait | Only one message on the way to each peer at a time. |
| `Outbox` / `Inbox` | The sending side (holds the message until answered) and the receiving side (remembers the last answer, to resend it to a repeat). |
| peer | The other board in a conversation. |
| `ply` | One move by one player (a chess word). Here: pieces already on the board. |
| `you` | The side the node plays: +1 X, -1 O. |
| `gameId`, `tournamentId` | Counters that tell games and tournaments apart. |
| `#pragma pack` | Tells the compiler not to insert padding bytes, so the bytes on the air are exactly the fields listed. |
| little-endian | Multi-byte numbers are stored lowest byte first, as the ESP32 does. |
| `encode` / `decode` | Turn a message into bytes for the radio, and back. |
| payload | The bytes carried by one radio packet (at most 250 for ESP-NOW). |
| `Radio` | The small interface the protocol code sends through: `send(to, bytes)`. `EspNowRadio` (lib/EspNowRadio) fills it in with ESP-NOW; the PC tests fill it in with a simulated link. |
| `Mac`, MAC address | A board's 6-byte radio address. ESP-NOW names senders by it, so messages carry no node id. `02:...` addresses are made up ("locally administered"), used for stand-ins. |
| broadcast | Sending to `FF:FF:FF:FF:FF:FF`: every board on the channel hears it. Nodes use it at boot to find the gateway. |
| `Frame` | One packet copied out of the radio callback: who sent it and its bytes. |
| channel | The WiFi frequency (1 to 13). ESP-NOW boards only hear each other on the same channel; nodes try each in turn until the gateway answers. |
| `NodeLink` | The node's side of the protocol (lib/TttLink): finds the gateway, answers move requests, reports status. The pick callback is where the network plugs in. |
| `Gateway`, `Events` (lib/TttGateway) | The gateway's side: player slots, tournaments, refereeing. `Events` is how it tells the firmware what happened, for the serial log and the screen. |
| slot | One of the gateway's two player places (player 1, player 2), held by a node's MAC address. |
| TICK | The gateway's clock for tournaments: one every hour by default. |
| forfeit | Losing a game by not answering in time or naming a taken cell. |
| stand-in | A pretend player inside the gateway firmware, for testing without nodes. |
| fake node | The `fake_node` firmware: a pretend player on a spare board, over real ESP-NOW. |
| headless | Without a screen: serial output only. |

## Gateway screen (lib/GatewayUi, src/gateway)

| Name | Meaning |
|---|---|
| `Canvas` | The few drawing calls the screen code needs. The firmware sends them to the LCD; the PC tests record them. |
| `Rect` | A rectangle: `x`, `y` (top-left corner), `w` (width), `h` (height). |
| RGB565 | A 16-bit colour: 5 bits red, 6 green, 5 blue. |
| raw (touch) | The touch chip's own 12-bit numbers (0..4095), before they are turned into screen pixels. |
| `TouchCal`, calibration | The numbers that turn raw touch readings into pixels, worked out from three taps. |
| `swapXY` | True when the touch chip's Y reading moves along the screen's X. |
| `xAt0`, `xAtMax` | Raw value at the left edge and at the right edge (same for y, top and bottom). |
| `z` | Touch pressure. |
| bit-bang | Driving a bus by toggling pins in code instead of using the chip's SPI hardware. |
| SPI | A 4-wire serial bus used by the LCD and the touch chip. |
| `TapDetector` | Turns a stream of pressed / not pressed readings into single taps. |
| `PanelExtras` | Text the firmware adds to the score panel (mode, footer, version). |

## Player node (lib/TttNode, src/node)

| Name | Meaning |
|---|---|
| `NodeTrainer` | The node's own network and its training: the engine, the curriculum, saving the champion, and picking moves with it. |
| train mode / play mode | Train: evolve between tournaments. Play: a tournament is on, so training pauses and the champion answers moves. The gateway switches them. |
| variety, second choice | The share of moves (`vary`, in percent) a node plays as its network's second-ranked move instead of its best, so tournament games are not all the same. |
| `tick` (engine) | The engine's call between two fitness evaluations. The node uses it to answer the radio while a generation runs. Not the gateway's TICK. |

## Gateway sound (lib/GatewaySound, src/gateway/Sound.h)

| Name | Meaning |
|---|---|
| `gwsound` | Family name (namespace) for the gateway sound code: gateway sound. |
| I2S | "I-squared-S": a 3-wire digital audio link built into the ESP32. The amplifier board turns it into speaker current. |
| BCLK, LRC (WS), DIN/DOUT | The I2S wires: bit clock; left/right clock (also called WS, word select), which says which ear the sample is for; the sample data. |
| MAX98357A | A small I2S amplifier chip (and the breakout board built on it) that drives a speaker directly. |
| WAV | A sound file: a short header, then the samples, uncompressed. |
| PCM | Pulse-code modulation: the plain list of samples in a WAV file, no compression. |
| sample, sample rate | One number giving the speaker position at one moment; how many per second (16000 = 16 kHz, enough for speech). |
| frame | One sample per channel at the same moment (two numbers in stereo, one in mono). |
| chunk (WAV) | A labelled block in a WAV file: `fmt ` says how the sound is stored, `data` holds the samples. |
| little-endian | A number stored lowest byte first, as in WAV files and on the ESP32. |
| `Clip` | Which announcement to play (`Arrival` for now). |
| `Speaker` | The interface a real speaker fills in: `start()` a clip, say whether it is `busy()`. |
| `Announcer` | Queues clips and starts the next one when the speaker is free. |
| `GW_SOUND`, `GW_VOLUME` | Build settings: which speaker (0 none, 1 I2S amp, 2 Cardputer), and loudness 0..256. |
| embed_files | PlatformIO setting that builds a file (the WAV) into the firmware itself. |
| task (FreeRTOS) | A second little program running beside `loop()`. The sound task copies samples to the amplifier. |
| DMA | Direct memory access: hardware that reads buffers on its own, so the CPU does not feed every sample. |
| M5Unified | M5Stack's official library for their boards (MIT); plays the Cardputer's speaker. |
| ES8311 | The sound chip in front of the Cardputer ADV's speaker; M5Unified sets it up. |

## Results site (doc/results-site-options.md)

| Term | Meaning |
|---|---|
| API | *Application Programming Interface*: the set of web addresses a service answers so programs can use it. The GitHub API lets the gateway write a file into a repo. |
| JSON | *JavaScript Object Notation*: a text format for data with `{ }`, `[ ]` and `"name": value`. Easy for both the ESP32 (ArduinoJson) and web pages to read. |
| HTTPS / TLS | Web traffic sent encrypted. TLS (*Transport Layer Security*) is the encryption part; the ESP32 needs extra RAM for it while a connection is open. |
| root certificate | A public file that lets the board check it is really talking to GitHub and not an impostor. The Arduino core ships a bundle of them. |
| fine-grained token | A GitHub password for programs, limited to chosen repos and permissions, that can expire. Also called a PAT (*personal access token*). |
| GitHub Pages | GitHub's free hosting of static web pages straight from a repo. |
| GitHub Action | A script GitHub runs on its own computers when something happens in a repo, for example a new commit. |
| static site | A site made only of files (HTML, JavaScript, JSON); no program runs on the server. |
| Worker (Cloudflare) | A small script that runs on Cloudflare's servers when a web request arrives. |
| RSS feed | A file listing the newest posts, which feed-reader apps check for news. |

## Tests (test/)

| Name | Meaning |
|---|---|
| native | The PlatformIO environment that builds for the PC instead of an ESP32. |
| Unity | The small C test library PlatformIO uses. `TEST_ASSERT_...` checks one thing. |
| mock | A fake stand-in for hardware (Arduino, M5Cardputer, Preferences), so code written for the board compiles on the PC. |

## Boards and tools (doc/hardware.md)

| Name | Meaning |
|---|---|
| MAC address | *Media Access Control* address: the six-byte hardware network address burned into each board, e.g. `8c:45:98:0c:1b:88`. ESP-NOW uses it to address a board. Its last 4 hex digits are the board's sticker label. |
| esptool | Espressif's tool for flashing and reading ESP32 chips. `flash_id` reports chip, flash size, PSRAM and MAC. PlatformIO ships it as `tool-esptoolpy`. |
| PSRAM | *Pseudo-static RAM*: extra RAM next to the chip, larger and slower than the built-in RAM. |
| QFN56 | The chip's package: a square 56-pin chip with no legs. |
| `/dev/ttyACMx` | The name Linux (and the Steam Deck) gives a USB serial port. On Windows it is `COMx`. |
| `/dev/serial/by-id/` | A Linux folder with one fixed name per plugged-in serial device, built from its maker and serial number (the MAC for an ESP32-S3). It points at the current `ttyACMx`, so commands that use it keep working after a replug. |

## NDT defect recognition and 3D UT viewer (projects 3, 4 and 5, README)

| Name | Meaning |
|---|---|
| NDT | *Nondestructive testing*: checking welds and parts for flaws without damaging them (X-ray, ultrasound...). |
| ADR | *Automated defect recognition*: software that flags possible flaws for an inspector to review. |
| RT | *Radiographic testing*: inspection with X-ray (or gamma) images. Project 3. |
| UT | *Ultrasonic testing*: inspection with sound waves. Project 4. |
| PAUT | *Phased-array ultrasonic testing*: UT with a probe of many small elements fired with time delays to steer and focus the beam. |
| FMC | *Full matrix capture*: recording the signal of every receiving element for every transmitting element. Very large raw data. |
| TFM | *Total focusing method*: an image rebuilt from FMC data, focused at every point of a grid. TT, TT-T... name which sound paths (modes) are used. |
| A-scan, B-scan, C-scan | One signal against time; a side view (cross-section) built from many A-scans; a top view (map) of the part. |
| DICONDE | The standard digital file format for NDT images (the industrial cousin of the medical DICOM). |
| IQI | *Image quality indicator*: a wire or hole gauge placed on the part to prove an X-ray image is sharp enough. |
| SFD, SW/DW | *Source-to-film distance*; *single wall / double wall*, i.e. whether the X-ray passes through one or two walls of a pipe. |
| SDH | *Side-drilled hole*: a drilled reference reflector used to calibrate UT. |
| CNN | *Convolutional neural network*: a network made for images, which slides small filters across the picture. Trained by backpropagation. |
| MobileNet | A family of small pretrained CNNs made for phones and small devices. |
| backpropagation | Training by working out, from labelled examples, how much each weight added to the error and nudging it the other way. The alternative to evolution when labels exist. |
| fine-tune | Start from a network already trained on many ordinary photos and train it a little more on our images. Needs far fewer labels. |
| distillation | A big model trained on the PC teaches a small model for the device, by having the small one copy its answers. |
| quantise (int8) | Store weights and activations as 8-bit integers instead of 32-bit floats: about 4x smaller and faster on a microcontroller. |
| ESP-DL, TFLite Micro | Espressif's deep-learning runtime, and Google's TensorFlow Lite for microcontrollers: official libraries that run a quantised model on the ESP32. |
| ROCm | AMD's software that lets PyTorch train on AMD graphics cards (the counterpart of NVIDIA's CUDA). |
| POD, 90/95 | *Probability of detection*. 90/95 means at least 90 % of flaws of that size are found, with 95 % confidence. |
| 29/29 rule | From MIL-HDBK-1823A: finding 29 flaws out of 29 shows 90/95 POD. |
| rule of three | With 0 misses in n flaws, the true miss rate is probably (95 %) under 3/n. |
| augmentation | Making extra training images by shifting, flipping, changing gain or adding noise to real ones. |
| Grad-CAM | A heatmap that shows which part of the image the CNN based its answer on. |
| CIVA, k-Wave | Simulation software for NDT (CIVA, commercial) and ultrasound (k-Wave, open source), used to make synthetic flaws. |
| level 3 | The highest NDT certification level; a level 3 can sign off procedures and confirm a test set. |
| encoder (UT) | A wheel on the probe holder that measures how far the probe has moved, so each frame gets a position along the part. |
| .nde, HDF5, h5py | A UT scan file format based on HDF5, a general container for big arrays; `h5py` is the Python library that opens HDF5 files. |
| wedge offset, skew, bevel | Where the probe's wedge sits relative to the weld, the direction the beam points, and the angle of the weld preparation: needed to put each reflector at its true place in the part. |
| voxel | A 3D pixel: one cell of the 3D amplitude grid built by stacking frames. |
| volume rendering | Drawing a 3D grid directly, with weak values made see-through so the strong ones (indications) stand out. |
| isosurface | A 3D surface drawn where the amplitude crosses a threshold (e.g. -6 dB), like a contour line in 3D. |
| dB (decibel) | A log scale for amplitude: -6 dB is half the peak amplitude. |
| STL | A common 3D model file (a mesh of triangles), exported from CAD. |
| PyVista, VTK | VTK is a free 3D visualisation toolkit; PyVista is an easier Python layer on top of it. |
| ParaView, 3D Slicer | Free desktop programs that view 3D volumes with no code (ParaView from science, 3D Slicer from medical imaging). |
| three.js, vtk.js | JavaScript libraries for 3D in a web browser. |
