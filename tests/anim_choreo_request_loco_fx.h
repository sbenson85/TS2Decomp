// Fixture of the cChoreoRequestLoco tests (lane 261125a): tests/anim_choreo_request_loco.cpp. Built on chorqa
// (tests/anim_choreo_request_anim_fx.h: its shape scope, its constructor test, its extra fakes) and chorq
// (tests/anim_choreo_fx.h: the base's world and fakes), both read only.
//
// A request is the complete object (0x18c bytes, the side's first block): the side's constructor with flag 1, then the
// base's drawn members (+0x08 .. +0xc8, chorq's world) and ours (+0xc8 .. +0x16c: the path, the counted objects, the
// headings, the speeds, the keys, the slot weights, Update's point and headings).
//
// The fakes changed from chorq's and chorqa's, each from the real object it stands for:
//   kPath      the request's cIPath (made by the locomotion request maker, MakeLocomotionRequest 0xae2280): counted
//              through its vbptr word 1; slot 18 StrategyPosition(out, time) (the drawn point into `out`), slot 20
//              StrategyHeading(time), slot 21 the turn at a time (a line in the time), slot 22 Length (chorq's).
//   kSpeed     the speed's cBlendFunction2 (src/sg/cBlendFunction2.h): counted through its vbptr word 1; slot 14 Length,
//              slot 19 Evaluate, slot 24 Integral (chorq's), slot 25 Solve(t, amount, &at).
//   kSrcUnk    the source request's cIGZUnknown (chorqa's): slot 0 QueryInterface, answering the loco view (kLoco) when
//              the world says the source is a locomotion request.
//   kLoco      that source's cIChoreoRequestLoco view (another cChoreoRequestLoco): vbptr word 2 its cIChoreoRequest face
//              (kSource: Rate is slot 49 there), slot 18 Path (kAlt), slot 24 Speed (chorq's).
//   kAlt       that source's path (a cIPath): slot 22 Length; and a parent node's slot 46 RemoveChild (cICompositionTreeNode,
//              src/sg/SGNodeInterfaces.h).
//   kNode      the request's node (the choreo node, cChoreoNode): counted through its vbptr word 1; slot 59 FindHandler
//              answering the locomotion handler (iid 0xdc152dbf, cChoreoHandlerLoco) as kEvHUnk, counted; other iids as
//              chorq's.
//   kAnimUnk   the active animation's cIGZUnknown (cActiveAnimLoco, src/sg/cActiveAnimLoco.h): slot 0 QueryInterface
//              answering cIActiveAnimLoco (0x3c15313a) as kTarget3 when the world says so (counted on kTarget2).
//   kTarget3   that cIActiveAnimLoco face: vbptr word 1 kTarget2 (its unknown); slot 0 PlanFromRequest(toEndPose,
//              addStill) and slot 1 Clear, logged.
//   kObj70, kObjAlt  display nodes (cICompositionTreeNode): slot 34 GetParent (null, kHandler or kAlt); kHandler slot 46
//              RemoveChild.
#pragma once
#include "anim_choreo_request_anim_fx.h"
#include "sg/cChoreoRequestLoco.h"

#include <bit>
#include <cmath>
#include <cstring>

