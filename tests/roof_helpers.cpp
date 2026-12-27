// Differential tests for the walls under roofs and the roof tool's small rules (src/world/RoofHelpers.h, lane 261226c), on
// the lot of tests/roof_helpers_fx.h.
//
// 0x7a8958 narrowed: with neighbours neither record of the walls is null; 0x7a8ad5 and 0x7a8adf use them without a check.
#include "roof_helpers_fx.h"

#include "world/cWorldCurvedPool.h" // PoolRect

namespace {

using namespace rooffx;

// How often something was seen, in both sides' runs.
struct Tally {
    uint32_t count = 0;
    void Add(bool seen) { count += seen; }
};
bool Noted(const char *text)
{
    for (const std::string &note : gNotes) {
        if (note.find(text) != std::string::npos) return true;
    }
    return false;
}

cTSUserToolUndoableWall *RemovedWallsOrNull(Rng &rng) { return Percent(rng, 85) ? RemovedWalls() : nullptr; }
cTSUserToolUndoableWall *BuiltWallsOrNull(Rng &rng) { return Percent(rng, 95) ? BuiltWalls() : nullptr; }

} // namespace

// ---- taking roofs down ----

DIFF_TEST(RoofHelpers_RemoveRoofs, 0x7a8958)
{
    Tally removed, kept, noRoofs, replaced, built, withoutWalls;
    Compare(ctx, 0x7a8958, &RemoveRoofs, 3000, [&](Rng &rng, auto removeRoofs) {
        TwoLists lists(rng);
        cTSUserToolUndoableWall *removedWalls = RemovedWalls(), *builtWalls = BuiltWalls();
        if (Percent(rng, 10)) {
            removedWalls = builtWalls = nullptr;
            lists.others.clear();
        }
        cTSUserToolUndoableRoof *const record = Percent(rng, 90) ? RoofRecord() : nullptr;
        SnapState report;
        const bool announced = rng() % 2 != 0;
        const bool result = removeRoofs(&lists.roofs, &lists.others, record, removedWalls, builtWalls, &report, announced);
        Note("%d", result);
        NoteReport(report);
        removed.Add(result);
        noRoofs.Add(lists.roofs.empty());
        kept.Add(!result && !lists.roofs.empty());
        built.Add(Noted("puts up a 3"));
        replaced.Add(result && Noted("puts up a 3") && Noted("takes it down"));
        withoutWalls.Add(result && !removedWalls && Noted("may go?"));
    });
    fuzz::RequireOccurred(ctx, "roofs were removed", removed.count);
    fuzz::RequireOccurred(ctx, "a wall had to stay", kept.count);
    fuzz::RequireOccurred(ctx, "there was no roof", noRoofs.count);
    fuzz::RequireOccurred(ctx, "a neighbour got walls", built.count);
    fuzz::RequireOccurred(ctx, "walls were removed and built", replaced.count);
    fuzz::RequireOccurred(ctx, "walls were found without a record for them", withoutWalls.count);
}

DIFF_TEST(RoofHelpers_FindAdjoiningRoofs, 0x7a752c)
{
    Tally some, none;
    Compare(ctx, 0x7a752c, &FindAdjoiningRoofs, 3000, [&](Rng &rng, auto find) {
        const TwoLists lists(rng);
        RoofIdSet adjoining;
        std::vector<tArea> areas(rng() % 2, tArea{1.0f, 2.0f, 3.0f, 4.0f}); // appended to
        if (Percent(rng, 20)) adjoining.insert(AnyRoof(rng));
        find(&lists.roofs, &lists.others, &adjoining, &areas);
        for (const int32_t id : adjoining) Note("roof %d", id);
        for (const tArea &area : areas) Note("area %g %g %g %g", area.left, area.top, area.right, area.bottom);
        (adjoining.empty() ? none : some).Add(!lists.roofs.empty() && !lists.others.empty());
    });
    fuzz::RequireOccurred(ctx, "roofs adjoined", some.count);
    fuzz::RequireOccurred(ctx, "no roof adjoined", none.count);
}

