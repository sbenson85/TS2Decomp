// Differential tests for nGZSceneDBAnim::cPathStrategyLinear and cPathStrategyInPlace (lane 261119d, row AN-4b),
// part 2 of tests/anim_paths_strategy.cpp: their constructors, destructors, factories, class ids and QueryInterface
// (and the base's), their face's slots 0 (Prepare) and 5-8. Fixture: tests/anim_paths_fixture.h.
//   - the face's slots are called through this file's copy of the kind's face vtable (the image's vtordisp thunks on
//     the original side, our bodies behind the same adjustment on ours);
//   - the item, its waypoint and the cIPath are scripted fakes (path slots 8, 9, 13, 16, 24; waypoint 3, 5, 6, 7, 8,
//     12, 15) logging what each sees, changed between calls by the case's mutations; one test lays our real cPath.
#include "anim_paths_fixture.h"
#include "rz/StaticGetters.h"
#include "sg/cPathStrategyInPlace.h"
#include "sg/cPathStrategyLinear.h"

namespace {

using namespace ptfx;
using namespace nGZSceneDBAnim;

using CtorFn = void *(__fastcall *)(void *, void *, uint32_t);
using VoidFn = void(__fastcall *)(void *, void *);
using MakeFn = void *(__cdecl *)();
using QueryFn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
using SlotFn = uint32_t(__fastcall *)(void *, void *, void *, uint32_t, float *);
using PrepareFn = void(__fastcall *)(void *, void *, void *);

// The two kinds: the image's RVAs and tables, and ours.
struct Kind {
    const char *name;
    uint32_t ctor, dtor, deleting, create, classId, instance, query, position, direction, prepare;
    uint32_t faceVt, vbt, global, iid;
    CtorFn ourCtor;
    VoidFn ourDtor;
    CtorFn ourDeleting;
    MakeFn ourCreate, ourInstance;
    uint32_t(__cdecl *ourClassId)();
    QueryFn ourQuery;
    SlotFn ourPosition, ourDirection;
    PrepareFn ourPrepare;
};
// Ours: the hook rows' entry points (the compiler's constructor by its alias, the adapters).
template <class C, class A> Kind MakeKind(const char *name, const uint8_t *ctor, std::initializer_list<uint32_t> r)
{
    const uint32_t *const v = r.begin();
    return {name, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], v[12], C::kIid,
            reinterpret_cast<CtorFn>(const_cast<uint8_t *>(ctor)),
            [](void *s, void *) { A::Destruct(static_cast<C *>(s), nullptr); },
            [](void *s, void *, uint32_t f) -> void * { return A::DeletingDestructor(static_cast<C *>(s), nullptr, f); },
            [] { return static_cast<void *>(C::Create()); }, [] { return static_cast<void *>(C::GetInstance()); },
            &C::ClassId,
            [](void *s, void *, uint32_t riid, void **ppv) -> uint32_t {
                return A::QueryInterface(s, nullptr, riid, ppv) ? 1u : 0u;
            },
            [](void *s, void *, void *item, uint32_t t, float *out) -> uint32_t {
                return A::Position(blfx::Adjust(s), nullptr, item, Float(t), out) ? 1u : 0u;
            },
            [](void *s, void *, void *item, uint32_t t, float *out) -> uint32_t {
                return A::Direction(blfx::Adjust(s), nullptr, item, Float(t), out) ? 1u : 0u;
            },
            [](void *s, void *, void *path) { A::Prepare(blfx::Adjust(s), nullptr, path); }};
}
const Kind kKinds[2] = {
    MakeKind<cPathStrategyLinear, cPathStrategyLinearAdapters>(
        "linear", &AN_cPathStrategyLinear_Constructor,
        {0x9f3230, 0x9f32e0, 0x9f3330, 0x9f3360, 0x9f3380, 0x9f3390, 0x9f3730, 0x9f35f0, 0x9f3490, 0x9f3790, 0xe645dc,
         0xe64600, 0x10f5d04}),
    MakeKind<cPathStrategyInPlace, cPathStrategyInPlaceAdapters>(
        "in place", &AN_cPathStrategyInPlace_Constructor,
        {0x9f4f60, 0x9f5010, 0x9f5060, 0x9f5080, 0x9f50a0, 0x9f50b0, 0x9f52d0, 0x9f5260, 0x9f5130, 0x9f5330, 0xe6478c,
         0xe647b0, 0x10f5d0c})};

