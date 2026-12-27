// nTSSG::cTerrainPaintAlphaTextureUpdateStrategy (lane 261211s, WL-Tb) against the original, on svcfx recording fakes
// (tests/ts_services_fixture.h).
//
// Terrain_PaintStrategy: per seed, a strategy built by the original constructor 0x2948a0 (its vtable 0xdb2d44) on one
// side and by ours on the other, over a terrain of ours (Create; the paint grid's size and the world terrain planted),
// then the same random operations: GrowDirty (0x297a30 against ours; signed rectangles, inside and around the dirty
// one), Update through the vtable's slot 4 (0x2984b0 against ours: the first fill or not, the clear pending or not),
// AddRef / Release. The last Release (the base's, through slot 6: the deleting destructor 0x294c30 against ours) frees
// it; the frees are compared.
//
// The fakes:
//  - the world terrain (GetPaintWeights, slot 34): a weights buffer (registered) or none;
//  - the pixel formats manager (cell 0x10ca830; GetARGB, slot 6): the alpha format fake or none;
//  - the image manipulator (cell 0x10ca990; LoadSurfaceFromMemoryRect, slot 5): logs the source's offset in the weights,
//    the size, the pitch, the target rectangle and the colour key;
//  - the surface (cILockableSurface's Lock 26 / Unlock 27): Lock fills the lock over a registered buffer (rows, pitch,
//    row bytes drawn), now and then without a surface; Unlock now and then clears the lock's surface.
// Compared after each operation: the strategy's fields, its count, the terrain's count, the vtable word (the image's
// table on the original side, ours on ours), the surface buffer's hash; and every fake call in order.
#include "difftest.h"
#include "free_recorder.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "sg/cTerrain.h"
#include "sg/cTerrainPaintAlphaTextureUpdateStrategy.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <random>

extern "C" const uint8_t ts2_cTerrainPaintAlphaTextureUpdateStrategy_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTerrainPaintAlphaTextureUpdateStrategy_vftable="                        \
                        "??_7cTerrainPaintAlphaTextureUpdateStrategy@nTSSG@@6B@")

