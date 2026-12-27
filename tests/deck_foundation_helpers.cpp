// Differential tests for what building or removing a deck does to the lot (src/world/DeckFoundationHelpers.h).
//
// The lot remembers its decks, walls, corners' heights; the walls make a graph whose edges know their neighbours. The undo
// records the helpers make are fakes: what is asked of them is logged and done to the lot. The parent record is a real one
// of the side's own. Whether a floor, a corner or an object may be where it is asked for follows from the arguments of the
// question.
//
// Narrowings (docs/verification.md):
// 0x79f35e narrowed: when a deck is removed there is a level below the corner. Below the lowest one the original goes on with
//   an elevation it never set (0x79f3fc); no deck stands on the lot's lowest level.
// 0x79dc51 narrowed: supports along the edge and at the corners have a spacing. With a spacing of 0 and corners the original
//   puts objects at the first position for ever (0x79e304); the catalogue has no such deck.
// 0x79daaa narrowed: tiles have no negative coordinates: 0x79dae4 divides them as unsigned numbers. A lot starts at 0.
#include "user_tool_made_fx.h"
#include "user_tool_record_fx.h"

#include "ts/ObjectPlacementPermissions.h"
#include "ts/cTSUserToolFloorPatternLaying.h"
#include "ts/cTSUserToolUndoableDeckFoundation.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableFloorPattern.h"
#include "ts/cTSUserToolUndoableFloorVisibility.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/DeckFoundationHelpers.h"
#include "world/FloorElevationRules.h"
#include "world/FloorLayingRules.h"
#include "world/WorldTileRects.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace madefx;

namespace {

using namespace deckfoundation;

using DeckRecord = cTSUserToolUndoableDeckFoundation;
using ElevationRecord = cTSUserToolUndoableFloorElevation;
using FloorRecord = cTSUserToolUndoableFloorPattern;
using ObjectRecord = cTSUserToolUndoableObject;
using VisibilityRecord = cTSUserToolUndoableFloorVisibility;
using WallRecord = cTSUserToolUndoableWall;

constexpr uint32_t kTrials = 1500;
constexpr uint32_t kFenceId = 0x12d;

// ---- the lot ----

constexpr int kSpan = 14, kLowest = -3, kLevels = 9;
constexpr uint32_t kDecks = 7;         // the catalogue's deck foundations 1 to 7
constexpr uint32_t kFirstProduct = 50; // the products' own ids
constexpr uint32_t kWallStyles = 9;    // the walls 1 to 9; not all may be taken by the deck tools
constexpr DeckKind kKinds[kDecks] = {DeckKind::Deck, DeckKind::Foundation, DeckKind::Pool, DeckKind::Stage,
                                     DeckKind::Pool, DeckKind::Deck,       DeckKind::Foundation};
constexpr size_t kMaxRecords = 4096;

struct Wall;
// One way along a wall.
struct Edge {
    void **vt;
    Wall *wall;
    int way;
    uint8_t flag;
    struct Vertex {
        void **vt;
        LayerVertex at;
    } vertex;
};
struct Wall {
    void **vt; // of its section in the graph
    WallSegment segment;
    uint32_t id;
    Edge edge[2];
};

// A product of the catalogue: its own table, the table of its virtual bases, and the one of their faces that is used.
struct Product {
    void **vt;
    const int32_t *bases;
    Plain face;
    int index;
};
struct Deck {
    Product product;
    uint32_t wallStyle, guid, upperGuid, layout;
    int32_t spacing, price;
    bool isDiagonal;
};
struct WallStyle {
    Product product;
    uint32_t tools;
};

// An undo record of any class: room for its words, and the reference count.
struct FakeRecord {
    alignas(8) uint8_t bytes[sizeof(ObjectRecord)];
    Counted count;
};
static_assert(sizeof(WallRecord) <= sizeof(ObjectRecord) && sizeof(FloorRecord) <= sizeof(ObjectRecord) &&
              sizeof(ElevationRecord) <= sizeof(ObjectRecord) && sizeof(VisibilityRecord) <= sizeof(ObjectRecord));

struct Lot {
    uint32_t deck[kSpan][kSpan][kLevels][4];
    float elevation[kSpan][kSpan][kLevels];
    std::vector<std::unique_ptr<Wall>> walls;
    float levelHeight, wallHeight;
    int32_t minX, minY;
    uint32_t salt; // of the answers
    int refusals;  // how many of 100 questions are answered no
    bool noCatalog;
    Plain catalog, partitions, graph, toolbar;
    Deck decks[kDecks];
    WallStyle styles[kWallStyles];
    FakeRecord record[kMaxRecords];
    size_t records;
};
Lot gLot;
std::map<std::string, uint64_t> gSeen; // what took place on the original's side, for RequireOccurred
void Saw(const char *what)
{
    const difftest::NotCounted pause;
    if (!gSide) ++gSeen[what];
}
bool Answer(const char *what, bool answer)
{
    const difftest::NotCounted pause;
    Saw((std::string(what) + (answer ? ": yes" : ": no")).c_str());
    return answer;
}

uint32_t Mix(std::initializer_list<uint32_t> words)
{
    uint32_t hash = gLot.salt;
    for (const uint32_t word : words) {
        hash = (hash ^ word) * 0x9e3779b1u;
        hash ^= hash >> 15;
    }
    return hash;
}
// The answer follows from the arguments, so a wrong question gets a wrong one.
bool Allowed(std::initializer_list<uint32_t> words) { return Mix(words) % 100 >= uint32_t(gLot.refusals); }

bool IsOnGrid(int32_t x, int32_t y, int32_t level)
{
    return x >= 0 && x < kSpan && y >= 0 && y < kSpan && level >= kLowest && level < kLowest + kLevels;
}
int QuarterIndex(const WorldTile &tile)
{
    for (int i = 0; i < 4; ++i) {
        if (tile.segments == 1 << i) return i;
    }
    Die("quarter", std::to_string(tile.segments).c_str());
}
// A diagonal wall's side is two quarters: they have a deck when it is the same (cWorldDB::GetDeckFoundation).
uint32_t DeckAt(const WorldTile &tile)
{
    uint32_t found = kNoDeck;
    if (!IsOnGrid(tile.x, tile.y, tile.level)) return found;
    for (int i = 0; i < 4; ++i) {
        if (!(tile.segments & (1 << i))) continue;
        const uint32_t deckId = gLot.deck[tile.x][tile.y][tile.level - kLowest][i];
        if (found != kNoDeck && found != deckId) return kNoDeck;
        found = deckId;
    }
    return found;
}
float &ElevationAt(const WorldTile &corner)
{
    static float outside;
    if (!IsOnGrid(corner.x, corner.y, corner.level)) return outside = 1234.0f;
    return gLot.elevation[corner.x][corner.y][corner.level - kLowest];
}
Wall *FindWall(const WallSegment &segment, bool eitherWay)
{
    const WallSegment reversed{segment.to, segment.from};
    for (const auto &wall : gLot.walls) {
        if (std::memcmp(&wall->segment, &segment, sizeof(segment)) == 0) return wall.get();
        if (eitherWay && std::memcmp(&wall->segment, &reversed, sizeof(segment)) == 0) return wall.get();
    }
    return nullptr;
}
std::string TileText(const WorldTile &tile)
{
    char text[60];
    std::snprintf(text, sizeof(text), "%d %d %d/%d", tile.x, tile.y, tile.level, tile.segments);
    return text;
}

// ---- the graph ----

float AngleOf(const Edge &edge)
{
    const LayerVertex &from = edge.vertex.at, &to = edge.wall->edge[1 - edge.way].vertex.at;
    return float(std::atan2(double(to.y - from.y), double(to.x - from.x)));
}
// The edge before this one round the area on its right: from its start turning clockwise to the next wall, and in along it.
Edge *Previous(const Edge &edge)
{
    const float angle = AngleOf(edge);
    Edge *best = nullptr;
    float bestTurn = 0;
    for (const auto &wall : gLot.walls) {
        for (Edge &other : wall->edge) {
            if (std::memcmp(&other.vertex.at, &edge.vertex.at, sizeof(LayerVertex)) != 0) continue;
            float turn = angle - AngleOf(other);
            if (turn <= 0) turn += 6.5f;
            if (&other == &edge) turn = 100.0f; // round to itself: the wall ends here
            if (!best || turn < bestTurn) best = &other, bestTurn = turn;
        }
    }
    return &best->wall->edge[1 - best->way];
}

struct Tables {
    Table world = T().worldDb, globals = T().globals;
    Table undoManager, record, toolbar, catalog, partitions, graph, section, edge, vertex, deck, price, style;

