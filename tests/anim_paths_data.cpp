// Differential tests for nGZSceneDBAnim::cPathData and its kinds cPathDataLinear and cPathDataCubic (lane 261119c,
// row AN-4a): constructors, destructors, factories, class ids, the cubic pool, the cIGZUnknowns' QueryInterface, the
// cIPathData face's Clear, Append, LastX, XAtY and YAtX, and the cubic face's SetControl / GetControl. Fixture:
// tests/anim_paths_fixture.h. The bodies are called directly with `this` the subobject they expect: ours through the
// hook rows' entries (since lane 261123a, real C++ inheritance: our compiler's constructors by their C names, the rest
// cPathDataAdapters). Every slot through the objects' own tables: tests/anim_paths_data_slots.cpp.
#include "anim_paths_fixture.h"

#include <cmath>

namespace {

using namespace ptfx;
using nGZSceneDBAnim::cPathData;
using nGZSceneDBAnim::cPathDataAdapters;
using nGZSceneDBAnim::cPathDataCubic;
using nGZSceneDBAnim::cPathDataLinear;

// The hook rows' entries as code addresses.
void *Ctor(const uint8_t &entry) { return const_cast<uint8_t *>(&entry); }
template <class F> void *Adapter(F *fn) { return reinterpret_cast<void *>(fn); }

// The three layouts: size, vbtable (words), the cIGZUnknown's and the cIPathData face's offsets and vtables, the kind's
// own iid (0: none).
struct Kind {
    const char *name;
    uint32_t size, vbtable;
    unsigned words;
    uint32_t unknownAt, unknownVt, faceAt, faceVt, iid;
};
constexpr Kind kData{"path data", 0x34, 0xe67e48, 3, 0x24, 0xe67e14, 0x2c, 0xe67e24, 0};
constexpr Kind kLinear{"linear path data", 0x38, 0xe64994, 4, 0x24, 0xe64960, 0x2c, 0xe64970, 0x1c38b79b};
constexpr Kind kCubic{"cubic path data", 0x70, 0xe64a48, 4, 0x54, 0xe64a08, 0x5c, 0xe64a18, 0xbc38d2c6};
constexpr uint32_t kIidPathData = 0x3c3878c7;

// The vbtable gVbt[0], moved or not (each word 0..4 words on: the vtordisps written through it stay clear of the
// pairs at +0x14..+0x1f and inside the block).
const int32_t *KindVbt(const Kind &k, std::mt19937 &rng, bool moved)
{
    int32_t *const t = const_cast<int32_t *>(ShiftedVbt(0, k.vbtable, k.words, rng, false));
    if (moved)
        for (unsigned i = 1; i < k.words; ++i) t[i] += 4 * int32_t(rng() % 5);
    return t;
}
void Tables(const Kind &k)
{
    CopyVt(1, k.unknownVt, 3, 0, {});
    CopyVt(2, k.faceVt, 9, 0, {});
}
// The pairs' float words: per pair (key, value) drawn.
uint32_t gPairWords[160][2];
// An object of kind `k` at `self`: vbptr `vbt`, refs drawn, the pairs `count` (gPairWords) with `room` more, vtordisps
// 0, the cIGZUnknown's vtable gVt[1], the face's gVt[2].
void LayData(const Kind &k, uint8_t *self, std::mt19937 &fill, const int32_t *vbt, unsigned count, unsigned room)
{
    LayP(self + 4, vbt);
    Lay(self + 8, fill() % 4 ? fill() % 5 : fill());
    Lay(self + k.unknownAt - 4, 0), LayP(self + k.unknownAt, gVt[1]);
    Lay(self + k.faceAt - 4, 0), LayP(self + k.faceAt, gVt[2]);
    LayVector(self + 0x14, fill, count, room, 8, false, [](unsigned i, unsigned j) { return gPairWords[i][j]; });
}
void DrawPairs(std::mt19937 &rng, unsigned count)
{
    for (unsigned i = 0; i < count && i < 160; ++i) gPairWords[i][0] = DrawBits(rng), gPairWords[i][1] = DrawBits(rng);
}

// ---- constructors: most derived (any nonzero flag), or as a base with the real or a moved table ----
void TestConstruct(difftest::Context &ctx, const Kind &k, uint32_t rva, void *ours)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(ours)};
    PathScope scope;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (moved table)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed + rva);
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? (rng() % 2 ? 0x100u : rng() | 2) : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 3), draw(seed);
            uint8_t *const obj = PlaceObject(fill, k.size + 0x20);
            if (pick >= 2) LayP(obj + 4, KindVbt(k, draw, pick == 3));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](obj, nullptr, flag); });
            b.push_back(Rec(P(result)));
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], k.name, seed)) return;
    }
    paths.Check(ctx, k.name);
}
DIFF_TEST(PathData_Construct, 0xa28590) { TestConstruct(ctx, kData, 0xa28590, Ctor(nGZSceneDBAnim::AN_cPathData_Constructor)); }
DIFF_TEST(PathDataLinear_Construct, 0x9f6460)
{
    TestConstruct(ctx, kLinear, 0x9f6460, Ctor(nGZSceneDBAnim::AN_cPathDataLinear_Constructor));
}
DIFF_TEST(PathDataCubic_Construct, 0x9f6690) { TestConstruct(ctx, kCubic, 0x9f6690, Ctor(nGZSceneDBAnim::AN_cPathDataCubic_Constructor)); }

