// Differential tests for nTSWorld::cBaseRoofType's own slots and its cell helpers (lane 261116a, row LT3c;
// src/world/cBaseRoofType.{h,cpp}). The fixture is tests/world_roof_fixture.h: both sides on 0x50-byte objects with the
// same bytes, carrying a copy of the image's vtable 0xe03c98 whose slots 15 and 20 are logging fakes (the slots the members
// call on `this`), and at +8 a roof object whose vtable's slots 0 / 1 (the vertex counts) are logging fakes. The original
// runs at its RVA, ours through our members on the other object.
#include "roof_type_code.h"
#include "world_roof_fixture.h"

#include "free_recorder.h"
#include "code_patch.h"
#include "vt_pairs.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_tRoofObject_vftable=??_7tRoofObject@nTSWorld@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cBaseRoofType_vftable=??_7cBaseRoofType@nTSWorld@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cBaseRoofType_roof_vftable=??_7cBaseRoofType@nTSWorld@@6BtRoofObject@1@@")
extern "C" const void *const ts2_tRoofObject_vftable[];
extern "C" const void *const ts2_cBaseRoofType_vftable[];
extern "C" const void *const ts2_cBaseRoofType_roof_vftable[];

namespace {

// The roof classes' compiler tables, paired with the game's.
const vtpair::Entry kRoofTypePairs[] = {
    {"tRoofObject", 0xe03c8c, [] { return static_cast<const void *>(ts2_tRoofObject_vftable); }},
    {"cBaseRoofType", 0xe03c98, [] { return static_cast<const void *>(ts2_cBaseRoofType_vftable); }},
    {"cBaseRoofType_roof", 0xe03cf0, [] { return static_cast<const void *>(ts2_cBaseRoofType_roof_vftable); }},
};
REGISTER_VT_PAIRS(kRoofTypePairs);

} // namespace

namespace {

using nTSWorld::tRoofTriangle;

uint8_t gContains = 0; // slot 15's answer

bool __fastcall FakeContains(void *self, void *, float x, float y)
{
    Log(15, self, Bits(x), Bits(y));
    return gContains != 0;
}

// The world database and the framework that hands it out (the service cell 0x10c9378, slot 5).
void *gDBVTable[64] = {};
void *gDB = gDBVTable;
void *gFrameworkVTable[8] = {};
void *gFramework = gFrameworkVTable;
float gElevation = 0;

bool __fastcall FrameworkGetService(void *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    Log(200 + 5, self, cls, iid);
    *out = &gDB;
    return true;
}
uint32_t __fastcall DBRelease(void *self, void *) { Log(300 + 2, self); return 1; }
float __fastcall DBElevation(void *self, void *, const uint32_t *tile)
{
    Log(300 + 62, self, tile[0], tile[1], tile[2], tile[3]);
    return gElevation;
}

void InitFakes(difftest::Context &ctx)
{
    std::memcpy(gTypeVTable, ctx.image.At(cBaseRoofType::kVTable), sizeof gTypeVTable);
    gTypeVTable[15] = reinterpret_cast<void *>(&FakeContains);
    gTypeVTable[20] = reinterpret_cast<void *>(&FakeVertexHeight);
    gFrameworkVTable[5] = reinterpret_cast<void *>(&FrameworkGetService);
    gDBVTable[2] = reinterpret_cast<void *>(&DBRelease);
    gDBVTable[62] = reinterpret_cast<void *>(&DBElevation);
}

} // namespace

