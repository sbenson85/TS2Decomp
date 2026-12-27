#include "ts/cTSRoutingObjectAggregate.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSPersistDBRecord.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSRoutingSlot.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cITSSimulator.h"
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cTSInteraction.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/ServiceGetters.h" // CachedService (the persist system)
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZString.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cICustomAnimTimer2.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSRoutingAggregateHelpers.h"
#include "ts/cTSRoute.h"
#include "ts/cTSRouteManager.h"
#include "compgeom/CompGeom.h"
#include "ifaces/cITSSlot.h"
#include "ifaces/cTSBehavior.h"
#include "sg/cSceneManager.h" // nTSSG::cISceneManager (the camera)
#include "simantics/SimGeometry.h"
#include "world/PathPlannerPath.h"
#include "world/WorldTileMath.h"

#include <algorithm>
#include <cmath>
#include <cstring>

static_assert(sizeof(cTSRoutingObjectAggregate) == 0x84);
static_assert(offsetof(cTSRoutingObjectAggregate, mRefCount) == 0x08);
static_assert(offsetof(cTSRoutingObjectAggregate, mOwner) == 0x0c);
static_assert(offsetof(cTSRoutingObjectAggregate, mRoutes) == 0x10);
static_assert(offsetof(cTSRoutingObjectAggregate, mPassesWithoutRoute) == 0x24);
static_assert(offsetof(cTSRoutingObjectAggregate, mPlanPasses) == 0x30);
static_assert(offsetof(cTSRoutingObjectAggregate, mRouteMode) == 0x34);
static_assert(offsetof(cTSRoutingObjectAggregate, mTurnTargetId) == 0x36);
static_assert(offsetof(cTSRoutingObjectAggregate, mRouteFlag) == 0x38);
static_assert(offsetof(cTSRoutingObjectAggregate, mTurnSpeed) == 0x3c);
static_assert(offsetof(cTSRoutingObjectAggregate, mStartTicks) == 0x40);
static_assert(offsetof(cTSRoutingObjectAggregate, mFootprint) == 0x44);
static_assert(offsetof(cTSRoutingObjectAggregate, mFootprintCategory) == 0x54);
static_assert(offsetof(cTSRoutingObjectAggregate, mFootprintIsTarget) == 0x56);
static_assert(offsetof(cTSRoutingObjectAggregate, mFootprintFacing) == 0x58);
static_assert(offsetof(cTSRoutingObjectAggregate, mAskedOtherToMove) == 0x5a);
static_assert(offsetof(cTSRoutingObjectAggregate, mRemovingOwner) == 0x5c);
static_assert(offsetof(cTSRoutingObjectAggregate, mOwnedObjectIds) == 0x60);
static_assert(offsetof(cTSRoutingObjectAggregate, mHasTarget) == 0x6c);
static_assert(offsetof(cTSRoutingObjectAggregate, mTarget) == 0x6e);
static_assert(offsetof(cTSRoutingObjectAggregate, mKeptRoute) == 0x78);

using namespace routing;

static_assert(offsetof(cTSRouteStep, mResult) == 0x04);
static_assert(offsetof(cTSRouteStep, mTarget) == 0x08);
static_assert(offsetof(cTSRouteStep, mWalker) == 0x10);
static_assert(offsetof(cTSRouteStep, mRouteManager) == 0x20);
static_assert(offsetof(cTSRouteStep, mSimName) == 0x24);
static_assert(offsetof(cTSRouteStep, mTargetName) == 0x44);
static_assert(offsetof(cTSRouteStep, mBlockerId) == 0x66);
static_assert(offsetof(cTSRouteStep, mStackObjectId) == 0x6a);
static_assert(offsetof(cTSRouteStep, mBehaviorGuid) == 0x6c);
static_assert(offsetof(cTSRouteStep, mUseRouteFacing) == 0x75);
static_assert(sizeof(cTSRouteStep) == 0x78);

namespace {

constexpr uint32_t kUnknownIid = 1;              // cIGZUnknown
constexpr uint32_t kEdithAggregateIid = 0x7a365015; // cIEdithObjectAggregate
constexpr uint32_t kRecordIid = 0x3b2271c0;      // cITSPersistDBRecord, as the persist system hands it out
constexpr uint32_t kStreamVersion = 6;           // WriteToStream's; ReadFromStream takes 1-6
constexpr uint32_t kRouteFlagBit = 0x10000;      // mRouteFlag in the saved mode word
constexpr uint32_t kRoutingPersonData = 0x27;    // the person's "routing" data field, set while a route is followed
constexpr char kStreamName[] = "cTSRoutingObjectAggregate";
constexpr int32_t kSharedSlotBase = 1000;        // RoutingSlotIndex: the object module's shared slots count from here
constexpr int32_t kSlotMarkerInteraction = 3;    // the slot marker's go-there interaction (its entry index and id)
constexpr int32_t kPersonObjectKind = 2;         // cTSObject::ObjectKind of a person
constexpr int32_t kTemporaryObjectKind = 4;      // ... of a temporary object (a slot marker)

// The person's data fields AfterRoutePopped keeps in step with the route followed.
constexpr uint32_t kGoalSlotData = 0x25;     // the goal's routing slot (RoutingSlotIndex), -1 none
constexpr uint32_t kSelectedSlotData = 0x26; // the selected goal's slot index, -1 none
constexpr uint32_t kGoalObjectData = 0x28;   // the goal object's id, 0 none
constexpr uint32_t kRoute126Data = 0x37;     // the route's +0x126 word, -1 none
constexpr uint32_t kRoute128Data = 0xb3;     // the route's +0x128 word, 0 none

// The behaviour opcodes RunPrimitive hands on (each to its slot), the first three animation primitives.
constexpr uint32_t kOpcode16 = 0x16, kOpcode1B = 0x1b, kOpcode2D = 0x2d, kOpcode7D = 0x7d;

ifaces::cITSPersistSystem *PersistSystem()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

} // namespace

int32_t routing::StateClockTicks()
{
    void *const timer = static_cast<ifaces::cITSSGSystem *>(nTSSG::GetCachedStateService())->GetAnimTimer();
    return static_cast<nTSSG::cICustomAnimTimer2 *>(timer)->GetTicks();
}

int16_t __cdecl cTSRoutingObjectAggregate::RoutingSlotIndex(cIGZUnknown *slot, cIGZUnknown *goal)
{
    if (!slot || !goal) return -1;
    auto *const object = As<ifaces::cTSObject>(goal);
    for (int32_t i = static_cast<int32_t>(object->GetRoutingSlotCount()) - 1; i >= 0; --i)
        if (object->GetRoutingSlot(i) == slot) return static_cast<int16_t>(i);
    const std::vector<void *> &shared = SharedRoutingSlots(ObjectModuleOf(object));
    for (int32_t i = static_cast<int32_t>(shared.size()) - 1; i >= 0; --i)
        if (shared[i] == slot) return static_cast<int16_t>(i + kSharedSlotBase);
    return -1;
}

void cTSRoutingObjectAggregate::AfterRoutePopped()
{
    cRZAutoRefCount<ifaces::cITSPerson> person;
    if (!QueryEdithObject(kPersonIid, person.AsPPVoid())) return;
    cITSRoute *const route = CurrentRoute();
    if (!route) {
        person->SetPersonData(kGoalObjectData, 0, 1);
        person->SetPersonData(kGoalSlotData, static_cast<uint32_t>(-1), 1);
        person->SetPersonData(kRoute126Data, static_cast<uint32_t>(-1), 1);
        person->SetPersonData(kSelectedSlotData, static_cast<uint32_t>(-1), 1);
        person->SetPersonData(kRoute128Data, 0, 1);
        return;
    }
    if (route->IsIntermediateRoute()) return;
    cIGZUnknown *const goal = route->GetGoalObject();
    const int16_t slotIndex = RoutingSlotIndex(route->GetRoutingSlot(), goal);
    const uint16_t goalId = route->GetGoalObject() ? As<ifaces::cTSObject>(route->GetGoalObject())->GetObjectId() : 0;
    person->SetPersonData(kGoalObjectData, goalId, 1);
    person->SetPersonData(kGoalSlotData, static_cast<uint32_t>(slotIndex), 1);
    person->SetPersonData(kRoute126Data, static_cast<uint32_t>(route->GetUnidentified126()), 1);
    person->SetPersonData(kRoute128Data, static_cast<uint32_t>(route->GetUnidentified128()), 1);
    const int16_t selectedSlot = route->HasSelectedGoal() ? route->GetSelectedGoal()->mSlotIndex : -1;
    person->SetPersonData(kSelectedSlotData, static_cast<uint32_t>(selectedSlot), 1);
}

void cTSRoutingObjectAggregate::PurgeOwnedObjects(bool all)
{
    cRZAutoRefCount<ifaces::cITSPerson> person;
    if (!QueryEdithObject(kPersonIid, person.AsPPVoid())) return;
    std::vector<int16_t> doomed;
    for (auto it = mOwnedObjectIds.begin(); it != mOwnedObjectIds.end();) {
        auto *const table = As<ifaces::GscObjectTable>(person->GetSimObject()->GetObjectModule());
        auto *const object = static_cast<ifaces::cTSObject *>(table->FindObject(*it));
        if (!all) {
            if (!object) {
                it = mOwnedObjectIds.erase(it); // already gone
                continue;
            }
            if (IsObjectInUse(person.Get(), object)) {
                ++it;
                continue;
            }
        }
        if (object) doomed.push_back(static_cast<int16_t>(object->GetObjectId()));
        it = mOwnedObjectIds.erase(it);
    }
    for (int16_t id : doomed)
        As<ifaces::GscObjectTable>(person->GetSimObject()->GetObjectModule())->DeleteObjectDeferred(static_cast<uint16_t>(id), 1);
}

// Whether the person still needs `object`: an interaction pending, running, queued or selected on it, or a route to it.
bool cTSRoutingObjectAggregate::IsObjectInUse(ifaces::cITSPerson *person, ifaces::cTSObject *object)
{
    const int32_t pending = person->GetPendingCount();
    for (int32_t i = 0; i < pending; ++i)
        if (person->GetPendingAt(i)->GetStackObject() == object) return true;
    if (person->GetCurrentInteraction() && person->GetCurrentInteraction()->GetStackObject() == object) return true;
    const int32_t queued = person->GetActionQueueCount();
    for (int32_t i = 0; i < queued; ++i)
        if (person->GetActionAt(i)->GetStackObject() == object) return true;
    if (person->GetSelectedInteraction() && person->GetSelectedInteraction()->GetStackObject() == object) return true;
    for (const cRZAutoRefCount<cITSRoute> &route : mRoutes)
        if (route->GetGoalObject() == reinterpret_cast<cIGZUnknown *>(object)) return true;
    return false;
}

bool __stdcall cTSRoutingObjectAggregate::IsSlotMarkerInteraction(ifaces::cTSInteraction *interaction)
{
    // ORIGINAL-BUG (0x461060): dereferences `interaction` with no null check; valid callers (HasSlotMarkerInteraction
    // on a stepping-aside Sim) supply a live interaction.
    if (!interaction->GetStackObject()) return false;
    ifaces::cTSObject *const stackObject = interaction->GetStackObject();
    ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
    if (!definitions->Unidentified49(stackObject->GetObjectInfo())) return false;
    return interaction->GetInteractionId() == kSlotMarkerInteraction;
}

bool __stdcall cTSRoutingObjectAggregate::HasSlotMarkerInteraction(ifaces::cITSPerson *person)
{
    // ORIGINAL-BUG (0x460ef0): passes GetCurrentInteraction() straight to IsSlotMarkerInteraction without a null check;
    // valid stepping-aside Sims have an active interaction.
    if (IsSlotMarkerInteraction(person->GetCurrentInteraction())) return true;
    for (int32_t i = person->GetPendingCount() - 1; i >= 0; --i) {
        ifaces::cTSInteraction *const pending = person->GetPendingAt(i);
        if (!pending->GetStackObject()) continue;
        ifaces::cTSObject *const stackObject = pending->GetStackObject();
        ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
        if (definitions->Unidentified49(stackObject->GetObjectInfo()) &&
            pending->GetInteractionId() == kSlotMarkerInteraction)
            return true;
    }
    return false;
}

cIGZUnknown *__cdecl cTSRoutingObjectAggregate::Create()
{
    cTSRoutingObjectAggregate *const object = new cTSRoutingObjectAggregate;
    return static_cast<cIEdithObjectAggregate *>(object);
}

