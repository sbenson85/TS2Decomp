// nTSSG's animation name prefixes (lane 261127c; sg/AnimatableAnimPrefix.h).
#include "sg/AnimatableAnimPrefix.h"

#include "game/vtable.h"
#include "ifaces/cITSPerson.h"

namespace nTSSG {
namespace {

// The Person Data fields read here, through the sim's cITSPerson face (the callers vf25 0x26d150 and vf40 0x26e5d0 ask
// it with QueryInterface 0x5a69d3d5): slot 10 GetPersonData(field, 1), ret 8, a uint16 (0xba the species, 0x3a the age).
constexpr uint32_t kAttrSpecies = 0xba;
constexpr uint32_t kAttrAge = 0x3a;

enum Species : int16_t { kSpeciesHuman = 0, kSpeciesLargeDog = 1, kSpeciesSmallDog = 2, kSpeciesCat = 3 };

// The age bands' limits: an age above the limit is in the band.
constexpr int16_t kElderAbove = 50, kAdultAbove = 18, kTeenAbove = 15, kChildAbove = 2, kToddlerAbove = 1;

// One letter's two prefixes.
struct Prefixes {
    const char *solo;
    const char *to;
};
constexpr Prefixes kAdult{"a-", "a2"}, kBaby{"b-", "b2"}, kChild{"c-", "c2"}, kDog{"d-", "d2"}, kElder{"e-", "e2"},
    kFeline{"f-", "f2"}, kElderCat{"g-", "g2"}, kElderDog{"i-", "i2"}, kElderSmallDog{"j-", "j2"},
    kKitten{"k-", "k2"}, kSmallDog{"l-", "l2"}, kToddler{"p-", "p2"}, kTeen{"t-", "t2"}, kPuppy{"w-", "w2"};

// The prefixes for the sim's species and age; null for an unknown species.
const Prefixes *PrefixesOf(void *simObject)
{
    const int16_t species = int16_t(As<ifaces::cITSPerson>(simObject)->GetPersonData(kAttrSpecies, 1u)); // receiver: cITSPerson
    const int16_t age = int16_t(As<ifaces::cITSPerson>(simObject)->GetPersonData(kAttrAge, 1u));         // receiver: cITSPerson
    switch (species) {
    case kSpeciesHuman:
        if (age > kElderAbove) return &kElder;
        if (age > kAdultAbove) return &kAdult;
        if (age > kTeenAbove) return &kTeen;
        if (age > kChildAbove) return &kChild;
        return age > kToddlerAbove ? &kToddler : &kBaby;
    case kSpeciesLargeDog:
        if (age > kElderAbove) return &kElderDog;
        return age > kAdultAbove ? &kDog : &kPuppy;
    case kSpeciesSmallDog:
        if (age > kElderAbove) return &kElderSmallDog;
        return age > kAdultAbove ? &kSmallDog : &kPuppy;
    case kSpeciesCat:
        if (age > kElderAbove) return &kElderCat;
        return age > kAdultAbove ? &kFeline : &kKitten;
    default:
        return nullptr;
    }
}

} // namespace

// 0x270660
const char *__cdecl AnimPrefixFor(void *simObject)
{
    const Prefixes *const prefixes = PrefixesOf(simObject);
    return prefixes ? prefixes->solo : nullptr;
}

// 0x270750
const char *__cdecl AnimPrefixToFor(void *simObject)
{
    const Prefixes *const prefixes = PrefixesOf(simObject);
    return prefixes ? prefixes->to : nullptr;
}

} // namespace nTSSG
