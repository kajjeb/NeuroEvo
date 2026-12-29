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
| send errors (`sendErrors`, `stopsInRow_`) | Gateway 1.6.5: `EspNowRadio::sendErrors()` counts how often `esp_now_send` refused a packet (the last code is kept too); shown in `s`. `stopsInRow_` counts tournaments in a row that stopped before finishing; at 2 (`kStopsBeforeRestart`) the gateway restarts itself, so a radio stall cannot silence the test for hours. |
| `lossShare`, `kOne` | Defence loss share of a board, worked out once per board and remembered (`dpMemo`, 0xFFFF = not yet), as a whole number out of `kOne` = 65534 (100 %). Used when `vary` is above 0; with `vary` 0 the exact `lossMass` sum is kept. |
| `syncScoring`, `ctx2`, `scoreTwoCores` | Node two-core training. `ctx2` is the worker core's own Context (59 KB, a copy of the first after `setup`); `ttt::syncScoring` copies what scoring reads from the first one (phase, `vary`, rival model pointer) before each generation. `scoreTwoCores` is the batch scorer the engine calls: both cores take the next unscored child from a shared counter. |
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
| `kAutoSaveMinIntervalMs` | The shortest time between two automatic saves of an improving champion: 15 minutes (kajjeb's choice), on every board. |
| flash wear, erase cycle | Flash memory is erased in 4 KB sectors before it is written again, and each sector survives only so many erases (about 100,000 typical; we plan with 10,000). NVS spreads its writes over its pages, and saving less often does the rest. |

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
| send callback (`onSent`) | A function ESP-NOW calls once per accepted send, when the packet has gone on the air and the peer's radio acked it, or the radio gave up after its own retries. Runs in the WiFi task, so it only bumps counters. |
| `accepted`, `done`, in flight | Gateway 1.6.8: sends `esp_now_send` took (`accepted`), send callbacks received (`done`), and the difference (in flight): packets still waiting inside the radio. |
| `undelivered` ("not acked") | Done sends whose peer's radio never acked them (node off, out of range, or busy). |
| internal RAM (`MALLOC_CAP_INTERNAL`) | The chip's own fast memory, as opposed to PSRAM (the extra 8 MB chip). The WiFi driver takes its send buffers from it. "Lowest" = the least ever free since boot; "largest block" = the biggest piece still free in one run (small pieces scattered around = fragmentation). |
| `RadioWatch`, streak | Gateway 1.6.8 (`lib/TttLink/src/RadioWatch.h`): a streak is refused sends in a row. The watch tries cures in order: wait (a burst clears by itself), `reinit` after 1 s (`kReinitAfterMs`), `wifiRestart` and then a board restart, each 2 s after the last (`kNextStepMs`), and logs which one worked (`Cure`). |
| `reinit` | Restart ESP-NOW only (`esp_now_deinit` then `esp_now_init`) and add the peers again; WiFi stays on. |
| `wifiRestart` | Stop and start the whole WiFi driver (`WiFi.mode(WIFI_OFF)` then station mode again), then ESP-NOW, same channel and peers. |
| pacing | Sending the next packet only after the previous one's send callback (one packet in flight). Espressif's advice; in the gateway from 1.6.9 (`SendPacer`, key `p`). |
| SendPacer | lib/TttLink/src/SendPacer.h: the queue that holds the gateway's packets and lets one onto the radio at a time. |
| FIFO | First in, first out: a queue where packets leave in the order they came. |
| stress test (`src/espnow_stress`) | A firmware that sends ESP-NOW packets from one spare board to another for hours, to see whether the number of sends or their speed makes the radio wedge (`doc/espnow-stress.md`). Modes `fast`, `gap`, `paced`; `[tx]` lines on the sender, `[rx]` on the receiver. |
| hello | The stress test's 2-byte broadcast (`SH`), once a second, by which each board learns the other's address. |
| dead-man timer, deadline (`kPacedDeadlineUs`) | In `paced` mode, if a send callback has not come 20 ms after a send, the next packet goes anyway and the miss is counted (`deadlines missed`). |
| probe | A one-byte broadcast with no protocol header, sent while sends are refused to test whether the radio takes sends again. Nodes drop it unread. |
| `ESP_ERR_ESPNOW_NO_MEM` (12391) | The error `esp_now_send` gave on 2026-12-09 and 2026-12-11: "out of memory", no room to queue another packet. |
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
| `View` | Plain data with everything the screen shows; two are compared to repaint only what changed. |
| `RetroView` | Draws a `View` in the retro arcade style. |
| `fillView` (`ScreenModel.h`) | Copies the gateway's state into a `View`. |
| sprite | A small picture made of big square "pixels" (the X, the O, the cup). |
| standby | The screen between tournaments, listing the players. |
| seed, bracket, bye | Playoff words: your rank going in; the tree of matches; a round you skip. |

## Player node (lib/TttNode, src/node)

| Name | Meaning |
|---|---|
| `NodeTrainer` | The node's own network and its training: the engine, the curriculum, saving the champion, and picking moves with it. |
| train mode / play mode | Train: evolve between tournaments. Play: a tournament is on, so training pauses and the champion answers moves. The gateway switches them. |
| variety, second choice | The share of moves (`vary`, in percent) a node plays as its network's second-ranked move instead of its best, so tournament games are not all the same. |
| rival, rival model (`ttt::Rival`, `Rival.h`) | Step e. The opponent a node meets in tournaments, and the node's record of what that opponent played: for each position seen (up to `kSlots` = 128), how often it chose each cell. Counts are halved once a position has been seen more than `kFadeAbove` (12) times, so old games fade. |
| `rivalScore` | 0..1000: the expected score of a network against the rival model, both sides averaged (like `randomScore`). Where the model has not seen a position, the rival plays perfectly, so only its real mistakes can be won from. Added to the phase 2 fitness when learning is on. |
| `GameRecorder`, `OpponentMove` | Works out the opponent's moves from the boards the gateway sends (one new opponent piece between the node's last move and the next board). `OpponentMove` = the board the opponent saw and the cell it chose. |
| scored as played, `Context::vary`, `netPlayedMoves` | Step e. The fitness counts the network's moves the way a node really plays them: its tied best moves `100 - vary` percent of the time, its second-ranked moves `vary` percent. `vary` 0 gives exactly the old scores. Node default in phase 2 (`NodeTrainer::setScoreAsPlayed`). |
| `learn on` / `learn off` | Serial switch: train against the rival model or not. Moves are recorded either way. Off on one node gives a fair comparison. |
| `GameOverFn` | NodeLink's optional callback with the final board from the end-of-game notice, so the node also sees the move that ended the game. |
| wipe, `kModeWipe`, `kWipeKey`, `wipeNodes` | The gateway's full-wipe order: a `ModeCommand` with mode 2 (`kModeWipe`) and `tournamentId` = `kWipeKey` (0x5749, "WI" in ASCII, a safety key). Nodes forget everything and restart. `Gateway::wipeNodes` sends it; `NodeLink::wipeRequested()` tells the firmware. Serial `W` twice, or hold BOOT 5 s. |
| `HoldButton` (`lib/TttLink/src/HoldButton.h`) | Long-press detector, no hardware inside: the firmware passes in "button down?" and the time, it answers `Pressed`, `Warning` (each second), `Fired` (held long enough) or `Released` (let go early). A press already held at power-up is ignored until released. GPIO = general purpose input/output pin. |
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
| ISRG, Let's Encrypt | Let's Encrypt is a free certificate issuer; ISRG (*Internet Security Research Group*) runs it, so its root certificates are named ISRG Root X1 and X2. |
| fine-grained token | A GitHub password for programs, limited to chosen repos and permissions, that can expire. Also called a PAT (*personal access token*). |
| GitHub Pages | GitHub's free hosting of static web pages straight from a repo. |
| GitHub Action | A script GitHub runs on its own computers when something happens in a repo, for example a new commit. |
| static site | A site made only of files (HTML, JavaScript, JSON); no program runs on the server. |
| Worker (Cloudflare) | A small script that runs on Cloudflare's servers when a web request arrives. |
| RSS feed | A file listing the newest posts, which feed-reader apps check for news. |
| SSID | The name of a WiFi network. Case matters: `IOT` and `Iot` are different networks. |
| WPA2, WPA3 (SAE) | WiFi security types. The gateway's WiFi code joins WPA2 networks; a WPA3-only (SAE) network may be refused. A "WPA2/WPA3 mixed" network works. |
| NTP | *Network Time Protocol*: asking an internet server for the time. The gateway has no clock of its own, so it asks when it uploads. |
| Base64 | A way to write any bytes as plain text letters and digits. The GitHub Contents API wants the file's content in this form. |
| Contents API | GitHub's web interface for writing one file to a repository with one HTTPS `PUT` request (one commit per file). |
| Secrets.h | Optional local file `src/gateway/Secrets.h` with the WiFi name; listed in `.gitignore`, so it is never published. |
| reason code (WiFi) | The number the router or WiFi driver gives for why a join ended, e.g. 201 name not found, 15/204 wrong password. |

