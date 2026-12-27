// Differential tests for the Uber channels' construction side (src/sg/cChannelUber.cpp, lane 261117s, row AN-2f): the
// base constructor 0xa26250, the Q / XYZ / Attribute constructors, their pools and their factories.
// Fixture: tests/anim_channels_fixture.h (operator new / delete / delete[] on both sides, the cChannelData pool and the
// F1-F4 cells saved). This file also saves the XYZ and Q type cells and the three class pools.
//
// The channel types are face fakes (kTA for F1, kTB for the derived type) reached through fake singleton parts (the
// part's vbtable word 2 leads to the face fake); Count (slot 1) and ByteSize (slot 2) answer value[1] / value[2]. The
// cChannelData objects are real ones (the image's on the original side, ours on ours) from the cChannelData pool, whose
// blocks come from gArena (RZMemory::Malloc stood in on both sides; each Malloc takes the next region). A throw is made
// at a chosen operator new: the type singleton's (its cell null) or the data's values (SetType's operator new[]), in the
// base's step or in the derived class's.
#include "anim_channels_fixture.h"
#include "rz/RZMemory.h"
#include "sg/AnimChannels.h"
#include "sg/cChannelData.h"
#include "vt_pairs.h"

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned { kTA = 0, kTAU, kTB, kTBU, kOld, kOldU };

constexpr uint32_t kDataElement = 0x10632a8, kDataBlock = 0x10632ac, kDataBlocks = 0x10632b0, kDataFree = 0x10632b4;
constexpr uint32_t kCellF1 = 0x10f5b60, kCellXyz = 0x10f5b74, kCellQ = 0x10f5b88;
constexpr uint32_t kPools[3] = {0x1064be8, 0x1064ed8, 0x10651c8}; // Q, XYZ, Attribute: element, block, blocks, free
constexpr uint32_t kExtra[] = {kCellXyz, kCellQ, 0x1064be8, 0x1064bec, 0x1064bf0, 0x1064bf4, 0x1064ed8, 0x1064edc,
                               0x1064ee0, 0x1064ee4, 0x10651c8, 0x10651cc, 0x10651d0, 0x10651d4};

// Four Malloc regions of 0x600 from +0x100 (a pool test's one block may run to +0x1910), the popped data elements
// (+0x2000, +0x2100) and a popped class element (+0x2400; a pool test's at +0x40).
alignas(16) uint8_t gArena[0x3000];
alignas(16) uint8_t gObj[0x170];
unsigned gMallocs = 0;

uint32_t &Global(uint32_t rva) { return *GameAddress<uint32_t>(rva); }

struct ExtraSaved {
    uint32_t words[std::size(kExtra)];
    ExtraSaved()
    {
        for (size_t i = 0; i < std::size(kExtra); ++i) words[i] = Global(kExtra[i]);
    }
    ~ExtraSaved()
    {
        for (size_t i = 0; i < std::size(kExtra); ++i) Global(kExtra[i]) = words[i];
    }
};

void *__cdecl ArenaMalloc(uint32_t bytes)
{
    Ev(evMalloc), Ev(bytes);
    return gArena + 0x100 + 0x600 * (gMallocs++ % 4);
}

void Fill(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}

// The cChannelData pool: popped (an element at gArena + 0x2000..) or refilled (a block of 1-12 elements).
void DataPool(std::mt19937 &rng, bool refill)
{
    Global(kDataElement) = 0x2c;
    Global(kDataBlock) = 0x2c * (1 + rng() % 12) + (rng() % 2 ? rng() % 0x2c : 0);
    Global(kDataBlocks) = rng();
    // Popped: a chain of one or two elements (the derived classes take a second data object), then empty.
    uint8_t *const first = gArena + 0x2000 + rng() % 0x10 * 4, *const second = gArena + 0x2100 + rng() % 0x10 * 4;
    Put(second, 0u);
    Put(first, rng() % 2 ? P(second) : 0u);
    Global(kDataFree) = refill ? 0 : P(first);
}

// The type faces and the fake singleton parts (vbtable word 2 to the face) in the cells of F1 and the derived type.
struct FakePart {
    const int32_t *vbptr;
};
FakePart gParts[2];
int32_t gPartVbt[2][3];

