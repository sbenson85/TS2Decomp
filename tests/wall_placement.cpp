// Differential tests for walls put up and taken down between two points: the outlines (src/world/WallPlacementShapes.h), the
// rules (WallPlacementRules.h), the ground under the walls (WallPlacementGround.h), the runs and rooms (WallPlacement.h) and
// worldwalls::NeedsPost (WorldWallEdits.h).
//
// The functions call each other, and the members of the undo records, for real on each side. The three rules of
// CanPlaceWall (0x79484c, 0x794cf4 and 0x79438f) are stood in for;
// tests/wall_placement_can_place.cpp tests them. The world: tests/wall_placement_fx.h.
//
// Compared: the answer and the out arguments, what is changed in the world in its order, the reports filed and the undo
// records afterwards.
//
// Narrowings (docs/verification.md): the pointers these follow without a check are set.
// 0x7923ce narrowed: an object of several tiles has the tracker interface, 0x79243a calls through it unchecked.
// 0x793455 narrowed: there is a report, 0x7934b2 reads it unchecked.
// 0x792716 narrowed: there is a report (0x793455 needs it), and a record of walls when the run has posts, which 0x792b01 and
//   0x792b1a call on unchecked.
// 0x793962 narrowed: as 0x792716; for a diagonal room and an octagon there are also an end, which 0x793da2 and 0x794041 write
//   unchecked, and a record of walls, which 0x793fbf calls on unchecked.
// 0x7915ef narrowed: there is a record of walls, 0x791850, 0x7918ac and 0x7918be call on it unchecked.
// 0x794d6c narrowed: as 0x7915ef, which gets the record from 0x794e87 as it is.
// 0x7934f7 narrowed: there is a record of awnings, 0x793566 calls on it unchecked.
#include "wall_placement_fx.h"

#include "world/WorldWallEdits.h"

#include <cstdint>

using namespace wallfx;
using wallplacement::RemovedKind;
using wallplacement::TileCoord;
using wallplacement::WallList;
using wallplacement::WallShape;

namespace {

constexpr DeckKind kDecks[] = {DeckKind::None, DeckKind::Pool, DeckKind::Foundation};

// A point of the mouse, not always on a corner.
LayerVertex AnyPoint(Rng &rng, float around, uint32_t steps)
{
    return {around + rng.Quarter(0, steps), around + rng.Quarter(0, steps), int32_t(rng.Below(3)) - 1};
}
TileCoord AnyTile(Rng &rng) { return {int32_t(rng.Below(7)) + 3, int32_t(rng.Below(7)) + 3, int32_t(rng.Below(4)) - 1}; }

void LogTile(const char *what, const TileCoord &tile) { Log("%s %d %d %d", what, tile.x, tile.y, tile.level); }
void LogVertex(const char *what, const LayerVertex &vertex) { Log("%s %s", what, Words(&vertex, 3).c_str()); }

// Whether a run of the wall has posts.
bool HasPosts(uint32_t wallId)
{
    const int32_t kind = KindOf(wallId);
    return kind == 1 || kind == 2 || kind == 3;
}

void CompareOutline(difftest::Context &ctx, uint32_t rva,
                    void(__cdecl *ours)(DeckKind, const TileCoord *, const TileCoord *, WallList *))
{
    CompareWalls(ctx, rva, ours, 200, [](Rng &rng, auto call) {
        W().minLevel = int32_t(rng.Below(3)) - 1;
        const TileCoord from = AnyTile(rng), to = AnyTile(rng);
        const DeckKind kind = rng.Pick(kDecks);
        WallList walls(rng.Below(2));
        call(kind, &from, &to, &walls);
        LogWalls(walls);
    });
}

// A rule about a wall and a part.
void CompareRule(difftest::Context &ctx, uint32_t rva, bool(__cdecl *ours)(const WallSegment *, const uint32_t *, SnapState *),
                 size_t outcomes)
{
    CompareWalls(ctx, rva, ours, outcomes, [](Rng &rng, auto call) {
        const WallSegment wall = AnyWall(rng);
        const uint32_t id = AnyWallId(rng);
        if (rng.Chance(30)) W().inWorld = rng.Below(2) * 0x11111111u;
        Log("answer %d", call(&wall, &id, StateOrNull(rng)));
    });
}
// A rule about a wall alone.
void CompareRemovalRule(difftest::Context &ctx, uint32_t rva, bool(__cdecl *ours)(const WallSegment *, SnapState *),
                        size_t outcomes)
{
    CompareWalls(ctx, rva, ours, outcomes, [](Rng &rng, auto call) {
        const WallSegment wall = AnyWall(rng);
        Log("answer %d", call(&wall, StateOrNull(rng)));
    });
}

} // namespace

