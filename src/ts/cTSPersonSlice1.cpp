// cTSPerson, cITSPerson face (+0x2f0), slice 1: Person Data, motives, age and species tests (slots 11-71).
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h.
#include "ts/cTSPerson.h"
#include "game/vtable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSMotives.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters2.h"

#include <cstddef>
#include <cstdint>

namespace {

// Human age codes (Person Data 0x3a), as GetAgeCategory and the Is* tests band them.
constexpr int16_t kLastBabyAge = 1;
constexpr int16_t kToddlerAge = 2;
constexpr int16_t kFirstChildAge = 3;
constexpr int16_t kLastChildAge = 0xf;
constexpr int16_t kFirstTeenAge = 0x10;
constexpr int16_t kLastTeenAge = 0x12;
constexpr int16_t kFirstAdultAge = 0x13;
constexpr int16_t kLastAdultAge = 0x32;

enum Species : uint16_t {
    kSpeciesHuman = 0,
    kSpeciesLargeDog = 1,
    kSpeciesSmallDog = 2,
    kSpeciesCat = 3,
};

// GetAgeCategory's answers.
enum AgeCategory : uint32_t {
    kAgeAdult = 0,
    kAgeChild = 1,
    kAgeToddler = 2,
    kAgeTeen = 3,
    kAgeElder = 4,
    kAgeLargeDogAdult = 5,
    kAgeLargeDogElder = 6,
    kAgeSmallDogAdult = 7,
    kAgeSmallDogElder = 8,
    kAgeCatAdult = 9,
    kAgeCatElder = 10,
    kAgeYoungDog = 11,
    kAgeKitten = 12,
    kAgeBaby = 13,
    kAgeYoungAdult = 14,
};

constexpr uint32_t kHungerMotive = 0xb; // the motive IsMotive11Negative reads

} // namespace

cTSPerson *cTSPersonITS::Person()
{
    return reinterpret_cast<cTSPerson *>(reinterpret_cast<char *>(this) - offsetof(cTSPerson, mITS));
}

void cTSPersonITS::SetPersonData(uint32_t index, uint32_t value, uint32_t)
{
    mPersonData[index] = static_cast<uint16_t>(value);
}

uint16_t *cTSPersonITS::GetPersonDataTable()
{
    return mPersonData;
}

float cTSPersonITS::GetMotive(uint32_t motive)
{
    if (!mMotives) return 0.0f;
    return mMotives->GetMotive(motive);
}

void cTSPersonITS::SetMotive(uint32_t motive, float value)
{
    mMotives->SetMotive(motive, value);
}

void *cTSPersonITS::GetAutonomyScoreTable(uint32_t motive)
{
    return mMotives->GetMotivePtr(static_cast<int32_t>(motive));
}

float *cTSPersonITS::GetOldMotivePtr(int32_t motive)
{
    return mMotives->GetOldMotivePtr(motive);
}

ifaces::cITSMotives *cTSPersonITS::GetMotives()
{
    return mMotives.Get();
}

uint32_t cTSPersonITS::GetMappedAgeStage()
{
    const int16_t age = static_cast<int16_t>(mPersonData[kPersonAge]);
    return As<ifaces::SimServiceC>(GetCachedSingletonC())->MapAgeStage(age);
}

uint32_t cTSPersonITS::GetAgeCategory()
{
    const int16_t age = static_cast<int16_t>(mPersonData[kPersonAge]);
    switch (mPersonData[kPersonSpecies]) {
    case kSpeciesHuman:
        if (age > kLastAdultAge) return kAgeElder;
        if (age > kLastTeenAge) return mPersonData[kPersonYoungAdult] != 0 ? kAgeYoungAdult : kAgeAdult;
        if (age > kLastChildAge) return kAgeTeen;
        if (age >= kFirstChildAge) return kAgeChild;
        return age > kLastBabyAge ? kAgeToddler : kAgeBaby;
    case kSpeciesLargeDog:
        if (age > kLastAdultAge) return kAgeLargeDogElder;
        return age < kFirstAdultAge ? kAgeYoungDog : kAgeLargeDogAdult;
    case kSpeciesSmallDog:
        if (age > kLastAdultAge) return kAgeSmallDogElder;
        return age <= kLastTeenAge ? kAgeYoungDog : kAgeSmallDogAdult;
    case kSpeciesCat:
        if (age > kLastAdultAge) return kAgeCatElder;
        return age > kLastTeenAge ? kAgeCatAdult : kAgeKitten;
    default:
        return kAgeAdult;
    }
}