// ---- destructors and deleting destructors: the pairs' storage freed; the object deleted (sized) or pooled ----
void TestDestruct(difftest::Context &ctx, const Kind &k, uint32_t rva, void *ours, bool deleting)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(ours)};
    PathScope scope;
    static const char *const names[] = {"real table", "moved table", "no pairs", "pairs",
                                        "kept (0)", "flag 1",     "flag 4 or 5", "other flags"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed * 2 + deleting + rva);
        const bool moved = rng() % 3 == 0;
        const unsigned count = rng() % 3 ? rng() % 6 : 0, room = rng() % 3;
        const unsigned pick = rng() % 4;
        const uint32_t flags = pick == 0 ? 0 : pick == 1 ? 1 : pick == 2 ? 4 + rng() % 2 : rng();
        const unsigned freeCount = rng() % 3 ? 1 + rng() % 3 : 0;
        DrawPairs(rng, count);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 5), draw(seed);
            FillArea(fill);
            SetPathPool(kCubicPool, 0x70, 0x1000, fill() % 2 ? nullptr : gArea + 0x3f0,
                        MakeFreeList(fill, freeCount, 0x70, 0x100));
            uint8_t *const obj = PlaceObject(fill, k.size + 0x20);
            LayData(k, obj, fill, KindVbt(k, draw, moved), count, room);
            Blob &b = out[side];
            void *result = nullptr;
            // Called with a flag either way (the plain destructors ignore it: ret without arguments, ecx only).
            if (deleting) Ended(b, [&] { result = fns[side](obj, nullptr, flags); });
            else Ended(b, [&] { reinterpret_cast<void(__fastcall *)(void *, void *)>(fns[side])(obj, nullptr); });
            if (deleting) b.push_back(Rec(P(result)));
            DumpObject(b);
            DumpPathPool(b, kCubicPool);
            DumpArea(b, 0, 0x400);
            Events(b);
            EndSide(b);
        }
        paths.Hit(moved ? 1 : 0);
        paths.Hit(count ? 3 : 2);
        if (deleting) paths.Hit(4 + pick);
        else paths.hits[4] = paths.hits[5] = paths.hits[6] = paths.hits[7] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], k.name, seed)) return;
    }
    paths.Check(ctx, k.name);
}
DIFF_TEST(PathData_Destruct, 0xa28640) { TestDestruct(ctx, kData, 0xa28640, Adapter(&cPathDataAdapters::Destruct), false); }
DIFF_TEST(PathData_DeletingDestructor, 0xa286d0)
{
    TestDestruct(ctx, kData, 0xa286d0, Adapter(&cPathDataAdapters::DeletingDestructor), true);
}
DIFF_TEST(PathDataLinear_Destruct, 0x9f6510)
{
    TestDestruct(ctx, kLinear, 0x9f6510, Adapter(&cPathDataAdapters::LinearDestruct), false);
}
DIFF_TEST(PathDataLinear_DeletingDestructor, 0x9f6560)
{
    TestDestruct(ctx, kLinear, 0x9f6560, Adapter(&cPathDataAdapters::LinearDeletingDestructor), true);
}
DIFF_TEST(PathDataCubic_Destruct, 0x9f6760)
{
    TestDestruct(ctx, kCubic, 0x9f6760, Adapter(&cPathDataAdapters::CubicDestruct), false);
}
DIFF_TEST(PathDataCubic_DeletingDestructor, 0x9f6860)
{
    TestDestruct(ctx, kCubic, 0x9f6860, Adapter(&cPathDataAdapters::CubicDeletingDestructor), true);
}

