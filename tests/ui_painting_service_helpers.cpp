// Differential tests for the ui_image helpers implemented in src/ui/cTSUIPaintingService.size.cpp (lane 261219r):
//   0x743877 ui_image::LoadUIImageResource
//   0x741d03 ui_image::ApplyAlphaMask
//   0x743fad ui_image::BicubicResample
//   0x74437e ui_image::ResampleBuffer
//   0x7444d5 ui_image::ScaleBuffer
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "gz/PixelFormatConverter.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ui/cTSUIPaintingService.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace painting_helpers_test {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

constexpr uint32_t kResMgrCell = 0x10f51a8;

// ---- LoadUIImageResource (0x743877) fake ----

struct FakeBufferResource : cIGZPersistBufferResource {
    uint32_t refs = 0;
    uint32_t queryResult = 0;
    uint32_t queryIid = 0;
    void *queryOutObj = nullptr;
    void **lastOut = nullptr;
    int queryCalls = 0;
    int addRefCalls = 0;
    int releaseCalls = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { ++addRefCalls; return ++refs; }
    uint32_t Release() override { ++releaseCalls; return --refs; }
    cIGZBuffer *GetBuffer() override { return nullptr; }
    bool QueryBuffer(uint32_t iid, void **out) override
    {
        ++queryCalls;
        queryIid = iid;
        lastOut = out;
        Ev(0x743804);
        Ev(iid);
        if ((queryResult & 1u) && out) *out = queryOutObj;
        return static_cast<uint8_t>(queryResult) != 0;
    }
    void SetBuffer(cIGZBuffer *) override {}
};

