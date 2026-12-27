#pragma once
// The roof types' shared test fixture (lane 261116a, row LT3c): tests/world_roof_types.cpp (cBaseRoofType) and
// tests/world_gable_roof_types.cpp (the gable types). Both sides run on 0x50-byte objects with the same bytes: at +0 a copy
// of a roof type's image vtable (gTypeVTable, filled by each test, some slots logging fakes), at +8 a roof object whose
// vtable's slots 0 / 1 (the vertex counts) are logging fakes. Every fake logs (slot, receiver offset from its object, args).
#include "difftest.h"
#include "vt_pairs.h"
#include "world/cBaseRoofType.h"

#include <cmath>
#include <cstring>
#include <random>
#include <vector>

namespace {

using nTSWorld::cBaseRoofType;
using nTSWorld::tRoofObject;

// Our compiler's deleting destructor, out of our table's slot 3 (the one the pair stands for).
void *OurDeletingDestructor(uint32_t gameTable, void *object, uint32_t flags)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    return reinterpret_cast<Fn>(vtpair::OurTable(gameTable)[3])(object, flags);
}

uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

float FromBits(uint32_t u)
{
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

// NaNs as bit patterns (quiet and signalling, either sign, random payloads), infinities, zeros, denormals.
float SpecialFloat(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return FromBits(0x7fc00000u | (rng() & 0x803fffffu));
    case 1: return FromBits(0x7f800001u | (rng() & 0x803ffffeu));
    case 2: return FromBits((rng() & 0x80000000u) | 0x7f800000u);
    case 3: return FromBits(rng() & 0x80000000u);
    case 4: return FromBits((rng() & 0x80000000u) | (rng() & 0x007fffffu));
    default: return FromBits(rng());
    }
}

float RandomCoordinate(std::mt19937 &rng)
{
    switch (rng() % 10) {
    case 0: return static_cast<float>(rng() % 64) * 0.5f;
    case 1: return -static_cast<float>(rng() % 64) * 0.25f;
    case 2: return SpecialFloat(rng);
    default: return static_cast<float>(static_cast<int32_t>(rng() % 20000) - 10000) / 97.0f;
    }
}

float RandomHeight(std::mt19937 &rng)
{
    return rng() % 4 == 0 ? SpecialFloat(rng) : static_cast<float>(static_cast<int32_t>(rng() % 4000) - 2000) / 37.0f;
}

// ---- the call log and the fakes both files use ----

struct Call {
    int slot;
    int32_t self; // offset from its object's start
    uint32_t a, b, c, d;
    bool operator==(const Call &o) const
    {
        return slot == o.slot && self == o.self && a == o.a && b == o.b && c == o.c && d == o.d;
    }
};
constexpr int kMaxCalls = 16;
Call gCalls[kMaxCalls];
int gCallCount = 0;
const uint8_t *gBase = nullptr; // the object the call's receiver offsets are taken from

void Log(int slot, const void *self, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0)
{
    // Receivers inside the object as offsets, others (the framework, the database) as themselves.
    const uint8_t *p = static_cast<const uint8_t *>(self);
    const int32_t at = p >= gBase && p < gBase + 0x50 ? static_cast<int32_t>(p - gBase) : static_cast<int32_t>(reinterpret_cast<uintptr_t>(p));
    if (gCallCount < kMaxCalls) gCalls[gCallCount] = {slot, at, a, b, c, d};
    ++gCallCount;
}

float gVertexHeights[4];  // slot 20's answers, in call order (cycled)
int gVertexCalls = 0;
int32_t gCounts[2] = {};  // the roof object's slots 0 and 1

float __fastcall FakeVertexHeight(void *self, void *, uint32_t i, uint32_t j)
{
    Log(20, self, i, j);
    return gVertexHeights[gVertexCalls++ & 3];
}

int32_t __fastcall FakeXCount(const void *self, void *) { Log(100, self); return gCounts[0]; }
int32_t __fastcall FakeYCount(const void *self, void *) { Log(101, self); return gCounts[1]; }

void *gTypeVTable[21]; // the objects' vtable: a copy of a roof type's, some slots fakes
void *gFaceVTable[2] = {reinterpret_cast<void *>(&FakeXCount), reinterpret_cast<void *>(&FakeYCount)};

