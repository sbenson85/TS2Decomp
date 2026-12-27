#pragma once
// The lot that the deck foundation tool's tests run on (src/ts/cTSUserToolDeckFoundation.h), over the object tool's world
// (tests/user_tool_object_fx.h). Both sides see the same one, filled from the seed.
//
// The lot remembers its decks, the corners' heights and its walls. Every other question about it (is the ground flat, does an
// object hang in the air, may a wall stand there) is answered from the question's arguments, so a wrong question gets a wrong
// answer. Questions are not logged: how often a side asks is its own business. In some runs nothing is refused.
//
// fakes: cIWorldDB, cIPartitionManager, cIWallGraph, cIWorldCurvedPool, cITSCatalog, cITSProductDeckFoundation
#include "user_tool_made_fx.h"
#include "user_tool_record_fx.h"

#include "sg/cWorldCurvedPoolQueries.h"
#include "ts/cTSUserToolDeckFoundation.h"
#include "world/DeckFoundationHelpers.h"
#include "world/FloorElevationRules.h"
#include "world/WallPlacementRules.h"
#include "world/WorldStructureQueries.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace deckfx {

using namespace madefx;

using DeckTool = cTSUserToolDeckFoundation;
using Mode = DeckTool::Mode;
using Shape = DeckTool::Shape;
using ObjectPlacement::SnapState;
using nTSWorld::LayerVertex;
using nTSWorld::WorldTile;
using worlditer::TileCoord;
using worldmath::TileQuadrant;
using worldstructure::WallSegment;

constexpr uint32_t kNoDeck = 0xffffffff;
constexpr int kSpan = 16, kLowest = -3, kLevels = 9;

class DefinitionTable final : public ifaces::GscObjectDefTableStub<DefinitionTable> {
public:
    TOOLFX_UNASKED
    uint8_t IsSelected(void *info) override { return Answer(info, 0); }
    uint8_t Unidentified49(void *info) override { return Answer(info, 1); }
    uint8_t Unidentified51(void *info) override { return Answer(info, 2); }
    static uint8_t Answer(void *info, uint32_t question);
};

struct Site {
    uint32_t deck[kSpan][kSpan][kLevels][4];
    std::vector<WallSegment> walls;
    float elevation; // of most corners
    float levelHeight, wallHeight, bottom;
    uint32_t salt;
    int refusals; // how many of 100 questions get the unwelcome answer
    bool noStageWalls, noFences;
    Plain partitions, stageWalls, fences, pools;
    DefinitionTable definitions;
};
inline Site gSite;
inline std::map<std::string, uint64_t> gSeen; // what took place on the original's side, for RequireSeen

inline void Saw(const char *what)
{
    const difftest::NotCounted pause;
    if (!gSide) ++gSeen[what];
}
inline void RequireSeen(difftest::Context &ctx, std::initializer_list<const char *> outcomes, uint64_t atLeast = 30)
{
    for (const char *const outcome : outcomes) fuzz::RequireOccurred(ctx, outcome, gSeen[outcome], atLeast);
}

inline uint32_t Mix(std::initializer_list<uint32_t> words)
{
    uint32_t hash = gSite.salt;
    for (const uint32_t word : words) {
        hash = (hash ^ word) * 0x9e3779b1u;
        hash ^= hash >> 15;
    }
    return hash;
}
// Something unwelcome; the first word is the question's own.
inline bool Refused(std::initializer_list<uint32_t> words) { return Mix(words) % 100 < uint32_t(gSite.refusals); }
inline uint32_t SegmentWord(const void *segment)
{
    uint32_t words[6];
    std::memcpy(words, segment, sizeof(words));
    return Mix({words[0], words[1], words[2], words[3], words[4], words[5]});
}
inline uint32_t PointWord(const float *point) { return Mix({Bits(point[0]), Bits(point[1]), Bits(point[2])}); }
inline uint32_t TileWord(const void *tile)
{
    uint32_t words[3];
    std::memcpy(words, tile, sizeof(words));
    return Mix({words[0], words[1], words[2]});
}

inline uint8_t DefinitionTable::Answer(void *info, uint32_t question)
{
    for (int i = 0; i < kObjects; ++i) {
        if (info == &W().info[i]) return uint8_t(Mix({1, uint32_t(i), question}) % 6 == 0 ? 0x40 : 0);
    }
    Die("definition table", "another object's info");
}

