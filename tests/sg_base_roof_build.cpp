// Narrowing (lane 261209q): the shared roof globals this code reads (the diagonal step matrix 0x100fde0, the name cells 0x100f964,
// 0x100fd94, 0x100fd98, 0x100fd9c and 0x100fdb8, the snow vectors 0x100f97c and 0x10da514) are read-only constants in the source
// (every Ghidra cross-reference is a read), so this test no longer draws, writes or restores them: it checks the image's own bytes.
// Cases with drawn or NaN values in those cells are not covered, and the paths that needed them (infinite or NaN steps, NaN base
// vectors) have no counter. Names handed to the shape and the face are logged as their characters, not their addresses.
// Differential tests for nTSSG::cBaseSGRoof's builders (lane 261116d, scenegraph row LT3d; src/sg/cBaseSGRoof.build.cpp).
// Hook shape: the original and ours run on the same roof block, over the fakes of tests/sg_base_roof_fixture.h.
//
// - AddDiagonalEdgeFaces (slot 13, 0x3e9d20), at both x87 precisions: the roof object's counts 1 to 16 each (0 would
//   make both sides loop 2^32 times), its id and level words, the ring offset, normal index and position base drawn
//   (small, large, wrapping), the origin drawn (NaN, infinities, -0, denormals; the diagonal matrix 0x100fde0 is the image's own, a
//   read-only constant in the source: not drawn, not changed). 0x3ed460 (IsRoofPointCovered, shared with the diagonal roofs' slot 14s) is stood in on both sides: it
//   logs the roof id, the point's bits, the level and the fifth word, writes a drawn height, answers covered or not
//   (never, always or drawn per call; junk in eax's upper bytes) and, in half the cases, changes the origin
//   and the roof object's id and level words (all read again per edge). Outcome: the log (slot 18, the counts, the
//   world database query and its GetRoofs, every covered query, every face slot with its words), the fakes' counts and
//   the heap blocks. Path counters: each side's quads emitted and skipped, and the empty sides. One case in eight has
//   both origin words quiet NaNs of drawn payloads and signs (lane 261116e; before 261209q the matrix words too), so an add whose operands are both NaNs shows which
//   one it keeps (counted).
// - Both: 0x3ed460, 0x3ecf00 and 0x3edd90 are ours now (src/sg/RoofCover.cpp); the stand-ins cover the image's and ours
//   alike (shape::StandIn). A vertex count of 0 is not drawn: xs - 1 (or ys - 1) wraps and both sides' loops run 2^32 - 1
//   edges (the guards are unsigned), so any count whose `count - 1` differs as signed and unsigned (AddHighXSide's
//   FromUnsigned) is only reached after 2^31 edges of the side before it.
// - AddEdgeFaces (slot 12, 0x3e89e0), at both x87 precisions: counts 1 to 26 (15 to 17 often: the inner ring needs 16),
//   the roof object's corners, eaves widths (NaN, infinities, -0, denormals), flag bytes (0, 1, junk), id, level and
//   type (6, the inner ring's, most often) drawn, indices as above. 0x3ecf00 (shared by the roof builders) and 0x3edd90
//   (the inner ring's second test) are stood in on both sides, as 0x3ed460 above, changing the roof object's corners,
//   eaves, flags, id, level and (in uncounted cases) type, all read again per edge. Outcome as above plus both stand-ins'
//   call counts and the roof object's words. Path counters: per side and inner side, quads emitted and skipped by each
//   test, and the empty sides. One case in eight has every corner and eave a quiet NaN of a drawn payload and sign.
// - RoofEdgeLine::IsOnLine (0x18eb90, 0x3edd90's helper): lines and points drawn (half-unit grids, wide values, NaNs,
//   infinities, -0, denormals, the largest float), two points in three on the line and then moved 1 to 2^19 units in
//   the last place on one axis; one draw in eight with dx and a point coordinate quiet NaNs of close payloads (either
//   sign, near 0x7fc00000 or 0x7fffffff), which put the compared bit patterns at the bounds. Outcome: the returned byte. Path counters: on and off the line.
#include "difftest.h"
#include "code_patch.h"
#include "sg_base_roof_fixture.h"
#include "sg_lighting_common.h"

