#pragma once
// The lot imposter's roof shells' shared fixture (tests/sg_roof_imposter_mesh.cpp plain, _round.cpp, _diagonal.cpp,
// _pagoda.cpp; src/sg/RoofImposterMesh*.cpp): the writers are called directly on the base roof fixture's roof object
// (tests/sg_base_roof_fixture.h, gRoofObject) and a mesh builder face, the original against ours.
//
// fakes: cIIndexedMeshBuilder, tRoofObject, cDiagonalHalfGableRoofType, cDiagonalGableRoofType,
// cDiagonalHippedRoofType, cDiagonalHalfHippedRoofType (their constructors stood in, the block drawn), cIGZFrameWork,
// the pagoda settings property set (see RunPagoda)
//
// Every mesh slot (0 Reset, 1 Finish, 9 AddPosition, 10 AddNormal, 11 AddTexCoord, 12 AddColour, 27 SetGroupName,
// 28 MarkUnknown, 29 CommitGroup, 35 / 36 / 37 the indices) logs into one ordered log (the face, floats as bits, the
// other arguments); a call to a slot a writer does not use is logged the same way (so a difference shows). Any call
// may throw (a drawn call number; the half hipped's vertex counts and the diagonal's operator new, type constructor,
// AddRef and type counts too). The roof object's words are drawn: the corners
// (+8 / +0xc / +0x14 / +0x18) and eaves (+0x30 / +0x34) nice, wide, tiny, zero, negative, NaN (pairs of different
// payloads) and infinite; the type (+0x20, which the getters read) from the kinds that matter to them; the four flag
// bytes (+0x24 to +0x27) 0, 1 or another value; the pitch (+0x28) nice, around RoofEavesDrop's limit or of a kind;
// the corners sometimes under 1 apart (the mansard's early return on either axis); the half hipped's counts with its
// three comparisons planted equal and one either side. At the game's float mode only
// (53-bit, round to nearest).
#include "code_patch.h"
#include "difftest.h"
#include "sg_base_roof_fixture.h"

#include "gz/cGZPropertySet.h"   // gzany::kFloat32VTable
#include "gz/cIGZPropertySet.h"  // GZServiceString
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "sg/RoofImposterMesh.h"
#include "world/cBaseDiagonalRoof.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>

#pragma warning(disable : 4505) // each test file uses only some of these

