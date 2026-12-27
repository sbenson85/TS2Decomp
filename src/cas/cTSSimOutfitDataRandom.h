#pragma once
// What cTSSimOutfitData::RandomizeMissing keeps between calls: two function-local statics of the game's, a generator for
// humans and one for pets, each with its guard. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "rz/cRZRandom.h"

TS2_OWNED_STATIC(cRZRandom, 10fc6c8); // humans (0xb9d7b0)
TS2_OWNED_STATIC(int, 10fc6e0);
TS2_OWNED_STATIC(cRZRandom, 10fc6e8); // pets (0xb9f380)
TS2_OWNED_STATIC(int, 10fc700);