// Out of line: a user-provided destructor gives the class its vtordisp (+0x7c), as the original has.
cTSRoutingObjectAggregate::~cTSRoutingObjectAggregate() = default;

// ---- cIGZUnknown ----

bool cTSRoutingObjectAggregate::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kUnknownIid || iid == cITSRoutingObjectAggregate::kIid)
        *out = static_cast<cITSRoutingObjectAggregate *>(this);
    else if (iid == kEdithAggregateIid)
        *out = static_cast<cIEdithObjectAggregate *>(this);
    else
        return false;
    AddRef();
    return true;
}

uint32_t cTSRoutingObjectAggregate::AddRef() { return ++mRefCount; }

uint32_t cTSRoutingObjectAggregate::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// ---- cIEdithObjectAggregate ----

void cTSRoutingObjectAggregate::SetEdithObject(cIGZUnknown *object) { mOwner = object; }

uint8_t cTSRoutingObjectAggregate::QueryEdithObject(uint32_t iid, void **out)
{
    return mOwner ? mOwner->QueryInterface(iid, out) : 0;
}

void cTSRoutingObjectAggregate::Detach()
{
    cTSRoutingObjectAggregate::PopAllRoutes();
    cTSRoutingObjectAggregate::ClearRouteState();
    mOwner = nullptr;
    mKeptRoute = nullptr;
}

uint8_t cTSRoutingObjectAggregate::ObjectRemoved(uint32_t objectWord)
{
    auto *const object = reinterpret_cast<ifaces::cTSObject *>(objectWord);
    // A person gone: the routes it was attached to let it go.
    if (object && object->ObjectKind() == kPersonObjectKind) {
        for (const cRZAutoRefCount<cITSRoute> &route : mRoutes)
            if (route->GetAttachedObject() &&
                As<ifaces::cITSPerson>(route->GetAttachedObject())->GetSimObject() == object)
                route->SetAttachedObject(nullptr, 0);
    }
    // A temporary object gone: no longer owned.
    if (object && object->ObjectKind() == kTemporaryObjectKind) {
        const int16_t id = static_cast<int16_t>(object->GetObjectId());
        mOwnedObjectIds.erase(std::remove(mOwnedObjectIds.begin(), mOwnedObjectIds.end(), id), mOwnedObjectIds.end());
    }

    cRZAutoRefCount<ifaces::cTSObject> owner;
    if (QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid())) {
        if (!object || owner.Get() == object) {
            // The owner itself (or every object) going: everything routing is dropped, once.
            if (!mRemovingOwner) {
                mRemovingOwner = true;
                if (HasSlotObstacle()) RemoveSlotObstacle();
                cTSRoutingObjectAggregate::PopAllRoutes();
                cTSRoutingObjectAggregate::ClearRouteState();
                PurgeOwnedObjects(true);
                mRemovingOwner = false;
            }
            if (!object) return 0;
        } else if (RoutesTo(object)) {
            // A route's goal gone: the walk stops and every route goes.
            WalkerRef walker;
            owner->FindModelInterface(nTSSG::cILocomotable::kModelClassId, nTSSG::cILocomotable::kIid,
                                      walker.AsPPVoid());
            if (walker && walker->IsWalking())
                walker->Advance(kAdvanceFinish, "Router::OnCleanup", 0);
            PopAllRoutes();
            ClearRouteState();
        } else if (CurrentRoute() && CurrentRoute()->HasSelectedGoal()) {
            // The seat the selected goal was on gone: the goal no longer names it.
            cTSRouteGoal *const goal = CurrentRoute()->GetSelectedGoal();
            if (goal->mSeatObjectId == static_cast<int16_t>(object->GetObjectId()))
                CurrentRoute()->GetSelectedGoal()->mSeatObjectId = 0;
        }
    } else if (!object) {
        return 0;
    }
    if (mTurnTargetId != 0 && object->GetObjectId() == static_cast<uint16_t>(mTurnTargetId)) mRouteFlag = true;
    return 0;
}

// Whether one of the routes goes to `object`.
bool cTSRoutingObjectAggregate::RoutesTo(ifaces::cTSObject *object)
{
    for (const cRZAutoRefCount<cITSRoute> &route : mRoutes)
        if (route->GetGoalObject() == reinterpret_cast<cIGZUnknown *>(object)) return true;
    return false;
}

uint8_t cTSRoutingObjectAggregate::PlaceAndApply(uint32_t)
{
    cTSRoutingObjectAggregate::PopAllRoutes();
    ClearRouteState();
    return 0;
}

void cTSRoutingObjectAggregate::UpdateRequests(uint32_t)
{
    mPassesWithoutRoute = 0;
    mWalkPasses = 0;
    mRecomputePasses = 0;
    mPlanPasses = 0;
    PurgeOwnedObjects(false);
}

uint8_t cTSRoutingObjectAggregate::RunPrimitive(void *elem, void *nodeWord, int32_t *result)
{
    auto *const node = As<ifaces::cTSBehaviorNode>(nodeWord);
    const uint16_t opcode = node->GetOpcode();
    if (opcode == kOpcode16 || opcode == kOpcode1B || opcode == kOpcode2D) {
        // The animation primitives wait (the owner's animation state kept) while the simulator does not allow them.
        cRZAutoRefCount<ifaces::cTSObject> owner;
        QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
        auto *const simulator = As<ifaces::cITSSimulator>(TSGlobals()->GetSimulator());
        if ((simulator->AllowsAnimationPrimitives() & 1) == 0) {
            owner->SaveAnimationTempState();
            *result = kPrimitiveRunAgain;
            return 1;
        }
        owner->RestoreAnimationTempState();
    }
    const uint8_t *const operands = node->GetParam();
    switch (node->GetOpcode()) {
    case kOpcode16: *result = static_cast<int32_t>(cTSRoutingObjectAggregate::RunTurnTowardsPrimitive(elem, operands)); return 1;
    case kOpcode1B: *result = static_cast<int32_t>(RunApproachPrimitive(elem, operands)); return 1;
    case kOpcode2D: *result = static_cast<int32_t>(cTSRoutingObjectAggregate::RunGoToSlotPrimitive(elem, operands)); return 1;
    case kOpcode7D: *result = static_cast<int32_t>(RunPrimitive7D(elem, operands)); return 1;
    default: return 0;
    }
}

// The owner's object face, held by the caller for the whole save or load (released after the record).
cRZAutoRefCount<cIGZUnknown> cTSRoutingObjectAggregate::OwnerObject()
{
    cRZAutoRefCount<cIGZUnknown> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid()); // unchecked: an aggregate without an owner is never saved
    return owner;
}

uint8_t cTSRoutingObjectAggregate::LoadFromFileRef(cITSObjectFileRef *fileRef)
{
    const cRZAutoRefCount<cIGZUnknown> owner = OwnerObject();
    const uint16_t id = As<ifaces::cTSObject>(owner.Get())->GetObjectId();
    cRZAutoRefCount<cIGZUnknown> record;
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    if (persist->OpenRecordFromFileRef(fileRef, kClassId, id, kRecordIid, record.AsPPVoid(), nullptr))
        ReadFromStream(reinterpret_cast<cIGZIStream *>(As<ifaces::cITSPersistDBRecord>(record.Get())->GetIStream()));
    return 1;
}

uint8_t cTSRoutingObjectAggregate::SaveToFileRef(cITSObjectFileRef *fileRef)
{
    cRZAutoRefCount<cIGZUnknown> record;
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    persist->CreateRecord(kRecordIid, record.AsPPVoid()); // its answer unchecked, as in the original
    auto *const dbRecord = As<ifaces::cITSPersistDBRecord>(record.Get());
    WriteToStream(reinterpret_cast<cIGZOStream *>(dbRecord->GetOStream()));
    const cRZAutoRefCount<cIGZUnknown> owner = OwnerObject();
    persist->CommitRecordToFileRef(fileRef, dbRecord, kClassId, As<ifaces::cTSObject>(owner.Get())->GetObjectId(),
                                   nullptr);
    return 1;
}

// ---- cITSRoutingObjectAggregate ----

uint8_t cTSRoutingObjectAggregate::HasRoute() { return CurrentRoute() != nullptr; }

uint8_t cTSRoutingObjectAggregate::HasRouteAndAskedOtherToMove() { return HasRoute() && mAskedOtherToMove; }

void cTSRoutingObjectAggregate::ClearRouteFlags()
{
    for (const cRZAutoRefCount<cITSRoute> &route : mRoutes) route->SetHasStepped(0);
}

void cTSRoutingObjectAggregate::ClearRouteFlagsAgain() { ClearRouteFlags(); }

void cTSRoutingObjectAggregate::StopRouting()
{
    cTSRoutingObjectAggregate::PopAllRoutes();
    ClearRouteState();
}

cITSRoute *cTSRoutingObjectAggregate::CurrentRoute() { return mRoutes.empty() ? nullptr : mRoutes.back().Get(); }

cITSRoute *cTSRoutingObjectAggregate::FirstRoute() { return mRoutes.empty() ? nullptr : mRoutes.front().Get(); }

void cTSRoutingObjectAggregate::PushRoute(cITSRoute *route)
{
    cRZAutoRefCount<ifaces::cITSPerson> person;
    if (QueryEdithObject(kPersonIid, person.AsPPVoid())) person->SetPersonData(kRoutingPersonData, 1, 1);
    // The new route carries on the current one's count of route-blocked animations.
    if (!mRoutes.empty()) route->SetBlockedAnimationCount(mRoutes.back()->GetBlockedAnimationCount());
    mRoutes.push_back(cRZAutoRefCount<cITSRoute>(route));
}

void cTSRoutingObjectAggregate::PopRoute()
{
    const size_t count = mRoutes.size();
    if (count == 0) return;
    cITSRoute *const route = mRoutes.back().Get();
    if (route) {
        // The object the route was attached to (a Sim) drops the interaction it was routing for.
        if (route->GetAttachedObject()) {
            cIGZUnknown *const attached = route->GetAttachedObject();
            const uint32_t interaction = route->GetAttachedObjectParam();
            As<ifaces::cITSPerson>(attached)->CancelInteraction(interaction);
            route->SetAttachedObject(nullptr, 0);
        }
        // The object the route made for itself (+0x124, an object id) is deleted.
        if (route->GetLookAheadMarkerId()) {
            ifaces::GscObjectTable *const table = TSGlobals()->GetObjectTable();
            const uint16_t objectId = static_cast<uint16_t>(route->GetLookAheadMarkerId());
            route->SetLookAheadMarkerId(0);
            table->DeleteObjectDeferred(objectId, 1);
        }
        if (count == 1) {
            // The last route: the target is gone, the person stops routing, and the clock restarts.
            mHasTarget = false;
            AfterRoutePopped();
            cRZAutoRefCount<ifaces::cITSPerson> person;
            if (QueryEdithObject(kPersonIid, person.AsPPVoid())) person->SetPersonData(kRoutingPersonData, 0, 1);
            mStartTicks = StateClockTicks();
        } else {
            // The route underneath carries on this one's count of route-blocked animations.
            mRoutes[count - 2]->SetBlockedAnimationCount(route->GetBlockedAnimationCount());
            AfterRoutePopped();
        }
    }
    if (!mRoutes.empty()) mRoutes.pop_back();
}

void cTSRoutingObjectAggregate::PopAllRoutes()
{
    while (!mRoutes.empty()) cTSRoutingObjectAggregate::PopRoute();
    mHasTarget = false;
}

void cTSRoutingObjectAggregate::ClearRouteState()
{
    mRouteMode = 0;
    mTurnTargetId = 0;
    mRouteFlag = false;
    mTurnSpeed = 0.0f;
}

uint8_t cTSRoutingObjectAggregate::HasRouteInState(int16_t value)
{
    for (const cRZAutoRefCount<cITSRoute> &route : mRoutes)
        if (route->GetStepState() == value) return 1;
    return 0;
}

uint8_t cTSRoutingObjectAggregate::SetTargetIfRouting(const int16_t *target)
{
    const uint8_t routing = HasRoute();
    if (!routing) return routing;
    mHasTarget = true;
    for (int i = 0; i < 4; ++i) mTarget[i] = target[i];
    return 1;
}

float cTSRoutingObjectAggregate::SecondsSinceStart()
{
    return static_cast<float>(StateClockTicks() - mStartTicks) / 1000.0f;
}

