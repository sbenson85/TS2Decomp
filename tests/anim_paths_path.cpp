// Differential tests for nGZSceneDBAnim::cPath (lane 261119c, row AN-4a), part 1: its constructor, destructors,
// factory and class id, its cIGZUnknown's QueryInterface and its face's AddWayPoint, InsertWayPoint, RemoveWayPoint,
// RemoveAll, SetPosition, SetStrategy and Prepare. Part 2 (the queries): tests/anim_paths_path_find.cpp. Fixture:
// tests/anim_paths_fixture.h (the cPath section). The bodies are called directly.
#include "anim_paths_fixture.h"
#include "rz/StaticGetters.h"

namespace {

using namespace ptfx;

struct PathTestScope : PathScope {
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
};

void DrawKinds(std::mt19937 &rng, int32_t (&kinds)[kPathWayPoints])
{
    static const int32_t kKinds[] = {1, 1, 0, 2, -1, 3};
    for (int32_t &k : kinds) k = kKinds[rng() % std::size(kKinds)];
}
void Start(std::mt19937 &fill)
{
    StartSide();
    int32_t kinds[kPathWayPoints];
    DrawKinds(fill, kinds);
    MakePathFakes(kinds);
    PathTables();
}

// ---- the constructor: most derived (any nonzero flag), or as a base with the real or a moved table ----
DIFF_TEST(Path_Construct, 0x9f5630)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f5630), reinterpret_cast<Fn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cPath_Constructor))};
    PathTestScope scope;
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
            uint8_t *const obj = PlaceObject(fill, kPathBytes);
            if (pick >= 2) LayP(obj + 4, PathVbt(draw, pick == 3));
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](obj, nullptr, flag); });
            b.push_back(Rec(P(result)));
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], "path construct", seed)) return;
    }
    paths.Check(ctx, "path construct");
}

// ---- the destructors: every waypoint removed (the image's face slots 3, 16 and 2, as the class's vtable is back),
// the strategy released, the vector freed; the deleting one frees the object with flag 1 ----
// The strategy's release (its cIGZUnknown's slot 2) storing a strategy into the path again, once: the member's own
// release that follows then sees it.
uint8_t *gReSetAt = nullptr;
uint32_t ReSetStrategy(Fake *self, unsigned, const uint32_t *)
{
    if (gReSetAt) {
        const uint32_t strategy = P(&gFakes[kStrategy]);
        std::memcpy(gReSetAt, &strategy, 4);
        gReSetAt = nullptr;
    }
    return uint32_t(--self->refs);
}

void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    void *const fns[2] = {ctx.Original<void *>(deleting ? 0x9f57c0 : 0x9f5700),
                          deleting ? static_cast<void *>(OurPath().face[0][0])
                                   : const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cPath_Destructor)};
    PathTestScope scope;
    static const char *const names[] = {"real table", "moved table", "no waypoints", "waypoints", "a strategy",
                                        "no strategy", "kept (0)", "freed (1)", "other flags", "re-set by its release"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed * 2 + deleting);
        const bool moved = rng() % 3 == 0, strategy = rng() % 2;
        const unsigned count = rng() % 3 ? rng() % 6 : rng() % 5 == 0 ? 40 + rng() % 10 : 0, room = rng() % 3;
        const unsigned pick = rng() % 3;
        const uint32_t flags = pick == 0 ? 0 : pick == 1 ? 1 : rng() | 2;
        const bool reset = strategy && rng() % 4 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 5), draw(seed);
            Start(fill);
            uint8_t *const obj = PlaceObject(fill, kPathBytes);
            LayPath(obj, fill, PathVbt(draw, moved), count, room, strategy ? &gFakes[kStrategy] : nullptr);
            if (reset) gFakes[kFramework].handler[2] = &ReSetStrategy, gReSetAt = obj + 0x18;
            gProbe[0] = obj + 0x10, gProbe[1] = obj + 0x18; // the vector's end and the strategy as each call sees them
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] {
                if (deleting) result = reinterpret_cast<Fn>(fns[side])(obj, nullptr, flags);
                else reinterpret_cast<void(__fastcall *)(void *, void *)>(fns[side])(obj, nullptr);
            });
            gProbe[0] = gProbe[1] = nullptr;
            gReSetAt = nullptr;
            if (deleting) b.push_back(Rec(P(result)));
            if (!deleting || !(flags & 1)) DumpObject(b);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(moved ? 1 : 0);
        paths.Hit(count ? 3 : 2);
        paths.Hit(strategy ? 4 : 5);
        if (reset) paths.Hit(9);
        if (deleting) paths.Hit(6 + pick);
        else paths.hits[6] = paths.hits[7] = paths.hits[8] = 40;
        if (!svcfx::Same(ctx, out[0], out[1], deleting ? "path deleting destructor" : "path destruct", seed)) return;
    }
    paths.Check(ctx, deleting ? "path deleting destructor" : "path destruct");
}
DIFF_TEST(Path_Destruct, 0x9f5700) { TestDestruct(ctx, false); }
DIFF_TEST(Path_DeletingDestructor, 0x9f57c0) { TestDestruct(ctx, true); }

