// Differential tests for nGZSceneDBAnim::cWayPoint (lane 261119c, row AN-4a): its constructor, destructors, pool,
// factory and class id, its cIGZUnknown's QueryInterface and its face's SetPosition, GetPosition, AddItem, RemoveItem,
// FindItem and ItemBefore. Fixture: tests/anim_paths_fixture.h. Ours are the hooks' entry points (since lane 261123k, real
// C++ inheritance): the constructor's alias and cWayPointAdapters; our tables are recorded as the image's
// (PTFX_WAYPOINT_TABLES). Its own vtables' slots: tests/anim_paths_waypoint_slots.cpp.
#include "anim_paths_fixture.h"

namespace {

using namespace ptfx;
using nGZSceneDBAnim::cWayPoint;
using nGZSceneDBAnim::cWayPointAdapters;

void *Ctor(const uint8_t &entry) { return const_cast<uint8_t *>(&entry); }
template <class F> void *Adapter(F *fn) { return reinterpret_cast<void *>(fn); }

constexpr uint32_t kVbt = 0xe64534, kFaceVbt = 0xe64540, kUnknownVt = 0xe644e4, kFaceVt = 0xe644f4;
constexpr uint32_t kIidWayPoint = 0x3c1d30c7;
constexpr uint32_t kBytes = cWayPoint::kSize + 0x20; // room for moved subobjects

// A waypoint at `self`: vbptr `vbt`, refs and words drawn, vtordisps 0, the cIGZUnknown's vtable gVt[1] and the face's
// gVt[2] (copies of the image's), the interface's vbptr, the items vector `count` fakes (from `items`, drawn) and
// `room` more.
void LayWayPoint(uint8_t *self, std::mt19937 &fill, const int32_t *vbt, unsigned count, unsigned room)
{
    LayP(self + 4, vbt);
    Lay(self + 8, fill() % 4 ? fill() % 5 : fill());
    Lay(self + 0x34, 0), LayP(self + 0x38, gVt[1]);
    Lay(self + 0x3c, 0), LayP(self + 0x40, gVt[2]);
    LayP(self + 0x44, GameAddress<void>(kFaceVbt));
    unsigned picks[128];
    for (unsigned i = 0; i < count; ++i) picks[i] = fill() % 3 == 0 && i ? picks[i - 1] : fill() % 8;
    LayVector(self + 0x28, fill, count, room, 4, true, [&](unsigned i, unsigned) { return P(&gFakes[picks[i]]); });
}
// The vbtable gVbt[0], moved or not: word 1 (0x34) by 0..4 words and word 2 (0x3c) by -2..4, so that the vtordisps
// and vtables written through it stay clear of the vector (+0x28..+0x33) and inside the block.
const int32_t *WayPointVbt(std::mt19937 &rng, bool moved)
{
    int32_t *const t = const_cast<int32_t *>(ShiftedVbt(0, kVbt, 3, rng, false));
    if (moved) t[1] += 4 * int32_t(rng() % 5), t[2] += 4 * (int32_t(rng() % 7) - 2);
    return t;
}
void Tables(int)
{
    CopyVt(1, kUnknownVt, 3, 0, {});
    CopyVt(2, kFaceVt, 16, 0, {});
}

// ---- the constructor: most derived (any nonzero flag), or as a base with the real or a moved table ----
DIFF_TEST(WayPoint_Construct, 0x9f2c60)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f2c60), reinterpret_cast<Fn>(Ctor(nGZSceneDBAnim::AN_cWayPoint_Constructor))};
    PathScope scope;
    static const char *const names[] = {"most derived (1)", "most derived (other)", "a base (real table)",
                                        "a base (moved table)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 4;
        const uint32_t flag = pick == 0 ? 1 : pick == 1 ? (rng() % 2 ? 0x100u : rng() | 2) : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 3), draw(seed);
            uint8_t *const obj = PlaceObject(fill, kBytes);
            if (pick >= 2) LayP(obj + 4, WayPointVbt(draw, pick == 3));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](obj, nullptr, flag); });
            b.push_back(Rec(P(result)));
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "waypoint construct", seed)) return;
    }
    paths.Check(ctx, "waypoint construct");
}

