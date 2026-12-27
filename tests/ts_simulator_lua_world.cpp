// Differential tests for the library nWorld of the simulator's scripts (src/ts/SimulatorLuaWorld.cpp). How the two sides run and what the
// objects answer: ts_simulator_lua_library.h. The world is a fake here; the questions of nTSWorld's helpers, which have tests of their
// own, are stand-ins on both sides that log what they are asked and answer by it.
//
// Narrowings (each is also in the rows' notes, db/status/cTSSimulatorLuaCommands.jsonl):
// - 0x5674b0 (GetRoomOnSideOfWall): what it answers without such a wall is not compared, only that it answers one number: the original
//   reads a word of its stack that nothing has written (0x567609; DEVIATION(init));
// - 0x56c5f0 (MoveObjectToWallLocation): not run for a section without an edge, which the original does not check for (0x56c717;
//   DEVIATION(ub-fix)): only ours is.
//
// Functions under test:
// - the lot: GetMinX 0x5646a0, GetMaxX 0x564310, GetMinY 0x564720, GetMaxY 0x564390, GetLotSizeX 0x563d40, GetLotSizeY 0x563dc0,
//   GetMinTileX 0x5645a0, GetMinTileY 0x564620, GetMaxTileX 0x564210, GetMaxTileY 0x564290, GetNumTilesX 0x565870,
//   GetNumTilesY 0x5658f0, GetMinLevel 0x564520, GetMaxLevel 0x564190, GetNumLevels 0x565590, SetLotImposterDirty 0x570b20
// - a point: IsOnLot 0x56b8c0, HasSolidFloor 0x569f90, HasSolidGround 0x56a0b0, HasRoof 0x569e90, IsOutsideForWeather 0x56b990,
//   IsLocked 0x56b690, HasDriveway 0x569e10, HasStage 0x56a1d0, HasStageAny 0x56a260, IsLoadBearing 0x56b5a0,
//   GetRoomAtLocation 0x5673c0, GetLoadBearingRoomAtLocation 0x563650, IsPoolOnTile 0x56ba70, IsWaterOnTile 0x56be30,
//   IsWaterOnEntireTile 0x56bdb0, IsDeckOnTile 0x56b3a0, IsBeachLocation 0x563200, GetSnowAccumulationLevelOnTile 0x567c90,
//   GetTerrainElevationForXY 0x568bf0, GetWaterElevationForXY 0x569aa0
// - objects: GetObjectTile 0x566230, GetObjectTiles 0x5662f0, GetObjectLocation 0x566030, GetObjectsOnTile 0x5666e0,
//   GetTerrainElevationForObject 0x568af0, GetWaterElevationForObject 0x5699a0, MoveObjectToLocation 0x56c480,
//   CanMoveObjectToLocation 0x55f270, MoveObjectToWallLocation 0x56c5f0, FindLocationForObject 0x560c60
// - walls: IsWallBetweenPoints 0x569840, IsLoadWallBetweenPoints 0x563740, GetNumWallSections 0x565970, GetRoomOnSideOfWall 0x5674b0,
//   GetTileOnSideOfWall 0x568cb0, GetOrientationAwayFromWallSide 0x5668d0
//
// fakes: cIWorldDB, cIWorldRoof, cIWorldOutsideSupport, cIPartitionManager, cIWallGraph, cIWallSection, cIWallEdge, cIWallVertex
#include "ts_simulator_lua_library.h"

#include "rz/StaticGetters2.h"
#include "world/ObjectPlacement.h"
#include "world/ObjectPlacementChecks.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldStructureQueries.h"

#include <array>
#include <bit>

