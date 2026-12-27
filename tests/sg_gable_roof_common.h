#pragma once
// The gable scene roofs' shared test pieces (lane 261116f's tests/sg_gable_roof.cpp, made common by lane 261116k for the
// half gable's and pagoda gable's tests): the block draws, slot 14's runner over a variant (the gable's shared_vf_3e0fc0,
// the half gable's 0x3e1f50, the pagoda gable's 0x3e59f0), the roof's own slots as logging fakes, and the destructors'
// runner. Definitions in an anonymous namespace: one copy per test file. What slot 14's runner draws and compares is in
// tests/sg_gable_roof.cpp's header comment; the variants add:
// - holdsRoofs false (the half gable): the world database's GetRoofs is never asked (its fake would log), no counter.
// - pagoda: 0x3ed7e0 (IsPagodaPointCovered, ours) stood in for the cover test instead of 0x3ecf00 (logs id, the point's
//   bits, level and the fourth word; answers as StandCovered, junk above the byte); 0x7fe920 (BuildGableHeights, ours)
//   stood in on both sides (logs its words, the vector's size and capacity; fills its elements with drawn floats, one in
//   eight a quiet NaN of a drawn payload); the triangles' slot 3 (0x414870 for the even first, 0x414890 for the other
//   three; ours each tTriangleGable<...>::SetNormalCopy) stood in (logs the triangle's marker and the normal's bits). Path counters:
//   each slot 3 at least 40 times, NaN gable heights.
#include "sg/RoofFaces.h"
#include "difftest.h"
#include "code_patch.h"
#include "sg_lighting_common.h"
#include "sg_roof_cover_fixture.h"

#include "rz/cRZString.h"
#include "sg/RoofCover.h"
#include "sg/RoofTriangles.h"
#include "sg_roof_triangles_ours.h"
#include "sg/cGableRoof.h"
#include "sg_roof_lifetime.h"
#include "hook/SGRoofCode.h"
#include "world/cBaseRoofType.h"
#include "world/cBaseDiagonalRoof.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <optional>
#include <random>
#include <vector>

namespace sgroof {
namespace {

using nTSSG::cGableRoof;
using Mesh = nGZSceneGraph::cIIndexedMeshBuilder;

// The extra fakes (after the fixture's kFakeCount; svcfx has 24).
enum : unsigned {
    kGlass = kFakeCount, // the glass object GetClassObject hands out
    kOldGlass,           // the glass object already held
    kLevelService,       // 0x20df51's answer
    kPart68,
    kPart6c,
};

constexpr uint32_t kRoof = 0x1c; // the inline roof object in the block (the roof type's tRoofObject)

constexpr uint32_t evCovered = 0x1900, evNormalSide = 0x1901, evOpen = 0x1902, evPagodaCovered = 0x1903,
                   evGableHeights = 0x1904, evCtor = 0x1910, evEmit = 0x1920, evSetNormal = 0x1928,
                   evGlassGeometry = 0x1930, evLevelService = 0x1931, evVertexHeight = 0x1940, evRoofSlot = 0x1800;

void PutBlockWord(uint8_t *at, uint32_t offset, uint32_t w) { std::memcpy(at + offset, &w, 4); }
void PutBlockPointer(uint8_t *at, uint32_t offset, const void *p) { PutBlockWord(at, offset, P(p)); }
uint32_t BlockWord(const uint8_t *at, uint32_t offset)
{
    uint32_t w;
    std::memcpy(&w, at + offset, 4);
    return w;
}

uint32_t DrawWord(std::mt19937 &gen)
{
    switch (gen() % 4) {
    case 0: return gen() % 32;
    case 1: return 0u - gen() % 32; // wraps
    case 2: return uint32_t(gen());
    default: return gen() % 1024;
    }
}

uint32_t DrawVertexCount(std::mt19937 &gen) { return gen() % 5 == 0 ? 1 : gen() % 8 == 0 ? 2 : 1 + gen() % 16; }

// The inline roof's corners: sgcover's coordinates (a half-unit grid mostly) moved off 0 now and then.
float DrawCorner(std::mt19937 &gen)
{
    const float c = sgcover::DrawCoord(gen);
    return gen() % 6 == 0 ? c - float(int32_t(gen() % 9)) : c;
}

// The inline roof (corners, eaves flags and widths, type, id, level) drawn.
void DrawInlineRoof(std::mt19937 &gen, uint8_t *block)
{
    uint8_t *roof = block + kRoof;
    PutBlockWord(roof, 4, uint32_t(gen()));
    PutBlockWord(roof, 0x10, gen() % 2 ? gen() % 6 : uint32_t(gen()));
    for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u}) PutFloat(roof, off, DrawCorner(gen));
    for (uint32_t off : {0x30u, 0x34u}) PutFloat(roof, off, gen() % 6 ? Nice(gen, 2.0f) : Wide(gen, 2.0f));
    static const int32_t kTypes[6] = {1, 2, 0x12, 6, 0, 3};
    PutBlockWord(roof, 0x20, gen() % 8 ? uint32_t(kTypes[gen() % 6]) : uint32_t(gen()));
    for (int f = 0; f < 4; ++f) roof[0x24 + f] = gen() % 4 ? uint8_t(gen() % 2) : uint8_t(gen());
}

