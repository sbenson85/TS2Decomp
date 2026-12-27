// The block pools' tables (src/rz/RZBlockPool.*): our compiler lays the four tables, the game's 0xda3c68 / 0xda3c74 /
// 0xda3c80 / 0xda3c8c being their pairs (tests/vt_pairs.cpp). Checked here: each image slot is the RVA we name, the
// hook of that RVA installs our region slot, and our tables hold _purecall for the abstract bases' slots (the image's
// being the library's 0x8261ba) and our overrides for the pools'. The pools' behaviour is RZBlockPool_*
// (tests/rz_block_pool.cpp); RZBlockPool_Constructors below checks the table word each constructor stores.
#include "difftest.h"
#include "game/game.h"
#include "hook/hooks.h"
#include "rz/RZBlockPool.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <random>

extern "C" int __cdecl _purecall();

namespace {

constexpr uint32_t kPurecall = 0x8261ba; // the image's _purecall (library)

const HookSpec *HookAt(uint32_t rva)
{
    for (const HookSpec *h : RegisteredHooks())
        if (h->rva == rva) return h;
    return nullptr;
}

// A pool object's leading words, either side's.
struct PoolWords {
    const void *vtable;
    struct {
        void *head;
        uint32_t size;
    } partial, full;
    uint32_t nextUnit;
    void *current;
    void *parent; // the small pool only
};

} // namespace

DIFF_TEST(RZBlockPool_Tables, 0xda3c74)
{
    using A = cRZSlabAllocatorAdapters;
    const uint32_t base = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress<void>(0)));
    const struct {
        const char *name;
        uint32_t rva;            // the image's table
        const void *const *ours; // ours
        uint32_t slots[2];       // the image's entries
        const void *hooks[2];    // what the hooks of those entries install (null: the base's pure slots)
    } tables[] = {
        {"large base", kRZSlabAllocatorLargeBaseVTable, static_cast<const void *const *>(A::LargeBaseVTable()), {kPurecall, kPurecall}, {}},
        {"large", kRZSlabAllocatorLargeVTable, static_cast<const void *const *>(A::LargeVTable()), {0x1be007, 0x1be216},
         {reinterpret_cast<const void *>(&A::LargeNewRegion), reinterpret_cast<const void *>(&A::LargeReleaseRegion)}},
        {"small base", kRZSlabAllocatorSmallBaseVTable, static_cast<const void *const *>(A::SmallBaseVTable()), {kPurecall, kPurecall}, {}},
        {"small", kRZSlabAllocatorSmallVTable, static_cast<const void *const *>(A::SmallVTable()), {0x1be01e, 0x1be22a},
         {reinterpret_cast<const void *>(&A::SmallNewRegion), reinterpret_cast<const void *>(&A::SmallReleaseRegion)}},
    };
    for (const auto &t : tables) {
        const uint32_t *image = GameAddress<uint32_t>(t.rva);
        ++ctx.cases;
        if (!vtpair::IsTableOf(t.ours, vtpair::Side::Ours, t.rva)) ctx.Fail("%s: our table is not the pair of %x", t.name, t.rva);
        for (int i = 0; i < 2; ++i) {
            ++ctx.cases;
            if (image[i] - base != t.slots[i]) ctx.Fail("%s slot %d: the image's entry is %x", t.name, i, image[i] - base);
            if (t.slots[i] == kPurecall) {
                if (t.ours[i] != reinterpret_cast<const void *>(&_purecall)) ctx.Fail("%s slot %d: not _purecall", t.name, i);
                continue;
            }
            const HookSpec *h = HookAt(t.slots[i]);
            if (!h) ctx.Fail("%s slot %d: %x is not hooked", t.name, i, t.slots[i]);
            else if (h->replacement != t.hooks[i]) ctx.Fail("%s slot %d: the hook of %x installs another function", t.name, i, t.slots[i]);
        }
    }
    // The pools and their lock are the image's cells in this build.
    const struct {
        const void *owned;
        uint32_t rva;
    } cells[] = {{&ts2_rva_10cb088, 0x10cb088}, {&ts2_rva_10cb08c, 0x10cb08c}, {&ts2_rva_10cb090, 0x10cb090}};
    for (const auto &c : cells) {
        ++ctx.cases;
        if (c.owned != ctx.image.At(c.rva)) ctx.Fail("cell %x: the owned static is at %p, the image's at %p", c.rva, c.owned, ctx.image.At(c.rva));
    }
}

