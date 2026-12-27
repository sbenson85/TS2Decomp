// Differential tests for cTSSliceImposterCreator (src/sg/cTSSliceImposterCreator.h, lane 261129n, scout lane C): the
// constructor 0xb51100, destructor 0xb51300 and deleting destructor 0xb51410; the slice heights (SliceHeight's
// constructor 0xb510d0 and operator< 0xb513e0, AddSliceHeight 0xb51440, AddSliceHeightRange 0xb51550,
// ClearSliceHeights 0xb518d0, Release 0xb518a0, HeightsInSync 0xb52b10, SyncHeights 0xb518f0, PrepareLevels 0xb517a0,
// HeightArray::AssignCounted 0xb50a70); the bounds (GetSliceHeight 0xb52a80, SliceBottom 0xb52a10, SliceTop 0xb52a90);
// the setters (SetName 0xb52d20, SetOrigin 0xb52d00, SetExtent 0xb52ce0) and Image 0xb52950; the level records
// (LevelRecord's constructor 0xb51240, LevelArray::ResizeReallocate 0xb50df0, DestroyRange 0xb50c10, ValueConstructN
// 0xb51070); and FindOccupiedTiles 0xb52810.
//
// Each side builds its own creator with its own constructor and runs the same random sequence of operations on it
// with its own functions; the two objects are compared word for word after every step (the vtable word left out: each
// side's own; the name's text, size, capacity and count; the image vectors with their capacity; the heights with their
// capacity; the set in order with each node's colour; the level records). The images are counted stand-ins that log
// every AddRef and Release. The original's allocations (operator new 0x824632) and ours share the heap in the harness,
// so the destructors are compared by the blocks they leave.
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "sg/cTSSliceImposterCreator.h"

#include "hook/hooks.h"
#include "sg/cImageData.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <limits>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using C = cTSSliceImposterCreator;
using A = cTSSliceImposterCreatorAdapters;
using SliceHeight = C::SliceHeight;
using LevelRecord = C::LevelRecord;
using Quad = C::Quad;
using Tiles = std::vector<std::pair<int32_t, int32_t>>;
using Log = std::vector<uint32_t>;

using CtorFn = C *(__thiscall *)(void *);
using DtorFn = void(__thiscall *)(C *);
using DeleteFn = C *(__thiscall *)(C *, uint32_t);
using VoidFn = void(__thiscall *)(C *);
using AddFn = void(__thiscall *)(C *, float);
using RangeFn = void(__thiscall *)(C *, float, float, float);
using InSyncFn = bool(__thiscall *)(const C *);
using HeightFn = float(__thiscall *)(const C *, int32_t);
using BoundFn = double(__thiscall *)(const C *, int32_t);
using NameFn = void(__thiscall *)(C *, const char *);
using PairFn = void(__thiscall *)(C *, const float *);
using ImageFn = void *(__thiscall *)(C *, int32_t);
using TilesFn = void(__cdecl *)(nGZSceneGraph::cIImageData *, int32_t, int32_t, Tiles *);
using HeightCtorFn = SliceHeight *(__thiscall *)(void *, float, float);
using LessFn = bool(__thiscall *)(const SliceHeight *, const SliceHeight *);
using AssignFn = void(__thiscall *)(C::HeightArray *, const void *, size_t);
using RecordCtorFn = LevelRecord *(__thiscall *)(void *, std::vector<Quad>);
using ResizeFn = void(__thiscall *)(C::LevelArray *, size_t, const void *);
using DestroyFn = void(__cdecl *)(LevelRecord *, LevelRecord *, std::allocator<LevelRecord> &);
using ValueNFn = LevelRecord *(__cdecl *)(LevelRecord *, size_t, std::allocator<LevelRecord> &);

static_assert(sizeof(C::SliceSet::const_iterator) == 4, "a set iterator is its node pointer");

struct Side {
    CtorFn ctor;
    DtorFn dtor;
    VoidFn release, clear, sync, prepare;
    AddFn add;
    RangeFn range;
    InSyncFn inSync;
    HeightFn height;
    BoundFn bottom, top;
    NameFn setName;
    PairFn setOrigin, setExtent;
    ImageFn image;
};

Side Original(difftest::Context &ctx)
{
    return {ctx.Original<CtorFn>(0xb51100),  ctx.Original<DtorFn>(0xb51300),   ctx.Original<VoidFn>(0xb518a0),
            ctx.Original<VoidFn>(0xb518d0),  ctx.Original<VoidFn>(0xb518f0),   ctx.Original<VoidFn>(0xb517a0),
            ctx.Original<AddFn>(0xb51440),   ctx.Original<RangeFn>(0xb51550),  ctx.Original<InSyncFn>(0xb52b10),
            ctx.Original<HeightFn>(0xb52a80), ctx.Original<BoundFn>(0xb52a10), ctx.Original<BoundFn>(0xb52a90),
            ctx.Original<NameFn>(0xb52d20),  ctx.Original<PairFn>(0xb52d00),   ctx.Original<PairFn>(0xb52ce0),
            ctx.Original<ImageFn>(0xb52950)};
}

