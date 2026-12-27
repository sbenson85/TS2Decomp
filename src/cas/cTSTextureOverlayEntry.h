#pragma once
#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector, FindOrAddResourceKey
#include "cas/cTSSkinBase.h"

#include <cstddef>
#include <cstdint>

// nTSCASCore::cTSTextureOverlayEntry (0xd0 bytes, RVAs 1.18.0.187): Create-a-Sim texture overlay resource entry
// (makeup/eyes/brows/stubble/markings with skin/hair tone, layer, bin, category, coat color, subtype, and material /
// mask material keys).
//
// Standalone shape (docs/standalone-shape.md): real 4-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0x00: nTSCASCore::cTSSkinBase (3 faces: +0 cITSSkinEntryBase 0xe8a210, +4 cITSBinableResource 0xe8a294,
//          +8 cIGZSelfDescribing 0xe8a2a8)
//   +0x78: nTSCASCore::cITSTextureOverlayEntry : cIGZUnknown (vtable 0xe8a2c0, 14 slots; IID 0x2c1fd89d)
//
// Constructor 0xb727f0 and destructor 0xb72e30 are hooked via placement-new / direct-dtor adapters so the factory
// (0xb76970) constructs every cTSTextureOverlayEntry with our compiler-emitted vtables. All own virtual slots,
// adjustor thunks, and texture-overlay-only helpers (0xb7bdc0, 0xb7bdf1, 0xb7bdf9, 0xb7be01, 0xb79a10, 0xb81020,
// 0xb731a0, 0xb76860, 0xb817a0) are referenced only by unused game vtables or our own methods and are trapped under
// the ctor hook.

namespace nTSCASCore {

// nTSCASCore::cITSTextureOverlayEntry (IID 0x2c1fd89d): 14-slot face at +0x78 on cTSTextureOverlayEntry.
class cITSTextureOverlayEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0x2c1fd89d;

    virtual cITSSkinEntryBase *GetSkinEntryBase() = 0;      // slot 3 (ret 0, eax = this - 0x78)
    virtual uint32_t GetSubtype() = 0;                      // slot 4 (ret 0, eax)
    virtual const cGZPersistResourceKey *GetFamily() = 0;   // slot 5 (ret 0, eax = &mFamily)
    virtual uint32_t GetLayer() = 0;                        // slot 6 (ret 0, eax)
    virtual uint32_t GetBin() = 0;                          // slot 7 (ret 0, eax)
    virtual const cGZPersistResourceKey *GetSkinTone() = 0; // slot 8 (ret 0, eax = &mSkinTone)
    virtual const cGZPersistResourceKey *GetHairTone() = 0; // slot 9 (ret 0, eax = &mHairTone)
    virtual uint32_t GetCoatColor() = 0;                    // slot 10 (ret 0, eax)
    virtual cGZPersistResourceKey GetMaterialKey() = 0;     // slot 11 (ret 4, hidden out-ptr)
    virtual cGZPersistResourceKey GetMaskMaterialKey() = 0; // slot 12 (ret 4, hidden out-ptr)
    virtual uint16_t GetCategory() = 0;                     // slot 13 (ret 0, ax)
};

class cTSTextureOverlayEntry : public cTSSkinBase, public cITSTextureOverlayEntry {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe8a210;        // +0x00 cITSSkinEntryBase (32 slots)
    static constexpr uint32_t kBinableVTable = 0xe8a294;        // +0x04 cITSBinableResource (4 slots)
    static constexpr uint32_t kSelfDescribingVTable = 0xe8a2a8; // +0x08 cIGZSelfDescribing (5 slots)
    static constexpr uint32_t kTextureOverlayVTable = 0xe8a2c0; // +0x78 cITSTextureOverlayEntry (14 slots)

    static constexpr uint32_t kSkinTypeTextureOverlay = 4;

    cTSTextureOverlayEntry();           // 0xb727f0
    ~cTSTextureOverlayEntry() override; // 0xb72e30; deleting destructor slot 30 (0xb731a0)

    // cIGZUnknown (overridden across all 4 faces so compiler emits +4, +8, +0x78 adjustor thunks)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7bdc0 (+4 0xb7bdf1, +8 0xb7bdf9, +0x78 0xb7be01)
    uint32_t AddRef() override;                             // slot 1, forwards to cTSSkinBase::AddRef
    uint32_t Release() override;                            // slot 2, forwards to cTSSkinBase::Release

