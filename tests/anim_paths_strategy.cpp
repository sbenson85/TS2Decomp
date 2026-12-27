// Differential tests for nGZSceneDBAnim::cPathStrategy (lane 261119d, row AN-4b), part 1: the base's constructor,
// destructors, start and end directions and its face's bodies (position, direction, heading, curvature), under every
// x87 precision and rounding mode, the SSE unit's rounding sometimes another. Part 2 (the Linear and InPlace kinds):
// tests/anim_paths_strategy_kinds.cpp. Fixture: tests/anim_paths_fixture.h.
//   - the bodies are called through this file's copies of the class's vtables (the image's entries on the original
//     side, our bodies behind a vtordisp adjustment on ours); the slots the bodies call back through (primary 1 and 2,
//     face 2) are logging pass-throughs into the side's body, the kind's slots 5-8 logging stubs;
//   - the cIPath is a scripted fake (slots 7, 9, 13, 14, 16, 22) logging what each slot sees, its positions sometimes
//     answered through a buffer of its own; one test lays our real cPath (its bodies on both sides).
#include "anim_paths_fixture.h"
#include "sg/cPathStrategy.h"

#include <limits>

namespace {

using namespace ptfx;
using nGZSceneDBAnim::cPathStrategy;

constexpr uint32_t kPrimaryVt = 0xe67dc0, kUnknownVt = 0xe67dd0, kFaceVt = 0xe67de0, kLinearVbt = 0xe64600;
constexpr unsigned kPathFake = 0, kLogFake = 11;

float Margin() { return StrategyMargin(); }

// ---- the cIPath fake (fake 0): positions by index (slot 9, the fixture's PathPosition), the last time (22) ----
double gLast = 0;
double __fastcall PathLast(Fake *self, void *)
{
    Dispatch(self, 22, nullptr, 0);
    return gLast;
}
uint32_t PathWayPoint(Fake *, unsigned, const uint32_t *a) { return P(&gFakes[1 + (a[0] & 1)]); }
// The waypoints (fakes 1, 2: slots 14 and 12) and their items (fakes 4, 5: slot 5 the start, 8 the fraction).
double __fastcall ItemFraction(Fake *self, void *, uint32_t t)
{
    const uint32_t a[] = {t};
    Dispatch(self, 8, a, 1);
    return std::bit_cast<double>(uint64_t(self->word[3]) << 32 | self->word[2]);
}

// ---- the strategy's slots ----
void *gBody[3]; // the side's primary 1, 2 and face 2
uint32_t gKindOut[9][3], gKindRet[9];
template <unsigned S> uint32_t __fastcall KindSlot(void *self, void *, void *item, uint32_t along, uint32_t *out)
{
    const uint32_t a[] = {P(self), P(item), along};
    Dispatch(&gFakes[kLogFake], S, a, 3);
    LogOut(out);
    for (unsigned j = 0; j < (S == 8 ? 1u : 3u); ++j) out[j] = gKindOut[S][j];
    return gKindRet[S];
}
using VectorFn = float *(__fastcall *)(void *, void *, float *, void *);
using FaceVectorFn = float *(__fastcall *)(void *, void *, float *, void *, uint32_t);
using FaceWideFn = double(__fastcall *)(void *, void *, void *, uint32_t);
template <unsigned K> float *__fastcall PassVector(void *self, void *, float *out, void *path)
{
    const uint32_t a[] = {P(self), P(path)};
    Dispatch(&gFakes[kLogFake], 20 + K, a, 2);
    LogOut(out);
    return reinterpret_cast<VectorFn>(gBody[K])(self, nullptr, out, path);
}
float *__fastcall PassDirection(void *self, void *, float *out, void *path, uint32_t t)
{
    const uint32_t a[] = {P(self), P(path), t};
    Dispatch(&gFakes[kLogFake], 22, a, 3);
    LogOut(out);
    return reinterpret_cast<FaceVectorFn>(gBody[2])(self, nullptr, out, path, t);
}

// Ours (the hook rows' adapters), behind the vtordisp adjustment the image's thunks make.
using A = nGZSceneDBAnim::cPathStrategyAdapters;
cPathStrategy *Obj(void *self) { return static_cast<cPathStrategy *>(self); }
void *__fastcall OurDeleting(void *self, void *, uint32_t flags) { return A::DeletingDestructor(Obj(self), nullptr, flags); }
float *__fastcall OurStart(void *self, void *, float *out, void *path) { return A::StartDirection(Obj(self), nullptr, out, path); }
float *__fastcall OurEnd(void *self, void *, float *out, void *path) { return A::EndDirection(Obj(self), nullptr, out, path); }
float *__fastcall OurPosition(void *self, void *, float *out, void *path, uint32_t t) { return A::Position(blfx::Adjust(self), nullptr, out, path, Float(t)); }
float *__fastcall OurDirection(void *self, void *, float *out, void *path, uint32_t t) { return A::Direction(blfx::Adjust(self), nullptr, out, path, Float(t)); }
double __fastcall OurHeading(void *self, void *, void *path, uint32_t t) { return A::Heading(blfx::Adjust(self), nullptr, path, Float(t)); }
double __fastcall OurCurvature(void *self, void *, void *path, uint32_t t) { return A::Curvature(blfx::Adjust(self), nullptr, path, Float(t)); }

// gVt[0] the primary, [1] the cIGZUnknown, [2] the face.
void StrategyTables(int side)
{
    CopyVt(0, kPrimaryVt, 3, side, {{0, reinterpret_cast<void *>(&OurDeleting)}, {1, reinterpret_cast<void *>(&OurStart)},
                                    {2, reinterpret_cast<void *>(&OurEnd)}});
    gBody[0] = gVt[0][1], gBody[1] = gVt[0][2];
    gVt[0][1] = reinterpret_cast<void *>(&PassVector<0>), gVt[0][2] = reinterpret_cast<void *>(&PassVector<1>);
    CopyVt(1, kUnknownVt, 3, 0, {});
    CopyVt(2, kFaceVt, 9, side, {{1, reinterpret_cast<void *>(&OurPosition)}, {2, reinterpret_cast<void *>(&OurDirection)},
                                 {3, reinterpret_cast<void *>(&OurHeading)}, {4, reinterpret_cast<void *>(&OurCurvature)}});
    gBody[2] = gVt[2][2];
    gVt[2][2] = reinterpret_cast<void *>(&PassDirection);
    gVt[2][5] = reinterpret_cast<void *>(&KindSlot<5>), gVt[2][6] = reinterpret_cast<void *>(&KindSlot<6>);
    gVt[2][7] = reinterpret_cast<void *>(&KindSlot<7>), gVt[2][8] = reinterpret_cast<void *>(&KindSlot<8>);
    Fake &log = gFakes[kLogFake];
    for (unsigned s = 5; s <= 8; ++s) std::memcpy(log.kinds[s], "ppd", 4);
    std::memcpy(log.kinds[20], "pp", 3), std::memcpy(log.kinds[21], "pp", 3), std::memcpy(log.kinds[22], "ppd", 4);
}
// The object in gObj: the face at `faceAt` (0x18, or moved: the vbtable's word 2 leads there, the face laid there too,
// its vtordisp 0 and a primary 0x18 before it), vtordisps 0.
uint8_t *LayStrategy(std::mt19937 &fill, int32_t faceAt)
{
    uint8_t *const obj = PlaceObject(fill, 0x60, gObj);
    gVbt[0][0] = -4, gVbt[0][1] = 0xc, gVbt[0][2] = faceAt - 4, gVbt[0][3] = 0x1c;
    LayP(obj, gVt[0]), LayP(obj + 4, gVbt[0]), Lay(obj + 0xc, 0), LayP(obj + 0x10, gVt[1]);
    Lay(obj + 0x14, 0), LayP(obj + 0x18, gVt[2]);
    // The moved face's own vbptr (at face - 0x14, its word 2 leading back to the face): the bodies reach the face again
    // through it.
    gVbt[1][0] = -4, gVbt[1][1] = 0xc, gVbt[1][2] = 0x14, gVbt[1][3] = 0x1c;
    if (faceAt != 0x18)
        LayP(obj + faceAt, gVt[2]), Lay(obj + faceAt - 4, 0), LayP(obj + faceAt - 0x14, gVbt[1]),
            LayP(obj + faceAt - 0x18, gVt[0]);
    return obj;
}

std::mt19937 gMut;
unsigned gMutRate = 0;
// The case's changes after a call: a position, the count, the item index or the out words.
void Mutate()
{
    if (!gMutRate || gMut() % gMutRate) return;
    switch (gMut() % 4) {
    case 0: gPathPos[gMut() % 64][gMut() % 3] = DrawBits(gMut); break;
    case 1: gFakes[kPathFake].ret[16] = gMut() % 6; break;
    case 2: gFakes[1 + gMut() % 2].ret[14] = int32_t(gMut() % 3) - 1; break;
    default: Put(gArea + 0x40 + 4 * (gMut() % 3), Drawn(gMut())); break;
    }
}

// ---- the path fake ----
void MakePathFake(int32_t count)
{
    Fake &p = gFakes[kPathFake];
    p.Set(7, "d", 0, &PathWayPoint);
    p.table[9] = reinterpret_cast<void *>(&PathPosition);
    p.Set(16, "", uint32_t(count));
    p.table[22] = reinterpret_cast<void *>(&PathLast);
    gPosCalls = 0;
}

// ---- Construct, Destruct and the deleting destructor: the vtables and vtordisps through a moved vbtable ----
void LayBare(uint8_t *obj, std::mt19937 &draw)
{
    int32_t *const t = gVbt[0];
    t[0] = -4, t[3] = 0x1c;
    do t[1] = 0xc + 4 * int32_t(draw() % 5), t[2] = 0x14 + 4 * (int32_t(draw() % 7) - 2);
    while (t[1] == t[2]);
    if (draw() % 3 == 0) t[1] = 0xc, t[2] = 0x14;
    LayP(obj + 4, t);
}
void TestLifetime(difftest::Context &ctx, unsigned which)
{
    using Fn = void *(__fastcall *)(void *, void *, uint32_t);
    static const uint32_t kRvas[] = {0xa27ed0, 0xa27f20, 0xa27f60};
    static const char *const kWhat[] = {"strategy construct", "strategy destruct", "strategy deleting destructor"};
    PathScope scope;
    static const char *const names[] = {"vbtable as is", "vbtable moved", "subobjects 4 apart", "flag 1", "flag 0"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flags = which == 2 && rng() % 3 ? rng() % 2 : rng();
        Blob out[2];
        int32_t shift[3] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 3), draw(seed * 3 + 1);
            StartSide();
            FillArea(fill);
            StrategyTables(side);
            uint8_t *const obj = PlaceObject(fill, 0x40, which == 2 ? nullptr : gObj);
            LayBare(obj, draw);
            shift[1] = gVbt[0][1], shift[2] = gVbt[0][2];
            // Destruct takes no argument (a plain ret): it gets its own pointer type so the stack stays balanced.
            using Fn0 = void(__fastcall *)(void *, void *);
            const Fn0 destruct = side ? reinterpret_cast<Fn0>(&A::Destruct) : ctx.Original<Fn0>(kRvas[1]);
            Fn fn = which == 0 ? (side ? reinterpret_cast<Fn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cPathStrategy_Constructor))
                                       : ctx.Original<Fn>(kRvas[0]))
                               : reinterpret_cast<Fn>(gVt[0][0]);
            Blob &b = out[side];
            void *result = nullptr;
            Ended(b, [&] {
                if (which == 1) destruct(obj, nullptr);
                else result = fn(obj, nullptr, flags);
            });
            if (which != 1) b.push_back(Rec(P(result)));
            if (which != 2 || !(flags & 1)) DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(shift[1] == 0xc && shift[2] == 0x14 ? 0 : 1);
        if (shift[2] - shift[1] == 4 || shift[1] - shift[2] == 4) paths.Hit(2);
        paths.Hit(flags & 1 ? 3 : 4);
        if (!svcfx::Same(ctx, out[0], out[1], kWhat[which], seed)) return;
    }
    paths.Check(ctx, kWhat[which]);
}
DIFF_TEST(Strategy_Construct, 0xa27ed0) { TestLifetime(ctx, 0); }
DIFF_TEST(Strategy_Destruct, 0xa27f20) { TestLifetime(ctx, 1); }
DIFF_TEST(Strategy_DeletingDestructor, 0xa27f60) { TestLifetime(ctx, 2); }