uint32_t __fastcall OurSecond(void *s, void *, void *item, uint32_t t, float *out)
{
    return cPathStrategyAdapters::ZeroSecondDerivative(blfx::Adjust(s), nullptr, item, Float(t), out) ? 1u : 0u;
}
uint32_t __fastcall OurSize(void *s, void *, void *item, uint32_t t, float *out)
{
    return cPathStrategyAdapters::ZeroCurvature(blfx::Adjust(s), nullptr, item, Float(t), out) ? 1u : 0u;
}

// Both singletons' globals, restored after the test; a case sets the one it tests.
struct KindScope : PathScope {
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    uint32_t globals[2] = {*GameAddress<uint32_t>(0x10f5d04), *GameAddress<uint32_t>(0x10f5d0c)};
    ~KindScope() { *GameAddress<uint32_t>(0x10f5d04) = globals[0], *GameAddress<uint32_t>(0x10f5d0c) = globals[1]; }
};
uint32_t &Global(const Kind &k) { return *GameAddress<uint32_t>(k.global); }

// The kind's face vtable copy (gVt[3]): the image's entries, ours on our side for slots 0 and 5-8.
void KindFace(const Kind &k, int side)
{
    CopyVt(3, k.faceVt, 9, side, {{0, reinterpret_cast<void *>(k.ourPrepare)}, {5, reinterpret_cast<void *>(k.ourPosition)},
                                  {6, reinterpret_cast<void *>(k.ourDirection)}, {7, reinterpret_cast<void *>(&OurSecond)},
                                  {8, reinterpret_cast<void *>(&OurSize)}});
}

// The object's vbtable gVbt[0]: the kind's words, or (moved) words 1 and 2 elsewhere in the object, apart from each
// other and from the vbptr (a constructor storing over its own vbptr would read junk on both sides).
const int32_t *KindVbt(const Kind &k, std::mt19937 &draw, bool moved)
{
    int32_t *const t = const_cast<int32_t *>(ShiftedVbt(0, k.vbt, 4, draw, false));
    if (moved) {
        do t[1] = 0xc + 4 * int32_t(draw() % 5), t[2] = 0x14 + 4 * (int32_t(draw() % 7) - 2);
        while (t[1] == t[2]);
    }
    return t;
}

// ---- the constructor (most derived or not, the vbtable moved), Destruct and the deleting destructor ----
void TestLifetime(difftest::Context &ctx, unsigned which, unsigned kind)
{
    static const char *const kWhat[] = {"kind construct", "kind destruct", "kind deleting destructor"};
    KindScope scope;
    static const char *const names[] = {"most derived", "a base", "vbtable moved", "flag 1"};
    static const char *const others[] = {"global the object", "global other", "vbtable moved", "flag 1"};
    Paths<std::size(names)> paths{which == 0 ? names : others};
    const Kind &k = kKinds[kind];
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed + which * 7000 + kind * 300);
        const uint32_t arg = which == 0 ? (rng() % 2 ? 0 : rng() % 2 ? 1 : rng()) : rng() % 3 ? rng() % 2 : rng();
        const bool moved = rng() % 3 == 0, globalSelf = rng() % 2;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 3), draw(seed * 3 + 1);
            StartSide();
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, 0x40, which == 2 ? nullptr : gObj);
            LayP(obj + 4, KindVbt(k, draw, moved));
            Global(k) = globalSelf ? P(obj) : Drawn(draw());
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] {
                if (which == 0) result = (side ? k.ourCtor : ctx.Original<CtorFn>(k.ctor))(obj, nullptr, arg);
                else if (which == 1) (side ? k.ourDtor : ctx.Original<VoidFn>(k.dtor))(obj, nullptr);
                else result = (side ? k.ourDeleting : ctx.Original<CtorFn>(k.deleting))(obj, nullptr, arg);
            });
            b.push_back(Rec(P(result)));
            b.push_back(Rec(Global(k)));
            if (which != 2 || !(arg & 1)) DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(which == 0 ? (arg ? 0 : 1) : globalSelf ? 0 : 1);
        if (moved) paths.Hit(2);
        if (which != 2 || arg & 1) paths.Hit(3);
        if (!svcfx::Same(ctx, out[0], out[1], kWhat[which], seed)) return;
    }
    paths.Check(ctx, kWhat[which]);
}
DIFF_TEST(StrategyLinear_Construct, 0x9f3230) { TestLifetime(ctx, 0, 0); }
DIFF_TEST(StrategyLinear_Destruct, 0x9f32e0) { TestLifetime(ctx, 1, 0); }
DIFF_TEST(StrategyLinear_DeletingDestructor, 0x9f3330) { TestLifetime(ctx, 2, 0); }
DIFF_TEST(StrategyInPlace_Construct, 0x9f4f60) { TestLifetime(ctx, 0, 1); }
DIFF_TEST(StrategyInPlace_Destruct, 0x9f5010) { TestLifetime(ctx, 1, 1); }
DIFF_TEST(StrategyInPlace_DeletingDestructor, 0x9f5060) { TestLifetime(ctx, 2, 1); }

