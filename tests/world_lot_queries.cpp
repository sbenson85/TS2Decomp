// Differential tests for src/world/WorldLotQueries.{h,cpp} (lane 261213g):
//   0x7ddeb0 ComputeArchitectureValue
//   0x7de700 IsTileCeilingTooLow
//   0x7df240 GetTileRouteCost
//   0x7df300 IsTileSupported
//   0x7df930 HasLotArchitecture
//   0x7e1750 IsDeckFoundationKind1
//   0x7e1d30 IsDeckFoundationKind2
//   0x7e2340 AnyQuadrantIsDeckFoundation
//   0x7e2c80 ComputeLandValue
//   0x7f1fa0 HasRoomDividingWall
//   0x7f29a0 TileEdgeQuery
//   0x7f2b50 AwningKindAndTurns
//   0x7f3830 AwningInsetAllCorners
//   0x7f4120 AwningInsetOneCorner
//   0x7f4200 AwningInsetTwoCorners
//
// Narrowings:
//   - ComputeLandValue (0x7e2c80) is tested over valid lot dimensions (-1000..1000) where float * 6.5 / 100 fits
//     within the IEEE-754 2^22 magic-rounding range.
//   - TileEdgeQuery (0x7f29a0) keeps pair.second < 40 (the original leaves kind/turns uninitialized for >= 40).
//   - Unreplaced awning edge builders 0x7f3950, 0x7f3340, 0x7f2f50 are patched with deterministic stand-ins on both sides.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "worldfx.h"

#include "gz/cIGZUnknown.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"
#include "world/cWallGraph.h"
#include "world/cWorldDB.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <vector>

