// Step 1e test on the PC (`pio run -e rival_sim`, then run
// .pio/build/rival_sim/program). Two player nodes, the same library code as
// the SuperMini: they play a tournament through NodeTrainer::pick() (vary on,
// as on the boards), then each trains between tournaments, as the gateway's
// hourly TICK allows. Node A may learn its rival's habits; node B never does.
// Answers: how many games per tournament make learning the rival pay off?
//
//   program <games> <learnA 0|1> <tournaments> <gensBetween> <seedA> <seedB> <champA.txt> <champB.txt> [vary] [asPlayedA 0|1]
//
// asPlayedA = 1: node A's fitness also counts its own second choices
// (NodeTrainer::setScoreAsPlayed). Node B never does.
// The champions are NEVO lines (GenomeText.h), e.g. from `stall_bench make`,
// so both nodes start from well-trained phase 2 networks, as on the boards.
//
// Output lines, one per tournament (A's view):
//   [t] tournament wins draws losses rivalScore defence randomScore positionsKnown
// (defence and randomScore count second choices too when asPlayedA is on)
#include <GenomeText.h>
#include <MemoryStorage.h>
#include <TttNode.h>
#include <stdio.h>
#include <stdlib.h>

using tttnode::NodeTrainer;

static uint32_t now = 0;   // fake clock: 400 ms per generation, as on the board

static void train(NodeTrainer& t, uint32_t gens) {
    for (uint32_t i = 0; i < gens; i++) t.step(now += 400);
}

// One game, A plays X when aFirst. Returns +1 A won, 0 draw, -1 A lost.
static int play(NodeTrainer& a, NodeTrainer& b, bool aFirst) {
    int8_t board[9] = {0};
    int8_t side = 1;
    while (ttt::status(board) == ttt::kPlaying) {
        NodeTrainer& mover = (side == 1) == aFirst ? a : b;
        int cell = mover.pick(board, side);
        board[cell] = side;
        side = -side;
    }
    int8_t aSide = aFirst ? 1 : -1;
    a.gameOver(board, aSide);
    b.gameOver(board, int8_t(-aSide));
    ttt::Status st = ttt::status(board);
    if (st == ttt::kDraw) return 0;
    return (st == ttt::kXWins) == aFirst ? 1 : -1;
}

// Puts the champion from a NEVO file into the node's storage, as if saved on the board.
static bool loadFile(const char* path, neuroevo::Storage& s) {
    static char line[4096];
    FILE* f = fopen(path, "r");
    if (!f || !fgets(line, sizeof line, f)) return false;
    fclose(f);
    ttt::Genome g;
    neuroevo::ChampionMeta meta;
    if (!neuroevo::genomeFromText(line, tttnode::kDataVersion, g, meta)) return false;
    return neuroevo::saveChampion(s, tttnode::kChampionKey, tttnode::kDataVersion, g, meta);
}

int main(int argc, char** argv) {
    if (argc < 9) {
        fprintf(stderr, "usage: %s games learnA tournaments gensBetween seedA seedB champA champB [vary]\n", argv[0]);
        return 1;
    }
    int games = atoi(argv[1]);
    bool learnA = atoi(argv[2]) != 0;
    int tournaments = atoi(argv[3]);
    uint32_t between = (uint32_t)atol(argv[4]);
    uint32_t seedA = (uint32_t)atol(argv[5]), seedB = (uint32_t)atol(argv[6]);
    int vary = argc > 9 ? atoi(argv[9]) : tttnode::kDefaultVariety;
    bool asPlayedA = argc > 10 && atoi(argv[10]) != 0;

    static neuroevo::MemoryStorage sa, sb;
    if (!loadFile(argv[7], sa) || !loadFile(argv[8], sb)) {
        fprintf(stderr, "cannot load the champion files\n");
        return 1;
    }
    NodeTrainer* a = new NodeTrainer(sa, seedA);
    NodeTrainer* b = new NodeTrainer(sb, seedB);
    a->begin();
    b->begin();
    a->setLearning(learnA);
    b->setLearning(false);
    a->setVariety(uint8_t(vary));
    b->setVariety(uint8_t(vary));
    a->setScoreAsPlayed(asPlayedA);
    b->setScoreAsPlayed(false);   // B stays as before step e
    fprintf(stderr, "loaded: A phase %d fit %d, B phase %d fit %d\n", a->phase(), (int)a->champion().fitness,
            b->phase(), (int)b->champion().fitness);

    for (int t = 1; t <= tournaments; t++) {
        int w = 0, d = 0, l = 0;
        for (int g = 0; g < games; g++) {
            int r = play(*a, *b, g % 2 == 0);
            w += r > 0;
            d += r == 0;
            l += r < 0;
        }
        tttlink::NodeLink::Training s = a->training(0);
        printf("[t] %d %d %d %d %u %u %u %u\n", t, w, d, l, a->rivalScore(), s.defence, s.randomScore,
               a->rival().used);
        fflush(stdout);
        if (t == tournaments) break;   // no training after the last one
        train(*a, between);
        train(*b, between);
    }
    return 0;
}
