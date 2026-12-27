#pragma once
#include "cas/cTSSkinBase.h"

#include <cstddef>
#include <cstdint>

// nTSCASCore::cTSPartBodyOptionEntry (0x90 bytes, RVAs 1.18.0.187): Create-a-Sim body option resource entry
// (skeleton resource key and body option subtype).
//
// Standalone shape (docs/standalone-shape.md): real 4-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0x00: nTSCASCore::cTSSkinBase (3 faces: +0 cITSSkinEntryBase 0xe89fa4, +4 cITSBinableResource 0xe8a028,
//          +8 cIGZSelfDescribing 0xe8a03c)
//   +0x78: nTSCASCore::cITSPartBodyOptionEntry : cIGZUnknown (vtable 0xe8a054, 7 slots; IID 0xd1954459)
//
// Constructor 0xb71ff0 and destructor 0xb729e0 are hooked via placement-new / direct-dtor adapters so the factory
// (0xb76970) constructs every cTSPartBodyOptionEntry with our compiler-emitted vtables. All own virtual slots and
// adjustor thunks are referenced only by the unused game vtables and are trapped under the ctor/dtor hooks.

namespace nTSCASCore {

// nTSCASCore::cITSPartBodyOptionEntry (IID 0xd1954459): 7-slot face at +0x78 on cTSPartBodyOptionEntry.
class cITSPartBodyOptionEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0xd1954459;

    virtual cITSSkinEntryBase *GetSkinEntryBase() = 0;     // slot 3 (ret 0, eax = this - 0x78)
    virtual uint32_t GetSubtype() = 0;                     // slot 4 (ret 0, eax)
    virtual const cGZPersistResourceKey *GetSkelKey() = 0; // slot 5 (ret 0, eax = &mSkelKey)
    virtual const cGZPersistResourceKey *GetFamily() = 0;  // slot 6 (ret 0, eax = &mFamily)
};

class cTSPartBodyOptionEntry : public cTSSkinBase, public cITSPartBodyOptionEntry {
public:
    static constexpr uint32_t kClassId = 0xd1954460; // concrete class IID matched by QueryInterface (0xb7ba90)

    static constexpr uint32_t kPrimaryVTable = 0xe89fa4;        // +0x00 cITSSkinEntryBase (32 slots)
    static constexpr uint32_t kBinableVTable = 0xe8a028;        // +0x04 cITSBinableResource (4 slots)
    static constexpr uint32_t kSelfDescribingVTable = 0xe8a03c; // +0x08 cIGZSelfDescribing (5 slots)
    static constexpr uint32_t kPartBodyOptionVTable = 0xe8a054; // +0x78 cITSPartBodyOptionEntry (7 slots)

    static constexpr uint32_t kSkinTypeBodyOption = 10;

    cTSPartBodyOptionEntry();           // 0xb71ff0
    ~cTSPartBodyOptionEntry() override; // 0xb729e0; deleting destructor slot 30 (0xb73010)

    // cIGZUnknown (overridden across all 4 faces so compiler emits +4, +8, +0x78 adjustor thunks)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7ba90 (+4 0xb7bad8, +8 0xb7bae0, +0x78 0xb7bae8)
    uint32_t AddRef() override;                             // slot 1, forwards to cTSSkinBase::AddRef
    uint32_t Release() override;                            // slot 2, forwards to cTSSkinBase::Release

    // cITSSkinEntryBase overrides (+0 face)
    const cGZPersistResourceKey *GetFamily() override; // +0 slot 17 & +0x78 slot 6 (emits -0x78 adjustor thunk)
    void WriteToPropertySet(cIGZPropertySetString *props, void *context) override; // slot 28, 0xb77e60
    void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                             cIGZPersistDBSegment *segment) override;              // slot 29, 0xb7f4c0
    void CopyFrom(cITSSkinEntryBase *source) override;                             // slot 31, 0xb76160

    // cITSPartBodyOptionEntry (+0x78 face, slots 3..5; slot 6 GetFamily declared above)
    cITSSkinEntryBase *GetSkinEntryBase() override;     // slot 3, 0x2b6ed0 (folded, verified)
    uint32_t GetSubtype() override;                     // slot 4, 0x149d00 (4B folded, verified)
    const cGZPersistResourceKey *GetSkelKey() override; // slot 5, 0x18ea60 (4B folded, verified)

    // Non-virtual setters (folded bodies, unhooked)
    void SetSkelKey(const cGZPersistResourceKey &key) { mSkelKey = key; } // 0xb81c80 (folded, verified)
    void SetSubtype(uint32_t subtype) { mSubtype = subtype; }             // 0x230b00 (13B folded, unhooked)

    // Fields (+0x00..+0x77 is cTSSkinBase, +0x78..+0x7b is cITSPartBodyOptionEntry vptr)
    cGZPersistResourceKey mSkelKey; // +0x7c (0x10 bytes)
    uint32_t mSubtype;              // +0x8c
};

static_assert(sizeof(cTSPartBodyOptionEntry) == 0x90, "cTSPartBodyOptionEntry size");
static_assert(offsetof(cTSPartBodyOptionEntry, mSkelKey) == 0x7c);
static_assert(offsetof(cTSPartBodyOptionEntry, mSubtype) == 0x8c);

// Non-virtual RVA hook adapters for ctor/dtor (docs/standalone-shape.md step 6).
struct cTSPartBodyOptionEntryAdapters {
    static cTSPartBodyOptionEntry *__fastcall Construct(cTSPartBodyOptionEntry *memory, void *);
    static void __fastcall Destruct(cTSPartBodyOptionEntry *self, void *);
};

} // namespace nTSCASCore