    Tables();
};
Tables &Fakes();
Tables::Tables()
{
    world
        .On(29, [](Plain *, void *, const uint32_t *deckId, const WorldTile *quarter) -> void {
            Log("deck %d at %s", int32_t(*deckId), TileText(*quarter).c_str());
            const int index = QuarterIndex(*quarter);
            if (IsOnGrid(quarter->x, quarter->y, quarter->level)) {
                gLot.deck[quarter->x][quarter->y][quarter->level - kLowest][index] = *deckId;
            }
        })
        .On(39, [](Plain *, void *) -> void * { return &gLot.partitions; })
        .On(40, [](Plain *, void *, WorldName *out) -> void * {
            *out = {"none"};
            return out;
        })
        .On(58, [](Plain *, void *, const WorldTile *quarter) -> uint32_t { return DeckAt(*quarter); })
        .On(62, [](Plain *, void *, const WorldTile *corner) -> float { return ElevationAt(*corner); })
        .On(70, [](Plain *, void *, const WorldTile *corner) -> uint32_t {
            return fuzz::DirtyBool(corner->x >= gLot.minX && corner->x <= W().maxX + 1 && corner->y >= gLot.minY &&
                                   corner->y <= W().maxY + 1 && corner->level >= W().minLevel &&
                                   corner->level <= W().maxLevel + 1);
        })
        .On(71, [](Plain *, void *, const WorldTile *tile) -> uint32_t {
            return fuzz::DirtyBool(tile->x >= gLot.minX && tile->x <= W().maxX && tile->y >= gLot.minY &&
                                   tile->y <= W().maxY && tile->level >= W().minLevel && tile->level <= W().maxLevel);
        })
        .On(81, [](Plain *, void *) -> int32_t { return gLot.minX; })
        .On(82, [](Plain *, void *) -> int32_t { return gLot.minY; })
        .On(94, [](Plain *, void *) -> float { return gLot.levelHeight; })
        .On(95, [](Plain *, void *) -> float { return gLot.wallHeight; });
    globals.On(16, [](Plain *, void *) -> void * { return gLot.noCatalog ? nullptr : &gLot.catalog; });
    toolbar.On(47, [](Plain *, void *) -> void * { return &W().undoManager; });

    undoManager.On(3, [](Plain *, void *, uint32_t classId, void **out) -> void {
        const char *what = classId == FloorRecord::kClassId        ? "floors"
                           : classId == VisibilityRecord::kClassId ? "visibility"
                           : classId == WallRecord::kClassId       ? "walls"
                           : classId == ObjectRecord::kClassId     ? "object"
                           : classId == ElevationRecord::kClassId  ? "ground"
                                                                   : "unknown";
        if (gLot.records == kMaxRecords) Die("records", "too many");
        FakeRecord *const made = &gLot.record[gLot.records];
        std::memset(static_cast<void *>(made), 0, sizeof(*made));
        SetTable(made->bytes, Fakes().record);
        reinterpret_cast<cTSUserToolUndoable *>(made)->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        Register(made, &made->count, what, int(gLot.records++));
        Log("new record %s", Name(made).c_str());
        made->count.Add();
        *out = made;
    });
    record.On(1, [](FakeRecord *self, void *) -> uint32_t { return self->count.Add(); })
        .On(2, [](FakeRecord *self, void *) -> uint32_t { return self->count.Drop(); })
        .On(4, [](FakeRecord *self, void *) -> void { Log("%s is shut down", Name(self).c_str()); })
        .On(8, [](FakeRecord *self, void *) -> uint32_t {
            Log("%s is committed", Name(self).c_str());
            return 0;
        });

    catalog.On(23, [](Plain *, void *, uint32_t key) -> void * {
            if (key == kFenceId) return &gLot.styles[0];
            return key >= 1 && key <= kWallStyles ? &gLot.styles[key - 1] : nullptr;
        })
        .On(38, [](Plain *, void *, uint32_t id) -> void * {
            return id >= kFirstProduct && id < kFirstProduct + kDecks ? &gLot.decks[id - kFirstProduct] : nullptr;
        })
        .On(39, [](Plain *, void *, uint32_t key) -> void * {
            return key >= 1 && key <= kDecks ? &gLot.decks[key - 1] : nullptr;
        })
        .On(79, [](Plain *, void *) -> float { return 0.75f; });
    deck.On(12, [](Product *self, void *) -> DeckKind { return kKinds[self->index]; })
        .On(13, [](Product *self, void *) -> uint32_t { return uint32_t(self->index) + 1; })
        .On(14, [](Product *self, void *) -> uint32_t { return gLot.decks[self->index].wallStyle; })
        .On(15, [](Product *self, void *) -> const char * { return self->index % 2 ? "floor_wood" : "floor_stone"; })
        .On(17, [](Product *self, void *) -> uint32_t { return gLot.decks[self->index].guid; })
        .On(19, [](Product *self, void *) -> uint32_t { return gLot.decks[self->index].upperGuid; })
        .On(20, [](Product *self, void *) -> int32_t { return gLot.decks[self->index].spacing; })
        .On(21, [](Product *self, void *) -> uint32_t { return gLot.decks[self->index].layout; })
        .On(22, [](Product *self, void *) -> uint32_t { return gLot.decks[self->index].isDiagonal ? 7u : 0u; });
    price.On(20, [](Plain *self, void *) -> int32_t { return gLot.decks[self->index].price; });
    style.On(42, [](Plain *self, void *, uint32_t tools) -> uint32_t {
        return fuzz::DirtyBool((gLot.styles[self->index].tools & tools) != 0);
    });

    partitions
        .On(28, [](Plain *, void *, const WallSegment *segment) -> uint32_t {
            const Wall *const wall = FindWall(*segment, false);
            return fuzz::DirtyBool(wall && wall->id == kFenceId);
        })
        .On(40, [](Plain *, void *, int32_t kind) -> void * {
            if (kind != 7) Die("wall graph", std::to_string(kind).c_str());
            return &gLot.graph;
        })
        .On(44, [](Plain *, void *, const WallSegment *segment) -> uint32_t {
            const Wall *const wall = FindWall(*segment, false);
            return fuzz::DirtyBool(wall && wall->id != kFenceId);
        })
        .On(50, [](Plain *, void *, const WallSegment *segment) -> uint32_t { return FindWall(*segment, false)->id; })
        .On(55, [](Plain *, void *) -> uint32_t { return uint32_t(gLot.walls.size()); })
        .On(56, [](Plain *, void *, WallSegment *out, uint32_t index) -> void * {
            *out = gLot.walls.at(index)->segment;
            return out;
        });
    graph.On(12, [](Plain *, void *, const WallSegment *segment) -> void * { return FindWall(*segment, true); })
        .On(14, [](Plain *, void *) -> void {
            Log("no wall is flagged");
            for (const auto &wall : gLot.walls) wall->edge[0].flag = wall->edge[1].flag = 0;
        });
    section.On(2, [](Wall *self, void *, uint32_t index) -> void * {
        if (index != 0) Die("wall edge", std::to_string(index).c_str());
        return &self->edge[0];
    });
    edge.On(5, [](Edge *self, void *, uint32_t flag) -> void { self->flag = uint8_t(flag); })
        .On(11, [](Edge *self, void *) -> void * { return &self->wall->edge[1 - self->way]; })
        .On(25, [](Edge *self, void *) -> void * { return Previous(*self); })
        .On(30, [](Edge *self, void *) -> float { return AngleOf(*self); })
        .On(34, [](Edge *self, void *) -> uint32_t { return 0xabcd00u | self->flag; })
        .On(35, [](Edge *self, void *) -> void * { return &self->vertex; })
        .On(36, [](Edge *self, void *) -> void * { return &self->wall->edge[1 - self->way].vertex; });
    vertex.On(5, [](Edge::Vertex *self, void *) -> void * { return &self->at; });
}
Tables &Fakes()
{
    static Tables tables;
    return tables;
}

void AddWall(const WallSegment &segment, uint32_t id)
{
    if (FindWall(segment, true)) return;
    auto wall = std::make_unique<Wall>();
    wall->vt = Fakes().section.Slots();
    wall->segment = segment;
    wall->id = id;
    const LayerVertex ends[] = {segment.from, segment.to};
    for (int way = 0; way < 2; ++way) wall->edge[way] = {Fakes().edge.Slots(), wall.get(), way, 0, {Fakes().vertex.Slots(), ends[way]}};
    gLot.walls.push_back(std::move(wall));
}
void RemoveWallAt(const WallSegment &segment)
{
    for (size_t i = 0; i < gLot.walls.size(); ++i) {
        if (std::memcmp(&gLot.walls[i]->segment, &segment, sizeof(segment)) != 0) continue;
        gLot.walls.erase(gLot.walls.begin() + ptrdiff_t(i));
        return;
    }
}

// ---- what the records and the rules do instead ----

std::string SegmentText(const WallSegment *segment) { return Words(segment, 6); }

struct Stands {
    static void __fastcall LayFloor(FloorRecord *self, void *, const WorldTile *tile, const WorldName *pattern)
    {
        Saw("a floor was laid");
        Log("%s lays %s at %s", Name(self).c_str(), pattern->text, TileText(*tile).c_str());
    }
    static void __fastcall ReplaceBothSides(FloorRecord *self, void *, const WorldTile *tile, const WorldName *pattern)
    {
        Saw("a floor was taken");
        Log("%s has %s on both sides at %s", Name(self).c_str(), pattern->text, TileText(*tile).c_str());
    }
    static bool __cdecl TryLayFloor(const WorldName *pattern, const WorldTile *tile, FloorRecord *record, SnapState *report,
                                    const cTSUserToolBuyBuild *tool)
    {
        if (report || tool) Die("try to lay", "report or tool");
        Saw("a stage's floor was replaced");
        Log("%s tries to lay %s at %s", Name(record).c_str(), pattern->text, TileText(*tile).c_str());
        return true;
    }
    static bool __cdecl CanLayFloor(const WorldTile *tile, SnapState *report, const cTSUserToolBuyBuild *tool, bool onFloor)
    {
        if (tool || !onFloor) Die("can lay", "tool or from below");
        const uint32_t hash = Mix({1, uint32_t(tile->x), uint32_t(tile->y), uint32_t(tile->level), uint32_t(tile->segments)});
        if (hash % 100 >= uint32_t(gLot.refusals)) return true;
        if (report && hash % 3) report->Add(ObjectPlacement::SnapErrorReport(hash % 3 == 1 ? 0x56 : 0x53, {float(tile->x), float(tile->y), 0}));
        if (report && hash % 5 == 0) report->Add(ObjectPlacement::SnapErrorReport(0x55, {float(tile->x), float(tile->y), 1}));
        return Answer("may lay", false);
    }
    static bool __cdecl CanTakeFloor(const WorldTile *tile, SnapState *report, const cTSUserToolBuyBuild *tool)
    {
        if (report || tool) Die("can take", "report or tool");
        return Answer("may take", Allowed({2, uint32_t(tile->x), uint32_t(tile->y), uint32_t(tile->level),
                                           uint32_t(tile->segments)}));
    }
    static void __fastcall SetVisibility(VisibilityRecord *self, void *, const WorldTile *tile, bool visible)
    {
        Saw(visible ? "a floor was shown" : "a floor was hidden");
        Log("%s makes %s visible %d", Name(self).c_str(), TileText(*tile).c_str(), visible);
    }

