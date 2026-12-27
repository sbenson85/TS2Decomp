// Differential tests for nTSSG::cLotSkirt's build stages (lane 261112p, row LT1a2; src/sg/cLotSkirtBuild.cpp).
//
// The skirt is a 0x13c-byte block of random words (plus 0x10 bytes of tail sentinel) with the fields each stage reads
// drawn on purpose; every word of it is compared after the call.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "game/vtable.h"
#include "rz/cRZRandom.h"
#include "sg/cLotSkirt.h"
#include "simantics/ServiceRefVector.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <random>
#include <vector>

namespace lotskirtbuild_test {

using namespace svcfx;
using nTSSG::cLotSkirt;

alignas(16) uint8_t gSkirt[0x13c + 0x10];

cLotSkirt *Skirt() { return reinterpret_cast<cLotSkirt *>(gSkirt); }

void Put(uint32_t offset, uint32_t value) { std::memcpy(gSkirt + offset, &value, 4); }
uint32_t Get(uint32_t offset)
{
    uint32_t v;
    std::memcpy(&v, gSkirt + offset, 4);
    return v;
}

// Floats with the cases that show operand order and conversions: NaN payloads (quiet, signalling, negative), the
// infinities, both zeros, the int and float extremes, halves, the smallest denormal.
const uint32_t kSpecial[] = {0x7fc00000u, 0xffc00001u, 0x7f800001u, 0xff812345u, 0x7f800000u, 0xff800000u,
                             0x80000000u, 0x00000000u, 0x4f000000u, 0xcf000000u, 0x3f000000u, 0xbf000000u,
                             0x00000001u, 0x7f7fffffu, 0xff7fffffu, 0x4b800001u};

uint32_t DrawFloatWord(std::mt19937 &gen)
{
    const uint32_t d = gen() % 8;
    if (d == 0) return kSpecial[gen() % std::size(kSpecial)];
    if (d == 1) return uint32_t(gen());
    const float f = float(int32_t(gen() % 2001) - 1000) / 8.0f;
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

void FillSkirt(std::mt19937 &gen)
{
    for (uint32_t i = 0; i < 0x13c; i += 4) Put(i, uint32_t(gen()));
    std::memset(gSkirt + 0x13c, 0x5e, 0x10);
}

Blob SkirtWords()
{
    Blob b;
    for (uint32_t i = 0; i < sizeof gSkirt; i += 4) b.push_back(Get(i));
    return b;
}

// ---- BuildHeights (0x2fb510): the skirt's faces, the world DB and the outside support as logging fakes ----
//
// Every fake call goes into a running hash and (the first 256 words) a log, so 20000 random points stay cheap.
struct HeightsWorld {
    uint32_t hash;
    Blob log;
    uint32_t toWorldCalls, inWorldCalls;
    // Drawn per seed, the same on both sides.
    uint32_t rotation;
    int32_t originX, originZ;
    bool degenerate;    // slot 14 leaves the corner outs and maps every loop tile to (0, 0)
    double level;       // slot 16
    uint32_t salt;      // the heights' and the coverage's mix
    uint32_t inWorldMode;
    double maxX, maxY;  // slots 77 / 78
    uint32_t integerSeed, realSeed;
    Blob points;        // what slot 19 saw: the count, a hash of every word, the first points
};
HeightsWorld gH;

void Log(uint32_t a)
{
    gH.hash = (gH.hash ^ a) * 16777619u;
    if (gH.log.size() < 256) gH.log.push_back(a);
}
uint32_t WordOf(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
uint32_t Mix(uint32_t a, uint32_t b)
{
    uint32_t h = (a * 0x9e3779b1u) ^ (b + 0x7f4a7c15u + (a << 6) + (a >> 2)) ^ gH.salt;
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 12;
    return h;
}

// A height as a double in st0: often not a float (the subtraction and store round it), sometimes a NaN with a payload,
// an infinity, -0, beyond the float range or a double denormal.
double HeightFor(uint32_t h)
{
    double d;
    uint64_t bits;
    switch (h % 32) {
    case 0: bits = 0x7ff8000000000000ull | (uint64_t(h) << 20); std::memcpy(&d, &bits, 8); return d;
    case 1: bits = 0xfff8000000000000ull | uint64_t(h >> 8); std::memcpy(&d, &bits, 8); return d;
    case 2: return (h & 64) ? HUGE_VAL : -HUGE_VAL;
    case 3: return -0.0;
    case 4: return (h & 64) ? 1e300 : -1e300;
    case 5: return 1e-310;
    default: return double(int32_t(h % 20001) - 10000) / 7.0;
    }
}

struct FakeObj {
    void **vt;
    uint32_t pad[3];
};
void *gFaceVT[16], *gLotVT[17], *gTerrainVT[12], *gDbVT[101], *gSupportVT[20];
FakeObj gLotTerrain{gLotVT}, gSkirtTerrain{gTerrainVT}, gDb{gDbVT}, gSupport{gSupportVT};

// cILotSkirt vf8_14 (this: the skirt + 8): writes both outs (4 bytes each) as the real one does with a lot terrain: a
// quarter turn and an offset, so the tiles of the rectangle land inside the box of its corners' images.
void __fastcall FaceToWorld(void *self, void *, int32_t x, int32_t z, int32_t *wx, int32_t *wz)
{
    Log(14), Log(uint32_t(static_cast<uint8_t *>(self) - gSkirt)), Log(uint32_t(x)), Log(uint32_t(z));
    Log(wx == wz);
    const uint32_t n = gH.toWorldCalls++;
    if (gH.degenerate) {
        if (n < 2) return;
        *wx = 0, *wz = 0;
        return;
    }
    int32_t rx = x, rz = z;
    switch (gH.rotation) {
    case 1: rx = -z, rz = x; break;
    case 2: rx = -x, rz = -z; break;
    case 3: rx = z, rz = -x; break;
    default: break;
    }
    *wx = gH.originX + rx, *wz = gH.originZ + rz;
}
double __fastcall LotLevel(void *self, void *)
{
    Log(16), Log(self == &gLotTerrain);
    return gH.level;
}
double __fastcall TileHeight(void *self, void *, int32_t x, int32_t z)
{
    Log(10), Log(self == &gSkirtTerrain), Log(uint32_t(x)), Log(uint32_t(z));
    return HeightFor(Mix(uint32_t(x), uint32_t(z)));
}
double __fastcall PointHeight(void *self, void *, float x, float z)
{
    Log(11), Log(self == &gSkirtTerrain), Log(WordOf(x)), Log(WordOf(z));
    return HeightFor(Mix(WordOf(x), WordOf(z) * 3));
}
bool __fastcall InWorld(void *self, void *, float x, float z)
{
    Log(72), Log(self == &gDb), Log(WordOf(x)), Log(WordOf(z));
    // The first point is never covered (the original's height local is uninitialised until a point is not).
    if (gH.inWorldCalls++ == 0) return false;
    if (gH.inWorldMode == 0) return false;
    if (gH.inWorldMode == 1) return true;
    return (Mix(WordOf(x), WordOf(z)) & 3) != 0;
}
double __fastcall MaxX(void *self, void *)
{
    Log(77), Log(self == &gDb);
    return gH.maxX;
}
double __fastcall MaxY(void *self, void *)
{
    Log(78), Log(self == &gDb);
    return gH.maxY;
}
void *__fastcall OutsideSupport(void *self, void *)
{
    Log(100), Log(self == &gDb);
    return &gSupport;
}
// cWorldOutsideSupport vf8_19 (0x81d410) reads the vector's begin and end only, then copies [begin, end).
void __fastcall TakePoints(void *self, void *, const uint32_t *vector)
{
    Log(19), Log(self == &gSupport);
    const auto *begin = reinterpret_cast<const uint32_t *>(uintptr_t(vector[0]));
    const auto *end = reinterpret_cast<const uint32_t *>(uintptr_t(vector[1]));
    const uint32_t words = uint32_t(end - begin);
    gH.points.push_back(words);
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < words; ++i) h = (h ^ begin[i]) * 16777619u;
    gH.points.push_back(h);
    for (uint32_t i = 0; i < words && i < 48; ++i) gH.points.push_back(begin[i]);
}

// cRZRandom's constructor 0x1b8bc8 (ours), stood in on both sides: the skirt's generator is seeded from the clock (the
// image's C runtime, never initialised here). The seed asked for is logged and the seed's state written.
cRZRandom *__fastcall StandRandom(cRZRandom *self, void *, uint32_t seed)
{
    Log(0x5eed), Log(seed);
    self->mIntegerSeed = gH.integerSeed;
    self->mRealSeed = int32_t(gH.realSeed);
    self->mUnknown = 0;
    return self;
}
cRZRandom *__fastcall StandRandomAt(cRZRandom *self, void *, uint32_t seed, uint32_t)
{
    return StandRandom(self, nullptr, seed);
}

void WireFakes()
{
    gFaceVT[14] = reinterpret_cast<void *>(&FaceToWorld);
    gLotVT[16] = reinterpret_cast<void *>(&LotLevel);
    gTerrainVT[10] = reinterpret_cast<void *>(&TileHeight);
    gTerrainVT[11] = reinterpret_cast<void *>(&PointHeight);
    gDbVT[72] = reinterpret_cast<void *>(&InWorld);
    gDbVT[77] = reinterpret_cast<void *>(&MaxX);
    gDbVT[78] = reinterpret_cast<void *>(&MaxY);
    gDbVT[100] = reinterpret_cast<void *>(&OutsideSupport);
    gSupportVT[19] = reinterpret_cast<void *>(&TakePoints);
}

// ---- AddRoadTile (0x2f7190) / ClassifyTiles (0x2fab90): the occupant manager, its occupants, their road faces and the
// tile source as logging fakes ----
struct RoadWorld {
    Blob log;
    uint32_t salt;
    uint32_t roadMode;   // 0 none, 1 every tile, 2 most, 3 some
    uint32_t flagMode;   // what slot 59 answers
    uint32_t queryMode;  // 0 always answers, 1 mixed (some refuse; some refuse but leave a face)
    uint32_t keyCount;   // keys drawn from this many values (1: all equal)
    bool nanUv;          // the quads' coordinates include NaN payloads (signalling too) and other specials
    // Keys by call order instead of the face's own (LotSkirt_ClassifyTilesLong): 0 the face's, 1 all equal, 2 ascending
    // in runs of keyRun, 3 descending in runs, 4 a sawtooth of period keyRun, 5 mostly one key with a few others, 6 the
    // adversary's keys (gAdversary), 7 those divided by keyRun (equal runs).
    uint32_t keyMode, keyRun, keyTotal, keyCalls;
};
std::vector<uint32_t> gAdversary;

// McIlroy's adversary ("A Killer Adversary for Quicksort", 1999) run against the toolchain's std::sort: keys that drive
// its partitions to the worst case, so the introsort's depth budget runs out and its heap sort finishes the range.
// Tiles still unsettled at the end keep one shared key (equal keys inside the heap sort).
std::vector<uint32_t> AdversaryKeys(uint32_t n)
{
    std::vector<uint32_t> val(n, n);
    uint32_t solid = 0, candidate = 0;
    std::vector<uint32_t> order(n);
    for (uint32_t i = 0; i < n; ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](uint32_t x, uint32_t y) {
        if (val[x] == n && val[y] == n) val[x == candidate ? x : y] = solid++;
        if (val[x] == n) candidate = x;
        else if (val[y] == n) candidate = y;
        return val[x] < val[y];
    });
    return val;
}
RoadWorld gR;

void RLog(uint32_t a) { gR.log.push_back(a); }
uint32_t RMix(uint32_t a, uint32_t b)
{
    uint32_t h = (a * 0x9e3779b1u) ^ (b + 0x7f4a7c15u + (a << 6) + (a >> 2)) ^ gR.salt;
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 12;
    return h;
}

// A counted fake: an occupant (slot 0 answers the road face) or a road face (slots 5 and 7). Counts are checked after.
struct CountedFake {
    void **vt;
    uint32_t refs;
    uint32_t id;
    uint32_t mode;
};
void *gOccupantVT[3], *gRoadFaceVT[8], *gManagerVT[11], *gTileSourceVT[60];
CountedFake gOccupants[8], gFaces[8];
FakeObj gManager{gManagerVT}, gTileSource{gTileSourceVT};

uint32_t __fastcall FakeAddRef(CountedFake *self, void *)
{
    RLog(0xadd), RLog(self->id);
    return ++self->refs;
}
uint32_t __fastcall FakeRelease(CountedFake *self, void *)
{
    RLog(0xde1), RLog(self->id);
    return --self->refs;
}
// The occupant's QueryInterface: mode 0 answers its face (counted), 1 refuses and writes nothing, 2 refuses but leaves its
// face in the out (counted; the caller releases what it finds there).
bool __fastcall OccupantQuery(CountedFake *self, void *, uint32_t iid, void **out)
{
    RLog(0x91), RLog(self->id), RLog(iid), RLog(*out == nullptr);
    if (self->mode == 1) return false;
    CountedFake *face = &gFaces[self->id & 7];
    ++face->refs;
    *out = face;
    return self->mode == 0;
}
uint32_t __fastcall FaceKey(CountedFake *self, void *)
{
    RLog(7), RLog(self->id);
    if (gR.keyMode == 0) return self->mode;
    const uint32_t n = gR.keyCalls++;
    static const uint32_t kOthers[] = {0, 0x80000000u, 0xffffffffu, 4, 6};
    switch (gR.keyMode) {
    case 1: return 0x80000005u;
    case 2: return n / gR.keyRun;
    case 3: return (gR.keyTotal - n) / gR.keyRun;
    case 4: return n % gR.keyRun;
    case 6: return n < gAdversary.size() ? gAdversary[n] : 0;
    case 7: return n < gAdversary.size() ? gAdversary[n] / gR.keyRun : 0;
    default: {
        const uint32_t h = RMix(n, 0x5e);
        return h % 16 ? 5u : kOthers[(h >> 8) % std::size(kOthers)];
    }
    }
}
// Writes all 80 bytes of the quad (four corners of {position[3], uv[2]}).
void __fastcall FaceQuad(CountedFake *self, void *, uint32_t *quad)
{
    RLog(5), RLog(self->id);
    static const uint32_t kOdd[] = {0x7fa00001u, 0xffc00007u, 0x7fc12345u, 0xff800000u, 0x80000000u, 0x00000001u};
    for (uint32_t i = 0; i < 20; ++i) {
        const uint32_t h = RMix(self->id * 31 + i, self->mode);
        if (gR.nanUv && h % 5 == 0) quad[i] = kOdd[(h >> 8) % std::size(kOdd)];
        else {
            const float f = float(int32_t(h % 4001) - 2000) / 64.0f;
            std::memcpy(&quad[i], &f, 4);
        }
    }
}
// FindOccupantsInRect (0x4a9450): empties `out` (each element released), then the matching occupants counted in; true
// when any were.
bool __fastcall FindOccupants(void *self, void *, const int32_t *rect, uint32_t type, RefPtrVector *out)
{
    RLog(10), RLog(self == &gManager), RLog(uint32_t(rect[0])), RLog(uint32_t(rect[1])), RLog(uint32_t(rect[2])),
        RLog(uint32_t(rect[3])), RLog(type), RLog(out->Size());
    for (void **p = out->mFirst; p != out->mLast; ++p)
        if (*p) VirtualCall<void(__thiscall *)(void *), 2>(*p);
    out->mLast = out->mFirst;
    const uint32_t h = RMix(uint32_t(rect[0]), uint32_t(rect[1]));
    bool road = false;
    switch (gR.roadMode) {
    case 1: road = true; break;
    case 2: road = h % 8 != 0; break;
    case 3: road = h % 3 == 0; break;
    default: break;
    }
    if (!road) return false;
    const uint32_t count = 1 + (h >> 4) % 3;
    for (uint32_t i = 0; i < count; ++i) static_cast<ServiceRefVector *>(out)->PushBack(&gOccupants[(h >> (8 + i * 3)) & 7]);
    return true;
}
int32_t __fastcall TileFlag(void *self, void *, const int32_t *rect)
{
    RLog(59), RLog(self == &gTileSource), RLog(uint32_t(rect[0])), RLog(uint32_t(rect[1])), RLog(uint32_t(rect[2])),
        RLog(uint32_t(rect[3]));
    static const int32_t kAnswers[] = {1, int32_t(0x80000000u), 0x100, -1};
    const uint32_t h = RMix(uint32_t(rect[1]) * 7, uint32_t(rect[0]));
    if (gR.flagMode == 0) return 0;
    if (gR.flagMode == 1) return kAnswers[h % 4];
    return h % 2 ? 0 : kAnswers[(h >> 3) % 4];
}

void WireRoadFakes(std::mt19937 &gen)
{
    gOccupantVT[0] = reinterpret_cast<void *>(&OccupantQuery);
    gOccupantVT[1] = reinterpret_cast<void *>(&FakeAddRef);
    gOccupantVT[2] = reinterpret_cast<void *>(&FakeRelease);
    gRoadFaceVT[1] = reinterpret_cast<void *>(&FakeAddRef);
    gRoadFaceVT[2] = reinterpret_cast<void *>(&FakeRelease);
    gRoadFaceVT[5] = reinterpret_cast<void *>(&FaceQuad);
    gRoadFaceVT[7] = reinterpret_cast<void *>(&FaceKey);
    gManagerVT[10] = reinterpret_cast<void *>(&FindOccupants);
    gTileSourceVT[59] = reinterpret_cast<void *>(&TileFlag);
    static const uint32_t kKeys[] = {5, 5, 0, 0xffffffffu, 0x80000000u, 0x7fffffffu, 1, 2};
    for (uint32_t i = 0; i < 8; ++i) {
        gOccupants[i] = {gOccupantVT, 1, 0x100 + i, gR.queryMode == 0 ? 0 : (gen() % 4 == 0 ? 1 + gen() % 2 : 0)};
        const uint32_t key = gR.keyCount == 1 ? kKeys[0] : kKeys[gen() % gR.keyCount];
        gFaces[i] = {gRoadFaceVT, 1, 0x200 + i, key};
    }
}

Blob RoadCounts()
{
    Blob b;
    for (const CountedFake &f : gOccupants) b.push_back(f.refs);
    for (const CountedFake &f : gFaces) b.push_back(f.refs);
    return b;
}

// The skirt's three tile vectors before a call: none, room to spare, or too little room (then reallocated: the
// original's std::allocator frees ours). Contents are sentinel words.
struct TileVectors {
    uint32_t mode[3];
    uint32_t size[3], capacity[3];
};
const uint32_t kTileVectorOffset[3] = {0x54, 0x60, 0x6c};
const uint32_t kTileVectorElement[3] = {8, 8, 44};

void PlaceTileVectors(const TileVectors &v)
{
    for (int i = 0; i < 3; ++i) {
        uint32_t *begin = nullptr, *end = nullptr, *cap = nullptr;
        if (v.mode[i]) {
            const uint32_t words = v.capacity[i] * kTileVectorElement[i] / 4;
            begin = std::allocator<uint32_t>().allocate(words);
            for (uint32_t w = 0; w < words; ++w) begin[w] = 0x5e000000u + i * 0x10000 + w;
            end = begin + v.size[i] * kTileVectorElement[i] / 4;
            cap = begin + words;
        }
        Put(kTileVectorOffset[i], uint32_t(uintptr_t(begin)));
        Put(kTileVectorOffset[i] + 4, uint32_t(uintptr_t(end)));
        Put(kTileVectorOffset[i] + 8, uint32_t(uintptr_t(cap)));
    }
}

// The three vectors after (size and capacity in elements, whether the block stayed, the contents), freed and their
// words in the skirt zeroed.
Blob TakeTileVectors(const uint32_t *const before[3])
{
    Blob b;
    for (int i = 0; i < 3; ++i) {
        auto *begin = reinterpret_cast<uint32_t *>(uintptr_t(Get(kTileVectorOffset[i])));
        auto *end = reinterpret_cast<uint32_t *>(uintptr_t(Get(kTileVectorOffset[i] + 4)));
        auto *cap = reinterpret_cast<uint32_t *>(uintptr_t(Get(kTileVectorOffset[i] + 8)));
        const uint32_t words = uint32_t(end - begin), capWords = uint32_t(cap - begin);
        b.push_back(words * 4 / kTileVectorElement[i]), b.push_back(capWords * 4 / kTileVectorElement[i]);
        b.push_back(begin == before[i]);
        b.insert(b.end(), begin, end);
        if (begin) std::allocator<uint32_t>().deallocate(begin, capWords);
        Put(kTileVectorOffset[i], 0), Put(kTileVectorOffset[i] + 4, 0), Put(kTileVectorOffset[i] + 8, 0);
    }
    return b;
}

TileVectors DrawTileVectors(std::mt19937 &gen, uint32_t roadMax)
{
    TileVectors v{};
    for (int i = 0; i < 3; ++i) {
        v.mode[i] = gen() % 3;
        // Room to spare holds the most a call adds; road blocks stay under 4 KB either way.
        const uint32_t ample = i == 2 ? roadMax + 4 : 70;
        v.capacity[i] = v.mode[i] == 1 ? ample + gen() % 4 : 1 + gen() % 2;
        v.size[i] = v.mode[i] == 0 ? 0 : gen() % (v.capacity[i] + 1);
    }
    return v;
}

} // namespace lotskirtbuild_test

