// Fixture of the cChoreoRequestAnim tests (lane 261124s, row CH-3): tests/anim_choreo_request_anim.cpp. Built on chorq
// (tests/anim_choreo_fx.h: the world of the base's members, its fakes, the stream script), read only.
//
// A request is the complete object (gShape.bytes: 0x10c, or 0x110 for nTSSG::cChoreoRequestAnimFromCamera, the side's
// first block): the side's constructor runs with flag 1 (the most-derived: it lays the vbptrs itself), then the base's drawn members (+0x08 .. +0xc8) and ours: the targets
// (+0xc8, a vector of counted cIGZUnknown pointers in its own block), their transforms (+0xd4, 7 floats each, in another),
// WordE0, HoldTime and Phase. The side's second block is a transform argument (7 floats).
//
// The fakes added to chorq's, each from the real object it stands for:
//   kSource     the source request (cIChoreoRequest face of another request, src/sg/cIChoreoRequest.h): 2 Update(now)
//               (logged; the fake's progress does not move), 40 Progress (value[0]), 49 Rate (value[1]), floats in st0, 34
//               Animation (value[2]: kAlt or null). Its vbptr word 1 is kSrcUnk (counted), so slot 2 is free for Update.
//   kAlt        the source's animation (cIAnimResource): 36 Word0AsFloat (value[0]: the source clip's length).
//   kBlend      chorq's blend, plus 19 Evaluate(time) (cIBlendFunction2, src/sg/cBlendFunction2.h): value[2], logged with
//               its argument.
//   kTarget2, kTarget3   plain counted cIGZUnknowns (targets, with chorq's kObj70 and kObjAlt).
//
// Drawn words (lane 261125a): every word LayAnim lays from a draw (the fill, the base's members, the transforms, WordE0,
// HoldTime's word, Phase), the fakes' drawn floats and each call's arguments are registered (normwords::Drawn) as laid,
// and the dumps (AWord, the Mapped* functions) compare a registered word as it is instead of through SideWord. Before,
// HoldTime's word (+0xe4: the bool under three drawn bytes, which both sides leave as laid) of seed 195 once equalled an
// address 0xf0 into a live heap block on one side only, so it was a record there and raw on the other: 7 tests failed in
// one full run (validation 20261125-085331) and passed alone. A registered word still compares exactly (raw on both
// sides), and a heap pointer equal to one is raw on one side only: a failure, never a pass.
#pragma once
#include <initializer_list>
#include "anim_choreo_fx.h"
#include "sg/cChoreoRequestAnim.h"
#include "sg/cChoreoRequestAnimFromCamera.h"