// The original's FindAdjoiningRoofs asks this too; ours has no need to.
DIFF_TEST(RoofHelpers_PoolRectContains, 0x19d270)
{
    using nTSWorld::PoolRect;
    const auto original = ctx.Original<bool(__fastcall *)(const PoolRect *, void *, const PoolRect *)>(0x19d270);
    Tally inside, outside;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        Rng rng(seed);
        PoolRect boxes[2];
        for (PoolRect &box : boxes) {
            box.minX = float(rng() % 4);
            box.minY = float(rng() % 4);
            box.maxX = box.minX + float(rng() % 4);
            box.maxY = box.minY + float(rng() % 4);
        }
        const bool contains = original(&boxes[0], nullptr, &boxes[1]);
        ++ctx.cases;
        if (contains != boxes[0].Contains(boxes[1])) ctx.Fail("seed %u: %d", seed, contains);
        (contains ? inside : outside).Add(true);
    }
    fuzz::RequireOccurred(ctx, "a box held the other", inside.count);
    fuzz::RequireOccurred(ctx, "a box did not hold the other", outside.count);
}

namespace {

// The walls found for every type of roof that has some.
struct Found {
    Tally byType[23];
    void Add(const std::vector<int32_t> &roofs, const RoofWallSet &walls)
    {
        if (roofs.size() == 1) byType[RoofById(roofs[0])->mType].Add(!walls.empty());
    }
    void Require(difftest::Context &ctx) const
    {
        static constexpr int kTypes[] = {1, 2, 3, 4, 10, 11, 13, 14, 17, 18, 20, 21};
        for (const int type : kTypes) fuzz::RequireOccurred(ctx, "a roof of each type has walls", byType[type].count);
    }
};

std::vector<int32_t> DrawRoofs(Rng &rng)
{
    if (Percent(rng, 70)) return {AnyRoof(rng)};
    return TwoLists(rng).roofs;
}

std::vector<tArea> DrawAreas(Rng &rng)
{
    std::vector<tArea> areas(rng() % 4);
    for (tArea &area : areas) {
        area.left = float(rng() % 9);
        area.top = float(rng() % 9);
        area.right = area.left + float(rng() % 9);
        area.bottom = area.top + float(rng() % 9);
    }
    return areas;
}

void NoteLocator(const cAppendWallLocator &locator, const RoofWallSet &walls)
{
    Note("the locator %d %d %d", locator.mWalls == &walls, static_cast<void *>(locator.mWorldDB) == &gWorld,
         static_cast<void *>(locator.mRoofs) == &gRoofs);
}

} // namespace

DIFF_TEST(RoofHelpers_CollectRoofWalls, 0x7a74fd)
{
    Found found;
    Compare(ctx, 0x7a74fd, &CollectRoofWalls, 3000, [&](Rng &rng, auto collect) {
        const std::vector<int32_t> roofs = DrawRoofs(rng);
        RoofWallSet walls;
        collect(&roofs, &walls);
        NoteWalls(walls);
        found.Add(roofs, walls);
    });
    found.Require(ctx);
}

DIFF_TEST(RoofHelpers_CollectWallPlaces, 0x7a78a6)
{
    Found found;
    Compare(ctx, 0x7a78a6, &CollectWallPlaces, 3000, [&](Rng &rng, auto collect) {
        const std::vector<int32_t> roofs = DrawRoofs(rng);
        const std::vector<tArea> areas = DrawAreas(rng);
        const RoofIdSet ids(roofs.begin(), roofs.end());
        RoofWallSet walls;
        collect(&ids, &areas, &walls);
        NoteWalls(walls);
        found.Add(roofs, walls);
    });
    found.Require(ctx);
}

DIFF_TEST(RoofHelpers_ForEachRoof, 0x7a16be)
{
    Found found;
    Compare(ctx, 0x7a16be, &ForEachRoof, 3000, [&](Rng &rng, auto forEach) {
        const std::vector<int32_t> roofs = DrawRoofs(rng);
        RoofWallSet walls;
        const cAppendWallLocator after = forEach(roofs.begin(), roofs.end(), cAppendWallLocator(&walls));
        NoteWalls(walls);
        NoteLocator(after, walls);
        found.Add(roofs, walls);
    });
    found.Require(ctx);
}

DIFF_TEST(RoofHelpers_ForEachRoofInSet, 0x7a0d24)
{
    Found found;
    Compare(ctx, 0x7a0d24, &ForEachRoofInSet, 3000, [&](Rng &rng, auto forEach) {
        const std::vector<int32_t> roofs = DrawRoofs(rng);
        const std::vector<tArea> areas = DrawAreas(rng);
        const RoofIdSet ids(roofs.begin(), roofs.end());
        RoofWallSet walls;
        const cAppendValidWallLocator after = forEach(ids.begin(), ids.end(), cAppendValidWallLocator(&areas, &walls));
        NoteWalls(walls);
        NoteLocator(after, walls);
        Note("its areas %d", after.mAreas == &areas);
        found.Add(roofs, walls);
    });
    found.Require(ctx);
}

