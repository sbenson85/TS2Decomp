// Differential tests for the snow layer's grid helpers (lane 261118i, scenegraph row LT3g5; src/sg/SnowLayer.h):
// 0x3f3060 (SnowNoiseAlongNormals, src/sg/SnowLayerNoise.cpp). Hook shape: free __cdecl functions, the original called at
// its RVA and ours directly, on the same inputs.
//
// - The grid: columns and rows mostly 4 .. 24 (the callers hand count + 4), also 0 .. 3 (the four closing copies then
//   index outside the vector: the points sit inside a padded buffer, all of which is compared). The points from
//   families per case: a plain half-unit grid with small jitter, wide floats, tiny (denormal) floats, zeros of both
//   signs, negatives, a neighbour's copy (zero offsets, so zero-length normals), NaNs of different payloads (also two
//   neighbours with different payloads) and infinities.
// - The two base vectors 0x10da514 and 0x100f97c are read-only constants in the source (src/sg/RoofGlobals.h); the test
//   leaves the image's bytes alone and compares against them (lane 261209q; before, it drew them and restored them).
// - The noise (Fractal3, slot 13 of this file's object): logs the point's and the other arguments' bits and answers on
//   the x87 a drawn double (NaN payloads, zeros, -1, infinities, values between floats, past the float range, under it),
//   so the store to float rounds in each mode; in the changing cases it then changes what the body reads again (the
//   current point, its neighbours, later points, the base vectors, the vector's begin pointer to a second buffer), and
//   in some it throws.
// - operator new (the image's and ours): logs each size, fails a chosen allocation (the image's std::vector<bool>
//   constructor 0x3d0b80 has its EH frame), and in the changing cases changes the base vector and a point.
// - Five float modes (x87 53 / 24-bit nearest, 53-bit down, up, chop; the SSE rounding with them), 1500 cases each.
//   Outcome: how the call ended, the log, the heap counts, both buffers, the vector, the base vectors. Path counters
//   (the original's side, 53-bit nearest, cases without changes): the vertex classes (corner, four and eight
//   neighbours, beside a corner), small and empty grids, the noise's NaN and between-floats answers, NaNs made from
//   non-NaN points, allocation failures, noise throws, changes.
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
#include <windows.h>
#include <xmmintrin.h>