struct FakeResMgr : cIGZPersistResourceManager {
    FakeBufferResource *resource = nullptr;
    uint32_t getResult = 0;
    cGZPersistResourceKey lastKey{};
    uint32_t lastIid = 0;
    uint32_t lastFlags = 0;
    uint32_t lastReserved = 0;
    int getCalls = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cGZRawBool GetResource(const cGZPersistResourceKey &key, uint32_t riid, void **out, uint32_t loadFlags,
                           uint32_t reserved) override
    {
        ++getCalls;
        lastKey = key;
        lastIid = riid;
        lastFlags = loadFlags;
        lastReserved = reserved;
        Ev(0x743803);
        Ev(key.type);
        Ev(key.group);
        Ev(key.instance);
        Ev(key.resource);
        Ev(riid);
        Ev(loadFlags);
        Ev(reserved);
        if (resource && out) {
            resource->AddRef();
            *out = resource;
        }
        return getResult;
    }
    cGZRawBool GetResourceFromSegment(const cGZPersistResourceKey &, uint32_t, void **, uint32_t, uint32_t,
                                      cIGZPersistDBSegment *) override { return 0; }
    uint8_t GetPrivateResource(const cGZPersistResourceKey &, uint32_t, void **, uint32_t, uint32_t) override { return 0; }
    uint8_t CreateResourceWithNewKey(uint32_t, uint32_t, void **, uint32_t, uint32_t) override { return 0; }
    uint8_t GetNewResource(const cGZPersistResourceKey &, uint32_t, void **, uint32_t, uint32_t) override { return 0; }
    cGZRawBool CacheResource(cIGZPersistResource *) override { return 0; }
    cGZRawBool CacheResourceWithKey(const cGZPersistResourceKey &, cIGZPersistResource *) override { return 0; }
    uint8_t ForgetResource(const cGZPersistResourceKey &) override { return 0; }
    uint8_t IsResourceCached(const cGZPersistResourceKey &) override { return 0; }
    uint8_t SaveResources(const cGZPersistResourceKeyRange &, cIGZPersistDBSegment *) override { return 0; }
    uint8_t SaveResource(const cGZPersistResourceKey &, cIGZPersistDBSegment *) override { return 0; }
    uint8_t SaveResourceTo(cIGZPersistResource *, const cGZPersistResourceKey &, cIGZPersistDBSegment *) override { return 0; }
    uint8_t TestForKey(const cGZPersistResourceKey &) override { return 0; }
    uint32_t GetCachedKeyList(cIGZPersistResourceKeyList *, cIGZPersistResourceKeyFilter *) override { return 0; }
    uint32_t GetCachedKeyListOfType(cIGZPersistResourceKeyList *, uint32_t) override { return 0; }
    uint32_t GetResourceKeyList(cIGZPersistResourceKeyList *, cIGZPersistResourceKeyFilter *) override { return 0; }
    uint32_t GetResourceKeyListOfType(cIGZPersistResourceKeyList *, uint32_t) override { return 0; }
    uint8_t RegisterFactory(uint32_t, uint32_t, cIGZPersistResourceFactory *) override { return 0; }
    uint8_t UnregisterFactory(uint32_t) override { return 0; }
    cGZRawBool FindFactoryByType(uint32_t, cIGZPersistResourceFactory **) override { return 0; }
    cGZRawBool FindFactoryForKey(const cGZPersistResourceKey &, cIGZPersistResourceFactory **) override { return 0; }
    cGZRawBool FindFactory(cIGZPersistResource *, cIGZPersistResourceFactory **) override { return 0; }
    uint32_t GetFactoryCount() override { return 0; }
    cIGZPersistResourceFactory *GetFactoryAt(uint32_t) override { return nullptr; }
    cGZRawBool AddSegment(cIGZPersistDBSegment *) override { return 0; }
    cGZRawBool AddSegmentToFront(cIGZPersistDBSegment *) override { return 0; }
    uint8_t AddSegmentToBack(cIGZPersistDBSegment *) override { return 0; }
    uint8_t RemoveSegment(cIGZPersistDBSegment *) override { return 0; }
    uint8_t IsSegmentRegistered(cIGZPersistDBSegment *) override { return 0; }
    uint8_t FlushSegments() override { return 0; }
    uint8_t FindSegmentWithID(uint32_t, cIGZPersistDBSegment **) override { return 0; }
    uint8_t FindSegmentWithKey(const cGZPersistResourceKey &, cIGZPersistDBSegment **) override { return 0; }
    uint32_t GetSegmentCount() override { return 0; }
    cIGZPersistDBSegment *GetSegmentAt(uint32_t) override { return nullptr; }
    uint8_t ForEachSegment(cGZPersistSegmentPredicate, uint32_t) override { return 0; }
    uint32_t GetSegments(cIGZPersistDBSegment **, uint32_t *) override { return 0; }
    uint8_t OpenRecord(const cGZPersistResourceKey &, cIGZPersistDBRecord **, uint32_t) override { return 0; }
    uint8_t CloseRecord(const cGZPersistResourceKey &, cIGZPersistDBRecord *const *) override { return 0; }
    uint8_t AddCacheStrategy(cIGZPersistCacheStrategy *) override { return 0; }
    uint8_t RemoveCacheStrategy(cIGZPersistCacheStrategy *) override { return 0; }
    uint8_t GetAutoPurge() override { return 0; }
    void SetAutoPurge(uint32_t) override {}
    uint8_t AdvanceCacheGenerations() override { return 0; }
    void SetDefaultSegment(cIGZPersistDBSegment *) override {}
    cIGZPersistDBSegment *GetDefaultSegment() override { return nullptr; }
    uint32_t FlushDefaultSegment() override { return 0; }
    uint8_t FindCachedResource(const cGZPersistResourceKey &, uint32_t, void **) override { return 0; }
    uint8_t AddToCache(const cGZPersistResourceKey &, cIGZPersistResource *) override { return 0; }
    uint8_t CreateResource(const cGZPersistResourceKey &, uint32_t, void **, uint32_t, uint32_t) override { return 0; }
    uint8_t LoadResource(const cGZPersistResourceKey &, uint32_t, void **, uint32_t, uint32_t,
                         cIGZPersistDBSegment *) override { return 0; }
    uint8_t LoadResourceFromSegment(const cGZPersistResourceKey &, cIGZPersistResourceFactory *,
                                    cIGZPersistDBSegment *, uint32_t, void **, uint32_t, uint32_t) override { return 0; }
};