uint8_t cTSRoutingObjectAggregate::HasSlotObstacle()
{
    cITSRouteManager *const routes = CachedRouteManager();
    if (!routes) return 0;
    cRZAutoRefCount<cIGZUnknown> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    const int16_t id = static_cast<int16_t>(As<ifaces::cTSObject>(owner.Get())->GetObjectId());
    return routes->HasSlotObstacle(id);
}

void cTSRoutingObjectAggregate::RemoveSlotObstacle()
{
    cITSRouteManager *const routes = CachedRouteManager(); // not checked, unlike HasSlotObstacle
    cRZAutoRefCount<cIGZUnknown> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    const int16_t id = static_cast<int16_t>(As<ifaces::cTSObject>(owner.Get())->GetObjectId());
    routes->RemoveSlotObstacle(id);
}

void cTSRoutingObjectAggregate::AddOwnedObject(int16_t objectId) { mOwnedObjectIds.push_back(objectId); }

uint8_t cTSRoutingObjectAggregate::ReadFromStream(cIGZIStream *stream)
{
    uint32_t classId = 0, version = 0;
    stream->GetUint32(&classId);
    stream->GetUint32(&version);
    cRZString name;
    stream->GetGZStr(&name);

    mTurnTargetId = 0;
    mRouteFlag = false;
    if (version > 2) {
        int32_t mode = 0;
        stream->GetSint32(&mode);
        mRouteMode = static_cast<int16_t>(mode);
        if (mode & kRouteFlagBit) mRouteFlag = true;
        if (static_cast<int16_t>(mode) == 4) mRouteMode = 3; // mode 4 is no longer saved as such
    }
    if (version > 3) stream->GetFloat32(&mTurnSpeed);
    if (version < 6) {
        mHasTarget = false;
    } else {
        int32_t hasTarget = 0;
        stream->GetSint32(&hasTarget);
        mHasTarget = hasTarget != 0;
        if (mHasTarget)
            for (int16_t &word : mTarget) stream->GetSint16(&word);
    }

    mOwnedObjectIds.clear();
    if (version > 4) {
        uint32_t count = 0;
        stream->GetUint32(&count);
        for (uint32_t i = 0; i < count; ++i) {
            int16_t value = 0;
            stream->GetSint16(&value);
            AddOwnedObject(value);
        }
    }

    // The routes are added to the ones already held.
    int32_t routeCount = 0;
    stream->GetSint32(&routeCount);
    if (version > 1) {
        for (int32_t i = 0; i < routeCount; ++i) {
            cRZAutoRefCount<cITSRoute> route;
            GZCOM()->GetClassObject(cTSRoute::kClassId, cITSRoute::kIid, route.AsPPVoid());
            route->Read(stream); // neither answer checked, as in the original
            mRoutes.push_back(route);
        }
    }
    return 1;
}

uint8_t cTSRoutingObjectAggregate::WriteToStream(cIGZOStream *stream)
{
    stream->SetUint32(kClassId);
    stream->SetUint32(kStreamVersion);
    const cRZString name(kStreamName);
    stream->SetGZStr(&name);
    stream->SetSint32(static_cast<int32_t>(mRouteMode) | (mRouteFlag ? kRouteFlagBit : 0));
    stream->SetFloat32(mTurnSpeed);
    stream->SetSint32(mHasTarget ? 1 : 0);
    if (mHasTarget)
        for (int16_t word : mTarget) stream->SetSint16(word);
    stream->SetUint32(static_cast<uint32_t>(mOwnedObjectIds.size()));
    for (int16_t value : mOwnedObjectIds) stream->SetSint16(value);
    // Only the front (oldest) route is saved: the count written is 0 or 1, so a stack of routes loads as one.
    const int32_t routeCount = mRoutes.empty() ? 0 : 1;
    stream->SetSint32(routeCount);
    for (int32_t i = 0; i < routeCount; ++i) mRoutes[i]->Write(stream);
    return 1;
}

uint8_t cTSRoutingObjectAggregate::OfferToObject(void *route, int16_t objectId, int16_t priority, int16_t mode)
{
    cRZAutoRefCount<cIGZUnknown> person;
    if (!QueryEdithObject(kPersonIid, person.AsPPVoid()) || !route || objectId == 0) return 0;
    cRZAutoRefCount<cIGZUnknown> owner; // asked for and held, not used
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    cRZAutoRefCount<cIGZUnknown> object(static_cast<cIGZUnknown *>(TSGlobals()->GetObjectTable()->FindObject(objectId)));
    // ORIGINAL-BUG (0x45d9f0): the object is not checked; an id with no object crashes here.
    cRZAutoRefCount<cIGZUnknown> objectPerson;
    object->QueryInterface(kPersonIid, objectPerson.AsPPVoid());
    for (const cRZAutoRefCount<cITSRoute> &held : mRoutes)
        if (held->GetAttachedObject() == objectPerson.Get()) return 0; // already routing for it
    cRZAutoRefCount<cITSRoutingObjectAggregate> other;
    if (!As<ifaces::cTSObject>(object.Get())->FindModelInterface(kClassId, cITSRoutingObjectAggregate::kIid, other.AsPPVoid()))
        return 0;
    return other->StepAsideFor(this, static_cast<cITSRoute *>(route), priority, mode) ? 1 : 0;
}



// ---- stepping aside: the slot marker and the go-there interaction ----

namespace {

constexpr uint32_t kRoutingSlotClassId = 0xfba4da54; // cTSRoutingSlot
constexpr uint32_t kRoutingSlotIid = 0xfba4da4f;     // cITSRoutingSlot
constexpr uint32_t kInteractionClassId = 0xfc5ecc3d; // cTSInteraction
constexpr uint32_t kInteractionIid = 0x5aca6692;
constexpr float kStepAsideReachSquared = 4.0f;       // a step aside is only for routers within 2 units

// MakeSlotMarker's modes: the marker around the owner (approach from directions 1, 2, 6, 7) or beside `other`.
constexpr int16_t kMarkerNearby = 1; // within 3 units, walls and rooms respected
constexpr int16_t kMarkerAround = 2; // within 6 units, walls and rooms ignored, a lower level allowed
// (any other mode: beside `other`, on the side of it nearer the owner)

// The person data StepAsideFor weighs against the asking route's priority (tentative names: lane 261214c).
constexpr uint32_t kRoutePriorityData = 0x21;  // the person's own routing priority (signed)
constexpr uint32_t kRouteFlagsData = 0x9f;     // routing flags
constexpr uint16_t kAlwaysStepsAside = 2;      // ... the person steps aside whatever the priority

// RunPortalTree: the routing container's portal tree entry, the object flag that keeps it from running, and the
// person data bit it clears first. UNKNOWN (cTSRoutingObjectAggregate::RunPortalTree, 0x4662b0): what the flag and the
// bit mean.
constexpr uint32_t kPortalTreeEntry = 0xf;
constexpr uint32_t kPortalBlockedFlag = 0x10000;
constexpr uint32_t kPortalPersonData = 0x44;
constexpr uint16_t kPortalPersonBit = 0x40;
constexpr uint16_t kPortalCallFlags = 5;       // the tree call's flags, queued or run now

// The unit step (16.16) toward one of the eight directions (0x45c160).
SimFixedPoint DirectionStep(int32_t direction)
{
    static constexpr int32_t kStepX[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    static constexpr int32_t kStepY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    return {kStepX[direction & 7] << 16, kStepY[direction & 7] << 16};
}

// `step` scaled (0x45c470).
SimFixedPoint Scaled(const SimFixedPoint &step, float scale)
{
    return {static_cast<int32_t>(FixedToFloat(step.mX) * scale * 65536.0f),
            static_cast<int32_t>(FixedToFloat(step.mY) * scale * 65536.0f)};
}

// `origin` moved by `step` (0x45c4d0).
SimFixedPoint Moved(const SimFixedPoint &origin, const SimFixedPoint &step)
{
    return {static_cast<int32_t>((FixedToFloat(step.mX) + FixedToFloat(origin.mX)) * 65536.0f),
            static_cast<int32_t>((FixedToFloat(step.mY) + FixedToFloat(origin.mY)) * 65536.0f)};
}

// A slot marker no longer wanted: deleted by the owner's object module.
void DiscardMarker(ifaces::cTSObject *owner, ifaces::cTSObject *marker)
{
    auto *const module = As<ifaces::GscObjectTable>(owner->GetObjectModule());
    module->DeleteObjectDeferred(marker->GetObjectId(), 1);
}

// The go-there interaction to `marker` pushed on the person at `priority`; the marker is discarded when the person
// does not take it. With `route` (StepAsideFor), that route waits for the person: attached to it and the interaction.
bool PushGoThere(ifaces::cITSPerson *person, ifaces::cTSObject *owner, ifaces::cTSObject *marker, int32_t priority,
                 cITSRoute *route)
{
    cRZAutoRefCount<cIGZUnknown> interactionRef;
    GZCOM()->GetClassObject(kInteractionClassId, kInteractionIid, interactionRef.AsPPVoid());
    auto *const interaction = As<ifaces::cTSInteraction>(interactionRef.Get());
    interaction->SetUp(person, marker, kSlotMarkerInteraction, static_cast<uint32_t>(priority), 0);
    if (!person->PushInteraction(interaction)) {
        DiscardMarker(owner, marker);
        return false;
    }
    person->SetTemporaryObject(marker->GetObjectId());
    if (route) {
        route->SetAttachedObject(reinterpret_cast<cIGZUnknown *>(person), interaction->GetSerial());
        route->SetAttachedRouteSucceeded(0);
    }
    return true;
}

} // namespace

// A slot-marker object made at the owner's position, with a routing slot on it for `mode`; both are handed out
// (counted). Fails when the owner is missing or unavailable, or (beside `other`) the other is or is too far away.
bool cTSRoutingObjectAggregate::MakeSlotMarker(cITSRoutingObjectAggregate *other, int16_t mode,
                                               ifaces::cTSObject **outObject, cIGZUnknown **outSlot)
{
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    if (!owner || !owner->IsAvailable()) return false;
    void *const definition = TSGlobals()->GetObjectDefTable()->GetSlotMarkerDefinition();
    if (!definition) return false;
    const int16_t markerId = As<ifaces::GscObjectTable>(owner->GetObjectModule())->CreateObject(definition, 0, 0, 0);
    if (markerId == 0) return false;
    auto *const marker =
        static_cast<ifaces::cTSObject *>(As<ifaces::GscObjectTable>(owner->GetObjectModule())->FindObject(markerId));
    float position[3];
    owner->GetDefinitionKey(position);
    marker->SetPosition(position, 0, 1);

    cRZAutoRefCount<cIGZUnknown> slotRef;
    if (mode == kMarkerAround || mode == kMarkerNearby) {
        GZCOM()->GetClassObject(kRoutingSlotClassId, kRoutingSlotIid, slotRef.AsPPVoid());
        auto *const slot = As<ifaces::cITSRoutingSlot>(slotRef.Get());
        for (int32_t direction : {1, 2, 6, 7}) slot->AddApproachDirection(direction);
        slot->SetFallbackApproachDirection(true);
        slot->SetAllowsUnevenGround(true);
        slot->SetReportsFailure(false);
        slot->SetDistances(1.0f, mode == kMarkerAround ? 6.0f : 3.0f, 1.0f);
        slot->SetStepDistance(0.25f);
        slot->SetFacingAny();
        slot->SetSlotParam(0, 1);
        slot->SetRandomizesScore(true);
        slot->SetPrefersCurrentPosition(false);
        slot->SetIgnoresWall(mode == kMarkerAround);
        slot->SetIgnoresRoom(mode == kMarkerAround);
        if (mode == kMarkerAround) slot->SetAllowsLowerLevel(true);
        slot->SetDistanceWeight(0.625f);
    } else {
        cRZAutoRefCount<ifaces::cTSObject> otherOwner;
        other->QueryEdithObject(kOwnerObjectIid, otherOwner.AsPPVoid());
        if (!otherOwner || !otherOwner->IsAvailable()) {
            DiscardMarker(owner.Get(), marker);
            return false;
        }
        const SimFixedPoint *const otherPosition = PositionOf(otherOwner.Get());
        const SimFixedPoint *const ownerPosition = PositionOf(owner.Get());
        if (DistanceSquared(otherPosition, ownerPosition) > kStepAsideReachSquared) {
            DiscardMarker(owner.Get(), marker);
            return false;
        }
        owner->GetAttribute(1); // the original reads the owner's facing here and drops it
        const int16_t facing = static_cast<int16_t>(otherOwner->GetAttribute(1));
        // A tenth of a unit to the other's left and to its right; the owner approaches from the nearer side.
        const SimFixedPoint leftStep = Scaled(DirectionStep((facing + 6) % 8), 0.1f);
        const SimFixedPoint left = Moved(*PositionOf(otherOwner.Get()), leftStep);
        const SimFixedPoint rightStep = Scaled(DirectionStep((facing + 2) % 8), 0.1f);
        const SimFixedPoint right = Moved(*PositionOf(otherOwner.Get()), rightStep);
        const float toRight = DistanceSquared(PositionOf(owner.Get()), &right);
        const float toLeft = DistanceSquared(PositionOf(owner.Get()), &left);
        const int32_t approach = (toRight < toLeft ? facing + 1 : facing + 7) % 8;

        GZCOM()->GetClassObject(kRoutingSlotClassId, kRoutingSlotIid, slotRef.AsPPVoid());
        auto *const slot = As<ifaces::cITSRoutingSlot>(slotRef.Get());
        slot->AddApproachDirection(approach);
        slot->SetDistances(0.0625f, 0.3f, 0.3f);
        slot->SetDistanceWeight(100.0f);
        slot->SetStepDistance(0.025f);
        const SimFixedPoint *const to = PositionOf(otherOwner.Get());
        const SimFixedPoint *const from = PositionOf(owner.Get());
        slot->SetFacing(static_cast<int16_t>(from->Octant(to)) % 8);
        slot->SetSlotParam(0, 1);
        slot->SetRandomizesScore(false);
        slot->SetPrefersCurrentPosition(false);
        slot->SetIgnoresRoom(false);
        slot->SetIgnoresWall(false);
        slot->SetAllowsUnevenGround(true);
        slot->SetReportsFailure(false);
    }
    marker->AddRoutingSlot(0, slotRef.Get());
    *outObject = marker;
    marker->AddRef();
    *outSlot = slotRef.Get();
    slotRef->AddRef();
    return true;
}

uint8_t cTSRoutingObjectAggregate::StepAside(int32_t priority)
{
    CachedRouteManager(); // fills the route manager cache; the answer is not used here
    cRZAutoRefCount<ifaces::cITSPerson> person;
    if (!QueryEdithObject(kPersonIid, person.AsPPVoid()) || HasSlotMarkerInteraction(person.Get())) return 0;
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid()); // unchecked: MakeSlotMarker fails without one
    cRZAutoRefCount<ifaces::cTSObject> marker;
    cRZAutoRefCount<cIGZUnknown> slot;
    if (!MakeSlotMarker(nullptr, kMarkerAround, marker.AsOut(), slot.AsOut())) return 0;
    return PushGoThere(person.Get(), owner.Get(), marker.Get(), priority > 0 ? priority : 1, nullptr) ? 1 : 0;
}