// ---- the destructor and the deleting destructor (primary slot 0): the items released, their block freed ----
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    void *const fns[2] = {ctx.Original<void *>(deleting ? 0x9f2e40 : 0x9f2d30),
                          deleting ? Adapter(&cWayPointAdapters::DeletingDestructor) : Adapter(&cWayPointAdapters::Destruct)};
    PathScope scope;
    static const char *const names[] = {"real table", "moved table", "no items", "items", "kept (0)", "pooled (1)",
                                        "kept (4 or 5)", "other flags"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        const bool moved = rng() % 3 == 0;
        const unsigned count = rng() % 3 ? rng() % 6 : 0, room = rng() % 3;
        const unsigned pick = rng() % 4;
        const uint32_t flags = pick == 0 ? 0 : pick == 1 ? 1 : pick == 2 ? 4 + rng() % 2 : rng();
        const unsigned freeCount = rng() % 3 ? 1 + rng() % 3 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            MakeItems();
            Tables(side);
            std::mt19937 fill(seed * 7 + 5), draw(seed);
            FillArea(fill);
            SetPathPool(kWayPointPool, 0x48, 0x1000, fill() % 2 ? nullptr : gArea + 0x3f0,
                        MakeFreeList(fill, freeCount, 0x48, 0x100));
            uint8_t *const obj = PlaceObject(fill, kBytes);
            LayWayPoint(obj, fill, WayPointVbt(draw, moved), count, room);
            gProbe[0] = obj + 0x2c; // the vector's end as each Release sees it
            gProbe[1] = obj;        // and the primary vtable word
            gProbeMap = &WayPointVtWord; // our destructor's table as the image's
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] {
                if (deleting) result = reinterpret_cast<Fn>(fns[side])(obj, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(fns[side])(obj, nullptr);
            });
            gProbe[0] = gProbe[1] = nullptr, gProbeMap = nullptr;
            if (deleting) b.push_back(Rec(P(result)));
            DumpObject(b);
            DumpRefs(b);
            DumpPathPool(b, kWayPointPool);
            DumpArea(b, 0, 0x400);
            Events(b);
            EndSide(b);
        }
        paths.Hit(moved ? 1 : 0);
        paths.Hit(count ? 3 : 2);
        if (deleting) paths.Hit(4 + pick);
        else paths.hits[4] = paths.hits[5] = paths.hits[6] = paths.hits[7] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], deleting ? "waypoint deleting destructor" : "waypoint destruct", seed))
            return;
    }
    paths.Check(ctx, deleting ? "waypoint deleting destructor" : "waypoint destruct");
}
DIFF_TEST(WayPoint_Destruct, 0x9f2d30) { TestDestruct(ctx, false); }
DIFF_TEST(WayPoint_DeletingDestructor, 0x9f2e40) { TestDestruct(ctx, true); }

DIFF_TEST(WayPoint_PoolAlloc, 0x9f2da0)
{
    TestPoolAlloc(ctx, 0x9f2da0, &cWayPoint::PoolAlloc, kWayPointPool, 0x48, "waypoint pool alloc");
}
DIFF_TEST(WayPoint_PoolFree, 0x9f2e20)
{
    TestPoolFree(ctx, 0x9f2e20, &cWayPoint::PoolFree, kWayPointPool, 0x48, "waypoint pool free");
}
DIFF_TEST(WayPoint_ClassId, 0x9f2fa0) { TestClassId(ctx, 0x9f2fa0, &cWayPoint::ClassId, "waypoint class id"); }