namespace {

using nTSWorld::LayerVertex;
using nTSWorld::WorldName;
using nTSWorld::WorldPair;
using nTSWorld::WorldTile;
using worldlot::LayerVertexVector;
using worldmath::TileQuadrant;
using worldstructure::WallSegment;

uint32_t FloatBits(float f)
{
    uint32_t u = 0;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

std::vector<int32_t> gLog;

void PushLog(std::initializer_list<int32_t> vals)
{
    gLog.insert(gLog.end(), vals.begin(), vals.end());
}

// ---- Minimal C++ fakes for cIProductMaterial / cIPatternProduct / cIWallPartProduct / cIDeckFoundationProduct ----

struct FakeProductBase : public virtual cIGZUnknown, public virtual cIProductMaterial {
    int32_t sortKey = 0;
    int32_t tag = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    void SetSideValues(uint32_t, uint32_t, uint32_t) override {}
    void UnidentifiedMaterialSlot1() override {}
    void UnidentifiedMaterialSlot2() override {}
    void UnidentifiedMaterialSlot3() override {}
    void UnidentifiedMaterialSlot4() override {}
    void UnidentifiedMaterialSlot5() override {}
    void UnidentifiedMaterialSlot6() override {}
    void SetKindOneFlag(uint32_t) override {}
    void UnidentifiedMaterialSlot8() override {}
    void SetMaterialValue(uint32_t) override {}
    void UnidentifiedMaterialSlot10() override {}
    void UnidentifiedMaterialSlot11() override {}
    void UnidentifiedMaterialSlot12() override {}
    void NoteNamedMaterial() override {}
    void UnidentifiedMaterialSlot14() override {}
    void SetObjectSortValue(uint32_t) override {}
    void SetFireplaceValue(uint32_t) override {}
    void UnidentifiedMaterialSlot17() override {}
    void UnidentifiedMaterialSlot18() override {}
    void UnidentifiedMaterialSlot19() override {}
    int32_t SortKey() override
    {
        PushLog({0x101, tag, sortKey});
        return sortKey;
    }
    float scoreScale = 0.0f, scoreBase = 0.0f;
    float ScoreScale() override
    {
        PushLog({0x103, tag, static_cast<int32_t>(FloatBits(scoreScale))});
        return scoreScale;
    }
    float ScoreBase() override
    {
        PushLog({0x105, tag, static_cast<int32_t>(FloatBits(scoreBase))});
        return scoreBase;
    }
    void UnidentifiedMaterialSlot23() override {}
    void UnidentifiedMaterialSlot24() override {}
    void UnidentifiedMaterialSlot25() override {}
    bool GetSideValues(uint32_t, uint32_t *, uint32_t *, uint32_t *) override { return false; }
    void UnidentifiedMaterialSlot27() override {}
    bool IsSubstitute() override { return false; }
    bool SortsFirst() override { return false; }
    void UnidentifiedMaterialSlot30() override {}
    const char *GetMaterialName() override { return ""; }
    void UnidentifiedMaterialSlot32() override {}
    void UnidentifiedMaterialSlot33() override {}
    bool GetResource(uint32_t *) override { return false; }
};

struct FakePatternProduct : public cIPatternProduct, public FakeProductBase {
    float routeCost = 1.0f;

    void SetId(uint32_t) override {}
    void SetDefaultKey(const char *) override {}
    const char *GetKey() override { return ""; }
    const char *GetDefaultKey() override { return ""; }
    bool HasOwnDefault() override { return false; }

    void UnidentifiedSlot0() override {}
    void UnidentifiedSlot1() override {}
    void UnidentifiedSlot2() override {}
    void UnidentifiedSlot3() override {}
    void UnidentifiedSlot4() override {}
    void UnidentifiedSlot5() override {}
    uint32_t PatternType() override { return 1; }
    const char *PatternName() override { return ""; }
    const char *MaterialName() override { return ""; }
    const char *DisplayName() override { return ""; }
    float RouteCost() override
    {
        PushLog({0x102, tag, static_cast<int32_t>(FloatBits(routeCost))});
        return routeCost;
    }
    const char *OrderingName() override { return ""; }
};

struct FakeWallPartProduct : public cIWallPartProduct, public FakeProductBase {
    uint8_t queryA = 0;

    void SetId(uint32_t) override {}
    void SetDefaultKey(uint32_t) override {}
    uint32_t GetKey() override { return 0; }
    uint32_t GetDefaultKey() override { return 0; }
    bool HasOwnDefault() override { return false; }

    void UnidentifiedSlot0() override {}
    void UnidentifiedSlot1() override {}
    void UnidentifiedSlot2() override {}
    void UnidentifiedSlot3() override {}
    void UnidentifiedSlot4() override {}
    void UnidentifiedSlot5() override {}
    void UnidentifiedSlot6() override {}
    void UnidentifiedSlot7() override {}
    void UnidentifiedSlot8() override {}
    void UnidentifiedSlot9() override {}
    void UnidentifiedSlot10() override {}
    void UnidentifiedSlot11() override {}
    void UnidentifiedSlot12() override {}
    void UnidentifiedSlot13() override {}
    void UnidentifiedSlot14() override {}
    void UnidentifiedSlot15() override {}
    void UnidentifiedSlot16() override {}
    void UnidentifiedSlot17() override {}
    void SetSide(uint32_t) override {}
    void UnidentifiedSlot19() override {}
    void UnidentifiedSlot20() override {}
    void UnidentifiedSlot21() override {}
    void CreatePart(uint32_t, void **) override {}
    uint32_t PartKey() override { return 0; }
    int32_t Kind() override { return 0; }
    uint8_t UnidentifiedQueryA() override
    {
        PushLog({0x103, tag, queryA});
        return queryA;
    }
    uint8_t UnidentifiedQueryB() override { return 0; }
    uint8_t UnidentifiedQueryC() override { return 0; }
    uint8_t UnidentifiedQueryD() override { return 0; }
    uint8_t UnidentifiedQueryE() override { return 0; }
    void UnidentifiedSlot30() override {}
    void UnidentifiedSlot31() override {}
    int32_t GraphRole() override { return 0; }
    void UnidentifiedSlot33() override {}
    void UnidentifiedSlot34() override {}
    uint8_t IsSolid() override { return 0; }
    uint8_t DividesRoomKind2() override { return 0; }
    uint8_t DividesRoomKind1() override { return 0; }
    uint8_t DividesRoomKind0() override { return 0; }
    void UnidentifiedSlot39() override {}
    uint8_t UsesRoleGraphs() override { return 0; }
};

struct FakeDeckProduct : public cIDeckFoundationProduct, public FakeProductBase {
    uint32_t deckKind = 0;

    void SetId(uint32_t) override {}
    void SetDefaultKey(uint32_t) override {}
    uint32_t GetKey() override { return 0; }
    uint32_t GetDefaultKey() override { return 0; }
    bool HasOwnDefault() override { return false; }

    void UnidentifiedSlot0() override {}
    void UnidentifiedSlot1() override {}
    void UnidentifiedSlot2() override {}
    void UnidentifiedSlot3() override {}
    void UnidentifiedSlot4() override {}
    void UnidentifiedSlot5() override {}
    void UnidentifiedSlot6() override {}
    void UnidentifiedSlot7() override {}
    void UnidentifiedSlot8() override {}
    void UnidentifiedSlot9() override {}
    void SetSide(uint32_t) override {}
    void CreatePart(uint32_t, void **) override {}
    uint32_t DeckKind() override
    {
        PushLog({0x104, tag, static_cast<int32_t>(deckKind)});
        return deckKind;
    }
    uint32_t PartKey() override { return 0; }
};

// ---- Fake cITSCatalog and cITSGlobals ----

struct FakeCatalog : public cITSCatalog {
    FakeWallPartProduct wallParts[8];
    bool hasWallPart[8] = {};
    FakeDeckProduct decks[8];
    bool hasDeck[8] = {};
    FakePatternProduct wallPatterns[4];
    bool hasWallPattern[4] = {};
    FakePatternProduct floorPatterns[4];
    bool hasFloorPattern[4] = {};

    FakeCatalog()
    {
        for (int i = 0; i < 8; ++i) {
            wallParts[i].tag = 10 + i;
            decks[i].tag = 20 + i;
        }
        for (int i = 0; i < 4; ++i) {
            wallPatterns[i].tag = 30 + i;
            floorPatterns[i].tag = 40 + i;
        }
    }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void Init() override {}
    void Shutdown() override {}
    void Load() override {}
    void Unload() override {}
    void ParsePatternKeysFrom(void *) override {}
    bool AllSegmentsOfKindOne(void *) override { return false; }
    bool FindFirstKnownSegment(void *, void **) override { return false; }
    void AddPattern(uint32_t, void *) override {}
    uint32_t GetObjectCount() override { return 0; }
    bool AddObject(void *) override { return false; }
    void *GetObjectAt(uint32_t) override { return nullptr; }
    void *FindObject(const void *) override { return nullptr; }
    bool RemoveObject(void *) override { return false; }
    uint32_t GetWallPartCount() override { return 0; }
    void *GetWallPartAt(uint32_t) override { return nullptr; }
    void *FindWallPart(uint32_t) override { return nullptr; }
    void *FindWallPartByKey(uint32_t key) override
    {
        PushLog({0x201, static_cast<int32_t>(key)});
        if (key < 8 && hasWallPart[key]) return static_cast<cIWallPartProduct *>(&wallParts[key]);
        return nullptr;
    }
    uint32_t GetWallCount() override { return 0; }
    void *GetWallAt(uint32_t) override { return nullptr; }
    void *FindWall(uint32_t) override { return nullptr; }
    void *FindWallByKey(uint32_t) override { return nullptr; }
    uint32_t GetFenceCount() override { return 0; }
    void *GetFenceAt(uint32_t) override { return nullptr; }
    void *FindFenceByKey(uint32_t, bool) override { return nullptr; }
    void *GetDefaultFence() override { return nullptr; }
    bool RemoveFence(void *) override { return false; }
    uint32_t GetHalfWallCount() override { return 0; }
    void *GetHalfWallAt(uint32_t) override { return nullptr; }
    void *FindHalfWallByKey(uint32_t) override { return nullptr; }
    uint32_t GetFenceArchCount() override { return 0; }
    void *GetFenceArchAt(uint32_t) override { return nullptr; }
    void *FindFenceArchByKey(uint32_t, bool) override { return nullptr; }
    void *GetDefaultFenceArch() override { return nullptr; }
    uint32_t GetDeckFoundationCount() override { return 0; }
    void *GetDeckFoundationAt(uint32_t) override { return nullptr; }
    void *FindDeckFoundation(uint32_t) override { return nullptr; }
    void *FindDeckFoundationByKey(uint32_t key) override
    {
        PushLog({0x202, static_cast<int32_t>(key)});
        if (key < 8 && hasDeck[key]) return static_cast<cIDeckFoundationProduct *>(&decks[key]);
        return nullptr;
    }
    uint32_t GetPatternCount(uint32_t) override { return 0; }
    void *GetPatternAt(uint32_t, uint32_t) override { return nullptr; }
    void *FindPattern(uint32_t type, const char *name, bool orDefault) override
    {
        int32_t idx = (name && name[0] >= '0' && name[0] <= '3') ? (name[0] - '0') : -1;
        PushLog({0x203, static_cast<int32_t>(type), idx, orDefault ? 1 : 0});
        if (idx < 0) return nullptr;
        if (type == 0 && hasWallPattern[idx]) return static_cast<cIPatternProduct *>(&wallPatterns[idx]);
        if (type == 1 && hasFloorPattern[idx]) return static_cast<cIPatternProduct *>(&floorPatterns[idx]);
        return nullptr;
    }
    void *GetDefaultPattern(uint32_t) override { return nullptr; }
    bool RemovePattern(void *) override { return false; }
    uint32_t GetTerrainBrushCount() override { return 0; }
    void *GetTerrainBrushAt(uint32_t) override { return nullptr; }
    void *FindTerrainBrush(const char *) override { return nullptr; }
    uint32_t GetTerrainPaintCount() override { return 0; }
    void *GetTerrainPaintAt(uint32_t) override { return nullptr; }
    void *FindTerrainPaint(const char *) override { return nullptr; }
    bool RemoveTerrainPaint(void *) override { return false; }
    uint32_t GetStairsCount() override { return 0; }
    void *GetStairsAt(uint32_t) override { return nullptr; }
    void *FindStairs(uint32_t) override { return nullptr; }
    uint32_t GetFireplaceCount() override { return 0; }
    void *GetFireplaceAt(uint32_t) override { return nullptr; }
    void *FindFireplace(uint32_t) override { return nullptr; }
    uint32_t GetAwningCount() override { return 0; }
    void *GetAwningAt(uint32_t) override { return nullptr; }
    void *FindAwning(uint32_t) override { return nullptr; }
    void *FindAwningByKey(uint32_t) override { return nullptr; }
    uint32_t GetRoofCount() override { return 0; }
    void *GetRoofAt(uint32_t) override { return nullptr; }
    void *FindRoof(uint32_t) override { return nullptr; }
    uint32_t GetRoofPatternCount() override { return 0; }
    void *GetRoofPatternAt(uint32_t) override { return nullptr; }
    void *FindRoofPattern(uint32_t, bool) override { return nullptr; }
    void *GetDefaultRoofPattern() override { return nullptr; }
    bool RemoveRoofPattern(void *) override { return false; }
    uint32_t GetExtraCount() override { return 0; }
    void *GetExtraAt(uint32_t) override { return nullptr; }
    void *FindExtra(uint32_t) override { return nullptr; }
    void *GetRandomRootExtra() override { return nullptr; }
    bool RemoveExtra(void *) override { return false; }
    uint32_t GetUserToolCount() override { return 0; }
    void *GetUserToolAt(uint32_t) override { return nullptr; }
    void *FindUserTool(uint32_t) override { return nullptr; }
    uint32_t UnidentifiedSlot78() override { return 0; }
    float GetValueScale() override { return 1.0f; }
    bool SortFences() override { return false; }
    void AddRoofPattern(void *) override {}
    void AddFence(void *, bool) override {}
    void AddHalfWall(void *) override {}
    void AddExtra(void *) override {}
    void AddTerrainPaint(void *) override {}
    void ParseHeldPatternKeys() override {}
    void AddObjectsFromDefinitions() override {}
    void LoadPatterns(uint32_t, GZStringList *) override {}
    void LoadTerrainBrushes(GZStringList *) override {}
    void LoadTerrainPaints(GZStringList *) override {}
    void LoadWallsAndFences() override {}
    void LoadWalls(GZStringList *) override {}
    void LoadFences(GZStringList *) override {}
    void LoadFenceArches(GZStringList *) override {}
    void LoadDeckFoundations(GZStringList *) override {}
    void LoadModularStairs(GZStringList *) override {}
    void LoadFireplaces(GZStringList *) override {}
    void LoadAwnings(GZStringList *) override {}
    void LoadRoofs(GZStringList *) override {}
    void LoadRoofPatterns(GZStringList *) override {}
    void LoadUserToolProxies(GZStringList *) override {}
    void ResolveWallPartKeys() override {}
    void ApplyDefaultPattern(uint32_t) override {}
    void ApplyDefaultRoofPattern() override {}
    void ApplyMaterialValues() override {}
    void ApplyPatternMaterialValues() override {}
    void ApplyFenceMaterialValues() override {}
    void ApplyFenceArchMaterialValues() override {}
    void ApplyRoofPatternMaterialValues() override {}
};

struct FakeGlobals : public cITSGlobals {
    cITSCatalog *catalog = nullptr;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void *GetSimulator() override { return nullptr; }
    cITSWantSimulator *GetWantFearService() override { return nullptr; }
    void *GetMemorySimulator() override { return nullptr; }
    cITSNeighborhood *GetNeighborhood() override { return nullptr; }
    void *GetUnidentified34() override { return nullptr; }
    ifaces::cITSNeighborhoodManager *GetNeighborhoodManager() override { return nullptr; }
    ifaces::cITSFamilyManager *GetFamilyManager() override { return nullptr; }
    ifaces::cITSNeighborManager *GetNeighborManager() override { return nullptr; }
    cITSNHoodTerrain *GetNeighborhoodTerrain() override { return nullptr; }
    void *GetOccupantManager() override { return nullptr; }
    void *GetLot() override { return nullptr; }
    void *GetLotCatalog() override { return nullptr; }
    void *GetUIBridge() override { return nullptr; }
    cITSCatalog *GetCatalog() override
    {
        PushLog({0x210, catalog != nullptr ? 1 : 0});
        return catalog;
    }
    ifaces::cITSInventory *GetGlobalInventory() override { return nullptr; }
    void *GetRouteManager() override { return nullptr; }
    void *GetAttractionManager() override { return nullptr; }
    void *GetEnvironmentScoreManager() override { return nullptr; }
    void *GetConfigurationManager() override { return nullptr; }
    void *GetConfigurationChangeManager() override { return nullptr; }
    ifaces::cITSGameStateController *GetGameStateController() override { return nullptr; }
    ifaces::GscObjectDefTable *GetObjectDefTable() override { return nullptr; }
    cITSObjectTypeAttributeManager *GetObjectTypeAttributes() override { return nullptr; }
    ifaces::GscObjectTable *GetObjectTable() override { return nullptr; }
    void *GetGeneticsManager() override { return nullptr; }
    void *GetNeighborGeneticDataTable() override { return nullptr; }
    void *GetUnidentified84() override { return nullptr; }
    void *GetCameraEffectsSupport() override { return nullptr; }
    bool TestingCheatsEnabled() override { return false; }
    bool TextDebuggingEnabled() override { return false; }
    void *GetWeatherInfo() override { return nullptr; }
    void *SetSimulator(void *) override { return nullptr; }
    void *SetWantFearService(void *) override { return nullptr; }
    void *SetMemorySimulator(void *) override { return nullptr; }
    void *SetNeighborhood(void *) override { return nullptr; }
    void *SetUnidentified34(void *) override { return nullptr; }
    void *SetNeighborhoodManager(void *) override { return nullptr; }
    void *SetNeighborhoodTerrain(void *) override { return nullptr; }
    void *SetUnidentified6C(void *) override { return nullptr; }
    void *SetFamilyManager(void *) override { return nullptr; }
    void *SetNeighborManager(void *) override { return nullptr; }
    void *SetLotCatalog(void *) override { return nullptr; }
    void *SetLot(void *) override { return nullptr; }
    void *SetGlobalInventory(void *) override { return nullptr; }
    void *SetRouteManager(void *) override { return nullptr; }
    void *SetAttractionManager(void *) override { return nullptr; }
    void *SetEnvironmentScoreManager(void *) override { return nullptr; }
    void *SetObjectDefTable(void *) override { return nullptr; }
    void *SetObjectTypeAttributes(void *) override { return nullptr; }
    void *SetObjectTable(void *) override { return nullptr; }
    void *SetNeighborGeneticDataTable(void *) override { return nullptr; }
    void *SetUnidentified84(void *) override { return nullptr; }
    void *SetCameraEffectsSupport(void *) override { return nullptr; }
    void SetTestingCheatsEnabled(uint32_t) override {}
    void SetTextDebuggingEnabled(bool) override {}
    void *SetWeatherInfo(void *) override { return nullptr; }
};

FakeGlobals *gFakeGlobals = nullptr;
cITSGlobals *__cdecl StandTSGlobals()
{
    PushLog({0x211});
    return gFakeGlobals;
}

// ---- Fake cIWallGraph, cIPartitionManager, cIWorldDB ----

struct FakeWallGraph : public nTSWorld::cIWallGraph {
    bool found = false;
    int dummySection = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void Reset() override {}
    void SetRoomManager(nTSWorld::cIRoomManager *) override {}
    void Init(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t) override {}
    void ShiftLevels(int32_t, bool) override {}
    void AddWall(const float *) override {}
    void RemoveWall(const float *) override {}
    nTSWorld::cIWallVertex *VertexAt(uint32_t) override { return nullptr; }
    nTSWorld::cIWallVertex *FindVertex(const float *) override { return nullptr; }
    nTSWorld::cIWallSection *SectionAt(uint32_t) override { return nullptr; }
    nTSWorld::cIWallSection *FindWall(const float *seg) override
    {
        PushLog({0x301, static_cast<int32_t>(FloatBits(seg[0])), static_cast<int32_t>(FloatBits(seg[1])),
                 static_cast<int32_t>(FloatBits(seg[3])), static_cast<int32_t>(FloatBits(seg[4]))});
        return found ? reinterpret_cast<nTSWorld::cIWallSection *>(&dummySection) : nullptr;
    }
    bool CheckRooms(bool) override { return false; }
    void ClearFlags() override {}
    uint32_t SectionCount() override { return 0; }
    uint32_t VertexCount() override { return 0; }
    nTSWorld::cIWallVertex *FaceAt(uint32_t) override { return nullptr; }
    uint32_t FaceCount() override { return 0; }
    bool AnyWallCrosses(const float *, const float *, float *, float *, float *) override { return false; }
    bool WallInRect(const float *, int32_t, float *) override { return false; }
    bool AnyWallNear(const float *, float, float *, float *, float *) override { return false; }
    bool VisibleWalls(const nTSWorld::LightSet *, const float *, int32_t, nTSWorld::WallSegmentSet *) override
    {
        return false;
    }
    void Validate() override {}
};

static const char *const kPatNames[5] = {"0", "1", "2", "3", "x"};

struct FakePartitionManager : public nTSWorld::cIPartitionManager {
    std::vector<WallSegment> segments;
    std::vector<uint32_t> wallIds;
    uint32_t fenceCount = 0;
    FakeWallGraph *graph5 = nullptr;
    uint32_t salt = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    void SetBounds(int32_t, int32_t, int32_t, int32_t) override {}
    void SetLevels(int32_t, int32_t) override {}
    bool Write(void *) override { return false; }
    bool Read(void *) override { return false; }
    bool Restart() override { return false; }
    bool Reset() override { return false; }
    void ShiftLevels(int32_t, bool) override {}
    void SetLevelCount(int32_t) override {}
    void Rebuild() override {}
    bool AddWall(uint32_t, const WorldName *, const WorldName *, const WallSegment *) override { return false; }
    bool RemoveWall(const WallSegment *) override { return false; }
    bool AddUnnamedWall(uint32_t, const WallSegment *) override { return false; }
    bool RemoveUnnamedWall(const WallSegment *) override { return false; }
    bool AddBareSegment(uint32_t, const WallSegment *) override { return false; }
    bool RemoveBareSegment(const WallSegment *) override { return false; }
    bool AddFence(uint32_t, const WorldName *, const WorldName *, const WallSegment *) override { return false; }
    bool RemoveFence(const WallSegment *) override { return false; }
    uint32_t FenceCount() override
    {
        PushLog({0x310, static_cast<int32_t>(fenceCount)});
        return fenceCount;
    }
    WallSegment GetFence(uint32_t) override { return {}; }
    uint32_t FenceEdgeCount(const LayerVertex *) override { return 0; }
    bool HasFenceVertex(const LayerVertex *) override { return false; }
    bool FenceInCell(const worlditer::TileCoord *) override { return false; }
    bool FenceOnCellEdge(const worlditer::TileCoordBit *) override { return false; }
    bool HasFenceSegment(const WallSegment *) override { return false; }
    WallSegment FenceSegment(const WallSegment *) override { return {}; }
    bool IsSolid(const WallSegment *) override { return false; }
    bool SetPost(const LayerVertex *, uint32_t) override { return false; }
    bool RemovePostAs(const LayerVertex *, uint32_t) override { return false; }
    bool RemovePost(const LayerVertex *) override { return false; }
    void UpdatePost(const LayerVertex *) override {}
    bool PlacePost(const LayerVertex *, uint32_t) override { return false; }
    bool SetWallPattern(const WorldName *, const WallSegment *) override { return false; }
    bool SetFencePattern(const WorldName *, const WallSegment *) override { return false; }
    void BroadcastRoomChanges() override {}
    void SetRegion(uint32_t, const nTSWorld::PartitionRegion *, bool) override {}
    nTSWorld::cIWallGraph *GraphForKind(int32_t kind) override
    {
        PushLog({0x311, kind});
        return kind == 5 ? graph5 : nullptr;
    }
    bool WallHasRecord(const WallSegment *) override { return false; }
    bool HasWallVertex(const LayerVertex *) override { return false; }
    bool WallOnCellEdge(const worlditer::TileCoordBit *) override { return false; }
    bool HasWallSegment(const WallSegment *) override { return false; }
    bool HasBareSegment(const WallSegment *) override { return false; }
    WallSegment BareSegment(const WallSegment *) override { return {}; }
    bool WallOnDiagonal(const worlditer::TileCoord *) override { return false; }
    bool FenceOnDiagonal(const worlditer::TileCoord *) override { return false; }
    WallSegment WallSegmentOf(const WallSegment *) override { return {}; }
    uint32_t GetWallId(const WallSegment *seg) override
    {
        uint32_t id = 0;
        for (size_t i = 0; i < segments.size(); ++i) {
            if (std::memcmp(&segments[i], seg, sizeof(WallSegment)) == 0) {
                id = wallIds[i];
                break;
            }
        }
        PushLog({0x312, static_cast<int32_t>(seg->from.x), static_cast<int32_t>(seg->from.y), seg->from.level,
                 static_cast<int32_t>(id)});
        return id;
    }
    WorldName GetWallRecord(const WallSegment *seg) override
    {
        uint32_t idx = (salt + static_cast<uint32_t>(seg->from.x) * 3u + static_cast<uint32_t>(seg->to.x) * 5u +
                        static_cast<uint32_t>(seg->from.y) * 7u) %
                       5u;
        PushLog({0x313, static_cast<int32_t>(seg->from.x), static_cast<int32_t>(seg->to.x), static_cast<int32_t>(idx)});
        return {kPatNames[idx]};
    }
    WorldName GetFenceRecord(const WallSegment *seg) override
    {
        uint32_t idx = (salt + 2u + static_cast<uint32_t>(seg->from.x) * 5u + static_cast<uint32_t>(seg->to.y) * 3u) % 5u;
        PushLog({0x314, static_cast<int32_t>(seg->from.x), static_cast<int32_t>(seg->to.x), static_cast<int32_t>(idx)});
        return {kPatNames[idx]};
    }
    void WallPatternNames(nTSWorld::PatternNameSet *) override {}
    bool UsesWallPattern(const WorldName *) override { return false; }
    uint32_t SegmentCount() override
    {
        PushLog({0x315, static_cast<int32_t>(segments.size())});
        return static_cast<uint32_t>(segments.size());
    }
    WallSegment GetSegment(uint32_t index) override
    {
        PushLog({0x316, static_cast<int32_t>(index)});
        return segments[index];
    }
    uint32_t WallEdgeCount(const LayerVertex *) override { return 0; }
    WallSegment WallEdgeAt(const LayerVertex *, uint32_t) override { return {}; }
    bool HasPost(const LayerVertex *) override { return false; }
    uint32_t PostCount() override { return 0; }
    bool PrunePosts(nTSWorld::LayerVertexList *) override { return false; }
    uint32_t WallsAtVertex(const LayerVertex *, uint32_t *) override { return 0; }
    uint32_t BestPostFor(const LayerVertex *) override { return 0; }
    bool IsStraightPost(const LayerVertex *) override { return false; }
    uint32_t GetPostId(const LayerVertex *) override { return 0; }
    uint32_t UnnamedWallCount() override { return 0; }
    WallSegment GetUnnamedWall(uint32_t) override { return {}; }
    uint32_t UnnamedEdgeCount(const LayerVertex *) override { return 0; }
    bool HasUnnamedVertex(const LayerVertex *) override { return false; }
    bool UnnamedInCell(const worlditer::TileCoord *) override { return false; }
    bool UnnamedOnCellEdge(const worlditer::TileCoordBit *) override { return false; }
    bool HasUnnamedSegment(const WallSegment *) override { return false; }
    WallSegment UnnamedSegment(const WallSegment *) override { return {}; }
    uint32_t UnnamedWallId(const WallSegment *) override { return 0; }
    uint32_t Kind2IdAt(const LayerVertex *) override { return 0; }
    void GetTiles(int16_t, nTSWorld::QuadrantList *, int32_t) override {}
    // The room queries (lane 261214zj): tiles and rooms drawn from the salt, so both sides see the same answers.
    std::vector<int16_t> roomsOnLevel;
    TileQuadrant FirstTile(int16_t room, int32_t kind) override
    {
        const TileQuadrant t = RoomTile(room, kind, 11u);
        PushLog({0x320, room, kind, t.x, t.y, t.level, int32_t(t.quadrant)});
        return t;
    }
    TileQuadrant RandomTile(int16_t room, int32_t kind) override
    {
        const TileQuadrant t = RoomTile(room, kind, 13u);
        PushLog({0x321, room, kind, t.x, t.y, t.level, int32_t(t.quadrant)});
        return t;
    }
    int16_t GetRoomAtTile(const TileQuadrant *t, int32_t kind, bool flag) override
    {
        const int16_t room = RoomFrom(uint32_t(t->x) * 3u + uint32_t(t->y) * 7u + uint32_t(t->level) * 11u + t->quadrant);
        PushLog({0x322, t->x, t->y, t->level, int32_t(t->quadrant), kind, flag ? 1 : 0, room});
        return room;
    }
    int16_t GetRoomAtPosition(const float *p, int32_t kind, bool flag) override
    {
        const uint32_t x = FloatBits(p[0]), y = FloatBits(p[1]), z = FloatBits(p[2]);
        const int16_t room = RoomFrom(x * 3u + y * 5u + z);
        PushLog({0x323, int32_t(x), int32_t(y), int32_t(z), kind, flag ? 1 : 0, room});
        return room;
    }
    void GetRooms(int32_t, nTSWorld::RoomIdSet *) override {}
    void GetRoomsOnLevel(int32_t level, int32_t kind, nTSWorld::RoomIdSet *out) override
    {
        PushLog({0x324, level, kind, static_cast<int32_t>(out->size()), static_cast<int32_t>(roomsOnLevel.size())});
        out->insert(roomsOnLevel.begin(), roomsOnLevel.end());
    }
    int16_t RoomFrom(uint32_t h) const { return static_cast<int16_t>(int32_t(((h + salt) * 2654435761u) >> 29) - 1); }
    TileQuadrant RoomTile(int16_t room, int32_t kind, uint32_t extra) const
    {
        uint32_t h = (salt + uint32_t(room) * extra + uint32_t(kind)) * 2654435761u;
        h ^= h >> 15;
        return {static_cast<int32_t>(h % 13u) - 6, static_cast<int32_t>((h >> 8) % 13u) - 6,
                static_cast<int32_t>((h >> 16) % 5u) - 2, static_cast<uint8_t>(h >> 24)};
    }
    bool RegionCorners(uint32_t, const float *, float *) override { return false; }
    float RegionHeight(uint32_t) override { return 0.0f; }
    const nTSWorld::RoomIdSet *AdjacentRooms(int16_t) override { return nullptr; }
    void RepostWalls(int32_t) override {}
    void RemoveRaisedWalls() override {}
};

struct FakeWorldDB : public nTSWorld::cIWorldDB {
    FakePartitionManager *partitions = nullptr;
    int32_t minX = 0, minY = 0, maxX = 1, maxY = 1, minLevel = 0, maxLevel = 1;
    float wallHeight = 3.0f;
    uint32_t salt = 0;

    // Explicit overrides for targeted tests:
    bool useExplicit = false;
    bool insideRet = true;
    bool byteTileRet = false;
    bool hasFloorRet = true;
    bool hasAnyFloorRet = false;
    bool hasFloorOrGroundRet = false;
    bool hasAnyFloorOrGroundRet = false;
    bool insideCornersMask[8] = {true, true, true, true, true, true, true, true};
    int insideCornersIdx = 0;
    float elevations[8] = {};
    int elevIdx = 0;
    const char *floorPatOverride = "0";
    uint32_t deckIdOverride = 0;
    WorldPair awningPair = {0xffffffffu, 0};

    uint32_t HashCoord(const WorldTile *t, uint32_t extra = 0) const
    {
        uint32_t h = (salt + extra) * 2654435761u;
        for (uint32_t v : {uint32_t(t->x), uint32_t(t->y), uint32_t(t->level)}) {
            h = (h ^ v) * 16777619u + (h >> 13);
        }
        return h;
    }

    uint32_t HashTile(const WorldTile *t, uint32_t extra = 0) const
    {
        uint32_t h = HashCoord(t, extra);
        return (h ^ uint32_t(uint8_t(t->segments))) * 16777619u + (h >> 13);
    }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Write(ifaces::cIGZOStream *) override { return false; }
    bool Read(ifaces::cIGZIStream *) override { return false; }
    uint32_t GetGZCLSID() override { return 0; }
    void SetBounds(int32_t, int32_t, int32_t, int32_t) override {}
    void SetLevels(int32_t, int32_t) override {}
    bool Save(void *, bool) override { return false; }
    bool Load(void *, cITSLotInfo *) override { return false; }
    bool Reset() override { return false; }
    bool Create(int32_t, void *, uint32_t) override { return false; }
    void PlaceLotEdgeObjects(uint32_t) override {}
    void SetFloorPattern(const WorldName *, const WorldTile *) override {}
    void SetFloorRotation(const uint16_t *, const WorldTile *) override {}
    void SetFloorPatternB(const WorldName *, const WorldTile *) override {}
    void SetFloorRotationB(const uint16_t *, const WorldTile *) override {}
    void SetFloorPatternQuiet(const WorldName *, const WorldTile *) override {}
    void SetFloorElevation(float, const WorldTile *) override {}
    void SetFloorElevationQuiet(float, const WorldTile *) override {}
    void SetFloorVisibility(uint8_t, const WorldTile *) override {}
    void AddObjectRects(int32_t, const FootprintRects *, int32_t) override {}
    void AddObjectAt(int32_t, const nTSWorld::WorldPoint *) override {}
    void RemoveObject(int32_t) override {}
    bool GetObjectCells(int32_t, nTSWorld::WorldCellList *) override { return false; }
    void RemoveObjectAt(int32_t, const nTSWorld::WorldPoint *) override {}
    void SetObjectVertex(int32_t, const LayerVertex *) override {}
    void RemoveObjectVertex(int32_t, const LayerVertex *) override {}
    void SetByteTile(uint8_t, const WorldTile *) override {}
    void SetDeckFoundation(const uint32_t *, const WorldTile *) override {}
    void SetAwning(const uint32_t *, const WorldTile *) override {}
    void SetAwningPair(const nTSWorld::AwningTile *, const WorldTile *) override {}
    void SetMinGrade(int32_t) override {}
    void SetName(cIGZString *) override {}
    bool PostsMessages() override { return false; }
    nTSWorld::cIWorldTerrain *GetTerrain() override { return nullptr; }
    nTSWorld::cIWorldLayer *GetRoofs() override { return nullptr; }
    nTSWorld::cIWorldLayer *GetPools() override { return nullptr; }
    nTSWorld::cIWorldLayer *GetCurvedPools() override { return nullptr; }
    nTSWorld::cIPartitionManager *GetPartitions() override
    {
        PushLog({0x401});
        return partitions;
    }
    WorldName GetEmptyPatternName() override { return {""}; }
    WorldName GetDefaultPatternName() override { return {""}; }
    WorldName GetUnderlayPatternName() override { return {""}; }
    WorldName GetFloorPatternName(const WorldTile *t) override
    {
        const char *p = useExplicit ? floorPatOverride : kPatNames[HashTile(t, 1) % 5u];
        PushLog({0x402, t->x, t->y, t->level, int32_t(uint8_t(t->segments)), p ? p[0] : -1});
        return {p};
    }
    uint32_t GetFloorRotation(const WorldTile *) override { return 0; }
    WorldName GetFloorPatternNameB(const WorldTile *) override { return {""}; }
    uint32_t GetFloorRotationB(const WorldTile *) override { return 0; }
    void GetPatternNames(nTSWorld::PatternNameSet *) override {}
    bool HasPattern(const WorldName *) override { return false; }
    bool GetFloorVisibility(const WorldTile *, uint8_t *) override { return false; }
    bool HasFloor(const WorldTile *t, int8_t mask, bool checkVis) override
    {
        bool r = useExplicit ? hasFloorRet : (((HashCoord(t, 2) ^ uint32_t(uint8_t(mask))) % 3u) != 0);
        PushLog({0x403, t->x, t->y, t->level, int32_t(uint8_t(mask)), checkVis ? 1 : 0, r ? 1 : 0});
        return r;
    }
    bool HasAnyFloor(const WorldTile *t, int8_t mask, bool checkVis) override
    {
        bool r = useExplicit ? hasAnyFloorRet : (((HashCoord(t, 3) ^ uint32_t(uint8_t(mask))) % 5u) == 0);
        PushLog({0x404, t->x, t->y, t->level, int32_t(uint8_t(mask)), checkVis ? 1 : 0, r ? 1 : 0});
        return r;
    }
    bool HasFloorOrGround(const WorldTile *t, int8_t mask, bool checkVis) override
    {
        PushLog({0x405, t->x, t->y, t->level, int32_t(uint8_t(mask)), checkVis ? 1 : 0});
        return hasFloorOrGroundRet;
    }
    bool HasAnyFloorOrGround(const WorldTile *t, int8_t mask, bool checkVis) override
    {
        PushLog({0x406, t->x, t->y, t->level, int32_t(uint8_t(mask)), checkVis ? 1 : 0});
        return hasAnyFloorOrGroundRet;
    }
    bool HasFloorAbove(const WorldTile *, int8_t, bool) override { return false; }
    bool HasAnyFloorAbove(const WorldTile *, int8_t, bool) override { return false; }
    bool IsAboveGround(const WorldTile *) override { return false; }
    bool GetByteTile(const WorldTile *t) override
    {
        bool r = useExplicit ? byteTileRet : ((HashCoord(t, 4) % 4u) == 0);
        PushLog({0x407, t->x, t->y, t->level, r ? 1 : 0});
        return r;
    }
    uint32_t GetDeckFoundation(const WorldTile *t) override
    {
        uint32_t r = useExplicit ? deckIdOverride : (HashTile(t, 5) % 8u);
        PushLog({0x408, t->x, t->y, t->level, int32_t(uint8_t(t->segments)), static_cast<int32_t>(r)});
        return r;
    }
    uint32_t GetAwning(const WorldTile *) override { return 0; }
    WorldPair GetAwningPair(const WorldTile *t) override
    {
        PushLog({0x409, t->x, t->y, t->level, static_cast<int32_t>(awningPair.first),
                 static_cast<int32_t>(awningPair.second)});
        return awningPair;
    }
    bool IsFloorEmpty(const WorldTile *, int8_t) override { return false; }
    float GetElevation(const WorldTile *t) override
    {
        float v = elevations[elevIdx++ & 7];
        PushLog({0x40a, t->x, t->y, t->level, static_cast<int32_t>(FloatBits(v))});
        return v;
    }
    float GetTerrainHeight(int32_t, int32_t) override { return 0.0f; }
    float GetGroundElevation(int32_t, int32_t) override { return 0.0f; }
    int32_t CountObjects(const WorldTile *) override { return 0; }
    int32_t FindObject(int32_t, const WorldTile *, bool) override { return -1; }
    int32_t GetObjectAt(int32_t, const WorldTile *, bool) override { return 0; }
    int32_t ObjectAtVertex(const LayerVertex *) override { return 0; }
    bool IsInWorldPoint(const nTSWorld::WorldPoint *) override { return false; }
    bool IsInsideCorners(const WorldTile *t) override
    {
        bool r = insideCornersMask[insideCornersIdx++ & 7];
        PushLog({0x40b, t->x, t->y, t->level, r ? 1 : 0});
        return r;
    }
    bool IsInside(const WorldTile *t) override
    {
        bool r = useExplicit ? insideRet : ((HashCoord(t, 6) % 4u) != 0);
        PushLog({0x40c, t->x, t->y, t->level, r ? 1 : 0});
        return r;
    }
    bool IsInWorld(float, float) override { return false; }
    bool IsInterior(const WorldTile *) override { return false; }
    bool IsInteriorPoint(float, float) override { return false; }
    float GetMinXF() override { return static_cast<float>(minX); }
    float GetMinYF() override { return static_cast<float>(minY); }
    float GetMaxXF() override { return static_cast<float>(maxX); }
    float GetMaxYF() override { return static_cast<float>(maxY); }
    float GetWidthF() override { return static_cast<float>(maxX - minX); }
    float GetHeightF() override { return static_cast<float>(maxY - minY); }
    int32_t GetMinX() override { return minX; }
    int32_t GetMinY() override { return minY; }
    int32_t GetMaxX() override { return maxX; }
    int32_t GetMaxY() override { return maxY; }
    int32_t GetWidth() override { return maxX - minX; }
    int32_t GetHeight() override { return maxY - minY; }
    float GetTileSize() override { return 1.0f; }
    int32_t GetMinLevel() override
    {
        PushLog({0x40d, minLevel});
        return minLevel;
    }
    int32_t GetMaxLevel() override { return maxLevel; }
    int32_t GetLevelCount() override { return maxLevel - minLevel + 1; }
    float GetLevelTop() override { return 0.0f; }
    float GetLevelBottom() override { return 0.0f; }
    float GetMaxGradeHeight() override { return 0.0f; }
    float GetLevelHeight() override { return 0.0f; }
    float GetWallHeight() override
    {
        PushLog({0x40e, static_cast<int32_t>(FloatBits(wallHeight))});
        return wallHeight;
    }
    float GetFoundationHeight() override { return 0.0f; }
    uint8_t UnevenTilesFloorable() override { return 0; }
    int32_t minGrade = 0;
    int32_t GetMinGrade() override
    {
        PushLog({0x40f, minGrade});
        return minGrade;
    }
    bool GetName(cIGZString *) override { return false; }
    nTSWorld::cIWorldOutsideSupport *GetOutsideSupport() override { return nullptr; }
};

struct ScopedWorldDb {
    void **cell = GameAddress<void *>(worldsvc::kWorldDbCell);
    void *saved = nullptr;
    explicit ScopedWorldDb(nTSWorld::cIWorldDB *db)
    {
        saved = *cell;
        *cell = db;
    }
    ~ScopedWorldDb() { *cell = saved; }
};

// Stand-in for TileHasFlaggedObject (0x7e56e0) in IsTileSupported tests
bool gFlaggedObjRet = false;
bool __cdecl StandTileHasFlaggedObject(const WorldTile *tile)
{
    PushLog({0x501, tile->x, tile->y, tile->level, int32_t(uint8_t(tile->segments)), gFlaggedObjRet ? 1 : 0});
    return gFlaggedObjRet;
}

// Stand-in for IsDeckFoundationTile (0x7e0380) in HasLotArchitecture tests
uint32_t gDeckTileSalt = 0;
bool __cdecl StandIsDeckFoundationTile(const TileQuadrant *q)
{
    bool r = (((gDeckTileSalt + uint32_t(q->x) * 3u + uint32_t(q->y) * 5u + uint32_t(q->level) * 7u) % 7u) == 0);
    PushLog({0x502, q->x, q->y, q->level, int32_t(q->quadrant), r ? 1 : 0});
    return r;
}

// Stand-ins for open awning edge builders (0x7f3950, 0x7f3340, 0x7f2f50) in TileEdgeQuery tests
int32_t gOpenBuilderCount = 0;
int32_t __cdecl StandBuilder5(const int32_t *tile, const uint32_t *turns, LayerVertex *out)
{
    PushLog({0x605, tile[0], tile[1], tile[2], static_cast<int32_t>(*turns), gOpenBuilderCount});
    for (int32_t i = 0; i < gOpenBuilderCount; ++i) {
        out[i] = {static_cast<float>(tile[0]) + 0.1f * static_cast<float>(i),
                  static_cast<float>(tile[1]) + 0.2f * static_cast<float>(i), tile[2] + i};
    }
    return gOpenBuilderCount;
}
int32_t __cdecl StandBuilder8(const int32_t *tile, const uint32_t *turns, LayerVertex *out)
{
    PushLog({0x608, tile[0], tile[1], tile[2], static_cast<int32_t>(*turns), gOpenBuilderCount});
    for (int32_t i = 0; i < gOpenBuilderCount; ++i) {
        out[i] = {static_cast<float>(tile[0]) + 0.3f * static_cast<float>(i),
                  static_cast<float>(tile[1]) + 0.4f * static_cast<float>(i), tile[2] - i};
    }
    return gOpenBuilderCount;
}
int32_t __cdecl StandBuilder9(const int32_t *tile, const uint32_t *turns, nTSWorld::cIWorldDB *world, LayerVertex *out)
{
    PushLog({0x609, tile[0], tile[1], tile[2], static_cast<int32_t>(*turns), world != nullptr ? 1 : 0,
             gOpenBuilderCount});
    for (int32_t i = 0; i < gOpenBuilderCount; ++i) {
        out[i] = {static_cast<float>(tile[0]) + 0.5f * static_cast<float>(i),
                  static_cast<float>(tile[1]) + 0.6f * static_cast<float>(i), tile[2]};
    }
    return gOpenBuilderCount;
}

} // namespace

// ---------------------------------------------------------------------------
// 1. 0x7e2c80 ComputeLandValue
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_ComputeLandValue, 0x7e2c80)
{
    auto orig = ctx.Original<int32_t(__cdecl *)(int32_t, int32_t)>(0x7e2c80);
    const int32_t widths[] = {-100, -10, -1, 0, 1, 5, 10, 20, 30, 40, 50, 60, 100, 150, 200, 300, 500, 600};
    const int32_t depths[] = {-100, -10, -1, 0, 1, 5, 10, 20, 30, 40, 50, 60, 100, 150, 200, 300, 500, 600};
    for (int32_t w : widths) {
        for (int32_t d : depths) {
            ++ctx.cases;
            const int32_t a = orig(w, d);
            const int32_t b = worldlot::ComputeLandValue(w, d);
            if (a != b) ctx.Fail("ComputeLandValue(%d, %d): orig=%d ours=%d", w, d, a, b);
        }
    }
    // Half-way rounding ties: w * 6.5 * d / 100 == k + 0.5 for even & odd k (e.g. w=10, d=10 -> 6.5; w=10, d=30 -> 19.5)
    for (int32_t d = 1; d <= 100; ++d) {
        ++ctx.cases;
        const int32_t a = orig(10, d);
        const int32_t b = worldlot::ComputeLandValue(10, d);
        if (a != b) ctx.Fail("ComputeLandValue(10, %d): orig=%d ours=%d", d, a, b);
    }
}

