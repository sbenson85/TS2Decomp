// cTSPerson, slice 10b (lane 261221ag): how a person takes on and lets go of interactions. cITSPerson slots 122
// PushInteraction and 123 CancelInteraction, primary slot 334 HandleObjectReset, slot 59 SetSearching with the two parts
// of it that gather the furious Sims and the group, and slot 150 CollectReachableRooms.
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h.
#include "ts/cTSPerson.h"

#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/PersonServices.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters.h"
#include "simantics/EdithObjectTestSim.h"
#include "simantics/PrimPerson.h"
#include "simantics/SimGeometry.h"
#include "simantics/TreeSim.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/cTSInteraction.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSRoutingObjectAggregate.h"
#include "ts/cEdithObjectRoomConnectivityGraph.h"
#include "world/ObjectPlacement.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <bit>
#include <cstdint>

TS2_OWNED_STATIC(uint32_t, 1014408); // feature bits; bit 2 gates the autonomy bias (as in cTSPersonSlice11.cpp)

namespace {

// Person Data indices (word index into mPersonData).
enum : uint32_t {
    kPersonDataPosture = 0x00,
    kPersonDataSlotA = 0x15, // the entry of the current social interaction (cTSPersonSlice11.cpp); copied into 0x66
    kPersonDataPriority = 0x21,
    kPersonData3B = 0x3b,  // role not known; HandleObjectReset (0x51c800) clears it
    kPersonData40 = 0x40,  // while set (as with a posture), HandleObjectReset (0x51c800) looks for another place to stand
    kPersonDataSlotB = 0x50, // the object the current social interaction is with; copied into 0x67
    kPersonDataCopyA = 0x66,
    kPersonDataCopyB = 0x67,
    kPersonDataSelectedPending = 0x9d,
    kPersonDataInGroup = 0xa4,
    kPersonDataInteractionFlag10 = 0xa6,
};

constexpr uint32_t kReactionCountAttribute = 0x3e; // how many reaction records point at an object
constexpr uint32_t kErrorAttribute = 0x22;

// cTSObject state flags (slots 25 / 26).
constexpr uint32_t kFlagBeingDeleted = 0x1000; // such an object gets no queued actions started on a reset (0x51c800)
constexpr uint32_t kFlagInPersonReset = 0x800;
constexpr uint32_t kFlagNoPlacement = 0x40;    // the object takes no place on the lot

constexpr uint32_t kObjectResetEvent = 3;
constexpr uint32_t kStackObjectCancelledEvent = 4;
constexpr uint32_t kMainTreeEntry = 1;

constexpr int32_t kRunImmediatelyIndex = -2; // GetInteractionIndex of an interaction that runs on the spot
constexpr uint32_t kCheckCallMode = 2;
constexpr uint32_t kImmediateCallWord = 3;

// What a person does after its current interaction was cancelled.
constexpr int32_t kAfterCancelIndex = 0x21;
constexpr uint32_t kAfterCancelPriority = 0x14;

constexpr uint32_t kAutonomyBiasFeatureBit = 4;
constexpr uint32_t kFuriousToken = 0xcf505ab0; // properties: Sim row, ...

constexpr int32_t kTileCentre = 0x8000; // half a tile in 16.16

cRZAutoRefCount<cITSInteraction> CreateInteraction()
{
    cRZAutoRefCount<cITSInteraction> created;
    GZCOM()->GetClassObject(cTSInteraction::kClassId, cTSInteraction::kInterfaceId, created.AsPPVoid());
    return created;
}

// Lets go of every interaction in `history`, clearing each one's object ids, then empties it.
void ClearHistory(RefCountedDeque &history)
{
    for (uint32_t i = 0; i < history.Size(); ++i) {
        const cRZAutoRefCount<cITSInteraction> entry(static_cast<cITSInteraction *>(*history.At(i)));
        entry->ClearObjectIds();
    }
    history.Clear();
}

// Whether the interaction is stacked on `object` or has it as its group object.
bool Names(cITSInteraction *interaction, const void *object)
{
    return interaction->GetStackObject() == object || interaction->GetGroupObject() == object;
}

bool AnyNames(const RefCountedDeque &queue, const void *object)
{
    bool found = false;
    for (uint32_t i = 0; i < queue.Size(); ++i) {
        const cRZAutoRefCount<cITSInteraction> entry(static_cast<cITSInteraction *>(*queue.At(i)));
        if (Names(entry.Get(), object)) found = true;
    }
    return found;
}

// Takes the interaction out of the group it is done with.
void LeaveGroup(cITSInteraction *interaction)
{
    interaction->SetGroupObject(nullptr);
    interaction->SetFlag4(true);
}

// The middle of a lot side `length` tiles long, in 16.16 at the centre of its tile.
int32_t MiddleTile(float length)
{
    return static_cast<int32_t>(length * 0.5f) << 16 | kTileCentre;
}

} // namespace

