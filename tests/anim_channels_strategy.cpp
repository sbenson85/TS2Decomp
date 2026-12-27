// Differential tests for cChannelStrategy and cChannelStrategyXYZ (src/sg/cChannelStrategy.{h,cpp}, lane 261117o, row
// AN-2b). Fixture: tests/anim_channels_fixture.h (operator new and the deletes recorded, the singletons' cells saved and
// restored).
//
// The strategy face's bodies never read `this`. Their cIChannelData arguments are fakes (kDst, kSrc0..): slot 1 answers
// value[1] (the values to write), 7 value[7] (the values to read), 5 value[5] (the channel type, a fake whose slot 1, the
// Count, answers value[1] and slot 3 value[3]), 8 value[0] (the flag, high bits garbage), and slots 4 (SetFlag) and 3
// (SetValues) are logged. The value buffers are slices of gFloats (random floats of every class: zeros, denormals,
// infinities, NaNs), and may overlap. The objects' constructors and destructors run on gBuf with a test vbtable (faces
// at random slots), or, for the deleting destructors, on a malloc'd block.
//
// Since lane 261122s the classes are real C++ classes: our side calls the hook rows' adapters (the face as `this`) and
// our compiler's constructors, and the tests record a word that is one of our compiler's tables as the image's table of
// the same face (STRATEGY_TABLES). AnimChannels_Strategy_Slots runs the tests again with our side calling through our
// compiler's own tables.
#include "anim_channels_fixture.h"
#include "sg/cChannelStrategy.h"
#include "vtable_faces.h"

#include <bit>
#include <cstring>
#include <utility>
#include <vector>

// Our compiler's tables (tests/vtable_faces.h): MSVC names each vftable by the base path that introduced it (the class's
// own primary, the cIGZUnknown face, the cIChannelStrategy face) and each vbtable by its subobject.
#define STRATEGY_TABLES(X)                                                                                                 \
    X(StratVt, "??_7cChannelStrategy@nGZSceneDBAnim@@6B@", 0xe62b1c)                                                       \
    X(StratVtUnknown, "??_7cChannelStrategy@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe62b24)                                   \
    X(StratVtFace, "??_7cChannelStrategy@nGZSceneDBAnim@@6BcIChannelStrategy@1@@", 0xe62b34)                               \
    X(StratVbt, "??_8cChannelStrategy@nGZSceneDBAnim@@7B01@@", 0xe62b54)                                                   \
    X(StratVbtFace, "??_8cChannelStrategy@nGZSceneDBAnim@@7BcIChannelStrategy@1@@", 0xe62b60)                              \
    X(StratXyzVt, "??_7cChannelStrategyXYZ@nGZSceneDBAnim@@6B@", 0xe62ba0)                                                 \
    X(StratXyzVtUnknown, "??_7cChannelStrategyXYZ@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe62ba8)                             \
    X(StratXyzVtFace, "??_7cChannelStrategyXYZ@nGZSceneDBAnim@@6BcIChannelStrategy@1@@", 0xe62bb8)                         \
    X(StratXyzVbt, "??_8cChannelStrategyXYZ@nGZSceneDBAnim@@7BcChannelStrategy@1@@", 0xe62bd8)                             \
    X(StratXyzVbtFace, "??_8cChannelStrategyXYZ@nGZSceneDBAnim@@7BcIChannelStrategy@1@@", 0xe62be8)                        \
    X(StratXyzVbtXyz, "??_8cChannelStrategyXYZ@nGZSceneDBAnim@@7BcIChannelStrategyXYZ@1@@", 0xe62bf0)
VTFACES_TABLES(STRATEGY_TABLES);

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned { kDst = 0, kSrc0 = 1, kSrcs = 6, kTypeA = 7, kTypeB = 8, kKeys = 9, kUnk = 10, kFace = 11, kXyz = 12,
                  kObj = 13 };

alignas(16) uint8_t gBuf[0x60];
constexpr uint32_t kBufTag = 0x0c000000, kFloatTag = 0x0e000000, kIdsTag = 0x0f000000, kObjTag = 0x0d000000;
alignas(16) float gFloats[384];
uint32_t gIds[32];
constexpr uint32_t kCell = 0x10f5b98, kCellXyz = 0x10f5b9c;