#define CHORQA_TABLES(X)                                                                                                   \
    X(CraVt, "??_7cChoreoRequestAnim@nGZSceneDBAnim@@6BcChoreoRequest@1@@", 0xe621f4)                                      \
    X(CraVtUnknown, "??_7cChoreoRequestAnim@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe62204)                                   \
    X(CraVtFace, "??_7cChoreoRequestAnim@nGZSceneDBAnim@@6BcIChoreoRequest@1@@", 0xe62214)                                 \
    X(CraVtAnim, "??_7cChoreoRequestAnim@nGZSceneDBAnim@@6BcIChoreoRequestAnim@1@@", 0xe62318)                             \
    X(CraVbt, "??_8cChoreoRequestAnim@nGZSceneDBAnim@@7BcChoreoRequest@1@@", 0xe62344)                                     \
    X(CraVbtFace, "??_8cChoreoRequestAnim@nGZSceneDBAnim@@7BcIChoreoRequest@1@@", 0xe62354)                                \
    X(CraVbtAnim, "??_8cChoreoRequestAnim@nGZSceneDBAnim@@7BcIChoreoRequestAnim@1@@", 0xe6235c)
VTFACES_TABLES(CHORQA_TABLES);
// nTSSG::cChoreoRequestAnimFromCamera's (its marker face's vbtable is the `7B@` one).
#define CHORQC_TABLES(X)                                                                                                   \
    X(CrcVt, "??_7cChoreoRequestAnimFromCamera@nTSSG@@6BcChoreoRequest@nGZSceneDBAnim@@@", 0xdb4e40)                      \
    X(CrcVtUnknown, "??_7cChoreoRequestAnimFromCamera@nTSSG@@6BcIGZUnknown@@@", 0xdb4e50)                                  \
    X(CrcVtFace, "??_7cChoreoRequestAnimFromCamera@nTSSG@@6BcIChoreoRequest@nGZSceneDBAnim@@@", 0xdb4e60)                 \
    X(CrcVtAnim, "??_7cChoreoRequestAnimFromCamera@nTSSG@@6BcIChoreoRequestAnim@nGZSceneDBAnim@@@", 0xdb4f64)             \
    X(CrcVbt, "??_8cChoreoRequestAnimFromCamera@nTSSG@@7BcChoreoRequest@nGZSceneDBAnim@@@", 0xdb4f90)                     \
    X(CrcVbtFace, "??_8cChoreoRequestAnimFromCamera@nTSSG@@7BcIChoreoRequest@nGZSceneDBAnim@@@", 0xdb4fa4)                \
    X(CrcVbtAnim, "??_8cChoreoRequestAnimFromCamera@nTSSG@@7BcIChoreoRequestAnim@nGZSceneDBAnim@@@", 0xdb4fac)            \
    X(CrcVbtMarker, "??_8cChoreoRequestAnimFromCamera@nTSSG@@7B@", 0xdb4fb8)
VTFACES_TABLES(CHORQC_TABLES);

namespace chorqa {

using namespace chorq;

enum : unsigned { kSrcUnk = 21, kTarget2 = 22, kTarget3 = 23 };
static_assert(kTarget3 < svcfx::kFakes);
constexpr uint32_t kIidAnim = cIChoreoRequestAnim::kIid;
constexpr unsigned kMaxTargets = 4;
constexpr uint32_t kArgTransform = 0x7a7a0001; // an argument word: the side's transform block

// A float getter with one float argument (st0), logged with it.
template <unsigned S, unsigned W> float __fastcall FloatOf1(svcfx::Obj *self, void *, float x)
{
    Ev(evFloat), Ev(Index(self)), Ev(S), Ev(Fl(x));
    return AsFloat(self->value[W]);
}

// ---- a world: the base's (chorq's) and ours ----
struct AWorld {
    World w;
    unsigned count, cap, tfCap;                 // the targets (both lists have `count`), each list's capacity
    uint32_t target[kMaxTargets];               // the elements (fakes or null)
    uint32_t tf[kMaxTargets][7];                // the transforms
    uint32_t wordE0, hold, phase;
    uint32_t srcProgress, srcRate, srcLength, blendEval;
    bool srcAnim;
};

inline uint32_t SomeTarget(std::mt19937 &rng)
{
    return Pick(rng, {P(&F(kObj70)), P(&F(kObjAlt)), P(&F(kTarget2)), P(&F(kTarget3)), 0});
}

inline AWorld DrawAnim(std::mt19937 &rng)
{
    AWorld a{};
    a.w = DrawWorld(rng);
    a.count = rng() % kMaxTargets;
    a.cap = a.count + (rng() % 3 ? 0 : 1);
    a.tfCap = a.count + (rng() % 3 ? 0 : 1);
    for (uint32_t &t : a.target) t = SomeTarget(rng);
    for (auto &t : a.tf)
        for (uint32_t &f : t) f = Fl(Uni(rng, -10.0f, 10.0f));
    a.wordE0 = rng() % 2 ? rng() : rng() % 4;
    a.hold = (rng() & ~0xffu) | (rng() % 4 == 0);
    // narrowing: the phase is finite and small (an infinite one never wraps into 0..1: the loop never ends)
    a.phase = rng() % 3 ? Fl(0.0f) : Pick(rng, {Fl(Uni(rng, -3.0f, 3.0f)), Fl(1.0f), Fl(-1.0f), 0x7fc00000, Fl(-0.0f)});
    a.srcProgress = Pick(rng, {Fl(0.0f), Fl(1.0f), Fl(0.5f), Fl(Uni(rng, -0.5f, 1.5f)), Fl(Uni(rng, 0.0f, 1.0f))});
    a.srcRate = rng() % 3 ? Fl(1.0f) : Fl(Uni(rng, -2.0f, 2.0f));
    a.srcLength = Pick(rng, {Fl(0.0f), Fl(-1.0f), Fl(Uni(rng, 0.5f, 10.0f)), Fl(Uni(rng, 0.5f, 10.0f))});
    a.srcAnim = rng() % 3;
    a.blendEval = Fl(Uni(rng, 0.0f, 1.0f));
    return a;
}

inline uint32_t SourceUpdate(svcfx::Obj *, uint32_t *) { return 0; }

// The factory tests' new object word at off, with the bytes its constructor never writes read as kSideFill. Those
// bytes (padding after a flag or a short) keep whatever the allocator left, in the image as in ours, so the original
// does not determine them. Without the harness's sweep the allocator stand-in (anfx::SideBlock) fills both sides'
// blocks with kSideFill (no change); under TS2_HEAP_FILL each block gets its own byte, so they differed by side (lane
// 261125a, a narrowing). The lists come from the original's new block under that sweep: the bytes still holding the
// block's fill on every seed. Matching on the fill byte instead failed falsely when a written byte equalled it.
inline uint32_t Unwritten(uint32_t w, uint32_t off, std::initializer_list<uint32_t> bytes)
{
    for (uint32_t b : bytes)
        if (b - off < 4) w = (w & ~(0xffu << 8 * (b - off))) | uint32_t(kSideFill) << 8 * (b - off);
    return w;
}

// A dumped word: as it is when it is a drawn word laid this side or the one before (above), else through SideWord.
inline uint32_t AWord(uint32_t w) { return normwords::IsDrawn(w) ? w : SideWord(w); }

inline void BuildAnimFakes(const AWorld &a)
{
    for (uint32_t v : {a.srcProgress, a.srcRate, a.srcLength, a.blendEval}) normwords::Drawn(v);
    for (unsigned c : {kSrcUnk, kTarget2, kTarget3}) F(c).Set(1, ""), F(c).Set(2, "");
    Vbt(kSource, {int(kSrcUnk)});
    F(kSource).Set(2, "d", 0u, &SourceUpdate);
    F(kSource).table[40] = Code(&FloatOf<40, 0>), F(kSource).table[49] = Code(&FloatOf<49, 1>);
    F(kSource).Set(34, "", 0u, &Value<2>);
    F(kSource).value[0] = a.srcProgress, F(kSource).value[1] = a.srcRate;
    F(kSource).value[2] = a.srcAnim ? P(&F(kAlt)) : 0;
    F(kAlt).table[36] = Code(&FloatOf<36, 0>), F(kAlt).value[0] = a.srcLength;
    F(kBlend).table[19] = Code(&FloatOf1<19, 2>), F(kBlend).value[2] = a.blendEval;
}

// A list's storage laid (begin, end, capacity at `at`): `count` elements of `words` words from `from` (drawn words when
// `drawn`: the transforms' floats; the targets are fakes' addresses, left to SideWord).
inline void LayList(uint8_t *at, unsigned count, unsigned cap, unsigned words, const uint32_t *from, bool drawn = false)
{
    uint8_t *storage = nullptr;
    if (cap) {
        storage = static_cast<uint8_t *>(Block(cap * words * 4));
        for (unsigned i = 0; i < count * words; ++i) Put(storage + 4 * i, drawn ? normwords::Drawn(from[i]) : from[i]);
    }
    PutP(at, storage), PutP(at + 4, storage + 4 * words * count), PutP(at + 8, storage + 4 * words * cap);
}

inline uint32_t MappedAnim(uint32_t w)
{
    return SideWord(VTFACES_MAP(CHORQA_TABLES, w, VTFACES_MAP(CHORQ_TABLES, w, w)));
}

// The class under test: cChoreoRequestAnim, or a subclass (the camera tests in tests/anim_choreo_request_anim.cpp set
// kCameraShape for their span with ShapeScope): its size, the image's constructor and ours, its words with our tables as the image's,
// its vbtable words (the constructor test's part case).
struct Shape {
    uint32_t bytes;
    uint32_t ctor;
    const uint8_t *ours;
    uint32_t (*mapped)(uint32_t);
    int32_t vbt[5];
    unsigned vbtWords;
};
inline Shape gShape{cChoreoRequestAnim::kSize, 0x9d7600, &AN_cChoreoRequestAnim_Constructor, &MappedAnim,
                    {-4, 0xec, 0xf4, 0x100}, 4};
inline uint32_t MappedCamera(uint32_t w)
{
    return SideWord(VTFACES_MAP(CHORQC_TABLES, w, VTFACES_MAP(CHORQA_TABLES, w, VTFACES_MAP(CHORQ_TABLES, w, w))));
}
// nTSSG::cChoreoRequestAnimFromCamera: 0x110 bytes, its vbtable gains word 4 (the marker face at +0x10c).
inline const Shape kCameraShape{nTSSG::cChoreoRequestAnimFromCamera::kSize, 0x2bbed0,
                                &nTSSG::AN_cChoreoRequestAnimFromCamera_Constructor, &MappedCamera,
                                {-4, 0xec, 0xf4, 0x100, 0x108}, 5};
struct ShapeScope {
    Shape saved = gShape;
    explicit ShapeScope(const Shape &s) { gShape = s; }
    ~ShapeScope() { gShape = saved; }
};
inline Ctor OriginalCtor(difftest::Context &ctx) { return ctx.Original<Ctor>(gShape.ctor); }
inline Ctor OurCtor() { return reinterpret_cast<Ctor>(const_cast<uint8_t *>(gShape.ours)); }

inline uint8_t *LayAnim(const AWorld &a, Ctor ctor, bool members = true)
{
    const uint32_t bytes = gShape.bytes;
    uint8_t *const obj = static_cast<uint8_t *>(Block(bytes));
    std::mt19937 fill(a.w.fill);
    for (uint32_t i = 0; i < bytes; i += 4) Put(obj + i, normwords::Drawn(fill()));
    ctor(obj, nullptr, 1);
    void *const transform = Block(sizeof(a.w.transform));
    std::memcpy(transform, a.w.transform, sizeof(a.w.transform));
    normwords::DrawnBytes(transform, sizeof(a.w.transform));
    if (!members) return obj;
    for (unsigned off = 0x08; off < 0xc8; off += 4) Put(obj + off, normwords::Drawn(M(a.w, off)));
    LayList(obj + 0xc8, a.count, a.cap, 1, a.target);
    LayList(obj + 0xd4, a.count, a.tfCap, 7, a.tf[0], true);
    for (uint32_t off : {0xe0u, 0xe4u, 0xe8u})
        Put(obj + off, normwords::Drawn(off == 0xe0 ? a.wordE0 : off == 0xe4 ? a.hold : a.phase));
    return obj;
}

inline uint8_t *StartAnim(const AWorld &a, Ctor ctor, bool members = true)
{
    StartSide();
    gWorld = a.w;
    BuildFakes(a.w);
    BuildAnimFakes(a);
    std::memcpy(gScript, a.w.script, sizeof(gScript));
    gPos = 0;
    svcfx::AddRange(gOut, sizeof(gOut), kOutTag);
    gOut[0] = gOut[1] = 0x5e5e5e5e;
    return LayAnim(a, ctor, members);
}

// A list's live elements (the words past its end are the library's).
inline void LiveList(Blob &b, const uint8_t *at, unsigned words)
{
    uint32_t begin, end;
    std::memcpy(&begin, at, 4), std::memcpy(&end, at + 4, 4);
    const uint32_t bytes = end - begin;
    b.push_back(bytes);
    if (!begin || end < begin || bytes > 4 * words * 16) return;
    for (uint32_t i = 0; i < bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, reinterpret_cast<const void *>(uintptr_t(begin + i)), 4);
        b.push_back(AWord(w));
    }
}

// What a call left: the object (our tables as the image's), the lists' live elements, every fake's count and words, the
// out word, the script's position, the calls.
inline void AOutcome(Blob &b, const uint8_t *obj)
{
    for (size_t i = 0; i < gShape.bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, obj + i, 4);
        b.push_back(gShape.mapped(w));
    }
    LiveList(b, obj + 0xc8, 1);
    LiveList(b, obj + 0xd4, 7);
    for (unsigned i = 0; i < svcfx::kFakes; ++i) {
        b.push_back(uint32_t(F(i).refs));
        for (uint32_t v : F(i).value) b.push_back(AWord(v));
    }
    b.push_back(svcfx::NormOut(gOut[0]));
    b.push_back(gPos);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

// ---- the operations ----
// The arguments beyond chorq's: AddTarget's (an object, a transform or null), an index below the count, a time.
constexpr Args aTarget = Args(100), aIndex = Args(101), aTime = Args(102), aIid = Args(103);

inline uint8_t *APlace(uint8_t *obj, char place)
{
    switch (place) {
    case 'm': return obj;
    case 'u': return obj + cChoreoRequestAnim::kUnknown;
    case 'f': return obj + cChoreoRequestAnim::kFace;
    case 'a': return obj + cChoreoRequestAnim::kAnimFace;
    }
    std::abort();
}

inline void DrawAArgs(const Op &op, std::mt19937 &rng, uint32_t *a)
{
    switch (unsigned(op.args)) {
    case aTarget:
        a[0] = SomeTarget(rng), a[1] = rng() % 4 ? kArgTransform : 0, a[2] = 0;
        return;
    case aIndex: a[0] = a[1] = a[2] = 0; return; // drawn by the tweak (below the world's count)
    case aTime:
        a[1] = a[2] = 0;
        a[0] = rng() % 6 ? Fl(Uni(rng, -1.0f, 20.0f)) : Pick(rng, {0, Fl(-0.0f), Fl(1.0f), 0x7fc00000});
        return;
    case aIid:
        a[0] = Pick(rng, {1, kIid, kIidAnim, kIidLoco, nTSSG::cIChoreoRequestAnimFromCamera::kIid, rng()}), a[1] = rng() % 6 ? P(gOut) : 0, a[2] = 0;
        return;
    case aTransformObj: // SetAttachment through the face: the side's transform block and a drawn object
        DrawArgs(op, rng, a);
        a[0] = kArgTransform;
        return;
    }
    DrawArgs(op, rng, a);
}

// One op over the seeds: `slots` through the object's tables (else the bodies direct); `tweak(a, args, rng)` narrows or
// steers the world; `classify(a, args, paths)` hits the paths it takes.
template <size_t N, class Tweak, class Classify>
void RunAnim(difftest::Context &ctx, const char *test, const Op &op, bool slots, const char *const (&names)[N],
             Tweak &&tweak, Classify &&classify, unsigned wanted = 40, uint32_t seeds = 1500)
{
    Scope scope;
    Stands stands;
    Paths<N> paths{names};
    const Ctor ctors[2] = {OriginalCtor(ctx), OurCtor()};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 rng(seed);
        AWorld w = DrawAnim(rng);
        uint32_t a[3];
        DrawAArgs(op, rng, a);
        tweak(w, a, rng);
        classify(w, a, paths);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            uint8_t *const obj = StartAnim(w, ctors[side]);
            void *const self = APlace(obj, op.place);
            uint32_t args[3] = {a[0], a[1], a[2]};
            for (uint32_t &x : args)
                if (x == kArgTransform) x = P(gBlocks[1]);
            if (op.args == aTransform) args[0] = P(gBlocks[1]);
            for (uint32_t x : args) normwords::Drawn(x); // the drawn arguments a setter stores (a fake's address: harmless)
            void *const fn = slots ? vtfaces::SlotOf(self, unsigned(op.slot)) : side ? op.ours : ctx.Original<void *>(op.rva);
            Blob &b = outcome[side];
            uint32_t r = 0;
            b.push_back(uint32_t(Ended([&] { r = CallOp(fn, self, op.nargs, args, op.ret); })));
            b.push_back(Result(op.ret, r));
            AOutcome(b, obj);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    paths.Check(ctx, test, wanted);
}

// The constructor over the seeds: flag 1 (a request of its own: it lays the vbptrs), and flag 0 (a subclass's part, as
// cChoreoRequestAnimFromCamera's constructor calls it) on a laid vbptr at this layout's places and moved ones.
inline void TestAnimConstructor(difftest::Context &ctx, const char *test)
{
    Scope scope;
    const Ctor ctors[2] = {OriginalCtor(ctx), OurCtor()};
    static int32_t layouts[2][5];
    for (unsigned i = 0; i < 5; ++i) {
        layouts[0][i] = gShape.vbt[i];
        layouts[1][i] = i && i < gShape.vbtWords ? gShape.vbt[i] + 0x18 : gShape.vbt[i];
    }
    static const char *const names[] = {"most derived", "part, this layout", "part, moved"};
    Paths<3> paths{names};
    const uint32_t kRoom = gShape.bytes + 0x18;
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t fill = rng();
        const unsigned how = rng() % 3;
        paths.Hit(how);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            uint8_t *const obj = static_cast<uint8_t *>(Block(kRoom));
            std::mt19937 f(fill);
            for (uint32_t i = 0; i < kRoom; i += 4) Put(obj + i, f());
            if (how) PutP(obj + 4, layouts[how - 1]);
            Blob &b = outcome[side];
            uint32_t r = 0;
            b.push_back(uint32_t(Ended([&] { r = P(ctors[side](obj, nullptr, how ? 0 : 1)); })));
            b.push_back(Norm(r));
            for (size_t i = 0; i < kRoom; i += 4) {
                uint32_t w;
                std::memcpy(&w, obj + i, 4);
                b.push_back(gShape.mapped(w));
            }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
    paths.Check(ctx, test, 40);
}

} // namespace chorqa
