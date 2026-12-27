#pragma once
#include "world/cTSPatternBase.h"

#include <cstddef>
#include <cstdint>
#include <string>

// cITSRoofPatternEntry (interface id 0xaca8ea02, 10 slots): what a roof covering adds to a pattern entry: a
// texture for each side of the roof.
class cITSRoofPatternEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xaca8ea02;

    virtual cITSPatternEntryBase *GetPatternEntry() = 0; // slot 3: the entry's pattern face, no reference added
    virtual uint32_t MayUseBump() = 0;                   // slot 4
    virtual const char *GetTopTexture() = 0;             // slot 5
    virtual const char *GetTopBumpTexture() = 0;         // slot 6
    virtual const char *GetUnderTexture() = 0;           // slot 7
    virtual const char *GetEdgeTexture() = 0;            // slot 8
    virtual const char *GetTrimTexture() = 0;            // slot 9
};

// cTSRoofPatternEntry: a roof covering of the pattern catalogue, 0xf8 bytes; vtables 0xeb4f24 (+0) and 0xeb4f98 (the
// roof pattern face, +0x78). RVAs are 1.18.0.187. "Folded" as in cTSPatternBase.h; "shared" is one body for several of
// the entry classes.
class cTSRoofPatternEntry : public cTSPatternBase, public cITSRoofPatternEntry {
public:
    cTSRoofPatternEntry();           // 0xc9fc40
    ~cTSRoofPatternEntry() override; // 0xca02a0; slot 25, deleting destructor 0xca0630

    // Both faces (the second's entries are the compiler's thunks: 0xca3121, and the folded 0xca0aef and 0xca4605)
    bool QueryInterface(uint32_t riid, void **out) override;          // slot 0, 0xca30f0
    uint32_t AddRef() override { return cTSPatternBase::AddRef(); }   // slot 1, folded 0x146a50
    uint32_t Release() override { return cTSPatternBase::Release(); } // slot 2, 0xca4600: a jump to the base's

    // cITSPatternEntryBase
    void SaveToPropertySet(cIGZPropertySetString *set) override;                         // slot 23, 0xca23d0
    void LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment) override; // slot 24, 0xca4200
    void CopyFrom(cITSPatternEntryBase *other) override;                                 // slot 26, 0xca1110

    // cITSRoofPatternEntry
    cITSPatternEntryBase *GetPatternEntry() override { return this; }            // slot 3, folded 0x2b6ed0
    uint32_t MayUseBump() override { return mMayUseBump; }                       // slot 4, folded 0x24a310 (4 bytes)
    const char *GetTopTexture() override { return mTopTexture.c_str(); }         // slot 5, folded 0xb7b760
    const char *GetTopBumpTexture() override { return mTopBumpTexture.c_str(); } // slot 6, shared 0xca1430
    const char *GetUnderTexture() override { return mUnderTexture.c_str(); }     // slot 7, shared 0xca2e60
    const char *GetEdgeTexture() override { return mEdgeTexture.c_str(); }       // slot 8, shared 0xca1440
    const char *GetTrimTexture() override { return mTrimTexture.c_str(); }       // slot 9, 0xca4990

    void SetTopTexture(const char *text) { mTopTexture = text; }         // shared 0xca48d0
    void SetTopBumpTexture(const char *text) { mTopBumpTexture = text; } // folded 0xbd4190
    void SetUnderTexture(const char *text) { mUnderTexture = text; }     // 0xca4930
    void SetEdgeTexture(const char *text) { mEdgeTexture = text; }       // 0xca48a0
    void SetTrimTexture(const char *text) { mTrimTexture = text; }       // 0xca4900
    void SetMayUseBump(uint32_t yes) { mMayUseBump = yes; }              // folded 0x5c8be0

private:
    friend struct cTSRoofPatternEntryLayout;

    std::string mTopTexture;
    std::string mTopBumpTexture;
    std::string mUnderTexture;
    std::string mEdgeTexture;
    std::string mTrimTexture;
    uint32_t mMayUseBump = 1;
};

struct cTSRoofPatternEntryLayout {
    static_assert(sizeof(cTSRoofPatternEntry) == 0xf8);
    static_assert(offsetof(cTSRoofPatternEntry, mTopTexture) == 0x7c);
    static_assert(offsetof(cTSRoofPatternEntry, mTopBumpTexture) == 0x94);
    static_assert(offsetof(cTSRoofPatternEntry, mUnderTexture) == 0xac);
    static_assert(offsetof(cTSRoofPatternEntry, mEdgeTexture) == 0xc4);
    static_assert(offsetof(cTSRoofPatternEntry, mTrimTexture) == 0xdc);
    static_assert(offsetof(cTSRoofPatternEntry, mMayUseBump) == 0xf4);
};

// The compiler's own symbol of the constructor, for its hook (src/hook/tables/cTSProductPatternEntries.cpp).
extern "C" const uint8_t AN_cTSRoofPatternEntry_Constructor;
