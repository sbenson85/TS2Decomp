#pragma once
#include "cas/cTSSkinBase.h"

#include <cstddef>
#include <cstdint>

// nTSCASCore::cTSPartRegionMaskEntry (0x8c bytes, RVAs 1.18.0.187): Create-a-Sim face/part region mask resource entry
// (base skin entry fields plus shape resource key).
//
// Standalone shape (docs/standalone-shape.md): real 4-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0x00: nTSCASCore::cTSSkinBase (3 faces: +0 cITSSkinEntryBase 0xe89d10, +4 cITSBinableResource 0xe89d94,
//          +8 cIGZSelfDescribing 0xe89da8)
//   +0x78: nTSCASCore::cITSPartRegionMaskEntry : cIGZUnknown (vtable 0xe89dc0, 6 slots; IID 0x6c93bf64)
//
// Constructor 0xb721c0 and destructor 0xb72ab0 are hooked via placement-new / direct-dtor adapters so the factory
// (0xb76970) constructs every cTSPartRegionMaskEntry with our compiler-emitted vtables. All own virtual slots and
// adjustor thunks (0xb7bb90, 0xb7bbc1, 0xb7bbc9, 0xb7bbd1, 0xb78820, 0xb730a0, 0xb763e0) are referenced only by the
// unused game vtables and are trapped under the ctor hook. Shared ReadFromPropertySet (0xb7fd40) is referenced only by
// cTSPartNeutralEntry and this class and is trapped under both ctor hooks.

namespace nTSCASCore {

// nTSCASCore::cITSPartRegionMaskEntry (IID 0x6c93bf64): 6-slot face at +0x78 on cTSPartRegionMaskEntry.
class cITSPartRegionMaskEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0x6c93bf64;

    virtual cITSSkinEntryBase *GetSkinEntryBase() = 0;      // slot 3 (ret 0, eax = this - 0x78)
    virtual const cGZPersistResourceKey *GetShapeKey() = 0; // slot 4 (ret 0, eax = &mShapeKey)
    virtual const cGZPersistResourceKey *GetFamily() = 0;   // slot 5 (ret 0, eax = &mFamily)
};

class cTSPartRegionMaskEntry : public cTSSkinBase, public cITSPartRegionMaskEntry {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe89d10;        // +0x00 cITSSkinEntryBase (32 slots)
    static constexpr uint32_t kBinableVTable = 0xe89d94;        // +0x04 cITSBinableResource (4 slots)
    static constexpr uint32_t kSelfDescribingVTable = 0xe89da8; // +0x08 cIGZSelfDescribing (5 slots)
    static constexpr uint32_t kPartRegionMaskVTable = 0xe89dc0; // +0x78 cITSPartRegionMaskEntry (6 slots)

    static constexpr uint32_t kSkinTypePartRegionMask = 7;

    cTSPartRegionMaskEntry();           // 0xb721c0
    ~cTSPartRegionMaskEntry() override; // 0xb72ab0; deleting destructor slot 30 (0xb730a0)

    // cIGZUnknown (overridden across all 4 faces so compiler emits +4, +8, +0x78 adjustor thunks)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7bb90 (+4 0xb7bbc1, +8 0xb7bbc9, +0x78 0xb7bbd1)
    uint32_t AddRef() override;                             // slot 1, forwards to cTSSkinBase::AddRef
    uint32_t Release() override;                            // slot 2, forwards to cTSSkinBase::Release

    // cITSSkinEntryBase overrides (+0 face)
    const cGZPersistResourceKey *GetFamily() override; // +0 slot 17 & +0x78 slot 5 (emits -0x78 adjustor thunk)
    void WriteToPropertySet(cIGZPropertySetString *props, void *context) override; // slot 28, 0xb78820
    void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                             cIGZPersistDBSegment *segment) override;              // slot 29, 0xb7fd40 (shared)
    void CopyFrom(cITSSkinEntryBase *source) override;                             // slot 31, 0xb763e0

    // cITSPartRegionMaskEntry (+0x78 face, slots 3..5; slot 5 GetFamily declared above)
    cITSSkinEntryBase *GetSkinEntryBase() override;      // slot 3 (shared body 0x2b6ed0)
    const cGZPersistResourceKey *GetShapeKey() override; // slot 4 (shared body 0x18ea60)

    // Non-virtual setter
    void SetShapeKey(const cGZPersistResourceKey &key) { mShapeKey = key; } // shared body 0xb81c80

    // Fields (+0x00..+0x77 is cTSSkinBase, +0x78..+0x7b is cITSPartRegionMaskEntry vptr)
    cGZPersistResourceKey mShapeKey; // +0x7c (0x10 bytes)
};

static_assert(sizeof(cTSPartRegionMaskEntry) == 0x8c, "cTSPartRegionMaskEntry size");
static_assert(offsetof(cTSPartRegionMaskEntry, mShapeKey) == 0x7c);

// Non-virtual RVA hook adapters for ctor/dtor (docs/standalone-shape.md step 6).
struct cTSPartRegionMaskEntryAdapters {
    static cTSPartRegionMaskEntry *__fastcall Construct(cTSPartRegionMaskEntry *memory, void *);
    static void __fastcall Destruct(cTSPartRegionMaskEntry *self, void *);
};

} // namespace nTSCASCore
