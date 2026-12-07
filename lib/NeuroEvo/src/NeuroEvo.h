#pragma once
// Hardware-free neuroevolution engine. No Arduino or M5 includes in here.
//
// Neuroevolution = training a neural network by evolution instead of by
// calculus: copy the best networks with small random changes, keep whichever
// copies score best, repeat. The pieces:
//   Rng.h          random numbers that can be replayed from a seed
//   Genome.h       one network's weights as a flat byte list, plus mutation
//   Mlp.h          the network itself: inputs -> hidden neurons -> outputs
//   Evolution.h    the keep-the-best loop over a population of genomes
//   Persistence.h  saving the best genome (the champion) to flash
//   GenomeText.h   a champion as one line of text, to copy it over the serial port
//
// Short names and C++ habits used in this code (kName, name_, templates...)
// are explained in doc/glossary.md.
#include "Evolution.h"
#include "Genome.h"
#include "GenomeText.h"
#include "Mlp.h"
#include "Persistence.h"
#include "Rng.h"