// ---------------------------------------------------------------------------
// 3. 0x7e1750 IsDeckFoundationKind1 & 0x7e1d30 IsDeckFoundationKind2
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_DeckFoundationKindWrappers, 0x7e1750)
{
    auto orig1 = ctx.Original<bool(__cdecl *)(const uint32_t *)>(0x7e1750);
    auto orig2 = ctx.Original<bool(__cdecl *)(const uint32_t *)>(0x7e1d30);

    FakeCatalog catalog;
    FakeGlobals globals;
    globals.catalog = &catalog;
    gFakeGlobals = &globals;
    shape::StandIn globalsStand{0x20ddfbu, &TSGlobals, &StandTSGlobals};

    for (uint32_t i = 0; i < 8; ++i) {
        catalog.hasDeck[i] = (i != 0);
        catalog.decks[i].deckKind = i;
    }

    for (uint32_t key = 0; key < 10; ++key) {
        ++ctx.cases;
        gLog.clear();
        const bool a1 = orig1(&key);
        const auto logA1 = gLog;
        gLog.clear();
        const bool b1 = worldlot::IsDeckFoundationKind1(&key);
        if (a1 != b1 || logA1 != gLog) ctx.Fail("IsDeckFoundationKind1(%u): %d vs %d", key, a1, b1);

        ++ctx.cases;
        gLog.clear();
        const bool a2 = orig2(&key);
        const auto logA2 = gLog;
        gLog.clear();
        const bool b2 = worldlot::IsDeckFoundationKind2(&key);
        if (a2 != b2 || logA2 != gLog) ctx.Fail("IsDeckFoundationKind2(%u): %d vs %d", key, a2, b2);
    }
}