// ---- slot 59: what the autonomy bias reads ----

void cTSPersonITS::SetSearching(uint32_t searching)
{
    cTSPerson *const person = Person();
    cITSNeighborhood *const neighborhood = person->mContext->GetNeighborhood();
    auto *const inventory =
        As<cITSInventory>(neighborhood->GetSimInventory(As<ifaces::cITSPerson>(this)->GetSimRow()));
    person->RebuildFuriousSimRows(inventory);
    person->RebuildGroup(inventory, searching);
    person->RebuildAutonomyBiasRegions(inventory);
}

bool cTSPerson::HasAutonomyBias()
{
    return ts2_rva_10dac4c == 0 && (ts2_rva_1014408 & kAutonomyBiasFeatureBit) != 0 && IsAvailable();
}

void cTSPerson::RebuildFuriousSimRows(cITSInventory *inventory)
{
    std::set<int16_t> &rows = mITS.mFuriousSimRows;
    rows.clear();
    if (!inventory || !HasAutonomyBias()) return;

    for (cITSInventory::Iterator it = inventory->TokensBegin(); it != inventory->TokensEnd(); ++it) {
        cITSInventoryToken *const token = it->Get();
        if (token->GetGuid() != kFuriousToken || static_cast<int16_t>(token->GetPropertyCount()) < 2) continue;
        const int16_t simRow = *token->PropertyAt(0);
        if (simRow != static_cast<int16_t>(As<ifaces::cITSPerson>(&mITS)->GetSimRow())) rows.insert(simRow);
    }
}

void cTSPerson::RebuildGroup(cITSInventory *inventory, uint32_t gatherMembers)
{
    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(&mITS);
    mITS.mGroupLeaderSimRow = 0;
    mITS.mGroupJoinMembers.clear();
    if (!inventory || !HasAutonomyBias()) return;

    mITS.mGroupLeaderSimRow =
        static_cast<int16_t>(face->FindLinkedSimRow(As<ifaces::cITSInventory>(inventory)));
    if (mITS.mGroupLeaderSimRow == 0 || static_cast<uint8_t>(gatherMembers) == 0) return;

    // The others of the same group, by what they are doing: the object and the entry of their interaction.
    const auto *const persons =
        static_cast<const cEdithObjectModule::PersonFaceList *>(GetObjectModule()->GetPersons());
    for (ifaces::cITSPerson **it = persons->mBegin; it != persons->mEnd; ++it) {
        ifaces::cITSPerson *const other = *it;
        if (face->GetSimObject() == other->GetSimObject()) continue;
        if (!other->GetSimObject()->IsAvailable() || other->GetCurrentInteraction() == nullptr) continue;
        if (other->GetPersonData(kPersonDataInGroup, 1) == 0) continue;
        if (static_cast<int16_t>(other->FindLinkedSimRow(nullptr)) != mITS.mGroupLeaderSimRow) continue;

        ifaces::cTSObject *const simObject = other->GetSimObject();
        const auto entry = static_cast<int16_t>(other->GetPersonData(kPersonDataSlotA, 1));
        const auto object = static_cast<int16_t>(other->GetPersonData(kPersonDataSlotB, 1));
        const auto memberId = static_cast<int16_t>(simObject->GetObjectId());
        mITS.mGroupJoinMembers[{object, entry}].insert(memberId);
    }
}

// ---- slot 150 ----

uint8_t cTSPersonITS::CollectReachableRooms(ReachableRoomSet *outRooms, int32_t startRoom)
{
    outRooms->clear();
    cTSPerson *const person = Person();
    if (person->GetObjectModule() == nullptr) return 1;
    // The module is asked for again, as the original does.
    cEdithObjectRoomConnectivityGraph *const graph =
        As<cEdithObjectModule>(person->GetObjectModule())->GetRoomConnectivityGraph();
    if (graph != nullptr) graph->CollectReachableRooms(As<ifaces::cITSPerson>(this), startRoom, outRooms);
    return 1;
}

// ---- slot 122: taking an interaction ----