// ---- factories, class ids, the cubic pool ----
DIFF_TEST(PathDataLinear_Create, 0x9f6590)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9f6590), reinterpret_cast<Fn>(&cPathDataLinear::Create)};
    PathScope scope;
    static const char *const names[] = {"made", "operator new fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        const bool fail = seed % 4 == 3;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 5 + 4);
            FillArea(fill);
            gFailAt = fail ? 1 : 0;
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](); });
            b.push_back(Rec(P(result)));
            if (gBlockCount)
                for (uint32_t i = 0; i < kLinear.size; i += 4) b.push_back(Rec(PathDataVtWord(Word(static_cast<uint8_t *>(gBlocks[0]) + i))));
            Events(b);
            EndSide(b);
        }
        paths.Hit(fail);
        if (!svcfx::Same(ctx, out[0], out[1], "linear path data create", seed)) return;
    }
    paths.Check(ctx, "linear path data create");
}
DIFF_TEST(PathDataCubic_Create, 0x9f68d0)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9f68d0), reinterpret_cast<Fn>(&cPathDataCubic::Create)};
    PathScope scope;
    static const char *const names[] = {"from the free list", "a new block"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const unsigned freeCount = rng() % 2 ? 0 : 1 + rng() % 4;
        const uint32_t block = 0x70 * (1 + rng() % 5) + (rng() % 3 ? 0 : rng() % 0x70);
        const bool blocks = rng() % 2;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 5 + 4);
            FillArea(fill);
            SetPathPool(kCubicPool, 0x70, block, blocks ? gArea + 0x3f0 : nullptr,
                        MakeFreeList(fill, freeCount, 0x70, 0x100));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](); });
            b.push_back(Rec(P(result)));
            DumpPathPool(b, kCubicPool);
            if (!freeCount && gBlockCount) {
                const uint8_t *const nb = static_cast<const uint8_t *>(gBlocks[0]);
                b.push_back(Rec(Word(nb)));
                // the control records (+0x20..+0x4f) are left as the new block had them (uninitialised heap:
                // compared on the free-list path, where they are filler)
                for (uint32_t i = 0; i < 0x70; i += 4)
                    if (i < 0x20 || i >= 0x50) b.push_back(Rec(PathDataVtWord(Word(nb + 4 + i))));
                for (uint32_t i = 1; i < block / 0x70; ++i) b.push_back(Rec(Word(nb + 4 + i * 0x70)));
            }
            DumpAreaTables(b, 0, 0x400); // the element made from the free list is in the area
            Events(b);
            EndSide(b);
        }
        paths.Hit(freeCount ? 0 : 1);
        if (!svcfx::Same(ctx, out[0], out[1], "cubic path data create", seed)) return;
    }
    paths.Check(ctx, "cubic path data create");
}
DIFF_TEST(PathDataLinear_ClassId, 0x9f6600)
{
    TestClassId(ctx, 0x9f6600, &cPathDataLinear::ClassId, "linear path data class id");
}
DIFF_TEST(PathDataCubic_ClassId, 0x9f6940)
{
    TestClassId(ctx, 0x9f6940, &cPathDataCubic::ClassId, "cubic path data class id");
}
DIFF_TEST(PathDataCubic_PoolAlloc, 0x9f67c0)
{
    TestPoolAlloc(ctx, 0x9f67c0, &cPathDataCubic::PoolAlloc, kCubicPool, 0x70, "cubic path data pool alloc");
}
DIFF_TEST(PathDataCubic_PoolFree, 0x9f6840)
{
    TestPoolFree(ctx, 0x9f6840, &cPathDataCubic::PoolFree, kCubicPool, 0x70, "cubic path data pool free");
}

