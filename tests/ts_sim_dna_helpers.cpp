// Differential tests for the 6 cTSSimDNA / CAS genetics helper functions (lane 261215z):
//   0x4fdd30  nTSCASCore::SkinKeyToText
//   0x4fdcf0  nTSCASCore::SkinKeyToGZString
//   0x4f5cc0  nTSGenetics::DNAWeightedVector::Clear
//   0x4f5a10  nTSGenetics::DNAWeightedGene::ConstructCopy (copy constructor)
//   0xb5e910  nTSGenetics::GetGeneticsRandom
//   0xb5e590  nTSGenetics::ValidateOrPickSkinKey
#include "difftest.h"
#include "code_patch.h"
#include "free_recorder.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "cas/cTSSkinCatalog.h"
#include "gz/cIGZString.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "ts/cTSSimDNA.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using nTSGenetics::DNAResourceKey;
using nTSGenetics::DNAWeightedGene;
using nTSGenetics::DNAWeightedVector;

std::string RandomText(std::mt19937 &rng, size_t len)
{
    std::string s(len, '\0');
    for (size_t i = 0; i < len; ++i) {
        const uint32_t r = rng();
        if ((r & 31u) == 0)
            s[i] = '\0';
        else
            s[i] = static_cast<char>(32 + (r % 95));
    }
    return s;
}

// ---- 0x4fdd30: nTSCASCore::SkinKeyToText ----

DIFF_TEST(SkinKeyToText_MatchesOriginal, 0x4fdd30)
{
    svcfx::AllocatorScope allocator;
    auto original = ctx.Original<void(__thiscall *)(const uint32_t *, GZServiceString *)>(0x4fdd30);
    std::mt19937 rng(0x4fdd30);

    // Warm allocator service once so AllocationCounter measures steady-state net blocks.
    {
        GZServiceString warm;
        const uint32_t k[4] = {1, 2, 3, 4};
        nTSCASCore::SkinKeyToText(k, &warm);
    }

    const size_t initLens[] = {0, 7, 15, 16, 36, 64};
    for (int i = 0; i < 2000; ++i) {
        uint32_t words[4];
        if (i == 0) {
            words[0] = words[1] = words[2] = words[3] = 0;
        } else if (i == 1) {
            words[0] = words[1] = words[2] = words[3] = 0xffffffffu;
        } else if (i < 10) {
            words[0] = 0x00010203u << (i - 2);
            words[1] = 0x000a000bu;
            words[2] = 0x000c000du;
            words[3] = 0x0000000eu;
        } else {
            for (uint32_t &w : words) w = rng();
        }

        const std::string init(initLens[i % 6], static_cast<char>('a' + (i % 26)));

        GZServiceString origOut(init.c_str(), init.size());
        GZServiceString oursOut(init.c_str(), init.size());
        GZServiceString adapterOut(init.c_str(), init.size());

        int64_t origDelta = 0, oursDelta = 0;
        {
            difftest::AllocationCounter counter;
            original(words, &origOut);
            origDelta = counter.Blocks();
        }
        {
            difftest::AllocationCounter counter;
            nTSCASCore::SkinKeyToText(words, &oursOut);
            oursDelta = counter.Blocks();
        }

        nTSCASCore::SkinKeyFormatAdapters::ToText(words, nullptr, &adapterOut);

        if (origOut.size() != oursOut.size() || std::memcmp(origOut.c_str(), oursOut.c_str(), origOut.size() + 1) != 0) {
            ctx.Fail("SkinKeyToText mismatch at case %d: orig='%s' ours='%s'", i, origOut.c_str(), oursOut.c_str());
            return;
        }
        if (adapterOut != oursOut) {
            ctx.Fail("SkinKeyToText adapter mismatch at case %d", i);
            return;
        }
        if (origDelta != oursDelta) {
            ctx.Fail("SkinKeyToText alloc delta mismatch at case %d: orig=%lld ours=%lld", i, origDelta, oursDelta);
            return;
        }
    }
}

// ---- 0x4fdcf0: nTSCASCore::SkinKeyToGZString ----

namespace sk_gz {
struct FakeGZString {
    void **vt;
    std::string formatted;
    std::string fmtSeen;
    uint32_t argsSeen[6];
    uint32_t calls;
};
FakeGZString *__cdecl FakeSprintf(FakeGZString *self, const char *fmt, ...)
{
    ++self->calls;
    self->fmtSeen = fmt ? fmt : "<null>";
    va_list ap;
    va_start(ap, fmt);
    for (int i = 0; i < 6; ++i) self->argsSeen[i] = va_arg(ap, uint32_t);
    va_end(ap);
    char buf[128];
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    self->formatted = buf;
    return self;
}
} // namespace sk_gz

