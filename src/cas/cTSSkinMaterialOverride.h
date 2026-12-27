#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <string>

// nTSCASCore::cTSSkinMaterialOverride (0x34 bytes, RVAs 1.18.0.187): material override entry owned by CAS skin and
// mesh-overlay entries (shape index, subset name, replacement material resource key).
//
// Standalone shape (docs/standalone-shape.md): real single-face class deriving from:
//   +0: nTSCASCore::cITSSkinMaterialOverride : cIGZUnknown (vtable 0xe89b78, 7 slots; IID 0xabcf3eed)
//
// Constructor 0xb72730, destructor 0xb72d50, CopyFrom 0xb76790, and SetSubset 0xb81cf0 are hooked at their original
// RVAs so unreplaced CAS classes (cTSSkinEntry, cTSSimOutfitData, etc.) construct, copy, and destroy material
// overrides through our code. All own virtual slots (QueryInterface 0xb7bd40, AddRef 0xb740d0, Release 0xb81510,
// deleting destructor 0xb73150) are referenced only by the unused game vtable 0xe89b78 and are trapped under the
// ctor/dtor hooks. Folded bodies shared with unrelated classes (GetResourceKey 0xb81760, SetResourceKey 0xb81cb0) are
// implemented here and never hooked.

namespace nTSCASCore {

// nTSCASCore::cITSSkinMaterialOverride (IID 0xabcf3eed): 7-slot interface for CAS material overrides.
class cITSSkinMaterialOverride : public cIGZUnknown {
public:
    static constexpr uint32_t kInterfaceId = 0xabcf3eed;

    virtual uint32_t GetShape() = 0;                       // slot 3 (ret 0, eax)
    virtual const char *GetSubset() = 0;                   // slot 4 (ret 0, eax)
    virtual cGZPersistResourceKey GetResourceKey() = 0;    // slot 5 (ret 4, hidden out-ptr in eax)
    virtual ~cITSSkinMaterialOverride() = default;         // slot 6 (deleting destructor, ret 4)
};

class cTSSkinMaterialOverride : public cITSSkinMaterialOverride {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe89b78; // +0 cITSSkinMaterialOverride (7 slots)
    static constexpr uint32_t kUnknownIid = 0x00000001;

    cTSSkinMaterialOverride();           // 0xb72730
    ~cTSSkinMaterialOverride() override; // 0xb72d50; deleting destructor slot 6 (0xb73150)

    // cIGZUnknown (slots 0..2)
    bool QueryInterface(uint32_t iid, void **out) override; // slot 0, 0xb7bd40
    uint32_t AddRef() override;                             // slot 1, 0xb740d0
    uint32_t Release() override;                            // slot 2, 0xb81510

    // cITSSkinMaterialOverride (slots 3..5; slot 6 is ~cTSSkinMaterialOverride above)
    uint32_t GetShape() override;                    // slot 3, 0x147a30 (4B folded, verified)
    const char *GetSubset() override;                // slot 4, 0x15e820 (folded, verified)
    cGZPersistResourceKey GetResourceKey() override; // slot 5, 0xb81760 (14B folded, unhooked)

    // Non-virtual setters and copy helper
    void SetShape(uint32_t shape) { mShape = shape; }                         // 0x1489e0 (folded, verified)
    void SetSubset(const char *subset);                                       // 0xb81cf0
    void SetResourceKey(const cGZPersistResourceKey &key) { mResourceKey = key; } // 0xb81cb0 (folded, unhooked)
    void CopyFrom(cITSSkinMaterialOverride *source);                          // 0xb76790

    // Fields (+0x00 is the cITSSkinMaterialOverride vtable pointer; public to match cTSSkinBase and offsetof checks)
    uint32_t mShape;                    // +0x04
    std::string mSubset;                // +0x08 (0x18 bytes)
    cGZPersistResourceKey mResourceKey; // +0x20 (0x10 bytes)
    uint32_t mRefCount;                 // +0x30
};

static_assert(sizeof(cTSSkinMaterialOverride) == 0x34, "cTSSkinMaterialOverride size");
static_assert(offsetof(cTSSkinMaterialOverride, mShape) == 0x04);
static_assert(offsetof(cTSSkinMaterialOverride, mSubset) == 0x08);
static_assert(offsetof(cTSSkinMaterialOverride, mResourceKey) == 0x20);
static_assert(offsetof(cTSSkinMaterialOverride, mRefCount) == 0x30);

// Non-virtual RVA hook adapters for ctor/dtor (docs/standalone-shape.md step 6).
struct cTSSkinMaterialOverrideAdapters {
    static cTSSkinMaterialOverride *__fastcall Construct(cTSSkinMaterialOverride *memory, void *);
    static void __fastcall Destruct(cTSSkinMaterialOverride *self, void *);
};

} // namespace nTSCASCore
