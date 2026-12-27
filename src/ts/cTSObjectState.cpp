// What a cTSObject's flags, counts and state words say about it: the small primary-vtable queries of slots 138-251
// (field map and conventions: src/ts/cTSObject.h). Every call on the object itself goes through its vtable, as the
// original's do.
#include "ts/cTSObject.h"
#include "game/vtable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/cIEdithObjectFunctionTable.h"
#include "ifaces/cTSObject.h"

#include <cstdint>

namespace {

// The placement flags CountPlacementCorners counts (1, 2, 4, 8, 0x10, 0x40) and the secondary segment flags
// CountPlacementSegmentsB counts when set (0x100..0x800) or when clear (0x20, 0x80).
constexpr uint32_t kCornerFlags = 0x5f;
constexpr uint32_t kSegmentFlagsSet = 0xf00;
constexpr uint32_t kSegmentFlagsClear = 0xa0;
// The bits of data word 0x45 that are footprint tiles, and the low bits of GetAttribute67 slot 162 counts.
constexpr uint32_t kFootprintTileBits = 0xff;
constexpr uint32_t kAttribute67LowBits = 0xf;

// Bit `bit` of a data word.
bool DataBit(uint16_t word, int bit)
{
    return (word >> bit) & 1;
}

// How many of the bits in `mask` are set in `value`.
int32_t CountSetBits(uint32_t value, uint32_t mask)
{
    int32_t count = 0;
    for (uint32_t bit = 1; bit != 0 && bit <= mask; bit <<= 1) {
        if ((mask & bit) && (value & bit)) ++count;
    }
    return count;
}

} // namespace

bool cTSObject::NotifiesWorldOnUnplace() { return DataBit(mData[8], 14); }
bool cTSObject::IsAttribute8Bit13Set() { return DataBit(mData[8], 13); }
bool cTSObject::IsAttribute28Bit11Set() { return DataBit(mData[0x28], 11); }
bool cTSObject::IsAttribute28Bit10Set() { return DataBit(mData[0x28], 10); }
bool cTSObject::IsAttribute28Bit9Set() { return DataBit(mData[0x28], 9); }
bool cTSObject::IsAttribute28Bit6Set() { return DataBit(mData[0x28], 6); }
bool cTSObject::IsAttribute28Bit8Set() { return DataBit(mData[0x28], 8); }
bool cTSObject::IsAttribute62Bit2Set() { return DataBit(mData[0x62], 2); }
bool cTSObject::IsAttribute62Bit4Set() { return DataBit(mData[0x62], 4); }
bool cTSObject::IsAttribute62Bit5Set() { return DataBit(mData[0x62], 5); }
bool cTSObject::IsSnowExemptFlag() { return DataBit(mData[0x62], 3); }

bool cTSObject::UnidentifiedSlot144()
{
    return (As<ifaces::cTSObject>(this)->GetFlagsWord() & 6) != 0;
}

bool cTSObject::HasSiteFlag12()
{
    return (As<ifaces::cTSObject>(this)->GetAttribute(0x2a) >> 12) & 1;
}

bool cTSObject::LacksSiteFlag12()
{
    return !((As<ifaces::cTSObject>(this)->GetAttribute(0x2a) >> 12) & 1);
}

uint16_t cTSObject::GetAttribute67()
{
    return mData[0x67];
}

bool cTSObject::HasPlacementFlag12()
{
    return (As<ifaces::cTSObject>(this)->GetPlacementFlags() >> 12) & 1;
}

int32_t cTSObject::CountPlacementCorners()
{
    return CountSetBits(As<ifaces::cTSObject>(this)->GetPlacementFlags(), kCornerFlags);
}

int32_t cTSObject::CountPlacementSegmentsB()
{
    const uint16_t flags = As<ifaces::cTSObject>(this)->GetPlacementFlags();
    return CountSetBits(flags, kSegmentFlagsSet) + CountSetBits(~flags & kSegmentFlagsClear, kSegmentFlagsClear);
}

int32_t cTSObject::GetFootprintTileCount()
{
    return CountSetBits(mData[0x45], kFootprintTileBits);
}

int32_t cTSObject::CountAttribute67LowBits()
{
    return CountSetBits(As<ifaces::cTSObject>(this)->GetAttribute67(), kAttribute67LowBits);
}

bool cTSObject::UnidentifiedSlot189()
{
    return (As<ifaces::cTSObject>(this)->GetAttribute(0xd) & 0x3f) != 0;
}

uint8_t cTSObject::IsBusy(bool includeQueued)
{
    if (includeQueued && static_cast<int16_t>(mData[0x19]) > 0) return 1;
    if (static_cast<int16_t>(mData[0x57]) > 0) return 1;
    return (mData[0x52] & 4) != 0;
}

bool cTSObject::IsKind8Or9B()
{
    auto *const self = As<ifaces::cTSObject>(this);
    return self->ObjectKind() == 9 || self->ObjectKind() == 8;
}

bool cTSObject::HasTree6()
{
    return static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetFunctionTable()->GetTreeId(6)) != 0;
}

bool cTSObject::IsIdle()
{
    if (As<ifaces::SimServiceC>(mServiceC.Get())->GetFrameResumeHelper() && ((mStateFlags >> 10) & 1)) {
        return false;
    }
    if (As<ifaces::cTSObject>(this)->ObjectKind() == 2) return false;
    return mData[0x19] == 0;
}

uint8_t cTSObject::NeedsRouteUpdate()
{
    return mPlacementDirty;
}

int32_t cTSObject::GetKindRank()
{
    auto *const self = As<ifaces::cTSObject>(this);
    if (self->ObjectKind() == 8) return 0;
    if (self->ObjectKind() == 9) return 2;
    if (self->ObjectKind() == 10) return 1;
    return self->ObjectKind() == 12 ? 1 : 3;
}

void cTSObject::SetWalkPending(uint8_t pending)
{
    mWalkPending = pending;
}

uint8_t cTSObject::IsWalkPending()
{
    return mWalkPending;
}

bool cTSObject::HasFalseTree(uint32_t index)
{
    return static_cast<uint16_t>(As<ifaces::cTSObject>(this)->GetFunctionTable()->GetFalseTreeId(index)) != 0;
}

uint32_t cTSObject::GetRoutingSlotCount()
{
    return mRoutingSlots.Size();
}

void *cTSObject::GetRoutingSlot(int32_t index)
{
    if (index < 0 || static_cast<uint32_t>(index) >= mRoutingSlots.Size()) return nullptr;
    return mRoutingSlots.mFirst[index];
}
