#include "simantics/PrimHandlers.h"

#include "game/vtable.h"
#include "ifaces/cTSTreeSim.h"

PrimShortDest::PrimShortDest()
    : mLengthAndIndex(0), mTarget(nullptr), mMin(-32768), mMax(32767) // the dword at +8 is 0x7fff8000
{
}

bool PrimShortDest::HasTarget() const
{
    return mTarget != nullptr;
}

bool PrimShortDest::Set(int32_t value)
{
    // The argument is a dword on the stack; only its low word is read, and the range is compared as
    // signed 16-bit values.
    int16_t v = static_cast<int16_t>(value);
    if (!mTarget || v < mMin || v > mMax) return false;
    *mTarget = v;
    return true;
}

int32_t PrimObject::ReadOperand(uint32_t scope, uint32_t id, PrimShortDest *dest, float **floatDest)
{
    return static_cast<int32_t>(
        As<ifaces::cTSTreeSim>(mTreeSim)->ReadOperand(scope, id, dest, floatDest, nullptr, 0u, 0u));
}