// ---------------------------------------------------------------------------
// 4. 0x7e2340 AnyQuadrantIsDeckFoundation
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_AnyQuadrantIsDeckFoundation, 0x7e2340)
{
    auto orig = ctx.Original<bool(__cdecl *)(const TileQuadrant *)>(0x7e2340);

    FakeCatalog catalog;
    for (uint32_t i = 0; i < 8; ++i) {
        catalog.hasDeck[i] = (i != 0);
        catalog.decks[i].deckKind = i; // kinds 3 and 5 are deck foundations
    }
    FakeGlobals globals;
    globals.catalog = &catalog;
    gFakeGlobals = &globals;
    shape::StandIn globalsStand{0x20ddfbu, &TSGlobals, &StandTSGlobals};

    FakeWorldDB world;
    ScopedWorldDb worldScope(&world);

    std::mt19937 rng(26121304u);
    for (int i = 0; i < 200; ++i) {
        world.salt = rng();
        const uint8_t mask = (i < 16) ? static_cast<uint8_t>(i) : static_cast<uint8_t>(rng() & 0xffu);
        const TileQuadrant q = {static_cast<int32_t>(rng() % 11) - 5, static_cast<int32_t>(rng() % 11) - 5,
                                static_cast<int32_t>(rng() % 5) - 2, mask};
        ++ctx.cases;
        gLog.clear();
        const bool a = orig(&q);
        const auto logA = gLog;
        gLog.clear();
        const bool b = worldlot::AnyQuadrantIsDeckFoundation(&q);
        if (a != b || logA != gLog) ctx.Fail("AnyQuadrantIsDeckFoundation case %d: %d vs %d", i, a, b);
    }
}