bool cTSPersonITS::PushInteraction(cITSInteraction *interaction)
{
    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(this);
    if (interaction->GetTypeSubQueue() != 0) {
        // Only while the person does something that has a sub queue.
        if (face->GetCurrentInteraction() == nullptr) return false;
        if (As<cITSInteraction>(face->GetCurrentInteraction())->GetAllowSubQueue() == 0) return false;
    }
    cITSTreeTableEntry *entry = nullptr;
    if (interaction->GetInteractionIndex() > -1) {
        entry = static_cast<cITSTreeTableEntry *>(interaction->GetTableEntry());
        if (entry == nullptr) return false;
    }
    if (static_cast<int32_t>(interaction->GetPriority()) <= 0) interaction->Ignore(1);

    RefCountedDeque &queue = interaction->GetTypeSubQueue() != 0 ? mActionQueue : mPendingQueue;
    if (interaction->GetInteractionIndex() == kRunImmediatelyIndex || (entry != nullptr && entry->GetRunImmediately()))
        return RunImmediately(interaction);

    Enqueue(queue, interaction);
    auto *const person = As<PrimPersonObject>(Person());
    if (interaction->GetTypeSubQueue() != 0)
        person->PublishActionQueue();
    else
        person->PublishPendingQueue();
    // Queued by an interaction that is running on the spot: it goes by that one's name.
    if (ts2_rva_10daca8 != nullptr && ts2_rva_10dacac == this && interaction->GetFlag6())
        interaction->SetName(ts2_rva_10daca8->GetName());
    return true;
}

bool cTSPersonITS::RunImmediately(cITSInteraction *interaction)
{
    cTSPerson *const person = Person();
    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(this);
    ifaces::PersonServices *const services = As<ifaces::PersonServices>(person->mServiceC.Get());
    auto *const stackObject = static_cast<ifaces::cTSObject *>(interaction->GetStackObject());

    cEdithObjectTestSim check;
    check.Begin(this, stackObject, 0, services->IsInputBlocked());
    check.RunCheckTree(interaction, kCheckCallMode, services->GetOwnEntry(), 1, 0, 0);
    if (!interaction->HasPassedCheck() || ts2_rva_10daca8 != nullptr) return false;

    // While its tree runs, the person counts as doing this interaction.
    ts2_rva_10daca8 = interaction;
    ts2_rva_10dacac = this;
    const uint16_t savedPriority = face->GetPersonData(kPersonDataPriority, 1);
    const uint16_t savedFlagData = face->GetPersonData(kPersonDataInteractionFlag10, 1);
    const bool savedFlag = As<cITSInteraction>(face->GetCurrentInteraction())->GetFlag10();
    As<cITSInteraction>(face->GetCurrentInteraction())->SetFlag10(interaction->GetFlag10());
    face->SetPersonData(kPersonDataPriority, interaction->GetPriority(), 1);
    face->SetPersonData(kPersonDataInteractionFlag10, interaction->GetFlag10(), 1);

    ifaces::cTSObject *const simObject = face->GetSimObject();
    auto *const arguments = reinterpret_cast<uint16_t *>(interaction->GetArguments());
    const uint16_t simObjectId = simObject->GetObjectId();
    const auto actionTree = static_cast<uint16_t>(interaction->GetActionTreeId());
    const uint16_t stackObjectId = stackObject->GetObjectId();
    As<cITSTreeSim>(static_cast<cEdithObject *>(person))
        ->CallTree(stackObject->GetTreeOwner(), stackObjectId, actionTree, simObjectId, kImmediateCallWord, arguments, 0,
                   0);

    ts2_rva_10daca8 = nullptr;
    ts2_rva_10dacac = nullptr;
    face->SetPersonData(kPersonDataPriority, savedPriority, 1);
    face->SetPersonData(kPersonDataInteractionFlag10, savedFlagData, 1);
    As<cITSInteraction>(face->GetCurrentInteraction())->SetFlag10(savedFlag);
    if (!interaction->HasSerial()) interaction->AssignSerial();
    return true;
}

