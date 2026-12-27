// Differential tests for flights of modular stairs (src/world/StairsPlacement.h).
//
// The functions call each other for real on each side. What the undo records would do to the world is stood in: logged, and
// for a corner's height done, so that ground asked for after a change is the new one. The world: tests/user_tool_ground_fx.h
// with ground that is interpolated from the corners.
//
// Compared: the answer and the out arguments, what the records are told in its order, the reports filed, the reference to
// the catalogue's product.
//
// Narrowings (docs/verification.md):
// 0x795875 narrowed: the catalogue knows the stairs, 0x7958be reads the product unchecked. Lengths are on a grid of
//   1/16 tiles: 0x795c15 rounds up by adding 1.5 * 2^23, which differs from ceil only within a float's last place below 1.
// 0x795539 narrowed: with `apply` there is a record of heights, 0x79582e calls on it unchecked; the purposes are the four
//   there are, 0x7955d6 uses a count that was never set for others.
// 0x79511f narrowed: the facing is 0 to 7, 0x7951af indexes the four corners with half of it unchecked.
#include "fuzz_helpers.h"
#include "user_tool_ground_fx.h"

#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "ts/cTSUserToolUndoableModularStairs.h"
#include "world/FloorElevationRules.h"
#include "world/StairsPlacement.h"
#include "world/WorldLotQueries.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>

using namespace groundfx;
using nTSWorld::WorldPoint;
using ObjectPlacement::SnapState;
using stairsplacement::LevelFor;
using stairsplacement::TileCoord;
using worldmath::TileQuadrant;
using worldstructure::WallSegment;

namespace {

using Heights = cTSUserToolUndoableFloorElevation;
using Stairs = cTSUserToolUndoableModularStairs;

constexpr uint32_t kTrials = 6000;
constexpr float kStepHeight = 0.1875f;
constexpr uint32_t kStairsId = 0x16;
constexpr int kMostWalls = 6;

// A flight in the catalogue: its own table and the table of its virtual bases, and the faces of two of those.
struct StairsProduct {
    struct Face {
        void **vt;
        StairsProduct *of;
    };
    void **vt;
    const int32_t *bases;
    Face unknown, product;
    Counted count;
    uint32_t guid[kStairPieceCount];
    int32_t price;
};

struct Flights {
    StairsProduct product;
    Plain stairs, heights;
    uint32_t held;                      // bit (hash of the corner and its height): it may not be moved there
    uint32_t noRoom;                    // bit (hash of the piece and its place): the stairs' record refuses it
    uint32_t sunken, vertices, terrain; // bit (hash of the place)
    bool topOnDeck;
    WallSegment wall[kMostWalls];
    int32_t fences, walls;
};
Flights gFlights;

float &CornerAt(int32_t x, int32_t y, int32_t level)
{
    const auto within = [](int32_t value, int32_t count) { return (std::min)((std::max)(value, 0), count - 1); };
    return gFloors.elevation[within(x, kSpan)][within(y, kSpan)][within(level - kLowest, kLevels)];
}

struct FlightTables {
    groundfx::GroundTables ground;
    Table database = ground.database, terrain = FloorT().terrain, walling = ground.walling, catalog = FloorT().catalog;
    Table product, unknown, face, stairs;

