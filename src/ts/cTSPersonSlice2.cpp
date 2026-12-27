// cTSPerson, cITSPerson face (+0x2f0), slice 2: behaviour constants of the linked, school and major objects, the
// rankings built on them, and more Person Data getters (slots 65, 72-120 less the slice 3 rows).
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h.
#include "ts/cTSPerson.h"
#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cITSGlobals.h"

#include <cstdint>

namespace {

// Behaviour constants ids (BCON resource ids) the slots ask for. Their meaning is not known; the names are the ids.
constexpr uint32_t kConstants1000 = 0x1000;
constexpr uint32_t kConstants1001 = 0x1001;
constexpr uint32_t kConstants1002 = 0x1002;
constexpr uint32_t kConstants1003 = 0x1003;
constexpr uint32_t kConstants1005 = 0x1005;
constexpr uint32_t kConstants100D = 0x100d;
constexpr uint32_t kConstants101A = 0x101a;
constexpr uint32_t kConstants1020 = 0x1020; // GetMajorConstantForAD adds GetReversedADNibble() (1..16)
constexpr uint32_t kConstants1021 = 0x1021; // the first of FindMajorConstantAbove999's nine ids
constexpr uint32_t kConstants2002 = 0x2002;
constexpr uint32_t kConstants2004 = 0x2004;
constexpr uint32_t kConstants2008 = 0x2008; // RankPersonData04's twelve thresholds

constexpr int32_t kCurrentSemester = -1; // GetMajorConstant's index meaning GetSemester()

constexpr uint16_t kSpeciesCat = 3;

constexpr int32_t kFirstSemester = 1;
constexpr int32_t kLastSemester = 8;

constexpr int32_t kThresholdCount = 12;      // the (0x2008, i) thresholds RankPersonData04 walks
constexpr int16_t kTopRank = 13;             // the rank when the first threshold is reached
constexpr int16_t kLastRank = 2;             // the rank the last threshold gives
constexpr int32_t kAbove999Count = 9;        // ids 0x1021 ... 0x1029
constexpr int16_t kAbove999Limit = 999;

// A GUID held as two Person Data words, the high one read first.
uint32_t PersonDataGuid(cTSPersonITS *face, uint32_t highIndex, uint32_t lowIndex)
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(face);
    const uint16_t high = static_cast<uint16_t>(self->GetPersonData(highIndex, 1));
    const uint16_t low = static_cast<uint16_t>(self->GetPersonData(lowIndex, 1));
    return static_cast<uint32_t>(high) << 16 | low;
}

// Constant `id` at `index` of the behaviour constants the tree owner of the object with `guid` answers; 0 when the GUID
// is 0, no object has it or the owner has no such constants. The object table is not checked for null (GuidObjectInfo,
// behind the object-info slots, does check it).
int16_t TreeOwnerConstant(cTSPerson *person, uint32_t guid, uint32_t id, int32_t (*index)(cTSPerson *))
{
    if (guid == 0) return 0;
    ifaces::cTSObject *const object = person->mContext->GetObjectTable()->FindObjectWithGuid(guid);
    if (object == nullptr) return 0;
    cRZAutoRefCount<cITSBehaviorConstants> constants;
    As<cITSBehavior>(object->GetTreeOwner())->GetConstants(id, cITSBehaviorConstants::kIid, constants.AsPPVoid());
    if (!constants) return 0;
    return constants->GetConstant(index(person));
}

// The linked constant's index is Person Data 0x39, the word slot 29 tests and slot 66 returns.
int32_t LinkedIndex(cTSPerson *person)
{
    return static_cast<int16_t>(As<ifaces::cITSPerson>(&person->mITS)->GetPersonData(cTSPersonITS::kPersonLinkFlag, 1));
}

int32_t SchoolIndex(cTSPerson *person)
{
    return As<ifaces::cITSPerson>(&person->mITS)->IsTeen() != 0;
}