#define CHORQLO_TABLES(X)                                                                                                  \
    X(CrloVt, "??_7cChoreoRequestLoco@nGZSceneDBAnim@@6BcChoreoRequest@1@@", 0xe67040)                                     \
    X(CrloVtUnknown, "??_7cChoreoRequestLoco@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe67050)                                  \
    X(CrloVtFace, "??_7cChoreoRequestLoco@nGZSceneDBAnim@@6BcIChoreoRequest@1@@", 0xe67060)                                \
    X(CrloVtLoco, "??_7cChoreoRequestLoco@nGZSceneDBAnim@@6BcIChoreoRequestLoco@1@@", 0xe67164)                            \
    X(CrloVbt, "??_8cChoreoRequestLoco@nGZSceneDBAnim@@7BcChoreoRequest@1@@", 0xe67200)                                    \
    X(CrloVbtFace, "??_8cChoreoRequestLoco@nGZSceneDBAnim@@7BcIChoreoRequest@1@@", 0xe67210)                               \
    X(CrloVbtLoco, "??_8cChoreoRequestLoco@nGZSceneDBAnim@@7BcIChoreoRequestLoco@1@@", 0xe67218)
VTFACES_TABLES(CHORQLO_TABLES);

namespace chorqlo {

using namespace chorqa;
using L = cChoreoRequestLoco;

constexpr uint32_t kNaN = 0x7fc00000, kInf = 0x7f800000;
constexpr uint32_t kHandlerLocoIid = 0xdc152dbf, kAnimLocoIid = 0x3c15313a;
constexpr uint32_t evPlan = 0xc7, evAnimClear = 0xc8;
constexpr unsigned kMemWords = (0x16c - 0xc8) / 4;

inline uint32_t MappedLoco(uint32_t w) { return SideWord(VTFACES_MAP(CHORQLO_TABLES, w, VTFACES_MAP(CHORQ_TABLES, w, w))); }
// 0x18c bytes; the vbtable's words 1..3 the faces (+0x170, +0x178, +0x184 from +4).
inline const Shape kLocoShape{L::kSize, 0xa1ff20, &AN_cChoreoRequestLoco_Constructor, &MappedLoco, {-4, 0x16c, 0x174, 0x180},
                              4};

// ---- a world: the base's (chorqa's AWorld, its own lists unused) and ours ----
struct LoWorld {
    AWorld a;
    uint32_t mem[kMemWords]; // +0xc8 .. +0x16c
    unsigned parent;         // the display node's parent: 0 none, 1 kHandler, 2 kAlt
    uint32_t otherLength;    // the source's path length
    bool srcLoco;            // the source answers the loco view
    bool animLoco;           // the node's animation answers cIActiveAnimLoco
    uint32_t pathHeading, turnSlope, turnOffset, pathPos[3];
    uint32_t solveOk, solveAt, blendLength, speedEval;
};
inline uint32_t &Mem(LoWorld &l, unsigned off) { return l.mem[(off - 0xc8) / 4]; }
inline uint32_t Mem(const LoWorld &l, unsigned off) { return l.mem[(off - 0xc8) / 4]; }

inline LoWorld DrawLoco(std::mt19937 &rng)
{
    LoWorld l{};
    l.a = DrawAnim(rng);
    // the extras from their own draws, so the base's world for a seed stays chorqa's
    std::mt19937 r(l.a.w.fill * 2654435761u ^ 0x10c0);
    Mem(l, 0xc8) = r() % 5 ? P(&F(kPath)) : 0;
    Mem(l, 0xcc) = Pick(r, {0, P(&F(kObj70)), P(&F(kObjAlt))});
    Mem(l, 0xd0) = Pick(r, {0, P(&F(kObj70)), P(&F(kObjAlt))});
    Mem(l, 0xd4) = Pick(r, {0, P(&F(kSpeed))});
    for (unsigned off : {0xd8u, 0xdcu, 0xe0u}) Mem(l, off) = Fl(Uni(r, -10.0f, 10.0f));
    Mem(l, 0xe4) = Pick(r, {1, 1, 2, 3, 5, 6, r() % 8});
    Mem(l, 0xe8) = Pick(r, {Fl(0.0f), Fl(-0.0f), Fl(Uni(r, -0.2f, 0.2f)), Fl(Uni(r, -0.2f, 0.2f))});
    Mem(l, 0xec) = Fl(std::fabs(AsFloat(Mem(l, 0xe8)))); // narrowing: SetSpeed keeps it the speed's size
    Mem(l, 0xf0) = Fl(Uni(r, -1.0f, 2.0f));
    Mem(l, 0xf4) = SomeProgress(r, AsFloat(M(l.a.w, 0x30)));
    const float weights[] = {0.0f, 0.001f, std::nextafter(0.001f, 1.0f), 1.0f, Uni(r, 0.0f, 1.0f)};
    Mem(l, 0xf8) = Fl(weights[r() % 5]);
    Mem(l, 0xfc) = r() % 3 ? r() % 200 : kNoEnd;
    for (unsigned off = 0x100; off < 0x16c; off += 4) Mem(l, off) = Fl(Uni(r, -10.0f, 10.0f));
    l.parent = r() % 3;
    l.otherLength = Fl(Uni(r, 0.5f, 10.0f)); // narrowing: a source walking a path has a length (it divides by it)
    l.srcLoco = r() % 3;
    l.animLoco = r() % 4;
    l.pathHeading = Fl(Uni(r, -4.0f, 4.0f));
    l.turnSlope = Fl(Uni(r, -1.0f, 1.0f)), l.turnOffset = Fl(Uni(r, -2.0f, 2.0f));
    for (uint32_t &p : l.pathPos) p = Fl(Uni(r, -20.0f, 20.0f));
    l.solveOk = (r() & ~0xffu) | r() % 2;
    l.solveAt = Fl(Uni(r, -10.0f, 300.0f));
    l.blendLength = Fl(Uni(r, -10.0f, 300.0f));
    l.speedEval = Fl(Uni(r, -1.0f, 1.0f));
    l.a.w.loco = true; // the base's view of this request: it is the loco view
    l.a.w.path = Mem(l, 0xc8) != 0;
    return l;
}

// ---- the fakes ----
inline LoWorld gLoco;

inline uint32_t PathPosition(svcfx::Obj *, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gLoco.pathPos, sizeof(gLoco.pathPos));
    return a[0];
}
inline float __fastcall PathTurnAt(svcfx::Obj *self, void *, float x)
{
    Ev(evFloat), Ev(Index(self)), Ev(21), Ev(Fl(x));
    return AsFloat(self->value[2]) * x + AsFloat(self->value[3]);
}
inline uint32_t SpeedSolve(svcfx::Obj *self, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &self->value[4], 4);
    return self->value[3];
}
inline uint32_t SourceQuery(svcfx::Obj *, uint32_t *a)
{
    if (a[0] != kIidLoco || !gLoco.srcLoco) return 0;
    ++F(kLoco).refs;
    PutP(reinterpret_cast<void *>(uintptr_t(a[1])), &F(kLoco));
    return 1;
}
inline uint32_t NodeFind(svcfx::Obj *self, uint32_t *a)
{
    if (a[0] != kHandlerLocoIid) return FindHandler(self, a);
    if (!gWorld.find) return 0;
    ++F(kEvHUnk).refs;
    PutP(reinterpret_cast<void *>(uintptr_t(a[1])), &F(kEvHUnk));
    return 1;
}
inline uint32_t AnimQuery(svcfx::Obj *, uint32_t *a)
{
    if (a[0] != kAnimLocoIid || !gLoco.animLoco) return 0;
    ++F(kTarget2).refs;
    PutP(reinterpret_cast<void *>(uintptr_t(a[1])), &F(kTarget3));
    return 1;
}
// PlanFromRequest's two bools: the image pushes EndWalk's whole argument words, ours the bytes; the plan reads the bytes
// (cActiveAnimLoco's PlanFromRequest), so only they are logged.
inline uint32_t Plan(svcfx::Obj *, uint32_t *a)
{
    Ev(evPlan), Ev(a[0] & 0xff), Ev(a[1] & 0xff);
    return 0;
}
inline uint32_t ClearMark(svcfx::Obj *, uint32_t *)
{
    Ev(evAnimClear);
    return 0;
}