// The roof object slot 18 gives: its vtable, the eaves-flag byte +0x25 the top's halves follow, the level word, and
// (for the half gable's mesh) the bytes +0x26 / +0x27.
void DrawRoofObject(std::mt19937 &gen)
{
    std::memset(gRoofObject, 0, sizeof gRoofObject);
    PutBlockPointer(gRoofObject, 0, gRoofObjectVT);
    for (uint32_t off = 4; off < sizeof gRoofObject; off += 4) PutBlockWord(gRoofObject, off, uint32_t(gen()));
    PutBlockWord(gRoofObject, 0x10, gen() % 2 ? gen() % 6 : uint32_t(gen()));
    const uint32_t k = gen() % 4;
    gRoofObject[0x25] = k == 0 ? 0 : k == 1 ? 1 : k == 2 ? 0 : uint8_t(gen() | 1);
    for (uint32_t off : {0x26u, 0x27u}) {
        const uint32_t j = gen() % 4;
        gRoofObject[off] = j == 0 ? 0 : j == 1 ? 1 : j == 2 ? 0 : uint8_t(gen() | 1);
    }
}

// The block's words from +0x14 on (data: the roof type's and the subclass's words), after RoofWords' five.
void BlockWords(Blob &b, const uint8_t *block, uint32_t size)
{
    RoofWords(b, block);
    for (uint32_t off = 0x14; off < size; off += 4) b.push_back(BlockWord(block, off));
}

float QuietNaN(std::mt19937 &gen) { return sgcover::QuietNaN(gen); }

// ======== slot 14: AddTopFaces ========

struct Record {
    uint32_t word;
    uint16_t half;
    uint16_t rest; // whatever the stack held: never read
};

unsigned gCoverMode = 0, gOpenMode = 0; // 0 never covered (open), 1 always, 2 drawn per call
bool gPerturb = false;
uint32_t gSeed = 0, gCovers = 0, gOpens = 0, gSides = 0, gBuilds = 0, gGableCalls = 0, gNormalCalls = 0;
bool gCounting = false;
uint32_t gColumns = 0;
uint8_t *gBlock = nullptr; // the block under test
// Path counters (the original's side at 53-bit, cases without perturbation): [rising][triangle] covered / refused, and
// each constructor's triangles built, each slot 3 (the pagoda's) called.
uint32_t gCovered[2][2], gRefused[2][2], gBuilt[4], gNormals[2];
uint32_t gEmptyRows = 0, gEmptyColumns = 0, gAlongY[2], gNoRoofs = 0, gNaNCases = 0, gClassCases[3], gGableNaNs = 0;
bool gCellRising = false, gFirstCovered = false;
uint32_t gOpensInCell = 0;

// The inputs the code reads again (the heights record's data, the inline roof) or once (+0x25), changed after a call.
void Perturb(uint32_t h)
{
    if (!gPerturb) return;
    if (h % 3 == 0) gHeightsRecord[0] = gHeightsRecord[0] == gHeights[0] ? gHeights[1] : gHeights[0];
    uint8_t *roof = gBlock + kRoof;
    static const uint32_t kFloats[6] = {8, 0xc, 0x14, 0x18, 0x30, 0x34};
    if (h % 5 == 0) PutFloat(roof, kFloats[(h >> 8 & 7) % 6], float(int32_t(h >> 12 & 0x1f) - 8) * 0.5f);
    if (h % 7 == 0) PutBlockWord(roof, 4, Mix(h, 4));
    if (h % 11 == 0) PutBlockWord(roof, 0x10, Mix(h, 0x10) % 8);
    if (h % 13 == 0) gRoofObject[0x25] ^= 1;
    if (h % 17 == 0) roof[0x24 + (h >> 10 & 3)] ^= 1;
}

// Whether the cell (column, row) is split along its rising diagonal, as the code under test works it out (for the
// counters only: the image's GetMinX / GetMinY on the inline roof).
bool CellRising(uint32_t column, uint32_t row)
{
    using MinFn = float(__thiscall *)(const void *);
    const float minX = reinterpret_cast<MinFn>(GameAddress<void>(0x3f00d0))(gBlock + kRoof);
    const float minY = reinterpret_cast<MinFn>(GameAddress<void>(0x3f0140))(gBlock + kRoof);
    const volatile float x0 = float(column) * 0.5f + minX, y0 = float(row) * 0.5f + minY;
    const auto parity = [](float v) { return uint32_t(int64_t(double(v) + double(v))); };
    return ((parity(x0) + parity(y0)) & 1) == 0;
}

// The cover answer (both cover tests): counted, the inputs perturbed; the hash returned for the junk above the byte.
uint32_t CoverAnswer(bool &covered)
{
    const uint32_t h = Mix(gSeed, gCovers);
    covered = gCoverMode == 1 || (gCoverMode == 2 && h % 3 == 0);
    if (gCounting) {
        const uint32_t triangle = gCovers & 1, cell = gCovers >> 1;
        if (!triangle) {
            gCellRising = CellRising(cell % gColumns, cell / gColumns);
            gFirstCovered = covered, gOpensInCell = 0;
        }
        gCovered[gCellRising][triangle] += covered;
    }
    ++gCovers;
    return h;
}

