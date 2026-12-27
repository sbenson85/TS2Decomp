#pragma once
#include "gz/cIGZUnknown.h"
#include "rz/cRZRefCount.h"
#include "ts/cTSPersistDBSegmentT.h" // cITSPersistKeyTranslation

#include <cstddef>
#include <cstdint>
#include <unordered_map>

// cITSPersistGroupIDTranslation: a table of resource group renames, filled in before records are copied from one
// neighbourhood package to another, and the key translation that applies it.
class cITSPersistGroupIDTranslation : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0dbf32ca;

    virtual cITSPersistKeyTranslation *GetKeyTranslation() = 0;          // slot 3: not counted
    virtual void SetGroupTranslation(uint32_t from, uint32_t to) = 0;    // slot 4
    virtual void SetDefaultGroup(uint32_t group) = 0;                    // slot 5: where unlisted groups go (0: they stay)
};

// cTSPersistGroupIDTranslation (0x34 bytes, the game's vtables 0xda7188 at +0, 0xda71a4 at +8 and 0xda71c0 at +0xc): both
// of the above in one object. Reference counted by cRZUnknown. /O2. Lane 261217h (standalone shape). RVAs are 1.18.0.187.
class cTSPersistGroupIDTranslation : public cRZUnknown,
                                     public cITSPersistGroupIDTranslation,
                                     public cITSPersistKeyTranslation {
public:
    static constexpr uint32_t kVTable = 0xda7188; // the game's
    static constexpr uint32_t kGroupTranslationVTable = 0xda71a4;
    static constexpr uint32_t kKeyTranslationVTable = 0xda71c0;
    static constexpr uint32_t kKeyTranslationIid = 0xcdbf327c; // cITSPersistKeyTranslation's
    static const void *OwnVTable();                            // ours: the words our constructor stores
    static const void *OwnGroupTranslationVTable();
    static const void *OwnKeyTranslationVTable();

    static cITSPersistGroupIDTranslation *__cdecl Create(); // 0x1f9920: the COM factory, a new one, not counted

    cTSPersistGroupIDTranslation() = default;
    ~cTSPersistGroupIDTranslation() override = default; // +0 slot 3, 0x1f98a0 (the scalar deleting destructor)

    bool QueryInterface(uint32_t riid, void **out) override;      // slot 0, 0x1f9a30 (thunks 0x1f9a8b, 0x1f9a93)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }   // slot 1, folded
    uint32_t Release() override { return cRZUnknown::Release(); } // slot 2, folded

    // cITSPersistGroupIDTranslation (face at +8)
    cITSPersistKeyTranslation *GetKeyTranslation() override { return this; }     // slot 3, folded 0x1f9910
    void SetGroupTranslation(uint32_t from, uint32_t to) override;               // slot 4, 0x1f98e0
    void SetDefaultGroup(uint32_t group) override { mDefaultGroup = group; }     // slot 5, folded 0x1f9ac0

    // cITSPersistKeyTranslation (face at +0xc), slot 3, 0x1f9ad0: `to` is `from` with its group renamed: to the listed
    // group, else to the default one (true), else unchanged (false).
    bool TranslateKey(const cGZPersistResourceKey *from, cGZPersistResourceKey *to) override;

    std::unordered_map<uint32_t, uint32_t> mGroups; // +0x10
    uint32_t mDefaultGroup = 0;                     // +0x30
};
static_assert(offsetof(cTSPersistGroupIDTranslation, mGroups) == 0x10);
static_assert(offsetof(cTSPersistGroupIDTranslation, mDefaultGroup) == 0x30);
static_assert(sizeof(cTSPersistGroupIDTranslation) == 0x34);

// The compiler's vtables of the class, as plain symbols.
extern "C" const uint8_t ts2_cTSPersistGroupIDTranslation_vftable;
extern "C" const uint8_t ts2_cTSPersistGroupIDTranslation_group_vftable;
extern "C" const uint8_t ts2_cTSPersistGroupIDTranslation_key_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSPersistGroupIDTranslation_vftable=??_7cTSPersistGroupIDTranslation@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistGroupIDTranslation_group_vftable=??_7cTSPersistGroupIDTranslation@@6BcITSPersistGroupIDTranslation@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistGroupIDTranslation_key_vftable=??_7cTSPersistGroupIDTranslation@@6BcITSPersistKeyTranslation@@@")
inline const void *cTSPersistGroupIDTranslation::OwnVTable() { return &ts2_cTSPersistGroupIDTranslation_vftable; }
inline const void *cTSPersistGroupIDTranslation::OwnGroupTranslationVTable()
{
    return &ts2_cTSPersistGroupIDTranslation_group_vftable;
}
inline const void *cTSPersistGroupIDTranslation::OwnKeyTranslationVTable()
{
    return &ts2_cTSPersistGroupIDTranslation_key_vftable;
}