using namespace lotskirtbuild_test;

DIFF_TEST(LotSkirt_EdgeWeight, 0x2fae40)
{
    using Fn = float(__thiscall *)(void *, int32_t, int32_t);
    const Fn original = ctx.Original<Fn>(0x2fae40);
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fae40);
        FillSkirt(gen);
        // Small rectangles that share values often (a point on both borders, or on a rectangle's two sides at once).
        for (uint32_t i = 0; i < 8; ++i)
            Put(0x34 + i * 4, gen() % 16 ? uint32_t(int32_t(gen() % 9) - 4) : uint32_t(gen()));
        const Blob before = SkirtWords();
        int32_t x = int32_t(gen() % 11) - 5, z = int32_t(gen() % 11) - 5;
        if (gen() % 16 == 0) x = int32_t(Get(0x34 + (gen() % 8) * 4));
        if (gen() % 16 == 0) z = int32_t(Get(0x34 + (gen() % 8) * 4));
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            ctx.Mark(side ? "ours" : "original");
            const float r = side ? Skirt()->EdgeWeight(x, z) : original(gSkirt, x, z);
            uint32_t w;
            std::memcpy(&w, &r, 4);
            outcome[side] = SkirtWords();
            outcome[side].push_back(w);
        }
        if (!Same(ctx, outcome[0], outcome[1], "edge weight", seed)) return;
    }
}

