#pragma once
// Looks for a pet in Create-a-Sim: one of the breeds at random, and a dog's look taken over by a dog of the other size.
// The parts of a look are named by GUIDs. Most are the same for both sizes of dog; some come in one version for each.
// Free functions of the game, all __cdecl. RVAs are 1.18.0.187.
#include "cas/cTSSimOutfitData.h"

#include <cstdint>

namespace nTSCASCore {

enum class DogSize : bool {
    kSmall = false,
    kLarge = true,
};

// Each replaces `out` by `names`, with the versions for a dog of the size `from` changed to the other size's.
// 0xb5c300: the modifiers of the shape, as text ("name:kind:weight").
void __cdecl ModifiersForOtherDogSize(DogSize from, const OutfitNameVector &names, OutfitNameVector *out);
// 0xb5b840: the collars.
void __cdecl CollarsForOtherDogSize(DogSize from, const OutfitNameVector &names, OutfitNameVector *out);
// 0xb5bda0: the long hair: a beard, a brush on the tail.
void __cdecl FurPiecesForOtherDogSize(DogSize from, const OutfitNameVector &names, OutfitNameVector *out);

// 0xb5e100: the outfit of a random breed for one of these ages, genders and species (bits). False when there is none.
bool __cdecl PickRandomBreed(uint32_t ages, uint32_t genders, uint32_t species, cITSSimOutfitData **out);

} // namespace nTSCASCore