Side Ours()
{
    return {reinterpret_cast<CtorFn>(&A::Construct),
            reinterpret_cast<DtorFn>(&A::Destruct),
            reinterpret_cast<VoidFn>(MemberAddress(&C::Release)),
            reinterpret_cast<VoidFn>(MemberAddress(&C::ClearSliceHeights)),
            reinterpret_cast<VoidFn>(MemberAddress(&C::SyncHeights)),
            reinterpret_cast<VoidFn>(MemberAddress(&C::PrepareLevels)),
            reinterpret_cast<AddFn>(MemberAddress(&C::AddSliceHeight)),
            reinterpret_cast<RangeFn>(MemberAddress(&C::AddSliceHeightRange)),
            reinterpret_cast<InSyncFn>(MemberAddress(&C::HeightsInSync)),
            reinterpret_cast<HeightFn>(MemberAddress(&C::GetSliceHeight)),
            reinterpret_cast<BoundFn>(MemberAddress(&C::SliceBottom)),
            reinterpret_cast<BoundFn>(MemberAddress(&C::SliceTop)),
            reinterpret_cast<NameFn>(MemberAddress(&C::SetName)),
            reinterpret_cast<PairFn>(MemberAddress(&C::SetOrigin)),
            reinterpret_cast<PairFn>(MemberAddress(&C::SetExtent)),
            reinterpret_cast<ImageFn>(MemberAddress(&C::Image))};
}

// Narrowing (floats.md, "Which float modes count"; decision 2026-11-21): which NaN survives is not compared where the
// tests fold NaNs (the bounds only reach RenderLevel's camera heights). A NaN still has to be a NaN on both sides.
bool gFoldNaNs = false;
struct FoldNaNs {
    FoldNaNs() { gFoldNaNs = true; }
    ~FoldNaNs() { gFoldNaNs = false; }
};
uint32_t Bits(float f)
{
    const uint32_t w = std::bit_cast<uint32_t>(f);
    return gFoldNaNs && (w & 0x7fffffffu) > 0x7f800000u ? 0x7fc00000u : w;
}
uint64_t Bits64(double d)
{
    const uint64_t w = std::bit_cast<uint64_t>(d);
    return gFoldNaNs && (w & 0x7fffffffffffffffull) > 0x7ff0000000000000ull ? 0x7ff8000000000000ull : w;
}

Log *gLog;
void L(uint32_t w) { gLog->push_back(w); }

// ---- counted stand-ins for the images (cIGZUnknown's slots 1 and 2 logged) ----
struct Counted {
    void **vtable;
    uint32_t id;
    int32_t refs;
};
void *gCountedVT[3];
Counted gCounted[8];
void *__fastcall CQuery(Counted *c, void *) { return L(0xc0bad), L(c->id), nullptr; }
uint32_t __fastcall CAddRef(Counted *c, void *) { return L(0xa0), L(c->id), uint32_t(++c->refs); }
uint32_t __fastcall CRelease(Counted *c, void *) { return L(0xa1), L(c->id), uint32_t(--c->refs); }
void SetupCounted()
{
    gCountedVT[0] = reinterpret_cast<void *>(&CQuery);
    gCountedVT[1] = reinterpret_cast<void *>(&CAddRef);
    gCountedVT[2] = reinterpret_cast<void *>(&CRelease);
    for (uint32_t k = 0; k < std::size(gCounted); ++k) gCounted[k] = {gCountedVT, 0x100 + k, 0};
}
uint32_t Id(const void *p)
{
    if (!p) return 0;
    for (const Counted &c : gCounted)
        if (p == &c) return c.id;
    return 0xbad;
}

// ---- the creator's state, word for word ----
void DumpImages(const C::ImageVector &v, Log &log)
{
    log.push_back(uint32_t(v.size())), log.push_back(uint32_t(v.capacity()));
    for (const auto &image : v) log.push_back(Id(image.Get()));
}

void DumpRecord(const LevelRecord &r, Log &log)
{
    log.push_back(uint32_t(r.mTiles.size())), log.push_back(uint32_t(r.mTiles.capacity()));
    for (const auto &t : r.mTiles) log.push_back(uint32_t(t.first)), log.push_back(uint32_t(t.second));
    log.push_back(uint32_t(r.mQuads.size())), log.push_back(uint32_t(r.mQuads.capacity()));
    for (const Quad &q : r.mQuads) {
        uint32_t words[9];
        std::memcpy(words, &q, sizeof(words));
        log.insert(log.end(), words, words + 9);
    }
}