// The object info of the object whose GUID is in Person Data highIndex:lowIndex; null for GUID 0, no object table or
// no such object.
ifaces::TokenObjectInfo *GuidObjectInfo(cTSPersonITS *face, cTSPerson *person, uint32_t highIndex, uint32_t lowIndex)
{
    const uint32_t guid = PersonDataGuid(face, highIndex, lowIndex);
    if (guid == 0) return nullptr;
    ifaces::GscObjectTable *const table = person->mContext->GetObjectTable();
    if (table == nullptr) return nullptr;
    ifaces::cTSObject *const object = table->FindObjectWithGuid(guid);
    if (object == nullptr) return nullptr;
    return object->GetObjectInfo();
}

// kTopRank - i for the first of the twelve (0x2008, i) major constants `value` reaches; 0 when it reaches none.
int16_t RankAgainstThresholds(cTSPerson *person, int16_t value)
{
    for (int32_t i = 0; i < kThresholdCount; ++i) {
        if (value >= person->GetMajorConstant(kConstants2008, i)) return static_cast<int16_t>(kTopRank - i);
    }
    return 0;
}
static_assert(kTopRank - (kThresholdCount - 1) == kLastRank, "the last threshold gives rank 2");

} // namespace

// ---- cTSPerson helpers ----

int16_t cTSPerson::GetLinkedConstant(uint32_t id)
{
    return TreeOwnerConstant(this, PersonDataGuid(&mITS, cTSPersonITS::kPersonLinkGuidHigh, cTSPersonITS::kPersonLinkGuidLow),
                             id, LinkedIndex);
}

int16_t cTSPerson::GetSchoolConstant(uint32_t id)
{
    return TreeOwnerConstant(this,
                             PersonDataGuid(&mITS, cTSPersonITS::kPersonSchoolGuidHigh, cTSPersonITS::kPersonSchoolGuidLow),
                             id, SchoolIndex);
}

int16_t cTSPerson::GetMajorConstant(uint32_t id, int32_t index)
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(&mITS);
    ifaces::TokenObjectInfo *const info = self->GetMajorObjectInfo();
    if (info == nullptr) return 0;
    auto *const behavior = As<cITSBehavior>(As<ifaces::cITSObjectSelector>(info)->GetBehavior());
    cRZAutoRefCount<cITSBehaviorConstants> constants;
    // GetConstants answers a bool: only its low byte is tested.
    if (!static_cast<uint8_t>(behavior->GetConstants(id, cITSBehaviorConstants::kIid, constants.AsPPVoid()))) return 0;
    if (index == kCurrentSemester) index = static_cast<int16_t>(self->GetSemester());
    return constants->GetConstant(index);
}

// ---- Linked object ----

int16_t cTSPersonITS::GetLinkedConstant100D() { return Person()->GetLinkedConstant(kConstants100D); }
int16_t cTSPersonITS::GetLinkedConstant1002() { return Person()->GetLinkedConstant(kConstants1002); }
int16_t cTSPersonITS::GetLinkedConstant1001() { return Person()->GetLinkedConstant(kConstants1001); }
int16_t cTSPersonITS::GetLinkedConstant101A() { return Person()->GetLinkedConstant(kConstants101A); }

int32_t cTSPersonITS::GetScaledLinkedConstant()
{
    if (mPersonData[kPersonLinkScaled] != 0) {
        return static_cast<int16_t>(As<ifaces::cITSPerson>(this)->GetLinkedConstant1002()) *
               static_cast<int16_t>(mPersonData[kPersonLinkScale]);
    }
    if (mPersonData[kPersonSpecies] == kSpeciesCat) return Person()->GetLinkedConstant(kConstants1005);
    return Person()->GetLinkedConstant(kConstants1000);
}

// ---- Person Data ----