// ---- GetInstance and Create: the global's object, or a new one (most derived) set there; bad_alloc ----
void TestInstance(difftest::Context &ctx, bool create, unsigned kind)
{
    const char *const what = create ? "kind create" : "kind get instance";
    KindScope scope;
    static const char *const names[] = {"already made", "made", "allocation fails"};
    Paths<std::size(names)> paths{names};
    const Kind &k = kKinds[kind];
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed + create * 5000 + kind * 200);
        const unsigned pick = rng() % 3; // 0 set, 1 made, 2 fails
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 5), draw(seed);
            StartSide();
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, 0x40, gObj);
            LayP(obj + 4, KindVbt(k, draw, draw() % 2));
            Global(k) = pick == 0 ? P(obj) : 0;
            gFailAt = pick == 2 ? 1 : 0;
            Blob &b = out[side];
            void *result = nullptr;
            const MakeFn fn = create ? (side ? k.ourCreate : ctx.Original<MakeFn>(k.create))
                                     : (side ? k.ourInstance : ctx.Original<MakeFn>(k.instance));
            Ended(b, [&] { result = fn(); });
            b.push_back(Rec(P(result)));
            b.push_back(Rec(Global(k)));
            if (gBlockCount)
                for (uint32_t i = 0; i < 0x24; i += 4) b.push_back(Rec(StrategyVtWord(Word(static_cast<uint8_t *>(gBlocks[0]) + i))));
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}
DIFF_TEST(StrategyLinear_GetInstance, 0x9f3390) { TestInstance(ctx, false, 0); }
DIFF_TEST(StrategyLinear_Create, 0x9f3360) { TestInstance(ctx, true, 0); }
DIFF_TEST(StrategyInPlace_GetInstance, 0x9f50b0) { TestInstance(ctx, false, 1); }
DIFF_TEST(StrategyInPlace_Create, 0x9f5080) { TestInstance(ctx, true, 1); }
DIFF_TEST(StrategyLinear_ClassId, 0x9f3380) { TestClassId(ctx, 0x9f3380, &cPathStrategyLinear::ClassId, "linear class id"); }
DIFF_TEST(StrategyInPlace_ClassId, 0x9f50a0) { TestClassId(ctx, 0x9f50a0, &cPathStrategyInPlace::ClassId, "in place class id"); }

