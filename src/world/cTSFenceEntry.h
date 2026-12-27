#pragma once
#include "world/PatternPropertyIO.h"
#include "world/cTSPatternBase.h"

#include <cstddef>
#include <cstdint>
#include <string>

// cITSFenceEntry (interface id 0x2cb230aa, 14 slots): what a fence adds to a pattern entry. A half wall is a fence too.
class cITSFenceEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2cb230aa;

    virtual cITSPatternEntryBase *GetPatternEntry() = 0; // slot 3: the entry's pattern face, no reference added
    virtual const char *GetRailModel() = 0;              // slot 4
    virtual const char *GetDiagonalRailModel() = 0;      // slot 5
    virtual const char *GetPostModel() = 0;              // slot 6
    virtual float GetHeight() = 0;                       // slot 7
    virtual uint32_t MayWalkOver() = 0;                  // slot 8
    virtual uint32_t GetPostSpacing() = 0;               // slot 9: tiles from one post to the next
    virtual uint32_t IsHalfWall() = 0;                   // slot 10
    virtual uint32_t BearsLoad() = 0;                    // slot 11
    virtual uint32_t HasNoShadow() = 0;                  // slot 12
    virtual uint32_t IsGreenhouse() = 0;                 // slot 13
};

// cTSFenceEntry: a fence or half wall of the pattern catalogue, 0xe0 bytes; vtables 0xeb4fc4 (+0) and 0xeb5038 (the
// fence face, +0x78). RVAs are 1.18.0.187. "Folded" as in cTSPatternBase.h; "shared" is one body for several of the
// entry classes.
class cTSFenceEntry : public cTSPatternBase, public cITSFenceEntry {
public:
    cTSFenceEntry();           // 0xc9f840
    ~cTSFenceEntry() override; // 0xc9fe60; slot 25, deleting destructor 0xca0590

    // Both faces (the second's entries are the compiler's thunks: 0xca3021, and the folded 0xca0aef and 0xca4605)
    bool QueryInterface(uint32_t riid, void **out) override;          // slot 0, 0xca2ff0
    uint32_t AddRef() override { return cTSPatternBase::AddRef(); }   // slot 1, folded 0x146a50
    uint32_t Release() override { return cTSPatternBase::Release(); } // slot 2, 0xca4600: a jump to the base's

    // cITSPatternEntryBase
    void SaveToPropertySet(cIGZPropertySetString *set) override;                         // slot 23, 0xca1790
    void LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment) override; // slot 24, 0xca3690
    void CopyFrom(cITSPatternEntryBase *other) override;                                 // slot 26, 0xca0e40

    // cITSFenceEntry
    cITSPatternEntryBase *GetPatternEntry() override { return this; }                  // slot 3, folded 0x2b6ed0
    const char *GetRailModel() override { return mRailModel.c_str(); }                 // slot 4, folded 0xb7b760
    const char *GetDiagonalRailModel() override { return mDiagonalRailModel.c_str(); } // slot 5, shared 0xca1430
    const char *GetPostModel() override { return mPostModel.c_str(); }                 // slot 6, shared 0xca2e60
    float GetHeight() override { return mHeight; }                                     // slot 7, 0xca2870 (4 bytes)
    uint32_t MayWalkOver() override { return mMayWalkOver; }                           // slot 8, folded 0x169f60
    uint32_t GetPostSpacing() override { return mPostSpacing; }                        // slot 9, folded 0x16e970
    uint32_t IsHalfWall() override { return mIsHalfWall; }                             // slot 10, folded 0x1e0950
    uint32_t BearsLoad() override { return mBearsLoad; }                               // slot 11, folded 0x1dff70
    uint32_t HasNoShadow() override { return mHasNoShadow; }                           // slot 12, folded 0x229b60
    uint32_t IsGreenhouse() override { return mIsGreenhouse; }                         // slot 13, folded 0x230120

    // Null empties a text.
    void SetRailModel(const char *text) { AssignText(mRailModel, text); }                 // folded 0xb81bc0
    void SetDiagonalRailModel(const char *text) { AssignText(mDiagonalRailModel, text); } // shared 0xca4750
    void SetPostModel(const char *text) { AssignText(mPostModel, text); }                 // shared 0xca4860
    void SetMayWalkOver(uint32_t yes) { mMayWalkOver = yes; }                             // 0xca4800
    void SetIsHalfWall(uint32_t yes) { mIsHalfWall = yes; }                               // folded 0xb81ce0
    void SetPostSpacing(uint32_t tiles) { mPostSpacing = tiles; }                         // folded 0xb81b30
    void SetBearsLoad(uint32_t yes) { mBearsLoad = yes; }                                 // folded 0xa695c0
    void SetHasNoShadow(uint32_t yes) { mHasNoShadow = yes; }                             // folded 0xa6ca60
    void SetIsGreenhouse(uint32_t yes) { mIsGreenhouse = yes; }                           // folded 0x22e6a0
    void SetHeight(float height) { mHeight = height; }                                    // 0xca47d0

private:
    friend struct cTSFenceEntryLayout;

    std::string mRailModel;
    std::string mDiagonalRailModel;
    std::string mPostModel;
    uint32_t mMayWalkOver = 0;
    uint32_t mIsHalfWall = 0;
    uint32_t mPostSpacing = 1;
    uint32_t mBearsLoad = 0;
    uint32_t mHasNoShadow = 0;
    uint32_t mIsGreenhouse = 0;
    float mHeight = 0.0f;
};

struct cTSFenceEntryLayout {
    static_assert(sizeof(cTSFenceEntry) == 0xe0);
    static_assert(offsetof(cTSFenceEntry, mRailModel) == 0x7c);
    static_assert(offsetof(cTSFenceEntry, mDiagonalRailModel) == 0x94);
    static_assert(offsetof(cTSFenceEntry, mPostModel) == 0xac);
    static_assert(offsetof(cTSFenceEntry, mMayWalkOver) == 0xc4);
    static_assert(offsetof(cTSFenceEntry, mIsHalfWall) == 0xc8);
    static_assert(offsetof(cTSFenceEntry, mPostSpacing) == 0xcc);
    static_assert(offsetof(cTSFenceEntry, mBearsLoad) == 0xd0);
    static_assert(offsetof(cTSFenceEntry, mHasNoShadow) == 0xd4);
    static_assert(offsetof(cTSFenceEntry, mIsGreenhouse) == 0xd8);
    static_assert(offsetof(cTSFenceEntry, mHeight) == 0xdc);
};

// The compiler's own symbol of the constructor, for its hook (src/hook/tables/cTSProductPatternEntries.cpp).
extern "C" const uint8_t AN_cTSFenceEntry_Constructor;