DIFF_TEST(SkinKeyToGZString_MatchesOriginal, 0x4fdcf0)
{
    auto original = ctx.Original<void(__thiscall *)(const uint32_t *, cIGZString *)>(0x4fdcf0);
    std::mt19937 rng(0x4fdcf0);

    void *fakeVt[34] = {};
    fakeVt[31] = reinterpret_cast<void *>(&sk_gz::FakeSprintf);

    for (int i = 0; i < 2000; ++i) {
        uint32_t words[4];
        if (i == 0) {
            words[0] = words[1] = words[2] = words[3] = 0;
        } else if (i == 1) {
            words[0] = words[1] = words[2] = words[3] = 0xffffffffu;
        } else {
            for (uint32_t &w : words) w = rng();
        }

        // 1. Recording fake cIGZString (checks exact format string and all 6 varargs).
        sk_gz::FakeGZString fa{fakeVt, {}, {}, {}, 0};
        sk_gz::FakeGZString fb{fakeVt, {}, {}, {}, 0};
        sk_gz::FakeGZString fc{fakeVt, {}, {}, {}, 0};
        original(words, reinterpret_cast<cIGZString *>(&fa));
        nTSCASCore::SkinKeyToGZString(words, reinterpret_cast<cIGZString *>(&fb));
        nTSCASCore::SkinKeyFormatAdapters::ToGZString(words, nullptr, reinterpret_cast<cIGZString *>(&fc));

        if (fa.calls != fb.calls || fa.fmtSeen != fb.fmtSeen || fa.formatted != fb.formatted ||
            std::memcmp(fa.argsSeen, fb.argsSeen, sizeof(fa.argsSeen)) != 0) {
            ctx.Fail("SkinKeyToGZString fake mismatch at case %d: orig='%s' ours='%s'", i, fa.formatted.c_str(),
                     fb.formatted.c_str());
            return;
        }
        if (fc.calls != fb.calls || fc.fmtSeen != fb.fmtSeen || fc.formatted != fb.formatted ||
            std::memcmp(fc.argsSeen, fb.argsSeen, sizeof(fc.argsSeen)) != 0) {
            ctx.Fail("SkinKeyToGZString adapter mismatch at case %d", i);
            return;
        }

        // 2. Real cRZString target.
        cRZString sa("initial-long-text-to-overwrite");
        cRZString sb("initial-long-text-to-overwrite");
        original(words, sa.AsInterface());
        nTSCASCore::SkinKeyToGZString(words, sb.AsInterface());
        if (sa.mString != sb.mString) {
            ctx.Fail("SkinKeyToGZString cRZString mismatch at case %d: orig='%s' ours='%s'", i, sa.ToChar(),
                     sb.ToChar());
            return;
        }
    }
}

// ---- 0x4f5a10: nTSGenetics::DNAWeightedGene copy constructor ----

