#pragma once
#include "ts/cITSSlotDescriptor.h"

#include <cstddef>
#include <cstdint>

// cTSSlotDescriptor: the saved description of one object slot (class id 0xfba4da56, interface cITSSlotDescriptor
// 0xfba4da50; vtable RVA 0xdcd6d8, 0x58 bytes), as cTSSlotLoader reads and writes it. Real C++ class in the standalone
// shape (docs/standalone-shape.md): the compiler emits the table; the hook-table RVAs run cTSSlotDescriptorAdapters,
// which call the members qualified.
//
// The type (+8) selects the slot class the loader builds from it: 0 cTSObjectSlot, 1 none, 3 cTSRoutingSlot,
// 4 cTSTargetSlot. The factory leaves +0xa (padding), +0x18 and +0x1c unwritten; our constructor gives them the values
// Read defaults them to (0 and -1) so a fresh descriptor has no indeterminate bytes.
class cTSSlotDescriptor : public cITSSlotDescriptor {
public:
    static constexpr uint32_t kVTable = 0xdcd6d8;
    static constexpr uint32_t kClassId = 0xfba4da56;

    cTSSlotDescriptor();         // the body of the factory 0x4db230 after its allocation
    ~cTSSlotDescriptor() override; // slot 42: deleting destructor 0x4daeb0
    cTSSlotDescriptor(const cTSSlotDescriptor &) = delete;
    cTSSlotDescriptor &operator=(const cTSSlotDescriptor &) = delete;

    static cTSSlotDescriptor *Create(); // 0x4db230 (cdecl): the COM creator for kClassId

    bool QueryInterface(uint32_t riid, void **out) override; // 0x4dbf00, slot 0
    uint32_t AddRef() override;                               // 0x148fb0, slot 1 (shared)
    uint32_t Release() override;                              // 0x4dc540, slot 2

    bool Write(ifaces::cIGZOStream *stream) override; // 0x4dcae0, slot 3: save the current slot format
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x4dc020, slot 4: load and migrate older slot formats
    uint32_t GetGZCLSID() override;                   // 0x6c6b0, slot 5 (shared: 0)

    uint16_t GetType() override;                                // 0x432e30, slot 6 (shared)
    float GetX() override;                                      // 0x164260, slot 7 (shared)
    float GetY() override;                                      // 0x2a3870, slot 8 (shared)
    float GetZ() override;                                      // 0x410160, slot 9 (shared)
    uint32_t GetUnidentified24() override;                      // 0x15e970, slot 10 (shared)
    uint32_t GetUnidentified18() override;                      // 0x148ba0, slot 11 (shared)
    int32_t GetSegmentId() override;                            // 0x147d00, slot 12 (shared)
    void SetType(uint16_t type) override;                       // 0x4351b0, slot 13 (shared)
    void SetX(float x) override;                                // 0x4dca10, slot 14
    void SetY(float y) override;                                // 0x4098a0, slot 15 (shared)
    void SetZ(float z) override;                                // 0x4099f0, slot 16 (shared)
    void SetUnidentified24(uint32_t value) override;            // 0x2109b0, slot 17 (shared)
    void SetUnidentified18(uint32_t value) override;            // 0x47fc80, slot 18 (shared)
    void SetSegmentId(int32_t segment) override;                // 0x229f50, slot 19 (shared)
    uint32_t GetUnidentified20() override;                      // 0x15e550, slot 20 (shared)
    uint32_t GetUnidentified28() override;                      // 0x15f390, slot 21 (shared)
    void SetUnidentified20(uint32_t value) override;            // 0x458280, slot 22 (shared)
    void SetUnidentified28(uint32_t value) override;            // 0x1f9ac0, slot 23 (shared)
    uint32_t GetApproach(uint32_t index) override;              // 0x4db530, slot 24
    uint32_t GetFlags() override;                               // 0x1694c0, slot 25 (shared)
    uint32_t GetUnidentified3C() override;                      // 0x1674b0, slot 26 (shared)
    void SetApproach(uint32_t index, uint32_t value) override;  // 0x4dc980, slot 27
    void SetFlags(uint32_t flags) override;                     // 0x220010, slot 28 (shared)
    void SetUnidentified3C(uint32_t value) override;            // 0x20c6f0, slot 29 (shared)
    float GetUnidentified40() override;                         // 0x20c680, slot 30 (shared)
    float GetUnidentified44() override;                         // 0x1547a0, slot 31 (shared)
    float GetUnidentified48() override;                         // 0x4db570, slot 32 (4 B, unhooked)
    void SetUnidentified40(float value) override;               // 0x20c6d0, slot 33 (shared)
    void SetUnidentified44(float value) override;               // 0x20c6e0, slot 34 (shared)
    void SetUnidentified48(float value) override;               // 0x4dc9a0, slot 35
    float GetUnidentified4C() override;                         // 0x3ec360, slot 36 (shared)
    int32_t GetUnidentified50() override;                       // 0x1e0950, slot 37 (shared)
    float GetUnidentified54() override;                         // 0x4db660, slot 38 (4 B, unhooked)
    void SetUnidentified4C(float value) override;               // 0x4dc800, slot 39
    void SetUnidentified50(int32_t value) override;             // 0x1e5370, slot 40 (shared)
    void SetUnidentified54(float value) override;               // 0x4dc9d0, slot 41 (shared)

