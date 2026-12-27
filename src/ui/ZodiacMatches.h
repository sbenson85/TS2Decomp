#pragma once
#include <cstdint>

// Which star signs draw a sign's Sims and which put them off: two of each. RVAs are 1.18.0.187. A number outside 1 (Aries)
// to 12 (Pisces) is taken as the nearest sign.
void __cdecl GetAttractedSigns(int16_t sign, int16_t *first, int16_t *second); // 0xc0c3b2
void __cdecl GetRepelledSigns(int16_t sign, int16_t *first, int16_t *second);  // 0xc0c3f0
