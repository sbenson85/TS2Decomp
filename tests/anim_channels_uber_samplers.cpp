// Differential tests for the Uber channels' samplers (src/sg/cChannelUberSamplers.cpp, lane 261117s, row AN-2f):
// cChannelUberXYZ::Sample 0x9effc0.
//
// The channel is a 0xd4-byte block of seeded bytes with the fields the sampler reads set per case; every object it
// reaches is a fake of this file (a primary vtable, a vbptr whose word 1 leads to an unknown face at +8 for the "V"
// release). Each fake slot logs its id, its slot and its arguments (key fields relative to the channel, data objects
// by id) and answers what the case put in the fake: pointers, floats (st0 from a float), doubles (st0 from a double,
// the slots the original feeds to x87 arithmetic), ints, a rigid transform (slot 54) or a thrown int (slots 0 and
// 37, inside the original's EH frame). The math helpers (QuatFromAxisAngle, QuatRotate, the RigidTransform3 members)
// are the real ones: the image's on the original side, ours on ours.
//
// Each case draws an x87 precision (24 or 53 bits) and rounding mode and an SSE rounding mode, and compares the x87
// control word and the MXCSR control bits after the call. At 24-bit precision the doubles the fakes return are
// floats (see the source's note on what is not modelled). Cases that turn about an axis draw every rounding mode too: QuatFromAxisAngle
// 0xc63510 follows the x87 rounding control since lane 261117r's SinCos87 fix.
#include "anim_channels_fixture.h"
#include "sg/AnimChannels.h"

#include <float.h>
#include <vector>
#include <xmmintrin.h>

namespace {

using namespace nGZSceneDBAnim;
using anfx::Bits;
using anfx::Blob;
using anfx::Float;
using anfx::Paths;
using anfx::SomeFloat;

std::vector<uint32_t> gLog;
const uint8_t *gChannel = nullptr;

constexpr int kSlots = 72;

struct Fake {
    void *const *vt;       // +0x00
    const int32_t *vbptr;  // +0x04  word 1 = 4: the unknown face at +8
    void *const *unkVt;    // +0x08
    uint32_t id;           // +0x0c
    void *ptr[kSlots];     // pointer answers by slot
    uint32_t word[kSlots]; // float bits or int answers by slot
    double dbl[kSlots];    // double answers by slot
    uint32_t byArg[3];     // slot 6 (int): the answer by argument
    bool accept;           // slot 18's and slot 0's answer
    bool throws37;         // slot 37 throws
    bool throwsQuery;      // slot 0 stores, then throws
    void *query;           // slot 0's *ppv
    uint32_t rigid[7];     // slot 54's transform
    int32_t vbtable[2];
};

void Log(uint32_t a, uint32_t b, uint32_t c = 0, uint32_t d = 0)
{
    gLog.push_back(a), gLog.push_back(b), gLog.push_back(c), gLog.push_back(d);
}
uint32_t Rel(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(gChannel)); }
uint32_t IdOf(const Fake *f) { return f ? f->id : 0xffffu; }

template <int S> void *__fastcall FkPtr(Fake *f, void *)
{
    Log(0x100 + S, f->id);
    return f->ptr[S];
}
template <int S> float __fastcall FkFloat(Fake *f, void *)
{
    Log(0x200 + S, f->id);
    return Float(f->word[S]);
}
template <int S> double __fastcall FkDouble(Fake *f, void *)
{
    Log(0x300 + S, f->id);
    if (S == 37 && f->throws37) throw 37;
    return f->dbl[S];
}
float __fastcall FkValue(Fake *f, void *, int32_t arg)
{
    Log(0x406, f->id, uint32_t(arg));
    return Float(f->byArg[uint32_t(arg) % 3]);
}
int32_t __fastcall FkKind(Fake *f, void *)
{
    Log(0x516, f->id);
    return int32_t(f->word[22]);
}
bool __fastcall FkKeyed(Fake *f, void *, float key, const void *field, Fake *data)
{
    Log(0x612, f->id, Bits(key), Rel(field));
    Log(0x613, IdOf(data));
    return f->accept;
}
bool __fastcall FkQuery(Fake *f, void *, uint32_t riid, void **ppv)
{
    Log(0x700, f->id, riid);
    *ppv = f->query;
    if (f->throwsQuery) throw 0;
    return f->accept;
}
void __fastcall FkRigid(Fake *f, void *, void *out)
{
    Log(0x836, f->id);
    std::memcpy(out, f->rigid, sizeof(f->rigid));
}
uint32_t __fastcall FkReleaseV(uint8_t *unknown, void *)
{
    Log(0x902, reinterpret_cast<Fake *>(unknown - 8)->id);
    return 0;
}

