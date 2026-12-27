#pragma once
#include "world/PatternPropertyIO.h"
#include "world/cTSPatternBase.h"

#include <cstddef>
#include <cstdint>
#include <string>

// cITSCANHEntry (interface id 0x6d619371, 12 slots): what a neighborhood object (a tree, a stone, a landmark, an
// effect; CANH in its files' names) adds to a pattern entry.
class cITSCANHEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6d619371;

    virtual cITSPatternEntryBase *GetPatternEntry() = 0; // slot 3: the entry's pattern face, no reference added
    virtual const char *GetModelName() = 0;              // slot 4
    virtual uint32_t IsAllowedInLot() = 0;               // slot 5
    virtual uint32_t GetRemoveOnLotPlop() = 0;           // slot 6: goes when a lot is put down on it
    virtual uint32_t GetPlacementSurface() = 0;          // slot 7: 0, 1 or 2
    virtual uint32_t IsAllowedOnRoad() = 0;              // slot 8
    virtual const char *GetSort() = 0;                   // slot 9: "flora", "stone", "landmark", "effects" ...
    virtual uint32_t GetThumbnailGroup() = 0;            // slot 10
    virtual uint32_t GetThumbnailInstance() = 0;         // slot 11
};

// cTSCANHEntry: a neighborhood object of the pattern catalogue, 0xc4 bytes; vtables 0xeb5074 (+0) and 0xeb50e8 (the
// neighborhood object face, +0x78). The catalogue makes its cTSProductNeighborhoodObject from it (0xc130db). RVAs are
// 1.18.0.187. "Folded" as in cTSPatternBase.h; "shared" is one body for several of the entry classes.
class cTSCANHEntry : public cTSPatternBase, public cITSCANHEntry {
public:
    cTSCANHEntry();           // 0xc9f7b0
    ~cTSCANHEntry() override; // 0xc9fda0; slot 25, deleting destructor 0xca0560

    // Both faces (the second's entries are the compiler's thunks: 0xca2fe1, and the folded 0xca0aef and 0xca4605)
    bool QueryInterface(uint32_t riid, void **out) override;          // slot 0, 0xca2fb0
    uint32_t AddRef() override { return cTSPatternBase::AddRef(); }   // slot 1, folded 0x146a50
    uint32_t Release() override { return cTSPatternBase::Release(); } // slot 2, 0xca4600: a jump to the base's

    // cITSPatternEntryBase
    void SaveToPropertySet(cIGZPropertySetString *set) override;                         // slot 23, 0xca1450
    void LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment) override; // slot 24, 0xca3380
    void CopyFrom(cITSPatternEntryBase *other) override;                                 // slot 26, 0xca0d50

    // cITSCANHEntry
    cITSPatternEntryBase *GetPatternEntry() override { return this; }       // slot 3, folded 0x2b6ed0
    const char *GetModelName() override { return mModelName.c_str(); }      // slot 4, folded 0xb7b760
    uint32_t IsAllowedInLot() override { return mAllowedInLot; }            // slot 5, folded 0x1694c0
    uint32_t GetRemoveOnLotPlop() override { return mRemoveOnLotPlop; }     // slot 6, folded 0x1674c0
    uint32_t GetPlacementSurface() override { return mPlacementSurface; }   // slot 7, folded 0x147800
    uint32_t IsAllowedOnRoad() override { return mAllowedOnRoad; }          // slot 8, folded 0x1674b0
    const char *GetSort() override { return mSort.c_str(); }                // slot 9, shared 0xca1430
    uint32_t GetThumbnailGroup() override { return mThumbnailGroup; }       // slot 10, folded 0x1674d0
    uint32_t GetThumbnailInstance() override { return mThumbnailInstance; } // slot 11, folded 0x145520

    // Null empties a text.
    void SetModelName(const char *text) { AssignText(mModelName, text); }           // folded 0xb81bc0
    void SetSort(const char *text) { AssignText(mSort, text); }                     // shared 0xca4750
    void SetPlacementSurface(uint32_t surface) { mPlacementSurface = surface; }     // folded 0x4820e0
    void SetAllowedInLot(uint32_t yes) { mAllowedInLot = yes; }                     // 0xca4700
    void SetAllowedOnRoad(uint32_t yes) { mAllowedOnRoad = yes; }                   // folded 0x482520
    void SetRemoveOnLotPlop(uint32_t yes) { mRemoveOnLotPlop = yes; }               // folded 0x94c3c0
    void SetThumbnailGroup(uint32_t group) { mThumbnailGroup = group; }             // folded 0x3af6b0
    void SetThumbnailInstance(uint32_t instance) { mThumbnailInstance = instance; } // folded 0x157200

private:
    friend struct cTSCANHEntryLayout;

    std::string mModelName;
    std::string mSort;
    // DEVIATION(init): 0xc9f816 the original's constructor sets the numbers from +0xb0 to +0xb8 only: the
    // placement surface and the thumbnail's key hold whatever the memory held until they are loaded or copied.
    uint32_t mPlacementSurface = 0;
    uint32_t mAllowedInLot = 0;
    uint32_t mAllowedOnRoad = 0;
    uint32_t mRemoveOnLotPlop = 0;
    uint32_t mThumbnailGroup = 0;
    uint32_t mThumbnailInstance = 0;
};

struct cTSCANHEntryLayout {
    static_assert(sizeof(cTSCANHEntry) == 0xc4);
    static_assert(offsetof(cTSCANHEntry, mModelName) == 0x7c);
    static_assert(offsetof(cTSCANHEntry, mSort) == 0x94);
    static_assert(offsetof(cTSCANHEntry, mPlacementSurface) == 0xac);
    static_assert(offsetof(cTSCANHEntry, mAllowedInLot) == 0xb0);
    static_assert(offsetof(cTSCANHEntry, mAllowedOnRoad) == 0xb4);
    static_assert(offsetof(cTSCANHEntry, mRemoveOnLotPlop) == 0xb8);
    static_assert(offsetof(cTSCANHEntry, mThumbnailGroup) == 0xbc);
    static_assert(offsetof(cTSCANHEntry, mThumbnailInstance) == 0xc0);
};

// The compiler's own symbol of the constructor, for its hook (src/hook/tables/cTSProductPatternEntries.cpp).
extern "C" const uint8_t AN_cTSCANHEntry_Constructor;