DIFF_TEST(DNAWeightedGene_CopyConstruct, 0x4f5a10)
{
    auto original = ctx.Original<DNAWeightedGene *(__thiscall *)(DNAWeightedGene *, const DNAWeightedGene *)>(0x4f5a10);
    std::mt19937 rng(0x4f5a10);
    const size_t lens[] = {0, 1, 7, 15, 16, 17, 40};

    for (int i = 0; i < 2000; ++i) {
        DNAWeightedGene src;
        src.name.mString = RandomText(rng, lens[i % 7]);
        src.name.mRefCount = rng();
        src.value.mString = RandomText(rng, lens[(i / 7) % 7]);
        src.value.mRefCount = rng();
        src.weight = static_cast<int32_t>(rng());

        alignas(DNAWeightedGene) uint8_t bufA[sizeof(DNAWeightedGene)];
        alignas(DNAWeightedGene) uint8_t bufB[sizeof(DNAWeightedGene)];
        for (size_t k = 0; k < sizeof(bufA); ++k) {
            const uint8_t b = static_cast<uint8_t>(rng());
            bufA[k] = b;
            bufB[k] = b;
        }

        auto *dstA = reinterpret_cast<DNAWeightedGene *>(bufA);
        auto *dstB = reinterpret_cast<DNAWeightedGene *>(bufB);

        DNAWeightedGene *retA = nullptr;
        DNAWeightedGene *retB = nullptr;
        int64_t deltaA = 0, deltaB = 0;
        {
            difftest::AllocationCounter counter;
            retA = original(dstA, &src);
            deltaA = counter.Blocks();
        }
        {
            difftest::AllocationCounter counter;
            retB = dstB->ConstructCopy(&src);
            deltaB = counter.Blocks();
        }

        if (retA != dstA || retB != dstB) {
            ctx.Fail("CopyConstruct return pointer mismatch at case %d", i);
            return;
        }
        if (deltaA != deltaB) {
            ctx.Fail("CopyConstruct alloc delta mismatch at case %d: orig=%lld ours=%lld", i, deltaA, deltaB);
            return;
        }
        if (dstA->name.mString != dstB->name.mString || dstA->value.mString != dstB->value.mString ||
            dstA->name.mRefCount != dstB->name.mRefCount || dstA->value.mRefCount != dstB->value.mRefCount ||
            dstA->weight != dstB->weight) {
            ctx.Fail("CopyConstruct field mismatch at case %d", i);
            return;
        }
        // Verify vtables belong to their respective sides.
        if (dstA->name.VTableWordForBuilders() != cRZString::GameVTable() ||
            dstA->value.VTableWordForBuilders() != cRZString::GameVTable() ||
            dstB->name.VTableWordForBuilders() != cRZString::OwnVTable() ||
            dstB->value.VTableWordForBuilders() != cRZString::OwnVTable()) {
            ctx.Fail("CopyConstruct vtable mismatch at case %d", i);
            return;
        }

        dstA->~DNAWeightedGene();
        dstB->~DNAWeightedGene();
    }
}

// ---- 0x4f5cc0: nTSGenetics::DNAWeightedVector::Clear ----

DIFF_TEST(DNAWeightedVector_Clear, 0x4f5cc0)
{
    svcfx::AllocatorScope allocator;
    auto original = ctx.Original<void(__thiscall *)(DNAWeightedVector *)>(0x4f5cc0);
    std::mt19937 rng(0x4f5cc0);
    const size_t lens[] = {0, 5, 15, 16, 33};

    for (int i = 0; i < 1000; ++i) {
        const uint32_t cap = (i % 5 == 0) ? 0u : (1u + (rng() % 6u));
        const uint32_t count = cap ? (rng() % (cap + 1u)) : 0u;

        std::vector<std::string> names(count), values(count);
        std::vector<int32_t> weights(count);
        for (uint32_t j = 0; j < count; ++j) {
            names[j] = RandomText(rng, lens[rng() % 5]);
            values[j] = RandomText(rng, lens[rng() % 5]);
            weights[j] = static_cast<int32_t>(rng());
        }

        auto buildVec = [&](DNAWeightedVector &v) {
            if (cap == 0) {
                v = {nullptr, nullptr, nullptr};
                return;
            }
            auto *mem = static_cast<DNAWeightedGene *>(
                GZServiceAllocator<DNAWeightedGene>().allocate(cap));
            for (uint32_t j = 0; j < count; ++j) {
                ::new (mem + j) DNAWeightedGene();
                mem[j].name.mString = names[j];
                mem[j].value.mString = values[j];
                mem[j].weight = weights[j];
            }
            v.begin = mem;
            v.end = mem + count;
            v.capacity = mem + cap;
        };

        DNAWeightedVector va{}, vb{};
        buildVec(va);
        buildVec(vb);

        int64_t deltaA = 0, deltaB = 0;
        {
            difftest::AllocationCounter counter;
            original(&va);
            deltaA = counter.Blocks();
        }
        {
            difftest::AllocationCounter counter;
            vb.Clear();
            deltaB = counter.Blocks();
        }

        if (va.begin != nullptr || va.end != nullptr || va.capacity != nullptr ||
            vb.begin != nullptr || vb.end != nullptr || vb.capacity != nullptr) {
            ctx.Fail("DNAWeightedVector::Clear left non-null pointers at case %d", i);
            return;
        }
        if (deltaA != deltaB) {
            ctx.Fail("DNAWeightedVector::Clear alloc delta mismatch at case %d: orig=%lld ours=%lld", i, deltaA, deltaB);
            return;
        }
    }
}

// ---- 0xb5e910: nTSGenetics::GetGeneticsRandom ----

