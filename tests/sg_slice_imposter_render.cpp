// Differential tests for cTSSliceImposterCreator's rendering (src/sg/cTSSliceImposterCreator.h, lane 261130f, scout
// lane D): the slice pages' atlas vector pieces (AtlasArray::ResizeReallocate 0x3625f0, DestroyAtlasRange 0x3621a0,
// ValueConstructAtlasN 0x362840), PagePool::Place 0xb515f0, Compose 0xb51970, RenderLevel 0xb517c0, SetSize 0xb52300,
// SetTarget 0xb51ed0, AddMaterials 0xb51c40, AssignMaterials 0xb52b20, ConvertImage 0xb52d30, LoadTextureImage 0xb52e30
// and SurfaceToImage 0xb52f40.
//
// The interfaces are svcfx recording fakes (tests/ts_services_fixture.h): every call is logged with its arguments in
// order. Image fakes keep their size in value[] and their texels in gPix (with guard words before and after, so a read
// or write one texel out lands in the guard and shows in the compared buffer); the director hands out fresh fakes for
// images, surfaces and material definitions (set up by the class asked for). Each side builds its creator with our
// constructor (the fields the member reads set by the test) and runs the original's member or ours on it; compared: the
// call log, the return, the creator's state word for word, the fakes' counts, the texel buffers and the heap blocks.
//
// Nothing in the game writes mSmooth (+0x70) or mAlphaThreshold (+0x74): AddMaterials' test sets them itself.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "hook/hooks.h"
#include "gz/cSurfaceDX.h"
#include "rz/cRZString.h"
#include "sg/cTSSliceImposterCreator.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace slicerender_test {

using namespace svcfx;
using C = cTSSliceImposterCreator;
using nGZGraphic4::cAtlasNode;
using nGZGraphic4::cTextureAtlas;
using Materials = std::vector<fx::CountedRef<cIGZUnknown>>;

enum : unsigned {
    fDirector = 0, fCamera, fBuilder, fShape, fBuffer, fManip, fTexMgr, fTexture, fDevTex, fGfxTex, fSurface, fFormat,
    fDevice, fImage0, fMade0 = fImage0 + 3, fEnd = fMade0 + 8,
};
static_assert(fEnd == kFakes, "fakes");

constexpr uint32_t kImageClass = 0x1c4a276c, kSurfaceClass = 0x3b75b71b, kMaterialClass = 0x49596978;
constexpr uint32_t kCreatorTag = 0x7c000000;
constexpr unsigned kPixWords = 8192, kGuard = 1024;
uint32_t gPix[kFakes][kPixWords];
uint32_t *Data(unsigned f) { return gPix[f] + kGuard; }
unsigned Index(const Obj *self) { return unsigned(self - gObjs); }

uint32_t gNext;      // the next fake the director hands out
uint32_t gMadePad;   // the pitch padding (texels) of the images the director makes
uint32_t gCreateAnswer[2], gCreates, gCopyAnswer;
uint32_t gLockRows, gLockRowBytes;
int32_t gLockPitch;
uint32_t gSurfPix[kPixWords];

uint32_t Hash(const uint32_t *w, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; ++i) h = (h ^ w[i]) * 16777619u;
    return h;
}
void LogText(const char *text)
{
    const uint32_t size = uint32_t(std::strlen(text));
    Ev(size);
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < size; ++i) h = (h ^ uint8_t(text[i])) * 16777619u;
    Ev(h);
}
uint32_t FloatWord(float f) { return std::bit_cast<uint32_t>(f); }

// ---- images ----
uint32_t ImgWidth(Obj *o, uint32_t *a) { return (std::max)(1u, o->value[0] >> a[0]); }
uint32_t ImgHeight(Obj *o, uint32_t *a) { return (std::max)(1u, o->value[1] >> a[0]); }
uint32_t ImgPitch(Obj *o, uint32_t *a) { return a[0] ? (std::max)(1u, o->value[0] >> a[0]) * 4 : o->value[2]; }
uint32_t ImgData(Obj *o, uint32_t *) { return P(Data(Index(o))); }
uint32_t ImgInit(Obj *o, uint32_t *a)
{
    // Init(width, height, levels, format, scale, entries): the size kept, the texels set to a pattern.
    o->value[0] = a[0], o->value[1] = a[1], o->value[2] = (a[0] + gMadePad) * 4, o->value[3] = a[2];
    o->value[4] = o->value[2] * a[1];
    uint32_t *pix = gPix[Index(o)];
    for (unsigned k = 0; k < kPixWords; ++k) pix[k] = 0xcd000000u | Index(o) << 16 | k;
    return 1;
}
uint32_t ImgFill(Obj *o, uint32_t *a)
{
    const auto *colour = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    for (int i = 0; i < 4; ++i) Ev(colour[i]);
    const uint32_t value = Hash(colour, 4);
    const uint32_t words = o->value[2] / 4 * o->value[1];
    for (uint32_t k = 0; k < words && k < kPixWords - 2 * kGuard; ++k) Data(Index(o))[k] = value;
    return 1;
}
void ImageSlots(Obj &o)
{
    o.Set(6, "dddddd", 0, &ImgInit);
    o.Set(8, "d", 0, &ImgData);
    o.Set(9, "d", 0, &ImgData);
    o.Set(18, "xd", 0, &ImgFill);
    o.Set(26, "d", 0, &ImgWidth);
    o.Set(27, "d", 0, &ImgHeight);
    o.Set(28, "d", 0, &ImgPitch);
    o.Set(29, "", 0, [](Obj *self, uint32_t *) { return self->value[4]; });
    o.Set(31, "", 0, [](Obj *self, uint32_t *) { return self->value[3]; });
    o.Set(33, "", &F(fFormat));
}
// A test's image: `width` x `height`, `pad` texels more per row, `levels` levels, the texels a pattern.
void TestImage(unsigned f, uint32_t width, uint32_t height, uint32_t pad, uint32_t levels)
{
    Obj &o = F(f);
    ImageSlots(o);
    o.value[0] = width, o.value[1] = height, o.value[2] = (width + pad) * 4, o.value[3] = levels;
    o.value[4] = o.value[2] * height;
    for (unsigned k = 0; k < kPixWords; ++k) gPix[f][k] = 0xab000000u | f << 16 | k;
}