DIFF_TEST(LotSkirt_LotPointToWorld, 0x2fc1c0)
{
    using Fn = void(__thiscall *)(void *, float, float, float *, float *);
    const Fn original = ctx.Original<Fn>(0x2fc1c0);
    static const uint32_t kOrientations[] = {0, 1, 2, 3, 4, 5, 0x7fffffffu, 0x80000000u, 0xffffffffu, 0xfffffffdu};
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fc1c0);
        FillSkirt(gen);
        Put(0xe4, gen() % 6 ? 0x1000u : 0u); // the lot terrain: only tested for null
        Put(0x118, gen() % 4 ? uint32_t(gen() % 4) : kOrientations[gen() % std::size(kOrientations)]);
        for (uint32_t offset : {0x11cu, 0x120u}) {
            static const uint32_t kOrigins[] = {0x7fffffffu, 0x80000000u, 0x01000001u, 0xfeffffffu, 0x00ccccccu};
            const uint32_t d = gen() % 8;
            Put(offset, d < 6 ? uint32_t(int32_t(gen() % 129) - 64) : d == 6 ? kOrigins[gen() % std::size(kOrigins)]
                                                                               : uint32_t(gen()));
        }
        uint32_t xw = DrawFloatWord(gen), zw = DrawFloatWord(gen);
        float x, z;
        std::memcpy(&x, &xw, 4);
        std::memcpy(&z, &zw, 4);
        // The outs: two sentinel cells, or the x out on the object's z origin (the store comes before that read), or
        // both on one cell.
        const uint32_t where = gen() % 8;
        const Blob before = SkirtWords();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            uint32_t cells[2] = {0x5e5e5e5eu, 0x5e5e5e5eu};
            float *outX = reinterpret_cast<float *>(&cells[0]), *outZ = reinterpret_cast<float *>(&cells[1]);
            if (where == 0) outX = reinterpret_cast<float *>(gSkirt + 0x120);
            if (where == 1) outZ = outX;
            ctx.Mark(side ? "ours" : "original");
            if (side) Skirt()->LotPointToWorld(x, z, outX, outZ);
            else original(gSkirt, x, z, outX, outZ);
            outcome[side] = SkirtWords();
            outcome[side].push_back(cells[0]), outcome[side].push_back(cells[1]);
        }
        if (!Same(ctx, outcome[0], outcome[1], "lot point", seed)) return;
    }
}

