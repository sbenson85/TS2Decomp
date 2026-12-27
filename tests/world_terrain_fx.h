#pragma once
// The fixture for nTSWorld::cWorldTerrain (lane 261207d): one object per side (the original's constructor and destructor
// on the original side), the same planted lot terrain in each, a fake world database and message server, and a dump of
// every member. The two layouts are the same, so both objects are viewed through our class; calls through the
// cIWorldTerrain face of the original object run the original's table (0xe04688).
// fakes: cIWorldDB (ground elevation, IsInWorld, size), the message server (through lotfx)
//
// Narrowings (also on the status rows): the original constructor leaves 0x40-0x58, 0xa4-0xb4 and 0xbc as allocated and
// never touches 0xcc-0xd8 or 0x10c, so the original object is built on zeroed memory (ours starts them at zero); the
// random generator at 0xc0 is seeded from the clock and not compared. Layer indices passed to the paint calls name an
// existing layer and paint vertices are in range (the original checks neither), a tile quarter's side is 0-3 (the
// original walks uninitialised bounds for others), a tile quarter's tile lies within the lot, and a vertex names
// distinct layers.
#include "code_patch.h"
#include "difftest.h"
#include "lotfx.h"
#include "shape.h"

#include "game/game.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "world/cWorldTerrain.h"

#include <algorithm>
#include <cstring>
#include <random>
#include <vector>

namespace terrainfx {

using nTSWorld::cWorldTerrain;
using nTSWorld::tVertPaintInfo;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::P;

enum : unsigned { kWorld = lotfx::kFirstFree, kPersist, kNHood, kBase };
static_assert(kBase < svcfx::kFakes);

constexpr uint32_t kCtor = 0x8010f0, kDeletingDtor = 0x801750;
constexpr uint32_t kThresholdGlobal = 0x104edec, kOffsetGlobal = 0x104ede8, kReadFlagGlobal = 0x10df500;

inline uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}
inline uint32_t Hash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

// ---- the world's answers ----

inline float gGround[16][16];
inline int32_t gLotWidth = 4, gLotHeight = 4;

inline float __fastcall Ground(svcfx::Obj *, void *, int32_t x, int32_t y)
{
    Ev(0x7e01), Ev(uint32_t(x)), Ev(uint32_t(y));
    return gGround[y & 15][x & 15];
}
inline bool __fastcall InWorld(svcfx::Obj *, void *, float x, float y)
{
    Ev(0x7e02), Ev(Bits(x)), Ev(Bits(y));
    return x >= 0 && y >= 0 && x <= float(gLotWidth) && y <= float(gLotHeight);
}

// The message server's two slots: the type, and the height change a send carries.
// The server keeps a reference to each message until Finish, which records what is left after dropping it: a sender
// that does not release its own reference shows there.
inline std::vector<cRZMessage2Standard *> gHeld;

inline uint32_t __fastcall Send(svcfx::Obj *, void *, cRZMessage2Standard *message)
{
    message->AddRef();
    gHeld.push_back(message);
    Ev(0x7e03), Ev(message->GetType());
    const auto *words = reinterpret_cast<const uint32_t *>(message);
    Ev(words[1]), Ev(words[2] & 0xff);
    if (cIGZUnknown *const change = message->GetIGZUnknown()) {
        const auto *c = reinterpret_cast<const uint32_t *>(change);
        Ev(c[1]), Ev(c[2]), Ev(c[3]), Ev(c[4]);
        void *out = nullptr;
        Ev(change->QueryInterface(0x4b70433e, &out)), Ev(out == change), Ev(c[1]);
        if (out) change->Release();
        out = nullptr;
        Ev(change->QueryInterface(1, &out)), Ev(out == change);
        if (out) change->Release();
        Ev(change->QueryInterface(1, nullptr)), Ev(change->QueryInterface(7, &out)), Ev(c[1]);
    }
    return 1;
}
inline uint32_t __fastcall Post(svcfx::Obj *, void *, cRZMessage2Standard *message, uint32_t urgent)
{
    message->AddRef();
    gHeld.push_back(message);
    const auto *words = reinterpret_cast<const uint32_t *>(message);
    Ev(0x7e04), Ev(message->GetType()), Ev(words[1]), Ev(words[2] & 0xff), Ev(urgent & 0xff);
    return 1;
}