void DumpLevels(const C::LevelArray &v, Log &log)
{
    log.push_back(0xe0), log.push_back(uint32_t(v.size())), log.push_back(uint32_t(v.capacity()));
    for (const LevelRecord &r : v) DumpRecord(r, log);
}

void Dump(const C &c, Log &log)
{
    const cRZString &name = c.mName.s;
    uint32_t nameVT;
    std::memcpy(&nameVT, &name, 4);
    log.push_back(0xd0), log.push_back(nameVT), log.push_back(name.mRefCount);
    log.push_back(uint32_t(name.mString.size())), log.push_back(uint32_t(name.mString.capacity()));
    for (char ch : name.mString) log.push_back(uint8_t(ch));
    log.push_back(0xd1), log.push_back(c.mLevelSize);
    DumpImages(c.mLevelImages, log);
    DumpImages(c.mSliceImages, log);
    log.push_back(0xd2);
    for (float f : c.mOrigin) log.push_back(Bits(f));
    for (float f : c.mExtent) log.push_back(Bits(f));
    log.push_back(0xd3), log.push_back(uint32_t(c.mHeights.size())), log.push_back(uint32_t(c.mHeights.capacity()));
    for (float f : c.mHeights) log.push_back(Bits(f));
    log.push_back(0xd4), log.push_back(uint32_t(c.mSlices.size()));
    for (auto it = c.mSlices.begin(); it != c.mSlices.end(); ++it)
        log.push_back(Bits(it->mHeight)), log.push_back(Bits(it->mTolerance)), log.push_back(uint8_t(it._Ptr->_Color));
    log.push_back(0xd5), log.push_back(uint32_t(c.mBorder)), log.push_back(Bits(c.mTolerance)), log.push_back(Bits(c.mMaxHalfGap));
    log.push_back(uint8_t(c.mSmooth)), log.push_back(Bits(c.mAlphaThreshold)), log.push_back(c.mPageCount);
    DumpLevels(c.mLevels, log);
}

bool Compare(difftest::Context &ctx, const char *what, uint32_t seed, const Log (&logs)[2])
{
    if (vtpair::SameWords(logs[0], logs[1])) return true; // a vtable pair's two tables count as the same word
    const size_t k = vtpair::FirstDiff(logs[0], logs[1]);
    ctx.Fail("%s seed %u: logs differ at word %zu of %zu / %zu (%08x vs %08x)", what, seed, k, logs[0].size(),
             logs[1].size(), k < logs[0].size() ? logs[0][k] : 0u, k < logs[1].size() ? logs[1][k] : 0u);
    return false;
}

// An image vector filled by hand with the counted stand-ins (the same on both sides; each AddRef and the old
// entries' Releases logged alike).
void Fill(C::ImageVector &v, std::mt19937 &r)
{
    C::ImageVector().swap(v);
    const uint32_t n = r() % 6, cap = n + r() % 3;
    if (!cap) return;
    v.reserve(cap);
    for (uint32_t k = 0; k < n; ++k) {
        Counted *image = r() % 4 ? &gCounted[r() % std::size(gCounted)] : nullptr;
        v.emplace_back(reinterpret_cast<nGZSceneGraph::cIImageData *>(image));
    }
}

Quad RandomQuad(std::mt19937 &r)
{
    uint32_t words[9];
    for (uint32_t &w : words) w = r();
    Quad q;
    std::memcpy(&q, words, sizeof(q));
    return q;
}

LevelRecord RandomRecord(std::mt19937 &r)
{
    LevelRecord rec;
    for (uint32_t n = r() % 4; n; --n) rec.mTiles.push_back({int32_t(r() % 16), int32_t(r() % 16)});
    for (uint32_t n = r() % 3; n; --n) rec.mQuads.push_back(RandomQuad(r));
    return rec;
}

// Heights from a coarse grid, so that many fall within each other's tolerance; some far apart, some huge.
float RandomHeight(std::mt19937 &r)
{
    switch (r() % 8) {
    case 0: return std::ldexp(float(int(r() % 2001) - 1000), int(r() % 20) - 10);
    case 1: return float(int(r() % 40) - 20) * 3.0f;
    // Full-mantissa heights close together and near zero: their bounds are not floats (the bounds come back
    // unrounded; a midpoint or a small height less 0.5 needs more than a float's 24 bits).
    case 2: return float(int(r() % 201) - 100) * 0.1f;
    default: return float(int(r() % 64) - 16) * 0.25f;
    }
}

// The tolerance of one case. Narrowing: it stays the same for the whole case (no game code changes it after the
// constructor's 0.5), so the set's comparisons stay monotone and std::set's insertion walk finds the same place the
// original's does (with mixed tolerances two STL versions' walks may stop at different equivalent nodes).
float RandomTolerance(std::mt19937 &r)
{
    static const float kTolerances[] = {0.5f, 0.0f, 0.1f, 0.25f, 1.0f, 2.5f};
    return kTolerances[r() % std::size(kTolerances)];
}

