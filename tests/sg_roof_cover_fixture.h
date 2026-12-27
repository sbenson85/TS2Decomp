#pragma once
// The shared fakes for the roof cover tests (scenegraph row LT3d, tests/sg_roof_cover.cpp; for the gable lanes after it):
// the world database the framework service hands out (sgroof's kService / kWorld: slot 36 GetRoofs, slot 88 GetMinLevel,
// slot 95 GetWallHeight), its roof manager (kRoofs, the nTSWorld::cIWorldRoof face: slots 25 GetRoof, 26 / 27 the
// level's roof ids, 30 RoofHeightAt, 32 RoofContainsPoint, 35 RoofEdgeAt, 42 GetRoofGranularity; slots 1 / 2 count) and
// a list of roof objects (tRoofObject blocks of 0x38 bytes, ids kIdBase + i, GetRoof(id) the block (id - kIdBase) % 8).
//
// fakes: cIWorldDB, cIWorldRoof, tRoofObject, cIGZFrameworkService
//
// Every roof manager slot logs its own event (slot number | evRoofSlot) and its arguments as words: floats as bits, the
// id list's three words (the vector the caller hands in), the point record's three words. The answers are hashes of the
// arguments and the case's salt, drawn from the case's pools, so both sides see the same answers for the same calls. The id
// list is an allocator-service block (svcfx::gAllocated: whether it was freed is compared); it has room for four ids past
// its end, and `gGrowList` moves the list's end over them at the n-th GetRoof (a caller that reads the end again would
// visit them). `gMovePoint` rewrites the caller's point (gPoint) in the id list slots and in slot 32 (a caller that reads
// it again later sees other values).
#include "sg_base_roof_fixture.h"

#include "app/AppServices2.h"
#include "simantics/ServiceRefVector.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>