// The world's bounds and levels, which the lot-edge helper (0x81e800) reads: floats for x and y (slots 75-78), levels
// (88, 89) and the level height (94).
inline float __fastcall MinXF(void *, void *) { return -3.75f; }
inline float __fastcall MinYF(void *, void *) { return 2.5f; }
inline float __fastcall MaxXF(void *, void *) { return 9.25f; }
inline float __fastcall MaxYF(void *, void *) { return 11.5f; }
inline float __fastcall LevelHeight(void *, void *) { return 3.0f; }

inline void Build()
{
    lotfx::Build();
    F(lotfx::kServer).table[3] = reinterpret_cast<void *>(&Send);
    F(lotfx::kServer).table[4] = reinterpret_cast<void *>(&Post);
    F(kWorld).table[64] = reinterpret_cast<void *>(&Ground);
    F(kWorld).table[72] = reinterpret_cast<void *>(&InWorld);
    F(kWorld).table[75] = reinterpret_cast<void *>(&MinXF);
    F(kWorld).table[76] = reinterpret_cast<void *>(&MinYF);
    F(kWorld).table[77] = reinterpret_cast<void *>(&MaxXF);
    F(kWorld).table[78] = reinterpret_cast<void *>(&MaxYF);
    F(kWorld).table[94] = reinterpret_cast<void *>(&LevelHeight);
    F(kWorld).Set(88, 0, uint32_t(0));
    F(kWorld).Set(89, 0, uint32_t(3));
    F(kWorld).Set(85, 0, uint32_t(gLotWidth));
    F(kWorld).Set(86, 0, uint32_t(gLotHeight));
}
inline nTSWorld::cIWorldDB *World() { return reinterpret_cast<nTSWorld::cIWorldDB *>(&F(kWorld)); }

// The water settings of both sides, restored at the end.
class Water {
public:
    Water()
        : threshold_(*GameAddress<float>(kThresholdGlobal)), offset_(*GameAddress<float>(kOffsetGlobal)),
          read_(*GameAddress<uint8_t>(kReadFlagGlobal)), ourThreshold_(cWorldTerrain::sWaterDepthThreshold),
          ourOffset_(cWorldTerrain::sWaterSurfaceOffset), ourRead_(cWorldTerrain::sWaterParametersRead)
    {
    }
    ~Water()
    {
        *GameAddress<float>(kThresholdGlobal) = threshold_;
        *GameAddress<float>(kOffsetGlobal) = offset_;
        *GameAddress<uint8_t>(kReadFlagGlobal) = read_;
        cWorldTerrain::sWaterDepthThreshold = ourThreshold_;
        cWorldTerrain::sWaterSurfaceOffset = ourOffset_;
        cWorldTerrain::sWaterParametersRead = ourRead_;
    }
    static void Set(float threshold, float offset, bool read)
    {
        *GameAddress<float>(kThresholdGlobal) = cWorldTerrain::sWaterDepthThreshold = threshold;
        *GameAddress<float>(kOffsetGlobal) = cWorldTerrain::sWaterSurfaceOffset = offset;
        *GameAddress<uint8_t>(kReadFlagGlobal) = uint8_t(read);
        cWorldTerrain::sWaterParametersRead = read;
    }

private:
    float threshold_, offset_;
    uint8_t read_;
    float ourThreshold_, ourOffset_;
    bool ourRead_;
};

// ---- one side's object ----

// The original constructor seeds its generator from its own C runtime's clock, which was never started.
inline cRZRandom *__fastcall StandRandom(cRZRandom *self, void *, uint32_t)
{
    std::memset(self, 0, sizeof *self);
    return self;
}

