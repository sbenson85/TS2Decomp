#include "game/vtable.h"
#include "ifaces/PersonServices.h"
#include "rz/cRZRandom.h"
#include "simantics/PrimHandlers.h"

uint32_t PrimObject::Random(void * /*frame*/, const PrimParamView *param)
{
    PrimShortDest dest;
    float *floatDest = nullptr; // initialized to nullptr; the reader also zeroes it

    // Operand 1: the destination. The reader's return value is not used.
    ReadOperand(param->mOperands[1], param->mOperands[0], &dest, &floatDest);
    // Operand 2: the bound, a signed 16-bit value.
    const int16_t bound = static_cast<int16_t>(ReadOperand(param->mOperands[3], param->mOperands[2], nullptr, nullptr));

    auto draw = [&]() {
        // The owner's slot 55 hands back the generator; the bound is sign-extended to 32 bits.
        auto *rng = static_cast<cRZRandom *>(As<ifaces::PersonServices>(mRandomOwner)->GetRandom());
        return rng->RandomUint32Uniform(static_cast<uint32_t>(static_cast<int32_t>(bound)));
    };

    if (bound == 0) {
        if (dest.HasTarget() && !dest.Set(0)) throw static_cast<short>(0x14);
        return 1;
    }
    if (dest.HasTarget()) {
        if (!dest.Set(static_cast<int32_t>(draw()))) throw static_cast<short>(0x14);
    } else if (floatDest) {
        uint32_t v = draw();
        *floatDest = static_cast<float>(static_cast<double>(v));
    } else {
        throw static_cast<short>(0x13);
    }
    return 1;
}
