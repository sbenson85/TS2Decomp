// cTSPerson, slice 8 (lane 261221q): three primary (+0) overrides (SetFacing slot 170 0x51e7e0, SetPosition slot 171
// 0x520a90, DecayNeedStep slot 259 0x513170), nine pure-leaf cITSPerson (+0x2f0) methods (slots 53, 62, 63, 67, 68, 69,
// 70, 79, 143), and the 33-byte leaf helper cTSPerson::HasMarker0xCB (0x54b020).
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h.
#include "ts/cTSPerson.h"

#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/SimRowTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "simantics/PrimGenericSimCallHelpers.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSString.h"

#include <cstdint>
#include <cstring>

namespace {

constexpr int16_t kDecayFloor = -10;
constexpr uint32_t kMarkerAttribute = 0xcbu;
constexpr uint32_t kMarkerValue = 0xd07b9ce9u;
constexpr uint32_t kOwnershipFlagIndex = 0x19u;

constexpr uint32_t kConstants1003 = 0x1003u;
constexpr uint32_t kFemaleEntryConstants = 0x1019u;
constexpr uint16_t kTextTable = 0x93u;

constexpr uint32_t kPenaltyTokenGuid = 0x74bf3b69u;
constexpr uint32_t kBonusTokenGuid = 0x53fea775u;

// Minimal typed view of cITSPerson slot 67 (0x5195a0, GetLinkedFemaleTextOffset): avoids renaming vf67_cITSPerson in
// generated ifaces/cITSPerson.h while standalone/lot_route_person.h overrides vf67_cITSPerson by name.
class cITSPersonFemaleOffsetView : public padslots::PadAfter<cIGZUnknown, 64> {
public:
    virtual int16_t GetLinkedFemaleTextOffset() = 0; // slot 67 (+0x10c, 0x5195a0)
};

inline int32_t DeactivateOwnership() { return ts2_rva_10dac48; }
inline float OwnershipBias() { return ts2_rva_101452c; }

// Linked object GUID held in Person Data 0x5a (high) : 0x59 (low), high word read first.
uint32_t LinkedGuid(ifaces::cITSPerson *face)
{
    const uint16_t high = face->GetPersonData(cTSPersonITS::kPersonLinkGuidHigh, 1);
    const uint16_t low = face->GetPersonData(cTSPersonITS::kPersonLinkGuidLow, 1);
    return (static_cast<uint32_t>(high) << 16) | low;
}

// Loads STR# 0x93 entry (Person Data 0x39 * 2 + entryOffset + optional female offset * 2) of the linked object into
// `cache` and returns its C string, or null when the linked object is absent or Person Data 0x39 is 0.
const char *LoadLinkedText(cTSPersonITS *face, cRZString &cache, int32_t entryOffset)
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(face);
    ifaces::TokenObjectInfo *const info = self->GetLinkedObjectInfo();
    if (!info) return nullptr;
    if (self->GetPersonData(cTSPersonITS::kPersonLinkFlag, 1) == 0) return nullptr;

    int32_t entry = static_cast<int16_t>(self->GetPersonData(cTSPersonITS::kPersonLinkFlag, 1)) * 2;
    if (self->IsFemale() != 0) {
        entry += static_cast<int16_t>(As<cITSPersonFemaleOffsetView>(self)->GetLinkedFemaleTextOffset()) * 2;
    }

    cTSString loaded;
    loaded.Construct(kTextTable, static_cast<uint16_t>(entry + entryOffset), info->GetStringGroup(),
                     cTSString::kStringTableType);
    cache.mString = loaded.mString.mString;
    loaded.Destruct();
    return cache.ToChar();
}

} // namespace

// ---- primary (+0) overrides ----

void cTSPerson::SetFacing(int32_t *facing, uint32_t flag)
{
    cTSObject::SetFacing(facing, flag);
}

void cTSPerson::SetPosition(nTSWorld::WorldPoint *position, float height, uint32_t flags)
{
    cTSObject::SetPosition(position, height, flags);
}

