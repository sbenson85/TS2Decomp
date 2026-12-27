#pragma once
#include "gz/cIGZSerializable.h"

#include <cstdint>

// cITSSlotDescriptor (interface id 0xfba4da50): the 43-slot saved description of one object slot, which
// cTSSlotLoader reads from the object's slot resource and cTSObjectSlot / cTSRoutingSlot / cTSTargetSlot are
// initialised from. Slot order matches the original vtable of cTSSlotDescriptor (0xdcd6d8); the deleting destructor
// is slot 42. The accessors are named after the offset of the field they reach (the meanings are not all known).
class cITSSlotDescriptor : public cIGZSerializable {
public:
    static constexpr uint32_t kIid = 0xfba4da50;

    // 0: QueryInterface, 1: AddRef, 2: Release, 3: Write, 4: Read, 5: GetGZCLSID (cIGZSerializable)
    virtual uint16_t GetType() = 0;                                // slot 6 (0x432e30): 0 object, 1 skipped, 3 routing, 4 target
    virtual float GetX() = 0;                                      // slot 7 (0x164260)
    virtual float GetY() = 0;                                      // slot 8 (0x2a3870)
    virtual float GetZ() = 0;                                      // slot 9 (0x410160)
    virtual uint32_t GetUnidentified24() = 0;                      // slot 10 (0x15e970): the slot's flag word
    virtual uint32_t GetUnidentified18() = 0;                      // slot 11 (0x148ba0)
    virtual int32_t GetSegmentId() = 0;                            // slot 12 (0x147d00)
    virtual void SetType(uint16_t type) = 0;                       // slot 13 (0x4351b0)
    virtual void SetX(float x) = 0;                                // slot 14 (0x4dca10)
    virtual void SetY(float y) = 0;                                // slot 15 (0x4098a0)
    virtual void SetZ(float z) = 0;                                // slot 16 (0x4099f0)
    virtual void SetUnidentified24(uint32_t value) = 0;            // slot 17 (0x2109b0)
    virtual void SetUnidentified18(uint32_t value) = 0;            // slot 18 (0x47fc80)
    virtual void SetSegmentId(int32_t segment) = 0;                // slot 19 (0x229f50)
    virtual uint32_t GetUnidentified20() = 0;                      // slot 20 (0x15e550)
    virtual uint32_t GetUnidentified28() = 0;                      // slot 21 (0x15f390)
    virtual void SetUnidentified20(uint32_t value) = 0;            // slot 22 (0x458280)
    virtual void SetUnidentified28(uint32_t value) = 0;            // slot 23 (0x1f9ac0)
    virtual uint32_t GetApproach(uint32_t index) = 0;              // slot 24 (0x4db530): +0x2c + 4 * index, 0 for index >= 3
    virtual uint32_t GetFlags() = 0;                               // slot 25 (0x1694c0)
    virtual uint32_t GetUnidentified3C() = 0;                      // slot 26 (0x1674b0)
    virtual void SetApproach(uint32_t index, uint32_t value) = 0;  // slot 27 (0x4dc980): ignored for index >= 3
    virtual void SetFlags(uint32_t flags) = 0;                     // slot 28 (0x220010)
    virtual void SetUnidentified3C(uint32_t value) = 0;            // slot 29 (0x20c6f0)
    virtual float GetUnidentified40() = 0;                         // slot 30 (0x20c680)
    virtual float GetUnidentified44() = 0;                         // slot 31 (0x1547a0)
    virtual float GetUnidentified48() = 0;                         // slot 32 (0x4db570)
    virtual void SetUnidentified40(float value) = 0;               // slot 33 (0x20c6d0)
    virtual void SetUnidentified44(float value) = 0;               // slot 34 (0x20c6e0)
    virtual void SetUnidentified48(float value) = 0;               // slot 35 (0x4dc9a0)
    virtual float GetUnidentified4C() = 0;                         // slot 36 (0x3ec360)
    virtual int32_t GetUnidentified50() = 0;                       // slot 37 (0x1e0950)
    virtual float GetUnidentified54() = 0;                         // slot 38 (0x4db660)
    virtual void SetUnidentified4C(float value) = 0;               // slot 39 (0x4dc800)
    virtual void SetUnidentified50(int32_t value) = 0;             // slot 40 (0x1e5370)
    virtual void SetUnidentified54(float value) = 0;               // slot 41 (0x4dc9d0)
    virtual ~cITSSlotDescriptor() = default;                       // slot 42 (deleting destructor 0x4daeb0)
};