// Slot 6 answers a float by argument (refC4_, ref28_) or, for ref20_, the second source (no arguments).
void *const *VTable(bool pointerSix)
{
    static void *vt[2][kSlots];
    void **t = vt[pointerSix];
    if (!t[0]) {
        t[0] = reinterpret_cast<void *>(&FkQuery);
        t[6] = pointerSix ? reinterpret_cast<void *>(&FkPtr<6>) : reinterpret_cast<void *>(&FkValue);
        t[12] = reinterpret_cast<void *>(&FkPtr<12>);
        t[18] = reinterpret_cast<void *>(&FkKeyed);
        t[19] = reinterpret_cast<void *>(&FkFloat<19>);
        t[22] = reinterpret_cast<void *>(&FkKind);
        t[28] = reinterpret_cast<void *>(&FkPtr<28>);
        t[35] = reinterpret_cast<void *>(&FkPtr<35>);
        t[36] = reinterpret_cast<void *>(&FkFloat<36>);
        t[37] = reinterpret_cast<void *>(&FkDouble<37>);
        t[50] = reinterpret_cast<void *>(&FkFloat<50>);
        t[53] = reinterpret_cast<void *>(&FkPtr<53>);
        t[54] = reinterpret_cast<void *>(&FkRigid);
        t[62] = reinterpret_cast<void *>(&FkFloat<62>);
        t[67] = reinterpret_cast<void *>(&FkDouble<67>);
        t[71] = reinterpret_cast<void *>(&FkPtr<71>);
    }
    return t;
}
void *const *UnknownVTable()
{
    static void *vt[3] = {nullptr, nullptr, reinterpret_cast<void *>(&FkReleaseV)};
    return vt;
}

enum : uint32_t {
    kTarget, kContext, kNode, kRef20, kSource, kSecond, kRefC4, kRaw88, kRef4c, kRef28, kRef64, kRef68, kRawA8, kRef14,
    kFakes
};

struct World {
    Fake fakes[kFakes];
    alignas(16) uint32_t nodeVec[3], offsetVec[3], contextRigid[7];
    alignas(16) uint8_t channel[0xe0];
    uint32_t out[8];
};
World gWorld;

// ---- values ----
// Mostly ordinary floats, sometimes the special ones (zeros, denormals, infinities, NaNs with payloads, huge).
float Value(std::mt19937 &rng)
{
    if (rng() % 4 == 0) return SomeFloat(rng);
    return float(int32_t(rng() % 4001) - 2000) / 256.0f + float(rng() % 1000) / 7919.0f;
}
// A quiet NaN with a drawn payload and sign; `shared` reuses one payload (a tie for the x87's NaN pick).
uint32_t NaNBits(std::mt19937 &rng, uint32_t shared)
{
    const uint32_t payload = shared ? shared : (rng() & 0x3fffffu);
    return (rng() % 2 ? 0x80000000u : 0u) | 0x7fc00000u | payload;
}
// A rotation: usually a unit quaternion, sometimes drawn floats.
void Quat(std::mt19937 &rng, uint32_t *q)
{
    float v[4];
    if (rng() % 10 == 0) {
        for (float &c : v) c = Value(rng);
    } else {
        float n = 0.0f;
        for (float &c : v) c = float(int32_t(rng() % 2001) - 1000) / 1000.0f, n += c * c;
        n = n > 0.0f ? 1.0f / std::sqrt(n) : 1.0f;
        for (float &c : v) c *= n;
    }
    for (int k = 0; k < 4; ++k) q[k] = Bits(v[k]);
}
void Rigid(std::mt19937 &rng, uint32_t *r)
{
    for (int k = 0; k < 3; ++k) r[k] = Bits(Value(rng));
    Quat(rng, r + 3);
}
// What a double-answering slot leaves in st0: a float, or at 53-bit precision sometimes a 53-bit value.
double Wide(std::mt19937 &rng, bool pc53)
{
    if (pc53 && rng() % 3 == 0) {
        const double d = double(Value(rng));
        return d * (1.0 + double(rng() % 0xfffff + 1) / 4503599627370496.0 * 4096.0);
    }
    return double(Value(rng));
}

