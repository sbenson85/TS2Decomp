// cTSPerson, cITSPerson face (+0x2f0), slice 3: the interaction queues and slots, the reaction stack, the inventories
// and object records, the learned behaviours, pet scale and the extra bit words (slots 125..171 less the slice 4 rows).
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h.
#include "ts/cTSPerson.h"
#include "app/AppServices2.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "simantics/BconTable.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"
#include "simantics/cTSInteraction.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSRoutingObjectAggregate.h"

#include <cstdint>

// The tree names slot 153 runs, and the tables slot 165 loads once (standalone/owned_statics.cpp).
TS2_OWNED_STATIC(const char *, 1011cb4); // "CT - Can Be Put In Personal Inventory Global Check"
TS2_OWNED_STATIC(const char *, 1011cb8); // "CT - Can Be Put In Personal Inventory"
TS2_OWNED_STATIC(uint8_t, 10dac2b);      // the two tables below are loaded
TS2_OWNED_STATIC(int16_t, 10dac5c)[4];   // the rank thresholds from global BCON 0x17f

namespace {

inline const char *ObjectTreeName() { return ts2_rva_1011cb8; }
inline const char *GlobalTreeName() { return ts2_rva_1011cb4; }
inline uint8_t &RankTablesLoaded() { return ts2_rva_10dac2b; }
inline int16_t (&RankThresholds())[4] { return ts2_rva_10dac5c; }

constexpr uint32_t kSettingsId = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr const char *kPetActionCancelSetting = "petActionCancel";

constexpr uint32_t kPersonIid = 0x5a69d3d5; // cITSPerson, asked of an interaction's extra object

// Person Data fields read by the slots here.
constexpr uint32_t kPersonDataPriorityFloor = 0x21;  // a pending interaction must beat it to interrupt (slot 138)
constexpr uint32_t kPersonDataData14 = 0x14;         // ranked by slot 165
constexpr uint32_t kPersonDataPetAge = 0x3a;         // slot 166's age code
constexpr uint32_t kPersonDataNoInterrupt = 0x47;    // nonzero: no interruptions (slot 138)
constexpr uint32_t kPersonDataDataAC = 0xac;         // decayed by slot 160
constexpr uint32_t kPersonDataMirroredB0 = 0xb0;
constexpr uint32_t kPersonDataMirroredB2 = 0xb2;
constexpr uint32_t kPersonDataSpecies = 0xba;        // 0 for a human; 1, 2 and 3 for pets (3: cat)

// UpdateUnidentified2EC compares interaction priorities with this.
constexpr int32_t kHighPriority = 50;

// DecayPersonDataAC works only in a neighbourhood of this kind and keeps the value above the floor.
constexpr uint32_t kDecayNeighborhoodKind = 2;
constexpr int16_t kDataACFloor = -10;

// RankPersonData14's tables: object definition 0xd216ee01's BCON 0x1016 and the global BCON 0x17f thresholds.
constexpr uint32_t kRankObjectDefinition = 0xd216ee01;
constexpr uint32_t kRankConstants = 0x1016;
constexpr int32_t kRankConstantCount = 5;
constexpr uint32_t kRankThresholdsBcon = 0x17f;
constexpr int32_t kRankThresholdCount = 4;

// ApplyPetScale's age codes and portal point offsets.
constexpr int16_t kYoungPetAge = 1;  // codes up to this are young pets
constexpr int16_t kAdultPetAge = 51; // codes up to this are adults; older pets keep their offset
constexpr uint16_t kSpecies1 = 1; // adults of species 1 get their own offset; species 2 and 3 share one
constexpr uint16_t kSpecies2 = 2;
constexpr uint16_t kSpeciesCat = 3;
constexpr float kYoungPetOffset = 0.07089f;
constexpr float kAdultSpecies1Offset = 0.38f;
constexpr float kAdultSmallPetOffset = 0.184f;

// Placement words LoadObjectFromRecords takes: {1, owner kind, owner id, 1-based token position (0: none)}.
constexpr uint16_t kPlacementFromInventory = 1;
constexpr uint16_t kLotOwnerKind = 1;
constexpr uint16_t kSimOwnerKind = 3;

// The interaction at `index` of an interaction queue.
cITSInteraction *QueueEntry(RefCountedDeque &queue, uint32_t index)
{
    return static_cast<cITSInteraction *>(*queue.At(index));
}

// The record group of the person's object file.
uint32_t PersonGroup(cTSPerson *person)
{
    ifaces::TokenObjectInfo *const info = As<ifaces::cTSObject>(person)->GetObjectInfo();
    return As<cITSObjectFileRef>(info->GetFileRef())->GetGroup();
}

// The 1-based position of the first token in `inventory` holding object `recordId`; 0 when none does.
uint16_t TokenPosition(cITSInventory *inventory, int32_t recordId)
{
    cITSInventory::Iterator token = inventory->TokensBegin();
    const cITSInventory::Iterator end = inventory->TokensEnd();
    for (int32_t position = 1; token != end; ++token, ++position) {
        const cRZAutoRefCount<cITSInventoryToken> held = *token;
        if (held && static_cast<int32_t>(held->GetObjectId()) == recordId) return static_cast<uint16_t>(position);
    }
    return 0;
}

// Loads RankPersonData14's tables (once).
void LoadRankTables(ifaces::GscObjectDefTable *definitions)
{
    if (void *const record = definitions->FindRecord(kRankObjectDefinition)) {
        cRZAutoRefCount<cITSBehaviorConstants> constants;
        As<cITSBehavior>(As<ifaces::cITSObjectSelector>(record)->GetBehavior())
            ->GetConstants(kRankConstants, cITSBehaviorConstants::kIid, constants.AsPPVoid());
        if (constants) {
            for (int32_t i = 0; i < kRankConstantCount; ++i)
                RankConstants()[i] = constants->GetConstant(i);
        }
    }
    for (int32_t i = 0; i < kRankThresholdCount; ++i)
        GetBconValue(kRankThresholdsBcon, i, reinterpret_cast<uint16_t *>(&RankThresholds()[i]));
    RankTablesLoaded() = 1;
}

} // namespace