// ---- surfaces ----
uint32_t SurfCreate(Obj *, uint32_t *) { return gCreateAnswer[gCreates++ % 2]; }
uint32_t SurfLock(Obj *self, uint32_t *a)
{
    auto *lock = reinterpret_cast<nGZGraphic4::cSurfaceLock *>(uintptr_t(a[0]));
    lock->surface = reinterpret_cast<nGZGraphic4::cILockableSurface *>(self); // the fake stands in for the surface
    ++self->refs;
    lock->rect = {0, 0, LONG(gLockRowBytes / 4), LONG(gLockRows)};
    lock->bits = gSurfPix + kGuard;
    lock->pitch = gLockPitch;
    lock->rowBytes = gLockRowBytes;
    lock->rows = gLockRows;
    return uint32_t(gLockPitch);
}
void SurfaceSlots(Obj &o)
{
    o.Set(5, "", &F(fDevice));
    o.Set(16, "p", 0, [](Obj *, uint32_t *) { return gCopyAnswer; });
    o.Set(20, "", 0, [](Obj *self, uint32_t *) { return self->value[0]; });
    o.Set(21, "", 0, [](Obj *self, uint32_t *) { return self->value[1]; });
    o.Set(22, "", &F(fFormat));
    o.Set(26, "pd", 0, &SurfLock);
    o.Set(27, "p");
    o.Set(29, "pddpd", 0, &SurfCreate);
}

// ---- material definitions ----
uint32_t OneText(Obj *, uint32_t *a) { return LogText(reinterpret_cast<const char *>(uintptr_t(a[0]))), 0x10; }
uint32_t TwoTexts(Obj *, uint32_t *a)
{
    LogText(reinterpret_cast<const char *>(uintptr_t(a[0])));
    LogText(reinterpret_cast<const char *>(uintptr_t(a[1])));
    return 0x13;
}
void MaterialSlots(Obj &o)
{
    o.Set(10, "x", 0, &OneText);
    o.Set(12, "x", 0, &OneText);
    o.Set(13, "xx", 0, &TwoTexts);
}

// The director's GetClassObject(clsid, iid, out): the next fake (the last one again when they run out: both sides
// alike), set up for the class, counted, in *out.
uint32_t DirectorCreate(Obj *, uint32_t *a)
{
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(a[2]));
    Ev(Norm(*out));
    const unsigned f = gNext < fEnd ? gNext++ : fEnd - 1;
    Obj &o = F(f);
    if (a[0] == kImageClass) ImageSlots(o);
    else if (a[0] == kSurfaceClass) SurfaceSlots(o);
    else if (a[0] == kMaterialClass) MaterialSlots(o);
    ++o.refs;
    *out = P(&o);
    return 1;
}

void BuildFakes()
{
    for (unsigned f = 0; f < kFakes; ++f) F(f).Values("dddddddd");
    // Every texel store set afresh, so both sides see the same memory (SetSize's stale tiles read past an image).
    for (unsigned f = 0; f < kFakes; ++f)
        for (unsigned k = 0; k < kPixWords; ++k) gPix[f][k] = 0xee000000u | f << 16 | k;
    F(fDirector).Set(3, "ddx", 0, &DirectorCreate);
    gNext = fMade0;
    gMadePad = 0;
    gCreates = 0;
}

// ---- the creator ----
alignas(16) uint8_t gCreator[2][C::kSize];

C *MakeCreator(int side)
{
    difftest::NotCounted bookkeeping;
    C *c = new (gCreator[side]) C;
    c->mOrigin[0] = c->mOrigin[1] = 0.0f;
    c->mExtent[0] = c->mExtent[1] = 64.0f;
    AddRange(c, C::kSize, kCreatorTag);
    return c;
}
void DestroyCreator(C *c)
{
    difftest::NotCounted bookkeeping;
    c->~C();
    gEv.clear();
}

void DumpImages(Blob &b, const C::ImageVector &v)
{
    b.push_back(uint32_t(v.size())), b.push_back(uint32_t(v.capacity()));
    for (const auto &image : v) b.push_back(Norm(P(image.Get())));
}
void DumpCreator(Blob &b, const C &c)
{
    difftest::NotCounted bookkeeping;
    const char *name = c.mName.s.mString.c_str();
    b.push_back(uint32_t(std::strlen(name)));
    uint32_t h = 2166136261u;
    for (const char *p = name; *p; ++p) h = (h ^ uint8_t(*p)) * 16777619u;
    b.push_back(h);
    b.push_back(0xd1), b.push_back(c.mLevelSize);
    DumpImages(b, c.mLevelImages);
    DumpImages(b, c.mSliceImages);
    for (float f : c.mOrigin) b.push_back(FloatWord(f));
    for (float f : c.mExtent) b.push_back(FloatWord(f));
    b.push_back(0xd3), b.push_back(uint32_t(c.mHeights.size())), b.push_back(uint32_t(c.mHeights.capacity()));
    for (float f : c.mHeights) b.push_back(FloatWord(f));
    b.push_back(uint32_t(c.mSlices.size()));
    b.push_back(uint32_t(c.mBorder)), b.push_back(FloatWord(c.mTolerance)), b.push_back(FloatWord(c.mMaxHalfGap));
    b.push_back(uint8_t(c.mSmooth)), b.push_back(FloatWord(c.mAlphaThreshold)), b.push_back(c.mPageCount);
    b.push_back(0xd5), b.push_back(uint32_t(c.mLevels.size())), b.push_back(uint32_t(c.mLevels.capacity()));
    for (const C::LevelRecord &r : c.mLevels) {
        b.push_back(uint32_t(r.mTiles.size())), b.push_back(uint32_t(r.mTiles.capacity()));
        for (const auto &t : r.mTiles) b.push_back(uint32_t(t.first)), b.push_back(uint32_t(t.second));
        b.push_back(uint32_t(r.mQuads.size())), b.push_back(uint32_t(r.mQuads.capacity()));
        for (const C::Quad &q : r.mQuads) {
            uint32_t words[9];
            std::memcpy(words, &q, sizeof(words));
            b.insert(b.end(), words, words + 9);
        }
    }
}
void DumpPixels(Blob &b)
{
    for (unsigned f = fImage0; f < fEnd; ++f) b.push_back(Hash(gPix[f], kPixWords));
}

// The end of a side: the log, then `extra` words, the fakes' counts and value words.
void Finish(Blob &b)
{
    difftest::NotCounted bookkeeping;
    b.insert(b.begin(), gEv.begin(), gEv.end());
    gEv.clear();
    b.push_back(0xeeee), b.push_back(gNext);
    CaptureFakes(b);
}

const uint32_t kYes[] = {1, 0xffffff01, 0x5a5a5a02, 0x80}, kNo[] = {0, 0x100, 0xffffff00};
uint32_t Answer(std::mt19937 &r, unsigned yesIn4)
{
    return r() % 4 < yesIn4 ? kYes[r() % std::size(kYes)] : kNo[r() % std::size(kNo)];
}

