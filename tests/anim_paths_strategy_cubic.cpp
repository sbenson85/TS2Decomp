// Differential tests for nGZSceneDBAnim::cPathStrategyCubic (lane 261119f, row AN-4c): its constructor, destructors,
// factory, instance getter, class id, QueryInterface and its face's slots 5-8 (Prepare: tests/
// anim_paths_cubic_prepare.cpp). Fixture: tests/anim_paths_fixture.h.
//   - the face's slots are called through this file's copy of the face vtable 0xe646cc (the image's vtordisp thunks on
//     the original side, our bodies behind the same adjustment on ours), this = the face at +0x24;
//   - the item is a scripted fake (its QI for cIPathDataCubic drawn: the data, null or nothing, answers with junk above
//     the low byte), the data a fake whose cIGZUnknown is another fake, its slot 1 (the axis records) logged, throwing
//     on request and changed between calls; one case in eight uses our real cPathDataCubic (its records laid).
#include "anim_paths_fixture.h"
#include "rz/StaticGetters.h"
#include "sg/cPathStrategyCubic.h"

#include <cfloat>
#include <cmath>
#include <new>

namespace {

using namespace ptfx;
using namespace nGZSceneDBAnim;

using CtorFn = void *(__fastcall *)(void *, void *, uint32_t);
using VoidFn = void(__fastcall *)(void *, void *);
using MakeFn = void *(__cdecl *)();
using QueryFn = uint32_t(__fastcall *)(void *, void *, uint32_t, void **);
using SlotFn = uint32_t(__fastcall *)(void *, void *, void *, uint32_t, float *);

constexpr uint32_t kGlobal = 0x10f5d08, kVbt = 0xe646f0, kFaceVt = 0xe646cc, kUnknownVt = 0xe646bc;

struct CubicScope : PathScope {
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    uint32_t global = *GameAddress<uint32_t>(kGlobal);
    ~CubicScope() { *GameAddress<uint32_t>(kGlobal) = global; }
};
uint32_t &Global() { return *GameAddress<uint32_t>(kGlobal); }

// Ours: the hook rows' adapters, behind the vtordisp adjustment the image's thunks make.
using A = cPathStrategyCubicAdapters;
uint32_t __fastcall OurPosition(void *s, void *, void *item, uint32_t t, float *out) { return A::Position(blfx::Adjust(s), nullptr, item, Float(t), out); }
uint32_t __fastcall OurDirection(void *s, void *, void *item, uint32_t t, float *out) { return A::Direction(blfx::Adjust(s), nullptr, item, Float(t), out); }
uint32_t __fastcall OurSecond(void *s, void *, void *item, uint32_t t, float *out) { return A::SecondDerivative(blfx::Adjust(s), nullptr, item, Float(t), out); }
uint32_t __fastcall OurCurvature(void *s, void *, void *item, uint32_t t, float *out) { return A::Curvature(blfx::Adjust(s), nullptr, item, Float(t), out); }

// The face vtable copy (gVt[3]): the image's entries, ours on our side for slots 5-8.
void CubicFace(int side)
{
    CopyVt(3, kFaceVt, 9, side, {{5, reinterpret_cast<void *>(&OurPosition)}, {6, reinterpret_cast<void *>(&OurDirection)},
                                 {7, reinterpret_cast<void *>(&OurSecond)}, {8, reinterpret_cast<void *>(&OurCurvature)}});
}

// The object's vbtable gVbt[0]: the class's words, or (moved) words 1 and 2 elsewhere past the vector (+0xc..+0x17),
// apart from each other.
const int32_t *CubicVbt(std::mt19937 &draw, bool moved)
{
    int32_t *const t = const_cast<int32_t *>(ShiftedVbt(0, kVbt, 4, draw, false));
    if (moved) {
        do t[1] = 0x1c + 4 * int32_t(draw() % 9), t[2] = 0x1c + 4 * int32_t(draw() % 9);
        while (t[1] == t[2]);
        t[1] -= 4, t[2] -= 4; // relative to the vbptr at +4
    }
    return t;
}

// The vector at +0xc: up to 5 elements, the item fakes 0..5 or null, room drawn.
void LayWayPoints(uint8_t *obj, std::mt19937 &fill, std::mt19937 &draw)
{
    const unsigned count = draw() % 3 ? draw() % 6 : 0, room = draw() % 3;
    uint32_t words[8];
    for (unsigned i = 0; i < count; ++i) words[i] = draw() % 5 ? P(&gFakes[draw() % 6]) : 0;
    LayVector(obj + 0xc, fill, count, room, 4, true, [&](unsigned i, unsigned) { return words[i]; });
}

// ---- the constructor (most derived or not, the vbtable moved), Destruct and the deleting destructor ----
void TestLifetime(difftest::Context &ctx, unsigned which)
{
    static const char *const kWhat[] = {"cubic construct", "cubic destruct", "cubic deleting destructor"};
    CubicScope scope;
    static const char *const names[] = {"most derived", "a base", "vbtable moved", "flag 1", "any"};
    static const char *const others[] = {"global the object", "global other", "vbtable moved", "flag 1", "elements"};
    Paths<std::size(names)> paths{which == 0 ? names : others};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed + which * 7000);
        const uint32_t arg = which == 0 ? (rng() % 2 ? 0 : rng() % 2 ? 1 : rng()) : rng() % 3 ? rng() % 2 : rng();
        const bool moved = rng() % 3 == 0, globalSelf = rng() % 2;
        const bool probeTables = which && rng() % 2; // Destruct's vtable stores come before its Releases
        Blob out[2];
        bool elements = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 3), draw(seed * 3 + 1);
            StartSide();
            FillArea(fill);
            MakeItems();
            uint8_t *const obj = PlaceObject(fill, 0x40, which == 2 ? nullptr : gObj);
            LayP(obj + 4, CubicVbt(draw, moved));
            if (which) LayWayPoints(obj, fill, draw);
            elements = which && Word(obj + 0x10) != Word(obj + 0xc);
            Global() = globalSelf ? P(obj) : draw();
            Blob &b = out[side];
            void *result = nullptr;
            // The global (or the vtable word) and the vector's end as each Release sees them.
            gProbe[0] = probeTables ? static_cast<const void *>(obj) : &Global(), gProbe[1] = obj + 0x10;
            gProbeMap = &StrategyVtWord; // the vtable word as the image's
            Ended(b, [&] {
                if (which == 0) result = (side ? reinterpret_cast<CtorFn>(const_cast<uint8_t *>(&AN_cPathStrategyCubic_Constructor))
                                               : ctx.Original<CtorFn>(0x9f3aa0))(obj, nullptr, arg);
                else if (which == 1) (side ? reinterpret_cast<VoidFn>(&A::Destruct) : ctx.Original<VoidFn>(0x9f3b60))(obj, nullptr);
                else result = (side ? reinterpret_cast<CtorFn>(&A::DeletingDestructor)
                                    : ctx.Original<CtorFn>(0x9f3be0))(obj, nullptr, arg);
            });
            gProbe[0] = gProbe[1] = nullptr, gProbeMap = nullptr;
            b.push_back(Rec(P(result)));
            b.push_back(Rec(Global()));
            if (which != 2 || !(arg & 1)) DumpObject(b);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(which == 0 ? (arg ? 0 : 1) : globalSelf ? 0 : 1);
        if (moved) paths.Hit(2);
        if (which != 2 || arg & 1) paths.Hit(3);
        if (which == 0 || elements) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], kWhat[which], seed)) return;
    }
    paths.Check(ctx, kWhat[which]);
}
DIFF_TEST(StrategyCubic_Construct, 0x9f3aa0) { TestLifetime(ctx, 0); }
DIFF_TEST(StrategyCubic_Destruct, 0x9f3b60) { TestLifetime(ctx, 1); }
DIFF_TEST(StrategyCubic_DeletingDestructor, 0x9f3be0) { TestLifetime(ctx, 2); }

