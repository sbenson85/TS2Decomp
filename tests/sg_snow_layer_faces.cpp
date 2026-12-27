// Narrowing (lane 261209q): the shared roof globals this code reads (the diagonal step matrix 0x100fde0, the name cells 0x100f964,
// 0x100fd94, 0x100fd98, 0x100fd9c and 0x100fdb8, the snow vectors 0x100f97c and 0x10da514) are read-only constants in the source
// (every Ghidra cross-reference is a read), so this test no longer draws, writes or restores them: it checks the image's own bytes.
// Cases with drawn or NaN values in those cells are not covered, and the paths that needed them (infinite or NaN steps, NaN base
// vectors) have no counter. Names handed to the shape and the face are logged as their characters, not their addresses.
// RunSmooth draws 1700 seeds (was 1500): once the drawn base vectors were removed the random stream changed and the path counter
// "big blocks freed" (floor 40) fell to 39 with 1500; the extra seeds restore the floor. It is more cases, not a weaker check.
// Differential tests for the snow layer's faces (lane 261118i, scenegraph row LT3g5; src/sg/SnowLayer.h,
// src/sg/SnowLayerFaces.cpp): 0x3d9e80 (AddSnowGridFaces) and its four helpers 0x3db310 (SmoothSnowNormals), 0x3ebdd0
// (TakeRoofNormals), 0x3ebf60 (PinRoofNormals) and 0x3ec4d0 (SnowTexCoordAxis). Hook shape: free __cdecl functions, the
// original called at its RVA and ours directly, on the same inputs.
//
// - The fakes: the world database (the cell 0x10cc45c set, or empty: then the framework service in 0x10c9378 hands it
//   out through slot 5 and the reference is released through slot 2), its slot 36 GetRoofs, and the roofs' slot 43
//   (the roof normal at (x, y) on the level): logs the coordinates' and the level's bits, answers a byte (zero or not,
//   junk above it in eax) and, when it answers yes, a drawn normal (NaN payloads, signalling NaNs, ys within a few ulps
//   of zero, infinities). The mesh builder's slots 9, 10 and 11 log their floats' bits and the table they were called
//   through. In the changing cases the fakes change what the body may read again after them: the points (current,
//   later, through the pointer handed in), the normal just handed to AddNormal and the next one, the points vector's
//   begin and end, the normals vector's begin (TakeRoofNormals), the base vectors, the mesh's vtable (to a second
//   table); in some they throw.
// - operator new (the image's 0x824632 and ours): logs each size, fills the block with 0xa5, fails a chosen allocation
//   (the bodies' EH frames), and in the changing cases changes the base vectors, a point, the smoothing input.
//   Sized delete (the image's 0x824624 and ours): logs the size and the block's words (the user part of a big,
//   32-aligned block), so the destruction order and every vector's whole capacity are compared.
// - Five float modes (x87 53 / 24-bit nearest, 53-bit down, up, chop; the SSE rounding with them). Outcome: how the
//   call ended, the log, the heap counts, the vectors (size, capacity, every word), the buffers, the cells, the base
//   vectors. Path counters (the original's side, the first mode) at least 40 each.
#include "difftest.h"
#include "code_patch.h"
#include "free_recorder.h"
#include "sg_lighting_common.h"

#include "sg/SnowLayer.h"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>
#include <windows.h>
#include <xmmintrin.h>