// ---- the atlases ----
void RandomAtlas(cTextureAtlas &a, std::mt19937 &r)
{
    if (r() % 5 == 0) return; // never initialised: all zeros
    const int32_t w = int32_t(8 + r() % 60), h = int32_t(8 + r() % 60);
    a.Init(w, h);
    std::vector<int32_t> made;
    for (uint32_t n = r() % 8; n; --n) {
        const int32_t node = a.Allocate(int32_t(1 + r() % 20), int32_t(1 + r() % 20));
        if (node != -1) made.push_back(node);
    }
    if (!made.empty() && r() % 2) a.Free(made[r() % made.size()]);
}
void DumpAtlas(Blob &b, const cTextureAtlas &a)
{
    b.push_back(a.mRegions), b.push_back(uint32_t(a.mFreeArea));
    b.push_back(uint32_t(a.mNodes.size())), b.push_back(uint32_t(a.mNodes.capacity()));
    for (const cAtlasNode &n : a.mNodes) {
        uint32_t words[7]; // the pad bytes after `used` are left as the allocation had them (not compared)
        std::memcpy(words, &n, sizeof(words));
        b.insert(b.end(), words, words + 7);
        b.push_back(uint8_t(n.used));
    }
    b.push_back(uint32_t(a.mFreeNodes.size())), b.push_back(uint32_t(a.mFreeNodes.capacity()));
    b.insert(b.end(), a.mFreeNodes.begin(), a.mFreeNodes.end());
}
void DumpAtlases(Blob &b, const C::AtlasArray &v)
{
    b.push_back(0xa7), b.push_back(uint32_t(v.size())), b.push_back(uint32_t(v.capacity()));
    for (const cTextureAtlas &a : v) DumpAtlas(b, a);
}

bool Compare(difftest::Context &ctx, const Blob (&b)[2], const long long (&blocks)[2], const char *what, uint32_t seed)
{
    if (blocks[0] != blocks[1]) ctx.Fail("%s seed %u: heap blocks %lld vs %lld", what, seed, blocks[0], blocks[1]);
    return Same(ctx, b[0], b[1], what, seed) && blocks[0] == blocks[1];
}

} // namespace slicerender_test

using namespace slicerender_test;

// The atlas vector's pieces: ResizeReallocate past the capacity (as its callers call it), DestroyAtlasRange and
// ValueConstructAtlasN, on atlases with trees.
DIFF_TEST(SliceImposter_Atlases, 0x3625f0)
{
    using ResizeFn = void(__thiscall *)(C::AtlasArray *, size_t, const void *);
    using DestroyFn = void(__cdecl *)(cTextureAtlas *, cTextureAtlas *, std::allocator<cTextureAtlas> &);
    using ValueNFn = cTextureAtlas *(__cdecl *)(cTextureAtlas *, size_t, std::allocator<cTextureAtlas> &);
    const ResizeFn resizes[2] = {ctx.Original<ResizeFn>(0x3625f0),
                                 reinterpret_cast<ResizeFn>(MemberAddress(&C::AtlasArray::ResizeReallocate))};
    const DestroyFn destroys[2] = {ctx.Original<DestroyFn>(0x3621a0), &C::DestroyAtlasRange};
    const ValueNFn values[2] = {ctx.Original<ValueNFn>(0x362840), &C::ValueConstructAtlasN};
    std::allocator<cTextureAtlas> allocator;
    std::mt19937 r(0x25f0);
    int grown = 0;
    for (uint32_t i = 0; i < 3000; ++i) {
        const uint32_t what = r() % 3;
        Blob b[2];
        long long blocks[2] = {};
        const uint32_t seed = r();
        if (what == 0) {
            std::mt19937 g(seed);
            const uint32_t n = g() % 5, capacity = n + g() % 3;
            const size_t newSize = capacity + 1 + (g() % 3 ? g() % 4 : g() % 30);
            for (int side = 0; side < 2; ++side) {
                std::mt19937 f(seed + 1);
                C::AtlasArray v;
                v.reserve(capacity);
                v.resize(n);
                for (cTextureAtlas &a : v) RandomAtlas(a, f);
                difftest::AllocationCounter counter;
                resizes[side](&v, newSize, nullptr);
                blocks[side] = counter.Blocks();
                DumpAtlases(b[side], v);
            }
            grown += newSize > 8;
        } else if (what == 1) {
            const uint32_t n = r() % 5;
            for (int side = 0; side < 2; ++side) {
                std::mt19937 f(seed);
                alignas(cTextureAtlas) uint8_t bytes[5 * sizeof(cTextureAtlas)];
                auto *first = reinterpret_cast<cTextureAtlas *>(bytes);
                for (uint32_t k = 0; k < n; ++k) RandomAtlas(*new (first + k) cTextureAtlas, f);
                difftest::AllocationCounter counter;
                destroys[side](first, first + n, allocator);
                blocks[side] = counter.Blocks();
                b[side].push_back(n);
            }
        } else {
            const uint32_t n = r() % 5;
            for (int side = 0; side < 2; ++side) {
                alignas(cTextureAtlas) uint8_t bytes[5 * sizeof(cTextureAtlas)];
                std::memset(bytes, 0xcd, sizeof(bytes));
                auto *first = reinterpret_cast<cTextureAtlas *>(bytes);
                difftest::AllocationCounter counter;
                const cTextureAtlas *end = values[side](first, n, allocator);
                blocks[side] = counter.Blocks();
                b[side].push_back(uint32_t(end - first));
                for (size_t k = 0; k < sizeof(bytes); k += 4) {
                    uint32_t w;
                    std::memcpy(&w, bytes + k, 4);
                    b[side].push_back(w);
                }
            }
        }
        if (!Compare(ctx, b, blocks, "atlases", i) && ctx.failures.size() >= 8) return;
    }
    if (grown < 300) ctx.Fail("coverage: grown past 8 %d", grown);
}