// ---- QueryInterface: the cIGZUnknown (iid 1), the face, the kind's own interface; AddRef'd through word 1 (the real
// cIGZUnknown, or a fake) ----
void TestQueryInterface(difftest::Context &ctx, const Kind &k, uint32_t rva, void *ours)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(ours)};
    PathScope scope;
    static const char *const names[] = {"iid 1", "iid of the path data", "the kind's iid", "other iid",
                                        "no out pointer", "AddRef of a fake", "words moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed + rva);
        const uint32_t others[] = {0, 2, kIidPathData ^ 1, 0x3c1d30c7, 0x1c38b79b, 0xbc38d2c6, kIidPathData + 0x100};
        const unsigned pick = rng() % 4;
        const uint32_t riid = pick == 0 ? 1 : pick == 1 ? kIidPathData : pick == 2 && k.iid ? k.iid
                              : rng() % 3 ? others[rng() % std::size(others)] : rng();
        const bool noOut = rng() % 6 == 0, fake = rng() % 3 == 0, moved = rng() % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            MakeItems();
            Tables(k);
            std::mt19937 fill(seed * 7 + 1), draw(seed);
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, k.size + 0x20);
            int32_t *const vbt = const_cast<int32_t *>(KindVbt(k, draw, false));
            if (moved)
                for (unsigned i = 2; i < k.words; ++i) vbt[i] += 4 * (int32_t(draw() % 9) - 4);
            if (fake) vbt[1] = int32_t(P(&gFakes[0]) - P(obj + 4));
            LayData(k, obj, fill, vbt, 0, 0);
            Blob &b = out[side];
            uint32_t result = 0;
            gProbe[0] = gArea; // the out word as the AddRef'd fake sees it
            Ended(b, [&] {
                result = fns[side](obj + k.unknownAt, nullptr, riid, noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            gProbe[0] = nullptr;
            b.push_back(result & 0xff);
            b.push_back(AreaWord(0));
            DumpObject(b);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        const bool known = riid == 1 || riid == kIidPathData || (k.iid && riid == k.iid);
        if (noOut) paths.Hit(4);
        else paths.Hit(riid == 1 ? 0 : riid == kIidPathData ? 1 : k.iid && riid == k.iid ? 2 : 3);
        if (fake && !noOut && known) paths.Hit(5);
        if (moved && !noOut && known && riid != 1) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], k.name, seed)) return;
    }
    if (!k.iid) paths.hits[2] = 40;
    paths.Check(ctx, k.name);
}
DIFF_TEST(PathData_QueryInterface, 0xa28860)
{
    TestQueryInterface(ctx, kData, 0xa28860, Adapter(&cPathDataAdapters::QueryInterface));
}
DIFF_TEST(PathDataLinear_QueryInterface, 0x9f6620)
{
    TestQueryInterface(ctx, kLinear, 0x9f6620, Adapter(&cPathDataAdapters::LinearQueryInterface));
}
DIFF_TEST(PathDataCubic_QueryInterface, 0x9f6970)
{
    TestQueryInterface(ctx, kCubic, 0x9f6970, Adapter(&cPathDataAdapters::CubicQueryInterface));
}

// ---- Clear and Append (this = the face, +0x2c) ----
DIFF_TEST(PathData_Clear, 0xa288c0)
{
    using Fn = void(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa288c0), reinterpret_cast<Fn>(Adapter(&cPathDataAdapters::Clear))};
    PathScope scope;
    static const char *const names[] = {"null vector", "empty", "pairs"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = rng() % 3 ? 1 + rng() % 8 : 0, room = rng() % 3;
        DrawPairs(rng, count);
        Blob out[2];
        bool null = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 2);
            uint8_t *const obj = PlaceObject(fill, kData.size + 0x20);
            LayData(kData, obj, fill, KindVbt(kData, fill, false), count, room);
            null = !Word(obj + 0x14);
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0x2c, nullptr); });
            DumpObject(b);
            DumpVector(b, obj + 0x14, false);
            Events(b);
            EndSide(b);
        }
        paths.Hit(null ? 0 : count ? 2 : 1);
        if (!svcfx::Same(ctx, out[0], out[1], "path data clear", seed)) return;
    }
    paths.Check(ctx, "path data clear");
}

