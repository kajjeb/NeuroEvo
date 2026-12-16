#pragma once
// The winner's post-tournament "interview" for the Stadium site (step 1f).
// Hardware-free: facts in, two short texts out (English and French), so it is
// all tested on the PC.
//
// How it works (the idea comes from microcontroland): every sentence is
// written in advance, and the facts choose which ones are used. No AI service,
// no cost, works offline. Facts and story stay apart in the site file: the
// numbers live in the standings, the words only tell them.
//
// Tone = how the winner talks, and it comes from a mood score (job C). The mood
// model follows M5PORKCHOP's idea (a score from -100 to +100 that wins raise and
// losses lower), simplified for a gateway that sees one result per hour: see
// class Moods. Three moods, three sentence pools: boastful, calm, humble, eight openers and eight closers each.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace ttjournal {

enum class Tone : uint8_t { Boastful, Calm, Humble };

// What one player did in one tournament, as the gateway knows it.
struct Facts {
    const char* name = "";
    const char* rival = "";
    uint16_t games = 0, won = 0, drawn = 0, lost = 0;
    uint8_t streak = 1;          // tournaments won in a row, this one included (0 if it did not win)
    int8_t mood = 5;             // -100..100 from Moods; 5 (calm) when unknown
    uint8_t opening = 255;       // cell it opened with most often as X, 0..8; 255 = no games as X
    uint8_t quickestWin = 0;     // fewest moves in one of its wins, 0 = no win recorded
    uint16_t seed = 0;           // picks the sentences; the tournament number gives a fresh pick each time
};

// Mood thresholds. At or above kBoastful the winner brags; at or below kHumble it is modest;
// in between it is calm. The site uses the same two numbers to name the mood (js/news.js).
constexpr int kBoastful = 15;
constexpr int kHumble = -5;

inline Tone toneForMood(int mood) {
    return mood >= kBoastful ? Tone::Boastful : mood <= kHumble ? Tone::Humble : Tone::Calm;
}
inline Tone toneFor(const Facts& f) { return toneForMood(f.mood); }