// PagePool::Place: sequences of rectangles (some bigger than a page, some exactly a page less the border) on pools of
// any page size, border and page limit; the return, the page and corners (sentinels where left alone) and the pages.
DIFF_TEST(SliceImposter_Place, 0xb515f0)
{
    using PlaceFn = uint32_t(__thiscall *)(C::PagePool *, int32_t, int32_t, uint32_t *, float *, float *);
    const PlaceFn places[2] = {ctx.Original<PlaceFn>(0xb515f0),
                               reinterpret_cast<PlaceFn>(MemberAddress(&C::PagePool::Place))};
    static const int32_t kSizes[] = {16, 32, 64, 100, 256};
    int placed = 0, refused = 0, limited = 0, newPage = 0;
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x15f0);
        const int32_t size = kSizes[r() % std::size(kSizes)];
        const int32_t border = int32_t(r() % 4);
        const uint32_t maxPages = r() % 2 ? 0 : r() % 4;
        const uint32_t calls = 1 + r() % 30;
        std::vector<std::pair<int32_t, int32_t>> rects;
        for (uint32_t k = 0; k < calls; ++k) {
            auto one = [&]() -> int32_t {
                switch (r() % 6) {
                case 0: return size - 2 * border;            // exactly a page
                case 1: return size - 2 * border + 1;        // one too many
                case 2: return int32_t(1 + r() % uint32_t(size));
                default: return int32_t(1 + r() % uint32_t(size / 4));
                }
            };
            const int32_t w = (std::max)(1, one()), h = (std::max)(1, one());
            rects.push_back({w, h});
        }
        Blob b[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter counter;
            {
                C::PagePool pool{};
                pool.mPageSize = size, pool.mBorder = border, pool.mMaxPages = maxPages;
                for (const auto &[w, h] : rects) {
                    uint32_t page = 0x5e5e5e5e;
                    float uv[4];
                    std::memset(uv, 0x5e, sizeof(uv));
                    const uint32_t got = places[side](&pool, w, h, &page, uv, uv + 2) & 0xff;
                    b[side].push_back(got), b[side].push_back(page);
                    for (float f : uv) b[side].push_back(FloatWord(f));
                    if (side == 0) {
                        placed += got != 0, refused += got == 0;
                        limited += got == 0 && maxPages && pool.mPages.size() == maxPages;
                        newPage += got != 0 && page + 1 == pool.mPages.size() && page > 0;
                    }
                }
                DumpAtlases(b[side], pool.mPages);
                b[side].push_back(uint32_t(pool.mPageSize)), b[side].push_back(uint32_t(pool.mBorder));
                b[side].push_back(pool.mMaxPages);
            }
            blocks[side] = counter.Blocks();
        }
        if (!Compare(ctx, b, blocks, "place", seed) && ctx.failures.size() >= 8) return;
    }
    if (placed < 20000 || refused < 4000 || limited < 1000 || newPage < 2000)
        ctx.Fail("coverage: placed %d, refused %d, at the limit %d, on a new page %d", placed, refused, limited, newPage);
}

// Compose: a source part copied onto a target rectangle with a border of repeated edge texels, on corners that are
// whole texels (the rounding's exact case), fractions and near-wholes, on padded pitches.
DIFF_TEST(SliceImposter_Compose, 0xb51970)
{
    AllocatorScope allocator;
    Globals globals;
    using ComposeFn = void(__cdecl *)(void *, const float *, const float *, void *, const float *, const float *, int32_t);
    const ComposeFn composes[2] = {ctx.Original<ComposeFn>(0xb51970), reinterpret_cast<ComposeFn>(&C::Compose)};
    static const int32_t kTargets[] = {16, 32, 48, 64};
    static const float kFrom[] = {0.0f, 0.0f, 0.25f, 0.5f, 0.75f, 0.999f}, kTo[] = {0.0f, 0.0f, 0.25f, 0.5f, 0.999f};
    int whole = 0, bordered = 0;
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x1970);
        const int32_t tw = kTargets[r() % 4], th = kTargets[r() % 4];
        const int32_t border = int32_t(r() % 4);
        auto span = [&](int32_t t, int32_t &lo, int32_t &hi) {
            lo = border + 1 + int32_t(r() % uint32_t(t - 2 * border - 4));
            hi = lo + 1 + int32_t(r() % uint32_t(t - border - 1 - lo));
        };
        int32_t dx0, dx1, dy0, dy1;
        span(tw, dx0, dx1), span(th, dy0, dy1);
        const int32_t sw = tw + int32_t(r() % uint32_t(64 - tw + 1)), sh = th + int32_t(r() % uint32_t(64 - th + 1));
        const int32_t sx0 = int32_t(r() % uint32_t(sw - (dx1 - dx0) - 2)), sy0 = int32_t(r() % uint32_t(sh - (dy1 - dy0) - 2));
        const float fx0 = kFrom[r() % 6], fy0 = kFrom[r() % 6], gx = kTo[r() % 5], gy = kTo[r() % 5];
        const float fs0 = kFrom[r() % 6], fs1 = kFrom[r() % 6];
        const float sourceUv0[2] = {(float(sx0) + fs0) / float(sw), (float(sy0) + fs1) / float(sh)};
        const float sourceUv1[2] = {std::bit_cast<float>(0x7fc0dead), std::bit_cast<float>(0xffc0dead)}; // not read
        const float targetUv0[2] = {(float(dx0) + fx0) / float(tw), (float(dy0) + fy0) / float(th)};
        const float targetUv1[2] = {(float(dx1) - gx) / float(tw), (float(dy1) - gy) / float(th)};
        const uint32_t sourcePad = r() % 3 ? 0 : r() % 4, targetPad = r() % 3 ? 0 : r() % 4;
        whole += fx0 == 0.0f && gx == 0.0f && (dx0 & 1) && (dx1 & 1);
        bordered += border > 0;
        Blob b[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            BuildFakes();
            TestImage(fImage0, uint32_t(sw), uint32_t(sh), sourcePad, 1);
            TestImage(fImage0 + 1, uint32_t(tw), uint32_t(th), targetPad, 1);
            difftest::AllocationCounter counter;
            composes[side](&F(fImage0), sourceUv0, sourceUv1, &F(fImage0 + 1), targetUv0, targetUv1, border);
            blocks[side] = counter.Blocks();
            DumpPixels(b[side]);
            Finish(b[side]);
        }
        if (!Compare(ctx, b, blocks, "compose", seed) && ctx.failures.size() >= 8) return;
    }
    if (whole < 100 || bordered < 2500) ctx.Fail("coverage: odd whole corners %d, bordered %d", whole, bordered);
}

namespace slicerender_test {
// The camera (a viewer node: its slots run past the fakes' 96, so a fake of its own): Render 123 and SetOrtho 136 log
// their arguments; any other slot is null and traps.
struct Camera {
    void **vt;
};
void *gCameraVT[137];
Camera gCamera{gCameraVT};
uint32_t __fastcall CameraRender(Camera *, void *) { return Ev(0xca7b), 0; }
uint32_t __fastcall CameraOrtho(Camera *, void *, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4,
                                uint32_t a5, uint32_t a6)
{
    Ev(0xca70);
    for (uint32_t a : {a0, a1, a2, a3, a4, a5, a6}) Ev(a);
    return 0x13;
}
} // namespace slicerender_test

