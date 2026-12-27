// The matches of the star signs (src/ui/ZodiacMatches.h). Built /O1 as the game's.
#include "ui/ZodiacMatches.h"

#include "ts/ZodiacNames.h"

#include <algorithm>

namespace {

struct SignPair {
    int16_t mFirst;
    int16_t mSecond;
};
// By sign, from Aries (the game's tables 0x10804f0 and 0x1080550, which start with an unused entry).
constexpr SignPair kAttracted[kZodiacSignCount] = {{3, 2},  {1, 7},  {12, 6},  {2, 8},  {9, 4},  {11, 9},
                                                   {6, 4},  {12, 5}, {12, 10}, {11, 2}, {10, 9}, {8, 3}};
constexpr SignPair kRepelled[kZodiacSignCount] = {{4, 7},  {6, 4},  {10, 1}, {3, 1}, {10, 3}, {5, 2},
                                                  {12, 8}, {7, 11}, {7, 8},  {5, 3}, {8, 6},  {5, 1}};

void GetPair(const SignPair (&pairs)[kZodiacSignCount], int16_t sign, int16_t *first, int16_t *second)
{
    LoadZodiacSignNames(); // as every question about the signs in the game does
    const SignPair &pair = pairs[std::clamp<int>(sign, 1, kZodiacSignCount) - 1];
    *first = pair.mFirst;
    *second = pair.mSecond;
}

} // namespace

void __cdecl GetAttractedSigns(int16_t sign, int16_t *first, int16_t *second) { GetPair(kAttracted, sign, first, second); }

void __cdecl GetRepelledSigns(int16_t sign, int16_t *first, int16_t *second) { GetPair(kRepelled, sign, first, second); }