// ---- Simple in-memory cIGZBuffer fake for ApplyAlphaMask / ResampleBuffer / ScaleBuffer ----

struct MemoryBuffer : cIGZBuffer {
    uint32_t id = 0;
    uint32_t refs = 1;
    uint32_t width = 0;
    uint32_t height = 0;
    cGZColorType format{9, 32};
    uint32_t stride = 0;
    std::vector<uint8_t> pixels;
    uint32_t lockResult = 1;
    uint32_t initResult = 1;
    uint32_t qiResult = 1;
    int lockFailAt = -1;
    int lockCount = 0;
    int boundsCalls = 0;
    int setPixelCalls = 0;
    uint32_t lastLockFlag = 0;
    uint32_t lastUnlockFlag = 0;
    uint32_t getWidthOverride = 0;
    uint32_t getHeightOverride = 0;
    bool useSizeOverride = false;

    void ResetPixels(uint32_t w, uint32_t h, cGZColorType fmt, uint32_t seed)
    {
        width = w;
        height = h;
        format = fmt;
        const uint32_t bpp = fmt.bits >> 3;
        stride = w * bpp + (seed & 3u) * 4u; // exercise non-tight strides
        pixels.assign(size_t(stride) * h + 16u, 0xcd);
        std::mt19937 rng(seed);
        for (uint32_t y = 0; y < h; ++y) {
            for (uint32_t x = 0; x < w * bpp; ++x) {
                pixels[size_t(y) * stride + x] = uint8_t(rng());
            }
        }
    }

