#pragma once
#include "simantics/PrimExpression.h"
#include "simantics/PrimHandlers.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cITSInventory;
}

struct ManageInventoryOperand {
    uint8_t mScope;
    uint16_t mId;
};

struct PrimWObject {
    void **mPrimaryFace;      // +0x00 primary vtable (cTSObject, 0xdd2f0c)
    void **mSecondary;        // +0x04 vtable of the secondary subobject (this + 4); slot 7 reads an operand
    uint8_t mObjectFields08[0x38]; // +0x08..+0x3f other cTSObject fields (ts/cTSObject.h), not used here
    void *mContextHolder;     // +0x40 the context holder: slot 6 gives the owner list object, slot 17 the person
    uint8_t mObjectFields44[0x1b0 - 0x44]; // +0x44..+0x1af likewise
    uint16_t mSelKind;        // +0x1b0 the selector remembered for opcode 9 (kind)
    uint16_t mSelId;          // +0x1b2 its id
    uint16_t mSelFlag;        // +0x1b4 its mode flag
    uint16_t mSelIndex;       // +0x1b6 the remembered entry's index
    uint16_t mEntryLow;       // +0x1b8 low word of the entry's slot 6 value
    uint16_t mEntryHigh;      // +0x1ba high word of it
    uint16_t mEntryWord;      // +0x1bc the entry's slot 8 value
    uint16_t mEntryWord2;     // +0x1be the entry's slot 18 value
    void *mCursor;            // +0x1c0 the cursor object (slots 22, 24, 26, 27, 29)

    uint32_t Prim33(void *frame, const PrimParamView *param);

private:
    int16_t ReadOperand(ManageInventoryOperand op, SimDataRef *dest = nullptr);
    ifaces::cITSInventory *ResolveInventory(uint32_t kind, uint32_t id);
};
static_assert(offsetof(PrimWObject, mContextHolder) == 0x40, "PrimWObject layout");
static_assert(offsetof(PrimWObject, mSelKind) == 0x1b0, "PrimWObject layout");
static_assert(offsetof(PrimWObject, mEntryWord2) == 0x1be, "PrimWObject layout");
static_assert(offsetof(PrimWObject, mCursor) == 0x1c0, "PrimWObject layout");