// ---- GetInstance and Create: the global's object, or a new one (most derived) set there; bad_alloc ----
void TestInstance(difftest::Context &ctx, bool create)
{
    const char *const what = create ? "cubic create" : "cubic get instance";
    CubicScope scope;
    static const char *const names[] = {"already made", "made", "allocation fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed + create * 5000);
        const unsigned pick = rng() % 3; // 0 set, 1 made, 2 fails
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 5), draw(seed);
            StartSide();
            FillArea(fill);
            uint8_t *const obj = PlaceObject(fill, 0x40, gObj);
            LayP(obj + 4, CubicVbt(draw, draw() % 2));
            Global() = pick == 0 ? P(obj) : 0;
            gFailAt = pick == 2 ? 1 : 0;
            Blob &b = out[side];
            void *result = nullptr;
            const MakeFn fn = create ? (side ? +[] { return static_cast<void *>(cPathStrategyCubic::Create()); }
                                             : ctx.Original<MakeFn>(0x9f3c30))
                                     : (side ? +[] { return static_cast<void *>(cPathStrategyCubic::GetInstance()); }
                                             : ctx.Original<MakeFn>(0x9f3c60));
            Ended(b, [&] { result = fn(); });
            b.push_back(Rec(P(result)));
            b.push_back(Rec(Global()));
            if (gBlockCount)
                for (uint32_t i = 0; i < cPathStrategyCubic::kSize; i += 4)
                    b.push_back(Rec(StrategyVtWord(Word(static_cast<uint8_t *>(gBlocks[0]) + i))));
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(pick);
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}
DIFF_TEST(StrategyCubic_GetInstance, 0x9f3c60) { TestInstance(ctx, false); }
DIFF_TEST(StrategyCubic_Create, 0x9f3c30) { TestInstance(ctx, true); }
DIFF_TEST(StrategyCubic_ClassId, 0x9f3c50) { TestClassId(ctx, 0x9f3c50, &cPathStrategyCubic::ClassId, "cubic class id"); }