namespace detail {

struct Pair { const char* en; const char* fr; };

// Openers and closers, eight of each per tone. %s in an opener is the rival's name.
// The voices nod to geek lore (space-opera mentors, starship captain's logs, shonen
// battle cries, pirate dreamers, movie one-liners) in original words: no quotes, no names.
// Keep every opener under ~100 bytes (the buffers in writeInterview) and the full text
// under the 400-byte cap in TournamentReport.
constexpr int kPool = 8;

constexpr Pair kOpen[3][kPool] = {
    {{"Too easy. %s never had a chance.", "Trop facile. %s n'a jamais eu sa chance."},
     {"Write it down: the arena is mine, and %s knows it.", "Notez-le : l'arène est à moi, et %s le sait."},
     {"I would say I felt sorry for %s, but I did not.", "Je dirais que %s me fait pitié, mais non."},
     {"Power level? Off the charts. Sorry, %s.", "Niveau de puissance ? Hors normes. Désolé, %s."},
     {"I am going to be king of this arena, and %s just watched it happen.", "Je serai le roi de cette arène, et %s vient d'y assister."},
     {"Ninja focus, and %s never saw me coming.", "Concentration de ninja, et %s ne m'a pas vu venir."},
     {"Captain's log: %s was outmatched. Entirely.", "Journal de bord : %s était dépassé. Complètement."},
     {"Roll the credits. %s had a good run, and it is over.", "Générique de fin. %s a bien couru, c'est fini."}},
    {{"A good day's work against %s.", "Une bonne journée de travail contre %s."},
     {"%s played well. I played better.", "%s a bien joué. J'ai mieux joué."},
     {"Steady hands beat %s again.", "Des mains sûres ont battu %s."},
     {"Patience is a weapon, and %s gave way first.", "La patience est une arme, et %s a cédé avant moi."},
     {"Captain's log: the match against %s went to plan.", "Journal de bord : le match contre %s s'est déroulé comme prévu."},
     {"A calm mind sees the whole board, %s.", "Un esprit calme voit tout le plateau, %s."},
     {"Like water, I took the shape of %s's game, then ended it.", "Comme l'eau, j'ai pris la forme du jeu de %s, puis j'y ai mis fin."},
     {"Training pays off, even against %s.", "L'entraînement paie, même contre %s."}},
    {{"Phew. %s made me work for every point.", "Ouf. %s m'a fait travailler chaque point."},
     {"That was close, and %s deserves credit.", "C'était serré, et %s mérite du crédit."},
     {"Luck helped a little against %s, I admit it.", "La chance m'a un peu aidé contre %s, je l'avoue."},
     {"I was one move from losing to %s. One.", "J'étais à un coup de perdre contre %s. Un seul."},
     {"%s is stronger than the score says, and I know it.", "%s est plus fort que le score ne le dit, et je le sais."},
     {"Not my best fight. %s made me earn it.", "Pas mon meilleur combat. %s m'a fait mériter chaque point."},
     {"A win is a win, but %s nearly had me.", "Une victoire reste une victoire, mais %s a failli m'avoir."},
     {"My systems barely held against %s. Phew.", "Mes systèmes ont à peine tenu face à %s. Ouf."}}};

constexpr Pair kClose[3][kPool] = {
    {{"Who wants to try next?", "Qui veut essayer ensuite ?"},
     {"Bring your best. It will not be enough.", "Apportez votre meilleur jeu. Ça ne suffira pas."},
     {"The crowd loves me, and so do I.", "La foule m'adore, et moi aussi."},
     {"My fists are still warm. Next challenger!", "Mes poings sont encore chauds. Au prochain challenger !"},
     {"That was only the warm-up. Wait for the main event.", "Ce n'était que l'échauffement. Attendez le grand final."},
     {"Hyperdrive engaged. Next stop: legend.", "Hyperespace activé. Prochaine escale : la légende."},
     {"Call me the chosen one of tic-tac-toe.", "Appelez-moi l'élu du morpion."},
     {"Do not blame the player, blame the weights. Mine are perfect.", "Ne blâmez pas le joueur, blâmez les poids. Les miens sont parfaits."}},
    {{"Back to training now.", "Retour à l'entraînement."},
     {"On to the next one.", "Au suivant."},
     {"I will keep learning.", "Je continue d'apprendre."},
     {"Every game is a lesson.", "Chaque partie est une leçon."},
     {"Balance restored. Back to the dojo.", "L'équilibre est rétabli. Retour au dojo."},
     {"End of log. Standing by.", "Fin du journal. En attente."},
     {"The road is long. I have only just begun.", "La route est longue. Je viens à peine de commencer."},
     {"Same time next tournament.", "Rendez-vous au prochain tournoi."}},
    {{"I will train harder before the next one.", "Je m'entraînerai plus avant la prochaine."},
     {"Next time I want a wider gap.", "La prochaine fois, je veux un meilleur écart."},
     {"Hats off to my rival. Then back to work.", "Chapeau à mon rival. Puis retour au travail."},
     {"Every master was once a beginner. Back to it.", "Tout maître a été débutant un jour. Au travail."},
     {"I must fix my weak spot before the rematch.", "Je dois corriger ma faiblesse avant la revanche."},
     {"Thank you for the fight. I mean it.", "Merci pour le combat. Je le pense."},
     {"A close win teaches more than an easy one.", "Une victoire serrée apprend plus qu'une facile."},
     {"Rematch? I would like that. Better prepared this time.", "Une revanche ? Avec plaisir, mieux préparé cette fois."}}};

inline const char* cellEn(uint8_t c) {
    return c == 4 ? "the centre" : (c == 0 || c == 2 || c == 6 || c == 8) ? "a corner" : "an edge";
}
inline const char* cellFr(uint8_t c) {
    return c == 4 ? "le centre" : (c == 0 || c == 2 || c == 6 || c == 8) ? "un coin" : "un bord";
}

}  // namespace detail

// Writes the winner's interview. Returns false for a tie or a loss (nothing written):
// call it for the tournament winner only.
inline bool writeInterview(const Facts& f, char* en, size_t enCap, char* fr, size_t frCap) {
    if (f.won <= f.lost || en == nullptr || fr == nullptr || enCap == 0 || frCap == 0) return false;
    unsigned t = (unsigned)toneFor(f);
    const detail::Pair& o = detail::kOpen[t][f.seed % detail::kPool];
    const detail::Pair& c = detail::kClose[t][(f.seed / detail::kPool) % detail::kPool];
    char oe[128], of[128];
    snprintf(oe, sizeof oe, o.en, f.rival);
    snprintf(of, sizeof of, o.fr, f.rival);
    // The facts line. Always true: it is built from the numbers, never picked at random.
    char fe[160], ff[170];
    int ne = snprintf(fe, sizeof fe, "%u wins, %u draws and %u losses in %u games.", f.won, f.drawn, f.lost, f.games);
    int nf = snprintf(ff, sizeof ff, "%u victoires, %u nuls et %u défaites en %u parties.", f.won, f.drawn, f.lost, f.games);
    if (f.opening < 9) {
        ne += snprintf(fe + ne, sizeof fe - ne, " I like to open in %s.", detail::cellEn(f.opening));
        nf += snprintf(ff + nf, sizeof ff - nf, " J'aime ouvrir par %s.", detail::cellFr(f.opening));
    }
    if (f.quickestWin >= 5) {   // a win needs at least 5 moves in all
        ne += snprintf(fe + ne, sizeof fe - ne, " Quickest win: %u moves.", f.quickestWin);
        nf += snprintf(ff + nf, sizeof ff - nf, " Victoire la plus rapide : %u coups.", f.quickestWin);
    }
    if (f.streak >= 2) {
        ne += snprintf(fe + ne, sizeof fe - ne, " That is %u tournaments in a row.", f.streak);
        nf += snprintf(ff + nf, sizeof ff - nf, " Déjà %u tournois d'affilée.", f.streak);
    }
    snprintf(en, enCap, "%s %s %s", oe, fe, c.en);
    snprintf(fr, frCap, "%s %s %s", of, ff, c.fr);
    return true;
}