struct Side {
    difftest::Context &ctx;
    bool ours;
    cWorldTerrain *t;
    Side(difftest::Context &context, bool isOurs) : ctx(context), ours(isOurs)
    {
        if (ours) {
            t = new cWorldTerrain;
            return;
        }
        void *const memory = ::operator new(cWorldTerrain::kSize);
        std::memset(memory, 0, cWorldTerrain::kSize);
        shape::StandIn random(0x1b8bc8, &cRZRandom::Construct, &StandRandom);
        ctx.Original<void *(__thiscall *)(void *)>(kCtor)(memory);
        t = static_cast<cWorldTerrain *>(memory);
    }
    Side(const Side &) = delete;
    Side &operator=(const Side &) = delete;
    ~Side()
    {
        if (ours) delete t;
        else ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kDeletingDtor)(t, 1);
    }
    // The cIWorldTerrain face: each side's own table.
    nTSWorld::cIWorldTerrain *Face() const { return t; }
};

// ---- planting ----

struct Shape {
    int32_t width, height;
    uint32_t layers;
};

inline const char *const kNames[] = {"terrain-cliff", "lottexture-a", "grass", "LotTexture-b", "sand",
                                     "a paint name long enough to leave the small buffer"};

inline void SetSizeFields(cWorldTerrain *t, int32_t w, int32_t h)
{
    t->mWidth = t->mMaxX = w;
    t->mHeight = t->mMaxY = h;
    t->mMinX = t->mMinY = 0;
    t->mCornerCount = (w + 1) * (h + 1);
    t->mPaintMaxX = w * 4;
    t->mPaintMaxY = h * 4;
    t->mPaintWidth = w * 4 + 1;
    t->mPaintHeight = h * 4 + 1;
    t->mPaintCount = t->mPaintWidth * t->mPaintHeight;
}

inline Shape ShapeFor(std::mt19937 &rng)
{
    Shape s;
    s.width = 1 + int32_t(rng() % 6);
    s.height = 1 + int32_t(rng() % 6);
    s.layers = 1 + rng() % 5;
    return s;
}

// The world's ground for a seed: levels around which the water threshold falls both ways.
inline void PlantGround(uint32_t seed, const Shape &shape)
{
    std::mt19937 rng(seed * 7 + 1);
    gLotWidth = shape.width;
    gLotHeight = shape.height;
    for (auto &row : gGround)
        for (float &g : row) g = float(rng() % 5) * 0.25f;
}

inline void PlantPaint(cWorldTerrain *t, std::mt19937 &rng)
{
    const uint32_t layers = uint32_t(t->mLayers.size());
    t->mPaint.Resize(t->mPaintWidth, t->mPaintHeight);
    for (tVertPaintInfo &v : t->mPaint.mData) {
        uint8_t order[8] = {0, 1, 2, 3, 4, 5, 6, 7};
        std::shuffle(order, order + layers, rng);
        const uint32_t used = std::min<uint32_t>(rng() % 4, layers);
        v = tVertPaintInfo{};
        for (uint32_t i = 0; i < used; ++i) v.mPaint[i] = order[i];
        v.mFlag = uint8_t(rng() % 4 == 0);
    }
    for (auto &layer : t->mLayers)
        for (uint8_t &w : layer.mWeights.mData)
            w = uint8_t(rng() % 3 ? rng() : std::initializer_list<int>{0, 1, 128, 254, 255}.begin()[rng() % 5]);
}

// The whole planted object: sizes, world, heights, water flags, layers (added through the side's own GetPaintLayer) and
// paint.
inline void Plant(Side &side, uint32_t seed, const Shape &shape)
{
    std::mt19937 rng(seed);
    cWorldTerrain *const t = side.t;
    PlantGround(seed, shape);
    t->mWorld.Assign(World());
    SetSizeFields(t, shape.width, shape.height);
    t->mHeights.Assign(new nTSWorld::c2DArray<float>);
    t->mHeights->Resize(shape.width + 1, shape.height + 1);
    for (float &h : t->mHeights->mData) h = float(int(rng() % 13) - 8) * 0.25f;
    t->mWaterFlags.Assign(new nTSWorld::c2DArray<uint8_t>);
    t->mWaterFlags->Resize(shape.width + 1, shape.height + 1);
    for (uint8_t &f : t->mWaterFlags->mData) f = uint8_t(rng() % 4);
    for (uint32_t i = 0; i < shape.layers; ++i) side.Face()->GetPaintLayer(cRZString(kNames[i]));
    t->mBaseLayer = uint8_t(rng() % shape.layers);
    PlantPaint(t, rng);
    if (!side.ours) { // the original reaches its own array bodies through the game's vtables
        const auto plant = [](auto &array) {
            using Array = std::remove_reference_t<decltype(array)>;
            *reinterpret_cast<const void **>(&array) = GameAddress<void>(Array::kVTable);
        };
        plant(*t->mHeights.Get());
        plant(*t->mWaterFlags.Get());
        plant(t->mPaint);
        for (auto &layer : t->mLayers) plant(layer.mWeights);
    }
    t->mBasePaintName = kNames[rng() % 6];
    t->mLoaded = rng() % 2 != 0;
    t->mDropLotTexturePaint = rng() % 2 != 0;
    t->mVersion = 1 + rng() % 7;
}