DIFF_TEST(LotSkirt_BuildHeights, 0x2fb510)
{
    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x2fb510);
    WireFakes();
    Globals globals;
    globals.Set(0x10cc45c, &gDb);
    AllocatorScope allocator;
    shape::StandIn random{0x1b8bc8, &cRZRandom::Construct, &StandRandom};
    shape::CodePatch randomAt{shape::CodeOf(&cRZRandom::ConstructAt), shape::CodeOf(&StandRandomAt)};
    static const uint32_t kOrientations[] = {4, 5, 0x7fffffffu, 0x80000000u, 0xffffffffu};
    static const double kEdges[] = {640.0, 1280.0, 0.0, -25.0, -30.0, 1e-3, 100.1, 3e38, HUGE_VAL};
    for (uint32_t seed = 0; seed < 160; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fb510);
        FillSkirt(gen);
        // The rectangle (inclusive), sometimes empty in x or z (the loop runs nothing; the corners still size the box).
        const int32_t x0 = int32_t(gen() % 9) - 4, z0 = int32_t(gen() % 9) - 4;
        int32_t x1 = x0 + int32_t(gen() % 8), z1 = z0 + int32_t(gen() % 8);
        if (gen() % 16 == 0) x1 = x0 - 1 - int32_t(gen() % 3);
        if (gen() % 16 == 0) z1 = z0 - 1 - int32_t(gen() % 3);
        Put(0x34, uint32_t(x0)), Put(0x38, uint32_t(z0)), Put(0x3c, uint32_t(x1)), Put(0x40, uint32_t(z1));
        Put(0x08, uint32_t(uintptr_t(gFaceVT)));
        Put(0xe4, uint32_t(uintptr_t(&gLotTerrain)));
        Put(0xf0, uint32_t(uintptr_t(&gSkirtTerrain)));
        Put(0x118, gen() % 4 ? uint32_t(gen() % 4) : kOrientations[gen() % std::size(kOrientations)]);
        Put(0x11c, uint32_t(int32_t(gen() % 129) - 64));
        Put(0x120, uint32_t(int32_t(gen() % 129) - 64));
        HeightsWorld world{};
        world.rotation = gen() % 4;
        world.originX = int32_t(gen() % 41) - 20, world.originZ = int32_t(gen() % 41) - 20;
        world.degenerate = gen() % 10 == 0;
        {
            const uint32_t d = gen() % 8;
            uint32_t w = DrawFloatWord(gen);
            float f;
            std::memcpy(&f, &w, 4);
            world.level = d == 0 ? double(int32_t(gen() % 2001) - 1000) / 3.0 : double(f);
        }
        world.salt = uint32_t(gen());
        world.inWorldMode = gen() % 4 == 0 ? gen() % 2 : 2;
        world.maxX = kEdges[gen() % std::size(kEdges)], world.maxY = kEdges[gen() % std::size(kEdges)];
        if (gen() % 2) world.maxX = double(gen() % 3000) / 3.0;
        if (gen() % 2) world.maxY = double(gen() % 3000) / 3.0;
        world.integerSeed = uint32_t(gen());
        world.realSeed = uint32_t(gen()) | 1u;
        // The heights vector before: empty, holding enough, or holding less than the box needs (then reallocated).
        const uint32_t vectorMode = gen() % 3;
        const uint32_t oldSize = gen() % 12, oldExtra = gen() % 80;
        const Blob before = SkirtWords();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            gH = world;
            float *begin = nullptr, *end = nullptr, *cap = nullptr;
            if (vectorMode != 0) {
                const uint32_t capacity = vectorMode == 1 ? 80 + oldExtra : 1 + oldSize % 2;
                begin = std::allocator<float>().allocate(capacity);
                for (uint32_t i = 0; i < capacity; ++i) {
                    const uint32_t w = 0x5e000000u + i;
                    std::memcpy(begin + i, &w, 4);
                }
                end = begin + (vectorMode == 1 ? oldSize : 1);
                cap = begin + capacity;
            }
            Put(0x10c, uint32_t(uintptr_t(begin))), Put(0x110, uint32_t(uintptr_t(end))), Put(0x114, uint32_t(uintptr_t(cap)));
            ctx.Mark(side ? "ours" : "original");
            if (side) Skirt()->BuildHeights();
            else original(gSkirt);
            // The vector after: its size, capacity and contents, then its words in the skirt replaced by those.
            auto *b = reinterpret_cast<float *>(uintptr_t(Get(0x10c)));
            auto *e = reinterpret_cast<float *>(uintptr_t(Get(0x110)));
            auto *c = reinterpret_cast<float *>(uintptr_t(Get(0x114)));
            const uint32_t size = uint32_t(e - b), capacity = uint32_t(c - b);
            Blob heights{size, capacity, uint32_t(b == begin)};
            for (uint32_t i = 0; i < size; ++i) heights.push_back(WordOf(b[i]));
            if (b) std::allocator<float>().deallocate(b, capacity);
            Put(0x10c, 0), Put(0x110, 0), Put(0x114, 0);
            outcome[side] = SkirtWords();
            outcome[side].insert(outcome[side].end(), heights.begin(), heights.end());
            outcome[side].push_back(gH.hash), outcome[side].push_back(gH.toWorldCalls),
                outcome[side].push_back(gH.inWorldCalls);
            outcome[side].insert(outcome[side].end(), gH.log.begin(), gH.log.end());
            outcome[side].insert(outcome[side].end(), gH.points.begin(), gH.points.end());
        }
        if (!Same(ctx, outcome[0], outcome[1], "heights", seed)) return;
    }
}