// RenderLevel: 1..6 levels of any level size, some images already there, levels rendered in any order from any
// camera height (the bounds' clip distances in SetOrtho).
DIFF_TEST(SliceImposter_RenderLevel, 0xb517c0)
{
    gCameraVT[123] = reinterpret_cast<void *>(&CameraRender);
    gCameraVT[136] = reinterpret_cast<void *>(&CameraOrtho);
    AllocatorScope allocator;
    Globals globals;
    gFrameworkIndex = fDirector;
    using RenderFn = void *(__thiscall *)(C *, uint32_t, void *, float);
    const RenderFn renders[2] = {ctx.Original<RenderFn>(0xb517c0),
                                 reinterpret_cast<RenderFn>(MemberAddress(&C::RenderLevel))};
    static const uint32_t kLevelSizes[] = {16, 32, 64, 0x100, 7};
    int made = 0, existing = 0, many = 0;
    for (uint32_t seed = 0; seed < 2500; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x17c0);
        const uint32_t levelSize = kLevelSizes[r() % std::size(kLevelSizes)];
        const uint32_t levels = 1 + r() % 6;
        std::vector<float> heights;
        for (uint32_t k = 0; k < levels; ++k) heights.push_back(float(int(r() % 40) - 8) * 0.75f + float(r() % 4) * 0.1f);
        const float tolerance = float(r() % 3) * 0.25f, gap = float(1 + r() % 8) * 0.25f;
        uint32_t preset[6];
        for (uint32_t &p : preset) p = r() % 3 == 0;
        std::vector<std::pair<uint32_t, float>> calls;
        for (uint32_t n = 1 + r() % 8; n; --n) calls.push_back({0, float(int(r() % 200)) * 0.5f});
        const uint32_t pick = r();
        many += levels >= 4;
        Blob b[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            BuildFakes();
            C *c = MakeCreator(side);
            {
                difftest::NotCounted bookkeeping;
                c->mLevelSize = levelSize, c->mTolerance = tolerance, c->mMaxHalfGap = gap;
                for (float h : heights) c->AddSliceHeight(h);
                c->PrepareLevels();
                for (uint32_t k = 0; k < c->mLevelImages.size(); ++k)
                    if (preset[k]) {
                        ImageSlots(F(fImage0 + k % 3));
                        c->mLevelImages[k] = fx::CountedRef<nGZSceneGraph::cIImageData>(
                            reinterpret_cast<nGZSceneGraph::cIImageData *>(&F(fImage0 + k % 3)));
                    }
                gEv.clear();
            }
            std::mt19937 p(pick);
            difftest::AllocationCounter counter;
            for (auto &[index, height] : calls) {
                index = p() % c->LevelCount();
                if (side == 0) (c->mLevelImages[index].Get() ? existing : made) += 1;
                Ev(0xc0), Ev(index), Ev(FloatWord(height));
                Ev(Norm(P(renders[side](c, index, &gCamera, height))));
            }
            blocks[side] = counter.Blocks();
            DumpCreator(b[side], *c);
            Finish(b[side]);
            DestroyCreator(c);
        }
        if (!Compare(ctx, b, blocks, "render", seed) && ctx.failures.size() >= 8) return;
    }
    if (made < 3000 || existing < 5000 || many < 1000)
        ctx.Fail("coverage: images made %d, existing %d, 4+ levels %d", made, existing, many);
}

// SetSize: 1..3 level images (padded pitches now and then: their tiles are not scanned) with random occupied tiles,
// cut onto pages; any level size, tile count and border, slice images and level records already there, origins and
// extents off the grid.
DIFF_TEST(SliceImposter_SetSize, 0xb52300)
{
    AllocatorScope allocator;
    Globals globals;
    gFrameworkIndex = fDirector;
    using SetSizeFn = void(__thiscall *)(C *, uint32_t);
    const SetSizeFn sets[2] = {ctx.Original<SetSizeFn>(0xb52300), reinterpret_cast<SetSizeFn>(MemberAddress(&C::SetSize))};
    static const uint32_t kLevelSizes[] = {16, 32, 64};
    static const uint32_t kTiles[] = {1, 2, 4, 8};
    int quads = 0, unplaced = 0, padded = 0, prior = 0, offGrid = 0;
    for (uint32_t seed = 0; seed < 2500; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x2300);
        const uint32_t levelSize = kLevelSizes[r() % 3];
        const uint32_t tiles = kTiles[r() % 4];
        const int32_t border = int32_t(r() % 3);
        const uint32_t levels = 1 + r() % 3;
        const uint32_t pads[3] = {r() % 8 ? 0 : 1 + r() % 3, r() % 8 ? 0 : 1 + r() % 3, r() % 8 ? 0 : 1 + r() % 3};
        const uint32_t density = r() % 4;
        const uint32_t pixelSeed = r();
        const uint32_t priorSlices = r() % 3 ? 0 : 1 + r() % 3;
        const uint32_t priorLevels = r() % 3 ? 0 : 1 + r() % 4;
        const uint32_t madePad = r() % 6 ? 0 : 2;
        float origin[2] = {0.0f, 0.0f}, extent[2] = {64.0f, 64.0f};
        if (r() % 3 == 0) {
            for (float &o : origin) o = float(int(r() % 200) - 100) * 0.37f;
            for (float &e : extent) e = float(int(r() % 300) - 50) * 0.41f;
            ++offGrid;
        }
        padded += pads[0] || pads[1] || pads[2];
        prior += priorSlices || priorLevels;
        Blob b[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            BuildFakes();
            gMadePad = madePad;
            C *c = MakeCreator(side);
            {
                difftest::NotCounted bookkeeping;
                c->mLevelSize = levelSize, c->mBorder = border, c->mTolerance = 0.0f;
                c->SetOrigin(origin), c->SetExtent(extent);
                for (uint32_t k = 0; k < levels; ++k) c->AddSliceHeight(float(k) * 3.0f);
                c->PrepareLevels();
                std::mt19937 px(pixelSeed);
                for (uint32_t k = 0; k < levels; ++k) {
                    TestImage(fImage0 + k, levelSize, levelSize, pads[k], 1);
                    uint32_t *data = Data(fImage0 + k);
                    const uint32_t pitch = levelSize + pads[k];
                    for (uint32_t y = 0; y < levelSize; ++y)
                        for (uint32_t x = 0; x < pitch; ++x)
                            data[y * pitch + x] = density && px() % (density * density * 24) == 0 ? px() | 1 : 0;
                    c->mLevelImages[k] = fx::CountedRef<nGZSceneGraph::cIImageData>(
                        reinterpret_cast<nGZSceneGraph::cIImageData *>(&F(fImage0 + k)));
                }
                // Slice images left from before (the last generation's: Release keeps the storage, not the images;
                // given here to see SetSize draws into what is there).
                for (uint32_t k = 0; k < priorSlices; ++k) {
                    if (k == 1) c->mSliceImages.emplace_back();
                    else {
                        TestImage(fMade0 + 7 - k, levelSize, levelSize, 0, 1);
                        c->mSliceImages.emplace_back(reinterpret_cast<nGZSceneGraph::cIImageData *>(&F(fMade0 + 7 - k)));
                    }
                }
                for (uint32_t k = 0; k < priorLevels; ++k) {
                    C::LevelRecord rec;
                    for (uint32_t n = px() % 3; n; --n) rec.mTiles.push_back({int32_t(px() % 9), int32_t(px() % 9)});
                    for (uint32_t n = px() % 3; n; --n) rec.mQuads.push_back({1, 2, 3, 4, 5, 6, 7, 8, int32_t(px() % 5)});
                    c->mLevels.push_back(std::move(rec));
                }
                c->mPageCount = 0x77;
                gEv.clear();
            }
            difftest::AllocationCounter counter;
            sets[side](c, tiles);
            blocks[side] = counter.Blocks();
            DumpCreator(b[side], *c);
            DumpPixels(b[side]);
            if (side == 0)
                for (const C::LevelRecord &rec : c->mLevels)
                    for (const C::Quad &q : rec.mQuads) quads += q.mPage >= 0, unplaced += q.mPage < 0;
            Finish(b[side]);
            DestroyCreator(c);
        }
        if (!Compare(ctx, b, blocks, "setsize", seed) && ctx.failures.size() >= 8) return;
    }
    if (quads < 20000 || unplaced < 500 || padded < 600 || prior < 1000 || offGrid < 700)
        ctx.Fail("coverage: quads %d, unplaced %d, padded %d, prior state %d, off the grid %d", quads, unplaced, padded,
                 prior, offGrid);
}