constexpr uint32_t evFlag = 0xe6;

uint32_t &Global(uint32_t rva) { return *GameAddress<uint32_t>(rva); }

// anfx::Words with a word that is one of our compiler's tables recorded as the image's.
void MappedWords(Blob &blob, const void *at, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t *>(at) + i, 4);
        blob.push_back(VTFACES_MAP(STRATEGY_TABLES, w, w));
    }
}

// The slots test (AnimChannels_Strategy_Slots) runs the tests below with our side calling through our compiler's table
// of the face instead of the adapter of the hook row.
bool gOwnTables;
void *OwnSlot(uint32_t tableRva, unsigned slot)
{
    const void *table = nullptr;
    switch (tableRva) {
    case 0xe62b1c: table = &VTF_StratVt; break;
    case 0xe62b24: table = &VTF_StratVtUnknown; break;
    case 0xe62b34: table = &VTF_StratVtFace; break;
    case 0xe62ba0: table = &VTF_StratXyzVt; break;
    case 0xe62ba8: table = &VTF_StratXyzVtUnknown; break;
    }
    return static_cast<void *const *>(table)[slot];
}
// Our side's code: the adapter, or in the slots test the slot of our compiler's table.
void *Ours(void *adapter, uint32_t tableRva, unsigned slot) { return gOwnTables ? OwnSlot(tableRva, slot) : adapter; }

void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}