// The three constructors (0x1bdd0e, 0x1bdce5, 0x1bdd4e) on each side, on the same random 0x20-byte object: the table
// word each stores (paired: the game's on the original side, ours on our side), the parent, the search position, and
// the two maps (empty: size 0, a head whose links point at itself; mCurrent is the partial map's head). Our side runs
// the functions the hook rows install. The maps' heads are freed afterwards (the process heap, both sides' allocator).
DIFF_TEST(RZBlockPool_Constructors, 0x1bdd0e)
{
    using Ctor0 = void *(__thiscall *)(void *);
    using Ctor1 = void *(__thiscall *)(void *, void *);
    const Ctor0 base = ctx.Original<Ctor0>(0x1bdd0e), smallBase = ctx.Original<Ctor0>(0x1bdce5);
    const Ctor1 smallCtor = ctx.Original<Ctor1>(0x1bdd4e);
    const auto ourBase = reinterpret_cast<Ctor0>(const_cast<uint8_t *>(&cRZSlabAllocatorLargeBase_Constructor));
    const auto ourSmallBase = reinterpret_cast<Ctor0>(const_cast<uint8_t *>(&cRZSlabAllocatorSmallBase_Constructor));
    const auto ourSmall = reinterpret_cast<Ctor1>(const_cast<uint8_t *>(&cRZSlabAllocatorSmall_Constructor));
    // The game tables each stores: the bases' (0xda3c68, 0xda3c80), and the small pool's 0xda3c8c.
    const uint32_t kTables[3] = {kRZSlabAllocatorLargeBaseVTable, kRZSlabAllocatorSmallBaseVTable, kRZSlabAllocatorSmallVTable};
    std::mt19937 rng(0xb10c);
    for (int run = 0; run < 60; ++run) {
        const int which = run % 3;
        alignas(4) uint8_t a[0x20], b[0x20];
        for (uint8_t &x : a) x = static_cast<uint8_t>(rng());
        std::memcpy(b, a, sizeof(a));
        void *parent = reinterpret_cast<void *>(static_cast<uintptr_t>(rng()));
        void *ra = which == 0 ? base(a) : which == 1 ? smallBase(a) : smallCtor(a, parent);
        void *rb = which == 0 ? ourBase(b) : which == 1 ? ourSmallBase(b) : ourSmall(b, parent);
        ++ctx.cases;
        if (ra != a || rb != b) ctx.Fail("constructor %d: returns", which);
        const auto *pa = reinterpret_cast<const PoolWords *>(a), *pb = reinterpret_cast<const PoolWords *>(b);
        if (!vtpair::Same(pa->vtable, pb->vtable)) ctx.Fail("constructor %d: table word %p / %p", which, pa->vtable, pb->vtable);
        if (!vtpair::IsTableOf(pa->vtable, vtpair::Side::Original, kTables[which])) ctx.Fail("constructor %d: not table %x", which, kTables[which]);
        if (pa->nextUnit != pb->nextUnit || pa->parent != pb->parent) ctx.Fail("constructor %d: next / parent", which);
        if (pa->partial.size != 0 || pb->partial.size != 0 || pa->full.size != 0 || pb->full.size != 0) ctx.Fail("constructor %d: map sizes", which);
        if (pa->current != pa->partial.head || pb->current != pb->partial.head)
            ctx.Fail("constructor %d: the search does not start at the partial map's head", which);
        for (const PoolWords *p : {pa, pb}) {
            HeapFree(GetProcessHeap(), 0, p->partial.head);
            HeapFree(GetProcessHeap(), 0, p->full.head);
        }
    }
}
