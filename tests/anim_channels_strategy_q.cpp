// Differential tests for cChannelStrategyQ (src/sg/cChannelStrategyQ.{h,cpp}, lane 261117r, row AN-2c). Fixture:
// tests/anim_channels_fixture.h (operator new and the deletes recorded; the Q singleton's cell, 0x10f5ba0, is saved and
// restored here).
//
// The strategy face's bodies read `this` only for the mode byte (face - 0x10: gBuf + 0xc, the face at gBuf + 0x1c). Their
// cIChannelData arguments are fakes (kDst, kSrc0..): slot 1 answers value[1] (the values to write), 7 value[7] (the
// values to read), 8 value[0] (the flag, high bits garbage), 6 (Value, a float in st0) value[7][index]; SetValues (3)
// logs its pointer and the four floats it points at (a local of the body: its words are the result), SetFlag (4) the
// low byte it is handed. The value buffers are slices of gFloats holding quaternions of every class (unit, zero,
// opposite, nearly equal, unnormalised, NaNs with distinct payloads, denormals). The keys proxy (kKeys) answers slot 56
// (one key: the angles in degrees) and 54 (the two keys around the time) through custom fakes that write their out
// floats and log them, and 27 (the flag) value[3]. The bodies that reach x87 code (QuatSlerp, the key slots' fsincos)
// run under a drawn x87 precision and rounding mode and a drawn SSE rounding mode; the control word and MXCSR (without
// its flags) after the call are compared.
//
// Since lane 261122s the class is a real C++ class: our side calls the hook rows' adapters (the face as `this`) and our
// compiler's constructor, and the tests record a word that is one of our compiler's tables as the image's table of the
// same face (STRATEGY_Q_TABLES). AnimChannels_StrategyQ_Slots runs the tests again with our side calling through our
// compiler's own tables.
#include "anim_channels_fixture.h"
#include "sg/cChannelStrategyQ.h"
#include "vtable_faces.h"

#include <bit>
#include <cmath>
#include <cstring>
#include <immintrin.h>
#include <utility>
#include <vector>

// Our compiler's tables (tests/vtable_faces.h): the class's own primary, the cIGZUnknown face, the cIChannelStrategy
// face, and the vbtables of the class and of its two interface parts.
#define STRATEGY_Q_TABLES(X)                                                                                               \
    X(StratQVt, "??_7cChannelStrategyQ@nGZSceneDBAnim@@6B@", 0xe62c48)                                                     \
    X(StratQVtUnknown, "??_7cChannelStrategyQ@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe62c50)                                 \
    X(StratQVtFace, "??_7cChannelStrategyQ@nGZSceneDBAnim@@6BcIChannelStrategy@1@@", 0xe62c60)                             \
    X(StratQVbt, "??_8cChannelStrategyQ@nGZSceneDBAnim@@7B@", 0xe62c80)                                                    \
    X(StratQVbtFace, "??_8cChannelStrategyQ@nGZSceneDBAnim@@7BcIChannelStrategy@1@@", 0xe62c90)                            \
    X(StratQVbtQ, "??_8cChannelStrategyQ@nGZSceneDBAnim@@7BcIChannelStrategyQ@1@@", 0xe62c98)
VTFACES_TABLES(STRATEGY_Q_TABLES);

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned { kDst = 0, kSrc0 = 1, kSrcs = 6, kKeys = 9, kUnk = 10, kFace = 11, kQ = 12 };

alignas(16) uint8_t gBuf[0x60];
constexpr uint32_t kBufTag = 0x0c000000, kFloatTag = 0x0e000000, kIdsTag = 0x0f000000, kObjTag = 0x0d000000,
                   kCacheTag = 0x0b000000, kOutTag = 0x0a000000;
alignas(16) float gFloats[256];
uint32_t gIds[16];
alignas(16) uint8_t gCacheBuf[0x80];
alignas(16) float gOut[8];
constexpr uint32_t kCell = 0x10f5ba0;
constexpr float kDegToRad = 0.017453292f; // the image's 0xdb0998

constexpr uint32_t evFlag = 0xe6, evValues = 0xe3, evValue = 0xe9, evKey = 0xe8;

uint32_t &Global(uint32_t rva) { return *GameAddress<uint32_t>(rva); }

// anfx::Words with a word that is one of our compiler's tables recorded as the image's.
void MappedWords(Blob &blob, const void *at, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(at) + i, 4);
        blob.push_back(VTFACES_MAP(STRATEGY_Q_TABLES, w, w));
    }
}

// The slots test (AnimChannels_StrategyQ_Slots) runs the tests below with our side calling through our compiler's table
// of the face instead of the adapter of the hook row.
bool gOwnTables;
void *OwnSlot(uint32_t tableRva, unsigned slot)
{
    const void *table = nullptr;
    switch (tableRva) {
    case 0xe62c48: table = &VTF_StratQVt; break;
    case 0xe62c50: table = &VTF_StratQVtUnknown; break;
    case 0xe62c60: table = &VTF_StratQVtFace; break;
    }
    return static_cast<void *const *>(table)[slot];
}
// Our side's code: the adapter, or in the slots test the slot of our compiler's table.
void *Ours(void *adapter, uint32_t tableRva, unsigned slot) { return gOwnTables ? OwnSlot(tableRva, slot) : adapter; }
template <typename F> void *Adapter(F f) { return reinterpret_cast<void *>(f); }

void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}

// The singleton's cell (not in the fixture's saved list).
struct CellScope {
    uint32_t saved = Global(kCell);
    ~CellScope() { Global(kCell) = saved; }
};

