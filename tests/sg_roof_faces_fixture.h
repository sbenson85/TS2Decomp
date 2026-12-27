#pragma once
// The fakes and draws for the roof face tests of 0x3f14f0's cluster (lane 261116i, scenegraph row LT3e2,
// tests/sg_roof_faces.cpp), on top of the roof cover fakes (tests/sg_roof_cover_fixture.h: the world database, its roof
// manager's slots 25 / 26 / 27 / 30 / 32 / 35 / 42, the roof blocks and the id list).
//
// fakes: cIWorldRoof (slots 33 / 34 added here)
//
// Slots 33 and 34 log their own event (slot number | evRoofSlot) and their arguments (floats as bits) and answer a side
// mask byte drawn by hash from kMasks once in gSideEvery calls (zero otherwise), with the upper bytes of eax noise.
//
// The corner records (nTSSG::RoofVertexRecord: a std::set and a std::map) are built by the tests with our containers on
// both sides; the image's operator new / sized delete (0x824632 / 0x824624) are patched to ours for the tests' length
// (HeapStandIns), so nodes the original inserts or erases come from and go back to the same heap as ours. Captured as
// contents in order (flags, the extra halfword, the ids, each entry's key, bit word and both side bytes; the entry's pad
// halfword, which 0x3f14f0 leaves as its stack had it, is not compared).
#include "code_patch.h"
#include "sg_roof_cover_fixture.h"

#include "sg/RoofFaces.h"

#include <cstddef>
#include <cstdint>
#include <random>