## Journal and interview (lib/Journal, step 1f)
- **Interview**: the short post-tournament text the winner "says" (English and French). Stored in the site file under `reports[].text`; the loser's `text` is `null`.
- **Facts line**: the part of the interview built from the real numbers (wins, draws, losses, favourite opening, quickest win, streak). It is never invented.
- **Sentence pool**: sentences written in advance (`kOpen`, `kClose` in `Journal.h`); the facts and the tournament number pick which ones are used. No AI service involved.
- **Tone**: how the winner talks: `Boastful` (mood 15 or more), `Humble` (-5 or less), `Calm` (between). Picked from the mood score (`toneForMood`).
- **Mood**: a score from -100 (gloomy) to +100 (cocky) per player, kept by `ttjournal::Moods` in RAM. After each finished tournament: old mood halved (the fade) plus a push from the win margin on decisive games, that is wins and losses without draws, times 6 (up to +-40) and from the streak (+10 per extra tournament in a row, up to +30). The idea is M5PORKCHOP's mood score (a Cardputer project), simplified to one update per tournament.
- **Decisive game**: a game that someone won. Draws are left out of the margin, because two evenly matched nodes draw most games and the mood would never move (1.7.11).
- **Homage one-liner**: a short, well-known catchphrase used as a sentence in a pool, approved by the owner (1.7.12). One-liners only: no longer quotes, no art.
- **Kicker**: the small line above a newspaper headline. On the stadium site it holds the tournament number and the mood word (boastful, calm, humble).
- **journal.json**: `data/journal.json` in the stadium repo, the last 50 tournaments without the games, rebuilt by the GitHub Action. The newspaper boxes read it, not the big tournament files.
- **Streak**: tournaments won in a row. `ttjournal::Streaks` counts them in RAM per player id, so a reboot starts again at 0.
- **Opening**: the first cell a player picks when it moves first (X); the interview names the most common one as "the centre", "a corner" or "an edge".