// ---------------------------------------------------------------------------
// 5. 0x7df930 HasLotArchitecture
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_HasLotArchitecture, 0x7df930)
{
    auto orig = ctx.Original<bool(__cdecl *)()>(0x7df930);

    FakePartitionManager partitions;
    FakeWorldDB world;
    world.partitions = &partitions;
    ScopedWorldDb worldScope(&world);
    shape::StandIn deckStand{0x7e0380u, &worldheights::IsDeckFoundationTile, &StandIsDeckFoundationTile};

    // Case 1: SegmentCount() > 0 -> immediate true
    partitions.segments.push_back({});
    ++ctx.cases;
    gLog.clear();
    bool a = orig();
    auto logA = gLog;
    gLog.clear();
    bool b = worldlot::HasLotArchitecture();
    if (a != b || logA != gLog || !b) ctx.Fail("HasLotArchitecture with segments");

    // Case 2: SegmentCount() == 0 across varied worlds (empty, byte-tile excluded, floor hit, deck hit, none)
    partitions.segments.clear();
    std::mt19937 rng(26121305u);
    for (int i = 0; i < 120; ++i) {
        world.minX = 0;
        world.minY = 0;
        world.maxX = (i == 0) ? -1 : static_cast<int32_t>(rng() % 3);
        world.maxY = (i == 0) ? -1 : static_cast<int32_t>(rng() % 3);
        world.minLevel = 0;
        world.maxLevel = static_cast<int32_t>(rng() % 2);
        world.salt = rng();
        gDeckTileSalt = rng();
        world.useExplicit = (i >= 100);
        if (world.useExplicit) {
            world.byteTileRet = (i % 3 == 0);
            world.hasAnyFloorRet = (i % 3 == 1);
        }

        ++ctx.cases;
        gLog.clear();
        a = orig();
        logA = gLog;
        gLog.clear();
        b = worldlot::HasLotArchitecture();
        if (a != b || logA != gLog) ctx.Fail("HasLotArchitecture case %d: %d vs %d", i, a, b);
    }
}

// ---------------------------------------------------------------------------
// 6. 0x7ddeb0 ComputeArchitectureValue
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_ComputeArchitectureValue, 0x7ddeb0)
{
    auto orig = ctx.Original<int32_t(__cdecl *)()>(0x7ddeb0);

    FakeCatalog catalog;
    FakeGlobals globals;
    globals.catalog = &catalog;
    gFakeGlobals = &globals;
    shape::StandIn globalsStand{0x20ddfbu, &TSGlobals, &StandTSGlobals};

    FakePartitionManager partitions;
    FakeWorldDB world;
    world.partitions = &partitions;
    ScopedWorldDb worldScope(&world);

    std::mt19937 rng(26121306u);
    for (int i = 0; i < 120; ++i) {
        // Populate catalog products with positive & negative sortKeys (costs) to test signed / 4 rounding too.
        for (int k = 0; k < 8; ++k) {
            catalog.hasWallPart[k] = (k != 0) && ((rng() % 4) != 0);
            catalog.wallParts[k].sortKey = static_cast<int32_t>(rng() % 201) - 50;
            catalog.wallParts[k].queryA = static_cast<uint8_t>(rng() % 2);
            catalog.hasDeck[k] = (k != 0) && ((rng() % 4) != 0);
            catalog.decks[k].deckKind = static_cast<uint32_t>(k % 7);
            catalog.decks[k].sortKey = static_cast<int32_t>(rng() % 101) - 30;
        }
        for (int k = 0; k < 4; ++k) {
            catalog.hasWallPattern[k] = (rng() % 4) != 0;
            catalog.wallPatterns[k].sortKey = static_cast<int32_t>(rng() % 41) - 10;
            catalog.hasFloorPattern[k] = (rng() % 4) != 0;
            catalog.floorPatterns[k].sortKey = static_cast<int32_t>(rng() % 41) - 15;
        }

        // Build segments (mix of walls and fences)
        partitions.segments.clear();
        partitions.wallIds.clear();
        const uint32_t nSeg = (i == 0) ? 0u : (rng() % 7u);
        partitions.fenceCount = nSeg == 0 ? 0u : (rng() % (nSeg + 1u));
        partitions.salt = rng();
        for (uint32_t s = 0; s < nSeg; ++s) {
            const int32_t x = static_cast<int32_t>(rng() % 3);
            const int32_t y = static_cast<int32_t>(rng() % 3);
            const int32_t lvl = static_cast<int32_t>(rng() % 2);
            const bool horiz = (rng() % 2) == 0;
            WallSegment seg{};
            seg.from = {static_cast<float>(x), static_cast<float>(y), lvl};
            seg.to = {static_cast<float>(x + (horiz ? 1 : 0)), static_cast<float>(y + (horiz ? 0 : 1)), lvl};
            partitions.segments.push_back(seg);
            partitions.wallIds.push_back(rng() % 8u);
        }

        world.minX = 0;
        world.minY = 0;
        world.maxX = (i == 1) ? -1 : static_cast<int32_t>(rng() % 2);
        world.maxY = (i == 1) ? -1 : static_cast<int32_t>(rng() % 2);
        world.minLevel = 0;
        world.maxLevel = static_cast<int32_t>(rng() % 2);
        world.salt = rng();
        world.useExplicit = false;

        ++ctx.cases;
        gLog.clear();
        const int32_t a = orig();
        const auto logA = gLog;
        gLog.clear();
        const int32_t b = worldlot::ComputeArchitectureValue();
        if (a != b || logA != gLog) ctx.Fail("ComputeArchitectureValue case %d: orig=%d ours=%d", i, a, b);
    }
}