    uint32_t BytesPerPixel() const { return format.bits >> 3; }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        Ev(0xbb00 | id);
        Ev(iid);
        if ((qiResult & 1u) && out) {
            AddRef();
            *out = this;
        }
        return static_cast<uint8_t>(qiResult) != 0;
    }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override { return refs ? --refs : 0; }
    bool Init(uint32_t w, uint32_t h, uint32_t fmt, uint32_t bits) override
    {
        Ev(0xbb30 | id);
        Ev(w);
        Ev(h);
        Ev(fmt);
        Ev(bits);
        if ((initResult & 1u) != 0) {
            width = w;
            height = h;
            format = {fmt, bits};
            stride = w * (bits >> 3);
            pixels.assign(size_t(stride) * h + 16u, 0x55);
        }
        return static_cast<uint8_t>(initResult) != 0;
    }
    bool Shutdown() override { return true; }
    bool Uninitialize() override { return true; }
    bool Lock(uint32_t flags) override
    {
        lastLockFlag = flags;
        Ev(0xbb60 | id);
        Ev(flags);
        const int idx = lockCount++;
        if (lockFailAt >= 0 && idx == lockFailAt) return false;
        return static_cast<uint8_t>(lockResult) != 0;
    }
    bool Unlock(uint32_t flags) override
    {
        lastUnlockFlag = flags;
        Ev(0xbb70 | id);
        Ev(flags);
        return true;
    }
    bool IsLocked() override { return true; }
    uint32_t GetWidth() override
    {
        if (useSizeOverride) return getWidthOverride;
        return width;
    }
    uint32_t GetHeight() override
    {
        if (useSizeOverride) return getHeightOverride;
        return height;
    }
    cGZRect GetBounds() override
    {
        ++boundsCalls;
        Ev(0xbbb0 | id);
        return {0, 0, int32_t(width), int32_t(height)};
    }
    const cGZRect *GetBoundsPtr() override { return nullptr; }
    uint32_t GetMemoryUsage() override { return uint32_t(pixels.size()); }
    cGZColorType GetColorType() override { return format; }
    cGZColorType GetNativeColorType() override { return format; }
    uint32_t GetBitsPerPixel() override { return format.bits; }
    uint32_t GetBytesPerPixel() override { return BytesPerPixel(); }
    bool Fill(uint32_t, const cGZRect *) override { return true; }
    bool FillCoords(uint32_t, int32_t, int32_t, int32_t, int32_t, const cGZRect *) override { return true; }
    bool FillRect(uint32_t, const cGZRect *, const cGZRect *) override { return true; }
    uint32_t GetPixel(uint32_t x, uint32_t y) override
    {
        uint32_t v = 0;
        const size_t off = size_t(y) * stride + size_t(x) * 4u;
        std::memcpy(&v, pixels.data() + off, 4);
        return v;
    }
    void SetPixel(uint32_t x, uint32_t y, uint32_t value) override
    {
        ++setPixelCalls;
        Ev(0xbbc0 | id);
        Ev(x);
        Ev(y);
        Ev(value);
        const size_t off = size_t(y) * stride + size_t(x) * 4u;
        std::memcpy(pixels.data() + off, &value, 4);
    }
    void SetTransparency(uint32_t) override {}
    bool GetTransparency() override { return false; }
    bool IsPixelTransparent(uint32_t, uint32_t) override { return false; }
    bool GetTransparentColor(uint32_t *) override { return false; }
    void RemoveTransparency() override {}
    bool DrawLine(int32_t, int32_t, int32_t, int32_t, uint32_t, int32_t) override { return false; }
    bool Blt(cIGZBuffer *, const cGZRect *, const cGZRect *, const cGZRect *) override { return false; }
    uint32_t ConvertRGBValueToNative(uint8_t r, uint8_t g, uint8_t b) override
    {
        return (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
    }
    bool ConvertNativeValueToRGB(uint32_t v, uint8_t *r, uint8_t *g, uint8_t *b) override
    {
        *r = uint8_t(v >> 16);
        *g = uint8_t(v >> 8);
        *b = uint8_t(v);
        return true;
    }
    uint32_t ConvertRGBAValueToNative(uint8_t r, uint8_t g, uint8_t b, uint8_t a) override
    {
        return (uint32_t(a) << 24) | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
    }
    bool ConvertNativeValueToRGBA(uint32_t v, uint8_t *r, uint8_t *g, uint8_t *b, uint8_t *a) override
    {
        *a = uint8_t(v >> 24);
        *r = uint8_t(v >> 16);
        *g = uint8_t(v >> 8);
        *b = uint8_t(v);
        return true;
    }
    void *GetColorSurfaceBits() override { return pixels.data(); }
    uint32_t GetColorSurfaceStride() override { return stride; }
    uint32_t GetChangeCounter() override { return 0; }
    cIGZUnknown *GetHardwareCache() override { return nullptr; }
    bool SetHardwareCache(cIGZUnknown *) override { return false; }
    bool IsReady() override { return true; }
};

MemoryBuffer *gScaleDst = nullptr;
uint32_t gScaleClassObjResult = 1;
uint32_t ScaleClassObject(Obj *, uint32_t *a)
{
    Ev(0xcc03);
    Ev(a[0]);
    Ev(a[1]);
    if ((gScaleClassObjResult & 1u) && gScaleDst && a[0] == cGZBuffer::kClassId && a[1] == cIGZBuffer::kIid) {
        gScaleDst->AddRef();
        void *dstPtr = gScaleDst;
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &dstPtr, sizeof(dstPtr));
    }
    return gScaleClassObjResult;
}

} // namespace painting_helpers_test

using namespace painting_helpers_test;

