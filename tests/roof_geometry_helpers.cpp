// Differential tests for the roof tools' previews, their size rules and the auto roof tool (src/world/RoofGeometryHelpers.h,
// lane 261226r), on the lot of tests/roof_geometry_helpers_fx.h.
//
// 0x7ffe91 is the rest of 0x7ffe30, which Ghidra takes for a function; RoofGeometry_RoofOutline runs both.
//
// 0x7a54cf narrowed: odd sizes of 3 and more; a preview has a vertex at each half tile of a roof a tile long at least.
// 0x7a7aea narrowed: the scan's column is at most one past the marked box; FindRects (0x7a58d2) sets no other.
#include "roof_geometry_helpers_fx.h"

#include "sg/RoofFaces.h" // RoofKindIsDiagonal
#include "world/RoofPreview.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"

namespace {

using namespace geometryfx;

// The code of one of our members, called like the original's.
template <class Function, class Member> Function CodeOfMember(Member member)
{
    return reinterpret_cast<Function>(shape::MemberCode(member));
}

float DrawQuarters(Rng &rng, uint32_t count) { return float(rng() % count) * 0.25f; }

struct Heights {
    uint32_t columns, rows;
    std::vector<float> values;

    explicit Heights(Rng &rng) : columns(3 + rng() % 5 * 2), rows(3 + rng() % 5 * 2), values(columns * rows) {}
};

// The heights of the shape, by `build`, or any small steps.
template <class Build> Heights DrawHeights(Rng &rng, Build build)
{
    Heights heights(rng);
    if (Percent(rng, 60)) {
        build(heights);
    } else {
        for (float &height : heights.values) height = DrawQuarters(rng, 5);
    }
    return heights;
}

} // namespace

// ---- the rules ----

DIFF_TEST(RoofGeometry_IsWithinSizeLimit, 0x7a7e09)
{
    uint32_t within = 0, tooLarge = 0;
    CompareGeometry(ctx, 0x7a7e09, &IsWithinSizeLimit, 2000, [&](Rng &rng, auto isWithin) {
        float corners[2][2];
        for (auto &corner : corners) {
            for (float &at : corner) at = float(rng() % 129) * 0.5f;
        }
        if (Percent(rng, 10)) { // the limit itself: 46 by 40
            corners[0][0] = corners[1][0] + 46.0f;
            corners[0][1] = corners[1][1] - 40.0f;
        }
        const bool result = isWithin(corners[0], corners[1]);
        Note("%d", result);
        ++(result ? within : tooLarge);
    });
    fuzz::RequireOccurred(ctx, "a roof within the limit", within);
    fuzz::RequireOccurred(ctx, "one too large", tooLarge);
}

DIFF_TEST(RoofGeometry_IsDiamond, 0x7e20a0)
{
    uint32_t diamonds = 0, others = 0;
    CompareGeometry(ctx, 0x7e20a0, &IsDiamond, 3000, [&](Rng &rng, auto isDiamond) {
        const uint32_t x0 = rng() % 6, x1 = rng() % 6, y0 = rng() % 6, y1 = rng() % 6;
        const bool result = isDiamond(x0, x1, y0, y1);
        Note("%d", result);
        ++(result ? diamonds : others);
    });
    fuzz::RequireOccurred(ctx, "a diamond", diamonds);
    fuzz::RequireOccurred(ctx, "no diamond", others);
}

DIFF_TEST(RoofGeometry_RoofOutline, 0x7ffe30)
{
    uint32_t missing = 0, diagonal = 0, straight = 0;
    CompareGeometry(ctx, 0x7ffe30, &RoofOutline, 3000, [&](Rng &rng, auto outline) {
        const int32_t id = kFirstRoofId + int32_t(rng() % 7);
        float corners[4][2] = {};
        const bool isThere = outline(id, corners);
        Note("%d", isThere);
        for (const auto &corner : corners) Note("%x %x", Word(corner[0]), Word(corner[1]));
        const tRoofObject *const roof = StoreyFakes::GetRoof(nullptr, nullptr, id);
        ++(!roof ? missing : nTSSG::RoofKindIsDiagonal(uint32_t(roof->mType)) ? diagonal : straight);
    });
    fuzz::RequireOccurred(ctx, "no such roof", missing);
    fuzz::RequireOccurred(ctx, "a diagonal roof", diagonal);
    fuzz::RequireOccurred(ctx, "a straight roof", straight);
}

