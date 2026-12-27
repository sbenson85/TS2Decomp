#pragma once
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cEdithObjectTypeAttribute: one object type's attributes, an id (the object type) and a list of 16-bit values. The global
// cTSObjectTypeAttributeManager (resource TATT) holds one per id, and its record carries the values; cTSObjectSelector reads
// the count and the values of its object's type. RTTI: one interface, cIEdithObjectTypeAttribute (vtable 0xdc4a3c, 12 slots).
// 0x18 bytes, made by Create 0x436130, the COM factory of class 0x5a69d325 (registered by the cTSSimCOMDirector constructor),
// the only creation site.
//
// Standalone shape (docs/standalone-shape.md, lane 261201n): a real C++ class; the compiler emits the vtable. Create hooks
// directly; with it in, only the game's vtable (stored by the original Create alone) reaches the old slot bodies, so they have
// no hooks and are trapped ("in_effect": "callers").

// cIEdithObjectTypeAttribute (iid 0x5a69d324): slots 3-10, the virtual destructor as slot 11.
class cIEdithObjectTypeAttribute : public cIGZUnknown {
public:
    virtual bool Init(uint32_t id, uint32_t count) = 0;        // slot 3
    virtual uint32_t GetCount() = 0;                           // slot 4
    virtual uint16_t GetValue(int32_t index) = 0;              // slot 5
    virtual uint32_t GetId() = 0;                              // slot 6
    virtual uint16_t *GetData() = 0;                           // slot 7
    virtual void SetValue(int32_t index, uint16_t value) = 0;  // slot 8
    virtual void SetId(uint32_t id) = 0;                       // slot 9
    virtual void ZeroValues() = 0;                             // slot 10
    virtual ~cIEdithObjectTypeAttribute() = default;           // slot 11
};

class cEdithObjectTypeAttribute : public cIEdithObjectTypeAttribute {
public:
    // The game's vtable (what the original Create stores; the tests' original side).
    static constexpr uint32_t kVTable = 0xdc4a3c;
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kInterfaceId = 0x5a69d324; // cIEdithObjectTypeAttribute
    static constexpr uint32_t kClassId = 0x5a69d325;     // the COM class Create makes

    // The constructor inline in Create: count 0, id 0, no values.
    cEdithObjectTypeAttribute() = default;
    // 0x4360a0 without the free: the values are freed. Slot 11; the scalar deleting destructor is the compiler's (bit 0 frees
    // the 0x18 bytes; returns this).
    ~cEdithObjectTypeAttribute() override = default;

    // 0x436130 (cdecl, EH): a new attribute with id 0 and no values, or null when the allocation fails.
    static cEdithObjectTypeAttribute *Create();

    // cIGZUnknown
    // 0x436250 (slot 0, ret 8): 1 and the interface give this, counted through slot 1; false otherwise (out untouched).
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; } // slot 1, folded 0x148fb0
    // slot 2, folded 0x436280 (with cEdithObjectFunction): at a count of 1 or less, delete this (slot 11 with 1) and 0;
    // else the decremented count.
    uint32_t Release() override;

    // cIEdithObjectTypeAttribute
    // 0x436220 (slot 3, ret 8): the id, and `count` zero values (the old ones dropped); true.
    bool Init(uint32_t id, uint32_t count) override;
    // 0x436210 (slot 4): the number of values.
    uint32_t GetCount() override { return static_cast<uint32_t>(mValues.size()); }
    // 0x4361e0 (slot 5, ret 4): the value at `index`, 0 when it is negative or past the end.
    uint16_t GetValue(int32_t index) override;
    uint32_t GetId() override { return mId; }                 // slot 6, folded 0x46390
    // slot 7, folded 0x145770: the first value (the vector's storage; null while there are none). TATT Read fills it in place.
    uint16_t *GetData() override { return mValues.data(); }
    // 0x4362a0 (slot 8, ret 8): stores the value at `index` when it is in range. The original leaves al as it happens to be
    // (no result).
    void SetValue(int32_t index, uint16_t value) override;
    void SetId(uint32_t id) override { mId = id; }            // slot 9, folded 0x14a260
    // 0x436110 (slot 10): every value set to 0, the count kept.
    void ZeroValues() override;

    // +0x00 vtable
    uint32_t mRefCount = 0;          // +0x04
    uint32_t mId = 0;                // +0x08 the object type id, the TATT map key
    std::vector<uint16_t> mValues;   // +0x0c
};
static_assert(sizeof(cEdithObjectTypeAttribute) == 0x18);
static_assert(offsetof(cEdithObjectTypeAttribute, mRefCount) == 4);
static_assert(offsetof(cEdithObjectTypeAttribute, mId) == 8);
static_assert(offsetof(cEdithObjectTypeAttribute, mValues) == 0xc);