inline bool IsOnGrid(int32_t x, int32_t y, int32_t level)
{
    return x >= 0 && x < kSpan && y >= 0 && y < kSpan && level >= kLowest && level < kLowest + kLevels;
}
// Several quarters have a deck when it is the same (cWorldDB::GetDeckFoundation).
inline uint32_t DeckAt(int32_t x, int32_t y, int32_t level, uint32_t quarters)
{
    uint32_t found = kNoDeck;
    if (!IsOnGrid(x, y, level)) return found;
    for (int i = 0; i < 4; ++i) {
        if (!(quarters & (1u << i))) continue;
        const uint32_t deckId = gSite.deck[x][y][level - kLowest][i];
        if (found != kNoDeck && found != deckId) return kNoDeck;
        found = deckId;
    }
    return found;
}
// The decks 1 to 4 are of the kind with their number.
inline bool AnyQuarterHas(const TileQuadrant *tile, DeckKind kind)
{
    for (uint32_t bit = 1; bit <= 8; bit <<= 1) {
        if ((tile->quadrant & bit) && DeckAt(tile->x, tile->y, tile->level, bit) == uint32_t(kind)) return true;
    }
    return false;
}

struct SiteTables {
    Table world, globals, partitions, stageWalls, fences, pools;

    SiteTables() : world(T().worldDb), globals(T().globals)
    {
        world.On(38, [](Plain *, void *) -> void * { return &gSite.pools; })
            .On(39, [](Plain *, void *) -> void * { return &gSite.partitions; })
            .On(44, [](Plain *, void *, const WorldTile *tile) -> uint32_t {
                return Mix({2, TileWord(tile), uint8_t(tile->segments)});
            })
            .On(50, [](Plain *, void *, const WorldTile *tile, uint32_t mask, uint32_t checkVisible) -> uint32_t {
                return fuzz::DirtyBool(Mix({3, TileWord(tile), mask & 0xff, checkVisible & 0xff}) % 3 != 0);
            })
            .On(57, [](Plain *, void *, const WorldTile *tile) -> uint32_t {
                return fuzz::DirtyBool(Refused({4, TileWord(tile)}));
            })
            .On(58, [](Plain *, void *, const WorldTile *tile) -> uint32_t {
                return DeckAt(tile->x, tile->y, tile->level, uint8_t(tile->segments));
            })
            .On(62, [](Plain *, void *, const WorldTile *corner) -> float {
                const uint32_t hash = Mix({5, TileWord(corner)});
                return hash % 100 < uint32_t(gSite.refusals) + 10 ? float(hash % 7) : gSite.elevation;
            })
            .On(69, [](Plain *, void *, const float *point) -> uint32_t {
                return fuzz::DirtyBool(Mix({6, PointWord(point)}) % 5 != 0);
            })
            .On(71, [](Plain *, void *, const WorldTile *tile) -> uint32_t {
                return fuzz::DirtyBool(tile->x >= 1 && tile->x < 12 && tile->y >= 1 && tile->y < 12);
            })
            .On(73, [](Plain *, void *, const WorldTile *tile) -> uint32_t {
                return fuzz::DirtyBool(!Refused({7, TileWord(tile)}));
            })
            .On(74, [](Plain *, void *, float x, float y) -> uint32_t {
                return fuzz::DirtyBool(!Refused({8, Bits(x), Bits(y)}));
            })
            .On(92, [](Plain *, void *) -> float { return gSite.bottom; })
            .On(94, [](Plain *, void *) -> float { return gSite.levelHeight; })
            .On(95, [](Plain *, void *) -> float { return gSite.wallHeight; });
        globals.On(24, [](Plain *, void *) -> void * { return &gSite.definitions; });

        partitions
            .On(40, [](Plain *, void *, int32_t kind) -> void * {
                if (kind == 8) return gSite.noStageWalls ? nullptr : &gSite.stageWalls;
                if (kind == 0xb) return gSite.noFences ? nullptr : &gSite.fences;
                Die("wall graph", std::to_string(kind).c_str());
            })
            .On(42, [](Plain *, void *, const float *vertex) -> uint32_t {
                return fuzz::DirtyBool(Mix({9, PointWord(vertex)}) % 3 == 0);
            })
            .On(50, [](Plain *, void *, const void *segment) -> uint32_t {
                const uint32_t hash = Mix({10, SegmentWord(segment)});
                return hash % 100 < uint32_t(gSite.refusals) ? 1 + hash / 100 % 4 : 0;
            })
            .On(55, [](Plain *, void *) -> uint32_t { return uint32_t(gSite.walls.size()); })
            .On(56, [](Plain *, void *, WallSegment *out, uint32_t index) -> void * {
                *out = gSite.walls.at(index);
                return out;
            });
        stageWalls.On(12, [](Plain *self, void *, const void *segment) -> void * {
            return Mix({11, SegmentWord(segment)}) % 200 < uint32_t(gSite.refusals) ? self : nullptr;
        });
        fences.On(12, [](Plain *self, void *, const void *segment) -> void * {
            return Mix({12, SegmentWord(segment)}) % 300 < uint32_t(gSite.refusals) ? self : nullptr;
        });
        pools
            .On(14, [](Plain *, void *, float x, float y, int32_t *id) -> uint32_t {
                const uint32_t hash = Mix({13, Bits(x), Bits(y)});
                const bool found = hash % 200 < uint32_t(gSite.refusals);
                if (found) *id = int32_t(hash / 200 % 4);
                return fuzz::DirtyBool(found);
            })
            .On(10, [](Plain *, void *, int32_t id) -> const void * {
                static constexpr nTSSG::CurvedPoolRecord kPools[] = {
                    {0, {9, 9, 9}, 0}, {1, {9, 9, 9}, 2}, {2, {9, 9, 9}, 4}, {3, {9, 9, 9}, 6}};
                return &kPools[id];
            });
    }
};
inline SiteTables &SiteT()
{
    static SiteTables tables;
    return tables;
}