uint32_t __cdecl StandCovered(uint32_t id, const float *point, uint32_t level, float *height, uint32_t fifth)
{
    Ev(evCovered), Ev(id), Ev(Bits(point[0])), Ev(Bits(point[1])), Ev(level), Ev(fifth);
    bool covered;
    const uint32_t h = CoverAnswer(covered);
    *height = float(int32_t(h >> 4 & 0xfff) - 0x800) * 0.25f;
    Perturb(h);
    return (h & 0xffffff00u) | uint32_t(covered);
}

uint32_t __cdecl StandPagodaCovered(uint32_t id, const float *point, uint32_t level, uint32_t fourth)
{
    Ev(evPagodaCovered), Ev(id), Ev(Bits(point[0])), Ev(Bits(point[1])), Ev(level), Ev(fourth);
    bool covered;
    const uint32_t h = CoverAnswer(covered);
    Perturb(h);
    return (h & 0xffffff00u) | uint32_t(covered);
}

uint32_t __cdecl StandNormalSide(const float *n)
{
    Ev(evNormalSide), Ev(Bits(n[0])), Ev(Bits(n[1])), Ev(Bits(n[2]));
    const uint32_t h = Mix(gSeed ^ 0x3f0240u, gSides++);
    static const uint8_t kSides[6] = {0, 1, 2, 4, 8, 0xff};
    return (h & 0xffffff00u) | kSides[(h >> 3) % 6];
}

uint32_t __cdecl StandOpen(uint32_t id, uint32_t level, const float *a, const float *b, const float *c, Record *edges,
                           uint32_t side)
{
    Ev(evOpen), Ev(id), Ev(level);
    for (const float *p : {a, b, c}) Ev(Bits(p[0])), Ev(Bits(p[1]));
    for (int i = 0; i < 3; ++i) Ev(edges[i].word), Ev(edges[i].half);
    Ev(side);
    const uint32_t h = Mix(gSeed ^ 0x3f14f0u, gOpens++);
    for (int i = 0; i < 3; ++i) {
        const uint32_t w = Mix(h, uint32_t(i));
        edges[i].word = w % 3 == 0 ? (w | 4u) : (w & ~4u);
        edges[i].half = uint16_t(w >> 7);
    }
    const bool open = gOpenMode == 0 || (gOpenMode == 2 && h % 3 != 0);
    if (gCounting) {
        const uint32_t triangle = gFirstCovered ? 1 : gOpensInCell++;
        gRefused[gCellRising][triangle] += !open;
    }
    Perturb(h >> 1);
    return (h & 0xffffff00u) | uint32_t(open);
}

// The triangle constructors (thiscall, 13 words, ret 0x34): the triangle gets a marker at +0 and a builder face (counted)
// or null at +8.
template <unsigned K>
void *__fastcall StandTriangle(uint8_t *self, void *, uint32_t side, Mesh *mesh, uint32_t hasNormal, uint32_t xs,
                               uint32_t ys, uint32_t column, uint32_t row, uint32_t positionBase, const void *heights,
                               uint32_t zero1, uint32_t zero2, const Record *edges, uint32_t otherCount)
{
    Ev(evCtor + K), Ev(side), Ev(Norm(P(mesh))), Ev(hasNormal), Ev(xs), Ev(ys), Ev(column), Ev(row), Ev(positionBase);
    Ev(Norm(P(heights))), Ev(zero1), Ev(zero2);
    for (int i = 0; i < 3; ++i) Ev(edges[i].word), Ev(edges[i].half);
    Ev(otherCount);
    const uint32_t h = Mix(gSeed ^ 0x412a20u, gBuilds++);
    PutBlockWord(self, 0, 0x7a000000u | K << 16 | (gBuilds & 0xffff));
    Face *face = h % 4 == 0 ? nullptr : &gFaces[1 + h % 3];
    if (face) ++F(kFaceBase[face - gFaces]).refs;
    PutBlockPointer(self, 8, face);
    if (gCounting) ++gBuilt[K];
    return self;
}

// The half hipped triangles' (15 words, ret 0x3c): the same with the two rise flags after the heights.
uint32_t gRiseCases[2][2];
template <unsigned K>
void *__fastcall StandTriangleRises(uint8_t *self, void *, uint32_t side, Mesh *mesh, uint32_t hasNormal, uint32_t xs,
                                    uint32_t ys, uint32_t column, uint32_t row, uint32_t positionBase,
                                    const void *heights, uint32_t risesX, uint32_t risesY, uint32_t zero1,
                                    uint32_t zero2, const Record *edges, uint32_t otherCount)
{
    // Narrowing (lane 261212p): the flags are bytes the original pushes as whole stack words (their upper bytes stale);
    // the constructors keep the low byte only, so only it is logged.
    Ev(evCtor + 8 + K), Ev(risesX & 0xffu), Ev(risesY & 0xffu);
    if (gCounting) ++gRiseCases[(risesX & 0xffu) != 0][(risesY & 0xffu) != 0];
    return StandTriangle<K>(self, nullptr, side, mesh, hasNormal, xs, ys, column, row, positionBase, heights, zero1,
                            zero2, edges, otherCount);
}

