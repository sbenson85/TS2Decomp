// cTSObject's field slots: the getters and setters of its data words, owner tables, temps, flags and the small values
// the rest of the game reads through its interface. Field map in src/ts/cTSObject.h.
#include "ts/cTSObject.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "simantics/SimGeometry.h"
#include "ts/cTSObjectSelector.h"

#include <iterator>

namespace {

// Object data words (mData) the slots here name.
constexpr size_t kDataFacing = 1;
constexpr size_t kDataContainerId = 2;
constexpr size_t kDataContainerSlot = 3;
constexpr size_t kDataWord7 = 7;
constexpr size_t kDataFlags = 8;
constexpr size_t kDataObjectId = 0xb;
constexpr size_t kDataPlacementFlags = 0xd;
constexpr size_t kDataOwnerId = 0x1d;
constexpr size_t kDataWord56 = 0x56;

// Definition fields.
constexpr uint32_t kDefinitionField12 = 0x12;
constexpr uint32_t kDefinitionForwardsPrimitives = 0xa;

constexpr uint32_t kInitFlagMaterialObject = 1; // mInitFlags bit 0
constexpr uint32_t kLowStateFlags = 0x1f;       // the bits SetLowStateFlags (slot 31) owns

// The owner tables' and temps' indexes are the argument's low word, as a signed word.
int16_t IndexWord(uint32_t index)
{
    return static_cast<int16_t>(index);
}

bool InTable(uint32_t index, int16_t count)
{
    const int16_t i = IndexWord(index);
    return i >= 0 && i < count;
}

// Swaps a counted pointer: the new one gains a reference, then the old one loses its own.
template <class T> void SwapCounted(T *&field, T *object)
{
    T *const old = field;
    if (object == old) return;
    if (object) object->AddRef();
    field = object;
    if (old) old->Release();
}

} // namespace

uint32_t cTSObject::GetGZCLSID()
{
    auto *const globals = As<ifaces::cITSGlobals>(mContext.Get());
    auto *const selector = As<ifaces::cITSObjectSelector>(mSelector);
    if (selector == globals->GetObjectDefTable()->GetXmtoSelector() && (mInitFlags & kInitFlagMaterialObject)) {
        return kClsidMaterialObject;
    }
    return kClsidObject;
}

cIEdithObject *cTSObject::GetEdithObject()
{
    return static_cast<cIEdithObject *>(this);
}

uint8_t cTSObject::QueryModelInterface(uint32_t classId, uint32_t iid, void **out)
{
    return As<ifaces::cTSObject>(this)->FindModelInterface(classId, iid, out);
}

void cTSObject::SetAttribute(uint32_t index, uint32_t value)
{
    const uint16_t i = static_cast<uint16_t>(index);
    if (i < std::size(mData)) mData[i] = static_cast<uint16_t>(value);
}

int16_t cTSObject::GetOwnerWord(uint32_t index)
{
    if (!InTable(index, mOwnerTable1Count)) return 0;
    return static_cast<int16_t>(mOwnerTable1[IndexWord(index)]);
}

void cTSObject::SetOwnerWord(uint32_t index, uint32_t value)
{
    if (InTable(index, mOwnerTable1Count)) mOwnerTable1[IndexWord(index)] = static_cast<uint16_t>(value);
}

int16_t cTSObject::GetOwner2Word(uint32_t index)
{
    if (!InTable(index, mOwnerTable2Count)) return 0;
    return static_cast<int16_t>(mOwnerTable2[IndexWord(index)]);
}

void cTSObject::SetOwner2Word(uint32_t index, uint32_t value)
{
    if (InTable(index, mOwnerTable2Count)) mOwnerTable2[IndexWord(index)] = static_cast<uint16_t>(value);
}

int16_t cTSObject::GetArgument(uint32_t index)
{
    const uint16_t i = static_cast<uint16_t>(index);
    if (i >= std::size(mTemps)) return 0;
    return static_cast<int16_t>(mTemps[i]);
}

void cTSObject::SetArgument(uint32_t index, uint32_t value)
{
    const uint16_t i = static_cast<uint16_t>(index);
    if (i < std::size(mTemps)) mTemps[i] = static_cast<uint16_t>(value);
}

int16_t cTSObject::GetOwnerWordCount()
{
    return mOwnerTable1Count;
}

void cTSObject::SetOwnerWordCount(uint32_t count)
{
    mOwnerTable1Count = static_cast<int16_t>(count);
}

void cTSObject::SetOwner2WordCount(uint32_t count)
{
    mOwnerTable2Count = static_cast<int16_t>(count);
}

uint8_t cTSObject::TestFlags(uint32_t mask)
{
    return (mStateFlags & mask) != 0;
}

void cTSObject::SetFlags(uint32_t mask, uint8_t on)
{
    mStateFlags &= ~mask;
    if (on) mStateFlags |= mask;
}

void cTSObject::SetStateFlags(uint32_t flags)
{
    mStateFlags = flags;
}

uint32_t cTSObject::GetStateFlags()
{
    return mStateFlags;
}

uint32_t cTSObject::GetLowStateFlags()
{
    return mStateFlags & kLowStateFlags;
}

uint8_t cTSObject::TestSecondaryFlags(uint32_t mask)
{
    return (mSecondaryFlags & static_cast<uint16_t>(mask)) != 0;
}