void cTSPerson::DecayNeedStep()
{
    auto *const controller = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    if (controller->GetNeighborhoodInfo()->IsKind567()) {
        ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(&mITS);
        const uint16_t value = face->GetPersonData(cTSPersonITS::kPersonDataC8, 1);
        if (static_cast<int16_t>(value) > kDecayFloor) {
            face->SetPersonData(cTSPersonITS::kPersonDataC8, static_cast<uint32_t>(value) - 1u, 1);
        }
    }
    cTSObject::DecayNeedStep();
    UpdateMoodFromInventory(true, true);
}

bool __cdecl cTSPerson::HasMarker0xCB(ifaces::cTSObject *target)
{
    return target->GetAttributeTable()->GetFlags(kMarkerAttribute) == kMarkerValue;
}

// ---- cITSPerson (+0x2f0) pure-leaf methods ----

bool cTSPersonITS::PassesMarker0xCBCheck()
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    if (cTSPerson::HasMarker0xCB(self->GetPersonObject())) {
        if (gschelpers::GscHelperAdapters::CheckStackObject(self->GetPersonObject()) == 0) return false;
    }
    return true;
}

int16_t cTSPersonITS::GetNextLinkedConstant(uint32_t id)
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    const uint32_t guid = LinkedGuid(self);
    if (guid == 0) return 0;
    ifaces::cTSObject *const object = Person()->mContext->GetObjectTable()->FindObjectWithGuid(guid);
    if (!object) return 0;

    cRZAutoRefCount<cITSBehaviorConstants> constants;
    As<cITSBehavior>(object->GetTreeOwner())->GetConstants(id, cITSBehaviorConstants::kIid, constants.AsPPVoid());
    if (!constants) return 0;

    const int32_t index = static_cast<int16_t>(self->GetPersonData(kPersonLinkFlag, 1)) + 1;
    return constants->GetConstant(index);
}

int16_t cTSPersonITS::GetAdjustedNextLinkedConstant1003()
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    const uint32_t guid = LinkedGuid(self);
    if (guid == 0) return 0;
    ifaces::cTSObject *const object = Person()->mContext->GetObjectTable()->FindObjectWithGuid(guid);
    if (!object) return 0;

    cRZAutoRefCount<cITSBehaviorConstants> constants;
    As<cITSBehavior>(object->GetTreeOwner())
        ->GetConstants(kConstants1003, cITSBehaviorConstants::kIid, constants.AsPPVoid());

    int32_t adjustment = 0;
    cRZAutoRefCount<cITSInventory> inventory(
        As<cITSInventory>(Person()->mContext->GetNeighborhood()->GetSimInventory(self->GetSimRow())));
    if (inventory) {
        cITSInventory::Iterator it = inventory->FindToken(kPenaltyTokenGuid, 0, 0, 0xffffu, false, 0);
        uint16_t index = static_cast<uint16_t>(it - inventory->TokensBegin());
        while (it != inventory->TokensEnd()) {
            --adjustment;
            it = inventory->FindToken(kPenaltyTokenGuid, static_cast<int16_t>(index + 1u), 0, 0xffffu, false, 0);
            index = static_cast<uint16_t>(it - inventory->TokensBegin());
        }

        it = inventory->FindToken(kBonusTokenGuid, 0, 0, 0xffffu, false, 0);
        index = static_cast<uint16_t>(it - inventory->TokensBegin());
        while (it != inventory->TokensEnd()) {
            cITSInventoryToken *const token = it->Get();
            InventoryPropertyList::iterator propIt = token->PropertiesBegin();
            const InventoryPropertyList::iterator propEnd = token->PropertiesEnd();
            uint16_t prop1 = 0;
            uint16_t prop2 = 0;
            uint16_t prop3 = 0;
            int16_t propIndex = 1;
            for (; propIt != propEnd; ++propIt, ++propIndex) {
                const uint16_t val = static_cast<uint16_t>(*propIt);
                if (val != 0) {
                    if (propIndex == 1) prop1 = val;
                    else if (propIndex == 2) prop2 = val;
                    else if (propIndex == 3) prop3 = val;
                }
            }
            const int16_t kind = static_cast<int16_t>(prop1);
            if (kind == 0 || kind == 1) ++adjustment;
            if (kind == 0 || kind == 1 || kind == 2) {
                if (prop2 != 0 && prop3 != 0 &&
                    self->GetPersonData(kPersonLinkGuidLow, 1) == prop2 &&
                    self->GetPersonData(kPersonLinkGuidHigh, 1) == prop3) {
                    ++adjustment;
                }
            }
            it = inventory->FindToken(kBonusTokenGuid, static_cast<int16_t>(index + 1u), 0, 0xffffu, false, 0);
            index = static_cast<uint16_t>(it - inventory->TokensBegin());
        }
    }

    if (!constants) return 0;
    const int32_t level = static_cast<int16_t>(self->GetPersonData(kPersonLinkFlag, 1));
    const int16_t base = constants->GetConstant(level + 1);
    const int16_t result = static_cast<int16_t>(static_cast<uint16_t>(base) - static_cast<uint16_t>(adjustment));
    return result > 0 ? result : 0;
}