// ---- the case ----
struct Case {
    int32_t mode;
    bool target, context, ref14, nodeNull, accept20, accept4c, secondSource, axisRotates;
    int32_t axis, i94, i98, index90, kindA8;
    bool flagC, flag8c, flagAC, raw88, ref4c, placement, rawA8, throws37, throwsQuery;
    unsigned nanPick; // 0 none, 1 angle pair, 2 tie in the angle pair, 3 quotient pair
};

Case Draw(std::mt19937 &rng)
{
    static const int32_t modes[] = {1, 5, 9, 9, 7, 7, 7, 4, 4, 4, 6, 6, 6, 4, 6, 2, 3, 8, 0, 10, -4};
    Case c{};
    c.mode = modes[rng() % std::size(modes)];
    c.target = rng() % 30 != 0;
    c.context = c.mode == 4 || c.mode == 6 || c.mode == 7 || rng() % 4 != 0;
    c.ref14 = rng() % 5 != 0;
    c.nodeNull = rng() % 6 == 0;
    c.accept20 = rng() % 6 != 0;
    c.accept4c = rng() % 2;
    c.secondSource = rng() % 4 != 0;
    c.axis = rng() % 4 == 0 ? 3 : (rng() % 6 == 0 ? int32_t(4 + rng() % 3) - 6 * int32_t(rng() % 2) : int32_t(rng() % 3));
    c.i94 = rng() % 5 == 0 ? 3 : int32_t(rng() % 3);
    c.i98 = rng() % 3 == 0 ? 4 : (rng() % 3 == 0 ? 3 : int32_t(rng() % 3));
    c.index90 = int32_t(rng() % 3);
    c.kindA8 = rng() % 2 ? 1 : int32_t(rng() % 4);
    c.flagC = rng() % 2;
    c.flag8c = rng() % 3 == 0;
    c.flagAC = rng() % 3 == 0;
    c.raw88 = rng() % 3 != 0;
    c.ref4c = rng() % 2;
    c.placement = rng() % 3 == 0;
    c.rawA8 = rng() % 3 == 0;
    c.throws37 = rng() % 25 == 0;
    c.throwsQuery = rng() % 40 == 0;
    c.nanPick = rng() % 6 == 0 ? 1 + rng() % 3 : 0;
    // ref4c_'s key comes from the context, which the original does not check there: no ref4c_ without a context.
    if (!c.context) c.ref4c = false;
    return c;
}

void InitFake(Fake &f, uint32_t id, std::mt19937 &rng)
{
    std::memset(&f, 0, sizeof(f));
    f.vt = VTable(id == kRef20);
    f.vbtable[0] = 0;
    f.vbtable[1] = 4;
    f.vbptr = f.vbtable;
    f.unkVt = UnknownVTable();
    f.id = 0xf00 + id;
    for (uint32_t &w : f.word) w = Bits(Value(rng));
    for (uint32_t &w : f.byArg) w = Bits(Value(rng));
    Rigid(rng, f.rigid);
}