// ---- QueryInterface (this = the cIGZUnknown at +0x1c): the kind's iid the kind interface (word 3), else the base's
// (iid 1 word 1, the strategy's word 2); AddRef'd through word 1 (the image's AddRef on the laid unknown, or a fake's) ----
uint32_t __fastcall OurQuery(void *self, void *, uint32_t riid, void **ppv)
{
    return A::QueryInterface(self, nullptr, riid, ppv) ? 1u : 0u;
}
void TestQuery(difftest::Context &ctx)
{
    const char *const what = "cubic query interface";
    CubicScope scope;
    static const char *const names[] = {"iid 1", "iid of the strategy", "iid of the kind", "other iid", "no out pointer",
                                        "AddRef of a fake", "vbtable moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed * 3 + 11);
        const uint32_t kind = cPathStrategyCubic::kIid;
        const uint32_t others[] = {0, 2, 0xbc1e2fea ^ 1, kind ^ 0x80000000u, kind ^ 1, 0x7c27c50d - 0x100, 0xfc1d06a9,
                                   0xbc38d2c6};
        const unsigned pick = rng() % 4;
        const uint32_t riid = pick == 0 ? 1 : pick == 1 ? 0xbc1e2fea : pick == 2 ? kind
                                                       : rng() % 4 ? others[rng() % std::size(others)] : rng();
        const bool noOut = rng() % 7 == 0, fake = rng() % 3 != 0, moved = rng() % 3 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1), draw(seed);
            StartSide();
            FillArea(fill);
            CopyVt(1, kUnknownVt, 3, 0, {});
            uint8_t *const obj = PlaceObject(fill, 0x40, gObj);
            int32_t *const vbt = const_cast<int32_t *>(ShiftedVbt(0, kVbt, 4, draw, false));
            if (moved) vbt[2] += 4 * int32_t(1 + draw() % 4), vbt[3] += 4 * int32_t(1 + draw() % 3);
            if (fake) vbt[1] = int32_t(P(&gFakes[1]) - P(obj + 4));
            LayP(obj + 4, vbt);
            Lay(obj + 8, draw() % 5);
            Lay(obj + 0x18, 0), LayP(obj + 0x1c, gVt[1]); // the unknown's vtordisp (its AddRef thunk reads it)
            Blob &b = out[side];
            uint32_t result = 0;
            gProbe[0] = gArea;
            const QueryFn fn = side ? &OurQuery : ctx.Original<QueryFn>(0x9f4390);
            Ended(b, [&] { result = fn(obj + 0x1c, nullptr, riid, noOut ? nullptr : reinterpret_cast<void **>(gArea)); });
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
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}
DIFF_TEST(StrategyCubic_QueryInterface, 0x9f4390) { TestQuery(ctx); }