// Slot 9 (interpolated height) and slot 10 (the vertex's height): random roofs, points around the extents with the
// margins, both x87 precisions. Compared: the result's bits, slot 20's calls (receiver and arguments), the object.
// Slot 20's heights include NaN pairs (with weights of 0 and 1 too, on the grid). Paths counted: outside, and each of the
// four triangles (cell parity, which side of the cell's diagonal).
DIFF_TEST(BaseRoofType_InterpolatedHeight, 0x7fbb90)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543301);
    auto orig9 = ctx.Original<float(__thiscall *)(void *, float, float, float)>(0x7fbb90);
    auto orig10 = ctx.Original<float(__thiscall *)(void *, float, float, float)>(0x7f7e70);
    int paths9[5] = {}, paths10[2] = {};
    for (int i = 0; i < 60000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        Object o[2];
        RandomObject(rng, o[0]);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        for (float &h : gVertexHeights) h = RandomHeight(rng);
        const tRoofObject &roof = o[0].Roof();
        const float margin = RandomMargin(rng);
        const float x = Around(rng, roof.GetMinX(), roof.GetMaxX(), margin);
        const float y = Around(rng, roof.GetMinY(), roof.GetMaxY(), margin);
        const bool cell = (i & 2) != 0;
        auto orig = cell ? orig10 : orig9;
        float r[2];
        Run run0 = Logged(o[0], [&] { r[0] = orig(o[0].raw, x, y, margin); });
        Run run1 = Logged(o[1], [&] {
            r[1] = cell ? o[1].Ours()->cBaseRoofType::CellHeight(x, y, margin) : o[1].Ours()->cBaseRoofType::InterpolatedHeight(x, y, margin);
        });
        ++ctx.cases;
        if (Bits(r[0]) != Bits(r[1]) || !SameRuns(run0, run1) || std::memcmp(&o[0], &o[1], sizeof o[0]) != 0)
            ctx.Fail("%s x %08x y %08x margin %08x: original %08x (%d calls), ours %08x (%d calls)",
                     cell ? "vf10" : "vf9", Bits(x), Bits(y), Bits(margin), Bits(r[0]), run0.count, Bits(r[1]), run1.count);
        if (cell) {
            ++paths10[run0.count == 0 ? 0 : 1];
        } else if (run0.count == 0) {
            ++paths9[0];
        } else {
            const float fx = x - roof.GetMinX(), fy = y - roof.GetMinY();
            const float px = fx * 2 - std::floor(fx * 2), py = fy * 2 - std::floor(fy * 2);
            const bool odd = ((run0.calls[0].a + run0.calls[0].b) & 1) != 0;
            ++paths9[1 + (odd ? 2 : 0) + (odd ? (px + py > 1) : (py < px))];
        }
    }
    CheckCounts(ctx, "vf9", paths9, 5);
    CheckCounts(ctx, "vf10", paths10, 2);
}

