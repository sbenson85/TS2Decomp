#pragma once
#include "cas/cTSSkinBase.h"

#include <cstddef>
#include <cstdint>
#include <string>

// nTSCASCore::cTSSkinToneEntry (0x94 bytes, RVAs 1.18.0.187): Create-a-Sim skin tone resource entry (base skin entry
// fields plus preview texture/name string).
//
// Standalone shape (docs/standalone-shape.md): real 4-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0x00: nTSCASCore::cTSSkinBase (3 faces: +0 cITSSkinEntryBase 0xe8a074, +4 cITSBinableResource 0xe8a0f8,
//          +8 cIGZSelfDescribing 0xe8a10c)
//   +0x78: nTSCASCore::cITSSkinToneEntry : cIGZUnknown (vtable 0xe8a124, 6 slots; IID 0x4c15807c)
//
// Constructor 0xb72790 and destructor 0xb72db0 are hooked via placement-new / direct-dtor adapters so the factory
// (0xb76970) constructs every cTSSkinToneEntry with our compiler-emitted vtables. All own virtual slots and adjustor
// thunks (0xb7bd70, 0xb7bda1, 0xb7bda9, 0xb7bdb1, 0xb798f0, 0xb80f60, 0xb73170, 0xb767e0) are referenced only by the
// unused game vtables and are trapped under the ctor hook.

namespace nTSCASCore {

// nTSCASCore::cITSSkinToneEntry (IID 0x4c15807c): 6-slot face at +0x78 on cTSSkinToneEntry.
class cITSSkinToneEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0x4c15807c;

    virtual cITSSkinEntryBase *GetSkinEntryBase() = 0;    // slot 3 (ret 0, eax = this - 0x78)
    virtual const cGZPersistResourceKey *GetFamily() = 0; // slot 4 (ret 0, eax = &mFamily)
    virtual const char *GetPreview() = 0;                 // slot 5 (ret 0, eax = mPreview.c_str())
};

class cTSSkinToneEntry : public cTSSkinBase, public cITSSkinToneEntry {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe8a074;        // +0x00 cITSSkinEntryBase (32 slots)
    static constexpr uint32_t kBinableVTable = 0xe8a0f8;        // +0x04 cITSBinableResource (4 slots)
    static constexpr uint32_t kSelfDescribingVTable = 0xe8a10c; // +0x08 cIGZSelfDescribing (5 slots)
    static constexpr uint32_t kSkinToneVTable = 0xe8a124;       // +0x78 cITSSkinToneEntry (6 slots)

    static constexpr uint32_t kSkinTypeSkinTone = 2;

    cTSSkinToneEntry();           // 0xb72790
    ~cTSSkinToneEntry() override; // 0xb72db0; deleting destructor slot 30 (0xb73170)

    // cIGZUnknown (overridden across all 4 faces so compiler emits +4, +8, +0x78 adjustor thunks)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7bd70 (+4 0xb7bda1, +8 0xb7bda9, +0x78 0xb7bdb1)
    uint32_t AddRef() override;                             // slot 1, forwards to cTSSkinBase::AddRef
    uint32_t Release() override;                            // slot 2, forwards to cTSSkinBase::Release

    // cITSSkinEntryBase overrides (+0 face)
    const cGZPersistResourceKey *GetFamily() override; // +0 slot 17 & +0x78 slot 4 (emits -0x78 adjustor thunk)
    void WriteToPropertySet(cIGZPropertySetString *props, void *context) override; // slot 28, 0xb798f0
    void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                             cIGZPersistDBSegment *segment) override;              // slot 29, 0xb80f60
    void CopyFrom(cITSSkinEntryBase *source) override;                             // slot 31, 0xb767e0

    // cITSSkinToneEntry (+0x78 face, slots 3..5; slot 4 GetFamily declared above)
    cITSSkinEntryBase *GetSkinEntryBase() override; // slot 3, 0x2b6ed0 (folded, verified)
    const char *GetPreview() override;              // slot 5, 0xb7b760 (folded, verified)

    // Non-virtual setter (0xb81bc0, folded across unrelated pattern entry classes; unhooked)
    void SetPreview(const char *preview);

    // Fields (+0x00..+0x77 is cTSSkinBase, +0x78..+0x7b is cITSSkinToneEntry vptr)
    std::string mPreview; // +0x7c (0x18 bytes)
};

static_assert(sizeof(cTSSkinToneEntry) == 0x94, "cTSSkinToneEntry size");
static_assert(offsetof(cTSSkinToneEntry, mPreview) == 0x7c);

// Non-virtual RVA hook adapters for ctor/dtor (docs/standalone-shape.md step 6).
struct cTSSkinToneEntryAdapters {
    static cTSSkinToneEntry *__fastcall Construct(cTSSkinToneEntry *memory, void *);
    static void __fastcall Destruct(cTSSkinToneEntry *self, void *);
};

} // namespace nTSCASCore
