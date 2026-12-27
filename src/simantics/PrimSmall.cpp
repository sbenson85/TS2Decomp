#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSTreeStackElem.h"
#include "simantics/PrimHandlers.h"

uint32_t PrimObject::Prim07(void *frame, const PrimParamView *param)
{
    void *result = nullptr;
    // Called whatever the selector says.
    auto *finder = As<ifaces::cITSGlobals>(mOwnerLookup)->GetObjectTable();

    const int sel = static_cast<int16_t>(param->mOperands[0]);
    if (sel == 0) {
        result = this;
    } else if (sel == 1) {
        const int32_t word = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
        result = As<ifaces::GscObjectTable>(finder)->FindObject(word);
        if (!result) throw static_cast<short>(0x15);
    } else {
        throw static_cast<short>(3);
    }
    if (!result) throw static_cast<short>(3);

    const int mode = static_cast<int16_t>(param->mOperands[1]);
    if (mode != 0 && mode != 1 && mode != 2) throw static_cast<short>(3);
    return 1;
}

uint32_t PrimObject::Prim0F(void * /*frame*/, const PrimParamView *param)
{
    const int16_t value = static_cast<int16_t>(ReadOperand(param->mOperands[1], param->mOperands[0], nullptr, nullptr));
    // Bit 0 of the byte at +8 (the original calls 0x57e910, which returns that bit; it is verified, but is
    // a method of an unrelated class, so the one-line test is written out here).
    const bool flag = (param->mOperands[2] & 1) != 0;
    if (!flag && value != 0) throw static_cast<short>(0x3e);
    return 1;
}