namespace {

using namespace lualibrary;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using worldmath::TileQuadrant;

struct Vertex : FakeObject {
    Vertex() : FakeObject(nullptr)
    {
        static const SlotTable<10> slots{On(5, [](Vertex *self) { return self->position; })};
        table = slots.slots;
    }
    float position[3] = {}; // the last is a whole number's bits
};

// A section of the wall graph and its only edge.
struct Wall : FakeObject {
    Wall(float x0, float y0, float x1, float y1, int32_t level) : FakeObject(nullptr), edge(nullptr)
    {
        static const SlotTable<8> section{On(2, [](Wall *self, uint32_t index) { return Log("edge %u", index), self->hasEdge ? &self->edge : nullptr; })};
        static const SlotTable<40> edges{On(35, [](Edge *self) { return &self->ends[0]; }), On(36, [](Edge *self) { return &self->ends[1]; })};
        table = section.slots;
        edge.table = edges.slots;
        const float positions[2][2] = {{x0, y0}, {x1, y1}};
        for (int i = 0; i < 2; ++i) {
            std::copy_n(positions[i], 2, edge.ends[i].position);
            edge.ends[i].position[2] = std::bit_cast<float>(level);
        }
    }
    struct Edge : FakeObject {
        using FakeObject::FakeObject;
        Vertex ends[2];
    };
    Edge edge;
    bool hasEdge = true;
};

// The world of the lot: a number of its own for each question, and what the test puts there.
class Lot {
public:
    explicit Lot(difftest::Context &ctx) : mCell(ctx, 0x10cc45c, &mWorld)
    {
        static const SlotTable<110> world{
            On(24, [](View *self, int32_t id, nTSWorld::WorldCellList *cells) {
                Log("cells of %d, %u there", id, unsigned(cells->size()));
                for (const nTSWorld::WorldCell &cell : self->lot.cells) cells->push_back(cell);
                return Junk8(!self->lot.cells.empty());
            }),
            On(36, [](View *self) { return self->lot.hasRoofs ? &self->lot.mRoofs : nullptr; }), On(39, [](View *self) { return &self->lot.mPartitions; }),
            On(57, [](View *, const WorldTile *tile) { return LogTile("locked", tile), Junk8(tile->x == 3); }),
            On(63, [](View *, int32_t x, int32_t y) { return x * 0.5f - y * 0.1f; }), On(64, [](View *, int32_t x, int32_t y) { return x * 100.0f + y * 0.1f; }),
            On(65, [](View *self, const WorldTile *tile) { return LogTile("objects", tile), int32_t(self->lot.objects.size()); }),
            On(67, [](View *self, int32_t index, const WorldTile *tile, uint32_t footprints) {
                LogTile("object", tile);
                Log("%d, footprints %u", index, footprints & 0xff); // 0xd13c20's byte
                return self->lot.objects.at(index);
            }),
            On(69, [](View *, const WorldPoint *point) { return LogPoint("on the lot", point), Junk8(point->x > 0); }),
            On(71, [](View *, const WorldTile *tile) { return LogTile("inside", tile), Junk8(tile->x >= 0); }), On(75, [](View *) { return 0.1f; }),
            On(76, [](View *) { return -0.2f; }), On(77, [](View *) { return 60.3f; }), On(78, [](View *) { return 50.4f; }), On(79, [](View *) { return 60.5f; }),
            On(80, [](View *) { return 50.6f; }), On(81, [](View *) { return -1; }), On(82, [](View *) { return 2; }), On(83, [](View *) { return 59; }),
            On(84, [](View *) { return 49; }), On(85, [](View *) { return 61; }), On(86, [](View *) { return 48; }), On(88, [](View *) { return -2; }),
            On(89, [](View *) { return 3; }), On(90, [](View *self) { return self->lot.levels; }), On(100, [](View *self) { return self->lot.hasSupport ? &self->lot.mSupport : nullptr; })};
        static const SlotTable<40> roofs{On(31, [](View *self, const WorldPoint *point, uint32_t includeEaves) {
            LogPoint("roof", point);
            Log("eaves %u", includeEaves & 0xff); // (a byte: 0x80e9c0)
            return Junk8(point->level == self->lot.roofLevel);
        })};
        static const SlotTable<20> support{On(9, [](View *, const WorldPoint *point) { return LogPoint("outside", point), Junk8(point->y > 5); }),
                                           On(15, [](View *, const WorldPoint *point) { return LogPoint("snow", point), int32_t(point->x) - 4; })};
        static const SlotTable<90> partitions{
            On(40, [](View *self, int32_t kind) { return Log("walls of kind %d", kind), self->lot.hasWalls ? &self->lot.mWalls : nullptr; }),
            On(80, [](View *self, const WorldPoint *position, int32_t kind, uint32_t exact) {
                LogPoint("room", position);
                Log("kind %d, exact %u", kind, exact & 0xff); // (a byte: 0x818640)
                return Junk16(self->lot.room);
            })};
        static const SlotTable<24> graph{
            On(11, [](View *self, uint32_t index) { return Log("section %u", index), self->lot.walls.at(index).get(); }), On(15, [](View *self) { return self->lot.walls.size(); }),
            On(19, [](View *, const WorldPoint *a, const WorldPoint *b, void *segment, void *hit, void *normal) {
                LogPoint("wall from", a);
                LogPoint("to", b);
                Log("%d %d %d", segment != nullptr, hit != nullptr, normal != nullptr);
                return Junk8(a->x < b->x);
            })};
        mWorld.table = world.slots;
        mRoofs.table = roofs.slots;
        mSupport.table = support.slots;
        mPartitions.table = partitions.slots;
        mWalls.table = graph.slots;
    }
    Wall &AddWall(float x0, float y0, float x1, float y1, int32_t level = 0) { return *walls.emplace_back(std::make_unique<Wall>(x0, y0, x1, y1, level)); }

