// Narrowing (lane 261209q): the shared roof globals this code reads (the diagonal step matrix 0x100fde0, the name cells 0x100f964,
// 0x100fd94, 0x100fd98, 0x100fd9c and 0x100fdb8, the snow vectors 0x100f97c and 0x10da514) are read-only constants in the source
// (every Ghidra cross-reference is a read), so this test no longer draws, writes or restores them: it checks the image's own bytes.
// Cases with drawn or NaN values in those cells are not covered, and the paths that needed them (infinite or NaN steps, NaN base
// vectors) have no counter. Names handed to the shape and the face are logged as their characters, not their addresses.
// Differential tests for nTSSG::cBaseSGRoofSnow's grid slots (lane 261117l, scenegraph row LT3g; src/sg/SnowRoofFaces.cpp):
// vf9 0x3d55d0 (AddSnowGridPositions) and vf10 0x3d50d0 (AddDiagonalSnowGridPositions). Hook shape: the original (called
// through the class's image vtable copy, slot 9 / 10, each checked to hold the body) and ours run on the same block over
// the fakes of tests/sg_base_roof_fixture.h.
//
// - vf9 through the vtables of the nine square snow classes, cBaseSGRoofSnow's own and the six diagonal snow classes;
//   vf10 through those and the three round snow classes'. The roof object (corners, eaves, type 6 often, pitch, level)
//   and the diagonal roof type (origin, its roof object) drawn; the counts -5 .. 16 (negative counts read the heights
//   below the record's data: the arrays are padded); heights and pitches from Nice / Wide, NaN payloads, -0, and, on a
//   type-6 roof, pitch 1 with heights within a few ulps of 3.4 (the cap's edge) or of -3.4 (its mirror, which a sign
//   slip in the ordered comparison would take for it).
// - The world DB cell 0x10cc45c and the SG cell 0x10cc458 null (filled through the framework service, counted) or set.
// - The counts (the roof object's slots 0 and 1) and the noise lookup (the roof manager's slot 11), in the changing
//   cases, change the asked roof object's corners, pitch and level after answering (each body reads them once around
//   those calls).
// - The noise (the roof manager's slot 11): this file's object, its slot 13 (Fractal3) logs the point's bits and its
//   other arguments and answers a drawn float (NaN payloads, -0, -1, infinities, denormals); in half the cases it changes
//   after the call what the bodies read again (the heights record, the type word, the origin) or only once
//   (the pitches, the counts, the corners, vf10's level), and in some it throws.
// - Stood in: RoofEavesDrop 0x800440 (ours, both sides; logs the pitch, answers a drawn double: the float conversion is
//   checked in every rounding mode); the two callees 0x3f3060 and 0x3d9e80 (over the image's entries and ours,
//   nTSSG::SnowNoiseAlongNormals and AddSnowGridFaces): each logs its arguments and the vector (size, capacity, every element's bits);
//   0x3f3060 rewrites the elements and may change the level (vf9 reads it after the call). operator new (the image's
//   and ours) logs each size and fails a chosen allocation (bad_alloc through the EH frame).
// - Five float modes (x87 53 / 24-bit nearest, 53-bit down, up, chop), 1500 cases each. Outcome: how the call ended,
//   the log, the heap counts, the counters, the cells, the blocks and the fakes. Path counters (the
//   original's side, 53-bit nearest, cases without changes): each vtable, the type-6 cap's outcomes (above 3.4, within
//   32 ulps, below, NaN), cells null, empty and negative counts, big vectors, allocation failures, noise throws.
#include "difftest.h"
#include "code_patch.h"
#include "free_recorder.h"
#include "sg_base_roof_fixture.h"
#include "sg_lighting_common.h"

#include "sg/SnowLayer.h"
#include "sg/SnowRoofFaces.h"
#include "world/cBaseRoofType.h"

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <windows.h>
#include <xmmintrin.h>