// ---- what the world's helpers answer instead ----

inline void AddReport(SnapState *state, int32_t code, const float *at)
{
    if (state) state->Add(ObjectPlacement::SnapErrorReport(code, {at[0], at[1], 0.0f}));
}

struct SiteStands {
    static bool __cdecl IsKind1(const uint32_t *deckId) { return *deckId == uint32_t(DeckKind::Deck); }
    static bool __cdecl IsKind2(const uint32_t *deckId) { return *deckId == uint32_t(DeckKind::Foundation); }
    static bool __cdecl AnyKind1(const TileQuadrant *tile) { return AnyQuarterHas(tile, DeckKind::Deck); }
    static bool __cdecl AnyKind2(const TileQuadrant *tile) { return AnyQuarterHas(tile, DeckKind::Foundation); }
    static bool __cdecl AnyPool(const TileQuadrant *tile) { return AnyQuarterHas(tile, DeckKind::Pool); }
    // The two functions for stages ask for the deck of the whole of the quarters (0x7df850, 0x7e0920).
    static bool __cdecl AnyKind4(const TileQuadrant *tile)
    {
        return DeckAt(tile->x, tile->y, tile->level, tile->quadrant) == uint32_t(DeckKind::Stage);
    }
    static bool __cdecl IsBelowDeck(const TileQuadrant *tile) { return Refused({20, TileWord(tile), tile->quadrant}); }
    static bool __cdecl AnyCornerAboveGround(const WorldTile *tile) { return Refused({21, TileWord(tile)}); }
    static bool __cdecl IsInRoadZone(const nTSWorld::WorldPoint *point, uint32_t flags)
    {
        return Refused({22, PointWord(&point->x), flags});
    }
    static bool __cdecl IsRaised(ifaces::cTSObject *object)
    {
        return !Refused({23, uint32_t(static_cast<FakeObject *>(object)->id)});
    }
    static bool __cdecl IsFlat(const WorldTile *tile) { return !Refused({24, TileWord(tile)}); }
    static bool __cdecl IsSupported(const nTSWorld::WorldPoint *point, bool nearStructure, bool skipFloor, bool ignorePools)
    {
        return Mix({25, PointWord(&point->x), nearStructure, skipFloor, ignorePools}) % 3 != 0;
    }
    static bool __cdecl HasCornerDeck(const int32_t *tile) { return Mix({26, TileWord(tile)}) % 2 != 0; }
    static bool __cdecl TouchesDeck(const int32_t *vertex) { return Mix({27, TileWord(vertex)}) % 2 != 0; }
    static bool __cdecl IsClear(const WorldTile *tile, bool skipPools, SnapState *state)
    {
        const uint32_t hash = Mix({28, TileWord(tile), skipPools});
        if (hash % 200 >= uint32_t(gSite.refusals)) return true;
        const float at[] = {float(tile->x), float(tile->y)};
        AddReport(state, 0x60 + int32_t(hash / 200 % 3), at);
        return false;
    }
    static bool __cdecl HasAwning(const WorldTile *tile, nTSWorld::cIWorldDB *world, worldlot::LayerVertexVector *posts)
    {
        if (Name(world) != "world" || !posts->empty()) Die("awning", "world or posts");
        const uint32_t hash = Mix({29, TileWord(tile)});
        if (hash % 600 >= uint32_t(gSite.refusals)) return false;
        posts->push_back({float(tile->x), float(tile->y), tile->level});
        return true;
    }
    static bool __cdecl CanPlaceWall(const WallSegment *wall, const uint32_t *wallId, SnapState *state)
    {
        const uint32_t hash = Mix({30, SegmentWord(wall), *wallId});
        if (hash % 100 >= uint32_t(gSite.refusals)) return true;
        const uint32_t reason = hash / 100 % 4;
        if (reason == 0) return false;
        if (reason != 1) AddReport(state, 0x40, &wall->from.x); // the worst report counts
        AddReport(state, reason == 3 ? 0x33 : wallplacement::kAlreadyBuilt, &wall->to.x);
        return false;
    }
    static bool __cdecl CanSetElevation(const WorldTile *corner, float elevation, uint32_t checks, SnapState *state)
    {
        if (state) Die("can set elevation", "report");
        return !Refused({31, TileWord(corner), Bits(elevation), checks});
    }
    static bool __cdecl IsDeckWall(const uint32_t *wallId) { return !Refused({32, *wallId}); }
    static bool __cdecl IsKind3(const uint32_t *wallId) { return *wallId == 3; }
};