float RandomGap(std::mt19937 &r)
{
    switch (r() % 10) {
    case 0: return std::numeric_limits<float>::quiet_NaN();
    case 1: return -0.25f;
    case 2: return 0.0f;
    case 3: return 100.0f;
    default: return 0.5f;
    }
}

alignas(16) uint8_t gMemory[2][C::kSize + 16];

// One case on one side: construct, a random sequence of operations with the state after each, destroy.
void RunCase(const Side &s, uint32_t seed, Log &log, long long &blocks)
{
    std::mt19937 r(seed);
    const float tolerance = RandomTolerance(r), gap = RandomGap(r);
    gLog = &log;
    SetupCounted();
    difftest::AllocationCounter counter;
    std::memset(gMemory[0], 0xcd, sizeof(gMemory[0]));
    C *c = s.ctor(gMemory[0]);
    L(c == reinterpret_cast<C *>(gMemory[0]));
    c->mTolerance = tolerance;
    c->mMaxHalfGap = gap;
    // Neither constructor sets the origin and extent (the manager sets them before use): given here.
    c->mOrigin[0] = c->mOrigin[1] = 0.0f;
    c->mExtent[0] = c->mExtent[1] = 64.0f;
    Dump(*c, log);
    static const char *const kNames[] = {"", "x", "lot_42", "a name longer than the short buffer", "imposter"};
    for (int step = 0, steps = int(r() % 40); step < steps; ++step) {
        const uint32_t op = r() % 18;
        L(0xf000 + op);
        switch (op) {
        case 0:
        case 1:
        case 2:
        case 3: s.add(c, RandomHeight(r)); break;
        case 4: {
            float a = RandomHeight(r), b = RandomHeight(r), step = float(int(r() % 9) - 4) * 0.5f;
            if (r() % 4 == 0) step = 0.3f;
            // Narrowing: at most about 200 steps, and a step that moves the height (the loop never ends when
            // a + step == a: the game's ranges are a few metres in 0.5 m steps).
            if (std::fabs(b - a) > 100.0f) b = a + (b > a ? 100.0f : -100.0f);
            if (std::fabs(a) > 1000.0f || std::fabs(b) > 1000.0f) a = 1.0f, b = 3.0f;
            s.range(c, a, b, step);
            break;
        }
        case 5: s.clear(c); break;
        case 6: s.release(c); break;
        case 7: s.sync(c); break;
        case 8: s.prepare(c); break;
        case 9: L(s.inSync(c) & 0xff); break;
        case 10: Fill(r() % 2 ? c->mSliceImages : c->mLevelImages, r); break;
        case 11: {
            const int32_t index = int32_t(r() % 9) - 2;
            L(Id(s.image(c, index)));
            break;
        }
        case 12: {
            // The bounds: the heights synced first (their callers' order), any valid index.
            s.sync(c);
            const int32_t n = int32_t(c->mSlices.size());
            if (n == 0) break;
            const FoldNaNs fold;
            for (int k = 0; k < 3; ++k) {
                const int32_t index = int32_t(r() % uint32_t(n));
                const uint64_t lo = Bits64(s.bottom(c, index)), hi = Bits64(s.top(c, index));
                L(Bits(s.height(c, index))), L(uint32_t(lo)), L(uint32_t(lo >> 32)), L(uint32_t(hi)),
                    L(uint32_t(hi >> 32));
            }
            break;
        }
        case 13: s.setName(c, kNames[r() % std::size(kNames)]); break;
        case 14: {
            const float xy[2] = {RandomHeight(r), RandomHeight(r)};
            (r() % 2 ? s.setOrigin : s.setExtent)(c, xy);
            break;
        }
        case 15: {
            // Level records (lane D's SetSize makes them; the destructor frees them).
            c->mLevels.clear();
            for (uint32_t n = r() % 4; n; --n) c->mLevels.push_back(RandomRecord(r));
            break;
        }
        case 16:
            // A height overwritten behind the set's back: SyncHeights and HeightsInSync go by the sizes alone (no game
            // code does this; it makes the size test observable).
            if (!c->mHeights.empty()) c->mHeights[r() % c->mHeights.size()] = RandomHeight(r);
            break;
        case 17:
            // More heights than slices (likewise never in the game): only an equal size counts as in sync.
            for (uint32_t n = 1 + r() % 3; n; --n) c->mHeights.push_back(RandomHeight(r));
            break;
        }
        Dump(*c, log);
    }
    s.dtor(c);
    for (const Counted &k : gCounted) L(uint32_t(k.refs));
    blocks = counter.Blocks();
}

} // namespace

