#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySet.h"

#include <cstddef>
#include <cstdint>
#include <string>

class cIGZAny;

// cITSModelMaterialEntryBase (IID 0x2c696643): 20-slot resource interface for material catalog entries
// (slots 0..11 from cIGZPersistResource, slots 12..19 here).
class cITSModelMaterialEntryBase : public cIGZPersistResource {
public:
    static constexpr uint32_t kIid = 0x2c696643;

    virtual uint32_t GetMaterialType() = 0;                           // slot 12 (ret 0, eax)
    virtual const char *GetName() = 0;                                // slot 13 (ret 0, eax)
    virtual const cGZPersistResourceKey *GetCreator() = 0;            // slot 14 (ret 0, eax)
    virtual uint32_t GetFlags() = 0;                                  // slot 15 (ret 0, eax)
    virtual void SaveToPropertySet(cIGZPropertySetString *set) = 0;   // slot 16 (ret 4)
    virtual void LoadFromPropertySet(cIGZPropertySetString *set) = 0; // slot 17 (ret 4)
    virtual ~cITSModelMaterialEntryBase() = default;                  // slot 18 (deleting destructor, ret 4)
    virtual void CopyFrom(cITSModelMaterialEntryBase *other) = 0;     // slot 19 (ret 4)
};

// cTSMaterialBase (0x48 bytes, vtable 0xebaa70, RVAs 1.18.0.187): common base resource for model material entries
// (name, material type, creator GUID, flags, and persist resource key), with property-set serialization.
//
// Standalone shape (docs/standalone-shape.md): real single-face class deriving from cITSModelMaterialEntryBase.
// Only cTSModelMaterialEntry derives from it, and every cTSModelMaterialEntry is created via
// cTSModelMaterialEntryFactory::CreateInstanceByType (0xd05df0, hooked), so every live instance carries our
// compiler-emitted vtables.
class cTSMaterialBase : public cITSModelMaterialEntryBase {
public:
    static constexpr uint32_t kVTable = 0xebaa70;
    static constexpr uint32_t kIGZUnknownIid = 0x00000001;
    static constexpr uint32_t kPersistResourceIid = 0x456b8f1d;
    static constexpr uint32_t kMaterialTypeNone = 0;

    cTSMaterialBase();           // 0xd04b50
    ~cTSMaterialBase() override; // 0xd04db0; deleting destructor slot 18 (0xd050a0)

    // cIGZUnknown (slots 0..2)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xd06f50
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x44b090

    // cIGZPersistResource (slots 3..11)
    cGZPersistResourceKey GetKey() override { return mKey; }  // slot 3, 0xd069a0
    bool SetKey(const cGZPersistResourceKey &key) override;   // slot 4, 0xd07e40
    uint32_t GetType() override { return mKey.type; }         // slot 5, folded 0x1694c0
    uint32_t GetGroup() override { return mKey.group; }       // slot 6, folded 0x1674b0
    uint32_t GetInstance() override { return mKey.instance; } // slot 7, folded 0x1674c0
    bool SetType(uint32_t type) override;                     // slot 8, folded 0x4a5dd0
    bool SetGroup(uint32_t group) override;                   // slot 9, folded 0x4355d0
    bool SetInstance(uint32_t instance) override;             // slot 10, folded 0x435250
    uint32_t GetRefCount() override { return mRefCount; }     // slot 11, folded 0x147a30

    // cITSModelMaterialEntryBase (slots 12..19; slot 18 is ~cTSMaterialBase above)
    uint32_t GetMaterialType() override { return mMaterialType; }            // slot 12, folded 0x15e550
    const char *GetName() override { return mName.c_str(); }                 // slot 13, folded 0x15e820
    const cGZPersistResourceKey *GetCreator() override { return &mCreator; } // slot 14, folded 0x2441e0
    uint32_t GetFlags() override { return mFlags; }                          // slot 15, folded 0x147800
    void SaveToPropertySet(cIGZPropertySetString *set) override;             // slot 16, 0xd062f0
    void LoadFromPropertySet(cIGZPropertySetString *set) override;           // slot 17, 0xd076c0
    void CopyFrom(cITSModelMaterialEntryBase *other) override;               // slot 19, 0xd05b40

    // Non-virtual setters
    void SetName(const char *name);                                               // folded 0xb81cf0 (nTSCASCore::cTSSkinMaterialOverride::SetSubset)
    void SetMaterialType(uint32_t type) { mMaterialType = type; }                 // folded 0x458280
    void SetCreator(const cGZPersistResourceKey &creator) { mCreator = creator; } // 0xd07e10
    void SetFlags(uint32_t flags) { mFlags = flags; }                             // folded 0x3bdc80

    // Fields (+0x00 is the cITSModelMaterialEntryBase vtable pointer)
    uint32_t mRefCount = 0;           // +0x04
    std::string mName;                // +0x08 (0x18 bytes)
    uint32_t mMaterialType = 0;       // +0x20
    cGZPersistResourceKey mCreator{}; // +0x24 (0x10 bytes)
    uint32_t mFlags = 0;              // +0x34
    cGZPersistResourceKey mKey{};     // +0x38 (0x10 bytes)

protected:
    static bool ReadPropertyValue(cIGZPropertySetString *set, const char *name, cIGZAny &value);
    static void WriteStringProperty(cIGZPropertySetString *set, const char *name, const char *text);
};

static_assert(sizeof(cTSMaterialBase) == 0x48, "cTSMaterialBase size");
static_assert(offsetof(cTSMaterialBase, mRefCount) == 0x04);
static_assert(offsetof(cTSMaterialBase, mName) == 0x08);
static_assert(offsetof(cTSMaterialBase, mMaterialType) == 0x20);
static_assert(offsetof(cTSMaterialBase, mCreator) == 0x24);
static_assert(offsetof(cTSMaterialBase, mFlags) == 0x34);
static_assert(offsetof(cTSMaterialBase, mKey) == 0x38);