// For a test's length.
struct SiteServices {
    SiteServices()
    {
        gSeen.clear();
        gSite.walls.reserve(64); // keep ResetSite from allocating inside AllocationCounter when DeckTool_Destructor runs first
    }
    recordfx::Cell world{0x10cc298, &gWorld.worldDb};
    shape::StandIn isKind1{0x7e1750, &worldlot::IsDeckFoundationKind1, &SiteStands::IsKind1};
    shape::StandIn isKind2{0x7e1d30, &worldlot::IsDeckFoundationKind2, &SiteStands::IsKind2};
    shape::StandIn anyKind1{0x7df630, &worldlot::AnyQuadrantIsDeckFoundationKind1, &SiteStands::AnyKind1};
    shape::StandIn anyKind2{0x7df740, &worldlot::AnyQuadrantIsDeckFoundationKind2, &SiteStands::AnyKind2};
    shape::StandIn anyKind4{0x7df850, &worldlot::AnyQuadrantIsDeckFoundationKind4, &SiteStands::AnyKind4};
    shape::StandIn isKind4{0x7e0920, &worldheights::IsDeckFoundationKind4Tile, &SiteStands::AnyKind4};
    shape::StandIn anyPool{0x7e2340, &worldlot::AnyQuadrantIsDeckFoundation, &SiteStands::AnyPool};
    shape::StandIn isBelowDeck{0x7e0430, &worldheights::IsLevelBelowDeckFoundation, &SiteStands::IsBelowDeck};
    shape::StandIn anyCornerAbove{0x7e2400, &worldheights::AnyCornerAboveGround, &SiteStands::AnyCornerAboveGround};
    shape::StandIn isInRoadZone{0x7e1420, &worldheights::IsPointInLotRoadZone, &SiteStands::IsInRoadZone};
    shape::StandIn isRaised{0x7e4f90, &worldheights::IsRaisedObject, &SiteStands::IsRaised};
    shape::StandIn isFlat{0x7e18d0, &worldstructure::IsTileFlat, &SiteStands::IsFlat};
    shape::StandIn isSupported{0x7e0800, &worldstructure::IsPositionSupported, &SiteStands::IsSupported};
    shape::StandIn hasCornerDeck{0x7e2530, &worldstructure::AnyTileAtCornerHasDeckFoundation, &SiteStands::HasCornerDeck};
    shape::StandIn touchesDeck{0x7e2630, &worldheights::VertexTouchesDeckFoundation, &SiteStands::TouchesDeck};
    shape::StandIn isClear{0x7de320, &worldstructure::IsDeckTileClear, &SiteStands::IsClear};
    shape::StandIn hasAwning{0x7f29a0, &worldlot::TileEdgeQuery, &SiteStands::HasAwning};
    shape::StandIn canPlaceWall{0x79479e, &wallplacement::CanPlaceWall, &SiteStands::CanPlaceWall};
    shape::StandIn canSetElevation{0x7900f0, &floorelevation::CanSetElevation, &SiteStands::CanSetElevation};
    shape::StandIn isDeckWall{0x79e801, &deckfoundation::IsDeckWall, &SiteStands::IsDeckWall};
    shape::StandIn isKind3{0x7ef7b0, &worldcatalog::IsKind3, &SiteStands::IsKind3};
};