// ==== the outlines ====

DIFF_TEST(WallShapes_MeasureRun, 0x79144e)
{
    CompareWalls(ctx, 0x79144e, &wallplacement::MeasureRun, 500, [](Rng &rng, auto call) {
        const LayerVertex from = AnyPoint(rng, 4.0f, 9), to = AnyPoint(rng, 2.0f, 25);
        int32_t facing = -1, tilesX = -1, tilesY = -1;
        call(&from, &to, &facing, &tilesX, &tilesY);
        Log("facing %d, %d and %d", facing, tilesX, tilesY);
    });
}
DIFF_TEST(WallShapes_OutlineOctagon, 0x791255)
{
    CompareWalls(ctx, 0x791255, &wallplacement::OutlineOctagon, 500, [](Rng &rng, auto call) {
        const auto size = float(3 + rng.Below(12));
        const LayerVertex centre = AnyPoint(rng, 8.0f, 16);
        WallList walls(rng.Below(2));
        call(int32_t(rng.Below(4)), size, &centre, rng.Chance(95) ? &walls : nullptr);
        LogWalls(walls);
    });
}
DIFF_TEST(WallShapes_OutlineArea, 0x79d003)
{
    CompareWalls(ctx, 0x79d003, &wallplacement::OutlineArea, 200, [](Rng &rng, auto call) {
        const TileCoord from = AnyTile(rng), to = AnyTile(rng);
        const DeckKind kind = rng.Pick(kDecks);
        const bool diagonal = rng.Chance(50);
        WallList walls;
        call(kind, diagonal, &from, &to, &walls);
        LogWalls(walls);
    });
}
DIFF_TEST(WallShapes_OutlineRectangle, 0x79d029) { CompareOutline(ctx, 0x79d029, &wallplacement::OutlineRectangle); }
DIFF_TEST(WallShapes_OutlineDiamond, 0x79cb7e) { CompareOutline(ctx, 0x79cb7e, &wallplacement::OutlineDiamond); }
DIFF_TEST(WallShapes_SnapToDiagonal, 0x79ecef)
{
    CompareWalls(ctx, 0x79ecef, &wallplacement::SnapToDiagonal, 100, [](Rng &rng, auto call) {
        LayerVertex position = AnyPoint(rng, 4.0f, 9);
        position.x += float(rng.Below(8)) * 0.03125f;
        const LayerVertex reference = AnyPoint(rng, 4.0f, 9);
        LayerVertex corner{};
        Log("returns out %d", call(&corner, &position, &reference) == &corner);
        LogVertex("corner", corner);
    });
}
DIFF_TEST(WallShapes_WidenDiamond, 0x79e5d9)
{
    CompareWalls(ctx, 0x79e5d9, &wallplacement::WidenDiamond, 500, [](Rng &rng, auto call) {
        const TileCoord a = AnyTile(rng), b = AnyTile(rng);
        TileCoord first{}, last{}, west{}, east{}, south{}, north{};
        call(int32_t(rng.Below(4)), &a, &b, &first, &last, &west, &east, &south, &north);
        LogTile("first", first);
        LogTile("last", last);
        LogTile("west", west);
        LogTile("east", east);
        LogTile("south", south);
        LogTile("north", north);
    });
}

// ==== the ground ====

