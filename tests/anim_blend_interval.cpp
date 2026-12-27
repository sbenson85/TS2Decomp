// Differential tests for nGZSceneDBAnim::cBlendInterval (lane 261119a, row AN-3e): its constructor, destructors,
// factory and pool, its cIGZUnknown's QueryInterface and its face's SetStart, IsConstant and AnyNegative.
// Fixture: tests/anim_blend_fixture.h. The face slots are called through the fixture's copies of the vtables. Since lane
// 261123a (real C++ inheritance) our side runs the hook rows' entries: our compiler's constructor (by its C name), the
// adapters; our tables, where ours stores them, compare as the image's (blfx::VtWord). The new-class slots test is
// tests/anim_blend_interval_slots.cpp.
#include "anim_blend_fixture.h"

namespace {

using namespace blfx;

// ---- the constructor: most derived (any nonzero flag), or as a base with the real or a shifted table ----
DIFF_TEST(BlendInterval_Construct, 0xa1f9b0)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa1f9b0), reinterpret_cast<Fn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cBlendInterval_Constructor))};
    BlendScope scope;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (shifted table)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? (rng() % 2 ? 0x100u : rng() | 2) : 0;
        const int32_t s1 = pick == 3 ? 4 * (int32_t(rng() % 9) - 4) : 0, s2 = pick == 3 ? 4 * (int32_t(rng() % 9) - 4) : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            Tables(side);
            std::mt19937 fill(seed * 7 + 3);
            FillObjects(fill);
            if (pick >= 2) PutP(Obj() + 4, pick == 3 ? static_cast<const void *>(Vbt(0, s1, s2)) : GameAddress<void>(kVbt));
            NoteLaid(Obj() + 4, 4);
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](Obj(), nullptr, flag); });
            b.push_back(Rec(P(result)));
            DumpObjects(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "interval construct", seed)) return;
    }
    paths.Check(ctx, "interval construct");
}

// ---- the destructor and the deleting destructor (primary slot 0) ----
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    void *const fns[2] = {ctx.Original<void *>(deleting ? 0xa1fb30 : 0xa1fa50),
                          deleting ? reinterpret_cast<void *>(&cBlendIntervalAdapters::DeletingDestructor)
                                   : reinterpret_cast<void *>(&cBlendIntervalAdapters::Destruct)};
    BlendScope scope;
    static const char *const names[] = {"real table", "shifted table", "kept (0)", "pooled (1)", "kept (4 or 5)",
                                        "other flags", "onto an empty free list"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        const bool shifted = rng() % 3 == 0;
        const int32_t s1 = shifted ? 4 * (int32_t(rng() % 9) - 4) : 0, s2 = shifted ? 4 * (int32_t(rng() % 9) - 4) : 0;
        const unsigned pick = rng() % 4;
        const uint32_t flags = pick == 0 ? 0 : pick == 1 ? 1 : pick == 2 ? 4 + rng() % 2 : rng();
        const unsigned freeCount = rng() % 3 ? 1 + rng() % 3 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            Tables(side);
            std::mt19937 fill(seed * 7 + 5);
            FillObjects(fill);
            FillArea(fill);
            SetBlendPool(0x30, 0x1800, fill() % 2 ? nullptr : gArea + 0x3f0, MakeFreeList(fill, freeCount, 0x30));
            LayInterval(Obj(), fill, shifted ? Vbt(0, s1, s2) : nullptr, 0, 0, fill(), fill(), fill());
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] {
                if (deleting) result = reinterpret_cast<Fn>(fns[side])(Obj(), nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(fns[side])(Obj(), nullptr);
            });
            if (deleting) b.push_back(Rec(P(result)));
            DumpObjects(b);
            DumpBlendPool(b);
            DumpArea(b, 0x200, 0x400);
            Events(b);
            EndSide(b);
        }
        paths.Hit(shifted ? 1 : 0);
        if (deleting) {
            paths.Hit(2 + pick);
            if ((flags & 5) == 1 && !freeCount) paths.Hit(6);
        } else paths.hits[2] = paths.hits[3] = paths.hits[4] = paths.hits[5] = paths.hits[6] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], deleting ? "interval deleting destructor" : "interval destruct", seed))
            return;
    }
    paths.Check(ctx, deleting ? "interval deleting destructor" : "interval destruct");
}
DIFF_TEST(BlendInterval_Destruct, 0xa1fa50) { TestDestruct(ctx, false); }
DIFF_TEST(BlendInterval_DeletingDestructor, 0xa1fb30) { TestDestruct(ctx, true); }

