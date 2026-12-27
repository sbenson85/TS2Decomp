#pragma once
#include "cas/cTSSkinBase.h"

#include <cstddef>
#include <cstdint>

// nTSCASCore::cTSPartArchetypeEntry (0x9c bytes, RVAs 1.18.0.187): Create-a-Sim face archetype resource entry
// (shape and skeleton resource keys).
//
// Standalone shape (docs/standalone-shape.md): real 4-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0x00: nTSCASCore::cTSSkinBase (3 faces: +0 cITSSkinEntryBase 0xe89ddc, +4 cITSBinableResource 0xe89e60,
//          +8 cIGZSelfDescribing 0xe89e74)
//   +0x78: nTSCASCore::cITSPartArchetypeEntry : cIGZUnknown (vtable 0xe89e8c, 7 slots; IID 0x8c93e358)
//
// Constructor 0xb71f60 and destructor 0xb729c0 are hooked via placement-new / direct-dtor adapters so the factory
// (0xb76970) constructs every cTSPartArchetypeEntry with our compiler-emitted vtables. All own virtual slots and
// adjustor thunks are referenced only by the unused game vtables and are trapped under the ctor/dtor hooks.

namespace nTSCASCore {

// nTSCASCore::cITSPartArchetypeEntry (IID 0x8c93e358): 7-slot face at +0x78 on cTSPartArchetypeEntry.
class cITSPartArchetypeEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0x8c93e358;

    virtual cITSSkinEntryBase *GetSkinEntryBase() = 0;      // slot 3 (ret 0, eax = this - 0x78)
    virtual const cGZPersistResourceKey *GetShapeKey() = 0; // slot 4 (ret 0, eax = &mShapeKey)
    virtual const cGZPersistResourceKey *GetSkelKey() = 0;  // slot 5 (ret 0, eax = &mSkelKey)
    virtual const cGZPersistResourceKey *GetFamily() = 0;   // slot 6 (ret 0, eax = &mFamily)
};

class cTSPartArchetypeEntry : public cTSSkinBase, public cITSPartArchetypeEntry {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe89ddc;        // +0x00 cITSSkinEntryBase (32 slots)
    static constexpr uint32_t kBinableVTable = 0xe89e60;        // +0x04 cITSBinableResource (4 slots)
    static constexpr uint32_t kSelfDescribingVTable = 0xe89e74; // +0x08 cIGZSelfDescribing (5 slots)
    static constexpr uint32_t kPartArchetypeVTable = 0xe89e8c;  // +0x78 cITSPartArchetypeEntry (7 slots)

    static constexpr uint32_t kSkinTypeFaceArchetype = 8;

    cTSPartArchetypeEntry();           // 0xb71f60
    ~cTSPartArchetypeEntry() override; // 0xb729c0; deleting destructor slot 30 (0xb72fe0)

    // cIGZUnknown (overridden across all 4 faces so compiler emits +4, +8, +0x78 adjustor thunks)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7ba40 (+4 0xb7ba71, +8 0xb7ba79, +0x78 0xb7ba81)
    uint32_t AddRef() override;                             // slot 1, forwards to cTSSkinBase::AddRef
    uint32_t Release() override;                            // slot 2, forwards to cTSSkinBase::Release

    // cITSSkinEntryBase overrides (+0 face)
    const cGZPersistResourceKey *GetFamily() override; // +0 slot 17 & +0x78 slot 6 (emits -0x78 adjustor thunk)
    void WriteToPropertySet(cIGZPropertySetString *props, void *context) override; // slot 28, 0xb77cd0
    void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                             cIGZPersistDBSegment *segment) override;              // slot 29, 0xb7f2a0
    void CopyFrom(cITSSkinEntryBase *source) override;                             // slot 31, 0xb760d0

    // cITSPartArchetypeEntry (+0x78 face, slots 3..5; slot 6 GetFamily declared above)
    cITSSkinEntryBase *GetSkinEntryBase() override;      // slot 3, 0x2b6ed0 (folded, verified)
    const cGZPersistResourceKey *GetShapeKey() override; // slot 4, 0x18ea60 (4B folded, verified)
    const cGZPersistResourceKey *GetSkelKey() override;  // slot 5, 0x23e5c0 (4B folded)

    // Non-virtual setters (folded onto verified bodies)
    void SetShapeKey(const cGZPersistResourceKey &key) { mShapeKey = key; } // 0xb81c80 (folded, verified)
    void SetSkelKey(const cGZPersistResourceKey &key) { mSkelKey = key; }   // 0xb81970 (folded, verified)

    // Fields (+0x00..+0x77 is cTSSkinBase, +0x78..+0x7b is cITSPartArchetypeEntry vptr)
    cGZPersistResourceKey mShapeKey; // +0x7c (0x10 bytes)
    cGZPersistResourceKey mSkelKey;  // +0x8c (0x10 bytes)
};

static_assert(sizeof(cTSPartArchetypeEntry) == 0x9c, "cTSPartArchetypeEntry size");
static_assert(offsetof(cTSPartArchetypeEntry, mShapeKey) == 0x7c);
static_assert(offsetof(cTSPartArchetypeEntry, mSkelKey) == 0x8c);

// Non-virtual RVA hook adapters for ctor/dtor (docs/standalone-shape.md step 6).
struct cTSPartArchetypeEntryAdapters {
    static cTSPartArchetypeEntry *__fastcall Construct(cTSPartArchetypeEntry *memory, void *);
    static void __fastcall Destruct(cTSPartArchetypeEntry *self, void *);
};

} // namespace nTSCASCore