uint32_t cTSPersonITS::GetLifeStage()
{
    const uint32_t category = As<ifaces::cITSPerson>(this)->GetAgeCategory();
    return category == kAgeYoungAdult ? kAgeAdult : category;
}

uint32_t cTSPersonITS::BodyKind()
{
    switch (mPersonData[kPersonSpecies]) {
    case kSpeciesLargeDog: return 2;
    case kSpeciesSmallDog: return 4;
    case kSpeciesCat: return 8;
    default: return 1;
    }
}

uint32_t cTSPersonITS::GetAgeFlag()
{
    const int16_t age = static_cast<int16_t>(mPersonData[kPersonAge]);
    if (age <= kLastBabyAge) return 0x20;
    if (age <= kToddlerAge) return 0x1;
    if (age <= kLastChildAge) return 0x2;
    if (age <= kLastTeenAge) return 0x4;
    if (age <= kLastAdultAge) return mPersonData[kPersonYoungAdult] == 0 ? 0x8 : 0x40;
    return 0x10;
}

uint32_t cTSPersonITS::GetGenderFlag()
{
    return mPersonData[kPersonGender] == 0 ? 2 : 1;
}

uint8_t cTSPersonITS::HasLinkedObjectInfo()
{
    auto *const self = As<ifaces::cITSPerson>(this);
    return self->GetPersonData(kPersonLinkFlag, 1) != 0 && self->GetLinkedObjectInfo() != nullptr;
}

uint8_t cTSPersonITS::IsAutonomyEnabled()
{
    const uint8_t ownFlag = mPersonData[kPersonFlags9E] & 1;
    if (GetCachedSingletonC() == nullptr || !As<ifaces::cITSPerson>(this)->PicksBestOnly()) return ownFlag;
    if (As<ifaces::SimServiceC>(GetCachedSingletonC())->IsAutonomyOverridden()) return 1;
    if (As<ifaces::cITSPerson>(this)->GetPersonFlags9EBit3()) return 1;
    return ownFlag;
}

uint16_t cTSPersonITS::GetPersonFlags4A()
{
    return mPersonData[kPersonFlags4A];
}

uint8_t cTSPersonITS::IsMale()
{
    return mPersonData[kPersonGender] == 0;
}

uint8_t cTSPersonITS::IsFemale()
{
    return mPersonData[kPersonGender] == 1;
}

uint8_t cTSPersonITS::IsHuman()
{
    return mPersonData[kPersonSpecies] == kSpeciesHuman;
}

// The human age bands compare the age code as an unsigned word, so negative codes fall outside them.
uint8_t cTSPersonITS::IsBaby()
{
    return cTSPersonITS::IsHuman() && mPersonData[kPersonAge] <= kLastBabyAge;
}

uint8_t cTSPersonITS::IsToddler()
{
    return cTSPersonITS::IsHuman() && mPersonData[kPersonAge] == kToddlerAge;
}

uint8_t cTSPersonITS::IsChild()
{
    return cTSPersonITS::IsHuman() && static_cast<uint16_t>(mPersonData[kPersonAge] - kFirstChildAge) <= kLastChildAge - kFirstChildAge;
}

uint8_t cTSPersonITS::IsTeen()
{
    return cTSPersonITS::IsHuman() && static_cast<uint16_t>(mPersonData[kPersonAge] - kFirstTeenAge) <= kLastTeenAge - kFirstTeenAge;
}