// ---- the factory: a pooled, constructed waypoint's interface cIGZUnknown ----
DIFF_TEST(WayPoint_Create, 0x9f2f60)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9f2f60), reinterpret_cast<Fn>(&cWayPoint::Create)};
    PathScope scope;
    static const char *const names[] = {"from the free list", "a new block", "a block list before"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const unsigned freeCount = rng() % 2 ? 0 : 1 + rng() % 4;
        const uint32_t block = 0x48 * (1 + rng() % 5) + (rng() % 3 ? 0 : rng() % 0x48);
        const bool blocks = rng() % 2;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 5 + 4);
            FillArea(fill);
            SetPathPool(kWayPointPool, 0x48, block, blocks ? gArea + 0x3f0 : nullptr,
                        MakeFreeList(fill, freeCount, 0x48, 0x100));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](); });
            b.push_back(Rec(P(result)));
            DumpPathPool(b, kWayPointPool);
            if (!freeCount && gBlockCount) { // the new block: its link, the waypoint, the other elements' links
                const uint8_t *const nb = static_cast<const uint8_t *>(gBlocks[0]);
                b.push_back(Rec(Word(nb)));
                for (uint32_t i = 0; i < 0x48; i += 4) b.push_back(Rec(WayPointVtWord(Word(nb + 4 + i))));
                for (uint32_t i = 1; i < block / 0x48; ++i) b.push_back(Rec(Word(nb + 4 + i * 0x48)));
            }
            DumpAreaTables(b, 0, 0x400); // a waypoint built from the free list: our tables as the image's
            Events(b);
            EndSide(b);
        }
        paths.Hit(freeCount ? 0 : 1);
        if (!freeCount && blocks) paths.Hit(2);
        if (!svcfx::Same(ctx, out[0], out[1], "waypoint create", seed)) return;
    }
    paths.Check(ctx, "waypoint create");
}

// ---- QueryInterface: the real cIGZUnknown (the image's AddRef), or word 1 leading to a fake (its AddRef logged) ----
DIFF_TEST(WayPoint_QueryInterface, 0x9f3090)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f3090), [](void *self, void *, uint32_t riid, void **ppv) -> uint32_t {
                           return cWayPointAdapters::QueryInterface(self, nullptr, riid, ppv);
                       }};
    PathScope scope;
    static const char *const names[] = {"iid 1", "iid of the waypoint", "other iid", "no out pointer",
                                        "AddRef of a fake", "face moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        static const uint32_t others[] = {0, 2, kIidWayPoint ^ 1, 0x3c3878c7, kIidWayPoint + 0x100};
        const unsigned pick = rng() % 3;
        const uint32_t riid = pick == 0 ? 1 : pick == 1 ? kIidWayPoint
                              : rng() % 3 ? others[rng() % std::size(others)] : rng();
        const bool noOut = rng() % 6 == 0, fake = rng() % 3 == 0;
        const int32_t s2 = rng() % 3 ? 0 : 4 * (int32_t(rng() % 9) - 4);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            Tables(side);
            std::mt19937 fill(seed * 7 + 1), draw(seed);
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, kBytes);
            int32_t *const vbt = const_cast<int32_t *>(WayPointVbt(draw, false));
            vbt[2] += s2;
            if (fake) vbt[1] = int32_t(P(&gFakes[0]) - P(obj + 4));
            LayWayPoint(obj, fill, vbt, 0, 0);
            Blob &b = out[side];
            uint32_t result = 0;
            gProbe[0] = gArea; // the out word as the AddRef'd fake sees it
            Ended(b, [&] { result = fns[side](obj + 0x38, nullptr, riid, noOut ? nullptr : reinterpret_cast<void **>(gArea)); });
            gProbe[0] = nullptr;
            b.push_back(result & 0xff);
            b.push_back(AreaWord(0));
            DumpObject(b);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        if (noOut) paths.Hit(3);
        else paths.Hit(pick);
        if (fake && !noOut && pick < 2) paths.Hit(4);
        if (s2 && !noOut && pick == 1) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "waypoint query interface", seed)) return;
    }
    paths.Check(ctx, "waypoint query interface");
}