// The triangle test 0x7fdd10 on random triangles (built by the four builders, or any floats) and points around them
// (inside, on an edge or a corner, outside, NaN), with and without weights: the result and the whole record. The four
// builders on random records: the record and the returned pointer.
DIFF_TEST(RoofTriangle_Test, 0x7fdd10)
{
    std::mt19937 rng(0x4c543302);
    auto test = ctx.Original<bool(__thiscall *)(void *, const float *, bool)>(0x7fdd10);
    using BuildFn = tRoofTriangle *(__thiscall *)(void *);
    const uint32_t kBuilders[] = {0x7f4d70, 0x7f4e20, 0x7f5660, 0x7f5710};
    using OurBuild = tRoofTriangle *(tRoofTriangle::*)();
    const OurBuild kOurs[] = {&tRoofTriangle::BuildDiagonalUpperLeft, &tRoofTriangle::BuildDiagonalLowerRight,
                              &tRoofTriangle::BuildAntiLowerLeft, &tRoofTriangle::BuildAntiUpperRight};
    int outcomes[3] = {};
    for (int i = 0; i < 60000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        tRoofTriangle t[2];
        for (size_t k = 0; k < sizeof t[0]; ++k) reinterpret_cast<uint8_t *>(&t[0])[k] = static_cast<uint8_t>(rng());
        std::memcpy(&t[1], &t[0], sizeof t[0]);
        const int b = static_cast<int>(rng() % 5);
        if (b < 4) {
            tRoofTriangle *r0 = ctx.Original<BuildFn>(kBuilders[b])(&t[0]);
            tRoofTriangle *r1 = (t[1].*kOurs[b])();
            ++ctx.cases;
            if (r0 != &t[0] || r1 != &t[1] || std::memcmp(&t[0], &t[1], sizeof t[0]) != 0)
                ctx.Fail("builder 0x%x: records or results differ", kBuilders[b]);
        } else {
            for (int k = 0; k < 18; ++k) {
                float v = rng() % 3 == 0 ? RandomHeight(rng) : static_cast<float>(static_cast<int32_t>(rng() % 9) - 4) * 0.25f;
                reinterpret_cast<float *>(&t[0])[k] = v;
            }
            std::memcpy(&t[1], &t[0], sizeof t[0]);
        }
        float point[2];
        for (float &p : point) {
            switch (rng() % 6) {
            case 0: p = static_cast<float>(rng() % 5) * 0.125f; break;      // on the cell's grid (edges, corners)
            case 1: p = SpecialFloat(rng); break;
            case 2: p = std::nextafter(static_cast<float>(rng() % 3) * 0.25f, rng() % 2 ? 1.0f : -1.0f); break;
            default: p = static_cast<float>(rng() % 1201) / 2000.0f - 0.05f; break;
            }
        }
        const bool weights = rng() % 4 != 0;
        const bool o = test(&t[0], point, weights);
        const bool u = t[1].Test(point, weights);
        ++ctx.cases;
        ++outcomes[o ? (weights ? 2 : 1) : 0];
        if (o != u || std::memcmp(&t[0], &t[1], sizeof t[0]) != 0)
            ctx.Fail("triangle %d point %08x %08x weights %d: original %d, ours %d (or the records differ)", b,
                     Bits(point[0]), Bits(point[1]), weights, o, u);
    }
    CheckCounts(ctx, "Test", outcomes, 3);

    // The near-zero window's edge (lane 261116b): one edge's side exactly k smallest-float steps from zero, k from
    // 31 - 80 to 31 + 80 (the window ends 31 steps above zero; below zero every side passes), on each of the three edges,
    // the other two sides -1, with and without weights, both precisions. The point is the origin and each edge's normal
    // is along x or y, its point -side away along it (the other coordinate any small value): the products and the sum are
    // exact at both precisions, so the side is the float chosen. Compared: the result and the whole record.
    int window[2][2] = {}; // [k above the window][result]
    for (int32_t k = 31 - 80; k <= 31 + 80; ++k) {
        for (int edge = 0; edge < 3; ++edge) {
            for (int precision = 0; precision < 2; ++precision) {
                difftest::X87Precision pc(precision ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
                tRoofTriangle t[2];
                for (int f = 0; f < 21; ++f) reinterpret_cast<float *>(&t[0])[f] = RandomHeight(rng);
                for (int e = 0; e < 3; ++e) {
                    const float side = e == edge ? FromBits(k < 0 ? 0x80000000u | static_cast<uint32_t>(-k) : static_cast<uint32_t>(k))
                                                 : -1.0f;
                    const bool alongY = rng() % 2 != 0;
                    const float other = static_cast<float>(static_cast<int32_t>(rng() % 9) - 4) * 0.125f;
                    t[0].mNormal[e][0] = alongY ? 0.0f : 1.0f;
                    t[0].mNormal[e][1] = alongY ? 1.0f : 0.0f;
                    t[0].mPoint[e][0] = alongY ? other : -side;
                    t[0].mPoint[e][1] = alongY ? -side : other;
                }
                std::memcpy(&t[1], &t[0], sizeof t[0]);
                const float point[2] = {0.0f, 0.0f};
                const bool weights = rng() % 4 != 0;
                const bool o = test(&t[0], point, weights);
                const bool u = t[1].Test(point, weights);
                ++ctx.cases;
                ++window[k > 31][o];
                if (o != u || std::memcmp(&t[0], &t[1], sizeof t[0]) != 0)
                    ctx.Fail("window: edge %d side %d steps weights %d: original %d, ours %d (or the records differ)", edge, k,
                             weights, o, u);
            }
        }
    }
    if (window[0][1] == 0 || window[1][0] == 0 || window[0][0] != 0 || window[1][1] != 0)
        ctx.Fail("window: inside %d true %d false, above %d true %d false", window[0][1], window[0][0], window[1][1],
                 window[1][0]);
}

// 0x800440 (the eaves' drop, a double in st0) and 0x7f7a40 (the half-cell fraction): any floats, values around 0.499,
// the half and whole cells; both precisions; the result's bits.
DIFF_TEST(RoofEavesDrop, 0x800440)
{
    std::mt19937 rng(0x4c543303);
    auto drop = ctx.Original<double(__cdecl *)(float)>(0x800440);
    auto fraction = ctx.Original<float(__cdecl *)(float)>(0x7f7a40);
    int dropped[2] = {}, halves[2] = {}, rounded[2] = {};
    for (int i = 0; i < 100000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        float v;
        switch (rng() % 7) {
        case 0: v = std::nextafter(0.499f, rng() % 2 ? 1.0f : 0.0f); break;
        case 1: v = 0.499f; break;
        case 2: v = static_cast<float>(static_cast<int32_t>(rng() % 64) - 32) * 0.25f; break;
        case 3: v = SpecialFloat(rng); break;
        // Full-mantissa pitches below the limit, whose difference from 0.5 needs more than 24 bits.
        case 4: v = static_cast<float>(rng() % 0x1000000) / 16777216.0f * 3.0f - 2.5f; break;
        default: v = RandomCoordinate(rng); break;
        }
        if (rng() % 5 == 0) v = std::nextafter(v, rng() % 2 ? INFINITY : -INFINITY);
        const double d0 = drop(v), d1 = nTSWorld::RoofEavesDrop(v);
        ctx.cases += 2;
        if (std::memcmp(&d0, &d1, 8) != 0) ctx.Fail("drop %08x: original %a, ours %a", Bits(v), d0, d1);
        ++dropped[d0 != 0];
        // At 24 bits the original's difference is rounded: counted so both the exact and the rounded case are met.
        if ((i & 1) != 0 && v < 0.499f) ++rounded[d0 != 0.5 - static_cast<double>(v)];        const float f0 = fraction(v), f1 = nTSWorld::RoofHalfCellFraction(v);
        if (Bits(f0) != Bits(f1)) ctx.Fail("fraction %08x: original %08x, ours %08x", Bits(v), Bits(f0), Bits(f1));
        ++halves[v - std::floor(v) >= 0.5f];
    }
    CheckCounts(ctx, "drop", dropped, 2);
    CheckCounts(ctx, "drop rounding at 24 bits", rounded, 2);    CheckCounts(ctx, "fraction", halves, 2);
}

// Slot 15 (vertex inside the grid), 16 (near the corners), 17 (over the eaves; slot 15 a fake) and 18 (overlaps a
// rectangle): random roofs and points around the extents and corners (a cell past them too), the vertex counts around
// the point's cell; the result, the calls and the object. Paths counted per slot: each early return and the last test.
DIFF_TEST(BaseRoofType_Bounds, 0x7fc9e0)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543304);
    auto contains = ctx.Original<bool(__thiscall *)(void *, float, float)>(0x7fc9e0);
    auto nearCorners = ctx.Original<bool(__thiscall *)(void *, float, float)>(0x7fcb60);
    auto eaves = ctx.Original<bool(__thiscall *)(void *, float, float)>(0x7fcc60);
    auto overlaps = ctx.Original<bool(__thiscall *)(void *, float, float, float, float)>(0x7f79c0);
    int results[4][2] = {}, calls15[3] = {};
    for (int i = 0; i < 80000; ++i) {
        Object o[2];
        RandomObject(rng, o[0]);
        const tRoofObject &roof = o[0].Roof();
        const int slot = static_cast<int>(rng() % 4);
        const bool corners = slot == 1 || slot == 2;
        const float lx = corners ? std::fmin(roof.mX0, roof.mX1) - (rng() % 2 ? 1.0f : 0.0f) : roof.GetMinX();
        const float hx = corners ? std::fmax(roof.mX0, roof.mX1) + (rng() % 2 ? 1.0f : 0.0f) : roof.GetMaxX();
        const float ly = corners ? std::fmin(roof.mY0, roof.mY1) - (rng() % 2 ? 1.0f : 0.0f) : roof.GetMinY();
        const float hy = corners ? std::fmax(roof.mY0, roof.mY1) + (rng() % 2 ? 1.0f : 0.0f) : roof.GetMaxY();
        float a[4] = {Around(rng, lx, hx, 0.5f), Around(rng, lx, hx, 0.5f), Around(rng, ly, hy, 0.5f), Around(rng, ly, hy, 0.5f)};
        float x = a[0], y = a[2];
        if (slot == 0) {
            // the counts around the point's cell (and 0, and the cell's own index)
            for (int k = 0; k < 2; ++k) {
                const float f = (k ? y - roof.GetMinY() : x - roof.GetMinX()) * 2;
                const int32_t cellIndex = f == f && std::fabs(f) < 1e6f ? static_cast<int32_t>(std::floor(f)) : 0;
                gCounts[k] = rng() % 5 == 0 ? static_cast<int32_t>(rng() % 3) : cellIndex + static_cast<int32_t>(rng() % 3) - 1;
            }
        }
        gContains = static_cast<uint8_t>(rng() % 3 == 0 ? 0 : rng() % 2 ? 1 : rng());
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        bool r[2];
        Run run[2];
        for (int side = 0; side < 2; ++side) {
            cBaseRoofType *ours = o[side].Ours();
            void *raw = o[side].raw;
            run[side] = Logged(o[side], [&] {
                switch (slot) {
                case 0: r[side] = side ? ours->cBaseRoofType::ContainsVertex(x, y) : contains(raw, x, y); break;
                case 1: r[side] = side ? ours->cBaseRoofType::NearCorners(x, y) : nearCorners(raw, x, y); break;
                case 2: r[side] = side ? ours->cBaseRoofType::IsOverEaves(x, y) : eaves(raw, x, y); break;
                default: r[side] = side ? ours->cBaseRoofType::OverlapsRect(a[0], a[1], a[2], a[3]) : overlaps(raw, a[0], a[1], a[2], a[3]); break;
                }
            });
        }
        ++ctx.cases;
        ++results[slot][r[0]];
        if (slot == 0) ++calls15[run[0].count == 0 ? 0 : run[0].count == 1 ? 1 : 2];
        if (r[0] != r[1] || !SameRuns(run[0], run[1]) || std::memcmp(&o[0], &o[1], sizeof o[0]) != 0)
            ctx.Fail("vf%d x %08x y %08x (%08x %08x %08x %08x) counts %d %d eaves %u: original %d (%d calls), ours %d (%d calls)",
                     15 + slot, Bits(x), Bits(y), Bits(a[0]), Bits(a[1]), Bits(a[2]), Bits(a[3]), gCounts[0], gCounts[1],
                     roof.mHasEaves, r[0], run[0].count, r[1], run[1].count);
    }
    for (int s = 0; s < 4; ++s) CheckCounts(ctx, "bounds result", results[s], 2);
    CheckCounts(ctx, "vf15 count calls", calls15, 3);
}