    std::vector<nTSWorld::WorldCell> cells; // those of the object asked for
    std::vector<int32_t> objects;           // those on the tile asked about
    std::vector<std::unique_ptr<Wall>> walls;
    int16_t room = 0;
    int32_t levels = 4, roofLevel = 99;
    bool hasRoofs = true, hasSupport = true, hasWalls = true;

    // (a tile's quarters are not logged: the functions leave them unset for the questions that do not read them, as 0x56b690 does)
    static void LogTile(const char *what, const WorldTile *tile) { Log("%s? tile %d %d %d", what, tile->x, tile->y, tile->level); }
    static void LogPoint(const char *what, const WorldPoint *point) { Log("%s? %.9g %.9g %d", what, point->x, point->y, point->level); }

private:
    struct View : FakeObject {
        explicit View(Lot &lot) : FakeObject(nullptr), lot(lot) {}
        Lot &lot;
    };
    View mWorld{*this}, mRoofs{*this}, mSupport{*this}, mPartitions{*this}, mWalls{*this};
    Cell mCell;
};

// ---- the stand-ins ----

bool AskPoint(const char *what, const WorldPoint *point)
{
    Lot::LogPoint(what, point);
    return int32_t(point->x) % 2 == 1;
}
bool AskTile(const char *what, const WorldTile *tile)
{
    Lot::LogTile(what, tile);
    return tile->x % 2 == 1;
}
bool AskQuadrant(const char *what, const TileQuadrant *quadrant)
{
    Log("%s? %d %d %d, %u", what, quadrant->x, quadrant->y, quadrant->level, quadrant->quadrant);
    return quadrant->x % 2 == 1;
}

bool __cdecl StandFloor(const WorldPoint *point, uint32_t structure, uint32_t skipVisibility, uint32_t allowPool)
{
    Log("%u %u %u", structure & 0xff, skipVisibility & 0xff, allowPool & 0xff); // bytes (0x7e06e0)
    return AskPoint("floor", point);
}
bool __cdecl StandSupported(const WorldPoint *point, uint32_t structureNear, uint32_t skipFloor, uint32_t ignorePools)
{
    Log("%u %u %u", structureNear & 0xff, skipFloor & 0xff, ignorePools & 0xff); // bytes (0x7e0800)
    return AskPoint("supported", point);
}
bool __cdecl StandDriveway(const WorldTile *tile) { return AskTile("driveway", tile); }
bool __cdecl StandStage(const TileQuadrant *quadrant) { return AskQuadrant("stage", quadrant); }
bool __cdecl StandAnyStage(const TileQuadrant *quadrant) { return AskQuadrant("any stage", quadrant); }
bool __cdecl StandPool(const WorldPoint *point) { return AskPoint("pool", point); }
bool __cdecl StandAnyCorner(const WorldTile *tile) { return AskTile("any corner", tile); }
bool __cdecl StandAllCorners(const int32_t *tile)
{
    Log("all corners? tile %d %d %d", tile[0], tile[1], tile[2]);
    return tile[0] % 2 == 1;
}
bool __cdecl StandDeck(const WorldTile *tile) { return AskTile("deck", tile); }
bool __cdecl StandRoadZone(const WorldPoint *point, uint32_t flags)
{
    Log("zones %x", flags);
    return AskPoint("beach", point);
}
uint16_t __cdecl StandRoom(const float *segment, int32_t kind)
{
    Log("room behind %g %g %d, %g %g %d, kind %d", segment[0], segment[1], std::bit_cast<int32_t>(segment[2]), segment[3], segment[4],
        std::bit_cast<int32_t>(segment[5]), kind);
    return uint16_t(segment[0] < segment[3] ? -7 : 12);
}
bool gMayStand;
bool StandValidate(FakeObject *object, const WorldPoint *point, const int32_t *facing, float size, float size2, uint32_t word, void *state)
{
    Lot::LogPoint("may stand", point);
    Log("%d, facing %d, %g %g %u %d", static_cast<Thing *>(object)->id, *facing, size, size2, word, state != nullptr);
    return gMayStand;
}

struct Questions {
    shape::StandIn floor{0x7e06e0u, &worldheights::HasFloorOrStructureAt, &StandFloor};
    shape::StandIn supported{0x7e0800u, &worldstructure::IsPositionSupported, &StandSupported};
    shape::StandIn driveway{0x7dfad0u, &worldobjects::TileHasKind68Object, &StandDriveway};
    shape::StandIn stage{0x7e0920u, &worldheights::IsDeckFoundationKind4Tile, &StandStage};
    shape::StandIn anyStage{0x7df850u, &worldlot::AnyQuadrantIsDeckFoundationKind4, &StandAnyStage};
    shape::StandIn pool{0x7e1da0u, &ObjectPlacement::IsDeckFoundationInsideCurvedPool, &StandPool};
    shape::StandIn anyCorner{0x7e2400u, &worldheights::AnyCornerAboveGround, &StandAnyCorner};
    shape::StandIn allCorners{0x7e1330u, &ObjectPlacement::AllCornersAboveGround, &StandAllCorners};
    shape::StandIn deck{0x7e5600u, &worldheights::TileHasStructure, &StandDeck};
    shape::StandIn roadZone{0x7e1420u, &worldheights::IsPointInLotRoadZone, &StandRoadZone};
    shape::StandIn room{0x7f2340u, &worldstructure::RoomBehindWall, &StandRoom};
    shape::StandIn validate{0x7e8c60u, &ObjectPlacement::Validate, &StandValidate};
};

// ---- the tests ----

DIFF_TEST(SimulatorLua_LotBounds, 0x5646a0)
{
    World world(ctx);
    Compare(world, "bounds", [&](World &) {
        Globals globals(ctx);
        Lot lot(ctx);
        Scripts scripts(globals);
        scripts.Run("log(nWorld.GetMinX(), nWorld.GetMinY(), nWorld.GetMaxX(), nWorld.GetMaxY(), nWorld.GetLotSizeX(), nWorld.GetLotSizeY())");
        scripts.Run("log(nWorld.GetMinTileX(), nWorld.GetMinTileY(), nWorld.GetMaxTileX(), nWorld.GetMaxTileY(), nWorld.GetNumTilesX(), nWorld.GetNumTilesY())");
        scripts.Run("log(nWorld.GetMinLevel(), nWorld.GetMaxLevel(), nWorld.GetNumLevels())");
    });
}

DIFF_TEST(SimulatorLua_LotPoints, 0x56b8c0)
{
    World world(ctx);
    const Questions questions;
    Compare(world, "points", [&](World &) {
        Globals globals(ctx);
        Lot lot(ctx);
        Scripts scripts(globals);
        for (const char *const name : {"IsOnLot", "HasSolidFloor", "HasSolidGround", "IsOutsideForWeather", "IsLocked", "HasDriveway", "HasStage", "HasStageAny",
                                       "HasRoof", "IsPoolOnTile", "IsWaterOnTile", "IsWaterOnEntireTile", "IsDeckOnTile", "GetSnowAccumulationLevelOnTile",
                                       "GetTerrainElevationForXY", "GetWaterElevationForXY"}) {
            const std::string call = std::string("log(nWorld.") + name;
            for (const char *const arguments : {"(3.7, 5.2, 1))", "(4.3, 4.9, -1))", "(-1.5, 20.1, 2.9))"}) scripts.Run((call + arguments).c_str());
        }
        lot.hasSupport = false;
        scripts.Run("log(nWorld.IsOutsideForWeather(3, 6, 0), nWorld.GetSnowAccumulationLevelOnTile(3, 6))");
        scripts.Run("log(nWorld.IsBeachLocation(3.5, 4.5, 6), nWorld.IsBeachLocation(4.5, 3.5, 2.9))");
        const Cell noWorld(ctx, 0x10cc45c, nullptr);
        scripts.Run("log(nWorld.IsOutsideForWeather(3, 6, 0), nWorld.GetSnowAccumulationLevelOnTile(3, 6))");
    });
    Compare(world, "roofs", [&](World &) {
        Globals globals(ctx);
        Lot lot(ctx);
        Scripts scripts(globals);
        for (const int32_t level : {0, 1, 3}) {
            lot.roofLevel = level;
            scripts.Run("log(nWorld.HasRoof(3.5, 4.5))");
        }
        lot.levels = 0;
        scripts.Run("log(nWorld.HasRoof(3.5, 4.5))");
        lot.levels = 1;
        lot.hasRoofs = false;
        scripts.Run("log(nWorld.HasRoof(3.5, 4.5))");
    });
    Compare(world, "rooms", [&](World &) {
        Globals globals(ctx);
        Lot lot(ctx);
        Scripts scripts(globals);
        for (const int32_t room : {-3, 0, 1, 12}) {
            lot.room = int16_t(room);
            scripts.Run("log(nWorld.IsLoadBearing(3.7, 5.2, 1), nWorld.GetRoomAtLocation(3.7, 5.2, 1), nWorld.GetLoadBearingRoomAtLocation(-3, 5, 2))");
        }
    });
}

// Both sides' getter of the toolbar is sent to this for a game that has none.
void *NoToolbar() { return nullptr; }

DIFF_TEST(SimulatorLua_LotImposter, 0x570b20)
{
    World world(ctx);
    Compare(world, "imposter", [&](World &) {
        Globals globals(ctx);
        MessageServer server(ctx);
        Scripts scripts(globals);
        FakeObject toolbar(nullptr);
        for (const bool answer : {true, false}) {
            server.answer = answer; // which is not looked at
            const Cell cell(ctx, 0x10cc28c, &toolbar);
            scripts.Run("log(nWorld.SetLotImposterDirty())");
        }
    });
    shape::StandIn toolbar{0x20de51u, &GetCachedSingletonB, &NoToolbar};
    Compare(world, "no toolbar", [&](World &) {
        Globals globals(ctx);
        MessageServer server(ctx);
        Scripts scripts(globals);
        scripts.Run("log(nWorld.SetLotImposterDirty())");
    });
}

DIFF_TEST(SimulatorLua_ObjectPlaces, 0x566230)
{
    World world(ctx);
    Compare(world, "places", [&](World &) {
        Globals globals(ctx);
        Lot lot(ctx);
        Thing &object = globals.AddThing(30);
        object.position[0] = 0x00058000, object.position[1] = -0x00024000; // 5.5, -2.25
        object.level = 3;
        object.tile[0] = 7, object.tile[1] = 0xfe, object.tile[2] = 2;
        globals.AddThing(-31).level = -2;
        Scripts scripts(globals);
        scripts.Run("log(nWorld.GetObjectTile(30)) log(nWorld.GetObjectTile(-31))");
        scripts.Run("log(nWorld.GetObjectLocation(30)) log(nWorld.GetObjectLocation(-31))");
        scripts.Run("log(nWorld.GetTerrainElevationForObject(30), nWorld.GetWaterElevationForObject(30))");
        for (const char *const name : {"GetObjectTile", "GetObjectTiles", "GetObjectLocation", "GetTerrainElevationForObject", "GetWaterElevationForObject"})
            scripts.Run((std::string("nWorld.") + name + "(32)").c_str()); // there is none
    });
    Compare(world, "tiles", [&](World &) {
        Globals globals(ctx);
        Lot lot(ctx);
        Thing &object = globals.AddThing(30), &second = globals.AddThing(31), &third = globals.AddThing(32);
        int32_t at = 1;
        for (Thing *const thing : {&object, &second, &third}) {
            for (uint8_t &byte : thing->tile) byte = uint8_t(at++);
        }
        third.tile[1] = 0xff;
        Part parts[3];
        for (Part &part : parts) part.lead = &parts[1];
        parts[0].object = &object, parts[1].object = &second, parts[2].object = &third;
        parts[1].next = &parts[0], parts[0].next = &parts[2];
        Scripts scripts(globals);
        scripts.Run("show(nWorld.GetObjectTiles(30))"); // one tile
        object.part = &parts[0];
        scripts.Run("show(nWorld.GetObjectTiles(30))"); // not said to have parts
        object.forwards = true;
        scripts.Run("show(nWorld.GetObjectTiles(30))"); // three
        for (Part &part : parts) part.lead = &part;
        scripts.Run("show(nWorld.GetObjectTiles(30))"); // from itself on
        parts[0].lead = nullptr;
        scripts.Run("log(nWorld.GetObjectTiles(30)[1])"); // no part leads: none
        object.part = nullptr;
        scripts.Run("show(nWorld.GetObjectTiles(30))");
        object.knowsTiles = true;
        scripts.Run("nWorld.GetObjectTiles(30)"); // the world does not know them
        lot.cells = {{4, 5, 6}, {-7, 8, -9}};
        scripts.Run("show(nWorld.GetObjectTiles(30))");
        for (const Part &part : parts) part.LogCount("part");
    });
    Compare(world, "objects on a tile", [&](World &) {
        Globals globals(ctx);
        Lot lot(ctx);
        lot.objects = {30, -31, 99, 32, 33, 34, 35, 36};
        for (const int32_t id : {30, -31, 32, 33, 34, 35, 36}) globals.AddThing(id).attributes[0x38] = 0xfa; // (all but the two bits)
        globals.AddThing(32).flags = 0x10000;
        globals.AddThing(33).flags = 0x20000;
        globals.AddThing(34).attributes[0x38] = 1;
        globals.AddThing(35).attributes[0x38] = 4;
        Scripts scripts(globals);
        scripts.Run("show(nWorld.GetObjectsOnTile(5, 6, 1))");
        scripts.Run("show(nWorld.GetObjectsOnTile(-5, 6, 1, true)) show(nWorld.GetObjectsOnTile(5, 6, 1, false))");
        scripts.Run("show(nWorld.GetObjectsOnTile(5, 6, 1, 1)) show(nWorld.GetObjectsOnTile(5, 6, 1, true, 1))"); // not said by a truth value
        lot.objects.clear();
        scripts.Run("show(nWorld.GetObjectsOnTile(5, 6, 1))");
    });
}

DIFF_TEST(SimulatorLua_MoveObject, 0x56c480)
{
    World world(ctx);
    const Questions questions;
    Compare(world, "move", [&](World &) {
        Globals globals(ctx);
        globals.AddThing(30).facing = 5;
        Scripts scripts(globals);
        for (const bool may : {true, false}) {
            gMayStand = may;
            for (const char *const name : {"MoveObjectToLocation", "CanMoveObjectToLocation"}) {
                const std::string call = std::string("log(nWorld.") + name + "(30, 3.7, -5.2, 1";
                for (const char *const rest : {"))", ", 0))", ", 3))", ", '3'))", ", 7, 1))"}) scripts.Run((call + rest).c_str());
            }
        }
        scripts.Run("nWorld.MoveObjectToLocation(31, 3, 4, 1)"); // there is none
        scripts.Run("nWorld.CanMoveObjectToLocation(31, 3, 4, 1)");
    });
    Compare(world, "find a place", [&](World &) {
        Globals globals(ctx);
        Thing &object = globals.AddThing(30), &target = globals.AddThing(-31);
        target.position[0] = 0x58000, target.position[1] = -0x24000;
        target.level = -2;
        target.facing = 0x12345;
        object.found[0] = 3.5f, object.found[1] = 4.25f, object.foundLevel = 2;
        Scripts scripts(globals);
        const char *const find = "log(nWorld.FindLocationForObject(30, -31))";
        gMayStand = true;
        for (const int32_t facing : {4, 5}) {
            object.foundFacing = facing;
            for (const int32_t step : {-1, 1, 2}) {
                object.attributes[0x17] = int16_t(step);
                scripts.Run(find);
            }
            object.attributes[0x17] = 0;
            object.forwards = true;
            scripts.Run(find);
            object.forwards = false;
        }
        gMayStand = false;
        scripts.Run(find);
        gMayStand = true;
        object.route = false;
        scripts.Run(find);
        scripts.Run("nWorld.FindLocationForObject(32, 33)"); // there is neither
        scripts.Run("nWorld.FindLocationForObject(30, 33)");
    });
}

DIFF_TEST(SimulatorLua_Walls, 0x5674b0)
{
    World world(ctx);
    const Questions questions;
    Compare(world, "walls", [&](World &) {
        Globals globals(ctx);
        globals.AddThing(30).facing = 5;
        Lot lot(ctx);
        Scripts scripts(globals);
        scripts.Run("log(nWorld.GetNumWallSections())");
        int32_t wall = 0;
        for (const auto &[dx, dy] : {std::array{1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}, {-1.0f, 1.0f}, {-1.0f, 0.0f}, {-1.0f, -1.0f}, {0.0f, -1.0f}, {1.0f, -1.0f}, {0.0f, 0.0f}})
            lot.AddWall(5.0f, 7.0f, 5.0f + dx, 7.0f + dy, wall++ % 3);
        lot.AddWall(5.0f, 7.0f, 6.0f, 7.0f).hasEdge = false;
        scripts.Run("log(nWorld.GetNumWallSections())");
        gMayStand = true;
        scripts.Run("for wall = 0, 7 do for side = 0, 1 do show(nWorld.GetTileOnSideOfWall(wall, side)) end end");
        scripts.Run("for wall = 0, 8 do for side = 0, 1 do show(nWorld.GetOrientationAwayFromWallSide(wall, side)) end end");
        scripts.Run("for wall = 0, 8 do for side = 0, 1 do log(nWorld.GetRoomOnSideOfWall(wall, side)) end end log(nWorld.GetRoomOnSideOfWall(0, 2))");
        scripts.Run("for wall = 9, 11 do show(nWorld.GetTileOnSideOfWall(wall, 0)) show(nWorld.GetOrientationAwayFromWallSide(wall, 0)) end");
        scripts.Run("for wall = 9, 11 do log(type(nWorld.GetRoomOnSideOfWall(wall, 0))) end");
        for (const bool may : {true, false}) {
            gMayStand = may;
            scripts.Run("log(nWorld.MoveObjectToWallLocation(30, 0, 0), nWorld.MoveObjectToWallLocation(30, 0, 1), nWorld.MoveObjectToWallLocation(30, 1, 2))");
            scripts.Run("log(nWorld.MoveObjectToWallLocation(30, 0, 0, 2, 3), nWorld.MoveObjectToWallLocation(30, 0, 0, 2, '3'))");
            scripts.Run("log(nWorld.MoveObjectToWallLocation(30, 0, 0, 2), nWorld.MoveObjectToWallLocation(30, 0, 0, 1, 2, 3))");
        }
        gMayStand = true;
        scripts.Run("log(nWorld.MoveObjectToWallLocation(30, 10, 0), nWorld.MoveObjectToWallLocation(30, 11, 0))"); // there is no such wall
        scripts.Run("nWorld.MoveObjectToWallLocation(31, 0, 0)");                                                 // nor such an object
    });
    Compare(world, "between points", [&](World &) {
        Globals globals(ctx);
        Lot lot(ctx);
        Scripts scripts(globals);
        for (const bool walls : {true, false}) {
            lot.hasWalls = walls;
            scripts.Run("log(nWorld.IsWallBetweenPoints(1.1, 2.2, 1.9, 4.4, 5.5, -2.9), nWorld.IsLoadWallBetweenPoints(1.1, 2.2, 1.9, 4.4, 5.5, 2.9))");
            scripts.Run("log(nWorld.IsWallBetweenPoints(5, 2, 1, 4, 5, 1), nWorld.IsLoadWallBetweenPoints(5, 2, 1, 4, 5, 1))");
        }
    });
}

// What the original answers from its stack, or crashes on; ours alone.
DIFF_TEST(SimulatorLua_OursAlone, 0x56c5f0)
{
    World world(ctx);
    const Questions questions;
    world.Begin(Side::Ours);
    ++ctx.cases;
    Globals globals(ctx);
    globals.AddThing(30);
    Lot lot(ctx);
    lot.AddWall(5.0f, 7.0f, 6.0f, 7.0f).hasEdge = false;
    gMayStand = true;
    Scripts scripts(globals);
    // (a whole line: the script itself is logged too)
    const auto expect = [&](const char *script, const std::string &line) {
        const size_t before = gLog.size();
        scripts.Run(script);
        if (std::count(gLog.begin() + before, gLog.end(), line) != 1) ctx.Fail("%s: not '%s'; the last line is '%s'", script, line.c_str(), gLog.back().c_str());
    };
    expect("log(nWorld.MoveObjectToWallLocation(30, 0, 0) == false)", "log [true]");
    expect("log(nWorld.GetRoomOnSideOfWall(0, 0) == 0, nWorld.GetRoomOnSideOfWall(5, 0) == 0)", "log [true, true]");
}

} // namespace