void Fakes(std::mt19937 &rng)
{
    StartSide();
    gMallocs = 0;
    svcfx::AddRange(gArena, sizeof(gArena), 0x0a000000);
    svcfx::AddRange(gObj, sizeof(gObj), 0x0b000000);
    for (unsigned face : {kTA, kTB, kOld}) {
        fwfx::VirtualBaseFace(face, face + 1);
        F(face).Set(1, "", 0u, &Answer<1>);
        F(face).Set(2, "", 0u, &Answer<2>);
        const uint32_t count = rng() % 9;
        F(face).value[1] = count;
        F(face).value[2] = count * 4 - (count ? rng() % 4 : 0);
    }
    for (int k = 0; k < 2; ++k) {
        gPartVbt[k][0] = gPartVbt[k][1] = 0;
        gPartVbt[k][2] = int32_t(P(&F(k ? kTB : kTA)) - P(&gParts[k]));
        gParts[k].vbptr = gPartVbt[k];
    }
}

void Refs(Blob &b)
{
    for (unsigned f : {kTAU, kTBU, kOldU}) b.push_back(uint32_t(F(f).refs));
}

// The arena's words as laid (SnapArena, just before the call): a word the body left alone is filler and compares raw.
uint32_t gArenaLaid[sizeof(gArena) / 4];
void SnapArena() { normwords::SnapLaid(gArenaLaid, gArena, sizeof(gArena)); }

// The arena's words, a values pointer the body stored (a block of the operator new stub) as its block index.
void Arena(Blob &b)
{
    for (size_t i = 0; i < sizeof(gArena); i += 4) {
        uint32_t w;
        std::memcpy(&w, gArena + i, 4);
        b.push_back(normwords::StoredBlock(w, gArenaLaid[i / 4], 0xb10c0000u,
                                           [](uint32_t v) { return BlockIndex(reinterpret_cast<void *>(uintptr_t(v))); }));
    }
}

void Globals(Blob &b)
{
    for (uint32_t rva : {kDataElement, kDataBlock, kDataBlocks, kDataFree, kCellF1, kCellXyz, kCellQ}) b.push_back(Global(rva));
    for (uint32_t pool : kPools)
        for (uint32_t i = 0; i < 16; i += 4) b.push_back(Global(pool + i));
}

// What fails: nothing, the base's type singleton (F1 cell null, new 1), the base's values (new 1), the derived type's
// singleton (its cell null, new 2) or the derived data's values (new 2).
enum Failure { kNone, kBaseType, kBaseValues, kDerivedType, kDerivedValues };

// Kind 0 the base, 1 Q, 2 XYZ, 3 Attribute.
constexpr uint32_t kDerivedCell[4] = {0, kCellQ, kCellXyz, 0};
constexpr uint32_t kSizes[4] = {cChannelUber::kSize, cChannelUberQ::kSize, cChannelUberXYZ::kSize, cChannelUberAttribute::kSize};

Failure PickFailure(std::mt19937 &rng, int kind)
{
    const bool derived = kind == 1 || kind == 2;
    const unsigned pick = rng() % 8;
    if (pick < 3) return kNone;
    if (pick < 5 || !derived) return pick % 2 ? kBaseType : kBaseValues;
    return pick % 2 ? kDerivedType : kDerivedValues;
}

void Arm(Failure failure, int kind)
{
    Global(kCellF1) = failure == kBaseType ? 0 : P(&gParts[0]);
    if (kDerivedCell[kind]) Global(kDerivedCell[kind]) = failure == kDerivedType ? 0 : P(&gParts[1]);
    gFailAt = failure == kNone ? 0 : failure == kBaseType || failure == kBaseValues ? 1 : 2;
}