DIFF_TEST(PathData_Append, 0xa28810)
{
    using Fn = void(__fastcall *)(void *, void *, uint32_t, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa28810), reinterpret_cast<Fn>(Adapter(&cPathDataAdapters::Append))};
    PathScope scope;
    static const char *const names[] = {"in place", "grown", "grown from nothing", "growth fails", "many pairs",
                                        "a NaN"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = rng() % 5 == 0 ? 40 + rng() % 60 : rng() % 6, room = rng() % 2 ? 0 : rng() % 3;
        const unsigned failAt = room == 0 && rng() % 4 == 0 ? 1 : 0;
        const uint32_t x = rng() % 3 ? DrawBits(rng) : EdgeBits(rng), y = rng() % 3 ? DrawBits(rng) : EdgeBits(rng);
        DrawPairs(rng, count);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 3);
            uint8_t *const obj = PlaceObject(fill, kData.size + 0x20);
            LayData(kData, obj, fill, KindVbt(kData, fill, false), count, room);
            gFailAt = int(failAt);
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0x2c, nullptr, x, y); });
            DumpObject(b);
            DumpVector(b, obj + 0x14, false);
            Events(b);
            EndSide(b);
        }
        if (failAt) paths.Hit(3);
        else paths.Hit(room ? 0 : count ? 1 : 2);
        if (count >= 40) paths.Hit(4);
        if (IsNaN(x) || IsNaN(y)) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "path data append", seed)) return;
    }
    paths.Check(ctx, "path data append");
}

// ---- LastX, XAtY and YAtX: the pairs as the original reads them (begin and end words: a count of (end - begin) >> 3,
// signed, compared unsigned), under every x87 mode and an MXCSR rounding that may differ ----
enum Shape : unsigned { kPlain, kOdd, kBackwards };
inline unsigned BackFrom(unsigned count, unsigned room) { return 2 + count % (count + room); }
// The pairs at +0x14 in `shape`: plain (LayVector), odd (end 4 bytes on, the last laid pair's key +inf so the search
// stops in range) or backwards (begin a few pairs after end, the first pair's key +inf).
void LayPairs(uint8_t *obj, std::mt19937 &fill, Shape shape, unsigned count, unsigned room)
{
    if (shape == kPlain) return LayVector(obj + 0x14, fill, count, room, 8, false, [](unsigned i, unsigned j) {
        return gPairWords[i][j];
    });
    const unsigned n = count + room + 2;
    uint8_t *block = nullptr;
    Building([&] { block = static_cast<uint8_t *>(NewStub(n * 8)); });
    for (unsigned i = 0; i < n; ++i) Put(block + 8 * i, gPairWords[i][0]), Put(block + 8 * i + 4, gPairWords[i][1]);
    if (shape == kOdd) {
        LayP(obj + 0x14, block), LayP(obj + 0x18, block + 8 * count + 4), LayP(obj + 0x1c, block + 8 * n);
    } else {
        // begin at pair BackFrom (2 on), end at pair 1 or more on (at or before begin - 8, maybe 4 bytes on)
        const unsigned from = BackFrom(count, room), to = 1 + fill() % (from - 1);
        LayP(obj + 0x14, block + 8 * from), LayP(obj + 0x18, block + 8 * to + (fill() % 2 ? 4 : 0)),
            LayP(obj + 0x1c, block + 8 * n);
    }
}

// Keys ascending (ties, zero steps), or any order; NaNs, infinities and signed zeros sometimes.
void DrawCurve(std::mt19937 &rng, unsigned n, unsigned key)
{
    const bool sorted = rng() % 4 != 0;
    float at = std::bit_cast<float>(PlainBits(rng));
    for (unsigned i = 0; i < n; ++i) {
        uint32_t &k = gPairWords[i][key], &v = gPairWords[i][1 - key];
        v = DrawBits(rng);
        if (sorted) {
            if (i && rng() % 4 == 0) {} // a tie
            else at += float(rng() % 1000) / float(1 + rng() % 200);
            k = std::bit_cast<uint32_t>(at);
            if (rng() % 15 == 0) k = EdgeBits(rng);
        } else k = DrawBits(rng, 4);
    }
}