    static bool __fastcall BuildWall(WallRecord *self, void *, const WallSegment *segment, const uint32_t *wallId)
    {
        Log("%s builds %u at %s", Name(self).c_str(), *wallId, SegmentText(segment).c_str());
        if (!Answer("wall built", Allowed({3, SegmentWord(segment)}))) return false;
        AddWall(*segment, *wallId);
        return true;
    }
    static bool __fastcall RemoveWall(WallRecord *self, void *, const WallSegment *segment, SnapState *report)
    {
        Log("%s removes the wall at %s, %s", Name(self).c_str(), SegmentText(segment).c_str(),
            report == State() ? "report" : report ? "another report" : "no report");
        // As a rule all of them go; else the helper stops.
        if (!Answer("wall removed", gLot.refusals < 5 || Mix({4, SegmentWord(segment)}) % 3 != 0)) return false;
        RemoveWallAt(*segment);
        return true;
    }
    static bool __fastcall RemoveFence(WallRecord *self, void *, const WallSegment *segment)
    {
        Saw("a fence was removed");
        Log("%s removes the fence at %s", Name(self).c_str(), SegmentText(segment).c_str());
        RemoveWallAt(*segment);
        return false;
    }

    static bool __fastcall CreateObject(ObjectRecord *self, void *, uint32_t guid)
    {
        FakeObject *const object = &W().object[guid % kObjects];
        Log("%s creates %u", Name(self).c_str(), guid);
        if (!Answer("object made", Allowed({5, guid, uint32_t(gLot.records)}))) return false;
        std::memcpy(static_cast<void *>(&self->mObject), &object, sizeof(object));
        return true;
    }
    static bool __cdecl CanMoveObjectTo(ifaces::cTSObject *object, const float *position, float size, SnapState *report)
    {
        if (size != 0.0f || report) Die("can move to", "size or report");
        return Answer("object may stand", Allowed({6, uint32_t(static_cast<FakeObject *>(object)->id), Bits(position[0]),
                                                   Bits(position[1]), Bits(position[2])}));
    }
    static bool __fastcall PlaceAt(ObjectRecord *self, void *, const GroundCursorPos *position, float height)
    {
        Log("%s places it at %s height %08x", Name(self).c_str(), Words(position, 3).c_str(), Bits(height));
        return true;
    }
    static bool __fastcall PickUpObject(ObjectRecord *self, void *, ifaces::cTSObject *object)
    {
        Log("%s picks up %s", Name(self).c_str(), Name(object).c_str());
        return Answer("object picked up", Allowed({7, uint32_t(static_cast<FakeObject *>(object)->id)}));
    }
    static bool __fastcall DeleteObject(ObjectRecord *self, void *)
    {
        Log("%s deletes its object", Name(self).c_str());
        return false;
    }