    FlightTables()
    {
        database.On(62, [](Plain *, void *, const Tile *corner) -> float {
            return CornerAt(corner->x, corner->y, corner->level);
        });
        terrain.On(13, [](Plain *, void *, int32_t x, int32_t y) -> bool {
            return Bit(gFlights.terrain, uint32_t(x * 3 + y * 5));
        });
        walling.On(22, [](Plain *, void *) -> int32_t { return gFlights.fences; })
            .On(55, [](Plain *, void *) -> int32_t { return gFlights.walls + gFlights.fences; })
            .On(56, [](Plain *, void *, WallSegment *out, uint32_t index) -> void * {
                if (index >= uint32_t(gFlights.walls)) Die("wall", std::to_string(index).c_str());
                *out = gFlights.wall[index];
                return out;
            });
        catalog.On(54, [](Plain *, void *, uint32_t id) -> void * {
            if (id != kStairsId) Die("stairs", std::to_string(id).c_str());
            return &gFlights.product;
        });
        product.On(1, [](StairsProduct *self, void *, uint32_t piece) -> uint32_t {
            if (piece >= kStairPieceCount) Die("stair piece", std::to_string(piece).c_str());
            return self->guid[piece];
        });
        unknown.On(1, [](StairsProduct::Face *self, void *) -> uint32_t { return self->of->count.Add(); })
            .On(2, [](StairsProduct::Face *self, void *) -> uint32_t { return self->of->count.Drop(); });
        face.On(20, [](StairsProduct::Face *self, void *) -> int32_t { return self->of->price; });
        stairs.On(25, [](Plain *, void *, uint32_t guid, const float *at, const int32_t *facing, float height, int32_t cost,
                         bool isStep, bool hasAttributeD, uint32_t attributeD) -> bool {
            Log("stairs get %u at %s facing %d: %08x cost %d, %d %d %#x", guid, Words(at, 3).c_str(), *facing, Bits(height),
                cost, isStep, hasAttributeD, attributeD);
            return !Bit(gFlights.noRoom, PointHash(at) + guid * 7);
        });
    }
};

struct FlightStands {
    // Between the corners, as the original does on a lot.
    static double __cdecl GroundHeightAt(const WorldPoint *point)
    {
        const auto x = int32_t(std::floor(point->x)), y = int32_t(std::floor(point->y));
        const float dx = point->x - float(x), dy = point->y - float(y);
        const auto mix = [](float a, float b, float t) { return a + (b - a) * t; };
        return mix(mix(CornerAt(x, y, point->level), CornerAt(x + 1, y, point->level), dx),
                   mix(CornerAt(x, y + 1, point->level), CornerAt(x + 1, y + 1, point->level), dx), dy);
    }
    static bool __cdecl CanSetElevation(const Tile *corner, float elevation, uint32_t checks, SnapState *report)
    {
        if (report) Die("elevation rules", "report");
        Log("may %d %d %d be at %08x (%#x)", corner->x, corner->y, corner->level, Bits(elevation), checks);
        return !Bit(gFlights.held, TileHash(corner) + Bits(elevation) / 65536);
    }
    static void __fastcall MoveCorner(void *self, void *, const Tile *corner, float elevation, bool nearStructures,
                                      int32_t cost)
    {
        Log("%s moves %d %d %d to %08x, %d %d", Name(self).c_str(), corner->x, corner->y, corner->level, Bits(elevation),
            nearStructures, cost);
        CornerAt(corner->x, corner->y, corner->level) = elevation;
    }
    static bool __cdecl TopOnDeck(const TileQuadrant *) { return gFlights.topOnDeck; }
    static bool __cdecl VertexOnDeck(const int32_t *vertex)
    {
        return Bit(gFlights.vertices, uint32_t(vertex[0] * 3 + vertex[1] * 5 + vertex[2] * 7));
    }
    static bool __cdecl Sunken(const int32_t *tile)
    {
        return Bit(gFlights.sunken, uint32_t(tile[0] * 3 + tile[1] * 5 + tile[2] * 7));
    }
};
// Stands in inside a run, over the one that tests/user_tool_object_fx.h sets for a whole test.
struct FlatGround {
    shape::StandIn groundHeightAt{0x7e4680, &worldheights::GroundHeightAt, &FlightStands::GroundHeightAt};
};

struct Direction {
    float x, y;
};
Direction DirectionOf(int32_t facing)
{
    static constexpr Direction kDirections[] = {{0, 1}, {-1, 0}, {0, -1}, {1, 0}};
    return kDirections[facing / 2 % 4];
}
uint8_t FrontQuadrant(int32_t facing)
{
    static constexpr uint8_t kQuadrants[] = {2, 1, 8, 4};
    return kQuadrants[facing / 2 % 4];
}

struct FlightServices {
    GroundServices ground;
    shape::StandIn canSetElevation{0x7900f0, &floorelevation::CanSetElevation, &FlightStands::CanSetElevation};
    shape::StandIn moveCorner{0x6b8419, &Heights::MoveCorner, &FlightStands::MoveCorner};
    shape::StandIn topOnDeck{0x7df850, &worldlot::AnyQuadrantIsDeckFoundationKind4, &FlightStands::TopOnDeck};
    shape::StandIn vertexOnDeck{0x7e2630, &worldheights::VertexTouchesDeckFoundation, &FlightStands::VertexOnDeck};
    shape::StandIn sunken{0x7e0470, &worldheights::IsSunkenTile, &FlightStands::Sunken};