// Builds the world of one side from the case and its seed (the same on both sides).
void Build(const Case &c, uint32_t seed, bool pc53)
{
    World &w = gWorld;
    std::mt19937 rng(seed * 7 + 1);
    for (uint32_t i = 0; i < kFakes; ++i) InitFake(w.fakes[i], i, rng);
    Fake *const f = w.fakes;
    for (uint32_t &v : w.nodeVec) v = Bits(Value(rng));
    for (uint32_t &v : w.offsetVec) v = Bits(Value(rng));
    Rigid(rng, w.contextRigid);
    for (size_t i = 0; i < sizeof(w.channel); i += 4) anfx::Put(w.channel + i, uint32_t(rng()));
    for (uint32_t &v : w.out) v = uint32_t(rng());

    f[kTarget].ptr[12] = c.context ? &f[kContext] : nullptr;
    f[kContext].ptr[28] = c.nodeNull ? nullptr : &f[kNode];
    f[kContext].ptr[53] = w.contextRigid;
    f[kNode].ptr[71] = w.nodeVec;
    f[kRef20].accept = c.accept20;
    f[kRef20].ptr[6] = &f[kSource];
    f[kSource].query = c.secondSource ? &f[kSecond] : nullptr;
    f[kSource].throwsQuery = c.throwsQuery;
    f[kSecond].throws37 = c.throws37;
    f[kRef4c].accept = c.accept4c;
    f[kRawA8].word[22] = uint32_t(c.kindA8);
    f[kRawA8].ptr[35] = w.offsetVec;
    for (uint32_t i = 0; i < kFakes; ++i) f[i].dbl[37] = Wide(rng, pc53), f[i].dbl[67] = Wide(rng, pc53);
    // Some angles of 0 (either sign): no turn.
    if (rng() % 5 == 0) f[kContext].word[50] = rng() % 2 ? 0x80000000u : 0u, f[kSecond].dbl[37] = rng() % 2 ? -0.0 : 0.0;
    if (rng() % 6 == 0) f[kRawA8].word[19] = f[kRawA8].word[36] = rng() % 2 ? 0x80000000u : 0u;
    // ref28_'s curve: below 0, in [0, 1], above 1, or special.
    for (uint32_t &v : f[kRef28].byArg) v = Bits(rng() % 4 == 0 ? -0.25f : rng() % 3 == 0 ? 1.5f : Value(rng));

    uint8_t *const ch = w.channel;
    auto put = [ch](uint32_t at, uint32_t v) { anfx::Put(ch + at, v); };
    auto putP = [ch](uint32_t at, const void *p) { anfx::PutP(ch + at, p); };
    ch[0x0c] = c.flagC ? uint8_t(1 + rng() % 255) : 0;
    put(0x10, uint32_t(c.mode));
    putP(0x14, c.ref14 ? &f[kRef14] : nullptr);
    putP(0x18, c.target ? &f[kTarget] : nullptr);
    putP(0x20, &f[kRef20]);
    put(0x24, uint32_t(c.axis));
    putP(0x28, &f[kRef28]);
    putP(0x4c, c.ref4c ? &f[kRef4c] : nullptr);
    putP(0x64, c.placement || rng() % 4 == 0 ? &f[kRef64] : nullptr);
    putP(0x68, c.placement ? &f[kRef68] : nullptr);
    {
        uint32_t own[7];
        Rigid(rng, own);
        std::memcpy(ch + 0x6c, own, sizeof(own));
    }
    putP(0x88, c.raw88 ? &f[kRaw88] : nullptr);
    ch[0x8c] = c.flag8c ? uint8_t(1 + rng() % 255) : 0;
    put(0x90, uint32_t(c.index90));
    put(0x94, uint32_t(c.i94));
    put(0x98, uint32_t(c.i98));
    // The scale terms: usually near 1, sometimes anything.
    for (uint32_t at : {0x9cu, 0xa0u, 0xa4u})
        put(at, Bits(rng() % 3 ? float(int32_t(rng() % 401) - 200) / 100.0f : Value(rng)));
    if (rng() % 10 == 0) put(0xa0, NaNBits(rng, 0)); // the side factor a NaN: the side test is unordered
    putP(0xa8, c.rawA8 ? &f[kRawA8] : nullptr);
    ch[0xac] = c.flagAC ? uint8_t(1 + rng() % 255) : 0;
    putP(0xc4, rng() % 10 ? &f[kRefC4] : nullptr);
    for (uint32_t at : {0xc8u, 0xccu, 0xd0u}) put(at, Bits(Value(rng)));
    if (c.mode == 4 || c.mode == 6) putP(0xc4, &f[kRefC4]); // the values' source must be there

    // NaN pairs at the x87 operations: the angle and the second source's answer, or the quotient's operands.
    if (c.nanPick == 1 || c.nanPick == 2) {
        const uint32_t shared = c.nanPick == 2 ? (rng() & 0x3fffffu) | 1u : 0u;
        f[kContext].word[50] = NaNBits(rng, shared);
        const uint32_t other = NaNBits(rng, shared);
        f[kSecond].dbl[37] = double(Float(other));
        if (pc53 && c.nanPick == 1 && rng() % 2) {
            uint64_t bits;
            std::memcpy(&bits, &f[kSecond].dbl[37], 8);
            bits |= rng() & 0x1fffffffu; // a payload a float cannot hold
            std::memcpy(&f[kSecond].dbl[37], &bits, 8);
        }
    } else if (c.nanPick == 3) {
        f[kRaw88].dbl[67] = double(Float(NaNBits(rng, 0)));
        put(0xa4, NaNBits(rng, 0));
        // The curve a NaN of its own payload too: it meets the NaN scale value in the weighing product.
        if (rng() % 2) f[kRef28].byArg[0] = NaNBits(rng, 0);
    }
}

