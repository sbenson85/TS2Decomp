// Differential tests for lane 261221al link blockers:
//   0xaf6f80 nGZCommandParser::EvalFloatInRange (cdecl: parser, text, minVal, maxVal)
//   0xb5cce0 nTSCASCore::HairColorKey (cdecl: out, ages, genders, key)
//   0xb5b800 nTSCASCore::cHairColorFilter::Accept (thiscall: entry; vtable 0xe87d14 slot 3)

#include "command_parser.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "cas/cTSCASSystem.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSSkinCatalog.h"
#include "gz/CommandParser.h"
#include "gz/cIBaseParser.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>
#include <vector>

namespace cp = nGZCommandParser;
namespace cas = nTSCASCore;

namespace {

// ---- 0xaf6f80 EvalFloatInRange -------------------------------------------------------------------

uint32_t FloatBits(float f)
{
    uint32_t u = 0;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

float BitsFloat(uint32_t u)
{
    float f = 0.0f;
    std::memcpy(&f, &u, sizeof(f));
    return f;
}

struct FakeEvalParser {
    void **vtable = nullptr;
    float value = 0.0f;
    uint32_t calls = 0;
    const char *lastText = nullptr;
};

float __fastcall FakeEvalFloatSlot(FakeEvalParser *self, void *, const char *text)
{
    ++self->calls;
    self->lastText = text;
    return self->value;
}

struct EvalRangeArgs {
    using OrigFn = float(__cdecl *)(void *, const char *, float, float);
    bool ours = false;
    OrigFn orig = nullptr;
    FakeEvalParser *parser = nullptr;
    const char *text = nullptr;
    float minVal = 0.0f;
    float maxVal = 0.0f;
    uint32_t resultBits = 0;
};

void CallEvalRange(void *raw)
{
    auto *a = static_cast<EvalRangeArgs *>(raw);
    const float result =
        a->ours ? cp::EvalFloatInRange(reinterpret_cast<cp::cIBaseParser *>(a->parser), a->text, a->minVal, a->maxVal)
                : a->orig(a->parser, a->text, a->minVal, a->maxVal);
    a->resultBits = FloatBits(result);
}

// ---- 0xb5cce0 HairColorKey & 0xb5b800 cHairColorFilter ------------------------------------------

struct HairKeyCase {
    uint32_t ages = 0;
    uint32_t genders = 0;
    cas::SkinKey key{};
    int mode = 0; // 0 empty, 1 empty w/ reserved buffer, 2 single match, 3 two matches, 4 exercise filter
};

struct FakeSkinEntry {
    void **vtable = nullptr;
    cGZPersistResourceKey family{};
    uint32_t familyCalls = 0;
};

const cGZPersistResourceKey *__fastcall FakeEntryGetFamily(FakeSkinEntry *self, void *)
{
    ++self->familyCalls;
    return &self->family;
}

struct FakeHairTone {
    void **vtable = nullptr;
    cGZPersistResourceKey proxy{};
    uint32_t proxyCalls = 0;
};

const cGZPersistResourceKey *__fastcall FakeHairToneGetProxy(FakeHairTone *self, void *)
{
    ++self->proxyCalls;
    return &self->proxy;
}

struct FilterState {
    void **vtable = nullptr;
    uint32_t mode = 0;
    uint32_t append = 0;
    int32_t max = 0;
    uint32_t called = 0;
    uint32_t qiResult = 0;
    uint32_t addRefResult = 0;
    uint32_t releaseResult = 0;
    uint32_t acceptsType0 = 0;
    uint32_t acceptsType3 = 0;
    uint32_t acceptNull = 0;
    uint32_t acceptMismatch = 0;
    uint32_t acceptMatch = 0;
    uint32_t familyCallsMatch = 0;
    uint32_t familyCallsMismatch = 0;
    FakeHairTone toneA{};
    FakeHairTone toneB{};
    FakeSkinEntry entryMatch{};
    FakeSkinEntry entryMismatch{};
    void *entryVt[32]{};
    void *toneVt[8]{};
    void *catalogVt[32]{};
};

FilterState *gHairState = nullptr;

void __fastcall FakeFindType3Matching(void *, void *, cas::SkinPtrVector *out, void *predicate, uint8_t append,
                                      int32_t max)
{
    FilterState &st = *gHairState;
    ++st.called;
    st.append = append;
    st.max = max;
    // Query filter interface slots on both sides to verify cHairColorFilter's vtable.
    using QiFn = uint8_t(__thiscall *)(void *, uint32_t, void **);
    using RefFn = uint32_t(__thiscall *)(void *);
    using AcceptFn = uint8_t(__thiscall *)(void *, void *);
    using AcceptsTypeFn = uint8_t(__thiscall *)(void *, uint32_t);
    void **pvt = *static_cast<void ***>(predicate);
    void *qiOut = reinterpret_cast<void *>(0xdeadbeefu);
    st.qiResult = reinterpret_cast<QiFn>(pvt[0])(predicate, 0xaf9d7c41u, &qiOut) & 0xff;
    st.addRefResult = reinterpret_cast<RefFn>(pvt[1])(predicate);
    st.releaseResult = reinterpret_cast<RefFn>(pvt[2])(predicate);
    st.acceptsType0 = reinterpret_cast<AcceptsTypeFn>(pvt[4])(predicate, 0) & 0xff;
    st.acceptsType3 = reinterpret_cast<AcceptsTypeFn>(pvt[4])(predicate, 3) & 0xff;

    out->clear();
    switch (st.mode) {
    case 0: break;
    case 1: out->reserve(2); break;
    case 2: out->push_back(&st.toneA); break;
    case 3:
        out->push_back(&st.toneA);
        out->push_back(&st.toneB);
        break;
    case 4: {
        auto accept = reinterpret_cast<AcceptFn>(pvt[3]);
        st.acceptNull = accept(predicate, nullptr) & 0xff;
        st.acceptMismatch = accept(predicate, &st.entryMismatch) & 0xff;
        st.acceptMatch = accept(predicate, &st.entryMatch) & 0xff;
        st.familyCallsMismatch = st.entryMismatch.familyCalls;
        st.familyCallsMatch = st.entryMatch.familyCalls;
        if (st.acceptMismatch) out->push_back(&st.toneB);
        if (st.acceptMatch) out->push_back(&st.toneA);
        break;
    }
    default: break;
    }
}

void InitFilterState(FilterState &st, const cas::SkinKey &key, int mode, uint32_t seed)
{
    std::memset(&st, 0, sizeof(st));
    st.mode = static_cast<uint32_t>(mode);
    st.vtable = st.catalogVt;
    st.catalogVt[18] = reinterpret_cast<void *>(&FakeFindType3Matching);
    st.entryVt[17] = reinterpret_cast<void *>(&FakeEntryGetFamily);
    st.toneVt[5] = reinterpret_cast<void *>(&FakeHairToneGetProxy);

    st.entryMatch.vtable = st.entryVt;
    st.entryMatch.family = {key.type, key.group, key.instance, key.resource};
    st.entryMismatch.vtable = st.entryVt;
    st.entryMismatch.family = {key.type, key.group, key.instance ^ 0x10u, key.resource};

    st.toneA.vtable = st.toneVt;
    st.toneA.proxy = {0xaaaa0001u + seed, 0xbbbb0002u, 0xcccc0003u, 0xdddd0004u};
    st.toneB.vtable = st.toneVt;
    st.toneB.proxy = {0x11110001u + seed, 0x22220002u, 0x33330003u, 0x44440004u};
}

} // namespace

DIFF_TEST(CommandParser_EvalFloatInRange, 0xaf6f80)
{
    auto orig = ctx.Original<EvalRangeArgs::OrigFn>(0xaf6f80);
    void *parserVt[52]{};
    parserVt[31] = reinterpret_cast<void *>(&FakeEvalFloatSlot);

    struct Case {
        float value;
        float minVal;
        float maxVal;
        const char *text;
    };

    const float qnan = std::numeric_limits<float>::quiet_NaN();
    const float pinf = std::numeric_limits<float>::infinity();
    const float ninf = -std::numeric_limits<float>::infinity();
    const float fmax = std::numeric_limits<float>::max();
    const float negNan = BitsFloat(0xffc01234u);
    const float posPayloadNan = BitsFloat(0x7fc01234u);

    std::vector<Case> cases = {
        {0.5f, 0.0f, 1.0f, "half"},
        {0.0f, 0.0f, 1.0f, "low_eq"},
        {1.0f, 0.0f, 1.0f, "high_eq"},
        {-0.0f, 0.0f, 1.0f, "neg_zero_in"},
        {0.0f, -0.0f, 1.0f, "pos_zero_vs_neg"},
        {0.5f, 0.5f, 0.5f, "degenerate_eq"},
        {0.500001f, 0.5f, 0.5f, "degenerate_hi"},
        {0.499999f, 0.5f, 0.5f, "degenerate_lo"},
        {-0.0001f, 0.0f, 1.0f, "below_low"},
        {1.0001f, 0.0f, 1.0f, "above_high"},
        {-5.25f, -10.0f, -2.0f, "neg_in"},
        {-1.99f, -10.0f, -2.0f, "neg_above"},
        {-10.01f, -10.0f, -2.0f, "neg_below"},
        {0.5f, 1.0f, 0.0f, "reversed_bounds"},
        {pinf, 0.0f, 1.0f, "pinf_out"},
        {ninf, 0.0f, 1.0f, "ninf_out"},
        {pinf, 0.0f, pinf, "pinf_eq"},
        {ninf, ninf, 0.0f, "ninf_eq"},
        {fmax, -fmax, fmax, "fmax_in"},
        {qnan, 0.0f, 1.0f, "qnan"},
        {negNan, 0.0f, 1.0f, "neg_qnan"},
        {posPayloadNan, 0.0f, 1.0f, "payload_qnan"},
        {0.5f, qnan, 1.0f, "min_qnan"},
        {0.5f, 0.0f, qnan, "max_qnan"},
    };

    std::mt19937 rng(0xaf6f80u);
    std::uniform_real_distribution<float> dist(-100.0f, 100.0f);
    for (int i = 0; i < 100; ++i) {
        const float a = dist(rng);
        const float b = dist(rng);
        const float v = (i % 5 == 0) ? a : (i % 5 == 1) ? b : dist(rng);
        cases.push_back({v, a, b, "rand"});
    }

    for (size_t i = 0; i < cases.size(); ++i) {
        const Case &c = cases[i];
        ++ctx.cases;
        FakeEvalParser pA{parserVt, c.value, 0, nullptr};
        FakeEvalParser pB{parserVt, c.value, 0, nullptr};
        EvalRangeArgs argsA{false, orig, &pA, c.text, c.minVal, c.maxVal, 0};
        EvalRangeArgs argsB{true, orig, &pB, c.text, c.minVal, c.maxVal, 0};
        cptest::Thrown tA{}, tB{};
        const bool threwA = cptest::CallGuarded(&CallEvalRange, &argsA, &tA);
        const bool threwB = cptest::CallGuarded(&CallEvalRange, &argsB, &tB);

        if (pA.calls != pB.calls || pA.lastText != pB.lastText) {
            ctx.Fail("case %zu (%s): EvalFloat calls %u/%u text %p/%p", i, c.text, pA.calls, pB.calls, pA.lastText,
                     pB.lastText);
        }
        if (threwA != threwB) {
            ctx.Fail("case %zu (%s): threw %d vs orig %d (v=%g [%g..%g])", i, c.text, threwB, threwA, c.value,
                     c.minVal, c.maxVal);
            continue;
        }
        if (threwA) {
            if (tA.vtable != tB.vtable || tA.size != tB.size || std::strcmp(tA.text, tB.text) != 0 ||
                std::strcmp(tA.types, tB.types) != 0) {
                ctx.Fail("case %zu (%s): thrown mismatch vt=%x/%x size=%u/%u text='%s'/'%s' types='%s'/'%s'", i,
                         c.text, tB.vtable, tA.vtable, tB.size, tA.size, tB.text, tA.text, tB.types, tA.types);
            }
        } else {
            const float rA = BitsFloat(argsA.resultBits);
            const float rB = BitsFloat(argsB.resultBits);
            const bool bothNan = std::isnan(rA) && std::isnan(rB);
            if (!bothNan && argsA.resultBits != argsB.resultBits) {
                ctx.Fail("case %zu (%s): result bits %08x vs orig %08x", i, c.text, argsB.resultBits, argsA.resultBits);
            }
        }
    }
}

DIFF_TEST(CASSystem_HairColorKey, 0xb5cce0)
{
    using HairFn = cas::SkinKey *(__cdecl *)(cas::SkinKey *, uint32_t, uint32_t, const cas::SkinKey *);
    auto orig = ctx.Original<HairFn>(0xb5cce0);
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;

    // Warm allocator service TLS cache before counting blocks inside the test loop.
    {
        cas::SkinPtrVector warm;
        warm.reserve(2);
    }

    const uint32_t kAges[] = {0u, 1u, 2u, 4u, 8u, 0x0fu, 0x10u, 0x11u, 0x20u, 0x40u, 0x100u, 0x10010u, 0xffffffffu};
    std::mt19937 rng(0xb5cce0u);
    std::vector<HairKeyCase> cases;
    for (uint32_t age : kAges) {
        for (int mode = 0; mode < 5; ++mode) {
            cases.push_back({age, rng(), {rng(), rng(), rng(), rng()}, mode});
        }
    }
    for (int i = 0; i < 60; ++i) {
        cases.push_back({(i % 6 == 0) ? 0x10u : rng(), rng(), {rng(), rng(), rng(), rng()}, i % 5});
    }

    for (size_t i = 0; i < cases.size(); ++i) {
        const HairKeyCase &c = cases[i];
        ++ctx.cases;

        FilterState stA, stB;
        InitFilterState(stA, c.key, c.mode, static_cast<uint32_t>(i));
        InitFilterState(stB, c.key, c.mode, static_cast<uint32_t>(i));

        cas::SkinKey outA{0xccccccccu, 0xccccccccu, 0xccccccccu, 0xccccccccu};
        cas::SkinKey outB = outA;

        cas::SkinKey *retA = nullptr;
        int64_t blocksA = 0;
        {
            gHairState = &stA;
            globals.Set(0x10faf74, &stA);
            difftest::AllocationCounter counter;
            retA = orig(&outA, c.ages, c.genders, &c.key);
            blocksA = counter.Blocks();
        }
        cas::SkinKey *retB = nullptr;
        int64_t blocksB = 0;
        {
            gHairState = &stB;
            globals.Set(0x10faf74, &stB);
            difftest::AllocationCounter counter;
            retB = cas::HairColorKey(&outB, c.ages, c.genders, &c.key);
            blocksB = counter.Blocks();
        }
        gHairState = nullptr;

        if (retA != &outA || retB != &outB) {
            ctx.Fail("case %zu: return ptr %p/%p expected out", i, retB, retA);
        }
        if (std::memcmp(&outA, &outB, sizeof(outA)) != 0) {
            ctx.Fail("case %zu (age=0x%x mode=%d): out {%x,%x,%x,%x} vs orig {%x,%x,%x,%x}", i, c.ages, c.mode,
                     outB.type, outB.group, outB.instance, outB.resource, outA.type, outA.group, outA.instance,
                     outA.resource);
        }
        if (blocksA != blocksB || blocksB != 0) {
            ctx.Fail("case %zu (age=0x%x mode=%d): alloc blocks %lld vs orig %lld", i, c.ages, c.mode,
                     static_cast<long long>(blocksB), static_cast<long long>(blocksA));
        }
        if (stA.called != stB.called || stA.append != stB.append || stA.max != stB.max ||
            stA.qiResult != stB.qiResult || stA.addRefResult != stB.addRefResult ||
            stA.releaseResult != stB.releaseResult || stA.acceptsType0 != stB.acceptsType0 ||
            stA.acceptsType3 != stB.acceptsType3 || stA.acceptNull != stB.acceptNull ||
            stA.acceptMismatch != stB.acceptMismatch || stA.acceptMatch != stB.acceptMatch ||
            stA.familyCallsMismatch != stB.familyCallsMismatch || stA.familyCallsMatch != stB.familyCallsMatch ||
            stA.toneA.proxyCalls != stB.toneA.proxyCalls || stA.toneB.proxyCalls != stB.toneB.proxyCalls) {
            ctx.Fail("case %zu (age=0x%x mode=%d): catalog/filter interaction mismatch", i, c.ages, c.mode);
        }
    }
}

DIFF_TEST(CASSystem_HairColorFilter, 0xb5b800)
{
    using AcceptFn = uint8_t(__thiscall *)(void *, void *);
    auto origAccept = ctx.Original<AcceptFn>(0xb5b800);
    void *entryVt[32]{};
    entryVt[17] = reinterpret_cast<void *>(&FakeEntryGetFamily);

    std::mt19937 rng(0xb5b800u);
    for (int i = 0; i < 64; ++i) {
        ++ctx.cases;
        const cas::SkinKey target{rng(), rng(), rng(), rng()};
        cas::cHairColorFilter filter(target);

        FakeSkinEntry entry{entryVt, {target.type, target.group, target.instance, target.resource}, 0};
        FakeSkinEntry entryCopy = entry;
        void *arg = &entry;
        void *argCopy = &entryCopy;
        if (i % 8 == 0) {
            arg = nullptr;
            argCopy = nullptr;
        } else if (i % 5 == 0) {
            entry.family.type ^= (1u << (i % 32));
            entryCopy.family = entry.family;
        } else if (i % 5 == 1) {
            entry.family.group ^= (1u << (i % 32));
            entryCopy.family = entry.family;
        } else if (i % 5 == 2) {
            entry.family.instance ^= (1u << (i % 32));
            entryCopy.family = entry.family;
        } else if (i % 5 == 3) {
            entry.family.resource ^= (1u << (i % 32));
            entryCopy.family = entry.family;
        }

        const uint8_t rA = origAccept(&filter, arg) & 0xff;
        const uint8_t rB = filter.Accept(reinterpret_cast<cas::cITSSkinEntryBase *>(argCopy)) ? 1u : 0u;
        if (rA != rB || entry.familyCalls != entryCopy.familyCalls) {
            ctx.Fail("case %d: Accept %u/%u familyCalls %u/%u", i, rB, rA, entryCopy.familyCalls, entry.familyCalls);
        }
    }
}
