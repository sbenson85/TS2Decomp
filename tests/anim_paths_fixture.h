#pragma once
// Shared fixture of the AnimPaths difftests (lane 261119c, row AN-4a): tests/anim_paths_waypoint.cpp (cWayPoint),
// tests/anim_paths_data.cpp (cPathData and its Linear and Cubic kinds) and tests/anim_paths_path.cpp (cPath).
//   - built on tests/anim_events_fixture.h and tests/anim_blend_fixture.h (read only): their fakes, allocators,
//     records, float draws and floating-point modes;
//   - the object under test is a heap block (registered, so its pointers compare by offset; a sized delete of it is
//     recorded and freed by the recorder) or a pool element in gArea; its words are drawn and noted as laid: a word
//     still as laid compares raw unless it was laid as a pointer, a changed one as a record;
//   - the bodies are called directly with `this` the subobject they expect (the image's vtordisp thunks are not under
//     test); the slots they call are the fakes' or the fixture's stubs, which log their receiver as a record;
//   - item fakes (interfaces) carry a vbptr at +4 (their `id` word): one vbtable per fake, word 1 -4, so AddRef and
//     Release through the interface's own vbtable land on the fake itself;
//   - the pools of cWayPoint (0x10656f0) and cPathDataCubic (0x1065ed0) are saved and restored around a test.
#include "anim_blend_fixture.h"
#include "sg/cPath.h"
#include "sg/cPathData.h"
#include "sg/cWayPoint.h"
#include "vtable_faces.h"

#include <bit>

