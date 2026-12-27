// The counted cVector<N> range world shared by the range-walking tests (moved from tests/ts_nhood_terrain_mesh.cpp by
// lane 261112o for tests/sg_lot_skirt.cpp): a range {cursor, begin, end} of vector iterator fakes (tCursor, tBegin, tEnd,
// and two clone fakes) and a vector the test fills first. The iterators keep a place and a list tag: IsEqual (slot 4)
// compares both and answers with junk upper bytes; Get (slot 5) writes the element's N words through the hidden out;
// Next (slot 6) moves and logs the vector's size so far; Clone (slot 3, uncounted) hands the fake chosen for that
// iterator (value[2]) at its place. EndCopy compares the event log, the range's three words, the vector and every fake.
#pragma once

#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "sg/cGeometryIterators.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace geomrange_test {

using namespace svcfx;
using lotimpdisp_test::Take;

enum : unsigned { tCursor, tBegin, tEnd, tCloneA, tCloneB };

struct CopyWorld {
    unsigned words;          // the element's size in words (3 or 2)
    uint32_t start;          // the cursor's place
    uint32_t cursorList;     // the cursor's list tag (begin's and the end's are 0)
    uint32_t length;         // the end's place
    unsigned beginClone;     // what begin's Clone hands
    uint32_t highBits;       // IsEqual's upper bytes
    uint32_t elements[12][3];
    uint32_t initialSize, initialCapacity;
    uint32_t initial[4][3];
};
inline CopyWorld gCw;

inline uint32_t CopyEqual(Obj *self, uint32_t *a) // slot 4 (other)
{
    const auto *other = reinterpret_cast<const Obj *>(uintptr_t(a[0]));
    return (self->value[0] == other->value[0] && self->value[1] == other->value[1] ? 1u : 0u) | gCw.highBits;
}
inline uint32_t CopyGet(Obj *self, uint32_t *a) // slot 5 (hidden out): N words
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gCw.elements[(self->value[0] + self->value[1]) % 12],
                gCw.words * 4);
    Ev(0xc0e7), Ev(Norm(a[0]));
    return a[0];
}
// The vector under copy ({first, last, end}): Next logs its size in bytes, so a push after the step shows.
inline const uint32_t *gCopyVector = nullptr;
inline uint32_t CopyNext(Obj *self, uint32_t *) // slot 6
{
    if (gCopyVector) Ev(0xc0e8), Ev(gCopyVector[1] - gCopyVector[0]);
    return ++self->value[0], 0;
}
inline uint32_t CopyClone(Obj *self, uint32_t *) // slot 3: uncounted
{
    Obj &c = F(self->value[2]);
    if (&c != self) c.value[0] = self->value[0], c.value[1] = self->value[1];
    return P(&c);
}

inline void SetCopyIterator(unsigned f, uint32_t place, uint32_t list, unsigned clone)
{
    Obj &it = F(f);
    it.Set(3, 0, 0u, &CopyClone);
    it.Set(4, "p", 0u, &CopyEqual);
    it.Set(5, "x", 0u, &CopyGet);
    it.Set(6, 0, 0u, &CopyNext);
    it.value[0] = place, it.value[1] = list, it.value[2] = clone;
    it.Values("ddd");
}

inline CopyWorld DrawCopy(std::mt19937 &gen, unsigned words)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    static const uint32_t kHigh[] = {0, 0x100, 0xffffff00u, 0x5a5a5a00u};
    static const uint32_t kSpecial[] = {0x7fc00000u, 0xff800000u, 0x80000000u, 0x7f800000u, 0xffffffffu, 0x00000001u};
    CopyWorld w{};
    w.words = words;
    w.start = draw(3) ? 0 : draw(4);
    w.cursorList = draw(6) ? 0 : 1;
    w.length = draw(10);
    static const unsigned kClones[] = {tCloneA, tCloneB, tBegin, tCursor};
    w.beginClone = draw(5) ? kClones[draw(2)] : kClones[2 + draw(2)];
    w.highBits = kHigh[draw(4)];
    for (auto &e : w.elements)
        for (uint32_t &x : e) x = draw(5) ? uint32_t(gen()) : kSpecial[draw(6)];
    w.initialSize = draw(5);
    w.initialCapacity = w.initialSize + (draw(2) ? 0 : draw(5));
    for (auto &e : w.initial)
        for (uint32_t &x : e) x = uint32_t(gen());
    return w;
}

inline void BeginCopy(const CopyWorld &w)
{
    ResetAll();
    gEv.reserve(1 << 12);
    gCw = w;
    SetCopyIterator(tCursor, w.start, w.cursorList, tCloneA);
    SetCopyIterator(tBegin, 0, 0, w.beginClone);
    SetCopyIterator(tEnd, w.length, 0, tCloneB);
    SetCopyIterator(tCloneA, 0, 0, tCloneA);
    SetCopyIterator(tCloneB, 0, 0, tCloneB);
    // The range's words are the fixture's: begin and end held by the caller (counts 1), the cursor too.
    for (unsigned f : {tCursor, tBegin, tEnd}) F(f).refs = 1;
}

template <int N> Blob EndCopy(const uint32_t *range, const std::vector<nGZSceneGraph::cGeometryVector<N>> &v)
{
    Blob b = Take(0);
    for (unsigned k = 0; k < 3; ++k) b.push_back(Norm(range[k]));
    b.push_back(uint32_t(v.size())), b.push_back(uint32_t(v.capacity()));
    for (const auto &e : v)
        for (int k = 0; k < N; ++k) {
            uint32_t x;
            std::memcpy(&x, &e.v[k], 4);
            b.push_back(x);
        }
    CaptureFakes(b);
    return b;
}

} // namespace geomrange_test