// ---- the channel data fakes ----
struct Shape {
    uint32_t countA, countB, keysA, keysB; // the type fakes' Count (slot 1) and slot 3
    uint32_t write[kSrcs + 1], read[kSrcs + 1]; // float offsets of the values each data fake hands out
    uint32_t flag[kSrcs + 1];
    bool typeB[kSrcs + 1];
    bool overlap; // a source's values overlap the destination's
};
uint32_t SomeCount(std::mt19937 &rng) { return rng() % 3 == 0 ? 16 + rng() % 13 : rng() % 16; }
// Counts up to 28; buffers at 64 floats apart from 32, or (sometimes) overlapping the destination's.
Shape MakeShape(std::mt19937 &rng)
{
    Shape s{};
    s.countA = SomeCount(rng), s.countB = SomeCount(rng);
    s.keysA = SomeCount(rng), s.keysB = SomeCount(rng);
    for (unsigned k = 0; k <= kSrcs; ++k) {
        s.write[k] = 32 + 40 * k + rng() % 4;
        const bool overlap = rng() % 5 == 0;
        s.read[k] = overlap ? s.write[0] + rng() % 7 - 3 : 32 + 40 * k + rng() % 4;
        s.overlap |= overlap;
        s.flag[k] = rng() & 0xffffff00u | (rng() % 2 ? 1 + rng() % 0xff : 0);
        s.typeB[k] = rng() % 3 == 0;
    }
    return s;
}
// SetFlag (the image's 0x9e0f19) stores its argument's low byte: that is what is logged.
uint32_t SetFlagByte(svcfx::Obj *, uint32_t *a)
{
    Ev(evFlag), Ev(a[0] & 0xff);
    return 0;
}
void Setup(std::mt19937 &fill, const Shape &s)
{
    StartSide();
    svcfx::AddRange(gFloats, sizeof(gFloats), kFloatTag);
    svcfx::AddRange(gIds, sizeof(gIds), kIdsTag);
    for (float &f : gFloats) f = SomeFloat(fill);
    for (uint32_t &id : gIds) id = fill();
    F(kTypeA).Set(1, "", 0u, &Answer<1>), F(kTypeA).Set(3, "", 0u, &Answer<3>);
    F(kTypeB).Set(1, "", 0u, &Answer<1>), F(kTypeB).Set(3, "", 0u, &Answer<3>);
    F(kTypeA).value[1] = s.countA, F(kTypeA).value[3] = s.keysA;
    F(kTypeB).value[1] = s.countB, F(kTypeB).value[3] = s.keysB;
    for (unsigned k = 0; k <= kSrcs; ++k) {
        svcfx::Obj &d = F(kDst + k);
        d.Set(1, "", 0u, &Answer<1>);
        d.Set(7, "", 0u, &Answer<7>);
        d.Set(5, "", 0u, &Answer<5>);
        d.Set(8, "", 0u, &Answer<8>);
        d.Set(4, "x", 0u, &SetFlagByte);
        d.Set(3, "p");
        d.value[0] = s.flag[k];
        d.value[1] = P(gFloats + s.write[k]);
        d.value[7] = P(gFloats + s.read[k]);
        d.value[5] = P(&F(s.typeB[k] ? kTypeB : kTypeA));
    }
}
void Outcome(Blob &b)
{
    Words(b, gFloats, sizeof(gFloats));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

void *Face() { return gBuf + 0x18; }

// ---- Blend (slot 0) and BlendNormalized (slot 1) ----
void TestBlend(difftest::Context &ctx, bool normalized)
{
    // Blend takes 4 arguments, BlendNormalized 5 (the callee pops them).
    using Fn4 = void(__thiscall *)(void *, void *, uint32_t, void *const *, const float *);
    using Fn5 = void(__thiscall *)(void *, void *, uint32_t, void *const *, const float *, uint32_t);
    void *const code[2] = {ctx.Original<void *>(normalized ? 0x9de190 : 0x9ddd10),
                           normalized ? Ours(reinterpret_cast<void *>(&cChannelStrategyAdapters::BlendNormalized), 0xe62b34, 1)
                                      : Ours(reinterpret_cast<void *>(&cChannelStrategyAdapters::Blend), 0xe62b34, 0)};
    Scope scope;
    static const char *const names[] = {"one source", "several", "no source", "flag set", "flag clear", "normalize",
                                        "zero sum", "long", "overlap", "NaN pairs"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        const Shape s = MakeShape(rng);
        const unsigned pick = rng() % 8;
        const uint32_t count = pick == 0 ? 1 : pick == 1 ? 0 : 2 + rng() % 5;
        void *sources[8];
        for (void *&p : sources) p = &F(rng() % 6 == 0 ? kDst : kSrc0 + rng() % kSrcs);
        float weights[8];
        const bool zeroSum = rng() % 6 == 0;
        for (float &w : weights) w = rng() % 4 ? SomeFloat(rng) : float(int(rng() % 9) - 4) / 4.0f;
        if (zeroSum && count >= 2) {
            for (uint32_t k = 0; k < count; ++k) weights[k] = 0.0f;
            weights[rng() % count] = float(int(rng() % 9) - 4) / 2.0f;
            weights[rng() % count] = -0.0f;
            if (count >= 2) weights[0] = 1.5f, weights[1] = -1.5f;
        }
        const uint32_t normalize = rng() & 0xffffff00u | rng() % 2;
        // NaNs with different payloads in the weights and in the sources' values (coordinator, merge of lane 261117o):
        // which one survives a product or a sum shows the operand order of weight * value + destination, and of the
        // weights' sum and its scale. Planted as bit patterns, so signalling ones reach the code as they are.
        const bool nanPairs = rng() % 3 == 0;
        std::vector<std::pair<uint32_t, uint32_t>> nans; // (float index, bits)
        if (nanPairs) {
            for (uint32_t k = 0; k < 8; ++k)
                if (rng() % 2)
                    weights[k] = std::bit_cast<float>((rng() % 2 ? 0x7f80c000u : 0xffc0c000u) | k << 8 | (1 + rng() % 0xff));
            for (uint32_t k = 0; k <= kSrcs; ++k)
                for (uint32_t i = 0; i < 28; ++i)
                    if (rng() % 3 == 0)
                        nans.push_back({s.read[k] + i, (rng() % 2 ? 0x7f80a000u : 0xffc0a000u) | k << 8 | (i + 1)});
        }
        bool flagged = false;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 3);
            Setup(fill, s);
            for (const auto &[index, bits] : nans) gFloats[index] = std::bit_cast<float>(bits);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (normalized) reinterpret_cast<Fn5>(code[side])(Face(), &F(kDst), count, sources, weights, normalize);
                else reinterpret_cast<Fn4>(code[side])(Face(), &F(kDst), count, sources, weights);
            })));
            Outcome(b);
            EndSide(b);
            const uint32_t *const ev = svcfx::gEv.data();
            for (size_t i = 0; i + 1 < svcfx::gEv.size(); ++i)
                if (ev[i] == evFlag) flagged = ev[i + 1] != 0;
        }
        const uint32_t dstCount = s.typeB[0] ? s.countB : s.countA;
        paths.Hit(count == 1 ? 0 : count == 0 ? 2 : 1);
        if (count != 1) paths.Hit(flagged ? 3 : 4);
        if (normalized && (normalize & 0xff) && count != 1) paths.Hit(5);
        else if (!normalized) paths.Hit(5);
        if (zeroSum || !normalized) paths.Hit(6);
        if (dstCount >= 16) paths.Hit(7);
        if (s.overlap) paths.Hit(8);
        if (nanPairs && count >= 2) paths.Hit(9);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], normalized ? "blend normalized" : "blend", seed)) return;
    }
    paths.Check(ctx, normalized ? "blend normalized" : "blend");
}

