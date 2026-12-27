#pragma once
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "ts/cITSNewNeighborhoodSpecification.h"
#include "ts/cTSNeighborhoodInfo.h"

#include <cstddef>
#include <cstdint>

// cTSNewNeighborhoodSpecification (0x9c bytes, the game's vtables 0xdc9d7c at +0 and 0xdc9d98 at +8): what the player asked for
// in the new-neighbourhood dialog, carried to the game state controller that makes it. COM class 0xcd9e27e2, made only by the
// factory Create. Lane 261226g. RVAs are 1.18.0.187.
class cTSNewNeighborhoodSpecification : public cRZUnknown, public cITSNewNeighborhoodSpecification {
public:
    static constexpr uint32_t kVTable = 0xdc9d7c; // the game's
    static constexpr uint32_t kSpecificationVTable = 0xdc9d98;

    static cITSNewNeighborhoodSpecification *__cdecl Create(); // 0x473de0: the COM factory, a new one, not counted

    cTSNewNeighborhoodSpecification() = default;
    ~cTSNewNeighborhoodSpecification() noexcept override; // 0x472650; slot 3, 0x472aa0 (the deleting one)

    bool QueryInterface(uint32_t riid, void **out) override;      // slot 0, 0x477310 (+8 thunk 0x47733f)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }   // slot 1, folded
    uint32_t Release() override { return cRZUnknown::Release(); } // slot 2, folded

    // cITSNewNeighborhoodSpecification (face at +8)
    void SetName(const cIGZString *name) override { mName = *name; }                             // slot 3, 0x479a70
    void SetTerrainFile(const cIGZString *path) override { mTerrainFile = *path; }               // slot 4, 0x479c20
    void SetDescription(const cIGZString *description) override { mDescription = *description; } // slot 5, 0x4799b0
    void SetThumbnail(cIGZUnknown *thumbnail) override { mThumbnail = thumbnail; }               // slot 6, 0x479c60
    void SetTerrainType(const cIGZString *type) override { mTerrainType = *type; }               // slot 7, 0x479c50
    void SetKind(uint32_t kind) override { mKind = kind; }                                       // slot 8, folded 0x230b00
    void SetCategory(int32_t category) override { mCategory = category; }                        // slot 9, folded 0x479930
    void SetTemplate(cITSNeighborhoodInfo *info) override { mTemplate = info; }                  // slot 10, folded 0x436cf0
    void CopyFromTemplate(cITSNeighborhoodInfo *info) override;                                  // slot 11, 0x476210
    const cIGZString *GetName() override { return &mName; }                                      // slot 12, folded 0x18ea60
    const cIGZString *GetTerrainFile() override { return &mTerrainFile; }                        // slot 13, folded 0x2441e0
    const cIGZString *GetDescription() override { return &mDescription; }                        // slot 14, folded 0x474200
    cIGZUnknown *GetThumbnail() override { return mThumbnail.Get(); }                            // slot 15, folded 0x238f10
    const cIGZString *GetTerrainType() override { return &mTerrainType; }                        // slot 16, folded 0x475c90
    uint32_t GetKind() override { return mKind; }                                                // slot 17, folded 0x22fa70
    int32_t GetCategory() override { return mCategory; }                                         // slot 18, folded 0x24bda0
    cITSNeighborhoodInfo *GetTemplate() override { return mTemplate.Get(); }                     // slot 19, folded 0x231570
    void DescribeNeighborhood(cITSNeighborhoodInfo *info) override;                              // slot 20, 0x473b00

    cRZString mName;                                 // +0x0c
    cRZString mTerrainFile;                          // +0x2c
    cRZString mDescription;                          // +0x4c
    cRZString mTerrainType;                          // +0x6c
    cRZAutoRefCount<cIGZUnknown> mThumbnail;         // +0x8c
    cRZAutoRefCount<cITSNeighborhoodInfo> mTemplate; // +0x90
    // DEVIATION(init): the original's constructor leaves these two as the heap had them.
    uint32_t mKind = 0;                              // +0x94: nhood_ui::Kind
    int32_t mCategory = 0;                           // +0x98
};
static_assert(offsetof(cTSNewNeighborhoodSpecification, mName) == 0x0c);
static_assert(offsetof(cTSNewNeighborhoodSpecification, mTerrainType) == 0x6c);
static_assert(offsetof(cTSNewNeighborhoodSpecification, mThumbnail) == 0x8c);
static_assert(offsetof(cTSNewNeighborhoodSpecification, mKind) == 0x94);
static_assert(sizeof(cTSNewNeighborhoodSpecification) == 0x9c);