// ---- the pool: an element from the free list, or from a new block; one returned ----
DIFF_TEST(BlendInterval_PoolAlloc, 0xa1fa90)
{
    using Fn = void *(__cdecl *)(uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa1fa90), &cBlendInterval::PoolAlloc};
    BlendScope scope;
    static const char *const names[] = {"from the free list", "a new block", "one element per block",
                                        "several elements", "a block list before", "element size 4",
                                        "block size not a multiple"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        static const uint32_t sizes[] = {0x30, 0x30, 4, 8, 0x14, 0x40};
        const uint32_t element = sizes[rng() % std::size(sizes)];
        const uint32_t count = 1 + (rng() % 3 ? rng() % 4 : rng() % 40);
        const uint32_t rest = rng() % 3 ? 0 : rng() % element;
        const uint32_t block = element * count + rest;
        const unsigned freeCount = rng() % 2 ? 0 : 1 + rng() % 4;
        const bool blocks = rng() % 2;
        const uint32_t size = rng() % 2 ? 0x30 : rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 5 + 1);
            FillArea(fill);
            SetBlendPool(element, block, blocks ? gArea + 0x3f0 : nullptr,
                    MakeFreeList(fill, freeCount, element < 4 ? 4 : element > 0x40 ? 0x40 : element));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](size); });
            b.push_back(Rec(P(result)));
            DumpBlendPool(b);
            if (!freeCount && gBlockCount) { // the new block: its link and each element's link
                const uint8_t *const nb = static_cast<const uint8_t *>(gBlocks[0]);
                b.push_back(Rec(Word(nb)));
                for (uint32_t i = 0; i < block / element; ++i) b.push_back(Rec(Word(nb + 4 + i * element)));
            }
            DumpArea(b, 0x200, 0x400);
            Events(b);
            EndSide(b);
        }
        paths.Hit(freeCount ? 0 : 1);
        if (!freeCount) paths.Hit(block / element == 1 ? 2 : 3);
        if (blocks && !freeCount) paths.Hit(4);
        if (element == 4 && !freeCount) paths.Hit(5);
        if (rest && !freeCount) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "interval pool alloc", seed)) return;
    }
    paths.Check(ctx, "interval pool alloc");
}

DIFF_TEST(BlendInterval_PoolFree, 0xa1fb10)
{
    using Fn = void(__cdecl *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa1fb10), &cBlendInterval::PoolFree};
    BlendScope scope;
    static const char *const names[] = {"null", "onto an empty list", "onto a list"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 3;
        const unsigned freeCount = pick == 2 ? 1 + rng() % 4 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 3 + 2);
            FillArea(fill);
            SetBlendPool(0x30, 0x1800, gArea + 0x3f0, MakeFreeList(fill, freeCount, 0x30));
            void *const element = pick ? static_cast<void *>(gArea + 0x40) : nullptr;
            Blob &b = out[side];
            Ended(b, [&] { fns[side](element); });
            DumpBlendPool(b);
            DumpArea(b, 0, 0x400);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "interval pool free", seed)) return;
    }
    paths.Check(ctx, "interval pool free");
}

// ---- the factory: a pooled, constructed interval's cIGZUnknown ----
DIFF_TEST(BlendInterval_Create, 0xa1fb70)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0xa1fb70), reinterpret_cast<Fn>(&cBlendInterval::Create)};
    BlendScope scope;
    static const char *const names[] = {"from the free list", "a new block", "a block list before"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const unsigned freeCount = rng() % 2 ? 0 : 1 + rng() % 4;
        const uint32_t block = 0x30 * (1 + rng() % 5) + (rng() % 3 ? 0 : rng() % 0x30);
        const bool blocks = rng() % 2;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 5 + 4);
            FillArea(fill);
            SetBlendPool(0x30, block, blocks ? gArea + 0x3f0 : nullptr, MakeFreeList(fill, freeCount, 0x30));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](); });
            b.push_back(Rec(P(result)));
            DumpBlendPool(b);
            if (!freeCount && gBlockCount) { // the new block: its link, the interval, the other elements' links
                const uint8_t *const nb = static_cast<const uint8_t *>(gBlocks[0]);
                b.push_back(Rec(Word(nb)));
                for (uint32_t i = 0; i < 0x30; i += 4) b.push_back(Rec(VtWord(Word(nb + 4 + i))));
                for (uint32_t i = 1; i < block / 0x30; ++i) b.push_back(Rec(Word(nb + 4 + i * 0x30)));
            }
            DumpAreaTables(b, 0x200, 0x400); // the interval when it came from the free list
            Events(b);
            EndSide(b);
        }
        paths.Hit(freeCount ? 0 : 1);
        if (!freeCount && blocks) paths.Hit(2);
        if (!svcfx::Same(ctx, out[0], out[1], "interval create", seed)) return;
    }
    paths.Check(ctx, "interval create");
}