// ---- Blend2 (slot 2) ----
void TestBlend2(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *, void *, float, void *, float, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9de560), reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelStrategyAdapters::Blend2), 0xe62b34, 2))};
    Scope scope;
    static const char *const names[] = {"normalize", "plain", "zero sum", "flag set", "flag clear", "long, apart",
                                        "long, overlapping", "single values", "NaN pairs", "overlap edge"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 800; ++seed) {
        std::mt19937 rng(seed);
        Shape s = MakeShape(rng);
        const unsigned a = rng() % 6 == 0 ? kDst : kSrc0 + rng() % kSrcs;
        const unsigned bFake = rng() % 6 == 0 ? kDst : kSrc0 + rng() % kSrcs;
        // The edges of the overlap test (coordinator, merge of lane 261117o): a source that starts n - 2, n - 1 or n
        // floats before or after the destination, n the count: just overlapping, touching, just apart.
        const uint32_t edgeN = s.typeB[a] ? s.countB : s.countA;
        const bool edge = edgeN >= 16 && rng() % 3 == 0;
        if (edge) {
            const unsigned who = rng() % 2 ? a : bFake;
            const uint32_t gap = edgeN - rng() % 3;
            s.read[who] = rng() % 2 ? s.write[0] + gap : s.write[0] - gap;
        }
        float wa = rng() % 4 ? SomeFloat(rng) : float(int(rng() % 9) - 4) / 4.0f;
        float wb = rng() % 4 ? SomeFloat(rng) : float(int(rng() % 9) - 4) / 4.0f;
        const bool zeroSum = rng() % 6 == 0;
        if (zeroSum) wb = -wa;
        const uint32_t normalize = rng() & 0xffffff00u | rng() % 2;
        // NaNs with different payloads on both operands of one add or multiply: which survives shows the operand order,
        // and the original's order differs between its blocks of 16, its blocks of 4 (first value, then the other
        // three) and its single values. Planted as bit patterns, so signalling ones reach the code as they are.
        if (rng() % 4 == 0) wa = std::bit_cast<float>(0x7fc0a000u | rng() % 0x1000);
        if (rng() % 4 == 0) wb = std::bit_cast<float>(0xffc0b000u | rng() % 0x1000);
        std::vector<std::pair<uint32_t, uint32_t>> nans; // (float index, bits)
        if (rng() % 2) {
            for (uint32_t i = 0; i < 28; ++i) {
                const unsigned which = rng() % 4; // a's, b's, both, neither
                const uint32_t quiet = rng() % 2 ? 0x00400000u : 0;
                if (which == 0 || which == 2) nans.push_back({s.read[a] + i, 0x7f80a100u | quiet | i});
                if (which == 1 || which == 2) nans.push_back({s.read[bFake] + i, 0xff80b200u | quiet | i});
            }
        }
        bool flagged = false;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 5);
            Setup(fill, s);
            for (const auto &[index, bits] : nans) gFloats[index] = std::bit_cast<float>(bits);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](Face(), &F(kDst), &F(a), wa, &F(bFake), wb, normalize); })));
            Outcome(b);
            EndSide(b);
            const uint32_t *const ev = svcfx::gEv.data();
            for (size_t i = 0; i + 1 < svcfx::gEv.size(); ++i)
                if (ev[i] == evFlag) flagged = ev[i + 1] != 0;
        }
        paths.Hit(normalize & 0xff ? 0 : 1);
        if (zeroSum) paths.Hit(2);
        paths.Hit(flagged ? 3 : 4);
        const uint32_t n = s.typeB[a] ? s.countB : s.countA;
        const auto apart = [&](uint32_t read) { return s.write[0] > read + n - 1 || s.write[0] + n - 1 < read; };
        if (n >= 16) paths.Hit(apart(s.read[a]) && apart(s.read[bFake]) ? 5 : 6);
        if (n % 4 != 0) paths.Hit(7);
        if (!nans.empty()) paths.Hit(8);
        if (edge && !nans.empty()) paths.Hit(9);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "blend2", seed)) return;
    }
    paths.Check(ctx, "blend2");
}