DIFF_TEST(LotSkirt_AddRoadTile, 0x2f7190)
{
    using Fn = void(__thiscall *)(void *, const int32_t *, void *);
    const Fn original = ctx.Original<Fn>(0x2f7190);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2f7190);
        FillSkirt(gen);
        RoadWorld world{};
        world.salt = uint32_t(gen());
        world.queryMode = gen() % 2;
        world.keyCount = 1 + gen() % 8;
        world.nanUv = gen() % 2;
        const TileVectors vectors = DrawTileVectors(gen, 1);
        const uint32_t which = gen() % 8;
        // The tile: two cells of a local, or two words of the skirt itself.
        const uint32_t where = gen() % 6;
        const int32_t cells0[2] = {int32_t(gen()), int32_t(gen() % 2 ? gen() : gen() % 17)};
        std::mt19937 fakes{uint32_t(gen())};
        const Blob before = SkirtWords();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            gR = world;
            std::mt19937 f = fakes;
            WireRoadFakes(f);
            PlaceTileVectors(vectors);
            const uint32_t *placed[3];
            for (int i = 0; i < 3; ++i) placed[i] = reinterpret_cast<uint32_t *>(uintptr_t(Get(kTileVectorOffset[i])));
            int32_t cells[2] = {cells0[0], cells0[1]};
            const int32_t *xz = where == 0 ? reinterpret_cast<const int32_t *>(gSkirt + 0x14) : cells;
            ctx.Mark(side ? "ours" : "original");
            if (side) Skirt()->AddRoadTile(xz, &gOccupants[which]);
            else original(gSkirt, xz, &gOccupants[which]);
            outcome[side] = TakeTileVectors(placed);
            const Blob words = SkirtWords(), counts = RoadCounts();
            outcome[side].insert(outcome[side].end(), words.begin(), words.end());
            outcome[side].insert(outcome[side].end(), counts.begin(), counts.end());
            outcome[side].insert(outcome[side].end(), gR.log.begin(), gR.log.end());
        }
        if (!Same(ctx, outcome[0], outcome[1], "road tile", seed)) return;
    }
}

