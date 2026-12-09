# Does esp-nn speed up the engine?

Step 1 idea from [ideas-from-related-repos.md](ideas-from-related-repos.md): use
[espressif/esp-nn](https://github.com/espressif/esp-nn) (checked at commit 9f16d67, Dec 2026)
for the `Mlp` forward pass on the ESP32-S3.

## Short answer
Probably not worth it for Tic-Tac-Toe. Press **T** on the Cardputer to measure before deciding.

## Why esp-nn fits badly
- `esp_nn_fully_connected_s8` writes **int8** outputs after a requantisation step
  (multiplier and shift). Our hidden layer keeps int32 sums after ReLU, and the output
  logits are int32 compared for ties. Squeezing both to int8 changes which moves tie and
  so changes training results: `test_reference_match` would no longer hold.
- Our layers are tiny (18 -> 16 -> 9). esp-nn's own source says the requantisation
  "per row costs more than the MACs of a short row". Its fast S3 path wants rows of
  16 bytes or more and 16-byte aligned data; our rows are 18 and 16 bytes long, with the
  bias stored inside each row, so every genome would have to be copied into a new layout.
- Training calls `forwardBinary`, which skips the first layer's multiplications: inputs are
  0 or 1, so it only adds the weights of the 4 to 6 occupied squares. esp-nn would do all
  18 multiplications for every hidden neuron.

## How big the forward pass is (PC count, random networks)
| | net evaluations per child | per generation (32 children) |
|---|---|---|
| Phase 1 (defence) | about 160 | about 5,200 |
| Phase 2 (+ random opponent) | about 630 | about 20,000 |

Each evaluation is about 80 additions and 70 multiply-adds. A rough guess for 240 MHz is
1 to 3 us each, so 5 to 15 ms of the 135 ms phase-1 generation and 20 to 60 ms of the
400 ms phase-2 generation. That guess is the reason to measure first: even a free forward
pass would only save that share.

## Measuring on the device
Press **T** while training. The Cardputer times one generation's worth of fitness calls
(32 x the current champion), then the same number of forward passes alone, then (in phase 2)
the 64 DP-table clears. The status line shows `fit <ms> fwd <%> mem <%>` for 10 s and the
serial monitor prints a `[prof]` line with the raw numbers.

What to do with the result:
- `fwd` under about 30%: leave the forward pass alone and look at the search code
  (`lossMass`, `randomDp`, `status`, `boardCode`) instead.
- `fwd` above about 50%: try a hand-written S3 path for the output layer first (16 int32
  x int8 multiply-adds), behind a compile-time switch, with the plain C++ path kept for
  the PC tests. esp-nn is still unlikely to help at these sizes.

Bigger networks later (Bobiverse 9-6-3 is even smaller; the NDT CNN is a separate track)
do not change this. esp-nn and esp-dl matter for the NDT CNN, not for the evolution engine.

## Dual-core retry (D key)
The old `fast.ino` split fitness over both cores and ran about 14x slower on the device
(0.1 against 1.4 generations per second), cause never found. Press **D** while training: the
Cardputer runs one generation's 32 fitness calls on core 1, then 16 on each core. The
second core gets its own copy of the `Context` (59 KB, internal RAM, freed afterwards), so
the cores share no writable memory. The status line shows `1c <ms> 2c <ms> x<speedup>` and
the serial monitor prints a `[dual]` line with each core's time. `BAD` means the two runs
gave different fitness sums, which would be a bug.

T and D time both phases each time, on the current champion: they switch the phase for
the test only, so no reset is needed and the saved champion is kept.

Compare the three methods, in each phase:
1. Training rate on screen (gen/s): today's single-core training, everything included.
2. **T**: how much of the fitness time is the network (the esp-nn question).
3. **D**: what two cores would give for the fitness part.

If D shows a speed-up near x2, putting it into `Evolution` is worth doing (a hook that
scores children in two batches, with the plain loop kept for the PC tests). If it shows
a slowdown, the per-core timings say whether core 0 itself is slow or the two cores slow
each other down.

## Results on the Cardputer (2026-12-05, commit 2152ea1, champion at gen 6174)
| | Phase 1 | Phase 2 |
|---|---|---|
| Fitness, 32 children, one core | 231 ms | 588 ms |
| Net evaluations per generation | 9,056 | about 24,300 |
| Forward pass share (T) | 50% | 53% |
| One forward pass | 12.9 us | 12.9 us |
| DP table clears | none | 5 ms (under 1%) |
| Fitness on two cores (D) | 132 ms, x1.7 | 335 ms, x1.7 |
| Two-core results equal to one core | yes | yes |

What this says:
- My PC-based guess (forward pass 10 to 15%) was wrong. It is about half the fitness time.
  A forward pass costs about 3,000 cycles for about 150 additions and multiply-adds,
  which looks slow. The same pass measured 10.7 us in an earlier build of the profiler,
  so code placement in flash (instruction cache) may matter.
- The DP-table clears are not the phase-2 cost, as was assumed before. Phase 2 is slower
  because it evaluates the network about 2.7x as often.
- Two cores work this time: x1.7 with identical results. The dual-core test takes about
  63 KB of heap at its peak (the second Context).
- For the same 16 children, core 0 took 82 ms and core 1 took 132 ms. Core 0 used a
  malloc'd Context and core 1 the static one. Why core 0 is faster is not known yet.

## Two-core training (branch step1-dual-core)
`Evolution::setBatchScorer()` lets the firmware score a generation's children itself. The
engine draws all mutations first, in the same order as before, so the run is identical
as long as fitness draws no random numbers (tested: `test_batch_scorer_gives_the_same_run`,
`test_two_contexts_give_the_same_run`). The Cardputer starts a worker on core 0 with its
own Context. Both cores take the next unscored child from a shared counter, so the faster
core does more. `TTT_DUAL_CORE 0` builds the one-core version. **C** (key or serial)
switches between one and two cores while training, to compare gens/s directly.

## Compiler flags and code placement (branch step1-forward-speed)
Reading the compiled code showed three things: the framework's `-Os` came after our `-O2`
and won; the atomic evaluation counter became a library call per evaluation (the build
turns hardware atomics off); and the fitness code runs from flash through the cache.

| Cardputer, phase 2 | before (31fa941) | -O2 + per-Context counter | same + code in IRAM |
|---|---|---|---|
| gens/s, two cores | 3.1-3.2 | 4.9-5.1 | 4.9-5.0 |
| gens/s, one core | 1.4-1.5 | 2.2 | 2.2 |
| one forward pass | 12.9 us | 9.35 us | 9.35 us |
| fitness x32, phase 1 / 2 | 237 / 590 ms | 186 / 411 ms | 186 / 410 ms |

IRAM gave nothing (the hot code already fits in the cache) and cost 1.5 KB of RAM, so it
was dropped. `-O2` everywhere costs about 52 KB of flash and shows one framework warning
(`USBMSC.cpp _lun may be used uninitialized`), not from our code.

The forward pass is still about half of fitness at about 2,200 cycles. Hand-written S3
SIMD assembly could cut that, but kajjeb decided against it (2026-12-05): the engine stays
standard C++ plus the official ESP32 Arduino/FreeRTOS APIs, so it builds and runs on any
board. Two-core training uses only `xTaskCreatePinnedToCore` and semaphores, and is
skipped on single-core chips (`portNUM_PROCESSORS`).
