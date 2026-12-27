#pragma once
#include <cstdint>

// The body part system's parts and the skins that show them on a Sim's model. RVAs are 1.18.0.187.
namespace nTSCASCore {

// What cITSCASBodyPartSystem calls `id`: a human has only the face; a pet's head, body, ears and tail are its own.
enum BodyPartId : uint32_t {
    kBodyPartFace = 0,
    kBodyPartPetBody = 1,
    kBodyPartPetFace = 2,
    kBodyPartPetEars = 3,
    kBodyPartPetTail = 4,
};

// The word of a skin extension (cISkinExtension::GetWord): which part of the model it dresses.
enum SkinWord : uint32_t {
    kSkinWordBody = 3,
    kSkinWordHair = 4,
    kSkinWordAccessory = 5,
    kSkinWordTop = 7,
    kSkinWordBottom = 8,
    kSkinWordFace = 9,
    kSkinWordHairExtra = 10, // taken off with the hair
    kSkinWordTail = 14,
    kSkinWordEars = 15,
};

// 0xb5b6b0 (__cdecl): the body part that `part` (an OutfitPart bit) of a Sim of `species` belongs to.
uint32_t __cdecl BodyPartOf(uint32_t species, uint32_t part);

// 0xb5fce0 (__cdecl): the SkinWord of a body part, 0 for an unknown one.
uint32_t __cdecl SkinWordOf(uint32_t bodyPart);

// 0xb5fd70 (__cdecl): the name a body part's skin has, "" for an unknown one.
const char *__cdecl SkinNameOf(uint32_t bodyPart);

} // namespace nTSCASCore
