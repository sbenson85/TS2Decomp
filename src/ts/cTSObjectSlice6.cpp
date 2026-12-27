// A cTSObject's teardown and save (Detach, SaveToFileRef), its queue of timed visual effects (slots 281-283), the
// phase-change model notice (slot 296), taking its obstacle out of routing (slot 331) and its companion object (slots
// 353 / 355). Field map and conventions: src/ts/cTSObject.h. Calls on the object itself go through its vtable, as the
// original's do, except UnplaceFootprintRects' call of RemoveRouteObstacles, which the original makes directly.
#include "ts/cTSObject.h"

#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cEdithObject.h"
#include "ts/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cObject.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSEffectsExtension.h"
#include "ts/cTSEffectsManager.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectHeld.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSRelationshipTable.h"
#include "ts/cTSRouteManager.h"
#include "ts/cTSStringSet.h"

#include <cstdint>

using tsobject_held::HeldRef;
using tsobject_held::HeldVirtualBase;

namespace {

// Object kinds (ObjectKind, slot 98). RemoveRouteObstacles (0x5aead0) removes portals for a door only;
// CreateCompanionObject (0x5aab80) skips modular stairs and their portals; SetPhaseState (0x53e7a0) shows and hides the
// model of floor tiles and rugs.
constexpr int32_t kDoorKind = 8;
constexpr int32_t kModularStairsKind = 0xb;
constexpr int32_t kModularStairsPortalKind = 0xc;
constexpr int32_t kTilesKind = 0x13;
constexpr int32_t kEffectStartFlagKind = 2;  // a queued effect of this kind is started with StartEffect(true), others false

constexpr uint32_t kMultiTileTrackerIid = 0x5a6216f6;
constexpr uint32_t kSceneObjectClassId = 0xfa1c39f7;
constexpr uint32_t kAttributePhaseOwner = 0x3b;      // the main object's attribute SetPhaseState asks for
constexpr uint16_t kPhaseOwnerValue = 0x9c;          // ... and the value that makes a part post the phase message
constexpr uint32_t kPhaseShownMessage = 0xcf6fb24c;  // SetPhaseState(nonzero) for a kind-0x13 object
constexpr uint32_t kPhaseHiddenMessage = 0xaf6129b0; // SetPhaseState(0) for a kind-0x13 object
constexpr uint32_t kPartPhaseMessage = 0x118853d5;   // SetPhaseState for a part whose main object has 0x3b = 0x9c

constexpr uint32_t kCompanionDefinition = 0xec987278; // the object definition a companion object is made from
constexpr uint32_t kDataCompanionLow = 0x50;          // data word: the companion's id (in the object), 0 (in the companion)
constexpr uint32_t kDataCompanionHigh = 0x51;         // data word: 0 (in the object), the object's id (in the companion)
constexpr size_t kDataPlacementWord = 1;              // data word 1, which the companion's attribute 1 must match
constexpr uint32_t kAttributePlacement = 1;
constexpr size_t kDataCompanionFlags = 8;             // data word 8: bit 0 set while the object wants a companion
constexpr uint32_t kStateNoCompanion = 1u << 6;       // mStateFlags bit 6: the companion goes away

// The data tables' saved resource: type, (file ref's group), (object id), and the tables' interface id as the resource.
constexpr uint32_t kDataTablesResourceType = 0x3053cf74;

// Clears a counted field first, then drops the reference it held.
template <typename T> void DropRef(T *&field)
{
    if (T *const old = field) {
        field = nullptr;
        old->Release();
    }
}

int32_t SimulationTicks(cITSGlobals *context)
{
    // No null check on the simulator (0x52d400 and 0x52ee30 call through GetSimulator's answer unchecked).
    return As<ifaces::cTSSimulator>(context->GetSimulator())->GetSimulationTicks();
}

} // namespace

void cTSObject::Detach()
{
    auto *const self = As<ifaces::cTSObject>(this);
    As<ifaces::cEdithObject>(static_cast<cEdithObject *>(this))->DetachComponents();
    self->OnDetach();
    DropRef(mStringSet);
    mObjectArrays.clear();
    mObjectArrayCursors.clear();
    DropRef(mInventoryCursor);
    if (mAttachment) {
        mAttachment->Clear(false);
        DropRef(mAttachment);
    }
    DropRef(mDefinition);
    DropRef(mUnidentified23C);
    // A selector only gives back its load reference while the object definitions are still there to take it.
    if (mContext && mSelector && mContext->GetObjectDefTable()) mSelector->ReleaseLoadRef();
    DropRef(mSelector);
    DropRef(mInteractionTable);
    DropRef(mDataTables);
    mSlots.Clear();
    mRoutingSlots.Clear();
    mModelSlots.Clear();
    mMaterialOverrides.clear();
    mNamedEntries.clear();
    mNamedPairs.clear();
    cEdithObject::Detach();
}