// ---- the x87 control word: drawn precision (24, 53, 64 bits) and rounding mode, all exceptions masked ----
uint16_t GetCw()
{
    uint16_t cw;
    __asm fnstcw cw
    return cw;
}
void SetCw(uint16_t cw)
{
    __asm fldcw cw
}
constexpr uint16_t kDefaultCw = 0x027f;
// The low 16 bits: the x87 control word; bits 16-17: SSE's rounding mode (MXCSR bits 13-14), drawn too.
uint32_t DrawCw(std::mt19937 &rng)
{
    static const uint32_t kPrecision[] = {0, 2, 3};
    const uint32_t x87 = 0x7f | kPrecision[rng() % 3] << 8 | (rng() % 4) << 10;
    return x87 | (rng() % 4) << 16;
}
// Runs the call under `cw` (and its SSE rounding mode), then logs the control word and MXCSR (without its flags) it
// left, and restores the default and the MXCSR it came with.
template <class Call> void UnderCw(Blob &b, uint32_t cw, Call &&call)
{
    uint16_t after = 0;
    const unsigned csr = _mm_getcsr();
    unsigned csrAfter = 0;
    b.push_back(uint32_t(Ended([&] {
        _mm_setcsr((csr & ~0x6000u) | (cw >> 16 & 3) << 13);
        SetCw(uint16_t(cw));
        call();
        after = GetCw();
        csrAfter = _mm_getcsr();
        SetCw(kDefaultCw);
    })));
    _mm_setcsr(csr);
    b.push_back(after);
    b.push_back(csrAfter & ~0x3fu);
}
size_t PrecisionPath(uint32_t cw) { return (cw >> 8 & 3) == 0 ? 0 : (cw >> 8 & 3) == 2 ? 1 : 2; }

// ---- quaternions and weights worth testing ----
float Uniform(std::mt19937 &rng, float lo, float hi) { return lo + (hi - lo) * float(rng() % 1000001) / 1000000.0f; }
float NextUp(float f, int ulps) { return std::bit_cast<float>(std::bit_cast<uint32_t>(f) + uint32_t(ulps)); }
void Unit(std::mt19937 &rng, float *q)
{
    float sum = 0.0f;
    for (int i = 0; i < 4; ++i) q[i] = Uniform(rng, -1.0f, 1.0f), sum += q[i] * q[i];
    const float inv = sum > 0.0f ? 1.0f / std::sqrt(sum) : 1.0f;
    for (int i = 0; i < 4; ++i) q[i] *= inv;
}
// A quaternion of some class; `other` (the one it meets in a slerp or product) for opposite, nearly equal and
// orthogonal (dot exactly 0, or one ulp either side) ones.
void SomeQuat(std::mt19937 &rng, float *q, const float *other)
{
    switch (rng() % 12) {
    case 0: for (int i = 0; i < 4; ++i) q[i] = 0.0f; break;
    case 1: for (int i = 0; i < 4; ++i) q[i] = -other[i]; break;
    case 2: for (int i = 0; i < 4; ++i) q[i] = NextUp(other[i], int(rng() % 5) - 2); break;
    case 3: for (int i = 0; i < 4; ++i) q[i] = other[i]; break;
    case 4: // orthogonal to other: (-b, a, -d, c); a component one ulp off now and then
        q[0] = -other[1], q[1] = other[0], q[2] = -other[3], q[3] = other[2];
        if (rng() % 2) q[rng() % 4] = NextUp(q[rng() % 4], rng() % 2 ? 1 : -1);
        break;
    case 5: for (int i = 0; i < 4; ++i) q[i] = Uniform(rng, -3.0f, 3.0f); break; // unnormalised
    case 6: for (int i = 0; i < 4; ++i) q[i] = SomeFloat(rng); break;
    case 7: // w at or next to +-1
        Unit(rng, q);
        q[3] = (rng() % 2 ? 1.0f : -1.0f);
        if (rng() % 2) q[3] = NextUp(q[3], -1);
        if (rng() % 2) q[0] = q[1] = q[2] = 0.0f;
        break;
    case 8: for (int i = 0; i < 4; ++i) q[i] = std::bit_cast<float>((rng() % 2 ? 0x80000000u : 0) | (1 + rng() % 0x7fffff)); break;
    default: Unit(rng, q); break;
    }
}
float SomeWeight(std::mt19937 &rng)
{
    switch (rng() % 10) {
    case 0: return 0.0f;
    case 1: return 1.0f;
    case 2: return -Uniform(rng, 0.0f, 2.0f);
    case 3: return Uniform(rng, 1.0f, 4.0f);
    case 4: return SomeFloat(rng);
    case 5: return float(int(rng() % 9) - 4) / 4.0f;
    default: return Uniform(rng, 0.0f, 1.0f);
    }
}
// A NaN with a payload naming where it was planted (signalling or quiet, either sign).
float Nan(std::mt19937 &rng, uint32_t mark)
{
    return std::bit_cast<float>((rng() % 2 ? 0x80000000u : 0) | 0x7f800000u | (rng() % 2 ? 0x00400000u : 0) |
                                (mark & 0xffff) << 4 | 1);
}