// ---- Negate (slot 3), Clear (slot 4) ----
void TestNegateClear(difftest::Context &ctx, bool clear)
{
    using NegateFn = void(__thiscall *)(void *, void *, void *);
    using ClearFn = void(__thiscall *)(void *, void *);
    void *const code[2] = {ctx.Original<void *>(clear ? 0x9def90 : 0x9de800),
                           clear ? Ours(reinterpret_cast<void *>(&cChannelStrategyAdapters::Clear), 0xe62b34, 4) : Ours(reinterpret_cast<void *>(&cChannelStrategyAdapters::Negate), 0xe62b34, 3)};
    Scope scope;
    static const char *const names[] = {"short", "long", "empty", "flag set", "flag clear"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        const Shape s = MakeShape(rng);
        const unsigned src = rng() % 6 == 0 ? kDst : kSrc0 + rng() % kSrcs;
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
        const uint32_t n = (clear ? s.typeB[0] : s.typeB[src]) ? s.countB : s.countA;
        paths.Hit(n == 0 ? 2 : n >= 16 ? 1 : 0);
        if (clear) paths.Hit(3), paths.Hit(4);
        else paths.Hit(s.flag[src] & 0xff ? 3 : 4);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], clear ? "clear" : "negate", seed)) return;
    }
    paths.Check(ctx, clear ? "clear" : "negate", 20);
}

// ---- ApplyKeys (slot 6): keys slot 56 per value, slot 27 the flag ----
void TestApplyKeys(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, float, const uint32_t *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9de040), reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelStrategyAdapters::ApplyKeys), 0xe62b34, 6))};
    Scope scope;
    static const char *const names[] = {"keys", "no keys", "flag set", "flag clear"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        Shape s = MakeShape(rng);
        if (rng() % 5 == 0) s.keysA = s.keysB = 0;
        const float time = SomeFloat(rng);
        const uint32_t keyFlag = rng() & 0xffffff00u | (rng() % 2 ? 1 + rng() % 0xff : 0);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 11);
            Setup(fill, s);
            F(kKeys).Set(56, "dpdp", 0x5eedu);
            F(kKeys).Set(27, "", 0u, &Answer<27>);
            F(kKeys).value[3] = keyFlag;
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](Face(), time, gIds + 2, &F(kDst), &F(kKeys)); })));
            b.push_back(result & 0xff);
            Outcome(b);
            EndSide(b);
        }
        paths.Hit((s.typeB[0] ? s.keysB : s.keysA) ? 0 : 1);
        paths.Hit(keyFlag & 0xff ? 2 : 3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "apply keys", seed)) return;
    }
    paths.Check(ctx, "apply keys");
}

// ---- slot 7: the arguments to 0x9de9b0 (stood in) ----
uint32_t __cdecl EvaluateStub(uint32_t a1, float a2, float a3, float a4, uint32_t a5)
{
    Ev(0xe7), Ev(a1), Ev(Bits(a2)), Ev(Bits(a3)), Ev(Bits(a4)), Ev(a5);
    return a1 * 3 + a5;
}
void TestEvaluate(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, float, float, float, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9de0d0), reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelStrategyAdapters::Evaluate), 0xe62b34, 7))};
    Scope scope;
    shape::StandIn stub(0x9de9b0, &ZeroKeyRange, &EvaluateStub);
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t a1 = rng(), a5 = rng();
        const float a2 = SomeFloat(rng), a3 = SomeFloat(rng), a4 = SomeFloat(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](Face(), a1, a2, a3, a4, a5); })));
            b.push_back(result);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "evaluate", seed)) return;
    }
}

// ---- the objects: constructors on gBuf; most-derived with the image's vbtables, as a base with a test vbtable ----
// Words 1 and 2 (and 3) put the faces, after their vtordisps, at distinct 8-byte slots of gBuf from 0x28.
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