uint8_t cTSPersonITS::CanCancelInteraction(uint32_t)
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    if (self->IsHuman() && !self->GetPersonFlags9EBit3() && !self->IsAutonomyForced()) return 1;

    // Pets, and humans under the player's or forced control: the "petActionCancel" setting.
    uint8_t canCancel = 0;
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject);
    if (settings.mObject != nullptr) {
        gz::AnyBoolean value(0);
        {
            GZServiceString name(kPetActionCancelSetting);
            As<ifaces::cIGZPropertySetString>(settings.mObject)
                ->GetPropertyValue(&name, static_cast<cIGZAny *>(&value));
        }
        canCancel = value.mValue;
    }
    settings.ReleaseObject();
    return canCancel;
}

uint16_t cTSPersonITS::GetActionQueueCount()
{
    return static_cast<uint16_t>(mActionQueue.Size());
}

uint8_t cTSPersonITS::HasPendingBelowPriority(int32_t priority)
{
    for (uint32_t i = 0; i < mPendingQueue.Size(); ++i) {
        if (static_cast<int32_t>(QueueEntry(mPendingQueue, i)->GetPriority()) < priority) return 1;
    }
    return 0;
}

cITSInteraction *cTSPersonITS::GetPendingAt(uint32_t index)
{
    if (index < mPendingQueue.Size()) return QueueEntry(mPendingQueue, index);
    return nullptr;
}

cITSInteraction *cTSPersonITS::GetActionAt(uint32_t index)
{
    if (index < mActionQueue.Size()) return QueueEntry(mActionQueue, index);
    return nullptr;
}

