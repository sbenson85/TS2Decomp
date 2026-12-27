#pragma once
#include "world/PatternPropertyIO.h"
#include "world/cTSPatternBase.h"

#include <cstddef>
#include <cstdint>
#include <string>

// cITSProductPatternEntry (interface id 0xcca8e918, 10 slots): what a wall or floor covering adds to a pattern entry.
class cITSProductPatternEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcca8e918;

    virtual cITSPatternEntryBase *GetPatternEntry() = 0; // slot 3: the entry's pattern face, no reference added
    virtual const char *GetMaterial() = 0;               // slot 4
    virtual const char *GetFileName() = 0;               // slot 5
    virtual const char *GetSubsort() = 0;                // slot 6: the catalogue's group
    virtual const char *GetSurfaceType() = 0;            // slot 7
    virtual uint32_t GetBrightness() = 0;                // slot 8
    virtual float GetRoutingCost() = 0;                  // slot 9: what walking over a floor costs
};

// cTSProductPatternEntry: a wall or floor covering of the pattern catalogue, 0xe4 bytes; vtables 0xeb4e84 (+0) and
// 0xeb4ef8 (the covering's face, +0x78). Its property set says which of the two it is. RVAs are 1.18.0.187. "Folded" as
// in cTSPatternBase.h; "shared" is one body for several of the entry classes.
class cTSProductPatternEntry : public cTSPatternBase, public cITSProductPatternEntry {
public:
    cTSProductPatternEntry();           // 0xc9fb80
    ~cTSProductPatternEntry() override; // 0xca0130; slot 25, deleting destructor 0xca0600

    // Both faces (the second's entries are the compiler's thunks: 0xca30e1, and the folded 0xca0aef and 0xca4605)
    bool QueryInterface(uint32_t riid, void **out) override;          // slot 0, 0xca30b0
    uint32_t AddRef() override { return cTSPatternBase::AddRef(); }   // slot 1, folded 0x146a50
    uint32_t Release() override { return cTSPatternBase::Release(); } // slot 2, 0xca4600: a jump to the base's

    // cITSPatternEntryBase
    void SaveToPropertySet(cIGZPropertySetString *set) override;                         // slot 23, 0xca2120
    void LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment) override; // slot 24, 0xca3f70
    void CopyFrom(cITSPatternEntryBase *other) override;                                 // slot 26, 0xca1040

    // cITSProductPatternEntry
    cITSPatternEntryBase *GetPatternEntry() override { return this; }      // slot 3, folded 0x2b6ed0
    const char *GetMaterial() override { return mMaterial.c_str(); }       // slot 4, folded 0xb7b760
    const char *GetFileName() override { return mFileName.c_str(); }       // slot 5, shared 0xca1440
    const char *GetSubsort() override { return mSubsort.c_str(); }         // slot 6, shared 0xca2e60
    const char *GetSurfaceType() override { return mSurfaceType.c_str(); } // slot 7, shared 0xca1430
    uint32_t GetBrightness() override { return mBrightness; }              // slot 8, folded 0x22fca0
    float GetRoutingCost() override { return mRoutingCost; }               // slot 9, folded 0x22fcb0 (4 bytes)

    // Null empties a text.
    void SetMaterial(const char *text) { AssignText(mMaterial, text); }       // folded 0xb81bc0
    void SetSurfaceType(const char *text) { AssignText(mSurfaceType, text); } // shared 0xca4750
    void SetSubsort(const char *text) { AssignText(mSubsort, text); }         // shared 0xca4860
    void SetFileName(const char *text) { AssignText(mFileName, text); }       // 0xca4790
    void SetBrightness(uint32_t brightness) { mBrightness = brightness; }     // folded 0x41a810
    void SetRoutingCost(float cost) { mRoutingCost = cost; }                  // folded 0x41a8b0

private:
    friend struct cTSProductPatternEntryLayout;

    std::string mMaterial;
    std::string mSurfaceType;
    std::string mSubsort;
    std::string mFileName;
    uint32_t mBrightness = 0;
    float mRoutingCost = 0.0f;
};

struct cTSProductPatternEntryLayout {
    static_assert(sizeof(cTSProductPatternEntry) == 0xe4);
    static_assert(offsetof(cTSProductPatternEntry, mMaterial) == 0x7c);
    static_assert(offsetof(cTSProductPatternEntry, mSurfaceType) == 0x94);
    static_assert(offsetof(cTSProductPatternEntry, mSubsort) == 0xac);
    static_assert(offsetof(cTSProductPatternEntry, mFileName) == 0xc4);
    static_assert(offsetof(cTSProductPatternEntry, mBrightness) == 0xdc);
    static_assert(offsetof(cTSProductPatternEntry, mRoutingCost) == 0xe0);
};

// The compiler's own symbol of the constructor, for its hook (src/hook/tables/cTSProductPatternEntries.cpp).
extern "C" const uint8_t AN_cTSProductPatternEntry_Constructor;