DIFF_TEST(LotSkirt_ClassifyTiles, 0x2fab90)
{
    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x2fab90);
    AllocatorScope allocator;
    static const int32_t kExtremes[] = {int32_t(0x80000000u), 0x7fffffff, -1, 0};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fab90);
        FillSkirt(gen);
        // The skirt rectangle (max exclusive): up to 7 x 8 tiles, sometimes empty or inverted.
        const int32_t x0 = int32_t(gen() % 9) - 4, z0 = int32_t(gen() % 9) - 4;
        int32_t x1 = x0 + int32_t(gen() % 8), z1 = z0 + int32_t(gen() % 9);
        if (gen() % 16 == 0) x1 = x0 - int32_t(gen() % 3);
        if (gen() % 16 == 0) z1 = z0 - int32_t(gen() % 3);
        Put(0x34, uint32_t(x0)), Put(0x38, uint32_t(z0)), Put(0x3c, uint32_t(x1)), Put(0x40, uint32_t(z1));
        // The lot's rectangle around or across it (its edges on and next to tile edges), sometimes empty or extreme.
        int32_t lot[4];
        lot[0] = x0 - 1 + int32_t(gen() % 9), lot[1] = z0 - 1 + int32_t(gen() % 10);
        lot[2] = lot[0] + int32_t(gen() % 5) - 1, lot[3] = lot[1] + int32_t(gen() % 5) - 1;
        for (int32_t &v : lot)
            if (gen() % 24 == 0) v = kExtremes[gen() % std::size(kExtremes)];
        for (int i = 0; i < 4; ++i) Put(0x14 + i * 4, uint32_t(lot[i]));
        Put(0xec, uint32_t(uintptr_t(&gTileSource)));
        Put(0xf4, uint32_t(uintptr_t(&gManager)));
        RoadWorld world{};
        world.salt = uint32_t(gen());
        world.roadMode = gen() % 4;
        world.flagMode = gen() % 3;
        world.queryMode = gen() % 2;
        world.keyCount = gen() % 3 == 0 ? 1 + gen() % 2 : 1 + gen() % 8; // often many equal keys
        world.nanUv = gen() % 2;
        const TileVectors vectors = DrawTileVectors(gen, 56);
        std::mt19937 fakes{uint32_t(gen())};
        const Blob before = SkirtWords();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            gR = world;
            std::mt19937 f = fakes;
            WireRoadFakes(f);
            PlaceTileVectors(vectors);
            const uint32_t *placed[3];
            for (int i = 0; i < 3; ++i) placed[i] = reinterpret_cast<uint32_t *>(uintptr_t(Get(kTileVectorOffset[i])));
            ctx.Mark(side ? "ours" : "original");
            if (side) Skirt()->ClassifyTiles();
            else original(gSkirt);
            outcome[side] = TakeTileVectors(placed);
            const Blob words = SkirtWords(), counts = RoadCounts();
            outcome[side].insert(outcome[side].end(), words.begin(), words.end());
            outcome[side].insert(outcome[side].end(), counts.begin(), counts.end());
            outcome[side].insert(outcome[side].end(), gR.log.begin(), gR.log.end());
        }
        if (!Same(ctx, outcome[0], outcome[1], "classify", seed)) return;
    }
}