namespace {

constexpr uint32_t kStrategyTable = 0xdb2d44;
const vtpair::Entry kPairs[] = {
    {"cTerrainPaintAlphaTextureUpdateStrategy", kStrategyTable,
     [] { return static_cast<const void *>(&ts2_cTerrainPaintAlphaTextureUpdateStrategy_vftable); }},
};
REGISTER_VT_PAIRS(kPairs);

using namespace svcfx;
using Strategy = nTSSG::cTerrainPaintAlphaTextureUpdateStrategy;
using Terrain = nTSSG::cTerrain;
using nTSWorld::TerrainRect;

enum : unsigned { fSurface = 0, fFormats = 1, fManip = 2, fFormat = 3, fWorldTerrain = 4 };
constexpr uint32_t kWeightsTag = 0x57000000, kBitsTag = 0x58000000, kStrategyTag = 0x59000000;
constexpr uint32_t evWeights = 0x90, evLock = 0x91, evUnlock = 0x92, evLoad = 0x93, evFormat = 0x94;
constexpr unsigned kBits = 2048;

std::mt19937 gRng; // the fakes' answers, reseeded per side
uint8_t gWeights[64 * 64];
uint8_t gSurfaceBits[kBits];

struct Counts {
    unsigned grows = 0, updates = 0, firsts = 0, clears = 0, noLockSurface = 0, unlockCleared = 0, noWeights = 0,
             noFormat = 0, loads = 0, released = 0, freed = 0;
} *gCounts;
bool gOurs;
void Count(unsigned Counts::*field)
{
    if (gOurs) ++(gCounts->*field);
}

uint32_t Fnv(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
    return h;
}

// World terrain slot 34: GetPaintWeights(layer).
uint32_t PaintWeights(Obj *, uint32_t *a)
{
    Ev(evWeights), Ev(a[0] & 0xff);
    if (gRng() % 8 == 0) return Count(&Counts::noWeights), 0;
    return P(gWeights);
}
// Formats slot 6: GetARGB(total, alpha, red, green, blue).
uint32_t Argb(Obj *, uint32_t *)
{
    Ev(evFormat);
    if (gRng() % 10 == 0) return Count(&Counts::noFormat), 0;
    return P(&F(fFormat));
}
// Surface slot 26: Lock(lock, readOnly).
uint32_t Lock(Obj *self, uint32_t *a)
{
    Ev(evLock), Ev(a[1] & 0xff);
    auto *const lock = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    const bool held = gRng() % 6 != 0;
    if (!held) Count(&Counts::noLockSurface);
    lock[0] = held ? P(self) : 0;
    if (held) ++self->refs;
    const uint32_t rows = gRng() % 7, rowBytes = gRng() % 40, pitch = rowBytes + gRng() % 9;
    lock[1] = 0, lock[2] = 0, lock[3] = rowBytes, lock[4] = rows;
    lock[5] = P(gSurfaceBits), lock[6] = pitch, lock[7] = rowBytes, lock[8] = rows;
    return 1;
}
// Surface slot 27: Unlock(lock).
uint32_t Unlock(Obj *, uint32_t *a)
{
    Ev(evUnlock);
    auto *const lock = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    if (gRng() % 5 == 0) lock[0] = 0, Count(&Counts::unlockCleared);
    return 1;
}
// Manipulator slot 5: LoadSurfaceFromMemoryRect(bits, format, width, height, pitch, surface, rect, colorKey).
uint32_t Load(Obj *, uint32_t *a)
{
    Count(&Counts::loads);
    Ev(evLoad), Ev(uint32_t(reinterpret_cast<const uint8_t *>(uintptr_t(a[0])) - gWeights));
    const auto *const rect = reinterpret_cast<const int32_t *>(uintptr_t(a[6]));
    for (int i = 0; i < 4; ++i) Ev(uint32_t(rect[i]));
    Ev(*reinterpret_cast<const uint32_t *>(uintptr_t(a[7])));
    return 1;
}
// The fixture's generic slots take at most 7 arguments: the manipulator's slot 5 takes 8 (ret 0x20), so it gets its
// own entry that logs and dispatches like a generic slot.
uint32_t __fastcall LoadEntry(Obj *self, void *, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                              uint32_t a5, uint32_t a6, uint32_t a7)
{
    uint32_t args[] = {a0, a1, a2, a3, a4, a5, a6, a7};
    return detail::Dispatch(self, 5, args, 8);
}

void Prepare(uint32_t seed)
{
    ResetAll();
    gRng.seed(seed * 2654435761u + 41);
    for (size_t i = 0; i < sizeof gWeights; ++i) gWeights[i] = uint8_t(i * 7 + seed);
    for (size_t i = 0; i < sizeof gSurfaceBits; ++i) gSurfaceBits[i] = uint8_t(i ^ seed);
    AddRange(gWeights, sizeof gWeights, kWeightsTag);
    AddRange(gSurfaceBits, sizeof gSurfaceBits, kBitsTag);
    F(fWorldTerrain).Set(34, "x", 0, &PaintWeights);
    F(fFormats).Set(6, "ddddd", 0, &Argb);
    F(fManip).Set(5, "xpdddpx", 1, &Load); // and the eighth argument, the colour key's address ('x'):
    F(fManip).kinds[5][7] = 'x';
    F(fManip).table[5] = reinterpret_cast<void *>(&LoadEntry);
    F(fSurface).Set(26, "xx", 1, &Lock);
    F(fSurface).Set(27, "x", 1, &Unlock);
}

void Dump(Blob &b, const Strategy *s, const Terrain *t, vtpair::Side side, difftest::Context &ctx)
{
    const void *word;
    std::memcpy(&word, s, 4);
    if (!vtpair::IsTableOf(word, side, kStrategyTable)) ctx.Fail("the strategy vtable word %p (refs %u)", word, s->mRefs);
    b.push_back(0x5a5a);
    b.push_back(s->mRefs), b.push_back(s->mLayer), b.push_back(s->mTerrain.Get() == t);
    b.push_back(s->mDirty), b.push_back(s->mClear);
    if (s->mDirty)
        for (int32_t v : {s->mDirtyRect.x0, s->mDirtyRect.y0, s->mDirtyRect.x1, s->mDirtyRect.y1}) b.push_back(uint32_t(v));
    b.push_back(t->mRefCount);
    b.push_back(Fnv(gSurfaceBits, sizeof gSurfaceBits));
}

template <class R, class... A> R Slot(void *self, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(self))[slot]);
    return fn(self, a...);
}