void TestConstruct(difftest::Context &ctx, bool xyz)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(xyz ? 0x9defd0 : 0x9ddc10),
                       reinterpret_cast<Fn>(const_cast<uint8_t *>(xyz ? &AN_cChannelStrategyXYZ_Constructor
                                                                      : &AN_cChannelStrategy_Constructor))};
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
void TestDestruct(difftest::Context &ctx, bool xyz, bool deleting)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    const uint32_t rva = xyz ? deleting ? 0x9df0d0 : 0x9df080 : deleting ? 0x9ddce0 : 0x9ddc90;
    void *const ours = xyz ? deleting ? Ours(reinterpret_cast<void *>(&cChannelStrategyXYZAdapters::DeletingDestructor), 0xe62ba0, 0)
                                      : reinterpret_cast<void *>(&cChannelStrategyXYZAdapters::Destruct)
                           : deleting ? Ours(reinterpret_cast<void *>(&cChannelStrategyAdapters::DeletingDestructor), 0xe62b1c, 0)
                                      : reinterpret_cast<void *>(&cChannelStrategyAdapters::Destruct);
    const Fn fns[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(ours)};
    Scope scope;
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
            Global(kCell) = fill(), Global(kCellXyz) = fill();
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] {
                if (deleting) result = fns[side](obj, flags);
                else reinterpret_cast<void(__thiscall *)(void *)>(fns[side])(obj);
            })));
            b.push_back(P(result) - P(obj));
            MappedWords(b, obj, sizeof(gBuf));
            b.push_back(Global(kCell)), b.push_back(Global(kCellXyz));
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
void TestInstance(difftest::Context &ctx, bool xyz, bool unknown)
{
    using Fn = void *(__cdecl *)();
    const uint32_t rva = xyz ? unknown ? 0x9df120 : 0x9df150 : unknown ? 0x9de110 : 0x9de140;
    const Fn ours = xyz ? unknown ? &cChannelStrategyXYZ::InstanceUnknown : &cChannelStrategyXYZ::Instance
                        : unknown ? &cChannelStrategy::InstanceUnknown : &cChannelStrategy::Instance;
    const Fn fns[2] = {ctx.Original<Fn>(rva), ours};
    const uint32_t cell = xyz ? kCellXyz : kCell, size = xyz ? 0x28 : 0x20;
    Scope scope;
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
            Global(cell) = pick == 0 ? P(gBuf) : 0;
            Global(cell ^ (kCell ^ kCellXyz)) = fill();
            gFailAt = pick == 1 ? 1 : 0;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](); })));
            b.push_back(Norm(P(result)));
            b.push_back(Norm(Global(cell)));
            b.push_back(Global(cell ^ (kCell ^ kCellXyz)));
            for (unsigned i = 0; i < gBlockCount; ++i) MappedWords(b, gBlocks[i], size);
            MappedWords(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
            Global(cell) = 0;
        }
        paths.Hit(pick == 0 ? 1 : pick == 1 ? 2 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "instance", seed)) return;
    }
    paths.Check(ctx, "instance", 30);
}

void TestClassId(difftest::Context &ctx, bool xyz)
{
    using Fn = uint32_t(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(xyz ? 0x9df140 : 0x9de130),
                       xyz ? &cChannelStrategyXYZ::ClassId : &cChannelStrategy::ClassId};
    for (int i = 0; i < 40; ++i) {
        ++ctx.cases;
        if (fns[0]() != fns[1]()) return ctx.Fail("class id %08x ours %08x", fns[0](), fns[1]());
    }
}