DIFF_TEST(Path_ClassId, 0x9f5a20) { TestClassId(ctx, 0x9f5a20, &cPath::ClassId, "path class id"); }

// ---- the factory: a constructed path's interface cIGZUnknown, or bad_alloc from operator new ----
DIFF_TEST(Path_Create, 0x9f59a0)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9f59a0), []() -> void * { return cPath::Create(); }};
    PathTestScope scope;
    static const char *const names[] = {"made", "allocation fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        const bool fail = seed % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            gFailAt = fail ? 1 : 0;
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] { result = fns[side](); });
            b.push_back(Rec(P(result)));
            if (gBlockCount)
                for (uint32_t i = 0; i < cPath::kSize; i += 4) { // the flag word's padding (+0x1d) not written
                    const uint32_t w = Word(static_cast<uint8_t *>(gBlocks[0]) + i);
                    b.push_back(i == 0x1c ? w & 0xff : Rec(PathVtWord(w)));
                }
            Events(b);
            EndSide(b);
        }
        paths.Hit(fail);
        if (!svcfx::Same(ctx, out[0], out[1], "path create", seed)) return;
    }
    paths.Check(ctx, "path create");
}

// ---- QueryInterface: the real cIGZUnknown (the image's AddRef), or word 1 leading to a fake (its AddRef logged) ----
DIFF_TEST(Path_QueryInterface, 0x9f6150)
{
    using Fn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f6150), reinterpret_cast<Fn>(OurPath().face[1][0])};
    PathTestScope scope;
    static const char *const names[] = {"iid 1", "iid of the path", "other iid", "no out pointer", "AddRef of a fake",
                                        "face moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        static const uint32_t others[] = {0, 2, kIidPath ^ 1, 0x3c1d30c7, kIidPath + 0x100};
        const unsigned pick = rng() % 3;
        const uint32_t riid = pick == 0 ? 1 : pick == 1 ? kIidPath : rng() % 3 ? others[rng() % std::size(others)] : rng();
        const bool noOut = rng() % 6 == 0, fake = rng() % 3 == 0;
        // the face moved (LayPath gives it the face's table): clear of the cIGZUnknown at +0x24
        const int32_t s2 = rng() % 3 ? 0 : rng() % 5 == 0 ? -16 : 4 * int32_t(1 + rng() % 4);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1), draw(seed);
            Start(fill);
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, kPathBytes);
            int32_t *const vbt = const_cast<int32_t *>(PathVbt(draw, false));
            vbt[2] += s2;
            if (fake) vbt[1] = int32_t(P(&gFakes[kPathWayPoints]) - P(obj + 4)); // a plain cIGZUnknown fake
            LayPath(obj, fill, vbt, 0, 0, nullptr);
            Blob &b = out[side];
            uint32_t result = 0;
            gProbe[0] = gArea; // the out word as the AddRef'd fake sees it
            Ended(b, [&] { result = fns[side](obj + 0x24, nullptr, riid, noOut ? nullptr : reinterpret_cast<void **>(gArea)); });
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
        if (!svcfx::Same(ctx, out[0], out[1], "path query interface", seed)) return;
    }
    paths.Check(ctx, "path query interface");
}