// ---- the face's slots 5-8: (item, along, out) -> whether answered ----
// Fakes: the item 2 (slot 0 its QI), the data 5 (its vbptr gVbt[2] leading to its cIGZUnknown 6; slot 1 the records,
// logged as slot 7). The real data: our cPathDataCubic at gArea + 0x100, its records laid at +0x20.
constexpr unsigned kItem = 2, kData = 5, kDataUnknown = 6;
constexpr uint32_t kReal = 0x100;
std::mt19937 gMut, gAnswer;
unsigned gMutRate = 0;
uint32_t gRec[4][4];
bool gRecAway = false;
unsigned gWritten = 0;  // the QI's choice: 0-3 the data, 4 null, 5 nothing
bool gJunk = false;     // its answer had bits above the low byte

// The QI: the data, null or nothing written; the answer drawn (junk above the low byte), true only with the data.
uint32_t CubicQuery(Fake *, unsigned, const uint32_t *a)
{
    void **const out = static_cast<void **>(Ptr(a[1]));
    const unsigned pick = gAnswer() % 6;
    if (pick < 4) *out = &gFakes[kData];
    else if (pick == 4) *out = nullptr;
    const uint32_t answer = pick < 4 && gAnswer() % 4 ? 1 + (gAnswer() % 2 ? gAnswer() & ~0xffu : 0) : gAnswer() & ~0xffu;
    gWritten = pick, gJunk = (answer & ~0xffu) != 0;
    return answer;
}
// The data's slot 1: the axis's record into out (always all four words), or (away) its complement there and the record
// in a buffer of its own (gArea + 0x380), returned.
const float *__fastcall GetControl(Fake *self, void *, float *out, int32_t axis)
{
    const uint32_t a[] = {uint32_t(axis)};
    Dispatch(self, 7, a, 1);
    const uint32_t *const r = gRec[uint32_t(axis) % 4];
    uint32_t *const own = reinterpret_cast<uint32_t *>(gArea + 0x380);
    for (unsigned j = 0; j < 4; ++j) {
        own[j] = r[j];
        const uint32_t w = gRecAway ? ~r[j] : r[j];
        std::memcpy(out + j, &w, 4);
    }
    return gRecAway ? reinterpret_cast<const float *>(own) : out;
}
void MutateRecords()
{
    if (!gMutRate || gMut() % gMutRate) return;
    if (gMut() % 4 == 0) gRecAway = !gRecAway;
    else gRec[gMut() % 4][gMut() % 4] = DrawBits(gMut);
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
// A record word: plain, edge, a tiny value (speeds that underflow, curvatures past FLT_MAX), the sign of another.
uint32_t DrawRecord(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return Sign(rng) | (rng() % 2 ? 1 + rng() % 0x7fffffu : 0x0c000000u + rng() % 0x08000000u);
    case 1: return NaNBits(rng);
    default: return DrawBits(rng, 5);
    }
}
void LayReal()
{
    uint8_t *const data = gArea + kReal;
    ::new (data) cPathDataCubic; // our constructor (most derived; global placement new: the class's own goes to its pool)
    Put(data + 8, 7);
    for (unsigned k = 0; k < 3; ++k) std::memcpy(data + 0x20 + 16 * k, gRec[k], 16);
}