DIFF_TEST(SliceImposter_Sequence, 0xb51440)
{
    const Side sides[2] = {Original(ctx), Ours()};
    int heights = 0, synced = 0;
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        Log logs[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            logs[side].reserve(1 << 14);
            RunCase(sides[side], seed * 2654435761u + 0x1440, logs[side], blocks[side]);
        }
        ++ctx.cases;
        if (!Compare(ctx, "sequence", seed, logs) && ctx.failures.size() >= 8) break;
        if (blocks[0] != 0 || blocks[1] != 0) ctx.Fail("seed %u: blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
        // Coverage, from the original's log: sets of three or more heights, bounds read.
        for (size_t k = 0; k + 1 < logs[0].size(); ++k) {
            if (logs[0][k] == 0xd4 && logs[0][k + 1] >= 3) ++heights;
            if (logs[0][k] == 0xf00c) ++synced;
        }
    }
    if (heights < 20000 || synced < 3000) ctx.Fail("coverage: sets of 3+ %d, bounds read %d", heights, synced);
}

// The bounds on chosen heights whose bounds are not floats (a small height less the gap, a midpoint needing a 25th
// bit): the double comes back unrounded.
DIFF_TEST(SliceImposter_Bounds, 0xb52a10)
{
    const Side sides[2] = {Original(ctx), Ours()};
    static const float kHeights[][3] = {{0.1f, 0.3f, 2.0f}, {-0.2f, 0.1f, 0.7f}, {1.1f, 1.7f, 9.3f}};
    for (const auto &set : kHeights) {
        uint64_t got[2][6] = {};
        for (int side = 0; side < 2; ++side) {
            std::memset(gMemory[0], 0xcd, sizeof(gMemory[0]));
            C *c = sides[side].ctor(gMemory[0]);
            c->mTolerance = 0.0f;
            c->mMaxHalfGap = 0.5f;
            for (float h : set) sides[side].add(c, h);
            sides[side].sync(c);
            for (int k = 0; k < 3; ++k) {
                got[side][2 * k] = std::bit_cast<uint64_t>(sides[side].bottom(c, k));
                got[side][2 * k + 1] = std::bit_cast<uint64_t>(sides[side].top(c, k));
            }
            sides[side].dtor(c);
        }
        ++ctx.cases;
        for (int k = 0; k < 6; ++k)
            if (got[0][k] != got[1][k])
                ctx.Fail("heights %g: bound %d %016llx vs %016llx", set[0], k, got[0][k], got[1][k]);
        // Coverage: the original's first bottom of the first set (0.1f - 0.5) is not a float.
        const double first = std::bit_cast<double>(got[0][0]);
        if (&set == &kHeights[0] && double(float(first)) == first)
            ctx.Fail("the first bottom %.17g is a float", first);
    }
}

// SliceHeight's constructor and comparison on any values (negative, NaN and infinite tolerances included).
DIFF_TEST(SliceImposter_SliceHeight, 0xb510d0)
{
    const HeightCtorFn ctors[2] = {ctx.Original<HeightCtorFn>(0xb510d0),
                                   reinterpret_cast<HeightCtorFn>(&SliceHeight::Construct)};
    const LessFn lesses[2] = {ctx.Original<LessFn>(0xb513e0),
                              reinterpret_cast<LessFn>(MemberAddress(&SliceHeight::operator<))};
    std::mt19937 r(0x10d0);
    auto any = [&r]() -> float {
        switch (r() % 6) {
        case 0: return std::bit_cast<float>(uint32_t(r()));
        case 1: return float(int(r() % 9) - 4) * 0.25f;
        case 2: return r() % 2 ? -0.0f : 0.0f;
        default: return float(int(r() % 200) - 100) * 0.125f;
        }
    };
    for (int i = 0; i < 100000; ++i) {
        const float h[2] = {any(), any()}, t[2] = {any(), any()};
        alignas(SliceHeight) unsigned char madeStore[2][2][sizeof(SliceHeight)];
        auto made = reinterpret_cast<SliceHeight (*)[2]>(madeStore);
        uint32_t out[2][2];
        for (int side = 0; side < 2; ++side) {
            for (int k = 0; k < 2; ++k) {
                std::memset(&made[side][k], 0xcd, sizeof(SliceHeight));
                out[side][k] = ctors[side](&made[side][k], h[k], t[k]) == &made[side][k];
            }
        }
        ++ctx.cases;
        if (std::memcmp(made[0], made[1], sizeof(made[0])) != 0 || out[0][0] != out[1][0] || out[0][1] != out[1][1]) {
            ctx.Fail("ctor (%08x %08x) (%08x %08x): (%08x %08x) vs (%08x %08x)", Bits(h[0]), Bits(t[0]), Bits(h[1]),
                     Bits(t[1]), Bits(made[0][0].mHeight), Bits(made[0][0].mTolerance), Bits(made[1][0].mHeight),
                     Bits(made[1][0].mTolerance));
            if (ctx.failures.size() >= 8) break;
            continue;
        }
        // The comparison on the constructed pair and on raw (unclamped) values.
        alignas(SliceHeight) unsigned char rawStore[2][sizeof(SliceHeight)];
        auto raw = reinterpret_cast<SliceHeight *>(rawStore);
        raw[0].mHeight = h[0], raw[0].mTolerance = t[0], raw[1].mHeight = h[1], raw[1].mTolerance = t[1];
        const SliceHeight *pairs[2] = {made[0], raw};
        for (const SliceHeight *p : pairs) {
            for (int order = 0; order < 2; ++order) {
                const uint32_t ro = lesses[0](&p[order], &p[1 - order]) ? 1u : 0u;
                const uint32_t rs = lesses[1](&p[order], &p[1 - order]) ? 1u : 0u;
                if (ro != rs) {
                    ctx.Fail("less (%08x %08x) < (%08x %08x): %u vs %u", Bits(p[order].mHeight),
                             Bits(p[order].mTolerance), Bits(p[1 - order].mHeight), Bits(p[1 - order].mTolerance), ro,
                             rs);
                }
            }
        }
        if (ctx.failures.size() >= 8) break;
    }
}