// ---- AddWayPoint and InsertWayPoint: a waypoint from the framework (counted by a local), stored (in place or by
// growing; a failed growth unwinds), told the path, position, kind and word; the flag cleared ----
void TestAdd(difftest::Context &ctx, bool insert)
{
    using AddFn = void(__fastcall *)(void *, void *, const uint32_t *, uint32_t, uint32_t);
    using InsertFn = void(__fastcall *)(void *, void *, const uint32_t *, int32_t, uint32_t, uint32_t);
    const AddFn adds[2] = {ctx.Original<AddFn>(0x9f5800),
                           OurFace<AddFn>(0)};
    const InsertFn inserts[2] = {ctx.Original<InsertFn>(0x9f5cc0),
                                 OurFace<InsertFn>(1)};
    PathTestScope scope;
    static const char *const names[] = {"in place", "grown", "grown from empty", "growth fails", "a call throws",
                                        "already held", "face moved", "many waypoints", "at the start", "at the end"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed * 2 + insert);
        const unsigned count = rng() % 5 == 0 ? 40 + rng() % 30 : rng() % 6, room = rng() % 2 ? 0 : rng() % 3;
        const unsigned failAt = room == 0 && rng() % 4 == 0 ? 1 : 0, throwAt = rng() % 5 == 0 ? 1 + rng() % 5 : 0;
        const bool moved = rng() % 4 == 0;
        const int32_t at = rng() % 3 == 0 ? 0 : rng() % 3 == 0 ? int32_t(count) : int32_t(rng() % (count + 1));
        const uint32_t kind = rng() % 3 ? rng() % 3 : rng(), word = rng();
        Blob out[2];
        bool held = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 3), draw(seed);
            Start(fill);
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, kPathBytes);
            LayPath(obj, fill, PathVbt(draw, moved), count, room, fill() % 2 ? &gFakes[kStrategy] : nullptr);
            gNewWayPoint = fill() % kPathWayPoints;
            held = false;
            for (uint32_t p = Word(obj + 0xc); p && p < Word(obj + 0x10); p += 4)
                held |= Word(Ptr(p)) == P(WayPointFake(gNewWayPoint));
            gFailAt = int(failAt), gThrowAt = throwAt;
            gProbe[0] = obj + 0x10, gProbe[1] = obj + 0x1c; // the vector's end and the flag as each call sees them
            Blob &b = out[side];
            const uint32_t *const position = reinterpret_cast<const uint32_t *>(gArea + 0x20);
            Ended(b, [&] {
                if (insert) inserts[side](obj + 0x2c, nullptr, position, at, kind, word);
                else adds[side](obj + 0x2c, nullptr, position, kind, word);
            });
            gProbe[0] = gProbe[1] = nullptr;
            DumpObject(b);
            DumpVector(b, obj + 0xc, true);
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
        if (!insert) paths.hits[8] = paths.hits[9] = 40;
        else if (at == 0) paths.Hit(8);
        else if (at == int32_t(count)) paths.Hit(9);
        if (!svcfx::Same(ctx, out[0], out[1], insert ? "path insert waypoint" : "path add waypoint", seed)) return;
    }
    paths.Check(ctx, insert ? "path insert waypoint" : "path add waypoint");
}
DIFF_TEST(Path_AddWayPoint, 0x9f5800) { TestAdd(ctx, false); }
DIFF_TEST(Path_InsertWayPoint, 0x9f5cc0) { TestAdd(ctx, true); }

// ---- RemoveWayPoint: the waypoint told no path, then erased (later ones copied down, the last released) ----
DIFF_TEST(Path_RemoveWayPoint, 0x9f6230)
{
    using Fn = void(__fastcall *)(void *, void *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f6230),
                       OurFace<Fn>(2)};
    PathTestScope scope;
    static const char *const names[] = {"the first", "the last", "in the middle", "the only one", "the waypoint throws",
                                        "neighbours alike", "many waypoints"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = rng() % 6 == 0 ? 40 + rng() % 20 : 1 + rng() % 6, room = rng() % 3;
        const int32_t index = int32_t(rng() % 3 == 0 ? 0 : rng() % 3 == 0 ? count - 1 : rng() % count);
        const unsigned throwAt = rng() % 8 == 0 ? 1 : 0;
        Blob out[2];
        bool alike = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 4), draw(seed);
            Start(fill);
            uint8_t *const obj = PlaceObject(fill, kPathBytes);
            LayPath(obj, fill, PathVbt(draw, false), count, room, nullptr);
            alike = false;
            for (uint32_t p = Word(obj + 0xc) + 4; p < Word(obj + 0x10); p += 4) alike |= Word(Ptr(p)) == Word(Ptr(p - 4));
            gThrowAt = throwAt;
            gProbe[0] = obj + 0x10, gProbe[1] = obj + 0x1c;
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0x2c, nullptr, index); });
            gProbe[0] = gProbe[1] = nullptr;
            DumpObject(b);
            DumpVector(b, obj + 0xc, true);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(count == 1 ? 3 : index == 0 ? 0 : index == int32_t(count) - 1 ? 1 : 2);
        if (throwAt) paths.Hit(4);
        if (alike) paths.Hit(5);
        if (count >= 40) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "path remove waypoint", seed)) return;
    }
    paths.Check(ctx, "path remove waypoint");
}