// ---------------------------------------------------------------------------
// 7. 0x7de700 IsTileCeilingTooLow
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_IsTileCeilingTooLow, 0x7de700)
{
    auto orig = ctx.Original<bool(__cdecl *)(const WorldTile *, uint32_t)>(0x7de700);

    FakeWorldDB world;
    world.useExplicit = true;
    ScopedWorldDb worldScope(&world);

    auto runCase = [&](WorldTile tile, uint32_t reqFloorRaw, bool inside, bool hasFloor, float wallH,
                       std::initializer_list<bool> cornersIn, std::initializer_list<float> elevs, const char *label) {
        world.insideRet = inside;
        world.hasFloorRet = hasFloor;
        world.wallHeight = wallH;
        int idx = 0;
        for (bool b : cornersIn) world.insideCornersMask[idx++ & 7] = b;
        idx = 0;
        for (float e : elevs) world.elevations[idx++ & 7] = e;

        ++ctx.cases;
        world.insideCornersIdx = 0;
        world.elevIdx = 0;
        gLog.clear();
        const bool a = orig(&tile, reqFloorRaw);
        const auto logA = gLog;

        world.insideCornersIdx = 0;
        world.elevIdx = 0;
        gLog.clear();
        const bool b = worldlot::IsTileCeilingTooLow(&tile, (reqFloorRaw & 0xffu) != 0);
        if (a != b || logA != gLog) ctx.Fail("IsTileCeilingTooLow(%s): orig=%d ours=%d", label, a, b);
    };

    const WorldTile t = {2, 3, 0, 0xf, {}};
    runCase(t, 0, false, true, 3.0f, {true, true, true, true, true, true, true, true}, {0, 2, 0, 2, 0, 2, 0, 2},
            "outside");
    runCase(t, 1, true, false, 3.0f, {true, true, true, true, true, true, true, true}, {0, 2, 0, 2, 0, 2, 0, 2},
            "reqFloor missing");
    runCase(t, 0x100u, true, false, 3.0f, {true, true, true, true, true, true, true, true}, {0, 2, 0, 2, 0, 2, 0, 2},
            "reqFloor junk-high-zero");
    runCase(t, 0x101u, true, true, 3.0f, {true, true, true, true, true, true, true, true}, {0, 3, 0, 3, 0, 3, 0, 3},
            "exact wallHeight ok");
    runCase(t, 1, true, true, 3.0f, {true, true, true, true, true, true, true, true},
            {0, 2.999f, 0, 2.999f, 0, 2.999f, 0, 2.999f}, "at epsilon boundary");
    runCase(t, 1, true, true, 3.0f, {true, true, true, true, true, true, true, true},
            {0, 3.0f, 0, 3.0f, 0, 3.0f, 0, 2.998f}, "last corner too low");
    runCase(t, 0, true, false, 3.0f, {false, true, false, true, true, true, true, true},
            {0, 2.5f, 0, 2.5f, 0, 2.5f, 0, 2.5f}, "some corners outside");
    const float qnan = std::numeric_limits<float>::quiet_NaN();
    runCase(t, 0, true, false, 3.0f, {true, true, true, true, true, true, true, true},
            {qnan, 3.0f, 0, qnan, 0, 3.0f, 0, 3.0f}, "NaN elevation");
}

// ---------------------------------------------------------------------------
// 8. 0x7df240 GetTileRouteCost
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_GetTileRouteCost, 0x7df240)
{
    auto orig = ctx.Original<bool(__cdecl *)(const WorldTile *, float *)>(0x7df240);

    FakeCatalog catalog;
    catalog.hasFloorPattern[0] = true;
    catalog.floorPatterns[0].routeCost = 1.75f;
    catalog.hasFloorPattern[1] = true;
    catalog.floorPatterns[1].routeCost = -2.5f;
    catalog.hasFloorPattern[2] = false;

    FakeGlobals globals;
    gFakeGlobals = &globals;
    shape::StandIn globalsStand{0x20ddfbu, &TSGlobals, &StandTSGlobals};

    FakeWorldDB world;
    world.useExplicit = true;
    ScopedWorldDb worldScope(&world);

    struct Case {
        bool inside;
        bool hasCatalog;
        const char *pat;
    };
    const Case cases[] = {
        {false, true, "0"},
        {true, false, "0"},
        {true, true, "2"},
        {true, true, "0"},
        {true, true, "1"},
    };
    const WorldTile tile = {4, 5, 1, 0x3, {}};
    for (size_t i = 0; i < std::size(cases); ++i) {
        world.insideRet = cases[i].inside;
        world.floorPatOverride = cases[i].pat;
        globals.catalog = cases[i].hasCatalog ? &catalog : nullptr;

        float outOrig = -99.25f;
        float outOurs = -99.25f;
        ++ctx.cases;
        gLog.clear();
        const bool a = orig(&tile, &outOrig);
        const auto logA = gLog;
        gLog.clear();
        const bool b = worldlot::GetTileRouteCost(&tile, &outOurs);
        if (a != b || FloatBits(outOrig) != FloatBits(outOurs) || logA != gLog) {
            ctx.Fail("GetTileRouteCost case %zu: %d/%d cost %f/%f", i, a, b, outOrig, outOurs);
        }
    }
}

// ---------------------------------------------------------------------------
// 9. 0x7df300 IsTileSupported
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_IsTileSupported, 0x7df300)
{
    auto orig = ctx.Original<bool(__cdecl *)(const TileQuadrant *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)>(
        0x7df300);

    FakeCatalog catalog;
    for (uint32_t i = 0; i < 8; ++i) {
        catalog.hasDeck[i] = (i != 0);
        catalog.decks[i].deckKind = i;
    }
    FakeGlobals globals;
    globals.catalog = &catalog;
    gFakeGlobals = &globals;
    shape::StandIn globalsStand{0x20ddfbu, &TSGlobals, &StandTSGlobals};
    shape::StandIn flaggedStand{0x7e56e0u, &worldheights::TileHasFlaggedObject, &StandTileHasFlaggedObject};

    FakeWorldDB world;
    world.useExplicit = true;
    ScopedWorldDb worldScope(&world);

    const TileQuadrant tile = {3, 4, 1, 0x5};
    for (int bits = 0; bits < 256; ++bits) {
        const bool checkInside = (bits & 1) != 0;
        const bool anyFloor = (bits & 2) != 0;
        const bool checkVisible = (bits & 4) != 0;
        const bool allowFlagged = (bits & 8) != 0;
        const bool exclDeck = (bits & 16) != 0;
        world.insideRet = (bits & 32) != 0;
        world.hasFloorOrGroundRet = (bits & 64) != 0;
        world.hasAnyFloorOrGroundRet = ((bits & 64) == 0) && ((bits & 128) != 0);
        gFlaggedObjRet = (bits & 128) != 0;
        world.deckIdOverride = ((bits >> 2) & 1) ? 3u : 1u;

        // Pass junk upper bytes on bools to verify byte-only reading.
        const uint32_t rawCI = checkInside ? 0xab01u : 0xab00u;
        const uint32_t rawAF = anyFloor ? 0xcd01u : 0xcd00u;
        const uint32_t rawCV = checkVisible ? 1u : 0u;
        const uint32_t rawFO = allowFlagged ? 0xef01u : 0xef00u;
        const uint32_t rawED = exclDeck ? 0x1201u : 0x1200u;

        ++ctx.cases;
        gLog.clear();
        const bool a = orig(&tile, rawCI, rawAF, rawCV, rawFO, rawED);
        const auto logA = gLog;
        gLog.clear();
        const bool b = worldlot::IsTileSupported(&tile, checkInside, anyFloor, checkVisible, allowFlagged, exclDeck);
        if (a != b || logA != gLog) ctx.Fail("IsTileSupported bits=%d: %d vs %d", bits, a, b);
    }
}

// ---------------------------------------------------------------------------
// 10. 0x7f1fa0 HasRoomDividingWall
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_HasRoomDividingWall, 0x7f1fa0)
{
    auto orig = ctx.Original<bool(__cdecl *)(const float *)>(0x7f1fa0);

    FakeWallGraph graph;
    FakePartitionManager partitions;
    FakeWorldDB world;
    world.partitions = &partitions;
    ScopedWorldDb worldScope(&world);

    const float seg[6] = {1.0f, 2.0f, 0.0f, 2.0f, 2.0f, 0.0f};
    for (int mode = 0; mode < 3; ++mode) {
        partitions.graph5 = (mode == 0) ? nullptr : &graph;
        graph.found = (mode == 2);

        ++ctx.cases;
        gLog.clear();
        const bool a = orig(seg);
        const auto logA = gLog;
        gLog.clear();
        const bool b = worldlot::HasRoomDividingWall(seg);
        if (a != b || logA != gLog) ctx.Fail("HasRoomDividingWall mode %d: %d vs %d", mode, a, b);
    }
}

// ---------------------------------------------------------------------------
// 11. 0x7f2b50 AwningKindAndTurns
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_AwningKindAndTurns, 0x7f2b50)
{
    auto orig = ctx.Original<void(__cdecl *)(uint32_t, int32_t *, int32_t *)>(0x7f2b50);
    const uint32_t extra[] = {40u, 41u, 100u, 0x7fffffffu, 0xffffffffu};
    for (uint32_t idx = 0; idx < 45; ++idx) {
        const uint32_t key = idx < 40 ? idx : extra[idx - 40];
        int32_t kOrig = -777, tOrig = -888;
        int32_t kOurs = -777, tOurs = -888;
        ++ctx.cases;
        orig(key, &kOrig, &tOrig);
        worldlot::AwningKindAndTurns(key, &kOurs, &tOurs);
        if (kOrig != kOurs || tOrig != tOurs) {
            ctx.Fail("AwningKindAndTurns(%u): orig=(%d,%d) ours=(%d,%d)", key, kOrig, tOrig, kOurs, tOurs);
        }
    }
}