namespace sgroof {
namespace {

using Mesh = nGZSceneGraph::cIIndexedMeshBuilder;

constexpr uint32_t kWorldCell = 0x10cc45c;
constexpr uint32_t evNoise = 0x1a00, evDrop = 0x1a01, evAlongNormals = 0x1a02, evFaces = 0x1a03, evNew = 0x1a04,
                   evVector = 0x1a05;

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

// ======== the inputs ========

// The heights: two arrays (the record's data may move between vertices), padded below for negative indices.
constexpr int kPad = 128;
alignas(16) float gSnowHeights[2][kPad + 256 + 16];
const float *Data(int which) { return gSnowHeights[which] + kPad; }

// The noise object the roof manager's slot 11 hands out: slot 13 Fractal3.
struct NoiseObject {
    void **vt;
    uint32_t words[3];
};
NoiseObject gNoise;
void *gNoiseVT[16];

uint32_t gSeed = 0, gNoiseCalls = 0, gChanges = 0, gNews = 0, gDrops = 0;
bool gChange = false, gArmed = false, gCounting = false, gDiagonal = false;
uint32_t gThrowAt = 0, gFailAt = 0;
DWORD gThread = 0;
float gNoiseOut[512]; // the answers in order (the counters)

void PutWord(uint8_t *at, uint32_t offset, uint32_t w) { std::memcpy(at + offset, &w, 4); }
uint32_t Word(const uint8_t *at, uint32_t offset)
{
    uint32_t w;
    std::memcpy(&w, at + offset, 4);
    return w;
}

float FloatOf(uint32_t b)
{
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

// A float `k` ulps from `f` (on the ordered line).
float Ulps(float f, int32_t k)
{
    int32_t b;
    std::memcpy(&b, &f, 4);
    const int32_t o = b < 0 ? int32_t(0x80000000u - uint32_t(b)) : b;
    const int32_t m = o + k;
    const uint32_t r = m < 0 ? 0x80000000u - uint32_t(m) : uint32_t(m);
    return FloatOf(r);
}

// The inputs read again per vertex (the heights record, the type word, the origin) or once (the pitches, the
// counts, the corners, vf10's level), changed after a noise call.
void Change(uint32_t h)
{
    if (!gChange) return;
    if (h % 3 == 0) gHeightsRecord[0] = gHeightsRecord[0] == Data(0) ? Data(1) : Data(0);
    if (h % 5 == 0) {
        const uint32_t type = h >> 8 & 1 ? 6u : (h >> 9) % 8;
        std::memcpy(gRoofObject + 0x20, &type, 4);
    }
    if (h % 11 == 0) PutFloat(gRoofType, 0x58 + (h >> 10 & 4), float(int32_t(h >> 16 & 0xff) - 128) * 0.125f);
    if (h % 13 == 0) PutFloat(gRoofObject, 0x28, float(h >> 20 & 0xff) * 0.03125f);
    if (h % 17 == 0) PutFloat(gRoofType, 0x30, float(h >> 22 & 0xff) * 0.03125f);
    if (h % 19 == 0) gCounts[h >> 7 & 1] = (h >> 24) % 17;
    if (h % 23 == 0) PutFloat(gRoofObject, 8 + (h >> 6 & 1) * 0xc, float(int32_t(h >> 12 & 0xff) - 128) * 0.5f);
    if (h % 29 == 0) {
        const uint32_t level = h >> 18 & 7;
        std::memcpy(gRoofType + 0x18, &level, 4);
    }
}

// What the bodies read once around the counts and the noise lookup, changed by those calls in the changing cases: the
// asked roof object's corners (both x or both y, so the minimum moves), its pitch and its level.
void ChangeAround(uint8_t *roof, uint32_t h)
{
    if (!gChange) return;
    const float corner = float(int32_t(h >> 4 & 0xff) - 128) * 0.25f;
    const uint32_t first = h & 1 ? 0xcu : 0x8u; // y corners (+0xc, +0x18) or x corners (+0x8, +0x14)
    PutFloat(roof, first, corner), PutFloat(roof, first + 0xc, corner);
    PutFloat(roof, 0x28, float(h >> 12 & 0xff) * 0.03125f);
    const uint32_t level = h >> 20 & 7;
    std::memcpy(roof + 0x10, &level, 4);
}

// The roof object the body reads (vf9: the static block's; vf10: the roof type's own at +8).
uint8_t *AskedRoof() { return gDiagonal ? gRoofType + 8 : gRoofObject; }

// ======== the stand-ins ========

// tRoofObject slots 0 and 1: the fixture's counts (logged), then the object changed.
uint32_t __fastcall ChangingCountX(void *self, void *edx)
{
    const uint32_t n = CountX(self, edx);
    ChangeAround(static_cast<uint8_t *>(self), Mix(gSeed ^ 0x5c0u, gChanges++));
    return n;
}
uint32_t __fastcall ChangingCountY(void *self, void *edx)
{
    const uint32_t n = CountY(self, edx);
    ChangeAround(static_cast<uint8_t *>(self), Mix(gSeed ^ 0x5c1u, gChanges++));
    return n;
}

// The roof manager's slot 11: the noise object, the roof object changed.
uint32_t ChangingNoiseLookup(svcfx::Obj *, uint32_t *)
{
    ChangeAround(AskedRoof(), Mix(gSeed ^ 0x229b60u, gChanges++));
    return P(&gNoise);
}

float NoiseAnswer(uint32_t h)
{
    switch (h % 16) {
    case 0: return FloatOf(0x7fc00000u | (h >> 9 & 0x3fffffu) | (h << 23 & 0x80000000u)); // a quiet NaN's payload
    case 1: return -0.0f;
    case 2: return 0.0f;
    case 3:
    case 4: return -1.0f;
    case 5: return h >> 8 & 1 ? INFINITY : -INFINITY;
    case 6: return FloatOf((h >> 4 & 0x7fffffu) | (h << 24 & 0x80000000u)); // denormal
    case 7: return FloatOf((h >> 4 & 0x7fffffu) | ((100u + (h >> 27)) << 23));
    default: return float(int32_t(h >> 8 & 0xffff) - 0x8000) / 32768.0f;
    }
}

// Slot 13 (thiscall, six arguments, the float in st0).
float __fastcall StandFractal3(void *self, void *, float x, float y, float z, float amplitude, float gain, int32_t octaves)
{
    Ev(evNoise), Ev(Norm(P(self))), Ev(Bits(x)), Ev(Bits(y)), Ev(Bits(z)), Ev(Bits(amplitude)), Ev(Bits(gain));
    Ev(uint32_t(octaves));
    const uint32_t h = Mix(gSeed ^ 0x98d260u, gNoiseCalls);
    const float n = NoiseAnswer(h);
    if (gNoiseCalls < 512) gNoiseOut[gNoiseCalls] = n;
    ++gNoiseCalls;
    Change(Mix(gSeed ^ 0xc4a9e000u, gChanges++));
    if (gThrowAt && gNoiseCalls == gThrowAt) throw 0x5eed;
    return n;
}

// RoofEavesDrop (0x800440, ours on both sides): a drawn double, often not a float.
double __cdecl StandDrop(float pitch)
{
    Ev(evDrop), Ev(Bits(pitch));
    const uint32_t h = Mix(gSeed ^ 0x800440u, gDrops++);
    switch (h % 8) {
    case 0: return 0.0;
    case 1: return -0.0;
    case 2: {
        const uint64_t bits = 0x7ff8000000000000ull | uint64_t(h >> 3) << 20 | (uint64_t(h) << 63);
        double d;
        std::memcpy(&d, &bits, 8);
        return d;
    }
    case 3: return 1e-40 * double(int32_t(h >> 8 & 0xff) - 128);
    case 4: return 1e300 * (h >> 8 & 1 ? 1.0 : -1.0);
    default: return 0.5 - double(pitch) + double(int32_t(h >> 8 & 0xfffff) - 0x80000) * 1e-7;
    }
}

struct SnowPoint {
    float x, y, z;
};
struct SnowVector {
    SnowPoint *first, *last, *end;
};

void LogVector(const SnowVector *v)
{
    Ev(evVector);
    const size_t size = size_t(v->last - v->first), capacity = size_t(v->end - v->first);
    Ev(uint32_t(size)), Ev(uint32_t(capacity));
    for (size_t i = 0; i < size; ++i) Ev(Bits(v->first[i].x)), Ev(Bits(v->first[i].y)), Ev(Bits(v->first[i].z));
}

// The counters' account of the type-6 cap (the original's side, unchanged inputs): each vertex's top against 3.4.
uint32_t gCapAbove = 0, gCapNear = 0, gCapBelow = 0, gCapNaN = 0, gCapMirror = 0;
float Fade(int32_t i, int32_t count)
{
    if (i < 0) return float(i + 2) * 0.5f;
    if (i >= count) return float(count - i + 1) * 0.5f;
    return 1.0f;
}
void CountCaps()
{
    int32_t type;
    std::memcpy(&type, gRoofObject + 0x20, 4);
    if (gDiagonal || type != 6) return;
    float pitch;
    std::memcpy(&pitch, gRoofObject + 0x28, 4);
    const int32_t xs = int32_t(gCounts[0]), ys = int32_t(gCounts[1]);
    uint32_t i = 0;
    for (int32_t row = -2; row < ys + 2; ++row)
        for (int32_t column = -2; column < xs + 2; ++column, ++i) {
            if (i >= 512) return;
            const int32_t rowC = (row < 0 ? 0 : row) <= ys - 1 ? (row < 0 ? 0 : row) : ys - 1;
            const int32_t columnC = (column < 0 ? 0 : column) <= xs - 1 ? (column < 0 ? 0 : column) : xs - 1;
            const volatile float hp = pitch * gHeightsRecord[0][columnC + rowC * xs];
            const volatile float s = Fade(column, xs) * Fade(row, ys);
            const volatile float half = gNoiseOut[i] * 0.5f + 0.5f;
            const volatile float d = half * s;
            const volatile float t = hp + d;
            if (std::isnan(t)) ++gCapNaN;
            else if (t > 3.4f) ++gCapAbove;
            else if (Ulps(3.4f, -32) <= t) ++gCapNear;
            else {
                ++gCapBelow;
                // The cap's mirror: within 32 ulps of -3.4 (the ordered line keeps negatives below zero).
                if (Ulps(3.4f, -33) <= -t && -t <= Ulps(3.4f, 32)) ++gCapMirror;
            }
        }
}

// 0x3f3060 (cdecl): the noise along the normals; rewrites the elements in place.
void __cdecl StandAlongNormals(int32_t columns, int32_t rows, SnowVector *v, Face *mesh, void *noise, float scale)
{
    Ev(evAlongNormals), Ev(uint32_t(columns)), Ev(uint32_t(rows)), Ev(Norm(P(mesh))), Ev(Norm(P(noise))), Ev(Bits(scale));
    LogVector(v);
    if (gCounting) CountCaps();
    const uint32_t h = Mix(gSeed ^ 0x3f3060u, 1);
    const size_t size = size_t(v->last - v->first);
    for (size_t i = 0; i < size; ++i) {
        v->first[i].x = float(int32_t(Mix(h, uint32_t(i)) & 0xff) - 128) * 0.25f;
        v->first[i].z = v->first[i].z + float(i % 5) * 0.125f;
    }
    if (gChange && h % 2) { // the level, read after this call (vf9) or before it (vf10)
        const uint32_t level = 0x4c000000u | (h >> 8 & 0xff);
        std::memcpy(gRoofObject + 0x10, &level, 4);
        std::memcpy(gRoofType + 0x18, &level, 4);
    }
}

// 0x3d9e80 (cdecl): the faces.
void __cdecl StandFaces(int32_t columns, int32_t rows, SnowVector *v, Face *mesh, int32_t level)
{
    Ev(evFaces), Ev(uint32_t(columns)), Ev(uint32_t(rows)), Ev(Norm(P(mesh))), Ev(uint32_t(level));
    LogVector(v);
}

// operator new (the image's and ours): logs each size, fails allocation gFailAt.
void *__cdecl NewStub(size_t n)
{
    if (gArmed && GetCurrentThreadId() == gThread && !difftest::InsideNotCounted()) {
        ++gNews;
        Ev(evNew), Ev(uint32_t(n));
        if (gNews == gFailAt) throw std::bad_alloc();
    }
    void *p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}

// ======== the draws ========

float DrawHeight(std::mt19937 &gen, bool nearCap)
{
    if (nearCap && gen() % 2) {
        const float h = Ulps(3.4f, int32_t(gen() % 48) - 40);
        return gen() % 3 ? h : -h; // also the cap's mirror, -3.4
    }
    return gen() % 8 ? Nice(gen, 4.0f) : Wide(gen, 4.0f);
}

int32_t DrawCount(std::mt19937 &gen, bool big)
{
    if (big) return 14 + int32_t(gen() % 3);
    switch (gen() % 12) {
    case 0: return -1 - int32_t(gen() % 5);
    case 1: return 0;
    case 2: return 1;
    case 3: return 2;
    default: return 1 + int32_t(gen() % 12);
    }
}

void DrawRoofObject(std::mt19937 &gen, bool capped, bool nearCap)
{
    std::memset(gRoofObject, 0, sizeof gRoofObject);
    PutWord(gRoofObject, 0, P(gRoofObjectVT));
    PutWord(gRoofObject, 4, uint32_t(gen()));
    for (uint32_t off : {0x8u, 0xcu, 0x14u, 0x18u}) PutFloat(gRoofObject, off, gen() % 8 ? Nice(gen, 40.0f) : Wide(gen, 40.0f));
    PutWord(gRoofObject, 0x10, gen() % 2 ? gen() % 6 : uint32_t(gen()));
    static const int32_t kTypes[] = {1, 2, 0x12, 0, 3, -1, 7};
    PutWord(gRoofObject, 0x20, capped ? 6u : uint32_t(kTypes[gen() % 7]));
    static const uint8_t kBytes[] = {0, 1, 0x80, 0xff};
    for (uint32_t off = 0x24; off < 0x28; ++off) gRoofObject[off] = kBytes[gen() % 4];
    PutFloat(gRoofObject, 0x28, nearCap ? 1.0f : gen() % 6 ? Nice(gen, 2.0f) : Wide(gen, 2.0f));
    PutWord(gRoofObject, 0x2c, uint32_t(gen()));
    PutFloat(gRoofObject, 0x30, Wide(gen, 2.0f));
    PutFloat(gRoofObject, 0x34, Wide(gen, 2.0f));
}

// ======== the run ========

struct SnowCase {
    const char *what;
    uint32_t body;
    unsigned slot;
    const uint32_t *vtables;
    unsigned vtableCount;
    bool diagonal;
};

void RunSnowGrid(difftest::Context &ctx, const SnowCase &c)
{
    using SquareFn = void(__thiscall *)(void *, void *, float, float, float);
    using DiagonalFn = void(__thiscall *)(void *, const void *, void *, float, float, float);
    const void *body = ctx.Original<const void *>(c.body);
    for (unsigned v = 0; v < c.vtableCount; ++v)
        if (GameAddress<void *>(c.vtables[v])[c.slot] != body)
            ctx.Fail("vtable 0x%x's slot %u is not 0x%x", c.vtables[v], c.slot, c.body);
    Cells cells;
    cells.globals.Set(kWorldCell, nullptr);
    shape::StandIn drop(0x800440u, &nTSWorld::RoofEavesDrop, &StandDrop);
    shape::StandIn alongNormals(0x3f3060u, &nTSSG::SnowNoiseAlongNormals, &StandAlongNormals);
    shape::StandIn faces(0x3d9e80u, &nTSSG::AddSnowGridFaces, &StandFaces);
    shape::CodePatch imageNew(0x824632u, reinterpret_cast<const void *>(&NewStub));
    shape::CodePatch ourNew(reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                            reinterpret_cast<const void *>(&NewStub));
    gThread = GetCurrentThreadId();
    gDiagonal = c.diagonal;
    gCapAbove = gCapNear = gCapBelow = gCapNaN = gCapMirror = 0;
    uint32_t perVtable[24] = {}, worldNull = 0, sgNull = 0, empty = 0, zero = 0, negative = 0, big = 0, failed = 0,
             thrownNoise = 0, perturbed = 0;
    std::memset(gSnowHeights, 0, sizeof gSnowHeights);

    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "%s at %s", c.what, kModes[mode].name);
        for (uint32_t seed = 0; seed < 1500; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            const unsigned v = seed % c.vtableCount;
            Blob outcome[2];
            for (int run = 0; run < 2; ++run) {
                BeginSide();
                BeginBigRoof(c.vtables[v]);
                gNoise.vt = gNoiseVT;
                gNoiseVT[13] = reinterpret_cast<void *>(&StandFractal3);
                svcfx::AddRange(&gNoise, sizeof gNoise, 0x900000);
                F(kMgr).Set(11, "", 0, &ChangingNoiseLookup);
                gRoofObjectVT[0] = reinterpret_cast<void *>(&ChangingCountX);
                gRoofObjectVT[1] = reinterpret_cast<void *>(&ChangingCountY);
                std::mt19937 gen(draw * 2654435761u + c.body);
                for (uint32_t off = 4; off < sizeof gBigRoof; off += 4) PutWord(gBigRoof, off, uint32_t(gen()));
                PutWord(gBigRoof, 0, P(gBigRoofVT));
                PutWord(gBigRoof, 8, P(&gFaces[0]));
                PutWord(gBigRoof, 0xc, P(&F(kShape)));
                PutWord(gBigRoof, 0x10, P(&F(kNode)));
                const bool capped = !c.diagonal && gen() % 2, nearCap = capped && gen() % 2;
                DrawRoofObject(gen, capped, nearCap);
                const bool large = gen() % 8 == 0;
                gCounts[0] = uint32_t(DrawCount(gen, large)), gCounts[1] = uint32_t(DrawCount(gen, large));
                for (auto &array : gSnowHeights)
                    for (float &h : array) h = DrawHeight(gen, nearCap);
                gHeightsRecord[0] = Data(int(gen() % 2));
                // The diagonal roof type: drawn words, the roof object's bytes at +8, the origin.
                for (uint32_t off = 0; off < sizeof gRoofType; off += 4) PutWord(gRoofType, off, uint32_t(gen()));
                std::memcpy(gRoofType + 8, gRoofObject, sizeof gRoofObject);
                PutFloat(gRoofType, 0x58, gen() % 6 ? Nice(gen, 40.0f) : Wide(gen, 40.0f));
                PutFloat(gRoofType, 0x5c, gen() % 6 ? Nice(gen, 40.0f) : Wide(gen, 40.0f));
                const bool noWorld = gen() % 4 == 0, noSg = gen() % 4 == 0;
                cells.globals.Set(kWorldCell, noWorld ? nullptr : &F(kWorld));
                cells.globals.Set(kSgCell, noSg ? nullptr : &F(kSys));
                const float x = Wide(gen, 40.0f), y = Wide(gen, 40.0f), z = Wide(gen, 8.0f);
                Face *mesh = &gFaces[1 + gen() % 3];
                gChange = gen() % 2, gSeed = uint32_t(gen());
                gThrowAt = gen() % 10 == 0 ? 1 + gen() % 40 : 0;
                gFailAt = gen() % 6 == 0 ? 1 + gen() % 14 : 0;
                gNoiseCalls = gChanges = gNews = gDrops = 0;
                const bool first = run == 0 && mode == 0;
                gCounting = first && !gChange && !gThrowAt && !gFailAt;
                ctx.Mark(run ? "ours" : "original");
                unsigned thrown = 0;
                difftest::AllocationCounter heap;
                gArmed = true;
                try {
                    if (!run && !c.diagonal) reinterpret_cast<SquareFn>(gBigRoofVT[c.slot])(gBigRoof, mesh, x, y, z);
                    else if (!run) reinterpret_cast<DiagonalFn>(gBigRoofVT[c.slot])(gBigRoof, gRoofType, mesh, x, y, z);
                    else if (!c.diagonal)
                        reinterpret_cast<nTSSG::cBaseSGRoofSnow *>(gBigRoof)->cBaseSGRoofSnow::AddGridPositions(
                            reinterpret_cast<Mesh *>(mesh), x, y, z);
                    else
                        reinterpret_cast<nTSSG::cBaseSGRoofSnow *>(gBigRoof)->cBaseSGRoofSnow::AddDiagonalGridPositions(
                            reinterpret_cast<const nTSWorld::cBaseRoofType *>(gRoofType), reinterpret_cast<Mesh *>(mesh),
                            x, y, z);
                } catch (int) {
                    thrown = 1;
                } catch (const std::bad_alloc &) {
                    thrown = 2;
                }
                gArmed = false;
                heap.Stop();
                gCounting = false;
                if (first) {
                    ++perVtable[v], worldNull += noWorld, sgNull += noSg, perturbed += gChange;
                    const int32_t xs = int32_t(gCounts[0]), ys = int32_t(gCounts[1]);
                    empty += xs <= -4 || ys <= -4, zero += xs == 0 || ys == 0, negative += xs < 0 || ys < 0;
                    big += gNews > 0 && (xs + 4) * (ys + 4) >= 342;
                    failed += thrown == 2, thrownNoise += thrown == 1;
                }
                Blob b = svcfx::gEv;
                b.push_back(0xeeee), b.push_back(thrown), b.push_back(uint32_t(heap.Blocks()));
                b.push_back(uint32_t(heap.Allocations())), b.push_back(gNews), b.push_back(gNoiseCalls);
                b.push_back(gChanges), b.push_back(gDrops), b.push_back(gCounts[0]), b.push_back(gCounts[1]);
                b.push_back(gHeightsRecord[0] == Data(0) ? 0u : gHeightsRecord[0] == Data(1) ? 1u : 2u);
                b.push_back(Norm(*GameAddress<uint32_t>(kWorldCell))), b.push_back(Norm(*GameAddress<uint32_t>(kSgCell)));
                b.push_back(uint32_t(heap.Bytes())), b.push_back(uint32_t(heap.Frees()));
                // The blocks hold data only (the roof object's vtable word is the test's array on both sides).
                for (uint32_t off = 0; off < sizeof gRoofObject; off += 4) b.push_back(Word(gRoofObject, off));
                for (uint32_t off = 0; off < sizeof gRoofType; off += 4) b.push_back(Word(gRoofType, off));
                RoofWords(b, gBigRoof);
                for (uint32_t off = 0x14; off < sizeof gBigRoof; off += 4) b.push_back(Word(gBigRoof, off));
                svcfx::CaptureFakes(b);
                outcome[run] = b;
            }
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    for (unsigned k = 0; k < c.vtableCount; ++k)
        if (perVtable[k] < 40) ctx.Fail("path: vtable 0x%x hit %u times (under 40)", c.vtables[k], perVtable[k]);
    if (!c.diagonal) {
        if (gCapAbove < 40) ctx.Fail("path: type-6 top above 3.4 hit %u times (under 40)", gCapAbove);
        if (gCapNear < 40) ctx.Fail("path: type-6 top within 32 ulps below 3.4 hit %u times (under 40)", gCapNear);
        if (gCapBelow < 40) ctx.Fail("path: type-6 top below the cap hit %u times (under 40)", gCapBelow);
        if (gCapMirror < 40) ctx.Fail("path: type-6 top within 32 ulps of -3.4 hit %u times (under 40)", gCapMirror);
        if (gCapNaN < 40) ctx.Fail("path: type-6 top NaN hit %u times (under 40)", gCapNaN);
        if (worldNull < 40) ctx.Fail("path: world DB cell empty hit %u times (under 40)", worldNull);
    }
    if (sgNull < 40) ctx.Fail("path: SG cell empty hit %u times (under 40)", sgNull);
    if (empty < 40) ctx.Fail("path: no vertices hit %u times (under 40)", empty);
    if (zero < 40) ctx.Fail("path: a count of 0 hit %u times (under 40)", zero);
    if (negative < 40) ctx.Fail("path: a negative count hit %u times (under 40)", negative);
    if (big < 40) ctx.Fail("path: a vector past 0x1000 bytes hit %u times (under 40)", big);
    if (failed < 40) ctx.Fail("path: an allocation failed %u times (under 40)", failed);
    if (thrownNoise < 40) ctx.Fail("path: the noise threw %u times (under 40)", thrownNoise);
    if (perturbed < 40) ctx.Fail("path: inputs changed between calls %u times (under 40)", perturbed);
}

// The vtables holding the bodies: the nine square snow classes, cBaseSGRoofSnow, the six diagonal snow classes, then
// (slot 10 only) the conical, dome and octagonal snow classes.
constexpr uint32_t kSnowVTables[19] = {0xdc00a8, 0xdc0fe4, 0xdc0974, 0xdc04a8, 0xdc0b08, 0xdc07e0, 0xdc1960,
                                       0xdc1af4, 0xdc17c8, 0xdbff78, 0xdc0174, 0xdc0574, 0xdc0bd4, 0xdc0d78,
                                       0xdc10b0, 0xdc1c90, 0xdc1318, 0xdc13e0, 0xdc1570};

} // namespace
} // namespace sgroof

DIFF_TEST(BaseSGRoofSnow_AddSnowGridPositions, 0x3d55d0)
{
    static const sgroof::SnowCase c{"snow grid positions", 0x3d55d0, 9, sgroof::kSnowVTables, 16, false};
    sgroof::RunSnowGrid(ctx, c);
}

DIFF_TEST(BaseSGRoofSnow_AddDiagonalSnowGridPositions, 0x3d50d0)
{
    static const sgroof::SnowCase c{"diagonal snow grid positions", 0x3d50d0, 10, sgroof::kSnowVTables, 19, true};
    sgroof::RunSnowGrid(ctx, c);
}