// ---- the vertices ----

DIFF_TEST(RoofGeometry_AddStraightVertices, 0x7a2ee1)
{
    CompareGeometry(ctx, 0x7a2ee1, &AddStraightVertices, 300, [](Rng &rng, auto add) {
        const Heights heights = DrawHeights(rng, [](Heights &) {});
        const float cornerX = DrawQuarters(rng, 80), cornerY = DrawQuarters(rng, 80);
        const float originX = DrawQuarters(rng, 80), originY = DrawQuarters(rng, 80), originZ = DrawQuarters(rng, 80);
        add(&heights.values, Mesh(), heights.columns, heights.rows, cornerX, cornerY, originX, originY, originZ,
            float(rng() % 4) * 0.3f);
    });
}

DIFF_TEST(RoofGeometry_AddDiagonalVertices, 0x7a2d6a)
{
    CompareGeometry(ctx, 0x7a2d6a, &AddDiagonalVertices, 300, [](Rng &rng, auto add) {
        const Heights heights = DrawHeights(rng, [](Heights &) {});
        alignas(nTSWorld::cBaseDiagonalRoof) uint8_t storage[sizeof(nTSWorld::cBaseDiagonalRoof)] = {};
        auto *const roof = reinterpret_cast<nTSWorld::cBaseDiagonalRoof *>(storage);
        for (auto &corner : roof->mCorner) corner[0] = DrawQuarters(rng, 80), corner[1] = DrawQuarters(rng, 80);
        const float originX = DrawQuarters(rng, 80), originY = DrawQuarters(rng, 80), originZ = DrawQuarters(rng, 80);
        add(roof, &heights.values, Mesh(), heights.columns, heights.rows, originX, originY, originZ, float(rng() % 4) * 0.3f);
    });
}

DIFF_TEST(RoofGeometry_BuildMansardHeights, 0x7a54cf)
{
    CompareGeometry(ctx, 0x7a54cf, &BuildMansardHeights, 300, [](Rng &rng, auto build) {
        const uint32_t xs = 3 + rng() % 12 * 2, ys = 3 + rng() % 12 * 2;
        std::vector<float> heights(xs * ys + 1, 99.0f); // the last one is not the grid's
        build(xs, ys, &heights);
        for (const float height : heights) Note("%x", Word(height));
    });
}

// ---- the faces ----

DIFF_TEST(RoofGeometry_AddGableFaces, 0x7a5968)
{
    CompareGeometry(ctx, 0x7a5968, &AddGableFaces, 400, [](Rng &rng, auto add) {
        const bool ridgeAlongX = rng() % 2 != 0;
        const Heights heights = DrawHeights(rng, [&](Heights &grid) {
            nTSWorld::BuildGableHeights(grid.columns, grid.rows, ridgeAlongX, &grid.values, true);
        });
        const bool spansLargerHalf = rng() % 2 != 0, isPagoda = rng() % 2 != 0;
        const uint32_t firstVertex = rng() % 1000, firstNormal = rng() % 3;
        add(&heights.values, Mesh(), heights.columns, heights.rows, ridgeAlongX, spansLargerHalf, firstVertex, firstNormal,
            isPagoda);
        NoteMeshReferences();
    });
}