// ---------------------------------------------------------------------------
// 12. 0x7f3830 / 0x7f4120 / 0x7f4200 AwningInsetCorners
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_AwningInsetCorners, 0x7f3830)
{
    using Fn = int32_t(__cdecl *)(const int32_t *, const uint32_t *, LayerVertex *);
    auto origAll = ctx.Original<Fn>(0x7f3830);
    auto origOne = ctx.Original<Fn>(0x7f4120);
    auto origTwo = ctx.Original<Fn>(0x7f4200);

    const int32_t tiles[][3] = {{0, 0, 0}, {3, -5, 2}, {-10, 7, -1}, {12, 15, 4}};
    for (const auto &tile : tiles) {
        for (uint32_t turns = 0; turns <= 20; ++turns) {
            // 0x7f3830
            {
                LayerVertex a[4] = {}, b[4] = {};
                ++ctx.cases;
                const int32_t ra = origAll(tile, &turns, a);
                const int32_t rb = worldlot::AwningInsetAllCorners(tile, &turns, b);
                if (ra != rb || std::memcmp(a, b, sizeof(a)) != 0) {
                    ctx.Fail("AwningInsetAllCorners(%d,%d,%d, %u)", tile[0], tile[1], tile[2], turns);
                }
            }
            // 0x7f4120
            {
                LayerVertex a[1] = {}, b[1] = {};
                ++ctx.cases;
                const int32_t ra = origOne(tile, &turns, a);
                const int32_t rb = worldlot::AwningInsetOneCorner(tile, &turns, b);
                if (ra != rb || std::memcmp(a, b, sizeof(a)) != 0) {
                    ctx.Fail("AwningInsetOneCorner(%d,%d,%d, %u)", tile[0], tile[1], tile[2], turns);
                }
            }
            // 0x7f4200
            {
                LayerVertex a[2] = {}, b[2] = {};
                ++ctx.cases;
                const int32_t ra = origTwo(tile, &turns, a);
                const int32_t rb = worldlot::AwningInsetTwoCorners(tile, &turns, b);
                if (ra != rb || std::memcmp(a, b, sizeof(a)) != 0) {
                    ctx.Fail("AwningInsetTwoCorners(%d,%d,%d, %u)", tile[0], tile[1], tile[2], turns);
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// 13. 0x7f29a0 TileEdgeQuery
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_TileEdgeQuery, 0x7f29a0)
{
    svcfx::AllocatorScope allocScope;
    auto orig = ctx.Original<bool(__cdecl *)(const WorldTile *, nTSWorld::cIWorldDB *, LayerVertexVector *)>(0x7f29a0);

    shape::StandIn patch5{0x7f3950u, &worldlot::AwningEdgeCase5, &StandBuilder5};
    shape::StandIn patch8{0x7f3340u, &worldlot::AwningEdgeCase8, &StandBuilder8};
    shape::StandIn patch9{0x7f2f50u, &worldlot::AwningEdgeCase9, &StandBuilder9};

    FakeWorldDB world;
    const WorldTile tile = {2, -3, 1, 0, {}};

    // Case A: pair.first == -1 -> false, no allocations
    {
        world.awningPair = {0xffffffffu, 1};
        LayerVertexVector vOrig, vOurs;
        ++ctx.cases;
        gLog.clear();
        const bool a = orig(&tile, &world, &vOrig);
        const auto logA = gLog;
        gLog.clear();
        const bool b = worldlot::TileEdgeQuery(&tile, &world, &vOurs);
        if (a != b || b || !vOrig.empty() || !vOurs.empty() || logA != gLog) {
            ctx.Fail("TileEdgeQuery(-1) mismatch");
        }
    }

    // Case B: all 40 valid awning indices (kinds 0..9), with open builders returning 0, 1, 3 points
    // and pre-filled vectors (empty vs non-empty at capacity) to exercise reallocation through GZServiceAllocator.
    for (uint32_t awningIdx = 0; awningIdx < 40; ++awningIdx) {
        for (int builderCnt : {0, 2}) {
            gOpenBuilderCount = builderCnt;
            world.awningPair = {1u, awningIdx};

            LayerVertexVector vOrig, vOurs;
            if (awningIdx % 3 == 0) {
                const LayerVertex seed = {9.0f, 8.0f, 7};
                vOrig.push_back(seed);
                vOurs.push_back(seed);
            }

            ++ctx.cases;
            gLog.clear();
            const bool a = orig(&tile, &world, &vOrig);
            const auto logA = gLog;
            gLog.clear();
            const bool b = worldlot::TileEdgeQuery(&tile, &world, &vOurs);

            if (a != b || logA != gLog || vOrig.size() != vOurs.size()) {
                ctx.Fail("TileEdgeQuery(idx=%u, cnt=%d): ret %d/%d size %zu/%zu", awningIdx, builderCnt, a, b,
                         vOrig.size(), vOurs.size());
            }
            for (size_t i = 0; i < vOrig.size(); ++i) {
                if (std::memcmp(&vOrig[i], &vOurs[i], sizeof(LayerVertex)) != 0) {
                    ctx.Fail("TileEdgeQuery(idx=%u, cnt=%d) elem %zu mismatch", awningIdx, builderCnt, i);
                }
            }
        }
    }
}

// ===========================================================================
// Lane 261214zj: the room, floor-score, deck-quadrant and min-grade helpers.
//   0x7dd770 TileRoomIsListed, 0x7ddcf0 PositionRoomIsListed, 0x7decd0 RoomAtFirstTileCentre,
//   0x7df140 GetTileFloorScore, 0x7df630 / 0x7df740 / 0x7df850 AnyQuadrantIsDeckFoundationKind1 / 2 / 4,
//   0x7e0f70 MinGradeOrDefault, 0x7e3f70 RandomDeckPoint.
// Every side runs against the same typed fakes above; the call log (arguments in order), the result and every output
// word (float bits) are compared. Stand-ins on both sides: TSGlobals (0x20ddfb), IsDeckFoundationTile (0x7e0380), the
// ground height (0x7dddc0, logging its input), and on the original side only the CRT's rand (0x83c90a, library code)
// as ours, so both sides draw the same sequence (std::srand per side).
// ===========================================================================
namespace lot261214zj {


float RandomFloat(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return static_cast<float>(static_cast<int32_t>(rng() % 21) - 10);              // whole
    case 1: return static_cast<float>(static_cast<int32_t>(rng() % 21) - 10) + 0.5f;       // half
    case 2: return -0.0f;
    case 3: return std::ldexp(static_cast<float>(rng() % 0x1000000u), -20) - 8.0f;          // fine grid
    case 4: return static_cast<float>(static_cast<int32_t>(rng() % 21) - 10) - 1e-7f;      // just below whole
    default: return static_cast<float>(static_cast<int32_t>(rng() % 2001) - 1000) / 7.0f;
    }
}

// The quadrant centre on the ground (0x7dd580, verified) stood in on both sides, so the terrain stays out of the
// test: logs the tile, answers (x + 1/2, y - 1/4, level - x / 4).
float *__cdecl StandCentreOnGround(float *out, const TileQuadrant *tile)
{
    PushLog({0x701, tile->x, tile->y, tile->level, tile->quadrant});
    out[0] = static_cast<float>(tile->x) + 0.5f;
    out[1] = static_cast<float>(tile->y) - 0.25f;
    out[2] = static_cast<float>(tile->level) - static_cast<float>(tile->x) / 4.0f;
    return out;
}

int __cdecl StandRand() { return std::rand(); }

// The allocator service the room set's nodes come from (cell 0x10c95d4, guard 0x10c95d8 marked initialised; the game
// fills it at start-up): slot 3 allocates, slot 4 frees, both logged; a side must free all it took.
int gLiveBlocks = 0;
struct AllocatorAdapters {
    static uint32_t __fastcall Noop(void *, void *) { return 0; }
    static void *__fastcall Allocate(void *, void *, uint32_t size)
    {
        PushLog({0x710, static_cast<int32_t>(size)});
        ++gLiveBlocks;
        return std::malloc(size ? size : 1);
    }
    static void __fastcall Free(void *, void *, void *block)
    {
        PushLog({0x711});
        --gLiveBlocks;
        std::free(block);
    }
};
const void *const kAllocatorVTable[] = {reinterpret_cast<const void *>(&AllocatorAdapters::Noop),
                                        reinterpret_cast<const void *>(&AllocatorAdapters::Noop),
                                        reinterpret_cast<const void *>(&AllocatorAdapters::Noop),
                                        reinterpret_cast<const void *>(&AllocatorAdapters::Allocate),
                                        reinterpret_cast<const void *>(&AllocatorAdapters::Free)};
struct {
    const void *const *vtable = kAllocatorVTable;
} gAllocator;

class AllocatorScope {
public:
    AllocatorScope() : cache_(GameAddress<void *>(0x10c95d4)), guard_(GameAddress<int32_t>(0x10c95d8))
    {
        savedCache_ = *cache_;
        savedGuard_ = *guard_;
        *cache_ = &gAllocator;
        *guard_ = INT32_MIN;
    }
    ~AllocatorScope()
    {
        *cache_ = savedCache_;
        *guard_ = savedGuard_;
    }
    AllocatorScope(const AllocatorScope &) = delete;
    AllocatorScope &operator=(const AllocatorScope &) = delete;

private:
    void **cache_;
    int32_t *guard_;
    void *savedCache_ = nullptr;
    int32_t savedGuard_ = 0;
};

TileQuadrant RandomQuadrant(std::mt19937 &rng, int i)
{
    const uint8_t mask = (i < 16) ? static_cast<uint8_t>(i) : static_cast<uint8_t>(rng() & 0xffu);
    return {static_cast<int32_t>(rng() % 11) - 5, static_cast<int32_t>(rng() % 11) - 5,
            static_cast<int32_t>(rng() % 5) - 2, mask};
}

} // namespace lot261214zj

// ---------------------------------------------------------------------------
// 0x7dd770 TileRoomIsListed and 0x7ddcf0 PositionRoomIsListed
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_TileRoomIsListed, 0x7dd770)
{
    using namespace lot261214zj;
    using RoomList = std::vector<int32_t>;
    auto origTile = ctx.Original<bool(__cdecl *)(const TileQuadrant *, const RoomList *)>(0x7dd770);
    auto origPos = ctx.Original<bool(__cdecl *)(const float *, const RoomList *)>(0x7ddcf0);

    FakePartitionManager partitions;
    FakeWorldDB world;
    world.partitions = &partitions;
    ScopedWorldDb worldScope(&world);

    std::mt19937 rng(26121401u);
    for (int i = 0; i < 400; ++i) {
        partitions.salt = rng();
        RoomList rooms;
        // Empty, one and several listed rooms; values cover the fake's answers (-1..6) and ids it never gives.
        for (uint32_t n = (i < 8) ? uint32_t(i % 4) : rng() % 5; n > 0; --n) rooms.push_back(int32_t(rng() % 10) - 2);
        if (i % 5 == 0) rooms.push_back(0x10000 - 1); // an int that only matches -1 as a 16-bit room
        if (i % 2 == 0) {
            const TileQuadrant q = RandomQuadrant(rng, i);
            ++ctx.cases;
            gLog.clear();
            const bool a = origTile(&q, &rooms);
            const auto logA = gLog;
            gLog.clear();
            const bool b = worldlot::TileRoomIsListed(&q, &rooms);
            if (a != b || logA != gLog) ctx.Fail("TileRoomIsListed case %d: %d vs %d", i, a, b);
        } else {
            const float p[3] = {RandomFloat(rng), RandomFloat(rng), RandomFloat(rng) * 3.0f};
            ++ctx.cases;
            gLog.clear();
            const bool a = origPos(p, &rooms);
            const auto logA = gLog;
            gLog.clear();
            const bool b = worldlot::PositionRoomIsListed(p, &rooms);
            if (a != b || logA != gLog) ctx.Fail("PositionRoomIsListed case %d: %d vs %d", i, a, b);
        }
    }
}

// ---------------------------------------------------------------------------
// 0x7decd0 RoomAtFirstTileCentre
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_RoomAtFirstTileCentre, 0x7decd0)
{
    using namespace lot261214zj;
    auto orig = ctx.Original<int16_t(__cdecl *)(int16_t, int32_t, int32_t)>(0x7decd0);

    FakePartitionManager partitions;
    FakeWorldDB world;
    world.partitions = &partitions;
    ScopedWorldDb worldScope(&world);

    std::mt19937 rng(26121402u);
    for (int i = 0; i < 400; ++i) {
        partitions.salt = rng();
        world.salt = rng();
        const int16_t room = (i % 7 == 0) ? int16_t(-1) : static_cast<int16_t>(int32_t(rng() % 12) - 3);
        const int32_t tileKind = int32_t(rng() % 4);
        const int32_t roomKind = int32_t(rng() % 3);
        ++ctx.cases;
        gLog.clear();
        const int16_t a = orig(room, tileKind, roomKind);
        const auto logA = gLog;
        gLog.clear();
        const int16_t b = worldlot::RoomAtFirstTileCentre(room, tileKind, roomKind);
        if (a != b || logA != gLog) ctx.Fail("RoomAtFirstTileCentre case %d (room %d): %d vs %d", i, room, a, b);
    }
}

// ---------------------------------------------------------------------------
// 0x7df140 GetTileFloorScore
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_GetTileFloorScore, 0x7df140)
{
    using namespace lot261214zj;
    auto orig = ctx.Original<bool(__cdecl *)(const WorldTile *, float *, float *)>(0x7df140);

    FakeCatalog catalog;
    FakeGlobals globals;
    gFakeGlobals = &globals;
    shape::StandIn globalsStand{0x20ddfbu, &TSGlobals, &StandTSGlobals};
    FakeWorldDB world;
    world.useExplicit = true;
    ScopedWorldDb worldScope(&world);

    std::mt19937 rng(26121403u);
    for (int i = 0; i < 500; ++i) {
        world.insideRet = (i % 9) != 0;
        world.floorPatOverride = kPatNames[rng() % 5]; // "x" finds no pattern
        globals.catalog = (i % 11 == 5) ? nullptr : &catalog;
        for (int k = 0; k < 4; ++k) {
            catalog.hasFloorPattern[k] = (rng() % 4) != 0;
            FakePatternProduct &pat = catalog.floorPatterns[k];
            // Sort keys up to 2^30 and odd scales, so the product is rounded once from double (a float multiply would
            // round differently).
            pat.sortKey = (rng() % 3 == 0) ? int32_t(rng() >> 1) : int32_t(rng() % 2001) - 1000;
            pat.scoreScale = (rng() % 4 == 0) ? 0.0f : RandomFloat(rng) * 1.0000001f;
            pat.scoreBase = RandomFloat(rng);
        }
        const WorldTile tile = {static_cast<int32_t>(rng() % 9) - 4, static_cast<int32_t>(rng() % 9) - 4,
                                static_cast<int32_t>(rng() % 3), static_cast<int8_t>(rng() & 0xf), {}};
        float outA[2] = {std::bit_cast<float>(0x7fc0dead), std::bit_cast<float>(0x7fc0beef)};
        float outB[2] = {outA[0], outA[1]};
        ++ctx.cases;
        gLog.clear();
        const bool a = orig(&tile, &outA[0], &outA[1]);
        const auto logA = gLog;
        gLog.clear();
        const bool b = worldlot::GetTileFloorScore(&tile, &outB[0], &outB[1]);
        if (a != b || logA != gLog || std::memcmp(outA, outB, sizeof outA) != 0)
            ctx.Fail("GetTileFloorScore case %d: %d vs %d, %08x %08x vs %08x %08x", i, a, b, FloatBits(outA[0]),
                     FloatBits(outA[1]), FloatBits(outB[0]), FloatBits(outB[1]));
    }
}

