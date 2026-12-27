#pragma once
// The products the lots are built of: the catalogue's own product classes (src/ts), filled in here instead of by the
// game's scripts. Ids, names and prices are ours, except where the world gives an id a meaning; those say so.
#include "lot_geometry_catalog.h"

#include "ts/cTSProductBuildStructures.h"
#include "ts/cTSProductPartition.h"
#include "ts/cTSProductPatternTerrain.h"

#include <cstdint>

namespace golden::build {

// Partitions. Wall 1 is the plain wall, the one the walls above ask to stand on (worldstructure::IsSegmentSupported).
inline constexpr uint32_t kWall = 1;
inline constexpr uint32_t kDeckRail = 0x31, kFoundationWall = 0x32, kPoolWall = 0x33;
inline constexpr uint32_t kRoofWall = 3; // the world's own id for the walls under a gable
inline constexpr uint32_t kFence = 0x120;
inline constexpr uint32_t kGate = 0x201;      // a fence arch: an opening that joins two fences
inline constexpr uint32_t kStageWall = 0x12d; // the world's own id for the walls round a stage
inline constexpr uint32_t kUnknownPart = 0x777;

inline constexpr uint32_t kDeck = 1, kFoundation = 2;
inline constexpr uint32_t kPool = 3, kStage = 4; // the world's own ids
inline constexpr uint32_t kDiagonalDeck = 6;     // the area is a diamond
inline constexpr uint32_t kNoDeck = 0xffffffff;

inline constexpr uint32_t kStairs = 0x51;

// Prices of a wall, a tile of floor, of deck and of roof. A used thing is worth 80 percent.
inline constexpr int32_t kWallPrice = 70, kFencePrice = 40, kGatePrice = 200;
inline constexpr int32_t kTilesPrice = 12, kCarpetPrice = 5, kDeckPrice = 20, kFoundationPrice = 8, kRoofPrice = 10;
inline constexpr float kUsedValue = 0.8f;

class Catalogue final : public lotcatalog::ScriptCatalog {
public:
    Catalogue()
    {
        DefinePart(mWall, kWall, kWallPrice, DeleteTools::kPartition);
        DefineDeckWall(mDeckRail, kDeckRail);
        DefineDeckWall(mFoundationWall, kFoundationWall);
        DefineDeckWall(mPoolWall, kPoolWall);
        DefinePart(mRoofWall, kRoofWall, 0, DeleteTools::kRoof);
        DefinePart(mFence, kFence, kFencePrice, DeleteTools::kPartition);
        DefinePart(mGate, kGate, kGatePrice, DeleteTools::kPartition);
        DefinePart(mStageWall, kStageWall, kFencePrice, 0);
        mStageWall.SetKind(PartitionKind::StageWall);
        mStageWall.SetVerticalSpan(VerticalSpan::Stage);
        mStageWall.SetBearsLoad(false);
        mStageWall.SetBlocksLight(false);
        for (cTSProductWall *const wall : {&mWall, &mDeckRail, &mFoundationWall, &mPoolWall, &mStageWall, &mRoofWall})
            wall->SetDefaultPatternName("blank");

        DefineDeck(mDeck, kDeck, DeckKind::Deck, kDeckRail, kDeckPrice);
        DefineDeck(mFoundation, kFoundation, DeckKind::Foundation, kFoundationWall, kFoundationPrice);
        DefineDeck(mDiagonalDeck, kDiagonalDeck, DeckKind::Deck, kDeckRail, kDeckPrice);
        DefineDeck(mPool, kPool, DeckKind::Pool, kPoolWall, 0);
        DefineDeck(mStage, kStage, DeckKind::Stage, kStageWall, 0);

        DefineFloor(mTiles, "tiles", kTilesPrice);
        DefineFloor(mCarpet, "carpet", kCarpetPrice);
        DefineFloor(mBoards, "boards", 1);
        DefineFloor(mCeiling, "156eb748", 0); // what loading gives a floor as its underside
        DefinePattern(kWallPattern, "blank", "wall_blank");

        mRoof.AddRef();
        mRoof.SetPrice(kRoofPrice);
        mRoof.SetRoofFloorPatternName("boards");
        mStairs.AddRef();
        mStairs.SetGuid(kStairs);
    }