uint16_t cTSPersonITS::GetPersonData3F() { return static_cast<uint16_t>(As<ifaces::cITSPerson>(this)->GetPersonData(kPersonData3F, 1)); }
uint16_t cTSPersonITS::GetPersonData45() { return static_cast<uint16_t>(As<ifaces::cITSPerson>(this)->GetPersonData(kPersonData45, 1)); }
uint16_t cTSPersonITS::GetPersonData38() { return static_cast<uint16_t>(As<ifaces::cITSPerson>(this)->GetPersonData(kPersonData38, 1)); }
uint16_t cTSPersonITS::GetPersonData04() { return static_cast<uint16_t>(As<ifaces::cITSPerson>(this)->GetPersonData(kPersonData04, 1)); }
uint16_t cTSPersonITS::GetPersonDataAD() { return static_cast<uint16_t>(As<ifaces::cITSPerson>(this)->GetPersonData(kPersonDataAD, 1)); }
uint16_t cTSPersonITS::GetPersonDataAC() { return static_cast<uint16_t>(As<ifaces::cITSPerson>(this)->GetPersonData(kPersonDataAC, 1)); }
uint16_t cTSPersonITS::GetPersonDataC8() { return static_cast<uint16_t>(As<ifaces::cITSPerson>(this)->GetPersonData(kPersonDataC8, 1)); }

// ---- Objects by Person Data GUID ----

ifaces::TokenObjectInfo *cTSPersonITS::GetObjectInfoA8()
{
    return GuidObjectInfo(this, Person(), kPersonInfoA8GuidHigh, kPersonInfoA8GuidLow);
}

ifaces::TokenObjectInfo *cTSPersonITS::GetSchoolObjectInfo()
{
    return GuidObjectInfo(this, Person(), kPersonSchoolGuidHigh, kPersonSchoolGuidLow);
}

ifaces::TokenObjectInfo *cTSPersonITS::GetMajorObjectInfo()
{
    return GuidObjectInfo(this, Person(), kPersonMajorGuidHigh, kPersonMajorGuidLow);
}

// ---- School object ----

int16_t cTSPersonITS::GetSchoolConstant101A() { return Person()->GetSchoolConstant(kConstants101A); }
int16_t cTSPersonITS::GetSchoolConstant1002() { return Person()->GetSchoolConstant(kConstants1002); }
int16_t cTSPersonITS::GetSchoolConstant1001() { return Person()->GetSchoolConstant(kConstants1001); }

bool cTSPersonITS::CopySchoolName(void *out)
{
    ifaces::TokenObjectInfo *const info = As<ifaces::cITSPerson>(this)->GetSchoolObjectInfo();
    return info != nullptr && As<ifaces::cITSObjectSelector>(info)->CopyCatalogName(out);
}

// ---- Major object ----

bool cTSPersonITS::CopyMajorName(void *out)
{
    ifaces::TokenObjectInfo *const info = As<ifaces::cITSPerson>(this)->GetMajorObjectInfo();
    return info != nullptr && As<ifaces::cITSObjectSelector>(info)->CopyCatalogName(out);
}

bool cTSPersonITS::CopyMajorText(void *out)
{
    ifaces::TokenObjectInfo *const info = As<ifaces::cITSPerson>(this)->GetMajorObjectInfo();
    return info != nullptr && As<ifaces::cITSObjectSelector>(info)->CopyCatalogText(out);
}

int16_t cTSPersonITS::GetMajorConstant1002() { return Person()->GetMajorConstant(kConstants1002, kCurrentSemester); }

int16_t cTSPersonITS::GetMajorConstant1003Total()
{
    const int16_t constant1003 = Person()->GetMajorConstant(kConstants1003, kCurrentSemester);
    return static_cast<int16_t>(As<ifaces::cITSPerson>(this)->GetMajorConstant1002() + constant1003);
}

int32_t cTSPersonITS::GetSemesterYear()
{
    return (static_cast<int16_t>(As<ifaces::cITSPerson>(this)->GetSemester()) + 1) / 2;
}