// ---- the cPathData family's tables (lane 261123a, real C++ inheritance) ----
// Our compiler's vtables and vbtables for cPathData, cPathDataLinear and cPathDataCubic, each recorded as the image's
// table of the same face (tests/vtable_faces.h): an object our constructor or destructor stamped compares with one the
// image's stamped, and a table at the wrong face does not.
#define PTFX_DATA_TABLES(X)                                                                                            \
    X(PdVt, "??_7cPathData@nGZSceneDBAnim@@6B@", 0xe67e0c)                                                              \
    X(PdUnknownVt, "??_7cPathData@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe67e14)                                          \
    X(PdFaceVt, "??_7cPathData@nGZSceneDBAnim@@6BcIPathData@1@@", 0xe67e24)                                             \
    X(PdVbt, "??_8cPathData@nGZSceneDBAnim@@7B01@@", 0xe67e48)                                                           \
    X(PdFaceVbt, "??_8cPathData@nGZSceneDBAnim@@7BcIPathData@1@@", 0xe67e54)                                            \
    X(PdlVt, "??_7cPathDataLinear@nGZSceneDBAnim@@6B@", 0xe64958)                                                       \
    X(PdlUnknownVt, "??_7cPathDataLinear@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64960)                                   \
    X(PdlFaceVt, "??_7cPathDataLinear@nGZSceneDBAnim@@6BcIPathData@1@@", 0xe64970)                                      \
    X(PdlVbt, "??_8cPathDataLinear@nGZSceneDBAnim@@7BcPathData@1@@", 0xe64994)                                          \
    X(PdlFaceVbt, "??_8cPathDataLinear@nGZSceneDBAnim@@7BcIPathData@1@@", 0xe649a4)                                     \
    X(PdlLinearVbt, "??_8cPathDataLinear@nGZSceneDBAnim@@7BcIPathDataLinear@1@@", 0xe649ac)                             \
    X(PdcVt, "??_7cPathDataCubic@nGZSceneDBAnim@@6BcPathData@1@@", 0xe64a00)                                                      \
    X(PdcUnknownVt, "??_7cPathDataCubic@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64a08)                                    \
    X(PdcFaceVt, "??_7cPathDataCubic@nGZSceneDBAnim@@6BcIPathData@1@@", 0xe64a18)                                       \
    X(PdcCubicVt, "??_7cPathDataCubic@nGZSceneDBAnim@@6BcIPathDataCubic@1@@", 0xe64a40)                                 \
    X(PdcVbt, "??_8cPathDataCubic@nGZSceneDBAnim@@7BcPathData@1@@", 0xe64a48)                                           \
    X(PdcFaceVbt, "??_8cPathDataCubic@nGZSceneDBAnim@@7BcIPathData@1@@", 0xe64a58)                                      \
    X(PdcCubicVbt, "??_8cPathDataCubic@nGZSceneDBAnim@@7BcIPathDataCubic@1@@", 0xe64a60)
VTFACES_TABLES(PTFX_DATA_TABLES);

// ---- the path strategies' tables (lane 261123a, real C++ inheritance) ----
// Our compiler's vtables and vbtables for cPathStrategy and its three kinds, recorded as the image's (the abstract base
// has no vbtable of its own: never most-derived). The kinds' interface subobjects have no vtable (bare vbptrs), so the
// image's kind-interface tables a most-derived constructor stores first (and then overwrites) have no counterpart.
#define PTFX_STRATEGY_TABLES(X)                                                                                        \
    X(PsVt, "??_7cPathStrategy@nGZSceneDBAnim@@6B@", 0xe67dc0)                                                          \
    X(PsUnknownVt, "??_7cPathStrategy@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe67dd0)                                      \
    X(PsFaceVt, "??_7cPathStrategy@nGZSceneDBAnim@@6BcIPathStrategy@1@@", 0xe67de0)                                     \
    X(PslVt, "??_7cPathStrategyLinear@nGZSceneDBAnim@@6B@", 0xe645bc)                                                   \
    X(PslUnknownVt, "??_7cPathStrategyLinear@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe645cc)                               \
    X(PslFaceVt, "??_7cPathStrategyLinear@nGZSceneDBAnim@@6BcIPathStrategy@1@@", 0xe645dc)                              \
    X(PslVbt, "??_8cPathStrategyLinear@nGZSceneDBAnim@@7BcPathStrategy@1@@", 0xe64600)                                  \
    X(PslFaceVbt, "??_8cPathStrategyLinear@nGZSceneDBAnim@@7BcIPathStrategy@1@@", 0xe64610)                             \
    X(PslKindVbt, "??_8cPathStrategyLinear@nGZSceneDBAnim@@7BcIPathStrategyLinear@1@@", 0xe64618)                       \
    X(PsiVt, "??_7cPathStrategyInPlace@nGZSceneDBAnim@@6B@", 0xe6476c)                                                  \
    X(PsiUnknownVt, "??_7cPathStrategyInPlace@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe6477c)                              \
    X(PsiFaceVt, "??_7cPathStrategyInPlace@nGZSceneDBAnim@@6BcIPathStrategy@1@@", 0xe6478c)                             \
    X(PsiVbt, "??_8cPathStrategyInPlace@nGZSceneDBAnim@@7BcPathStrategy@1@@", 0xe647b0)                                 \
    X(PsiFaceVbt, "??_8cPathStrategyInPlace@nGZSceneDBAnim@@7BcIPathStrategy@1@@", 0xe647c0)                            \
    X(PsiKindVbt, "??_8cPathStrategyInPlace@nGZSceneDBAnim@@7BcIPathStrategyInPlace@1@@", 0xe647c8)                     \
    X(PscVt, "??_7cPathStrategyCubic@nGZSceneDBAnim@@6B@", 0xe646ac)                                                    \
    X(PscUnknownVt, "??_7cPathStrategyCubic@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe646bc)                                \
    X(PscFaceVt, "??_7cPathStrategyCubic@nGZSceneDBAnim@@6BcIPathStrategy@1@@", 0xe646cc)                               \
    X(PscVbt, "??_8cPathStrategyCubic@nGZSceneDBAnim@@7BcPathStrategy@1@@", 0xe646f0)                                   \
    X(PscFaceVbt, "??_8cPathStrategyCubic@nGZSceneDBAnim@@7BcIPathStrategy@1@@", 0xe64700)                              \
    X(PscKindVbt, "??_8cPathStrategyCubic@nGZSceneDBAnim@@7BcIPathStrategyCubic@1@@", 0xe64708)
VTFACES_TABLES(PTFX_STRATEGY_TABLES);

// ---- cWayPoint's tables (lane 261123k, real C++ inheritance) ----
#define PTFX_WAYPOINT_TABLES(X)                                                                                        \
    X(WpVt, "??_7cWayPoint@nGZSceneDBAnim@@6B@", 0xe644dc)                                                              \
    X(WpUnknownVt, "??_7cWayPoint@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe644e4)                                          \
    X(WpFaceVt, "??_7cWayPoint@nGZSceneDBAnim@@6BcIWayPoint@1@@", 0xe644f4)                                             \
    X(WpVbt, "??_8cWayPoint@nGZSceneDBAnim@@7B01@@", 0xe64534)                                                           \
    X(WpFaceVbt, "??_8cWayPoint@nGZSceneDBAnim@@7BcIWayPoint@1@@", 0xe64540)
VTFACES_TABLES(PTFX_WAYPOINT_TABLES);

// ---- cPath's tables (lane 261210f, real C++ inheritance) ----
#define PTFX_PATH_TABLES(X)                                                                                            \
    X(PVt, "??_7cPath@nGZSceneDBAnim@@6B@", 0xe64854)                                                                   \
    X(PUnknownVt, "??_7cPath@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe6485c)                                               \
    X(PFaceVt, "??_7cPath@nGZSceneDBAnim@@6BcIPath@1@@", 0xe6486c)                                                      \
    X(PVbt, "??_8cPath@nGZSceneDBAnim@@7B01@@", 0xe648d0)                                                               \
    X(PFaceVbt, "??_8cPath@nGZSceneDBAnim@@7BcIPath@1@@", 0xe648dc)
VTFACES_TABLES(PTFX_PATH_TABLES);

namespace ptfx {

// A word that is one of our cPathData family's tables as the image's (else the word).
inline uint32_t PathDataVtWord(uint32_t w) { return VTFACES_MAP(PTFX_DATA_TABLES, w, w); }
// Likewise for cWayPoint's tables, then the cPathData family's.
inline uint32_t WayPointVtWord(uint32_t w) { return VTFACES_MAP(PTFX_WAYPOINT_TABLES, w, PathDataVtWord(w)); }
// Likewise for the path strategies' tables, then cWayPoint's and the cPathData family's.
inline uint32_t StrategyVtWord(uint32_t w) { return VTFACES_MAP(PTFX_STRATEGY_TABLES, w, WayPointVtWord(w)); }
// Likewise for cPath's tables, then the others above.
inline uint32_t PathVtWord(uint32_t w) { return VTFACES_MAP(PTFX_PATH_TABLES, w, StrategyVtWord(w)); }

using namespace evfx;
using blfx::DrawBits;
using blfx::EdgeBits;
using blfx::FpMode;
using blfx::FullBits;
using blfx::Hi;
using blfx::IsNaN;
using blfx::kModes;
using blfx::Lo;
using blfx::PlainBits;
using blfx::Rounding;
using blfx::Sign;

constexpr uint32_t kWayPointPool = 0x10656f0, kCubicPool = 0x1065ed0;
enum : uint32_t { evStub = 0xc5 };

struct PathScope : Scope {
    uint32_t pools[8];
    PathScope()
    {
        for (uint32_t i = 0; i < 4; ++i)
            pools[i] = *GameAddress<uint32_t>(kWayPointPool + 4 * i), pools[4 + i] = *GameAddress<uint32_t>(kCubicPool + 4 * i);
    }
    ~PathScope()
    {
        for (uint32_t i = 0; i < 4; ++i)
            *GameAddress<uint32_t>(kWayPointPool + 4 * i) = pools[i], *GameAddress<uint32_t>(kCubicPool + 4 * i) = pools[4 + i];
    }
};
inline void SetPathPool(uint32_t base, uint32_t element, uint32_t block, const void *blocks, const void *freeList)
{
    *GameAddress<uint32_t>(base) = element;
    *GameAddress<uint32_t>(base + 4) = block;
    *GameAddress<uint32_t>(base + 8) = P(blocks);
    *GameAddress<uint32_t>(base + 12) = P(freeList);
}
inline void DumpPathPool(Blob &b, uint32_t base)
{
    // The element and block sizes are data. The block list and the free list are pointers the body stores (or null):
    // strict, never the registry of drawn words (a heap block that equals a drawn word would log raw on one side only).
    for (uint32_t i = 0; i < 16; i += 4) {
        const uint32_t w = *GameAddress<uint32_t>(base + i);
        b.push_back(i < 8 ? w : svcfx::Norm(w));
    }
}

// gArea filled with drawn words (blfx's filler: a word still as filled compares raw).
using blfx::AreaWord;
using blfx::DumpArea;
using blfx::FillArea;
// DumpArea with our cPathData family's and cWayPoint's tables recorded as the image's (lane 261123a: a cubic object
// built in the area; lane 261123k: a waypoint).
inline void DumpAreaTables(Blob &b, uint32_t from, uint32_t to)
{
    for (uint32_t i = from; i < to; i += 4) {
        const uint32_t w = Word(gArea + i), mapped = WayPointVtWord(w);
        b.push_back(mapped != w ? Rec(mapped) : AreaWord(i));
    }
}

// ---- the object under test ----
constexpr uint32_t kMaxObject = 0xa0;
inline uint8_t *gObject = nullptr;
inline uint32_t gObjectBytes = 0;
inline uint32_t gLaid[kMaxObject / 4];
inline bool gLaidPointer[kMaxObject / 4];

inline void Note(const uint8_t *p, uint32_t bytes, bool pointer = false)
{
    for (uint32_t i = 0; i < bytes; i += 4) {
        const uint8_t *const w = p + i;
        if (w < gObject || w + 4 > gObject + gObjectBytes) continue;
        gLaid[(w - gObject) / 4] = Word(w), gLaidPointer[(w - gObject) / 4] = pointer;
    }
}
inline void Lay(uint8_t *at, uint32_t value, bool pointer = false)
{
    Put(at, pointer ? value : normwords::Drawn(value)); // a value laid as data is registered wherever it goes (copied, stored)
    Note(at, 4, pointer);
}
inline void LayP(uint8_t *at, const void *p) { Lay(at, P(p), true); }
// The object at `at` (bytes drawn) or, with null, a new heap block (`bytes`, registered alike on both sides).
inline uint8_t *PlaceObject(std::mt19937 &fill, uint32_t bytes, uint8_t *at = nullptr)
{
    if (!at) Building([&] { at = static_cast<uint8_t *>(NewStub(bytes)); });
    gObject = at, gObjectBytes = bytes;
    for (uint32_t i = 0; i < bytes; i += 4) Lay(at + i, fill());
    return at;
}
inline void DumpObject(Blob &b)
{
    for (uint32_t i = 0; i < gObjectBytes; i += 4) {
        const uint32_t w = PathVtWord(Word(gObject + i));
        b.push_back(w == gLaid[i / 4] && !gLaidPointer[i / 4] ? w : Rec(w));
    }
}

// A vbtable gVbt[t]: the image's `vbtable` words 0 to `words` - 1, each from word 1 shifted by `shift` * 4 (drawn
// when `moved`: -4..4 words, mostly 0).
inline const int32_t *ShiftedVbt(unsigned t, uint32_t vbtable, unsigned words, std::mt19937 &rng, bool moved)
{
    const int32_t *const real = GameAddress<int32_t>(vbtable);
    for (unsigned i = 0; i < 4; ++i) gVbt[t][i] = i < words ? real[i] : 0;
    if (moved)
        for (unsigned i = 1; i < words; ++i)
            if (rng() % 2) gVbt[t][i] += 4 * (int32_t(rng() % 9) - 4);
    return gVbt[t];
}

// ---- vectors (begin, end, capacity words) ----
// A vector at `at`: `count` elements of `size` bytes (element words from `word(i, j)`, pointers when `pointers`), room
// for `room` more (filler); null words when both are 0 (or, one in three, an empty block). Capacities stay below
// 4 KB (the STL's big-block alignment is not laid).
template <class F>
void LayVector(uint8_t *at, std::mt19937 &fill, unsigned count, unsigned room, uint32_t size, bool pointers, F &&word)
{
    if (count + room == 0 && fill() % 3) {
        Lay(at, 0), Lay(at + 4, 0), Lay(at + 8, 0);
        return;
    }
    if (count + room == 0) room = 1;
    uint8_t *block = nullptr;
    Building([&] { block = static_cast<uint8_t *>(NewStub((count + room) * size)); });
    for (unsigned i = 0; i < count + room; ++i)
        for (uint32_t j = 0; j < size; j += 4) Put(block + i * size + j, i < count ? word(i, j / 4) : Drawn(fill()));
    LayP(at, block), LayP(at + 4, block + count * size), LayP(at + 8, block + (count + room) * size);
}
// A vector's three words (as records) and its elements (raw, or as records when `pointers`).
inline void DumpVector(Blob &b, const uint8_t *at, bool pointers)
{
    const uint32_t first = Word(at), last = Word(at + 4), end = Word(at + 8);
    b.push_back(Rec(first)), b.push_back(Rec(last)), b.push_back(Rec(end));
    if (first && last >= first && last - first < 0x2000 && Rec(first) != first)
        for (uint32_t p = first; p < last; p += 4) b.push_back(pointers ? Rec(Word(Ptr(p))) : Word(Ptr(p)));
}

// ---- item fakes: interfaces whose own vbptr (+4) leads back to themselves ----
inline int32_t gItemVbt[kFakes][4];
// A float on the x87 stack wider than a float: the fake's words 0 and 1 (a double), the call logged first.
inline double __fastcall WideValue(Fake *self, void *)
{
    Dispatch(self, 5, nullptr, 0);
    return std::bit_cast<double>(uint64_t(self->word[1]) << 32 | self->word[0]);
}
inline void MakeItems()
{
    for (unsigned i = 0; i < kFakes; ++i) {
        gItemVbt[i][0] = 0, gItemVbt[i][1] = -4, gItemVbt[i][2] = gItemVbt[i][3] = 0;
        gFakes[i].id = P(gItemVbt[i]);
        gFakes[i].Set(0, "p");
        gFakes[i].table[5] = reinterpret_cast<void *>(&WideValue);
    }
}
inline void SetWide(Fake &f, double v)
{
    const uint64_t bits = std::bit_cast<uint64_t>(v);
    f.word[0] = uint32_t(bits), f.word[1] = uint32_t(bits >> 32);
}

// A double near the float `bits`: the float itself, or a few units of its last place apart in a double's (rounding
// to either neighbour, or a tie), keeping NaN payloads (signalling or quiet, as a double) and infinities.
inline double WideNear(std::mt19937 &rng, uint32_t bits)
{
    const double base = double(std::bit_cast<float>(bits));
    if (IsNaN(bits)) {
        const uint64_t nan = 0x7ff0000000000000ull | uint64_t(bits & 0x80000000u) << 32 | uint64_t(bits & 0x7fffffu) << 29 |
                             (rng() % 2 ? rng() % 0x1fffffffu : 0);
        return std::bit_cast<double>(nan | (nan & 0xfffffffffffffull ? 0 : 1));
    }
    if ((bits & 0x7f800000u) == 0x7f800000u) return base;
    switch (rng() % 4) {
    case 0: return base;
    case 1: return std::bit_cast<double>(std::bit_cast<uint64_t>(base) + (1ull << 28)); // a tie (half an ulp)
    default: return std::bit_cast<double>(std::bit_cast<uint64_t>(base) + int64_t(rng() % 0x3fffffffu) - 0x1fffffff);
    }
}

// ---- floats ----
// st0 as it comes back from a float slot, both halves.
inline void PushDouble(Blob &b, double v) { b.push_back(Hi(v)), b.push_back(Lo(v)); }

// ---- the pools (cWayPoint's and cPathDataCubic's: the same code at two globals) ----
// An element from the free list, or from a new block (its link and every element's link dumped).
inline void TestPoolAlloc(difftest::Context &ctx, uint32_t rva, void *(__cdecl *ours)(uint32_t), uint32_t base,
                          uint32_t elementSize, const char *what)
{
    using Fn = void *(__cdecl *)(uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(rva), ours};
    PathScope scope;
    static const char *const names[] = {"from the free list", "a new block", "one element per block",
                                        "several elements", "a block list before", "element size 4",
                                        "block size not a multiple", "the class's element size"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed + base);
        const uint32_t sizes[] = {elementSize, elementSize, 4, 8, 0x14, 0x40};
        const uint32_t element = sizes[rng() % std::size(sizes)];
        const uint32_t count = 1 + (rng() % 3 ? rng() % 4 : rng() % 40);
        const uint32_t rest = rng() % 3 ? 0 : rng() % element;
        const uint32_t block = element * count + rest;
        const unsigned freeCount = rng() % 2 ? 0 : 1 + rng() % 4;
        const bool blocks = rng() % 2;
        const uint32_t size = rng() % 2 ? elementSize : rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 5 + 1);
            FillArea(fill);
            SetPathPool(base, element, block, blocks ? gArea + 0x3f0 : nullptr,
                        MakeFreeList(fill, freeCount, element < 4 ? 4 : element > 0x40 ? 0x40 : element, 0x100));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](size); });
            b.push_back(svcfx::Norm(P(result))); // the pointers the body stores: strict (links, the old block list)
            DumpPathPool(b, base);
            if (!freeCount && gBlockCount) {
                const uint8_t *const nb = static_cast<const uint8_t *>(gBlocks[0]);
                b.push_back(svcfx::Norm(Word(nb)));
                for (uint32_t i = 0; i < block / element; ++i) b.push_back(svcfx::Norm(Word(nb + 4 + i * element)));
            }
            DumpArea(b, 0, 0x400);
            Events(b);
            EndSide(b);
        }
        paths.Hit(freeCount ? 0 : 1);
        if (!freeCount) paths.Hit(block / element == 1 ? 2 : 3);
        if (blocks && !freeCount) paths.Hit(4);
        if (element == 4 && !freeCount) paths.Hit(5);
        if (rest && !freeCount) paths.Hit(6);
        if (element == elementSize) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}

