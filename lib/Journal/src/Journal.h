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
// Tone = how the winner talks. Here it comes straight from the streak and the
// margin of victory. Job C (moods, later) will replace toneFor() with a real
// mood score; the sentence pools below do not change.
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
    uint8_t opening = 255;       // cell it opened with most often as X, 0..8; 255 = no games as X
    uint8_t quickestWin = 0;     // fewest moves in one of its wins, 0 = no win recorded
    uint16_t seed = 0;           // picks the sentences; the tournament number gives a fresh pick each time
};

// Boastful after a streak or a big margin, humble after a narrow win, calm between.
inline Tone toneFor(const Facts& f) {
    if (f.streak >= 2 || f.won >= 2u * f.lost + 20u) return Tone::Boastful;
    if (f.games && (int)(f.won - f.lost) <= (int)(f.games / 20u)) return Tone::Humble;   // under 5 points apart
    return Tone::Calm;
}

namespace detail {

struct Pair { const char* en; const char* fr; };

// Openers and closers, three of each per tone. %s in an opener is the rival's name.
constexpr Pair kOpen[3][3] = {
    {{"Too easy. %s never had a chance.", "Trop facile. %s n'a jamais eu sa chance."},
     {"Write it down: the arena is mine, and %s knows it.", "Notez-le : l'arène est à moi, et %s le sait."},
     {"I would say I felt sorry for %s, but I did not.", "Je dirais que %s me fait pitié, mais non."}},
    {{"A good day's work against %s.", "Une bonne journée de travail contre %s."},
     {"%s played well. I played better.", "%s a bien joué. J'ai mieux joué."},
     {"Steady hands beat %s again.", "Des mains sûres ont battu %s."}},
    {{"Phew. %s made me work for every point.", "Ouf. %s m'a fait travailler chaque point."},
     {"That was close, and %s deserves credit.", "C'était serré, et %s mérite du crédit."},
     {"Luck helped a little against %s, I admit it.", "La chance m'a un peu aidé contre %s, je l'avoue."}}};

constexpr Pair kClose[3][3] = {
    {{"Who wants to try next?", "Qui veut essayer ensuite ?"},
     {"Bring your best. It will not be enough.", "Apportez votre meilleur jeu. Ça ne suffira pas."},
     {"The crowd loves me, and so do I.", "La foule m'adore, et moi aussi."}},
    {{"Back to training now.", "Retour à l'entraînement."},
     {"On to the next one.", "Au suivant."},
     {"I will keep learning.", "Je continue d'apprendre."}},
    {{"I will train harder before the next one.", "Je m'entraînerai plus avant la prochaine."},
     {"Next time I want a wider gap.", "La prochaine fois, je veux un meilleur écart."},
     {"Hats off to my rival. Then back to work.", "Chapeau à mon rival. Puis retour au travail."}}};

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
    const detail::Pair& o = detail::kOpen[t][f.seed % 3];
    const detail::Pair& c = detail::kClose[t][(f.seed / 3) % 3];
    char oe[80], of[80];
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