## Step 1h (doc/step1h-options.md)

| Term | Meaning |
|---|---|
| round robin | Everyone plays everyone once. 5 players = 10 pairs. |
| knockout | The loser of each match is out; the winners go on until one is left. |
| bye | A free pass to the next round for a player with no opponent, when the number of players does not fit the bracket. |
| ladder / pyramid | Players hold places in rows (1, 2, 2 for five). A player may challenge one in the row above and takes the place if it wins. Places carry over from tournament to tournament. |
| seed | A player's starting rank in a bracket, usually from the last tournament. |
| round | One step of the prelims: 2 matches at once-ish (one after the other on the gateway) while one player rests. 5 players = 5 rounds. |
| Tournament of Power | The name of the gateway's mode with three or more players: prelim rounds, then the playoff bracket. With two players the old one-match setup runs. |
| playoffs / bracket | After the prelims: a single-elimination tree. The loser of a match is out; seeds 1 to 3 get a bye in round 1 with 5 players. |
| `gamesPerPlayoffMatch` | Setting for the games in one playoff match, default 500. |
| `gamesPerMatch` | Setting for the games in one match, default 100. |
| slot / seat / participant | Slot = a node's place at the gateway (0 to 4, by join order). Seat = which of the two players of the current match it is (0 or 1; the `gwui::Match` board only knows two). Participant number = its place in this tournament's cast (the nodes joined when it began); the prelim table and the bracket speak in these numbers. |
| walkover | A match won because the other player withdrew. |
| match | All the games between one pair of players in a tournament. |
| withdrawn | A player that went silent in the middle of a tournament and is left out of the rest of it. |
| forfeit | A game lost because a player did not answer. |
| points per game | Win 1, draw 0.5, loss 0, divided by games played. Used so players with fewer games are not punished. |
| lane | One game stream in the gateway: a pair of nodes, its game, its match score and timers. `parallelMatches` uses two lanes in a prelim round. |
| `parallelMatches` | Gateway setting (off by default, serial `q`): the two matches of a prelim round are played at the same time, as a traffic test for ESP-NOW. |
| `Traffic` | The gateway's counters per tournament (sends, repeats, move requests, forfeits, most games at once), printed as `[traffic]`. |
| head-to-head | The result between two tied players only, used first to break a tie. |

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