void __fastcall StandEmit(uint8_t *self, void *)
{
    Ev(evEmit), Ev(BlockWord(self, 0)), Ev(Norm(BlockWord(self, 8)));
}

// The pagoda's: the gable heights into the slot's local vector (its three words: first, last, end), and the triangles'
// slot 3 (0: 0x414870, 1: 0x414890).
void FillGableHeights(float **vector)
{
    const uint32_t n = uint32_t(vector[1] - vector[0]);
    Ev(n), Ev(uint32_t(vector[2] - vector[0]));
    const uint32_t seed = Mix(gSeed ^ 0x7fe920u, gGableCalls++);
    bool nan = false;
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t h = Mix(seed, i);
        if (h % 8 == 0) vector[0][i] = Fl(0x7fc00000u | (h & 0x803fff00u)), nan = true;
        else vector[0][i] = float(int32_t(h >> 8 & 0xffff) - 0x8000) * 0.0078125f;
    }
    if (gCounting) gGableNaNs += nan;
}
void __cdecl StandGableHeights(uint32_t xs, uint32_t ys, uint32_t alongY, float **vector, uint32_t raised)
{
    Ev(evGableHeights), Ev(xs), Ev(ys), Ev(alongY), Ev(raised);
    FillGableHeights(vector);
}
// The pagoda half gable's (0x7fea40): the same with the two rise words (noEavesX, noEavesY).
void __cdecl StandHalfGableHeights(uint32_t xs, uint32_t ys, uint32_t alongY, float **vector, uint32_t risesX,
                                   uint32_t risesY, uint32_t raised)
{
    Ev(evGableHeights + 0x10), Ev(xs), Ev(ys), Ev(alongY), Ev(risesX), Ev(risesY), Ev(raised);
    FillGableHeights(vector);
}

// The pagoda hipped's (0x7f65b0, BuildHipHeights): the hip heights into the local vector.
void __cdecl StandPagodaHipHeights(uint32_t xs, uint32_t ys, float **vector)
{
    Ev(evGableHeights + 0x20), Ev(xs), Ev(ys);
    FillGableHeights(vector);
}

template <unsigned K> void __fastcall StandSetNormal(uint8_t *self, void *, float x, float y, float z)
{
    Ev(evSetNormal + K), Ev(BlockWord(self, 0)), Ev(Bits(x)), Ev(Bits(y)), Ev(Bits(z));
    ++gNormalCalls;
    if (gCounting) ++gNormals[K];
}

// One slot 14 body under test and the classes whose vtables hold it.
struct TopFacesCase {
    const char *what;
    uint32_t body;          // the image's slot 14
    unsigned classes;       // 1 to 3
    uint32_t vtables[3];
    const char *names[3];
    bool holdsRoofs;        // GetRoofs asked and the manager counted while running (the gable's, the pagoda's)
    bool pagoda;            // 0x3ed7e0, 0x7fe920 and the triangles' slot 3
    uint32_t ctors[4];      // the triangle constructors: even first, even second, odd first, odd second
    void (*ours)(uint8_t *block, Mesh *mesh, uint32_t positionBase, uint32_t normalIndex);
    bool halfHeights = false; // pagoda: the half gable heights (0x7fea40) instead of the gable's (0x7fe920)
    bool hipHeights = false;  // pagoda: the hip heights (0x7f65b0) instead
    bool rises = false;       // the triangle constructors take the two rise flags (the half hipped's; StandTriangleRises)
    void (*draw)(std::mt19937 &gen) = nullptr; // more draws, after the roof object's
};

