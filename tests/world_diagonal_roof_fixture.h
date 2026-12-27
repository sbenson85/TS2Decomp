#pragma once
// The diagonal roofs' differential-test fixture (lane 261116h, row LT3h; tests/world_diagonal_roof.cpp). Both sides run
// on 0xd8-byte objects with the same bytes: a copy of the diagonal gable's vtable 0xe03e30 whose slots 14 (the ridge
// height) and 20 (a vertex's height) are logging fakes, and at +8 a roof object whose vtable's slots 0 / 1 (the vertex
// counts) are logging fakes. The float helpers (Bits, SpecialFloat, RandomCoordinate, RandomHeight) come from
// tests/world_roof_fixture.h; everything here is in namespace diagroof.
#include "world_roof_fixture.h"

#include "world/cBaseDiagonalRoof.h"

namespace diagroof {

using nTSWorld::cBaseDiagonalRoof;
using nTSWorld::tRoofObject;

// ---- the call log: receivers inside the object as offsets, others as themselves ----

struct Call {
    int slot;
    int32_t self;
    uint32_t a, b, c;
    bool operator==(const Call &o) const { return slot == o.slot && self == o.self && a == o.a && b == o.b && c == o.c; }
};
constexpr int kMaxCalls = 16;
inline Call gCalls[kMaxCalls];
inline int gCallCount = 0;
inline const uint8_t *gBase = nullptr;

inline void Log(int slot, const void *self, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0)
{
    const uint8_t *p = static_cast<const uint8_t *>(self);
    const int32_t at = p >= gBase && p < gBase + 0xd8 ? static_cast<int32_t>(p - gBase)
                                                       : static_cast<int32_t>(reinterpret_cast<uintptr_t>(p));
    if (gCallCount < kMaxCalls) gCalls[gCallCount] = {slot, at, a, b, c};
    ++gCallCount;
}

inline float gVertexHeights[4]; // slot 20's answers, in call order (cycled)
inline int gVertexCalls = 0;
inline float gRidge = 0;          // slot 14's answer
inline int32_t gCounts[2] = {};   // the roof object's slots 0 and 1

inline float __fastcall FakeVertexHeight(void *self, void *, uint32_t i, uint32_t j)
{
    Log(20, self, i, j);
    return gVertexHeights[gVertexCalls++ & 3];
}
inline float __fastcall FakeRidge(void *self, void *)
{
    Log(14, self);
    return gRidge;
}
inline int32_t __fastcall FakeXCount(const void *self, void *) { Log(100, self); return gCounts[0]; }
inline int32_t __fastcall FakeYCount(const void *self, void *) { Log(101, self); return gCounts[1]; }

inline void *gTypeVTable[23];
inline void *gFaceVTable[2] = {reinterpret_cast<void *>(&FakeXCount), reinterpret_cast<void *>(&FakeYCount)};

// The world database and the framework that hands it out (the service cell 0x10c9378, slot 5).
inline void *gDBVTable[64] = {};
inline void *gDB = gDBVTable;
inline void *gFrameworkVTable[8] = {};
inline void *gFramework = gFrameworkVTable;
inline float gElevation = 0;

inline bool __fastcall FrameworkGetService(void *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    Log(205, self, cls, iid);
    *out = &gDB;
    return true;
}
inline uint32_t __fastcall DBRelease(void *self, void *) { Log(302, self); return 1; }
inline float __fastcall DBElevation(void *self, void *, const uint32_t *tile)
{
    // The tile's first three words (GetElevation, 0xd0de50, reads no more; the original leaves the fourth, the segments
    // byte and its padding, uninitialised, so it is not compared).
    Log(362, self, tile[0], tile[1], tile[2]);
    return gElevation;
}

inline void InitFakes(difftest::Context &ctx)
{
    std::memcpy(gTypeVTable, ctx.image.At(nTSWorld::cDiagonalGableRoofType::kVTable), sizeof gTypeVTable);
    gTypeVTable[14] = reinterpret_cast<void *>(&FakeRidge);
    gTypeVTable[20] = reinterpret_cast<void *>(&FakeVertexHeight);
    gFrameworkVTable[5] = reinterpret_cast<void *>(&FrameworkGetService);
    gDBVTable[2] = reinterpret_cast<void *>(&DBRelease);
    gDBVTable[62] = reinterpret_cast<void *>(&DBElevation);
}

// ---- the objects ----

struct alignas(8) Object {
    uint8_t raw[0xd8];
    cBaseDiagonalRoof *Ours() { return reinterpret_cast<cBaseDiagonalRoof *>(raw); }
    template <class T> T *As() { return reinterpret_cast<T *>(raw); }
    tRoofObject &Roof() { return *reinterpret_cast<tRoofObject *>(raw + 8); }
    std::vector<float> &Heights() { return *reinterpret_cast<std::vector<float> *>(raw + 0x40); }
    float &Elevation() { return *reinterpret_cast<float *>(raw + 0x4c); }
    float *Corners() { return reinterpret_cast<float *>(raw + 0x50); }
    float *Quad(int k) { return reinterpret_cast<float *>(raw + 0x70 + 0x20 * k); } // 0 inner, 1 roof, 2 outer
};

// A length along a diagonal: half cells mostly, sometimes any float or a special.
inline float RandomLength(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return RandomCoordinate(rng);
    case 1: return 0.0f;
    case 2: return static_cast<float>(rng() % 200) / 13.0f;
    default: return static_cast<float>(1 + rng() % 12) * 0.5f;
    }
}