// ---- the draws ----

inline LayerVertex AnyVertex(Rng &rng, int32_t level) { return {rng.Quarter(2, 28), rng.Quarter(2, 28), level}; }

inline void ResetSite(Rng &rng)
{
    SiteTables &t = SiteT();
    W().worldDb.vt = t.world.Slots();
    W().globals.vt = t.globals.Slots();
    Place(gSite.partitions, t.partitions, "partitions");
    Place(gSite.stageWalls, t.stageWalls, "stagewalls");
    Place(gSite.fences, t.fences, "fences");
    Place(gSite.pools, t.pools, "pools");
    gSite.salt = rng.Next();
    gSite.refusals = rng.Chance(45) ? 0 : 1 + int(rng.Below(rng.Chance(50) ? 6 : 50));
    gSite.noStageWalls = rng.Chance(20);
    gSite.noFences = rng.Chance(20);
    gSite.elevation = float(rng.Below(4));
    gSite.levelHeight = rng.Chance(50) ? 0.75f : 0.7f;
    gSite.wallHeight = rng.Chance(50) ? 3.0f : 2.7f;
    gSite.bottom = 0.0f - float(rng.Below(9)) * 1.25f; // no negative zero
    W().minLevel = -int32_t(rng.Below(3));
    W().maxLevel = 1 + int32_t(rng.Below(3));
    W().tileObjects = int32_t(rng.Below(4));

    const uint32_t oddDecks = gSite.refusals == 0 ? 0 : rng.Below(5);
    for (auto &column : gSite.deck) {
        for (auto &tile : column) {
            for (auto &level : tile) {
                for (uint32_t &quarter : level) quarter = rng.Chance(oddDecks) ? rng.Below(6) : kNoDeck;
            }
        }
    }
    for (uint32_t n = gSite.refusals == 0 ? 0 : rng.Below(3); n; --n) {
        const int32_t x = 1 + int32_t(rng.Below(8)), y = 1 + int32_t(rng.Below(8)), level = int32_t(rng.Below(3)) - 1;
        const uint32_t deckId = 1 + rng.Below(4);
        for (int32_t dx = 0; dx < 5; ++dx) {
            for (int32_t dy = 0; dy < 5; ++dy) {
                for (uint32_t &quarter : gSite.deck[x + dx][y + dy][level - kLowest]) quarter = deckId;
            }
        }
    }

    for (int i = 0; i < kObjects; ++i) {
        FakeObject &object = W().object[i];
        const bool harmless = !Refused({40, uint32_t(i)});
        object.attribute[0x22] = harmless && rng.Chance(50) ? uint16_t(1 + rng.Below(0xffff)) : 0;
        object.attribute[0x2a] = uint16_t(rng.Next() & ~0x200u) | (harmless && object.attribute[0x22] == 0 ? 0x200 : 0);
        object.kind = harmless ? int32_t(rng.Below(8)) : rng.Chance(50) ? 8 : 9;
        object.kind5 = harmless || rng.Chance(50);
        object.postTransform = harmless || !object.kind5 || rng.Chance(30);
    }

    gSite.walls.clear();
    for (uint32_t n = gSite.refusals == 0 ? rng.Below(2) : rng.Below(12); n; --n) {
        static constexpr int kSteps[][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}, {-1, 0}, {0, -1}};
        const auto &step = kSteps[rng.Below(6)];
        const float x = float(1 + rng.Below(10)), y = float(1 + rng.Below(10));
        const int32_t level = rng.Chance(60) ? 0 : int32_t(rng.Below(3)) - 1;
        gSite.walls.push_back({{x, y, level}, {x + float(step[0]), y + float(step[1]), level}});
    }
}