    static bool __cdecl CanSetElevation(const WorldTile *corner, float elevation, uint32_t checks, SnapState *report)
    {
        if (report) Die("can set elevation", "report");
        return Answer("corner may move", Allowed({8, uint32_t(corner->x), uint32_t(corner->y), uint32_t(corner->level),
                                                  Bits(elevation), checks}));
    }
    static void __fastcall MoveCorner(ElevationRecord *self, void *, const WorldTile *corner, float elevation,
                                      bool nearStructures, int32_t cost)
    {
        Log("%s moves %d %d %d to %08x, %d %d", Name(self).c_str(), corner->x, corner->y, corner->level, Bits(elevation),
            nearStructures, cost);
        ElevationAt(*corner) = elevation;
    }
    static void __fastcall SetCorner(ElevationRecord *self, void *, const WorldTile *corner, float elevation, int32_t cost)
    {
        Saw("the corner below was set");
        Log("%s sets %d %d %d to %08x, %d", Name(self).c_str(), corner->x, corner->y, corner->level, Bits(elevation), cost);
        ElevationAt(*corner) = elevation;
    }
    static void __fastcall SettleWater(ElevationRecord *self, void *, const WorldTile *corner)
    {
        Log("%s settles the water at %d %d %d", Name(self).c_str(), corner->x, corner->y, corner->level);
    }