// ---- QueryInterface: the face in gBuf (base +0x10, XYZ +0x14), its vbptr (+4) the test vbtable with word 1 at the
// unknown fake, 2 at the strategy face fake, 3 at the XYZ face fake ----
void FakeLayout()
{
    gVbt[0] = -4;
    gVbt[1] = int32_t(P(&F(kUnk)) - P(gBuf + 4));
    gVbt[2] = int32_t(P(&F(kFace)) - P(gBuf + 4));
    gVbt[3] = int32_t(P(&F(kXyz)) - P(gBuf + 4));
    PutP(gBuf + 4, gVbt);
}
void TestQueryInterface(difftest::Context &ctx, bool xyz)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const Fn fns[2] = {ctx.Original<Fn>(xyz ? 0x9df1f0 : 0x9de950),
                       reinterpret_cast<Fn>(xyz ? Ours(reinterpret_cast<void *>(&cChannelStrategyXYZAdapters::QueryInterface), 0xe62ba8, 0)
                                                : Ours(reinterpret_cast<void *>(&cChannelStrategyAdapters::QueryInterface), 0xe62b24, 0))};
    Scope scope;
    static const char *const names[] = {"no out", "unknown", "strategy", "xyz", "other"};
    Paths<std::size(names)> paths{names};
    constexpr uint32_t kIids[] = {1, 0xdb0170e7, 0xbbd60393};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed);
        const bool noOut = rng() % 8 == 0;
        const unsigned pick = rng() % 4;
        const uint32_t riid = pick < 3 ? kIids[pick] : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 3 + 11);
            StartSide();
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            FakeLayout();
            // Our compiler's slot is a vtordisp thunk that reads the word before the face: in the slots test it is 0
            // (as the object's constructor writes it) on both sides.
            if (gOwnTables) Put(gBuf + (xyz ? 0x10 : 0xc), 0u);
            static void *out;
            out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf + (xyz ? 0x14 : 0x10), riid, noOut ? nullptr : &out); })));
            b.push_back(result & 0xff);
            b.push_back(svcfx::NormOut(P(out)));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            for (unsigned f : {kUnk, kFace, kXyz}) b.push_back(uint32_t(F(f).refs));
            EndSide(b);
        }
        paths.Hit(noOut ? 0 : 1 + pick);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface", 30);
}

// ---- XYZ Release: the object is the fake kObj (its count, at +0xc, is value[0]; slot 0 the deleting destructor) ----
void TestRelease(difftest::Context &ctx)
{
    using Fn = uint32_t(__thiscall *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9df250), reinterpret_cast<Fn>(Ours(reinterpret_cast<void *>(&cChannelStrategyXYZAdapters::Release), 0xe62ba8, 2))};
    Scope scope;
    static const char *const names[] = {"left", "deleted"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t count = rng() % 3 == 0 ? 1 : rng() % 2 ? 2 + rng() % 5 : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            F(kObj).Set(0, "d", 0x77u);
            F(kObj).value[0] = count;
            // The word before the face (the vtordisp our compiler's slot reads): 0 in the slots test, on both sides.
            F(kObj).value[1] = gOwnTables ? 0 : 0x1234;
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](reinterpret_cast<uint8_t *>(&F(kObj)) + 0x14); })));
            b.push_back(result);
            b.push_back(F(kObj).value[0]), b.push_back(F(kObj).value[1]);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        paths.Hit(count == 1 ? 1 : 0);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "release", seed)) return;
    }
    paths.Check(ctx, "release", 30);
}

// ---- AddRef through the unknown face's table, the image's slot 1 against our compiler's: the image folds the body with
// other classes' and has no row for it, so only the slots test runs this. The object is gBuf (face at +0x10, or +0x14
// for XYZ; the count at face-8; the vtordisp word at face-4 is 0 on both sides). ----
void TestAddRef(difftest::Context &ctx, bool xyz)
{
    using Fn = uint32_t(__thiscall *)(void *);
    const uint32_t table = xyz ? 0xe62ba8 : 0xe62b24;
    const Fn fns[2] = {reinterpret_cast<Fn>(ctx.Original<void *const *>(table)[1]), reinterpret_cast<Fn>(OwnSlot(table, 1))};
    Scope scope;
    for (uint32_t seed = 0; seed < 100; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t count = rng() % 4 == 0 ? 0xffffffffu : rng() % 2 ? rng() % 6 : rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 5 + 3);
            StartSide();
            svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
            FillBuffer(fill, gBuf, sizeof(gBuf));
            uint8_t *face = gBuf + (xyz ? 0x14 : 0x10);
            Put(face - 4, 0u);
            Put(face - 8, count);
            uint32_t result = 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](face); })));
            b.push_back(result);
            Words(b, gBuf, sizeof(gBuf));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "add ref", seed)) return;
    }
}

} // namespace