// The road tiles' sort on long inputs (up to 4096 tiles): the toolchain's std::sort takes its median of nine, deeper
// partitions and (on a budget overrun) its heap sort only there. Keys mostly equal, all equal, ascending and descending
// in runs, a sawtooth, or the faces' own few; equal keys must come out in the original's order.
DIFF_TEST(LotSkirt_ClassifyTilesLong, 0x2fab90)
{
    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x2fab90);
    AllocatorScope allocator;
    static const uint32_t kSizes[] = {33, 41, 57, 100, 128, 257, 600, 1000, 1500, 2048, 3000, 4096};
    static const uint32_t kRuns[] = {1, 2, 3, 7, 32, 100};
    for (uint32_t seed = 0; seed < 2 * 8 * std::size(kSizes); ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2fab91);
        FillSkirt(gen);
        const uint32_t target = kSizes[seed % std::size(kSizes)];
        const int32_t width = int32_t(std::min<uint32_t>(target, 1 + gen() % 64));
        const int32_t depth = int32_t(target / uint32_t(width));
        const int32_t x0 = int32_t(gen() % 9) - 4, z0 = int32_t(gen() % 9) - 4;
        Put(0x34, uint32_t(x0)), Put(0x38, uint32_t(z0)), Put(0x3c, uint32_t(x0 + width)),
            Put(0x40, uint32_t(z0 + depth));
        // The lot: empty (nothing skipped) or a small block inside the rectangle.
        const uint32_t keyMode = (seed / std::size(kSizes)) % 8;
        const bool adversary = keyMode >= 6; // every tile a road, in push order
        int32_t lot[4] = {x0, z0, x0, z0};
        if (!adversary && gen() % 3 == 0) {
            lot[0] = x0 + int32_t(gen() % uint32_t(width)), lot[1] = z0 + int32_t(gen() % uint32_t(depth));
            lot[2] = lot[0] + 1 + int32_t(gen() % 3), lot[3] = lot[1] + 1 + int32_t(gen() % 3);
        }
        for (int i = 0; i < 4; ++i) Put(0x14 + i * 4, uint32_t(lot[i]));
        Put(0xec, uint32_t(uintptr_t(&gTileSource)));
        Put(0xf4, uint32_t(uintptr_t(&gManager)));
        RoadWorld world{};
        world.salt = uint32_t(gen());
        world.roadMode = adversary || gen() % 4 ? 1 : 2;
        world.flagMode = gen() % 3;
        world.queryMode = !adversary && gen() % 4 == 0;
        world.keyMode = keyMode;
        if (adversary) gAdversary = AdversaryKeys(uint32_t(width * depth));
        world.keyCount = 1 + gen() % 2;
        world.keyRun = kRuns[gen() % std::size(kRuns)];
        world.keyTotal = target + gen() % 5;
        world.nanUv = gen() % 2;
        const TileVectors vectors = DrawTileVectors(gen, target);
        std::mt19937 fakes{uint32_t(gen())};
        const Blob before = SkirtWords();
        Blob outcome[2];
        uint32_t roads = 0;
        for (int side = 0; side < 2; ++side) {
            std::memcpy(gSkirt, before.data(), sizeof gSkirt);
            gR = world;
            std::mt19937 f = fakes;
            WireRoadFakes(f);
            PlaceTileVectors(vectors);
            const uint32_t *placed[3];
            for (int i = 0; i < 3; ++i) placed[i] = reinterpret_cast<uint32_t *>(uintptr_t(Get(kTileVectorOffset[i])));
            ctx.Mark(side ? "ours" : "original");
            if (side) Skirt()->ClassifyTiles();
            else original(gSkirt);
            roads = (Get(0x70) - Get(0x6c)) / 44;
            outcome[side] = TakeTileVectors(placed);
            const Blob words = SkirtWords(), counts = RoadCounts();
            outcome[side].insert(outcome[side].end(), words.begin(), words.end());
            outcome[side].insert(outcome[side].end(), counts.begin(), counts.end());
            outcome[side].insert(outcome[side].end(), gR.log.begin(), gR.log.end());
        }
        if (!Same(ctx, outcome[0], outcome[1], "classify long", seed)) return;
        // The test's own reach: the long sizes must really sort that many road tiles.
        if (target >= 1000 && world.roadMode == 1 && world.queryMode == 0 && roads + 16 < uint32_t(width * depth)) {
            ctx.Fail("classify long: only %u road tiles of %d (seed %u)", roads, width * depth, seed);
            return;
        }
    }
}