// ---- QueryInterface (this = the cIGZUnknown at +0x10): the kinds' (their iid, else the base's) and the base's ----
// iid 1 the cIGZUnknown (vbtable word 1), the strategy's the face (word 2), the kind's the kind interface (word 3); the
// object AddRef'd through word 1 (the image's AddRef on the laid unknown, or a fake's).
uint32_t __fastcall OurBaseQuery(void *self, void *, uint32_t riid, void **ppv)
{
    return cPathStrategyAdapters::QueryInterface(self, nullptr, riid, ppv) ? 1u : 0u;
}
void TestQuery(difftest::Context &ctx, int which) // 0, 1 the kinds, 2 the base
{
    static const char *const kWhat[] = {"linear query interface", "in place query interface", "base query interface"};
    KindScope scope;
    static const char *const names[] = {"iid 1", "iid of the strategy", "iid of the kind", "other iid", "no out pointer",
                                        "AddRef of a fake", "vbtable moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed * 3 + uint32_t(which));
        const Kind &k = kKinds[which == 2 ? seed % 2 : which];
        const uint32_t others[] = {0, 2, 0xbc1e2fea ^ 1, k.iid ^ 0x80000000u, kKinds[1 - seed % 2].iid, 0xfc1d06a9};
        const unsigned pick = rng() % 4;
        const uint32_t riid = pick == 0 ? 1 : pick == 1 ? 0xbc1e2fea : pick == 2 ? k.iid
                                                       : rng() % 4 ? others[rng() % std::size(others)] : rng();
        const bool noOut = rng() % 7 == 0, fake = rng() % 3 != 0, moved = rng() % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1), draw(seed);
            StartSide();
            FillArea(fill);
            CopyVt(1, k.faceVt - 0x10, 3, 0, {}); // the kind's cIGZUnknown table
            uint8_t *const obj = PlaceObject(fill, 0x40, gObj);
            int32_t *const vbt = const_cast<int32_t *>(ShiftedVbt(0, k.vbt, 4, draw, false));
            if (moved) vbt[2] += 4 * int32_t(1 + draw() % 4), vbt[3] += 4 * int32_t(1 + draw() % 4);
            if (fake) vbt[1] = int32_t(P(&gFakes[1]) - P(obj + 4));
            LayP(obj + 4, vbt);
            Lay(obj + 8, draw() % 5);
            Lay(obj + 0xc, 0), LayP(obj + 0x10, gVt[1]); // the unknown's vtordisp (its AddRef thunk reads it)
            Blob &b = out[side];
            uint32_t result = 0;
            gProbe[0] = gArea;
            const QueryFn fn = which == 2 ? (side ? &OurBaseQuery : ctx.Original<QueryFn>(0xa28530))
                                          : side ? k.ourQuery : ctx.Original<QueryFn>(k.query);
            Ended(b, [&] { result = fn(obj + 0x10, nullptr, riid, noOut ? nullptr : reinterpret_cast<void **>(gArea)); });
            gProbe[0] = nullptr;
            b.push_back(result & 0xff);
            b.push_back(AreaWord(0));
            DumpObject(b);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        if (noOut) paths.Hit(4);
        else paths.Hit(pick == 3 ? 3 : pick);
        if (fake && !noOut && pick < 3) paths.Hit(5);
        if (moved && !noOut) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], kWhat[which], seed)) return;
    }
    paths.Check(ctx, kWhat[which]);
}
DIFF_TEST(StrategyLinear_QueryInterface, 0x9f3730) { TestQuery(ctx, 0); }
DIFF_TEST(StrategyInPlace_QueryInterface, 0x9f52d0) { TestQuery(ctx, 1); }
DIFF_TEST(Strategy_QueryInterface, 0xa28530) { TestQuery(ctx, 2); }

// ---- the face's slots 5-8: (item, along, out) -> whether answered ----
// Fakes: the path 0 (16 the count, 9 positions, 13 a waypoint's index), the waypoints 1 and 3 (7 the path, 8 the
// position: gPosSeq), the item 2 (4 its waypoint, asked twice).
constexpr unsigned kPath = 0, kWp = 1, kItem = 2, kWp2 = 3;
std::mt19937 gMut;
unsigned gMutRate = 0;
int32_t DrawIndex(std::mt19937 &rng, int32_t count)
{
    const int32_t picks[] = {-1, 0, 1, 2, int32_t(uint32_t(count) - 2u), int32_t(uint32_t(count) - 1u), count, INT32_MIN,
                             INT32_MAX, int32_t(rng() % 40)};
    return picks[rng() % std::size(picks)];
}
void MutateSlots()
{
    if (!gMutRate || gMut() % gMutRate) return;
    switch (gMut() % 5) {
    case 0: gFakes[kItem].ret[4] = gMut() % 3 ? P(&gFakes[gMut() % 2 ? kWp : kWp2]) : 0; break;
    case 1: gFakes[kPath].ret[16] = uint32_t(DrawCount(gMut)); break;
    case 2: gFakes[kPath].ret[13] = uint32_t(DrawIndex(gMut, int32_t(gFakes[kPath].ret[16]))); break;
    case 3: gPathPos[gMut() % 64][gMut() % 3] = DrawBits(gMut); break;
    default: gPosSeq[gMut() % 64][gMut() % 3] = DrawBits(gMut); break;
    }
}
uint32_t DrawAlong(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return Sign(rng);
    case 1: return Bits(1.0f);
    case 2: return NaNBits(rng);
    case 3: return Bits(float(rng() % 1001) / 1000.0f);
    default: return DrawBits(rng);
    }
}