// ---- the dump ----

template <class T> void DumpArray(Blob &b, const nTSWorld::c2DArray<T> &a)
{
    b.insert(b.end(), {a.mRefCount, a.mWidth, a.mHeight, uint32_t(a.mData.size())});
    for (const T &v : a.mData) {
        uint32_t word = 0;
        std::memcpy(&word, &v, sizeof v);
        b.push_back(word);
    }
}

inline void Dump(Blob &b, const cWorldTerrain *t)
{
    b.insert(b.end(), {t->mLoaded, t->mDropLotTexturePaint, Hash(t->mBasePaintName.ToChar()), t->mHeights.Get() != nullptr});
    if (t->mHeights.Get()) DumpArray(b, *t->mHeights.Get());
    b.insert(b.end(), {uint32_t(t->mWidth), uint32_t(t->mHeight), uint32_t(t->mMinX), uint32_t(t->mMinY),
                       uint32_t(t->mMaxX), uint32_t(t->mMaxY), uint32_t(t->mCornerCount), uint32_t(t->mLayers.size())});
    for (const auto &layer : t->mLayers) {
        b.push_back(Hash(layer.mName.ToChar()));
        DumpArray(b, layer.mWeights);
    }
    DumpArray(b, t->mPaint);
    std::vector<std::pair<uint32_t, int32_t>> names;
    for (const auto &entry : t->mLayerByName) names.push_back({Hash(entry.first.ToChar()), entry.second});
    std::sort(names.begin(), names.end());
    b.push_back(uint32_t(names.size()));
    for (const auto &entry : names) b.insert(b.end(), {entry.first, uint32_t(entry.second)});
    b.insert(b.end(), {uint32_t(t->mPaintMaxX), uint32_t(t->mPaintMaxY), uint32_t(t->mPaintWidth),
                       uint32_t(t->mPaintHeight), uint32_t(t->mPaintCount), Bits(t->mPaintSpacing), t->mBaseLayer});
    b.push_back(uint32_t(t->mWaterVertices.size()));
    for (const auto &v : t->mWaterVertices)
        b.insert(b.end(), {uint32_t(v.x), uint32_t(v.y), Bits(v.ground), Bits(v.previous), Bits(v.current), v.flags});
    std::vector<std::pair<int32_t, int32_t>> index(t->mWaterIndex.begin(), t->mWaterIndex.end());
    std::sort(index.begin(), index.end());
    b.push_back(uint32_t(index.size()));
    for (const auto &entry : index) b.insert(b.end(), {uint32_t(entry.first), uint32_t(entry.second)});
    b.insert(b.end(), {t->mVersion, t->mUnusedCC[0], t->mUnusedCC[1], t->mUnusedCC[2],
                       t->mUnused10C, t->mWaterFlags.Get() != nullptr});
    if (t->mWaterFlags.Get()) DumpArray(b, *t->mWaterFlags.Get());
    b.push_back(t->mWorld.Get() == nullptr ? 0 : t->mWorld.Get() == World() ? 1 : 2);
    b.push_back(uint32_t(F(kWorld).refs));
}

// What the fakes saw, then the object.
inline void Finish(Blob &b, const Side &side)
{
    for (cRZMessage2Standard *const message : gHeld) b.push_back(message->Release());
    gHeld.clear();
    b.push_back(uint32_t(svcfx::gEv.size()));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    Dump(b, side.t);
}

} // namespace terrainfx
