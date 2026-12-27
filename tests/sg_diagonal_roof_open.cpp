// Differential tests for the diagonal roofs' triangle-open test and its shared-edge callee (lane 261117b, scenegraph
// row LT3j3; src/sg/DiagonalRoofTriangles.cpp). They run on the square tests' fakes (tests/sg_roof_faces_fixture.h over
// tests/sg_roof_cover_fixture.h): the world database and its roof manager (slots 25 GetRoof, 26, 30, 32, 33, 34 ...),
// the roof blocks and the id list. Compared: the ordered call log (every slot with its arguments' bits, AddRef /
// Release, IsRoofPointCovered's own calls, allocations), the answer, the edge records (all eight bytes, drawn
// beforehand), the corner records and the set (0x3f0b30), the caller's points and the world capture (the roof blocks'
// bytes, reference counts, the allocator balance).
//
// The roof blocks' kind words are redrawn here so that most listed roofs are diagonal (0x3f21b0 skips the others), and
// slot 30 rewrites the asked roof's kind now and then (gRetype), so reading the kind after the height call instead of
// before it shows.
#include "difftest.h"
#include "sg/DiagonalRoofTriangles.h"
#include "sg_roof_faces_fixture.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <set>

namespace sgdiagopen {
namespace {

using namespace sgfacesfx;

struct WorldCase {
    uint32_t own;
    int32_t level;
};

// The square tests' world (DrawFacesWorld), then the roof blocks' kinds: diagonal in most, any drawn kind otherwise,
// and slot 30's kind rewriting in a quarter of the cases.
WorldCase DrawWorldCase(std::mt19937 &gen)
{
    WorldCase w;
    w.own = kIdBase + gen() % kRecords;
    w.level = gen() % 6 ? int32_t(gen() % 4) : int32_t(gen());
    DrawFacesWorld(gen, w.own, w.level);
    static const uint32_t kDiagonal[] = {10, 11, 12, 13, 14, 19, 20, 21};
    const unsigned rate = gen() % 4; // 0: kinds as drawn; else diagonal in rate out of 4
    if (rate)
        for (auto &r : gRecords)
            if (gen() % 4 < rate) PutWord(r, 0x20, kDiagonal[gen() % 8]);
    gRetype = gen() % 4 == 0;
    return w;
}

// The side word as pushed: the side byte with noise above it now and then (only the byte is read).
uint32_t SideWord(std::mt19937 &gen, uint8_t side) { return gen() % 4 ? side : (uint32_t(gen()) & 0xffffff00u) | side; }

uint32_t KindOf(uint32_t id)
{
    uint32_t w;
    std::memcpy(&w, gRecords[(id - kIdBase) % kRecords] + 0x20, 4);
    return w;
}

bool Diagonal(uint32_t kind)
{
    switch (kind) {
    case 10: case 11: case 12: case 13: case 14: case 19: case 20: case 21: return true;
    default: return false;
    }
}

} // namespace
} // namespace sgdiagopen

// 0x3f0b30: drawn records (in half the cases every corner marked with ids on all three), a non-empty set from the pool,
// the edge records, a centroid (IsRoofPointCovered's point: rewritten by the fakes now and then). Paths (the
// original's): every corner marked or not, a neighbour dropped or none, the answer.
DIFF_TEST(DiagonalRoof_TriangleSharedEdges, 0x3f0b30)
{
    using namespace sgdiagopen;
    using Fn = uint32_t(__cdecl *)(uint32_t, std::set<uint32_t> *, RoofVertexRecord *, RoofEdgeRecord *, uint32_t,
                                   const float *, int32_t);
    auto orig = ctx.Original<Fn>(0x3f0b30);
    auto ours = reinterpret_cast<Fn>(&nTSSG::DiagonalRoofTriangleSharedEdges);
    svcfx::AllocatorScope allocator;
    sgroof::Cells cells;
    HeapStandIns heap;
    uint32_t paths[8] = {};
    for (uint32_t seed = 0; seed < 12000; ++seed) {
        Blob blobs[2];
        uint32_t marked3 = 0, dropped = 0, result = 0;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 2654435761u + 0x3f0b30u);
            const WorldCase w = DrawWorldCase(gen);
            const IdPool pool = DrawPool(gen, w.own);
            RoofVertexRecord records[3];
            DrawRecords(gen, records, pool, gen() % 2 == 0);
            std::set<uint32_t> touching;
            for (int k = gen() % 6 == 0 ? 0 : 1; k < 5; ++k)
                if (gen() % 4) touching.insert(pool.ids[k]);
            if (touching.empty()) touching.insert(pool.ids[1 + gen() % 4]); // an empty set reads its head (never from 0x3f21b0)
            RoofEdgeRecord edges[3];
            DrawEdges(gen, edges);
            const uint32_t side_ = SideWord(gen, DrawSide(gen));
            float centroid[3] = {DrawCoord(gen), DrawCoord(gen), Fl(0x5e5e5e5eu)};
            if (gen() % 3 == 0) std::memcpy(&centroid[0], gRecords[(w.own - kIdBase) % kRecords] + 8 + 4 * (gen() % 2), 4);
            const size_t before = touching.size();
            const bool allMarked = (records[0].flags & records[1].flags & records[2].flags & 4) != 0;
            BeginFacesSide();
            gPoint = centroid;
            ctx.Mark(side ? "ours" : "original");
            const uint32_t r = (side ? ours : orig)(w.own, &touching, records, edges, side_, centroid, w.level) & 0xff;
            gPoint = nullptr;
            gRetype = false;
            Blob &b = blobs[side];
            b = svcfx::gEv;
            b.push_back(0xdddd), b.push_back(r);
            CaptureRecords(b, records);
            CaptureEdges(b, edges);
            b.push_back(uint32_t(touching.size()));
            for (const uint32_t id : touching) b.push_back(id);
            for (float f : centroid) b.push_back(Bits(f));
            CaptureWorld(b);
            if (side == 0) marked3 = allMarked, dropped = touching.size() != before, result = r != 0;
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "diagonal triangle shared edges", seed)) continue;
        ++paths[marked3 * 4 + dropped * 2 + result];
    }
    static const char *const kNames[8] = {"some unmarked, none dropped, false", "some unmarked, none dropped, true",
                                          "some unmarked, dropped, false",      "some unmarked, dropped, true",
                                          "all marked, none dropped, false",    "all marked, none dropped, true",
                                          "all marked, dropped, false",         "all marked, dropped, true"};
    // With a corner unmarked, or nothing dropped (no neighbour on all three corners), nothing sets the answer.
    for (int i = 0; i < 8; ++i) {
        if (i == 1 || i == 3 || i == 5) continue;
        if (paths[i] < 40) ctx.Fail("diagonal triangle shared edges: path %s hit %u times (under 40)", kNames[i], paths[i]);
    }
    if (paths[1] || paths[3] || paths[5])
        ctx.Fail("diagonal triangle shared edges: true with a corner unmarked or none dropped (%u, %u, %u)", paths[1],
                 paths[3], paths[5]);
}