int16_t cTSPersonITS::GetLinkedFemaleTextOffset()
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    const uint32_t guid = LinkedGuid(self);
    if (guid == 0) return 0;
    if (!Person()->mContext.Get() || !Person()->mContext->GetObjectTable()) return 0;
    ifaces::cTSObject *const object = Person()->mContext->GetObjectTable()->FindObjectWithGuid(guid);
    if (!object) return 0;

    cRZAutoRefCount<cITSBehaviorConstants> constants;
    // cITSBehavior::GetConstants returns uint32_t in the interface, but the boolean result lives in al (0x519660: test al, al).
    const uint32_t ok = As<cITSBehavior>(object->GetTreeOwner())
                            ->GetConstants(kFemaleEntryConstants, cITSBehaviorConstants::kIid, constants.AsPPVoid());
    if ((ok & 0xffu) == 0) return 0;
    return constants->GetConstant(0);
}

ifaces::TokenObjectInfo *cTSPersonITS::GetLinkedObjectInfo()
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    const uint32_t guid = LinkedGuid(self);
    if (guid == 0) return nullptr;
    ifaces::GscObjectTable *const table = Person()->mContext->GetObjectTable();
    if (!table) return nullptr;
    ifaces::cTSObject *const object = table->FindObjectWithGuid(guid);
    if (!object) return nullptr;
    return object->GetObjectInfo();
}

const char *cTSPersonITS::GetLinkedText1()
{
    static cRZString text;
    return LoadLinkedText(this, text, 0);
}

const char *cTSPersonITS::GetLinkedText2()
{
    static cRZString text;
    return LoadLinkedText(this, text, 1);
}

float cTSPersonITS::GetObjectBonus(cTSObject *stackObject)
{
    if (DeactivateOwnership() != 0 || !stackObject) return 0.0f;
    const cITSObject *const keyConst = static_cast<cITSObject *>(stackObject)->GetObjectKeyConst();
    // Generated ifaces::cTSObject declares GetAttributeTable and GetUseCounters non-const even though both only read.
    auto *const key = As<ifaces::cTSObject>(const_cast<cITSObject *>(keyConst));
    if ((key->GetAttributeTable()->GetFlags(kOwnershipFlagIndex) & 1u) == 0) return 0.0f;
    ifaces::SimRowTable *const useCounters = key->GetUseCounters();
    if (!useCounters) return 0.0f;
    const int32_t simRow = static_cast<int16_t>(As<ifaces::cITSPerson>(this)->GetSimRow());
    if (useCounters->GetColumnCount(simRow) <= 1u) return 0.0f;
    const uint32_t uses = useCounters->GetCell(simRow, 1);
    return static_cast<float>(uses) * OwnershipBias();
}

void cTSPersonITS::CopyMoodEntries(MoodEntryVector *out)
{
    Person()->UpdateMoodFromInventory(false, false);
    const size_t count = mUnidentified5BC.size();
    out->resize(count);
    if (count != 0) {
        std::memcpy(out->data(), mUnidentified5BC.data(), count * sizeof(MoodEntry));
    }
}