DIFF_TEST(WallGround_LevelCorner, 0x7937cb)
{
    CompareWalls(ctx, 0x7937cb, &wallplacement::LevelCorner, 200, [](Rng &rng, auto call) {
        const Tile corner = AnyCorner(rng);
        const float elevation = AnyElevation(rng, corner);
        SnapState *const report = StateOrNull(rng);
        Log("answer %d", call(&corner, elevation, report, GroundOrNull(rng)));
    });
}
DIFF_TEST(WallGround_LevelCornerForWall, 0x792c7d)
{
    CompareWalls(ctx, 0x792c7d, &wallplacement::LevelCornerForWall, 500, [](Rng &rng, auto call) {
        const Tile corner = AnyCorner(rng);
        const float elevation = AnyElevation(rng, corner);
        const uint32_t id = AnyWallId(rng);
        SnapState *const report = StateOrNull(rng);
        Log("answer %d", call(&corner, elevation, &id, report, GroundOrNull(rng)));
    });
}
DIFF_TEST(WallGround_LevelGroundForWall, 0x792d3b)
{
    CompareWalls(ctx, 0x792d3b, &wallplacement::LevelGroundForWall, 500, [](Rng &rng, auto call) {
        const WallSegment wall = AnyWall(rng);
        const float elevation = rng.Quarter(0, 12);
        const uint32_t id = AnyWallId(rng);
        SnapState *const report = StateOrNull(rng);
        Log("answer %d", call(&wall, elevation, &id, report, GroundOrNull(rng)));
    });
}
DIFF_TEST(WallGround_LevelRectangle, 0x79338a)
{
    CompareWalls(ctx, 0x79338a, &wallplacement::LevelRectangle, 500, [](Rng &rng, auto call) {
        const LayerVertex a = AnyPoint(rng, 4.0f, 12), b = AnyPoint(rng, 4.0f, 12);
        const float elevation = rng.Quarter(0, 12);
        const uint32_t id = AnyWallId(rng);
        GroundRecord *const record = GroundOrNull(rng);
        Log("answer %d", call(&a, &b, elevation, &id, record, StateOrNull(rng)));
    });
}
DIFF_TEST(WallGround_LevelDiamond, 0x792f82)
{
    CompareWalls(ctx, 0x792f82, &wallplacement::LevelDiamond, 500, [](Rng &rng, auto call) {
        TileCoord a = AnyTile(rng), b = AnyTile(rng);
        b.level = a.level;
        if (a.x > b.x) std::swap(a.x, b.x);
        const float elevation = rng.Quarter(0, 12);
        const uint32_t id = AnyWallId(rng);
        GroundRecord *const record = GroundOrNull(rng);
        Log("answer %d", call(&a, &b, elevation, &id, record, StateOrNull(rng)));
    });
}
DIFF_TEST(WallGround_LevelRooms, 0x7930ba)
{
    CompareWalls(ctx, 0x7930ba, &wallplacement::LevelRooms, 500, [](Rng &rng, auto call) {
        const LayerVertex from = AnyVertex(rng), to = AnyVertex(rng);
        const LayerVertex centre = AnyPoint(rng, 4.0f, 12);
        WallList walls;
        for (uint32_t n = rng.Below(5); n; --n) walls.push_back(AnyWall(rng));
        const float elevation = rng.Quarter(0, 12);
        const uint32_t id = AnyWallId(rng);
        GroundRecord *const record = GroundOrNull(rng);
        Log("answer %d", call(&from, &to, elevation, &id, record, &walls, &centre, StateOrNull(rng)));
    });
}

// ==== the rules ====

DIFF_TEST(WallRules_CanRemoveFenceArch, 0x79425a) { CompareRemovalRule(ctx, 0x79425a, &wallplacement::CanRemoveFenceArch, 20); }
DIFF_TEST(WallRules_CanRemoveWall, 0x7942c4) { CompareRemovalRule(ctx, 0x7942c4, &wallplacement::CanRemoveWall, 200); }
DIFF_TEST(WallRules_IsWallSideFree, 0x79195e) { CompareRemovalRule(ctx, 0x79195e, &wallplacement::IsWallSideFree, 100); }
DIFF_TEST(WallRules_IsInUse, 0x7923ce)
{
    CompareWalls(ctx, 0x7923ce, &wallplacement::IsInUse, 20, [](Rng &rng, auto call) {
        FakeObject *const object = &W().object[rng.Below(kObjects)];
        Log("answer %d", call(object, StateOrNull(rng)));
    });
}
DIFF_TEST(WallRules_IsDeletableWith, 0x794e95)
{
    CompareWalls(ctx, 0x794e95, &wallplacement::IsDeletableWith, 2, [](Rng &rng, auto call) {
        const uint32_t id = AnyWallId(rng);
        static Table without = T().globals;
        without.On(16, [](Plain *, void *) -> void * { return nullptr; });
        if (rng.Chance(10)) W().globals.vt = without.Slots();
        Log("answer %d", call(rng.Below(16), &id));
    });
}
DIFF_TEST(WallRules_CanPlaceWall, 0x79479e) { CompareRule(ctx, 0x79479e, &wallplacement::CanPlaceWall, 200); }
DIFF_TEST(WallRules_CanPlaceFenceArch, 0x79460d) { CompareRule(ctx, 0x79460d, &wallplacement::CanPlaceFenceArch, 200); }
DIFF_TEST(WallRules_IsOffLotEdge, 0x794c3b) { CompareRule(ctx, 0x794c3b, &wallplacement::IsOffLotEdge, 20); }
DIFF_TEST(WallRules_HasRoomForArchPosts, 0x791b4b)
{
    CompareWalls(ctx, 0x791b4b, &wallplacement::HasRoomForArchPosts, 1, [](Rng &rng, auto call) {
        const Cell scene(0x10cc458, rng.Chance(90) ? &W().sceneSystem : nullptr);
        // Several walls a world, as the answer is all there is to see.
        for (int n = 0; n < 8; ++n) {
            const WallSegment wall = AnyWall(rng);
            Log("answer %d", call(&wall));
        }
    });
}
DIFF_TEST(WallEdits_NeedsPost, 0x7f2410)
{
    CompareWalls(ctx, 0x7f2410, &worldwalls::NeedsPost, 8, [](Rng &rng, auto call) {
        F().noPartitions = rng.Chance(5);
        const LayerVertex vertex = AnyVertex(rng);
        uint32_t post = 77;
        const bool needed = call(&vertex, rng.Chance(80) ? &post : nullptr);
        Log("answer %d, %u", needed, post);
    });
}