// ---- SetPosition and GetPosition: twelve bytes (NaN payloads kept), overlapping the object or not ----
DIFF_TEST(WayPoint_SetPosition, 0x9f3200)
{
    // The getter returns its out pointer (eax, compared); the setter's eax is not a result.
    using Fn = void *(__fastcall *)(void *, void *, void *);
    PathScope scope;
    for (int get = 0; get < 2; ++get) {
        const Fn getOurs = [](void *self, void *, void *out) -> void * {
            return cWayPointAdapters::GetPosition(self, nullptr, static_cast<float *>(out));
        };
        const Fn setOurs = [](void *self, void *, void *in) -> void * {
            cWayPointAdapters::SetPosition(self, nullptr, static_cast<const uint32_t *>(in));
            return nullptr;
        };
        const Fn fns[2] = {ctx.Original<Fn>(get ? 0x9f3070 : 0x9f3200), get ? getOurs : setOurs};
        static const char *const names[] = {"apart", "overlapping"};
        Paths<std::size(names)> paths{names};
        for (uint32_t seed = 0; seed < 300; ++seed) {
            std::mt19937 rng(seed * 2 + get);
            const bool overlap = rng() % 4 == 0;
            const int32_t at = overlap ? 0x10 + 4 * (int32_t(rng() % 5) - 2) : 0;
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                StartSide();
                std::mt19937 fill(seed * 7 + 2);
                FillArea(fill);
                uint8_t *const obj = PlaceObject(fill, kBytes);
                for (int i = 0; i < 3; ++i) Lay(obj + 0x10 + 4 * i, EdgeBits(fill)), Put(gArea + 4 * i, EdgeBits(fill));
                blfx::gAreaFill[0] = Word(gArea), blfx::gAreaFill[1] = Word(gArea + 4), blfx::gAreaFill[2] = Word(gArea + 8);
                void *const p = overlap ? static_cast<void *>(obj + at) : gArea;
                Blob &b = out[side];
                void *returned = nullptr;
                Ended(b, [&] { returned = fns[side](obj + 0x40, nullptr, p); });
                if (get) b.push_back(returned == p ? 1u : uint32_t(uintptr_t(returned)));
                DumpObject(b);
                DumpArea(b, 0, 0x10);
                if (overlap) b.push_back(Word(obj + at)), b.push_back(Word(obj + at + 4)), b.push_back(Word(obj + at + 8));
                Events(b);
                EndSide(b);
            }
            paths.Hit(overlap);
            if (!svcfx::Same(ctx, out[0], out[1], get ? "waypoint get position" : "waypoint set position", seed)) return;
        }
        paths.Check(ctx, get ? "waypoint get position" : "waypoint set position");
    }
}

// ---- AddItem: appended (in place or by growing; a failed growth unwinds), then the item told the face ----
DIFF_TEST(WayPoint_AddItem, 0x9f2e80)
{
    using Fn = void(__fastcall *)(void *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f2e80),
                       [](void *self, void *, void *item) {
                           cWayPointAdapters::AddItem(self, nullptr, static_cast<nGZSceneDBAnim::cIPathData *>(item));
                       }};
    PathScope scope;
    static const char *const names[] = {"in place", "grown", "grown from empty", "growth fails", "the item throws",
                                        "already held", "face moved", "many items"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = rng() % 5 == 0 ? 40 + rng() % 30 : rng() % 6, room = rng() % 2 ? 0 : rng() % 3;
        const unsigned failAt = room == 0 && rng() % 4 == 0 ? 1 : 0, throwAt = rng() % 6 == 0 ? 1 : 0;
        const bool moved = rng() % 4 == 0;
        Blob out[2];
        bool held = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            MakeItems();
            Tables(side);
            std::mt19937 fill(seed * 7 + 3), draw(seed);
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, kBytes);
            LayWayPoint(obj, fill, WayPointVbt(draw, moved), count, room);
            Fake *const item = &gFakes[fill() % 9];
            held = false;
            for (uint32_t p = Word(obj + 0x28); p && p < Word(obj + 0x2c); p += 4) held |= Word(Ptr(p)) == P(item);
            gFailAt = int(failAt), gThrowAt = throwAt;
            gProbe[0] = obj + 0x2c, gProbe[1] = obj + 0x28; // the vector as the item sees it
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0x40, nullptr, item); });
            gProbe[0] = gProbe[1] = nullptr;
            DumpObject(b);
            DumpVector(b, obj + 0x28, true);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        if (failAt) paths.Hit(3);
        else paths.Hit(room ? 0 : count ? 1 : 2);
        if (throwAt && !failAt) paths.Hit(4);
        if (held) paths.Hit(5);
        if (moved) paths.Hit(6);
        if (count >= 40) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "waypoint add item", seed)) return;
    }
    paths.Check(ctx, "waypoint add item");
}