void TestCurve(difftest::Context &ctx, uint32_t rva, void *ours, unsigned key, const char *what)
{
    using Fn = double(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(ours)};
    PathScope scope;
    static const char *const names[] = {"below two pairs", "before the first", "between", "past the last",
                                        "a key met exactly", "a zero step", "a NaN at", "odd remainder",
                                        "backwards", "40 pairs or more", "MXCSR differs"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < 320; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes) + rva);
            const unsigned sseRc = rng() % 3 ? mode.rc : (mode.rc + (1 + rng() % 3) * _RC_DOWN) & _MCW_RC;
            Rounding rounding(mode.rc, sseRc);
            const Shape shape = rng() % 8 == 0 ? kOdd : rng() % 8 == 0 ? kBackwards : kPlain;
            const unsigned count = rng() % 6 == 0 ? rng() % 2 : rng() % 8 == 0 ? 40 + rng() % 40 : 2 + rng() % 8;
            const unsigned room = shape == kPlain ? rng() % 3 : 1 + rng() % 3;
            DrawCurve(rng, count + room + 2, key);
            uint32_t at;
            switch (rng() % 6) {
            case 0: at = gPairWords[rng() % (count + 1)][key]; break;
            case 1: at = EdgeBits(rng); break;
            default: {
                const float a = std::bit_cast<float>(gPairWords[rng() % (count + 1)][key]);
                const float b = std::bit_cast<float>(gPairWords[rng() % (count + 1)][key]);
                at = std::bit_cast<uint32_t>(a + (b - a) * float(rng() % 1000) / 999.0f);
            }
            }
            if (shape != kPlain) {
                // the search must stop inside the block: a +inf key where it starts (backwards) or ends (odd)
                if (IsNaN(at)) at = 0x3f800000u;
                if (shape == kOdd && count) gPairWords[count - 1][key] = 0x7f800000u;
                if (shape == kBackwards) gPairWords[BackFrom(count, room)][key] = 0x7f800000u;
            }
            Blob out[2];
            double result = 0;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                StartSide();
                std::mt19937 fill(seed * 7 + 8);
                uint8_t *const obj = PlaceObject(fill, kData.size + 0x20);
                LayData(kData, obj, fill, KindVbt(kData, fill, false), 0, 0);
                LayPairs(obj, fill, shape, count, room);
                Blob &b = out[side];
                Ended(b, [&] { result = fns[side](obj + 0x2c, nullptr, at); });
                PushDouble(b, result);
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            // the paths (by the plain shape's search)
            if (shape == kOdd) paths.Hit(7);
            else if (shape == kBackwards) paths.Hit(8);
            else if (count < 2) paths.Hit(0);
            else {
                const float a = std::bit_cast<float>(at);
                unsigned i = 0;
                while (i + 1 < count && !(std::bit_cast<float>(gPairWords[i][key]) >= a)) ++i;
                paths.Hit(i == 0 ? 1 : i + 1 == count && !(std::bit_cast<float>(gPairWords[i][key]) >= a) ? 3 : 2);
                if (std::bit_cast<float>(gPairWords[i][key]) == a) paths.Hit(4);
                if (i && gPairWords[i][key] == gPairWords[i - 1][key]) paths.Hit(5);
                if (IsNaN(at)) paths.Hit(6);
                if (count >= 40) paths.Hit(9);
            }
            if (sseRc != mode.rc) paths.Hit(10);
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
    }
    paths.Check(ctx, what);
}
DIFF_TEST(PathData_XAtY, 0xa286f0) { TestCurve(ctx, 0xa286f0, Adapter(&cPathDataAdapters::XAtY), 1, "path data x at y"); }
DIFF_TEST(PathData_YAtX, 0xa28780) { TestCurve(ctx, 0xa28780, Adapter(&cPathDataAdapters::YAtX), 0, "path data y at x"); }