namespace slicerender_test {
uint32_t BuilderReset(Obj *, uint32_t *a) { return Ev(a[0] & 0xff), 0; }
uint32_t BuilderPosition(Obj *, uint32_t *a)
{
    const auto *xyz = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    return Ev(xyz[0]), Ev(xyz[1]), Ev(xyz[2]), 3;
}
uint32_t BuilderTexCoord(Obj *, uint32_t *a)
{
    const auto *uv = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    return Ev(uv[0]), Ev(uv[1]), 4;
}
uint32_t BuilderIndices(Obj *, uint32_t *a)
{
    Ev(a[0] & 0xff);
    const auto *indices = reinterpret_cast<const uint32_t *>(uintptr_t(a[2]));
    for (uint32_t k = 0; k < 4 && k < a[1]; ++k) Ev(indices[k]);
    return 5;
}
float AnyFloat(std::mt19937 &r)
{
    switch (r() % 4) {
    case 0: return std::bit_cast<float>(uint32_t(r()));
    case 1: return float(r() % 65) / 64.0f;
    default: return float(int(r() % 129) - 32) * 0.5f;
    }
}
} // namespace slicerender_test

// SetTarget: the level records' quads (pages -1 among them, any corner values) written into the mesh builder: the
// front faces level by level, the back faces last quad first.
DIFF_TEST(SliceImposter_SetTarget, 0xb51ed0)
{
    AllocatorScope allocator;
    Globals globals;
    using TargetFn = void(__thiscall *)(C *, void *);
    const TargetFn targets[2] = {ctx.Original<TargetFn>(0xb51ed0), reinterpret_cast<TargetFn>(MemberAddress(&C::SetTarget))};
    int written = 0, skipped = 0, bigPages = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x1ed0);
        const uint32_t levels = r() % 5;
        const uint32_t extra = r() % 4 ? 0 : 1 + r() % 2; // records past the slices (left alone)
        const uint32_t fill = r();
        Blob b[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            BuildFakes();
            Obj &builder = F(fBuilder);
            builder.Set(0, "x", 0, &BuilderReset);
            builder.Set(1, "", 0x11);
            builder.Set(9, "x", 0, &BuilderPosition);
            builder.Set(11, "xd", 0, &BuilderTexCoord);
            builder.Set(27, "x", 0, &OneText);
            builder.Set(28, "", 0x1c);
            builder.Set(29, "", 0x1d);
            builder.Set(34, "xdxd", 0, &BuilderIndices);
            C *c = MakeCreator(side);
            {
                difftest::NotCounted bookkeeping;
                std::mt19937 f(fill);
                c->mTolerance = 0.0f;
                for (uint32_t k = 0; k < levels; ++k) c->AddSliceHeight(float(int(f() % 60) - 10) * 0.6f);
                c->SyncHeights();
                const size_t records = c->mSlices.size() + extra;
                for (size_t k = 0; k < records; ++k) {
                    C::LevelRecord rec;
                    for (uint32_t n = f() % 5; n; --n) {
                        C::Quad q;
                        q.mX0 = AnyFloat(f), q.mY0 = AnyFloat(f), q.mX1 = AnyFloat(f), q.mY1 = AnyFloat(f);
                        q.mU0 = AnyFloat(f), q.mV0 = AnyFloat(f), q.mU1 = AnyFloat(f), q.mV1 = AnyFloat(f);
                        q.mPage = f() % 4 == 0 ? -1 - int32_t(f() % 2) : f() % 8 == 0 ? int32_t(f() % 100000) : int32_t(f() % 6);
                        rec.mQuads.push_back(q);
                        if (side == 0) {
                            if (k < c->mSlices.size()) (q.mPage < 0 ? skipped : written) += 1;
                            bigPages += q.mPage >= 10;
                        }
                    }
                    c->mLevels.push_back(std::move(rec));
                }
                gEv.clear();
            }
            difftest::AllocationCounter counter;
            targets[side](c, &builder);
            blocks[side] = counter.Blocks();
            DumpCreator(b[side], *c);
            Finish(b[side]);
            DestroyCreator(c);
        }
        if (!Compare(ctx, b, blocks, "settarget", seed) && ctx.failures.size() >= 8) return;
    }
    if (written < 8000 || skipped < 2000 || bigPages < 300)
        ctx.Fail("coverage: quads written %d, skipped %d, big page numbers %d", written, skipped, bigPages);
}

namespace slicerender_test {
const char *const kNames[] = {"imposter", "", "lot_42", "a name longer than the short buffer", "N001_Lot7"};
// mSmooth and mAlphaThreshold: nothing in the game writes them (the constructor's false and 0 stay); set here.
const float kThresholds[] = {0.0f, 0.0f, -1.0f, 0.5f, 0.25f, 1e-3f, 123.456f, -0.0f};
} // namespace slicerender_test

// AddMaterials: 0..5 pages, any name, smoothing and alpha threshold, materials already in the vector (with and
// without spare capacity).
DIFF_TEST(SliceImposter_AddMaterials, 0xb51c40)
{
    AllocatorScope allocator;
    Globals globals;
    gFrameworkIndex = fDirector;
    using AddFn = void(__thiscall *)(C *, Materials *);
    const AddFn adds[2] = {ctx.Original<AddFn>(0xb51c40), reinterpret_cast<AddFn>(MemberAddress(&C::AddMaterials))};
    int smooth = 0, threshold = 0, pages = 0;
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x1c40);
        const uint32_t pageCount = r() % 6;
        const char *name = kNames[r() % std::size(kNames)];
        const bool smoothing = r() % 3 == 0;
        const float alpha = kThresholds[r() % std::size(kThresholds)];
        const uint32_t old = r() % 3, spare = r() % 2 ? 0 : r() % 6;
        smooth += smoothing && pageCount, threshold += alpha > 0.0f && pageCount, pages += pageCount >= 3;
        Blob b[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            BuildFakes();
            C *c = MakeCreator(side);
            Materials materials;
            {
                difftest::NotCounted bookkeeping;
                c->SetName(name);
                c->mPageCount = pageCount, c->mSmooth = smoothing, c->mAlphaThreshold = alpha;
                materials.reserve(old + spare);
                for (uint32_t k = 0; k < old; ++k) materials.emplace_back(reinterpret_cast<cIGZUnknown *>(&F(fImage0 + k)));
                gEv.clear();
            }
            difftest::AllocationCounter counter;
            adds[side](c, &materials);
            blocks[side] = counter.Blocks();
            {
                difftest::NotCounted bookkeeping;
                b[side].push_back(uint32_t(materials.size())), b[side].push_back(uint32_t(materials.capacity()));
                for (const auto &m : materials) b[side].push_back(Norm(P(m.Get())));
            }
            DumpCreator(b[side], *c);
            Finish(b[side]);
            {
                difftest::NotCounted bookkeeping;
                Materials().swap(materials);
            }
            DestroyCreator(c);
        }
        if (!Compare(ctx, b, blocks, "addmaterials", seed) && ctx.failures.size() >= 8) return;
    }
    if (smooth < 400 || threshold < 600 || pages < 800)
        ctx.Fail("coverage: smoothing %d, thresholds %d, 3+ pages %d", smooth, threshold, pages);
}