// ---- RemoveAll: from the last, the face's own slot 2 per index (the count its slot 16, read once, signed) ----
DIFF_TEST(Path_RemoveAll, 0x9f61e0)
{
    using Fn = void(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f61e0), OurFace<Fn>(3)};
    PathTestScope scope;
    static const char *const names[] = {"none", "some", "negative count", "count 2^31 (ended by a throw)",
                                        "count above 2^31", "face moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const unsigned kind = rng() % 8;
        const int32_t count = kind == 0 ? 0 : kind == 1 ? -int32_t(1 + rng() % 3) : kind == 2 ? INT32_MIN
                              : kind == 3 ? int32_t(0x80000001u + rng() % 3) : int32_t(1 + rng() % 50);
        const bool moved = rng() % 4 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 2), draw(seed);
            Start(fill);
            gCount = count;
            uint8_t *const obj = PlaceObject(fill, kPathBytes);
            LayPath(obj, fill, PathVbt(draw, moved), 0, 0, nullptr);
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0x2c, nullptr); });
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(kind == 0 ? 0 : kind == 1 ? 2 : kind == 2 ? 3 : kind == 3 ? 4 : 1);
        if (moved) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "path remove all", seed)) return;
    }
    paths.Check(ctx, "path remove all");
}

// ---- SetPosition, SetStrategy and Prepare: the flag cleared (set by Prepare) ----
DIFF_TEST(Path_SetPosition, 0x9f6370)
{
    using Fn = void(__fastcall *)(void *, void *, int32_t, const uint32_t *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f6370), OurFace<Fn>(4)};
    PathTestScope scope;
    static const char *const names[] = {"the first", "a later one", "the waypoint throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = 1 + rng() % 8;
        const int32_t index = int32_t(rng() % 3 ? rng() % count : 0);
        const unsigned throwAt = rng() % 6 == 0 ? 1 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 6), draw(seed);
            Start(fill);
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, kPathBytes);
            LayPath(obj, fill, PathVbt(draw, false), count, fill() % 3, nullptr);
            gThrowAt = throwAt;
            gProbe[0] = obj + 0x1c;
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0x2c, nullptr, index, reinterpret_cast<const uint32_t *>(gArea + 0x30)); });
            gProbe[0] = nullptr;
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(throwAt ? 2 : index ? 1 : 0);
        if (!svcfx::Same(ctx, out[0], out[1], "path set position", seed)) return;
    }
    paths.Check(ctx, "path set position");
}

DIFF_TEST(Path_SetStrategy, 0x9f6320)
{
    using Fn = void(__fastcall *)(void *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f6320),
                       OurFace<Fn>(5)};
    PathTestScope scope;
    static const char *const names[] = {"the same", "null to one", "one to null", "one to another", "AddRef throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        Fake *const choices[] = {nullptr, &gFakes[kStrategy], &gFakes[2]};
        const unsigned o = rng() % 3, n = rng() % 3;
        const bool throwing = n && o != n && rng() % 5 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 7), draw(seed);
            Start(fill);
            if (throwing) gFakes[n == 1 ? kFramework : kPathWayPoints + 2].noThrow[1] = false, gThrowAt = 1;
            uint8_t *const obj = PlaceObject(fill, kPathBytes);
            LayPath(obj, fill, PathVbt(draw, false), 0, 0, choices[o]);
            gProbe[0] = obj + 0x18, gProbe[1] = obj + 0x1c;
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0x2c, nullptr, choices[n]); });
            gProbe[0] = gProbe[1] = nullptr;
            DumpObject(b);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(throwing ? 4 : o == n ? 0 : !o ? 1 : !n ? 2 : 3);
        if (!svcfx::Same(ctx, out[0], out[1], "path set strategy", seed)) return;
    }
    paths.Check(ctx, "path set strategy");
}

DIFF_TEST(Path_Prepare, 0x9f63a0)
{
    using Fn = void(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f63a0), OurFace<Fn>(6)};
    PathTestScope scope;
    static const char *const names[] = {"prepared already", "no strategy", "told", "face moved", "the strategy throws"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 rng(seed);
        const bool strategy = rng() % 4, moved = rng() % 4 == 0, throwing = rng() % 4 == 0;
        Blob out[2];
        uint32_t flag = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 8), draw(seed);
            Start(fill);
            gThrowAt = throwing ? 1 : 0;
            uint8_t *const obj = PlaceObject(fill, kPathBytes);
            LayPath(obj, fill, PathVbt(draw, moved), 0, 0, strategy ? &gFakes[kStrategy] : nullptr);
            flag = Word(obj + 0x1c) & 0xff;
            gProbe[0] = obj + 0x1c;
            Blob &b = out[side];
            Ended(b, [&] { fns[side](obj + 0x2c, nullptr); });
            gProbe[0] = nullptr;
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(flag ? 0 : !strategy ? 1 : throwing ? 4 : 2);
        if (moved && !flag && strategy) paths.Hit(3);
        if (!svcfx::Same(ctx, out[0], out[1], "path prepare", seed)) return;
    }
    paths.Check(ctx, "path prepare");
}

} // namespace