uint8_t cTSRoutingObjectAggregate::StepAsideFor(cITSRoutingObjectAggregate *other, cITSRoute *route, int16_t priority,
                                                int16_t mode)
{
    cRZAutoRefCount<ifaces::cITSPerson> person;
    if (!QueryEdithObject(kPersonIid, person.AsPPVoid()) || HasSlotMarkerInteraction(person.Get())) return 0;
    const int16_t ownPriority = static_cast<int16_t>(person->GetPersonData(kRoutePriorityData, 1));
    const uint16_t flags = person->GetPersonData(kRouteFlagsData, 1);
    if (!(flags & kAlwaysStepsAside) && ownPriority >= priority) return 0;
    cRZAutoRefCount<ifaces::cTSObject> otherOwner;
    other->QueryEdithObject(kOwnerObjectIid, otherOwner.AsPPVoid());
    if (!otherOwner || !otherOwner->IsAvailable()) return 0;
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    if (!owner || !owner->IsAvailable() || !route || route->GetPathPointCount() < 2) return 0;
    const SimFixedPoint *const otherPosition = PositionOf(otherOwner.Get());
    const SimFixedPoint *const ownerPosition = PositionOf(owner.Get());
    if (DistanceSquared(otherPosition, ownerPosition) > kStepAsideReachSquared) return 0;
    cITSRoute *const current = CurrentRoute();
    if (current && current->GetAttachedObject()) return 0; // already waiting for someone
    cRZAutoRefCount<ifaces::cTSObject> marker;
    cRZAutoRefCount<cIGZUnknown> slot;
    if (!MakeSlotMarker(other, mode, marker.AsOut(), slot.AsOut())) return 0;
    return PushGoThere(person.Get(), owner.Get(), marker.Get(), priority, route) ? 1 : 0;
}

uint8_t cTSRoutingObjectAggregate::PushStepAsideRoute(cTSRouteStep *step, cITSRoutingObjectAggregate *other)
{
    cRZAutoRefCount<ifaces::cITSPerson> person; // only a person steps aside
    if (!QueryEdithObject(kPersonIid, person.AsPPVoid())) return 0;
    cRZAutoRefCount<ifaces::cTSObject> otherOwner;
    other->QueryEdithObject(kOwnerObjectIid, otherOwner.AsPPVoid());
    if (!otherOwner || !otherOwner->IsAvailable() || !step->mSimObject || !step->mSimObject->IsAvailable()) return 0;
    const SimFixedPoint *const otherPosition = PositionOf(otherOwner.Get());
    const SimFixedPoint *const simPosition = PositionOf(step->mSimObject.Get());
    if (DistanceSquared(otherPosition, simPosition) > kStepAsideReachSquared) return 0;
    cRZAutoRefCount<ifaces::cTSObject> marker;
    cRZAutoRefCount<cIGZUnknown> slot;
    if (!MakeSlotMarker(other, 0, marker.AsOut(), slot.AsOut())) return 0;
    cRZAutoRefCount<cITSRoute> route;
    GZCOM()->GetClassObject(cTSRoute::kClassId, cITSRoute::kIid, route.AsPPVoid());
    auto *const sim = reinterpret_cast<cIGZUnknown *>(step->mSimObject.Get());
    route->InitRoute(sim, sim, reinterpret_cast<cIGZUnknown *>(marker.Get()), slot.Get(), 1, 0, 0);
    step->mRoute->SetStepAsideCount(step->mRoute->GetStepAsideCount() + 1);
    route->SetStepAsideBlockerId(step->mBlockerId);
    route->SetIsStepAsideRoute(1);
    PushRoute(route.Get());
    AddOwnedObject(static_cast<int16_t>(marker->GetObjectId()));
    return 1;
}

// The heading the step ends on: the first route's, the walker's end facing, or the walker's world heading.
float __stdcall cTSRoutingObjectAggregate::StepEndFacing(cTSRouteStep *step)
{
    if (step->mUseRouteFacing && step->mFirstRoute) return step->mFirstRoute->GetWalkEndFacing();
    if (step->mUseWalkerFacing) return step->mWalker->EndFacing();
    return step->mWalker->GetWorldHeading();
}

// ---- the person's footprint ----

uint8_t cTSRoutingObjectAggregate::UpdateFootprint(bool isTarget)
{
    cRZAutoRefCount<ifaces::cITSPerson> person;
    QueryEdithObject(kPersonIid, person.AsPPVoid()); // unchecked: only a person's router is asked
    cRZAutoRefCount<ifaces::cTSObject> sim(person->GetSimObject());
    float position[3];
    sim->GetDefinitionKey(position);
    int32_t facing = sim->GetFacingNotch();
    // The footprint's bounding rectangle (floats at +0xc of the answer), kept as 16.16 words in the order x2, y2, x1, y1.
    const float *const bounds = static_cast<const float *>(sim->GetFootprintRects(position, &facing)) + 3;
    const int32_t rect[4] = {static_cast<int32_t>(bounds[2] * 65536.0f), static_cast<int32_t>(bounds[3] * 65536.0f),
                             static_cast<int32_t>(bounds[0] * 65536.0f), static_cast<int32_t>(bounds[1] * 65536.0f)};
    if (static_cast<uint16_t>(isTarget) != mFootprintIsTarget) {
        mFootprintIsTarget = isTarget;
        std::copy(rect, rect + 4, mFootprint);
        mFootprintCategory = sim->GetCategory();
        mFootprintFacing = static_cast<int16_t>(facing);
        return 1;
    }
    if (!person->IsHuman() && facing != mFootprintFacing) {
        // A pet's facing counts too.
        std::copy(rect, rect + 4, mFootprint);
        mFootprintCategory = sim->GetCategory();
        mFootprintFacing = static_cast<int16_t>(facing);
        return 1;
    }
    if (std::equal(rect, rect + 4, mFootprint)) {
        if (sim->GetCategory() == mFootprintCategory) return 0;
        mFootprintCategory = sim->GetCategory();
        return 1;
    }
    std::copy(rect, rect + 4, mFootprint);
    mFootprintCategory = sim->GetCategory();
    return 1;
}

// ---- portals ----

void cTSRoutingObjectAggregate::RunPortalTreeAhead(int32_t ahead, uint32_t result)
{
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid()); // unchecked
    WalkerRef walker;
    if (!owner->FindModelInterface(nTSSG::cILocomotable::kModelClassId, nTSSG::cILocomotable::kIid,
                                   walker.AsPPVoid()))
        return;
    cITSRoute *const route = cTSRoutingObjectAggregate::CurrentRoute();
    uint32_t segment = 0, segmentEnd = 0;
    if (!route || !route->GetSegmentState(&segment, &segmentEnd, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                                          nullptr, nullptr, nullptr))
        return;
    cTSRoutePortalPair pair{};
    if (route->GetPortalPairAtIndex(ahead + static_cast<int32_t>(segment), &pair))
        RunPortalTree(walker.Get(), &pair, true, result);
}

// The routing container's portal tree for crossing `pair` (entry and exit objects; the container is whichever of
// them is one): run now on the person's tree sim, or queued on the person's object. The answer is the tree call's.
bool cTSRoutingObjectAggregate::RunPortalTree(nTSSG::cILocomotable *walker, const cTSRoutePortalPair *pair,
                                              bool callNow, uint32_t result)
{
    ifaces::GscObjectTable *const table = TSGlobals()->GetObjectTable();
    cRZAutoRefCount<ifaces::cTSObject> entry(static_cast<ifaces::cTSObject *>(table->FindObject(pair->mEntry.mObjectId)));
    if (!entry || entry->TestFlags(kPortalBlockedFlag)) return false;
    cRZAutoRefCount<ifaces::cTSObject> exit(static_cast<ifaces::cTSObject *>(table->FindObject(pair->mExit.mObjectId)));
    // ORIGINAL-BUG (0x4662b0): the exit object's flags are never tested; the entry object's are tested again.
    if (!exit || entry->TestFlags(kPortalBlockedFlag)) return false;
    cRZAutoRefCount<ifaces::cTSObject> container(entry.Get());
    if (!container->IsRoutingContainer()) {
        container = exit;
        if (!container->IsRoutingContainer()) return false;
    }
    cRZAutoRefCount<ifaces::cITSPerson> person;
    QueryEdithObject(kPersonIid, person.AsPPVoid());
    if (person) {
        const uint16_t data = person->GetPersonData(kPortalPersonData, 1);
        if (data & kPortalPersonBit) person->SetPersonData(kPortalPersonData, data & ~kPortalPersonBit, 1);
    }
    const uint16_t tree = static_cast<uint16_t>(container->GetEntryTreeId(kPortalTreeEntry));
    if (tree == 0) return false;
    const uint16_t entryPortal = static_cast<uint16_t>(container->GetPortalIndex(
        static_cast<uint16_t>(pair->mEntry.mObjectId), static_cast<uint16_t>(pair->mEntry.mSlot)));
    const uint16_t exitPortal = static_cast<uint16_t>(container->GetPortalIndex(
        static_cast<uint16_t>(pair->mExit.mObjectId), static_cast<uint16_t>(pair->mExit.mSlot)));
    // The walk's phase: 0 without a walker, 2 once past a quarter of it, else 1.
    const uint16_t walkPhase = walker ? (walker->GetWalkEndPhase() >= 0.25f ? 2 : 1) : 0;
    uint16_t args[16] = {entryPortal,
                         exitPortal,
                         static_cast<uint16_t>(pair->mEntry.mLevel),
                         static_cast<uint16_t>(pair->mExit.mLevel),
                         static_cast<uint16_t>(pair->mEntry.mObjectId),
                         static_cast<uint16_t>(pair->mExit.mObjectId),
                         static_cast<uint16_t>(pair->mEntry.mSlot),
                         static_cast<uint16_t>(pair->mExit.mSlot),
                         walkPhase};
    // ORIGINAL-BUG (0x4662b0): guards `person` for GetPersonData above, then dereferences person->GetSimObject()
    // unconditionally below (routing aggregates running portal trees always belong to a Sim cTSPerson).
    if (!callNow) return person->GetSimObject()->QueueTreeCall(entry.Get(), args, tree, 0, kPortalCallFlags);
    ifaces::cTSObject *const sim = person->GetSimObject();
    ifaces::cTSTreeSim *const treeSim = person->GetSimObject()->GetTreeSim();
    const uint16_t simId = sim->GetObjectId();
    const uint16_t entryId = entry->GetObjectId();
    return treeSim->CallTree(entry->GetTreeOwner(), entryId, tree, simId, kPortalCallFlags, args, result, 0) != 0;
}

