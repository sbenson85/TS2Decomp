#pragma once
#include "cas/cTSSkinBase.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nTSCASCore::cTSPartModifierEntry (0xc4 bytes, RVAs 1.18.0.187): Create-a-Sim face/part modifier resource entry
// (shape/skeleton resource keys, modifier image ID list, group index, compare age/gender, valid range, and
// positive/negative scale & limit floats).
//
// Standalone shape (docs/standalone-shape.md): real 4-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0x00: nTSCASCore::cTSSkinBase (3 faces: +0 cITSSkinEntryBase 0xe89eac, +4 cITSBinableResource 0xe89f30,
//          +8 cIGZSelfDescribing 0xe89f44)
//   +0x78: nTSCASCore::cITSPartModifierEntry : cIGZUnknown (vtable 0xe89f5c, 17 slots; IID 0x0c93e3da)
//
// Constructor 0xb72060 and destructor 0xb72a00 are hooked via placement-new / direct-dtor adapters so the factory
// (0xb76970) constructs every cTSPartModifierEntry with our compiler-emitted vtables. All own virtual slots, adjustor
// thunks, and modifier-only setters/helpers are referenced only by the unused game vtables / our own methods and are
// trapped under the ctor/dtor hooks.

namespace nTSCASCore {

// nTSCASCore::cITSPartModifierEntry (IID 0x0c93e3da): 17-slot face at +0x78 on cTSPartModifierEntry.
class cITSPartModifierEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0x0c93e3da;

    virtual cITSSkinEntryBase *GetSkinEntryBase() = 0;         // slot 3 (ret 0, eax = this - 0x78)
    virtual const cGZPersistResourceKey *GetShapeKey() = 0;    // slot 4 (ret 0, eax = &mShapeKey)
    virtual const cGZPersistResourceKey *GetSkelKey() = 0;     // slot 5 (ret 0, eax = &mSkelKey)
    virtual uint32_t GetGroupIndex() = 0;                      // slot 6 (ret 0, eax)
    virtual uint16_t GetCompareAge() = 0;                      // slot 7 (ret 0, ax)
    virtual uint16_t GetCompareGender() = 0;                   // slot 8 (ret 0, ax)
    virtual uint16_t GetValidRange() = 0;                      // slot 9 (ret 0, ax)
    virtual const cGZPersistResourceKey *GetFamily() = 0;      // slot 10 (ret 0, eax = &mFamily)
    virtual uint32_t GetImageIdCount() = 0;                    // slot 11 (ret 0, eax)
    virtual uint32_t GetImageId(uint32_t index) = 0;           // slot 12 (ret 4, eax)
    virtual float GetPositiveScale() = 0;                      // slot 13 (ret 0, st0)
    virtual float GetNegativeScale() = 0;                      // slot 14 (ret 0, st0)
    virtual float GetPositiveLimit() = 0;                      // slot 15 (ret 0, st0)
    virtual float GetNegativeLimit() = 0;                      // slot 16 (ret 0, st0)
};

class cTSPartModifierEntry : public cTSSkinBase, public cITSPartModifierEntry {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe89eac;        // +0x00 cITSSkinEntryBase (32 slots)
    static constexpr uint32_t kBinableVTable = 0xe89f30;        // +0x04 cITSBinableResource (4 slots)
    static constexpr uint32_t kSelfDescribingVTable = 0xe89f44; // +0x08 cIGZSelfDescribing (5 slots)
    static constexpr uint32_t kPartModifierVTable = 0xe89f5c;   // +0x78 cITSPartModifierEntry (17 slots)

    static constexpr uint32_t kSkinTypeFaceModifier = 9;
    static constexpr uint16_t kDefaultValidRange = 3;

    cTSPartModifierEntry();           // 0xb72060
    ~cTSPartModifierEntry() override; // 0xb72a00; deleting destructor slot 30 (0xb73040)

    // cIGZUnknown (overridden across all 4 faces so compiler emits +4, +8, +0x78 adjustor thunks)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7baf0 (+4 0xb7bb21, +8 0xb7bb29, +0x78 0xb7bb31)
    uint32_t AddRef() override;                             // slot 1, forwards to cTSSkinBase::AddRef
    uint32_t Release() override;                            // slot 2, forwards to cTSSkinBase::Release