// ---- the channel data fakes ----
struct Shape {
    uint32_t write[kSrcs + 1], read[kSrcs + 1]; // float offsets of the values each fake hands out
    uint32_t flag[kSrcs + 1];
};
Shape MakeShape(std::mt19937 &rng)
{
    Shape s{};
    for (unsigned k = 0; k <= kSrcs; ++k) {
        s.write[k] = 8 + 32 * k + rng() % 4;
        s.read[k] = 8 + 32 * k + 16 + rng() % 4;
        s.flag[k] = rng() & 0xffffff00u | (rng() % 2 ? 1 + rng() % 0xff : 0);
    }
    return s;
}
// SetFlag (the image's 0x9e0f19) stores its argument's low byte: that is what is logged (the pushed dword's high bytes
// are whatever the register held).
uint32_t SetFlagByte(svcfx::Obj *, uint32_t *a)
{
    Ev(evFlag), Ev(a[0] & 0xff);
    return 0;
}
// SetValues: the pointer is logged by the Set ('p'); the four floats behind it here (a body's local: the result).
uint32_t LogValues(svcfx::Obj *, uint32_t *a)
{
    Ev(evValues);
    Words(svcfx::gEv, reinterpret_cast<const void *>(uintptr_t(a[0])), 16);
    return 0;
}
// Value (slot 6): the float at value[7][index], returned in st0.
float __fastcall ValueFake(svcfx::Obj *self, void *, uint32_t index)
{
    Ev(evValue), Ev(self->id), Ev(index);
    return reinterpret_cast<const float *>(uintptr_t(self->value[7]))[index & 3];
}
void Setup(std::mt19937 &fill, const Shape &s)
{
    StartSide();
    svcfx::AddRange(gFloats, sizeof(gFloats), kFloatTag);
    svcfx::AddRange(gIds, sizeof(gIds), kIdsTag);
    for (float &f : gFloats) f = SomeFloat(fill);
    for (uint32_t &id : gIds) id = fill();
    for (unsigned k = 0; k <= kSrcs; ++k) {
        svcfx::Obj &d = F(kDst + k);
        d.Set(1, "", 0u, &Answer<1>);
        d.Set(7, "", 0u, &Answer<7>);
        d.Set(8, "", 0u, &Answer<8>);
        d.Set(4, "x", 0u, &SetFlagByte);
        d.Set(3, "p", 0u, &LogValues);
        d.table[6] = reinterpret_cast<void *>(&ValueFake);
        d.value[0] = s.flag[k];
        d.value[1] = P(gFloats + s.write[k]);
        d.value[7] = P(gFloats + s.read[k]);
    }
}
// Plants a quaternion at each fake's read slice (each meeting the previous one's), after Setup's random fill.
void PlantQuats(std::mt19937 &rng, const Shape &s)
{
    float prev[4];
    Unit(rng, prev);
    for (unsigned k = 0; k <= kSrcs; ++k) {
        float *const q = gFloats + s.read[k];
        SomeQuat(rng, q, prev);
        for (int i = 0; i < 4; ++i) prev[i] = q[i];
    }
}
void Outcome(Blob &b)
{
    Words(b, gFloats, sizeof(gFloats));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

// Our compiler's slot is a vtordisp thunk that reads the word before the face (the image's hooked bodies take the face
// as it is): in the slots test it is 0 (as the object's constructor writes it) on both sides.
void *Face()
{
    if (gOwnTables) Put(gBuf + 0x18, 0u);
    return gBuf + 0x1c;
}
void SetMode(uint8_t mode) { gBuf[0xc] = mode; }

// ---- Blend (slot 0): weighted half-angle rotations multiplied in source order ----
void TestBlend(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *, uint32_t, void *const *, const float *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9df3b0), reinterpret_cast<Fn>(Ours(Adapter(&cChannelStrategyQAdapters::Blend), 0xe62c60, 0))};
    Scope scope;
    static const char *const names[] = {"one source", "several", "no source (source 0 taken)", "flag set",
                                        "flag clear", "w inside (-1, 1)", "w outside (half 0)", "NaN pairs",
                                        "x87 24", "x87 53", "x87 64"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const Shape s = MakeShape(rng);
        const unsigned pick = rng() % 8;
        const uint32_t count = pick == 0 ? 1 : pick == 1 ? 0 : 2 + rng() % 5;
        unsigned who[8];
        void *sources[8];
        for (unsigned i = 0; i < 8; ++i) who[i] = rng() % 6 == 0 ? kDst : kSrc0 + rng() % kSrcs, sources[i] = &F(who[i]);
        float weights[8];
        for (float &w : weights) w = SomeWeight(rng);
        // NaNs with distinct payloads in a weight and in the values it scales: the product's survivor shows the order.
        const bool nanPairs = rng() % 4 == 0;
        std::vector<std::pair<uint32_t, float>> nans;
        if (nanPairs) {
            for (uint32_t k = 0; k < 8; ++k)
                if (rng() % 2) weights[k] = Nan(rng, 0x100 + k);
            for (uint32_t k = 0; k <= kSrcs; ++k)
                for (uint32_t i = 0; i < 4; ++i)
                    if (rng() % 3 == 0) nans.push_back({s.read[k] + i, Nan(rng, 0x200 + k * 4 + i)});
        }
        const uint32_t cw = DrawCw(rng);
        bool flagged = false;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 3);
            Setup(fill, s);
            PlantQuats(fill, s);
            for (const auto &[index, value] : nans) gFloats[index] = value;
            Blob &b = outcome[side];
            UnderCw(b, cw, [&] { fns[side](Face(), &F(kDst), count, sources, weights); });
            Outcome(b);
            EndSide(b);
            const uint32_t *const ev = svcfx::gEv.data();
            for (size_t i = 0; i + 1 < svcfx::gEv.size(); ++i)
                if (ev[i] == evFlag) flagged = ev[i + 1] != 0;
            if (!side) {
                for (uint32_t k = 0; k < (count ? count : 1); ++k) {
                    const float w = gFloats[s.read[who[k] - kDst] + 3];
                    paths.Hit(w > -1.0f && 1.0f > w ? 5 : 6);
                }
            }
        }
        paths.Hit(count == 1 ? 0 : count == 0 ? 2 : 1);
        paths.Hit(flagged ? 3 : 4);
        if (nanPairs) paths.Hit(7);
        paths.Hit(8 + PrecisionPath(cw));
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "blend", seed)) return;
    }
    paths.Check(ctx, "blend");
}