// HeightArray::AssignCounted: the heights vector (any prior size and capacity) assigned from the first `count` nodes
// of a set.
DIFF_TEST(SliceImposter_AssignCounted, 0xb50a70)
{
    const AssignFn assigns[2] = {ctx.Original<AssignFn>(0xb50a70),
                                 reinterpret_cast<AssignFn>(MemberAddress(&C::HeightArray::AssignCounted))};
    std::mt19937 r(0x0a70);
    for (int i = 0; i < 6000; ++i) {
        C::SliceSet set;
        for (uint32_t n = r() % 40; n; --n) set.insert(SliceHeight(RandomHeight(r), 0.0f));
        const size_t count = set.empty() ? 0 : r() % (set.size() + 1);
        std::vector<float> before;
        for (uint32_t n = r() % 50; n; --n) before.push_back(RandomHeight(r));
        const size_t reserve = r() % 3 ? before.size() : before.size() + r() % 60;
        Log logs[2];
        long long blocks[2];
        for (int side = 0; side < 2; ++side) {
            C::HeightArray v;
            v.reserve(reserve);
            v.assign(before.begin(), before.end());
            const void *first;
            const auto it = set.cbegin();
            std::memcpy(&first, &it, sizeof(first));
            difftest::AllocationCounter counter;
            assigns[side](&v, first, count);
            blocks[side] = counter.Blocks();
            logs[side].push_back(uint32_t(v.size())), logs[side].push_back(uint32_t(v.capacity()));
            for (float f : v) logs[side].push_back(Bits(f));
        }
        ++ctx.cases;
        if (blocks[0] != blocks[1]) ctx.Fail("case %d: blocks %lld vs %lld", i, blocks[0], blocks[1]);
        if (!Compare(ctx, "assign", uint32_t(i), logs) && ctx.failures.size() >= 8) break;
    }
}