// ---- StartDirection and EndDirection (primary 1 and 2): the first non-zero step from either end ----
void TestEnds(difftest::Context &ctx, unsigned slot)
{
    const char *const what = slot == 1 ? "strategy start direction" : "strategy end direction";
    PathScope scope;
    static const char *const names[] = {"no count", "one", "a few", "many", "2^31 or more", "negative", "own buffer",
                                        "MXCSR differs", "a throw"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < 90; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const unsigned sseRc = SseRc(rng, mode);
            Rounding rounding(mode.rc, sseRc);
            const int32_t count = DrawCount(rng);
            const bool away = rng() % 4 == 0;
            const uint32_t throwAt = rng() % 10 == 0 ? 1 + rng() % 6 : 0;
            const unsigned mutRate = rng() % 4 ? 0 : 3;
            Blob out[2];
            int how = 0;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 5), pos(seed * 5 + 9);
                StartSide();
                FillArea(fill);
                StrategyTables(side);
                DrawPathPositions(pos);
                MakePathFake(count);
                gAway = away, gThrowAt = throwAt;
                gMut.seed(seed), gMutRate = mutRate, gMutate = &Mutate;
                uint8_t *const obj = LayStrategy(fill, 0x18);
                float *const at = reinterpret_cast<float *>(gArea + 0x40);
                gProbe[0] = at, gProbe[1] = at + 2;
                Blob &b = out[side];
                float *result = nullptr;
                const VectorFn fn = reinterpret_cast<VectorFn>(gVt[0][slot]);
                how = Ended(b, [&] { result = fn(obj, nullptr, at, &gFakes[kPathFake]); });
                gProbe[0] = gProbe[1] = nullptr, gMutate = nullptr;
                b.push_back(Rec(P(result)));
                DumpArea(b, 0x30, 0x60);
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            const uint32_t n = uint32_t(count);
            paths.Hit(n == 0 ? 0 : n == 1 ? 1 : n < 10 ? 2 : n < 0x80000000u ? 3 : 4);
            if (count < 0) paths.Hit(5);
            if (away) paths.Hit(6);
            if (sseRc != mode.rc) paths.Hit(7);
            if (how == 1) paths.Hit(8);
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
    }
    paths.Check(ctx, what);
}
DIFF_TEST(Strategy_StartDirection, 0xa27f80) { TestEnds(ctx, 1); }
DIFF_TEST(Strategy_EndDirection, 0xa28300) { TestEnds(ctx, 2); }