// AssignMaterials: each page's material bound to both its groups, 0..5 pages, any name.
DIFF_TEST(SliceImposter_AssignMaterials, 0xb52b20)
{
    AllocatorScope allocator;
    Globals globals;
    using AssignFn = void(__thiscall *)(C *, void *);
    const AssignFn assigns[2] = {ctx.Original<AssignFn>(0xb52b20),
                                 reinterpret_cast<AssignFn>(MemberAddress(&C::AssignMaterials))};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x2b20);
        const uint32_t pageCount = seed % 7 == 6 ? 12 : seed % 6;
        const char *name = kNames[r() % std::size(kNames)];
        Blob b[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            BuildFakes();
            F(fShape).Set(34, "xx", 0, &TwoTexts);
            C *c = MakeCreator(side);
            {
                difftest::NotCounted bookkeeping;
                c->SetName(name);
                c->mPageCount = pageCount;
                gEv.clear();
            }
            difftest::AllocationCounter counter;
            assigns[side](c, &F(fShape));
            blocks[side] = counter.Blocks();
            DumpCreator(b[side], *c);
            Finish(b[side]);
            DestroyCreator(c);
        }
        if (!Compare(ctx, b, blocks, "assignmaterials", seed) && ctx.failures.size() >= 8) return;
    }
}

namespace slicerender_test {
uint32_t gBufBits[kPixWords];
uint32_t gBufWidth, gBufHeight, gBufReady, gBufInit, gBufLock, gColorFormat, gColorBits;
uint32_t BufColorType(Obj *, uint32_t *a)
{
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    out[0] = gColorFormat, out[1] = gColorBits;
    return a[0];
}
void BufferSlots(Obj &o)
{
    o.Set(3, "dddd", 0, [](Obj *, uint32_t *) { return gBufInit; });
    o.Set(4, "", 0x44);
    o.Set(6, "d", 0, [](Obj *, uint32_t *) { return gBufLock; });
    o.Set(7, "d", 0x77);
    o.Set(9, "", 0, [](Obj *, uint32_t *) { return gBufWidth; });
    o.Set(10, "", 0, [](Obj *, uint32_t *) { return gBufHeight; });
    o.Set(15, "p", 0, &BufColorType);
    o.Set(34, "", gBufBits + kGuard);
    o.Set(39, "", 0, [](Obj *, uint32_t *) { return gBufReady; });
}
} // namespace slicerender_test

// ConvertImage: a missing image or buffer, a level at or past the count, a buffer of the level's size or not (its
// IsReady, Init and Lock answering with junk upper bytes), the bytes copied.
DIFF_TEST(SliceImposter_ConvertImage, 0xb52d30)
{
    AllocatorScope allocator;
    Globals globals;
    using ConvertFn = uint32_t(__cdecl *)(void *, uint32_t, void *);
    const ConvertFn converts[2] = {ctx.Original<ConvertFn>(0xb52d30), reinterpret_cast<ConvertFn>(&C::ConvertImage)};
    int copied = 0, resized = 0, pastCount = 0;
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x2d30);
        const bool noImage = r() % 12 == 0, noBuffer = r() % 12 == 0;
        const uint32_t w = 1 + r() % 64, h = 1 + r() % 64, levels = 1 + r() % 4;
        const uint32_t level = r() % 5 == 0 ? levels - r() % 2 + (r() % 4 == 0) : r() % levels;
        const uint32_t lw = (std::max)(1u, w >> level), lh = (std::max)(1u, h >> level);
        const uint32_t sizeCase = r() % 4;
        const uint32_t bw = sizeCase == 1 ? lw + 1 : lw, bh = sizeCase == 2 ? lh - 1 : sizeCase == 3 ? lh + 3 : lh;
        const uint32_t total = r() % 3 ? w * 4 * h : (r() % (w * 4 * h)) & ~3u;
        const uint32_t ready = Answer(r, 2), init = Answer(r, 2), lock = Answer(r, 3);
        const uint32_t format = r() % 4, bits = 8 * (1 + r() % 4);
        Blob b[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            BuildFakes();
            TestImage(fImage0, w, h, 0, levels);
            F(fImage0).value[4] = total;
            BufferSlots(F(fBuffer));
            gBufWidth = bw, gBufHeight = bh, gBufReady = ready, gBufInit = init, gBufLock = lock;
            gColorFormat = format, gColorBits = bits;
            for (unsigned k = 0; k < kPixWords; ++k) gBufBits[k] = 0xbb000000u | k;
            difftest::AllocationCounter counter;
            const uint32_t got =
                converts[side](noImage ? nullptr : &F(fImage0), level, noBuffer ? nullptr : &F(fBuffer)) & 0xff;
            blocks[side] = counter.Blocks();
            b[side].push_back(got), b[side].push_back(Hash(gBufBits, kPixWords));
            if (side == 0) {
                copied += got != 0, resized += got != 0 && (bw != lw || bh != lh);
                pastCount += !noImage && level >= levels;
            }
            Finish(b[side]);
        }
        if (!Compare(ctx, b, blocks, "convert", seed) && ctx.failures.size() >= 8) return;
    }
    if (copied < 1000 || resized < 100 || pastCount < 300)
        ctx.Fail("coverage: copied %d, copied after a failed re-initialisation %d, levels past the count %d", copied,
                 resized, pastCount);
}