// ---- planning a step: the path and the facing it arrives with ----

namespace {

constexpr float kPi = 3.1415927f;
constexpr float kTwoPi = 6.2831855f;
constexpr float kFixed16 = 65536.0f;               // float to 16.16 fixed point
constexpr float kNoStartFacing = -999.0f;          // the route's start facing when the walk starts from rest
constexpr float kFacingTolerance = 0.3926991f;     // pi / 8: arriving this close to the end facing needs no turn
constexpr uint32_t kFacingAttribute = 1;           // cTSObject attribute: the object's facing notch
constexpr int32_t kNotchCount = 8;

// The obstacle layers TestPlanPath reports that name a blocking object (UNKNOWN: what layer 0 is; 0x4606f0 reads it).
constexpr uint32_t kObstacleLayerUnknown = 0;
constexpr uint32_t kObstacleLayerObject = 0x65;

// PlanStep's answers.
constexpr uint32_t kPlanFailed = 0;
constexpr uint32_t kPlanArrived = 1; // planned, and the walk needs no extra turn at the end
constexpr uint32_t kPlanWalk = 2;    // planned, a path to walk

bool IsZero(float value) { return nGZCompGeom::NearlyEqual(value, 0.0f); }

} // namespace

float *__cdecl cTSRoutingObjectAggregate::PathPointPosition(float *out, const nPathPlanner::cPathPoint *point)
{
    const int32_t fixed[2] = {static_cast<int32_t>(point->y * kFixed16), static_cast<int32_t>(point->x * kFixed16)};
    return simgeom::PositionToFloats(out, fixed, point->mLevel + 1);
}

bool __cdecl cTSRoutingObjectAggregate::PathHeadingAt(cIGZUnknown * /*owner*/, nPathPlanner::cIPath *path,
                                                      uint32_t index, float *outHeading)
{
    if (!path || index >= path->PointCount() || index < 1) return false;
    float at[3];
    PathPointPosition(at, path->PointAt(index));
    float dx, dy;
    do {
        --index;
        float before[3];
        PathPointPosition(before, path->PointAt(index));
        dx = at[0] - before[0];
        dy = at[1] - before[1];
    } while (IsZero(dx) && IsZero(dy) && index != 0);
    if (IsZero(dx) && IsZero(dy)) return false;
    *outHeading = static_cast<float>(std::atan2(static_cast<double>(-dx), static_cast<double>(dy)));
    return true;
}

bool cTSRoutingObjectAggregate::ArrivalFacing(cITSRoute *route, nPathPlanner::cIPath *path, uint32_t index,
                                              float *outFacing)
{
    if (!path || !route || path->PointCount() == 0 || index >= path->PointCount()) return false;
    float facing;
    if (index < path->PointCount() - 1) {
        // On the way: the point's own angle, turned to the walker's sense and brought into [0, 2pi].
        facing = kTwoPi - path->PointAt(index)->mAngle;
        while (facing > kTwoPi) facing -= kTwoPi;
        while (facing < 0.0f) facing += kTwoPi;
    } else {
        // The end: the goal's slot says how to face.
        // ORIGINAL-BUG (0x468ae0): selected goal, goal object, and routing slot are dereferenced unchecked.
        const int32_t slotIndex = route->GetSelectedGoal()->mSlotIndex;
        auto *const goal = As<ifaces::cTSObject>(route->GetGoalObject());
        auto *const slot = As<ifaces::cITSRoutingSlot>(route->GetRoutingSlot());
        int32_t notch;
        if (IsNamedRoutingSlot(slot)) {
            int32_t slotFacing = goal->GetSlotFacing(slot->GetSlotData(), static_cast<uint32_t>(slotIndex));
            notch = static_cast<uint16_t>(worldmath::FacingPtrToNotch(&slotFacing));
            notch += goal->GetAttribute(kFacingAttribute);
        } else if (route->GetSelectedGoal()->mSeatObjectId != 0) {
            notch = static_cast<uint16_t>(route->GetSelectedGoal()->mFacingNotch);
        } else if (slot->IsFacingAny()) {
            // Any facing: keep the heading the walk arrives with, else the walker's own.
            {
                cRZAutoRefCount<ifaces::cTSObject> owner;
                QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
                if (!PathHeadingAt(As<cIGZUnknown>(owner.Get()), path, index, &facing)) {
                    WalkerRef walker;
                    // ORIGINAL-BUG (0x468ae0): neither the owner nor the walker is checked before use.
                    owner->FindModelInterface(nTSSG::cILocomotable::kModelClassId, nTSSG::cILocomotable::kIid,
                                              walker.AsPPVoid());
                    facing = walker->GetWorldHeading();
                }
            }
            if (outFacing) *outFacing = facing;
            return true;
        } else if (!slot->IsFacingToward() && !slot->IsFacingAway()) {
            int32_t slotFacing = goal->GetSlotFacing(slot->GetSlotData(), static_cast<uint32_t>(slotIndex));
            notch = static_cast<uint16_t>(worldmath::FacingPtrToNotch(&slotFacing));
            notch += goal->GetAttribute(kFacingAttribute);
        } else {
            // Toward or away from the goal: the direction from the path's last point to the goal object (or, standing
            // on the goal and approachable from anywhere, the goal's own facing).
            float last[3];
            PathPointPosition(last, path->PointAt(path->PointCount() - 1));
            int32_t lastFixed[2];
            worldmath::FloatsToFixed16(lastFixed, last);
            float world[3];
            int32_t goalFixed[2];
            worldmath::FloatsToFixed16(goalFixed, goal->GetWorldPosition(world));
            float goalPosition[2];
            worldmath::Fixed16ToFloats(goalPosition, goalFixed);
            if (slot->AllowsAnyApproach() && nGZCompGeom::NearlyEqual(goalPosition[0], last[0]) &&
                nGZCompGeom::NearlyEqual(goalPosition[1], last[1])) {
                notch = static_cast<int16_t>(goal->GetAttribute(kFacingAttribute));
            } else {
                const SimFixedPoint from{lastFixed[0], lastFixed[1]};
                const SimFixedPoint to{goalFixed[0], goalFixed[1]};
                notch = from.Octant(&to);
            }
            if (slot->IsFacingToward()) notch = (notch + kNotchCount / 2) % kNotchCount;
        }
        facing = simgeom::NotchAngle(notch);
    }
    if (outFacing) *outFacing = facing;
    return true;
}

uint32_t cTSRoutingObjectAggregate::PlanStep(cTSRouteStep *step)
{
    cITSRoute *const route = step->mRoute.Get();
    if (!route) return kPlanFailed;
    if (!step->mTarget) {
        route->SetStatus(kRouteStatusFailed);
        return kPlanFailed;
    }
    cRZAutoRefCount<ifaces::cITSPerson> person;
    if (!QueryEdithObject(kPersonIid, person.AsPPVoid())) {
        route->SetStatus(kRouteStatusFailed);
        return kPlanFailed;
    }
    route->ClearPath();
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());

    // Every person on the lot: their positions in the route's object map, and their slot obstacles brought up to date
    // (the walking ones' taken away).
    {
        cRZAutoRefCount<ifaces::cTSObject> ownerAgain; // asked for again, not used
        QueryEdithObject(kOwnerObjectIid, ownerAgain.AsPPVoid());
        const uint16_t blockerId = route->GetBlockingObjectId();
        const std::vector<ifaces::cITSPerson *> &persons = PersonsWith(person->GetSimObject());
        for (auto it = persons.begin(); it != persons.end(); ++it) {
            ifaces::cITSPerson *const other = *it;
            // The original asks the person for its sim object afresh for each use.
            ifaces::cTSObject *const placed = other->GetSimObject();
            ifaces::cTSObject *const named = other->GetSimObject();
            const SimFixedPoint *const position = PositionOf(placed);
            const auto objectId = static_cast<int16_t>(named->GetObjectId());
            route->SetObjectMapEntry(objectId, position);
            ifaces::cTSObject *const otherSim = other->GetSimObject();
            if (otherSim == person->GetSimObject()) {
                if (HasSlotObstacle()) RemoveSlotObstacle();
                continue;
            }
            cRZAutoRefCount<cITSRoutingObjectAggregate> router;
            other->GetSimObject()->FindModelInterface(kClassId, cITSRoutingObjectAggregate::kIid, router.AsPPVoid());
            // ORIGINAL-BUG (0x4606f0): the other person's router is not checked (every person has one).
            if (!other->GetSimObject()->IsAvailable() || other->GetSimObject()->HasLinkedObject()) {
                if (router->HasSlotObstacle()) router->RemoveSlotObstacle();
                continue;
            }
            if (router->HasRoute() && other->GetSimObject()->GetObjectId() != blockerId) {
                WalkerRef walker;
                other->GetSimObject()->FindModelInterface(nTSSG::cILocomotable::kModelClassId,
                                                         nTSSG::cILocomotable::kIid, walker.AsPPVoid());
                if (walker && walker->IsWalking()) {
                    if (router->HasSlotObstacle()) router->RemoveSlotObstacle();
                    continue;
                }
            }
            const bool isTarget = step->mTarget.Get() == other->GetSimObject();
            if (!router->HasSlotObstacle()) {
                router->UpdateFootprint(isTarget);
                router->AddFootprintObstacles();
            } else if (router->UpdateFootprint(isTarget)) {
                router->RemoveSlotObstacle();
                router->AddFootprintObstacles();
            }
        }
    }

    // The walk's start: the speed and facing it already has, when the step keeps them.
    // ORIGINAL-BUG (0x4606f0): the walker is used here before the null check below.
    const float speed = step->mUseRouteFacing && step->mFirstRoute ? step->mFirstRoute->GetWalkBlendFromSpeed()
                        : step->mWalker->IsWalking()                ? step->mWalker->Speed4C()
                                                                    : 0.0f;
    if (!step->mWalker || speed == 0.0f || (!step->mUseWalkerFacing && !step->mUseRouteFacing)) {
        route->SetUnidentified40(kNoStartFacing);
        route->SetUnidentified44(0.0f);
    } else {
        route->SetUnidentified40(StepEndFacing(step));
        route->SetUnidentified44(speed);
    }

    uint32_t result;
    if (route->PlanPath(step->mTarget.Get())) {
        AfterRoutePopped();
        cIGZUnknown *const personUnknown = As<cIGZUnknown>(person.Get());
        if (route->IsPersonAtContainerGoal(personUnknown, true) || route->IsPersonAtSeatGoal(personUnknown, true)) {
            result = kPlanArrived;
        } else if (!route->IsPersonAtStandingGoal(personUnknown, false)) {
            result = kPlanWalk;
        } else {
            // Already standing at the goal: arrived, unless the facing at the end is too far off the step's.
            WalkerRef walker; // the original looks up the owner's walker here and never uses it
            // ORIGINAL-BUG (0x4606f0): the owner is not checked.
            owner->FindModelInterface(nTSSG::cILocomotable::kModelClassId, nTSSG::cILocomotable::kIid,
                                      walker.AsPPVoid());
            const float endFacing = StepEndFacing(step);
            float facing = 0.0f;
            if (!route->GetPath() || route->GetPath()->PointCount() < 2 ||
                !ArrivalFacing(route, route->GetPath(), route->GetPath()->PointCount() - 1, &facing)) {
                result = kPlanArrived;
            } else {
                float turn = facing - endFacing;
                while (turn <= -kPi) turn += kTwoPi;
                while (turn >= kPi) turn -= kTwoPi;
                if (std::fabs(turn) < kFacingTolerance) {
                    route->IsPersonAtStandingGoal(personUnknown, true); // commits standing goal
                    result = kPlanArrived;
                } else {
                    result = kPlanWalk;
                }
            }
        }
        if (result == kPlanWalk && route->GetPathPointCount() < 2) {
            route->SetStatus(kRouteStatusFailed);
            result = kPlanFailed;
        }
    } else {
        if (route->GetStatus() == kRouteStatusNone)
            route->SetStatus(route->GetGoalCount() < 1 ? kRouteStatusNoGoals : kRouteStatusBlocked);
        cIGZUnknown *routingSlot;
        if (route->GetStatus() == kRouteStatusBlocked && (routingSlot = route->GetRoutingSlot()) &&
            As<ifaces::cITSRoutingSlot>(routingSlot)->GetReportsFailure()) {
            // Blocked at a slot that may name its blocker: the first object in the way is kept on the route.
            nPathPlanner::cIPathObstacleInfo *info = nullptr;
            if (route->TestPlanPath(step->mTarget.Get(), &info) && info) {
                const uint32_t count = info->ObstacleCount();
                for (uint32_t i = 0; i < count; ++i) {
                    const uint32_t layer = info->FirstAt(i);
                    if (layer == kObstacleLayerObject || layer == kObstacleLayerUnknown) {
                        route->SetStatus(kRouteStatusObstructed);
                        route->SetBlockingObjectId(static_cast<uint16_t>(info->SecondAt(i)));
                        break;
                    }
                }
            }
            if (info) info->Release();
        }
        AfterRoutePopped();
        result = kPlanFailed;
    }
    return result;
}

