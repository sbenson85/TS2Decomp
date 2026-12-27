#pragma once
// What flights of modular stairs ask for besides the rules of tests/user_tool_ground_fx.h: stairs in the catalogue, a lot whose
// ground is given tile by tile and is interpolated between its corners, and neighbours a piece may be too near to. The
// interpolation is for inside a run: FlatGround.
//
// A test holds FlightServices for its whole length and calls Reset at the start of each run.
#include "user_tool_ground_fx.h"

#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "world/FloorElevationRules.h"
#include "world/ObjectPlacementRules.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace flightfx {

using namespace groundfx;
using nTSWorld::WorldPoint;

constexpr uint32_t kStairsId = 0x16;

// Stairs in the catalogue: their own table and the table of their virtual bases, and the faces of two of those.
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
inline StairsProduct gStairsProduct;

struct ProductTables {
    Table product, unknown, face;

    ProductTables()
    {
        product.On(1, [](StairsProduct *self, void *, uint32_t piece) -> uint32_t {
            if (piece >= kStairPieceCount) Die("stair piece", std::to_string(piece).c_str());
            return self->guid[piece];
        });
        unknown.On(1, [](StairsProduct::Face *self, void *) -> uint32_t { return self->of->count.Add(); })
            .On(2, [](StairsProduct::Face *self, void *) -> uint32_t { return self->of->count.Drop(); });
        face.On(20, [](StairsProduct::Face *self, void *) -> int32_t { return self->of->price; });
    }
};
inline void ResetProduct(Rng &rng)
{
    static ProductTables tables;
    static const int32_t bases[] = {-4, int32_t(offsetof(StairsProduct, unknown)) - 4,
                                    int32_t(offsetof(StairsProduct, product)) - 4};
    StairsProduct &p = gStairsProduct;
    p.vt = tables.product.Slots();
    p.bases = bases;
    p.unknown = {tables.unknown.Slots(), &p};
    p.product = {tables.face.Slots(), &p};
    Register(&p, &p.count, "product");
    for (uint32_t piece = 0; piece < kStairPieceCount; ++piece) p.guid[piece] = kFirstMasterGuid + 2 * piece;
    p.price = 1 + int32_t(rng.Below(90));
}
// For a catalogue's slot 54.
inline void *FindStairs(Plain *, void *, uint32_t id)
{
    Log("stairs %u of the catalogue", id);
    return &gStairsProduct;
}

struct Flight {
    bool ground[kSpan][kSpan][kLevels];
    uint32_t held;             // bit (hash of the corner and its height): it may not be moved there
    uint32_t noRoom;           // bit (hash of the place and the facing): a piece may not stand there
    uint32_t asked, turnsAt;   // questions about room so far, and the one answered the other way round, if not 0
    uint32_t sunken, vertices; // bit (hash of the place)
    bool topOnDeck;
};
inline Flight gFlight;

inline float &CornerAt(int32_t x, int32_t y, int32_t level)
{
    const auto within = [](int32_t value, int32_t count) { return (std::min)((std::max)(value, 0), count - 1); };
    return gFloors.elevation[within(x, kSpan)][within(y, kSpan)][within(level - kLowest, kLevels)];
}
inline bool IsOnLot(const Tile &tile)
{
    return tile.x >= 0 && tile.x < kSpan - 1 && tile.y >= 0 && tile.y < kSpan - 1 && tile.level >= kLowest &&
           tile.level < kLowest + kLevels;
}
inline bool &GroundOn(int32_t x, int32_t y, int32_t level) { return gFlight.ground[x][y][level - kLowest]; }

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
        return !Bit(gFlight.held, TileHash(corner) + Bits(elevation) / 65536);
    }
    static bool __cdecl TopOnDeck(const worldmath::TileQuadrant *) { return gFlight.topOnDeck; }
    static bool __cdecl VertexOnDeck(const int32_t *vertex)
    {
        return Bit(gFlight.vertices, uint32_t(vertex[0] * 3 + vertex[1] * 5 + vertex[2] * 7));
    }
    static bool __cdecl Sunken(const int32_t *tile)
    {
        return Bit(gFlight.sunken, uint32_t(tile[0] * 3 + tile[1] * 5 + tile[2] * 7));
    }
    static bool __cdecl Neighbours(ifaces::cTSObject *subject, const float *position, const int32_t *facing, float height,
                                   float margin, uint32_t options, SnapState *state)
    {
        Log("%s near others at %s facing %d: %08x %08x %#x %s", Name(subject).c_str(), Words(position, 3).c_str(), *facing,
            Bits(height), Bits(margin), options, Name(state).c_str());
        const bool turns = ++gFlight.asked == gFlight.turnsAt;
        return Bit(gFlight.noRoom, PointHash(position) + uint32_t(*facing)) == turns;
    }
};
// Stands in inside a run, over the one that tests/user_tool_object_fx.h sets for a whole test.
struct FlatGround {
    shape::StandIn groundHeightAt{0x7e4680, &worldheights::GroundHeightAt, &FlightStands::GroundHeightAt};
};