// A finite, non-zero record word of either sign.
uint32_t NonZero(std::mt19937 &rng) { return Bits(float(1 + rng() % 1000) / 8.0f) | Sign(rng); }
// Records for a cross product of exactly zero with a positive speed (along a zero): 1, both products signed zeros
// (y2 and x2 zero, x1 not; each zero's sign drawn, so -0 - +0, +0 - -0, +0 - +0 and -0 - -0); 2, the y record a copy
// of the x one (x2 x1 - x1 x2: +0, or -0 rounding down).
void LayZeroCross(std::mt19937 &rec, unsigned how)
{
    uint32_t *const x = gRec[0], *const y = gRec[1];
    x[1] = NonZero(rec);
    if (how == 1) {
        x[2] = Sign(rec), x[3] = rec() % 2 ? Sign(rec) : NonZero(rec);
        y[1] = rec() % 3 ? NonZero(rec) : Sign(rec);
        y[2] = Sign(rec), y[3] = rec() % 2 ? Sign(rec) : NonZero(rec);
    } else {
        x[2] = NonZero(rec), x[3] = NonZero(rec);
        for (unsigned j = 0; j < 4; ++j) y[j] = x[j];
    }
}

// The curvature's case on the records as laid: bit 0 zero speed, bit 1 the cross negative, bit 2 capped, bit 3 the
// speed exactly zero, bits 4 and 5 the cross exactly -0 and +0 (with a positive speed).
unsigned CurvatureCase(float t)
{
    const float *const x = reinterpret_cast<const float *>(gRec[0]), *const y = reinterpret_cast<const float *>(gRec[1]);
    const double x1 = x[1] + 2.0f * x[2] * t + 3.0f * x[3] * t * t, x2 = 2.0f * x[2] + 6.0f * x[3] * t;
    const double y1 = y[1] + 2.0f * y[2] * t + 3.0f * y[3] * t * t, y2 = 2.0f * y[2] + 6.0f * y[3] * t;
    const double speed = x1 * x1 + y1 * y1, cross = y2 * x1 - y1 * x2;
    if (!(speed > 0.0)) return speed == 0.0 ? 9 : 1; // 8: exactly zero (0 / 0 if the test let it through)
    const double q = std::fabs(cross) / std::pow(speed, 1.5);
    const unsigned zero = cross == 0.0 ? (std::signbit(cross) ? 16 : 32) : 0;
    return (cross < 0.0 ? 2 : 0) | (q > FLT_MAX ? 4 : 0) | zero;
}