// ---- RemoveItem: the item told null, then erased (later items copied down, the last released) ----
DIFF_TEST(WayPoint_RemoveItem, 0x9f30f0)
{
    using Fn = void(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f30f0),
                       [](void *self, void *, uint32_t i) { cWayPointAdapters::RemoveItem(self, nullptr, i); }};
    PathScope scope;
    static const char *const names[] = {"the first", "the last", "in the middle", "the only one", "the item throws",
                                        "neighbours alike", "many items"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = rng() % 6 == 0 ? 40 + rng() % 20 : 1 + rng() % 6, room = rng() % 3;
        const uint32_t index = rng() % 3 == 0 ? 0 : rng() % 3 == 0 ? count - 1 : rng() % count;
        const unsigned throwAt = rng() % 8 == 0 ? 1 : 0;
        Blob out[2];
        bool alike = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            MakeItems();
            Tables(side);
            std::mt19937 fill(seed * 7 + 4), draw(seed);
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, kBytes);
            LayWayPoint(obj, fill, WayPointVbt(draw, false), count, room);
            alike = false;
            for (uint32_t p = Word(obj + 0x28) + 4; p < Word(obj + 0x2c); p += 4) alike |= Word(Ptr(p)) == Word(Ptr(p - 4));
            gThrowAt = throwAt;
            gProbe[0] = obj + 0x2c;
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0x40, nullptr, index); });
            gProbe[0] = nullptr;
            DumpObject(b);
            DumpVector(b, obj + 0x28, true);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(count == 1 ? 3 : index == 0 ? 0 : index == count - 1 ? 1 : 2);
        if (throwAt) paths.Hit(4);
        if (alike) paths.Hit(5);
        if (count >= 40) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "waypoint remove item", seed)) return;
    }
    paths.Check(ctx, "waypoint remove item");
}

// ---- FindItem: the first slot holding the pointer, or -1 ----
DIFF_TEST(WayPoint_FindItem, 0x9f3030)
{
    using Fn = int32_t(__fastcall *)(void *, void *, const void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f3030),
                       [](void *self, void *, const void *item) {
                           return cWayPointAdapters::FindItem(self, nullptr, static_cast<const nGZSceneDBAnim::cIPathData *>(item));
                       }};
    PathScope scope;
    static const char *const names[] = {"found first", "found later", "not found", "empty", "null sought"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = rng() % 5 == 0 ? 0 : 1 + rng() % 8;
        const unsigned which = rng() % 10;
        Blob out[2];
        int32_t result = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            MakeItems();
            std::mt19937 fill(seed * 7 + 6), draw(seed);
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, kBytes);
            LayWayPoint(obj, fill, WayPointVbt(draw, false), count, fill() % 3);
            const void *const sought = which == 9 ? nullptr : &gFakes[which];
            Blob &b = out[side];
            Ended(b, [&] { result = fns[side](obj + 0x40, nullptr, sought); });
            b.push_back(uint32_t(result));
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(!count ? 3 : result == 0 ? 0 : result > 0 ? 1 : 2);
        if (which == 9) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "waypoint find item", seed)) return;
    }
    paths.Check(ctx, "waypoint find item", 30);
}