// Slot 20 (a vertex's height): random counts (0 to 16), indices around them, heights (NaN pairs among the pitch, the
// heights and the elevation), pitches around 0.499, the eaves flag any byte; both precisions. The result, the calls, the
// object.
DIFF_TEST(BaseRoofType_VertexHeight, 0x7f7b60)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543305);
    auto orig = ctx.Original<float(__thiscall *)(void *, uint32_t, uint32_t)>(0x7f7b60);
    float heights[17 * 17];
    int paths[4] = {};
    for (int i = 0; i < 80000; ++i) {
        difftest::X87Precision pc(i & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53);
        Object o[2];
        RandomObject(rng, o[0]);
        for (float &h : heights) h = RandomHeight(rng);
        gCounts[0] = static_cast<int32_t>(rng() % 17);
        gCounts[1] = static_cast<int32_t>(rng() % 17);
        float *data = heights;
        std::memcpy(o[0].raw + 0x40, &data, 4);
        if (rng() % 4 == 0) {
            const float pitch = rng() % 2 ? std::nextafter(0.499f, rng() % 2 ? 1.0f : 0.0f) : 0.499f;
            std::memcpy(&o[0].Roof().mPitch, &pitch, 4);
        }
        o[0].Elevation() = RandomHeight(rng);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        const uint32_t ii = rng() % 8 == 0 ? rng() : static_cast<uint32_t>(gCounts[0]) - 1 + rng() % 3 - (rng() % 2) * (rng() % 16);
        const uint32_t jj = rng() % 8 == 0 ? rng() : static_cast<uint32_t>(gCounts[1]) - 1 + rng() % 3 - (rng() % 2) * (rng() % 16);
        float r[2];
        Run run0 = Logged(o[0], [&] { r[0] = orig(o[0].raw, ii, jj); });
        Run run1 = Logged(o[1], [&] { r[1] = o[1].Ours()->cBaseRoofType::VertexHeight(ii, jj); });
        ++ctx.cases;
        ++paths[run0.count >= 3 ? 2 + (o[0].Roof().mHasEaves != 0) : run0.count == 1 ? 0 : 1];
        if (Bits(r[0]) != Bits(r[1]) || !SameRuns(run0, run1) || std::memcmp(&o[0], &o[1], sizeof o[0]) != 0)
            ctx.Fail("vf20 %u %u counts %d %d: original %08x (%d calls), ours %08x (%d calls)", ii, jj, gCounts[0],
                     gCounts[1], Bits(r[0]), run0.count, Bits(r[1]), run1.count);
    }
    CheckCounts(ctx, "vf20", paths, 4);
}