// The level records: LevelRecord's constructor, LevelArray::ResizeReallocate (past the capacity, as its callers call
// it), DestroyRange and ValueConstructN.
DIFF_TEST(SliceImposter_Levels, 0xb50df0)
{
    const RecordCtorFn ctors[2] = {ctx.Original<RecordCtorFn>(0xb51240),
                                   reinterpret_cast<RecordCtorFn>(&LevelRecord::Construct)};
    const ResizeFn resizes[2] = {ctx.Original<ResizeFn>(0xb50df0),
                                 reinterpret_cast<ResizeFn>(MemberAddress(&C::LevelArray::ResizeReallocate))};
    const DestroyFn destroys[2] = {ctx.Original<DestroyFn>(0xb50c10), &C::DestroyRange};
    const ValueNFn values[2] = {ctx.Original<ValueNFn>(0xb51070), &C::ValueConstructN};
    std::allocator<LevelRecord> allocator;
    std::mt19937 r(0x0df0);
    for (int i = 0; i < 4000; ++i) {
        const uint32_t what = r() % 4;
        Log logs[2];
        long long blocks[2];
        if (what == 0) { // the constructor: no tiles, the quads passed by value taken over
            std::vector<Quad> quads;
            for (uint32_t n = r() % 5; n; --n) quads.push_back(RandomQuad(r));
            if (r() % 2) quads.reserve(quads.size() + r() % 4);
            for (int side = 0; side < 2; ++side) {
                alignas(LevelRecord) uint8_t bytes[sizeof(LevelRecord)];
                std::memset(bytes, 0xcd, sizeof(bytes));
                difftest::AllocationCounter counter;
                LevelRecord *made = ctors[side](bytes, quads);
                logs[side].push_back(made == reinterpret_cast<LevelRecord *>(bytes));
                DumpRecord(*made, logs[side]);
                made->~LevelRecord();
                blocks[side] = counter.Blocks();
            }
        } else if (what == 1) { // the reallocation past the capacity
            std::vector<LevelRecord> before;
            for (uint32_t n = r() % 6; n; --n) before.push_back(RandomRecord(r));
            const size_t capacity = before.size() + r() % 3;
            const size_t newSize = capacity + 1 + (r() % 3 ? r() % 4 : r() % 40);
            for (int side = 0; side < 2; ++side) {
                C::LevelArray v;
                v.reserve(capacity);
                v.assign(before.begin(), before.end());
                difftest::AllocationCounter counter;
                resizes[side](&v, newSize, nullptr);
                blocks[side] = counter.Blocks();
                DumpLevels(v, logs[side]);
            }
        } else if (what == 2) { // the destruction of a range
            const uint32_t n = r() % 6;
            std::vector<LevelRecord> source;
            for (uint32_t k = 0; k < n; ++k) source.push_back(RandomRecord(r));
            for (int side = 0; side < 2; ++side) {
                alignas(LevelRecord) uint8_t bytes[6 * sizeof(LevelRecord)];
                LevelRecord *first = reinterpret_cast<LevelRecord *>(bytes);
                for (uint32_t k = 0; k < n; ++k) new (first + k) LevelRecord(source[k]);
                difftest::AllocationCounter counter;
                destroys[side](first, first + n, allocator);
                blocks[side] = counter.Blocks();
                logs[side].push_back(n);
            }
        } else { // value construction
            const uint32_t n = r() % 6;
            for (int side = 0; side < 2; ++side) {
                alignas(LevelRecord) uint8_t bytes[6 * sizeof(LevelRecord)];
                std::memset(bytes, 0xcd, sizeof(bytes));
                LevelRecord *first = reinterpret_cast<LevelRecord *>(bytes);
                difftest::AllocationCounter counter;
                const LevelRecord *end = values[side](first, n, allocator);
                blocks[side] = counter.Blocks();
                logs[side].push_back(uint32_t(end - first));
                for (size_t k = 0; k < sizeof(bytes); k += 4) {
                    uint32_t w;
                    std::memcpy(&w, bytes + k, 4);
                    logs[side].push_back(w);
                }
            }
        }
        ++ctx.cases;
        if (blocks[0] != blocks[1]) ctx.Fail("case %d (%u): blocks %lld vs %lld", i, what, blocks[0], blocks[1]);
        if (!Compare(ctx, "levels", uint32_t(i), logs) && ctx.failures.size() >= 8) break;
    }
}

// ---- FindOccupiedTiles on a stand-in image (cIImageData's LevelData and LevelPitch logged) ----
namespace {
struct FakeImage {
    void **vtable;
    const uint8_t *data;
    int32_t pitch;
};
void *gImageVT[40];
uint32_t __fastcall IBad(FakeImage *, void *) { return L(0x1bad), 0; }
const uint8_t *__fastcall IData(FakeImage *f, void *, uint32_t level) { return L(0x1d), L(level), f->data; }
int32_t __fastcall IPitch(FakeImage *f, void *, uint32_t level) { return L(0x1e), L(level), f->pitch; }
} // namespace

DIFF_TEST(SliceImposter_OccupiedTiles, 0xb52810)
{
    for (void *&s : gImageVT) s = reinterpret_cast<void *>(&IBad);
    gImageVT[9] = reinterpret_cast<void *>(&IData);
    gImageVT[28] = reinterpret_cast<void *>(&IPitch);
    const TilesFn finds[2] = {ctx.Original<TilesFn>(0xb52810), &C::FindOccupiedTiles};
    std::mt19937 r(0x2810);
    int found = 0, partial = 0;
    for (int i = 0; i < 6000; ++i) {
        static const int32_t kSizes[] = {1, 2, 4, 7, 8, 16, 30, 32, 64};
        const int32_t size = kSizes[r() % std::size(kSizes)];
        int32_t tiles = int32_t(r() % 9) + 1;
        if (r() % 20 == 0) tiles = -int32_t(r() % 3) - 1;
        std::vector<uint32_t> pixels(size_t(size) * size + 64, 0);
        const uint32_t density = r() % 4;
        for (uint32_t &p : pixels)
            if (density && r() % (density * density * 16) == 0) p = r() % 3 ? 0xff000000u : uint32_t(r());
        FakeImage image{gImageVT, reinterpret_cast<const uint8_t *>(pixels.data()), r() % 10 ? size * 4 : size * 4 + 4};
        Tiles before;
        for (uint32_t n = r() % 3; n; --n) before.push_back({int32_t(r()), int32_t(r())});
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            Tiles out = before;
            gLog = &logs[side];
            finds[side](reinterpret_cast<nGZSceneGraph::cIImageData *>(&image), size, tiles, &out);
            L(uint32_t(out.size()));
            for (const auto &t : out) L(uint32_t(t.first)), L(uint32_t(t.second));
        }
        ++ctx.cases;
        if (!Compare(ctx, "tiles", uint32_t(i), logs) && ctx.failures.size() >= 8) break;
        // Coverage: scans that found tiles, and ones that found some but not all.
        if (tiles > 0 && image.pitch == size * 4) {
            const uint32_t count = uint32_t(logs[0].size() - 4) / 2; // after the two calls' four words
            if (count) ++found;
            if (count && count < uint32_t(tiles * tiles)) ++partial;
        }
    }
    if (found < 1500 || partial < 800) ctx.Fail("coverage: found %d, partial %d", found, partial);
}

