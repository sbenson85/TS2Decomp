#pragma once
#include "cas/cTSMaterialBase.h"
#include "gz/cGZAny.h" // GZString

#include <cstddef>
#include <cstdint>
#include <string>

// cITSModelMaterialEntry (IID 0x4c697e55): 14-slot primary face at +0 on cTSModelMaterialEntry.
class cITSModelMaterialEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c697e55;

    virtual cITSModelMaterialEntryBase *GetMaterialBase() = 0;        // slot 3 (ret 0, eax = +4 face)
    virtual uint32_t GetObjectGuid() = 0;                             // slot 4 (ret 0, eax)
    virtual GZString GetModelName() = 0;                              // slot 5 (ret 4, hidden out-ptr in eax)
    virtual GZString GetSubsetName() = 0;                             // slot 6 (ret 4, hidden out-ptr in eax)
    virtual uint32_t IsDefaultMaterial() = 0;                         // slot 7 (ret 0, eax = 0 or 1)
    virtual uint32_t GetMaterialStateFlags() = 0;                     // slot 8 (ret 0, eax)
    virtual int32_t GetObjectStateIndex() = 0;                        // slot 9 (ret 0, eax)
    virtual const cGZPersistResourceKey *GetFamily() = 0;             // slot 10 (ret 0, eax = &mFamily)
    virtual bool MatchesMaterial(cITSModelMaterialEntry *other) = 0;  // slot 11 (ret 4, al)
    virtual void SaveToPropertySet(cIGZPropertySetString *set) = 0;   // slot 12 (ret 4)
    virtual void LoadFromPropertySet(cIGZPropertySetString *set) = 0; // slot 13 (ret 4)
};

// cTSModelMaterialEntry (0x9c bytes, RVAs 1.18.0.187): Create-a-Sim / Design-Mode model material override entry
// (resource type 0x4c697e5a), holding object GUID, model/subset names, default-material flag, state flags/index,
// and recolor family GUID on top of cTSMaterialBase.
//
// Standalone shape (docs/standalone-shape.md): real 2-face multiple-inheritance class deriving from its RTTI
// interfaces in exact subobject order:
//   +0x00: cITSModelMaterialEntry : cIGZUnknown (vtable 0xebaac4, 14 slots; IID 0x4c697e55)
//   +0x04: cTSMaterialBase : cITSModelMaterialEntryBase : cIGZPersistResource : cIGZUnknown
//          (vtable 0xebab00, 20 slots; IID 0x2c696643 / 0x456b8f1d)
//
// cTSModelMaterialEntryFactory::CreateInstanceByType (0xd05df0) is the sole creation site of cTSModelMaterialEntry
// (and therefore cTSMaterialBase). Hooking 0xd05df0 puts our compiler-emitted vtables on every live instance; all
// own constructors, destructors, virtual slots, and setters are in effect through callers and trapped under that hook.
class cTSModelMaterialEntry : public cITSModelMaterialEntry, public cTSMaterialBase {
public:
    static constexpr uint32_t kPrimaryVTable = 0xebaac4; // +0 cITSModelMaterialEntry (14 slots)
    static constexpr uint32_t kBaseVTable = 0xebab00;    // +4 cTSMaterialBase (20 slots)
    static constexpr uint32_t kResourceType = 0x4c697e5a;
    static constexpr uint32_t kMaterialTypeModel = 1;

    cTSModelMaterialEntry();           // 0xd04cd0
    ~cTSModelMaterialEntry() override; // 0xd04eb0; deleting destructor +4 slot 18 (thunk 0xd05097 -> 0xd05110)

    // cIGZUnknown (overridden across both faces; compiler emits +4 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **out) override; // +0 slot 0 0xd06fd0; +4 thunk 0xd06ff7
    uint32_t AddRef() override;                              // +0 thunk 0x1dab20 -> 0x148fb0; +4 0x1dab28
    uint32_t Release() override;                             // +0 thunk 0xd07c40 -> 0x44b090; +4 0xd07c48

