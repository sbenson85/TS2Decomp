#include "ts/cTSPerson.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cITSPerson.h"

#include <cstdint>

bool cTSPerson::QueryInterface(uint32_t iid, void **out)
{
    if (iid == kIidTSPerson)
        *out = this;
    else if (iid == kIidITSPerson)
        *out = &mITS;
    else
        return cTSObject::QueryInterface(iid, out);
    As<cIGZUnknown>(this)->AddRef();
    return true;
}

uint32_t cTSPersonITS::GetPersonData(uint32_t index, uint32_t)
{
    // `mov eax, [esp+4]` then `mov ax, [ecx+eax*2+0x356]`: bit 31 wraps out of index*2 in 32-bit arithmetic;
    // eax keeps the index's high word. Callers pass an in-bounds index (< 0x100).
    const uint16_t word = mPersonData[index & 0x7fffffffu];
    return (index & 0xffff0000u) | word;
}

uint8_t cTSPersonITS::PicksBestOnly()
{
    return mPicksBestOnly != 0;
}

uint32_t cTSPersonITS::GetUnidentified492Bit1()
{
    uint32_t v = static_cast<uint32_t>(static_cast<int32_t>(mSelectionFlags));
    v >>= 1;
    return (v & ~0xffu) | (v & 1u);
}

uint8_t cTSPersonITS::GetUnidentified3EABit0()
{
    return mRenderDisplayFlags & 1;
}

uint8_t cTSPersonITS::GetUnidentified3EABit1()
{
    return static_cast<uint8_t>(static_cast<int8_t>(mRenderDisplayFlags) >> 1) & 1;
}

uint16_t cTSPersonITS::RequiresMinimumScore()
{
    return mPersonData[0];
}

uint16_t cTSPersonITS::GetPendingCount()
{
    return static_cast<uint16_t>(mPendingQueue.Size());
}

uint8_t cTSPersonITS::GetUnidentified2EC()
{
    return mCutShort;
}

void *cTSPersonITS::GetUnidentified5F4()
{
    return &mActionArguments;
}

uint16_t cTSPersonITS::GetSimRow()
{
    // Original dispatches through this's vtable (cITSPerson).
    return As<ifaces::cITSPerson>(this)->GetPersonData(0x1f, 1);
}

void cTSPersonITS::SetNeighborId(uint32_t id)
{
    // Original dispatches through this's vtable (cITSPerson).
    As<ifaces::cITSPerson>(this)->SetPersonData(0x1f, id, 1);
}

void cTSPersonITS::SetUnidentified5B6(uint32_t w)
{
    mAnimationTargetId = static_cast<uint16_t>(w);
}

uint8_t cTSPersonITS::TryCancelInteraction(uint32_t interactionId)
{
    // Original dispatches through this's vtable (cITSPerson).
    auto *const self = As<ifaces::cITSPerson>(this);
    if (self->CanCancelInteraction(interactionId) != 0) return self->CancelInteraction(interactionId);
    return 0;
}

void cTSPersonITS::DecrementCooldownCounter()
{
    // Original dispatches through this's vtable (cITSPerson).
    auto *const self = As<ifaces::cITSPerson>(this);
    const uint16_t word = self->GetPersonData(0xbd, 1);
    if (static_cast<int16_t>(word) > 0) self->SetPersonData(0xbd, static_cast<uint32_t>(word) - 1, 1);
}

void cTSPersonITS::ClearExtraWords(uint32_t)
{
    mExtraWord1 = 0;
    mExtraWord2 = 0;
}