void TestSlot(difftest::Context &ctx, unsigned slot, int which) // which: a kind, or -1 both alternately
{
    static const char *const kWhat[] = {"", "", "", "", "", "kind position", "kind direction", "kind second derivative",
                                        "kind curvature size"};
    const char *const what = kWhat[slot];
    KindScope scope;
    static const char *const names[] = {"no item", "no waypoint", "no path", "count below 2", "answered", "index last or past",
                                        "index before the last", "2^31 or more", "own buffer", "MXCSR differs", "a throw",
                                        "zero step", "along outside 0 to 1"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < 100; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes) + slot * 1000 + uint32_t(which + 1) * 20000);
            const Kind &k = kKinds[which >= 0 ? which : seed % 2];
            const unsigned sseRc = SseRc(rng, mode);
            Rounding rounding(mode.rc, sseRc);
            const unsigned chain = rng() % 10; // 0 no item, 1 no waypoint, 2 no path, else whole
            const int32_t count = DrawCount(rng), index = DrawIndex(rng, count);
            const uint32_t along = DrawAlong(rng);
            const bool away = rng() % 4 == 0, zero = rng() % 5 == 0;
            const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % 6 : 0;
            const unsigned mutRate = rng() % 4 ? 0 : 3;
            Blob out[2];
            int how = 0;
            uint32_t answered = 0;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 13), pos(seed * 5 + 4);
                StartSide();
                FillArea(fill);
                KindFace(k, side);
                DrawPathPositions(pos);
                DrawPositions(pos);
                if (zero) std::memcpy(gPathPos[uint32_t(index + 1) % 64], gPathPos[uint32_t(index) % 64], 12);
                Fake &path = gFakes[kPath], &item = gFakes[kItem];
                path.Set(16, "", uint32_t(count));
                path.table[9] = reinterpret_cast<void *>(&PathPosition);
                path.Set(13, "p", uint32_t(index));
                for (const unsigned w : {kWp, kWp2}) {
                    gFakes[w].Set(7, "", chain == 2 ? 0 : P(&path));
                    gFakes[w].table[8] = reinterpret_cast<void *>(&WpGetPosition);
                }
                item.Set(4, "", chain == 1 ? 0 : P(&gFakes[kWp]));
                gPosN = 0, gPosCalls = 0, gAway = gPosAway = away, gThrowAt = throwAt;
                gMut.seed(seed), gMutRate = mutRate, gMutate = &MutateSlots;
                uint8_t *const obj = PlaceObject(fill, 0x40, gObj);
                Lay(obj + 0x14, 0), LayP(obj + 0x18, gVt[3]);
                float *const at = reinterpret_cast<float *>(gArea + 0x40);
                gProbe[0] = at, gProbe[1] = at + 2;
                Blob &b = out[side];
                const SlotFn fn = reinterpret_cast<SlotFn>(gVt[3][slot]);
                uint32_t result = 0;
                how = Ended(b, [&] { result = fn(obj + 0x18, nullptr, chain == 0 ? nullptr : &item, along, at); });
                gProbe[0] = gProbe[1] = nullptr, gMutate = nullptr;
                answered = result & 0xff;
                b.push_back(answered);
                DumpArea(b, 0x30, 0x60);
                DumpArea(b, 0x380, 0x390);
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            if (chain < 3) paths.Hit(chain);
            else if (count < 2) paths.Hit(3);
            if (how == 0 && answered) paths.Hit(4);
            const int32_t last = int32_t(uint32_t(count) - 1u);
            if (chain >= 3) paths.Hit(index < last ? 6 : 5);
            if (chain >= 3 && uint32_t(count) >= 0x80000000u) paths.Hit(7);
            if (away && chain >= 3) paths.Hit(8);
            if (sseRc != mode.rc) paths.Hit(9);
            if (how == 1) paths.Hit(10);
            if (zero && chain >= 3) paths.Hit(11);
            const float a = Float(along);
            if (!(a >= 0.0f && a <= 1.0f)) paths.Hit(12);
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
    }
    paths.Check(ctx, what);
}
DIFF_TEST(StrategyLinear_Position, 0x9f35f0) { TestSlot(ctx, 5, 0); }
DIFF_TEST(StrategyLinear_Direction, 0x9f3490) { TestSlot(ctx, 6, 0); }
DIFF_TEST(StrategyInPlace_Position, 0x9f5260) { TestSlot(ctx, 5, 1); }
DIFF_TEST(StrategyInPlace_Direction, 0x9f5130) { TestSlot(ctx, 6, 1); }
DIFF_TEST(StrategyKind_SecondDerivative, 0x9f3420) { TestSlot(ctx, 7, -1); }
DIFF_TEST(StrategyKind_CurvatureSize, 0x9f36e0) { TestSlot(ctx, 8, -1); }