// ==== putting up ====

DIFF_TEST(WallPlacement_PlaceWall, 0x793455)
{
    CompareWalls(ctx, 0x793455, &wallplacement::PlaceWall, 1000, [&](Rng &rng, auto call) {
        WallRecords records(ctx, rng);
        const WallSegment wall = AnyWall(rng);
        const uint32_t id = AnyWallId(rng);
        State()->Add(wallfx::SnapErrorReport(0x99, {1.0f, 2.0f, 0.0f})); // forgotten
        WallRecord *const walls = rng.Chance(80) ? records.walls.Get() : nullptr;
        Log("answer %d", call(&wall, &id, rng.Quarter(0, 12), State(), walls, GroundOrNull(rng)));
        records.LogBoth();
    });
}
DIFF_TEST(WallPlacement_PlaceRun, 0x792716)
{
    CompareWalls(ctx, 0x792716, &wallplacement::PlaceRun, 1000, [&](Rng &rng, auto call) {
        const Cell scene(0x10cc458, rng.Chance(90) ? &W().sceneSystem : nullptr);
        WallRecords records(ctx, rng);
        const uint32_t id = AnyWallId(rng);
        const LayerVertex start = AnyVertex(rng);
        LayerVertex end{};
        WallRecord *const walls = HasPosts(id) || rng.Chance(80) ? records.walls.Get() : nullptr;
        AwningRecord *const awnings = rng.Chance(80) ? records.awnings.Get() : nullptr;
        const auto facing = int32_t(rng.Below(8)), length = int32_t(rng.Below(5));
        const float elevation = rng.Quarter(0, 12);
        const bool reversed = rng.Chance(50);
        GroundRecord *const ground = GroundOrNull(rng);
        Log("answer %d", call(&id, facing, length, &start, rng.Chance(80) ? &end : nullptr, elevation, reversed, walls, ground,
                              awnings, State()));
        LogVertex("end", end);
        records.LogBoth();
    });
}
DIFF_TEST(WallPlacement_PlaceWalls, 0x793962)
{
    CompareWalls(ctx, 0x793962, &wallplacement::PlaceWalls, 2000, [&](Rng &rng, auto call) {
        WallRecords records(ctx, rng);
        const auto shape = WallShape(rng.Below(5)); // the last is none
        const bool isTurned = shape == WallShape::DiagonalRoom || shape == WallShape::Octagon;
        const uint32_t id = AnyWallId(rng);
        LayerVertex from = AnyVertex(rng), to = AnyVertex(rng);
        if (shape == WallShape::Octagon && rng.Chance(80)) {
            // As wide as high, on the lot more often than not.
            const auto size = float(2 + rng.Below(6));
            from = {float(rng.Below(4)), float(rng.Below(4)), int32_t(rng.Below(2))};
            to = {from.x + size, from.y + size, from.level};
            if (rng.Chance(50)) std::swap(from.x, to.x);
            if (rng.Chance(50)) std::swap(from.y, to.y);
        }
        if (shape == WallShape::Octagon && rng.Chance(15)) from.x += 0.25f; // still as wide as high, rounded up
        if (rng.Chance(30)) to.x += 0.25f * float(rng.Below(4));
        if (rng.Chance(30)) to.y += 0.25f * float(rng.Below(4));
        // The larger shapes seldom get anywhere with faults everywhere.
        if (rng.Chance(60)) gWalls.held = gWalls.water = gWalls.blocked[0] = gWalls.blocked[1] = gWalls.blocked[2] = 0;
        LayerVertex end{};
        WallRecord *const walls = isTurned || HasPosts(id) || rng.Chance(80) ? records.walls.Get() : nullptr;
        AwningRecord *const awnings = rng.Chance(80) ? records.awnings.Get() : nullptr;
        GroundRecord *const ground = GroundOrNull(rng);
        Log("answer %d",
            call(&from, &to, &id, shape, isTurned || rng.Chance(80) ? &end : nullptr, walls, ground, awnings, State()));
        LogVertex("end", end);
        records.LogBoth();
    });
}