void cTSObject::SetSecondaryFlags(uint32_t mask, uint8_t on)
{
    mSecondaryFlags &= static_cast<uint16_t>(~mask);
    if (on) mSecondaryFlags |= static_cast<uint16_t>(mask);
}

void cTSObject::CopyFixedPosition(int32_t *out)
{
    out[0] = mPosition[0];
    out[1] = mPosition[1];
}

int32_t *cTSObject::GetFixedPositionCopy(int32_t *out)
{
    out[0] = 0;
    out[1] = 0;
    As<ifaces::cTSObject>(this)->CopyFixedPosition(out);
    return out;
}

void cTSObject::SetOwner(uint32_t ownerId, uint32_t ownerData, uint8_t propagate)
{
    const uint16_t id = static_cast<uint16_t>(ownerId);
    if (mData[kDataOwnerId] == id && mOwnerData == ownerData) return;
    mData[kDataOwnerId] = id;
    mOwnerData = ownerData;
    if (!propagate) return;

    auto *const self = As<ifaces::cTSObject>(this);
    const int32_t count = static_cast<int32_t>(self->GetSlotCount());
    for (int32_t i = 0; i < count; ++i) {
        ifaces::cTSObject *const held = self->GetSlotObject(i);
        if (held && held != self) held->SetOwner(ownerId, ownerData, propagate);
    }
}

void cTSObject::SetCastsShadow(uint8_t casts)
{
    if (casts == mCastsShadow) return;
    mCastsShadow = casts;

    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    // ORIGINAL-BUG: 0x5455e0 checks the allocation only around AddRef, then calls SetType on a null message; this null
    // check is ours.
    if (auto *const message = new cRZMessage2Standard()) {
        message->AddRef();
        message->SetType(kCastsShadowChanged);
        message->SetData1(static_cast<uint32_t>(static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId())));
        server->MessageSend(message);
        message->Release();
    }
}

int32_t cTSObject::GetFacingNotch()
{
    return simgeom::FacingToNotchOffset(mData[kDataFacing]);
}

float cTSObject::GetStandingHeight()
{
    return mStandingHeight;
}

float cTSObject::GetHeightOffset()
{
    return mHeightOffset;
}

float cTSObject::GetPortalPointOffset()
{
    return mPortalPointOffset;
}

void cTSObject::SetObjectId(uint32_t id)
{
    mObjectId = static_cast<uint16_t>(id);
    mData[kDataObjectId] = static_cast<uint16_t>(id);
}

void cTSObject::SetLightingOverride(uint8_t enabled, uint32_t value)
{
    mLightingOverrideValue = value;
    mLightingOverride = enabled;
}

uint8_t cTSObject::GetLightingOverride(uint32_t *out)
{
    if (out) *out = mLightingOverrideValue;
    return mLightingOverride;
}

int32_t cTSObject::GetDefinitionField12()
{
    return mDefinition->GetField(kDefinitionField12);
}

uint16_t cTSObject::SnapshotDataWord7()
{
    mDataWord7Snapshot = mData[kDataWord7];
    return mDataWord7Snapshot;
}

uint16_t cTSObject::SnapshotDataWord56()
{
    mDataWord56Snapshot = mData[kDataWord56];
    return mDataWord56Snapshot;
}

void cTSObject::SetUnidentified284(uint32_t value)
{
    mObjectGroupId = value;
}

cIGZUnknown *cTSObject::GetUnidentified23C()
{
    return mUnidentified23C;
}

void cTSObject::SetUnidentified23C(cIGZUnknown *object)
{
    SwapCounted(mUnidentified23C, object);
}

void cTSObject::SetObjectInfo(cITSObjectSelector *selector)
{
    SwapCounted(mSelector, selector);
}

ifaces::cITSObjectDefinition *cTSObject::GetAttributeTable()
{
    return mDefinition;
}

void *cTSObject::GetSlot(int32_t index)
{
    if (index < 0 || index >= static_cast<int32_t>(As<ifaces::cTSObject>(this)->GetSlotCount())) return nullptr;
    return mSlots.mFirst[index];
}

uint8_t cTSObject::HasLinkedObject()
{
    return mData[kDataContainerId] != 0;
}

int16_t cTSObject::GetContainerId()
{
    return static_cast<int16_t>(mData[kDataContainerId]);
}

int16_t cTSObject::GetContainerSlot()
{
    return static_cast<int16_t>(mData[kDataContainerSlot]);
}

uint8_t *cTSObject::GetTileBytes(uint8_t *out)
{
    // The integer parts' low bytes of the 16.16 position, y first.
    out[0] = static_cast<uint8_t>(mPosition[1] >> 16);
    out[1] = static_cast<uint8_t>(mPosition[0] >> 16);
    out[2] = static_cast<uint8_t>(mLevel);
    return out;
}

uint8_t cTSObject::ForwardsPrimitives()
{
    return mDefinition && mDefinition->GetField(kDefinitionForwardsPrimitives) != 0;
}

uint8_t cTSObject::GetCastsShadow()
{
    return mCastsShadow;
}

uint16_t cTSObject::GetOwnerId()
{
    return mData[kDataOwnerId];
}

uint32_t cTSObject::GetOwnerData()
{
    return mOwnerData;
}

uint16_t cTSObject::GetFlagsWord()
{
    return mData[kDataFlags];
}

uint16_t cTSObject::GetPlacementFlags()
{
    return mData[kDataPlacementFlags];
}