// ---- the approach primitive (slot 33) ----

namespace {

constexpr uint32_t kObjectArgumentCount = 8; // the owner object's argument shorts (GetArgument / SetArgument)
// The approach primitive's operands: the side to approach from, the facing, the flags.
constexpr unsigned kApproachDirectionOperand = 6;
constexpr unsigned kApproachFacingOperand = 7;
constexpr unsigned kApproachFlagsOperand = 10;
constexpr int8_t kApproachFromAnySide = -2;
constexpr uint8_t kFaceAway = 0xfe;
constexpr uint8_t kFaceAny = 0xff;
constexpr uint8_t kFailsSilently = 0x02; // the slot's SetReportsFailure cleared
constexpr uint8_t kAllowUnevenGround = 0x04;
constexpr uint8_t kAllSides = 0x55;    // the four sides (even directions)
constexpr float kApproachDistance = 1.0f;
constexpr float kAllSidesDistance = 2.0f;

constexpr uint8_t DirectionBit(int32_t direction) { return static_cast<uint8_t>(1u << direction); }

} // namespace

bool __cdecl cTSRoutingObjectAggregate::MakeApproachSlot(bool reportsFailure, bool allowsUnevenGround,
                                                         bool anyApproach, uint8_t approachSides, float desiredDistance,
                                                         bool facingAway, bool facingAny, int8_t facing,
                                                         cIGZUnknown **out)
{
    cRZAutoRefCount<cIGZUnknown> slotRef;
    GZCOM()->GetClassObject(kRoutingSlotClassId, kRoutingSlotIid, slotRef.AsPPVoid());
    if (!slotRef) return false;
    auto *const slot = As<ifaces::cITSRoutingSlot>(slotRef.Get());
    slot->SetSlotParam(0, 1);
    slot->SetDistances(kApproachDistance, desiredDistance, kApproachDistance);
    slot->SetReportsFailure(reportsFailure);
    slot->SetAllowsUnevenGround(allowsUnevenGround);
    if (anyApproach) {
        slot->ClearApproachDirections();
    } else {
        for (int32_t direction = 0; direction < kNotchCount; ++direction)
            if (approachSides & DirectionBit(direction)) slot->AddApproachDirection(direction);
    }
    if (facingAway) slot->SetFacingAway();
    else if (facingAny) slot->SetFacingAny();
    else slot->SetFacing(facing);
    *out = slotRef.Get();
    (*out)->AddRef();
    return true;
}

uint32_t cTSRoutingObjectAggregate::RunSlotPrimitive(void *elem, cIGZUnknown *slot, uint32_t arg3, uint32_t arg4)
{
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    int16_t arguments[kObjectArgumentCount];
    if (owner)
        for (uint32_t i = 0; i < kObjectArgumentCount; ++i) arguments[i] = owner->GetArgument(i);
    const uint32_t result = RunRoutingStep(As<ifaces::cTSTreeStackElem>(elem), slot, static_cast<uint16_t>(arg3),
                                           static_cast<int16_t>(arg4));
    if (owner)
        for (uint32_t i = 0; i < kObjectArgumentCount; ++i)
            owner->SetArgument(i, static_cast<uint16_t>(arguments[i])); // the short, zero-extended
    return result;
}

// Slot 33: route the owner to the stack object, approaching from the operand's side (a side, the two sides around a
// corner, any side, or else all four sides from further off) and arriving with its facing. A resumed element goes
// straight back to the slot primitive; an unknown or unavailable object, or an unknown facing, fails.
uint32_t cTSRoutingObjectAggregate::RunApproachPrimitive(void *elemWord, const uint8_t *operands)
{
    auto *const elem = As<ifaces::cTSTreeStackElem>(elemWord);
    if (elem->GetResumeState() != 0) return RunSlotPrimitive(elemWord, nullptr, 0, 0);

    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    ifaces::GscObjectTable *const table = TSGlobals()->GetObjectTable();
    auto *const target =
        static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int16_t>(elem->GetStackObjectId())));
    if (!target || !target->IsAvailable()) return 0;

    const int8_t direction = static_cast<int8_t>(operands[kApproachDirectionOperand]);
    float distance = kApproachDistance;
    uint8_t sides = 0; // none for any side
    if (direction >= 0 && direction < kNotchCount) {
        // An even direction is a side; an odd one a corner, approached from the sides either side of it.
        sides = direction % 2 == 0 ? DirectionBit(direction)
                                   : DirectionBit(direction - 1) | DirectionBit((direction + 1) % kNotchCount);
    } else if (direction != kApproachFromAnySide) {
        sides = kAllSides;
        distance = kAllSidesDistance;
    }

    const uint8_t facing = operands[kApproachFacingOperand];
    if (facing >= kNotchCount && facing != kFaceAway && facing != kFaceAny) {
        // ORIGINAL-BUG (0x466dd0): owner is dereferenced unchecked; a primitive runs on its owner's tree.
        owner->DumpTreeStack(nullptr); // formatted, written nowhere
        return 0;
    }
    const uint8_t flags = operands[kApproachFlagsOperand];
    cRZAutoRefCount<cIGZUnknown> slot;
    // The answer is ignored, as in the original: without a slot the primitive runs with none.
    MakeApproachSlot((flags & kFailsSilently) == 0, (flags & kAllowUnevenGround) != 0,
                     direction == kApproachFromAnySide, sides, distance, facing == kFaceAway,
                     facing == kFaceAny, static_cast<int8_t>(facing), slot.AsOut());
    return RunSlotPrimitive(elemWord, slot.Get(), 0, 0);
}

// ---- the route's start and end trees, and the go-to-slot primitive (slot 32) ----

namespace {

// The owner's entry trees queued when a look-towards turn starts and ends (with the route followed, or none).
constexpr uint32_t kRouteStartTreeEntry = 0x25;
constexpr uint32_t kRouteEndTreeEntry = 0x26;
constexpr uint16_t kNoRouteStatus = 1;      // the end tree's status argument without a route
constexpr double kRoundHalf = 0.5;

// SimAntics errors (thrown as the short code).
constexpr short kErrorArgIndex = 0x08;      // a parameter index past the element's parameters
constexpr short kErrorNoRoutingSlot = 0x25; // the slot asked for does not exist (the route manager's debug string says which)
constexpr short kErrorLocalIndex = 0x33;    // a local index past the element's locals

// The go-to-slot primitive's operands (unaligned; the words at 0xd and 0xf run past the flags).
#pragma pack(push, 1)
struct GoToSlotOperands {
    uint8_t mUnused00[4];
    int16_t mSlotNumber; // +0x04: the number, or the parameter / local index holding it
    int16_t mSlotType;   // +0x06: GoToSlotType
    uint8_t mFlags;      // +0x08
    uint8_t mUnused09[4];
    uint16_t mSlotArg4;  // +0x0d: RunSlotPrimitive's last argument
    uint16_t mSlotArg3;  // +0x0f: its third, with kGoToPassArg3
};
#pragma pack(pop)

enum GoToSlotType : int16_t {
    kSlotFromParameter = 0, // the number is the element's parameter mSlotNumber
    kSlotLiteral = 1,       // the number is mSlotNumber (or the owner's argument 0, with kGoToNumberInArgument)
    kSlotGlobal = 2,        // mSlotNumber indexes the object module's shared slots
    kSlotFromLocal = 3,     // the number is the element's local mSlotNumber
};
constexpr uint8_t kGoToFailsSilently = 0x01;   // the slot's SetReportsFailure cleared (set without it)
constexpr uint8_t kGoToNumberInArgument = 0x02; // a literal slot's number is the owner's argument 0
constexpr uint8_t kGoToAllowUnevenGround = 0x08; // the slot's SetAllowsUnevenGround set
constexpr uint8_t kGoToPassArg3 = 0x10;        // mSlotArg3 handed on (else 0)

// The missing slot reported on the route manager's debug string, then thrown.
template <typename... Args>
[[noreturn]] void ThrowNoRoutingSlot(cITSRouteManager *routeManager, cRZString &text, const char *format, Args... args)
{
    text.Sprintf(format, args...);
    routeManager->SetDebugString(text.ToChar());
    throw kErrorNoRoutingSlot;
}

} // namespace

bool cTSRoutingObjectAggregate::QueueRouteStartTree(cITSRoute *route)
{
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    // ORIGINAL-BUG (0x4666b0): the owner is used unchecked here and below; a primitive runs on its owner's tree.
    const uint16_t tree = static_cast<uint16_t>(owner->GetEntryTreeId(kRouteStartTreeEntry));
    if (tree == 0) return false;
    // The goal object, its slot (RoutingSlotIndex), the selected goal's slot, the segment's target object and slot, the
    // path length left (rounded), whether the route starts through a type-3 portal.
    int16_t args[8] = {0, -1, 0, 0, -1, 0, 0, 0};
    if (route) {
        uint32_t segment, segmentEnd; // moves the route on; the segment bounds are not needed here
        route->AdvanceSegment(&segment, &segmentEnd, false);
        cIGZUnknown *const goal = route->GetGoalObject();
        const int16_t slotIndex = RoutingSlotIndex(route->GetRoutingSlot(), goal);
        int16_t targetObject = 0, targetSlot = -1;
        route->GetSegmentTarget(&targetObject, &targetSlot);
        // ORIGINAL-BUG (0x4666b0): the goal object and the selected goal are used unchecked.
        args[0] = static_cast<int16_t>(As<ifaces::cTSObject>(route->GetGoalObject())->GetObjectId());
        args[1] = slotIndex;
        args[2] = route->GetSelectedGoal()->mSlotIndex;
        args[3] = targetObject;
        args[4] = targetSlot;
        args[5] = static_cast<int16_t>(std::floor(route->GetRemainingPathLength() + kRoundHalf));
        args[6] = route->StartsWithPortalType3() ? 1 : 0;
    }
    return owner->QueueTreeCall(owner.Get(), args, tree, 0, kRouteTreeCallFlags);
}

bool cTSRoutingObjectAggregate::QueueRouteEndTree(cITSRoute *route)
{
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    // ORIGINAL-BUG (0x4665c0): the owner is used unchecked; a primitive runs on its owner's tree.
    const uint16_t tree = static_cast<uint16_t>(owner->GetEntryTreeId(kRouteEndTreeEntry));
    // The selected goal's seat object and the route's status (kNoRouteStatus without a route).
    uint16_t args[4] = {0, kNoRouteStatus, 0, 0};
    if (route) {
        args[1] = static_cast<uint16_t>(route->GetStatus());
        args[0] = route->HasSelectedGoal() ? static_cast<uint16_t>(route->GetSelectedGoal()->mSeatObjectId) : 0;
    }
    return tree != 0 && owner->QueueTreeCall(owner.Get(), args, tree, 0, kRouteTreeCallFlags);
}