void cTSPersonITS::Enqueue(RefCountedDeque &queue, cITSInteraction *interaction)
{
    interaction->AssignSerial();
    if (interaction->GetFlag1()) {
        if (interaction->GetFlag6()) interaction->SetName(mCurrentInteraction->GetName());
        queue.PushFront(interaction);
        return;
    }
    // Everything from the first entry of lower priority on makes way for it.
    const auto priority = static_cast<int32_t>(interaction->GetPriority());
    const auto entryAt = [&queue](uint32_t index) { return static_cast<cITSInteraction *>(*queue.At(index)); };
    uint32_t first = 0;
    while (first < queue.Size() && static_cast<int32_t>(entryAt(first)->GetPriority()) >= priority) ++first;
    for (uint32_t i = first; i < queue.Size(); ++i) CancelAndNotify(entryAt(i));
    queue.TruncateFrom(first);

    void *const item = interaction;
    queue.PushBack(&item);
}

void cTSPersonITS::CancelAndNotify(cITSInteraction *queued)
{
    void *const stackObject = queued->GetStackObject();
    queued->CancelLinked(this);
    if (stackObject == nullptr) return;
    const uint16_t personId = As<ifaces::cTSObject>(Person())->GetObjectId();
    As<ifaces::cTSObject>(stackObject)->NotifyObjectEvent(kStackObjectCancelledEvent, personId, nullptr, 0, 0);
}

// ---- slot 123: letting go of an interaction ----

uint8_t cTSPersonITS::CancelInteraction(uint32_t serial)
{
    if (mCurrentInteraction && mCurrentInteraction->GetSerial() == serial) {
        CancelCurrent();
        return 1;
    }
    if (mSelectedInteraction && mSelectedInteraction->GetSerial() == serial) {
        mSelectedInteraction->SetFlag8(true);
        mSelectedInteraction->CancelLinked(this);
        return 1;
    }
    auto *const person = As<PrimPersonObject>(Person());
    if (CancelQueued(mPendingQueue, serial)) {
        person->PublishPendingQueue();
        return 1;
    }
    if (CancelQueued(mActionQueue, serial)) {
        person->PublishActionQueue();
        return 1;
    }
    return 0;
}

void cTSPersonITS::CancelCurrent()
{
    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(this);
    // Flag 8 asks the running tree to end; without priority anything may take its place.
    face->SetPersonData(kPersonDataPriority, 0, 1);
    mCurrentInteraction->SetFlag8(true);
    if (!face->HasPendingInterrupt()) {
        const cRZAutoRefCount<cITSInteraction> fresh = CreateInteraction();
        fresh->SetUp(this, Person(), kAfterCancelIndex, kAfterCancelPriority, nullptr);
        LeaveGroup(fresh.Get());
        face->PushInteraction(As<ifaces::cTSInteraction>(fresh.Get()));
    }

    if (mSelectedInteraction) {
        face->SetPersonData(kPersonDataCopyA, face->GetPersonData(kPersonDataSlotA, 1), 1);
        face->SetPersonData(kPersonDataCopyB, face->GetPersonData(kPersonDataSlotB, 1), 1);
    }
    if (mSelectedInteraction) face->CancelInteraction(mSelectedInteraction->GetSerial());
    while (mActionQueue.Size() != 0)
        face->CancelInteraction(static_cast<cITSInteraction *>(mActionQueue.Front())->GetSerial());
    mCurrentInteraction->CancelLinked(this);
}

bool cTSPersonITS::CancelQueued(RefCountedDeque &queue, uint32_t serial)
{
    RefCountedDeque kept;
    for (uint32_t i = 0; i < queue.Size(); ++i) {
        void *const item = *queue.At(i);
        auto *const queued = static_cast<cITSInteraction *>(item);
        if (queued->GetSerial() == serial)
            CancelAndNotify(queued);
        else
            kept.PushBack(&item);
    }
    const bool found = kept.Size() != queue.Size();
    if (found) queue.Assign(kept);
    kept.Clear();
    return found;
}

// ---- slot 334: a reset of the person, or of an object it may be using ----

bool cTSPerson::HandleObjectReset(ifaces::cTSObject *removedObject)
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    if (self->TestFlags(kFlagInPersonReset)) return true;
    self->SetFlags(kFlagInPersonReset, 1);
    const bool notifyObjects = !(removedObject != nullptr ? removedObject : self)->TestFlags(kFlagBeingDeleted);

    if (removedObject == nullptr || IsInvolvedWith(removedObject)) ResetActivity(notifyObjects);

    if (removedObject != nullptr) {
        DropInteractionsWith(removedObject);
    } else {
        while (mITS.mPendingQueue.Size() != 0) CancelFrontPending();
        if (mITS.mActionQueue.Size() != 0) {
            while (mITS.mActionQueue.Size() != 0) CancelFrontAction();
            As<PrimPersonObject>(this)->PublishActionQueue();
        }
    }

    self->SetFlags(kFlagInPersonReset, 0);
    As<PrimPersonObject>(this)->PublishPendingQueue();
    return true;
}