cITSInteraction *cTSPersonITS::GetPreviousInteraction()
{
    return mPreviousInteraction.Get();
}

cITSInteraction *cTSPersonITS::GetCurrentInteraction()
{
    return mCurrentInteraction.Get();
}

cITSInteraction *cTSPersonITS::GetSelectedInteraction()
{
    return mSelectedInteraction.Get();
}

int32_t cTSPersonITS::GetStackObjectCount()
{
    return static_cast<int32_t>(mReactions.size());
}

cTSObject *cTSPersonITS::GetStackObjectAt(int32_t index)
{
    if (index >= 0 && index < cTSPersonITS::GetStackObjectCount()) return As<cTSObject>(mReactions[index].mObject);
    return nullptr;
}

int16_t cTSPersonITS::GetStackObjectWordAt(int32_t index)
{
    if (index >= 0 && index < cTSPersonITS::GetStackObjectCount()) return mReactions[index].mFrame;
    return -1;
}

uint8_t cTSPersonITS::IsInteractingWith(uint32_t objectId)
{
    for (const cTSPersonObjectRecord &reaction : mReactions) {
        if (As<ifaces::cTSObject>(reaction.mObject)->GetObjectId() == static_cast<uint16_t>(objectId)) return 1;
    }
    return 0;
}

bool cTSPersonITS::HasPendingInterrupt()
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    if (static_cast<uint16_t>(self->GetPersonData(kPersonDataNoInterrupt, 1)) != 0) return false;
    if (mSelectedInteraction && mSelectedInteraction->GetFlag8()) return true;

    bool interrupt = false;
    if (mPendingQueue.Size() != 0) {
        cITSInteraction *const front = static_cast<cITSInteraction *>(mPendingQueue.Front());
        const int16_t floor = static_cast<int16_t>(self->GetPersonData(kPersonDataPriorityFloor, 1));
        interrupt = static_cast<int32_t>(front->GetPriority()) > floor;
    }
    if (mCurrentInteraction && mCurrentInteraction->GetFlag8()) interrupt = true;
    return interrupt;
}

void cTSPersonITS::SetUnidentified2EC(uint32_t value)
{
    mCutShort = static_cast<uint8_t>(value);
}

void cTSPersonITS::UpdateUnidentified2EC(bool followExtraObject)
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    self->SetUnidentified2EC(0);
    cITSInteraction *const current = As<cITSInteraction>(self->GetCurrentInteraction());
    if (current == nullptr) return;

    // An interaction with another person follows that person's flag.
    void *const extra = current->GetExtraObject();
    if (extra != nullptr && followExtraObject && extra != Person()) {
        cRZAutoRefCount<ifaces::cITSPerson> other;
        As<cIGZUnknown>(extra)->QueryInterface(kPersonIid, other.AsPPVoid());
        if (other) {
            other->UpdateUnidentified2EC(false);
            if (other->GetUnidentified2EC()) {
                self->SetUnidentified2EC(1);
                return;
            }
        }
    }

    cITSInteraction *const pending = As<cITSInteraction>(self->GetPendingAt(0));
    if (pending == nullptr) {
        if (current->GetFlag8()) self->SetUnidentified2EC(1);
    } else if (static_cast<int32_t>(pending->GetPriority()) > kHighPriority &&
               static_cast<int32_t>(current->GetPriority()) <= kHighPriority) {
        self->SetUnidentified2EC(1);
    }
}

void *cTSPersonITS::GetAnimDefSource()
{
    if (cTSPersonITS::GetStackObjectCount() > 0) return mReactions.back().mObject;
    return Person();
}

ifaces::cITSInventory *cTSPersonITS::GetSimInventory()
{
    return cTSPersonITS::GetInventory();
}

ifaces::cITSInventory *cTSPersonITS::GetInventory()
{
    cITSNeighborhood *const neighborhood = Person()->mContext->GetNeighborhood();
    return neighborhood->GetSimInventory(As<ifaces::cITSPerson>(this)->GetSimRow());
}