DIFF_TEST(RoofGeometry_AddHalfGableFaces, 0x7a5d29)
{
    CompareGeometry(ctx, 0x7a5d29, &AddHalfGableFaces, 400, [](Rng &rng, auto add) {
        const bool ridgeAlongX = rng() % 2 != 0, risesX = rng() % 2 != 0, risesY = rng() % 2 != 0;
        const Heights heights = DrawHeights(rng, [&](Heights &grid) {
            nTSWorld::BuildHalfGableHeights(grid.columns, grid.rows, ridgeAlongX, &grid.values, risesX, risesY, false);
        });
        const bool isPagoda = rng() % 2 != 0;
        const uint32_t firstVertex = rng() % 1000, normal = rng() % 3;
        add(&heights.values, Mesh(), heights.columns, heights.rows, ridgeAlongX, firstVertex, normal, isPagoda, risesX, risesY);
        NoteMeshReferences();
    });
}

DIFF_TEST(RoofGeometry_AddHippedFaces, 0x7a6422)
{
    CompareGeometry(ctx, 0x7a6422, &AddHippedFaces, 400, [](Rng &rng, auto add) {
        const Heights heights = DrawHeights(rng, [](Heights &grid) {
            roofpreview::BuildHipHeights(grid.columns, grid.rows, 0, &grid.values);
        });
        const bool isPagoda = rng() % 2 != 0;
        const uint32_t firstVertex = rng() % 1000, firstNormal = rng() % 3;
        add(&heights.values, Mesh(), heights.columns, heights.rows, firstVertex, firstNormal, isPagoda);
        NoteMeshReferences();
    });
}

DIFF_TEST(RoofGeometry_AddHalfHippedFaces, 0x7a60d7)
{
    CompareGeometry(ctx, 0x7a60d7, &AddHalfHippedFaces, 400, [](Rng &rng, auto add) {
        const bool alongX = rng() % 2 != 0, risesX = rng() % 2 != 0, risesY = rng() % 2 != 0;
        const Heights heights = DrawHeights(rng, [&](Heights &grid) {
            roofpreview::BuildHalfHipHeights(grid.columns, grid.rows, alongX, &grid.values, risesX, risesY);
        });
        const uint32_t firstVertex = rng() % 1000, firstNormal = rng() % 3;
        add(&heights.values, Mesh(), heights.columns, heights.rows, rng(), risesX, risesY, firstVertex, firstNormal);
        NoteMeshReferences();
    });
}

DIFF_TEST(RoofGeometry_AddMansardFaces, 0x7a6934)
{
    CompareGeometry(ctx, 0x7a6934, &AddMansardFaces, 400, [](Rng &rng, auto add) {
        const Heights heights = DrawHeights(rng, [](Heights &grid) {
            BuildMansardHeights(grid.columns, grid.rows, &grid.values);
        });
        const uint32_t firstVertex = rng() % 1000, firstNormal = rng() % 3;
        add(&heights.values, Mesh(), heights.columns, heights.rows, firstVertex, firstNormal);
        NoteMeshReferences();
    });
}

namespace {

void CompareSides(difftest::Context &ctx, uint32_t rva, uint32_t(__cdecl *ours)(const float *), uint32_t sides)
{
    std::vector<uint32_t> seen(sides);
    CompareGeometry(ctx, rva, ours, 1000, [&](Rng &rng, auto sideOf) {
        const float normal[3] = {DrawQuarters(rng, 9) - 1.0f, DrawQuarters(rng, 9) - 1.0f, 1.0f};
        const uint32_t side = sideOf(normal);
        Note("%u", side);
        if (side < sides) ++seen[side];
    });
    for (const uint32_t count : seen) fuzz::RequireOccurred(ctx, "each side", count);
}

} // namespace

DIFF_TEST(RoofGeometry_HipSide, 0x7a8666) { CompareSides(ctx, 0x7a8666, &HipSide, 4); }
DIFF_TEST(RoofGeometry_MansardSide, 0x7a869e) { CompareSides(ctx, 0x7a869e, &MansardSide, 5); }