void TestSlot(difftest::Context &ctx, unsigned slot)
{
    static const char *const kWhat[] = {"cubic position", "cubic direction", "cubic second derivative", "cubic curvature"};
    const char *const what = kWhat[slot - 5];
    CubicScope scope;
    static const char *const names[] = {"no item", "nothing written", "null written", "no answer with the data",
                                        "answered", "junk above the answer", "own buffer", "MXCSR differs", "a throw",
                                        "real data", "along NaN", "along outside 0 to 1", "zero speed", "cross negative",
                                        "capped", "speed exactly zero", "cross exactly -0", "cross exactly +0"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < (slot == 8 ? 300u : 110u); ++seed) { // the curvature: room for its zero cases
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes) + slot * 1000);
            const unsigned sseRc = SseRc(rng, mode);
            Rounding rounding(mode.rc, sseRc);
            const bool noItem = rng() % 12 == 0, real = rng() % 8 == 0;
            const bool steep = slot == 8 && rng() % 2 == 0; // a tiny or zero speed at 0: capped, either sign
            const unsigned zeroCross = slot == 8 && !steep && rng() % 2 ? 1 + (rng() % 3 == 0) : 0; // LayZeroCross
            const uint32_t along = steep || zeroCross ? Sign(rng) : DrawAlong(rng);
            const bool away = rng() % 4 == 0;
            const uint32_t throwAt = !real && rng() % 6 == 0 ? 1 + rng() % 4 : 0;
            const unsigned mutRate = rng() % 4 ? 0 : 2;
            Blob out[2];
            int how = 0;
            uint32_t answered = 0;
            unsigned written = 0, kase = 0;
            bool junk = false;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 13), rec(seed * 5 + 4);
                StartSide();
                FillArea(fill);
                CubicFace(side);
                MakeItems();
                for (auto &r : gRec)
                    for (uint32_t &w : r) w = DrawRecord(rec);
                if (steep) {
                    gRec[0][1] = Sign(rec), gRec[0][2] = gRec[0][3] = Sign(rec);
                    if (rec() % 2) gRec[0][1] |= 0x0c000000u + rec() % 0x10000000u; // else a speed of exactly zero
                    gRec[1][1] = Sign(rec), gRec[1][2] = PlainBits(rec), gRec[1][3] = rec() % 2 ? Sign(rec) : PlainBits(rec);
                }
                if (zeroCross) LayZeroCross(rec, zeroCross);
                if (side == 0 && !mutRate && !away) kase = CurvatureCase(Float(along));
                gFakes[kItem].Set(0, "dp", 0, &CubicQuery);
                gVbt[2][0] = 0, gVbt[2][1] = int32_t(P(&gFakes[kDataUnknown]) - P(&gFakes[kData].id));
                gVbt[2][2] = gVbt[2][3] = 0;
                gFakes[kData].id = P(gVbt[2]);
                gFakes[kData].Set(7, "d");
                gFakes[kData].table[1] = reinterpret_cast<void *>(&GetControl);
                if (real) LayReal();
                gAnswer.seed(seed * 3 + 7);
                gRecAway = away, gThrowAt = throwAt;
                gMut.seed(seed), gMutRate = mutRate, gMutate = &MutateRecords;
                uint8_t *const obj = PlaceObject(fill, 0x40, gObj);
                Lay(obj + 0x20, 0), LayP(obj + 0x24, gVt[3]);
                float *const at = reinterpret_cast<float *>(gArea + 0x40);
                gProbe[0] = at, gProbe[1] = at + 1;
                void *const item = noItem ? nullptr : real ? static_cast<void *>(gArea + kReal + 0x5c) : &gFakes[kItem];
                Blob &b = out[side];
                const SlotFn fn = reinterpret_cast<SlotFn>(gVt[3][slot]);
                uint32_t result = 0;
                how = Ended(b, [&] { result = fn(obj + 0x24, nullptr, item, along, at); });
                gProbe[0] = gProbe[1] = nullptr, gMutate = nullptr;
                answered = result & 0xff;
                if (side == 0) written = gWritten, junk = gJunk;
                b.push_back(answered);
                DumpArea(b, 0x30, 0x60);
                DumpArea(b, kReal, kReal + 0x70);
                DumpArea(b, 0x380, 0x390);
                DumpObject(b);
                DumpRefs(b);
                Events(b);
                EndSide(b);
            }
            const bool chain = !noItem && !real;
            if (noItem) paths.Hit(0);
            else if (chain && written == 5) paths.Hit(1);
            else if (chain && written == 4) paths.Hit(2);
            else if (chain && !answered && how == 0) paths.Hit(3);
            if (how == 0 && answered) paths.Hit(4);
            if (chain && junk) paths.Hit(5);
            if (away && !noItem && answered) paths.Hit(6);
            if (sseRc != mode.rc) paths.Hit(7);
            if (how == 1) paths.Hit(8);
            if (real && !noItem) paths.Hit(9);
            const float a = Float(along);
            if (a != a) paths.Hit(10);
            else if (!(a >= 0.0f && a <= 1.0f)) paths.Hit(11);
            if (slot != 8) // the curvature's own paths
                for (unsigned i = 12; i < 18; ++i) paths.Hit(i);
            else if (answered)
                for (unsigned i = 0; i < 6; ++i)
                    if (kase >> i & 1) paths.Hit(12 + i);
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
    }
    paths.Check(ctx, what);
}
DIFF_TEST(StrategyCubic_Position, 0x9f3ff0) { TestSlot(ctx, 5); }
DIFF_TEST(StrategyCubic_Direction, 0x9f3e50) { TestSlot(ctx, 6); }
DIFF_TEST(StrategyCubic_SecondDerivative, 0x9f3cf0) { TestSlot(ctx, 7); }
DIFF_TEST(StrategyCubic_Curvature, 0x9f4190) { TestSlot(ctx, 8); }

} // namespace