// Both ends over our real cPath (its face's slots 9 GetPosition, 13, 14, 22 ours on both sides; waypoints fakes 0..4).
uint32_t *__fastcall RealGetPosition(void *self, void *, uint32_t *out, int32_t i)
{
    using Fn = uint32_t *(__fastcall *)(void *, void *, uint32_t *, int32_t);
    return OurFace<Fn>(9)(blfx::Adjust(self), nullptr, out, i);
}
void TestEndsRealPath(difftest::Context &ctx)
{
    PathScope scope;
    static const char *const names[] = {"start", "end", "one waypoint", "a few", "many"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 320; ++seed) {
        std::mt19937 rng(seed);
        const unsigned slot = 1 + seed % 2, count = rng() % 4 == 0 ? 1 : rng() % 3 == 0 ? 30 + rng() % 9 : 2 + rng() % 5;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 11), pos(seed * 5 + 2), draw(seed);
            StartSide();
            FillArea(fill);
            int32_t kinds[kPathWayPoints] = {1, 1, 1, 1, 1};
            MakePathFakes(kinds);
            DrawPathPositions(pos);
            for (unsigned i = 0; i < 64; ++i) std::memcpy(gPosSeq[i], gPathPos[i], 12);
            StrategyTables(side);
            CopyVt(1, kPathUnknownVt, 3, 0, {});
            CopyVt(2, kPathFaceVt, 25, 1, {{9, reinterpret_cast<void *>(&RealGetPosition)}});
            uint8_t *const path = PlaceObject(fill, kPathBytes);
            LayPath(path, fill, PathVbt(draw, false), count, fill() % 3, nullptr);
            uint8_t *const strategy = gSrc;
            Put(strategy, P(gVt[0]));
            float *const at = reinterpret_cast<float *>(gArea + 0x40);
            Blob &b = out[side];
            float *result = nullptr;
            const VectorFn fn = reinterpret_cast<VectorFn>(gVt[0][slot]);
            Ended(b, [&] { result = fn(strategy, nullptr, at, path + 0x2c); });
            b.push_back(Rec(P(result)));
            DumpArea(b, 0x30, 0x60);
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(slot - 1);
        paths.Hit(count == 1 ? 2 : count >= 30 ? 4 : 3);
        if (!svcfx::Same(ctx, out[0], out[1], "strategy ends over a real path", seed)) return;
    }
    paths.Check(ctx, "strategy ends over a real path");
}
DIFF_TEST(Strategy_EndsRealPath, 0xa27f80) { TestEndsRealPath(ctx); }