// An element (or null) back onto the free list.
inline void TestPoolFree(difftest::Context &ctx, uint32_t rva, void(__cdecl *ours)(void *), uint32_t base,
                         uint32_t elementSize, const char *what)
{
    using Fn = void(__cdecl *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(rva), ours};
    PathScope scope;
    static const char *const names[] = {"null", "onto an empty list", "onto a list"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed + base);
        const unsigned pick = rng() % 3;
        const unsigned freeCount = pick == 2 ? 1 + rng() % 4 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 3 + 2);
            FillArea(fill);
            SetPathPool(base, elementSize, 0x1000, gArea + 0x3f0, MakeFreeList(fill, freeCount, elementSize, 0x100));
            void *const element = pick ? static_cast<void *>(gArea + 0x10) : nullptr;
            Blob &b = out[side];
            Ended(b, [&] { fns[side](element); });
            DumpPathPool(b, base);
            DumpArea(b, 0, 0x400);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}

// A class id (__cdecl, no arguments).
inline void TestClassId(difftest::Context &ctx, uint32_t rva, uint32_t(__cdecl *ours)(), const char *what)
{
    const uint32_t a = ctx.Original<uint32_t(__cdecl *)()>(rva)(), b = ours();
    ++ctx.cases;
    if (a != b) ctx.Fail("%s: %#x vs %#x", what, a, b);
}