namespace snowlayer {
namespace {

constexpr uint32_t evNoise = 0x1b00, evNew = 0x1b01;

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

// ======== the points ========

struct SnowVector {
    nTSSG::SnowPoint *first, *last, *end;
};

constexpr int kMaxSide = 24, kPad = 96, kSpan = kPad + kMaxSide * kMaxSide + kPad;
nTSSG::SnowPoint gBuffers[2][kSpan]; // the vector's elements inside, padded both sides; the second a begin swap's target
SnowVector gVector;
uint32_t gColumns = 0, gRows = 0;

nTSSG::SnowPoint *Start(int which) { return gBuffers[which] + kPad; }

// ======== the fakes ========

struct NoiseObject {
    void **vt;
    uint32_t words[3];
};
NoiseObject gNoise;
void *gNoiseVT[16];
uint8_t gMesh[16]; // never used by the body

uint32_t gSeed = 0, gNoiseCalls = 0, gChanges = 0, gNews = 0, gThrowAt = 0, gFailAt = 0;
uint32_t gNoiseNaN = 0, gNoiseBetween = 0;
bool gChange = false, gArmed = false, gCounting = false;
DWORD gThread = 0;

void Log(uint32_t w)
{
    difftest::NotCounted bookkeeping;
    L(w);
}

// What the body reads again after a call: a point (the current vertex's, a neighbour's or any), a base vector's word,
// or the vector's begin (to the other buffer).
void Change(uint32_t h)
{
    if (!gChange) return;
    const uint32_t size = gColumns * gRows;
    if (h % 3 == 0 && size) {
        nTSSG::SnowPoint &p = gVector.first[(h >> 8) % size];
        float *c = (h >> 20) % 3 == 0 ? &p.x : (h >> 20) % 3 == 1 ? &p.y : &p.z;
        *c = h >> 23 & 1 ? Fl(0x7fc00000u | (h >> 4 & 0x3fffffu)) : float(int32_t(h >> 12 & 0xff) - 128) * 0.125f;
    }
    if (h % 7 == 0) {
        const int to = gVector.first == Start(0) ? 1 : 0;
        gVector.first = Start(to), gVector.last = gVector.end = Start(to) + size;
    }
}

double NoiseAnswer(uint32_t h, std::mt19937 &gen)
{
    switch (h % 16) {
    case 0: { // a NaN, payload bits below a float's too
        const uint64_t bits = 0x7ff8000000000000ull | (uint64_t(gen()) << 20 & 0x0007ffffffffffffull) | gen() % 2 |
                              (uint64_t(h >> 31) << 63);
        double d;
        std::memcpy(&d, &bits, 8);
        ++gNoiseNaN;
        return d;
    }
    case 1: return -0.0;
    case 2: return 0.0;
    case 3: return -1.0;
    case 4: return h >> 8 & 1 ? INFINITY : -INFINITY;
    case 5: return (h >> 8 & 1 ? 1e39 : -1e39) * double(1 + (h >> 9 & 7));
    case 6: return double(int32_t(h >> 8 & 0xff) - 128) * 1e-47;
    case 7:
    case 8:
    case 9: { // between two floats
        const float f = Nice(gen, 2.0f);
        ++gNoiseBetween;
        return double(f) * (1.0 + double(int32_t(gen() % 0x1fff) - 0xfff) * 0x1p-36);
    }
    default: return double(int32_t(gen() & 0xffffff) - 0x800000) / double(0x800000) + double(gen() % 0x3ff) * 0x1p-40;
    }
}

// Slot 13 (thiscall, six arguments): the answer left on the x87 as a double.
double __fastcall StandFractal3(void *self, void *, float x, float y, float z, float amplitude, float gain, int32_t octaves)
{
    Log(evNoise), Log(self == &gNoise), Log(U(x)), Log(U(y)), Log(U(z)), Log(U(amplitude)), Log(U(gain));
    Log(uint32_t(octaves));
    const uint32_t h = Mix(gSeed ^ 0x98d260u, gNoiseCalls);
    std::mt19937 gen(h);
    const double n = NoiseAnswer(h, gen);
    ++gNoiseCalls;
    Change(Mix(gSeed ^ 0xc4a9e000u, gChanges++));
    if (gThrowAt && gNoiseCalls == gThrowAt) throw 0x5eed;
    return n;
}

// operator new (the image's and ours): logs each size, fails allocation gFailAt, changes the inputs read after it.
void *__cdecl NewStub(size_t n)
{
    if (gArmed && GetCurrentThreadId() == gThread && !difftest::InsideNotCounted()) {
        ++gNews;
        Log(evNew), Log(uint32_t(n));
        if (gChange) {
            const uint32_t h = Mix(gSeed ^ 0x824632u, gNews);
            if (h % 4 == 1 && gColumns * gRows) gVector.first[(h >> 8) % (gColumns * gRows)].y += 0.5f;
        }
        if (gNews == gFailAt) throw std::bad_alloc();
    }
    void *p = std::malloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}

// ======== the draws ========

uint32_t gNaNPoints = 0;

// One point of the family `family` at grid place (x, y), `at` its index (earlier points already drawn).
nTSSG::SnowPoint DrawPoint(std::mt19937 &gen, unsigned family, uint32_t x, uint32_t y, nTSSG::SnowPoint *at)
{
    nTSSG::SnowPoint p;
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
    case 8: // each component its own NaN, half the time (the cross products' operand orders)
        p = DrawPoint(gen, 0, x, y, at);
        for (float *f : {&p.x, &p.y, &p.z})
            if (gen() % 2) *f = NaN(gen);
        ++gNaNPoints;
        break;
    default:
        p = DrawPoint(gen, 0, x, y, at);
        (gen() % 3 == 0 ? p.x : gen() % 2 ? p.y : p.z) = gen() % 2 ? INFINITY : -INFINITY;
        break;
    }
    return p;
}

uint32_t DrawSide(std::mt19937 &gen)
{
    switch (gen() % 16) {
    case 0: return gen() % 4;            // 0 .. 3: the copies outside the vector
    case 1: return 20 + gen() % 5;       // big
    default: return 4 + gen() % 10;      // the callers' usual
    }
}

// ======== the path account (the original's side, unchanged inputs) ========

uint32_t gCorner = 0, gFour = 0, gEight = 0, gBeside = 0;
void CountClasses()
{
    const int32_t c = int32_t(gColumns), r = int32_t(gRows);
    for (int32_t y = 0; y < r; ++y)
        for (int32_t x = 0; x < c; ++x) {
            if (x >= 2 && y >= 2 && x < c - 2 && y < r - 2) continue;
            if (x < 1 || y < 1 || x >= c - 1 || y >= r - 1) continue;
            const bool lowX = x < 2, lowY = y < 2, highX = x >= c - 2, highY = y >= r - 2;
            if ((lowX || highX) && (lowY || highY)) ++gCorner;
            else if ((x + y) & 1) ++gFour;
            else ++gEight;
            if ((x == 2 || x == c - 3) && (y == 1 || y == r - 2)) ++gBeside;
        }
}

// ======== the run ========

using AlongNormalsFn = void(__cdecl *)(uint32_t, uint32_t, SnowVector *, void *, void *, float);

void LogBuffers(Blob &b)
{
    for (auto &buffer : gBuffers)
        for (auto &p : buffer) b.push_back(U(p.x)), b.push_back(U(p.y)), b.push_back(U(p.z));
}

void RunAlongNormals(difftest::Context &ctx)
{
    const auto original = ctx.Original<AlongNormalsFn>(0x3f3060u);
    shape::CodePatch imageNew(0x824632u, reinterpret_cast<const void *>(&NewStub));
    shape::CodePatch ourNew(reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                            reinterpret_cast<const void *>(&NewStub));
    gThread = GetCurrentThreadId();
    gNoise.vt = gNoiseVT;
    gNoiseVT[13] = reinterpret_cast<void *>(&StandFractal3);
    gLog.reserve(1u << 16);
    gCorner = gFour = gEight = gBeside = gNoiseNaN = gNoiseBetween = 0;
    uint32_t smallGrids = 0, empty = 0, madeNaN = 0, failed = 0, thrownNoise = 0, changed = 0, nanPairs = 0;
    gNaNPoints = 0;
    static nTSSG::SnowPoint start[2][kSpan];

    for (int mode = 0; mode < 5; ++mode) {
        difftest::X87Precision precision(kModes[mode].precision);
        Rounding rounding(kModes[mode].rounding);
        char label[96];
        std::snprintf(label, sizeof label, "noise along the normals at %s", kModes[mode].name);
        for (uint32_t seed = 0; seed < 1500; ++seed) {
            const uint32_t draw = seed + uint32_t(mode) * 0x100000u;
            std::mt19937 gen(draw * 2654435761u + 0x3f3060u);
            gColumns = DrawSide(gen), gRows = DrawSide(gen);
            if (gen() % 32 == 0) gColumns = 0;
            const unsigned style = gen() % 4;
            for (int which = 0; which < 2; ++which) {
                for (auto &p : start[which]) p = {Nice(gen, 4.0f), Nice(gen, 4.0f), Nice(gen, 4.0f)};
                nTSSG::SnowPoint *s = start[which] + kPad;
                for (uint32_t y = 0; y < gRows; ++y)
                    for (uint32_t x = 0; x < gColumns; ++x) {
                        const unsigned family = style == 0   ? 0u
                                                : style == 1 ? gen() % 9
                                                : style == 2 ? (gen() % 4 ? 0u : 5u + gen() % 3)
                                                             : (gen() % 2 ? 0u : 8u);
                        s[y * gColumns + x] = DrawPoint(gen, family, x, y, s + y * gColumns + x);
                    }
            }
            bool pairs = false;
            if (gen() % 4 == 0 && gColumns >= 4 && gRows >= 4) { // two neighbours with different NaN payloads
                nTSSG::SnowPoint *s = start[0] + kPad;
                const uint32_t x = 1 + gen() % (gColumns - 2), y = gen() % 2 ? 1 : gRows - 2;
                const unsigned c = gen() % 3, c2 = gen() % 2 ? c : (c + 1 + gen() % 2) % 3;
                (&s[y * gColumns + x].x)[c] = Fl(0x7f800001u | (gen() & 0x803fffffu));
                (&s[y * gColumns + x + 1].x)[c2] = Fl(0xffc00000u | (gen() & 0x3fffffu));
                pairs = true;
            }
            if (gen() % 3 == 0 && gColumns >= 4 && gRows >= 4) { // two NaNs in turn round a ring vertex
                nTSSG::SnowPoint *s = start[0] + kPad;
                uint32_t x = 1 + gen() % (gColumns - 2), y = gen() % 2 ? 1 : gRows - 2;
                if (gen() % 2) y = 1 + gen() % (gRows - 2), x = gen() % 2 ? 1 : gColumns - 2;
                const bool eight = ((x + y) & 1) == 0;
                const int n = eight ? 8 : 4, i = int(gen() % unsigned(n));
                static constexpr int kTurn[8][2] = {{0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}};
                const int a = eight ? i : 2 * i, b = eight ? (i + 1) % 8 : (2 * i + 2) % 8;
                (&s[(y + kTurn[a][1]) * gColumns + x + kTurn[a][0]].x)[gen() % 3] = Fl(0x7fc00000u | (gen() & 0x803fffffu));
                (&s[(y + kTurn[b][1]) * gColumns + x + kTurn[b][0]].x)[gen() % 3] = Fl(0x7f800001u | (gen() & 0x803fffffu));
                pairs = true;
            }
            const float scale = gen() % 4 ? 0.45f : gen() % 2 ? Nice(gen, 1.0f) : Wide(gen, 2.0f);
            const bool change = gen() % 3 == 0;
            const uint32_t caseSeed = uint32_t(gen());
            const uint32_t throwAt = gen() % 10 == 0 ? 1 + gen() % 30 : 0;
            const uint32_t failAt = gen() % 6 == 0 ? 1 + gen() % 30 : 0;
            Blob outcome[2];
            for (int run = 0; run < 2; ++run) {
                std::memcpy(gBuffers, start, sizeof gBuffers);
                gVector.first = Start(0), gVector.last = gVector.end = Start(0) + gColumns * gRows;
                gChange = change, gSeed = caseSeed, gThrowAt = throwAt, gFailAt = failAt;
                gNoiseCalls = gChanges = gNews = 0;
                gLog.clear();
                const bool first = run == 0 && mode == 0;
                const uint32_t nanBefore = gNoiseNaN, betweenBefore = gNoiseBetween;
                ctx.Mark(run ? "ours" : "original");
                unsigned thrown = 0;
                difftest::AllocationCounter heap;
                gArmed = true;
                try {
                    if (!run) original(gColumns, gRows, &gVector, gMesh, &gNoise, scale);
                    else
                        nTSSG::SnowNoiseAlongNormals(gColumns, gRows, reinterpret_cast<nTSSG::SnowPoints *>(&gVector),
                                                     reinterpret_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(gMesh),
                                                     reinterpret_cast<nGZNumerics::cIPerlinNoise *>(&gNoise), scale);
                } catch (int) {
                    thrown = 1;
                } catch (const std::bad_alloc &) {
                    thrown = 2;
                }
                gArmed = false;
                heap.Stop();
                if (!first) gNoiseNaN = nanBefore, gNoiseBetween = betweenBefore;
                if (first) {
                    smallGrids += gColumns < 4 || gRows < 4, empty += gColumns * gRows == 0;
                    failed += thrown == 2, thrownNoise += thrown == 1, changed += change, nanPairs += pairs;
                    if (!change && !thrown) {
                        CountClasses();
                        for (int i = 0; i < kSpan; ++i)
                            for (int k = 0; k < 3; ++k) {
                                const float before = (&start[0][i].x)[k], after = (&gBuffers[0][i].x)[k];
                                madeNaN += !std::isnan(before) && std::isnan(after);
                            }
                    }
                }
                Blob b = gLog;
                b.push_back(0xeeee), b.push_back(thrown), b.push_back(uint32_t(heap.Blocks()));
                b.push_back(uint32_t(heap.Allocations())), b.push_back(uint32_t(heap.Bytes())), b.push_back(gNews);
                b.push_back(gNoiseCalls), b.push_back(gChanges);
                b.push_back(gVector.first == Start(0) ? 0u : gVector.first == Start(1) ? 1u : 2u);
                b.push_back(uint32_t(gVector.last - gVector.first)), b.push_back(uint32_t(gVector.end - gVector.first));
                LogBuffers(b);
                outcome[run] = std::move(b);
            }
            if (!svcfx::Same(ctx, outcome[0], outcome[1], label, seed)) return;
        }
    }
    const struct {
        const char *what;
        uint32_t hits;
    } paths[] = {
        {"corner vertices", gCorner}, {"four-neighbour vertices", gFour}, {"eight-neighbour vertices", gEight},
        {"vertices beside a corner", gBeside}, {"grids under 4 a side", smallGrids}, {"empty grids", empty},
        {"NaN noise answers", gNoiseNaN}, {"noise answers between floats", gNoiseBetween},
        {"NaNs made from non-NaN points", madeNaN}, {"allocation failures", failed}, {"noise throws", thrownNoise},
        {"changing cases", changed}, {"neighbour NaN pairs", nanPairs},
        {"points with NaN components", gNaNPoints},
    };
    for (const auto &p : paths)
        if (p.hits < 40) ctx.Fail("path: %s hit %u times (under 40)", p.what, p.hits);
}

} // namespace
} // namespace snowlayer

DIFF_TEST(SnowNoiseAlongNormals, 0x3f3060)
{
    snowlayer::RunAlongNormals(ctx);
}
