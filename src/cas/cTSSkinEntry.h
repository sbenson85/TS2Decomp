#pragma once
#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector, MaterialOverrideList, FindOrAddResourceKey
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinMaterialOverride.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nTSCASCore::cTSSkinEntry (0xd4 bytes, RVAs 1.18.0.187): Create-a-Sim skin/outfit resource entry (skin/hair tone,
// category, shoe, fitness, resource/shape keys, and material overrides).
//
// Standalone shape (docs/standalone-shape.md): real 4-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0x00: nTSCASCore::cTSSkinBase (3 faces: +0 cITSSkinEntryBase 0xe8a3f0, +4 cITSBinableResource 0xe8a474,
//          +8 cIGZSelfDescribing 0xe8a488)
//   +0x78: nTSCASCore::cITSSkinEntry : cIGZUnknown (vtable 0xe8a4a0, 14 slots; IID 0xebcf3e20)
//
// Constructor 0xb72640 and destructor 0xb72d10 are hooked via placement-new / direct-dtor adapters so the factory
// (0xb76970) and unreplaced callers (0x71383e, 0xb9ac90, 0xba3e40) construct every cTSSkinEntry with our
// compiler-emitted vtables. Non-virtual helpers with external unreplaced callers (AddMaterialOverride 0xb73ff0,
// SetCategory 0xb81790, SetResourceKey 0xb81a90) are hooked directly. All own virtual slots and adjustor thunks
// (0xb7bcc0, 0xb7bcf1, 0xb7bcf9, 0xb7bd01, 0xb78fd0, 0xb80400, 0xb73120, 0xb76570, 0xb7af80, 0xb7aae0) are
// referenced only by unused game vtables and are trapped under the ctor hook.

namespace nTSCASCore {

// nTSCASCore::cITSSkinEntry (IID 0xebcf3e20): 14-slot face at +0x78 on cTSSkinEntry.
class cITSSkinEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0xebcf3e20;

    virtual cITSSkinEntryBase *GetSkinEntryBase() = 0;                // slot 3 (ret 0, eax = this - 0x78)
    virtual const cGZPersistResourceKey *GetFamily() = 0;             // slot 4 (ret 0, eax = &mFamily)
    virtual const cGZPersistResourceKey *GetSkinTone() = 0;           // slot 5 (ret 0, eax = &mSkinTone)
    virtual const cGZPersistResourceKey *GetHairTone() = 0;           // slot 6 (ret 0, eax = &mHairTone)
    virtual uint16_t GetCategory() = 0;                               // slot 7 (ret 0, ax)
    virtual uint32_t GetShoe() = 0;                                   // slot 8 (ret 0, eax)
    virtual uint32_t GetFitness() = 0;                                // slot 9 (ret 0, eax)
    virtual cGZPersistResourceKey GetResourceKey() = 0;               // slot 10 (ret 4, hidden out-ptr)
    virtual cGZPersistResourceKey GetShapeKey() = 0;                  // slot 11 (ret 4, hidden out-ptr)
    virtual void GetMaterialOverrides(MaterialOverrideList &out) = 0; // slot 12 (ret 4)
    virtual bool HasMaterialOverrides() = 0;                          // slot 13 (ret 0, al)
};

class cTSSkinEntry : public cTSSkinBase, public cITSSkinEntry {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe8a3f0;        // +0x00 cITSSkinEntryBase (32 slots)
    static constexpr uint32_t kBinableVTable = 0xe8a474;        // +0x04 cITSBinableResource (4 slots)
    static constexpr uint32_t kSelfDescribingVTable = 0xe8a488; // +0x08 cIGZSelfDescribing (5 slots)
    static constexpr uint32_t kSkinEntryVTable = 0xe8a4a0;      // +0x78 cITSSkinEntry (14 slots)

    static constexpr uint32_t kSkinTypeSkin = 1;

    cTSSkinEntry();           // 0xb72640
    ~cTSSkinEntry() override; // 0xb72d10; deleting destructor slot 30 (0xb73120)

    // cIGZUnknown (overridden across all 4 faces so compiler emits +4, +8, +0x78 adjustor thunks)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7bcc0 (+4 0xb7bcf1, +8 0xb7bcf9, +0x78 0xb7bd01)
    uint32_t AddRef() override;                             // slot 1, forwards to cTSSkinBase::AddRef
    uint32_t Release() override;                            // slot 2, forwards to cTSSkinBase::Release

    // cITSSkinEntryBase overrides (+0 face)
    const cGZPersistResourceKey *GetFamily() override; // +0 slot 17 & +0x78 slot 4 (emits -0x78 adjustor thunk)
    void WriteToPropertySet(cIGZPropertySetString *props, void *context) override; // slot 28, 0xb78fd0
    void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                             cIGZPersistDBSegment *segment) override;              // slot 29, 0xb80400
    void CopyFrom(cITSSkinEntryBase *source) override;                             // slot 31, 0xb76570

    // cITSSkinEntry (+0x78 face, slots 3..13; slot 4 GetFamily declared above)
    cITSSkinEntryBase *GetSkinEntryBase() override;                // slot 3, 0x2b6ed0 (folded, verified)
    const cGZPersistResourceKey *GetSkinTone() override;           // slot 5, 0x18ea60 (4B folded)
    const cGZPersistResourceKey *GetHairTone() override;           // slot 6, 0x23e5c0 (4B folded)
    uint16_t GetCategory() override;                               // slot 7, 0x450f80 (5B folded, unhooked)
    uint32_t GetShoe() override;                                   // slot 8, 0x15f390 (4B folded, verified)
    uint32_t GetFitness() override;                                // slot 9, 0x147770 (4B folded, verified)
    cGZPersistResourceKey GetResourceKey() override;               // slot 10, 0x4a4060 (14B folded, unhooked)
    cGZPersistResourceKey GetShapeKey() override;                  // slot 11, 0x4bcd20 (14B folded, unhooked)
    void GetMaterialOverrides(MaterialOverrideList &out) override; // slot 12, 0xb7af80
    bool HasMaterialOverrides() override;                          // slot 13, 0xb7aae0

    // Non-virtual setters and override helper (hooked where unreplaced game code calls them directly)
    void SetSkinTone(const cGZPersistResourceKey &key) { mSkinTone = key; } // 0xb81c80 (folded, verified)
    void SetHairTone(const cGZPersistResourceKey &key) { mHairTone = key; } // 0xb81970 (folded, verified)
    void SetCategory(uint16_t category);                                    // 0xb81790 (hooked)
    void SetShoe(uint32_t shoe) { mShoe = shoe; }                           // 0x739b90 (folded, unhooked)
    void SetFitness(uint32_t fitness) { mFitness = fitness; }               // 0x470710 (folded, verified)
    void SetResourceKey(const cGZPersistResourceKey &key);                  // 0xb81a90 (hooked)
    void SetShapeKey(const cGZPersistResourceKey &key) { mShapeKey = key; } // 0xb81a30 (folded, verified)
    void AddMaterialOverride(cITSSkinMaterialOverride *overrideEntry);      // 0xb73ff0 (hooked)

    // Fields (+0x00..+0x77 is cTSSkinBase, +0x78..+0x7b is cITSSkinEntry vptr; public to match cTSSkinBase and
    // offsetof checks; mOverrides uses default std::allocator per 0x14c060/0xb73ff0)
    cGZPersistResourceKey mSkinTone;                                   // +0x7c (0x10 bytes)
    cGZPersistResourceKey mHairTone;                                   // +0x8c (0x10 bytes)
    uint16_t mCategory;                                                // +0x9c (2 bytes padding at +0x9e..+0x9f)
    uint32_t mShoe;                                                    // +0xa0
    uint32_t mFitness;                                                 // +0xa4
    cGZPersistResourceKey mResourceKey;                                // +0xa8 (0x10 bytes)
    cGZPersistResourceKey mShapeKey;                                   // +0xb8 (0x10 bytes)
    std::vector<cRZAutoRefCount<cITSSkinMaterialOverride>> mOverrides; // +0xc8 (0x0c bytes)
};

static_assert(sizeof(cTSSkinEntry) == 0xd4, "cTSSkinEntry size");
static_assert(offsetof(cTSSkinEntry, mSkinTone) == 0x7c);
static_assert(offsetof(cTSSkinEntry, mHairTone) == 0x8c);
static_assert(offsetof(cTSSkinEntry, mCategory) == 0x9c);
static_assert(offsetof(cTSSkinEntry, mShoe) == 0xa0);
static_assert(offsetof(cTSSkinEntry, mFitness) == 0xa4);
static_assert(offsetof(cTSSkinEntry, mResourceKey) == 0xa8);
static_assert(offsetof(cTSSkinEntry, mShapeKey) == 0xb8);
static_assert(offsetof(cTSSkinEntry, mOverrides) == 0xc8);

// Non-virtual RVA hook adapters for ctor/dtor (docs/standalone-shape.md step 6).
struct cTSSkinEntryAdapters {
    static cTSSkinEntry *__fastcall Construct(cTSSkinEntry *memory, void *);
    static void __fastcall Destruct(cTSSkinEntry *self, void *);
};

} // namespace nTSCASCore