DIFF_TEST(PathData_LastX, 0xa288d0)
{
    using Fn = double(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa288d0), reinterpret_cast<Fn>(Adapter(&cPathDataAdapters::LastX))};
    PathScope scope;
    static const char *const names[] = {"none", "one", "two or more", "odd remainder", "backwards", "a NaN x"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        Rounding rounding(mode.rc);
        for (uint32_t seed = 0; seed < 150; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const Shape shape = rng() % 6 == 0 ? kOdd : rng() % 6 == 0 ? kBackwards : kPlain;
            const unsigned count = rng() % 4 == 0 ? rng() % 2 : 2 + rng() % 10, room = 1 + rng() % 3;
            for (unsigned i = 0; i < count + room + 2; ++i) gPairWords[i][0] = DrawBits(rng, 3), gPairWords[i][1] = DrawBits(rng);
            Blob out[2];
            double result = 0;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                StartSide();
                std::mt19937 fill(seed * 7 + 8);
                uint8_t *const obj = PlaceObject(fill, kData.size + 0x20);
                LayData(kData, obj, fill, KindVbt(kData, fill, false), 0, 0);
                LayPairs(obj, fill, shape, count, room);
                Blob &b = out[side];
                Ended(b, [&] { result = fns[side](obj + 0x2c, nullptr); });
                PushDouble(b, result);
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            paths.Hit(shape == kOdd ? 3 : shape == kBackwards ? 4 : count < 2 ? count : 2);
            if (std::isnan(result)) paths.Hit(5);
            if (!svcfx::Same(ctx, out[0], out[1], "path data last x", seed)) return;
        }
    }
    paths.Check(ctx, "path data last x");
}

// ---- SetControl and GetControl (this = the cubic face, +0x68): record i at this - 0x48 + 16 i, the index not checked;
// the source read whole before the target is written (overlaps kept) ----
DIFF_TEST(PathDataCubic_SetControl, 0x9f69e0)
{
    PathScope scope;
    for (int get = 0; get < 2; ++get) {
        using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t);
        const Fn fns[2] = {ctx.Original<Fn>(get ? 0x9f68b0 : 0x9f69e0),
                           reinterpret_cast<Fn>(get ? Adapter(&cPathDataAdapters::GetControl)
                                                    : Adapter(&cPathDataAdapters::SetControl))};
        const char *const what = get ? "cubic get control" : "cubic set control";
        static const char *const names[] = {"records 0 to 2", "outside them", "overlapping"};
        Paths<std::size(names)> paths{names};
        for (uint32_t seed = 0; seed < 400; ++seed) {
            std::mt19937 rng(seed * 2 + get);
            const int32_t index = rng() % 3 ? int32_t(rng() % 3) : int32_t(rng() % 7) - 2;
            const bool overlap = rng() % 4 == 0;
            const int32_t other = 0x20 + 4 * int32_t(rng() % 13) - 8; // the record or out pointer in the object
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                StartSide();
                std::mt19937 fill(seed * 7 + 2);
                FillArea(fill);
                uint8_t *const obj = PlaceObject(fill, kCubic.size + 0x20);
                for (uint32_t i = 0x20; i < 0x50; i += 4) Lay(obj + i, EdgeBits(fill));
                for (uint32_t i = 0; i < 16; i += 4) Put(gArea + i, blfx::gAreaFill[i / 4] = EdgeBits(fill));
                void *const p = overlap ? static_cast<void *>(obj + other) : gArea;
                Blob &b = out[side];
                uint32_t result = 0;
                if (get) Ended(b, [&] { result = fns[side](obj + 0x68, nullptr, P(p), uint32_t(index)); });
                else Ended(b, [&] { fns[side](obj + 0x68, nullptr, uint32_t(index), P(p)); });
                if (get) b.push_back(Rec(result)); // GetControl returns its out pointer (eax)
                DumpObject(b);
                DumpArea(b, 0, 0x20);
                Events(b);
                EndSide(b);
            }
            paths.Hit(overlap ? 2 : index >= 0 && index < 3 ? 0 : 1);
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
        paths.Check(ctx, what);
    }
}

} // namespace