unsigned X87Control()
{
    unsigned x87 = 0;
    __control87_2(0, 0, &x87, nullptr);
    return x87;
}

struct Modes {
    difftest::X87Pc pc;
    unsigned x87Rc, sseRc;
};

// The x87 and SSE rounding for a scope (the precision is difftest::X87Precision's).
struct RoundingScope {
    unsigned x87 = 0, sse = 0;
    RoundingScope(unsigned x87Rc, unsigned sseRc)
    {
        __control87_2(0, 0, &x87, &sse);
        unsigned a, b;
        __control87_2(x87Rc, _MCW_RC, &a, nullptr);
        __control87_2(sseRc, _MCW_RC, nullptr, &b);
    }
    ~RoundingScope()
    {
        unsigned a, b;
        __control87_2(x87, _MCW_RC, &a, nullptr);
        __control87_2(sse, _MCW_RC, nullptr, &b);
    }
};

enum PathId {
    pNoTarget, pOutOfRange, pCopy, pNeedsRef14, pNodeNull, pRefused7, pNode, pRefused46, pValues, pSecondSource,
    pNoSecond, pNoTurn, pTurnAxis, pTurnIdentity, pScaleCurveLow, pScaleCurve, pScaleNoCurve, pScaleAll, pScaleSide,
    pScaleOther, pSideNaN, pFlip, pPlacePoint, pPlaceTurn, pA8Kind1, pA8Other, pWorld, pThrows, pNaNPair, pNaNTie, pPc24, pPc53
};
const char *const kPathNames[] = {
    "no target", "mode out of range or 2/3/8", "modes 1/5/9 copy", "mode 9 without ref14_", "mode 7 no node",
    "mode 7 refused", "mode 7 node", "modes 4/6 refused", "modes 4/6 values", "second source", "no second source",
    "angle 0", "turned about an axis", "turned by the identity", "curve below 0", "curve 0 or above", "no curve",
    "scale all (i98 4)", "scale component", "scale another (i98 0-2)", "side factor a NaN", "sign flip", "placement point",
    "placement turn", "rawA8 kind 1", "rawA8 other kind", "context transform", "throws", "NaN pair", "NaN tie",
    "24-bit", "53-bit"};
static_assert(std::size(kPathNames) == pPc53 + 1);

// The paths a case takes, from what the case set up (checked by the comparison, counted here).
void Count(Paths<std::size(kPathNames)> &paths, const Case &c, bool pc53, int ended, bool sideNaN)
{
    paths.Hit(pc53 ? pPc53 : pPc24);
    if (!c.target) return paths.Hit(pNoTarget);
    const int32_t m = c.mode;
    if (m < 1 || m > 9 || m == 2 || m == 3 || m == 8) return paths.Hit(pOutOfRange);
    if (m == 9 && !c.ref14) return paths.Hit(pNeedsRef14);
    if (m == 7) {
        if (c.nodeNull) return paths.Hit(pNodeNull);
        if (!c.accept20) return paths.Hit(pRefused7);
        paths.Hit(pNode);
    } else if (m == 4 || m == 6) {
        if (!c.accept20) return paths.Hit(pRefused46);
        paths.Hit(pValues);
        if (c.axis != 3) {
            if (ended) return paths.Hit(pThrows);
            paths.Hit(c.secondSource ? pSecondSource : pNoSecond);
            if (c.nanPick == 2 && c.secondSource) paths.Hit(pNaNTie);
            if (c.nanPick == 1 && c.secondSource) paths.Hit(pNaNPair);
            paths.Hit(c.axis >= 0 && c.axis <= 2 ? pTurnAxis : pTurnIdentity);
        }
    } else {
        paths.Hit(pCopy);
    }
    if (c.i94 != 3 && c.raw88) {
        if (c.nanPick == 3) paths.Hit(pNaNPair);
        paths.Hit(c.ref4c ? pScaleCurve : pScaleNoCurve);
        paths.Hit(c.i98 == 4 ? pScaleAll : pScaleSide);
        if (c.i98 != 4 && c.i98 != 3) paths.Hit(pScaleOther);
        if (c.i98 != 4 && sideNaN) paths.Hit(pSideNaN);
    }
    if (c.flag8c) paths.Hit(pFlip);
    if (c.placement) paths.Hit(c.flagC ? pPlacePoint : pPlaceTurn);
    if (c.rawA8 && c.axis != 3) paths.Hit(c.kindA8 == 1 ? pA8Kind1 : pA8Other);
    if (c.flagAC && c.context) paths.Hit(pWorld);
}