    void *FindWallPartByKey(uint32_t key) override
    {
        if (key == kFence) return static_cast<cITSProductPartition *>(&mFence);
        if (key == kGate) return static_cast<cITSProductPartition *>(&mGate);
        return static_cast<cITSProductPartition *>(WallOf(key));
    }
    void *FindWallPart(uint32_t key) override { return FindWallPartByKey(key); }
    void *FindWallByKey(uint32_t key) override { return static_cast<cITSProductWall *>(WallOf(key)); }
    void *FindFenceByKey(uint32_t key, bool orDefault) override
    {
        return key == kFence || orDefault ? static_cast<cITSProductFence *>(&mFence) : nullptr;
    }
    void *GetDefaultFence() override { return static_cast<cITSProductFence *>(&mFence); }
    void *FindFenceArchByKey(uint32_t key, bool orDefault) override
    {
        return key == kGate || orDefault ? static_cast<cITSProductFenceArch *>(&mGate) : nullptr;
    }

    void *FindDeckFoundationByKey(uint32_t key) override
    {
        for (cTSProductDeckFoundation *const deck : {&mDeck, &mFoundation, &mDiagonalDeck, &mPool, &mStage})
            if (deck->GetDeckFoundationId() == key) return static_cast<cITSProductDeckFoundation *>(deck);
        return nullptr;
    }
    void *FindDeckFoundation(uint32_t key) override { return FindDeckFoundationByKey(key); }
    void *FindStairs(uint32_t key) override
    {
        return key == kStairs ? static_cast<cITSProductModularStairs *>(&mStairs) : nullptr;
    }
    void *FindRoof(uint32_t) override { return static_cast<cITSProductRoof *>(&mRoof); } // one for every type

    void *FindPattern(uint32_t type, const char *name, bool orDefault) override
    {
        if (type != kFloorPattern) return lotcatalog::ScriptCatalog::FindPattern(type, name, orDefault);
        if (!name) return nullptr;
        for (cTSProductPattern *const pattern : {&mTiles, &mCarpet, &mBoards, &mCeiling})
            if (_stricmp(pattern->GetPatternName(), name) == 0) return static_cast<cITSProductPattern *>(pattern);
        return orDefault ? static_cast<cITSProductPattern *>(&mTiles) : nullptr;
    }
    float GetValueScale() override { return kUsedValue; }

private:
    // The products are members: the reference each gets first keeps Release from ever deleting one.
    static void DefinePart(cTSProductPartition &part, uint32_t id, int32_t price, uint32_t tools)
    {
        part.AddRef();
        part.SetPartitionId(id);
        part.SetPrice(static_cast<uint32_t>(price));
        part.AddDeleteTools(tools);
    }
    // The walls round a deck come with it: they are free, and only the deck tools take them down.
    static void DefineDeckWall(cTSProductWall &wall, uint32_t id) { DefinePart(wall, id, 0, DeleteTools::kLevelRoom); }
    static void DefineDeck(cTSProductDeckFoundation &deck, uint32_t id, DeckKind kind, uint32_t wall, int32_t price)
    {
        deck.AddRef();
        deck.SetDeckFoundationId(id);
        deck.SetKind(kind);
        deck.SetVariant(id == kDiagonalDeck);
        deck.SetWallStyleId(wall);
        deck.SetFloorPatternName("boards");
        deck.SetPrice(static_cast<uint32_t>(price));
        deck.SetSupportLayout(0); // no posts under it, which would be objects
    }
    static void DefineFloor(cTSProductPattern &floor, const char *name, int32_t price)
    {
        floor.AddRef();
        floor.SetPatternType(PatternType::Floor);
        floor.SetPatternName(name);
        floor.SetMaterialName(name);
        floor.SetPrice(static_cast<uint32_t>(price));
    }

    cTSProductWall *WallOf(uint32_t key)
    {
        for (cTSProductWall *const wall : {&mWall, &mDeckRail, &mFoundationWall, &mPoolWall, &mStageWall, &mRoofWall})
            if (wall->GetPartitionId() == key) return wall;
        return nullptr;
    }

    cTSProductWall mWall, mDeckRail, mFoundationWall, mPoolWall, mStageWall, mRoofWall;
    cTSProductFence mFence;
    cTSProductFenceArch mGate;
    cTSProductDeckFoundation mDeck, mFoundation, mDiagonalDeck, mPool, mStage;
    cTSProductModularStairs mStairs;
    cTSProductRoof mRoof;
    cTSProductPattern mTiles, mCarpet, mBoards, mCeiling;
};

} // namespace golden::build
