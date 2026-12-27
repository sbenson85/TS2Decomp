#pragma once
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinMaterialOverride.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nTSCASCore::cTSMeshOverlayEntry (0xf8 bytes, RVAs 1.18.0.187): Create-a-Sim mesh overlay resource entry (hair/mask/
// accessory overlays with skin/hair tone, category, bin, coat color, 4 mesh/mask resource keys, and material overrides).
//
// Standalone shape (docs/standalone-shape.md): real 4-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0x00: nTSCASCore::cTSSkinBase (3 faces: +0 cITSSkinEntryBase 0xe8a2fc, +4 cITSBinableResource 0xe8a380,
//          +8 cIGZSelfDescribing 0xe8a394)
//   +0x78: nTSCASCore::cITSMeshOverlayEntry : cIGZUnknown (vtable 0xe8a3ac, 16 slots; IID 0x0c1fe23e)
//
// Constructor 0xb71e40 and destructor 0xb72980 are hooked via placement-new / direct-dtor adapters so the factory
// (0xb76970) constructs every cTSMeshOverlayEntry with our compiler-emitted vtables. FindOrAddResourceKey (0xb7ae80)
// is hooked for the 10 other unreplaced CAS classes that call it. All own virtual slots, adjustor thunks, and
// mesh-overlay-only helpers are referenced only by the unused game vtables / our own methods and are trapped under the
// ctor/dtor hooks.

namespace nTSCASCore {

// Context/out vectors use GZServiceAllocator (0x1d1370, 0xb61520); mOverrides below uses std::allocator (0x14c060, 0xb73f30).
using ResourceKeyVector = std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>>;
using MaterialOverrideList = std::vector<cITSSkinMaterialOverride *, GZServiceAllocator<cITSSkinMaterialOverride *>>;

// 0xb7ae80 (__cdecl): finds *key in *keys (linear 16-byte compare), appending it if absent, and returns its index
// (returns 0 if keys is null).
uint32_t __cdecl FindOrAddResourceKey(const cGZPersistResourceKey *key, ResourceKeyVector *keys);

// nTSCASCore::cITSMeshOverlayEntry (IID 0x0c1fe23e): 16-slot face at +0x78 on cTSMeshOverlayEntry.
class cITSMeshOverlayEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0x0c1fe23e;

    virtual cITSSkinEntryBase *GetSkinEntryBase() = 0;               // slot 3 (ret 0, eax = this - 0x78)
    virtual uint32_t GetSubtype() = 0;                               // slot 4 (ret 0, eax)
    virtual const cGZPersistResourceKey *GetFamily() = 0;            // slot 5 (ret 0, eax = &mFamily)
    virtual uint32_t GetBin() = 0;                                   // slot 6 (ret 0, eax)
    virtual const cGZPersistResourceKey *GetSkinTone() = 0;          // slot 7 (ret 0, eax)
    virtual const cGZPersistResourceKey *GetHairTone() = 0;          // slot 8 (ret 0, eax)
    virtual uint32_t GetCoatColor() = 0;                             // slot 9 (ret 0, eax)
    virtual uint16_t GetCategory() = 0;                              // slot 10 (ret 0, ax)
    virtual cGZPersistResourceKey GetResourceKey() = 0;              // slot 11 (ret 4, hidden out-ptr)
    virtual cGZPersistResourceKey GetShapeKey() = 0;                 // slot 12 (ret 4, hidden out-ptr)
    virtual cGZPersistResourceKey GetMaskResourceKey() = 0;          // slot 13 (ret 4, hidden out-ptr)
    virtual cGZPersistResourceKey GetMaskShapeKey() = 0;             // slot 14 (ret 4, hidden out-ptr)
    virtual void GetMaterialOverrides(MaterialOverrideList &out) = 0; // slot 15 (ret 4)
};

class cTSMeshOverlayEntry : public cTSSkinBase, public cITSMeshOverlayEntry {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe8a2fc;        // +0x00 cITSSkinEntryBase (32 slots)
    static constexpr uint32_t kBinableVTable = 0xe8a380;        // +0x04 cITSBinableResource (4 slots)
    static constexpr uint32_t kSelfDescribingVTable = 0xe8a394; // +0x08 cIGZSelfDescribing (5 slots)
    static constexpr uint32_t kMeshOverlayVTable = 0xe8a3ac;    // +0x78 cITSMeshOverlayEntry (16 slots)

    static constexpr uint32_t kSkinTypeMeshOverlay = 5;

    cTSMeshOverlayEntry();           // 0xb71e40
    ~cTSMeshOverlayEntry() override; // 0xb72980; deleting destructor slot 30 (0xb72fb0)

    // cIGZUnknown (overridden across all 4 faces so compiler emits +4, +8, +0x78 adjustor thunks)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7b9f0 (+4 0xb7ba21, +8 0xb7ba29, +0x78 0xb7ba31)
    uint32_t AddRef() override;                             // slot 1, forwards to cTSSkinBase::AddRef
    uint32_t Release() override;                            // slot 2, forwards to cTSSkinBase::Release

    // cITSSkinEntryBase overrides (+0 face)
    const cGZPersistResourceKey *GetFamily() override; // +0 slot 17 & +0x78 slot 5 (emits -0x78 adjustor thunk)
    void WriteToPropertySet(cIGZPropertySetString *props, void *context) override; // slot 28, 0xb77240
    void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                             cIGZPersistDBSegment *segment) override;              // slot 29, 0xb7e730
    void CopyFrom(cITSSkinEntryBase *source) override;                             // slot 31, 0xb75e80

    // cITSMeshOverlayEntry (+0x78 face, slots 3..15; slot 5 GetFamily declared above)
    cITSSkinEntryBase *GetSkinEntryBase() override;              // slot 3, 0x2b6ed0 (folded, verified)
    uint32_t GetSubtype() override;                              // slot 4, 0x1457d0 (4B folded, verified)
    uint32_t GetBin() override;                                  // slot 6, 0x15e970 (4B folded, verified)
    const cGZPersistResourceKey *GetSkinTone() override;         // slot 7, 0x18ea60 (4B folded)
    const cGZPersistResourceKey *GetHairTone() override;         // slot 8, 0x23e5c0 (4B folded)
    uint32_t GetCoatColor() override;                            // slot 9, 0x147770 (4B folded, verified)
    uint16_t GetCategory() override;                             // slot 10, 0xb74900
    cGZPersistResourceKey GetResourceKey() override;             // slot 11, 0x1547e0 (14B folded, unhooked)
    cGZPersistResourceKey GetShapeKey() override;                // slot 12, 0xb82180
    cGZPersistResourceKey GetMaskResourceKey() override;         // slot 13, 0xb7af00
    cGZPersistResourceKey GetMaskShapeKey() override;            // slot 14, 0xb7af10
    void GetMaterialOverrides(MaterialOverrideList &out) override; // slot 15, 0xb7af20

    // Non-virtual setters and override helper
    void SetSkinTone(const cGZPersistResourceKey &key) { mSkinTone = key; }       // 0xb81c80 (folded, verified)
    void SetHairTone(const cGZPersistResourceKey &key) { mHairTone = key; }       // 0xb81970 (folded, verified)
    void SetBin(uint32_t bin) { mBin = bin; }                                     // 0x739a30 (folded, unhooked)
    void SetCategory(uint16_t category) { mCategory = category; }                 // 0xb81780
    void SetCoatColor(uint32_t coatColor) { mCoatColor = coatColor; }             // 0x470710 (folded, verified)
    void SetSubtype(uint32_t subtype) { mSubtype = subtype; }                     // 0x4a71d0 (folded, unhooked)
    void SetResourceKey(const cGZPersistResourceKey &key) { mResourceKey = key; } // 0xb81c90
    void SetShapeKey(const cGZPersistResourceKey &key) { mShapeKey = key; }       // 0xb81cc0
    void SetMaskResourceKey(const cGZPersistResourceKey &key) { mMaskResourceKey = key; } // 0xb81a50
    void SetMaskShapeKey(const cGZPersistResourceKey &key) { mMaskShapeKey = key; }       // 0xb81a70
    void AddMaterialOverride(cITSSkinMaterialOverride *overrideEntry);                    // 0xb73f30

    // Fields (+0x00..+0x77 is cTSSkinBase, +0x78..+0x7b is cITSMeshOverlayEntry vptr; public to match cTSSkinBase and
    // offsetof checks; mOverrides uses default std::allocator per 0x14c060/0xb73f30)
    cGZPersistResourceKey mSkinTone;                                  // +0x7c (0x10 bytes)
    cGZPersistResourceKey mHairTone;                                  // +0x8c (0x10 bytes)
    uint32_t mBin;                                                    // +0x9c
    uint16_t mCategory;                                               // +0xa0 (2 bytes padding at +0xa2..+0xa3)
    uint32_t mCoatColor;                                              // +0xa4
    uint32_t mSubtype;                                                // +0xa8
    cGZPersistResourceKey mResourceKey;                               // +0xac (0x10 bytes)
    cGZPersistResourceKey mShapeKey;                                  // +0xbc (0x10 bytes)
    cGZPersistResourceKey mMaskResourceKey;                           // +0xcc (0x10 bytes)
    cGZPersistResourceKey mMaskShapeKey;                              // +0xdc (0x10 bytes)
    std::vector<cRZAutoRefCount<cITSSkinMaterialOverride>> mOverrides; // +0xec (0x0c bytes)
};

