#pragma once
#include "simantics/PrimHandlers.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cITSInventoryToken;
class cITSStringSet;
} // namespace ifaces

// 0x54a410 (__cdecl, 463 B): resolves the single database segment for the current lot's group id.
// Returns true and writes a counted (AddRef'd) segment pointer into *outSegment only when the
// current lot has a nonzero group id and exactly one segment registered for it; otherwise leaves
// *outSegment untouched and returns false.
__declspec(noinline) bool __cdecl GetCurrentLotSegment(void **outSegment);

// SimAntics primitive handlers, lane AA (1.18.0.187): opcode 0x70 (Effect, 0x5805c0) and opcode 0x6d (MaterialChange,
// 0x5827e0), each `handler(this = the object, frame, param)` (__thiscall, ret 8) called from cTSObject::vf332
// (0x534650). They return the branch code the interpreter takes and report bad operands by throwing a 16-bit code
// (`throw (short)n`).
// Notes: docs/subsystems/simantics.md ("Lane AA").
struct PrimAAObject {
    uint8_t mPrimaryHeader[4];                       // +0x00 primary vptr (cTSObject, 0xdd2f0c)
    void **mSecondary;                               // +0x04 secondary subobject (cTSTreeSim, this + 4); slot 7 reads an operand
    uint8_t mBeforeContext[0x40 - 0x08];             // +0x08..+0x3f
    void *mContext;                                  // +0x40 cITSGlobals context holder
    uint8_t mBeforeMaterialStrings[0x18c - 0x44];    // +0x44..+0x18b
    ifaces::cITSStringSet *mMaterialStrings;         // +0x18c per-object string set (MaterialChange)
    uint8_t mBeforeInventoryCursor[0x1c0 - 0x190];   // +0x190..+0x1bf
    ifaces::cITSInventoryToken *mInventoryCursor;    // +0x1c0 inventory cursor token (Effect, param bit 8)

    // 0x5805c0 (opcode 0x70, Effect; 8,635 bytes with the tail Ghidra cut). See PrimAA70.cpp for the cases.
    uint32_t Prim70(void *frame, const PrimParamView *param);

    // 0x5827e0 (opcode 0x6d, MaterialChange; 11,686 bytes).
    uint32_t Prim6D(void *frame, const PrimParamView *param);
};
static_assert(offsetof(PrimAAObject, mSecondary) == 0x04, "PrimAAObject layout");
static_assert(offsetof(PrimAAObject, mContext) == 0x40, "PrimAAObject layout");
static_assert(offsetof(PrimAAObject, mMaterialStrings) == 0x18c, "PrimAAObject layout");
static_assert(offsetof(PrimAAObject, mInventoryCursor) == 0x1c0, "PrimAAObject layout");