// ---- the face's bodies (1 Position, 2 Direction, 3 Heading, 4 Curvature) ----
struct FaceCase {
    uint32_t time, throwAt;
    int32_t count, before, j[2];
    uint64_t start[2], fraction[2];
    uint32_t kindOut[9][3], kindRet[9];
    bool away;
    int32_t faceAt;
    unsigned headingKind, mutRate;
};
uint32_t DrawTime(std::mt19937 &rng, double last)
{
    const uint32_t margin = Bits(Margin());
    const float limit = float(last - double(Margin()));
    switch (rng() % 20) {
    case 0: case 1: return margin + rng() % 3 - 1;
    case 2: return rng() % 2 ? 0 : 0x80000000u;
    case 3: return Bits(-Float(PlainBits(rng)));
    case 4: case 5: return Bits(limit) + rng() % 3 - 1;
    case 6: return Bits(limit + Float(PlainBits(rng) & 0x7fffffffu));
    case 7: return NaNBits(rng);
    case 8: return EdgeBits(rng);
    default: return Bits(Margin() + (limit - Margin()) * float(rng() % 1001) / 1000.0f);
    }
}
void DrawDirection(std::mt19937 &rng, uint32_t *d, unsigned kind)
{
    for (unsigned j = 0; j < 3; ++j) d[j] = DrawBits(rng);
    switch (kind) {
    case 0: d[0] = NaNBits(rng), d[1] = NaNBits(rng); break;
    case 1: d[rng() % 2] = NaNBits(rng); break;
    case 2: d[0] = Sign(rng), d[1] = Sign(rng); break;
    case 3: d[rng() % 2] = Sign(rng) | 0x7f800000u; if (rng() % 2) d[0] = Sign(rng) | 0x7f800000u; break;
    default: break;
    }
}
FaceCase DrawFace(std::mt19937 &rng)
{
    FaceCase c{};
    static const int32_t kJ[] = {-1, -1, -2, -7, 0, 0, 1, 2, INT32_MIN};
    const double last = WideNear(rng, rng() % 8 ? PlainBits(rng) & 0x7fffffffu : EdgeBits(rng));
    gLast = last;
    c.time = DrawTime(rng, last);
    c.count = DrawCount(rng);
    const int32_t lastIndex = int32_t(uint32_t(c.count) - 1u);
    switch (rng() % 7) {
    case 0: c.before = -1; break;
    case 1: c.before = lastIndex; break;
    case 2: c.before = lastIndex + int32_t(rng() % 3); break;
    case 3: c.before = int32_t(rng() % 4) - 3; break;
    default: c.before = c.count > 1 ? int32_t(rng() % uint32_t(c.count - 1)) : int32_t(rng() % 3); break;
    }
    for (int32_t &j : c.j) j = kJ[rng() % std::size(kJ)];
    for (unsigned i = 0; i < 2; ++i) {
        c.start[i] = std::bit_cast<uint64_t>(WideNear(rng, DrawBits(rng)));
        c.fraction[i] = std::bit_cast<uint64_t>(WideNear(rng, DrawBits(rng)));
    }
    for (auto &k : c.kindOut)
        for (uint32_t &w : k) w = DrawBits(rng);
    for (uint32_t &r : c.kindRet) r = rng() % 2 ? rng() % 2 : rng();
    c.headingKind = rng() % 5;
    DrawDirection(rng, c.kindOut[6], c.headingKind);
    if (rng() % 6 == 0) c.kindOut[7][rng() % 2] = NaNBits(rng);
    c.away = rng() % 4 == 0;
    static const int32_t kFaceAt[] = {0x18, 0x18, 0x18, 0x34, 0x3c, 0x44};
    c.faceAt = kFaceAt[rng() % std::size(kFaceAt)];
    c.throwAt = rng() % 10 == 0 ? 1 + rng() % 8 : 0;
    c.mutRate = rng() % 5 ? 0 : 3;
    return c;
}
void ApplyFace(const FaceCase &c)
{
    MakePathFake(c.count);
    Fake &p = gFakes[kPathFake];
    p.Set(14, "dd", uint32_t(c.before));
    for (unsigned w = 0; w < 2; ++w) {
        Fake &wp = gFakes[1 + w], &item = gFakes[4 + w];
        wp.Set(14, "dd", uint32_t(c.j[w]));
        wp.Set(12, "d", P(&item));
        item.table[5] = reinterpret_cast<void *>(&WideValue);
        item.table[8] = reinterpret_cast<void *>(&ItemFraction);
        item.word[0] = uint32_t(c.start[w]), item.word[1] = uint32_t(c.start[w] >> 32);
        item.word[2] = uint32_t(c.fraction[w]), item.word[3] = uint32_t(c.fraction[w] >> 32);
    }
    std::memcpy(gKindOut, c.kindOut, sizeof(gKindOut));
    std::memcpy(gKindRet, c.kindRet, sizeof(gKindRet));
    gAway = c.away, gThrowAt = c.throwAt;
}