// ---- BlendNormalized (slot 1): each next source slerped in at weight / running sum ----
void TestBlendNormalized(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *, uint32_t, void *const *, const float *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e0600), reinterpret_cast<Fn>(Ours(Adapter(&cChannelStrategyQAdapters::BlendNormalized), 0xe62c60, 1))};
    Scope scope;
    static const char *const names[] = {"one source", "several", "no source", "flag set", "flag clear", "zero sum",
                                        "NaN pairs", "x87 24", "x87 53", "x87 64"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const Shape s = MakeShape(rng);
        const unsigned pick = rng() % 8;
        const uint32_t count = pick == 0 ? 1 : pick == 1 ? 0 : 2 + rng() % 5;
        void *sources[8];
        for (void *&p : sources) p = &F(rng() % 6 == 0 ? kDst : kSrc0 + rng() % kSrcs);
        float weights[8];
        for (float &w : weights) w = SomeWeight(rng);
        const bool zeroSum = count >= 2 && rng() % 5 == 0;
        if (zeroSum) weights[1] = -weights[0], weights[0] = weights[0] == 0.0f ? 0.5f : weights[0], weights[1] = -weights[0];
        const uint32_t normalize = rng() & 0xffffff00u | rng() % 2;
        const bool nanPairs = rng() % 4 == 0;
        std::vector<std::pair<uint32_t, float>> nans;
        if (nanPairs) {
            for (uint32_t k = 0; k < 8; ++k)
                if (rng() % 2) weights[k] = Nan(rng, 0x100 + k);
            for (uint32_t k = 0; k <= kSrcs; ++k)
                for (uint32_t i = 0; i < 4; ++i)
                    if (rng() % 3 == 0) nans.push_back({s.read[k] + i, Nan(rng, 0x200 + k * 4 + i)});
        }
        const uint32_t cw = DrawCw(rng);
        bool flagged = false;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 5);
            Setup(fill, s);
            PlantQuats(fill, s);
            for (const auto &[index, value] : nans) gFloats[index] = value;
            Blob &b = outcome[side];
            UnderCw(b, cw, [&] { fns[side](Face(), &F(kDst), count, sources, weights, normalize); });
            Outcome(b);
            EndSide(b);
            const uint32_t *const ev = svcfx::gEv.data();
            for (size_t i = 0; i + 1 < svcfx::gEv.size(); ++i)
                if (ev[i] == evFlag) flagged = ev[i + 1] != 0;
        }
        paths.Hit(count == 1 ? 0 : count == 0 ? 2 : 1);
        if (count != 1) paths.Hit(flagged ? 3 : 4);
        if (zeroSum) paths.Hit(5);
        if (nanPairs && count >= 2) paths.Hit(6);
        paths.Hit(7 + PrecisionPath(cw));
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "blend normalized", seed)) return;
    }
    paths.Check(ctx, "blend normalized");
}

// ---- Blend2 (slot 2): slerp from a to b at b's weight ----
void TestBlend2(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *, void *, float, void *, float, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e0750), reinterpret_cast<Fn>(Ours(Adapter(&cChannelStrategyQAdapters::Blend2), 0xe62c60, 2))};
    Scope scope;
    static const char *const names[] = {"normalize", "plain", "zero sum", "NaN sum", "flag set", "flag clear",
                                        "NaN pairs", "x87 24", "x87 53", "x87 64"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed);
        const Shape s = MakeShape(rng);
        const unsigned a = rng() % 6 == 0 ? kDst : kSrc0 + rng() % kSrcs;
        const unsigned bFake = rng() % 6 == 0 ? kDst : kSrc0 + rng() % kSrcs;
        float wa = SomeWeight(rng), wb = SomeWeight(rng);
        const bool zeroSum = rng() % 6 == 0;
        if (zeroSum) wb = -wa;
        const uint32_t normalize = rng() & 0xffffff00u | rng() % 2;
        const bool nanPairs = rng() % 4 == 0;
        std::vector<std::pair<uint32_t, float>> nans;
        if (nanPairs) {
            if (rng() % 2) wa = Nan(rng, 0xa);
            if (rng() % 2) wb = Nan(rng, 0xb);
            for (uint32_t i = 0; i < 4; ++i) {
                if (rng() % 2) nans.push_back({s.read[a] + i, Nan(rng, 0x10 + i)});
                if (rng() % 2) nans.push_back({s.read[bFake] + i, Nan(rng, 0x20 + i)});
            }
        }
        const uint32_t cw = DrawCw(rng);
        bool flagged = false;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 7);
            Setup(fill, s);
            PlantQuats(fill, s);
            for (const auto &[index, value] : nans) gFloats[index] = value;
            Blob &b = outcome[side];
            UnderCw(b, cw, [&] { fns[side](Face(), &F(kDst), &F(a), wa, &F(bFake), wb, normalize); });
            Outcome(b);
            EndSide(b);
            const uint32_t *const ev = svcfx::gEv.data();
            for (size_t i = 0; i + 1 < svcfx::gEv.size(); ++i)
                if (ev[i] == evFlag) flagged = ev[i + 1] != 0;
        }
        paths.Hit(normalize & 0xff ? 0 : 1);
        if (normalize & 0xff) {
            const float sum = wa + wb;
            if (sum == 0.0f) paths.Hit(2);
            if (sum != sum) paths.Hit(3);
        }
        paths.Hit(flagged ? 4 : 5);
        if (nanPairs) paths.Hit(6);
        paths.Hit(7 + PrecisionPath(cw));
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "blend2", seed)) return;
    }
    paths.Check(ctx, "blend2");
}