// Slot 7 (the heights resized to the vertex counts, the elevation read): heights vectors empty, shorter, longer, within
// or past their capacity (past 0x1000 bytes too), the counts 0 to 40 or large; the framework (0x10c9378) hands out a
// fake world database. Compared: the vector (size, capacity, contents), the elevation, every call (the tile's four
// words), the blocks allocated and freed. Slot 8 (the pitch set) on the same objects: the object's bytes.
DIFF_TEST(BaseRoofType_ResizeHeights, 0x7fc760)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543306);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x7fc760);
    auto setPitch = ctx.Original<void(__thiscall *)(void *, float)>(0x7fe610);
    uint32_t *cell = GameAddress<uint32_t>(0x10c9378);
    const uint32_t savedCell = *cell;
    *cell = reinterpret_cast<uint32_t>(&gFramework);
    int paths[3] = {};
    for (int i = 0; i < 6000; ++i) {
        Object o[2];
        RandomObject(rng, o[0]);
        std::memcpy(&o[1], &o[0], sizeof o[0]);
        const size_t start = rng() % 4 == 0 ? 0 : rng() % 50;
        const size_t reserve = start + (rng() % 2 ? rng() % 30 : 0);
        std::vector<float> initial(start);
        for (float &h : initial) h = RandomHeight(rng);
        for (Object &side : o) {
            new (&side.Heights()) std::vector<float>();
            side.Heights().reserve(reserve);
            side.Heights() = initial;
        }
        for (int32_t &c : gCounts) c = static_cast<int32_t>(rng() % 8 == 0 ? 33 + rng() % 40 : rng() % 9);
        gElevation = RandomHeight(rng);
        size_t allocations[2], frees[2];
        Run run[2];
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter counter;
            run[side] = Logged(o[side], [&] {
                if (side) o[1].Ours()->cBaseRoofType::ResizeHeights();
                else orig(o[0].raw);
            });
            counter.Stop();
            allocations[side] = counter.Allocations();
            frees[side] = counter.Frees();
        }
        const std::vector<float> &h0 = o[0].Heights(), &h1 = o[1].Heights();
        ++ctx.cases;
        const size_t want = static_cast<size_t>(gCounts[0]) * static_cast<size_t>(gCounts[1]);
        ++paths[want < start ? 0 : want <= reserve ? 1 : 2];
        if (h0.size() != h1.size() || h0.capacity() != h1.capacity() ||
            std::memcmp(h0.data(), h1.data(), h0.size() * 4) != 0 || Bits(o[0].Elevation()) != Bits(o[1].Elevation()) ||
            !SameRuns(run[0], run[1]) || allocations[0] != allocations[1] || frees[0] != frees[1] ||
            std::memcmp(o[0].raw, o[1].raw, 0x40) != 0)
            ctx.Fail("vf7 start %zu reserve %zu counts %d %d: original size %zu cap %zu elevation %08x (%d calls, %zu/%zu "
                     "blocks), ours %zu %zu %08x (%d, %zu/%zu)",
                     start, reserve, gCounts[0], gCounts[1], h0.size(), h0.capacity(), Bits(o[0].Elevation()), run[0].count,
                     allocations[0], frees[0], h1.size(), h1.capacity(), Bits(o[1].Elevation()), run[1].count,
                     allocations[1], frees[1]);
        const float pitch = RandomHeight(rng);
        setPitch(o[0].raw, pitch);
        o[1].Ours()->cBaseRoofType::SetPitch(pitch);
        ++ctx.cases;
        if (std::memcmp(o[0].raw, o[1].raw, 0x40) != 0) ctx.Fail("vf8 %08x: the objects differ", Bits(pitch));
        for (Object &side : o) side.Heights().~vector();
    }
    *cell = savedCell;
    CheckCounts(ctx, "vf7", paths, 3);
}

