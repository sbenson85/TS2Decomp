#pragma once
#include "cas/cTSSkinBase.h"

#include <cstddef>
#include <cstdint>

// nTSCASCore::cTSPartNeutralEntry (0x8c bytes, RVAs 1.18.0.187): Create-a-Sim neutral face/part resource entry (base
// skin entry fields plus shape resource key).
//
// Standalone shape (docs/standalone-shape.md): real 4-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0x00: nTSCASCore::cTSSkinBase (3 faces: +0 cITSSkinEntryBase 0xe89c48, +4 cITSBinableResource 0xe89ccc,
//          +8 cIGZSelfDescribing 0xe89ce0)
//   +0x78: nTSCASCore::cITSPartNeutralEntry : cIGZUnknown (vtable 0xe89cf8, 5 slots; IID 0x6c93b561)
//
// Constructor 0xb72150 and destructor 0xb72a90 are hooked via placement-new / direct-dtor adapters so the factory
// (0xb76970) constructs every cTSPartNeutralEntry with our compiler-emitted vtables. All own virtual slots and adjustor
// thunks (0xb7bb40, 0xb7bb71, 0xb7bb79, 0xb7bb81, 0xb78700, 0xb73070, 0xb76360) are referenced only by the unused game
// vtables and are trapped under the ctor hook. Shared ReadFromPropertySet (0xb7fd40) is referenced only by this class
// and cTSPartRegionMaskEntry and is trapped under both ctor hooks.

namespace nTSCASCore {

// nTSCASCore::cITSPartNeutralEntry (IID 0x6c93b561): 5-slot face at +0x78 on cTSPartNeutralEntry.
class cITSPartNeutralEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0x6c93b561;

    virtual cITSSkinEntryBase *GetSkinEntryBase() = 0;      // slot 3 (ret 0, eax = this - 0x78)
    virtual const cGZPersistResourceKey *GetShapeKey() = 0; // slot 4 (ret 0, eax = &mShapeKey)
};

class cTSPartNeutralEntry : public cTSSkinBase, public cITSPartNeutralEntry {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe89c48;        // +0x00 cITSSkinEntryBase (32 slots)
    static constexpr uint32_t kBinableVTable = 0xe89ccc;        // +0x04 cITSBinableResource (4 slots)
    static constexpr uint32_t kSelfDescribingVTable = 0xe89ce0; // +0x08 cIGZSelfDescribing (5 slots)
    static constexpr uint32_t kPartNeutralVTable = 0xe89cf8;    // +0x78 cITSPartNeutralEntry (5 slots)

    static constexpr uint32_t kSkinTypePartNeutral = 6;

    cTSPartNeutralEntry();           // 0xb72150
    ~cTSPartNeutralEntry() override; // 0xb72a90; deleting destructor slot 30 (0xb73070)

    // cIGZUnknown (overridden across all 4 faces so compiler emits +4, +8, +0x78 adjustor thunks)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7bb40 (+4 0xb7bb71, +8 0xb7bb79, +0x78 0xb7bb81)
    uint32_t AddRef() override;                             // slot 1, forwards to cTSSkinBase::AddRef
    uint32_t Release() override;                            // slot 2, forwards to cTSSkinBase::Release

    // cITSSkinEntryBase overrides (+0 face)
    void WriteToPropertySet(cIGZPropertySetString *props, void *context) override; // slot 28, 0xb78700
    void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                             cIGZPersistDBSegment *segment) override;              // slot 29, 0xb7fd40 (shared)
    void CopyFrom(cITSSkinEntryBase *source) override;                             // slot 31, 0xb76360

    // cITSPartNeutralEntry (+0x78 face, slots 3..4)
    cITSSkinEntryBase *GetSkinEntryBase() override;      // slot 3 (shared body 0x2b6ed0)
    const cGZPersistResourceKey *GetShapeKey() override; // slot 4 (shared body 0x18ea60)

    // Non-virtual setter
    void SetShapeKey(const cGZPersistResourceKey &key) { mShapeKey = key; } // shared body 0xb81c80

    // Fields (+0x00..+0x77 is cTSSkinBase, +0x78..+0x7b is cITSPartNeutralEntry vptr)
    cGZPersistResourceKey mShapeKey; // +0x7c (0x10 bytes)
};

static_assert(sizeof(cTSPartNeutralEntry) == 0x8c, "cTSPartNeutralEntry size");
static_assert(offsetof(cTSPartNeutralEntry, mShapeKey) == 0x7c);

// Non-virtual RVA hook adapters for ctor/dtor (docs/standalone-shape.md step 6).
struct cTSPartNeutralEntryAdapters {
    static cTSPartNeutralEntry *__fastcall Construct(cTSPartNeutralEntry *memory, void *);
    static void __fastcall Destruct(cTSPartNeutralEntry *self, void *);
};

} // namespace nTSCASCore