// ---- Negate (slot 3), Clear (slot 4): written in place through slot 1's pointer; src's values may overlap dst's ----
void TestNegateClear(difftest::Context &ctx, bool clear)
{
    using NegateFn = void(__thiscall *)(void *, void *, void *);
    using ClearFn = void(__thiscall *)(void *, void *);
    void *const code[2] = {ctx.Original<void *>(clear ? 0x9e0a50 : 0x9e0950),
                           clear ? Ours(Adapter(&cChannelStrategyQAdapters::Clear), 0xe62c60, 4) : Ours(Adapter(&cChannelStrategyQAdapters::Negate), 0xe62c60, 3)};
    Scope scope;
    static const char *const names[] = {"apart", "overlap before", "overlap after", "same", "flag set", "flag clear"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        Shape s = MakeShape(rng);
        const unsigned src = kSrc0 + rng() % kSrcs;
        // The edges: src's values start 1 to 4 floats before or after dst's (4 just apart), or at them.
        const int shift = rng() % 3 ? int(rng() % 9) - 4 : 32;
        if (shift != 32) s.read[src] = uint32_t(int(s.write[0]) + shift);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 9);
            Setup(fill, s);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (clear) reinterpret_cast<ClearFn>(code[side])(Face(), &F(kDst));
                else reinterpret_cast<NegateFn>(code[side])(Face(), &F(kDst), &F(src));
            })));
            Outcome(b);
            EndSide(b);
        }
        const int at = shift == 32 ? 99 : shift;
        paths.Hit(at == 0 ? 3 : at > -4 && at < 0 ? 1 : at > 0 && at < 4 ? 2 : 0);
        if (clear) paths.Hit(4), paths.Hit(5);
        else paths.Hit(s.flag[src] & 0xff ? 4 : 5);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], clear ? "clear" : "negate", seed)) return;
    }
    paths.Check(ctx, clear ? "clear" : "negate");
}

// ---- the key slots: the keys proxy's angles (degrees) ----
float gSingle[3], gPairA[3], gPairB[3];
// Slot 56 (time, ids, index, out): writes the angle, logs it.
uint32_t SingleKey(svcfx::Obj *, uint32_t *a)
{
    const float v = gSingle[a[2] % 3];
    Put(reinterpret_cast<void *>(uintptr_t(a[3])), Bits(v));
    Ev(evKey), Ev(Bits(v));
    return 0x5eed;
}
// Slot 54 (k0, k1, kt, ids, index, outA, outB).
uint32_t PairKey(svcfx::Obj *, uint32_t *a)
{
    const float va = gPairA[a[4] % 3], vb = gPairB[a[4] % 3];
    Put(reinterpret_cast<void *>(uintptr_t(a[5])), Bits(va));
    Put(reinterpret_cast<void *>(uintptr_t(a[6])), Bits(vb));
    Ev(evKey), Ev(Bits(va)), Ev(Bits(vb));
    return 0x5eed;
}
// An angle in degrees: ordinary, right angles, any float class; never a half angle in radians of 2^63 or more (the
// x87's fsincos leaves it unreduced and the stack one short: both sides would leave the harness's x87 stack broken).
float SomeDegrees(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return float(int(rng() % 9) - 4) * 90.0f;
    case 1: {
        const float f = SomeFloat(rng);
        return std::fabs(f) < 1e20f || f != f || std::isinf(f) ? f : Uniform(rng, -1e6f, 1e6f);
    }
    case 2: return Uniform(rng, -1e7f, 1e7f);
    case 3: if (rng() % 3 == 0) return Nan(rng, 0x300 + rng() % 64); // signalling or quiet, either sign
        [[fallthrough]];
    default: return Uniform(rng, -720.0f, 720.0f);
    }
}
float SomeTime(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return SomeFloat(rng);
    case 1: return float(int(rng() % 4001) - 1000);            // whole ms
    case 2: return float(int(rng() % 600) - 100) * 100.0f / 3.0f; // on (or next to) a frame
    case 3: return Uniform(rng, -3e9f, 3e9f);                   // out of int range now and then
    case 4: return Uniform(rng, 1e5f, 3e7f);                    // where the float rounding of the key times shows
    default: return Uniform(rng, -2000.0f, 20000.0f);
    }
}
// The fraction the pair path slerps at (the test's own, for path counting only).
float Fraction(float time)
{
    const auto trunc = [](float x) { return _mm_cvtt_ss2si(_mm_set_ss(x)); };
    const int32_t n = trunc(time * 30.0f / 1000.0f);
    const int32_t i0 = 0.0f > time ? int32_t(uint32_t(n) - 1) : n;
    const int32_t k0 = trunc(float(i0) * 33.333332f + 0.16666667f);
    const int32_t k1 = trunc(float(int32_t(uint32_t(i0) + 1)) * 33.333332f + 0.16666667f);
    return (float(trunc(time)) - float(k0)) / (float(k1) - float(k0));
}
size_t FractionPath(float t) { return t != t ? 3 : 0.0f > t ? 0 : 1.0f < t ? 1 : 2; }
// A time whose fraction takes a drawn path (fractions outside [0, 1] come only from the float rounding of large times,
// so they are searched for); the last draw when none is found.
float TimeOnSomePath(std::mt19937 &rng)
{
    const size_t wanted = rng() % 4;
    float time = SomeTime(rng);
    for (int tries = 0; tries < 400 && FractionPath(Fraction(time)) != wanted; ++tries) time = SomeTime(rng);
    return time;
}
void SetupKeys(uint32_t flag)
{
    F(kKeys).Set(56, "dpdp", 0u, &SingleKey);
    F(kKeys).Set(54, "dddpdpp", 0u, &PairKey);
    F(kKeys).Set(27, "", 0u, &Answer<27>);
    F(kKeys).value[3] = flag;
}