DIFF_TEST(AnimChannels_Strategy_Construct, 0x9ddc10) { TestConstruct(ctx, false); }
DIFF_TEST(AnimChannels_Strategy_Destruct, 0x9ddc90) { TestDestruct(ctx, false, false); }
DIFF_TEST(AnimChannels_Strategy_DeletingDestructor, 0x9ddce0) { TestDestruct(ctx, false, true); }
DIFF_TEST(AnimChannels_Strategy_Instance, 0x9de140) { TestInstance(ctx, false, false); }
DIFF_TEST(AnimChannels_Strategy_InstanceUnknown, 0x9de110) { TestInstance(ctx, false, true); }
DIFF_TEST(AnimChannels_Strategy_ClassId, 0x9de130) { TestClassId(ctx, false); }
DIFF_TEST(AnimChannels_Strategy_QueryInterface, 0x9de950) { TestQueryInterface(ctx, false); }
DIFF_TEST(AnimChannels_Strategy_Blend, 0x9ddd10) { TestBlend(ctx, false); }
DIFF_TEST(AnimChannels_Strategy_BlendNormalized, 0x9de190) { TestBlend(ctx, true); }
DIFF_TEST(AnimChannels_Strategy_Blend2, 0x9de560) { TestBlend2(ctx); }
DIFF_TEST(AnimChannels_Strategy_Negate, 0x9de800) { TestNegateClear(ctx, false); }
DIFF_TEST(AnimChannels_Strategy_Clear, 0x9def90) { TestNegateClear(ctx, true); }
DIFF_TEST(AnimChannels_Strategy_ApplyKeys, 0x9de040) { TestApplyKeys(ctx); }
DIFF_TEST(AnimChannels_Strategy_Evaluate, 0x9de0d0) { TestEvaluate(ctx); }
DIFF_TEST(AnimChannels_StrategyXYZ_Construct, 0x9defd0) { TestConstruct(ctx, true); }
DIFF_TEST(AnimChannels_StrategyXYZ_Destruct, 0x9df080) { TestDestruct(ctx, true, false); }
DIFF_TEST(AnimChannels_StrategyXYZ_DeletingDestructor, 0x9df0d0) { TestDestruct(ctx, true, true); }
DIFF_TEST(AnimChannels_StrategyXYZ_Instance, 0x9df150) { TestInstance(ctx, true, false); }
DIFF_TEST(AnimChannels_StrategyXYZ_InstanceUnknown, 0x9df120) { TestInstance(ctx, true, true); }
DIFF_TEST(AnimChannels_StrategyXYZ_ClassId, 0x9df140) { TestClassId(ctx, true); }
DIFF_TEST(AnimChannels_StrategyXYZ_QueryInterface, 0x9df1f0) { TestQueryInterface(ctx, true); }
DIFF_TEST(AnimChannels_StrategyXYZ_Release, 0x9df250) { TestRelease(ctx); }

// Our side through our compiler's own tables: the strategy face's eight slots but the folded slot 5, both unknown faces'
// QueryInterface, XYZ's Release and both deleting destructors (primary slot 0), and both AddRefs against the image's own
// table slot (a body the image folds with other classes' and has no row for). The base's Release is folded the same way.
DIFF_TEST(AnimChannels_Strategy_Slots, 0x9ddc10)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_AnimChannels_Strategy_Blend(ctx);
    DiffTest_AnimChannels_Strategy_BlendNormalized(ctx);
    DiffTest_AnimChannels_Strategy_Blend2(ctx);
    DiffTest_AnimChannels_Strategy_Negate(ctx);
    DiffTest_AnimChannels_Strategy_Clear(ctx);
    DiffTest_AnimChannels_Strategy_ApplyKeys(ctx);
    DiffTest_AnimChannels_Strategy_Evaluate(ctx);
    DiffTest_AnimChannels_Strategy_QueryInterface(ctx);
    DiffTest_AnimChannels_StrategyXYZ_QueryInterface(ctx);
    DiffTest_AnimChannels_StrategyXYZ_Release(ctx);
    DiffTest_AnimChannels_Strategy_DeletingDestructor(ctx);
    DiffTest_AnimChannels_StrategyXYZ_DeletingDestructor(ctx);
    TestAddRef(ctx, false);
    TestAddRef(ctx, true);
}