    static uint32_t SegmentWord(const WallSegment *segment)
    {
        uint32_t words[6];
        std::memcpy(words, segment, sizeof(words));
        return Mix({words[0], words[1], words[2], words[3], words[4], words[5]});
    }
};

// For a test's length.
struct Services {
    Services() { gSeen.clear(); }
    recordfx::Cell world{0x10cc298, &gWorld.worldDb}, toolbar{0x10cc28c, &gLot.toolbar};
    shape::StandIn layFloor{0x6b7d2c, &FloorRecord::LayFloor, &Stands::LayFloor};
    shape::StandIn replaceBothSides{0x6b7bc9, &FloorRecord::ReplaceBothSides, &Stands::ReplaceBothSides};
    shape::StandIn tryLayFloor{0x799219, &floorlaying::TryLayFloor, &Stands::TryLayFloor};
    shape::StandIn canLayFloor{0x798a22, &floorrules::CanLayFloor, &Stands::CanLayFloor};
    shape::StandIn canTakeFloor{0x798f5f, &floorrules::CanTakeFloor, &Stands::CanTakeFloor};
    shape::StandIn setVisibility{0x6bd33f, &VisibilityRecord::SetVisibility, &Stands::SetVisibility};
    shape::StandIn buildWall{0x6bb57b, &WallRecord::BuildWall, &Stands::BuildWall};
    shape::StandIn removeWall{0x6bb975, &WallRecord::RemoveWall, &Stands::RemoveWall};
    shape::StandIn removeFence{0x6bb870, &WallRecord::RemoveFence, &Stands::RemoveFence};
    shape::StandIn createObject{0x6b66e3, &ObjectRecord::CreateObject, &Stands::CreateObject};
    shape::StandIn canMoveObjectTo{0x798558, &placementrules::CanMoveObjectTo, &Stands::CanMoveObjectTo};
    shape::StandIn placeAt{0x6b6981, &ObjectRecord::PlaceAt, &Stands::PlaceAt};
    shape::StandIn pickUpObject{0x6b6878, &ObjectRecord::PickUpObject, &Stands::PickUpObject};
    shape::StandIn deleteObject{0x6b6909, &ObjectRecord::DeleteObject, &Stands::DeleteObject};
    shape::StandIn canSetElevation{0x7900f0, &floorelevation::CanSetElevation, &Stands::CanSetElevation};
    shape::StandIn moveCorner{0x6b8419, &ElevationRecord::MoveCorner, &Stands::MoveCorner};
    shape::StandIn setCorner{0x6b8480, &ElevationRecord::SetCorner, &Stands::SetCorner};
    shape::StandIn settleWater{0x6b8ac1, &ElevationRecord::SettleWater, &Stands::SettleWater};
};

// ---- the draws ----

struct Area {
    TileCoord from, to;
    bool diagonal;
    DeckKind kind;
};
Area AnyArea(Rng &rng)
{
    const int32_t x = 2 + int32_t(rng.Below(4)), y = 2 + int32_t(rng.Below(4));
    // Above the lowest level: a pool's deck is on the level below.
    const int32_t level = W().minLevel + 1 + int32_t(rng.Below(uint32_t(W().maxLevel - W().minLevel)));
    const bool diagonal = rng.Chance(40);
    int32_t width = 1 + int32_t(rng.Below(4)), height = 1 + int32_t(rng.Below(4));
    if (diagonal && (width + height) % 2) ++width;
    return {{x, y, level}, {x + width, y + height, level}, diagonal, DeckKind(1 + rng.Below(4))};
}
uint32_t AnyDeck(Rng &rng) { return rng.Chance(20) ? kNoDeck : 1 + rng.Below(kDecks); }

WallSegment WallBeside(Rng &rng, int32_t x, int32_t y, int32_t level)
{
    static constexpr int kSteps[][2] = {{1, 0}, {0, 1}, {1, 1}, {1, -1}, {-1, 0}, {0, -1}, {-1, -1}, {-1, 1}};
    const auto &step = kSteps[rng.Chance(70) ? rng.Below(2) : rng.Below(8)];
    return {{float(x), float(y), level}, {float(x + step[0]), float(y + step[1]), level}};
}
uint32_t AnyWallId(Rng &rng) { return rng.Chance(25) ? kFenceId : 1 + rng.Below(kWallStyles + 1); }

void PlaceProduct(Product &product, Table &own, Table &face, uint32_t baseIndex, const char *what, int index)
{
    // The face is one of the virtual bases (ts/cITSProduct.h, ts/cITSProductPartition.h).
    static int32_t bases[5];
    bases[baseIndex] = int32_t(offsetof(Product, face)) - int32_t(offsetof(Product, bases));
    product.vt = own.Slots();
    product.bases = bases;
    product.index = index;
    Place(product.face, face, what, index);
}

// Decks of one or two kinds, with walls round them, and some of both anywhere.
void ResetLot(Rng &rng)
{
    Tables &t = Fakes();
    gLot.walls.clear();
    gLot.records = 0;
    W().worldDb.vt = t.world.Slots();
    W().globals.vt = t.globals.Slots();
    W().undoManager.vt = t.undoManager.Slots();
    Place(gLot.catalog, t.catalog, "catalogue");
    Place(gLot.partitions, t.partitions, "partitions");
    Place(gLot.graph, t.graph, "graph");
    Place(gLot.toolbar, t.toolbar, "toolbar");
    gLot.noCatalog = false;
    gLot.salt = rng.Next();
    gLot.refusals = rng.Chance(40) ? 0 : int(rng.Below(60));
    gLot.levelHeight = rng.Chance(70) ? 0.75f : 0.5f;
    gLot.wallHeight = rng.Chance(70) ? 3.0f : 2.5f;
    W().minLevel = -1 - int32_t(rng.Below(2));
    W().maxLevel = 1 + int32_t(rng.Below(3));
    gLot.minX = int32_t(rng.Below(4));
    gLot.minY = int32_t(rng.Below(4));
    W().maxX = 6 + int32_t(rng.Below(6));
    W().maxY = 6 + int32_t(rng.Below(6));
    W().tileObjects = int32_t(rng.Below(4));

    for (int i = 0; i < int(kDecks); ++i) {
        Deck &deck = gLot.decks[i];
        PlaceProduct(deck.product, t.deck, t.price, 2, "deck", i);
        deck.wallStyle = rng.Chance(20) ? kFenceId : 1 + rng.Below(kWallStyles);
        deck.guid = 1000 + rng.Below(100);
        deck.upperGuid = rng.Chance(50) ? 0 : 2000 + rng.Below(100);
        deck.layout = rng.Below(8);
        deck.spacing = int32_t(rng.Below(4));
        if (deck.spacing == 0 && (deck.layout & SupportLayout::kEdgeFill)) deck.spacing = 1; // see the narrowings
        deck.price = int32_t(rng.Below(500));
        deck.isDiagonal = rng.Chance(40);
    }
    for (int i = 0; i < int(kWallStyles); ++i) {
        PlaceProduct(gLot.styles[i].product, t.deck, t.style, 4, "style", i);
        gLot.styles[i].tools = rng.Chance(70) ? rng.Next() | 4 : rng.Next() & ~4u;
    }

    for (int x = 0; x < kSpan; ++x) {
        for (int y = 0; y < kSpan; ++y) {
            for (int level = 0; level < kLevels; ++level) {
                gLot.elevation[x][y][level] = float(level + kLowest) * gLot.wallHeight + (rng.Chance(25) ? rng.Quarter(-2, 16) : 0);
                for (uint32_t &quarter : gLot.deck[x][y][level]) quarter = rng.Chance(4) ? AnyDeck(rng) : kNoDeck;
            }
        }
    }
    for (int n = 0; n < 5; ++n) {
        const Area area = AnyArea(rng);
        const int32_t level = area.from.level - int32_t(rng.Below(2));
        const uint32_t deckId = AnyDeck(rng);
        for (int x = area.from.x; x < area.to.x; ++x) {
            for (int y = area.from.y; y < area.to.y; ++y) {
                for (uint32_t &quarter : gLot.deck[x][y][level - kLowest]) quarter = deckId;
            }
        }
        if (rng.Chance(30)) continue;
        WallList outline;
        wallplacement::OutlineArea(DeckKind::Deck, area.diagonal && (area.to.x - area.from.x + area.to.y - area.from.y) % 2 == 0,
                                   &area.from, &area.to, &outline);
        const uint32_t id = AnyWallId(rng);
        for (WallSegment &wall : outline) {
            wall.from.level = wall.to.level = level;
            if (rng.Chance(15)) wall = {wall.to, wall.from};
            if (rng.Chance(90)) AddWall(wall, id);
        }
    }
    for (uint32_t n = rng.Below(20); n; --n) {
        const int32_t level = W().minLevel + int32_t(rng.Below(3));
        AddWall(WallBeside(rng, 2 + int32_t(rng.Below(8)), 2 + int32_t(rng.Below(8)), level), AnyWallId(rng));
    }
}

void LogLot()
{
    uint32_t decks = 0, heights = 0;
    for (const auto &column : gLot.deck) {
        for (const auto &tile : column) {
            for (const auto &level : tile) {
                for (const uint32_t quarter : level) decks = decks * 31 + quarter;
            }
        }
    }
    for (const auto &column : gLot.elevation) {
        for (const auto &corner : column) {
            for (const float height : corner) heights = heights * 31 + Bits(height);
        }
    }
    Log("decks %08x heights %08x, %zu walls", decks, heights, gLot.walls.size());
    for (const auto &wall : gLot.walls) Log("  wall %u flags %d %d", wall->id, wall->edge[0].flag, wall->edge[1].flag);
}

// The record the helpers' records become children of, with what a tool has put on it before.
struct Parent : Made<DeckRecord> {
    explicit Parent(difftest::Context &ctx) : Made(ctx, 0x6bc6dc, 0x6bc745)
    {
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
    }
    void LogState()
    {
        const auto list = [](const char *what, const auto &children) {
            for (const auto &child : children) Log("%s child %s", what, Name(child.Get()).c_str());
        };
        list("pre", Get()->mPreChildren);
        list("post", Get()->mPostChildren);
        list("mid", Get()->mMidChildren);
        Log("parent: cost %08x, state %u, %zu changes", Bits(Get()->mValueToFloor), Get()->mState, Get()->mChanges.size());
    }
};
ElevationRecord *NewFake()
{
    void *made = nullptr;
    reinterpret_cast<void(__thiscall *)(void *, uint32_t, void **)>(W().undoManager.vt[3])(&W().undoManager,
                                                                                          ElevationRecord::kClassId, &made);
    return static_cast<ElevationRecord *>(made);
}

// Runs one helper on a lot: `body(rng, call, parent)`. `Original` is the type of the original function: its flags are words.
template <class Original, class Ours, class Body>
void CompareHelper(difftest::Context &ctx, uint32_t rva, Ours ours, size_t outcomes, Body body)
{
    const Services services;
    const auto original = ctx.Original<Original>(rva);
    CompareSeeded(ctx, outcomes, kTrials, [&](Rng &rng) {
        ResetLot(rng);
        const difftest::AllocationCounter allocations;
        {
            Parent parent(ctx);
            if (gSide) body(rng, [&](auto... arguments) { return ours(arguments...); }, parent);
            else body(rng, [&](auto... arguments) { return original(arguments...); }, parent);
            parent.LogState();
        }
        LogLot();
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
void RequireSeen(difftest::Context &ctx, std::initializer_list<const char *> outcomes, uint64_t atLeast = 50)
{
    for (const char *const outcome : outcomes) fuzz::RequireOccurred(ctx, outcome, gSeen[outcome], atLeast);
}

using Coord = const TileCoord *;
using Flag = uint32_t;

} // namespace

// ==== for the tools ====

DIFF_TEST(DeckFoundation_BuildDeck, 0x79f4b8)
{
    CompareHelper<bool(__cdecl *)(uint32_t, Coord, Coord, float, DeckRecord *)>(
        ctx, 0x79f4b8, &BuildDeck, 1000, [&](Rng &rng, auto call, Parent &parent) {
            const Area area = AnyArea(rng);
            const uint32_t product = kFirstProduct + rng.Below(kDecks + 1);
            Log("answers %d", call(product, &area.from, &area.to, rng.Quarter(0, 20), parent.Get()));
        });
    RequireSeen(ctx, {"a floor was laid", "a floor was hidden", "wall built: yes", "a fence was removed", "object may stand: yes",
                      "corner may move: yes", "the corner below was set"});
}
DIFF_TEST(DeckFoundation_RemoveDeck, 0x79f674)
{
    uint64_t failed = 0;
    CompareHelper<bool(__cdecl *)(uint32_t, Coord, Coord, float, DeckRecord *, SnapState *)>(
        ctx, 0x79f674, &RemoveDeck, 1000, [&](Rng &rng, auto call, Parent &parent) {
            const Area area = AnyArea(rng);
            const uint32_t product = kFirstProduct + rng.Below(kDecks + 1);
            const bool answer = call(product, &area.from, &area.to, rng.Quarter(0, 20), parent.Get(), State());
            failed += !answer && product != kFirstProduct + kDecks;
            Log("answers %d", answer);
        });
    RequireSeen(ctx, {"a floor was taken", "a stage's floor was replaced", "a floor was shown", "wall built: yes",
                      "a fence was removed", "object may stand: yes", "corner may move: yes", "the corner below was set"});
    fuzz::RequireOccurred(ctx, "a wall could not be removed", failed, 20);
}

// ==== the steps of those ====

DIFF_TEST(DeckFoundation_SetDecks, 0x79f1f2)
{
    CompareHelper<void(__cdecl *)(const uint32_t *, DeckKind, Flag, Coord, Coord, DeckRecord *)>(
        ctx, 0x79f1f2, &SetDecks, 1000, [](Rng &rng, auto call, Parent &parent) {
            const Area area = AnyArea(rng);
            const uint32_t deckId = AnyDeck(rng);
            call(&deckId, area.kind, area.diagonal, &area.from, &area.to, parent.Get());
        });
}
DIFF_TEST(DeckFoundation_LayFloors, 0x79d658)
{
    CompareHelper<void(__cdecl *)(DeckKind, Flag, Coord, Coord, Flag, WorldName, DeckRecord *)>(
        ctx, 0x79d658, &LayFloors, 1000, [](Rng &rng, auto call, Parent &parent) {
            Area area = AnyArea(rng);
            const bool build = rng.Chance(40);
            if (!build && rng.Chance(50)) area.kind = DeckKind::Stage;
            // The stage's quarters are the ones that were just taken from it, as a rule all of the area.
            const Area taken = rng.Chance(70) ? area : AnyArea(rng);
            SetDecks(&kNoDeck, taken.kind, taken.diagonal, &taken.from, &taken.to, parent.Get());
            call(area.kind, area.diagonal, &area.from, &area.to, build, WorldName{"floor_oak"}, parent.Get());
        });
    RequireSeen(ctx, {"a floor was laid", "a floor was taken", "a stage's floor was replaced", "may lay: no", "may take: no"});
}
DIFF_TEST(DeckFoundation_HideFloors, 0x79e8ea)
{
    CompareHelper<void(__cdecl *)(Flag, Coord, Coord, Flag, cTSUserToolUndoable *)>(
        ctx, 0x79e8ea, &HideFloors, 1000, [](Rng &rng, auto call, Parent &parent) {
            const Area area = AnyArea(rng);
            call(area.diagonal, &area.from, &area.to, rng.Chance(50), parent.Get());
        });
    RequireSeen(ctx, {"a floor was shown", "a floor was hidden"});
}

// ==== walls ====

DIFF_TEST(DeckFoundation_RemoveWalls, 0x79ef36)
{
    CompareHelper<bool(__cdecl *)(DeckKind, Flag, Coord, Coord, Flag, cTSUserToolUndoable *, SnapState *)>(
        ctx, 0x79ef36, &RemoveWalls, 1000, [](Rng &rng, auto call, Parent &parent) {
            const Area area = AnyArea(rng);
            if (rng.Chance(30)) gLot.refusals = 30; // so that walls stay in enough of the trials
            Log("answers %d", call(area.kind, area.diagonal, &area.from, &area.to, rng.Chance(60), parent.Get(),
                                   rng.Chance(50) ? State() : nullptr));
        });
    RequireSeen(ctx, {"a fence was removed", "wall removed: yes", "wall removed: no"});
}
DIFF_TEST(DeckFoundation_BuildWalls, 0x79cdd2)
{
    CompareHelper<void(__cdecl *)(Flag, uint32_t, const WallList *, cTSUserToolUndoable *)>(
        ctx, 0x79cdd2, &BuildWalls, 1000, [](Rng &rng, auto call, Parent &parent) {
            WallList walls;
            for (uint32_t n = rng.Below(12); n; --n) {
                walls.push_back(!gLot.walls.empty() && rng.Chance(40)
                                    ? gLot.walls[rng.Below(uint32_t(gLot.walls.size()))]->segment
                                    : WallBeside(rng, 2 + int32_t(rng.Below(8)), 2 + int32_t(rng.Below(8)), int32_t(rng.Below(2))));
            }
            call(rng.Chance(60), AnyWallId(rng), &walls, parent.Get());
        });
    RequireSeen(ctx, {"wall built: yes", "wall built: no"});
}
DIFF_TEST(DeckFoundation_DeckKey, 0x79e4f9)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0x79e4f9);
    for (const uint32_t deckId : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 0x105u, kNoDeck}) {
        ++ctx.cases;
        if (original(deckId) != DeckKey(deckId)) ctx.Fail("deck %u", deckId);
    }
}
DIFF_TEST(DeckFoundation_IsDeckWall, 0x79e801)
{
    uint64_t yes = 0;
    CompareHelper<bool(__cdecl *)(const uint32_t *)>(ctx, 0x79e801, &IsDeckWall, 2, [&](Rng &rng, auto call, Parent &) {
        gLot.noCatalog = rng.Chance(10);
        const uint32_t wallId = AnyWallId(rng);
        const bool answer = call(&wallId);
        yes += answer;
        Log("answers %d", answer);
    });
    fuzz::RequireOccurred(ctx, "it is one", yes, 100);
}
DIFF_TEST(DeckFoundation_IsOutsideArea, 0x79edb6)
{
    uint64_t inside = 0;
    CompareHelper<bool(__cdecl *)(DeckKind, Flag, Coord, Coord, const WallSegment *, Flag)>(
        ctx, 0x79edb6, &IsOutsideArea, 2, [&](Rng &rng, auto call, Parent &) {
            const Area area = AnyArea(rng);
            for (int n = 0; n < 8; ++n) {
                const WallSegment wall = WallBeside(rng, area.from.x + int32_t(rng.Below(6)) - 1,
                                                    area.from.y + int32_t(rng.Below(6)) - 1,
                                                    area.from.level - int32_t(rng.Below(2)));
                const bool answer = call(area.kind, area.diagonal, &area.from, &area.to, &wall, rng.Chance(30));
                inside += !answer;
                Log("answers %d", answer);
            }
        });
    fuzz::RequireOccurred(ctx, "a wall is inside", inside, 500);
}
DIFF_TEST(DeckFoundation_IsInDiamond, 0x79e840)
{
    uint64_t inside = 0;
    CompareHelper<bool(__cdecl *)(Coord, Coord, const LayerVertex *)>(
        ctx, 0x79e840, &IsInDiamond, 2, [&](Rng &rng, auto call, Parent &) {
            // The tools give the corners in any order.
            const auto any = [&] { return TileCoord{int32_t(rng.Below(8)), int32_t(rng.Below(8)), 0}; };
            const TileCoord from = any(), to = any();
            for (int n = 0; n < 8; ++n) {
                const LayerVertex vertex{rng.Quarter(-1, 40), rng.Quarter(-1, 40), 0};
                const bool answer = call(&from, &to, &vertex);
                inside += answer;
                Log("answers %d", answer);
            }
        });
    fuzz::RequireOccurred(ctx, "a vertex is inside", inside, 500);
}