// ---- QueryInterface (the cIGZUnknown's slot 0): the real table, or word 1 leading to a fake (its AddRef logged) ----
DIFF_TEST(BlendInterval_QueryInterface, 0xa1fc80)
{
    BlendScope scope;
    static const char *const names[] = {"iid 1", "iid of the interval", "other iid", "no out pointer",
                                        "AddRef of a fake", "face moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        static const uint32_t others[] = {0, 2, kIidInterval ^ 1, 0x4b96aa16, kIidInterval + 0x100};
        const unsigned pick = rng() % 3;
        const uint32_t riid = pick == 0 ? kIidUnknown : pick == 1 ? kIidInterval
                              : rng() % 3 ? others[rng() % std::size(others)] : rng();
        const bool noOut = rng() % 6 == 0;
        const bool fake = rng() % 3 == 0;
        const int32_t s2 = rng() % 3 ? 0 : 4 * (int32_t(rng() % 9) - 4);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            Tables(side);
            std::mt19937 fill(seed * 7 + 1);
            FillObjects(fill);
            Put(gArea, gAreaFill[0] = fill());
            const int32_t *vbt = Vbt(0, 0, s2);
            if (fake) gVbt[0][1] = int32_t(P(&gFakes[0]) - P(Obj() + 4));
            LayInterval(Obj(), fill, vbt, 0, 0, fill(), fill(), fill());
            Blob &b = out[side];
            uint32_t result = 0;
            gProbe[0] = gArea; // the out word as the AddRef'd fake sees it
            Ended(b, [&] {
                result = reinterpret_cast<QueryFn>(gVt[1][0])(Obj() + 0x20, nullptr, riid,
                                                              noOut ? nullptr : reinterpret_cast<void **>(gArea));
            });
            gProbe[0] = nullptr;
            b.push_back(result & 0xff);
            b.push_back(AreaWord(0));
            DumpObjects(b);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        if (noOut) paths.Hit(3);
        else paths.Hit(pick);
        if (fake && !noOut && pick < 2) paths.Hit(4);
        if (s2 && !noOut && pick == 1) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "interval query interface", seed)) return;
    }
    paths.Check(ctx, "interval query interface");
}

// ---- SetStart, IsConstant, AnyNegative (face slots 1, 8, 9), the face's vtordisp drawn ----
DIFF_TEST(BlendInterval_SetStart, 0xa1fce0)
{
    BlendScope scope;
    static const char *const names[] = {"vtordisp 0", "vtordisp moved", "a NaN"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const int32_t fd = DrawVd(rng);
        const uint32_t v = rng() % 5 ? DrawBits(rng, 3) : 0x7f800000u | (1 + rng() % 0x7fffffu) | Sign(rng);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            Tables(side);
            std::mt19937 fill(seed * 7 + 2);
            FillObjects(fill);
            LayInterval(Obj(), fill, nullptr, 0, fd, fill(), fill(), fill());
            FaceSlot<SetFn>(1)(FaceOf(Obj()), nullptr, v);
            DumpObjects(out[side]);
        }
        paths.Hit(fd ? 1 : 0);
        if (IsNaN(v)) paths.Hit(2);
        if (!svcfx::Same(ctx, out[0], out[1], "interval set start", seed)) return;
    }
    paths.Check(ctx, "interval set start");
}

// A pair of values for the comparisons: equal, zeros of either sign, a NaN pair, or drawn.
void DrawPair(std::mt19937 &rng, uint32_t &a, uint32_t &b)
{
    switch (rng() % 5) {
    case 0: a = b = DrawBits(rng, 3); break;
    case 1: a = Sign(rng), b = Sign(rng); break;
    case 2: a = DrawBits(rng, 2), b = 0x7fc00000u | (rng() & 0x3fffffu) | Sign(rng); break;
    default: a = DrawBits(rng, 3), b = DrawBits(rng, 3); break;
    }
    if (rng() % 2) std::swap(a, b);
}

void TestCompare(difftest::Context &ctx, unsigned slot)
{
    const char *const what = slot == 8 ? "interval is constant" : "interval any negative";
    BlendScope scope;
    static const char *const names[] = {"true", "false", "a NaN", "zeros", "vtordisp moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed * 2 + slot);
        const int32_t fd = DrawVd(rng);
        uint32_t a, b;
        DrawPair(rng, a, b);
        Blob out[2];
        uint32_t result[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            Tables(side);
            std::mt19937 fill(seed * 7 + 3);
            FillObjects(fill);
            // The fields the moved face reads are A and B too.
            LayInterval(Obj(), fill, nullptr, 0, fd, a, b, fill());
            Put(Obj() - fd + 0x10, a), Put(Obj() - fd + 0x14, b);
            NoteLaid(Obj() - fd + 0x10, 8);
            result[side] = FaceSlot<BoolFn>(slot)(FaceOf(Obj()), nullptr) & 0xff;
            out[side].push_back(result[side]);
            DumpObjects(out[side]);
        }
        paths.Hit(result[0] ? 0 : 1);
        if (IsNaN(a) || IsNaN(b)) paths.Hit(2);
        if (!(a & 0x7fffffffu) || !(b & 0x7fffffffu)) paths.Hit(3);
        if (fd) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}
DIFF_TEST(BlendInterval_IsConstant, 0xa1fc40) { TestCompare(ctx, 8); }
DIFF_TEST(BlendInterval_AnyNegative, 0xa1fc60) { TestCompare(ctx, 9); }

} // namespace