// ==== taking down ====

DIFF_TEST(WallPlacement_RemoveWall, 0x792e98)
{
    CompareWalls(ctx, 0x792e98, &wallplacement::RemoveWall, 1000, [&](Rng &rng, auto call) {
        WallRecords records(ctx, rng);
        const WallSegment wall = AnyWall(rng);
        const auto kind = RemovedKind(rng.Below(3));
        SnapState *const report = StateOrNull(rng);
        WallRecord *const walls = rng.Chance(80) ? records.walls.Get() : nullptr;
        Log("answer %d", call(&wall, kind, report, walls, rng.Below(16)));
        records.LogBoth();
    });
}
DIFF_TEST(WallPlacement_RemoveRun, 0x7915ef)
{
    CompareWalls(ctx, 0x7915ef, &wallplacement::RemoveRun, 1000, [&](Rng &rng, auto call) {
        WallRecords records(ctx, rng);
        const auto kind = RemovedKind(rng.Below(3));
        const auto facing = int32_t(rng.Below(8)), length = int32_t(rng.Below(5));
        const LayerVertex start = AnyVertex(rng);
        LayerVertex end{};
        AwningRecord *const awnings = rng.Chance(80) ? records.awnings.Get() : nullptr;
        SnapState *const report = StateOrNull(rng);
        Log("answer %d", call(kind, facing, length, &start, rng.Chance(80) ? &end : nullptr, records.walls.Get(), awnings, report,
                              rng.Below(16)));
        LogVertex("end", end);
        records.LogBoth();
    });
}
DIFF_TEST(WallPlacement_RemoveWalls, 0x794d6c)
{
    CompareWalls(ctx, 0x794d6c, &wallplacement::RemoveWalls, 1000, [&](Rng &rng, auto call) {
        WallRecords records(ctx, rng);
        const LayerVertex from = AnyVertex(rng), to = AnyVertex(rng);
        const auto kind = RemovedKind(rng.Below(3));
        LayerVertex end{};
        AwningRecord *const awnings = rng.Chance(80) ? records.awnings.Get() : nullptr;
        SnapState *const report = StateOrNull(rng);
        Log("answer %d", call(&from, &to, kind, rng.Chance(80) ? &end : nullptr, records.walls.Get(), awnings, report,
                              rng.Below(16)));
        LogVertex("end", end);
        records.LogBoth();
    });
}

// ==== what goes with them ====

DIFF_TEST(WallPlacement_IsPostOutdated, 0x792b75)
{
    CompareWalls(ctx, 0x792b75, &wallplacement::IsPostOutdated, 1, [](Rng &rng, auto call) {
        for (int n = 0; n < 8; ++n) {
            const LayerVertex vertex = AnyVertex(rng);
            Log("answer %d", call(&vertex));
        }
    });
}
DIFF_TEST(WallPlacement_ResetAwningFrom, 0x7934f7)
{
    CompareWalls(ctx, 0x7934f7, &wallplacement::ResetAwningFrom, 1000, [&](Rng &rng, auto call) {
        WallRecords records(ctx, rng);
        const Tile tile = AnyCorner(rng);
        auto *const world = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        auto *const partitions = reinterpret_cast<nTSWorld::cIPartitionManager *>(&F().walling);
        Log("answer %d", call(&tile, world, partitions, records.awnings.Get()));
        records.LogBoth();
    });
}
DIFF_TEST(WallPlacement_DoAwningsFit, 0x793881)
{
    CompareWalls(ctx, 0x793881, &wallplacement::DoAwningsFit, 2, [&](Rng &rng, auto call) {
        WallRecords records(ctx, rng);
        // Now and then more than the original keeps on its stack.
        for (uint32_t n = rng.Chance(10) ? 30 : rng.Below(5); n; --n) {
            const Tile tile = AnyCorner(rng);
            records.awnings->mChanges.push_back({{tile.x, tile.y, tile.level}, {1, 2}});
        }
        auto *const world = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
        Log("answer %d", call(records.awnings.Get(), world));
    });
}
