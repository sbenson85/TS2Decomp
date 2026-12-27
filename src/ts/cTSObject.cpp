#include "ts/cTSObject.h"
#include "game/vtable.h"
#include "ifaces/FrameResumeHelper.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cEdithObject.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSlot.h"
#include "ifaces/cITSRouteManager.h"
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "simantics/TreeSim.h"
#include "ts/cTSObjectSelector.h"

#include <bit>
#include <cstdint>

namespace {

// `setne al` after a test: the original writes only al, so the rest of eax keeps the callee's result.
uint32_t WithAlFlag(uint32_t eax, bool flag)
{
    return (eax & ~0xffu) | (flag ? 1u : 0u);
}

// The predicate tests: `test ax,ax` looks at the low word, `test al,mask` at the low byte.
uint32_t WordNonZeroIntoAl(uint32_t eax)
{
    return WithAlFlag(eax, (eax & 0xffffu) != 0);
}

} // namespace

void cTSObject::NotifyIfNotForwarding()
{
    auto *const iface = As<ifaces::cTSObject>(this);
    if (!iface->ForwardsPrimitives()) iface->NotifyTransformChanged();
}

uint32_t cTSObject::SetLowStateFlags(uint32_t flags)
{
    const uint32_t old = mStateFlags;
    // Only the low five bits change. eax ends as old ^ flags on both paths: the original computes it first.
    const uint32_t x = old ^ flags;
    if (x & 0x1f) mStateFlags = ((old ^ flags) & 0xffffffe0u) ^ flags;
    return x;
}

uint32_t cTSObject::SetLevel(uint32_t level)
{
    const int32_t v = static_cast<int16_t>(level & 0xffffu);
    mLevel = static_cast<uint32_t>(v);
    return static_cast<uint32_t>(v);
}

uint32_t cTSObject::HasStateFlags14()
{
    const uint32_t r = As<ifaces::cTSObject>(this)->GetFlagsWord();
    return WithAlFlag(r, (static_cast<uint8_t>(r) & 0x14) != 0);
}

uint32_t cTSObject::IsSlotBlocked1B()
{
    return As<ifaces::cTSObject>(this)->GetAttribute(0x6a) != 0 ? 1u : 0u;
}

uint32_t cTSObject::IsMultiSlotSeat()
{
    auto *const table = As<ifaces::cTSObject>(this)->GetFunctionTable();
    const uint32_t r = table->GetTreeId(0x1b);
    return WordNonZeroIntoAl(r);
}

uint32_t cTSObject::HasPlacementQuadFlags()
{
    return (static_cast<uint8_t>(As<ifaces::cTSObject>(this)->GetPlacementFlags()) & 0x5f) != 0 ? 1u : 0u;
}

void cTSObject::SetFacingAndNotify(uint32_t facing)
{
    As<ifaces::cTSObject>(this)->SetFacing(reinterpret_cast<int32_t *>(facing), 1);
    NotifyIfNotForwarding();
}

void cTSObject::NoteWorldPosition(uint32_t position, float value)
{
    As<ifaces::cTSObject>(this)->SetPosition(reinterpret_cast<float *>(position), std::bit_cast<uint32_t>(value), 1);
    NotifyIfNotForwarding();
}

void cTSObject::MarkPlacementDirty()
{
    mBaseFootprintBuilt = 0;
    mPlacementDirty = 1;
    void *const routeMgr = As<ifaces::cITSGlobals>(mContext.Get())->GetRouteManager();
    if (!routeMgr) return;
    const uint32_t id = As<ifaces::cTSObject>(this)->GetObjectId();
    As<ifaces::cITSRouteManager>(routeMgr)->NotifyObjectDirty(id);
}

uint32_t cTSObject::HandleError(uint32_t code)
{
    (void)code; // The caller's argument is popped by `ret 4` and never read.
    mRecording = 0;
    mStateFlags = (mStateFlags & ~0x100u) | 0x100u;
    const int32_t id = static_cast<int16_t>(mObjectId);
    return As<ifaces::GscObjectTable>(mObjectRegistry)->NotifyObjectError(id, 4, 1);
}

void cTSObject::SetPortalPointOffset(float offset)
{
    mPortalPointOffset = offset;
}

void cTSObject::InitializeObject(uint32_t argument)
{
    ReloadReferences(false);
    mInitFlags = argument;
    auto *const iface = As<ifaces::cTSObject>(this);
    mData[3] = static_cast<uint16_t>(-1);
    mData[0x43] = static_cast<uint16_t>(iface->GetSlotCount());
    mData[0x37] = static_cast<uint16_t>(iface->GetContainerSlotCount());
    mData[0x17] = 2;
    mData[7] = static_cast<uint16_t>(iface->GetDefaultRoomWeight());

    auto *const def = mSelector->GetDefinition();
    const uint32_t reserve = static_cast<uint32_t>(def->GetField(2));
    cTSTreeSim::PrepareStack(reserve, mTemps);

    int16_t pairs[4] = {0, -1, 0, -1};
    iface->SetFixedPosition(pairs, 1, 0);
    As<ifaces::cEdithObject>(static_cast<cEdithObject *>(this))->OnTreeSimInitialized();
    mInitialized = 1;
}