    void Reset(Rng &rng)
    {
        ground.Reset(rng);
        static FlightTables tables;
        W().worldDb.vt = tables.database.Slots();
        F().terrain.vt = tables.terrain.Slots();
        F().walling.vt = tables.walling.Slots();
        F().catalog.vt = tables.catalog.Slots();
        F().noTerrain = false;
        F().levelHeight = kStepHeight;

        Flights &f = gFlights;
        static const int32_t bases[] = {-4, int32_t(offsetof(StairsProduct, unknown)) - 4,
                                        int32_t(offsetof(StairsProduct, product)) - 4};
        f.product.vt = tables.product.Slots();
        f.product.bases = bases;
        f.product.unknown = {tables.unknown.Slots(), &f.product};
        f.product.product = {tables.face.Slots(), &f.product};
        Register(&f.product, &f.product.count, "product");
        for (uint32_t piece = 0; piece < kStairPieceCount; ++piece) f.product.guid[piece] = 200 + piece;
        if (rng.Chance(30)) f.product.guid[uint32_t(StairPiece::BottomStep)] = 0;
        f.product.price = 1 + int32_t(rng.Below(90));
        Place(f.stairs, tables.stairs, "stairs");
        Place(f.heights, tables.stairs, "heights");

        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        const auto few = [&](uint32_t none) { return rng.Chance(none) ? 0u : mask() & mask() & mask() & mask(); };
        f.held = few(50);
        f.noRoom = few(70);
        f.sunken = few(80);
        f.vertices = few(70);
        f.terrain = few(70);
        f.topOnDeck = rng.Chance(15);
        G().grounds = ~few(80);
        G().decks4 = few(60);
        f.walls = f.fences = 0;
        for (auto &column : gFloors.elevation) {
            for (auto &corner : column) {
                for (int level = 0; level < kLevels; ++level) corner[level] = float(level + kLowest) * 3.0f;
            }
        }
    }
};
Heights *HeightsRecord() { return reinterpret_cast<Heights *>(&gFlights.heights); }
Stairs *StairsRecord() { return reinterpret_cast<Stairs *>(&gFlights.stairs); }

// Walls round a place, on its level or near it.
void PutWalls(Rng &rng, float x, float y, int32_t level, uint32_t most)
{
    gFlights.walls = int32_t(rng.Below(most + 1));
    gFlights.fences = int32_t(rng.Below(3));
    for (int32_t i = 0; i < gFlights.walls; ++i) {
        const float fromX = std::floor(x) + float(int32_t(rng.Below(5)) - 2);
        const float fromY = std::floor(y) + float(int32_t(rng.Below(5)) - 2);
        const int32_t at = level + int32_t(rng.Below(3)) - 1;
        const Direction along = DirectionOf(2 * int32_t(rng.Below(4)));
        gFlights.wall[i] = {{fromX, fromY, at}, {fromX + along.x, fromY + along.y, at}};
    }
}

} // namespace

// ==== a flight ====