void TestSampleXyz(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(void *, uint32_t, float *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9effc0), reinterpret_cast<Fn>(anfx::Addr(&cChannelUberXYZ::Sample))};
    static const Modes modes[] = {{difftest::X87Pc::Bits24, _RC_NEAR, _RC_NEAR}, {difftest::X87Pc::Bits53, _RC_NEAR, _RC_NEAR},
                                  {difftest::X87Pc::Bits24, _RC_UP, _RC_NEAR},   {difftest::X87Pc::Bits53, _RC_DOWN, _RC_NEAR},
                                  {difftest::X87Pc::Bits24, _RC_CHOP, _RC_UP},   {difftest::X87Pc::Bits53, _RC_UP, _RC_CHOP},
                                  {difftest::X87Pc::Bits24, _RC_DOWN, _RC_DOWN}, {difftest::X87Pc::Bits53, _RC_CHOP, _RC_NEAR}};
    Paths<std::size(kPathNames)> paths{kPathNames};
    unsigned curveLow = 0;
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 rng(seed * 5 + 3);
        const Case c = Draw(rng);
        Modes mode = modes[rng() % std::size(modes)];
        const bool pc53 = mode.pc == difftest::X87Pc::Bits53;
        Blob outcome[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Build(c, seed, pc53);
            gLog.clear();
            gChannel = gWorld.channel;
            uint8_t before[sizeof(gWorld.channel)];
            std::memcpy(before, gWorld.channel, sizeof(before));
            Blob &b = outcome[side];
            bool result = false;
            unsigned cwBefore = 0, cwAfter = 0, csrBefore = 0, csrAfter = 0;
            int thrown = 0;
            {
                difftest::X87Precision precision(mode.pc);
                RoundingScope rounding(mode.x87Rc, mode.sseRc);
                cwBefore = X87Control();
                csrBefore = _mm_getcsr();
                try {
                    result = fns[side](gWorld.channel, uint32_t(rng()), reinterpret_cast<float *>(gWorld.out + 2));
                } catch (int) {
                    thrown = 1;
                }
                cwAfter = X87Control();
                csrAfter = _mm_getcsr();
            }
            ended = thrown;
            b.push_back(uint32_t(thrown));
            b.push_back(result);
            b.push_back(cwAfter == cwBefore);
            b.push_back((csrAfter & ~0x3fu) == (csrBefore & ~0x3fu));
            b.insert(b.end(), std::begin(gWorld.out), std::end(gWorld.out));
            b.push_back(std::memcmp(before, gWorld.channel, sizeof(before)) == 0);
            b.insert(b.end(), gLog.begin(), gLog.end());
        }
        uint32_t sideWord = 0;
        std::memcpy(&sideWord, gWorld.channel + 0xa0, sizeof(sideWord));
        Count(paths, c, pc53, ended, std::isnan(Float(sideWord)));
        if (c.ref4c && c.raw88 && c.i94 != 3 && Float(gWorld.fakes[kRef28].byArg[0]) < 0.0f) ++curveLow;
        const Fake *const f = gWorld.fakes;
        if (!ended && (c.mode == 4 || c.mode == 6) && c.accept20 && c.axis != 3 && Float(f[kContext].word[50]) == 0.0f &&
            (!c.secondSource || f[kSecond].dbl[37] == 0.0))
            paths.Hit(pNoTurn);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "xyz sample", seed)) return;
    }
    paths.hits[pScaleCurveLow] = curveLow;
    paths.Check(ctx, "xyz sample");
}

} // namespace

DIFF_TEST(AnimChannels_UberXYZ_Sample, 0x9effc0) { TestSampleXyz(ctx); }