void cTSObject::SendObjectEvent(uint32_t event, bool runOwnTree, bool propagate, uint32_t argument)
{
    auto *const iface = As<ifaces::cTSObject>(this);
    if (runOwnTree) {
        auto *const owner = iface->GetTreeOwner();
        const uint16_t tree = static_cast<uint16_t>(owner->GetEventTreeId(event, 0, 0));
        if (tree != 0) {
            As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this))->CallTree(owner, 0, tree, mObjectId, 4,
                                                        reinterpret_cast<uint16_t *>(argument), 0, 0);
        }
    }
    if (!propagate) return;
    const int32_t count = static_cast<int32_t>(iface->GetSlotCount());
    for (int32_t i = 0; i < count; ++i) {
        void *const contained = iface->GetSlot(i);
        if (!contained || static_cast<uint16_t>(As<ifaces::cITSObjectSlot>(contained)->GetOccupantId()) == 0) continue;
        auto *const objects = As<ifaces::cITSGlobals>(mContext.Get())->GetObjectTable();
        const int16_t id = As<ifaces::cITSObjectSlot>(contained)->GetOccupantId();
        if (void *const target = objects->FindObject(id)) {
            As<ifaces::cTSObject>(target)->SendObjectEvent(event, true, true, argument);
        }
    }
}

uint32_t cTSObject::ResumeFrame(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node)
{
    auto *const services = As<ifaces::SimServiceC>(mServiceC.Get());
    if (!services->GetFrameResumeHelper()) {
        return cTSTreeSim::ResumeFrame(frame, node);
    }
    if (!(mStateFlags & 0x40) && (mStateFlags & 0x80)) {
        void *const helper = services->GetFrameResumeHelper();
        return As<ifaces::FrameResumeHelper>(helper)->ResumeFrame(this, frame, node);
    }
    auto *const frameIface = As<ifaces::cTSTreeStackElem>(frame);
    auto *const nodeIface = node;
    auto *const simIface = As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this));
    if (frameIface->IsPaused() != 0) {
        frameIface->SetPaused(0);
        return simIface->DoNodeAction(frameIface, 0);
    }
    if (nodeIface->GetFlag() != 0) {
        nodeIface->SetFlag(0);
        const uint32_t result = simIface->DoNodeAction(frameIface, 0);
        nodeIface->SetFlag(1);
        return result;
    }
    return 0;
}

uint32_t cTSObject::HasCleanupTree()
{
    const uint32_t r = As<ifaces::cTSObject>(this)->GetEntryTreeId(0xf);
    return WordNonZeroIntoAl(r);
}

// Only al is defined on this path (the original's eax keeps the caller's upper bits), so these return 0 or 1.
uint32_t cTSObject::HasActiveAnimationState()
{
    return static_cast<int16_t>(mData[0x3e]) > 0 ? 1u : 0u;
}

uint32_t cTSObject::GetTileFootprintRects(uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5)
{
    auto *const iface = As<ifaces::cTSObject>(this);
    const uint32_t r = iface->GetAttribute(9);
    // cwde: the low word of the result, sign-extended into eax, is the first argument of GetSpatialFootprint.
    const uint32_t w = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(r & 0xffffu)));
    return iface->GetSpatialFootprint(w, a1, a2, a3, a4, a5);
}

uint32_t cTSObject::NotifyObjectEventA()
{
    return As<ifaces::cTSObject>(this)->NotifyObjectEvent(0x22, 0, nullptr, 0, 0);
}

uint32_t cTSObject::NotifyObjectEventB()
{
    return As<ifaces::cTSObject>(this)->NotifyObjectEvent(0x21, 0, nullptr, 0, 0);
}

void cTSObject::SetUnidentified2E8(uint32_t a)
{
    mUnidentified2E8 = static_cast<uint8_t>(a);
}

uint32_t cTSObject::GetUnidentified2E8()
{
    return mUnidentified2E8;
}

uint32_t cTSObject::HasPendingRouteWait()
{
    return mPlacementNesting > 0 ? 1u : 0u;
}

void cTSObject::SetBaseFootprintBuilt(uint32_t built)
{
    mBaseFootprintBuilt = static_cast<uint8_t>(built);
}

void cTSObject::SetGraphicState(uint32_t state)
{
    As<ifaces::cTSObject>(this)->SetAttribute(9, state);
}

uint32_t cTSObject::QueryNodePositionInto(uint32_t out, uint32_t a2, float a3)
{
    As<ifaces::cTSObject>(this)->QueryNodePosition(out, a2, a3);
    return out;
}

uint32_t cTSObject::QueryNodeFacingNotch(uint32_t a)
{
    return As<ifaces::cTSObject>(this)->QuerySpatialFacingNotch(a);
}

uint32_t cTSObject::HasPlacementWallFlags()
{
    return (static_cast<uint8_t>(As<ifaces::cTSObject>(this)->GetPlacementFlags()) & 0x50) != 0 ? 1u : 0u;
}