// The destructor 0x7f58f0 and the deleting destructor (slot 3) on objects with heights (none, a few, past 0x1000
// bytes) and both flags: the object's words after (the base's vtable at +0, the vector's words), which blocks were
// deleted (the heights, the object) and the result.
DIFF_TEST(BaseRoofType_Destruct, 0x7f5b60)
{
    InitFakes(ctx);
    std::mt19937 rng(0x4c543307);
    auto destruct = ctx.Original<void(__thiscall *)(void *)>(0x7f58f0);
    auto deleting = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x7f5b60);
    int paths[3] = {};
    shape::DeleteRecorder deletes;
    for (int i = 0; i < 3000; ++i) {
        const int kind = static_cast<int>(rng() % 3); // 0 Destruct, 1 slot 3 without delete, 2 with
        const uint32_t flags = kind == 2 ? (1u | (rng() & ~1u)) : kind == 1 ? (rng() & ~1u) : 0;
        Object *o[2];
        uint8_t seed[0x50];
        Object model;
        RandomObject(rng, model);
        std::memcpy(seed, model.raw, sizeof seed);
        const size_t count = rng() % 3 == 0 ? 0 : rng() % 2 ? rng() % 20 : 1024 + rng() % 600;
        const void *buffers[2];
        for (int side = 0; side < 2; ++side) {
            o[side] = static_cast<Object *>(::operator new(sizeof(Object)));
            std::memcpy(o[side]->raw, seed, sizeof seed);
            new (&o[side]->Heights()) std::vector<float>(count, 1.5f);
            buffers[side] = o[side]->Heights().data();
        }
        void *r[2] = {};
        uint8_t after[2][0x50];
        int deleted[2][2];
        uint32_t sizes[2];
        for (int side = 0; side < 2; ++side) {
            deletes.Begin();
            if (kind == 0) {
                if (side) o[1]->Ours()->cBaseRoofType::~cBaseRoofType();
                else destruct(o[0]->raw);
            } else {
                r[side] = side ? OurDeletingDestructor(cBaseRoofType::kVTable, o[1]->raw, flags) : deleting(o[0]->raw, flags);
            }
            deletes.End();
            std::memcpy(after[side], o[side]->raw, 0x50);
            vtpair::ToGameWords(after[side], 0x50); // the destructed base's own table (a vtable pair)
            if (side) roofcode::AcceptDestroyedTable(seed, after[0], after[1]);
            deleted[side][0] = buffers[side] && deletes.Deleted(const_cast<void *>(buffers[side]));
            deleted[side][1] = deletes.Deleted(o[side]);
            sizes[side] = 0;
            for (int k = 0; k < deletes.Count(); ++k)
                if (deletes.At(k).block == o[side]) sizes[side] = deletes.At(k).size;
            const int total = deletes.Count();
            deletes.Release(); // frees the kept blocks (the heights, the object when deleted)
            if (!deleted[side][1]) ::operator delete(o[side]);
            deleted[side][0] += total * 16; // the number of deletes, compared too
        }
        ++ctx.cases;
        ++paths[kind];
        const bool sameResult = kind == 0 || (r[0] == o[0] && r[1] == o[1]);
        if (!sameResult || std::memcmp(after[0], after[1], 0x50) != 0 || deleted[0][0] != deleted[1][0] ||
            deleted[0][1] != deleted[1][1] || sizes[0] != sizes[1])
            ctx.Fail("kind %d flags %x heights %zu: original deleted %d/%d size %u, ours %d/%d size %u", kind, flags, count,
                     deleted[0][0], deleted[0][1], sizes[0], deleted[1][0], deleted[1][1], sizes[1]);
    }
    CheckCounts(ctx, "destructors", paths, 3);
}