// The constructor, destructor and deleting destructor: a fresh object compared word for word (the vtable word
// normalised: each side's own), the destructors on filled objects by the blocks they leave and the releases they make.
DIFF_TEST(SliceImposter_Lifetime, 0xb51100)
{
    const Side sides[2] = {Original(ctx), Ours()};
    const DeleteFn deletes[2] = {ctx.Original<DeleteFn>(0xb51410), reinterpret_cast<DeleteFn>(&A::DeletingDestructor)};
    {
        alignas(16) uint8_t bytes[2][C::kSize];
        std::memset(bytes, 0xcd, sizeof(bytes));
        C *made[2];
        for (int side = 0; side < 2; ++side) made[side] = sides[side].ctor(bytes[side]);
        if (made[0] != reinterpret_cast<C *>(bytes[0]) || made[1] != reinterpret_cast<C *>(bytes[1]))
            ctx.Fail("the constructor's return");
        // Every word but the vtable, the name's text pointer area and the set's head (a heap block, compared by Dump).
        if (std::memcmp(bytes[0] + 0x24, bytes[1] + 0x24, 0x5c - 0x24) != 0 ||
            std::memcmp(bytes[0] + 0x60, bytes[1] + 0x60, C::kSize - 0x60) != 0)
            ctx.Fail("the constructed objects differ");
        Log logs[2];
        Dump(*made[0], logs[0]), Dump(*made[1], logs[1]);
        Compare(ctx, "constructed", 0, logs);
        uint32_t vt;
        std::memcpy(&vt, bytes[0], 4);
        if (vt != uint32_t(uintptr_t(ctx.Original<void *>(0xe85fec)))) ctx.Fail("the original's vtable %08x", vt);
        for (int side = 0; side < 2; ++side) sides[side].dtor(made[side]);
    }
    SetupCounted();
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 r(seed + 0x1100);
        const int how = int(r() % 4); // 0 destructor, 1 deleting with 0, 2 deleting with 1, 3 deleting with junk bits
        const uint32_t flags = how == 1 ? 0 : how == 2 ? 1 : (r() & ~1u) | (r() & 1);
        const uint32_t fillSeed = r();
        long long blocks[2];
        uint32_t returned[2] = {};
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 f(fillSeed);
            gLog = &logs[side];
            difftest::AllocationCounter counter;
            // The deleting destructors free with operator delete: the object comes from the game's operator new.
            void *memory = how == 0 || !(flags & 1) ? static_cast<void *>(gMemory[side])
                                                     : ctx.Original<void *(__cdecl *)(size_t)>(0x824632)(C::kSize);
            C *c = sides[0].ctor(memory); // the original's constructor on both sides: the game's vtable
            for (uint32_t n = f() % 12; n; --n) c->AddSliceHeight(RandomHeight(f));
            if (f() % 2) c->SyncHeights();
            if (f() % 2) Fill(c->mLevelImages, f);
            if (f() % 2) Fill(c->mSliceImages, f);
            if (f() % 2) c->SetName("a name longer than the short buffer");
            for (uint32_t n = f() % 4; n; --n) c->mLevels.push_back(RandomRecord(f));
            if (how == 0) sides[side].dtor(c);
            else returned[side] = uint32_t(deletes[side](c, flags) == c);
            blocks[side] = counter.Blocks();
            for (const Counted &k : gCounted) L(uint32_t(k.refs));
        }
        ++ctx.cases;
        if (blocks[0] != blocks[1] || returned[0] != returned[1])
            ctx.Fail("seed %u (how %d, flags %08x): blocks left %lld vs %lld, returned this %u vs %u", seed, how, flags,
                     blocks[0], blocks[1], returned[0], returned[1]);
        if (!Compare(ctx, "lifetime", seed, logs) && ctx.failures.size() >= 8) break;
    }
}
