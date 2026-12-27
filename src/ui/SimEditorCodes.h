#pragma once
#include <cstdint>

// The sim editor's numbers for an age, a species and a pet's star sign, and the game's (ui/cITSUISimEditor.h). RVAs are
// 1.18.0.187.

// The categories a Sim is dressed for, by index (0xdf7608): everyday, formal, underwear, sleepwear, swimwear, athletic,
// outerwear.
constexpr uint32_t kDressedCategories[] = {0, 5, 6, 4, 3, 9, 12};

// 0x753446 (__cdecl): the age code of a neighbour's life stage (cITSNeighbor::GetLifeStage); an adult for one unknown.
uint32_t __cdecl EditorAgeOfLifeStage(int16_t lifeStage);

// 0x74f71d (__cdecl): a species code as a neighbour's species attribute; human for one unknown.
int16_t __cdecl SpeciesAttributeOf(uint32_t species);

// 0x74f749 (__cdecl): the species code of a neighbour's species attribute; human for one unknown.
uint32_t __cdecl EditorSpeciesOf(int16_t speciesAttribute);

// 0xb5cca0 (__cdecl): the parts a Sim of this species wears unless its outfit says otherwise (OutfitPart bits).
uint32_t __cdecl DefaultAllowedParts(uint32_t species);

// 0xc0c55c (__cdecl): whether a number is a star sign (1 to 12).
bool __cdecl IsStarSign(int32_t sign);

// 0xc0c30c (__cdecl): the star sign whose pet traits (nTSGenetics::zodiac::PetTraitsOf) are nearest to these: the first
// with the fewest that differ.
int16_t __cdecl StarSignOfPetTraits(uint32_t traits);
// 0xc0c1a5 (__cdecl): the same, but `preferred`, when it is a sign, wins over the signs that are only as near.
int16_t __cdecl StarSignOfPetTraits(uint32_t traits, int16_t preferred);