DIFF_TEST(Stairs_PlaceFlight, 0x795875)
{
    FlightServices services;
    int stood = 0;
    std::map<int32_t, int> faults; // by code
    Compare(ctx, 0x795875, &stairsplacement::PlaceFlight, 2000, kTrials, [&](Rng &rng, auto call) {
        services.Reset(rng);
        const FlatGround flat;
        const int32_t facing = 2 * int32_t(rng.Below(4));
        const Direction ahead = DirectionOf(facing);
        // Down a level, along the ground, now and then up; from the side of the lot that leaves room.
        const int32_t topLevel = int32_t(rng.Below(3));
        const int32_t endLevel = rng.Chance(45) ? topLevel : rng.Chance(85) ? topLevel - 1 : int32_t(rng.Below(3));
        const auto place = [&rng](float along) { return int32_t(rng.Below(2)) + (along > 0 ? 1 : along < 0 ? 9 : 5); };
        TileQuadrant top{place(ahead.x), place(ahead.y), topLevel, FrontQuadrant(facing)};
        if (rng.Chance(10)) top.quadrant = uint8_t(rng.Below(16));

        int32_t steps = endLevel == topLevel ? int32_t(rng.Below(11)) : 16 + int32_t(rng.Below(3)) - 1;
        if (rng.Chance(10)) steps = int32_t(rng.Below(20));
        const float shorter = rng.Chance(40) ? 0.0625f * float(rng.Below(4)) : 0.0f;
        const float length = 0.5f + float(steps) * 0.25f - shorter;
        const float aside = rng.Chance(20) ? rng.Quarter(-3, 7) * 0.5f : 0.0f;
        const WorldPoint end{float(top.x) + 0.5f + ahead.x * length + ahead.y * aside,
                             float(top.y) + 0.5f + ahead.y * length + ahead.x * aside, endLevel};

        // On one level the ground falls with the flight, more or less.
        if (topLevel == endLevel && rng.Chance(85)) {
            const float slope = rng.Chance(70) ? 0.75f : rng.Quarter(0, 6);
            const float edge = ahead.x + ahead.y > 0 ? 1.0f : 0.0f;
            for (int32_t x = 0; x < kSpan; ++x) {
                for (int32_t y = 0; y < kSpan; ++y) {
                    const float along = float(x - top.x) * ahead.x + float(y - top.y) * ahead.y - edge;
                    CornerAt(x, y, topLevel) -= (std::max)(along, 0.0f) * slope;
                }
            }
        }
        // The end's level a little off the steps' heights, by less and by more than a deck's tolerance.
        if (topLevel != endLevel && rng.Chance(25)) {
            static constexpr float kOffsets[] = {0.0005f, 0.0015f, -0.0005f};
            const float offset = kOffsets[rng.Below(3)];
            for (int32_t x = 0; x < kSpan; ++x) {
                for (int32_t y = 0; y < kSpan; ++y) CornerAt(x, y, endLevel) += offset;
            }
            G().decks4 = rng.Next() ^ (rng.Next() << 12);
        }
        const uint32_t bumps = rng.Chance(50) ? 0 : 1 + rng.Below(8);
        const bool fine = rng.Chance(50); // else in halves of a step's height
        for (uint32_t i = 0; i < bumps; ++i) {
            const int32_t tiles = int32_t(rng.Below(6)) - 1;
            const int32_t x = top.x + int32_t(ahead.x) * tiles + int32_t(rng.Below(2));
            const int32_t y = top.y + int32_t(ahead.y) * tiles + int32_t(rng.Below(2));
            CornerAt(x, y, rng.Chance(50) ? endLevel : topLevel) +=
                fine ? float(int32_t(rng.Below(65)) - 32) / 256.0f : float(int32_t(rng.Below(17)) - 8) * 0.09375f;
        }
        if (rng.Chance(40)) PutWalls(rng, float(top.x) + ahead.x * 2, float(top.y) + ahead.y * 2, topLevel, 3);

        const bool wholeTiles = rng.Chance(40), charged = rng.Chance(50);
        SnapState *const report = rng.Chance(85) ? State() : nullptr;
        Heights *const heights = rng.Chance(85) ? HeightsRecord() : nullptr;
        Stairs *const stairs = rng.Chance(90) ? StairsRecord() : nullptr;
        const bool stands = call(kStairsId, &top, wholeTiles, charged, &end, heights, stairs, report);
        Log("stands %d", stands);
        if (stands) ++stood;
        for (const auto &fault : State()->Reports()) ++faults[fault.Code()];
    });
    fuzz::RequireOccurred(ctx, "a flight stood", uint64_t(stood), 400);
    for (int32_t fault = 0x6d; fault <= 0x79; ++fault) {
        if (fault == 0x76) continue; // not one of these
        char label[40];
        std::snprintf(label, sizeof(label), "fault %#x", fault);
        fuzz::RequireOccurred(ctx, label, uint64_t(faults[fault]), 4);
    }
}

// ==== what it is made of ====

DIFF_TEST(Stairs_LevelTile, 0x795539)
{
    FlightServices services;
    Compare(ctx, 0x795539, &stairsplacement::LevelTile, 500, kTrials, [&](Rng &rng, auto call) {
        services.Reset(rng);
        const TileCoord tile{2 + int32_t(rng.Below(6)), 2 + int32_t(rng.Below(6)), int32_t(rng.Below(3))};
        for (int32_t corner = 0; corner < 4; ++corner) {
            CornerAt(tile.x + corner % 2, tile.y + corner / 2, tile.level) = rng.Quarter(-2, 6);
        }
        gFlights.held = rng.Next() & (rng.Next() << 8);
        const int32_t facing = int32_t(rng.Below(8));
        const auto purpose = LevelFor(rng.Below(4));
        const bool apply = rng.Chance(60);
        float elevation = -77.0f;
        float *const out = rng.Chance(70) ? &elevation : nullptr;
        Heights *const heights = apply || rng.Chance(50) ? HeightsRecord() : nullptr;
        const bool may = call(&tile, &facing, purpose, apply, out, heights);
        Log("may %d, %08x", may, Bits(elevation));
    });
}