void TestFace(difftest::Context &ctx, unsigned slot)
{
    static const char *const kWhat[] = {"", "strategy position", "strategy direction", "strategy heading", "strategy curvature"};
    const char *const what = kWhat[slot];
    PathScope scope;
    // per slot: 0..2 its branches, 3..4 the item index's, 5 MXCSR differs, 6 a throw, 7 the face moved, 8..12 heading's
    // inputs (direction x, y) or curvature's cross
    static const char *const kNames[5][13] = {
        {},
        {"before -1", "the last or past it", "between", "item index -1", "item index below -1", "MXCSR differs",
         "a throw", "the face moved"},
        {"at the start", "at the end", "between", "item index -1", "item index below -1", "MXCSR differs", "a throw",
         "the face moved"},
        {"at the start", "at the end", "between", "item index -1", "item index below -1", "MXCSR differs", "a throw",
         "the face moved", "a NaN pair", "one NaN", "signed zeros", "an infinity", "plain"},
        {"at the start", "at the end", "between", "item index -1", "item index below -1", "MXCSR differs", "a throw",
         "the face moved", "cross NaN", "cross negative", "cross not negative"}};
    const unsigned used = slot == 3 ? 13 : slot == 4 ? 11 : 8;
    Paths<13> paths{kNames[slot]};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < 110; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes) + slot * 1000);
            const unsigned sseRc = SseRc(rng, mode);
            Rounding rounding(mode.rc, sseRc);
            const FaceCase c = DrawFace(rng);
            const double last = gLast;
            Blob out[2];
            int how = 0;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 13), pos(seed * 5 + 4);
                StartSide();
                FillArea(fill);
                StrategyTables(side);
                DrawPathPositions(pos);
                ApplyFace(c);
                gLast = last;
                gMut.seed(seed), gMutRate = c.mutRate, gMutate = &Mutate;
                uint8_t *const obj = LayStrategy(fill, c.faceAt);
                float *const at = reinterpret_cast<float *>(gArea + 0x40);
                gProbe[0] = at, gProbe[1] = at + 2;
                Blob &b = out[side];
                void *const path = &gFakes[kPathFake];
                if (slot <= 2) {
                    float *result = nullptr;
                    const FaceVectorFn fn = reinterpret_cast<FaceVectorFn>(gVt[2][slot]);
                    how = Ended(b, [&] { result = fn(obj + 0x18, nullptr, at, path, c.time); });
                    b.push_back(Rec(P(result)));
                } else {
                    double result = 0;
                    const FaceWideFn fn = reinterpret_cast<FaceWideFn>(gVt[2][slot]);
                    how = Ended(b, [&] { result = fn(obj + 0x18, nullptr, path, c.time); });
                    PushDouble(b, result);
                }
                gProbe[0] = gProbe[1] = nullptr, gMutate = nullptr;
                DumpArea(b, 0x30, 0x60);
                DumpArea(b, 0x380, 0x390);
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            const float t = Float(c.time), limit = float(last - double(Margin()));
            const unsigned branch = Margin() >= t ? 0 : t >= limit ? 1 : 2;
            const int32_t lastIndex = int32_t(uint32_t(c.count) - 1u);
            const bool middle = slot == 1 ? c.before != -1 && c.before < lastIndex : branch == 2;
            if (slot == 1) paths.Hit(c.before == -1 ? 0 : middle ? 2 : 1);
            else paths.Hit(branch);
            const int32_t j = c.j[c.before & 1];
            if (middle && how == 0 && j < 0) paths.Hit(j == -1 ? 3 : 4);
            if (sseRc != mode.rc) paths.Hit(5);
            if (how == 1) paths.Hit(6);
            if (c.faceAt != 0x18) paths.Hit(7);
            if (slot == 3 && middle) paths.Hit(8 + c.headingKind);
            if (slot == 4 && middle) {
                const float *const s = reinterpret_cast<const float *>(c.kindOut[7]), *const d = reinterpret_cast<const float *>(c.kindOut[6]);
                const float cross = s[1] * d[0] - d[1] * s[0];
                paths.Hit(cross != cross ? 8 : 0.0f > cross ? 9 : 10);
            }
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
    }
    for (unsigned i = 0; i < used; ++i)
        if (paths.hits[i] < 40) ctx.Fail("%s: path %s hit %u times (40 wanted)", what, kNames[slot][i], paths.hits[i]);
}
DIFF_TEST(Strategy_Position, 0xa28420) { TestFace(ctx, 1); }
DIFF_TEST(Strategy_Direction, 0xa281d0) { TestFace(ctx, 2); }
DIFF_TEST(Strategy_Heading, 0xa283b0) { TestFace(ctx, 3); }
DIFF_TEST(Strategy_Curvature, 0xa28040) { TestFace(ctx, 4); }

} // namespace
