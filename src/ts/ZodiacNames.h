#pragma once
#include "game/owned.h"
#include "rz/cRZString.h"

#include <cstdint>

// The names of the zodiac signs, read from the game's texts at the first use. RVAs are 1.18.0.187.

constexpr int16_t kZodiacSignCount = 12;

// 0xc0c42e (__cdecl): the name of sign 1 (Aries) to 12 (Pisces); a number outside is taken as the nearest sign.
const char *__cdecl GetZodiacSignName(int16_t sign);
// 0xc0c466 (__cdecl): reads the names, once. True.
bool __cdecl LoadZodiacSignNames();

TS2_OWNED_STATIC(cRZString, 10fd558)[kZodiacSignCount]; // the names
// The two entries of the text table 0x9a that 0xc0c466 reads along with them.
// UNKNOWN: what they are for: written by 0xc0c466, no reader known.
TS2_OWNED_STATIC(cRZString, 10805e0);
TS2_OWNED_STATIC(cRZString, 1080600);
TS2_OWNED_STATIC(bool, 10fd6d8); // whether the names are read