// ---- putting roofs up ----

DIFF_TEST(RoofHelpers_AddRoof, 0x7a9c73)
{
    Compare(ctx, 0x7a9c73, &AddRoof, 200, [](Rng &rng, auto addRoof) {
        const tRoofObject roof = DrawRoof(rng, 0);
        const nTSWorld::tRoofCorner corner0 = roof.Corner0(), corner1 = roof.Corner1();
        int32_t id = -5;
        cTSUserToolUndoableRoof *const record = Percent(rng, 80) ? RoofRecord() : nullptr;
        const bool announced = rng() % 2 != 0;
        addRoof(&corner0, &corner1, roof.mType, &id, record, announced, float(rng() % 9) * 0.125f, rng());
        Note("id %d", id);
    });
}

namespace {

template <class Ours> void CompareRuns(difftest::Context &ctx, uint32_t rva, Ours ours, const int32_t (&told)[2])
{
    Tally builtRoofWalls, builtPlain, replaced, empty;
    Compare(ctx, rva, ours, 3000, [&](Rng &rng, auto place) {
        const LayerVertex start{DrawCoordinate(rng, false), DrawCoordinate(rng, false), int32_t(rng() % 3)};
        const int32_t direction = Percent(rng, 80) ? told[rng() % 2] : int32_t(rng() % 8);
        const int32_t count = int32_t(rng() % 9) - 1;
        const int32_t roof = AnyRoof(rng);
        const bool isRoofWall = Percent(rng, 70);
        cTSUserToolUndoableWall *const removedWalls = RemovedWallsOrNull(rng);
        place(roof, direction, count, &start, isRoofWall, removedWalls, BuiltWallsOrNull(rng));
        builtRoofWalls.Add(Noted("puts up a 3"));
        builtPlain.Add(Noted("puts up a 1"));
        replaced.Add(Noted("takes it down"));
        empty.Add(count <= 0);
    });
    fuzz::RequireOccurred(ctx, "roof walls were built", builtRoofWalls.count);
    fuzz::RequireOccurred(ctx, "plain walls were built", builtPlain.count);
    fuzz::RequireOccurred(ctx, "walls were replaced", replaced.count);
    fuzz::RequireOccurred(ctx, "the run was empty", empty.count);
}

} // namespace

DIFF_TEST(RoofHelpers_PlaceStraightWalls, 0x7a6f55) { CompareRuns(ctx, 0x7a6f55, &PlaceStraightWalls, {0, 6}); }
DIFF_TEST(RoofHelpers_PlaceDiagonalWalls, 0x7a7231) { CompareRuns(ctx, 0x7a7231, &PlaceDiagonalWalls, {1, 7}); }

DIFF_TEST(RoofHelpers_PlaceGableWalls, 0x7a844e)
{
    Tally built[2];
    Compare(ctx, 0x7a844e, &PlaceGableWalls, 2000, [&](Rng &rng, auto place) {
        const int32_t roof = AnyRoof(rng);
        const bool onHalfTiles = Percent(rng, 20);
        const float minX = DrawCoordinate(rng, false), minY = DrawCoordinate(rng, false);
        const float maxX = minX + DrawCoordinate(rng, onHalfTiles), maxY = minY + DrawCoordinate(rng, onHalfTiles);
        const auto level = int32_t(rng() % 3);
        cTSUserToolUndoableWall *const removedWalls = RemovedWallsOrNull(rng);
        place(roof, minX, maxX, minY, maxY, level, removedWalls, BuiltWallsOrNull(rng));
        built[RoofById(roof)->mRidgeAlongX].Add(Noted("puts up"));
    });
    for (const Tally &walls : built) fuzz::RequireOccurred(ctx, "walls were built for each ridge", walls.count);
}