DIFF_TEST(RoofGeometry_RandomBit, 0x7a9f4b)
{
    CompareGeometry(ctx, 0x7a9f4b, &RandomBit, 200, [](Rng &, auto randomBit) {
        for (int i = 0; i < 20; ++i) Note("%d", randomBit());
    });
}

// ---- the round previews ----

DIFF_TEST(RoofGeometry_BuildCone, 0x7a3e9a)
{
    CompareGeometry(ctx, 0x7a3e9a, &BuildCone, 120, [](Rng &rng, auto build) {
        const float radius = 0.5f + DrawQuarters(rng, 30), slope = float(1 + rng() % 12) * 0.1f;
        const float height = radius * slope;
        const float x = DrawQuarters(rng, 80), y = DrawQuarters(rng, 80), z = DrawQuarters(rng, 80);
        build(radius, height, Mesh(), x, y, z, 3 + rng() % 14, slope);
    });
}

DIFF_TEST(RoofGeometry_BuildDome, 0x7a445f)
{
    CompareGeometry(ctx, 0x7a445f, &BuildDome, 120, [](Rng &rng, auto build) {
        const float radius = 0.5f + DrawQuarters(rng, 16);
        const float x = DrawQuarters(rng, 80), y = DrawQuarters(rng, 80), z = DrawQuarters(rng, 80);
        build(radius, Mesh(), x, y, z, 3 + rng() % 14);
    });
}

DIFF_TEST(RoofGeometry_BuildOctagon, 0x7a4a70)
{
    CompareGeometry(ctx, 0x7a4a70, &BuildOctagon, 120, [](Rng &rng, auto build) {
        const float width = float(1 + rng() % 24) * 0.5f, height = width * float(1 + rng() % 8) * 0.1f;
        const float x = DrawQuarters(rng, 80), y = DrawQuarters(rng, 80), z = DrawQuarters(rng, 80);
        build(height, width, Mesh(), x, y, z);
    });
}

// ---- the plan ----

DIFF_TEST(RoofGeometry_TileRectAspect, 0x7a3e51)
{
    using Aspect = float(__thiscall *)(const TileRect *);
    CompareGeometry(ctx, 0x7a3e51, CodeOfMember<Aspect>(&TileRect::Aspect), 1000, [](Rng &rng, auto aspect) {
        const int32_t x = int32_t(rng() % 20), y = int32_t(rng() % 20);
        const TileRect rect{x, y, x + int32_t(rng() % 8), y + int32_t(rng() % 8), 0};
        Note("%x", Word(aspect(&rect)));
    });
}

DIFF_TEST(RoofGeometry_TileRectOrder, 0x7a2b61)
{
    using Before = bool(__thiscall *)(const TileRectOrder *, const TileRect *, const TileRect *);
    uint32_t before = 0;
    CompareGeometry(ctx, 0x7a2b61, CodeOfMember<Before>(&TileRectOrder::operator()), 3000, [&](Rng &rng, auto isBefore) {
        const TileRectOrder order;
        TileRect rects[2];
        for (TileRect &rect : rects) {
            for (int32_t *each : {&rect.x0, &rect.y0, &rect.x1, &rect.y1, &rect.lastRow}) *each = int32_t(rng() % 2);
        }
        const bool result = isBefore(&order, &rects[0], &rects[1]);
        Note("%d", result);
        before += result;
    });
    fuzz::RequireOccurred(ctx, "a rectangle before the other", before);
}

DIFF_TEST(RoofGeometry_PlanConstructor, 0x7a212a)
{
    using Construct = cAutoRoofPlan *(__thiscall *)(void *, int32_t, int32_t);
    struct Ours {
        static cAutoRoofPlan *__fastcall Construct(void *at, void *, int32_t width, int32_t height)
        {
            return new (at) cAutoRoofPlan(width, height);
        }
    };
    CompareGeometry(ctx, 0x7a212a, reinterpret_cast<Construct>(&Ours::Construct), 200, [](Rng &rng, auto construct) {
        alignas(cAutoRoofPlan) uint8_t storage[sizeof(cAutoRoofPlan)];
        std::fill(std::begin(storage), std::end(storage), uint8_t(0xcd));
        cAutoRoofPlan *const plan = construct(storage, 1 + int32_t(rng() % 14), 1 + int32_t(rng() % 14));
        Note("%d, %zu tiles", static_cast<void *>(plan) == storage, MembersOf(*plan).tiles.size());
        NotePlan(*plan);
        plan->~cAutoRoofPlan();
    });
}