inline void BuildLocoFakes(const LoWorld &l)
{
    Vbt(kPath, {-1});
    F(kPath).Set(18, "xd", 0u, &PathPosition);
    F(kPath).table[20] = Code(&FloatOf1<20, 1>), F(kPath).table[21] = Code(&PathTurnAt);
    F(kPath).value[1] = l.pathHeading, F(kPath).value[2] = l.turnSlope, F(kPath).value[3] = l.turnOffset;
    Vbt(kSpeed, {-1});
    F(kSpeed).table[14] = Code(&FloatOf<14, 1>), F(kSpeed).table[19] = Code(&FloatOf1<19, 2>);
    F(kSpeed).Set(25, "ddx", 0u, &SpeedSolve);
    F(kSpeed).value[1] = l.blendLength, F(kSpeed).value[2] = l.speedEval;
    F(kSpeed).value[3] = l.solveOk, F(kSpeed).value[4] = l.solveAt;
    F(kSrcUnk).Set(0, "dx", 0u, &SourceQuery);
    Vbt(kLoco, {-1, int(kSource)});
    F(kLoco).value[0] = P(&F(kAlt));
    F(kAlt).table[22] = Code(&FloatOf<22, 1>), F(kAlt).value[1] = l.otherLength;
    F(kAlt).Set(46, "p"), F(kHandler).Set(46, "p");
    Vbt(kNode, {-1});
    F(kNode).Set(59, "dxd", 0u, &NodeFind);
    F(kAnimUnk).Set(0, "dx", 0u, &AnimQuery);
    Vbt(kTarget3, {int(kTarget2)});
    F(kTarget3).Set(0, "xx", 0u, &Plan), F(kTarget3).Set(1, "", 0u, &ClearMark);
    const uint32_t parents[] = {0, P(&F(kHandler)), P(&F(kAlt))};
    for (unsigned c : {kObj70, kObjAlt}) F(c).Set(34, "", 0u, &Value<5>), F(c).value[5] = parents[l.parent];
}