namespace gen_rng {
uint32_t gFixedClock = 0;
long __cdecl FakeImageClock() { return static_cast<long>(gFixedClock); }
cRZRandom *__fastcall FakeConstruct(cRZRandom *self, void *, uint32_t seed) { return self->Construct(seed); }
uint32_t FakeClockOverride(int, uint32_t site)
{
    if (site == 0xb5e974) return gFixedClock;
    return 0x12345678u;
}
} // namespace gen_rng

DIFF_TEST(GetGeneticsRandom_MatchesOriginal, 0xb5e910)
{
    auto original = ctx.Original<cRZRandom *(__cdecl *)()>(0xb5e910);
    auto **origSlot = ctx.image.At<cRZRandom *>(0x10fc544);
    cRZRandom *savedOrig = *origSlot;
    cRZRandom *savedOurs = nTSGenetics::GeneticsRandomSlot();
    auto savedOverride = gRZRandomClockSeedOverride;

    // 0x1b8bc8 (cRZRandom::cRZRandom) is already verified; route the image's call to ours so
    // UINT32_MAX uses gRZRandomClockSeedOverride instead of the uninitialized image's CRT time()/clock().
    shape::CodePatch ctorPatch(0x1b8bc8u, reinterpret_cast<const void *>(&gen_rng::FakeConstruct));
    shape::CodePatch clockPatch(0x1ba00bu, reinterpret_cast<const void *>(&gen_rng::FakeImageClock));
    gRZRandomClockSeedOverride = &gen_rng::FakeClockOverride;

    std::mt19937 rng(0xb5e910);
    for (int i = 0; i < 200; ++i) {
        gen_rng::gFixedClock = (i == 0) ? 0u : (i == 1 ? 0x7fffffffu : rng());
        *origSlot = nullptr;
        nTSGenetics::GeneticsRandomSlot() = nullptr;

        cRZRandom *ra = original();
        cRZRandom *rb = nTSGenetics::GetGeneticsRandom();
        if (!ra || !rb) {
            ctx.Fail("GetGeneticsRandom returned null at case %d", i);
            break;
        }
        if (ra->mIntegerSeed != rb->mIntegerSeed || ra->mRealSeed != rb->mRealSeed || ra->mUnknown != rb->mUnknown) {
            ctx.Fail("GetGeneticsRandom cold state mismatch at case %d: orig=(%u,%d,%u) ours=(%u,%d,%u)",
                     i, ra->mIntegerSeed, ra->mRealSeed, ra->mUnknown, rb->mIntegerSeed, rb->mRealSeed, rb->mUnknown);
            break;
        }

        // Warm call must return the exact same pointer without reseeding.
        gen_rng::gFixedClock ^= 0x55555555u;
        cRZRandom *ra2 = original();
        cRZRandom *rb2 = nTSGenetics::GetGeneticsRandom();
        if (ra2 != ra || rb2 != rb) {
            ctx.Fail("GetGeneticsRandom warm call changed pointer at case %d", i);
            break;
        }
        if (ra2->RandomUint32Uniform(1000) != rb2->RandomUint32Uniform(1000)) {
            ctx.Fail("GetGeneticsRandom draw mismatch at case %d", i);
            break;
        }

        ::operator delete(ra, 0x18);
        ::operator delete(rb, 0x18);
    }

    *origSlot = savedOrig;
    nTSGenetics::GeneticsRandomSlot() = savedOurs;
    gRZRandomClockSeedOverride = savedOverride;
}

// ---- 0xb5e590: nTSGenetics::ValidateOrPickSkinKey ----