static_assert(sizeof(cTSMeshOverlayEntry) == 0xf8, "cTSMeshOverlayEntry size");
static_assert(offsetof(cTSMeshOverlayEntry, mSkinTone) == 0x7c);
static_assert(offsetof(cTSMeshOverlayEntry, mHairTone) == 0x8c);
static_assert(offsetof(cTSMeshOverlayEntry, mBin) == 0x9c);
static_assert(offsetof(cTSMeshOverlayEntry, mCategory) == 0xa0);
static_assert(offsetof(cTSMeshOverlayEntry, mCoatColor) == 0xa4);
static_assert(offsetof(cTSMeshOverlayEntry, mSubtype) == 0xa8);
static_assert(offsetof(cTSMeshOverlayEntry, mResourceKey) == 0xac);
static_assert(offsetof(cTSMeshOverlayEntry, mShapeKey) == 0xbc);
static_assert(offsetof(cTSMeshOverlayEntry, mMaskResourceKey) == 0xcc);
static_assert(offsetof(cTSMeshOverlayEntry, mMaskShapeKey) == 0xdc);
static_assert(offsetof(cTSMeshOverlayEntry, mOverrides) == 0xec);

// Non-virtual RVA hook adapters for ctor/dtor (docs/standalone-shape.md step 6).
struct cTSMeshOverlayEntryAdapters {
    static cTSMeshOverlayEntry *__fastcall Construct(cTSMeshOverlayEntry *memory, void *);
    static void __fastcall Destruct(cTSMeshOverlayEntry *self, void *);
};

} // namespace nTSCASCore