namespace sgcover {

using sgroof::Bits;
using sgroof::kRoofs;
using sgroof::kService;
using sgroof::kWorld;
using sgroof::Mix;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;

constexpr uint32_t evRoofSlot = 0x1600, evWallHeight = 0x165f, evGrow = 0x1660;
constexpr unsigned kRecords = 8;
constexpr uint32_t kIdBase = 0x700;
constexpr unsigned kMaxIds = 24;

alignas(16) inline uint8_t gRecords[kRecords][0x38];

// ---- the case's world ----
inline uint32_t gSalt = 0;
inline uint32_t gIds[kMaxIds];
inline unsigned gIdCount = 0;      // the list slots 26 / 27 hand out (0: the vector left empty, no block)
inline float gHeights[8];          // slot 30's answers, by hash
inline unsigned gHeightCount = 1;
inline float gGranularity = 0.5f;  // slot 42
inline float gWallHeight = 0.0f;   // world slot 95
inline int32_t gMinLevel = 0;      // world slot 88
inline unsigned gEdgeEvery = 2;    // slot 35 says true once in this many (by hash; 1: always)
inline unsigned gMissEvery = 0;    // slot 32 says false once in this many (0: never)
inline unsigned gGrowAt = ~0u;     // the GetRoof call after which the list's end moves over the spare ids
inline unsigned gGetRoofs = 0;
inline bool gMovePoint = false;
inline unsigned gTouchEvery = 0;   // slots 30 / 35 nudge the asked roof's block once in this many (by hash; 0: never)
inline bool gRetype = false;       // slot 30 rewrites the asked roof's type word (+0x20) every other call (by hash)
inline float *gPoint = nullptr;    // the caller's point (the test's array)
inline ServiceBlockVector *gList = nullptr;

inline uint32_t Hash(uint32_t a, uint32_t b, uint32_t c = 0, uint32_t d = 0, uint32_t e = 0)
{
    return Mix(Mix(Mix(Mix(Mix(gSalt, a), b), c), d), e);
}
inline float Fl(uint32_t b)
{
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}
inline void PutWord(uint8_t *at, uint32_t offset, uint32_t w) { std::memcpy(at + offset, &w, 4); }

inline void MovePoint(uint32_t h)
{
    if (!gMovePoint || !gPoint) return;
    gPoint[h & 1] = float(int32_t(h >> 8 & 0xff) - 128) * 0.25f;
}

// Moves a corner word (+8 / +0xc / +0x14 / +0x18) or the offset (+0x28) of the roof block for `id` one ulp up or down, when
// gTouchEvery says so: a caller that reads the block before a slot call where the original reads it after sees the old word.
inline void Touch(uint32_t id, uint32_t h)
{
    if (!gTouchEvery || h % gTouchEvery) return;
    static const uint32_t kOffsets[5] = {8, 0xc, 0x14, 0x18, 0x28};
    uint8_t *r = gRecords[(id - kIdBase) % kRecords] + kOffsets[(h >> 9) % 5];
    uint32_t w;
    std::memcpy(&w, r, 4);
    w += h >> 13 & 1 ? 1u : 0xffffffffu;
    std::memcpy(r, &w, 4);
}

// Rewrites the type word of the roof block for `id` (gRetype, from slot 30): the kinds the cover tests treat apart (the
// skipped 19-21, the diagonal and the 10 / 11 / 13 kinds, plain ones), so a caller that reads the type before the call where
// the original reads it after takes another path.
inline void Retype(uint32_t id, uint32_t h)
{
    if (!gRetype || h & 1) return;
    static const uint32_t kKinds[8] = {19, 20, 21, 10, 11, 13, 1, 4};
    PutWord(gRecords[(id - kIdBase) % kRecords], 0x20, kKinds[(h >> 1) % 8]);
}

// ---- the roof manager's slots (thiscall; the callee pops) ----
inline void *__fastcall GetRoof(Obj *, void *, uint32_t id)
{
    Ev(evRoofSlot | 25), Ev(id);
    if (gGetRoofs++ == gGrowAt && gList && gList->mLast) {
        Ev(evGrow);
        gList->mLast = gList->mEnd;
    }
    return gRecords[(id - kIdBase) % kRecords];
}
inline void ListIds(unsigned slot, ServiceBlockVector *v, uint32_t levelIndex, uint32_t flag)
{
    Ev(evRoofSlot | slot), Ev(levelIndex), Ev(flag);
    Ev(svcfx::P(v->mFirst)), Ev(svcfx::P(v->mLast)), Ev(svcfx::P(v->mEnd)); // the caller's empty vector
    MovePoint(Hash(slot, levelIndex));
    gList = v;
    if (!gIdCount) return;
    auto *ids = static_cast<uint32_t *>(as2::AllocateViaAllocatorService((gIdCount + 4) * 4, 0));
    {
        difftest::NotCounted quiet;
        svcfx::gAllocated.push_back(ids);
    }
    for (unsigned i = 0; i < gIdCount; ++i) ids[i] = gIds[i];
    for (unsigned i = 0; i < 4; ++i) ids[gIdCount + i] = kIdBase + (Hash(0x5e, i) % kRecords);
    v->mFirst = ids;
    v->mLast = ids + gIdCount;
    v->mEnd = ids + gIdCount + 4;
}
inline void __fastcall IdsOnLevel(Obj *, void *, ServiceBlockVector *v, uint32_t levelIndex, uint32_t flag)
{
    ListIds(26, v, levelIndex, flag);
}
inline void __fastcall IdsNearLevel(Obj *, void *, ServiceBlockVector *v, uint32_t levelIndex, uint32_t flag)
{
    ListIds(27, v, levelIndex, flag);
}
inline float __fastcall RoofHeightAt(Obj *, void *, uint32_t id, float x, float y, uint32_t level, uint32_t one)
{
    Ev(evRoofSlot | 30), Ev(id), Ev(Bits(x)), Ev(Bits(y)), Ev(level), Ev(one);
    const uint32_t h = Hash(id, Bits(x), Bits(y), level);
    Touch(id, Mix(h, 30));
    Retype(id, Mix(h, 0x20));
    return gHeights[h % gHeightCount];
}
inline uint32_t __fastcall RoofContainsPoint(Obj *, void *, uint32_t id, const float *point)
{
    Ev(evRoofSlot | 32), Ev(id);
    uint32_t w[3];
    std::memcpy(w, point, sizeof w);
    Ev(w[0]), Ev(w[1]), Ev(w[2]);
    const uint32_t h = Hash(32, id, w[0], w[1]);
    MovePoint(h >> 3);
    return (h & 0xffffff00u) | uint32_t(!(gMissEvery && h % gMissEvery == 0)); // only al is the answer
}
inline uint32_t __fastcall RoofEdgeAt(Obj *, void *, uint32_t id, float x, float y)
{
    Ev(evRoofSlot | 35), Ev(id), Ev(Bits(x)), Ev(Bits(y));
    const uint32_t h = Hash(35, id, Bits(x), Bits(y));
    Touch(id, Mix(h, 35));
    return (h & 0xffffff00u) | uint32_t(h % gEdgeEvery == 0); // only al is the answer
}
inline float __fastcall Granularity(Obj *, void *)
{
    Ev(evRoofSlot | 42);
    return gGranularity;
}
inline float __fastcall WallHeight(Obj *, void *)
{
    Ev(evWallHeight);
    return gWallHeight;
}

// Resets the fakes for one side (svcfx::ResetAll; the service, the world database and its roof manager set). The case's
// world (the records, the pools, the list) is the test's.
inline void BeginSide()
{
    svcfx::ResetAll();
    F(kService).Set(5, "ddp", 0u, &sgroof::ServiceQuery);
    F(kWorld).Set(36, "", &F(kRoofs));
    F(kWorld).Set(88, "", uint32_t(gMinLevel));
    F(kWorld).Set(95, "");
    F(kWorld).table[95] = reinterpret_cast<void *>(&WallHeight);
    Obj &r = F(kRoofs);
    for (unsigned s : {25u, 26u, 27u, 30u, 32u, 35u, 42u}) r.Set(s, "");
    r.table[25] = reinterpret_cast<void *>(&GetRoof);
    r.table[26] = reinterpret_cast<void *>(&IdsOnLevel);
    r.table[27] = reinterpret_cast<void *>(&IdsNearLevel);
    r.table[30] = reinterpret_cast<void *>(&RoofHeightAt);
    r.table[32] = reinterpret_cast<void *>(&RoofContainsPoint);
    r.table[35] = reinterpret_cast<void *>(&RoofEdgeAt);
    r.table[42] = reinterpret_cast<void *>(&Granularity);
    gGetRoofs = 0;
    gList = nullptr;
}

// ---- the draws ----
inline float Ulps(float f, int32_t n) { return Fl(Bits(f) + uint32_t(n)); }
inline float QuietNaN(std::mt19937 &gen) { return Fl((uint32_t(gen()) & 0x803fffffu) | 0x7fc00000u); }

// Corners and points: a half-unit grid (so sides meet and points fall on them), ulp neighbours, -0, wide values, NaNs, infinities.
inline float DrawCoord(std::mt19937 &gen)
{
    switch (gen() % 16) {
    case 0: return QuietNaN(gen);
    case 1: return gen() % 2 ? INFINITY : -INFINITY;
    case 2: return -0.0f;
    case 3: return Ulps(float(int32_t(gen() % 9)) * 0.5f, int32_t(gen() % 65) - 32);
    case 4: return float(int32_t(gen() % 2001) - 1000) * 0.001f;
    default: return float(int32_t(gen() % 9)) * 0.5f;
    }
}
// Roof offsets (+0x28): around 1 by up to 33 ulps either side (the near test's edge), 0 / -0 and the smallest denormals,
// NaN, other values.
inline float DrawOffset(std::mt19937 &gen)
{
    static const int32_t kUlps[] = {0, 0, 31, 32, -32, -33, 1, -1};
    switch (gen() % 10) {
    case 0: return QuietNaN(gen);
    case 1: return gen() % 2 ? 0.0f : -0.0f;
    case 2: return Fl((gen() % 2 ? 0x80000000u : 0u) | (1 + gen() % 40));
    case 3: return float(int32_t(gen() % 7) - 3) * 0.5f;
    default: return Ulps(1.0f, kUlps[gen() % 8]);
    }
}
inline float DrawGranularity(std::mt19937 &gen)
{
    static const int32_t kUlps[] = {0, 0, 0, 31, -32, 32, -33, 5};
    switch (gen() % 10) {
    case 0: return QuietNaN(gen);
    case 1: return gen() % 2 ? -0.5f : 0.0f;
    case 2: return gen() % 2 ? 1.0f : 0.25f;
    default: return Ulps(0.5f, kUlps[gen() % 8]);
    }
}
// Slot 30's answers: around a base by the margins the tests use (0.01, 0.05, the offsets), with NaNs and infinities.
inline void DrawHeights(std::mt19937 &gen)
{
    static const float kBases[] = {0.0f, 1.0f, 2.5f, -3.0f, 1000.0f};
    const float base = kBases[gen() % 5];
    static const float kSteps[] = {0.0f, 0.01f, 0.02f, 0.05f, 0.06f, -0.04f, 1.0f, 1.01f, 2.0f, 2.02f, -1.0f, 0.5f};
    gHeightCount = 2 + gen() % 6;
    for (unsigned i = 0; i < gHeightCount; ++i) {
        switch (gen() % 14) {
        case 0: gHeights[i] = QuietNaN(gen); break;
        case 1: gHeights[i] = gen() % 2 ? INFINITY : -INFINITY; break;
        case 2: gHeights[i] = -0.0f; break;
        case 3: gHeights[i] = Ulps(base + kSteps[gen() % 12], int32_t(gen() % 5) - 2); break;
        default: gHeights[i] = base + kSteps[gen() % 12]; break;
        }
    }
}
inline int32_t DrawKind(std::mt19937 &gen)
{
    static const int32_t kKinds[] = {1, 3, 4, 10, 11, 13, 15, 1, 3, 4, 10, 11, 13, 2, 6, 12, 14, 19, 20, 21, 5};
    switch (gen() % 8) {
    case 0: return int32_t(gen() % 26) - 1; // 7-9, 16-18, 22, -1, 23, 24
    case 1: return gen() % 2 ? int32_t(gen()) : 0x10003;
    default: return kKinds[gen() % 21];
    }
}
inline int32_t DrawLevel(std::mt19937 &gen, int32_t level)
{
    switch (gen() % 8) {
    case 0: return level - 1;
    case 1: return level + 1;
    case 2: return int32_t(gen());
    default: return level;
    }
}

// One roof object block: corners, level, kind, the flag bytes (+0x24..+0x27), the offset; the id word +4 and the rest noise.
inline void DrawRecord(std::mt19937 &gen, unsigned i, int32_t level)
{
    uint8_t *r = gRecords[i];
    for (uint32_t off = 0; off < 0x38; off += 4) PutWord(r, off, uint32_t(gen()));
    PutWord(r, 0, 0);
    PutWord(r, 4, kIdBase + i);
    for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u}) sgroof::PutFloat(r, off, DrawCoord(gen));
    PutWord(r, 0x10, uint32_t(DrawLevel(gen, level)));
    PutWord(r, 0x20, uint32_t(DrawKind(gen)));
    for (int f = 0; f < 4; ++f) r[0x24 + f] = gen() % 4 ? uint8_t(gen() % 2) : uint8_t(gen() % 3);
    sgroof::PutFloat(r, 0x28, DrawOffset(gen));
}