// One side's object: 0x50 bytes, the vtable and the roof object's vtable set, the rest the same random bytes on both
// sides (the heights vector's words included, unless the test builds one there).
struct alignas(16) Object {
    uint8_t raw[0x50];
    cBaseRoofType *Ours() { return reinterpret_cast<cBaseRoofType *>(raw); }
    template <class T> T *As() { return reinterpret_cast<T *>(raw); }
    tRoofObject &Roof() { return *reinterpret_cast<tRoofObject *>(raw + 8); }
    std::vector<float> &Heights() { return *reinterpret_cast<std::vector<float> *>(raw + 0x40); }
    float &Elevation() { return *reinterpret_cast<float *>(raw + 0x4c); }
};

void RandomObject(std::mt19937 &rng, Object &o)
{
    for (uint8_t &b : o.raw) b = static_cast<uint8_t>(rng());
    *reinterpret_cast<void **>(o.raw) = gTypeVTable;
    tRoofObject &roof = o.Roof();
    *reinterpret_cast<void ***>(&roof) = gFaceVTable;
    roof.mX0 = RandomCoordinate(rng);
    roof.mX1 = rng() % 6 == 0 ? roof.mX0 : RandomCoordinate(rng);
    roof.mY0 = RandomCoordinate(rng);
    roof.mY1 = rng() % 6 == 0 ? roof.mY0 : RandomCoordinate(rng);
    static const int32_t kTypes[] = {1, 0x12, 2, 0, 3, 0x11, 0x13};
    roof.mType = rng() % 8 == 0 ? static_cast<int32_t>(rng()) : kTypes[rng() % 7];
    uint8_t *flags[] = {&roof.mHasEaves, &roof.mRidgeAlongX, &roof.mNoEavesX, &roof.mNoEavesY};
    for (uint8_t *flag : flags) *flag = rng() % 3 == 0 ? static_cast<uint8_t>(rng()) : static_cast<uint8_t>(rng() % 2);
    roof.mEavesX = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(rng() % 8) * 0.25f;
    roof.mEavesY = rng() % 4 == 0 ? RandomCoordinate(rng) : static_cast<float>(rng() % 8) * 0.25f;
    const float pitch = rng() % 3 == 0 ? RandomHeight(rng) : static_cast<float>(rng() % 9) * 0.125f;
    std::memcpy(&roof.mPitch, &pitch, 4);
}

// A coordinate around one of a roof's extents (lo, hi): exactly on them, a margin inside, a float either side, inside,
// or anywhere.
float Around(std::mt19937 &rng, float lo, float hi, float margin)
{
    float v;
    switch (rng() % 9) {
    case 0: v = lo; break;
    case 1: v = hi; break;
    case 2: v = lo + margin; break;
    case 3: v = hi - margin; break;
    case 4: v = lo + static_cast<float>(rng() % 64) * 0.25f; break;
    case 5: v = RandomCoordinate(rng); break;
    default: v = lo + (hi - lo) * static_cast<float>(rng() % 1001) / 1000.0f; break;
    }
    if (rng() % 4 == 0) v = std::nextafter(v, rng() % 2 ? INFINITY : -INFINITY);
    return v;
}

float RandomMargin(std::mt19937 &rng)
{
    static const float kMargins[] = {0.0f, 0.0f, 0.0f, 0.25f, 0.5f, -0.5f, 0.1f};
    return rng() % 12 == 0 ? RandomCoordinate(rng) : kMargins[rng() % 7];
}

// Runs fn on one side's object, the log reset and taken from that object.
struct Run {
    Call calls[kMaxCalls];
    int count;
};

template <typename Fn> Run Logged(Object &o, Fn fn)
{
    gCallCount = 0;
    gVertexCalls = 0;
    gBase = o.raw;
    fn();
    Run r;
    r.count = gCallCount;
    std::memcpy(r.calls, gCalls, sizeof gCalls);
    return r;
}

bool SameRuns(const Run &a, const Run &b)
{
    if (a.count != b.count) return false;
    for (int i = 0; i < a.count && i < kMaxCalls; ++i)
        if (!(a.calls[i] == b.calls[i])) return false;
    return true;
}

void CheckCounts(difftest::Context &ctx, const char *name, const int *counts, int n)
{
    for (int i = 0; i < n; ++i)
        if (counts[i] == 0) ctx.Fail("%s: path %d never taken", name, i);
}

} // namespace