namespace sgfacesfx {

using namespace sgcover;
using nTSSG::RoofEdgeRecord;
using nTSSG::RoofNeighbourEdge;
using nTSSG::RoofVertexRecord;

// ---- the image's heap calls, ours for the test ----
inline void *__cdecl ImageNew(size_t n) { return ::operator new(n); }
inline void __cdecl ImageDelete(void *p, size_t n) { ::operator delete(p, n); }
struct HeapStandIns {
    shape::CodePatch news{0x824632u, reinterpret_cast<const void *>(&ImageNew)};
    shape::CodePatch deletes{0x824624u, reinterpret_cast<const void *>(&ImageDelete)};
};

// ---- slots 33 / 34 ----
inline unsigned gSideEvery = 2; // a non-zero mask once in this many calls (by hash; 1: always)
inline bool gSideVary = false;  // the call count in the hash: a repeated call (an id listed twice) may answer otherwise
inline uint32_t gSideCalls = 0;
inline uint32_t SideMask(unsigned slot, uint32_t id, float x, float y, int32_t level)
{
    Ev(evRoofSlot | slot), Ev(id), Ev(Bits(x)), Ev(Bits(y)), Ev(uint32_t(level));
    static const uint8_t kMasks[] = {1, 2, 4, 8, 3, 5, 0xa, 0xc, 0xf, 0x10, 0x80, 0xff, 6, 9};
    const uint32_t vary = gSideVary ? ++gSideCalls * 0x10001u : 0u;
    const uint32_t h = Hash(slot, id, Bits(x), Bits(y), uint32_t(level) ^ vary);
    const uint8_t mask = h % gSideEvery == 0 ? kMasks[(h >> 8) % (sizeof kMasks)] : 0;
    return (h & 0xffffff00u) | mask; // only al is the answer
}
inline uint32_t __fastcall Slot33(Obj *, void *, uint32_t id, float x, float y, int32_t level)
{
    return SideMask(33, id, x, y, level);
}
inline uint32_t __fastcall Slot34(Obj *, void *, uint32_t id, float x, float y, int32_t level)
{
    return SideMask(34, id, x, y, level);
}

// sgcover::BeginSide plus slots 33 / 34 (every test of the cluster on the roof manager calls this one).
inline void BeginFacesSide()
{
    sgcover::BeginSide();
    Obj &r = F(kRoofs);
    r.Set(33, "");
    r.Set(34, "");
    r.table[33] = reinterpret_cast<void *>(&Slot33);
    r.table[34] = reinterpret_cast<void *>(&Slot34);
}

// ---- the draws ----
// The sides a caller passes: 0x3f0240's answers (0 and the four sides), now and then any byte.
inline uint8_t DrawSide(std::mt19937 &gen)
{
    static const uint8_t kSides[] = {0, 1, 2, 4, 8, 1, 2, 4, 8};
    return gen() % 6 ? kSides[gen() % 9] : uint8_t(gen());
}
inline uint8_t DrawMask(std::mt19937 &gen)
{
    static const uint8_t kMasks[] = {0, 0, 0, 1, 2, 4, 8, 3, 0xc, 0xff};
    return gen() % 8 ? kMasks[gen() % 10] : uint8_t(gen());
}

// The ids a case's records and set draw from: the own one first, then four others (two of them the same block's ids as
// the own one's or each other's in the cover fakes).
struct IdPool {
    uint32_t ids[5];
};
inline IdPool DrawPool(std::mt19937 &gen, uint32_t own)
{
    IdPool p;
    p.ids[0] = own;
    for (int i = 1; i < 5; ++i) p.ids[i] = gen() % 4 ? kIdBase + gen() % kRecords : own + kRecords * (1 + gen() % 2);
    return p;
}

// Three corner records: `shared` makes every corner marked and lists the chosen ids (a subset of the pool's others) on
// all three; otherwise flags, ids and entries are drawn freely. Entries carry bit words 0..7 and drawn side bytes.
inline void DrawRecords(std::mt19937 &gen, RoofVertexRecord *r, const IdPool &pool, bool shared)
{
    bool common[5] = {};
    if (shared)
        for (int k = 1; k < 5; ++k) common[k] = gen() % 3 != 0;
    for (int i = 0; i < 3; ++i) {
        RoofVertexRecord &v = r[i];
        v.flags = gen() % 8 ? uint32_t(gen() % 8) : uint32_t(gen());
        if (shared && gen() % 8) v.flags |= 4;
        v.extra = uint16_t(gen());
        for (int k = 0; k < 5; ++k) {
            const bool listed = k == 0 ? gen() % 4 != 0 : common[k] || gen() % 2 == 0;
            if (listed) v.ids.insert(pool.ids[k]);
            if (gen() % 3 == 0 && !(listed && gen() % 2)) continue; // an entry for most listed ids, some others
            RoofNeighbourEdge e{};
            e.bits = std::bitset<3>(gen() % 8);
            e.hipSides = DrawMask(gen);
            e.ridgeSides = DrawMask(gen);
            v.edges[pool.ids[k]] = e;
        }
    }
}

inline void CaptureRecords(Blob &b, const RoofVertexRecord *r)
{
    for (int i = 0; i < 3; ++i) {
        const RoofVertexRecord &v = r[i];
        b.push_back(0xa000u | uint32_t(i));
        b.push_back(v.flags), b.push_back(v.extra);
        b.push_back(uint32_t(v.ids.size()));
        for (const uint32_t id : v.ids) b.push_back(id);
        b.push_back(uint32_t(v.edges.size()));
        for (const auto &[key, e] : v.edges) {
            b.push_back(key), b.push_back(uint32_t(e.bits.to_ulong()));
            b.push_back(e.hipSides), b.push_back(e.ridgeSides);
        }
    }
}

inline void CaptureEdges(Blob &b, const RoofEdgeRecord *edges)
{
    b.push_back(0xedd0);
    for (int i = 0; i < 3; ++i) b.push_back(edges[i].flags), b.push_back(edges[i].half), b.push_back(edges[i].rest);
}

inline void DrawEdges(std::mt19937 &gen, RoofEdgeRecord *edges)
{
    for (int i = 0; i < 3; ++i) {
        edges[i].flags = uint32_t(gen());
        edges[i].half = uint16_t(gen());
        edges[i].rest = uint16_t(gen());
    }
}

// A triangle's corners: drawn coordinates, roof block corners, now and then two corners the same point.
inline void DrawTriangle(std::mt19937 &gen, float (&p)[3][2])
{
    for (auto &c : p) {
        if (gen() % 3 == 0) {
            const uint8_t *r = gRecords[gen() % kRecords];
            static const uint32_t kOff[] = {8, 0xc, 0x14, 0x18};
            std::memcpy(&c[0], r + kOff[gen() % 4], 4);
            std::memcpy(&c[1], r + kOff[gen() % 4], 4);
        } else {
            c[0] = DrawCoord(gen);
            c[1] = DrawCoord(gen);
        }
    }
    if (gen() % 6 == 0) {
        const unsigned i = gen() % 3, j = (i + 1 + gen() % 2) % 3;
        p[j][0] = p[i][0];
        p[j][1] = p[i][1];
    }
}

// The world for a case (sgcover::DrawWorld), then slot 30 now and then answering one height for every call (so every
// listed roof meets every corner) or heights 28..67 ulps from the first, and slots 33 / 34's rate.
inline void DrawFacesWorld(std::mt19937 &gen, uint32_t own, int32_t level)
{
    DrawWorld(gen, own, level);
    if (gen() % 3 == 0) gHeightCount = 1;
    else if (gen() % 3 == 0) // heights around the same-height window's edge (32 ulps, either way) from the first
        for (unsigned i = 1; i < gHeightCount; ++i)
            gHeights[i] = Ulps(gHeights[0], (gen() % 2 ? 1 : -1) * int32_t(28 + gen() % 40));
    gSideEvery = 1 + gen() % 4;
    gSideVary = gen() % 2 == 0;
    gSideCalls = 0;
    if (gIdCount == 0 && gen() % 2) { // fewer empty lists than the cover tests draw
        gIdCount = 1 + gen() % 6;
        for (unsigned i = 0; i < gIdCount; ++i) gIds[i] = gen() % 3 ? kIdBase + gen() % kRecords : own;
    }
    if (gIdCount > 1 && gen() % 4 == 0) gIds[gIdCount - 1] = gIds[gen() % (gIdCount - 1)]; // an id listed twice
}

} // namespace sgfacesfx
