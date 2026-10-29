// Random.h - the game's random number generator (R250, Kirkpatrick-Stoll).
// Reconstructed from Chaos.exe; module name inferred (the functions lie
// between NetLoad.cpp and RealmView.cpp, see re/symbols/functions.csv).
#ifndef MANA_RANDOM_H
#define MANA_RANDOM_H

#include <stdint.h>

#define R250_SIZE 250

// Memory layout as in Chaos.exe (1008 bytes): read index, tap index, table.
struct R250
{
    uint32_t index;                 // +0x000
    uint32_t tap;                   // +0x004, starts 103 entries ahead
    uint32_t table[R250_SIZE];      // +0x008
};

void R250_Seed(R250 *rng, uint32_t seed);
uint32_t R250_Next(R250 *rng);

#endif