DIFF_TEST(RoofGeometry_PlanDestructor, 0x7a2b20)
{
    using Destroy = void(__thiscall *)(cAutoRoofPlan *);
    struct Ours {
        static void __fastcall Destroy(cAutoRoofPlan *plan, void *) { plan->~cAutoRoofPlan(); }
    };
    CompareGeometry(ctx, 0x7a2b20, reinterpret_cast<Destroy>(&Ours::Destroy), 200, [](Rng &rng, auto destroy) {
        difftest::AllocationCounter counter;
        alignas(cAutoRoofPlan) uint8_t storage[sizeof(cAutoRoofPlan)];
        auto *const plan = new (storage) cAutoRoofPlan(1 + int32_t(rng() % 14), 1 + int32_t(rng() % 14));
        const TileRect rects[] = {{0, 0, 1, 2, 0}, {1, 0, 3, 2, 0}, {2, 2, 3, 4, 0}};
        MembersOf(*plan).finished.insert(rects, rects + rng() % 4);
        MembersOf(*plan).open.insert(rects, rects + rng() % 4);
        destroy(plan);
        const long long left = counter.Blocks();
        counter.Stop();
        Note("%lld blocks left", left);
    });
}

DIFF_TEST(RoofGeometry_PlanMark, 0x7a8b89)
{
    using Mark = void(__thiscall *)(cAutoRoofPlan *, int32_t, int32_t, int32_t);
    struct Ours {
        static void __fastcall Mark(cAutoRoofPlan *plan, void *, int32_t x, int32_t y, int32_t quadrants)
        {
            plan->Mark(x, y, int8_t(quadrants));
        }
    };
    CompareGeometry(ctx, 0x7a8b89, reinterpret_cast<Mark>(&Ours::Mark), 500, [](Rng &rng, auto mark) {
        cAutoRoofPlan plan(1 + int32_t(rng() % 14), 1 + int32_t(rng() % 14));
        for (uint32_t count = rng() % 12; count > 0; --count) {
            const auto x = int32_t(rng() % uint32_t(MembersOf(plan).width)), y = int32_t(rng() % uint32_t(MembersOf(plan).height));
            mark(&plan, x, y, int32_t(1 << rng() % 4));
        }
        NotePlan(plan);
    });
}

namespace {

using ScanRow = int32_t(__thiscall *)(const cAutoRoofPlan *, int32_t);

void CompareScan(difftest::Context &ctx, uint32_t rva, int32_t (cAutoRoofPlan::*ours)(int32_t) const)
{
    CompareGeometry(ctx, rva, CodeOfMember<ScanRow>(ours), 1000, [](Rng &rng, auto scan) {
        cAutoRoofPlan plan = DrawPlan(rng);
        PlanMembers &members = MembersOf(plan);
        members.scanColumn = int32_t(rng() % uint32_t(members.maxX + 2));
        for (int32_t row = 0; row < members.height; ++row) Note("%d", scan(&plan, row));
        NotePlan(plan);
    });
}

} // namespace

DIFF_TEST(RoofGeometry_PlanFirstMarked, 0x7a78d7) { CompareScan(ctx, 0x7a78d7, &cAutoRoofPlan::FirstMarked); }
DIFF_TEST(RoofGeometry_PlanNextMarked, 0x7a7abb) { CompareScan(ctx, 0x7a7abb, &cAutoRoofPlan::NextMarked); }
DIFF_TEST(RoofGeometry_PlanEndOfRun, 0x7a7aea) { CompareScan(ctx, 0x7a7aea, &cAutoRoofPlan::EndOfRun); }