// A diamond (x, y pairs): corner 1 anywhere, corner 2 m along (1, 1), corner 0 n along (-1, 1), corner 3 both; some
// corners replaced by any float now and then.
inline void RandomDiamond(std::mt19937 &rng, float *c)
{
    const float x1 = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(static_cast<int32_t>(rng() % 120) - 20) * 0.5f;
    const float y1 = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(static_cast<int32_t>(rng() % 120) - 20) * 0.5f;
    const float m = RandomLength(rng), n = RandomLength(rng);
    c[0] = x1 - n;
    c[1] = y1 + n;
    c[2] = x1;
    c[3] = y1;
    c[4] = x1 + m;
    c[5] = y1 + m;
    c[6] = x1 + m - n;
    c[7] = y1 + m + n;
    if (rng() % 10 == 0) c[rng() % 8] = RandomCoordinate(rng);
}

// A quad around the corners: pushed out by `by` (x for corners 0 and 2, y for 1 and 3), some entries any float.
inline void QuadAround(std::mt19937 &rng, const float *c, float *q, float by)
{
    q[0] = c[0] - by;
    q[1] = c[1];
    q[2] = c[2];
    q[3] = c[3] - by;
    q[4] = c[4] + by;
    q[5] = c[5];
    q[6] = c[6];
    q[7] = c[7] + by;
    if (rng() % 12 == 0) q[rng() % 8] = RandomCoordinate(rng);
}

inline void RandomObject(std::mt19937 &rng, Object &o)
{
    for (uint8_t &b : o.raw) b = static_cast<uint8_t>(rng());
    *reinterpret_cast<void **>(o.raw) = gTypeVTable;
    tRoofObject &roof = o.Roof();
    *reinterpret_cast<void ***>(&roof) = gFaceVTable;
    roof.mX0 = RandomCoordinate(rng);
    roof.mY0 = RandomCoordinate(rng);
    roof.mX1 = RandomCoordinate(rng);
    roof.mY1 = RandomCoordinate(rng);
    static const int32_t kTypes[] = {0x14, 0x13, 0x15, 0x16, 0x17, 0, 1};
    roof.mType = rng() % 8 == 0 ? static_cast<int32_t>(rng()) : kTypes[rng() % 7];
    uint8_t *flags[] = {&roof.mHasEaves, &roof.mRidgeAlongX, &roof.mNoEavesX, &roof.mNoEavesY};
    for (uint8_t *flag : flags) *flag = rng() % 3 == 0 ? static_cast<uint8_t>(rng()) : static_cast<uint8_t>(rng() % 2);
    roof.mEavesX = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(rng() % 8) * 0.25f;
    roof.mEavesY = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(rng() % 8) * 0.25f;
    const float pitch = rng() % 3 == 0 ? RandomHeight(rng) : static_cast<float>(rng() % 9) * 0.125f;
    std::memcpy(&roof.mPitch, &pitch, 4);
    float *c = o.Corners();
    RandomDiamond(rng, c);
    QuadAround(rng, c, o.Quad(0), 0.01f + roof.mEavesX);
    QuadAround(rng, c, o.Quad(1), 0.01f);
    QuadAround(rng, c, o.Quad(2), 0.01f + roof.mEavesX * 2);
    if (rng() % 6 == 0) std::memcpy(o.Quad(rng() % 3), c, 32); // a quad exactly on the corners
}