// ---------------------------------------------------------------------------
// 0x7df630 / 0x7df740 / 0x7df850 AnyQuadrantIsDeckFoundationKind1 / 2 / 4
// ---------------------------------------------------------------------------
// ORIGINAL-BUG: 0x7df850 asks the world for the foundation of the whole tile (its full quadrant mask) once per set
// quadrant; the log comparison checks ours repeats that tile word.
DIFF_TEST(WorldLot_AnyQuadrantIsDeckFoundationKinds, 0x7df630)
{
    using namespace lot261214zj;
    using Fn = bool(__cdecl *)(const TileQuadrant *);
    const Fn origs[3] = {ctx.Original<Fn>(0x7df630), ctx.Original<Fn>(0x7df740), ctx.Original<Fn>(0x7df850)};
    const Fn ours[3] = {&worldlot::AnyQuadrantIsDeckFoundationKind1, &worldlot::AnyQuadrantIsDeckFoundationKind2,
                        &worldlot::AnyQuadrantIsDeckFoundationKind4};

    FakeCatalog catalog;
    FakeGlobals globals;
    globals.catalog = &catalog;
    gFakeGlobals = &globals;
    shape::StandIn globalsStand{0x20ddfbu, &TSGlobals, &StandTSGlobals};
    FakeWorldDB world;
    ScopedWorldDb worldScope(&world);

    std::mt19937 rng(26121404u);
    for (int i = 0; i < 600; ++i) {
        world.salt = rng();
        for (uint32_t k = 0; k < 8; ++k) {
            catalog.hasDeck[k] = (rng() % 5) != 0;
            catalog.decks[k].deckKind = rng() % 6; // kinds 1, 2 and 4 and others
        }
        const TileQuadrant q = RandomQuadrant(rng, i / 3);
        const int which = i % 3;
        ++ctx.cases;
        gLog.clear();
        const bool a = origs[which](&q);
        const auto logA = gLog;
        gLog.clear();
        const bool b = ours[which](&q);
        if (a != b || logA != gLog) ctx.Fail("AnyQuadrantIsDeckFoundation kind index %d case %d: %d vs %d", which, i, a, b);
    }
}

// ---------------------------------------------------------------------------
// 0x7e0f70 MinGradeOrDefault
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_MinGradeOrDefault, 0x7e0f70)
{
    auto orig = ctx.Original<int32_t(__cdecl *)()>(0x7e0f70);
    constexpr uint32_t kFrameworkCell = 0x10c9378;

    FakeWorldDB world;
    const int32_t grades[] = {0, 1, 3, 4, 5, -1, 0x7fffffff, int32_t(0x80000000u)};
    for (int i = 0; i < 9; ++i) {
        // Case 8: no world cached and no framework to ask, so the default.
        worldfx::Scope scope;
        scope.Set(worldsvc::kWorldDbCell, i < 8 ? static_cast<nTSWorld::cIWorldDB *>(&world) : nullptr);
        scope.Set(kFrameworkCell, nullptr);
        if (i < 8) world.minGrade = grades[i];
        ++ctx.cases;
        gLog.clear();
        const int32_t a = orig();
        const auto logA = gLog;
        const nTSWorld::cIWorldDB *const cachedA = worldsvc::CachedWorldDB(); // the cache left behind
        gLog.clear();
        const int32_t b = worldlot::MinGradeOrDefault();
        const auto logB = gLog;
        const nTSWorld::cIWorldDB *const cachedB = worldsvc::CachedWorldDB();
        if (a != b || logA != logB || cachedA != cachedB) ctx.Fail("MinGradeOrDefault case %d: %d vs %d", i, a, b);
    }
}

// ---------------------------------------------------------------------------
// 0x7e3f70 RandomDeckPoint
// ---------------------------------------------------------------------------
DIFF_TEST(WorldLot_RandomDeckPoint, 0x7e3f70)
{
    using namespace lot261214zj;
    auto orig = ctx.Original<bool(__cdecl *)(float *)>(0x7e3f70);

    FakePartitionManager partitions;
    FakeWorldDB world;
    world.partitions = &partitions;
    ScopedWorldDb worldScope(&world);
    AllocatorScope allocator;
    shape::CodePatch rand{0x83c90au, shape::CodeOf(&StandRand)};
    shape::StandIn deckStand{0x7e0380u, &worldheights::IsDeckFoundationTile, &StandIsDeckFoundationTile};
    shape::StandIn ground{0x7dd580u, &worldmath::QuadrantCentreOnGround, &StandCentreOnGround};

    std::mt19937 rng(26121405u);
    for (int i = 0; i < 400; ++i) {
        partitions.salt = rng();
        gDeckTileSalt = rng() % 3; // about a third of the tiles are deck tiles
        partitions.roomsOnLevel.clear();
        // No rooms, one, and several (repeats collapse in the set; negative ids sort first).
        for (uint32_t n = (i < 6) ? uint32_t(i) : rng() % 9; n > 0; --n)
            partitions.roomsOnLevel.push_back(static_cast<int16_t>(int32_t(rng() % 40) - 5));
        const unsigned seed = rng();
        float outA[3] = {std::bit_cast<float>(0x7fc0aaaa), 1.5f, -2.0f};
        float outB[3] = {outA[0], outA[1], outA[2]};
        ++ctx.cases;
        gLog.clear();
        gLiveBlocks = 0;
        std::srand(seed);
        const bool a = orig(outA);
        const auto logA = gLog;
        const int liveA = gLiveBlocks;
        gLog.clear();
        gLiveBlocks = 0;
        std::srand(seed);
        const bool b = worldlot::RandomDeckPoint(outB);
        const int liveB = gLiveBlocks;
        if (a != b || logA != gLog || std::memcmp(outA, outB, sizeof outA) != 0 || liveA != 0 || liveB != 0) {
            size_t at = 0;
            while (at < logA.size() && at < gLog.size() && logA[at] == gLog[at]) ++at;
            ctx.Fail("RandomDeckPoint case %d: %d vs %d, live %d / %d, log %zu/%zu differ at %zu (%x vs %x), "
                     "z %08x vs %08x",
                     i, a, b, liveA, liveB, logA.size(), gLog.size(), at, at < logA.size() ? logA[at] : -1,
                     at < gLog.size() ? gLog[at] : -1, FloatBits(outA[2]), FloatBits(outB[2]));
        }
    }
}