// ---- cPath (tests/anim_paths_path.cpp and anim_paths_path_find.cpp) ----
// Fakes: waypoints 0..4 (cIWayPoint faces), each counted on its own cIGZUnknown fake 5..9 (its vbptr leads there, so
// a face's slots 1 and 2 stay SetPosition and the kind); the strategy 10 (counted on 11; its slot 5 is also the item
// a waypoint's slot 12 hands out); 11 is the director's framework too (slot 3 GetClassObject).
using nGZSceneDBAnim::cPath;

constexpr uint32_t kPathVbt = 0xe648d0, kPathFaceVbt = 0xe648dc, kPathUnknownVt = 0xe6485c, kPathFaceVt = 0xe6486c;
constexpr uint32_t kIidPath = 0xfc1d06a9;
constexpr uint32_t kPathBytes = cPath::kSize + 0x20; // room for moved subobjects
constexpr unsigned kPathWayPoints = 5, kStrategy = 10, kFramework = 11;
constexpr uint32_t kOutside = 0x57ac0000u; // an out pointer outside every range (the caller's stack)

inline Fake *WayPointFake(unsigned i) { return &gFakes[i % kPathWayPoints]; }
inline void LogOut(const void *out)
{
    const uint32_t r = Rec(P(out));
    Ev(r == P(out) ? kOutside : r);
}

