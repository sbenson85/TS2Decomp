// The small conversions of ui/SimEditorCodes.h (RVAs 1.18.0.187).
#include "ui/SimEditorCodes.h"

#include "cas/cTSSimOutfitData.h"
#include "ts/cTSGeneticsManager.h" // zodiac
#include "ui/cITSUISimEditor.h"

#include <bit>
#include <iterator>

uint32_t __cdecl EditorAgeOfLifeStage(int16_t lifeStage)
{
    // cTSNeighbor::GetLifeStage's numbers: the human ages, then a young and a grown animal of each pet species.
    static constexpr uint8_t kAges[] = {
        kEditorAdult, kEditorChild, kEditorToddler, kEditorTeen, kEditorElder, kEditorAdult, kEditorElder, kEditorAdult,
        kEditorElder, kEditorAdult, kEditorElder,   kEditorBaby, kEditorBaby,  kEditorBaby,  kEditorYoungAdult,
    };
    if (static_cast<uint32_t>(lifeStage) >= std::size(kAges)) return kEditorAdult;
    return kAges[lifeStage];
}

int16_t __cdecl SpeciesAttributeOf(uint32_t species)
{
    switch (species) {
    case kEditorLargeDog: return 1;
    case kEditorSmallDog: return 2;
    case kEditorCat: return 3;
    default: return 0;
    }
}

uint32_t __cdecl EditorSpeciesOf(int16_t speciesAttribute)
{
    switch (speciesAttribute) {
    case 1: return kEditorLargeDog;
    case 2: return kEditorSmallDog;
    case 3: return kEditorCat;
    default: return kEditorHuman;
    }
}

uint32_t __cdecl DefaultAllowedParts(uint32_t species)
{
    using namespace nTSCASCore;
    switch (species) {
    case kEditorLargeDog:
    case kEditorSmallDog: return kPartFace | kPartBody | kPartAccessory | kPartTailLong | kPartEarsUp;
    case kEditorCat: return kPartFace | kPartBody | kPartAccessory | kPartTailLong;
    default: return kHumanParts;
    }
}

bool __cdecl IsStarSign(int32_t sign) { return sign >= 1 && sign <= nTSGenetics::zodiac::kSigns; }

int16_t __cdecl StarSignOfPetTraits(uint32_t traits) { return StarSignOfPetTraits(traits, -1); }

int16_t __cdecl StarSignOfPetTraits(uint32_t traits, int16_t preferred)
{
    const auto distance = [traits](int16_t sign) { return std::popcount(nTSGenetics::zodiac::PetTraitsOf(sign) ^ traits); };

    int16_t nearest = 1;
    int fewest = 32;
    if (IsStarSign(preferred)) {
        nearest = preferred;
        fewest = distance(preferred);
    }
    for (int16_t sign = 1; sign <= nTSGenetics::zodiac::kSigns && fewest != 0; ++sign) {
        const int differing = distance(sign);
        if (differing < fewest) {
            fewest = differing;
            nearest = sign;
        }
    }
    return nearest;
}