// ==== the objects that hold it up ====

DIFF_TEST(DeckFoundation_PlaceSupportsInArea, 0x79e381)
{
    CompareHelper<void(__cdecl *)(Flag, Coord, Coord, Flag, int32_t, uint32_t, uint32_t, uint32_t, cTSUserToolUndoable *)>(
        ctx, 0x79e381, &PlaceSupportsInArea, 1000, [](Rng &rng, auto call, Parent &parent) {
            const Area area = AnyArea(rng);
            call(area.diagonal, &area.from, &area.to, rng.Chance(70), int32_t(rng.Below(4)), rng.Next(),
                 1000 + rng.Below(100), rng.Chance(50) ? 0 : 2000 + rng.Below(100), parent.Get());
        });
    RequireSeen(ctx, {"object picked up: yes", "object may stand: yes"});
}
DIFF_TEST(DeckFoundation_PlaceSupportOnTile, 0x79daaa)
{
    CompareHelper<void(__cdecl *)(Flag, int32_t, uint32_t, uint32_t, uint32_t, Coord, cTSUserToolUndoable *)>(
        ctx, 0x79daaa, &PlaceSupportOnTile, 300, [](Rng &rng, auto call, Parent &parent) {
            const TileCoord tile{int32_t(rng.Below(8)), int32_t(rng.Below(8)), int32_t(rng.Below(4)) - 1};
            call(rng.Chance(80), int32_t(rng.Below(4)), rng.Next() | (rng.Chance(70) ? 1 : 0), 1000 + rng.Below(100),
                 rng.Chance(50) ? 0 : 2000 + rng.Below(100), &tile, parent.Get());
        });
    RequireSeen(ctx, {"object picked up: yes", "object may stand: yes"});
}
DIFF_TEST(DeckFoundation_PlaceSupportsAtWalls, 0x79db15)
{
    CompareHelper<void(__cdecl *)(const WallList *, cTSUserToolUndoable *)>(
        ctx, 0x79db15, &PlaceSupportsAtWalls, 700, [](Rng &rng, auto call, Parent &parent) {
            WallList walls;
            for (const auto &wall : gLot.walls) {
                if (rng.Chance(60)) continue;
                const WallSegment &segment = wall->segment;
                walls.push_back(rng.Chance(50) ? segment : WallSegment{segment.to, segment.from});
            }
            if (rng.Chance(30)) walls.push_back(WallBeside(rng, 2, 2, 0));
            call(&walls, parent.Get());
        });
    RequireSeen(ctx, {"object picked up: yes", "object may stand: yes"});
}
DIFF_TEST(DeckFoundation_PlaceSupportsAlong, 0x79dc51)
{
    CompareHelper<void(__cdecl *)(const WallSegment *, const uint32_t *, cTSUserToolUndoable *)>(
        ctx, 0x79dc51, &PlaceSupportsAlong, 700, [](Rng &rng, auto call, Parent &parent) {
            for (int n = 0; n < 6 && !gLot.walls.empty(); ++n) {
                WallSegment wall = gLot.walls[rng.Below(uint32_t(gLot.walls.size()))]->segment;
                if (rng.Chance(50)) wall = {wall.to, wall.from};
                worldmath::TileQuadrant tile;
                worldrect::SegmentToQuadrants(&tile, &wall.from.x);
                const uint32_t here = DeckAt({tile.x, tile.y, tile.level, int8_t(tile.quadrant), {}});
                const uint32_t deckId = here != kNoDeck && rng.Chance(90) ? here : 1 + rng.Below(kDecks);
                call(&wall, &deckId, parent.Get());
            }
        });
    RequireSeen(ctx, {"object picked up: yes", "object may stand: yes"});
}
DIFF_TEST(DeckFoundation_SupportGuid, 0x79f337)
{
    CompareHelper<uint32_t(__cdecl *)(cITSProductDeckFoundation *, int32_t)>(
        ctx, 0x79f337, &SupportGuid, 100, [](Rng &rng, auto call, Parent &) {
            auto *const product = reinterpret_cast<cITSProductDeckFoundation *>(&gLot.decks[rng.Below(kDecks)]);
            Log("answers %u", call(product, int32_t(rng.Below(5)) - 2));
        });
}
DIFF_TEST(DeckFoundation_PlaceSupport, 0x79ee92)
{
    CompareHelper<void(__cdecl *)(const LayerVertex *, uint32_t, cTSUserToolUndoable *)>(
        ctx, 0x79ee92, &PlaceSupport, 300, [](Rng &rng, auto call, Parent &parent) {
            const LayerVertex position{rng.Quarter(0, 40), rng.Quarter(0, 40), int32_t(rng.Below(4)) - 1};
            call(&position, rng.Below(100), parent.Get());
        });
    RequireSeen(ctx, {"object made: yes", "object made: no", "object may stand: yes", "object may stand: no"});
}
DIFF_TEST(DeckFoundation_RemoveSupport, 0x79e507)
{
    CompareHelper<void(__cdecl *)(const LayerVertex *, cTSUserToolUndoable *)>(
        ctx, 0x79e507, &RemoveSupport, 100, [](Rng &rng, auto call, Parent &parent) {
            const LayerVertex position{rng.Quarter(0, 40), rng.Quarter(0, 40), int32_t(rng.Below(4)) - 1};
            call(&position, parent.Get());
        });
    RequireSeen(ctx, {"object picked up: yes", "object picked up: no"});
}