template <class EvenFirst, class EvenSecond, class OddFirst, class OddSecond>
void RunAddTopFaces(difftest::Context &ctx, const TopFacesCase &c)
{
    using TopFn = void(__thiscall *)(void *, Mesh *, uint32_t, uint32_t);
    const TopFn body = ctx.Original<TopFn>(c.body);
    for (unsigned k = 0; k < c.classes; ++k)
        if (GameAddress<void *>(c.vtables[k])[14] != reinterpret_cast<void *>(body))
            ctx.Fail("the %s vtable's slot 14 is not 0x%x", c.names[k], c.body);
    Cells cells;
    std::optional<shape::StandIn> covered, gable;
    std::optional<roofours::SetNormalStandIns> normals;
    if (c.pagoda) {
        covered.emplace(0x3ed7e0u, &nTSSG::IsPagodaPointCovered, reinterpret_cast<const void *>(&StandPagodaCovered));
        if (c.hipHeights)
            gable.emplace(0x7f65b0u, &nTSWorld::BuildHipHeights, reinterpret_cast<const void *>(&StandPagodaHipHeights));
        else if (c.halfHeights)
            gable.emplace(0x7fea40u, &nTSWorld::BuildHalfGableHeights,
                          reinterpret_cast<const void *>(&StandHalfGableHeights));
        else
            gable.emplace(0x7fe920u, &nTSWorld::BuildGableHeights, reinterpret_cast<const void *>(&StandGableHeights));
        normals.emplace(&StandSetNormal<0>, &StandSetNormal<1>);
    } else {
        covered.emplace(0x3ecf00u, &nTSSG::IsRoofEdgeCovered, &StandCovered);
    }
    shape::StandIn normalSide(0x3f0240, &nTSSG::RoofNormalSide, reinterpret_cast<const void *>(&StandNormalSide));
    shape::StandIn open(0x3f14f0, &nTSSG::RoofTriangleOpen, reinterpret_cast<const void *>(&StandOpen));
    const auto stand = [&](auto plain, auto rises) {
        return c.rises ? reinterpret_cast<const void *>(rises) : reinterpret_cast<const void *>(plain);
    };
    shape::StandIn ctor0(c.ctors[0], roofours::Ours<EvenFirst>::Constructor(), stand(&StandTriangle<0>, &StandTriangleRises<0>));
    shape::StandIn ctor1(c.ctors[1], roofours::Ours<EvenSecond>::Constructor(), stand(&StandTriangle<1>, &StandTriangleRises<1>));
    shape::StandIn ctor2(c.ctors[2], roofours::Ours<OddFirst>::Constructor(), stand(&StandTriangle<2>, &StandTriangleRises<2>));
    shape::StandIn ctor3(c.ctors[3], roofours::Ours<OddSecond>::Constructor(), stand(&StandTriangle<3>, &StandTriangleRises<3>));
    shape::StandIn emit(0x413510u, &nTSSG::cBasePolygon::Emit, &StandEmit);
    std::memset(gCovered, 0, sizeof gCovered), std::memset(gRefused, 0, sizeof gRefused);
    std::memset(gBuilt, 0, sizeof gBuilt), std::memset(gAlongY, 0, sizeof gAlongY);
    std::memset(gClassCases, 0, sizeof gClassCases), std::memset(gNormals, 0, sizeof gNormals);
    std::memset(gRiseCases, 0, sizeof gRiseCases);
    gEmptyRows = gEmptyColumns = gNoRoofs = gNaNCases = gGableNaNs = 0;
    SidesAtBothPrecisions(ctx, c.what, 2500, true, [&](uint32_t draw, int side) {
        BeginSide();
        std::mt19937 gen(draw * 2654435761u + c.body);
        const unsigned cls = draw % c.classes;
        BeginBigRoof(c.vtables[cls]);
        gBlock = gBigRoof;
        for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(gen()));
        PutBlockPointer(gBigRoof, 0, gBigRoofVT);
        PutBlockPointer(gBigRoof, 8, &gFaces[0]);
        PutBlockPointer(gBigRoof, 0xc, &F(kShape));
        PutBlockPointer(gBigRoof, 0x10, &F(kNode));
        DrawInlineRoof(gen, gBigRoof);
        DrawRoofObject(gen);
        if (c.draw) c.draw(gen);
        gCounts[0] = DrawVertexCount(gen), gCounts[1] = DrawVertexCount(gen);
        for (auto &heights : gHeights)
            for (float &v : heights) v = gen() % 6 ? Nice(gen, 4.0f) : Wide(gen, 4.0f);
        gHeightsRecord[0] = gHeights[gen() % 2];
        const bool noRoofs = gen() % 6 == 0;
        F(kWorld).Set(36, "", noRoofs ? nullptr : &F(kRoofs));
        const uint32_t positionBase = DrawWord(gen), normalIndex = gen() % 3 ? gen() % 2 : DrawWord(gen);
        gCoverMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
        gOpenMode = gen() % 4 == 0 ? 0 : gen() % 3 == 0 ? 1 : 2;
        gPerturb = gen() % 2, gSeed = uint32_t(gen());
        gCovers = gOpens = gSides = gBuilds = gGableCalls = gNormalCalls = 0;
        Face *mesh = &gFaces[1 + gen() % 3];
        bool nan = false;
        if (gen() % 8 == 0) { // the corners, eaves and heights quiet NaNs of drawn payloads and signs
            for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u, 0x30u, 0x34u}) PutFloat(gBigRoof + kRoof, off, QuietNaN(gen));
            for (auto &heights : gHeights)
                for (float &v : heights) v = QuietNaN(gen);
            nan = true;
        }
        gColumns = gCounts[0] - 1;
        gCounting = side == 0 && draw < 0x100000 && !gPerturb;
        if (side == 0 && draw < 0x100000) {
            const uint32_t xs = gCounts[0], ys = gCounts[1];
            gEmptyRows += ys == 1, gEmptyColumns += ys > 1 && xs == 1;
            if (xs > 1 && ys > 1) ++gAlongY[gRoofObject[0x25] != 0];
            gNoRoofs += noRoofs, gNaNCases += nan, ++gClassCases[cls];
        }
        ctx.Mark(side ? "ours" : "original");
        difftest::AllocationCounter heap;
        if (side) c.ours(gBigRoof, reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
        else reinterpret_cast<TopFn>(gBigRoofVT[14])(gBigRoof, reinterpret_cast<Mesh *>(mesh), positionBase, normalIndex);
        heap.Stop();
        gCounting = false;
        Blob b = svcfx::gEv;
        b.push_back(0xeeee), b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
        b.push_back(gCovers), b.push_back(gOpens), b.push_back(gSides), b.push_back(gBuilds);
        b.push_back(gGableCalls), b.push_back(gNormalCalls);
        b.push_back(Norm(P(gHeightsRecord[0] == gHeights[0] ? gHeightsRecord : nullptr)));
        BlockWords(b, gBigRoof, sizeof gBigRoof);
        svcfx::CaptureFakes(b);
        return b;
    });
    static const char *const kDiagonals[2] = {"falling", "rising"};
    for (int r = 0; r < 2; ++r)
        for (int t = 0; t < 2; ++t) {
            if (gCovered[r][t] < 40) ctx.Fail("path %s triangle %d covered hit %u times (under 40)", kDiagonals[r], t, gCovered[r][t]);
            if (gRefused[r][t] < 40) ctx.Fail("path %s triangle %d refused hit %u times (under 40)", kDiagonals[r], t, gRefused[r][t]);
        }
    for (int k = 0; k < 4; ++k)
        if (gBuilt[k] < 40) ctx.Fail("path: constructor %d built %u times (under 40)", k, gBuilt[k]);
    for (unsigned k = 0; k < c.classes; ++k)
        if (gClassCases[k] < 40) ctx.Fail("path: the %s's vtable hit %u times (under 40)", c.names[k], gClassCases[k]);
    if (gEmptyRows < 40) ctx.Fail("path: no rows hit %u times (under 40)", gEmptyRows);
    if (gEmptyColumns < 40) ctx.Fail("path: no columns hit %u times (under 40)", gEmptyColumns);
    if (gAlongY[0] < 40) ctx.Fail("path: halves along x hit %u times (under 40)", gAlongY[0]);
    if (gAlongY[1] < 40) ctx.Fail("path: halves along y hit %u times (under 40)", gAlongY[1]);
    if (c.holdsRoofs && gNoRoofs < 40) ctx.Fail("path: GetRoofs null hit %u times (under 40)", gNoRoofs);
    if (gNaNCases < 40) ctx.Fail("path: NaN operands hit %u times (under 40)", gNaNCases);
    if (c.pagoda) {
        for (unsigned k = 0; k < 2; ++k)
            if (gNormals[k] < 40) ctx.Fail("path: slot 3 (%u) called %u times (under 40)", k, gNormals[k]);
        if (gGableNaNs < 40) ctx.Fail("path: NaN gable heights hit %u times (under 40)", gGableNaNs);
    }
    if (c.rises)
        for (int x = 0; x < 2; ++x)
            for (int y = 0; y < 2; ++y)
                if (gRiseCases[x][y] < 40) ctx.Fail("path: rises x %d, y %d built %u times (under 40)", x, y, gRiseCases[x][y]);
}