int32_t Corner(std::mt19937 &rng, uint32_t size) { return int32_t(rng() % (size + 6)) - 3; }

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original)
{
    gOurs = !original;
    const vtpair::Side side = original ? vtpair::Side::Original : vtpair::Side::Ours;
    Prepare(seed);
    std::mt19937 rng(seed * 31 + 7);
    Blob b;

    Terrain *const t = Terrain::Create();
    t->AddRef();
    t->mPaintWidth = 1 + rng() % 64, t->mPaintHeight = 1 + rng() % 64;
    t->mWorldTerrain = reinterpret_cast<nTSWorld::cIWorldTerrain *>(&F(fWorldTerrain));
    const uint8_t layer = uint8_t(rng());

    void *const memory = ::operator new(Strategy::kSize);
    std::memset(memory, 0xcd, Strategy::kSize);
    AddRange(memory, Strategy::kSize, kStrategyTag);
    Strategy *s;
    if (original) {
        s = static_cast<Strategy *>(
            ctx.Original<void *(__thiscall *)(void *, uint32_t, Terrain *)>(0x2948a0)(memory, layer | rng() << 8 & 0xff00, t));
    } else {
        rng(); // the same draws on both sides
        s = ::new (memory) Strategy(layer, t);
    }
    b.push_back(s == memory);
    uint32_t refs = Slot<uint32_t>(s, 1);
    b.push_back(refs);
    Dump(b, s, t, side, ctx);

    const unsigned ops = 4 + rng() % 24;
    for (unsigned op = 0; op < ops; ++op) {
        const uint32_t pick = rng() % 10;
        b.push_back(0xaa000000 | pick);
        switch (pick) {
        case 0:
        case 1:
        case 2:
        case 3: { // GrowDirty
            Count(&Counts::grows);
            TerrainRect r{Corner(rng, t->mPaintWidth), Corner(rng, t->mPaintHeight), Corner(rng, t->mPaintWidth),
                          Corner(rng, t->mPaintHeight)};
            if (rng() % 4 == 0) std::swap(r.x0, r.x1);
            if (original) ctx.Original<void(__thiscall *)(void *, const TerrainRect *)>(0x297a30)(s, &r);
            else s->GrowDirty(&r);
            break;
        }
        case 4:
        case 5:
        case 6:
        case 7: { // Update (slot 4)
            const bool first = rng() % 3 == 0;
            Count(&Counts::updates);
            if (first) Count(&Counts::firsts);
            if (rng() % 4 == 0) s->mClear = true;
            if (first || s->mClear) Count(&Counts::clears);
            Slot<void>(s, 4, static_cast<void *>(&F(fSurface)), uint32_t(rng() % 6), first);
            break;
        }
        case 8: // AddRef
            refs = Slot<uint32_t>(s, 1);
            b.push_back(refs);
            break;
        default: // Release (never the last)
            if (refs > 1) refs = Slot<uint32_t>(s, 2), b.push_back(refs);
            break;
        }
        Dump(b, s, t, side, ctx);
    }
    while (refs > 1) refs = Slot<uint32_t>(s, 2);
    {
        gEv.reserve(gEv.size() + 4096);
        difftest::FreeRecorder freed;
        b.push_back(Slot<uint32_t>(s, 2)); // the last: the deleting destructor (slot 6)
        freed.Stop();
        const bool gone = freed.Freed(memory);
        b.push_back(gone);
        if (gone) Count(&Counts::freed);
        size_t sizes[16];
        const size_t n = freed.SortedSizes(sizes, 16);
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
        Count(&Counts::released);
    }
    b.push_back(t->mRefCount);
    t->mWorldTerrain = nullptr;
    t->Release();
    CaptureFakes(b);
    b.insert(b.end(), gEv.begin(), gEv.end());
    return b;
}

} // namespace

// Also reached: GrowDirty 0x297a30, the deleting destructor 0x294c30 (slot 6) and Update 0x2984b0 (slot 4), through the
// vtable 0xdb2d44 on the original's side.
DIFF_TEST(Terrain_PaintStrategy, 0x2948a0)
{
    Globals globals;
    globals.Set(0x10ca830, &F(fFormats));
    globals.Set(0x10ca990, &F(fManip));
    Counts counts;
    gCounts = &counts;
    constexpr uint32_t kSeeds = 1500;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunSide(ctx, seed, true);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunSide(ctx, seed, false);
        if (!Same(ctx, a, b, "strategy", seed)) break;
    }
    std::printf("paint strategy: grows %u updates %u firsts %u clears %u no-lock-surface %u unlock-cleared %u "
                "no-weights %u no-format %u loads %u released %u freed %u\n",
                counts.grows, counts.updates, counts.firsts, counts.clears, counts.noLockSurface, counts.unlockCleared,
                counts.noWeights, counts.noFormat, counts.loads, counts.released, counts.freed);
    if (counts.grows < 2000 || counts.firsts < 500 || counts.clears < 1000 || counts.noLockSurface < 100 ||
        counts.unlockCleared < 100 || counts.noWeights < 100 || counts.noFormat < 100 || counts.loads < 1000 ||
        counts.freed < kSeeds)
        ctx.Fail("coverage");
}