// ---- slot 6: the keys' rotation into dst, the flag from keys slot 27 ----
void TestApplyKeys(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, float, const uint32_t *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9df670), reinterpret_cast<Fn>(Ours(Adapter(&cChannelStrategyQAdapters::ApplyKeys), 0xe62c60, 6))};
    Scope scope;
    static const char *const names[] = {"fraction below 0", "fraction above 1", "fraction inside", "fraction NaN",
                                        "single key", "flag set", "flag clear", "negative time", "x87 24", "x87 53",
                                        "x87 64"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const Shape s = MakeShape(rng);
        const uint8_t mode = rng() % 3 == 0 ? uint8_t(1 + rng() % 0xff) : 0;
        const float time = mode ? SomeTime(rng) : TimeOnSomePath(rng);
        float single[3], a[3], bk[3];
        for (int i = 0; i < 3; ++i) single[i] = SomeDegrees(rng), a[i] = SomeDegrees(rng), bk[i] = SomeDegrees(rng);
        if (rng() % 4 == 0) for (int i = 0; i < 3; ++i) bk[i] = a[i] + float(int(rng() % 3) - 1); // nearly equal keys
        const uint32_t keyFlag = rng() & 0xffffff00u | (rng() % 2 ? 1 + rng() % 0xff : 0);
        const uint32_t cw = DrawCw(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 11);
            Setup(fill, s);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            SetMode(mode);
            SetupKeys(keyFlag);
            for (int i = 0; i < 3; ++i) gSingle[i] = single[i], gPairA[i] = a[i], gPairB[i] = bk[i];
            uint32_t result = 0;
            Blob &b = outcome[side];
            UnderCw(b, cw, [&] { result = fns[side](Face(), time, gIds + 2, &F(kDst), &F(kKeys)); });
            b.push_back(result & 0xff);
            Outcome(b);
            EndSide(b);
        }
        if (mode) paths.Hit(4);
        else paths.Hit(FractionPath(Fraction(time)));
        paths.Hit(keyFlag & 0xff ? 5 : 6);
        if (0.0f > time) paths.Hit(7);
        paths.Hit(8 + PrecisionPath(cw));
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "apply keys", seed)) return;
    }
    paths.Check(ctx, "apply keys");
}

// ---- slot 5: the same through a cache of the angles, their half angles' sines and cosines, and the quaternions ----
// Which of a key's angles the cache already holds: none, all, only z, only x, only y, x and y (the rest changed).
enum CacheState : unsigned { kNoneHeld, kAllHeld, kZHeld, kXHeld, kYHeld, kXYHeld, kStates };
bool Held(unsigned state, int axis)
{
    switch (state) {
    case kAllHeld: return true;
    case kZHeld: return axis == 2;
    case kXHeld: return axis == 0;
    case kYHeld: return axis == 1;
    case kXYHeld: return axis != 2;
    default: return false;
    }
}
void PlantCache(std::mt19937 &rng, float *euler, const float *degrees, unsigned state)
{
    for (int i = 0; i < 3; ++i) {
        if (Held(state, i)) euler[i] = degrees[i] * kDegToRad;
        else if (rng() % 3 == 0) euler[i] = NextUp(degrees[i] * kDegToRad, rng() % 2 ? 1 : -1);
    }
}
void TestApplyKeysCached(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, float, const uint32_t *, void *, float *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9dfda0), reinterpret_cast<Fn>(Ours(Adapter(&cChannelStrategyQAdapters::ApplyKeysCached), 0xe62c60, 5))};
    Scope scope;
    static const char *const names[] = {"fraction below 0", "fraction above 1", "fraction inside", "fraction NaN",
                                        "single key", "none held", "all held (no recompose)", "z held", "x held",
                                        "y held", "x and y held", "out in the cache", "x87 24", "x87 53", "x87 64"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const uint8_t mode = rng() % 3 == 0 ? uint8_t(1 + rng() % 0xff) : 0;
        const float time = mode ? SomeTime(rng) : TimeOnSomePath(rng);
        float single[3], a[3], bk[3];
        for (int i = 0; i < 3; ++i) single[i] = SomeDegrees(rng), a[i] = SomeDegrees(rng), bk[i] = SomeDegrees(rng);
        const unsigned stateA = rng() % kStates, stateB = rng() % kStates;
        const bool outInCache = mode && rng() % 5 == 0;
        const uint32_t outAt = rng() % 0x10; // floats into gCacheBuf (the cache starts at +8)
        const uint32_t cw = DrawCw(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 13);
            StartSide();
            svcfx::AddRange(gIds, sizeof(gIds), kIdsTag);
            svcfx::AddRange(gCacheBuf, sizeof(gCacheBuf), kCacheTag);
            svcfx::AddRange(gOut, sizeof(gOut), kOutTag);
            for (uint32_t &id : gIds) id = fill();
            for (size_t i = 0; i < sizeof(gCacheBuf); i += 4) Put(gCacheBuf + i, Bits(SomeFloat(fill)));
            for (float &f : gOut) f = SomeFloat(fill);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            SetMode(mode);
            SetupKeys(0);
            QKeyCache *const cache = reinterpret_cast<QKeyCache *>(gCacheBuf + 8);
            PlantCache(fill, cache->euler, mode ? single : a, stateA);
            PlantCache(fill, cache->eulerB, bk, stateB);
            for (int i = 0; i < 3; ++i) gSingle[i] = single[i], gPairA[i] = a[i], gPairB[i] = bk[i];
            float *const out = outInCache ? reinterpret_cast<float *>(gCacheBuf) + outAt : gOut + 2;
            uint32_t result = 0;
            Blob &b = outcome[side];
            UnderCw(b, cw, [&] { result = fns[side](Face(), time, gIds + 3, cache, out, &F(kKeys)); });
            b.push_back(result & 0xff);
            Words(b, gCacheBuf, sizeof(gCacheBuf));
            Words(b, gOut, sizeof(gOut));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (mode) paths.Hit(4);
        else paths.Hit(FractionPath(Fraction(time)));
        paths.Hit(5 + stateA);
        if (!mode) paths.Hit(5 + stateB);
        if (outInCache) paths.Hit(11);
        paths.Hit(12 + PrecisionPath(cw));
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "apply keys cached", seed)) return;
    }
    paths.Check(ctx, "apply keys cached");
}