bool cTSPerson::IsInvolvedWith(ifaces::cTSObject *object)
{
    bool reacting = false;
    for (const cTSPersonObjectRecord &record : mITS.mReactions)
        if (record.mObject == As<cIGZUnknown>(object)) reacting = true;

    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(&mITS);
    const uint16_t objectId = object->GetObjectId();
    const bool inUse = face->GetPersonData(kPersonDataSelectedPending, 1) == objectId ||
                       face->GetPersonData(kPersonDataSlotB, 1) == objectId;
    return reacting || inUse;
}

void cTSPerson::ResetActivity(bool notifyObjects)
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(&mITS);

    cRZAutoRefCount<cITSRoutingObjectAggregate> routing;
    if (self->FindModelInterface(cTSRoutingObjectAggregate::kClassId, cITSRoutingObjectAggregate::kIid,
                                 routing.AsPPVoid()))
        routing->StopRouting();
    UnwindReactions(notifyObjects);
    PutBackOnLot(notifyObjects);

    // The main tree starts again with nothing to do.
    face->SetPersonData(kPersonDataPosture, 0, 1);
    face->SetPersonData(kPersonData3B, 0, 1);
    self->SetAttribute(kErrorAttribute, 0);
    mBaseFootprintBuilt = 0;
    const uint16_t simObjectId = face->GetSimObject()->GetObjectId();
    const auto mainTree = static_cast<uint16_t>(self->GetEntryTreeId(kMainTreeEntry));
    cTSTreeSim::StartTree(self->GetTreeOwner(), mainTree, simObjectId);
    self->NotifyObjectEvent(kObjectResetEvent, 0, nullptr, 0, 0);

    const cRZAutoRefCount<cITSInteraction> fresh = CreateInteraction();
    As<PrimPersonObject>(this)->StartInteraction(fresh.Get());
    ClearHistory(mITS.mHistory);
}

void cTSPerson::UnwindReactions(bool notifyObjects)
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    cITSTreeSim *const treeSim = As<cITSTreeSim>(static_cast<cEdithObject *>(this));
    std::vector<cTSPersonObjectRecord> &reactions = mITS.mReactions;

    size_t reactionCount = reactions.size();
    int32_t frameCount = treeSim->GetStack()->Count();
    while (!reactions.empty()) {
        // Pops the frames the newest reaction runs in; OnFramePopped takes the reaction off with them.
        const cTSPersonObjectRecord newest = reactions.back();
        while (treeSim->GetStack()->Count() > newest.mFrame - 1) {
            treeSim->GetStack()->Pop(mDebugService.Get() != nullptr, mContext.Get());
            treeSim->OnFramePopped();
        }
        ifaces::cTSObject *const object = As<ifaces::cTSObject>(newest.mObject);
        if (notifyObjects) {
            As<ifaces::GscObjectTable>(self->GetObjectModule())->TryQueuedActionsWith(object);
            object->TryStartQueuedAction(nullptr, 0);
        }
        // One without frames of its own would stay for ever.
        if (reactions.size() == reactionCount && treeSim->GetStack()->Count() == frameCount) {
            object->SetAttribute(kReactionCountAttribute,
                                 static_cast<uint32_t>(
                                     static_cast<int16_t>(object->GetAttribute(kReactionCountAttribute)) - 1));
            reactions.pop_back();
        }
        reactionCount = reactions.size();
        frameCount = treeSim->GetStack()->Count();
    }
}