// ======== the roof's own slots, faked (BuildMesh, Rebuild) ========

template <unsigned Slot> void __fastcall RoofSlotPlain(void *self, void *) { Ev(evRoofSlot + Slot), Ev(Norm(P(self))); }
template <unsigned Slot> void __fastcall RoofSlotMesh(void *self, void *, Mesh *mesh)
{
    Ev(evRoofSlot + Slot), Ev(Norm(P(self))), Ev(Norm(P(mesh)));
}
void __fastcall RoofSlot9(void *self, void *, Mesh *mesh, float x, float y, float z)
{
    Ev(evRoofSlot + 9), Ev(Norm(P(self))), Ev(Norm(P(mesh))), Ev(Bits(x)), Ev(Bits(y)), Ev(Bits(z));
}
void __fastcall RoofSlot12(void *self, void *, Mesh *mesh, uint32_t a, uint32_t b, uint32_t c)
{
    Ev(evRoofSlot + 12), Ev(Norm(P(self))), Ev(Norm(P(mesh))), Ev(a), Ev(b), Ev(c);
}
void __fastcall RoofSlot14(void *self, void *, Mesh *mesh, uint32_t a, uint32_t b)
{
    Ev(evRoofSlot + 14), Ev(Norm(P(self))), Ev(Norm(P(mesh))), Ev(a), Ev(b);
}

// ======== the destructors ========

// One class's destructor pair. glass: the glass gable's members (+0x64 .. +0x98).
struct DestructorCase {
    const char *name;
    uint32_t vtable, destructRva, deletingRva, size;
    bool glass;
    void (*destruct)(uint8_t *block);
    void *(*deleting)(uint8_t *block, uint32_t flags);
};

// A part's Release during a destructor also logs the block's three vtable words at that moment (each destructor
// stores its own vtables before releasing its members, and the bases' after).
constexpr uint32_t evVTablesSeen = 0x1950;
PartReleaseTables releaseTables;

uint32_t ReleaseSeeingVTables(svcfx::Obj *self, uint32_t *args)
{
    Ev(evVTablesSeen);
    for (uint32_t off : {0u, 0x14u, 0x1cu}) Ev(Norm(releaseTables.AtRelease(gWatchedRoof, off)));
    return ReleaseSeeingRoof(self, args);
}
// The node's ClearParts (slot 33) logs them too: the tall gable's destructor calls it between its own vtables and
// the roof type's.
uint32_t ClearSeeingVTables(svcfx::Obj *, uint32_t *)
{
    releaseTables.Observe(gWatchedRoof);
    Ev(evVTablesSeen + 1);
    for (uint32_t off : {0u, 0x14u, 0x1cu}) Ev(Norm(roofcode::Destroyed(gWatchedRoof, off)));
    return 0;
}