// ---- the object: constructors on gBuf; most-derived with the image's vbtables, as a base with a test vbtable ----
int32_t gVbt[4];
void TestLayout(std::mt19937 &rng)
{
    gVbt[0] = -4;
    for (int w = 1; w < 4; ++w) {
        bool again;
        do {
            gVbt[w] = int32_t((5 + rng() % 6) * 8);
            again = false;
            for (int v = 1; v < w; ++v) again |= gVbt[v] == gVbt[w];
        } while (again);
    }
}

void TestConstruct(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9df280), reinterpret_cast<Fn>(const_cast<uint8_t *>(&AN_cChannelStrategyQ_Constructor))};
    Scope scope;
    static const char *const names[] = {"most-derived", "base"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flag = rng() % 2 ? 1 + rng() % 0x7fffffff : 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1);
            StartSide();
            FillBuffer(fill, gBuf, sizeof(gBuf));
            TestLayout(fill);
            if (!flag) PutP(gBuf + 4, gVbt);
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf, flag); })));
            b.push_back(P(result) - P(gBuf));
            MappedWords(b, gBuf, sizeof(gBuf));
            EndSide(b);
        }
        paths.Hit(flag ? 0 : 1);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
}

// Destruct on gBuf; the deleting destructor on a malloc'd block (recorded by the delete recorder, so freed by it).
void TestDestruct(difftest::Context &ctx, bool deleting)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    void *const ours = deleting ? Ours(Adapter(&cChannelStrategyQAdapters::DeletingDestructor), 0xe62c48, 0)
                                 : Adapter(&cChannelStrategyQAdapters::Destruct);
    const Fn fns[2] = {ctx.Original<Fn>(deleting ? 0x9df380 : 0x9df330), reinterpret_cast<Fn>(ours)};
    Scope scope;
    CellScope cell;
    static const char *const names[] = {"deleted", "kept"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t flags = deleting ? rng() % 3 ? rng() % 4 : rng() : 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            uint8_t *const obj = deleting ? static_cast<uint8_t *>(std::malloc(sizeof(gBuf))) : gBuf;
            if (deleting) svcfx::AddRange(obj, sizeof(gBuf), kObjTag);
            FillBuffer(fill, obj, sizeof(gBuf));
            TestLayout(fill);
            PutP(obj + 4, gVbt);
            Global(kCell) = fill();
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (deleting) result = fns[side](obj, flags);
                else reinterpret_cast<void(__thiscall *)(void *)>(fns[side])(obj);
            })));
            b.push_back(P(result) - P(obj));
            MappedWords(b, obj, sizeof(gBuf));
            b.push_back(Global(kCell));
            const bool freed = deleting && gDeletes->Deleted(obj);
            EndSide(b);
            if (deleting && !freed) anfx::FreeBlock(obj);
        }
        paths.Hit(deleting && flags & 1 ? 0 : 1);
        if (!deleting) paths.Hit(0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], deleting ? "deleting" : "destruct", seed)) return;
    }
    paths.Check(ctx, deleting ? "deleting" : "destruct");
}

// Instance / InstanceUnknown: the cell set, or made (operator new; bad_alloc).
void TestInstance(difftest::Context &ctx, bool unknown)
{
    using Fn = void *(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(unknown ? 0x9e0580 : 0x9e05b0),
                       unknown ? &cChannelStrategyQ::InstanceUnknown : &cChannelStrategyQ::Instance};
    Scope scope;
    CellScope cell;
    static const char *const names[] = {"made", "set", "bad_alloc"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const unsigned pick = rng() % 5;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 1);
            StartSide();
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            TestLayout(fill);
            PutP(gBuf + 4, gVbt);
            Global(kCell) = pick == 0 ? P(gBuf) : 0;
            gFailAt = pick == 1 ? 1 : 0;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](); })));
            b.push_back(Norm(P(result)));
            b.push_back(Norm(Global(kCell)));
            // The made block: +0xd..+0xf (after the mode byte) are padding neither side writes (the constructor test on
            // seeded gBuf shows that): they hold malloc's leftovers, so only the byte is compared.
            for (unsigned i = 0; i < gBlockCount; ++i) {
                uint8_t *const block = static_cast<uint8_t *>(gBlocks[i]);
                block[0xd] = block[0xe] = block[0xf] = 0;
                MappedWords(b, gBlocks[i], cChannelStrategyQ::kSize);
            }
            MappedWords(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
            Global(kCell) = 0;
        }
        paths.Hit(pick == 0 ? 1 : pick == 1 ? 2 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "instance", seed)) return;
    }
    paths.Check(ctx, "instance", 30);
}

void TestClassId(difftest::Context &ctx)
{
    using Fn = uint32_t(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0x9e05a0), &cChannelStrategyQ::ClassId};
    for (int i = 0; i < 40; ++i) {
        ++ctx.cases;
        if (fns[0]() != fns[1]()) return ctx.Fail("class id %08x ours %08x", fns[0](), fns[1]());
    }
}