// Slot 32 (opcode 0x2d): route the owner to a routing slot: one of the stack object's (its number from a parameter,
// a local or the operand), or one of the object module's shared ones (numbers from kSharedSlotBase, or a global
// index). The slot's two flags are set from the operands before the slot primitive runs it. A resumed element goes
// straight back to the slot primitive; an unknown or unavailable stack object fails; a missing slot throws.
uint32_t cTSRoutingObjectAggregate::RunGoToSlotPrimitive(void *elemWord, const uint8_t *operandBytes)
{
    GoToSlotOperands op;
    std::memcpy(&op, operandBytes, sizeof op);
    ifaces::GscObjectTable *const table = TSGlobals()->GetObjectTable();
    auto *const elem = As<ifaces::cTSTreeStackElem>(elemWord);
    cIGZUnknown *slot = nullptr; // none for a resumed element
    if (elem->GetResumeState() == 0) {
        cRZAutoRefCount<ifaces::cTSObject> owner;
        QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
        auto *const object =
            static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int16_t>(elem->GetStackObjectId())));
        if (!object || !object->IsAvailable()) return 0;

        // The object's own slot `number`, or a shared one (from kSharedSlotBase); `format` reports it missing.
        bool shared = false;
        int32_t sharedIndex = 0;
        auto objectSlot = [&](int32_t number, const char *format) {
            if (number >= kSharedSlotBase) {
                shared = true;
                sharedIndex = number - kSharedSlotBase;
                return;
            }
            if (number < 0 || number >= static_cast<int32_t>(object->GetRoutingSlotCount())) {
                cITSRouteManager *const routeManager = CachedRouteManager();
                cRZString text;
                ThrowNoRoutingSlot(routeManager, text, format, number,
                                   static_cast<int32_t>(object->GetRoutingSlotCount()));
            }
            slot = static_cast<cIGZUnknown *>(object->GetRoutingSlot(static_cast<uint32_t>(number)));
        };
        switch (op.mSlotType) {
        case kSlotFromParameter:
            // ORIGINAL-BUG (0x466ff0): the index is checked against the parameter count only when negative, where it
            // can never be past it: the error never fires and a negative index is read.
            if (op.mSlotNumber < 0 && op.mSlotNumber >= elem->GetArgCount()) throw kErrorArgIndex;
            objectSlot(static_cast<int16_t>(elem->GetArg(op.mSlotNumber)), " (param slotNum=%d numSlots=%d) Ref1");
            break;
        case kSlotFromLocal:
            // ORIGINAL-BUG (0x466ff0): as for a parameter, the error never fires.
            if (op.mSlotNumber < 0 && op.mSlotNumber >= elem->GetLocalCount()) throw kErrorLocalIndex;
            objectSlot(static_cast<int16_t>(elem->GetLocal(op.mSlotNumber)), " (param slotNum=%d numSlots=%d) Ref6");
            break;
        case kSlotLiteral:
            // ORIGINAL-BUG (0x466ff0): the owner is used unchecked; a primitive runs on its owner's tree.
            if (op.mFlags & kGoToNumberInArgument)
                objectSlot(owner->GetArgument(0), " (tmp slotNum=%d numSlots=%d) Ref2");
            else
                objectSlot(op.mSlotNumber, " (literal slotNum=%d numSlots=%d) Ref3");
            break;
        case kSlotGlobal:
            shared = true;
            sharedIndex = op.mSlotNumber;
            break;
        default: {
            cITSRouteManager *const routeManager = CachedRouteManager();
            cRZString text;
            ThrowNoRoutingSlot(routeManager, text, " (unrecognized slot type %d) Ref4", static_cast<int32_t>(op.mSlotType));
        }
        }
        if (shared) {
            // ORIGINAL-BUG (0x466ff0): the owner is used unchecked.
            const std::vector<void *> &slots = SharedRoutingSlots(ObjectModuleOf(owner.Get()));
            if (sharedIndex < 0 || static_cast<uint32_t>(sharedIndex) >= slots.size()) {
                cITSRouteManager *const routeManager = CachedRouteManager();
                cRZString text;
                ThrowNoRoutingSlot(routeManager, text, " (global slotNum=%d numSlots=%d) Ref6", sharedIndex,
                                   static_cast<int32_t>(slots.size()));
            }
            slot = static_cast<cIGZUnknown *>(slots[sharedIndex]);
        }
        auto *const routingSlot = As<ifaces::cITSRoutingSlot>(slot);
        routingSlot->SetReportsFailure((op.mFlags & kGoToFailsSilently) == 0);
        routingSlot->SetAllowsUnevenGround((op.mFlags & kGoToAllowUnevenGround) != 0);
    }
    const uint32_t arg3 = (op.mFlags & kGoToPassArg3) ? op.mSlotArg3 : 0;
    return RunSlotPrimitive(elemWord, slot, arg3, op.mSlotArg4);
}

// ---- the slot obstacles around a person's footprint (slot 18) ----

namespace {

constexpr float kFootprintUnit = 1.0f / 65536.0f; // the footprint is kept in 16.16 fixed point
constexpr float kFacingNotchAngle = 0.7853982f;    // one facing notch, a quarter of pi
// Three nested rings, cheapest outermost; the outer ring is left out while the person is a route's target.
constexpr float kOuterRingCost = 5.0f;
constexpr float kMiddleRingCost = 7.5f;
constexpr float kInnerRingCost = 10.0f;
constexpr float kOuterRingRadius = 0.375f;
constexpr float kPersonMiddleRadius = 0.1875f;
constexpr float kPersonInnerRadius = 0.0625f;
constexpr int32_t kObstacleTier = 1;

// A pet's rings sit on points ahead of and behind its position along its facing; how far, and how wide the two
// inner rings are, goes by body size. A large dog has one more inner ring, behind its middle.
struct PetRings {
    float ahead, behind;
    float middleRadius, innerRadius;
};
constexpr PetRings kLargePetRings = {0.09375f, 0.5f, 0.25f, 0.125f};
constexpr PetRings kSmallPetRings = {0.0625f, 0.25f, 0.1875f, 0.09375f};
constexpr float kLargePetMiddle = 0.125f;

enum PetBodyKind : uint32_t { kLargePet = 2, kSmallPet = 4, kMediumPet = 8 };

// One ring: the box (minX, minY)-(maxX, maxY) grown by radius, then moved by (dx, dy).
void AddObstacleRing(cITSRouteManager *routes, ifaces::cTSObject *owner, float minX, float minY, float maxX,
                     float maxY, float radius, float dx, float dy, float cost)
{
    const int32_t level = owner->GetCategory() - 1;
    const int16_t id = static_cast<int16_t>(owner->GetObjectId());
    routes->AddSlotObstacle(id, minX - radius + dx, minY - radius + dy, maxX + radius + dx, maxY + radius + dy, level,
                            cost, kObstacleTier);
}

} // namespace

void cTSRoutingObjectAggregate::AddFootprintObstacles()
{
    cITSRouteManager *const routes = CachedRouteManager(); // not checked
    // ORIGINAL-BUG (0x45c630): the owner and its person are used unchecked; only a person's router is asked.
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    cRZAutoRefCount<ifaces::cITSPerson> person;
    QueryEdithObject(kPersonIid, person.AsPPVoid());
    float position[3];
    owner->GetDefinitionKey(position);
    const float facing = static_cast<float>(mFootprintFacing) * kFacingNotchAngle;
    const uint32_t bodyKind = person->BodyKind();

    if (person->IsHuman()) {
        // A person's rings grow its footprint rectangle (kept as x2, y2, x1, y1).
        const float x2 = static_cast<float>(mFootprint[0]) * kFootprintUnit;
        const float y2 = static_cast<float>(mFootprint[1]) * kFootprintUnit;
        const float x1 = static_cast<float>(mFootprint[2]) * kFootprintUnit;
        const float y1 = static_cast<float>(mFootprint[3]) * kFootprintUnit;
        if (!mFootprintIsTarget)
            AddObstacleRing(routes, owner.Get(), y1, x1, y2, x2, kOuterRingRadius, 0.0f, 0.0f, kOuterRingCost);
        AddObstacleRing(routes, owner.Get(), y1, x1, y2, x2, kPersonMiddleRadius, 0.0f, 0.0f,
                        kMiddleRingCost);
        AddObstacleRing(routes, owner.Get(), y1, x1, y2, x2, kPersonInnerRadius, 0.0f, 0.0f, kInnerRingCost);
        return;
    }

    const PetRings *rings;
    if (bodyKind == kLargePet) rings = &kLargePetRings;
    else if (bodyKind == kSmallPet || bodyKind == kMediumPet) rings = &kSmallPetRings;
    else return;

    const float c = static_cast<float>(std::cos(static_cast<double>(facing)));
    const float s = static_cast<float>(std::sin(static_cast<double>(facing)));
    // The route manager takes coordinates in the footprint's order: the position's second first.
    const float x = position[1], y = position[0];
    const float aheadX = c * rings->ahead, aheadY = s * -rings->ahead;
    const float behindX = c * -rings->behind, behindY = s * rings->behind;
    auto ring = [&](float radius, float dx, float dy, float cost) {
        AddObstacleRing(routes, owner.Get(), x, y, x, y, radius, dx, dy, cost);
    };
    if (!mFootprintIsTarget) {
        ring(kOuterRingRadius, aheadX, aheadY, kOuterRingCost);
        ring(kOuterRingRadius, behindX, behindY, kOuterRingCost);
    }
    ring(rings->middleRadius, aheadX, aheadY, kMiddleRingCost);
    ring(rings->middleRadius, behindX, behindY, kMiddleRingCost);
    ring(rings->innerRadius, aheadX, aheadY, kInnerRingCost);
    ring(rings->innerRadius, behindX, behindY, kInnerRingCost);
    if (bodyKind == kLargePet)
        ring(rings->innerRadius, c * -kLargePetMiddle, s * kLargePetMiddle, kInnerRingCost);
}

// ---- the turn primitive (slot 34, "Router::TryTurnTowards") ----

namespace {

constexpr short kErrorBadTurnMode = 0x27;  // the operand's turn mode is past kTurnAwayFromSlot
constexpr short kErrorNoTurnSlot = 0x1b;   // the slot index is past the object's slots of that kind
constexpr uint32_t kWalkStyleAttribute = 0x11; // cTSObject attribute: the walk style the walker turns in

// The turn primitive's operands (unaligned).
#pragma pack(push, 1)
struct TurnOperands {
    uint8_t mUnused00[4];
    int16_t mMode;      // +0x04: TurnMode
    uint8_t mScope;     // +0x06: the object operand's scope (ReadOperand)
    uint16_t mObjectId; // +0x07: ... and its id
    uint8_t mSlot;      // +0x09: the slot faced, for the slot modes
    uint8_t mUnused0A[4];
    uint8_t mFlags;     // +0x0e: bit 0 handed to the walker's FollowOneStep
};
#pragma pack(pop)

enum TurnMode : int16_t {
    kTurnStop = 0,                  // ends the turn (no animation)
    kTurnToCamera = 1,              // to face the camera (the scene manager's viewer)
    kTurnToStackObject = 2,         // to face the stack object
    kTurnAwayFromStackObject = 3,   // ... its back to it
    kTurnToNotch = 4,               // 4..0xb: to face the notch mode - kTurnToNotch
    kTurnRelative = 0xc,            // 0xc..0x12: by kRelativeTurn[mode - kTurnRelative] from the current heading
    kTurnToTargetSlot = 0x13,       // to face a slot of the operand object: its target slot
    kTurnToRoutingSlot = 0x14,      // ... its routing slot
    kTurnToContainmentSlot = 0x15,  // ... its containment slot
    kTurnAwayFromTargetSlot = 0x16, // 0x16..0x18: as 0x13..0x15, its back to the slot
    kTurnAwayFromRoutingSlot = 0x17,
    kTurnAwayFromContainmentSlot = 0x18,
    kTurnToArgumentNotch = 0x19,    // to face the notch in the owner's argument 0
    kTurnByArgumentNotches = 0x1a,  // by that many notches from the owner's facing
};

// The relative turns, kTurnRelative on: an eighth, a quarter and three eighths each way, then a half.
constexpr float kRelativeTurn[] = {kPi / 4.0f, kPi / 2.0f, 3.0f * kPi / 4.0f, -kPi / 4.0f, -kPi / 2.0f, -3.0f * kPi / 4.0f,
                                   kPi};

// The turn's steps, kept in mRouteMode between runs.
enum TurnState : int16_t {
    kTurnIdle = 0,
    kTurnStart = 1,         // the angle to turn by is measured; the route-start tree is queued for a turn worth making
    kTurnStartTree = 2,     // the route-start tree has run
    kTurnBegin = 3,         // the walker is set to turn
    kTurnTurning = 4,       // the walker turns, a step a run
    kTurnTurned = 5,        // the route-end tree is queued
    kTurnDone = 6,          // the turn succeeded
    kTurnEndAndFail = 7,    // the route-end tree is queued, then the turn fails
    kTurnFailed = 8,
};

// The heading (atan2(-dx, dy), as the walker's GetWorldHeading measures it) of the direction (dx, dy).
float HeadingOf(float dx, float dy)
{
    return static_cast<float>(std::atan2(static_cast<double>(-dx), static_cast<double>(dy)));
}

} // namespace