bool cTSObject::SaveToFileRef(cITSObjectFileRef *fileRef)
{
    auto *const persist =
        static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    persist->WriteResourceToFileRef(this, fileRef, mObjectId);
    const cGZPersistResourceKey key = {kDataTablesResourceType, fileRef->GetGroup(),
                                       static_cast<uint32_t>(static_cast<int16_t>(mObjectId)), kIidTSObject};
    if (mDataTables && !mDataTables->IsEmpty()) {
        // Unchanged tables are already saved as they are.
        if (mDataTables->IsDirty()) {
            mDataTables->SetKey(key);
            persist->SaveResource(mDataTables, nullptr);
            mDataTables->SetDirty(0);
        }
    } else {
        persist->DeleteResource(&key);
    }
    As<ifaces::cEdithObject>(static_cast<cEdithObject *>(this))->SaveToFileRef(fileRef);
    return true;
}

void cTSObject::QueueTimedEffect(int32_t kind, cITSVisualEffect *effect, int32_t priority, int32_t duration,
                                 nGZSceneGraph::cITSEffectsExtension *manager)
{
    if (!effect) return;
    const int32_t endTime = SimulationTicks(mContext.Get()) + duration;
    int32_t queuedPriority = priority;
    if (mEffects.empty()) {
        // The first effect queued plays at once.
        effect->StartEffect(kind == kEffectStartFlagKind);
        queuedPriority = TSObjectEffect::kPlaying;
    }
    // mUnused: the original leaves whatever its stack held; nothing reads it, so 0 here.
    mEffects.push(TSObjectEffect{kind, effect, queuedPriority, endTime, 0, manager});
}

void cTSObject::ClearEffectQueue()
{
    while (!mEffects.empty()) mEffects.pop();
}

void cTSObject::UpdateEffectQueue()
{
    if (mEffects.empty() || mEffects.top().mEffect->IsEffectRunning()) return;
    mEffects.top().mManager->RemoveByInstance(mEffects.top().mEffect);
    mEffects.pop();
    while (!mEffects.empty()) {
        const TSObjectEffect &next = mEffects.top();
        if (SimulationTicks(mContext.Get()) <= next.mEndTime) {
            next.mEffect->StartEffect(next.mKind == kEffectStartFlagKind);
            // Re-queued as playing; mUnused again 0 where the original leaves its stack's word.
            const TSObjectEffect playing{next.mKind, next.mEffect, TSObjectEffect::kPlaying, next.mEndTime, 0,
                                         next.mManager};
            mEffects.pop();
            mEffects.push(playing);
            return;
        }
        next.mManager->RemoveByInstance(next.mEffect);
        mEffects.pop();
    }
}

void cTSObject::SetPhaseState(uint32_t state)
{
    auto *const self = As<ifaces::cTSObject>(this);
    const bool shown = static_cast<uint8_t>(state) != 0;
    bool partOfPhaseOwner = false;
    if (self->ForwardsPrimitives()) {
        HeldRef asked;
        self->QueryInterface(kMultiTileTrackerIid, asked.Renew());
        // No null checks on the interface or on what it leads to (0x53e7a0 calls through each answer unchecked).
        auto *const tracker = static_cast<ifaces::ObjectTracker *>(asked.Get());
        auto *const main = As<ifaces::cTSObject>(tracker->GetHost()->GetMainObject());
        partOfPhaseOwner = main->GetAttribute(kAttributePhaseOwner) == kPhaseOwnerValue;
    }
    if (self->ObjectKind() != kTilesKind && !partOfPhaseOwner) return;

    HeldVirtualBase found;
    if (!self->FindModelInterface(kSceneObjectClassId, nTSSG::cIObject::kIid, found.Out())) return;
    auto *const model = static_cast<nTSSG::cIObject *>(found.Get());
    if (!self->IsAvailable()) {
        if (!shown) model->SetTreeHidden(0, 0);
        return;
    }
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    cRZMessage2Standard *const message = new cRZMessage2Standard();
    message->AddRef();
    if (!partOfPhaseOwner) {
        if (!shown) model->SetTreeHidden(1, 0);
        message->SetType(shown ? kPhaseShownMessage : kPhaseHiddenMessage);
        message->SetVoid1(this);
        server->MessageSend(message);
    } else {
        message->SetType(kPartPhaseMessage);
        message->SetData1(static_cast<uint32_t>(static_cast<int16_t>(self->GetObjectId())));
        server->MessagePost(message, false);
    }
    message->Release();
}