namespace {

// Goes along the rows of the plan like FindRects, with these for its steps.
template <class AddRun, class CloseRects> void ScanRows(cAutoRoofPlan &plan, AddRun addRun, CloseRects closeRects)
{
    PlanMembers &members = MembersOf(plan);
    for (int32_t row = members.minY; row <= members.maxY; ++row) {
        members.scanRow = row;
        for (int32_t x = plan.FirstMarked(row); x != -1; x = plan.NextMarked(row)) {
            members.scanColumn = x;
            const int32_t end = plan.EndOfRun(row);
            const TileRect run{x, row, end, row + 1, row};
            addRun(&plan, &run);
            members.scanColumn = end;
        }
        closeRects(&plan);
    }
}

} // namespace

DIFF_TEST(RoofGeometry_PlanAddRun, 0x7a31c6)
{
    using AddRun = void(__thiscall *)(cAutoRoofPlan *, const TileRect *);
    CompareGeometry(ctx, 0x7a31c6, CodeOfMember<AddRun>(&cAutoRoofPlan::AddRun), 1500, [](Rng &rng, auto addRun) {
        cAutoRoofPlan plan = DrawPlan(rng);
        ScanRows(
            plan,
            [&](cAutoRoofPlan *self, const TileRect *run) {
                addRun(self, run);
                NoteRects("open", MembersOf(*self).open);
            },
            [](cAutoRoofPlan *self) { self->CloseRects(); });
        NotePlan(plan);
    });
}

DIFF_TEST(RoofGeometry_PlanCloseRects, 0x7a8599)
{
    using CloseRects = void(__thiscall *)(cAutoRoofPlan *);
    CompareGeometry(ctx, 0x7a8599, CodeOfMember<CloseRects>(&cAutoRoofPlan::CloseRects), 1000, [](Rng &rng, auto closeRects) {
        cAutoRoofPlan plan = DrawPlan(rng);
        ScanRows(
            plan, [](cAutoRoofPlan *self, const TileRect *run) { self->AddRun(run); },
            [&](cAutoRoofPlan *self) {
                closeRects(self);
                NotePlan(*self);
            });
    });
}

DIFF_TEST(RoofGeometry_PlanFinishRects, 0x7a8555)
{
    using FinishRects = void(__thiscall *)(cAutoRoofPlan *);
    CompareGeometry(ctx, 0x7a8555, CodeOfMember<FinishRects>(&cAutoRoofPlan::FinishRects), 1000, [](Rng &rng, auto finish) {
        cAutoRoofPlan plan = DrawPlan(rng);
        ScanRows(
            plan, [](cAutoRoofPlan *self, const TileRect *run) { self->AddRun(run); },
            [](cAutoRoofPlan *self) { self->CloseRects(); });
        finish(&plan);
        NotePlan(plan);
    });
}

DIFF_TEST(RoofGeometry_PlanFindRects, 0x7a58d2)
{
    using FindRects = void(__thiscall *)(cAutoRoofPlan *);
    uint32_t several = 0;
    CompareGeometry(ctx, 0x7a58d2, CodeOfMember<FindRects>(&cAutoRoofPlan::FindRects), 1500, [&](Rng &rng, auto find) {
        cAutoRoofPlan plan = DrawPlan(rng);
        find(&plan);
        NotePlan(plan);
        several += plan.Rects().size() > 3;
    });
    fuzz::RequireOccurred(ctx, "more than three rectangles", several);
}

DIFF_TEST(RoofGeometry_PlanDropLongRects, 0x7a86e1)
{
    using DropLongRects = void(__thiscall *)(cAutoRoofPlan *, float);
    uint32_t dropped = 0;
    CompareGeometry(ctx, 0x7a86e1, CodeOfMember<DropLongRects>(&cAutoRoofPlan::DropLongRects), 1500, [&](Rng &rng, auto drop) {
        cAutoRoofPlan plan = DrawPlan(rng);
        plan.FindRects();
        const size_t before = plan.Rects().size();
        drop(&plan, 1.0f + DrawQuarters(rng, 9));
        NotePlan(plan);
        dropped += plan.Rects().size() < before;
    });
    fuzz::RequireOccurred(ctx, "a rectangle left out", dropped);
}