#include "sg/RoofCover.h"
#include "sg/cBaseSGRoof.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>

namespace sgroof {
namespace {

using nTSSG::cBaseSGRoof;
using Mesh = nGZSceneGraph::cIIndexedMeshBuilder;

constexpr uint32_t evCovered = 0x1500;

void PutRoofWord(uint8_t *at, uint32_t offset, uint32_t w) { std::memcpy(at + offset, &w, 4); }
void PutRoofPointer(uint8_t *at, uint32_t offset, const void *p) { PutRoofWord(at, offset, P(p)); }

// ---- 0x3ed460's stand-in ----
float gOrigin[2];
unsigned gCoverMode = 0;      // 0 never covered, 1 always, 2 drawn per call
bool gCoverPerturb = false;   // change the inputs read again per edge after each query
uint32_t gCoverSeed = 0, gCovers = 0;
uint32_t gRows = 0, gColumns = 0; // the case's sides' lengths (which side a query is in, for the counters)
bool gCounting = false;           // the original's side at 53-bit: the path counters count
uint32_t gPaths[4][2];            // per side: quads emitted, skipped
uint32_t gEmptyRows = 0, gEmptyColumns = 0;

uint32_t __cdecl StandCovered(uint32_t id, const float *point, uint32_t level, float *height, uint32_t fifth)
{
    Ev(evCovered), Ev(id), Ev(Bits(point[0])), Ev(Bits(point[1])), Ev(level), Ev(fifth);
    const uint32_t h = Mix(gCoverSeed, gCovers);
    const bool covered = gCoverMode == 1 || (gCoverMode == 2 && h % 2);
    if (gCounting) {
        const uint32_t n = gCovers;
        const unsigned side = n < gRows ? 0 : n < gRows + gColumns ? 1 : n < 2 * gRows + gColumns ? 2 : 3;
        ++gPaths[side][covered];
    }
    ++gCovers;
    *height = float(int32_t(h >> 4 & 0xfff) - 0x800) * 0.25f;
    if (gCoverPerturb) {
        if (h % 5 == 0) gOrigin[h >> 10 & 1] = float(int32_t(h >> 16 & 0xff) - 128) * 0.125f;
        if (h % 7 == 0) PutRoofWord(gRoofObject, 4, Mix(h, 4));
        if (h % 11 == 0) PutRoofWord(gRoofObject, 0x10, Mix(h, 0x10) % 8);
    }
    return (h & 0xffffff00u) | uint32_t(covered);
}

// A quiet NaN of a drawn payload and sign: two of them on an add's operands show which one the add keeps.
float QuietNaN(std::mt19937 &gen)
{
    const uint32_t w = (uint32_t(gen()) & 0x803fffffu) | 0x7fc00000u;
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}
uint32_t gNaNCases = 0; // the original's side's cases with the origin (or every corner and eave) a NaN

uint32_t DrawCount(std::mt19937 &gen) { return gen() % 4 == 0 ? 1 : gen() % 8 == 0 ? 2 : 1 + gen() % 16; }

uint32_t DrawIndex(std::mt19937 &gen)
{
    switch (gen() % 4) {
    case 0: return gen() % 64;
    case 1: return 0u - gen() % 64; // wraps
    case 2: return uint32_t(gen());
    default: return gen() % 4096;
    }
}

void RunEdgeFaces(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t, const float *)>(0x3e9d20);
    Cells cells;
    shape::StandIn covered(0x3ed460, &nTSSG::IsRoofPointCovered, &StandCovered);
    std::memset(gPaths, 0, sizeof gPaths);
    gEmptyRows = gEmptyColumns = gNaNCases = 0;
    SidesAtBothPrecisions(ctx, "diagonal edge faces", 2500, true, [&](uint32_t draw, int side) {
        BeginSide();
        std::mt19937 gen(draw * 2654435761u + 0x3e9d20u);
        std::memset(gRoofObject, 0, sizeof gRoofObject);
        PutRoofPointer(gRoofObject, 0, gRoofObjectVT);
        for (uint32_t off = 4; off < sizeof gRoofObject; off += 4) PutRoofWord(gRoofObject, off, uint32_t(gen()));
        PutRoofWord(gRoofObject, 0x10, gen() % 2 ? gen() % 6 : uint32_t(gen()));
        gCounts[0] = DrawCount(gen), gCounts[1] = DrawCount(gen);
        gRows = gCounts[1] - 1, gColumns = gCounts[0] - 1;
        for (float &o : gOrigin) o = gen() % 6 ? Nice(gen, 40.0f) : Wide(gen, 40.0f);
        const uint32_t ringOffset = DrawIndex(gen), normalIndex = DrawIndex(gen), positionBase = DrawIndex(gen);
        gCoverMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
        gCoverPerturb = gen() % 2, gCoverSeed = uint32_t(gen()), gCovers = 0;
        gCounting = side == 0 && draw < 0x100000;
        if (gCounting) gEmptyRows += gRows == 0, gEmptyColumns += gColumns == 0;
        PutRoofPointer(gRoof, 0, gRoofVT);
        PutRoofWord(gRoof, 4, uint32_t(gen()));
        PutRoofPointer(gRoof, 8, &gFaces[0]);
        PutRoofPointer(gRoof, 0xc, &F(kShape));
        PutRoofPointer(gRoof, 0x10, &F(kNode));
        Face *face = &gFaces[1 + gen() % 3];
        if (gen() % 8 == 0) { // the origin NaNs of different payloads and signs
            for (float &o : gOrigin) o = QuietNaN(gen);
            gNaNCases += gCounting;
        }
        ctx.Mark(side ? "ours" : "original");
        difftest::AllocationCounter heap;
        if (side) reinterpret_cast<cBaseSGRoof *>(gRoof)->cBaseSGRoof::AddDiagonalEdgeFaces(reinterpret_cast<Mesh *>(face), ringOffset, normalIndex, positionBase, gOrigin);
        else original(gRoof, face, ringOffset, normalIndex, positionBase, gOrigin);
        heap.Stop();
        gCounting = false;
        Blob b = svcfx::gEv;
        b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
        b.push_back(gCovers);
        RoofWords(b, gRoof);
        svcfx::CaptureFakes(b);
        return b;
    });
    static const char *const kSides[4] = {"side 1", "side 2", "side 3", "side 4"};
    for (int s = 0; s < 4; ++s)
        for (int c = 0; c < 2; ++c)
            if (gPaths[s][c] < 40) ctx.Fail("path %s %s hit %u times (under 40)", kSides[s], c ? "skipped" : "emitted", gPaths[s][c]);
    if (gEmptyRows < 40) ctx.Fail("path: no rows hit %u times (under 40)", gEmptyRows);
    if (gEmptyColumns < 40) ctx.Fail("path: no columns hit %u times (under 40)", gEmptyColumns);
    if (gNaNCases < 40) ctx.Fail("path: NaN operands hit %u times (under 40)", gNaNCases);
}

// ---- 0x3ecf00's and 0x3edd90's stand-ins (slot 12) ----
constexpr uint32_t evEdgeCovered = 0x1510, evInnerCovered = 0x1520;
uint32_t gEdgeCalls = 0, gInnerCalls = 0;
uint32_t gSideEnds[8];     // the original's 0x3ecf00 calls by the end of each side (counting cases)
unsigned gLastSide = 0;
uint32_t gEdgePaths[8][3]; // per side: quads emitted, skipped by 0x3ecf00, skipped by 0x3edd90
bool gPerturbType = false; // the stand-ins may change the roof type too (such cases are not counted)

void PerturbRoofObject(uint32_t h)
{
    if (!gCoverPerturb) return;
    static const uint32_t kFloats[6] = {8, 0xc, 0x14, 0x18, 0x30, 0x34};
    if (h % 3 == 0) PutFloat(gRoofObject, kFloats[(h >> 8 & 7) % 6], float(int32_t(h >> 12 & 0xff) - 128) * 0.125f);
    if (h % 5 == 0) gRoofObject[0x24 + (h >> 10 & 3)] ^= 1;
    if (h % 7 == 0) PutRoofWord(gRoofObject, 4, Mix(h, 4));
    if (h % 11 == 0) PutRoofWord(gRoofObject, 0x10, Mix(h, 0x10) % 8);
    if (gPerturbType && h % 13 == 0) {
        static const int32_t kTypes[4] = {6, 1, 2, 0x12};
        PutRoofWord(gRoofObject, 0x20, uint32_t(kTypes[h >> 14 & 3]));
    }
}

uint32_t __cdecl StandEdgeCovered(uint32_t id, const float *point, uint32_t level, float *height, uint32_t fifth)
{
    Ev(evEdgeCovered), Ev(id), Ev(Bits(point[0])), Ev(Bits(point[1])), Ev(level), Ev(fifth);
    const uint32_t h = Mix(gCoverSeed, gEdgeCalls);
    const bool covered = gCoverMode == 1 || (gCoverMode == 2 && h % 2);
    if (gCounting) {
        unsigned side = 0;
        while (side < 7 && gEdgeCalls >= gSideEnds[side]) ++side;
        gLastSide = side;
        if (covered) ++gEdgePaths[side][1];
        else if (side % 2 == 0) ++gEdgePaths[side][0];
    }
    ++gEdgeCalls;
    *height = float(int32_t(h >> 4 & 0xfff) - 0x800) * 0.25f;
    PerturbRoofObject(h);
    return (h & 0xffffff00u) | uint32_t(covered);
}

uint32_t __cdecl StandInnerCovered(uint32_t id, const float *point, uint32_t level)
{
    Ev(evInnerCovered), Ev(id), Ev(Bits(point[0])), Ev(Bits(point[1])), Ev(level);
    const uint32_t h = Mix(gCoverSeed ^ 0x5a5a5a5au, gInnerCalls++);
    const bool covered = gCoverMode == 1 || (gCoverMode == 2 && h % 3 == 0);
    if (gCounting) ++gEdgePaths[gLastSide][covered ? 2 : 0];
    PerturbRoofObject(h);
    return (h & 0xffffff00u) | uint32_t(covered);
}

uint32_t DrawEdgeCount(std::mt19937 &gen)
{
    switch (gen() % 5) {
    case 0: return 1;
    case 1: return 2 + gen() % 6;
    case 2: return 15 + gen() % 3; // the inner ring's sides start at 16
    default: return 1 + gen() % 26;
    }
}

float DrawCorner(std::mt19937 &gen)
{
    switch (gen() % 12) {
    case 0:
    case 1: return Wide(gen, 40.0f);
    case 2: { // beyond half the largest float (v + v overflows), or a signalling NaN (v + v quiets it)
        const uint32_t w = gen() % 2 ? (uint32_t(gen()) & 0x807fffffu) | (0xfdu + uint32_t(gen() % 2)) << 23
                                     : (uint32_t(gen()) & 0x803fffffu) | 0x7f800001u;
        float f;
        std::memcpy(&f, &w, 4);
        return f;
    }
    default: return Nice(gen, 40.0f);
    }
}

void RunGridEdgeFaces(difftest::Context &ctx)
{
    auto original = ctx.Original<void(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t)>(0x3e89e0);
    Cells cells;
    shape::StandIn edge(0x3ecf00, &nTSSG::IsRoofEdgeCovered, &StandEdgeCovered);
    shape::StandIn inner(0x3edd90, &nTSSG::IsRoofInnerEdgeOnOtherRoof, &StandInnerCovered);
    std::memset(gEdgePaths, 0, sizeof gEdgePaths);
    gEmptyRows = gEmptyColumns = gNaNCases = 0;
    SidesAtBothPrecisions(ctx, "edge faces", 2500, true, [&](uint32_t draw, int side) {
        BeginSide();
        std::mt19937 gen(draw * 2654435761u + 0x3e89e0u);
        std::memset(gRoofObject, 0, sizeof gRoofObject);
        PutRoofPointer(gRoofObject, 0, gRoofObjectVT);
        for (uint32_t off = 4; off < sizeof gRoofObject; off += 4) PutRoofWord(gRoofObject, off, uint32_t(gen()));
        PutRoofWord(gRoofObject, 0x10, gen() % 2 ? gen() % 6 : uint32_t(gen()));
        for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u}) PutFloat(gRoofObject, off, DrawCorner(gen));
        for (uint32_t off : {0x30u, 0x34u}) PutFloat(gRoofObject, off, gen() % 6 ? Nice(gen, 2.0f) : Wide(gen, 2.0f));
        static const int32_t kTypes[6] = {6, 6, 1, 2, 0x12, 3};
        PutRoofWord(gRoofObject, 0x20, gen() % 8 ? uint32_t(kTypes[gen() % 6]) : uint32_t(gen()));
        for (int f = 0; f < 4; ++f) gRoofObject[0x24 + f] = gen() % 4 ? uint8_t(gen() % 2) : uint8_t(gen());
        gCounts[0] = DrawEdgeCount(gen), gCounts[1] = DrawEdgeCount(gen);
        const uint32_t xs = gCounts[0], ys = gCounts[1];
        const uint32_t ringOffset = DrawIndex(gen), normalIndex = DrawIndex(gen), positionBase = DrawIndex(gen);
        gCoverMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
        gCoverPerturb = gen() % 2, gCoverSeed = uint32_t(gen()), gEdgeCalls = gInnerCalls = 0;
        gPerturbType = gCoverPerturb && gen() % 4 == 0;
        gCounting = side == 0 && !gPerturbType;
        if (gCounting) {
            int32_t type;
            std::memcpy(&type, gRoofObject + 0x20, 4);
            const auto ring = [&](uint32_t n) { return type == 6 && int32_t(n) - 8 > 7 ? n - 15 : 0u; };
            const uint32_t lengths[8] = {ys - 1, ring(ys), xs - 1, ring(xs), ys - 1, ring(ys), xs - 1, ring(xs)};
            uint32_t total = 0;
            for (int s = 0; s < 8; ++s) gSideEnds[s] = total += lengths[s];
            gEmptyRows += ys == 1, gEmptyColumns += xs == 1;
        }
        PutRoofPointer(gRoof, 0, gRoofVT);
        PutRoofWord(gRoof, 4, uint32_t(gen()));
        PutRoofPointer(gRoof, 8, &gFaces[0]);
        PutRoofPointer(gRoof, 0xc, &F(kShape));
        PutRoofPointer(gRoof, 0x10, &F(kNode));
        Face *face = &gFaces[1 + gen() % 3];
        if (gen() % 8 == 0) { // every corner and eave NaNs of different payloads and signs
            for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u, 0x30u, 0x34u}) PutFloat(gRoofObject, off, QuietNaN(gen));
            gNaNCases += gCounting;
        }
        ctx.Mark(side ? "ours" : "original");
        difftest::AllocationCounter heap;
        if (side) reinterpret_cast<cBaseSGRoof *>(gRoof)->cBaseSGRoof::AddEdgeFaces(reinterpret_cast<Mesh *>(face), ringOffset, normalIndex, positionBase);
        else original(gRoof, face, ringOffset, normalIndex, positionBase);
        heap.Stop();
        gCounting = false;
        Blob b = svcfx::gEv;
        b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
        b.push_back(gEdgeCalls), b.push_back(gInnerCalls);
        RoofWords(b, gRoof);
        for (uint32_t off = 4; off < sizeof gRoofObject; off += 4) {
            uint32_t w;
            std::memcpy(&w, gRoofObject + off, 4);
            b.push_back(w);
        }
        svcfx::CaptureFakes(b);
        return b;
    });
    static const char *const kSides[8] = {"low x", "inner low x", "low y", "inner low y",
                                          "high x", "inner high x", "high y", "inner high y"};
    static const char *const kOutcomes[3] = {"emitted", "skipped (0x3ecf00)", "skipped (0x3edd90)"};
    for (int s = 0; s < 8; ++s)
        for (int c = 0; c < (s % 2 ? 3 : 2); ++c)
            if (gEdgePaths[s][c] < 40) ctx.Fail("path %s %s hit %u times (under 40)", kSides[s], kOutcomes[c], gEdgePaths[s][c]);
    if (gEmptyRows < 40) ctx.Fail("path: no rows hit %u times (under 40)", gEmptyRows);
    if (gEmptyColumns < 40) ctx.Fail("path: no columns hit %u times (under 40)", gEmptyColumns);
    if (gNaNCases < 40) ctx.Fail("path: NaN operands hit %u times (under 40)", gNaNCases);
}