void cTSPersonITS::GetActionParameters(uint32_t *a, uint32_t *b, int32_t *c)
{
    *a = mActionParameterA;
    *b = mActionParameterB;
    *c = mActionParameterC;
}

void cTSPersonITS::SetTemporaryObject(uint32_t objectId)
{
    cRZAutoRefCount<cITSRoutingObjectAggregate> routing;
    if (As<ifaces::cTSObject>(Person())->FindModelInterface(cTSRoutingObjectAggregate::kClassId,
                                                             cITSRoutingObjectAggregate::kIid, routing.AsPPVoid()))
        routing->AddOwnedObject(static_cast<int16_t>(objectId));
}

void cTSPersonITS::SetMirroredDataB2(uint32_t value)
{
    mKnownInfluence = static_cast<uint16_t>(value);
    mPersonData[kPersonDataMirroredB2] = static_cast<uint16_t>(value);
}

void cTSPersonITS::SetMirroredDataB0(uint32_t value)
{
    mKnownInfluenceLevel = static_cast<uint16_t>(value);
    mPersonData[kPersonDataMirroredB0] = static_cast<uint16_t>(value);
}

uint8_t cTSPersonITS::CanPutInPersonalInventory(int32_t objectId)
{
    ifaces::GscObjectTable *const table = Person()->mContext->GetObjectTable();
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);

    // Each tree gets the Sim row as its first parameter.
    const char *const objectTree = ObjectTreeName();
    int16_t objectParams[8] = {static_cast<int16_t>(self->GetSimRow())};
    const uint8_t allowed = table->RunObjectTreeByName(objectId, const_cast<char *>(objectTree), objectParams, 0);
    if (!allowed) return allowed;

    const char *const globalTree = GlobalTreeName();
    int16_t globalParams[8] = {static_cast<int16_t>(self->GetSimRow())};
    return table->RunObjectTreeByName(objectId, const_cast<char *>(globalTree), globalParams, 0);
}

int32_t cTSPersonITS::StoreObjectRecords(uint32_t objectId)
{
    ifaces::GscObjectTable *const table = Person()->mContext->GetObjectTable();
    return table->StoreObjectRecords(objectId, PersonGroup(Person()), nullptr, 0);
}

int16_t cTSPersonITS::LoadFromSimInventory(int32_t recordId)
{
    ifaces::GscObjectTable *const table = Person()->mContext->GetObjectTable();
    const uint32_t group = PersonGroup(Person());
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);

    uint16_t position = 0;
    if (ifaces::cITSInventory *const inventory = self->GetInventory())
        position = TokenPosition(As<cITSInventory>(inventory), recordId);
    uint16_t placement[4] = {kPlacementFromInventory, kSimOwnerKind, self->GetSimRow(), position};
    return table->LoadObjectFromRecords(recordId, group, nullptr, placement);
}

int16_t cTSPersonITS::LoadFromLotInventory(int32_t recordId)
{
    ifaces::GscObjectTable *const table = Person()->mContext->GetObjectTable();
    cITSGlobals *const globals = TSGlobals();
    if (globals == nullptr || globals->GetGameStateController() == nullptr || globals->GetNeighborhood() == nullptr)
        return 0;

    void *const lotInfo = globals->GetGameStateController()->GetNeighborhoodSubInfo();
    const uint16_t lot = static_cast<uint16_t>(As<ifaces::cITSLotInfo>(lotInfo)->GetLotNumber());
    cITSInventory *const inventory = As<cITSInventory>(globals->GetNeighborhood()->GetLotInventory(lot));
    if (inventory == nullptr) return 0;

    const uint32_t group = inventory->GetOwnerGroup();
    const uint16_t position = TokenPosition(inventory, recordId);
    uint16_t placement[4] = {kPlacementFromInventory, kLotOwnerKind, lot, position};
    return table->LoadObjectFromRecords(recordId, group, nullptr, placement);
}