namespace slicerender_test {
uint32_t gTexId, gHasTexture, gHasDevice, gQueryAnswer, gQuerySets, gHasSurface, gStandAnswer;
uint32_t __cdecl StandSurfaceToImage(void *surface, void *image, uint32_t flip)
{
    Ev(0x2f40), Ev(Norm(P(surface))), Ev(Norm(P(image))), Ev(flip & 0xff);
    return gStandAnswer;
}
uint32_t TexFind(Obj *, uint32_t *a) { return LogText(reinterpret_cast<const char *>(uintptr_t(a[0]))), gTexId; }
uint32_t DevQuery(Obj *, uint32_t *a)
{
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(a[1]));
    Ev(Norm(*out));
    if (gQuerySets) {
        ++F(fGfxTex).refs;
        *out = P(&F(fGfxTex));
    }
    return gQueryAnswer;
}
} // namespace slicerender_test

// LoadTextureImage: the named texture (none, -1 from the manager), its device texture, the graphics texture it answers
// for (QueryInterface's answers with junk upper bytes, the out pointer set or not) and its surface, each missing in
// turn; SurfaceToImage stood in (its answer with junk upper bytes).
DIFF_TEST(SliceImposter_LoadTextureImage, 0xb52e30)
{
    AllocatorScope allocator;
    Globals globals;
    globals.Set(0x10f8f94, &F(fTexMgr));
    shape::StandIn surfaceToImage(0xb52f40, &C::SurfaceToImage, &StandSurfaceToImage);
    using LoadFn = uint32_t(__cdecl *)(const char *, void *, uint32_t);
    const LoadFn loads[2] = {ctx.Original<LoadFn>(0xb52e30), reinterpret_cast<LoadFn>(&C::LoadTextureImage)};
    static const char *const kTextures[] = {"floorLightMap_0", "", "a_texture_name_longer_than_the_buffer"};
    int reached = 0, loaded = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x2e30);
        const char *name = kTextures[r() % 3];
        const uint32_t id = r() % 6 == 0 ? 0xffffffffu : r() % 50;
        const uint32_t hasTexture = r() % 6 != 0, hasDevice = r() % 6 != 0, hasSurface = r() % 6 != 0;
        const uint32_t query = Answer(r, 3), sets = (query & 0xff) ? 1 : r() % 4 == 0; // (a yes without the pointer traps both)
        const uint32_t stand = Answer(r, 2);
        const uint32_t flip = r() % 2 ? r() % 2 : (r() & ~0xffu) | (r() % 2);
        Blob b[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            BuildFakes();
            gTexId = id, gHasTexture = hasTexture, gHasDevice = hasDevice, gQueryAnswer = query, gQuerySets = sets;
            gHasSurface = hasSurface, gStandAnswer = stand;
            Obj &manager = F(fTexMgr);
            manager.Set(17, "x", 0, &TexFind);
            manager.Set(18, "d");
            manager.Set(19, "d");
            manager.Set(23, "d", hasTexture ? &F(fTexture) : nullptr);
            F(fTexture).Set(8, "d", hasDevice ? &F(fDevTex) : nullptr);
            F(fDevTex).Set(0, "dx", 0, &DevQuery);
            F(fGfxTex).Set(26, "d", hasSurface ? &F(fSurface) : nullptr);
            difftest::AllocationCounter counter;
            const uint32_t got = loads[side](name, &F(fImage0), flip) & 0xff;
            blocks[side] = counter.Blocks();
            b[side].push_back(got);
            if (side == 0) {
                for (uint32_t w : gEv) reached += w == 0x2f40;
                loaded += got != 0;
            }
            Finish(b[side]);
        }
        if (!Compare(ctx, b, blocks, "loadtexture", seed) && ctx.failures.size() >= 8) return;
    }
    if (reached < 800 || loaded < 300) ctx.Fail("coverage: SurfaceToImage reached %d, loaded %d", reached, loaded);
}

namespace slicerender_test {
uint32_t ManipCopy(Obj *, uint32_t *a)
{
    for (unsigned i : {1u, 3u}) {
        const auto *rect = reinterpret_cast<const uint32_t *>(uintptr_t(a[i]));
        for (int k = 0; k < 4; ++k) Ev(rect[k]);
    }
    Ev(*reinterpret_cast<const uint32_t *>(uintptr_t(a[4])));
    return 1;
}
} // namespace slicerender_test

// SurfaceToImage: the staging and converted surfaces made (either Create failing, the copy into staging failing), the
// converted surface's rows copied into the image both ways round, any lock pitch and row size.
DIFF_TEST(SliceImposter_SurfaceToImage, 0xb52f40)
{
    AllocatorScope allocator;
    Globals globals;
    gFrameworkIndex = fDirector;
    globals.Set(0x10ca990, &F(fManip));
    using SurfaceFn = uint32_t(__cdecl *)(void *, void *, uint32_t);
    const SurfaceFn copies[2] = {ctx.Original<SurfaceFn>(0xb52f40), reinterpret_cast<SurfaceFn>(&C::SurfaceToImage)};
    int done = 0, flipped = 0, failed = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 r(seed * 2654435761u + 0x2f40);
        const uint32_t sw = 1 + r() % 64, sh = 1 + r() % 64;
        const uint32_t iw = 1 + r() % 64, ih = 1 + r() % 64, pad = r() % 3 ? 0 : r() % 4;
        const uint32_t create0 = Answer(r, 3), create1 = Answer(r, 3), copy = Answer(r, 3);
        const uint32_t rows = r() % 4 ? ih : r() % (ih + 1);
        const uint32_t rowBytes = r() % 3 ? iw * 4 : (r() % (iw + 1)) * 4;
        const int32_t lockPitch = int32_t(rowBytes + (r() % 3 ? 0 : 4 * (r() % 5)));
        const uint32_t flip = r() % 2 ? r() % 2 : (r() & ~0xffu) | (r() % 2);
        const uint32_t pixels = r();
        Blob b[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            BuildFakes();
            SurfaceSlots(F(fSurface));
            F(fSurface).value[0] = sw, F(fSurface).value[1] = sh;
            F(fManip).Set(3, "pxpxx", 0, &ManipCopy);
            TestImage(fImage0, iw, ih, pad, 1);
            gCreateAnswer[0] = create0, gCreateAnswer[1] = create1, gCopyAnswer = copy;
            gLockRows = rows, gLockRowBytes = rowBytes, gLockPitch = lockPitch;
            std::mt19937 px(pixels);
            for (uint32_t &w : gSurfPix) w = px();
            difftest::AllocationCounter counter;
            const uint32_t got = copies[side](&F(fSurface), &F(fImage0), flip) & 0xff;
            blocks[side] = counter.Blocks();
            b[side].push_back(got);
            DumpPixels(b[side]);
            if (side == 0) done += got != 0, flipped += got != 0 && (flip & 0xff), failed += got == 0;
            Finish(b[side]);
        }
        if (!Compare(ctx, b, blocks, "surfacetoimage", seed) && ctx.failures.size() >= 8) return;
    }
    if (done < 1000 || flipped < 400 || failed < 800)
        ctx.Fail("coverage: done %d, flipped %d, failed %d", done, flipped, failed);
}