int32_t cTSPersonITS::GetSemester()
{
    const uint16_t semester = static_cast<uint16_t>(As<ifaces::cITSPerson>(this)->GetPersonData(kPersonSemester, 1));
    if (static_cast<int16_t>(semester) < kFirstSemester) return kFirstSemester;
    if (static_cast<int16_t>(semester) > kLastSemester) return kLastSemester;
    return semester;
}

int16_t cTSPersonITS::RankPersonData04()
{
    const int16_t value = static_cast<int16_t>(As<ifaces::cITSPerson>(this)->GetPersonData04());
    return RankAgainstThresholds(Person(), value);
}

int32_t cTSPersonITS::FindMajorConstantAbove999()
{
    for (int32_t u = 0; u < kAbove999Count; ++u) {
        if (Person()->GetMajorConstant(kConstants1021 + u, kCurrentSemester) > kAbove999Limit) return u + 1;
    }
    return 0;
}

int32_t cTSPersonITS::GetReversedADNibble()
{
    const uint8_t high = static_cast<uint8_t>(static_cast<uint16_t>(As<ifaces::cITSPerson>(this)->GetPersonData(kPersonDataAD, 1)) >> 8);
    const uint8_t reversed = static_cast<uint8_t>(((high & 1) << 3) | ((high & 2) << 1) | ((high & 4) >> 1) | ((high & 8) >> 3));
    return static_cast<uint8_t>(reversed + 1);
}

int16_t cTSPersonITS::GetMajorConstantForAD()
{
    const int16_t nibble = static_cast<int16_t>(As<ifaces::cITSPerson>(this)->GetReversedADNibble());
    return Person()->GetMajorConstant(kConstants1020 + nibble, kCurrentSemester);
}

int16_t cTSPersonITS::GetMajorConstantForKey(uint32_t key)
{
    uint32_t id;
    switch (static_cast<int16_t>(key)) {
    case 0x1004: id = 0x1005; break;
    case 0x1005: id = 0x1007; break;
    case 0x1006: id = 0x100b; break;
    case 0x1007: id = 0x1009; break;
    case 0x1008: id = 0x100f; break;
    case 0x1009: id = 0x100d; break;
    case 0x100b: id = 0x1011; break;
    default: return 0; // 0x100a included
    }
    return Person()->GetMajorConstant(id, kCurrentSemester);
}

int16_t cTSPersonITS::GetMajorConstant2002_0() { return Person()->GetMajorConstant(kConstants2002, 0); }
int16_t cTSPersonITS::GetMajorConstant2002_4() { return Person()->GetMajorConstant(kConstants2002, 4); }
int16_t cTSPersonITS::GetMajorConstant2002_1() { return Person()->GetMajorConstant(kConstants2002, 1); }

int16_t cTSPersonITS::RankPersonData53()
{
    const int16_t value = static_cast<int16_t>(As<ifaces::cITSPerson>(this)->GetPersonData(kPersonData53, 1));
    cTSPerson *const person = Person();
    if (value >= person->GetMajorConstant(kConstants2004, 2)) return 3;
    if (value >= person->GetMajorConstant(kConstants2004, 1)) return 2;
    return value >= person->GetMajorConstant(kConstants2004, 0);
}

int16_t cTSPersonITS::RankMajorConstant2002()
{
    cTSPerson *const person = Person();
    return RankAgainstThresholds(person, person->GetMajorConstant(kConstants2002, 1));
}

// ---- Target ids ----

uint16_t cTSPersonITS::GetTargetObjectId() { return mTargetObjectId; }
uint16_t cTSPersonITS::GetTargetContainerId() { return mTargetContainerId; }
uint16_t cTSPersonITS::GetUnidentified5B6() { return mAnimationTargetId; }
void cTSPersonITS::SetTargetObjectId(uint32_t objectId) { mTargetObjectId = static_cast<uint16_t>(objectId); }
void cTSPersonITS::SetTargetContainerId(uint32_t objectId) { mTargetContainerId = static_cast<uint16_t>(objectId); }