struct FlightServices {
    GroundServices ground;
    shape::StandIn canSetElevation{0x7900f0, &floorelevation::CanSetElevation, &FlightStands::CanSetElevation};
    shape::StandIn topOnDeck{0x7df850, &worldlot::AnyQuadrantIsDeckFoundationKind4, &FlightStands::TopOnDeck};
    shape::StandIn vertexOnDeck{0x7e2630, &worldheights::VertexTouchesDeckFoundation, &FlightStands::VertexOnDeck};
    shape::StandIn sunken{0x7e0470, &worldheights::IsSunkenTile, &FlightStands::Sunken};
    shape::StandIn neighbours{0x7edf60, &ObjectPlacement::ValidateNeighbours, &FlightStands::Neighbours};

    // Levels a wall apart, with ground everywhere.
    void Reset(Rng &rng)
    {
        ground.Reset(rng);
        static Table database = [] {
            Table table = GroundTables().database;
            table
                .On(52, [](Plain *, void *, const Tile *tile, int32_t mask, bool visible) -> bool {
                    if (int8_t(mask) != 0xf || !visible) Die("floor or ground", std::to_string(mask).c_str());
                    return IsOnLot(*tile) && GroundOn(tile->x, tile->y, tile->level);
                })
                .On(62, [](Plain *, void *, const Tile *corner) -> float {
                    return CornerAt(corner->x, corner->y, corner->level);
                })
                .On(71, [](Plain *, void *, const Tile *tile) -> bool { return IsOnLot(*tile); });
            return table;
        }();
        static Table catalog = [] {
            Table table = FloorT().catalog;
            table.On(54, [](Plain *self, void *edx, uint32_t id) -> void * { return FindStairs(self, edx, id); });
            return table;
        }();
        W().worldDb.vt = database.Slots();
        F().catalog.vt = catalog.Slots();
        ResetProduct(rng);
        W().objects.created = int32_t(rng.Below(kObjects));
        F().levelHeight = 0.1875f; // sixteen steps a level

        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        const auto few = [&](uint32_t none) { return rng.Chance(none) ? 0u : mask() & mask() & mask() & mask(); };
        Flight &f = gFlight;
        f.held = rng.Chance(20) ? mask() : few(40);
        f.noRoom = few(75);
        f.asked = 0;
        f.turnsAt = rng.Chance(90) ? 0 : 1 + rng.Below(8);
        f.sunken = few(80);
        f.vertices = few(70);
        f.topOnDeck = rng.Chance(20);
        G().buried = few(80);
        F().walls = few(85);
        for (int32_t x = 0; x < kSpan; ++x) {
            for (int32_t y = 0; y < kSpan; ++y) {
                for (int32_t level = kLowest; level < kLowest + kLevels; ++level) {
                    CornerAt(x, y, level) = float(level) * 3.0f;
                    GroundOn(x, y, level) = true;
                }
            }
        }
    }
};

struct Direction {
    float x, y;
};
inline Direction DirectionOf(uint8_t quadrant)
{
    switch (quadrant) {
    case 1: return {-1, 0};
    case 2: return {0, 1};
    case 4: return {1, 0};
    case 8: return {0, -1};
    }
    Die("direction", std::to_string(quadrant).c_str());
}
inline uint8_t AnySide(Rng &rng) { return uint8_t(1u << rng.Below(4)); }

} // namespace flightfx