namespace skin_pick {

struct FakeProps {
    void **vt;
    uint32_t id;
    uint8_t flags[4];
    uint32_t callIdx;
};
struct FakeEntry {
    void **vt;
    uint32_t id;
    FakeProps *props;
    DNAResourceKey skinKey;
    DNAResourceKey skinKey2; // returned on second GetSkinKey call to verify re-read
    DNAResourceKey baseKey;
    uint32_t keyCalls;
};
struct FakeCatalog {
    void **vt;
};

std::vector<uint32_t> gTrace;
std::vector<FakeEntry *> gFirstEntries;
std::vector<FakeEntry *> gSecondEntries;
uint32_t gFindCalls = 0;

uint8_t __fastcall PropsGetFlags(FakeProps *self, void *)
{
    const uint8_t v = self->flags[self->callIdx & 3u];
    ++self->callIdx;
    gTrace.push_back(0x1000u + self->id);
    gTrace.push_back(v);
    return v;
}
void *__fastcall EntryGetProperties(FakeEntry *self, void *)
{
    gTrace.push_back(0x2000u + self->id);
    return self->props;
}
const void *__fastcall EntryGetSkinKey(FakeEntry *self, void *)
{
    gTrace.push_back(0x3000u + self->id);
    ++self->keyCalls;
    return (self->keyCalls == 1) ? &self->skinKey : &self->skinKey2;
}
const void *__fastcall EntryGetBaseSkinKey(FakeEntry *self, void *)
{
    gTrace.push_back(0x4000u + self->id);
    return &self->baseKey;
}
void __fastcall CatalogFindType3(FakeCatalog *, void *, nTSCASCore::SkinPtrVector *out, uint8_t ages, uint8_t genders,
                                 uint8_t flags, uint32_t mask25, const nTSCASCore::SkinKey *key)
{
    gTrace.push_back(0x5000u + gFindCalls);
    gTrace.push_back(ages);
    gTrace.push_back(genders);
    gTrace.push_back(flags);
    gTrace.push_back(mask25);
    gTrace.push_back(key ? 1u : 0u);
    out->clear();
    const auto &src = (gFindCalls == 0) ? gFirstEntries : gSecondEntries;
    for (FakeEntry *e : src) out->push_back(e);
    ++gFindCalls;
}

} // namespace skin_pick