// ---- QueryInterface: the face at gBuf + 0x14, its vbptr (+4) the test vbtable with word 1 at the unknown fake, 2 at
// the strategy face fake, 3 at the Q face fake ----
void FakeLayout()
{
    gVbt[0] = -4;
    gVbt[1] = int32_t(P(&F(kUnk)) - P(gBuf + 4));
    gVbt[2] = int32_t(P(&F(kFace)) - P(gBuf + 4));
    gVbt[3] = int32_t(P(&F(kQ)) - P(gBuf + 4));
    PutP(gBuf + 4, gVbt);
}
void TestQueryInterface(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(0x9e09d0),
                       reinterpret_cast<Fn>(Ours(Adapter(&cChannelStrategyQAdapters::QueryInterface), 0xe62c50, 0))};
    Scope scope;
    static const char *const names[] = {"no out", "unknown", "strategy", "q", "other"};
    Paths<std::size(names)> paths{names};
    constexpr uint32_t kIids[] = {1, 0xdb0170e7, 0xdb115e90};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        const bool noOut = rng() % 8 == 0;
        const unsigned pick = rng() % 4;
        const uint32_t riid = pick < 3 ? kIids[pick] : rng() % 2 ? rng() : kIids[rng() % 3] ^ 1u << rng() % 32;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 11);
            StartSide();
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            FakeLayout();
            // The word before the face (the vtordisp our compiler's slot reads): 0 in the slots test, on both sides.
            if (gOwnTables) Put(gBuf + 0x10, 0u);
            static void *out;
            out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x14, riid, noOut ? nullptr : &out); })));
            b.push_back(result & 0xff);
            b.push_back(svcfx::NormOut(P(out)));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (unsigned f : {kUnk, kFace, kQ}) b.push_back(uint32_t(F(f).refs));
            EndSide(b);
        }
        paths.Hit(noOut ? 0 : 1 + pick);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface", 30);
}

// ---- AddRef (slot 1) and Release (slot 2) through the unknown face's table, the image's slot against our compiler's:
// the image folds the bodies with other classes' and has no row for them, so only the slots test runs this. The object
// is gBuf (the face at +0x14, the count at +8, the vtordisp word at +0x10 0 on both sides). Release's counts never reach
// 0, where it would delete the object through its primary table: that path is the deleting destructor's test. ----
void TestCount(difftest::Context &ctx, unsigned slot)
{
    using Fn = uint32_t(__thiscall *)(void *);
    const Fn fns[2] = {reinterpret_cast<Fn>(ctx.Original<void *const *>(0xe62c50)[slot]),
                       reinterpret_cast<Fn>(OwnSlot(0xe62c50, slot))};
    Scope scope;
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed);
        uint32_t count = rng() % 4 == 0 ? 0xffffffffu : rng() % 2 ? rng() % 6 : rng();
        if (slot == 2 && count == 1) count = 2;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            Put(gBuf + 0x10, 0u);
            Put(gBuf + 8, count);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + 0x14); })));
            b.push_back(result);
            Words(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], slot == 1 ? "add ref" : "release", seed)) return;
    }
}

} // namespace

DIFF_TEST(AnimChannels_StrategyQ_Construct, 0x9df280) { TestConstruct(ctx); }
DIFF_TEST(AnimChannels_StrategyQ_Destruct, 0x9df330) { TestDestruct(ctx, false); }
DIFF_TEST(AnimChannels_StrategyQ_DeletingDestructor, 0x9df380) { TestDestruct(ctx, true); }
DIFF_TEST(AnimChannels_StrategyQ_Instance, 0x9e05b0) { TestInstance(ctx, false); }
DIFF_TEST(AnimChannels_StrategyQ_InstanceUnknown, 0x9e0580) { TestInstance(ctx, true); }
DIFF_TEST(AnimChannels_StrategyQ_ClassId, 0x9e05a0) { TestClassId(ctx); }
DIFF_TEST(AnimChannels_StrategyQ_QueryInterface, 0x9e09d0) { TestQueryInterface(ctx); }
DIFF_TEST(AnimChannels_StrategyQ_Negate, 0x9e0950) { TestNegateClear(ctx, false); }
DIFF_TEST(AnimChannels_StrategyQ_Clear, 0x9e0a50) { TestNegateClear(ctx, true); }
DIFF_TEST(AnimChannels_StrategyQ_BlendNormalized, 0x9e0600) { TestBlendNormalized(ctx); }
DIFF_TEST(AnimChannels_StrategyQ_Blend2, 0x9e0750) { TestBlend2(ctx); }
DIFF_TEST(AnimChannels_StrategyQ_Blend, 0x9df3b0) { TestBlend(ctx); }
DIFF_TEST(AnimChannels_StrategyQ_ApplyKeysCached, 0x9dfda0) { TestApplyKeysCached(ctx); }
DIFF_TEST(AnimChannels_StrategyQ_ApplyKeys, 0x9df670) { TestApplyKeys(ctx); }

// Our side through our compiler's own tables: the strategy face's seven slots but slot 7 (cChannelStrategy's Evaluate body,
// tested there), the unknown face's QueryInterface and the deleting destructor (primary slot 0), and AddRef and Release
// against the image's own table slots (bodies the image folds with other classes' and has no row for).
DIFF_TEST(AnimChannels_StrategyQ_Slots, 0x9df280)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_AnimChannels_StrategyQ_Blend(ctx);
    DiffTest_AnimChannels_StrategyQ_BlendNormalized(ctx);
    DiffTest_AnimChannels_StrategyQ_Blend2(ctx);
    DiffTest_AnimChannels_StrategyQ_Negate(ctx);
    DiffTest_AnimChannels_StrategyQ_Clear(ctx);
    DiffTest_AnimChannels_StrategyQ_ApplyKeysCached(ctx);
    DiffTest_AnimChannels_StrategyQ_ApplyKeys(ctx);
    DiffTest_AnimChannels_StrategyQ_QueryInterface(ctx);
    DiffTest_AnimChannels_StrategyQ_DeletingDestructor(ctx);
    TestCount(ctx, 1);
    TestCount(ctx, 2);
}
