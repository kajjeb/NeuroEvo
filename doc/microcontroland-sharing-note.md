# Note for branbriere: NeuroEvo for the microcontroland citizens

The note sent to branbriere, author of microcontroland, on how this engine could give his citizens children and generations. French first, English below. Background: [microcontroland-notes.md](microcontroland-notes.md).

---

## Français

*(English version below.)*

Salut!

Comme promis, voici le moteur de neuroévolution que j'ai bâti pour mon projet tic-tac-toe sur ESP32-S3. Tu m'as inspiré avec microcontroland, alors je te le renvoie au cas où ça t'aiderait pour l'hérédité et les générations de tes citoyens.

**Lien :** https://github.com/kajjeb/NeuroEvo
Seul le dossier `lib/NeuroEvo/src/` t'intéresse. Le reste, c'est mon tic-tac-toe. C'est du C++ pur, sans Arduino (sauf `PreferencesStorage.h` pour la NVS), et des tests tournent sur PC. Licence MIT : tu peux tout utiliser, il faut juste garder l'avis de copyright et de licence si tu copies les fichiers.

**Ce qui colle déjà avec tes citoyens**
- `Mlp<9, 6, 3>` : même forme que ton réseau 9-6-3, et même ordre des poids (neurone par neurone : 9 poids puis le biais, puis les sorties : 6 poids puis le biais). Ça fait 81 octets, donc tes dumps de poids se chargent directement.
- `Rng.h` : le même générateur que toi, xoshiro128** initialisé par splitmix32.
- `Genome.h` : `Genome<81>` contient les 81 poids int8 plus un score (fitness). `mutate()` donne à chaque enfant un pas aléatoire (±2, 4, 8 ou 16) et une part aléatoire de poids modifiés (0,5 à 10 %). Le pas de 1 nuisait dans mes essais.
- `Persistence.h` : sauvegarde un génome en NVS avec version et somme de contrôle (facultatif).

**Deux choses à vérifier chez toi**
- Mes neurones cachés utilisent ReLU avec des sommes entières int32, et des entrées int8. Si tes citoyens utilisent une autre activation (tanh en float par exemple), garde ton propre calcul et prends seulement `Genome` + `mutate`. Ton échelle ×5/127 ne change rien à l'évolution. Avec ReLU, les sorties de mon `Mlp` sont simplement 127/5 fois plus grandes que les tiennes, et c'est la même sortie qui gagne.
- `Evolution.h` ne colle probablement pas à une société. Il fait du (μ + λ) élitiste : 8 parents, 32 enfants mutés, une fonction qui note chaque enfant d'un coup, et on garde les 8 meilleurs, des milliers de fois. Chez toi, la note vient d'une vie entière (élections, satisfaction, révoltes), et un enfant a deux parents. Tu écrirais donc ta propre boucle naissance/mort, avec un croisement.

**Croisement (pas encore dans la bibliothèque, compilé mais non testé en vrai)**
Chaque neurone (ses poids et son biais) vient en entier d'un des deux parents, puis on fait une légère mutation :

```cpp
#include <NeuroEvo.h>
#include <string.h>

using Brain = neuroevo::Mlp<9, 6, 3>;
using Genome = Brain::G;   // 81 octets de poids + fitness

void crossover(const Genome& a, const Genome& b, Genome& child, neuroevo::Rng& rng) {
    size_t pos = 0;
    for (int n = 0; n < Brain::kHidden + Brain::kOut; n++) {
        size_t len = n < Brain::kHidden ? Brain::kHiddenStride : Brain::kOutStride;
        const Genome& from = rng.range(0, 2) ? a : b;
        memcpy(child.w + pos, from.w + pos, len);
        pos += len;
    }
    child.fitness = 0;
}

// Naissance :
//   crossover(mere, pere, enfant, rng);
//   neuroevo::mutate(enfant, rng);
// Utilisation :
//   int8_t in[9] = {...}; int32_t out[3];
//   Brain::forward(enfant, in, out);   // plus grande sortie = décision
```

Si les parents vivent sur des nœuds différents, 81 octets passent sans problème dans un seul message ESP-NOW (limite 250).

Si ça t'intéresse, je peux ajouter `crossover()` au moteur avec des tests. Le fichier `doc/glossary.md` explique tous les termes et noms abrégés du code.

Au plaisir de voir naître la première génération!

kajjeb

---

## English

Hi!

As promised, here is the neuroevolution engine I built for my tic-tac-toe project on ESP32-S3. microcontroland inspired it, so I'm passing it back in case it helps with heredity and generations for your citizens.

**Link:** https://github.com/kajjeb/NeuroEvo
Only the `lib/NeuroEvo/src/` folder matters to you. The rest is my tic-tac-toe. It is plain C++ with no Arduino code (except `PreferencesStorage.h` for NVS), and its tests run on a PC. MIT license: use anything, just keep the copyright and license notice if you copy the files.

**What already fits your citizens**
- `Mlp<9, 6, 3>`: the same shape as your 9-6-3 network, and the same weight order (neuron by neuron: 9 weights then the bias, then the outputs: 6 weights then the bias). That is 81 bytes, so your weight dumps load straight in.
- `Rng.h`: the same generator you use, xoshiro128** seeded by splitmix32.
- `Genome.h`: `Genome<81>` holds the 81 int8 weights plus a score (fitness). `mutate()` gives each child a random step size (±2, 4, 8 or 16) and a random share of weights changed (0.5 to 10%). A step of 1 hurt in my runs.
- `Persistence.h`: saves a genome to NVS with a version and checksum (optional).

**Two things to check on your side**
- My hidden neurons use ReLU with int32 integer sums, and int8 inputs. If your citizens use another activation (tanh in float, for example), keep your own forward pass and take only `Genome` + `mutate`. Your ×5/127 scale changes nothing for evolution. With ReLU, my `Mlp` outputs are simply 127/5 times larger than yours, and the same output wins.
- `Evolution.h` probably does not fit a society. It runs elitist (μ + λ): 8 parents, 32 mutated children, one function scores every child at once, keep the best 8, thousands of times. In your world the score comes from a whole lifetime (elections, satisfaction, revolts), and a child has two parents. So you would write your own birth/death loop, with a crossover.

**Crossover (not in the library yet; compiled, not tested for real)**
Each neuron (its weights and bias) comes whole from one of the two parents, then a light mutation:

```cpp
#include <NeuroEvo.h>
#include <string.h>

using Brain = neuroevo::Mlp<9, 6, 3>;
using Genome = Brain::G;   // 81 weight bytes + fitness

void crossover(const Genome& a, const Genome& b, Genome& child, neuroevo::Rng& rng) {
    size_t pos = 0;
    for (int n = 0; n < Brain::kHidden + Brain::kOut; n++) {
        size_t len = n < Brain::kHidden ? Brain::kHiddenStride : Brain::kOutStride;
        const Genome& from = rng.range(0, 2) ? a : b;
        memcpy(child.w + pos, from.w + pos, len);
        pos += len;
    }
    child.fitness = 0;
}

// Birth:
//   crossover(mother, father, child, rng);
//   neuroevo::mutate(child, rng);
// Use:
//   int8_t in[9] = {...}; int32_t out[3];
//   Brain::forward(child, in, out);   // largest output = decision
```

If the parents live on different nodes, 81 bytes fit easily in one ESP-NOW message (250-byte limit).

If you're interested, I can add `crossover()` to the engine with tests. `doc/glossary.md` explains every term and short name in the code.

Looking forward to seeing the first generation born!

kajjeb