DIFF_TEST(UIImage_LoadUIImageResource, 0x743877)
{
    svcfx::Globals globals;
    globals.SetWord(0x10c9378, 0);

    using OrigFn = bool(__cdecl *)(uint32_t, uint32_t, void **, uint32_t);
    auto orig = ctx.Original<OrigFn>(0x743877);

    std::mt19937 rng(0x743877u);
    for (int i = 0; i < 40; ++i) {
        const bool hasMgr = (i % 5) != 0;
        const uint32_t getRes = ((i % 3) == 0 ? 0x100u : 0x101u);
        const uint32_t qryRes = ((i % 4) == 0 ? 0x100u : 0x101u);
        const uint32_t instanceId = rng();
        const uint32_t iid = rng();
        const uint32_t groupId = rng();
        uint8_t dummyObj = 0;

        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::gEv.clear();
            FakeBufferResource res;
            res.queryResult = qryRes;
            res.queryOutObj = &dummyObj;
            FakeResMgr mgr;
            mgr.resource = &res;
            mgr.getResult = getRes;
            globals.Set(kResMgrCell, hasMgr ? &mgr : nullptr);

            void *got = reinterpret_cast<void *>(0x5a5a5a5a);
            const bool ret = side == 0 ? orig(instanceId, iid, &got, groupId)
                                       : ui_image::LoadUIImageResource(instanceId, iid, &got, groupId);
            out[side].push_back(ret ? 1 : 0);
            out[side].push_back(got == &dummyObj ? 1 : got == reinterpret_cast<void *>(0x5a5a5a5a) ? 2 : 0);
            out[side].push_back(uint32_t(mgr.getCalls));
            out[side].push_back(uint32_t(res.queryCalls));
            out[side].push_back(res.refs);
            out[side].push_back(uint32_t(res.addRefCalls));
            out[side].push_back(uint32_t(res.releaseCalls));
            out[side].insert(out[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, out[0], out[1], "UIImage_LoadUIImageResource", uint32_t(i))) return;
    }
}

DIFF_TEST(UIImage_ApplyAlphaMask, 0x741d03)
{
    using OrigFn = bool(__cdecl *)(cIGZBuffer *, cIGZBuffer *);
    auto orig = ctx.Original<OrigFn>(0x741d03);

    struct Case {
        bool nullMask;
        bool nullTarget;
        uint32_t mw, mh, tw, th;
        int maskLockFail;
        int targetLockFail;
        uint32_t seed;
    };
    const Case cases[] = {
        {true, false, 2, 2, 2, 2, -1, -1, 1},
        {false, true, 2, 2, 2, 2, -1, -1, 2},
        {false, false, 2, 2, 3, 2, -1, -1, 3},
        {false, false, 2, 2, 2, 3, -1, -1, 4},
        {false, false, 2, 2, 2, 2, 0, -1, 5},
        {false, false, 2, 2, 2, 2, -1, 0, 6},
        {false, false, 0, 0, 0, 0, -1, -1, 7},
        {false, false, 0, 3, 0, 3, -1, -1, 8},
        {false, false, 3, 0, 3, 0, -1, -1, 9},
        {false, false, 1, 1, 1, 1, -1, -1, 10},
        {false, false, 5, 4, 5, 4, -1, -1, 11},
        {false, false, 8, 6, 8, 6, -1, -1, 12},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const Case &c = cases[i];
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::gEv.clear();
            MemoryBuffer mask, target;
            mask.id = 1;
            target.id = 2;
            mask.ResetPixels(c.mw, c.mh, {9, 32}, c.seed * 17u + 1u);
            target.ResetPixels(c.tw, c.th, {9, 32}, c.seed * 17u + 2u);
            // Force exact edge alphas: 0, 1, 127, 128, 254, 255
            const uint8_t edgeAlphas[] = {0, 1, 127, 128, 254, 255};
            for (uint32_t y = 0; y < c.mh; ++y) {
                for (uint32_t x = 0; x < c.mw; ++x) {
                    const uint32_t idx = y * c.mw + x;
                    if (idx < 6) mask.pixels[size_t(y) * mask.stride + size_t(x) * 4u + 3u] = edgeAlphas[idx];
                }
            }
            mask.lockFailAt = c.maskLockFail;
            target.lockFailAt = c.targetLockFail;

            cIGZBuffer *const mp = c.nullMask ? nullptr : &mask;
            cIGZBuffer *const tp = c.nullTarget ? nullptr : &target;
            const bool ret = side == 0 ? orig(mp, tp) : ui_image::ApplyAlphaMask(mp, tp);
            out[side].push_back(ret ? 1 : 0);
            out[side].push_back(uint32_t(target.setPixelCalls));
            out[side].push_back(mask.lastLockFlag);
            out[side].push_back(mask.lastUnlockFlag);
            out[side].push_back(target.lastLockFlag);
            out[side].push_back(target.lastUnlockFlag);
            for (uint8_t b : target.pixels) out[side].push_back(b);
            out[side].insert(out[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, out[0], out[1], "UIImage_ApplyAlphaMask", uint32_t(i))) return;
    }
}

