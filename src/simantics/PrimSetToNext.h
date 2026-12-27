#pragma once
#include <cstddef>
#include <cstdint>

// SimAntics "Set To Next" primitive (opcode 0x1f of cTSObject::vf332, 1.18.0.187): handler 0x5a12c0,
// `handler(this = the object, frame, param)` (__thiscall, ret 8), 15.8 KB, one switch over the mode byte
// of the node's operand block. It walks object lists (all objects, people, tree entries, tile
// neighbours, ...) with the current position kept in a 16-bit destination operand, so a BHAV can ask for
// "the next one": the destination holds the id/index of the current item (0 to start) and receives the
// next accepted one. Signals bad operands by throwing a 16-bit error code (`throw (short)code`).
//
// Mode table and the operand layout: see PrimSetToNext.cpp.

class cITSGlobals;
namespace ifaces {
class GscObjectTable;
}

#pragma pack(push, 1)
// Operand block of the Set To Next primitive (0x18-byte XPrimParam layout).
struct SetToNextParam {
    uint32_t mParamHead;   // +0x00 XPrimParam vptr, not read by the handler
    uint32_t mKey;         // +0x04 mode 4 / 7: definition GUID key
    uint8_t mModeAndDest;  // +0x08 bit 7: explicit destination operand; bits 0..6: mode
    uint8_t mDestScope;    // +0x09 destination operand scope (when bit 7 of mModeAndDest is set)
    uint8_t mLocalIndex;   // +0x0a frame local index (modes 9 and 0x22)
    uint8_t mDestId;       // +0x0b destination operand id (when bit 7 of mModeAndDest is set)
    uint8_t mFilterFlags;  // +0x0c bit 0: allow attr 0x38 bits 0|2; bit 1: attr filter follows; bit 2: skip attr 0x6b
    uint16_t mFilterAttr;  // +0x0d attribute index when bit 1 of mFilterFlags is set
    uint16_t mFilterValue; // +0x0f expected attribute value
    uint8_t mReserved[7];  // +0x11..+0x17 trailing XPrimParam bytes unread by SetToNext
};
#pragma pack(pop)
static_assert(sizeof(SetToNextParam) == 0x18, "SetToNextParam size");
static_assert(offsetof(SetToNextParam, mKey) == 0x04, "SetToNextParam layout");
static_assert(offsetof(SetToNextParam, mModeAndDest) == 0x08, "SetToNextParam layout");
static_assert(offsetof(SetToNextParam, mDestScope) == 0x09, "SetToNextParam layout");
static_assert(offsetof(SetToNextParam, mLocalIndex) == 0x0a, "SetToNextParam layout");
static_assert(offsetof(SetToNextParam, mDestId) == 0x0b, "SetToNextParam layout");
static_assert(offsetof(SetToNextParam, mFilterFlags) == 0x0c, "SetToNextParam layout");
static_assert(offsetof(SetToNextParam, mFilterAttr) == 0x0d, "SetToNextParam layout");
static_assert(offsetof(SetToNextParam, mFilterValue) == 0x0f, "SetToNextParam layout");

// The cTSObject prefix this handler touches (layout matches src/ts/cTSObject.h).
struct SetToNextObject {
    uint8_t mPrimaryHeader[4];                   // +0x00 primary cTSObject vptr
    uint8_t mTreeSimSubobject[0x3c];             // +0x04 cTSTreeSim subobject: slot 7 reads an operand
    cITSGlobals *mGlobals;                       // +0x40 globals service (slots 6, 10, 24, 26, 29)
    uint8_t mBeforeTemps[0x96 - 0x44];           // +0x44..+0x95 cTSObject fields unread here (see src/ts/cTSObject.h)
    int16_t mTemps[8];                           // +0x96..+0xa5 the eight temp words ([0]/[1] inputs, [4]/[5] mode 0x0d outputs)
    uint8_t mBeforeObjectRegistry[0x1c4 - 0xa6]; // +0xa6..+0x1c3 cTSObject fields unread here (see src/ts/cTSObject.h)
    ifaces::GscObjectTable *mObjectRegistry;     // +0x1c4 object module (slot 31 returns std::list of all objects)

    // 0x5a12c0 (ret 8). Returns 1 when an item was found (or the mode's own success condition holds), else 0.
    // Keeps (void *, const void *) non-overloaded because PrimDispatch.cpp:87 calls SetToNext(void *, void *) and
    // hook/tables/SimAnticsPrimSetToNext.cpp:8 takes MemberAddress(&SetToNextObject::SetToNext); immediately narrowed
    // to (ifaces::cTSTreeStackElem *, const SetToNextParam *) on entry.
    uint32_t SetToNext(void *frame, const void *param);
};
static_assert(offsetof(SetToNextObject, mTreeSimSubobject) == 0x04, "SetToNextObject layout");
static_assert(offsetof(SetToNextObject, mGlobals) == 0x40, "SetToNextObject layout");
static_assert(offsetof(SetToNextObject, mTemps) == 0x96, "SetToNextObject layout");
static_assert(offsetof(SetToNextObject, mObjectRegistry) == 0x1c4, "SetToNextObject layout");