// ---- ItemBefore: through the face's own slots 15 (the count) and 12 (an item); each item's float (slot 5, wider
// than a float on the x87 stack, narrowed by the x87 rounding) against the value ----
int32_t gCount = 0;
uint32_t gValues[64]; // per index: the item's float bits (the double near it drawn per index too)
double gWide[64];
int32_t __fastcall CountStub(void *self, void *)
{
    Ev(evStub), Ev(15), Ev(Rec(P(self)));
    return gCount;
}
void *__fastcall ItemAtStub(void *self, void *, int32_t i)
{
    Ev(evStub), Ev(12), Ev(Rec(P(self))), Ev(uint32_t(i));
    Fake &f = gFakes[uint32_t(i) % 8];
    SetWide(f, gWide[uint32_t(i) % 64]);
    return &f;
}

DIFF_TEST(WayPoint_ItemBefore, 0x9f2fc0)
{
    using Fn = int32_t(__fastcall *)(void *, void *, uint32_t, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f2fc0), [](void *self, void *, uint32_t v, int32_t start) {
                           return cWayPointAdapters::ItemBefore(self, nullptr, std::bit_cast<float>(v), start);
                       }};
    PathScope scope;
    static const char *const names[] = {"found", "none", "start past the count", "negative start", "count 2^31 and up",
                                        "a NaN value", "a NaN item", "an exact tie", "face moved"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        Rounding rounding(mode.rc, mode.pc == difftest::X87Pc::Bits53 ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc);
        for (uint32_t seed = 0; seed < 200; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const unsigned kind = rng() % 12;
            gCount = kind == 0 ? int32_t(0x80000000u + rng() % 3) : kind == 1 ? -int32_t(rng() % 3) : int32_t(rng() % 12);
            const int32_t start = rng() % 5 == 0 ? -int32_t(1 + rng() % 3) : rng() % 6 == 0 ? gCount + int32_t(rng() % 3)
                                                                                         : int32_t(rng() % 4);
            const uint32_t value = rng() % 6 ? PlainBits(rng) : EdgeBits(rng);
            bool nanItem = false, tie = false;
            for (unsigned i = 0; i < 64; ++i) {
                gValues[i] = rng() % 5 == 0 ? value : rng() % 8 ? PlainBits(rng) : EdgeBits(rng);
                gWide[i] = WideNear(rng, gValues[i]);
                if (int32_t(i) >= start && int32_t(i) < gCount) nanItem |= IsNaN(gValues[i]), tie |= gValues[i] == value;
            }
            const bool moved = rng() % 5 == 0;
            Blob out[2];
            int32_t result = 0;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                StartSide();
                MakeItems();
                Tables(side);
                gVt[2][12] = reinterpret_cast<void *>(&ItemAtStub), gVt[2][15] = reinterpret_cast<void *>(&CountStub);
                std::mt19937 fill(seed * 7 + 8), draw(seed);
                FillArea(fill);
                uint8_t *const obj = PlaceObject(fill, kBytes);
                const int32_t *const vbt = WayPointVbt(draw, moved);
                LayWayPoint(obj, fill, vbt, 0, 0);
                LayP(obj + 4 + vbt[2], gVt[2]); // the face as reached again (moved: elsewhere in the object)
                Blob &b = out[side];
                Ended(b, [&] { result = fns[side](obj + 0x40, nullptr, value, start); });
                b.push_back(uint32_t(result));
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            paths.Hit(result == gCount - 1 ? 1 : 0);
            if (start >= gCount && gCount > 0) paths.Hit(2);
            if (start < 0 && gCount > 0) paths.Hit(3);
            if (gCount < 0 && uint32_t(gCount) >= 0x80000000u && kind == 0) paths.Hit(4);
            if (IsNaN(value)) paths.Hit(5);
            if (nanItem) paths.Hit(6);
            if (tie) paths.Hit(7);
            if (moved) paths.Hit(8);
            if (!svcfx::Same(ctx, out[0], out[1], "waypoint item before", seed)) return;
        }
    }
    paths.Check(ctx, "waypoint item before");
}

} // namespace