// ---- 0x18eb90 (RoofEdgeLine::IsOnLine) ----
float Ulps(float f, int32_t n)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    u += uint32_t(n);
    std::memcpy(&f, &u, 4);
    return f;
}

float DrawLineFloat(std::mt19937 &gen)
{
    static const uint32_t kSpecial[8] = {0x7fc00000u, 0xffc00001u, 0x7f800000u, 0xff800000u,
                                         0x80000000u, 0x00000001u, 0x7f7fffffu, 0x00800000u};
    switch (gen() % 16) {
    case 0: {
        float f;
        std::memcpy(&f, &kSpecial[gen() % 8], 4);
        return f;
    }
    case 1: return 0.0f;
    case 2: return Wide(gen, 40.0f);
    default: return float(int32_t(gen() % 161) - 80) * 0.5f;
    }
}

void RunIsOnLine(difftest::Context &ctx)
{
    auto original = ctx.Original<uint32_t(__thiscall *)(const void *, const float *)>(0x18eb90);
    uint32_t hits[2] = {};
    for (uint32_t draw = 0; draw < 200000; ++draw) {
        std::mt19937 gen(draw * 2654435761u + 0x18eb90u);
        nTSSG::RoofEdgeLine line;
        line.x = DrawLineFloat(gen), line.y = DrawLineFloat(gen);
        line.dx = gen() % 3 ? float(int32_t(gen() % 9) - 4) * 0.5f : DrawLineFloat(gen);
        line.dy = gen() % 3 ? float(int32_t(gen() % 9) - 4) * 0.5f : DrawLineFloat(gen);
        float point[2];
        if (gen() % 3) { // on the line, then moved some units in the last place
            const float t = float(int32_t(gen() % 41) - 20) * 0.25f;
            point[0] = line.x + t * line.dx, point[1] = line.y + t * line.dy;
            const int32_t spread = gen() % 2 ? 4 : 1 << (gen() % 20);
            const unsigned axis = gen() % 2;
            point[axis] = Ulps(point[axis], int32_t(gen() % (2 * spread + 1)) - spread);
        } else {
            point[0] = DrawLineFloat(gen), point[1] = DrawLineFloat(gen);
        }
        if (gen() % 8 == 0) { // quiet NaNs of close payloads, either sign: dot^2 carries dx's, the lengths' product the
                              // point's, so their difference sits at the bounds (and wraps near 0xffffffff)
            const auto nan = [&gen] {
                const uint32_t w = ((gen() % 2 ? 0x7fc00000u : 0x7fffffc0u) + gen() % 64) | (gen() % 2 ? 0x80000000u : 0u);
                float f;
                std::memcpy(&f, &w, 4);
                return f;
            };
            line.dx = nan();
            point[gen() % 2] = nan();
        }
        const uint8_t theirs = uint8_t(original(&line, point));
        const uint8_t ours = uint8_t(line.IsOnLine(point));
        ++ctx.cases;
        ++hits[theirs != 0];
        if (theirs != ours)
            ctx.Fail("draw %u: line (%08x %08x %08x %08x) point (%08x %08x): original %u, ours %u", draw, Bits(line.x),
                     Bits(line.y), Bits(line.dx), Bits(line.dy), Bits(point[0]), Bits(point[1]), theirs, ours);
    }
    if (hits[0] < 40) ctx.Fail("path: off the line hit %u times (under 40)", hits[0]);
    if (hits[1] < 40) ctx.Fail("path: on the line hit %u times (under 40)", hits[1]);
}

} // namespace
} // namespace sgroof

DIFF_TEST(BaseSGRoof_AddDiagonalEdgeFaces, 0x3e9d20) { sgroof::RunEdgeFaces(ctx); }
DIFF_TEST(BaseSGRoof_AddEdgeFaces, 0x3e89e0) { sgroof::RunGridEdgeFaces(ctx); }
DIFF_TEST(RoofEdgeLine_IsOnLine, 0x18eb90) { sgroof::RunIsOnLine(ctx); }