inline uint8_t *StartLoco(const LoWorld &l, Ctor ctor)
{
    gLoco = l;
    uint8_t *const obj = StartAnim(l.a, ctor, false);
    // The words registered as drawn (as LayObject's), so one left as laid is raw on both sides: undrawn, a laid data word
    // that fell inside a live heap block on one side only was that block's record there (lane 261126ah: SomeBool's
    // 0x15937100 at +0xbc, seed 2628 of ChoreoRequestLoco_Slots, logged 0x80000058 on our side only).
    for (unsigned off = 0x08; off < 0xc8; off += 4) Put(obj + off, normwords::Drawn(M(l.a.w, off)));
    BuildLocoFakes(l);
    for (unsigned off = 0xc8; off < 0x16c; off += 4) Put(obj + off, normwords::Drawn(Mem(l, off)));
    return obj;
}

// What a call left: the object (our tables as the image's), every fake's count and words, the out word, the script's
// position, the calls.
inline void LoOutcome(Blob &b, const uint8_t *obj)
{
    for (size_t i = 0; i < L::kSize; i += 4) {
        uint32_t w;
        std::memcpy(&w, obj + i, 4);
        b.push_back(MappedLoco(w));
    }
    for (unsigned i = 0; i < svcfx::kFakes; ++i) {
        b.push_back(uint32_t(F(i).refs));
        for (uint32_t v : F(i).value) b.push_back(SideWord(v));
    }
    b.push_back(svcfx::NormOut(gOut[0]));
    b.push_back(gPos);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

// ---- the operations ----
constexpr Args aSpeedBlend = Args(120), aObject = Args(121), aEndWalk = Args(122), aSlot = Args(123),
               aSlotWeight = Args(124), aTurn = Args(125), aPath = Args(126);

inline uint8_t *LoPlace(uint8_t *obj, char place)
{
    switch (place) {
    case 'm': return obj;
    case 'u': return obj + L::kUnknown;
    case 'f': return obj + L::kFace;
    case 'l': return obj + L::kLocoFace;
    }
    std::abort();
}

inline void DrawLoArgs(const Op &op, std::mt19937 &rng, uint32_t *a)
{
    a[0] = a[1] = a[2] = 0;
    switch (unsigned(op.args)) {
    case aSpeedBlend: a[0] = Pick(rng, {P(&F(kSpeed)), P(&F(kBlend)), 0}); return;
    case aObject: a[0] = Pick(rng, {P(&F(kObj70)), P(&F(kObjAlt)), 0}); return;
    case aEndWalk: a[0] = rng() % 400, a[1] = SomeBool(rng), a[2] = SomeBool(rng); return;
    case aSlot: a[0] = rng() % L::kSlotWeights; return; // narrowing: every caller's index is below the count
    case aSlotWeight: a[0] = rng() % L::kSlotWeights, a[1] = Fl(Uni(rng, -2.0f, 2.0f)); return;
    case aTurn:
        a[0] = SomeBool(rng);
        a[1] = Pick(rng, {0, Fl(-1.0f), Fl(1.0f), Fl(0.5f), Fl(Uni(rng, 0.0f, 3.0f)), kNaN, kInf});
        return;
    case aPath: a[0] = Pick(rng, {P(&F(kPath)), P(&F(kAlt)), 0}); return;
    }
    DrawAArgs(op, rng, a);
}

// A call by its return: 'f' a float in st0 (its arguments as words), 'D' a double in st0 (both words), else chorq's.
inline void CallLoco(Blob &b, void *fn, void *self, unsigned n, const uint32_t *a, char ret)
{
    uint32_t r[2] = {0, 0};
    const bool ended = Ended([&] {
        if (ret == 'D') {
            const uint64_t bits = std::bit_cast<uint64_t>(reinterpret_cast<double(__fastcall *)(void *, void *)>(fn)(self, nullptr));
            r[0] = uint32_t(bits), r[1] = uint32_t(bits >> 32);
        } else if (ret == 'f' && n == 1) {
            r[0] = Fl(reinterpret_cast<float(__fastcall *)(void *, void *, uint32_t)>(fn)(self, nullptr, a[0]));
        } else if (ret == 'f' && n == 2) {
            r[0] = Fl(reinterpret_cast<float(__fastcall *)(void *, void *, uint32_t, uint32_t)>(fn)(self, nullptr, a[0], a[1]));
        } else {
            r[0] = Result(ret, CallOp(fn, self, n, a, ret));
        }
    });
    b.push_back(uint32_t(ended)), b.push_back(r[0]), b.push_back(r[1]);
}

// One op over the seeds, as chorqa::RunAnim: `slots` through the object's tables (else the bodies direct); `tweak(l,
// args, rng)` narrows or steers the world; `classify(l, args, paths)` hits the paths it takes.
template <size_t N, class Tweak, class Classify>
void RunLoco(difftest::Context &ctx, const char *test, const Op &op, bool slots, const char *const (&names)[N],
             Tweak &&tweak, Classify &&classify, unsigned wanted = 40, uint32_t seeds = 1500)
{
    ShapeScope shape(kLocoShape);
    Scope scope;
    Stands stands;
    Paths<N> paths{names};
    const Ctor ctors[2] = {OriginalCtor(ctx), OurCtor()};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 rng(seed);
        LoWorld l = DrawLoco(rng);
        uint32_t a[3];
        DrawLoArgs(op, rng, a);
        tweak(l, a, rng);
        l.a.w.path = Mem(l, 0xc8) != 0;
        classify(l, a, paths);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            uint8_t *const obj = StartLoco(l, ctors[side]);
            void *const self = LoPlace(obj, op.place);
            void *const fn = slots ? vtfaces::SlotOf(self, unsigned(op.slot)) : side ? op.ours : ctx.Original<void *>(op.rva);
            Blob &b = outcome[side];
            uint32_t args[3] = {a[0], a[1], a[2]};
            for (uint32_t &x : args)
                if (x == kArgTransform) x = P(gBlocks[1]);
            if (op.args == aTransform || op.args == aTransformObj) args[0] = P(gBlocks[1]); // an inherited setter: the side's block
            CallLoco(b, fn, self, op.nargs, args, op.ret);
            LoOutcome(b, obj);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    paths.Check(ctx, test, wanted);
}

// The factory: a new request (its words, our tables as the image's) or the allocator's failure.
inline void TestLocoCreate(difftest::Context &ctx, const char *test)
{
    ShapeScope shape(kLocoShape);
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0xa21150), &L::Create};
    Scope scope;
    for (uint32_t seed = 0; seed < 40; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            gFailAt = seed % 2;
            Blob &b = outcome[side];
            void *r = nullptr;
            b.push_back(uint32_t(Ended([&] { r = fns[side](); })));
            b.push_back(Norm(P(r)));
            if (r && gBlockCount) {
                for (uint32_t i = 0; i < L::kSize; i += 4) {
                    uint32_t w;
                    std::memcpy(&w, static_cast<uint8_t *>(gBlocks[0]) + i, 4);
                    b.push_back(MappedLoco(Unwritten(w, i, {0x15, 0x16, 0x17, 0x45, 0x46, 0x47, 0xb2, 0xb3, 0xbd, 0xbe, 0xbf, 0xc5, 0xc6, 0xc7})));
                }
            }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
}

} // namespace chorqlo