// deleting: 0 Destruct only, 1 the deleting destructor (flags drawn with and without bit 0).
void RunDestructors(difftest::Context &ctx, const DestructorCase &c, bool deleting)
{
    auto destruct = ctx.Original<void(__thiscall *)(void *)>(c.destructRva);
    auto deletingFn = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(c.deletingRva);
    Cells cells;
    shape::DeleteRecorder deletes;
    uint32_t paths[3] = {};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 gen(seed * 2654435761u + c.deletingRva + (deleting ? 1u : 0u));
        const unsigned flagKind = deleting ? gen() % 3 : 0;
        const uint32_t flags = flagKind == 0 ? (uint32_t(gen()) & ~1u) : flagKind == 1 ? 1u : uint32_t(gen()) | 1u;
        const uint32_t members = gen() % 4, glassParts = gen() % 8;
        const size_t heights = gen() % 3 == 0 ? 0 : gen() % 2 ? gen() % 20 : 1024 + gen() % 600;
        const bool longName = gen() % 2;
        std::vector<uint32_t> words(c.size / 4);
        for (uint32_t &w : words) w = uint32_t(gen());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            BeginBigRoof(c.vtable); // the vtable copy (the block itself is a heap block here)
            for (unsigned part : {unsigned(kShape), unsigned(kNode), unsigned(kOldMesh), unsigned(kGlass), unsigned(kPart68),
                                  unsigned(kPart6c)}) // kOldMesh: gFaces[0]'s virtual base, the mesh builder's Release
                F(part).Set(2, "", 0u, &ReleaseSeeingVTables);
            F(kNode).Set(33, "", 0u, &ClearSeeingVTables);
            uint8_t *block = static_cast<uint8_t *>(::operator new(c.size));
            svcfx::AddRange(block, c.size, 0x790000);
            std::memcpy(block, words.data(), c.size);
            PutBlockPointer(block, 0, gBigRoofVT);
            PutBlockPointer(block, 8, members & 1 ? &gFaces[0] : nullptr);
            PutBlockPointer(block, 0xc, members & 2 ? &F(kShape) : nullptr);
            PutBlockPointer(block, 0x10, &F(kNode));
            auto *vec = new (block + 0x54) std::vector<float>(heights, 1.5f);
            const void *heightsBlock = vec->data();
            const void *nameBlock = nullptr;
            if (c.glass) {
                PutBlockPointer(block, 0x64, glassParts & 1 ? &F(kGlass) : nullptr);
                PutBlockPointer(block, 0x68, glassParts & 2 ? &F(kPart68) : nullptr);
                PutBlockPointer(block, 0x6c, glassParts & 4 ? &F(kPart6c) : nullptr);
                auto *name = reinterpret_cast<cRZString *>(block + 0x78);
                name->Construct(longName ? "roof-glass-texture-name-longer-than-sixteen" : "glass");
                if (longName) nameBlock = name->mString.data();
            }
            releaseTables = {side != 0};
            gWatchedRoof = block;
            ctx.Mark(side ? "ours" : "original");
            void *result = nullptr;
            deletes.Begin();
            if (side) {
                if (deleting) result = c.deleting(block, flags);
                else c.destruct(block);
            } else if (deleting) {
                result = deletingFn(block, flags);
            } else {
                destruct(block);
            }
            deletes.End();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(result == block);
            RoofWords(b, block);
            for (uint32_t off = 0x14; off < c.size; off += 4) {
                const uint32_t w = roofcode::Destroyed(block, off); // 0x1c: the destroyed type's roof object table
                if (off == 0x14 || off == 0x1c || off == 0x64 || off == 0x68 || off == 0x6c || off == 0x78) b.push_back(Norm(w));
                else if (off == 0x54 || off == 0x58 || off == 0x5c) b.push_back(w != 0);
                else if (off >= 0x7c && off < 0x8c) b.push_back(off == 0x7c ? (w & 0xff) : 0u); // the string's buffer
                else b.push_back(w);
            }
            b.push_back(uint32_t(deletes.Count()));
            bool deleted = false;
            for (int i = 0; i < deletes.Count(); ++i) {
                const void *at = deletes.At(i).block;
                b.push_back(at == block ? 1u : at == heightsBlock ? 2u : at == nameBlock ? 3u : 4u);
                b.push_back(deletes.At(i).size);
                deleted = deleted || at == block;
            }
            svcfx::CaptureFakes(b);
            deletes.Release();
            if (!deleted) ::operator delete(block);
            outcome[side] = b;
        }
        ++paths[flagKind];
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], c.name, seed)) return;
    }
    if (deleting)
        for (int k = 0; k < 3; ++k)
            if (paths[k] < 40) ctx.Fail("path: flags kind %d hit %u times (under 40)", k, paths[k]);
}

// ======== slot 19: Rebuild (the gable's 0x3ef2e0 and 0x3efe80, the half gable's 0x3ef570) ========