inline uint32_t gPosSeq[64][3]; // the positions waypoints answer (slot 8), in call order
inline unsigned gPosN = 0;
inline double gTimeOf[kFakes];   // each waypoint's time (slot 10)
inline uint32_t gStrategyOut[2][3]; // the strategy's slots 1 and 2
inline double gStrategyWide[2];  // its slots 3 and 4
inline unsigned gNewWayPoint = 0; // the waypoint GetClassObject hands out (counted)

// gPosAway: the waypoint answers through a buffer of its own (the position there, its complement in `out`), for the
// bodies that read the position through the returned pointer.
inline bool gPosAway = false;
inline uint32_t gPosAwayWords[3];
inline uint32_t *__fastcall WpGetPosition(Fake *self, void *, uint32_t *out)
{
    Dispatch(self, 8, nullptr, 0);
    LogOut(out);
    const uint32_t *const p = gPosSeq[gPosN++ % 64];
    if (gPosAway) {
        out[0] = ~p[0], out[1] = ~p[1], out[2] = ~p[2];
        gPosAwayWords[0] = p[0], gPosAwayWords[1] = p[1], gPosAwayWords[2] = p[2];
        return gPosAwayWords;
    }
    out[0] = p[0], out[1] = p[1], out[2] = p[2];
    return out;
}
inline double __fastcall WpTime(Fake *self, void *)
{
    Dispatch(self, 10, nullptr, 0);
    return gTimeOf[self - gFakes];
}
inline uint32_t WpSetPosition(Fake *, unsigned, const uint32_t *a)
{
    const uint32_t *const p = static_cast<const uint32_t *>(Ptr(a[0]));
    Ev(p[0]), Ev(p[1]), Ev(p[2]);
    return 0;
}
template <unsigned S> uint32_t *__fastcall StrategyVector(Fake *self, void *, uint32_t *out, uint32_t path, uint32_t t)
{
    const uint32_t a[] = {path, t};
    Dispatch(self, S, a, 2);
    LogOut(out);
    out[0] = gStrategyOut[S - 1][0], out[1] = gStrategyOut[S - 1][1], out[2] = gStrategyOut[S - 1][2];
    return out;
}
template <unsigned S> double __fastcall StrategyWide(Fake *self, void *, uint32_t path, uint32_t t)
{
    const uint32_t a[] = {path, t};
    Dispatch(self, S, a, 2);
    return gStrategyWide[S - 3];
}
inline uint32_t GetClassObject(Fake *, unsigned, const uint32_t *a)
{
    void **const out = static_cast<void **>(Ptr(a[2]));
    Fake *const wp = WayPointFake(gNewWayPoint);
    ++gFakes[kPathWayPoints + (wp - gFakes)].refs; // the reference handed over
    *out = wp;
    return 1;
}
inline void *StandFramework() { return &gFakes[kFramework]; }