// ---- the constructors ----
void TestConstruct(difftest::Context &ctx, int kind)
{
    using Fn = void *(__thiscall *)(void *);
    static constexpr uint32_t rvas[4] = {0xa26250, 0x9eed10, 0x9efd50, 0x9f0870};
    void *const ours[4] = {const_cast<uint8_t *>(&AN_cChannelUber_Constructor),
                           const_cast<uint8_t *>(&AN_cChannelUberQ_Constructor),
                           const_cast<uint8_t *>(&AN_cChannelUberXYZ_Constructor),
                           const_cast<uint8_t *>(&AN_cChannelUberAttribute_Constructor)};
    const Fn fns[2] = {ctx.Original<Fn>(rvas[kind]), reinterpret_cast<Fn>(ours[kind])};
    Scope scope;
    ExtraSaved extra;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &ArenaMalloc};
    static const char *const names[] = {"constructed", "base type throws", "base values throw", "data popped", "data refilled"};
    static const char *const derivedNames[] = {"derived type throws", "derived values throw"};
    Paths<std::size(names)> paths{names};
    Paths<std::size(derivedNames)> derivedPaths{derivedNames};
    const bool derived = kind == 1 || kind == 2;
    for (uint32_t seed = 0; seed < 900; ++seed) {
        std::mt19937 rng(seed * 4 + uint32_t(kind));
        const Failure failure = PickFailure(rng, kind);
        const bool refill = rng() % 2;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 13 + 5);
            Fill(fill, gArena, sizeof(gArena));
            Fill(fill, gObj, sizeof(gObj));
            DataPool(fill, refill);
            Fakes(fill);
            Arm(failure, kind);
            SnapArena();
            Blob &b = outcome[side];
            void *result = nullptr;
            b.push_back(uint32_t(Ended([&] { result = fns[side](gObj); })));
            b.push_back(result == gObj);
            if (side == 1) {
                uint32_t word;
                std::memcpy(&word, gObj, sizeof(word));
                word = vtpair::ToGame(word);
                std::memcpy(gObj, &word, sizeof(word));
            }
            Words(b, gObj, sizeof(gObj));
            Globals(b);
            Arena(b);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            Refs(b);
            EndSide(b);
        }
        if (failure <= kBaseValues) paths.Hit(size_t(failure));
        else derivedPaths.Hit(size_t(failure - kDerivedType));
        paths.Hit(refill ? 4 : 3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "construct", seed)) return;
    }
    paths.Check(ctx, "construct");
    if (derived) derivedPaths.Check(ctx, "construct (derived step)");
}

// ---- the pools ----
void TestPoolAlloc(difftest::Context &ctx, int pool)
{
    using Fn = void *(__cdecl *)(uint32_t);
    static constexpr uint32_t rvas[3] = {0x9ef030, 0x9efee0, 0x9f0970};
    const Fn ours[3] = {&cChannelUberQ::PoolAlloc, &cChannelUberXYZ::PoolAlloc, &cChannelUberAttribute::PoolAlloc};
    const Fn fns[2] = {ctx.Original<Fn>(rvas[pool]), ours[pool]};
    Scope scope;
    ExtraSaved extra;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &ArenaMalloc};
    static const char *const names[] = {"popped", "refilled", "one element", "a short block", "several"};
    Paths<std::size(names)> paths{names};
    const uint32_t base = kPools[pool];
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed * 3 + uint32_t(pool));
        const bool refill = rng() % 2;
        // The element size: the class's or another (a multiple of 4, 4-0x200); the count 1-20 and a remainder.
        const uint32_t element = rng() % 3 ? kSizes[pool + 1] : 4 * (1 + rng() % 0x80);
        const uint32_t count = rng() % 4 == 0 ? 1 : 1 + rng() % std::min<uint32_t>(20, 0x1600 / element);
        const uint32_t block = count * element + (rng() % 2 ? rng() % element : 0);
        const uint32_t head = rng() % 0x40 * 4;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 11 + 3);
            Fill(fill, gArena, sizeof(gArena));
            StartSide();
            gMallocs = 0;
            Global(base) = element;
            Global(base + 4) = block;
            Global(base + 8) = fill();
            Global(base + 12) = refill ? 0 : P(gArena + 0x40 + head);
            Blob &b = outcome[side];
            b.push_back(P(fns[side](kSizes[pool + 1])));
            Globals(b);
            Words(b, gArena, sizeof(gArena));
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        paths.Hit(refill ? 1 : 0);
        if (refill) paths.Hit(count == 1 ? 2 : 4);
        if (refill && block < element * 2) paths.Hit(3);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "pool alloc", seed)) return;
    }
    paths.Check(ctx, "pool alloc");
}

