#include "cas/BodyPartIds.h"

#include "cas/cTSSimOutfitData.h" // OutfitPart, OutfitSpecies

namespace nTSCASCore {

uint32_t __cdecl BodyPartOf(uint32_t species, uint32_t part)
{
    if (species == kSpeciesHuman) return kBodyPartFace;
    if (part == kPartFace) return kBodyPartPetFace;
    if (part == kPartBody) return kBodyPartPetBody;
    if (part & kEarParts) return kBodyPartPetEars;
    if (part & kTailParts) return kBodyPartPetTail;
    return kBodyPartPetFace;
}

uint32_t __cdecl SkinWordOf(uint32_t bodyPart)
{
    switch (bodyPart) {
    case kBodyPartFace:
    case kBodyPartPetFace: return kSkinWordFace;
    case kBodyPartPetBody: return kSkinWordBody;
    case kBodyPartPetEars: return kSkinWordEars;
    case kBodyPartPetTail: return kSkinWordTail;
    default: return 0;
    }
}

const char *__cdecl SkinNameOf(uint32_t bodyPart)
{
    switch (bodyPart) {
    case kBodyPartFace:
    case kBodyPartPetFace: return "face";
    case kBodyPartPetBody: return "body";
    case kBodyPartPetEars: return "ears";
    case kBodyPartPetTail: return "tail";
    default: return "";
    }
}

} // namespace nTSCASCore