    // cITSModelMaterialEntry (+0 face, slots 3..13; slots 12/13 also override cTSMaterialBase +4 slots 16/17)
    cITSModelMaterialEntryBase *GetMaterialBase() override;                      // slot 3, folded 0x1c04e0
    uint32_t GetObjectGuid() override { return mObjectGuid; }                    // slot 4, folded 0x169f60
    GZString GetModelName() override;                                            // slot 5, 0xd06b80
    GZString GetSubsetName() override;                                           // slot 6, 0xd07ee0
    uint32_t IsDefaultMaterial() override { return mDefaultMaterial ? 1u : 0u; } // slot 7, 0xd05eb0
    uint32_t GetMaterialStateFlags() override { return mMaterialStateFlags; }    // slot 8, folded 0x238f10
    int32_t GetObjectStateIndex() override { return mObjectStateIndex; }         // slot 9, folded 0x231570
    const cGZPersistResourceKey *GetFamily() override { return &mFamily; }       // slot 10, folded 0x4e4420
    bool MatchesMaterial(cITSModelMaterialEntry *other) override;                // slot 11, 0xd06ac0
    void SaveToPropertySet(cIGZPropertySetString *set) override;                 // slot 12 0xd06510; +4 slot 16 thunk 0xd06922
    void LoadFromPropertySet(cIGZPropertySetString *set) override;               // slot 13 0xd07830; +4 slot 17 thunk 0xd07c2f

    // cITSModelMaterialEntryBase (+4 face override)
    void CopyFrom(cITSModelMaterialEntryBase *other) override; // +4 slot 19, 0xd05bb0

    // Non-virtual setters
    void SetObjectGuid(uint32_t guid) { mObjectGuid = guid; }                         // folded 0x3a6450
    void SetModelName(const std::string &name) { mModelName = name; }                 // 0xd07e50
    void SetSubsetName(const std::string &name) { mSubsetName = name; }               // 0xd07e80
    void SetDefaultMaterial(uint32_t value) { mDefaultMaterial = (value != 0); }      // 0xd07e20
    void SetMaterialStateFlags(uint32_t flags) { mMaterialStateFlags = flags; }       // folded 0x239740
    void SetObjectStateIndex(int32_t index) { mObjectStateIndex = index; }            // folded 0x230ed0
    void SetFamily(const cGZPersistResourceKey &family) { mFamily = family; }         // folded 0xb81970

    // Fields (+0x00 is cITSModelMaterialEntry vptr, +0x04..+0x4b is cTSMaterialBase)
    uint32_t mObjectGuid = 0;         // +0x4c
    std::string mModelName;           // +0x50 (0x18 bytes)
    std::string mSubsetName;          // +0x68 (0x18 bytes)
    bool mDefaultMaterial = false;    // +0x80 (+0x81..+0x83 padding)
    uint32_t mMaterialStateFlags = 0; // +0x84
    int32_t mObjectStateIndex = -1;   // +0x88
    cGZPersistResourceKey mFamily{};  // +0x8c (0x10 bytes)
};

static_assert(sizeof(cTSModelMaterialEntry) == 0x9c, "cTSModelMaterialEntry size");
static_assert(offsetof(cTSModelMaterialEntry, mObjectGuid) == 0x4c);
static_assert(offsetof(cTSModelMaterialEntry, mModelName) == 0x50);
static_assert(offsetof(cTSModelMaterialEntry, mSubsetName) == 0x68);
static_assert(offsetof(cTSModelMaterialEntry, mDefaultMaterial) == 0x80);
static_assert(offsetof(cTSModelMaterialEntry, mMaterialStateFlags) == 0x84);
static_assert(offsetof(cTSModelMaterialEntry, mObjectStateIndex) == 0x88);
static_assert(offsetof(cTSModelMaterialEntry, mFamily) == 0x8c);