// ---- the factories: the object from the class's pool (popped or refilled), constructed, or a throw that gives the
// block back ----
void TestCreate(difftest::Context &ctx, int kind)
{
    using Fn = void *(__cdecl *)();
    static constexpr uint32_t rvas[4] = {0, 0x9efca0, 0x9f07d0, 0x9f0c00};
    const Fn ours[4] = {nullptr, reinterpret_cast<Fn>(&cChannelUberQ::Create), reinterpret_cast<Fn>(&cChannelUberXYZ::Create),
                        reinterpret_cast<Fn>(&cChannelUberAttribute::Create)};
    const Fn fns[2] = {ctx.Original<Fn>(rvas[kind]), ours[kind]};
    Scope scope;
    ExtraSaved extra;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &ArenaMalloc};
    static const char *const names[] = {"created", "base throws", "class popped", "class refilled"};
    static const char *const derivedNames[] = {"derived throws"};
    Paths<std::size(names)> paths{names};
    Paths<std::size(derivedNames)> derivedPaths{derivedNames};
    const uint32_t base = kPools[kind - 1];
    const bool derived = kind != 3;
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed * 5 + uint32_t(kind));
        const Failure failure = PickFailure(rng, kind);
        const bool refill = rng() % 2, dataRefill = rng() % 2;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 17 + 9);
            Fill(fill, gArena, sizeof(gArena));
            DataPool(fill, dataRefill);
            Global(base) = kSizes[kind];
            Global(base + 4) = kSizes[kind] * (1 + fill() % 4);
            Global(base + 8) = fill();
            uint8_t *const element = gArena + 0x2400 + fill() % 0x10 * 4;
            Put(element, 0u);
            Global(base + 12) = refill ? 0 : P(element);
            Fakes(fill);
            Arm(failure, kind);
            SnapArena();
            Blob &b = outcome[side];
            void *result = nullptr;
            b.push_back(uint32_t(Ended([&] { result = fns[side](); })));
            b.push_back(P(result));
            Globals(b);
            Arena(b);
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            Refs(b);
            EndSide(b);
        }
        if (failure == kNone || failure == kBaseType || failure == kBaseValues) paths.Hit(failure == kNone ? 0 : 1);
        else derivedPaths.Hit(0);
        paths.Hit(refill ? 3 : 2);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "create", seed)) return;
    }
    paths.Check(ctx, "create");
    if (derived) derivedPaths.Check(ctx, "create (derived step)");
}

} // namespace

DIFF_TEST(AnimChannels_Uber_Construct, 0xa26250) { TestConstruct(ctx, 0); }
DIFF_TEST(AnimChannels_UberQ_Construct, 0x9eed10) { TestConstruct(ctx, 1); }
DIFF_TEST(AnimChannels_UberXYZ_Construct, 0x9efd50) { TestConstruct(ctx, 2); }
DIFF_TEST(AnimChannels_UberAttribute_Construct, 0x9f0870) { TestConstruct(ctx, 3); }
DIFF_TEST(AnimChannels_UberQ_PoolAlloc, 0x9ef030) { TestPoolAlloc(ctx, 0); }
DIFF_TEST(AnimChannels_UberXYZ_PoolAlloc, 0x9efee0) { TestPoolAlloc(ctx, 1); }
DIFF_TEST(AnimChannels_UberAttribute_PoolAlloc, 0x9f0970) { TestPoolAlloc(ctx, 2); }
DIFF_TEST(AnimChannels_UberQ_Create, 0x9efca0) { TestCreate(ctx, 1); }
DIFF_TEST(AnimChannels_UberXYZ_Create, 0x9f07d0) { TestCreate(ctx, 2); }
DIFF_TEST(AnimChannels_UberAttribute_Create, 0x9f0c00) { TestCreate(ctx, 3); }