// A mood score per player id, -100 (gloomy) to +100 (cocky), kept in RAM like Streaks.
// After each finished tournament:  mood = old mood / 2 + push
//   push = (wins - losses) as % of decisive games x 6, limited to +-40   (the margin)
//        + 10 per extra tournament won in a row, up to 30        (the streak)
// The halving is the "fade" (M5PORKCHOP's momentum fades in about 30 s; here the unit is one
// tournament, about an hour): an old win counts half as much each time. "Decisive" = games that
// were not draws, because most games between two good players are draws and would hide the
// margin. Examples: 209 wins to 197 gives +17 (boastful at once); 5 wins ahead of 400 decisive
// games gives +7 (calm); the push is capped at +40 (from about 270 wins to 130); a loss pulls a
// cocky player back toward calm and a winner who was low stays humble. Tune kMarginScale, kMarginCap, kStreakStep below.
class Moods {
public:
    static constexpr int kMarginScale = 600;   // push per 100% margin of decisive games (6 per point)
    static constexpr int kMarginCap = 40;      // biggest push the margin alone can give
    static constexpr int kStreakStep = 10;     // extra push per tournament in a row after the first
    static constexpr int kStreakMax = 3;       // streak bonus stops growing after this many steps
    // Returns the mood after this tournament. wins/losses/games are the player's own.
    int8_t update(const char* id, uint16_t wins, uint16_t losses, uint16_t /*games*/, uint8_t streak) {
        Entry* e = find(id);
        if (!e) {
            e = &list_[next_++ % kMax];
            snprintf(e->id, sizeof e->id, "%s", id);
            e->mood = 0;
        }
        int decisive = (int)wins + (int)losses;
        int push = decisive ? ((int)wins - (int)losses) * kMarginScale / decisive : 0;
        push = push > kMarginCap ? kMarginCap : push < -kMarginCap ? -kMarginCap : push;
        if (streak >= 2) push += (streak - 1 > kStreakMax ? kStreakMax : streak - 1) * kStreakStep;
        int m = e->mood / 2 + push;
        e->mood = (int8_t)(m > 100 ? 100 : m < -100 ? -100 : m);
        return e->mood;
    }
private:
    static constexpr int kMax = 8;
    struct Entry { char id[5] = ""; int8_t mood = 0; };
    Entry* find(const char* id) {
        for (auto& e : list_) if (e.id[0] && strncmp(e.id, id, sizeof e.id - 1) == 0) return &e;
        return nullptr;
    }
    Entry list_[kMax];
    unsigned next_ = 0;
};

// Tournament wins in a row, per player id, kept in RAM (a reboot starts the counts again).
// Holds a handful of ids; when full, the oldest is dropped.
class Streaks {
public:
    // Call once per finished tournament for each player. Returns the streak after this one.
    uint8_t update(const char* id, bool wonIt) {
        Entry* e = find(id);
        if (!e) {
            e = &list_[next_++ % kMax];
            snprintf(e->id, sizeof e->id, "%s", id);
            e->streak = 0;
        }
        e->streak = wonIt ? (uint8_t)(e->streak < 255 ? e->streak + 1 : 255) : 0;
        return e->streak;
    }
private:
    static constexpr int kMax = 8;
    struct Entry { char id[5] = ""; uint8_t streak = 0; };
    Entry* find(const char* id) {
        for (auto& e : list_) if (e.id[0] && strncmp(e.id, id, sizeof e.id - 1) == 0) return &e;
        return nullptr;
    }
    Entry list_[kMax];
    unsigned next_ = 0;
};

}  // namespace ttjournal