// 0x3f21b0: a triangle (block corners, drawn points, two corners the same now and then), the edge records drawn
// beforehand, the side; the caller's first corner rewritten by the id list slot now and then. Paths (the original's):
// left out, kept with a corner marked, kept with none; and, over the listed neighbours before the call, one of a kind
// that is not diagonal listed (skipped) with the triangle kept or left out.
DIFF_TEST(DiagonalRoof_TriangleOpen, 0x3f21b0)
{
    using namespace sgdiagopen;
    using Fn = uint32_t(__cdecl *)(uint32_t, int32_t, const float *, const float *, const float *, RoofEdgeRecord *,
                                   uint32_t);
    auto orig = ctx.Original<Fn>(0x3f21b0);
    auto ours = reinterpret_cast<Fn>(&nTSSG::DiagonalRoofTriangleOpen);
    svcfx::AllocatorScope allocator;
    sgroof::Cells cells;
    HeapStandIns heap;
    uint32_t paths[3] = {}, skipped[2] = {}, retyped = 0;
    for (uint32_t seed = 0; seed < 12000; ++seed) {
        Blob blobs[2];
        uint32_t path = 0, other = 0, retype = 0;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 gen(seed * 2654435761u + 0x3f21b0u);
            const WorldCase w = DrawWorldCase(gen);
            float p[3][2];
            DrawTriangle(gen, p);
            RoofEdgeRecord edges[3];
            DrawEdges(gen, edges);
            const uint32_t side_ = SideWord(gen, DrawSide(gen));
            bool nonDiagonal = false;
            for (unsigned i = 0; i < gIdCount; ++i)
                if (gIds[i] != w.own && !Diagonal(KindOf(gIds[i]))) nonDiagonal = true;
            const bool retyping = gRetype;
            BeginFacesSide();
            gPoint = p[0];
            ctx.Mark(side ? "ours" : "original");
            const uint32_t r = (side ? ours : orig)(w.own, w.level, p[0], p[1], p[2], edges, side_) & 0xff;
            gPoint = nullptr;
            gRetype = false;
            Blob &b = blobs[side];
            b = svcfx::gEv;
            b.push_back(0xdddd), b.push_back(r);
            CaptureEdges(b, edges);
            for (const auto &c : p) b.push_back(Bits(c[0])), b.push_back(Bits(c[1]));
            CaptureWorld(b);
            if (side == 0) {
                path = !r ? 0 : ((edges[0].flags | edges[1].flags | edges[2].flags) & 4) ? 1 : 2;
                other = nonDiagonal, retype = retyping;
            }
        }
        if (!svcfx::Same(ctx, blobs[0], blobs[1], "diagonal triangle open", seed)) continue;
        ++paths[path];
        if (other) ++skipped[path != 0];
        retyped += retype;
    }
    static const char *const kNames[3] = {"left out", "kept, a corner marked", "kept, none marked"};
    for (int i = 0; i < 3; ++i)
        if (paths[i] < 40) ctx.Fail("diagonal triangle open: path %s hit %u times (under 40)", kNames[i], paths[i]);
    if (skipped[0] < 40 || skipped[1] < 40)
        ctx.Fail("diagonal triangle open: a non-diagonal neighbour listed, left out %u / kept %u (under 40)", skipped[0],
                 skipped[1]);
    if (retyped < 40) ctx.Fail("diagonal triangle open: kinds rewritten by slot 30 in %u cases (under 40)", retyped);
}