namespace sgroof {
namespace {

using Mesh = nGZSceneGraph::cIIndexedMeshBuilder;
using Roof = nTSWorld::tRoofObject;
using WriterFn = void(__cdecl *)(const void *, Mesh *);
using OursFn = void(__cdecl *)(const Roof *, Mesh *);

constexpr uint32_t evMesh = 0x1c00, evThrow = 0x1c42;

uint32_t gCalls = 0, gThrowAt = 0, gColours = 0;

float FloatOf(uint32_t b)
{
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

// ======== the mesh face ========

void Tick(uint32_t what)
{
    ++gCalls;
    if (gCalls == gThrowAt) {
        Ev(evThrow), Ev(what);
        throw int(0x5eed0000 + what);
    }
}

void __fastcall MeshValue(Face *self, void *, uint32_t v) // slot 0
{
    Ev(evMesh + 0), Ev(Norm(P(self))), Ev(v);
    Tick(0);
}
template <unsigned Slot> void __fastcall MeshPlain(Face *self, void *)
{
    Ev(evMesh + Slot), Ev(Norm(P(self)));
    Tick(Slot);
}
template <unsigned Slot> void __fastcall MeshVector(Face *self, void *, const float *p)
{
    Ev(evMesh + Slot), Ev(Norm(P(self))), Ev(Bits(p[0])), Ev(Bits(p[1])), Ev(Bits(p[2]));
    Tick(Slot);
}
void __fastcall MeshTexCoord(Face *self, void *, const float *p, uint32_t set)
{
    Ev(evMesh + 11), Ev(Norm(P(self))), Ev(Bits(p[0])), Ev(Bits(p[1])), Ev(set);
    Tick(11);
}
void __fastcall MeshColour(Face *self, void *, const float *rgba, uint32_t set)
{
    Ev(evMesh + 12), Ev(Norm(P(self)));
    for (int i = 0; i < 4; ++i) Ev(Bits(rgba[i]));
    Ev(set);
    ++gColours;
    Tick(12);
}
void __fastcall MeshGroupName(Face *self, void *, const char *name)
{
    Ev(evMesh + 27), Ev(Norm(P(self))), Ev(Norm(P(name)));
    Tick(27);
}
template <unsigned Slot> void __fastcall MeshIndex(Face *self, void *, uint32_t v)
{
    Ev(evMesh + Slot), Ev(Norm(P(self))), Ev(v);
    Tick(Slot);
}
void __fastcall MeshTexIndex(Face *self, void *, uint32_t v, uint32_t set)
{
    Ev(evMesh + 37), Ev(Norm(P(self))), Ev(v), Ev(set);
    Tick(37);
}

void SetFaceSlots()
{
    gFaceVT[0] = reinterpret_cast<void *>(&MeshValue);
    gFaceVT[1] = reinterpret_cast<void *>(&MeshPlain<1>);
    gFaceVT[9] = reinterpret_cast<void *>(&MeshVector<9>);
    gFaceVT[10] = reinterpret_cast<void *>(&MeshVector<10>);
    gFaceVT[11] = reinterpret_cast<void *>(&MeshTexCoord);
    gFaceVT[12] = reinterpret_cast<void *>(&MeshColour);
    gFaceVT[27] = reinterpret_cast<void *>(&MeshGroupName);
    gFaceVT[28] = reinterpret_cast<void *>(&MeshPlain<28>);
    gFaceVT[29] = reinterpret_cast<void *>(&MeshPlain<29>);
    gFaceVT[35] = reinterpret_cast<void *>(&MeshIndex<35>);
    gFaceVT[36] = reinterpret_cast<void *>(&MeshIndex<36>);
    gFaceVT[37] = reinterpret_cast<void *>(&MeshTexIndex);
}

// The roof object's vertex counts (slots 0 x, 1 y) for the writers that ask (the half hipped): logged as the fixture's,
// and a call that may throw.
uint32_t __fastcall TickCountX(void *self, void *)
{
    Ev(evCount), Ev(Norm(P(self))), Ev(0);
    Tick(100);
    return gCounts[0];
}
uint32_t __fastcall TickCountY(void *self, void *)
{
    Ev(evCount), Ev(Norm(P(self))), Ev(1);
    Tick(101);
    return gCounts[1];
}

// ======== the draws ========

enum Kind : unsigned { kNice, kWide, kTiny, kZero, kNegative, kNaN, kInfinite, kKinds };
const char *const kKindNames[kKinds] = {"nice", "wide", "tiny", "zero", "negative", "NaN", "infinite"};

float QuietOrSignallingNaN(std::mt19937 &g)
{
    const uint32_t w = g() % 4 ? (uint32_t(g()) & 0x803fffffu) | 0x7fc00000u : (uint32_t(g()) & 0x803fffffu) | 0x7f800001u;
    return FloatOf(w);
}

// A value of a kind: nice (a fifth-unit grid to `nice`, or its ulp neighbours), wide, tiny (denormal), zero (either
// sign), negative, NaN, infinite.
float Draw(std::mt19937 &g, Kind k, float nice)
{
    switch (k) {
    case kNice: {
        const float v = float(g() % uint32_t(nice * 5.0f + 1.0f)) * 0.2f;
        if (g() % 3) return v;
        return FloatOf(Bits(v) + uint32_t(g() % 5) - 2u * (Bits(v) > 2u));
    }
    case kWide: return FloatOf((g() & 0x807fffffu) | (uint32_t(127 - 40 + g() % 80) << 23));
    case kTiny: return FloatOf((g() & 0x80000000u) | (1 + g() % 0x7fffffu));
    case kZero: return g() % 2 ? 0.0f : -0.0f;
    case kNegative: return -float(1 + g() % 40) * (g() % 2 ? 0.2f : 0.0371f);
    case kNaN: return QuietOrSignallingNaN(g);
    default: return g() % 2 ? INFINITY : -INFINITY;
    }
}

// A flag byte: 0, 1 or another non-zero value.
uint8_t DrawFlag(std::mt19937 &g, unsigned &cls)
{
    cls = g() % 3;
    return cls == 0 ? 0 : cls == 1 ? 1 : uint8_t(2 + g() % 254);
}

// ======== the run ========

enum Writer : unsigned { kGable, kHalfGable, kHipped, kMansard, kFlat, kConical, kDome, kOctogonal, kHalfHipped };

// A vertex count: small, any word, or one at or over 2^31 (FromUnsigned's upper half).
uint32_t DrawCount(std::mt19937 &g)
{
    switch (g() % 8) {
    case 0: return 0x80000000u | uint32_t(g());
    case 1: return uint32_t(g());
    default: return g() % 40;
    }
}

// The half hipped's counts, its comparisons planted: the larger halved count against the smaller count less 1 (equal,
// or one either side), the two counts equal (or one apart), else drawn. `wide`: a count at or over 2^31.
void DrawHalfHippedCounts(std::mt19937 &g, bool &wide)
{
    uint32_t a, b;
    switch (g() % 4) {
    case 0: {
        const int32_t m = int32_t(1 + g() % 40), delta = int32_t(g() % 3) - 1;
        int32_t big = 2 * (m - 1 + delta) + int32_t(g() % 2);
        if (big < 0) big = int32_t(g() % 2);
        a = uint32_t(m), b = uint32_t(big);
        break;
    }
    case 1: a = DrawCount(g), b = a + uint32_t(g() % 3) - 1u; break;
    default: a = DrawCount(g), b = DrawCount(g); break;
    }
    const bool swap = g() % 2 != 0;
    gCounts[0] = swap ? b : a, gCounts[1] = swap ? a : b;
    wide = gCounts[0] >= 0x80000000u || gCounts[1] >= 0x80000000u;
}

// 0 / 1 / 2 by a < b, equal, a > b (the counts are never NaN).
unsigned Order(float a, float b) { return a < b ? 0 : a == b ? 1 : 2; }

struct WriterCase {
    const char *name;
    uint32_t rva;
    OursFn ours;
    Writer writer;
    uint32_t throwSpan; // a drawn throw lands on one of the first throwSpan calls (a little past the writer's longest run, so some land beyond it)
};

void RunWriter(difftest::Context &ctx, const WriterCase &c)
{
    Cells cells;
    svcfx::gEv.reserve(1 << 14);
    uint32_t cornerKinds[kKinds] = {}, pitchKinds[kKinds] = {}, eavesKinds[kKinds] = {}, flagClasses[4][3] = {},
             orientation[2][2][2] = {}, nanPairs = 0, thrownAt = 0, unthrown = 0, completed = 0, drops[2] = {},
             narrow[2] = {}, drawnNaN = 0, colours = 0, getterTypes[8] = {}, limitPitches[3] = {};
    // The half hipped's: its comparisons (count y : count x, half y : half x, the larger half : the smaller count less
    // 1), its eight shapes (cut on x, at the max end, long ridge) and the wide counts.
    uint32_t countOrder[3] = {}, halfOrder[3] = {}, runOrder[3] = {}, shapes[2][2][2] = {}, wideCounts = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            SetFaceSlots();
            std::mt19937 g(seed * 2654435761u + c.rva);
            for (uint32_t off = 4; off < sizeof gRoofObject; off += 4) {
                const uint32_t w = uint32_t(g());
                std::memcpy(gRoofObject + off, &w, 4);
            }
            const uint32_t vt = P(gRoofObjectVT);
            std::memcpy(gRoofObject, &vt, 4);
            // The corners: mostly on a nice grid, sometimes of any kind (one, or a NaN pair across an axis).
            const Kind cornerKind = Kind(g() % kKinds);
            float x0 = Draw(g, kNice, 40.0f), y0 = Draw(g, kNice, 40.0f);
            float x1 = Draw(g, kNice, 40.0f), y1 = Draw(g, kNice, 40.0f);
            // Under 1 apart along an axis (the mansard's return), both orders.
            const unsigned narrowAxis = g() % 4;
            if (narrowAxis < 2) {
                float &lo = narrowAxis ? y0 : x0, &hi = narrowAxis ? y1 : x1;
                hi = lo + float(g() % 10) * 0.1f * (g() % 2 ? 1.0f : -1.0f);
            }
            if (g() % 3 == 0) {
                float *const corners[4] = {&x0, &y0, &x1, &y1};
                *corners[g() % 4] = Draw(g, cornerKind, 40.0f);
            }
            const bool pair = g() % 10 == 0;
            if (pair) {
                if (g() % 2) x0 = QuietOrSignallingNaN(g), x1 = QuietOrSignallingNaN(g);
                else y0 = QuietOrSignallingNaN(g), y1 = QuietOrSignallingNaN(g);
            }
            PutFloat(gRoofObject, 0x08, x0), PutFloat(gRoofObject, 0x0c, y0);
            PutFloat(gRoofObject, 0x14, x1), PutFloat(gRoofObject, 0x18, y1);
            // The type the getters read (1, 2 and 0x12 skip an eave on some sides; the writers' own kinds; another).
            static const int32_t kTypes[8] = {1, 2, 3, 4, 5, 6, 0x12, 0};
            const unsigned typeClass = g() % 8;
            const int32_t type = typeClass < 7 ? kTypes[typeClass] : int32_t(g());
            std::memcpy(gRoofObject + 0x20, &type, 4);
            unsigned flags[4];
            for (unsigned i = 0; i < 4; ++i) gRoofObject[0x24 + i] = DrawFlag(g, flags[i]);
            // The pitch: nice, at RoofEavesDrop's limit or its neighbours, or of a kind.
            const Kind pitchKind = Kind(g() % kKinds);
            const unsigned pitchClass = g() % 4;
            float pitch;
            switch (pitchClass) {
            case 0: pitch = Draw(g, pitchKind, 2.0f); break;
            case 1: pitch = FloatOf(Bits(0.5f) + uint32_t(g() % 5) - 2u); break;
            default: pitch = Draw(g, kNice, 2.0f); break;
            }
            PutFloat(gRoofObject, 0x28, pitch);
            const Kind eavesKind = Kind(g() % kKinds);
            PutFloat(gRoofObject, 0x30, g() % 3 ? Draw(g, kNice, 2.0f) : Draw(g, eavesKind, 2.0f));
            PutFloat(gRoofObject, 0x34, g() % 3 ? Draw(g, kNice, 2.0f) : Draw(g, eavesKind, 2.0f));
            Face *mesh = &gFaces[g() % 4];
            gThrowAt = g() % 3 == 0 ? 1 + g() % c.throwSpan : 0;
            bool wide = false;
            if (c.writer == kHalfHipped) {
                DrawHalfHippedCounts(g, wide);
                gRoofObjectVT[0] = reinterpret_cast<void *>(&TickCountX);
                gRoofObjectVT[1] = reinterpret_cast<void *>(&TickCountY);
            }
            gCalls = gColours = 0;
            ctx.Mark(side ? "ours" : "original");
            uint32_t thrown = 0;
            try {
                if (side == 0) ctx.Original<WriterFn>(c.rva)(gRoofObject, reinterpret_cast<Mesh *>(mesh));
                else c.ours(reinterpret_cast<const Roof *>(gRoofObject), reinterpret_cast<Mesh *>(mesh));
            } catch (int e) {
                thrown = uint32_t(e);
            }
            if (side == 0) {
                ++cornerKinds[cornerKind], ++eavesKinds[eavesKind], ++getterTypes[typeClass];
                if (pitchClass == 0) ++pitchKinds[pitchKind];
                if (pitchClass == 1) ++limitPitches[Bits(pitch) < Bits(0.5f) ? 0 : Bits(pitch) == Bits(0.5f) ? 1 : 2];
                for (unsigned i = 0; i < 4; ++i) ++flagClasses[i][flags[i]];
                ++orientation[flags[1] != 0][flags[2] != 0][flags[3] != 0];
                nanPairs += pair;
                if (gThrowAt) ++(thrown ? thrownAt : unthrown);
                completed += !thrown && gCalls != 0;
                // The mansard's early return (no calls) by the axis that was narrow.
                if (gCalls == 0 && !thrown && narrowAxis < 2) ++drops[narrowAxis];
                if (narrowAxis < 2) ++narrow[narrowAxis];
                drawnNaN += gCalls != 0 && (pair || (cornerKind == kNaN));
                colours += gColours != 0;
                if (c.writer == kHalfHipped) {
                    const float cx = float(double(gCounts[0])), cy = float(double(gCounts[1]));
                    const float hx = float(double(gCounts[0] >> 1)), hy = float(double(gCounts[1] >> 1));
                    const float shortRun = (cy < cx ? cy : cx) - 1.0f, halfRun = hy > hx ? hy : hx;
                    ++countOrder[Order(cy, cx)], ++halfOrder[Order(hy, hx)], ++runOrder[Order(halfRun, shortRun)];
                    const bool cutOnX = flags[1] != 0;
                    ++shapes[cutOnX][(cutOnX ? flags[2] : flags[3]) != 0][halfRun > shortRun];
                    wideCounts += wide;
                }
            }
            Blob out = svcfx::gEv;
            out.push_back(0xeeee), out.push_back(thrown), out.push_back(gCalls);
            for (uint32_t off = 4; off < sizeof gRoofObject; off += 4) { // the object untouched (the vtable word aside)
                uint32_t w;
                std::memcpy(&w, gRoofObject + off, 4);
                out.push_back(w);
            }
            svcfx::CaptureFakes(out);
            outcome[side] = out;
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], c.name, seed)) return;
    }
    for (unsigned k = 0; k < kKinds; ++k) {
        if (cornerKinds[k] < 40) ctx.Fail("path: a corner %s hit %u times (under 40)", kKindNames[k], cornerKinds[k]);
        if (pitchKinds[k] < 40) ctx.Fail("path: the pitch %s hit %u times (under 40)", kKindNames[k], pitchKinds[k]);
        if (eavesKinds[k] < 40) ctx.Fail("path: an eave %s hit %u times (under 40)", kKindNames[k], eavesKinds[k]);
    }
    static const char *const kLimitNames[3] = {"under", "at", "over"};
    for (unsigned i = 0; i < 3; ++i)
        if (limitPitches[i] < 40) ctx.Fail("path: the pitch just %s 0.5 hit %u times (under 40)", kLimitNames[i], limitPitches[i]);
    for (unsigned i = 0; i < 4; ++i)
        for (unsigned v = 0; v < 3; ++v)
            if (flagClasses[i][v] < 40)
                ctx.Fail("path: flag byte +0x%x class %u hit %u times (under 40)", 0x24 + i, v, flagClasses[i][v]);
    for (unsigned t = 0; t < 8; ++t)
        if (getterTypes[t] < 40) ctx.Fail("path: getter type class %u hit %u times (under 40)", t, getterTypes[t]);
    for (unsigned a = 0; a < 2; ++a)
        for (unsigned b = 0; b < 2; ++b)
            for (unsigned d = 0; d < 2; ++d)
                if (orientation[a][b][d] < 40)
                    ctx.Fail("path: orientation %u, no-eaves x %u, y %u hit %u times (under 40)", a, b, d, orientation[a][b][d]);
    if (nanPairs < 40) ctx.Fail("path: two different NaN corners hit %u times (under 40)", nanPairs);
    if (thrownAt < 40) ctx.Fail("path: a drawn throw reached %u times (under 40)", thrownAt);
    if (unthrown < 40) ctx.Fail("path: a drawn throw not reached %u times (under 40)", unthrown);
    if (completed < 40) ctx.Fail("path: runs to the end %u (under 40)", completed);
    if (drawnNaN < 40) ctx.Fail("path: NaN corners drawn %u times (under 40)", drawnNaN);
    if (c.writer == kMansard) {
        for (unsigned a = 0; a < 2; ++a)
            if (drops[a] < 40) ctx.Fail("path: the mansard's return on %c %u times (under 40)", a ? 'y' : 'x', drops[a]);
    } else {
        for (unsigned a = 0; a < 2; ++a)
            if (drops[a]) ctx.Fail("path: a run with no calls on narrow %c %u times (thought none)", a ? 'y' : 'x', drops[a]);
    }
    if (c.writer == kHipped && colours < 40) ctx.Fail("path: the hipped's colour set %u times (under 40)", colours);
    if (c.writer != kHipped && colours) ctx.Fail("path: a colour set %u times (thought none)", colours);
    if (c.writer == kHalfHipped) {
        static const char *const kOrderNames[3] = {"under", "equal to", "over"};
        for (unsigned i = 0; i < 3; ++i) {
            if (countOrder[i] < 40) ctx.Fail("path: count y %s count x %u times (under 40)", kOrderNames[i], countOrder[i]);
            if (halfOrder[i] < 40) ctx.Fail("path: half y %s half x %u times (under 40)", kOrderNames[i], halfOrder[i]);
            if (runOrder[i] < 40)
                ctx.Fail("path: the larger half %s the smaller count less 1 %u times (under 40)", kOrderNames[i], runOrder[i]);
        }
        for (unsigned a = 0; a < 2; ++a)
            for (unsigned b = 0; b < 2; ++b)
                for (unsigned d = 0; d < 2; ++d)
                    if (shapes[a][b][d] < 40)
                        ctx.Fail("path: cut on x %u, at the max end %u, long ridge %u hit %u times (under 40)", a, b, d, shapes[a][b][d]);
        if (wideCounts < 40) ctx.Fail("path: a count at or over 2^31 %u times (under 40)", wideCounts);
    }
}