uint8_t cTSPersonITS::ReadObjectRecordIds(int32_t recordId, void *outIds)
{
    ifaces::GscObjectTable *const table = Person()->mContext->GetObjectTable();
    return table->ReadObjectRecordIds(recordId, outIds, PersonGroup(Person()), nullptr);
}

uint8_t cTSPersonITS::DeleteObjectRecords(uint32_t objectId)
{
    ifaces::GscObjectTable *const table = Person()->mContext->GetObjectTable();
    return table->DeleteObjectRecords(objectId, PersonGroup(Person()), nullptr);
}

void cTSPersonITS::DecayPersonDataAC()
{
    auto *const controller = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    if (controller->GetNeighborhoodInfo()->GetKind() != kDecayNeighborhoodKind) return;
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    const uint16_t value = self->GetPersonData(kPersonDataDataAC, 1);
    if (static_cast<int16_t>(value) > kDataACFloor) self->SetPersonData(kPersonDataDataAC, value - 1, 1);
}

void cTSPersonITS::CollectLearnedBehaviors(ServiceRefVector *out, uint32_t kinds, int32_t minimumScore)
{
    mLearnedBehaviors->Collect(out, kinds, minimumScore);
}

bool cTSPersonITS::HasLearnedBehaviorOfKind(uint32_t kinds)
{
    return mLearnedBehaviors->HasKind(kinds);
}

void cTSPersonITS::CollectRequiredCommands(ServiceRefVector *out)
{
    mLearnedBehaviors->CollectRequiredCommands(out);
}

bool cTSPersonITS::IsTargetCoolingDown()
{
    return mLearnedBehaviors->IsTargetCoolingDown();
}

int32_t cTSPersonITS::RankPersonData14()
{
    if (!RankTablesLoaded()) LoadRankTables(Person()->mContext->GetObjectDefTable());
    const int16_t value = static_cast<int16_t>(As<ifaces::cITSPerson>(this)->GetPersonData(kPersonDataData14, 1));
    for (int32_t rank = 0; rank < kRankThresholdCount; ++rank) {
        if (value >= RankThresholds()[rank]) return rank;
    }
    return kRankThresholdCount;
}

void cTSPersonITS::ApplyPetScale()
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    const uint16_t species = self->GetPersonData(kPersonDataSpecies, 1);
    if (species == 0) return;
    const int16_t age = static_cast<int16_t>(self->GetPersonData(kPersonDataPetAge, 1));
    if (age <= kYoungPetAge) {
        if (species == kSpecies1 || species == kSpecies2 || species == kSpeciesCat)
            Person()->cTSObject::SetPortalPointOffset(kYoungPetOffset);
    } else if (age <= kAdultPetAge) {
        if (species == kSpecies1)
            Person()->cTSObject::SetPortalPointOffset(kAdultSpecies1Offset);
        else if (species == kSpecies2 || species == kSpeciesCat)
            Person()->cTSObject::SetPortalPointOffset(kAdultSmallPetOffset);
    }
}

void cTSPersonITS::SetExtraBit(uint32_t bit)
{
    if (bit < 32)
        mExtraWord1 |= 1u << (bit & 31);
    else
        mExtraWord2 |= 1u << ((bit - 32) & 31);
}

bool cTSPersonITS::TestExtraBit(uint32_t bit)
{
    if (bit < 32) return (mExtraWord1 & 1u << (bit & 31)) != 0;
    return (mExtraWord2 & 1u << ((bit - 32) & 31)) != 0;
}

uint32_t cTSPersonITS::GetExtraWord(int32_t which)
{
    if (which == 1) return mExtraWord1;
    if (which == 2) return mExtraWord2;
    return 0;
}

void cTSPersonITS::SetExtraWord(int32_t which, uint32_t value)
{
    if (which == 1)
        mExtraWord1 = value;
    else if (which == 2)
        mExtraWord2 = value;
}