    // cITSSkinEntryBase overrides (+0 face)
    const cGZPersistResourceKey *GetFamily() override; // +0 slot 17 & +0x78 slot 5 (emits -0x78 adjustor thunk)
    void WriteToPropertySet(cIGZPropertySetString *props, void *context) override; // slot 28, 0xb79a10
    void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                             cIGZPersistDBSegment *segment) override;              // slot 29, 0xb81020
    void CopyFrom(cITSSkinEntryBase *source) override;                             // slot 31, 0xb76860

    // cITSTextureOverlayEntry (+0x78 face, slots 3..13; slot 5 GetFamily declared above)
    cITSSkinEntryBase *GetSkinEntryBase() override;      // slot 3, 0x2b6ed0 (folded, verified)
    uint32_t GetSubtype() override;                      // slot 4, 0x1e0950 (4B folded, verified)
    uint32_t GetLayer() override;                        // slot 6, 0x15e970 (4B folded, verified)
    uint32_t GetBin() override;                          // slot 7, 0x15f390 (4B folded, verified)
    const cGZPersistResourceKey *GetSkinTone() override; // slot 8, 0x18ea60 (4B folded)
    const cGZPersistResourceKey *GetHairTone() override; // slot 9, 0x23e5c0 (4B folded)
    uint32_t GetCoatColor() override;                    // slot 10, 0x16e970 (4B folded, verified)
    cGZPersistResourceKey GetMaterialKey() override;     // slot 11, 0x4a4060 (14B folded, unhooked)
    cGZPersistResourceKey GetMaskMaterialKey() override; // slot 12, 0x4bcd20 (14B folded, unhooked)
    uint16_t GetCategory() override;                     // slot 13, 0x229e40 (5B folded, unhooked)

    // Non-virtual setters
    void SetSkinTone(const cGZPersistResourceKey &key) { mSkinTone = key; }               // 0xb81c80 (folded, verified)
    void SetHairTone(const cGZPersistResourceKey &key) { mHairTone = key; }               // 0xb81970 (folded, verified)
    void SetLayer(uint32_t layer) { mLayer = layer; }                                     // 0x739a30 (folded, verified)
    void SetBin(uint32_t bin) { mBin = bin; }                                             // 0x739b90 (folded, unhooked)
    void SetCategory(uint16_t category) { mCategory = category; }                         // 0xb817a0 (callers-trapped)
    void SetMaterialKey(const cGZPersistResourceKey &key) { mMaterialKey = key; }         // 0xb81a90 (shared w/ cTSSkinEntry)
    void SetMaskMaterialKey(const cGZPersistResourceKey &key) { mMaskMaterialKey = key; } // 0xb81a30 (folded, verified)
    void SetSubtype(uint32_t subtype) { mSubtype = subtype; }                             // 0xb81ce0 (folded, unhooked)
    void SetCoatColor(uint32_t coatColor) { mCoatColor = coatColor; }                     // 0xb81b30 (folded, unhooked)

    // Fields (+0x00..+0x77 is cTSSkinBase, +0x78..+0x7b is cITSTextureOverlayEntry vptr; public to match cTSSkinBase
    // and offsetof checks)
    cGZPersistResourceKey mSkinTone;        // +0x7c (0x10 bytes)
    cGZPersistResourceKey mHairTone;        // +0x8c (0x10 bytes)
    uint32_t mLayer;                        // +0x9c
    uint32_t mBin;                          // +0xa0
    uint16_t mCategory;                     // +0xa4 (2 bytes padding at +0xa6..+0xa7)
    cGZPersistResourceKey mMaterialKey;     // +0xa8 (0x10 bytes)
    cGZPersistResourceKey mMaskMaterialKey; // +0xb8 (0x10 bytes)
    uint32_t mSubtype;                      // +0xc8
    uint32_t mCoatColor;                    // +0xcc
};

static_assert(sizeof(cTSTextureOverlayEntry) == 0xd0, "cTSTextureOverlayEntry size");
static_assert(offsetof(cTSTextureOverlayEntry, mSkinTone) == 0x7c);
static_assert(offsetof(cTSTextureOverlayEntry, mHairTone) == 0x8c);
static_assert(offsetof(cTSTextureOverlayEntry, mLayer) == 0x9c);
static_assert(offsetof(cTSTextureOverlayEntry, mBin) == 0xa0);
static_assert(offsetof(cTSTextureOverlayEntry, mCategory) == 0xa4);
static_assert(offsetof(cTSTextureOverlayEntry, mMaterialKey) == 0xa8);
static_assert(offsetof(cTSTextureOverlayEntry, mMaskMaterialKey) == 0xb8);
static_assert(offsetof(cTSTextureOverlayEntry, mSubtype) == 0xc8);
static_assert(offsetof(cTSTextureOverlayEntry, mCoatColor) == 0xcc);

// Non-virtual RVA hook adapters for ctor/dtor (docs/standalone-shape.md step 6).
struct cTSTextureOverlayEntryAdapters {
    static cTSTextureOverlayEntry *__fastcall Construct(cTSTextureOverlayEntry *memory, void *);
    static void __fastcall Destruct(cTSTextureOverlayEntry *self, void *);
};

} // namespace nTSCASCore
