// Stall-breaker comparison on the PC (`pio run -e stall_bench`, then run
// .pio/build/stall_bench/program). Hardware-free: the same library code as the
// Cardputer, so a run's results (not its speed) match what the device would do
// with the same seed. Speed must still be measured on the device.
//
//   program make <seed> <stallTarget> <maxGens>
//       Trains from scratch until phase 2 has stalled for stallTarget
//       generations, then prints the champion as one NEVO line (GenomeText.h).
//   program run <champion.txt> <off|A|B> <seed> <gens> [every] [warm]
//       Restarts from that champion (marked as stalled, like the device's
//       stall snapshot) with the chosen stall mode and runs <gens> generations.
//       Prints a progress line every <every> generations (default 1000).
//       warm > 0: first train with mode off until the stall reaches <warm>
//       again (a worn-out population, as on the device), then switch to the
//       mode. Same seed = same warm-up, so off, A and B split from one point.
//       Needed because loading a champion rebuilds the population, and that
//       alone often ends a stall.
//
// Output lines start with a tag so a script can pick them out:
//   [prog] mode seed gen fitness lossPct x100 randomScore x10 restarts
//   [end]  the same, for the last generation, plus first-improvement generation
#include <NeuroEvo.h>
#include <TicTacToe.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const uint16_t kDataVersion = 4;   // same as the Cardputer's saved format

static ttt::Context ctx;   // about 59 KB, so not on the stack

static double seconds() { return (double)clock() / CLOCKS_PER_SEC; }

static int make(uint32_t seed, uint32_t stallTarget, uint32_t maxGens) {
    neuroevo::Rng rng(seed);
    ttt::setup(ctx);
    ttt::Evo evo(ttt::fitness, &ctx, rng, ttt::randomInit);
    evo.init();
    double t0 = seconds();
    while (evo.generations() < maxGens) {
        evo.step();
        ttt::maybeAdvancePhase(evo, ctx);
        if (evo.generations() % 1000 == 0)
            fprintf(stderr, "gen %u phase %d fitness %d stall %u  %.0f gens/s\n", (unsigned)evo.generations(),
                    ctx.phase, (int)evo.champion().fitness, (unsigned)evo.generationsSinceImprovement(),
                    evo.generations() / (seconds() - t0 + 1e-9));
        if (ctx.phase == 2 && evo.generationsSinceImprovement() >= stallTarget) break;
    }
    neuroevo::ChampionMeta meta = {evo.generations(), (uint8_t)ctx.phase, {0, 0, 0}};
    static char line[27 + 2 * ttt::Net::kParams];
    neuroevo::genomeToText(evo.champion(), kDataVersion, meta, line, sizeof line);
    puts(line);
    fprintf(stderr, "done: gen %u stall %u fitness %d\n", (unsigned)evo.generations(),
            (unsigned)evo.generationsSinceImprovement(), (int)evo.champion().fitness);
    return 0;
}

static void report(const char* tag, const char* mode, uint32_t seed, ttt::Evo& evo, uint32_t start, long firstImprove) {
    const ttt::Genome& c = evo.champion();
    int loss = ttt::kDefenceScale - ttt::defenceScore(c, ctx);   // 1/100 of a percent
    int rs = ttt::randomScore(c, ctx);                            // 1/10 of a percent
    printf("%s %s seed %u gen %u fitness %d loss %d.%02d%% random %d.%d%% restarts %u first_improve %ld\n", tag, mode,
           (unsigned)seed, (unsigned)(evo.generations() - start), (int)c.fitness, loss / 100, loss % 100, rs / 10,
           rs % 10, (unsigned)evo.restarts(), firstImprove);
    fflush(stdout);
}

static int run(const char* path, const char* mode, uint32_t seed, uint32_t gens, uint32_t every, uint32_t warm) {
    FILE* f = fopen(path, "r");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); return 1; }
    static char line[4096];
    if (!fgets(line, sizeof line, f)) { fclose(f); return 1; }
    fclose(f);
    ttt::Genome seedGenome;
    neuroevo::ChampionMeta meta;
    if (!neuroevo::genomeFromText(line, kDataVersion, seedGenome, meta)) {
        fprintf(stderr, "not a NEVO v%u line\n", kDataVersion);
        return 1;
    }

    neuroevo::StallConfig sc;
    if (!strcmp(mode, "A")) sc.mode = neuroevo::StallMode::kBigSteps;
    else if (!strcmp(mode, "B")) sc.mode = neuroevo::StallMode::kRestart;
    else if (strcmp(mode, "off")) { fprintf(stderr, "mode is off, A or B\n"); return 1; }

    neuroevo::Rng rng(seed);
    ttt::setup(ctx);
    ctx.phase = meta.phase == 2 ? 2 : 1;
    ttt::Evo evo(ttt::fitness, &ctx, rng, ttt::randomInit);
    evo.setGenerations(meta.generations);
    evo.init(&seedGenome);
    if (warm > 0) {
        uint32_t w = 0;
        while (evo.generationsSinceImprovement() < warm && w < 1000000) {
            evo.step();
            ttt::maybeAdvancePhase(evo, ctx);
            w++;
        }
        fprintf(stderr, "warm-up: %u generations until the stall reached %u\n", (unsigned)w, (unsigned)warm);
        sc.triggerGens = warm;   // the mode acts from the first generation after the split
        evo.setStall(sc);
    } else {
        evo.setStall(sc);
        // The snapshot was taken after a long stall: start the stall count at the
        // trigger, so A and B act from the first generation, as on the device.
        evo.markStalled(sc.triggerGens);
    }
    uint32_t start = evo.generations();
    long firstImprove = -1;
    report("[start]", mode, seed, evo, start, firstImprove);
    double t0 = seconds();
    for (uint32_t i = 1; i <= gens; i++) {
        if (evo.step() && firstImprove < 0) firstImprove = (long)i;
        ttt::maybeAdvancePhase(evo, ctx);
        if (i % every == 0 && i != gens) report("[prog]", mode, seed, evo, start, firstImprove);
    }
    report("[end]", mode, seed, evo, start, firstImprove);
    fprintf(stderr, "%.1f gens/s on this PC (not the device's speed)\n", gens / (seconds() - t0 + 1e-9));
    return 0;
}

int main(int argc, char** argv) {
    if (argc >= 5 && !strcmp(argv[1], "make"))
        return make((uint32_t)strtoul(argv[2], 0, 10), (uint32_t)strtoul(argv[3], 0, 10),
                    (uint32_t)strtoul(argv[4], 0, 10));
    if (argc >= 6 && !strcmp(argv[1], "run"))
        return run(argv[2], argv[3], (uint32_t)strtoul(argv[4], 0, 10), (uint32_t)strtoul(argv[5], 0, 10),
                   argc >= 7 ? (uint32_t)strtoul(argv[6], 0, 10) : 1000,
                   argc >= 8 ? (uint32_t)strtoul(argv[7], 0, 10) : 0);
    fprintf(stderr,
            "usage:\n  %s make <seed> <stallTarget> <maxGens>  > champion.txt\n"
            "  %s run <champion.txt> <off|A|B> <seed> <gens> [every] [warm]\n",
            argv[0], argv[0]);
    return 2;
}