// 0xa26750: cChannelUber::SetFunction (detaches old function's back-link, swaps counted ref14_, attaches new back-link).
DIFF_TEST(AnimChannels_Uber_SetFunction, 0xa26750)
{
    struct FakeFunc;
    struct LogEntry {
        uint8_t op; // 1=SetLink, 2=AddRef, 3=Release
        uint8_t which;
        uint8_t argKind; // 0=null, 1=uber, 2=other
        uint8_t ref14State; // 0=null, 1=A, 2=B
    };
    struct State {
        std::vector<LogEntry> log;
        cChannelUber *uber = nullptr;
        FakeFunc *a = nullptr;
        FakeFunc *b = nullptr;
        bool reenterClear = false;
        uint8_t Classify(void *p) const
        {
            if (!p) return 0;
            if (p == a) return 1;
            if (p == b) return 2;
            return 3;
        }
    };
    static State st;
    struct FakeUnk {
        void *const *vtable;
        uint8_t id;
        int32_t refs;
    };
    struct FakeFunc {
        void *const *vtable;
        const int32_t *vbptr;
        int32_t vbtable[2];
        uint8_t id;
        FakeUnk unk;
    };
    struct Callbacks {
        static void __fastcall SetLink(FakeFunc *self, void *, void *link)
        {
            const uint8_t argKind = link == nullptr ? 0 : (link == st.uber ? 1 : 2);
            st.log.push_back({1, self->id, argKind, st.Classify(st.uber->ref14_)});
            if (link == nullptr && st.reenterClear) st.uber->ref14_ = nullptr;
        }
        static uint32_t __fastcall AddRef(FakeUnk *self, void *)
        {
            st.log.push_back({2, self->id, 0, st.Classify(st.uber->ref14_)});
            return uint32_t(++self->refs);
        }
        static uint32_t __fastcall Release(FakeUnk *self, void *)
        {
            st.log.push_back({3, self->id, 0, st.Classify(st.uber->ref14_)});
            return uint32_t(--self->refs);
        }
    };
    void *funcVt[10] = {};
    void *unkVt[3] = {};
    funcVt[6] = reinterpret_cast<void *>(&Callbacks::SetLink);
    unkVt[1] = reinterpret_cast<void *>(&Callbacks::AddRef);
    unkVt[2] = reinterpret_cast<void *>(&Callbacks::Release);

    auto initFunc = [&](FakeFunc &f, uint8_t id) {
        std::memset(&f, 0, sizeof(f));
        f.vtable = funcVt;
        f.vbptr = f.vbtable;
        f.vbtable[0] = -4;
        f.vbtable[1] = int32_t(reinterpret_cast<uint8_t *>(&f.unk) - reinterpret_cast<uint8_t *>(&f.vbptr));
        f.id = id;
        f.unk.vtable = unkVt;
        f.unk.id = id;
        f.unk.refs = 10;
    };

    using OrigFn = void(__thiscall *)(cChannelUber *, void *);
    const OrigFn origFn = ctx.Original<OrigFn>(0xa26750);

    for (int initIdx = 0; initIdx < 3; ++initIdx) {
        for (int argIdx = 0; argIdx < 3; ++argIdx) {
            for (int reenter = 0; reenter < 2; ++reenter) {
                std::vector<LogEntry> logs[2];
                uint8_t finalRef[2] = {};
                int32_t refsA[2] = {}, refsB[2] = {};
                for (int side = 0; side < 2; ++side) {
                    alignas(cChannelUber) uint8_t uberBuf[sizeof(cChannelUber)];
                    std::memset(uberBuf, 0, sizeof(uberBuf));
                    auto *const uber = reinterpret_cast<cChannelUber *>(uberBuf);
                    FakeFunc fa, fb;
                    initFunc(fa, 1);
                    initFunc(fb, 2);
                    st.log.clear();
                    st.uber = uber;
                    st.a = &fa;
                    st.b = &fb;
                    st.reenterClear = (reenter != 0);
                    uber->ref14_ = initIdx == 0 ? nullptr : (initIdx == 1 ? &fa : &fb);
                    void *const arg = argIdx == 0 ? nullptr : (argIdx == 1 ? &fa : &fb);
                    if (side == 0) origFn(uber, arg);
                    else cChannelUberAdapters::SetFunction(uber, nullptr,
                                                           reinterpret_cast<nGZSceneDBAnim::cIChannelFunction *>(arg));
                    logs[side] = st.log;
                    finalRef[side] = st.Classify(uber->ref14_);
                    refsA[side] = fa.unk.refs;
                    refsB[side] = fb.unk.refs;
                }
                ++ctx.cases;
                if (finalRef[0] != finalRef[1] || refsA[0] != refsA[1] || refsB[0] != refsB[1] ||
                    logs[0].size() != logs[1].size() ||
                    (!logs[0].empty() &&
                     std::memcmp(logs[0].data(), logs[1].data(), logs[0].size() * sizeof(LogEntry)) != 0)) {
                    ctx.Fail("SetFunction mismatch init=%d arg=%d reenter=%d", initIdx, argIdx, reenter);
                    return;
                }
            }
        }
    }
}