// ---- Prepare (face slot 0): each waypoint's path data found (its first item's QI) or made (the framework), its start
// and segment set, the waypoint's time with Linear ----
// Fakes: the path 9 (24 prepared, 16 the count, 8 the waypoint by index: 0..2, throwing after 70 calls), waypoints 0..2
// counted on 5..7 (15 the item count word[0], 6 a removal, 12 the item: 10 or 8, 5 an add, 3 the time, 8 positions),
// the items' cIGZUnknowns 11 (10's) and 8 (its own): slot 0 the QI; 11 is the framework (slot 3 GetClassObject). The
// data objects at gArea + 0x200 (found) and + 0x210 (made): vbtables gVbt[2] and [3], cIGZUnknowns 3 and 8, face 4.
constexpr unsigned kPrepPath = 9, kItemA = 10, kItemB = 8;
constexpr uint32_t kDataQ = 0x200, kDataN = 0x210;
std::mt19937 gPrep;
unsigned gWayPointCalls = 0, gRemovals = 0, gFound = 0, gMade = 0;
uint32_t PrepWayPoint(Fake *, unsigned, const uint32_t *a)
{
    if (++gWayPointCalls > 70) throw 7;
    return P(&gFakes[a[0] % 3]);
}
uint32_t ItemCount(Fake *self, unsigned, const uint32_t *) { return self->word[0]; }
uint32_t RemoveItem(Fake *self, unsigned, const uint32_t *)
{
    if (++gRemovals > 40) throw 8;
    --self->word[0];
    return 0;
}
// The QI: the found data, null or nothing written; the answer drawn (junk above the low byte).
uint32_t ItemQuery(Fake *, unsigned, const uint32_t *a)
{
    void **const out = static_cast<void **>(Ptr(a[1]));
    const unsigned pick = gPrep() % 4;
    if (pick < 2) *out = gArea + kDataQ;
    else if (pick == 2) *out = nullptr;
    const uint32_t answer = gPrep() % 3 ? 1 : gPrep() & ~0xffu;
    if (pick < 2 && answer) ++gFound;
    return answer;
}
uint32_t MakeData(Fake *, unsigned, const uint32_t *a)
{
    ++gMade;
    *static_cast<void **>(Ptr(a[2])) = gArea + kDataN;
    return 1;
}
void MutatePrepare()
{
    if (!gMutRate || gMut() % gMutRate) return;
    switch (gMut() % 3) {
    case 0: gFakes[gMut() % 3].word[0] = gMut() % 3; break;
    case 1: gFakes[gMut() % 3].ret[12] = P(&gFakes[gMut() % 2 ? kItemA : kItemB]); break;
    default: gPosSeq[gMut() % 64][gMut() % 3] = DrawBits(gMut); break;
    }
}
void LayData(uint32_t at, unsigned t, unsigned unknown)
{
    gVbt[t][0] = 0, gVbt[t][1] = int32_t(P(&gFakes[unknown]) - P(gArea + at));
    gVbt[t][2] = int32_t(P(&gFakes[4]) - P(gArea + at)), gVbt[t][3] = 0;
    PutP(gArea + at, gVbt[t]);
}
void MakePrepareFakes(std::mt19937 &rng, int32_t count, uint32_t prepared)
{
    const int32_t kinds[kPathWayPoints] = {};
    MakePathFakes(kinds);
    Fake &path = gFakes[kPrepPath];
    path.Set(24, "", prepared);
    path.Set(16, "", uint32_t(count));
    path.Set(8, "d", 0, &PrepWayPoint);
    for (unsigned i = 0; i < 3; ++i) {
        Fake &w = gFakes[i];
        w.word[0] = rng() % 4 ? rng() % 3 : rng() % 2 ? 0x80000000u : 0xffffffffu;
        w.Set(15, "", 0, &ItemCount);
        w.Set(6, "d", 0, &RemoveItem);
        w.Set(12, "d", P(&gFakes[rng() % 3 ? kItemA : kItemB]));
        w.Set(5, "p");
        w.Set(3, "d");
    }
    gFakes[11].Set(0, "dp", 0, &ItemQuery);
    gFakes[kItemB].Set(0, "dp", 0, &ItemQuery);
    gFakes[11].Set(3, "ddp", 1, &MakeData);
    for (const unsigned u : {3u, kItemB}) {
        gFakes[u].Set(1, ""), gFakes[u].Set(2, "");
        gFakes[u].noThrow[1] = gFakes[u].noThrow[2] = true;
    }
    Fake &face = gFakes[4];
    face.Set(1, "d"), face.Set(2, ""), face.Set(3, "dd");
    face.noThrow[1] = face.noThrow[2] = false;
    LayData(kDataQ, 2, 3), LayData(kDataN, 3, kItemB);
    gWayPointCalls = gRemovals = gFound = gMade = 0;
}