DIFF_TEST(RoofHelpers_PlaceDiagonalGableWalls, 0x7a7e6c)
{
    Tally built[2];
    Compare(ctx, 0x7a7e6c, &PlaceDiagonalGableWalls, 2000, [&](Rng &rng, auto place) {
        const int32_t roof = AnyRoof(rng);
        cTSUserToolUndoableWall *const removedWalls = RemovedWallsOrNull(rng);
        place(roof, removedWalls, BuiltWallsOrNull(rng));
        built[RoofById(roof)->mRidgeAlongX].Add(Noted("puts up"));
    });
    for (const Tally &walls : built) fuzz::RequireOccurred(ctx, "walls were built for each ridge", walls.count);
}

DIFF_TEST(RoofHelpers_PlaceDiagonalHalfRoofWalls, 0x7a8067)
{
    Tally built[23], other;
    Compare(ctx, 0x7a8067, &PlaceDiagonalHalfRoofWalls, 4000, [&](Rng &rng, auto place) {
        const int32_t id = AnyRoof(rng);
        tRoofObject &roof = *RoofById(id);
        static constexpr int32_t kHalfRoofs[] = {13, 14, 21};
        if (Percent(rng, 70)) roof.mType = kHalfRoofs[rng() % 3];
        cTSUserToolUndoableWall *const removedWalls = RemovedWallsOrNull(rng);
        place(id, removedWalls, BuiltWallsOrNull(rng));
        built[roof.mType].Add(Noted("puts up"));
        other.Add(roof.mType == 10);
    });
    for (const int type : {13, 14, 21}) fuzz::RequireOccurred(ctx, "walls were built for each half roof", built[type].count);
    fuzz::RequireOccurred(ctx, "a roof was not a half one", other.count);
}

DIFF_TEST(RoofHelpers_AreTilesAroundFree, 0x7a7d60)
{
    Tally yes, no;
    Compare(ctx, 0x7a7d60, &AreTilesAroundFree, 2000, [&](Rng &rng, auto areFree) {
        const WorldPoint point{float(int32_t(rng() % 40) - 4) * 0.25f, float(int32_t(rng() % 40) - 4) * 0.25f,
                               int32_t(rng() % 3)};
        const bool result = areFree(&point);
        Note("%d", result);
        (result ? yes : no).Add(true);
    });
    fuzz::RequireOccurred(ctx, "the tiles were free", yes.count);
    fuzz::RequireOccurred(ctx, "a tile was not free", no.count);
}

DIFF_TEST(RoofHelpers_RoofFootprint, 0x8000b0)
{
    Compare(ctx, 0x8000b0, &RoofFootprint, 3000, [](Rng &rng, auto footprint) {
        const float x0 = DrawCoordinate(rng, true), x1 = DrawCoordinate(rng, true);
        const float y0 = DrawCoordinate(rng, true), y1 = DrawCoordinate(rng, true);
        float corners[5][2] = {}; // the last one stays as it is
        footprint(x0, x1, y0, y1, rng() % 24, corners);
        for (const auto &corner : corners) Note("%g %g", corner[0], corner[1]);
    });
}

// ---- the roof tool's cursor ----

DIFF_TEST(RoofHelpers_IsDormer, 0x7a7e44)
{
    const auto original = ctx.Original<decltype(&IsDormer)>(0x7a7e44);
    for (int32_t kind = -2; kind < 40; ++kind) {
        ++ctx.cases;
        if (original(kind) != IsDormer(kind)) ctx.Fail("kind %d", kind);
    }
}

DIFF_TEST(RoofHelpers_AngleOf, 0x7a7b19)
{
    const auto original = ctx.Original<decltype(&AngleOf)>(0x7a7b19);
    for (int32_t direction = -1; direction < 10; ++direction) {
        ++ctx.cases;
        if (Bits(original(direction)) != Bits(AngleOf(direction))) ctx.Fail("direction %d", direction);
    }
}

DIFF_TEST(RoofHelpers_OffsetAcross, 0x7a7b4c)
{
    const auto original = ctx.Original<decltype(&OffsetAcross)>(0x7a7b4c);
    for (int32_t direction = -1; direction < 10; ++direction) {
        for (const float distance : {0.5f, -1.0f, 3.0f}) {
            nGZCompGeom::Vec3 out[2] = {{9.0f, 9.0f, 9.0f}, {9.0f, 9.0f, 9.0f}};
            const bool returned = original(&out[0], direction, distance) == &out[0] &&
                                  OffsetAcross(&out[1], direction, distance) == &out[1];
            ++ctx.cases;
            if (!returned || std::memcmp(&out[0], &out[1], sizeof out[0]) != 0)
                ctx.Fail("direction %d, distance %g", direction, distance);
        }
    }
}