uint8_t cTSPersonITS::IsYoungAdult()
{
    return cTSPersonITS::IsHuman() && mPersonData[kPersonYoungAdult] != 0 &&
           static_cast<uint16_t>(mPersonData[kPersonAge] - kFirstAdultAge) <= kLastAdultAge - kFirstAdultAge;
}

uint8_t cTSPersonITS::IsAdult()
{
    return cTSPersonITS::IsHuman() && static_cast<uint16_t>(mPersonData[kPersonAge] - kFirstAdultAge) <= kLastAdultAge - kFirstAdultAge;
}

uint8_t cTSPersonITS::IsElder()
{
    return cTSPersonITS::IsHuman() && static_cast<int16_t>(mPersonData[kPersonAge]) > kLastAdultAge;
}

uint8_t cTSPersonITS::IsPet()
{
    return mPersonData[kPersonSpecies] != kSpeciesHuman;
}

// The pet bands ask IsPet through the vtable and compare the age code signed.
uint8_t cTSPersonITS::IsYoungPet()
{
    return As<ifaces::cITSPerson>(this)->IsPet() && static_cast<int16_t>(mPersonData[kPersonAge]) <= kLastTeenAge;
}

uint8_t cTSPersonITS::IsPetCode19To50()
{
    return As<ifaces::cITSPerson>(this)->IsPet() &&
           static_cast<uint16_t>(mPersonData[kPersonAge] - kFirstAdultAge) <= kLastAdultAge - kFirstAdultAge;
}

uint8_t cTSPersonITS::IsPetCodeAbove50()
{
    return As<ifaces::cITSPerson>(this)->IsPet() && static_cast<int16_t>(mPersonData[kPersonAge]) > kLastAdultAge;
}

uint8_t cTSPersonITS::IsMotive11Negative()
{
    return As<ifaces::cITSPerson>(this)->GetMotive(kHungerMotive) < 0.0f;
}

uint32_t cTSPersonITS::GetAgeMask()
{
    switch (As<ifaces::cITSPerson>(this)->GetLifeStage()) {
    case kAgeAdult: return 0x40;
    case kAgeChild: return 0x10;
    case kAgeToddler: return 0x200;
    case kAgeTeen: return 0x800;
    case kAgeElder: return 0x400;
    case kAgeLargeDogAdult: return 0x1000;
    case kAgeLargeDogElder: return 0x4000000;
    case kAgeSmallDogAdult: return 0x10000000;
    case kAgeSmallDogElder: return 0x20000000;
    case kAgeCatAdult: return 0x2000;
    case kAgeCatElder: return 0x8000000;
    case kAgeYoungDog: return 0x1000000;
    case kAgeKitten: return 0x2000000;
    case kAgeBaby: return 0x10000;
    default: return 0;
    }
}

uint8_t cTSPersonITS::IsSimObjectFlag2Set()
{
    return As<ifaces::cTSObject>(Person())->TestFlags(2) != 0;
}

uint8_t cTSPersonITS::GetPersonFlags9EBit3()
{
    return (mPersonData[kPersonFlags9E] >> 3) & 1;
}

uint8_t cTSPersonITS::IsAutonomyForced()
{
    return (mPersonData[kPersonFlags54] >> 11) & 1;
}

void *cTSPersonITS::GetActionStringInteractions()
{
    return mActionStringInteractions;
}

void *cTSPersonITS::GetActionStringEntries()
{
    return mActionStringEntries;
}

uint16_t cTSPersonITS::GetPersonLinkFlag()
{
    return As<ifaces::cITSPerson>(this)->GetPersonData(kPersonLinkFlag, 1);
}

void cTSPersonITS::GetLinkedObjectName(void *text)
{
    if (ifaces::TokenObjectInfo *const info = As<ifaces::cITSPerson>(this)->GetLinkedObjectInfo())
        info->GetNameInto(text);
}