uint8_t cTSObject::UnplaceFootprintRects()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (self->HasPendingRouteWait() || self->HasSiteFlag12()) return 0;
    auto *const routes = static_cast<cITSRouteManager *>(mContext->GetRouteManager());
    if (self->IsRoutingContainer()) RemoveRouteObstacles();
    self->UpdateCompanionObject();
    return routes->RemoveObjectObstacle(static_cast<uint32_t>(static_cast<int16_t>(self->GetObjectId())));
}

void cTSObject::RemoveRouteObstacles()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (self->HasPendingRouteWait()) return;
    // The link goes through the cached route manager, the portal through the context's: two lookups in the original.
    CachedRouteManager()->RemoveLink(static_cast<uint32_t>(static_cast<int16_t>(self->GetObjectId())));
    if (self->ObjectKind() == kDoorKind && self->IsAvailable()) {
        auto *const routes = static_cast<cITSRouteManager *>(mContext->GetRouteManager());
        routes->RemovePortal(static_cast<uint32_t>(static_cast<int16_t>(self->GetObjectId())));
    }
}

namespace {

// The live object `id` names in `registry` (counted; the holder drops it), or none.
void HoldObject(ObjectRegistry *registry, uint16_t id, HeldRef &held)
{
    ifaces::cTSObject *object = nullptr;
    if (void *const entry = registry->Find(static_cast<int16_t>(id))) {
        object = As<ifaces::cTSObject>(entry)->GetResolvedObject();
        if (object) object->AddRef();
    }
    held.Adopt(object);
}

} // namespace

void cTSObject::CreateCompanionObject()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (mCompanionObjectId != 0 || self->ObjectKind() == kModularStairsPortalKind || self->ObjectKind() == kModularStairsKind) return;
    void *const definition = mContext->GetObjectDefTable()->FindRecord(kCompanionDefinition);
    if (!definition) return;
    mCompanionObjectId = static_cast<uint16_t>(mContext->GetObjectTable()->CreateObject(definition, 0, 0, 0));
    HeldRef held;
    HoldObject(mObjectRegistry, mCompanionObjectId, held);
    auto *const companion = static_cast<ifaces::cTSObject *>(held.Get());
    if (!companion) {
        // The original keeps the new id in mCompanionObjectId even when the registry cannot find that object.
        mData[kDataCompanionLow] = 0;
        mData[kDataCompanionHigh] = 0;
        return;
    }
    mData[kDataCompanionLow] = mCompanionObjectId;
    mData[kDataCompanionHigh] = 0;
    companion->SetAttribute(kDataCompanionLow, 0);
    companion->SetAttribute(kDataCompanionHigh, self->GetObjectId());
}

void cTSObject::UpdateCompanionObject()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (!(mData[kDataCompanionFlags] & 1) || (mStateFlags & kStateNoCompanion)) {
        if (mCompanionObjectId != 0) self->RemoveCompanionObject();
        return;
    }
    if (mCompanionObjectId == 0 && !self->HasLinkedObject()) self->CreateCompanionObject();
    if (mCompanionObjectId == 0) return;

    HeldRef held;
    HoldObject(mObjectRegistry, mCompanionObjectId, held);
    auto *const companion = static_cast<ifaces::cTSObject *>(held.Get());
    if (!companion) return;
    if (self->HasLinkedObject() || !self->IsAvailable()) {
        // An object in a container (or not placed) takes its companion out of the world.
        if (companion->IsAvailable()) companion->RemoveFromContainerSlot(1, 0);
        return;
    }
    // Nothing to do while the companion already stands where the object does.
    if (companion->IsAvailable() && companion->GetAttribute(kAttributePlacement) == mData[kDataPlacementWord] &&
        companion->GetCategory() == self->GetCategory()) {
        const int32_t *const here = static_cast<const int32_t *>(self->GetFixedPosition());
        const int32_t *const there = static_cast<const int32_t *>(companion->GetFixedPosition());
        if (there[1] == here[1] && there[0] == here[0]) return;
    }
    const int16_t category = self->GetCategory();
    companion->SetFixedPosition(self->GetFixedPosition(), static_cast<uint32_t>(static_cast<int32_t>(category)), 0);
    int32_t facing = self->GetFacingNotch();
    companion->SetFacing(&facing, 1);
    companion->UpdateRoutingObstacles();
}
