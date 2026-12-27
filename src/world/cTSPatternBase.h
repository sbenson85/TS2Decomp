#pragma once
#include "game/owned.h"
#include "world/cITSPatternEntryBase.h"

#include <cstddef>
#include <cstdint>
#include <string>

// cTSPatternBase: the facts every pattern catalogue entry has, with their property-set form. The base of
// cTSTerrainPaintEntry and of the product, roof, fence and canh pattern entries; 0x78 bytes, vtable 0xeb4e10.
// RVAs are 1.18.0.187. Slots marked "folded" share their body with unrelated classes, so they are never hooked.
class cTSPatternBase : public cITSPatternEntryBase {
public:
    static constexpr uint32_t kVTable = 0xeb4e10;
    static const void *OwnVTable();

    cTSPatternBase();           // 0xc9f920
    ~cTSPatternBase() override; // 0xc9ff70; slot 25, deleting destructor 0xca05c0

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xca3030
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, 0xca4610

    // cIGZPersistResource
    cGZPersistResourceKey GetKey() override { return mKey; }  // slot 3, 0xca2860
    bool SetKey(const cGZPersistResourceKey &key) override;   // slot 4, 0xca47f0
    uint32_t GetType() override { return mKey.type; }         // slot 5, folded 0x1dff70
    uint32_t GetGroup() override { return mKey.group; }       // slot 6, folded 0x229b60
    uint32_t GetInstance() override { return mKey.instance; } // slot 7, folded 0x230120
    bool SetType(uint32_t type) override;                     // slot 8, 0xca4960
    bool SetGroup(uint32_t group) override;                   // slot 9, folded 0x6101c0
    bool SetInstance(uint32_t instance) override;             // slot 10, folded 0x4cb7c0
    uint32_t GetRefCount() override { return mRefCount; }     // slot 11, folded 0x147a30

    // cITSPatternEntryBase
    cGZPersistResourceKey GetStringSetKey() override { return mStringSetKey; } // slot 12, folded 0xb7a6f0
    PatternKind GetPatternKind() override { return mKind; }                    // slot 13, folded 0x46390
    const char *GetName() override { return mName.c_str(); }                   // slot 14, folded 0x154780
    const char *GetDescription() override { return mDescription.c_str(); }     // slot 15, folded 0x4da230
    float GetNicenessMultiplier() override { return mNicenessMultiplier; }     // slot 16, 0xca2a30 (4 bytes: no hook)
    float GetCrapScore() override { return mCrapScore; }                       // slot 17, folded 0x4db660
    uint32_t GetGuid() override { return mGuid; }                              // slot 18, folded 0x1674b0
    uint32_t GetVersion() override { return mVersion; }                        // slot 19, folded 0x1674c0
    uint32_t GetDeprecated() override { return mDeprecated; }                  // slot 20, folded 0x145520
    uint32_t GetShowInCatalog() override { return mShowInCatalog; }            // slot 21, folded 0x169f60
    uint32_t GetCost() override { return mCost; }                              // slot 22, folded 0x1674d0
    void SaveToPropertySet(cIGZPropertySetString *set) override;               // slot 23, 0xca1bc0
    void LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment) override; // slot 24, 0xca3a60
    void CopyFrom(cITSPatternEntryBase *other) override;                       // slot 26, 0xca0f60
    bool SetStringSetKey(const cGZPersistResourceKey &key) override;           // slot 27, folded 0xb81a20

    // Null empties the text.
    void SetName(const char *name);               // 0xca4810
    void SetDescription(const char *description); // 0xca4710

    void SetKind(PatternKind kind) { mKind = kind; }                                   // folded 0x14a260
    void SetGuid(uint32_t guid) { mGuid = guid; }                                      // folded 0x20c6f0
    void SetVersion(uint32_t version) { mVersion = version; }                          // folded 0x3bdbd0
    void SetCost(uint32_t cost) { mCost = cost; }                                      // folded 0x3326e0
    void SetDeprecated(uint32_t deprecated) { mDeprecated = deprecated; }              // folded 0x1e4d40
    void SetShowInCatalog(uint32_t show) { mShowInCatalog = show; }                    // folded 0x3a6450
    void SetNicenessMultiplier(float multiplier) { mNicenessMultiplier = multiplier; } // 0xca4850
    void SetCrapScore(float score) { mCrapScore = score; }                             // folded 0x4dc9d0

private:
    friend struct cTSPatternBaseLayout;

    uint32_t mRefCount = 0;
    PatternKind mKind = kPatternKindUnset;
    std::string mName;
    std::string mDescription;
    uint32_t mGuid = 0;
    uint32_t mVersion = 0;
    uint32_t mCost = 0;
    uint32_t mDeprecated = 0;
    uint32_t mShowInCatalog = 1;
    float mNicenessMultiplier = 1.0f;
    float mCrapScore = 0.0f;
    cGZPersistResourceKey mKey = {};
    cGZPersistResourceKey mStringSetKey = {};
};

struct cTSPatternBaseLayout {
    static_assert(sizeof(cTSPatternBase) == 0x78);
    static_assert(offsetof(cTSPatternBase, mRefCount) == 0x04);
    static_assert(offsetof(cTSPatternBase, mKind) == 0x08);
    static_assert(offsetof(cTSPatternBase, mName) == 0x0c);
    static_assert(offsetof(cTSPatternBase, mDescription) == 0x24);
    static_assert(offsetof(cTSPatternBase, mGuid) == 0x3c);
    static_assert(offsetof(cTSPatternBase, mVersion) == 0x40);
    static_assert(offsetof(cTSPatternBase, mCost) == 0x44);
    static_assert(offsetof(cTSPatternBase, mDeprecated) == 0x48);
    static_assert(offsetof(cTSPatternBase, mShowInCatalog) == 0x4c);
    static_assert(offsetof(cTSPatternBase, mNicenessMultiplier) == 0x50);
    static_assert(offsetof(cTSPatternBase, mCrapScore) == 0x54);
    static_assert(offsetof(cTSPatternBase, mKey) == 0x58);
    static_assert(offsetof(cTSPatternBase, mStringSetKey) == 0x68);
};

extern "C" const OwnedVTable ts2_cTSPatternBase_vftable;
inline const void *cTSPatternBase::OwnVTable() { return &ts2_cTSPatternBase_vftable; }

// RVA hook entry points (src/hook/tables/cTSPatternBase.cpp).
struct cTSPatternBaseAdapters {
    using Self = cTSPatternBase;

    static Self *__fastcall Constructor(void *memory);
    static void __fastcall Destructor(Self *self);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(Self *self);
    static cGZPersistResourceKey *__fastcall GetKey(Self *self, void *, cGZPersistResourceKey *out);
    static bool __fastcall SetKey(Self *self, void *, const cGZPersistResourceKey &key);
    static bool __fastcall SetType(Self *self, void *, uint32_t type);
    static void __fastcall SaveToPropertySet(Self *self, void *, cIGZPropertySetString *set);
    static void __fastcall LoadFromPropertySet(Self *self, void *, cIGZPropertySetString *set, cIGZUnknown *segment);
    static void __fastcall CopyFrom(Self *self, void *, cITSPatternEntryBase *other);
    static void __fastcall SetNicenessMultiplier(Self *self, void *, float multiplier);
};
