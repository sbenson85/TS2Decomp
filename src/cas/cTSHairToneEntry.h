#pragma once
#include "cas/cTSSkinBase.h"

#include <cstddef>
#include <cstdint>
#include <string>

// nTSCASCore::cTSHairToneEntry (0xa4 bytes, RVAs 1.18.0.187): Create-a-Sim hair tone resource entry (base skin entry
// fields plus proxy hair tone GUID and preview texture/name string).
//
// Standalone shape (docs/standalone-shape.md): real 4-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0x00: nTSCASCore::cTSSkinBase (3 faces: +0 cITSSkinEntryBase 0xe8a140, +4 cITSBinableResource 0xe8a1c4,
//          +8 cIGZSelfDescribing 0xe8a1d8)
//   +0x78: nTSCASCore::cITSHairToneEntry : cIGZUnknown (vtable 0xe8a1f0, 7 slots; IID 0x8c1580ae)
//
// Constructor 0xb71db0 and destructor 0xb72900 are hooked via placement-new / direct-dtor adapters so the factory
// (0xb76970) constructs every cTSHairToneEntry with our compiler-emitted vtables. All own virtual slots, adjustor
// thunks, and hair-tone-only helpers (0xb7b9a0, 0xb7b9d1, 0xb7b9d9, 0xb7b9e1, 0xb77070, 0xb7e600, 0xb72f80, 0xb75df0,
// 0xb81b80) are referenced only by the unused game vtables or our own methods and are trapped under the ctor hook.

namespace nTSCASCore {

// nTSCASCore::cITSHairToneEntry (IID 0x8c1580ae): 7-slot face at +0x78 on cTSHairToneEntry.
class cITSHairToneEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0x8c1580ae;

    virtual cITSSkinEntryBase *GetSkinEntryBase() = 0;    // slot 3 (ret 0, eax = this - 0x78)
    virtual const cGZPersistResourceKey *GetFamily() = 0; // slot 4 (ret 0, eax = &mFamily)
    virtual const cGZPersistResourceKey *GetProxy() = 0;  // slot 5 (ret 0, eax = &mProxy)
    virtual const char *GetPreview() = 0;                 // slot 6 (ret 0, eax = mPreview.c_str())
};

class cTSHairToneEntry : public cTSSkinBase, public cITSHairToneEntry {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe8a140;        // +0x00 cITSSkinEntryBase (32 slots)
    static constexpr uint32_t kBinableVTable = 0xe8a1c4;        // +0x04 cITSBinableResource (4 slots)
    static constexpr uint32_t kSelfDescribingVTable = 0xe8a1d8; // +0x08 cIGZSelfDescribing (5 slots)
    static constexpr uint32_t kHairToneVTable = 0xe8a1f0;       // +0x78 cITSHairToneEntry (7 slots)

    static constexpr uint32_t kSkinTypeHairTone = 3;

    cTSHairToneEntry();           // 0xb71db0
    ~cTSHairToneEntry() override; // 0xb72900; deleting destructor slot 30 (0xb72f80)

    // cIGZUnknown (overridden across all 4 faces so compiler emits +4, +8, +0x78 adjustor thunks)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7b9a0 (+4 0xb7b9d1, +8 0xb7b9d9, +0x78 0xb7b9e1)
    uint32_t AddRef() override;                             // slot 1, forwards to cTSSkinBase::AddRef
    uint32_t Release() override;                            // slot 2, forwards to cTSSkinBase::Release

    // cITSSkinEntryBase overrides (+0 face)
    const cGZPersistResourceKey *GetFamily() override; // +0 slot 17 & +0x78 slot 4 (emits -0x78 adjustor thunk)
    void WriteToPropertySet(cIGZPropertySetString *props, void *context) override; // slot 28, 0xb77070
    void ReadFromPropertySet(cIGZPropertySetString *props, void *context,
                             cIGZPersistDBSegment *segment) override;              // slot 29, 0xb7e600
    void CopyFrom(cITSSkinEntryBase *source) override;                             // slot 31, 0xb75df0

    // cITSHairToneEntry (+0x78 face, slots 3..6; slot 4 GetFamily declared above)
    cITSSkinEntryBase *GetSkinEntryBase() override;      // slot 3, 0x2b6ed0 (folded, verified)
    const cGZPersistResourceKey *GetProxy() override;    // slot 5, 0x18ea60 (4B folded, unhooked)
    const char *GetPreview() override;                   // slot 6, 0x5623e0 (12B folded, unhooked)

    // Non-virtual setters
    void SetProxy(const cGZPersistResourceKey &proxy) { mProxy = proxy; } // 0xb81c80 (folded, verified)
    void SetPreview(const char *preview);                                 // 0xb81b80

    // Fields (+0x00..+0x77 is cTSSkinBase, +0x78..+0x7b is cITSHairToneEntry vptr)
    cGZPersistResourceKey mProxy; // +0x7c (0x10 bytes)
    std::string mPreview;         // +0x8c (0x18 bytes)
};

static_assert(sizeof(cTSHairToneEntry) == 0xa4, "cTSHairToneEntry size");
static_assert(offsetof(cTSHairToneEntry, mProxy) == 0x7c);
static_assert(offsetof(cTSHairToneEntry, mPreview) == 0x8c);

// Non-virtual RVA hook adapters for ctor/dtor (docs/standalone-shape.md step 6).
struct cTSHairToneEntryAdapters {
    static cTSHairToneEntry *__fastcall Construct(cTSHairToneEntry *memory, void *);
    static void __fastcall Destruct(cTSHairToneEntry *self, void *);
};

} // namespace nTSCASCore