// The fakes as above (after StartSide); waypoint kinds from `kinds`.
inline void MakePathFakes(const int32_t (&kinds)[kPathWayPoints])
{
    MakeItems();
    for (unsigned i = 0; i < kPathWayPoints; ++i) {
        gItemVbt[i][1] = int32_t(P(&gFakes[kPathWayPoints + i]) - P(&gFakes[i]) - 4);
        Fake &f = gFakes[i];
        f.Set(1, "p", 0, &WpSetPosition);
        f.Set(2, "d");
        f.Set(4, "d");
        f.table[8] = reinterpret_cast<void *>(&WpGetPosition);
        f.Set(9, "", uint32_t(kinds[i]));
        f.table[10] = reinterpret_cast<void *>(&WpTime);
        f.Set(12, "d", P(&gFakes[kStrategy]));
        f.noThrow[1] = f.noThrow[2] = false;
    }
    gItemVbt[kStrategy][1] = int32_t(P(&gFakes[kFramework]) - P(&gFakes[kStrategy]) - 4);
    Fake &s = gFakes[kStrategy];
    s.Set(0, "p");
    s.table[1] = reinterpret_cast<void *>(&StrategyVector<1>), s.table[2] = reinterpret_cast<void *>(&StrategyVector<2>);
    s.table[3] = reinterpret_cast<void *>(&StrategyWide<3>), s.table[4] = reinterpret_cast<void *>(&StrategyWide<4>);
    for (unsigned slot = 1; slot <= 4; ++slot) std::memcpy(s.kinds[slot], "pd", 3); // the path, the time
    s.noThrow[1] = s.noThrow[2] = false;
    gFakes[kFramework].Set(3, "ddp", 1u, &GetClassObject);
    gPosN = 0;
}
inline void DrawPositions(std::mt19937 &rng, const uint32_t *close = nullptr)
{
    for (auto &p : gPosSeq)
        for (unsigned j = 0; j < 3; ++j) p[j] = close && rng() % 4 == 0 ? close[j] : DrawBits(rng);
}