// ======== DrawDiagonalHalfGable ========

// The type it builds: operator new (the image's 0x824632, ours) hands out gType, the constructor (0x7f4950, both sides)
// is a stand-in that logs its arguments and fills the block from the case's draw (a vtable whose slots 1 AddRef and 2
// Release log, the inline roof object's vtable at +8 whose slots 0 / 1 log, the corners at +0x50, the cell counts at
// +0xd0 / +0xd4), and operator delete is recorded (shape::DeleteRecorder; gType is kept, never freed).
constexpr uint32_t kTypeSize = 0xd8, evNew = 0x1d00, evCtor = 0x1d01, evAddRef = 0x1d02, evRelease = 0x1d03,
                   evDelete = 0x1d05;
alignas(16) uint8_t gType[kTypeSize];
void *gTypeVT[3];
void *gTypeRoofVT[2];
uint8_t gTypeDraw[kTypeSize]; // what the constructor writes (the case's)
bool gArmed = false;
DWORD gThread = 0; // the test's thread (another thread's allocations are never the code under test's)
// The blocks operator new hands out while armed, in order (the diagonals' type first; the pagodas' heights and curve
// buffers), and the next one's index. A new past the pool is logged and served from the heap (so a difference shows).
void *gPool[3];
uint32_t gPoolCount = 0, gPoolNext = 0;