// A case's world: records (the own one's corners now and then shared with another's), the list (the own id among
// others, repeats, ids that map to the same block as the own one), the pools.
inline void DrawWorld(std::mt19937 &gen, uint32_t roofId, int32_t level)
{
    gSalt = uint32_t(gen());
    for (unsigned i = 0; i < kRecords; ++i) DrawRecord(gen, i, level);
    if (gen() % 3 == 0) { // footprints sharing sides: the own block's corners copied into others, some nudged
        const uint8_t *own = gRecords[(roofId - kIdBase) % kRecords];
        for (unsigned i = 0; i < kRecords; ++i) {
            if (gen() % 2) continue;
            for (uint32_t off : {8u, 0xcu, 0x14u, 0x18u}) {
                if (gen() % 3 == 0) continue;
                float f;
                std::memcpy(&f, own + off, 4);
                sgroof::PutFloat(gRecords[i], off, gen() % 4 ? f : Ulps(f, int32_t(gen() % 67) - 33));
            }
        }
    }
    if (gen() % 2) { // the own block's offset shared, or nearly, by others
        float f;
        std::memcpy(&f, gRecords[(roofId - kIdBase) % kRecords] + 0x28, 4);
        for (unsigned i = 0; i < kRecords; ++i)
            if (gen() % 2) sgroof::PutFloat(gRecords[i], 0x28, gen() % 3 ? f : Ulps(f, int32_t(gen() % 67) - 33));
    }
    gIdCount = gen() % 8 == 0 ? 0 : 1 + gen() % 12;
    for (unsigned i = 0; i < gIdCount; ++i) {
        switch (gen() % 6) {
        case 0: gIds[i] = roofId; break;
        case 1: gIds[i] = roofId + kRecords; break; // another id, the same block
        default: gIds[i] = kIdBase + gen() % kRecords; break;
        }
    }
    DrawHeights(gen);
    if (gen() % 8 == 0) { // slot 30's answers and the own offset quiet NaNs of different payloads together
        const float offset = QuietNaN(gen);
        sgroof::PutFloat(gRecords[(roofId - kIdBase) % kRecords], 0x28, offset);
        for (unsigned i = 0; i < gHeightCount; ++i)
            if (gen() % 4) gHeights[i] = Fl(Bits(QuietNaN(gen)) ^ (Bits(offset) & 0x3fffffu) ^ (1u << (i % 22)));
    }
    gGranularity = DrawGranularity(gen);
    static const float kWalls[] = {0.0f, 0.5f, 0.25f, -0.5f, 3.0f, -0.0f, 1e-30f, 0.125f};
    gWallHeight = gen() % 10 == 0 ? QuietNaN(gen) : kWalls[gen() % 8];
    gMinLevel = gen() % 4 ? 0 : gen() % 2 ? -1 : int32_t(gen());
    gEdgeEvery = 1 + gen() % 4;
    gMissEvery = gen() % 3 ? 0 : 1 + gen() % 4;
    gGrowAt = gen() % 4 == 0 ? gen() % 6 : ~0u;
    gMovePoint = gen() % 4 == 0;
}

// The roof records' bytes (what the code might have written), the fakes' counts and the list block's freeing.
inline void CaptureWorld(Blob &b)
{
    b.push_back(0xeeee);
    for (const auto &r : gRecords)
        for (uint32_t off = 0; off < 0x38; off += 4) {
            uint32_t w;
            std::memcpy(&w, r + off, 4);
            b.push_back(w);
        }
    b.push_back(uint32_t(F(kWorld).refs)), b.push_back(uint32_t(F(kRoofs).refs)), b.push_back(uint32_t(F(kService).refs));
    svcfx::CaptureAllocated(b);
}

} // namespace sgcover