    // cITSSkinEntryBase overrides (+0 face)
    const cGZPersistResourceKey *GetFamily() override; // +0 slot 17 & +0x78 slot 10 (emits -0x78 adjustor thunk)
    void WriteToPropertySet(cIGZPropertySetString *props, void *context) override; // slot 28, 0xb78020
    void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                             cIGZPersistDBSegment *segment) override;              // slot 29, 0xb7f610
    void CopyFrom(cITSSkinEntryBase *source) override;                             // slot 31, 0xb761f0

    // cITSPartModifierEntry (+0x78 face, slots 3..16; slot 10 GetFamily declared above)
    cITSSkinEntryBase *GetSkinEntryBase() override;      // slot 3, 0x2b6ed0 (folded, verified)
    const cGZPersistResourceKey *GetShapeKey() override; // slot 4, 0x18ea60 (4B folded, verified)
    const cGZPersistResourceKey *GetSkelKey() override;  // slot 5, 0x23e5c0 (4B folded)
    uint32_t GetGroupIndex() override;                   // slot 6, 0x145520 (4B folded, verified)
    uint16_t GetCompareAge() override;                   // slot 7, 0x450ff0 (5B folded)
    uint16_t GetCompareGender() override;                // slot 8, 0x450fd0 (5B folded)
    uint16_t GetValidRange() override;                   // slot 9, 0x450fe0 (5B folded, verified)
    uint32_t GetImageIdCount() override;                 // slot 11, 0x44c3b0 (10B folded, verified)
    uint32_t GetImageId(uint32_t index) override;        // slot 12, 0xb7a6d0
    float GetPositiveScale() override;                   // slot 13, 0x22ab70 (4B folded)
    float GetNegativeScale() override;                   // slot 14, 0x4e5170 (4B folded)
    float GetPositiveLimit() override;                   // slot 15, 0x20c680 (4B folded)
    float GetNegativeLimit() override;                   // slot 16, 0x1547a0 (4B folded, verified)

    // Non-virtual setters and image-id helpers
    void SetShapeKey(const cGZPersistResourceKey &key) { mShapeKey = key; } // 0xb81c80 (folded, verified)
    void SetSkelKey(const cGZPersistResourceKey &key) { mSkelKey = key; }   // 0xb81970 (folded, verified)
    void ClearImageIds();                                                   // 0xb75dd0
    void SetImageId(uint32_t index, uint32_t imageId);                      // 0xb81990
    void SetGroupIndex(uint32_t groupIndex) { mGroupIndex = groupIndex; }   // 0x157200 (folded, verified)
    void SetCompareAge(uint16_t age) { mCompareAge = age; }                 // 0xb817b0
    void SetCompareGender(uint16_t gender) { mCompareGender = gender; }     // 0xb817c0
    void SetValidRange(uint16_t range) { mValidRange = range; }             // 0xa588d0 (folded, unhooked)
    void SetPositiveScale(float scale) { mPositiveScale = scale; }          // 0xb81b60
    void SetNegativeScale(float scale) { mNegativeScale = scale; }          // 0xb81b10
    void SetPositiveLimit(float limit) { mPositiveLimit = limit; }          // 0xb81b40
    void SetNegativeLimit(float limit) { mNegativeLimit = limit; }          // 0xb81af0

    // Fields (+0x00..+0x77 is cTSSkinBase, +0x78..+0x7b is cITSPartModifierEntry vptr; mImageIds uses default
    // std::allocator per 0xb72a00/0xb81990)
    cGZPersistResourceKey mShapeKey; // +0x7c (0x10 bytes)
    cGZPersistResourceKey mSkelKey;  // +0x8c (0x10 bytes)
    std::vector<uint32_t> mImageIds; // +0x9c (0x0c bytes)
    uint16_t mCompareAge;            // +0xa8
    uint16_t mCompareGender;         // +0xaa
    uint16_t mValidRange;            // +0xac (2 bytes padding at +0xae..+0xaf)
    float mPositiveScale;            // +0xb0
    float mNegativeScale;            // +0xb4
    float mPositiveLimit;            // +0xb8
    float mNegativeLimit;            // +0xbc
    uint32_t mGroupIndex;            // +0xc0
};

static_assert(sizeof(cTSPartModifierEntry) == 0xc4, "cTSPartModifierEntry size");
static_assert(offsetof(cTSPartModifierEntry, mShapeKey) == 0x7c);
static_assert(offsetof(cTSPartModifierEntry, mSkelKey) == 0x8c);
static_assert(offsetof(cTSPartModifierEntry, mImageIds) == 0x9c);
static_assert(offsetof(cTSPartModifierEntry, mCompareAge) == 0xa8);
static_assert(offsetof(cTSPartModifierEntry, mCompareGender) == 0xaa);
static_assert(offsetof(cTSPartModifierEntry, mValidRange) == 0xac);
static_assert(offsetof(cTSPartModifierEntry, mPositiveScale) == 0xb0);
static_assert(offsetof(cTSPartModifierEntry, mNegativeScale) == 0xb4);
static_assert(offsetof(cTSPartModifierEntry, mPositiveLimit) == 0xb8);
static_assert(offsetof(cTSPartModifierEntry, mNegativeLimit) == 0xbc);
static_assert(offsetof(cTSPartModifierEntry, mGroupIndex) == 0xc0);

// Non-virtual RVA hook adapters for ctor/dtor (docs/standalone-shape.md step 6).
struct cTSPartModifierEntryAdapters {
    static cTSPartModifierEntry *__fastcall Construct(cTSPartModifierEntry *memory, void *);
    static void __fastcall Destruct(cTSPartModifierEntry *self, void *);
};

} // namespace nTSCASCore