void *__cdecl NewStub(size_t n)
{
    if (gArmed && GetCurrentThreadId() == gThread && !difftest::InsideNotCounted()) {
        Ev(evNew), Ev(uint32_t(n));
        Tick(200);
        if (gPoolNext < gPoolCount) return gPool[gPoolNext++];
        Ev(0xbadu);
    }
    void *const p = difftest::UnwatchedMalloc(n ? n : 1); // the test's own (its Blobs)
    if (!p) throw std::bad_alloc();
    return p;
}
void *FillType(uint8_t *self)
{
    Tick(201);
    std::memcpy(self, gTypeDraw, kTypeSize);
    const uint32_t vt = P(gTypeVT), roofVt = P(gTypeRoofVT);
    std::memcpy(self, &vt, 4), std::memcpy(self + 8, &roofVt, 4);
    return self;
}
// A corner as the constructor receives it: its three words. Which storage holds them is not observed (narrowed: the
// original passes pointers into the roof, ours a corner copied from it; the type's constructor copies the words out).
void EvCorner(const float *corner)
{
    uint32_t words[3];
    std::memcpy(words, corner, sizeof words);
    Ev(words[0]), Ev(words[1]), Ev(words[2]);
}
void *__fastcall StandTypeCtor(uint8_t *self, void *, uint32_t id, const float *c0, const float *c1, int32_t type)
{
    Ev(evCtor), Ev(Norm(P(self))), Ev(id), EvCorner(c0), EvCorner(c1), Ev(uint32_t(type));
    return FillType(self);
}
// The half hipped's constructor, which takes no type number.
void *__fastcall StandTypeCtorNoType(uint8_t *self, void *, uint32_t id, const float *c0, const float *c1)
{
    Ev(evCtor), Ev(Norm(P(self))), Ev(id), EvCorner(c0), EvCorner(c1), Ev(0xffffu);
    return FillType(self);
}
uint32_t __fastcall TypeAddRef(void *self, void *)
{
    Ev(evAddRef), Ev(Norm(P(self)));
    Tick(202);
    return 2;
}
uint32_t __fastcall TypeRelease(void *self, void *) // never throws (it runs while unwinding)
{
    Ev(evRelease), Ev(Norm(P(self)));
    return 1;
}
// The diagonal type's vertex counts. The original writers ask for them and drop the answers; they are plain getters
// with no effect and no throw, so the calls are not observed (narrowed: ours does not make them).
template <unsigned Slot> uint32_t __fastcall TypeCount(void *, void *)
{
    return 0x5a5a0000u + Slot;
}
bool KeepType(void *block)
{
    for (uint32_t i = 0; i < gPoolCount; ++i)
        if (block == gPool[i]) return true;
    return false;
}
void LogDelete(void *block)
{
    if (KeepType(block)) Ev(evDelete), Ev(Norm(P(block)));
}

} // namespace
} // namespace sgroof