DIFF_TEST(Stairs_IsWallInTheWay, 0x79765f)
{
    FlightServices services;
    int answers[2] = {};
    Compare(ctx, 0x79765f, &stairsplacement::IsWallInTheWay, 2, kTrials, [&](Rng &rng, auto call) {
        services.Reset(rng);
        const WorldPoint from{rng.Quarter(8, 24), rng.Quarter(8, 24), int32_t(rng.Below(3))};
        WorldPoint to{rng.Quarter(8, 24), rng.Quarter(8, 24), int32_t(rng.Below(3))};
        if (rng.Chance(30)) to.x = from.x;
        if (rng.Chance(30)) to.y = from.y;
        if (rng.Chance(10)) {
            // The same place, or beside it by more or fewer ulps than count.
            to = from;
            const uint32_t bits = Bits(from.x) + rng.Below(67) - 33;
            std::memcpy(&to.x, &bits, 4);
            if (rng.Chance(50)) to = {from.x, to.x - from.x + from.y, from.level};
        }
        PutWalls(rng, (from.x + to.x) / 2, (from.y + to.y) / 2, from.level, kMostWalls);
        if (rng.Chance(30) && gFlights.walls) {
            // One right behind an end, which only the longer way reaches.
            const WorldPoint &at = rng.Chance(50) ? from : to;
            const float x = std::floor(at.x), y = std::floor(at.y);
            const bool acrossX = rng.Chance(50);
            gFlights.wall[0] = {{x, y, at.level}, {x + (acrossX ? 1.0f : 0.0f), y + (acrossX ? 0.0f : 1.0f), at.level}};
        }
        const bool answer = call(&from, &to);
        ++answers[answer];
        Log("in the way %d", answer);
    });
    fuzz::RequireOccurred(ctx, "a wall in the way", uint64_t(answers[1]), 500);
    fuzz::RequireOccurred(ctx, "a free way", uint64_t(answers[0]), 500);
}

DIFF_TEST(Stairs_IsFrontQuadrant, 0x7950e6)
{
    const auto original = ctx.Original<bool(__cdecl *)(const TileQuadrant *, const int32_t *)>(0x7950e6);
    for (int32_t facing = -1; facing <= 8; ++facing) {
        for (uint32_t bits = 0; bits < 256; ++bits) {
            const TileQuadrant quadrant{3, 4, 1, uint8_t(bits)};
            ++ctx.cases;
            if (original(&quadrant, &facing) != stairsplacement::IsFrontQuadrant(&quadrant, &facing)) {
                ctx.Fail("quadrants %#x facing %d", bits, facing);
            }
        }
    }
}

DIFF_TEST(Stairs_CornersFromFront, 0x79511f)
{
    const auto original = Original(ctx, 0x79511f, &stairsplacement::CornersFromFront);
    for (int32_t facing = 0; facing < 8; ++facing) {
        for (int32_t place = -2; place < 3; ++place) {
            const TileCoord tile{place, 7 - 3 * place, place % 2};
            TileCoord a[4], b[4];
            std::memset(a, 0xcd, sizeof(a));
            std::memset(b, 0xcd, sizeof(b));
            original(&tile, &facing, &a[0], &a[1], &a[2], &a[3]);
            stairsplacement::CornersFromFront(&tile, &facing, &b[0], &b[1], &b[2], &b[3]);
            ++ctx.cases;
            if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("tile %d facing %d", place, facing);
        }
    }
}

DIFF_TEST(Stairs_StepEnds, 0x795239)
{
    const auto original = Original(ctx, 0x795239, &stairsplacement::StepEnds);
    for (int32_t facing = -1; facing <= 8; ++facing) {
        for (int32_t place = -3; place < 9; ++place) {
            const WorldPoint centre{float(place) * 0.75f, 4.125f - float(place), place};
            WorldPoint a[2], b[2];
            std::memset(a, 0xcd, sizeof(a));
            std::memset(b, 0xcd, sizeof(b));
            original(&centre, &facing, &a[0], &a[1]);
            stairsplacement::StepEnds(&centre, &facing, &b[0], &b[1]);
            ++ctx.cases;
            if (std::memcmp(a, b, sizeof(a)) != 0) ctx.Fail("place %d facing %d", place, facing);
        }
    }
}