## Boards and ports (COMMANDS.md, tools/boards.sh)

| Name | Meaning |
|---|---|
| native USB-JTAG | The USB port built into the ESP32-S3 chip itself. The board shows up under its own MAC address, so its port name is unique. |

## Ideas (doc/ideas-from-related-repos.md)

| Name | Meaning |
|---|---|
| LLM | *Large language model*: a network trained to write text one token at a time. "Tiny" LLMs have tens of millions of weights instead of billions. |
| token | A piece of text (a word or part of a word) that a language model reads or writes in one step. Tokens/s measures its speed. |
| 4-bit quantisation | Storing each weight in 4 bits instead of 8 (int8) or 32 (float): half the size of int8, with some loss of precision. |
| embedding | A lookup table that turns each token into a list of numbers the network can work with. "Per-layer embeddings" give each layer its own table, which can stay in flash. |

## Bobiverse simulator (Von-Neumann-probe-Bobiverse- repository, lib/BobSim)

| Name | Meaning |
|---|---|
| BobSim | *Bob simulator*: plays one probe among the real nearby stars, on the PC now and on a board later. |
| TICK | The fleet's clock step. BobNet sends one an hour. |
| BobBrain | *Bob brain*: a probe's 9-6-3 network and the way it is scored while it evolves. |
| policy | Whatever picks the probe's action from its inputs: a fixed rule now, the 9-6-3 network at step b. |
| scenario, seed | A seed is a starting number for randomness. The world built from it (a scenario) is the same every time. |
| hazard, hull | A hazard is a star's chance of damaging a probe; the hull is how much damage the probe can still take. |
| hop | One direct flight from a star to another. |
| Dijkstra | A standard method for finding the shortest way through points joined by steps, named after Edsger Dijkstra. |
| ra, dec, ly | *Right ascension* and *declination*: a star's longitude and latitude on the sky. *ly*: light year. |

## BobNet radio (Von-Neumann-probe-Bobiverse- repository, lib/BobLink)

| Term | Meaning |
| --- | --- |
| BobNet | The Bobiverse gateway: the board (ADAC) that keeps the world's clock and events and talks to the probes. |
| Tick, Report | The two BobNet messages: the clock step with the world's seed (gateway to probe), and a probe's position and choice (probe to gateway). |
| world seed | The starting number that builds the same stars, ore and hazards on every board. |
| slot (BobNet) | A probe's place in BobNet's list; it sets when the probe answers a TICK, so probes do not all send at once. |

## NDT projects (3, 4 and 5)

NDT (nondestructive testing), ADR (automated defect recognition), RT (X-ray), UT (ultrasound) and the other terms of projects 3 to 5 are explained in the glossary of the private repository kajjeb/ESP32-RT-ADR-ndt-evaluation (`doc/glossary.md`).

- **Nickname**: a short name for a board (Ibby for 1B88). The gateway looks it up by the last two MAC bytes and uses it as the player name.