alignas(16) uint8_t gShapeState[0x20]; // a state block slot 52 may hand back instead of the caller's copy
uint32_t gStateWord = 0;
bool gStateOwn = false;

uint32_t ShapeState(Obj *, uint32_t *args)
{
    uint8_t *copy = reinterpret_cast<uint8_t *>(uintptr_t(args[0]));
    for (uint32_t off = 0; off < 0x20; off += 4) PutBlockWord(copy, off, Mix(gStateWord, off));
    PutBlockWord(copy, 0x10, gStateWord);
    if (!gStateOwn) return args[0];
    for (uint32_t off = 0; off < 0x20; off += 4) PutBlockWord(gShapeState, off, Mix(gStateWord, off + 1));
    PutBlockWord(gShapeState, 0x10, gStateWord);
    PutBlockWord(copy, 0x10, gStateWord ? 0u : 1u); // the copy says the opposite: the word must be read from the answer
    return P(gShapeState);
}

void __fastcall StandBuildMesh(void *self, void *, Mesh *mesh)
{
    Ev(evRoofSlot + 0x24), Ev(Norm(P(self))), Ev(Norm(P(mesh)));
}

// The mesh (meshRva, ours ourMesh) stood in on both sides; ours: our Rebuild on the block.
template <class MeshOwner>
void RunRebuildOf(difftest::Context &ctx, const char *name, uint32_t vtable, uint32_t rva, uint32_t meshRva,
                  MeshOwner ourMesh, void (*ours)(uint8_t *))
{
    auto original = ctx.Original<void(__thiscall *)(void *)>(rva);
    Cells cells;
    shape::StandIn mesh(meshRva, ourMesh, &StandBuildMesh);
    uint32_t paths[2][2] = {};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        const bool cached = seed % 2, stateSet = seed / 2 % 2;
        std::mt19937 gen(seed * 2654435761u + rva);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            BeginBigRoof(vtable);
            gBigRoofVT[7] = reinterpret_cast<void *>(&RoofSlotPlain<7>);
            gBigRoofVT[8] = reinterpret_cast<void *>(&RoofSlotPlain<8>);
            gBigRoofVT[24] = reinterpret_cast<void *>(&RoofSlotMesh<24>);
            svcfx::AddRange(gShapeState, sizeof gShapeState, 0x7a0000);
            std::mt19937 g(seed * 2654435761u + rva);
            for (uint32_t off = 0; off < sizeof gBigRoof; off += 4) PutBlockWord(gBigRoof, off, uint32_t(g()));
            PutBlockPointer(gBigRoof, 0, gBigRoofVT);
            PutBlockPointer(gBigRoof, 8, g() % 4 ? &gFaces[0] : nullptr);
            PutBlockPointer(gBigRoof, 0xc, &F(kShape));
            PutBlockPointer(gBigRoof, 0x10, g() % 4 ? &F(kNode) : nullptr);
            DrawRoofObject(g);
            F(kMgr).Set(9, "d", &F(kLevel));
            F(kLevel).Set(94, "p");
            F(kShape).Set(52, "p", 0u, &ShapeState);
            F(kShape).Set(42, "d");
            F(kShape).Set(41, "pd");
            F(kShape).Set(34, "xx", 0u, &LogBindNames);
            gStateWord = stateSet ? (g() % 2 ? 1u : uint32_t(g()) | 0x100u) : 0u;
            gStateOwn = g() % 3 == 0;
            *GameAddress<void *>(kSgCell) = cached ? &F(kSys) : nullptr;
            ctx.Mark(side ? "ours" : "original");
            difftest::AllocationCounter heap;
            if (side) ours(gBigRoof);
            else original(gBigRoof);
            heap.Stop();
            Blob b = svcfx::gEv;
            b.push_back(0xeeee), b.push_back(Norm(*GameAddress<uint32_t>(kSgCell)));
            b.push_back(uint32_t(heap.Blocks())), b.push_back(uint32_t(heap.Allocations()));
            BlockWords(b, gBigRoof, cGableRoof::kSize);
            svcfx::CaptureFakes(b);
            outcome[side] = b;
        }
        (void)gen;
        ++paths[cached][stateSet];
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], name, seed)) return;
    }
    for (int c = 0; c < 2; ++c)
        for (int s = 0; s < 2; ++s)
            if (paths[c][s] < 40) ctx.Fail("path: cell %d state word %d hit %u times (under 40)", c, s, paths[c][s]);
}

// Our members as plain functions for the cases above.
template <class Roof> void OurRebuild(uint8_t *block) { reinterpret_cast<Roof *>(block)->Roof::Rebuild(); }

template <class Roof> void OurTopFaces(uint8_t *block, Mesh *mesh, uint32_t positionBase, uint32_t normalIndex)
{
    reinterpret_cast<Roof *>(block)->Roof::AddTopFaces(mesh, positionBase, normalIndex);
}
template <class Roof> void OurDestruct(uint8_t *block) { reinterpret_cast<Roof *>(block)->Roof::~Roof(); }
template <void (*Body)()> void *OurDeleting(uint8_t *block, uint32_t flags)
{
    return reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(Body)(block, flags);
}

} // namespace
} // namespace sgroof