uint32_t cTSRoutingObjectAggregate::RunTurnTowardsPrimitive(void *elemWord, const uint8_t *operandBytes)
{
    TurnOperands op;
    std::memcpy(&op, operandBytes, sizeof op);
    cRZAutoRefCount<ifaces::cTSObject> owner;
    QueryEdithObject(kOwnerObjectIid, owner.AsPPVoid());
    cRZAutoRefCount<ifaces::cITSPerson> person;
    QueryEdithObject(kPersonIid, person.AsPPVoid());
    ifaces::GscObjectTable *const table = TSGlobals()->GetObjectTable();
    auto *const elem = As<ifaces::cTSTreeStackElem>(elemWord);
    // ORIGINAL-BUG (0x467430): the owner and its walker are used unchecked; a primitive runs on its owner's tree, and a
    // turning object walks.
    WalkerRef walker;
    owner->FindModelInterface(nTSSG::cILocomotable::kModelClassId, nTSSG::cILocomotable::kIid, walker.AsPPVoid());
    const int16_t mode = op.mMode;
    const uint32_t stepFlag = op.mFlags & 1;

    // A fresh element starts the turn; for the notch modes it keeps the notch faced in its resume state (plus one).
    bool fresh = false;
    if (elem->GetResumeState() == 0) {
        mTurnTargetId = 0;
        mRouteFlag = false;
        fresh = true;
        uint16_t notch = owner->GetAttribute(kFacingAttribute);
        if (mode == kTurnToArgumentNotch)
            notch = static_cast<uint16_t>(owner->GetArgument(0) & 7);
        else if (mode == kTurnByArgumentNotches)
            notch = static_cast<uint16_t>((owner->GetArgument(0) + notch) & 7);
        elem->SetResumeState(static_cast<int16_t>(notch) + 1);
        mTurnSpeed = 0.0f;
        mRouteMode = kTurnStart;
    }
    if (mRouteMode < kTurnStart) {
        mRouteMode = kTurnStart;
        mTurnSpeed = 0.0f;
    }
    if (mode == kTurnStop) {
        mRouteMode = kTurnIdle;
        return 1;
    }
    const uint32_t failResult = (mode >= kTurnToCamera && mode <= kTurnAwayFromStackObject) ? 0 : 1;
    if (static_cast<uint16_t>(mode - 1) > kTurnByArgumentNotches - 1) throw kErrorBadTurnMode;

    // The object faced gone (or the target flagged gone): the turn fails, through the route-end tree once begun.
    auto lostTarget = [&] {
        if (fresh || mRouteMode <= kTurnStart)
            mRouteMode = kTurnFailed;
        else if (mRouteMode == kTurnStartTree)
            mRouteMode = owner->GetTreeSim()->ReturnedTrue() ? kTurnEndAndFail : kTurnFailed;
        else
            mRouteMode = kTurnEndAndFail;
    };
    auto stackObject = [&] {
        return static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int16_t>(elem->GetStackObjectId())));
    };
    auto operandObject = [&] {
        const uint16_t id = owner->GetTreeSim()->ReadOperand(op.mScope, op.mObjectId, nullptr, nullptr, nullptr, 0, 0);
        return cRZAutoRefCount<ifaces::cTSObject>(static_cast<ifaces::cTSObject *>(table->FindObject(static_cast<int16_t>(id))));
    };

    // The heading wanted and the walker's heading, measured while the turn is still to begin.
    float target = 0.0f, heading = 0.0f;
    const bool measuring = mRouteMode <= kTurnBegin;
    switch (mode) {
    case kTurnToCamera:
        if (measuring) {
            auto *const scenes = static_cast<nTSSG::cISceneManager *>(
                static_cast<ifaces::cITSSGSystem *>(nTSSG::GetCachedStateService())->GetSceneManager());
            const nGZSceneGraph::cRigidTransform camera = scenes->GetViewer()->GetWorldTransform();
            const nGZSceneGraph::cRigidTransform self = walker->GetWorldTransform();
            target = HeadingOf(camera.Translation()[0] - self.Translation()[0],
                               camera.Translation()[1] - self.Translation()[1]);
            heading = walker->GetWorldHeading();
        }
        break;
    case kTurnToStackObject:
    case kTurnAwayFromStackObject:
        if (measuring) {
            ifaces::cTSObject *const object = stackObject();
            if (object && object->IsAvailable() && !mRouteFlag) {
                if (mTurnTargetId == 0) mTurnTargetId = static_cast<int16_t>(object->GetObjectId());
                const auto *const ownerFixed = static_cast<const int32_t *>(owner->GetFixedPosition());
                int32_t from[2] = {ownerFixed[0], ownerFixed[1]};
                float world[3];
                int32_t to[2];
                worldmath::FloatsToFixed16(to, object->GetWorldPosition(world));
                const int16_t level = owner->GetCategory();
                if (mode == kTurnAwayFromStackObject) { // the point mirrored through the owner
                    to[0] = static_cast<int32_t>(2u * static_cast<uint32_t>(from[0]) - static_cast<uint32_t>(to[0]));
                    to[1] = static_cast<int32_t>(2u * static_cast<uint32_t>(from[1]) - static_cast<uint32_t>(to[1]));
                }
                float a[3], b[3];
                simgeom::PositionToFloats(a, from, level);
                simgeom::PositionToFloats(b, to, level);
                target = HeadingOf(b[0] - a[0], b[1] - a[1]);
                heading = walker->GetWorldHeading();
            } else {
                lostTarget();
            }
        } else if (mRouteMode == kTurnDone) {
            if (mRouteFlag) {
                mRouteMode = kTurnFailed;
            } else {
                ifaces::cTSObject *const object = stackObject();
                if (!object || !object->IsAvailable()) mRouteMode = kTurnFailed;
            }
        }
        break;
    case kTurnToTargetSlot:
    case kTurnToRoutingSlot:
    case kTurnToContainmentSlot:
    case kTurnAwayFromTargetSlot:
    case kTurnAwayFromRoutingSlot:
    case kTurnAwayFromContainmentSlot:
        if (measuring) {
            const cRZAutoRefCount<ifaces::cTSObject> object = operandObject();
            if (object && object->IsAvailable() && !mRouteFlag) {
                if (mTurnTargetId == 0) mTurnTargetId = static_cast<int16_t>(object->GetObjectId());
                const int32_t index = op.mSlot;
                // The original's bounds check reads the count twice; the second read decides nothing.
                auto checkIndex = [&](auto count) {
                    if (index >= static_cast<int32_t>(count()) && index >= static_cast<int32_t>(count()))
                        throw kErrorNoTurnSlot;
                };
                float offset[3] = {0.0f, 0.0f, 0.0f};
                float slot[3];
                const float *found;
                if (mode == kTurnToTargetSlot || mode == kTurnAwayFromTargetSlot) {
                    checkIndex([&] { return object->GetModelSlotCount(); });
                    found = object->GetTargetSlotOffset(slot, index);
                } else if (mode == kTurnToRoutingSlot || mode == kTurnAwayFromRoutingSlot) {
                    checkIndex([&] { return object->GetRoutingSlotCount(); });
                    found = object->GetRoutingSlotOffset(slot, index, 0);
                } else {
                    checkIndex([&] { return object->GetSlotCount(); });
                    found = object->GetSlotOffset(slot, index);
                }
                std::memcpy(offset, found, sizeof offset);
                // The slot's offset turned with the object's facing, from the object's position, against the owner's.
                float facing[4];
                simgeom::NotchQuaternion(facing, object->GetAttribute(kFacingAttribute));
                simgeom::RotateByQuaternion(offset, facing);
                float objectPos[3], ownerPos[3];
                object->GetWorldPosition(objectPos);
                owner->GetDefinitionKey(ownerPos);
                const float dx = (offset[0] + objectPos[0]) - ownerPos[0];
                const float dy = (offset[1] + objectPos[1]) - ownerPos[1];
                heading = walker->GetWorldHeading();
                target = HeadingOf(dx, dy);
                if (mode >= kTurnAwayFromTargetSlot) target += kPi;
            } else {
                lostTarget();
            }
        } else if (mRouteMode == kTurnDone) {
            if (mRouteFlag) {
                mRouteMode = kTurnFailed;
            } else {
                const cRZAutoRefCount<ifaces::cTSObject> object = operandObject();
                if (!object || !object->IsAvailable()) mRouteMode = kTurnFailed;
            }
        }
        break;
    case kTurnToArgumentNotch:
    case kTurnByArgumentNotches:
        if (measuring) {
            const uint16_t notch = static_cast<uint16_t>(elem->GetResumeState() - 1);
            heading = walker->GetWorldHeading();
            target = simgeom::NotchAngle(notch);
        }
        break;
    default:
        if (!measuring) break;
        if (mode < kTurnRelative) { // the notch modes
            target = simgeom::NotchAngle(mode - kTurnToNotch);
            heading = walker->GetWorldHeading();
        } else {
            heading = walker->GetWorldHeading();
            target = heading + kRelativeTurn[mode - kTurnRelative];
        }
        break;
    }

    // The turn's steps, each falling into the next.
    if (mRouteMode == kTurnStart) {
        float turn = target - heading;
        while (turn <= -kPi) turn += kTwoPi;
        while (turn >= kPi) turn -= kTwoPi;
        if (std::fabs(turn) <= kFacingTolerance) {
            mRouteMode = kTurnDone;
        } else if (QueueRouteStartTree(nullptr)) {
            mRouteMode = kTurnStartTree;
            return kPrimitiveTreeQueued;
        } else {
            // ORIGINAL-BUG (0x467430): the person is used unchecked; only people turn through this primitive.
            mRouteMode = person->RequiresMinimumScore() != 0 ? kTurnFailed : kTurnBegin;
        }
    }
    if (mRouteMode == kTurnStartTree) mRouteMode = owner->GetTreeSim()->ReturnedTrue() ? kTurnBegin : kTurnFailed;
    if (mRouteMode == kTurnBegin) {
        const uint16_t pose = owner->GetAttribute(kWalkStyleAttribute);
        if (mTurnSpeed == 0.0f) {
            walker->BeginFollow(pose, elem->GetStackObjectId(), BehaviorGuid(elem), heading, nullptr, nullptr, 0, 0, target,
                                0.0f, -1.0f, 0, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0, 0);
        } else { // carried on at the speed it had, from now
            auto *const clock = static_cast<nTSSG::cICustomAnimTimer2 *>(
                static_cast<ifaces::cITSSGSystem *>(nTSSG::GetCachedStateService())->GetAnimTimer());
            // As BehaviorGuid, split: the original finds the behavior before reading the clock, its guid after.
            auto *const behavior = As<ifaces::cTSBehavior>(elem->GetOwner());
            walker->BeginFollow(pose, elem->GetStackObjectId(), behavior->GetOwner(), heading, nullptr, nullptr, 0, 0,
                                target, 0.0f, 1.0f, static_cast<uint32_t>(clock->GetTicks()), mTurnSpeed, 1.0f, -1.0f,
                                0.0f, 0.0f, 0, 0);
        }
        mRouteMode = kTurnTurning;
    }
    if (mRouteMode == kTurnTurning) {
        const int32_t step = walker->FollowOneStep(0, stepFlag);
        mTurnSpeed = walker->Speed();
        if (step == 2) return kPrimitiveRunAgain;
        if (step == 0) {
            mRouteMode = kTurnEndAndFail;
        } else {
            if (!walker->Advance(kAdvanceFinish, "Router::TryTurnTowards", 0)) return kPrimitiveRunAgain;
            mRouteMode = kTurnTurned;
        }
    }
    if (mRouteMode == kTurnTurned) {
        mRouteMode = kTurnDone;
        if (QueueRouteEndTree(nullptr)) return kPrimitiveTreeQueued;
    }
    if (mRouteMode == kTurnDone) {
        mRouteMode = kTurnIdle;
        return 1;
    }
    if (mRouteMode == kTurnEndAndFail) {
        mRouteMode = kTurnFailed;
        if (QueueRouteEndTree(nullptr)) return kPrimitiveTreeQueued;
    }
    mRouteMode = kTurnIdle;
    return failResult;
}