// The face's own slots the bodies call again through the vbtable (gVt[2]), as stubs: 16 the count, 7 a waypoint by
// index (gAt), 14 the waypoint before a time (gBefore), 18 the strategy's position (gQ), 10 a time (gWide), 2 a
// removal (throws after 60 calls, to end a loop of 2^31).
inline int32_t gCount = 0, gBefore = 0;
inline unsigned gRemoves = 0;
inline uint8_t gAt[64];
inline uint32_t gQ[3];
inline double gWide[64];
inline int32_t __fastcall PathCount(void *self, void *)
{
    Ev(evStub), Ev(16), Ev(Rec(P(self)));
    return gCount;
}
inline void *__fastcall PathWayPointAt(void *self, void *, int32_t i)
{
    Ev(evStub), Ev(7), Ev(Rec(P(self))), Ev(uint32_t(i));
    return WayPointFake(gAt[uint32_t(i) % 64]);
}
inline int32_t __fastcall PathBefore(void *self, void *, uint32_t t, int32_t start)
{
    Ev(evStub), Ev(14), Ev(Rec(P(self))), Ev(t), Ev(uint32_t(start));
    return gBefore;
}
inline uint32_t *__fastcall PathStrategyPosition(void *self, void *, uint32_t *out, uint32_t t)
{
    Ev(evStub), Ev(18), Ev(Rec(P(self))), Ev(t);
    LogOut(out);
    out[0] = gQ[0], out[1] = gQ[1], out[2] = gQ[2];
    return out;
}
inline double __fastcall PathTime(void *self, void *, int32_t i)
{
    Ev(evStub), Ev(10), Ev(Rec(P(self))), Ev(uint32_t(i));
    return gWide[uint32_t(i) % 64];
}
inline void __fastcall PathRemove(void *self, void *, int32_t i)
{
    Ev(evStub), Ev(2), Ev(Rec(P(self))), Ev(uint32_t(i));
    if (++gRemoves > 60) throw 7;
}
// Our class's tables (from an object our constructor built): 0 the primary, 1 the cIGZUnknown, 2 the face.
inline const shape::OurTables<3> &OurPath() { return shape::Ours<cPath>({0, 0x24, 0x2c}); }
// The body behind our face's slot, past its vtordisp thunk (`sub ecx, [ecx - 4]; jmp body`): called at the face's
// static place (object + 0x2c) like the image's bodies, as a moved face (LayPath) lays its table over that vtordisp.
template <class Fn> Fn OurFace(unsigned slot)
{
    const uint8_t *code = static_cast<const uint8_t *>(OurPath().face[2][slot]);
    if (code[0] == 0x2b && code[1] == 0x49 && code[2] == 0xfc && code[3] == 0xe9) {
        int32_t rel;
        std::memcpy(&rel, code + 4, 4);
        code += 8 + rel;
    }
    return reinterpret_cast<Fn>(const_cast<uint8_t *>(code));
}

inline void PathTables()
{
    CopyVt(1, kPathUnknownVt, 3, 0, {});
    CopyVt(2, kPathFaceVt, 25, 0, {});
    gVt[2][2] = reinterpret_cast<void *>(&PathRemove);
    gVt[2][7] = reinterpret_cast<void *>(&PathWayPointAt);
    gVt[2][10] = reinterpret_cast<void *>(&PathTime);
    gVt[2][14] = reinterpret_cast<void *>(&PathBefore);
    gVt[2][16] = reinterpret_cast<void *>(&PathCount);
    gVt[2][18] = reinterpret_cast<void *>(&PathStrategyPosition);
    gRemoves = 0;
}