// ==== the ground ====

DIFF_TEST(DeckFoundation_LevelGround, 0x79ea72)
{
    CompareHelper<void(__cdecl *)(DeckKind, Flag, Coord, Coord, Flag, float, cTSUserToolUndoable *)>(
        ctx, 0x79ea72, &LevelGround, 1000, [](Rng &rng, auto call, Parent &parent) {
            const Area area = AnyArea(rng);
            call(area.kind, area.diagonal, &area.from, &area.to, rng.Chance(50), rng.Quarter(-2, 40), parent.Get());
        });
    RequireSeen(ctx, {"corner may move: yes", "corner may move: no", "the corner below was set"});
}
DIFF_TEST(DeckFoundation_LevelCorner, 0x79f35e)
{
    CompareHelper<void(__cdecl *)(const WorldTile *, DeckKind, Flag, float, ElevationRecord *)>(
        ctx, 0x79f35e, &LevelCorner, 500, [](Rng &rng, auto call, Parent &) {
            const Area area = AnyArea(rng);
            for (int n = 0; n < 4; ++n) {
                const WorldTile corner{gLot.minX + int32_t(rng.Below(13)) - 1, gLot.minY + int32_t(rng.Below(13)) - 1,
                                       area.from.level + int32_t(rng.Below(3)), 0, {}};
                const bool build = rng.Chance(50);
                // Now and then where it is already.
                const float elevation = rng.Chance(30) ? ElevationAt(corner) : rng.Quarter(-2, 40);
                call(&corner, area.kind, build, elevation, NewFake());
            }
        });
    RequireSeen(ctx, {"corner may move: yes", "corner may move: no", "the corner below was set"});
}
DIFF_TEST(DeckFoundation_MoveCorner, 0x79d9eb)
{
    CompareHelper<void(__cdecl *)(const WorldTile *, float, DeckKind, ElevationRecord *)>(
        ctx, 0x79d9eb, &MoveCorner, 500, [](Rng &rng, auto call, Parent &) {
            const WorldTile corner{int32_t(rng.Below(12)), int32_t(rng.Below(12)), W().minLevel + int32_t(rng.Below(3)), 0, {}};
            const DeckKind kind = AnyArea(rng).kind;
            call(&corner, ElevationAt(corner) + rng.Quarter(-3, 24), kind, NewFake());
        });
    RequireSeen(ctx, {"the corner below was set"});
}
DIFF_TEST(DeckFoundation_IsNearDeckBelow, 0x79e6e7)
{
    uint64_t found = 0;
    CompareHelper<bool(__cdecl *)(const WorldTile *)>(
        ctx, 0x79e6e7, &IsNearDeckBelow, 2, [&](Rng &rng, auto call, Parent &) {
            // One quarter of a deck, or none, about the corner.
            for (auto &column : gLot.deck) std::memset(column, 0xff, sizeof(column));
            const WorldTile corner{int32_t(rng.Below(8)) + 2, int32_t(rng.Below(8)) + 2, int32_t(rng.Below(3)), 0, {}};
            gLot.deck[corner.x + int(rng.Below(5)) - 2][corner.y + int(rng.Below(5)) - 2]
                     [corner.level - int(rng.Below(3) != 0) - kLowest][rng.Below(4)] = 2;
            const bool answer = call(&corner);
            found += answer;
            Log("answers %d", answer);
        });
    fuzz::RequireOccurred(ctx, "a deck is near", found, 100);
}
DIFF_TEST(DeckFoundation_AdjustCorner, 0x6b83c8)
{
    CompareHelper<void(__thiscall *)(ElevationRecord *, const WorldTile *, float, int32_t)>(
        ctx, 0x6b83c8, &AdjustCorner, 300, [](Rng &rng, auto call, Parent &) {
            const WorldTile corner{int32_t(rng.Below(12)), int32_t(rng.Below(12)), int32_t(rng.Below(3)) - 1, 0, {}};
            const float elevation = rng.Chance(30) ? ElevationAt(corner) : rng.Quarter(-3, 24);
            call(NewFake(), &corner, elevation, int32_t(rng.Below(50)));
        });
    RequireSeen(ctx, {"the corner below was set"});
}