// The base's own Init is not under test: it finds the undo manager.
inline bool __fastcall StandInit(cTSUserToolBuyBuild *self, void *, uint32_t a1)
{
    Log("base init with %s", Name(reinterpret_cast<const void *>(a1)).c_str());
    self->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
    return false;
}

// ---- the tool ----

struct MadeTool : Made<DeckTool> {
    MadeTool(difftest::Context &ctx, Rng &rng) : Made(ctx, 0x693344, 0x6934a4)
    {
        ResetSite(rng);
        gNames[Get()] = "the tool";
        W().worldDb.count.Add();
        W().window.count.Add();
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        Get()->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&W().window);
        Get()->mUndoManager = reinterpret_cast<cITSUserToolUndoManager *>(&W().undoManager);
    }

    void SetKind(DeckKind kind)
    {
        Get()->mKind = kind;
        Get()->mIsFoundation = kind == DeckKind::Foundation;
        Get()->mIsPool = kind == DeckKind::Pool;
        Get()->mIsStage = kind == DeckKind::Stage;
    }
    // An area as UpdateArea makes it, or one of those it can make that no deck can have.
    void DrawArea(Rng &rng)
    {
        DeckTool &tool = *Get();
        SetKind(DeckKind(1 + rng.Below(4)));
        tool.mDeckId = uint32_t(tool.mKind);
        tool.mVariant = rng.Below(2);
        tool.mShape = tool.mVariant == 1 ? Shape::kDiagonal : Shape::kRectangle;
        tool.mWallStyle = 1 + rng.Below(5);
        tool.mMode = Mode(rng.Below(4));
        tool.mElevation = gSite.elevation;
        const int32_t x = 2 + int32_t(rng.Below(4)), y = 2 + int32_t(rng.Below(4));
        const int32_t level = tool.mIsPool || tool.mIsFoundation ? (rng.Chance(92) ? 0 : 1)
                              : rng.Chance(90)                   ? int32_t(rng.Below(2))
                                                                 : int32_t(rng.Below(8)) - 3;
        int32_t width = 1 + int32_t(rng.Below(4)), height = 1 + int32_t(rng.Below(4));
        if (tool.IsDiagonal()) {
            if (rng.Chance(90) && (width + height) % 2) ++width;
            if (rng.Chance(90) && width == height) width += 2;
            if (rng.Chance(25)) height = -height;
            if (height < 0 && width <= -height) width = 2 - height;
        }
        if (rng.Chance(4)) width = 0;
        if (rng.Chance(4)) height = 0;
        tool.mFrom = {x, y, level};
        tool.mTo = {x + width, y + height, rng.Chance(97) ? level : level + 1};
        tool.mDragStart = {float(rng.Chance(50) ? x : x + width), float(rng.Chance(50) ? y : y + height), level};
        tool.mOutline.clear();
        if (!rng.Chance(10)) {
            wallplacement::OutlineArea(tool.mKind, tool.mVariant != 0, &tool.mFrom, &tool.mTo, &tool.mOutline);
        }
    }
    void LogState()
    {
        const DeckTool &tool = *Get();
        const auto at = [&](uint32_t offset) { return reinterpret_cast<const uint8_t *>(&tool) + offset; };
        Log("tool: records %s %s, preview %s %s", Name(tool.mWallRecord.Get()).c_str(), Name(tool.mDeckRecord.Get()).c_str(),
            Name(tool.mPreviewShape.Get()).c_str(), Name(tool.mPreviewNode.Get()).c_str());
        Log("  product %s floor %s", Words(at(0x70), 5).c_str(), Name(tool.mFloorPattern).c_str());
        Log("  shape %s start %s dragging %d", Words(at(0x88), 3).c_str(), Words(at(0x94), 3).c_str(), tool.mIsDragging);
        Log("  supports %s flags %s %02x", Words(at(0xb0), 4).c_str(), Words(at(0xc0), 2).c_str(), *at(0xc8));
        Log("  area %s cursor %s afford %d", Words(at(0xcc), 6).c_str(), Words(at(0xe4), 3).c_str(), tool.mCanAfford);
        for (const WallSegment &wall : tool.mOutline) Log("  outline %s", Words(&wall, 6).c_str());
        for (const auto &names : tool.mCursorEffects) {
            Log("  cursors %s %s %s %s", names[0].ToChar(), names[1].ToChar(), names[2].ToChar(), names[3].ToChar());
        }
    }
};

} // namespace deckfx