// The vbtable gVbt[0], moved or not: word 1 (0x20) by 0..4 words and word 2 (0x28) by -2..4, clear of the vector and
// the strategy (+0xc..+0x1b) and inside the block; the two subobjects two words apart at least (so neither's vtordisp
// lands on the other's vtable).
inline const int32_t *PathVbt(std::mt19937 &rng, bool moved)
{
    int32_t *const t = const_cast<int32_t *>(ShiftedVbt(0, kPathVbt, 3, rng, false));
    if (moved) do {
            t[1] = 0x20 + 4 * int32_t(rng() % 5), t[2] = 0x28 + 4 * (int32_t(rng() % 7) - 2);
        } while (t[2] - t[1] < 8 && t[1] - t[2] < 8);
    return t;
}
// A path at `self`: vbptr `vbt`, refs drawn, `count` waypoints (fakes 0..4, drawn) and `room` more, the strategy, the
// flag word drawn (its byte 0, 1 or other), vtordisps 0, the cIGZUnknown's vtable gVt[1] and the face's gVt[2], the
// interface's vbptr; the face again (moved) gets gVt[2] too.
inline void LayPath(uint8_t *self, std::mt19937 &fill, const int32_t *vbt, unsigned count, unsigned room,
                    const void *strategy)
{
    LayP(self + 4, vbt);
    Lay(self + 8, fill() % 4 ? fill() % 5 : fill());
    unsigned picks[128];
    for (unsigned i = 0; i < count; ++i) picks[i] = fill() % 3 == 0 && i ? picks[i - 1] : fill() % kPathWayPoints;
    LayVector(self + 0xc, fill, count, room, 4, true, [&](unsigned i, unsigned) { return P(WayPointFake(picks[i])); });
    if (strategy) LayP(self + 0x18, strategy);
    else Lay(self + 0x18, 0);
    Lay(self + 0x1c, fill() % 3 == 0 ? fill() : fill() % 2);
    Lay(self + 0x20, 0), LayP(self + 0x24, gVt[1]);
    Lay(self + 0x28, 0), LayP(self + 0x2c, gVt[2]);
    LayP(self + 0x30, GameAddress<void>(kPathFaceVbt));
    if (vbt[2] != 0x28) LayP(self + 4 + vbt[2], gVt[2]);
}

// ---- the path strategies (tests/anim_paths_strategy.cpp, anim_paths_strategy_kinds.cpp; lane 261119d) ----
// The margin at both ends of a path (0.0001f), an SSE rounding mode (mostly the x87's, one in three another), a NaN's
// bits (either sign, quiet or signalling, payload drawn).
inline float StrategyMargin() { return *GameAddress<float>(0xda74e0); }
inline unsigned SseRc(std::mt19937 &rng, const FpMode &mode)
{
    return rng() % 3 ? mode.rc : (mode.rc + (1 + rng() % 3) * _RC_DOWN) & _MCW_RC;
}
inline uint32_t NaNBits(std::mt19937 &rng)
{
    return Sign(rng) | 0x7f800000u | (rng() % 2 ? 0x400000u : 0) | (1 + rng() % 0x3fffffu);
}
// A scripted cIPath's positions by index (slot 9), counted: the 71st call throws (ending loops of 2^31). gAway answers
// through a buffer of the fake's own (gArea + 0x380, the position there, its complement in `out`).
inline uint32_t gPathPos[64][3];
inline bool gAway = false;
inline unsigned gPosCalls = 0;
inline uint32_t *__fastcall PathPosition(Fake *self, void *, uint32_t *out, int32_t index)
{
    const uint32_t a[] = {uint32_t(index)};
    Dispatch(self, 9, a, 1);
    LogOut(out);
    if (++gPosCalls > 70) Ev(evThrow), throw 7;
    const uint32_t *const p = gPathPos[uint32_t(index) % 64];
    uint32_t *const own = reinterpret_cast<uint32_t *>(gArea + 0x380);
    for (unsigned j = 0; j < 3; ++j) out[j] = gAway ? ~p[j] : p[j], own[j] = p[j];
    return gAway ? own : out;
}
// A position sequence with repeats (zero steps), signed zeros, denormals (squares that underflow) and NaNs.
inline void DrawPathPositions(std::mt19937 &rng)
{
    for (unsigned i = 0; i < 64; ++i)
        for (unsigned j = 0; j < 3; ++j) {
            uint32_t &w = gPathPos[i][j];
            switch (rng() % 8) {
            case 0: case 1: case 2: w = i ? gPathPos[i - 1][j] : 0; break;
            case 3: w = Sign(rng) | (rng() % 2 ? 0 : 1 + rng() % 0x7fffffu); break;
            case 4: w = (i ? gPathPos[i - 1][j] : 0) ^ 0x80000000u; break;
            default: w = DrawBits(rng); break;
            }
        }
}
// A waypoint count: none, one, a few, many, 2^31 and more, negative.
inline int32_t DrawCount(std::mt19937 &rng)
{
    static const int32_t kCounts[] = {0, 1, 2, 2, 3, 3, 4, 5, 8, 12, 40, 63, INT32_MIN, INT32_MIN + 3, -1, -2};
    return kCounts[rng() % std::size(kCounts)];
}

} // namespace ptfx