DIFF_TEST(ValidateOrPickSkinKey_MatchesOriginal, 0xb5e590)
{
    svcfx::AllocatorScope allocator;
    auto original = ctx.Original<DNAResourceKey *(__cdecl *)(DNAResourceKey *, uint32_t, uint32_t, const DNAResourceKey *)>(0xb5e590);

    void *catalogVt[48] = {};
    catalogVt[17] = reinterpret_cast<void *>(&skin_pick::CatalogFindType3);
    skin_pick::FakeCatalog catalog{catalogVt};

    void *entryVt[8] = {};
    entryVt[3] = reinterpret_cast<void *>(&skin_pick::EntryGetProperties);
    entryVt[4] = reinterpret_cast<void *>(&skin_pick::EntryGetSkinKey);
    entryVt[5] = reinterpret_cast<void *>(&skin_pick::EntryGetBaseSkinKey);

    void *propsVt[26] = {};
    propsVt[25] = reinterpret_cast<void *>(&skin_pick::PropsGetFlags);

    // Install fake catalog in cached service cell 0x10faf74.
    void **catalogCell = ctx.image.At<void *>(0x10faf74);
    void *savedCatalog = *catalogCell;
    *catalogCell = &catalog;

    // Install deterministic cRZRandom instances in both original and our genetics RNG slots.
    cRZRandom **origRngSlot = ctx.image.At<cRZRandom *>(0x10fc544);
    cRZRandom *savedOrigRng = *origRngSlot;
    cRZRandom *savedOursRng = nTSGenetics::GeneticsRandomSlot();
    cRZRandom origRng{}, oursRng{};
    *origRngSlot = &origRng;
    nTSGenetics::GeneticsRandomSlot() = &oursRng;

    const DNAResourceKey kSentinel{{5, 0, 0, 0}};
    skin_pick::gTrace.reserve(4096);
    skin_pick::gFirstEntries.reserve(16);
    skin_pick::gSecondEntries.reserve(16);
    std::mt19937 rng(0xb5e590);

    for (int i = 0; i < 2000; ++i) {
        // Build 0..5 entries for first query and 0..4 entries for second query.
        skin_pick::FakeProps propsPool[9]{};
        skin_pick::FakeEntry entriesPool[9]{};
        const uint8_t flagChoices[] = {0x00, 0x01, 0x02, 0x03, 0xfe, 0xff};

        const uint32_t n1 = (i % 11 == 0) ? 0u : (1u + (rng() % 5u));
        const uint32_t n2 = (i % 7 == 0) ? 0u : (1u + (rng() % 4u));
        const bool allFlaggedCase = (i % 9 == 0);

        for (uint32_t k = 0; k < n1 + n2; ++k) {
            propsPool[k].vt = propsVt;
            propsPool[k].id = k;
            for (int f = 0; f < 4; ++f) {
                uint8_t fl = flagChoices[rng() % 6];
                if (allFlaggedCase && k < n1) fl |= 1u;
                propsPool[k].flags[f] = fl;
            }
            // Ensure at least one unflagged entry when not testing allFlaggedCase, so the RNG retry loop terminates.
            if (!allFlaggedCase && k == 0 && n1 > 0) {
                for (int f = 0; f < 4; ++f) propsPool[k].flags[f] &= ~1u;
            }
            entriesPool[k].vt = entryVt;
            entriesPool[k].id = k;
            entriesPool[k].props = &propsPool[k];
            for (int w = 0; w < 4; ++w) {
                entriesPool[k].skinKey.words[w] = rng();
                entriesPool[k].skinKey2.words[w] = rng();
                entriesPool[k].baseKey.words[w] = rng();
            }
        }

        // Choose ages, genders, and input key to hit all branches.
        uint32_t ages = (i % 13 == 0) ? 0x10u : ((i % 13 == 1) ? 0x110u : (rng() & 0xffu));
        uint32_t genders = rng() & 0xffu;
        DNAResourceKey reqKey{};
        const int mode = i % 5;
        if (mode == 0 && n1 > 0) {
            // Request an entry from first query.
            reqKey = entriesPool[rng() % n1].skinKey;
        } else if (mode == 1) {
            // Request the sentinel key (triggers random pick or empty fallback).
            reqKey = kSentinel;
        } else if (mode == 2 && n2 > 0) {
            // Request an entry from second query.
            reqKey = entriesPool[n1 + (rng() % n2)].skinKey;
        } else {
            for (uint32_t &w : reqKey.words) w = rng();
        }

        const uint32_t seed = rng();
        auto runSide = [&](bool ours, DNAResourceKey &outKey, std::vector<uint32_t> &traceOut, int64_t &allocDelta,
                           uint32_t &rngEndSeed) {
            skin_pick::gTrace.clear();
            skin_pick::gFindCalls = 0;
            skin_pick::gFirstEntries.clear();
            skin_pick::gSecondEntries.clear();
            for (uint32_t k = 0; k < n1 + n2; ++k) {
                propsPool[k].callIdx = 0;
                entriesPool[k].keyCalls = 0;
            }
            for (uint32_t k = 0; k < n1; ++k) skin_pick::gFirstEntries.push_back(&entriesPool[k]);
            for (uint32_t k = 0; k < n2; ++k) skin_pick::gSecondEntries.push_back(&entriesPool[n1 + k]);

            if (ours)
                oursRng.Construct(seed);
            else
                origRng.Construct(seed);

            outKey = {{0xdeadbeefu, 0xdeadbeefu, 0xdeadbeefu, 0xdeadbeefu}};
            DNAResourceKey *ret = nullptr;
            {
                difftest::AllocationCounter counter;
                ret = ours ? nTSGenetics::ValidateOrPickSkinKey(&outKey, ages, genders, &reqKey)
                           : original(&outKey, ages, genders, &reqKey);
                allocDelta = counter.Blocks();
            }
            if (ret != &outKey) ctx.Fail("ValidateOrPickSkinKey return pointer mismatch at case %d", i);
            traceOut = skin_pick::gTrace;
            rngEndSeed = ours ? oursRng.mIntegerSeed : origRng.mIntegerSeed;
        };

        DNAResourceKey outA{}, outB{};
        std::vector<uint32_t> traceA, traceB;
        int64_t deltaA = 0, deltaB = 0;
        uint32_t rngA = 0, rngB = 0;

        runSide(false, outA, traceA, deltaA, rngA);
        runSide(true, outB, traceB, deltaB, rngB);

        if (std::memcmp(&outA, &outB, sizeof(outA)) != 0) {
            ctx.Fail("ValidateOrPickSkinKey output mismatch at case %d (mode=%d ages=%#x)", i, mode, ages);
            break;
        }
        if (traceA != traceB) {
            ctx.Fail("ValidateOrPickSkinKey call trace mismatch at case %d (orig=%zu ours=%zu)",
                     i, traceA.size(), traceB.size());
            break;
        }
        if (rngA != rngB) {
            ctx.Fail("ValidateOrPickSkinKey RNG end seed mismatch at case %d: orig=%u ours=%u", i, rngA, rngB);
            break;
        }
        if (deltaA != 0 || deltaB != 0) {
            ctx.Fail("ValidateOrPickSkinKey leaked blocks at case %d: orig=%lld ours=%lld", i, deltaA, deltaB);
            break;
        }
    }

    *catalogCell = savedCatalog;
    *origRngSlot = savedOrigRng;
    nTSGenetics::GeneticsRandomSlot() = savedOursRng;
}

} // namespace