namespace snowfaces {
namespace {

using nTSSG::PinnedNormal;
using nTSSG::PinnedNormals;
using nTSSG::SnowPoint;
using nTSSG::SnowPoints;

constexpr uint32_t evNew = 0x1c01, evDelete = 0x1c02, evRoofs = 0x1c10, evRoof = 0x1c11, evService = 0x1c12,
                   evRelease = 0x1c13, evMesh = 0x1c20;
constexpr uint32_t kWorldCell = 0x10cc45c,
                   kServiceCell = 0x10c9378;

// ======== the float modes ========

struct Rounding {
    unsigned savedX87 = 0, savedSse = 0;
    unsigned mxcsr = 0;
    explicit Rounding(unsigned rc)
    {
        mxcsr = _mm_getcsr();
        __control87_2(0, 0, &savedX87, &savedSse);
        unsigned x87, sse;
        __control87_2(rc, _MCW_RC, &x87, &sse);
    }
    ~Rounding()
    {
        unsigned x87;
        __control87_2(savedX87, _MCW_RC, &x87, nullptr);
        _mm_setcsr(mxcsr);
    }
    Rounding(const Rounding &) = delete;
    Rounding &operator=(const Rounding &) = delete;
};

struct FloatMode {
    difftest::X87Pc precision;
    unsigned rounding;
    const char *name;
};
constexpr FloatMode kModes[5] = {
    {difftest::X87Pc::Bits53, _RC_NEAR, "53-bit nearest"}, {difftest::X87Pc::Bits24, _RC_NEAR, "24-bit nearest"},
    {difftest::X87Pc::Bits53, _RC_DOWN, "53-bit down"},    {difftest::X87Pc::Bits53, _RC_UP, "53-bit up"},
    {difftest::X87Pc::Bits53, _RC_CHOP, "53-bit chop"},
};

// ======== the buffers ========

struct SnowVector {
    SnowPoint *first, *last, *end;
};

constexpr int kMaxSide = 24, kPad = 32, kSpan = kPad + kMaxSide * kMaxSide + kPad;
SnowPoint gPoints[2][kSpan];  // the points vector's elements (padded); the second a begin swap's target
SnowPoint gNormals[2][kSpan]; // TakeRoofNormals' normals, SmoothSnowNormals' input
SnowVector gPointsVector, gNormalsVector;
uint32_t gColumns = 0, gRows = 0;

SnowPoint *PointsAt(int which) { return gPoints[which] + kPad; }
SnowPoint *NormalsAt(int which) { return gNormals[which] + kPad; }
void Aim(SnowVector &v, SnowPoint *first, uint32_t size) { v.first = first, v.last = v.end = first + size; }
uint32_t Which(const SnowVector &v, SnowPoint *(*at)(int))
{
    return v.first == at(0) ? 0u : v.first == at(1) ? 1u : 2u;
}

// ======== the state ========

uint32_t gSeed = 0, gCalls = 0, gNews = 0, gThrowAt = 0, gFailAt = 0, gThrower = 0;
bool gChange = false, gArmed = false;
DWORD gThread = 0;
// The original's side in the first mode counts (the path account).
bool gCount = false;
uint32_t gYes = 0, gFlatNormals = 0, gSwaps = 0, gBigDeletes = 0;

void Log(uint32_t w)
{
    difftest::NotCounted bookkeeping;
    L(w);
}

bool Watched() { return gArmed && GetCurrentThreadId() == gThread && !difftest::InsideNotCounted(); }

// The ordered integer line's place of a float's bits (as the texture axis tests y).
int64_t Ordered(float f)
{
    const uint32_t b = U(f);
    return b >> 31 ? -int64_t(b & 0x7fffffffu) : int64_t(b);
}

// ======== the draws ========

// A normal's component: NaNs (quiet, signalling), values a few ulps from zero (both signs), infinities, wide, plain.
float DrawComponent(std::mt19937 &gen)
{
    switch (gen() % 14) {
    case 0: return NaN(gen);
    case 1: return Fl(0x7f800001u | (gen() & 0x803fffffu)); // signalling
    case 2:
    case 3: {
        const int32_t k = int32_t(gen() % 81) - 40;
        return Fl(k >= 0 ? uint32_t(k) : 0x80000000u | uint32_t(-k));
    }
    case 4: return gen() % 2 ? INFINITY : -INFINITY;
    case 5: return Wide(gen, 4.0f);
    default: return Nice(gen, 1.0f);
    }
}

SnowPoint DrawNormal(std::mt19937 &gen)
{
    if (gen() % 3) { // a plain unit-ish normal, tilted
        SnowPoint n{Nice(gen, 0.5f), Nice(gen, 0.5f), 1.0f - std::fabs(Nice(gen, 0.25f))};
        if (gen() % 4 == 0) (&n.x)[gen() % 3] = DrawComponent(gen);
        return n;
    }
    return {DrawComponent(gen), DrawComponent(gen), DrawComponent(gen)};
}

uint32_t gNaNPoints = 0;

// One point of the family `family` at grid place (x, y), `at` its slot (earlier points already drawn).
SnowPoint DrawPoint(std::mt19937 &gen, unsigned family, uint32_t x, uint32_t y, SnowPoint *at)
{
    SnowPoint p;
    switch (family) {
    case 0:
        p.x = float(x) * 0.5f + Nice(gen, 0.0625f), p.y = float(y) * 0.5f + Nice(gen, 0.0625f), p.z = Nice(gen, 2.0f);
        break;
    case 1: p.x = Wide(gen, 8.0f), p.y = Wide(gen, 8.0f), p.z = Wide(gen, 8.0f); break;
    case 2:
        p.x = Fl(gen() % 0x7fffffu | (gen() & 0x80000000u)), p.y = Fl(gen() % 0x7fffffu | (gen() & 0x80000000u));
        p.z = Fl(gen() % 0x7fffffu);
        break;
    case 3: p.x = gen() % 2 ? 0.0f : -0.0f, p.y = gen() % 2 ? 0.0f : -0.0f, p.z = gen() % 2 ? 0.0f : -0.0f; break;
    case 4: p.x = -float(gen() % 64) * 0.25f, p.y = -float(gen() % 64) * 0.25f, p.z = -Nice(gen, 4.0f); break;
    case 5: // a neighbour's copy (left or above), else the plain grid's
        if (x && gen() % 2) p = at[-1];
        else if (y) p = at[-int32_t(gColumns)];
        else p = DrawPoint(gen, 0, x, y, at);
        break;
    case 6: p = DrawPoint(gen, 0, x, y, at), (gen() % 3 == 0 ? p.x : gen() % 2 ? p.y : p.z) = NaN(gen); break;
    case 8: // each component its own NaN (signalling ones too), half the time
        p = DrawPoint(gen, 0, x, y, at);
        for (float *f : {&p.x, &p.y, &p.z})
            if (gen() % 2) *f = gen() % 3 ? NaN(gen) : Fl(0x7f800001u | (gen() & 0x803fffffu));
        ++gNaNPoints;
        break;
    default:
        p = DrawPoint(gen, 0, x, y, at);
        (gen() % 3 == 0 ? p.x : gen() % 2 ? p.y : p.z) = gen() % 2 ? INFINITY : -INFINITY;
        break;
    }
    return p;
}

void DrawGrid(std::mt19937 &gen, SnowPoint *s)
{
    const unsigned style = gen() % 4;
    for (uint32_t y = 0; y < gRows; ++y)
        for (uint32_t x = 0; x < gColumns; ++x) {
            const unsigned family = style == 0   ? 0u
                                    : style == 1 ? gen() % 9
                                    : style == 2 ? (gen() % 4 ? 0u : 5u + gen() % 3)
                                                 : (gen() % 2 ? 0u : 8u);
            s[y * gColumns + x] = DrawPoint(gen, family, x, y, s + y * gColumns + x);
        }
}

// ======== operator new / delete ========

// What a later read sees changed after an allocation: a base vector's word, a point, the smoothing input's word or begin.
void NewChange(uint32_t h)
{
    const uint32_t size = gColumns * gRows;
    if (!size) return;
    if (h % 4 == 1) gPointsVector.first[(h >> 8) % size].y += 0.5f;
    if (h % 4 == 2) (&gNormalsVector.first[(h >> 8) % size].x)[(h >> 20) % 3] = float(int32_t(h >> 12 & 0xff) - 128) * 0.125f;
    if (h % 8 == 3) {
        const uint32_t to = Which(gNormalsVector, NormalsAt) == 0 ? 1u : 0u;
        Aim(gNormalsVector, NormalsAt(int(to)), size);
        if (gCount) ++gSwaps;
    }
}

void *__cdecl NewStub(size_t n)
{
    if (Watched()) {
        ++gNews;
        Log(evNew), Log(uint32_t(n));
        if (gChange) NewChange(Mix(gSeed ^ 0x824632u, gNews));
        if (gNews == gFailAt) throw std::bad_alloc();
    }
    void *p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    std::memset(p, 0xa5, n);
    return p;
}

// The sized delete (the image's and ours): the size and the block's words (a big block's user part).
void __cdecl DeleteStub(void *p, size_t n)
{
    if (p && Watched()) {
        Log(evDelete), Log(uint32_t(n));
        const uint8_t *user = static_cast<const uint8_t *>(p);
        size_t bytes = n;
        if (n >= 4096 + 35) {
            user = reinterpret_cast<const uint8_t *>((reinterpret_cast<uintptr_t>(p) + 35) & ~uintptr_t(31));
            bytes = n - 35;
            if (gCount) ++gBigDeletes;
        }
        for (size_t i = 0; i + 4 <= bytes; i += 4) {
            uint32_t w;
            std::memcpy(&w, user + i, 4);
            Log(w);
        }
    }
    std::free(p);
}

// The vector's size, capacity and every word of its capacity.
template <class T> void LogVector(Blob &b, const std::vector<T> &v)
{
    b.push_back(uint32_t(v.size())), b.push_back(uint32_t(v.capacity()));
    const uint8_t *at = reinterpret_cast<const uint8_t *>(v.data());
    for (size_t i = 0; i + 4 <= v.capacity() * sizeof(T); i += 4) {
        uint32_t w;
        std::memcpy(&w, at + i, 4);
        b.push_back(w);
    }
}

// ======== the world ========

struct Fake {
    void **vt;
    uint32_t words[3];
};
Fake gWorld, gRoofs, gService;
void *gWorldVT[48], *gRoofsVT[48], *gServiceVT[8];

void *__fastcall GetRoofs(Fake *self, void *)
{
    Log(evRoofs), Log(self == &gWorld);
    return &gRoofs;
}
uint32_t __fastcall WorldRelease(Fake *self, void *)
{
    Log(evRelease), Log(self == &gWorld);
    return 7;
}
uint32_t __fastcall ServiceAcquire(Fake *self, void *, uint32_t first, uint32_t second, void **out)
{
    Log(evService), Log(self == &gService), Log(first), Log(second);
    *out = &gWorld;
    return 1;
}

uint32_t gYesRate = 2; // the roofs answer yes one time in gYesRate (per case)

// What a later read sees changed after a roof query: a point, the points' begin, a normal, the normals' begin.
void RoofChange(uint32_t h)
{
    const uint32_t size = gColumns * gRows;
    if (!size) return;
    if (h % 3 == 0) {
        SnowPoint &p = gPointsVector.first[(h >> 8) % size];
        (&p.x)[(h >> 20) % 3] = h >> 23 & 1 ? Fl(0x7fc00000u | (h >> 4 & 0x3fffffu)) : float(int32_t(h >> 12 & 0xff) - 128) * 0.125f;
    }
    if (h % 5 == 0) {
        Aim(gPointsVector, PointsAt(Which(gPointsVector, PointsAt) == 0 ? 1 : 0), size);
        if (gCount) ++gSwaps;
    }
    if (h % 7 == 0) (&gNormalsVector.first[(h >> 9) % size].x)[(h >> 21) % 3] = float(int32_t(h >> 13 & 0xff) - 128);
    if (h % 11 == 0) {
        Aim(gNormalsVector, NormalsAt(Which(gNormalsVector, NormalsAt) == 0 ? 1 : 0), size);
        if (gCount) ++gSwaps;
    }
}

// Slot 43 (thiscall): the roof normal at (x, y) on `level` into `out`; the answer in al, junk above it.
uint32_t __fastcall RoofNormalAt(Fake *self, void *, float x, float y, int32_t level, float *out)
{
    Log(evRoof), Log(self == &gRoofs), Log(U(x)), Log(U(y)), Log(uint32_t(level));
    const uint32_t h = Mix(gSeed ^ 0x3ebdd0u, gCalls++);
    std::mt19937 gen(h);
    uint32_t answer = uint32_t(gen()) & 0xffffff00u;
    if (gen() % gYesRate == 0) {
        const SnowPoint n = DrawNormal(gen);
        out[0] = n.x, out[1] = n.y, out[2] = n.z;
        answer |= 1 + gen() % 255;
        if (gCount) ++gYes;
    }
    if (gChange) RoofChange(Mix(gSeed ^ 0x43000000u, gCalls));
    if (gThrowAt && gCalls == gThrowAt) gThrower = 1, throw 0x5eed;
    return answer;
}

// The cells for a run: the world cell set or empty (then the service hands the world out).
void PlugWorld(bool cellSet)
{
    gWorld.vt = gWorldVT, gRoofs.vt = gRoofsVT, gService.vt = gServiceVT;
    gWorldVT[2] = reinterpret_cast<void *>(&WorldRelease);
    gWorldVT[36] = reinterpret_cast<void *>(&GetRoofs);
    gRoofsVT[43] = reinterpret_cast<void *>(&RoofNormalAt);
    gServiceVT[5] = reinterpret_cast<void *>(&ServiceAcquire);
    *GameAddress<void *>(kWorldCell) = cellSet ? &gWorld : nullptr;
    *GameAddress<void *>(kServiceCell) = &gService;
}

uint32_t WorldCellWord()
{
    void *const v = *GameAddress<void *>(kWorldCell);
    return v == &gWorld ? 1u : v == nullptr ? 0u : 2u;
}

// ======== the mesh ========

struct Mesh {
    void **vt;
    uint32_t words[3];
};
Mesh gMesh;
void *gMeshVT[2][16];
uint32_t gNormalCalls = 0;

// What a later read sees changed after a mesh call: the current or the next float triple handed in (the point, the
// normal), the points' end or begin, the mesh's vtable.
void MeshChange(uint32_t h, unsigned slot, const float *p)
{
    float *q = const_cast<float *>(p);
    const uint32_t size = gColumns * gRows;
    if (slot != 11 && h % 3 == 0) q[(h >> 8) % 3] = float(int32_t(h >> 12 & 0xff) - 128) * 0.0625f;
    if (slot != 11 && h % 3 == 1 && gNormalCalls < size) q[3 + (h >> 8) % 3] = h >> 23 & 1 ? Fl(0x7fc00000u | (h & 0x3fff)) : 0.25f;
    if (h % 5 == 0) {
        gMesh.vt = gMesh.vt == gMeshVT[0] ? gMeshVT[1] : gMeshVT[0];
        if (gCount) ++gSwaps;
    }
    if (h % 7 == 0) gPointsVector.last = gPointsVector.first + (h >> 9) % (size + 1);
    if (h % 13 == 0) Aim(gPointsVector, PointsAt(Which(gPointsVector, PointsAt) == 0 ? 1 : 0), size);
}

void MeshCall(unsigned table, unsigned slot, Mesh *self, const float *p, unsigned n)
{
    Log(evMesh + slot), Log(table), Log(self == &gMesh);
    for (unsigned i = 0; i < n; ++i) Log(U(p[i]));
    if (slot == 10) {
        ++gNormalCalls;
        if (gCount && Ordered(p[1]) >= -32 && Ordered(p[1]) <= 31) ++gFlatNormals; // the texture axis's fallback
    }
    const uint32_t h = Mix(gSeed ^ 0x3d9e80u, gCalls++);
    if (gChange) MeshChange(h, slot, p);
    if (gThrowAt && gCalls == gThrowAt) gThrower = 2, throw 0x5eed;
}

template <unsigned T> void __fastcall AddPosition(Mesh *self, void *, const float *p) { MeshCall(T, 9, self, p, 3); }
template <unsigned T> void __fastcall AddNormal(Mesh *self, void *, const float *p) { MeshCall(T, 10, self, p, 3); }
template <unsigned T> void __fastcall AddTexCoord(Mesh *self, void *, const float *p, uint32_t set)
{
    MeshCall(T, 11, self, p, 2);
    Log(set);
}

void PlugMesh()
{
    gMeshVT[0][9] = reinterpret_cast<void *>(&AddPosition<0>);
    gMeshVT[0][10] = reinterpret_cast<void *>(&AddNormal<0>);
    gMeshVT[0][11] = reinterpret_cast<void *>(&AddTexCoord<0>);
    gMeshVT[1][9] = reinterpret_cast<void *>(&AddPosition<1>);
    gMeshVT[1][10] = reinterpret_cast<void *>(&AddNormal<1>);
    gMeshVT[1][11] = reinterpret_cast<void *>(&AddTexCoord<1>);
    gMesh.vt = gMeshVT[0];
}

// ======== the shared frame: the patches and the cells ========

struct Frame {
    SavedGlobals saved;
    shape::CodePatch imageNew, ourNew, imageDelete, ourDelete;
    Frame()
        : imageNew(0x824632u, reinterpret_cast<const void *>(&NewStub)),
          ourNew(reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                 reinterpret_cast<const void *>(&NewStub)),
          imageDelete(0x824624u, reinterpret_cast<const void *>(&DeleteStub)),
          ourDelete(reinterpret_cast<void *>(static_cast<void (*)(void *, size_t)>(&::operator delete)),
                    reinterpret_cast<const void *>(&DeleteStub))
    {
        saved.Save(kWorldCell, 4), saved.Save(kServiceCell, 4);
        gThread = GetCurrentThreadId();
        gLog.reserve(1u << 20);
        PlugMesh();
    }
};

// Starts one side's run: the per-run state, the log, the mark.
void BeginRun(difftest::Context &ctx, int run, uint32_t seed, bool change, uint32_t throwAt, uint32_t failAt)
{
    gChange = change, gSeed = seed, gThrowAt = throwAt, gFailAt = failAt;
    gCalls = gNews = gNormalCalls = gThrower = 0;
    gLog.clear();
    ctx.Mark(run ? "ours" : "original");
}

void EndRun(Blob &b, unsigned thrown, const difftest::AllocationCounter &heap)
{
    b = gLog;
    b.push_back(0xeeee), b.push_back(thrown), b.push_back(uint32_t(heap.Blocks()));
    b.push_back(uint32_t(heap.Allocations())), b.push_back(uint32_t(heap.Bytes()));
    b.push_back(gNews), b.push_back(gCalls);
}

void LogBuffers(Blob &b, const SnowPoint (&buffers)[2][kSpan])
{
    for (auto &buffer : buffers)
        for (auto &p : buffer) b.push_back(U(p.x)), b.push_back(U(p.y)), b.push_back(U(p.z));
}

struct Path {
    const char *what;
    uint32_t hits;
};
template <size_t N> void CheckPaths(difftest::Context &ctx, const Path (&paths)[N])
{
    for (const auto &p : paths)
        if (p.hits < 40) ctx.Fail("path: %s hit %u times (under 40)", p.what, p.hits);
}

uint32_t DrawSide(std::mt19937 &gen, uint32_t low)
{
    switch (gen() % 12) {
    case 0: return low + gen() % 3;       // the smallest
    case 1: return 19 + gen() % 6;        // big (the vectors' blocks past 4 KB)
    default: return low + gen() % (25 - low);
    }
}

// ======== 0x3ec4d0: the texture axis ========

using AxisFn = void(__cdecl *)(const SnowPoint *, SnowPoint *, const SnowPoint *);

void RunAxis(difftest::Context &ctx)
{
    const auto original = ctx.Original<AxisFn>(0x3ec4d0u);
    uint32_t flat = 0, steep = 0, edges = 0, nanY = 0, zeroAxis = 0, negativeZero = 0;
    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "texture axis at %s", kModes[mode].name);
        for (uint32_t seed = 0; seed < 4000; ++seed) {
            std::mt19937 gen(seed * 2654435761u + 0x3ec4d0u + uint32_t(mode) * 0x9e3779b9u);
            SnowPoint pair[2];
            for (SnowPoint &n : pair) {
                n = DrawNormal(gen);
                if (gen() % 2) { // y on the edge of the flat band, or in it
                    const int32_t k = gen() % 3 ? int32_t(gen() % 71) - 35 : (gen() % 2 ? 31 + int32_t(gen() % 3) : -34 + int32_t(gen() % 3));
                    n.y = Fl(k >= 0 ? uint32_t(k) : 0x80000000u | uint32_t(-k));
                }
                if (gen() % 8 == 0) n.x = gen() % 2 ? 0.0f : -0.0f;
            }
            if (gen() % 12 == 0) pair[1].x = gen() % 2 ? 0.0f : -0.0f, pair[1].y = gen() % 2 ? 0.0f : -0.0f;
            const SnowPoint junk{Fl(uint32_t(gen())), Fl(uint32_t(gen())), Fl(uint32_t(gen()))};
            const int64_t o = Ordered(pair[0].y);
            if (mode == 0) {
                const bool isFlat = o >= -32 && o <= 31;
                flat += isFlat, steep += !isFlat, edges += o == -32 || o == 31 || o == -33 || o == 32;
                nanY += std::isnan(pair[0].y), negativeZero += U(pair[0].y) == 0x80000000u;
                const SnowPoint &from = isFlat ? pair[1] : pair[0];
                zeroAxis += from.x == 0.0f && from.y == 0.0f;
            }
            Blob outcome[2];
            for (int run = 0; run < 2; ++run) {
                SnowPoint normal = pair[0], fallback = pair[1], out = junk;
                ctx.Mark(run ? "ours" : "original");
                if (!run) original(&normal, &out, &fallback);
                else nTSSG::SnowTexCoordAxis(&normal, &out, &fallback);
                Blob &b = outcome[run];
                for (const SnowPoint *p : {&normal, &out, &fallback}) b.push_back(U(p->x)), b.push_back(U(p->y)), b.push_back(U(p->z));
            }
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    const Path paths[] = {{"flat normals (the fallback)", flat}, {"steep normals", steep},
                          {"ys on the flat band's edges", edges}, {"NaN ys", nanY},
                          {"zero-length axes", zeroAxis}, {"negative-zero ys", negativeZero}};
    CheckPaths(ctx, paths);
}

// ======== 0x3ebf60: the pins ========

using PinFn = void(__cdecl *)(const PinnedNormals *, SnowVector *);

void RunPin(difftest::Context &ctx)
{
    const auto original = ctx.Original<PinFn>(0x3ebf60u);
    uint32_t empty = 0, many = 0, repeats = 0, signalling = 0;
    static SnowPoint start[2][kSpan];
    for (int mode = 0; mode < 2; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        char label[96];
        std::snprintf(label, sizeof label, "roof normal pins at %s", kModes[mode].name);
        for (uint32_t seed = 0; seed < 2000; ++seed) {
            std::mt19937 gen(seed * 2654435761u + 0x3ebf60u + uint32_t(mode) * 0x9e3779b9u);
            const uint32_t size = 1 + gen() % (kMaxSide * kMaxSide);
            for (auto &buffer : start)
                for (auto &p : buffer) p = DrawNormal(gen);
            PinnedNormals records;
            const uint32_t count = gen() % 8 == 0 ? 0 : gen() % 60;
            bool repeated = false, snan = false;
            for (uint32_t i = 0; i < count; ++i) {
                PinnedNormal r{gen() % size, DrawNormal(gen)};
                if (i && gen() % 6 == 0) r.index = records[gen() % i].index, repeated = true;
                if (gen() % 5 == 0) r.normal.y = Fl(0x7f800001u | (gen() & 0x803fffffu)), snan = true;
                records.push_back(r);
            }
            if (mode == 0) empty += count == 0, many += count >= 30, repeats += repeated, signalling += snan;
            Blob outcome[2];
            for (int run = 0; run < 2; ++run) {
                std::memcpy(gNormals, start, sizeof gNormals);
                Aim(gNormalsVector, NormalsAt(0), size);
                ctx.Mark(run ? "ours" : "original");
                if (!run) original(&records, &gNormalsVector);
                else nTSSG::PinRoofNormals(&records, reinterpret_cast<SnowPoints *>(&gNormalsVector));
                Blob &b = outcome[run];
                b.push_back(Which(gNormalsVector, NormalsAt));
                LogBuffers(b, gNormals);
                LogVector(b, records);
            }
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    const Path paths[] = {{"no records", empty}, {"30 records or more", many}, {"an index pinned twice", repeats},
                          {"signalling NaN pins", signalling}};
    CheckPaths(ctx, paths);
}

// ======== 0x3ebdd0: the roof normals ========

using TakeFn = void(__cdecl *)(const SnowVector *, SnowVector *, uint32_t, uint32_t, int32_t, PinnedNormals *);

void RunTake(difftest::Context &ctx)
{
    const auto original = ctx.Original<TakeFn>(0x3ebdd0u);
    Frame frame;
    gYes = gSwaps = gBigDeletes = 0;
    uint32_t noRows = 0, noColumns = 0, cellEmpty = 0, failed = 0, thrown = 0, changed = 0, grown = 0, prefilled = 0;
    static SnowPoint points[2][kSpan], normals[2][kSpan];
    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "roof normals at %s", kModes[mode].name);
        for (uint32_t seed = 0; seed < 1500; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            std::mt19937 gen(draw * 2654435761u + 0x3ebdd0u);
            gColumns = gen() % 10 == 0 ? gen() % 5 : DrawSide(gen, 3);
            gRows = gen() % 10 == 0 ? gen() % 5 : DrawSide(gen, 3);
            for (int which = 0; which < 2; ++which) {
                for (auto &p : points[which]) p = {Nice(gen, 4.0f), Nice(gen, 4.0f), Nice(gen, 4.0f)};
                DrawGrid(gen, points[which] + kPad);
                for (auto &p : normals[which]) p = DrawNormal(gen);
            }
            const int32_t level = gen() % 3 ? int32_t(gen() % 4) - 1 : int32_t(gen());
            const bool cellSet = gen() % 3 != 0;
            gYesRate = 1 + gen() % 4;
            const uint32_t before = gen() % 3 == 0 ? gen() % 6 : 0;
            const uint32_t capacity = before + (gen() % 2 ? gen() % 9 : 0);
            std::vector<PinnedNormal> records;
            for (uint32_t i = 0; i < before; ++i) records.push_back({uint32_t(gen()), DrawNormal(gen)});
            const bool change = gen() % 3 == 0;
            const uint32_t caseSeed = uint32_t(gen());
            const uint32_t cells = gColumns * gRows + 1;
            const uint32_t throwAt = gen() % 8 == 0 ? 1 + gen() % cells : 0;
            const uint32_t failAt = gen() % 6 == 0 ? 1 + gen() % 6 : 0;
            Blob outcome[2];
            for (int run = 0; run < 2; ++run) {
                std::memcpy(gPoints, points, sizeof gPoints);
                std::memcpy(gNormals, normals, sizeof gNormals);
                Aim(gPointsVector, PointsAt(0), gColumns * gRows);
                Aim(gNormalsVector, NormalsAt(0), gColumns * gRows);
                PinnedNormals pinned;
                pinned.reserve(capacity);
                pinned = records;
                pinned.reserve(capacity);
                const size_t startCapacity = pinned.capacity();
                PlugWorld(cellSet);
                const bool first = run == 0 && mode == 0;
                gCount = first;
                BeginRun(ctx, run, caseSeed, change, throwAt, failAt);
                unsigned how = 0;
                difftest::AllocationCounter heap;
                gArmed = true;
                try {
                    if (!run) original(&gPointsVector, &gNormalsVector, gColumns, gRows, level, &pinned);
                    else
                        nTSSG::TakeRoofNormals(reinterpret_cast<SnowPoints *>(&gPointsVector),
                                               reinterpret_cast<SnowPoints *>(&gNormalsVector), gColumns, gRows, level,
                                               &pinned);
                } catch (int) {
                    how = 1;
                } catch (const std::bad_alloc &) {
                    how = 2;
                }
                gArmed = false;
                heap.Stop();
                gCount = false;
                if (first) {
                    noRows += gRows <= 4, noColumns += gRows > 4 && gColumns <= 4, cellEmpty += !cellSet;
                    failed += how == 2, thrown += how == 1, changed += change;
                    grown += pinned.capacity() != startCapacity, prefilled += before != 0;
                }
                Blob &b = outcome[run];
                EndRun(b, how, heap);
                b.push_back(WorldCellWord());
                b.push_back(Which(gPointsVector, PointsAt)), b.push_back(Which(gNormalsVector, NormalsAt));
                b.push_back(uint32_t(gPointsVector.last - gPointsVector.first));
                b.push_back(uint32_t(gNormalsVector.last - gNormalsVector.first));
                LogVector(b, pinned);
                LogBuffers(b, gPoints);
                LogBuffers(b, gNormals);
            }
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    const Path paths[] = {{"grids of 4 rows or fewer", noRows}, {"grids of 4 columns or fewer", noColumns},
                          {"world cells empty", cellEmpty}, {"allocation failures", failed}, {"roof throws", thrown},
                          {"changing cases", changed}, {"pinned lists grown", grown}, {"pinned lists not empty", prefilled},
                          {"roof normals taken", gYes}, {"begin swaps", gSwaps}};
    CheckPaths(ctx, paths);
}

// ======== 0x3db310: one smoothing pass ========

using SmoothFn = void(__cdecl *)(uint32_t, uint32_t, const SnowVector *, SnowPoints *);

void RunSmooth(difftest::Context &ctx)
{
    const auto original = ctx.Original<SmoothFn>(0x3db310u);
    Frame frame;
    gSwaps = gBigDeletes = 0;
    uint32_t corner = 0, four = 0, eight = 0, smallGrids = 0, failed = 0, changed = 0, prefilled = 0;
    uint32_t grown = 0;
    static SnowPoint normals[2][kSpan];
    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "smoothing pass at %s", kModes[mode].name);
        for (uint32_t seed = 0; seed < 1700; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            std::mt19937 gen(draw * 2654435761u + 0x3db310u);
            gColumns = gen() % 10 == 0 ? gen() % 4 : gen() % 3 == 0 ? 19 + gen() % 6 : DrawSide(gen, 3);
            gRows = gen() % 10 == 0 ? gen() % 4 : DrawSide(gen, 3);
            for (auto &buffer : normals)
                for (auto &p : buffer) p = gen() % 4 ? SnowPoint{Nice(gen, 0.5f), Nice(gen, 0.5f), 1.0f} : DrawNormal(gen);
            const uint32_t before = gen() % 4 == 0 ? gen() % 5 : 0;
            const uint32_t capacity = gen() % 3 == 0 ? before + gColumns * gRows + gen() % 3 : before + gen() % 5;
            std::vector<SnowPoint> prior;
            for (uint32_t i = 0; i < before; ++i) prior.push_back(DrawNormal(gen));
            const bool change = gen() % 3 == 0;
            const uint32_t caseSeed = uint32_t(gen());
            const uint32_t failAt = gen() % 5 == 0 ? 1 + gen() % 12 : 0;
            Blob outcome[2];
            for (int run = 0; run < 2; ++run) {
                std::memcpy(gNormals, normals, sizeof gNormals);
                Aim(gNormalsVector, NormalsAt(0), gColumns * gRows);
                gPointsVector = gNormalsVector; // NewStub's point changes land in the input too
                SnowPoints to;
                to.reserve(capacity);
                to = prior;
                to.reserve(capacity);
                const size_t startCapacity = to.capacity();
                const bool first = run == 0 && mode == 0;
                gCount = first;
                BeginRun(ctx, run, caseSeed, change, 0, failAt);
                unsigned how = 0;
                difftest::AllocationCounter heap;
                gArmed = true;
                try {
                    if (!run) original(gColumns, gRows, &gNormalsVector, &to);
                    else nTSSG::SmoothSnowNormals(gColumns, gRows, reinterpret_cast<SnowPoints *>(&gNormalsVector), &to);
                } catch (const std::bad_alloc &) {
                    how = 2;
                }
                gArmed = false;
                heap.Stop();
                gCount = false;
                if (first) {
                    smallGrids += gColumns < 4 || gRows < 4, failed += how == 2, changed += change;
                    prefilled += before != 0, grown += to.capacity() != startCapacity;
                    if (!change)
                        for (uint32_t y = 0; y < gRows; ++y)
                            for (uint32_t x = 0; x < gColumns; ++x) {
                                if (nTSSG::SnowCorner(x, y, gColumns, gRows)) ++corner;
                                else if ((x + y) & 1) ++four;
                                else ++eight;
                            }
                }
                Blob &b = outcome[run];
                EndRun(b, how, heap);
                b.push_back(Which(gNormalsVector, NormalsAt));
                b.push_back(uint32_t(gNormalsVector.last - gNormalsVector.first));
                LogVector(b, to);
                LogBuffers(b, gNormals);
            }
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    const Path paths[] = {{"corner vertices", corner}, {"four-neighbour vertices", four}, {"eight-neighbour vertices", eight},
                          {"grids under 4 a side", smallGrids}, {"allocation failures", failed}, {"changing cases", changed},
                          {"outputs not empty", prefilled}, {"outputs grown", grown},
                          {"input begin swaps", gSwaps}, {"big blocks freed", gBigDeletes}};
    CheckPaths(ctx, paths);
}

// ======== 0x3d9e80: the faces ========

using FacesFn = void(__cdecl *)(uint32_t, uint32_t, SnowVector *, Mesh *, int32_t);

void RunFaces(difftest::Context &ctx)
{
    const auto original = ctx.Original<FacesFn>(0x3d9e80u);
    Frame frame;
    gYes = gFlatNormals = gSwaps = gBigDeletes = 0;
    gNaNPoints = 0;
    uint32_t noRoof = 0, cellEmpty = 0, failed = 0, thrownRoof = 0, thrownMesh = 0, changed = 0;
    uint32_t smallest = 0;
    static SnowPoint points[2][kSpan];
    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "snow faces at %s", kModes[mode].name);
        for (uint32_t seed = 0; seed < 1200; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            std::mt19937 gen(draw * 2654435761u + 0x3d9e80u);
            gColumns = DrawSide(gen, 3), gRows = DrawSide(gen, 3);
            const uint32_t nanBefore = gNaNPoints;
            for (int which = 0; which < 2; ++which) {
                for (auto &p : points[which]) p = {Nice(gen, 4.0f), Nice(gen, 4.0f), Nice(gen, 4.0f)};
                DrawGrid(gen, points[which] + kPad);
            }
            if (mode) gNaNPoints = nanBefore;
            const int32_t level = gen() % 3 ? int32_t(gen() % 4) - 1 : int32_t(gen());
            const bool cellSet = gen() % 3 != 0;
            gYesRate = 1 + gen() % 4;
            const bool change = gen() % 3 == 0;
            const uint32_t caseSeed = uint32_t(gen());
            const uint32_t size = gColumns * gRows;
            // The calls in order: the roof queries ((columns - 4) x (rows - 4), when rows > 4), then the mesh's.
            const uint32_t queries = gRows > 4 && gColumns > 4 ? (gColumns - 4) * (gRows - 4) : 1;
            const uint32_t throwAt = gen() % 8 != 0 ? 0 : gen() % 2 ? 1 + gen() % queries : 1 + gen() % (4 * size);
            const uint32_t failAt = gen() % 6 == 0 ? 1 + gen() % (size + 12) : 0;
            Blob outcome[2];
            for (int run = 0; run < 2; ++run) {
                std::memcpy(gPoints, points, sizeof gPoints);
                Aim(gPointsVector, PointsAt(0), size);
                Aim(gNormalsVector, NormalsAt(0), size);
                PlugWorld(cellSet);
                PlugMesh();
                const bool first = run == 0 && mode == 0;
                gCount = first;
                BeginRun(ctx, run, caseSeed, change, throwAt, failAt);
                unsigned how = 0;
                difftest::AllocationCounter heap;
                gArmed = true;
                try {
                    if (!run) original(gColumns, gRows, &gPointsVector, &gMesh, level);
                    else
                        nTSSG::AddSnowGridFaces(gColumns, gRows, reinterpret_cast<SnowPoints *>(&gPointsVector),
                                                reinterpret_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(&gMesh), level);
                } catch (int) {
                    how = 1;
                } catch (const std::bad_alloc &) {
                    how = 2;
                }
                gArmed = false;
                heap.Stop();
                gCount = false;
                if (first) {
                    noRoof += gRows <= 4 || gColumns <= 4, cellEmpty += !cellSet, failed += how == 2, changed += change;
                    smallest += gColumns == 3 || gRows == 3;
                    thrownRoof += how == 1 && gThrower == 1, thrownMesh += how == 1 && gThrower == 2;
                }
                Blob &b = outcome[run];
                EndRun(b, how, heap);
                b.push_back(WorldCellWord()), b.push_back(gMesh.vt == gMeshVT[0]);
                b.push_back(Which(gPointsVector, PointsAt));
                b.push_back(uint32_t(gPointsVector.last - gPointsVector.first));
                b.push_back(uint32_t(gPointsVector.end - gPointsVector.first));
                LogBuffers(b, gPoints);
            }
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    const Path paths[] = {{"grids with no roof queries", noRoof}, {"grids 3 a side", smallest},
                          {"world cells empty", cellEmpty}, {"allocation failures", failed},
                          {"roof throws", thrownRoof}, {"mesh throws", thrownMesh}, {"changing cases", changed},
                          {"points with NaN components", gNaNPoints},
                          {"roof normals taken", gYes}, {"flat normals emitted", gFlatNormals},
                          {"swaps (begin, vtable)", gSwaps}, {"big blocks freed", gBigDeletes}};
    CheckPaths(ctx, paths);
}

} // namespace
} // namespace snowfaces

DIFF_TEST(SnowTexCoordAxis, 0x3ec4d0)
{
    snowfaces::RunAxis(ctx);
}

DIFF_TEST(SnowPinRoofNormals, 0x3ebf60)
{
    snowfaces::RunPin(ctx);
}

DIFF_TEST(SnowTakeRoofNormals, 0x3ebdd0)
{
    snowfaces::RunTake(ctx);
}

DIFF_TEST(SnowSmoothNormals, 0x3db310)
{
    snowfaces::RunSmooth(ctx);
}

DIFF_TEST(SnowGridFaces, 0x3d9e80)
{
    snowfaces::RunFaces(ctx);
}