// A point near a quad: a corner, an edge's point (its ends, middle, anywhere along), the centre, a float either side of
// those, any coordinate, or a special.
inline void PointNear(std::mt19937 &rng, const float *q, float &x, float &y)
{
    const int k = static_cast<int>(rng() % 4), next = (k + 1) & 3;
    switch (rng() % 8) {
    case 0: x = q[2 * k]; y = q[2 * k + 1]; break;
    case 1:
    case 2: {
        static const float kAlong[] = {0.5f, 0.25f, 0.75f, 0.125f};
        const float t = rng() % 2 ? kAlong[rng() % 4] : static_cast<float>(rng() % 1001) / 1000.0f;
        x = q[2 * k] + (q[2 * next] - q[2 * k]) * t;
        y = q[2 * k + 1] + (q[2 * next + 1] - q[2 * k + 1]) * t;
        break;
    }
    case 3: x = (q[0] + q[4]) * 0.5f; y = (q[1] + q[5]) * 0.5f; break;
    case 4: x = RandomCoordinate(rng); y = RandomCoordinate(rng); break;
    case 5: x = SpecialFloat(rng); y = rng() % 2 ? SpecialFloat(rng) : q[1]; break;
    default: {
        const float s = static_cast<float>(rng() % 1001) / 1000.0f, t = static_cast<float>(rng() % 1001) / 1000.0f;
        x = q[0] + (q[4] - q[0]) * s + (q[6] - q[2]) * (t - 0.5f);
        y = q[1] + (q[5] - q[1]) * s + (q[7] - q[3]) * (t - 0.5f);
        break;
    }
    }
    if (rng() % 4 == 0) x = std::nextafter(x, rng() % 2 ? INFINITY : -INFINITY);
    if (rng() % 4 == 0) y = std::nextafter(y, rng() % 2 ? INFINITY : -INFINITY);
}

// A point on the diagonal grid from corner 1: s along (1, 1), t along (-1, 1) (u = s, v = t), quarter cells mostly.
inline void PointOnGrid(std::mt19937 &rng, const float *c, float &x, float &y)
{
    auto pick = [&]() -> float {
        switch (rng() % 6) {
        case 0: return static_cast<float>(static_cast<int32_t>(rng() % 60) - 4) * 0.25f;
        case 1: return static_cast<float>(static_cast<int32_t>(rng() % 60) - 4) * 0.125f;
        case 2: return RandomCoordinate(rng);
        default: return static_cast<float>(static_cast<int32_t>(rng() % 4000) - 200) / 331.0f;
        }
    };
    const float s = pick(), t = pick();
    x = c[2] + s - t;
    y = c[3] + s + t;
    if (rng() % 5 == 0) x = std::nextafter(x, rng() % 2 ? INFINITY : -INFINITY);
    if (rng() % 5 == 0) y = std::nextafter(y, rng() % 2 ? INFINITY : -INFINITY);
}

// Slots 9 / 10's margins: none (and -0), half a cell and floats either side of it within the closeness window and past
// it, others (no test), any float.
inline float RandomMargin(std::mt19937 &rng)
{
    switch (rng() % 10) {
    case 0:
    case 1:
    case 2: return 0.0f;
    case 3: return -0.0f;
    case 4: return 0.5f;
    case 5: return FromBits(0x3f000000u + static_cast<uint32_t>(static_cast<int32_t>(rng() % 81) - 40));
    case 6: return FromBits(static_cast<uint32_t>(rng() % 40) | (rng() % 2 ? 0x80000000u : 0)); // zero's window
    case 7: return 0.25f;
    case 8: return -0.5f;
    default: return RandomCoordinate(rng);
    }
}

// ---- runs ----

struct Run {
    Call calls[kMaxCalls];
    int count;
};

template <typename Fn> Run Logged(const void *base, Fn fn)
{
    gCallCount = 0;
    gVertexCalls = 0;
    gBase = static_cast<const uint8_t *>(base);
    fn();
    Run r;
    r.count = gCallCount;
    std::memcpy(r.calls, gCalls, sizeof gCalls);
    return r;
}

inline bool SameRuns(const Run &a, const Run &b)
{
    if (a.count != b.count) return false;
    for (int i = 0; i < a.count && i < kMaxCalls; ++i)
        if (!(a.calls[i] == b.calls[i])) return false;
    return true;
}

// Every path at least 40 times.
inline void CheckCounts(difftest::Context &ctx, const char *name, const int *counts, int n)
{
    for (int i = 0; i < n; ++i)
        if (counts[i] < 40) ctx.Fail("%s: path %d taken %d times (fewer than 40)", name, i, counts[i]);
}

} // namespace diagroof
