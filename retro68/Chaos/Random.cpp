// Random.cpp - the game's random number generator (R250).
// Reconstructed from Chaos.exe; verified against the original x86 code by
// tools/x86oracle/test_random.py.

#include "Random.h"

// Chaos.exe 0x006D0B44: LCG state of the seeding, a global in the original
// (it survives between seedings).
static uint32_t gR250SeedState;

// Chaos.exe 0x005C8594: successor of each table index (i + 1, wrapping).
static uint32_t NextIndex(uint32_t i)
{
    return i + 1 == R250_SIZE ? 0 : i + 1;
}

// Chaos.exe 0x00538770 (__thiscall)
void R250_Seed(R250 *rng, uint32_t seed)
{
    gR250SeedState = seed;
    rng->index = 0;
    rng->tap = 103;
    // Fill from the last entry down. Each word is bits 16..47 of the 64-bit
    // product state * 0x41C64E6D + 0x3039; the state keeps the low 32 bits.
    for (int i = R250_SIZE - 1; i >= 0; i--) {
        uint64_t product = (uint64_t)gR250SeedState * 0x41C64E6Du + 0x3039u;
        gR250SeedState = (uint32_t)product;
        rng->table[i] = (uint32_t)(product >> 16);
    }
    // Make 32 words linearly independent: word 3 + 7k gets bit 31 - k set
    // and the bits above it cleared.
    uint32_t mask = 0xFFFFFFFFu;
    uint32_t bit = 0x80000000u;
    for (int k = 0; bit != 0; k++) {
        rng->table[3 + 7 * k] = (rng->table[3 + 7 * k] & mask) | bit;
        bit >>= 1;
        mask >>= 1;
    }
}

// Chaos.exe 0x00538800 (__fastcall)
uint32_t R250_Next(R250 *rng)
{
    uint32_t i = rng->index;
    uint32_t t = rng->tap;
    rng->index = NextIndex(i);
    rng->tap = NextIndex(t);
    uint32_t value = rng->table[i] ^ rng->table[t];
    rng->table[i] = value;
    return value;
}