    // +0x00: cITSSlotDescriptor vtable pointer
    uint32_t mRefCount; // +0x04
    // cTSSlot::InitFromDescriptor and its overrides (cTSSlot.cpp) hand these to the slot. UNKNOWN: +0x20 and +0x3c;
    // no reader is known past cTSObjectSlot +0x2c and cTSRoutingSlot +0x34, where they end up.
    uint16_t mType;   // +0x08: the slot type
    uint8_t mPadding0A[2];      // +0x0a: untouched by serialization
    float mX;      // +0x0c
    float mY;      // +0x10
    float mZ;      // +0x14
    uint32_t mNameIndex;   // +0x18
    int32_t mSegmentId;    // +0x1c
    uint32_t mUnidentified20;   // +0x20
    uint32_t mSlotFlags;   // +0x24
    uint32_t mPlacementKind;   // +0x28
    uint32_t mApproach[3];      // +0x2c, +0x30, +0x34
    uint32_t mFlags;            // +0x38: old bits 0x200/0x400 migrate to +0x50
    uint32_t mUnidentified3C;   // +0x3c
    float mMinDistance;      // +0x40
    float mDesiredDistance;      // +0x44
    float mPreferredDistance;      // +0x48
    float mDistanceWeight;      // +0x4c
    int32_t mFacing;    // +0x50
    float mStepDistance;      // +0x54
};

static_assert(sizeof(cTSSlotDescriptor) == 0x58);
static_assert(offsetof(cTSSlotDescriptor, mRefCount) == 0x04);
static_assert(offsetof(cTSSlotDescriptor, mType) == 0x08);
static_assert(offsetof(cTSSlotDescriptor, mPadding0A) == 0x0a);
static_assert(offsetof(cTSSlotDescriptor, mX) == 0x0c);
static_assert(offsetof(cTSSlotDescriptor, mY) == 0x10);
static_assert(offsetof(cTSSlotDescriptor, mZ) == 0x14);
static_assert(offsetof(cTSSlotDescriptor, mNameIndex) == 0x18);
static_assert(offsetof(cTSSlotDescriptor, mSegmentId) == 0x1c);
static_assert(offsetof(cTSSlotDescriptor, mUnidentified20) == 0x20);
static_assert(offsetof(cTSSlotDescriptor, mSlotFlags) == 0x24);
static_assert(offsetof(cTSSlotDescriptor, mPlacementKind) == 0x28);
static_assert(offsetof(cTSSlotDescriptor, mApproach) == 0x2c);
static_assert(offsetof(cTSSlotDescriptor, mFlags) == 0x38);
static_assert(offsetof(cTSSlotDescriptor, mUnidentified3C) == 0x3c);
static_assert(offsetof(cTSSlotDescriptor, mMinDistance) == 0x40);
static_assert(offsetof(cTSSlotDescriptor, mDesiredDistance) == 0x44);
static_assert(offsetof(cTSSlotDescriptor, mPreferredDistance) == 0x48);
static_assert(offsetof(cTSSlotDescriptor, mDistanceWeight) == 0x4c);
static_assert(offsetof(cTSSlotDescriptor, mFacing) == 0x50);
static_assert(offsetof(cTSSlotDescriptor, mStepDistance) == 0x54);

// Qualified non-virtual forwarders for the hook table (never hook a virtual method pointer directly).
struct cTSSlotDescriptorAdapters {
    using Self = cTSSlotDescriptor;
    static void __fastcall SetUnidentified48(Self *self, void *, float value);
};