DIFF_TEST(UIImage_BicubicResample, 0x743fad)
{
    using OrigFn = void(__cdecl *)(uint8_t *, int32_t, const uint8_t *, int32_t, int32_t, int32_t, int32_t, int32_t,
                                   const gzpixel::PixelFormatConverter *, const gzpixel::PixelFormatConverter *, uint8_t);
    auto orig = ctx.Original<OrigFn>(0x743fad);

    struct SizeCase {
        int32_t sw, sh, dw, dh;
        uint32_t srcFmt, dstFmt;
        uint8_t zeroTrans;
        uint32_t seed;
    };
    const SizeCase cases[] = {
        {4, 4, 4, 4, 9, 9, 0, 101},
        {4, 4, 4, 4, 9, 9, 1, 102},
        {2, 2, 5, 5, 9, 9, 0, 103},
        {3, 2, 7, 6, 9, 9, 1, 104},
        {8, 8, 3, 3, 9, 9, 0, 105},
        {9, 5, 2, 4, 9, 9, 1, 106},
        {6, 6, 1, 1, 9, 9, 0, 107},
        {1, 1, 4, 4, 9, 9, 0, 108},
        {7, 3, 5, 8, 5, 9, 0, 109}, // RGB565 -> ARGB8888
        {5, 7, 8, 3, 9, 7, 1, 110}, // ARGB8888 -> ARGB4444
        {6, 4, 3, 5, 8, 9, 0, 111}, // RGB888 (32bpp no alpha) -> ARGB8888
        {4, 6, 6, 2, 7, 5, 0, 112}, // ARGB4444 -> RGB565
        {12, 10, 4, 5, 9, 9, 1, 113}, // non-square downscale (xTaps=12, yTaps=8)
        {2, 40, 2, 4, 9, 9, 0, 114},  // tall downscale (xTaps=4, yTaps=40, initial srcY=3; exercises prevY=-yTaps)
        {12, 12, 4, 3, 9, 9, 1, 115}, // large vertical tap count (xTaps=12, yTaps=16)
    };

    const gzpixel::PixelFormatDesc argbDesc{32, {0xff000000u, 0x00ff0000u, 0x0000ff00u, 0x000000ffu}};

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const SizeCase &c = cases[i];
        const cGZColorType srcType(c.srcFmt);
        const cGZColorType dstType(c.dstFmt);
        gzpixel::PixelFormatDesc srcDesc{}, dstDesc{};
        srcDesc.Assign(&srcType);
        dstDesc.Assign(&dstType);
        gzpixel::PixelFormatConverter srcToArgb, argbToDst;
        srcToArgb.Build(&argbDesc, &srcDesc);
        argbToDst.Build(&dstDesc, &argbDesc);

        const int32_t srcStride = c.sw * int32_t(srcType.bits >> 3) + 4;
        const int32_t dstStride = c.dw * int32_t(dstType.bits >> 3) + 8;
        std::vector<uint8_t> src(size_t(srcStride) * c.sh, 0xaa);
        std::mt19937 rng(c.seed);
        for (int32_t y = 0; y < c.sh; ++y) {
            for (int32_t x = 0; x < c.sw * int32_t(srcType.bits >> 3); ++x) {
                src[size_t(y) * srcStride + x] = uint8_t(rng());
            }
            // Force some transparent pixels (alpha == 0) with non-zero RGB when 32bpp format 9.
            if (c.srcFmt == 9) {
                src[size_t(y) * srcStride + 3] = 0;
                src[size_t(y) * srcStride + 0] = 0xfe;
                src[size_t(y) * srcStride + 1] = 0x77;
                src[size_t(y) * srcStride + 2] = 0x33;
            }
        }

        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            std::vector<uint8_t> dst(size_t(dstStride) * c.dh, 0x3c);
            if (side == 0) {
                orig(dst.data(), dstStride, src.data(), srcStride, c.dw, c.dh, c.sw, c.sh, &argbToDst, &srcToArgb,
                     c.zeroTrans);
            } else {
                ui_image::BicubicResample(dst.data(), dstStride, src.data(), srcStride, c.dw, c.dh, c.sw, c.sh,
                                          &argbToDst, &srcToArgb, c.zeroTrans);
            }
            out[side].insert(out[side].end(), dst.begin(), dst.end());
        }
        if (!svcfx::Same(ctx, out[0], out[1], "UIImage_BicubicResample", uint32_t(i))) return;
    }
}