void TestPrepare(difftest::Context &ctx, unsigned kind)
{
    const char *const what = kind ? "in place prepare" : "linear prepare";
    KindScope scope;
    static const char *const names[] = {"no path", "prepared", "no waypoints", "one waypoint", "segments", "data found",
                                        "data made", "items removed", "own position buffer", "a throw", "2^31 or more",
                                        "MXCSR differs"};
    Paths<std::size(names)> paths{names};
    const Kind &k = kKinds[kind];
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < 90; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes) + kind * 9000);
            const unsigned sseRc = SseRc(rng, mode);
            Rounding rounding(mode.rc, sseRc);
            const bool noPath = rng() % 12 == 0;
            const uint32_t prepared = rng() % 8 == 0 ? 1 + (rng() & ~0xffu) : rng() & ~0xffu;
            const int32_t counts[] = {0, 1, 2, 3, 3, 4, 5, 6, -1, INT32_MIN, INT32_MAX, int32_t(0x80000003u)};
            const int32_t count = counts[rng() % std::size(counts)];
            const bool away = rng() % 4 == 0;
            const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % 30 : 0;
            const unsigned mutRate = rng() % 4 ? 0 : 4;
            Blob out[2];
            int how = 0;
            unsigned found = 0, made = 0, removed = 0;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 17), pos(seed * 5 + 2), fakes(seed * 11 + 1);
                StartSide();
                FillArea(fill);
                KindFace(k, side);
                DrawPositions(pos);
                MakePrepareFakes(fakes, count, prepared);
                gPrep.seed(seed * 13 + 5);
                gPosAway = away, gThrowAt = throwAt;
                gMut.seed(seed), gMutRate = mutRate, gMutate = &MutatePrepare;
                uint8_t *const obj = PlaceObject(fill, 0x40, gObj);
                Lay(obj + 0x14, 0), LayP(obj + 0x18, gVt[3]);
                Blob &b = out[side];
                const PrepareFn fn = reinterpret_cast<PrepareFn>(gVt[3][0]);
                how = Ended(b, [&] { fn(obj + 0x18, nullptr, noPath ? nullptr : &gFakes[kPrepPath]); });
                gMutate = nullptr;
                if (side == 0) found = gFound, made = gMade, removed = gRemovals;
                DumpArea(b, kDataQ - 0x10, kDataN + 0x10);
                DumpRefs(b);
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            if (noPath) paths.Hit(0);
            else if (prepared & 0xff) paths.Hit(1);
            else if (count <= 0) paths.Hit(2);
            else if (count == 1) paths.Hit(3);
            else paths.Hit(4);
            const bool runs = !noPath && !(prepared & 0xff) && count > 0;
            if (found) paths.Hit(5);
            if (made) paths.Hit(6);
            if (removed) paths.Hit(7);
            if (away && runs && count > 1) paths.Hit(8);
            if (how == 1) paths.Hit(9);
            if (uint32_t(count) >= 0x80000000u || count == INT32_MAX) paths.Hit(10);
            if (sseRc != mode.rc) paths.Hit(11);
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
    }
    paths.Check(ctx, what);
}
DIFF_TEST(StrategyLinear_Prepare, 0x9f3790) { TestPrepare(ctx, 0); }
DIFF_TEST(StrategyInPlace_Prepare, 0x9f5330) { TestPrepare(ctx, 1); }

} // namespace