void cTSPerson::PutBackOnLot(bool notifyObjects)
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    int32_t position[2] = {0, 0}; // 16.16
    int32_t level = 0;            // from 1
    ifaces::cTSObject *container = nullptr;
    int16_t slot = 0;
    uint8_t isPlaced = 0;
    self->GetCellPosition(position, &level, &container, &slot, &isPlaced);
    if (container != nullptr && notifyObjects) container->TryStartQueuedAction(nullptr, 0);
    self->RemoveFromContainerSlot(1, 0);
    if (self->TestFlags(kFlagNoPlacement)) return;

    // Off the lot: to its middle.
    auto *const world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    const uint8_t tileBytes[3] = {static_cast<uint8_t>(position[1] >> 16), static_cast<uint8_t>(position[0] >> 16),
                                  static_cast<uint8_t>(level)};
    nTSWorld::WorldTile tile{};
    simgeom::TileFromBytes(&tile.x, tileBytes);
    if (!world->IsInside(&tile)) {
        position[1] = MiddleTile(world->GetHeightF());
        position[0] = MiddleTile(world->GetWidthF());
    }

    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(&mITS);
    const bool mayStay = face->GetPersonData(kPersonDataPosture, 1) == 0 &&
                         face->GetPersonData(kPersonData40, 1) == 0 && ObjectPlacement::ValidateInPlace(self, nullptr);
    if (mayStay && container != nullptr) {
        self->PutInContainerSlot(container, slot, 1);
    } else {
        if (!mayStay) {
            // The nearest free place in the same room, then in any.
            TSObjectRouteRequest request{};
            request.mHasOrigin = 1;
            request.mX = position[0];
            request.mY = position[1];
            request.mLevel = level;
            request.mDirection = -1;
            request.mSameRoom = 1;
            request.mApproachRotation = -1;
            request.mAllowedDirectionsMask = 0xff;
            nTSWorld::WorldPoint found{-1.0f, -1.0f, 0};
            bool planned = self->PlanRoute(&request, &found.x, nullptr);
            if (!planned) {
                request.mSameRoom = 0;
                planned = self->PlanRoute(&request, &found.x, nullptr);
            }
            if (planned) {
                worldmath::FloatsToFixed16(position, &found.x);
                level = found.level + 1;
            }
        }
        nTSWorld::WorldPoint place;
        simgeom::PositionToFloats(&place.x, position, level);
        self->SetPosition(&place.x, std::bit_cast<uint32_t>(0.0f), 1);
    }
    int32_t facing = self->GetFacingNotch();
    self->SetFacing(&facing, 1);
}

void cTSPerson::DropInteractionsWith(ifaces::cTSObject *object)
{
    ifaces::cITSPerson *const face = As<ifaces::cITSPerson>(&mITS);
    auto *const person = As<PrimPersonObject>(this);
    // Empties `queue` and puts back the entries that do not name the object. `cancelFront` takes one off for good.
    const auto cancelIn = [this, object](RefCountedDeque &queue, void (cTSPerson::*cancelFront)()) {
        RefCountedDeque kept;
        while (queue.Size() != 0) {
            const cRZAutoRefCount<cITSInteraction> front(static_cast<cITSInteraction *>(queue.Front()));
            if (Names(front.Get(), object)) {
                (this->*cancelFront)();
            } else {
                void *const item = front.Get();
                kept.PushBack(&item);
                queue.PopFront();
            }
        }
        queue.Clear();
        queue.Assign(kept);
        kept.Clear();
    };

    // Both queues are looked through before either is changed.
    const bool pendingNamesIt = AnyNames(mITS.mPendingQueue, object);
    const bool actionNamesIt = AnyNames(mITS.mActionQueue, object);
    if (pendingNamesIt) cancelIn(mITS.mPendingQueue, &cTSPerson::CancelFrontPending);
    if (actionNamesIt) {
        cancelIn(mITS.mActionQueue, &cTSPerson::CancelFrontAction);
        person->PublishActionQueue();
    }

    // The previous and the current interaction are used unchecked, as in the original: a person on a lot has both.
    if (mITS.mPreviousInteraction->GetStackObject() == object) {
        GZCOM()->GetClassObject(cTSInteraction::kClassId, cTSInteraction::kInterfaceId,
                                mITS.mPreviousInteraction.AsPPVoid());
    } else if (mITS.mPreviousInteraction->GetGroupObject() == object) {
        LeaveGroup(mITS.mPreviousInteraction.Get());
    }

    if (mITS.mCurrentInteraction->GetStackObject() == object) {
        const cRZAutoRefCount<cITSInteraction> fresh = CreateInteraction();
        mITS.mCurrentInteraction->CancelLinked(&mITS);
        person->StartInteraction(fresh.Get());
        LeaveGroup(fresh.Get());
        mITS.mReactionCountCurrent = 1;
        for (const uint32_t field : {kPersonDataSlotA, kPersonDataCopyA, kPersonDataCopyB, kPersonDataSlotB})
            face->SetPersonData(field, 0, 1);
        ClearHistory(mITS.mHistory);
    } else if (mITS.mCurrentInteraction->GetGroupObject() == object) {
        LeaveGroup(mITS.mCurrentInteraction.Get());
    }
}