DIFF_TEST(UIImage_ResampleBuffer, 0x74437e)
{
    using OrigFn = bool(__cdecl *)(cIGZBuffer *, cIGZBuffer *, uint8_t);
    auto orig = ctx.Original<OrigFn>(0x74437e);

    struct Case {
        uint32_t sw, sh, dw, dh;
        uint32_t srcFmt, dstFmt;
        uint8_t zeroTrans;
        int srcLockFail, dstLockFail;
        uint32_t seed;
    };
    const Case cases[] = {
        {4, 4, 4, 4, 9, 9, 0, 0, -1, 1},
        {4, 4, 4, 4, 9, 9, 0, -1, 0, 2},
        {4, 4, 6, 3, 9, 9, 0, -1, -1, 3},
        {7, 5, 3, 2, 9, 9, 1, -1, -1, 4},
        {3, 4, 5, 6, 5, 9, 0, -1, -1, 5},
        {6, 6, 2, 4, 9, 7, 1, -1, -1, 6},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const Case &c = cases[i];
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::gEv.clear();
            MemoryBuffer src, dst;
            src.id = 1;
            dst.id = 2;
            src.ResetPixels(c.sw, c.sh, cGZColorType(c.srcFmt), c.seed * 31u + 1u);
            dst.ResetPixels(c.dw, c.dh, cGZColorType(c.dstFmt), c.seed * 31u + 2u);
            if (c.srcFmt == 9) {
                src.pixels[3] = 0;
                src.pixels[0] = 0xab;
                src.pixels[1] = 0xcd;
                src.pixels[2] = 0xef;
            }
            src.lockFailAt = c.srcLockFail;
            dst.lockFailAt = c.dstLockFail;

            const bool ret = side == 0 ? orig(&dst, &src, c.zeroTrans)
                                       : ui_image::ResampleBuffer(&dst, &src, c.zeroTrans);
            out[side].push_back(ret ? 1 : 0);
            out[side].push_back(uint32_t(src.boundsCalls));
            out[side].push_back(uint32_t(dst.boundsCalls));
            out[side].push_back(src.lastLockFlag);
            out[side].push_back(src.lastUnlockFlag);
            out[side].push_back(dst.lastLockFlag);
            out[side].push_back(dst.lastUnlockFlag);
            out[side].insert(out[side].end(), dst.pixels.begin(), dst.pixels.end());
            out[side].insert(out[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        if (!svcfx::Same(ctx, out[0], out[1], "UIImage_ResampleBuffer", uint32_t(i))) return;
    }
}

DIFF_TEST(UIImage_ScaleBuffer, 0x7444d5)
{
    svcfx::Globals globals;
    struct FrameworkGuard {
        unsigned saved = svcfx::gFrameworkIndex;
        FrameworkGuard() { svcfx::gFrameworkIndex = 0; }
        ~FrameworkGuard() { svcfx::gFrameworkIndex = saved; }
    } guard;
    svcfx::ResetAll();
    F(0).Set(3, "ddp", 0, &ScaleClassObject);

    using OrigFn = bool(__cdecl *)(cIGZBuffer *, int32_t, int32_t, uint32_t, void **, uint8_t);
    auto orig = ctx.Original<OrigFn>(0x7444d5);

    struct Case {
        bool nullSrc, nullOut;
        uint32_t clsOk, initOk, qiOk;
        int dstLockFail;
        int32_t sw, sh, dw, dh;
        uint32_t fmt;
        uint8_t zeroTrans;
        uint32_t seed;
    };
    const Case cases[] = {
        {true, false, 0x101, 0x101, 0x101, -1, 4, 4, 2, 2, 9, 0, 1},
        {false, true, 0x101, 0x101, 0x101, -1, 4, 4, 2, 2, 9, 0, 2},
        {false, false, 0x100, 0x101, 0x101, -1, 4, 4, 2, 2, 9, 0, 3},
        {false, false, 0x101, 0x100, 0x101, -1, 4, 4, 2, 2, 9, 0, 4},
        {false, false, 0x101, 0x101, 0x101, 0, 4, 4, 2, 2, 9, 0, 5},
        {false, false, 0x101, 0x101, 0x100, -1, 4, 4, 2, 2, 9, 0, 6},
        {false, false, 0x101, 0x101, 0x101, -1, 4, 4, 6, 5, 9, 0, 7},
        {false, false, 0x101, 0x101, 0x101, -1, 6, 5, 3, 2, 9, 1, 8},
        {false, false, 0x101, 0x101, 0x101, -1, 5, 3, 7, 4, 5, 0, 9},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const Case &c = cases[i];
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::gEv.clear();
            MemoryBuffer src, dst;
            src.id = 1;
            dst.id = 2;
            src.ResetPixels(uint32_t(c.sw), uint32_t(c.sh), cGZColorType(c.fmt), c.seed * 41u);
            if (c.fmt == 9) {
                src.pixels[3] = 0;
                src.pixels[0] = 0x55;
            }
            dst.refs = 1;
            dst.initResult = c.initOk;
            dst.qiResult = c.qiOk;
            dst.lockFailAt = c.dstLockFail;
            gScaleDst = &dst;
            gScaleClassObjResult = c.clsOk;

            void *got = reinterpret_cast<void *>(0x5a5a5a5a);
            const bool ret = side == 0
                                 ? orig(c.nullSrc ? nullptr : &src, c.dw, c.dh, cIGZBuffer::kIid,
                                        c.nullOut ? nullptr : &got, c.zeroTrans)
                                 : ui_image::ScaleBuffer(c.nullSrc ? nullptr : &src, c.dw, c.dh, cIGZBuffer::kIid,
                                                         c.nullOut ? nullptr : &got, c.zeroTrans);
            out[side].push_back(ret ? 1 : 0);
            out[side].push_back(got == &dst ? 1 : got == reinterpret_cast<void *>(0x5a5a5a5a) ? 2 : 0);
            out[side].push_back(dst.refs);
            out[side].push_back(src.lastUnlockFlag);
            out[side].insert(out[side].end(), dst.pixels.begin(), dst.pixels.end());
            out[side].insert(out[side].end(), svcfx::gEv.begin(), svcfx::gEv.end());
        }
        gScaleDst = nullptr;
        if (!svcfx::Same(ctx, out[0], out[1], "UIImage_ScaleBuffer", uint32_t(i))) return;
    }
}