DIFF_TEST(RoofGeometry_PlanLayFloors, 0x7a3dc6)
{
    using LayFloors = void(__thiscall *)(cAutoRoofPlan *, int32_t, cTSUserToolUndoableRoof *, cTSUserToolUndoableFloorPattern *);
    CompareGeometry(ctx, 0x7a3dc6, CodeOfMember<LayFloors>(&cAutoRoofPlan::LayFloors), 500, [](Rng &rng, auto layFloors) {
        cAutoRoofPlan plan = DrawPlan(rng);
        layFloors(&plan, int32_t(rng() % 5), RoofRecord(), Floors());
    });
}

DIFF_TEST(RoofGeometry_RoofTypeFor, 0x7a8b39)
{
    using RoofTypeFor = int32_t(__stdcall *)(int32_t, const TileRect *);
    struct Ours {
        static int32_t __stdcall RoofTypeFor(int32_t kind, const TileRect *rect)
        {
            return cAutoRoofPlan::RoofTypeFor(kind, *rect);
        }
    };
    CompareGeometry(ctx, 0x7a8b39, static_cast<RoofTypeFor>(&Ours::RoofTypeFor), 1000, [](Rng &rng, auto typeFor) {
        const int32_t x = int32_t(rng() % 20), y = int32_t(rng() % 20);
        const TileRect rect{x, y, x + 1 + int32_t(rng() % 3), y + 1 + int32_t(rng() % 3), 0};
        Note("%d", typeFor(int32_t(rng() % 7), &rect));
    });
}

DIFF_TEST(RoofGeometry_RoofDeckPattern, 0x800310)
{
    CompareGeometry(ctx, 0x800310, &RoofDeckPattern, 100, [](Rng &, auto pattern) { Note("%s", pattern()); });
}

// ---- the auto roof tool ----

DIFF_TEST(RoofGeometry_MarkRoom, 0x7a3bfc)
{
    uint32_t marked = 0;
    CompareGeometry(ctx, 0x7a3bfc, &MarkRoom, 1000, [&](Rng &rng, auto markRoom) {
        cAutoRoofPlan plan(gStorey.width, gStorey.height);
        gStorey.rooms.push_back(DrawRoom(rng, 30));
        markRoom(gStorey.rooms[rng() % gStorey.rooms.size()].id, &plan);
        NotePlan(plan);
        const std::vector<int8_t> &tiles = MembersOf(plan).tiles;
        marked += std::any_of(tiles.begin(), tiles.end(), [](int8_t tile) { return tile != 0; });
    });
    fuzz::RequireOccurred(ctx, "a tile marked", marked);
}

DIFF_TEST(RoofGeometry_PlaceAutoRoof, 0x7a6c69)
{
    uint32_t roofs = 0, floors = 0, walls = 0;
    CompareGeometry(ctx, 0x7a6c69, &PlaceAutoRoof, 1500, [&](Rng &rng, auto place) {
        place(1 + int32_t(rng() % 4), 1 + int32_t(rng() % 5), RoofRecord(), RemovedWalls(), BuiltWalls(), Floors());
        const auto noted = [](const char *text) {
            return std::any_of(gNotes.begin(), gNotes.end(),
                               [&](const std::string &note) { return note.find(text) != std::string::npos; });
        };
        roofs += noted("adds roof");
        floors += noted("floors");
        walls += noted("puts up");
    });
    fuzz::RequireOccurred(ctx, "roofs", roofs);
    fuzz::RequireOccurred(ctx, "floors", floors);
    fuzz::RequireOccurred(ctx, "gable walls", walls);
}
