// Differential tests for cGZWinTreeView and cGZWinTreeViewDrag (src/ui/cGZWinTreeView.h /
// src/ui/cGZWinTreeView.size.cpp): whole standalone-shape 2-face MI class (cIGZWinTreeView at +0, vtable 0xe54f1c;
// cGZWin at +4, vtable 0xe55010) and its modal drag overlay (cGZWinTreeViewDrag at +0, vtable 0xe552c8).
//
// Also exercised and verified:
//   0x92f856, 0x93b123, 0x93b323, 0x93b393, 0x93e4fa, 0x146a40, 0x93e7c3, 0x93bad4, 0x93da27, 0x93f022,
//   0x93ea4b, 0x93d41a, 0x93c8be, 0x93caa6, 0x93ceb6, 0x93cf6c, 0x93d3d2, 0x93efda, 0x93da17, 0x93eaf3,
//   0x93d60a, 0x93eb61, 0x151b40, 0x93eb88, 0x93d676, 0x93efb3, 0x93d9b2, 0x93eb9f, 0x4190b0, 0x93ea6e,
//   0x93d5df, 0x93eb2c, 0x93d625, 0x93b3d7, 0x93b4c9, 0x93d62c, 0x93b7fc, 0x93deff, 0x93df9f, 0x93e042,
//   0x93f151, 0x93e81c, 0x93e7e0, 0x93d7ce, 0x93ed1d, 0x93d8eb, 0x93ee23, 0x93d94b, 0x93eec3, 0x93d78f,
//   0x93ecb5, 0x93eaa7, 0x93d778, 0x93ec46, 0x93d5f3, 0x93eadc, 0x93d90d, 0x93ee5b, 0x93d761, 0x93ebd1,
//   0x93d962, 0x93eee0, 0x93d747, 0x93d70d, 0x93d8d4, 0x93d8b3, 0x93d89b, 0x93da07, 0x93d9b9, 0x93d9d0,
//   0x93b586, 0x93e8f4, 0x93b846, 0x1c04e0, 0x93be48, 0x93daf4, 0x93bb53, 0x93e524, 0x93e255, 0x93b960,
//   0x93e99b, 0x93b043, 0x93c851, 0x93f3cb, 0x93d691, 0x93b0ca, 0x93f434, 0x93b2aa, 0x93b2ef, 0x93b30d,
//   0x93abc0, 0x93c6f0, 0x93b666, 0x93f23a, 0x93b8b0, 0x93ba24, 0x93e7e8, 0x93e967, 0x93e38c, 0x93e441,
//   0x93da4e, 0x93f141, 0x93d572, 0x93d3be, 0x93d319, 0x93b3b5, 0x9ce1d0, 0x5c9060, 0x5c8b6d, 0x5c69b3.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ui/cGZWinTreeView.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace {

using Word = uint32_t;
using Log = std::vector<Word>;

Log gLog;

void Emit(Word tag, Word a = 0, Word b = 0, Word c = 0, Word d = 0, Word e = 0)
{
    gLog.push_back(tag);
    gLog.push_back(a);
    gLog.push_back(b);
    gLog.push_back(c);
    gLog.push_back(d);
    gLog.push_back(e);
}

constexpr uint32_t kIatQpc = 0xd9a24c;
constexpr uint32_t kIatGetAsyncKeyState = 0xd9a548;
constexpr uint32_t kGfxCacheRva = 0x10f51a4;
constexpr uint32_t kWinMgrCacheRva = 0x10f51ac;
constexpr uint32_t kCtrlMgrCacheRva = 0x10f51b0;
constexpr uint32_t kMouseDownStopwatchRva = 0x10f4de0;
constexpr uint32_t kMouseDownGuardRva = 0x10f4df8;
constexpr uint32_t kMouseDownLastTimeRva = 0x10f4dfc;
constexpr uint32_t kMouseDownLastNodeRva = 0x10f4e00;
constexpr uint32_t kMouseDownLastRectRva = 0x10f4e04;

uint64_t gFakeQpc = 10000;
bool gFakeCtrlDown = false;
bool gFakeShiftDown = false;

int32_t __stdcall FakeQpcWin32(int64_t *out)
{
    *out = static_cast<int64_t>(gFakeQpc);
    return 1;
}

void FakeQpcOverride(uint64_t *out)
{
    *out = gFakeQpc;
}

int16_t __stdcall FakeGetAsyncKeyState(int vkey)
{
    if (vkey == 0x11 && gFakeCtrlDown) {
        return static_cast<int16_t>(0x8000u);
    }
    if (vkey == 0x10 && gFakeShiftDown) {
        return static_cast<int16_t>(0x8000u);
    }
    return 0;
}

struct IatGuard {
    void **slot = nullptr;
    void *saved = nullptr;
    IatGuard(difftest::Context &ctx, uint32_t rva, void *fn)
    {
        slot = ctx.image.At<void *>(rva);
        saved = *slot;
        *slot = fn;
    }
    ~IatGuard()
    {
        if (slot) {
            *slot = saved;
        }
    }
};

struct QpcScope {
    IatGuard iat;
    cRZStopwatch::CounterFn savedOverride = nullptr;
    float savedScale[5]{};
    uint64_t savedOverhead = 0;
    difftest::Context &ctx;

    explicit QpcScope(difftest::Context &c)
        : iat(c, kIatQpc, reinterpret_cast<void *>(&FakeQpcWin32)), ctx(c)
    {
        savedOverride = cRZStopwatch::sPerformanceCounterOverride;
        cRZStopwatch::sPerformanceCounterOverride = &FakeQpcOverride;
        savedOverhead = *ctx.image.At<uint64_t>(cRZStopwatch::kOverheadRva);
        *ctx.image.At<uint64_t>(cRZStopwatch::kOverheadRva) = 0;
        std::memcpy(savedScale, ctx.image.At<float>(cRZStopwatch::kScalesRva), sizeof(savedScale));
        float *scales = ctx.image.At<float>(cRZStopwatch::kScalesRva);
        for (int i = 0; i < 5; ++i) {
            scales[i] = 1.0f; // 1 tick == 1 ms
        }
    }
    ~QpcScope()
    {
        cRZStopwatch::sPerformanceCounterOverride = savedOverride;
        *ctx.image.At<uint64_t>(cRZStopwatch::kOverheadRva) = savedOverhead;
        std::memcpy(ctx.image.At<float>(cRZStopwatch::kScalesRva), savedScale, sizeof(savedScale));
    }
};

// ---- Recording fakes ------------------------------------------------------------------------------------------------

struct FakeBuffer final : public cIGZBuffer {
    uint32_t mTag = 0;
    uint32_t mRefs = 1;
    uint32_t mW = 0;
    uint32_t mH = 0;
    cGZRect mBounds{0, 0, 0, 0};
    bool mFailInit = false;
    bool mFailLock = false;
    uint32_t mFailLockFlags = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++mRefs;
        Emit(0x101, mTag, mRefs);
        return mRefs;
    }
    uint32_t Release() override
    {
        --mRefs;
        Emit(0x102, mTag, mRefs);
        return mRefs;
    }
    bool Init(uint32_t width, uint32_t height, uint32_t format, uint32_t bits) override
    {
        Emit(0x103, mTag, width, height, format, bits);
        if (mFailInit) {
            return false;
        }
        mW = width;
        mH = height;
        mBounds = {0, 0, static_cast<int32_t>(width), static_cast<int32_t>(height)};
        return true;
    }
    bool Shutdown() override
    {
        Emit(0x104, mTag);
        return true;
    }
    bool Uninitialize() override
    {
        Emit(0x105, mTag);
        mW = 0;
        mH = 0;
        mBounds = {0, 0, 0, 0};
        return true;
    }
    bool Lock(uint32_t flags) override
    {
        bool ok = !mFailLock && (flags != mFailLockFlags);
        Emit(0x106, mTag, flags, ok ? 1u : 0u);
        return ok;
    }
    bool Unlock(uint32_t flags) override
    {
        Emit(0x107, mTag, flags);
        return true;
    }
    bool IsLocked() override { return false; }
    uint32_t GetWidth() override { return mW; }
    uint32_t GetHeight() override { return mH; }
    cGZRect GetBounds() override { return mBounds; }
    const cGZRect *GetBoundsPtr() override { return &mBounds; }
    uint32_t GetMemoryUsage() override { return 0; }
    cGZColorType GetColorType() override { return {1, 32}; }
    cGZColorType GetNativeColorType() override { return {1, 32}; }
    uint32_t GetBitsPerPixel() override { return 32; }
    uint32_t GetBytesPerPixel() override { return 4; }
    bool Fill(uint32_t value, const cGZRect *clip) override
    {
        if (clip) {
            Emit(0x112, mTag, value, static_cast<Word>(clip->left), static_cast<Word>(clip->top),
                 static_cast<Word>(clip->right ^ (clip->bottom << 16)));
        } else {
            Emit(0x112, mTag, value, 0xeeeeeeeeu);
        }
        return true;
    }
    bool FillCoords(uint32_t value, int32_t left, int32_t top, int32_t right, int32_t bottom,
                    const cGZRect *) override
    {
        Emit(0x113, mTag, value, static_cast<Word>(left), static_cast<Word>(top),
             static_cast<Word>(right ^ (bottom << 16)));
        return true;
    }
    bool FillRect(uint32_t value, const cGZRect *rect, const cGZRect *) override
    {
        Emit(0x114, mTag, value, static_cast<Word>(rect->left), static_cast<Word>(rect->top),
             static_cast<Word>(rect->right ^ (rect->bottom << 16)));
        return true;
    }
    uint32_t GetPixel(uint32_t, uint32_t) override { return 0; }
    void SetPixel(uint32_t, uint32_t, uint32_t) override {}
    void SetTransparency(uint32_t colour) override { Emit(0x117, mTag, colour); }
    bool GetTransparency() override { return false; }
    bool IsPixelTransparent(uint32_t, uint32_t) override { return false; }
    bool GetTransparentColor(uint32_t *) override { return false; }
    void RemoveTransparency() override {}
    bool DrawLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t colour, int32_t thickness) override
    {
        Emit(0x11c, mTag, static_cast<Word>(x0 ^ (y0 << 16)), static_cast<Word>(x1 ^ (y1 << 16)), colour,
             static_cast<Word>(thickness));
        return true;
    }
    bool Blt(cIGZBuffer *source, const cGZRect *src, const cGZRect *dst, const cGZRect *) override
    {
        Word srcTag = source ? static_cast<FakeBuffer *>(source)->mTag : 0u;
        Emit(0x11d, mTag, srcTag, static_cast<Word>(src->left ^ (src->top << 16)),
             static_cast<Word>(dst->left ^ (dst->top << 16)),
             static_cast<Word>(dst->right ^ (dst->bottom << 16)));
        return true;
    }
    uint32_t ConvertRGBValueToNative(uint8_t r, uint8_t g, uint8_t b) override
    {
        uint32_t v = (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b;
        Emit(0x11e, mTag, v);
        return v;
    }
    bool ConvertNativeValueToRGB(uint32_t value, uint8_t *r, uint8_t *g, uint8_t *b) override
    {
        *r = static_cast<uint8_t>((value >> 16) & 0xffu);
        *g = static_cast<uint8_t>((value >> 8) & 0xffu);
        *b = static_cast<uint8_t>(value & 0xffu);
        Emit(0x11f, mTag, value);
        return true;
    }
    uint32_t ConvertRGBAValueToNative(uint8_t r, uint8_t g, uint8_t b, uint8_t a) override
    {
        return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(r) << 16) |
               (static_cast<uint32_t>(g) << 8) | b;
    }
    bool ConvertNativeValueToRGBA(uint32_t value, uint8_t *r, uint8_t *g, uint8_t *b, uint8_t *a) override
    {
        *a = static_cast<uint8_t>((value >> 24) & 0xffu);
        *r = static_cast<uint8_t>((value >> 16) & 0xffu);
        *g = static_cast<uint8_t>((value >> 8) & 0xffu);
        *b = static_cast<uint8_t>(value & 0xffu);
        return true;
    }
    void *GetColorSurfaceBits() override { return nullptr; }
    uint32_t GetColorSurfaceStride() override { return 0; }
    uint32_t GetChangeCounter() override { return 0; }
    cIGZUnknown *GetHardwareCache() override { return nullptr; }
    bool SetHardwareCache(cIGZUnknown *) override { return false; }
    bool IsReady() override { return true; }
};

struct FakeGraphicSystem {
    void **vptr = nullptr;
    std::vector<std::unique_ptr<FakeBuffer>> mPool;
    bool mFailCreate = false;
    bool mFailNextInit = false;

    static bool __fastcall CreateBuffer(FakeGraphicSystem *self, void *, void *out)
    {
        if (self->mFailCreate) {
            *static_cast<cIGZBuffer **>(out) = nullptr;
            Emit(0x203, 0);
            return false;
        }
        auto buf = std::make_unique<FakeBuffer>();
        buf->mTag = 0x1000u + static_cast<uint32_t>(self->mPool.size());
        if (self->mFailNextInit) {
            buf->mFailInit = true;
            self->mFailNextInit = false;
        }
        cIGZBuffer *raw = buf.get();
        self->mPool.push_back(std::move(buf));
        *static_cast<cIGZBuffer **>(out) = raw;
        Emit(0x203, 1, static_cast<FakeBuffer *>(raw)->mTag);
        return true;
    }

    static uint32_t __fastcall ConvertRGBToNative(FakeGraphicSystem *, void *, uint8_t r, uint8_t g, uint8_t b)
    {
        return (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b;
    }

    static bool __fastcall ConvertNativeToRGB(FakeGraphicSystem *, void *, uint32_t color, uint8_t *r, uint8_t *g,
                                              uint8_t *b)
    {
        *r = static_cast<uint8_t>((color >> 16) & 0xffu);
        *g = static_cast<uint8_t>((color >> 8) & 0xffu);
        *b = static_cast<uint8_t>(color & 0xffu);
        return true;
    }

    static bool __fastcall QueryInterface(void *, void *, uint32_t, void **) { return false; }
    static uint32_t __fastcall AddRef(void *, void *) { return 2; }
    static uint32_t __fastcall Release(void *, void *) { return 1; }

    static void **Table()
    {
        static void *slots[37]{};
        static bool init = false;
        if (!init) {
            slots[0] = reinterpret_cast<void *>(&QueryInterface);
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[3] = reinterpret_cast<void *>(&CreateBuffer);
            slots[34] = reinterpret_cast<void *>(&ConvertRGBToNative);
            slots[36] = reinterpret_cast<void *>(&ConvertNativeToRGB);
            init = true;
        }
        return slots;
    }

    FakeGraphicSystem() : vptr(Table()) {}
};

struct FakeFont {
    void **vptr = nullptr;
    uint32_t mTag = 0;
    uint32_t mRefs = 1;
    uint32_t mLineHeight = 14;
    uint32_t mCharWidth = 7;

    static uint32_t __fastcall AddRef(FakeFont *self, void *)
    {
        ++self->mRefs;
        Emit(0x301, self->mTag, self->mRefs);
        return self->mRefs;
    }
    static uint32_t __fastcall Release(FakeFont *self, void *)
    {
        --self->mRefs;
        Emit(0x302, self->mTag, self->mRefs);
        return self->mRefs;
    }
    static uint32_t __fastcall GetLineHeight(FakeFont *self, void *, uint32_t, uint32_t)
    {
        Emit(0x325, self->mTag, self->mLineHeight);
        return self->mLineHeight;
    }
    static uint32_t __fastcall GetWidth(FakeFont *self, void *, const void *text, uint32_t length)
    {
        uint32_t w = length * self->mCharWidth;
        Word ch = (text && length > 0) ? static_cast<const uint8_t *>(text)[0] : 0u;
        Emit(0x331, self->mTag, length, ch, w);
        return w;
    }
    static bool __fastcall DrawText(FakeFont *self, void *, cIGZBuffer *buf, int32_t x, int32_t y, const void *text,
                                    uint32_t length, uint32_t fg, uint32_t bg, const cGZRect *, int32_t *)
    {
        Word bufTag = buf ? static_cast<FakeBuffer *>(buf)->mTag : 0u;
        Word ch = (text && length > 0) ? static_cast<const uint8_t *>(text)[0] : 0u;
        Emit(0x334, self->mTag, bufTag, static_cast<Word>(x ^ (y << 16)), fg, bg ^ (ch << 24) ^ length);
        return true;
    }

    static void **Table()
    {
        static void *slots[66]{};
        static bool init = false;
        if (!init) {
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[37] = reinterpret_cast<void *>(&GetLineHeight);
            slots[49] = reinterpret_cast<void *>(&GetWidth);
            slots[52] = reinterpret_cast<void *>(&DrawText);
            init = true;
        }
        return slots;
    }

    FakeFont() : vptr(Table()) {}
};

struct FakeDrawContext {
    void **vptr = nullptr;

    static void __fastcall IntersectClip(FakeDrawContext *, void *, const cGZRect *r)
    {
        Emit(0x405, static_cast<Word>(r->left), static_cast<Word>(r->top), static_cast<Word>(r->right),
             static_cast<Word>(r->bottom));
    }
    static void __fastcall SetColor(FakeDrawContext *, void *, uint32_t argb) { Emit(0x415, argb); }
    static void __fastcall FillRect(FakeDrawContext *, void *, const cGZRect *r)
    {
        Emit(0x424, static_cast<Word>(r->left), static_cast<Word>(r->top), static_cast<Word>(r->right),
             static_cast<Word>(r->bottom));
    }
    static void __fastcall DrawTextureStretched(FakeDrawContext *, void *, cIGZUnknown *tex, const cGZRect *src,
                                                const cGZRect *dst)
    {
        Word tag = tex ? static_cast<FakeBuffer *>(static_cast<cIGZBuffer *>(tex))->mTag : 0u;
        Emit(0x427, tag, static_cast<Word>(src->left ^ (src->top << 16)),
             static_cast<Word>(src->right ^ (src->bottom << 16)),
             static_cast<Word>(dst->left ^ (dst->top << 16)),
             static_cast<Word>(dst->right ^ (dst->bottom << 16)));
    }

    static bool __fastcall QueryInterface(void *, void *, uint32_t, void **) { return false; }
    static uint32_t __fastcall AddRef(void *, void *) { return 2; }
    static uint32_t __fastcall Release(void *, void *) { return 1; }

    static void **Table()
    {
        static void *slots[49]{};
        static bool init = false;
        if (!init) {
            slots[0] = reinterpret_cast<void *>(&QueryInterface);
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[5] = reinterpret_cast<void *>(&IntersectClip);
            slots[21] = reinterpret_cast<void *>(&SetColor);
            slots[36] = reinterpret_cast<void *>(&FillRect);
            slots[39] = reinterpret_cast<void *>(&DrawTextureStretched);
            init = true;
        }
        return slots;
    }

    FakeDrawContext() : vptr(Table()) {}
};

// Fake window derived from cGZWin (all 173 slots valid) usable as scrollbar window, parent, or FocusFallback target.
struct FakeWin final : public cGZWin {
    bool mAllowDrag = true;
    int32_t mConvertDx = 0;
    int32_t mConvertDy = 0;

    FakeWin() : cGZWin(nullptr, nullptr) {}

    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override { return mRefCount > 0 ? --mRefCount : 0; }

    bool DoMessage(cGZMessage *msg) override
    {
        if (msg->mId == cGZWinTreeView::kNotifyQueryDrag) {
            *static_cast<uint8_t *>(msg->mObject) = mAllowDrag ? 1u : 0u;
            Emit(0x503, mID, msg->mId, msg->mData1, mAllowDrag ? 1u : 0u);
            return mAllowDrag;
        }
        Emit(0x503, mID, msg->mId, msg->mData1, msg->mNumber, msg->mData3);
        return true;
    }
    void SetWidth(int32_t w) override
    {
        mArea[2] = mArea[0] + w;
        mLocalArea[2] = w;
        Emit(0x53c, mID, static_cast<Word>(w));
    }
    void SetHeight(int32_t h) override
    {
        mArea[3] = mArea[1] + h;
        mLocalArea[3] = h;
        Emit(0x53d, mID, static_cast<Word>(h));
    }
    void MoveTo(int32_t x, int32_t y) override
    {
        int32_t w = mArea[2] - mArea[0];
        int32_t h = mArea[3] - mArea[1];
        mArea[0] = x;
        mArea[1] = y;
        mArea[2] = x + w;
        mArea[3] = y + h;
        Emit(0x542, mID, static_cast<Word>(x), static_cast<Word>(y));
    }
    void ScreenToWindow(int32_t *x, int32_t *y) override
    {
        *x -= mArea[0];
        *y -= mArea[1];
        Emit(0x54a, mID, static_cast<Word>(*x), static_cast<Word>(*y));
    }
    bool ConvertPointTo(ifaces::cIGZWin *, int32_t *x, int32_t *y) override
    {
        *x += mConvertDx;
        *y += mConvertDy;
        Emit(0x54c, mID, static_cast<Word>(*x), static_cast<Word>(*y));
        return true;
    }
};

struct FakeScrollbar final : public cIGZWinScrollbar {
    FakeWin mWin;
    uint32_t mRefs = 1;
    int32_t mValue = 0;
    int32_t mMin = 0;
    int32_t mMax = 0;
    bool mHasImage = true;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override
    {
        --mRefs;
        Emit(0x602, mWin.mID, mRefs);
        return mRefs;
    }
    void *GetWindow() override { return static_cast<cGZWin *>(&mWin); }
    cIGZWinSlider *GetSlider() override { return nullptr; }
    bool SetValue(int32_t value) override
    {
        mValue = value;
        Emit(0x605, mWin.mID, static_cast<Word>(value));
        return true;
    }
    int32_t GetValue() override { return mValue; }
    bool SetRange(int32_t low, int32_t high) override
    {
        mMin = low;
        mMax = high;
        Emit(0x607, mWin.mID, static_cast<Word>(low), static_cast<Word>(high));
        return true;
    }
    bool GetRange(int32_t *low, int32_t *high) override
    {
        *low = mMin;
        *high = mMax;
        return true;
    }
    bool SetDirection(uint32_t) override { return true; }
    uint32_t GetDirection() override { return 0; }
    bool SetPageSize(uint32_t) override { return true; }
    uint32_t GetPageSize() override { return 0; }
    bool SetLineSize(uint32_t) override { return true; }
    uint32_t GetLineSize() override { return 0; }
    void SetLinePageCount(int32_t lines, int32_t pages) override
    {
        Emit(0x60f, mWin.mID, static_cast<Word>(lines), static_cast<Word>(pages));
    }
    void GetLinePageCount(int32_t *lines, int32_t *pages) override
    {
        *lines = 0;
        *pages = 0;
    }
    bool SetImage(const int32_t *, cIGZLegacyImage *, int32_t) override { return true; }
    bool GetImage(int32_t *rect, cIGZLegacyImage **img, int32_t *flag) override
    {
        rect[0] = rect[1] = rect[2] = rect[3] = 0;
        *img = nullptr;
        *flag = 0;
        return mHasImage;
    }
    bool GetSizeLimits(int32_t *) override { return false; }
};

struct FakeWinMgr;

struct FakeCtrlMgr {
    void **vptr = nullptr;
    FakeFont *mFont = nullptr;
    FakeWinMgr *mWinMgr = nullptr;
    uint32_t mTransparentColor = 0x00ff00ffu;
    uint32_t mDoubleClickMs = 500;
    bool mScrollbarHasImage = true;
    std::vector<std::unique_ptr<FakeScrollbar>> mScrollbars;

    static void *__fastcall GetFont(FakeCtrlMgr *self, void *, uint32_t fontId)
    {
        Emit(0x705, fontId);
        return self->mFont;
    }
    static void *__fastcall CreateScrollbar(FakeCtrlMgr *self, void *, uint32_t id, uint32_t dir, uint32_t, uint32_t,
                                            uint32_t)
    {
        auto sb = std::make_unique<FakeScrollbar>();
        sb->mWin.mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(self->mWinMgr);
        sb->mWin.mID = id;
        sb->mWin.mArea[0] = 0;
        sb->mWin.mArea[1] = 0;
        sb->mWin.mArea[2] = 14;
        sb->mWin.mArea[3] = 14;
        sb->mHasImage = self->mScrollbarHasImage;
        FakeScrollbar *raw = sb.get();
        self->mScrollbars.push_back(std::move(sb));
        Emit(0x711, id, dir, self->mScrollbarHasImage ? 1u : 0u);
        return raw;
    }
    static uint32_t __fastcall GetColor(FakeCtrlMgr *self, void *, uint32_t colorId)
    {
        Emit(0x720, colorId, self->mTransparentColor);
        return self->mTransparentColor;
    }
    static uint32_t __fastcall GetDoubleClickTime(FakeCtrlMgr *self, void *) { return self->mDoubleClickMs; }

    static bool __fastcall QueryInterface(void *, void *, uint32_t, void **) { return false; }
    static uint32_t __fastcall AddRef(void *, void *) { return 2; }
    static uint32_t __fastcall Release(void *, void *) { return 1; }

    static void **Table()
    {
        static void *slots[43]{};
        static bool init = false;
        if (!init) {
            slots[0] = reinterpret_cast<void *>(&QueryInterface);
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[5] = reinterpret_cast<void *>(&GetFont);
            slots[17] = reinterpret_cast<void *>(&CreateScrollbar);
            slots[32] = reinterpret_cast<void *>(&GetColor);
            slots[40] = reinterpret_cast<void *>(&GetDoubleClickTime);
            init = true;
        }
        return slots;
    }

    FakeCtrlMgr() : vptr(Table()) {}
};

struct FakeWinMgr {
    void **vptr = nullptr;
    int32_t mCursorX = 40;
    int32_t mCursorY = 30;
    std::function<void(cGZWin *)> mOnDoModal;

    static bool __fastcall SendInputEvent(FakeWinMgr *, void *, uint32_t type, uint32_t flags, uint32_t param)
    {
        Emit(0x807, type, flags != 0 ? 1u : 0u, param);
        return true;
    }
    static void __fastcall GetCursorPos(FakeWinMgr *self, void *, int32_t *x, int32_t *y)
    {
        *x = self->mCursorX;
        *y = self->mCursorY;
        Emit(0x822, static_cast<Word>(*x), static_cast<Word>(*y));
    }
    static uint32_t __fastcall DoModal(FakeWinMgr *self, void *, void *window)
    {
        Emit(0x82a, window != nullptr ? 1u : 0u);
        if (self->mOnDoModal && window) {
            self->mOnDoModal(static_cast<cGZWin *>(window));
        }
        return 0;
    }
    static bool __fastcall RegisterWindow(FakeWinMgr *, void *, void *) { return true; }
    static bool __fastcall UnregisterWindow(FakeWinMgr *, void *, void *) { return true; }
    static void __fastcall RemoveTimerWindow(FakeWinMgr *, void *, void *) {}
    static void *__fastcall GetKeyboard(FakeWinMgr *, void *) { return nullptr; }
    static bool __fastcall SetCapture(FakeWinMgr *, void *, void *win)
    {
        Emit(0x81e, win != nullptr ? 1u : 0u);
        return true;
    }
    static bool __fastcall ReleaseCapture(FakeWinMgr *, void *, void *win)
    {
        Emit(0x81f, win != nullptr ? 1u : 0u);
        return true;
    }

    static bool __fastcall QueryInterface(void *, void *, uint32_t, void **) { return false; }
    static uint32_t __fastcall AddRef(void *, void *) { return 2; }
    static uint32_t __fastcall Release(void *, void *) { return 1; }
    static void *__fastcall GetMainWindow(FakeWinMgr *, void *) { return nullptr; }
    static void __fastcall PostWinMessageStruct(FakeWinMgr *, void *, void *, void *) {}
    static void __fastcall OnWindowRemoved(FakeWinMgr *, void *, void *) {}
    static bool __fastcall DestroyWindow(FakeWinMgr *, void *, void *child)
    {
        if (cGZWin *w = static_cast<cGZWin *>(child)) {
            if (ifaces::cIGZWin *parent = w->GetParent()) {
                parent->RemoveChild(w);
            }
        }
        return true;
    }
    static bool __fastcall IsWindowRegistered(FakeWinMgr *, void *, void *) { return true; }
    static void *__fastcall WindowAtPoint(FakeWinMgr *, void *, int32_t, int32_t) { return nullptr; }
    static bool __fastcall SetMouseOverWindow(FakeWinMgr *, void *, void *) { return true; }
    static void *__fastcall GetMouseOverWindow(FakeWinMgr *, void *) { return nullptr; }
    static void __fastcall AddTimerWindow(FakeWinMgr *, void *, void *) {}
    static void *__fastcall GetCapture(FakeWinMgr *, void *) { return nullptr; }
    static void *__fastcall GetCursorManager(FakeWinMgr *, void *) { return nullptr; }
    static void *__fastcall GetFocus(FakeWinMgr *, void *) { return nullptr; }
    static void *__fastcall SetFocus(FakeWinMgr *, void *, void *) { return nullptr; }

    static void **Table()
    {
        static void *slots[74]{};
        static bool init = false;
        if (!init) {
            slots[0] = reinterpret_cast<void *>(&QueryInterface);
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[3] = reinterpret_cast<void *>(&GetMainWindow);
            slots[7] = reinterpret_cast<void *>(&SendInputEvent);
            slots[13] = reinterpret_cast<void *>(&PostWinMessageStruct);
            slots[18] = reinterpret_cast<void *>(&RegisterWindow);
            slots[19] = reinterpret_cast<void *>(&UnregisterWindow);
            slots[20] = reinterpret_cast<void *>(&OnWindowRemoved);
            slots[21] = reinterpret_cast<void *>(&DestroyWindow);
            slots[22] = reinterpret_cast<void *>(&IsWindowRegistered);
            slots[23] = reinterpret_cast<void *>(&WindowAtPoint);
            slots[24] = reinterpret_cast<void *>(&SetMouseOverWindow);
            slots[25] = reinterpret_cast<void *>(&GetMouseOverWindow);
            slots[27] = reinterpret_cast<void *>(&AddTimerWindow);
            slots[28] = reinterpret_cast<void *>(&RemoveTimerWindow);
            slots[29] = reinterpret_cast<void *>(&GetCapture);
            slots[30] = reinterpret_cast<void *>(&SetCapture);
            slots[31] = reinterpret_cast<void *>(&ReleaseCapture);
            slots[33] = reinterpret_cast<void *>(&GetCursorManager);
            slots[34] = reinterpret_cast<void *>(&GetCursorPos);
            slots[37] = reinterpret_cast<void *>(&GetFocus);
            slots[38] = reinterpret_cast<void *>(&SetFocus);
            slots[39] = reinterpret_cast<void *>(&GetKeyboard);
            slots[42] = reinterpret_cast<void *>(&DoModal);
            init = true;
        }
        return slots;
    }

    FakeWinMgr() : vptr(Table()) {}
};

void *__cdecl TestGameNew(uint32_t size)
{
    void *p = ::operator new(size);
    std::memset(p, 0xc5, size);
    return p;
}

void __cdecl TestGameDelete(void *p)
{
    ::operator delete(p);
}

// RAII environment installing FakeGraphicSystem + FakeWinMgr + FakeCtrlMgr into the game's cached service globals.
struct TreeViewEnv {
    difftest::Context &ctx;
    svcfx::AllocatorScope alloc;
    shape::CodePatch gameNew;
    shape::CodePatch gameDelete;
    shape::CodePatch gameDeleteUnsized;
    FakeGraphicSystem gfx;
    FakeFont fontA;
    FakeFont fontB;
    FakeCtrlMgr ctrlMgr;
    FakeDrawContext drawCtx;
    FakeWinMgr winMgr;
    FakeWin owner;
    FakeWin parent;
    void *savedGfx = nullptr;
    void *savedWinMgr = nullptr;
    void *savedCtrl = nullptr;

    explicit TreeViewEnv(difftest::Context &c)
        : ctx(c),
          alloc(),
          gameNew(0x824632, shape::CodeOf(&TestGameNew)),
          gameDelete(0x824624, shape::CodeOf(&TestGameDelete)),
          gameDeleteUnsized(0x82540f, shape::CodeOf(&TestGameDelete))
    {
        fontA.mTag = 1;
        fontA.mLineHeight = 14;
        fontA.mCharWidth = 7;
        fontB.mTag = 2;
        fontB.mLineHeight = 20;
        fontB.mCharWidth = 10;
        ctrlMgr.mFont = &fontA;
        ctrlMgr.mWinMgr = &winMgr;
        owner.mID = 0x777;
        parent.mID = 0x888;
        savedGfx = *ctx.image.At<void *>(kGfxCacheRva);
        savedWinMgr = *ctx.image.At<void *>(kWinMgrCacheRva);
        savedCtrl = *ctx.image.At<void *>(kCtrlMgrCacheRva);
        *ctx.image.At<void *>(kGfxCacheRva) = &gfx;
        *ctx.image.At<void *>(kWinMgrCacheRva) = &winMgr;
        *ctx.image.At<void *>(kCtrlMgrCacheRva) = &ctrlMgr;
    }

    ~TreeViewEnv()
    {
        *ctx.image.At<void *>(kGfxCacheRva) = savedGfx;
        *ctx.image.At<void *>(kWinMgrCacheRva) = savedWinMgr;
        *ctx.image.At<void *>(kCtrlMgrCacheRva) = savedCtrl;
    }

    void AttachWindow(cGZWin *win, int32_t w = 200, int32_t h = 120)
    {
        win->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&winMgr);
        win->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&drawCtx);
        win->mParent = reinterpret_cast<ifaces::cIGZWin *>(&parent);
        win->SetFocusFallback(reinterpret_cast<ifaces::cIGZWin *>(&owner));
        win->SetID(0x555);
        win->SetArea(0, 0, w, h);
    }
};

cGZWin *CreateOriginalTreeView(difftest::Context &ctx)
{
    auto factory = ctx.Original<cGZWin *(__cdecl *)()>(0x92f856);
    return factory();
}

cGZWinTreeView *AsTreeView(cGZWin *winFace)
{
    return static_cast<cGZWinTreeView *>(winFace);
}

cIGZWinTreeView *FaceOf(cGZWin *winFace)
{
    return static_cast<cIGZWinTreeView *>(AsTreeView(winFace));
}

void VerifyTreeViewBytes(difftest::Context &ctx, const char *label, cGZWin *origWin, cGZWin *oursWin)
{
    cGZWinTreeView *a = AsTreeView(origWin);
    cGZWinTreeView *b = AsTreeView(oursWin);
    if (a->mNextNodeId != b->mNextNodeId || a->mNodes.size() != b->mNodes.size() ||
        a->mVisibleNodes.size() != b->mVisibleNodes.size() || a->mSelectedNodes.size() != b->mSelectedNodes.size() ||
        a->mTreeFlags != b->mTreeFlags || a->mInitialized != b->mInitialized || a->mLayoutDirty != b->mLayoutDirty ||
        a->mSelectionDirty != b->mSelectionDirty || a->mHasHScroll != b->mHasHScroll ||
        a->mHasVScroll != b->mHasVScroll || a->mDragInsertAbove != b->mDragInsertAbove ||
        a->mBgColor != b->mBgColor || a->mRowHeight != b->mRowHeight || a->mMaxIconWidth != b->mMaxIconWidth ||
        a->mMinMaxBoxSize != b->mMinMaxBoxSize || a->mIconGutter != b->mIconGutter ||
        a->mMarginX != b->mMarginX || a->mMarginY != b->mMarginY || a->mScrollX != b->mScrollX ||
        a->mScrollbarSize != b->mScrollbarSize || a->mFirstVisibleRow != b->mFirstVisibleRow ||
        a->mLastVisibleRow != b->mLastVisibleRow || a->mTotalVisibleRows != b->mTotalVisibleRows ||
        a->mVisibleRowCapacity != b->mVisibleRowCapacity || a->mFullVisibleRows != b->mFullVisibleRows ||
        a->mLineColor != b->mLineColor || a->mLineThickness != b->mLineThickness ||
        std::memcmp(a->mDefaultColors, b->mDefaultColors, sizeof(a->mDefaultColors)) != 0 ||
        !(a->mSrcViewportRect == b->mSrcViewportRect) || !(a->mDstViewportRect == b->mDstViewportRect) ||
        a->mImages.size() != b->mImages.size()) {
        ctx.Fail("%s: TreeView state mismatch (nodes %u/%u, vis %u/%u, sel %u/%u, flags %x/%x, rowH %u/%u, "
                 "rows %u/%u, first %u/%u, last %u/%u, cap %u/%u, full %u/%u, hscroll %d/%d, vscroll %d/%d)",
                 label, static_cast<unsigned>(a->mNodes.size()), static_cast<unsigned>(b->mNodes.size()),
                 static_cast<unsigned>(a->mVisibleNodes.size()), static_cast<unsigned>(b->mVisibleNodes.size()),
                 static_cast<unsigned>(a->mSelectedNodes.size()), static_cast<unsigned>(b->mSelectedNodes.size()),
                 a->mTreeFlags, b->mTreeFlags, a->mRowHeight, b->mRowHeight, a->mTotalVisibleRows,
                 b->mTotalVisibleRows, a->mFirstVisibleRow, b->mFirstVisibleRow, a->mLastVisibleRow,
                 b->mLastVisibleRow, a->mVisibleRowCapacity, b->mVisibleRowCapacity, a->mFullVisibleRows,
                 b->mFullVisibleRows, a->mHasHScroll, b->mHasHScroll, a->mHasVScroll, b->mHasVScroll);
    }
}

void VerifyLogs(difftest::Context &ctx, const char *label, const Log &a, const Log &b)
{
    if (a != b) {
        size_t n = (std::min)(a.size(), b.size());
        size_t diffIdx = n;
        for (size_t i = 0; i < n; ++i) {
            if (a[i] != b[i]) {
                diffIdx = i;
                break;
            }
        }
        ctx.Fail("%s: log mismatch (len %u vs %u, first diff at %u: 0x%x vs 0x%x)", label,
                 static_cast<unsigned>(a.size()), static_cast<unsigned>(b.size()),
                 static_cast<unsigned>(diffIdx),
                 diffIdx < a.size() ? a[diffIdx] : 0u,
                 diffIdx < b.size() ? b[diffIdx] : 0u);
    }
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// 1. Factory, Constructor, Destructor, QI, AddRef, Release, Activate, Teardown, SetArea, EnsureInitialized, DefaultImgs
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(cGZWinTreeView_FactoryLifecycleAndUnknown, 0x92f856)
{
    auto runSide = [&](bool useOrig) -> Log {
        gLog.clear();
        TreeViewEnv env(ctx);
        cGZWin *win = useOrig ? CreateOriginalTreeView(ctx) : cGZWinTreeView::Create();
        if (!win) {
            ctx.Fail("Create returned null");
            return {};
        }
        cIGZWinTreeView *face = FaceOf(win);

        // Verify vtables on our side match vt_pairs expectations.
        if (!useOrig) {
            const void *faceVt = nullptr;
            const void *winVt = nullptr;
            std::memcpy(&faceVt, face, sizeof(faceVt));
            std::memcpy(&winVt, win, sizeof(winVt));
            if (faceVt != cGZWinTreeView::OwnFaceVTable() || winVt != cGZWinTreeView::OwnVTable()) {
                ctx.Fail("cGZWinTreeView vtables do not match OwnFaceVTable / OwnVTable");
            }
        }

        // GetWindow (slot 59) returns +4 cGZWin face.
        Emit(0x1001, face->GetWindow() == static_cast<void *>(win) ? 1u : 0u);

        // AddRef / QueryInterface across both faces (+0 and +4).
        Emit(0x1002, face->AddRef());
        Emit(0x1003, win->AddRef());

        void *outFace = nullptr;
        void *outWin = nullptr;
        void *outBad = reinterpret_cast<void *>(0x1234);
        Emit(0x1004, face->QueryInterface(cIGZWinTreeView::kIID, &outFace) ? 1u : 0u,
             outFace == static_cast<void *>(face) ? 1u : 0u);
        Emit(0x1005, win->QueryInterface(cIGZWinTreeView::kIID, &outFace) ? 1u : 0u,
             outFace == static_cast<void *>(face) ? 1u : 0u);
        Emit(0x1006, face->QueryInterface(0x22ba0121u, &outWin) ? 1u : 0u, // cIGZWin
             outWin == static_cast<void *>(win) ? 1u : 0u);
        Emit(0x1007, face->QueryInterface(0xdeadcafeu, &outBad) ? 1u : 0u);

        // Activate -> EnsureInitialized -> InitDefaultImages (4 images incl. 2 triangles) + EnsureRootNode + buffer.
        env.AttachWindow(win, 180, 100);
        Emit(0x1008, win->Activate() ? 1u : 0u);
        // Second Activate skips EnsureInitialized.
        Emit(0x1009, win->Activate() ? 1u : 0u);
        // SetArea sets mLayoutDirty.
        win->SetArea(10, 20, 210, 140);
        Emit(0x100a, AsTreeView(win)->mLayoutDirty ? 1u : 0u);

        // Release down to 0 via both faces (5 refs total: 2 AddRef + 3 QI; last Release calls Teardown + deleting dtor).
        Emit(0x100b, face->Release());
        Emit(0x100c, win->Release());
        Emit(0x100d, face->Release());
        Emit(0x100e, win->Release());
        Emit(0x100f, face->Release());
        return gLog;
    };

    Log origLog = runSide(true);
    Log oursLog = runSide(false);
    VerifyLogs(ctx, "FactoryLifecycleAndUnknown", origLog, oursLog);

    // Also test EnsureInitialized when buffer Init fails.
    auto runFailBuf = [&](bool useOrig) -> Log {
        gLog.clear();
        TreeViewEnv env(ctx);
        env.gfx.mFailCreate = true;
        cGZWin *win = useOrig ? CreateOriginalTreeView(ctx) : cGZWinTreeView::Create();
        env.AttachWindow(win, 100, 100);
        cGZWinTreeView *tv = AsTreeView(win);
        if (useOrig) {
            ctx.Original<void(__thiscall *)(void *)>(0x93e255)(tv);
        } else {
            tv->EnsureInitialized();
        }
        Emit(0x1020, tv->mTreeBuffer == nullptr ? 1u : 0u, static_cast<Word>(tv->mImages.size()));
        FaceOf(win)->Release();
        return gLog;
    };
    VerifyLogs(ctx, "EnsureInitialized_FailCreate", runFailBuf(true), runFailBuf(false));

    // Also test EnsureInitialized when buffer Create succeeds but Init fails (lines 1559-1560).
    auto runFailInit = [&](bool useOrig) -> Log {
        gLog.clear();
        TreeViewEnv env(ctx);
        cGZWin *win = useOrig ? CreateOriginalTreeView(ctx) : cGZWinTreeView::Create();
        env.AttachWindow(win, 100, 100);
        cGZWinTreeView *tv = AsTreeView(win);
        // Pre-populate 4 images so InitDefaultImages doesn't consume mFailNextInit.
        for (uint32_t i = 0; i < 4; ++i) {
            cGZRect r{0, 0, 11, 11};
            FakeBuffer dummy;
            FaceOf(win)->SetDefaultImage(i, reinterpret_cast<cIGZLegacyImage *>(&dummy), &r);
        }
        env.gfx.mFailNextInit = true;
        if (useOrig) {
            ctx.Original<void(__thiscall *)(void *)>(0x93e255)(tv);
        } else {
            tv->EnsureInitialized();
        }
        Emit(0x1021, tv->mTreeBuffer == nullptr ? 1u : 0u);
        FaceOf(win)->Release();
        return gLog;
    };
    VerifyLogs(ctx, "EnsureInitialized_FailInit", runFailInit(true), runFailInit(false));
}

// ---------------------------------------------------------------------------------------------------------------------
// 2. Configuration getters/setters and Image table slots (slots 3..22, 37, 40..41)
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(cGZWinTreeView_ConfigAndImages, 0x93efda)
{
    auto runSide = [&](bool useOrig) -> Log {
        gLog.clear();
        TreeViewEnv env(ctx);
        cGZWin *win = useOrig ? CreateOriginalTreeView(ctx) : cGZWinTreeView::Create();
        env.AttachWindow(win, 200, 120);
        cIGZWinTreeView *face = FaceOf(win);

        // Flags (SetFlag / IsFlagSet)
        Emit(0x2001, face->IsFlagSet(cIGZWinTreeView::kFlagRoot) ? 1u : 0u,
             face->IsFlagSet(cIGZWinTreeView::kFlagMultiSelect) ? 1u : 0u);
        face->SetFlag(cIGZWinTreeView::kFlagRoot, true);       // off by default -> turns it on
        face->SetFlag(cIGZWinTreeView::kFlagRoot, true);       // already on -> no-op
        face->SetFlag(cIGZWinTreeView::kFlagMultiSelect, false); // already off -> no-op
        face->SetFlag(cIGZWinTreeView::kFlagMultiSelect, true);
        face->SetFlag(cIGZWinTreeView::kFlagTreeLines, false);
        Emit(0x2002, face->IsFlagSet(cIGZWinTreeView::kFlagMultiSelect) ? 1u : 0u,
             face->IsFlagSet(cIGZWinTreeView::kFlagTreeLines) ? 1u : 0u);

        // Margins
        int32_t mx = 0, my = 0;
        face->GetMargins(&mx, &my);
        Emit(0x2003, static_cast<Word>(mx), static_cast<Word>(my));
        face->SetMargins(3, 3); // unchanged
        face->SetMargins(8, 3); // X-only change
        face->GetMargins(&mx, &my);
        Emit(0x201b, static_cast<Word>(mx), static_cast<Word>(my));
        face->SetMargins(8, 5); // Y-only change
        face->GetMargins(&mx, &my);
        Emit(0x2004, static_cast<Word>(mx), static_cast<Word>(my));

        // IconGutter
        Emit(0x2005, static_cast<Word>(face->GetIconGutter()));
        face->SetIconGutter(3);
        face->SetIconGutter(6);
        Emit(0x2006, static_cast<Word>(face->GetIconGutter()));

        // BaseColor / LineThickness
        uint32_t lc = 0, lt = 0;
        face->GetBaseColor(&lc, &lt);
        Emit(0x2007, lc, lt);
        face->SetBaseColor(0x00112233u, 2);
        face->GetBaseColor(&lc, &lt);
        Emit(0x2008, lc, lt);

        // RowHeight & MinMaxBoxSize (including clamp > mRowHeight)
        Emit(0x2009, static_cast<Word>(face->GetRowHeight()), static_cast<Word>(face->GetMinMaxBoxSize()));
        face->SetValue1336(16);
        face->SetValue1336(18);
        face->SetMinMaxBoxSize(99); // clamped to 18
        Emit(0x200a, static_cast<Word>(face->GetRowHeight()), static_cast<Word>(face->GetMinMaxBoxSize()));
        face->SetMinMaxBoxSize(11);
        face->SetMinMaxBoxSize(11);
        Emit(0x200b, static_cast<Word>(face->GetMinMaxBoxSize()));

        // Background color & Highlight color
        face->SetColor133f(0x00445566u);
        face->SetColor133f(0x00445566u);
        Emit(0x200c, face->GetBackgroundColor());
        face->SetHighlightColor(0x00778899u);
        face->SetHighlightColor(0x00778899u);
        Emit(0x200d, face->GetHighlightColor());

        // Default colors (0..3 and out-of-range 4)
        face->SetDefaultColor(0, 0x111111u);
        face->SetDefaultColor(1, 0x222222u);
        face->SetDefaultColor(2, 0x333333u);
        face->SetDefaultColor(3, 0x444444u);
        face->SetDefaultColor(4, 0x555555u);
        Emit(0x200e, face->GetDefaultColor(0), face->GetDefaultColor(1), face->GetDefaultColor(2),
             face->GetDefaultColor(3), face->GetDefaultColor(4));

        // Default font (same, new, null)
        face->SetDefaultFont(reinterpret_cast<cIGZFont *>(&env.fontA));
        face->SetDefaultFont(reinterpret_cast<cIGZFont *>(&env.fontA));
        face->SetDefaultFont(reinterpret_cast<cIGZFont *>(&env.fontB));

        // Images: SetDefaultImage (valid, out-of-range, empty rect auto-sizes, replace), AddImage (null, valid, empty),
        // GetImage (valid, out-of-range), ClearExtraImages.
        FakeBuffer img0, img1, img2;
        img0.mTag = 50;
        img0.Init(12, 10, 1, 32);
        img1.mTag = 51;
        img1.Init(24, 22, 1, 32);
        img2.mTag = 52;
        img2.Init(16, 16, 1, 32);

        cGZRect emptyR{0, 0, 0, 0};
        cGZRect subR{2, 2, 10, 8};
        Emit(0x2010, face->SetDefaultImage(4, reinterpret_cast<cIGZLegacyImage *>(&img0), &subR) ? 1u : 0u);
        Emit(0x2011, face->SetDefaultImage(0, reinterpret_cast<cIGZLegacyImage *>(&img0), &emptyR) ? 1u : 0u);
        Emit(0x2012, face->SetDefaultImage(0, reinterpret_cast<cIGZLegacyImage *>(&img1), &subR) ? 1u : 0u);
        Emit(0x2013, face->SetDefaultImage(3, reinterpret_cast<cIGZLegacyImage *>(&img1), &emptyR) ? 1u : 0u);

        int32_t rEmpty[4] = {0, 0, 0, 0};
        int32_t rSub[4] = {1, 2, 9, 10};
        Emit(0x2014, face->AddImage(nullptr, rEmpty));
        uint32_t id4 = face->AddImage(reinterpret_cast<cIGZLegacyImage *>(&img2), rEmpty);
        uint32_t id5 = face->AddImage(reinterpret_cast<cIGZLegacyImage *>(&img0), rSub);
        Emit(0x2015, id4, id5, static_cast<Word>(face->GetRowHeight()));

        // AddImage with image larger than mMaxIconWidth and mRowHeight (updates both).
        FakeBuffer bigImg;
        bigImg.mTag = 0x2002;
        bigImg.mW = 24;
        bigImg.mH = 22;
        bigImg.mBounds = {0, 0, 24, 22};
        int32_t bigRect[4]{0, 0, 24, 22};
        uint32_t id6 = face->AddImage(reinterpret_cast<cIGZLegacyImage *>(&bigImg), bigRect);
        Emit(0x2019, id6, static_cast<Word>(face->GetRowHeight()));

        // SetHighlightColor when a node is selected (triggers mLayoutDirty + Invalidate).
        cRZString sHi("Hi");
        uint32_t nHi = face->AddNode(0, -3, &sHi, 1);
        face->SetNodeSelected(nHi, 1);
        face->SetHighlightColor(0x00abcdefu);
        Emit(0x201a, face->GetHighlightColor());

        cIGZLegacyImage *gotImg = nullptr;
        int32_t gotRect[4]{};
        bool got4 = face->GetImage(id4, &gotImg, gotRect);
        Emit(0x2016, got4 ? 1u : 0u, static_cast<Word>(gotRect[2]), static_cast<Word>(gotRect[3]));
        bool got5 = face->GetImage(id5, &gotImg, gotRect);
        Emit(0x201c, got5 ? 1u : 0u, static_cast<Word>(gotRect[0]), static_cast<Word>(gotRect[2]));
        Emit(0x2017, face->GetImage(99, &gotImg, gotRect) ? 1u : 0u);

        face->ClearExtraImages();
        Emit(0x2018, face->GetImage(4, &gotImg, gotRect) ? 1u : 0u);
        face->ClearExtraImages(); // already <= 4 -> no-op

        face->Release();
        return gLog;
    };

    VerifyLogs(ctx, "ConfigAndImages", runSide(true), runSide(false));
}

// ---------------------------------------------------------------------------------------------------------------------
// 3. Tree node CRUD, ordering (-2/-3/-4/sibling), MoveNode, RemoveNode, Get/SetNodeInfo, properties, selection
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(cGZWinTreeView_NodesAndQueries, 0x93e042)
{
    auto runSide = [&](bool useOrig) -> Log {
        gLog.clear();
        TreeViewEnv env(ctx);
        cGZWin *win = useOrig ? CreateOriginalTreeView(ctx) : cGZWinTreeView::Create();
        env.AttachWindow(win, 220, 140);
        cIGZWinTreeView *face = FaceOf(win);

        // AddNode triggers EnsureInitialized (creates root node 0).
        cRZString sAlpha("Bravo");
        cRZString sBeta("Alpha");
        cRZString sGamma("Charlie");
        cRZString sDelta("Delta");
        cRZString sSub("SubChild");

        uint32_t n1 = face->AddNode(0, -3, &sAlpha, 101); // last
        uint32_t n2 = face->AddNode(0, -2, &sBeta, 102);  // first
        uint32_t n3 = face->AddNodeWithImages(0, -4, &sGamma, 0, 1, 2, 3); // sorted
        uint32_t n4 = face->AddNode(0, static_cast<int32_t>(n1), &sDelta, 104); // before sibling n1
        uint32_t n5 = face->AddNode(n1, -3, &sSub, 105);
        uint32_t nBadParent = face->AddNode(999, -3, &sSub, 0);
        Emit(0x3001, n1, n2, n3, n4, n5);
        Emit(0x3002, nBadParent, face->GetNodeChildCount(0), face->GetNodeChildCount(n1), face->GetNodeChildCount(999));

        // GetNodeChildren (null out, bad node, valid)
        uint32_t children[8]{};
        Emit(0x3003, face->GetNodeChildren(0, nullptr) ? 1u : 0u, face->GetNodeChildren(999, children) ? 1u : 0u,
             face->GetNodeChildren(0, children) ? 1u : 0u);
        Emit(0x3004, children[0], children[1], children[2], children[3]);

        // Text / Data / Images / Font / Colors / Expanded / Parent / Position
        cRZString sRenamed("Bravo2");
        Emit(0x3005, face->SetNodeText(n1, &sRenamed) ? 1u : 0u, face->SetNodeText(999, &sRenamed) ? 1u : 0u,
             face->GetNodeText(n1)->Strlen(), face->GetNodeText(999)->Strlen());

        Emit(0x3006, face->GetNodeData(n1), face->GetNodeData(999),
             face->SetNodeData(n1, 555) ? 1u : 0u, face->SetNodeData(999, 555) ? 1u : 0u,
             face->GetNodeData(n1));

        for (uint32_t i = 0; i <= 4; ++i) {
            Emit(0x3007, i, face->SetNodeImage(n1, i, 10 + i) ? 1u : 0u, face->GetNodeImage(n1, i));
        }
        Emit(0x3008, face->SetNodeImage(999, 0, 1) ? 1u : 0u, face->GetNodeImage(999, 0));

        cIGZFont *fontBPtr = reinterpret_cast<cIGZFont *>(&env.fontB);
        Emit(0x3019, face->SetNodeFont(n1, fontBPtr) ? 1u : 0u,
             face->SetNodeFont(n1, fontBPtr) ? 1u : 0u, // same -> no-op
             face->SetNodeFont(n1, nullptr) ? 1u : 0u,  // fallback to default font
             face->SetNodeFont(999, nullptr) ? 1u : 0u);
        Emit(0x3009, face->GetNodeFont(n1) == reinterpret_cast<cIGZFont *>(&env.fontA) ? 1u : 0u,
             face->GetNodeFont(999) == nullptr ? 1u : 0u);

        for (uint32_t i = 0; i <= 4; ++i) {
            Emit(0x300a, i, face->SetNodeColor(n1, i, 0x100u + i) ? 1u : 0u, face->GetNodeColor(n1, i));
        }
        Emit(0x300b, face->SetNodeColor(999, 0, 1) ? 1u : 0u, face->GetNodeColor(999, 0));

        Emit(0x301a, face->SetNodeExpanded(n1, true) ? 1u : 0u,
             face->SetNodeExpanded(n1, true) ? 1u : 0u,
             face->SetNodeExpanded(n1, false) ? 1u : 0u,
             face->SetNodeExpanded(999, true) ? 1u : 0u);
        Emit(0x300c, face->IsNodeExpanded(n1), face->IsNodeExpanded(999), face->GetNodeParent(n5),
             face->GetNodeParent(0), static_cast<Word>(face->GetNodePosition(n2)));
        Emit(0x300d, face->GetNodeParent(999), static_cast<Word>(face->GetNodePosition(999)));

        // Test AddNodeWithImages on a fresh uninitialized view (hits EnsureInitialized inside AddNodeWithImages)
        // and AddNodeStruct with a taller font (fontB lineHeight 20 > mRowHeight 16).
        {
            cGZWin *w2 = useOrig ? CreateOriginalTreeView(ctx) : cGZWinTreeView::Create();
            env.AttachWindow(w2, 160, 100);
            cIGZWinTreeView *f2 = FaceOf(w2);
            uint32_t nInit = f2->AddNodeWithImages(0, -3, &sAlpha, 0, 1, 2, 3);
            cGZWinTreeViewNodeInsert desc{};
            desc.mParentId = 0;
            desc.mPosition = -3;
            desc.mInfo.mFont = reinterpret_cast<cIGZFont *>(&env.fontB);
            desc.mInfo.mText->FromChar("Tall", 4);
            uint32_t nTall = f2->AddNodeStruct(&desc);
            Emit(0x3017, nInit, nTall, static_cast<Word>(f2->GetRowHeight()));
            f2->Release();
        }

        // GetNodeInfo & SetNodeInfo (construct/destroy NodeInfo via original 0x93b0ca / 0x93b30d on orig side)
        alignas(cGZWinTreeViewNodeInfo) uint8_t infoStorage[sizeof(cGZWinTreeViewNodeInfo)]{};
        cGZWinTreeViewNodeInfo *info = reinterpret_cast<cGZWinTreeViewNodeInfo *>(infoStorage);
        if (useOrig) {
            ctx.Original<cGZWinTreeViewNodeInfo *(__thiscall *)(void *)>(0x93b0ca)(info);
        } else {
            new (info) cGZWinTreeViewNodeInfo();
        }
        bool infoBad = face->GetNodeInfo(999, info);
        bool infoOk = face->GetNodeInfo(n1, info);
        Emit(0x300e, infoBad ? 1u : 0u, infoOk ? 1u : 0u,
             static_cast<Word>(info->mChildIds.size()), info->mData);
        info->mExpanded = true;
        info->mSelected = true;
        info->mVisible = true;
        info->mData = 777;
        Emit(0x300f, face->SetNodeInfo(999, info) ? 1u : 0u, face->SetNodeInfo(n1, info) ? 1u : 0u,
             face->IsNodeExpanded(n1), face->IsNodeSelected(n1), face->GetNodeData(n1));
        info->mSelected = false;
        Emit(0x3018, face->SetNodeInfo(n1, info) ? 1u : 0u, face->IsNodeSelected(n1));
        if (useOrig) {
            ctx.Original<void(__thiscall *)(void *)>(0x93b30d)(info);
        } else {
            info->~cGZWinTreeViewNodeInfo();
        }

        // Selection: single-select vs multi-select, DeselectNode, ClearSelection, GetSelected*
        face->SetFlag(cIGZWinTreeView::kFlagMultiSelect, true);
        face->SetNodeSelected(n2, 0); // add to selection
        face->SetNodeSelected(n3, 0);
        uint32_t selIds[8]{};
        face->GetSelectedNodes(selIds);
        Emit(0x3010, face->GetSelectedCount(), face->GetFirstSelectedNode(), selIds[0], selIds[1], selIds[2]);
        Emit(0x3011, face->DeselectNode(n2) ? 1u : 0u, face->DeselectNode(999) ? 1u : 0u, face->GetSelectedCount());
        face->SetNodeSelected(n1, 1); // clearOthers=1
        Emit(0x3012, face->GetSelectedCount(), face->GetFirstSelectedNode());
        face->ClearSelection();
        Emit(0x3013, face->GetSelectedCount(), face->GetFirstSelectedNode());

        // MoveNode: move n5 under n2 at first (-2), last (-3), and after second sibling (exercises loop ++it)
        face->MoveNode(n5, n2, -2);
        face->MoveNode(n3, n2, -3);
        face->MoveNode(n4, n2, static_cast<int32_t>(n3));
        face->MoveNode(0, n2, -2); // root has no parent -> no-op
        face->MoveNode(999, n2, -2);
        Emit(0x3014, face->GetNodeChildCount(n2), face->GetNodeParent(n5), face->GetNodeParent(n4));

        // RemoveNode (subtree) & RemoveAllNodes
        face->SetNodeSelected(n5, 1);
        Emit(0x3015, face->RemoveNode(999) ? 1u : 0u, face->RemoveNode(n2) ? 1u : 0u,
             face->GetNodeChildCount(0), face->GetSelectedCount());
        face->RemoveAllNodes();
        // Exercise AddNodeStruct's mNodes.empty() gate (0x93e05c) after RemoveAllNodes clears mNodes.
        cGZWinTreeViewNodeInsert emptyDesc{};
        emptyDesc.mParentId = 0;
        emptyDesc.mPosition = -3;
        emptyDesc.mInfo.mText->FromChar("Empty", 5);
        Emit(0x3016, face->GetNodeChildCount(0), face->AddNodeStruct(&emptyDesc),
             face->SetNodeSelected(999, 0) ? 1u : 0u);

        face->Release();
        return gLog;
    };

    VerifyLogs(ctx, "NodesAndQueries", runSide(true), runSide(false));
}

// ---------------------------------------------------------------------------------------------------------------------
// 4. Layout, Scrollbars (H+V creation/range/layout/removal), DoMessage, EnsureNodeVisible, Draw & TreeLines
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(cGZWinTreeView_LayoutScrollbarsAndDraw, 0x93d41a)
{
    auto runSide = [&](bool useOrig) -> Log {
        gLog.clear();
        TreeViewEnv env(ctx);
        cGZWin *win = useOrig ? CreateOriginalTreeView(ctx) : cGZWinTreeView::Create();
        // Small window so both H and V scrollbars trigger!
        env.AttachWindow(win, 90, 54);
        cIGZWinTreeView *face = FaceOf(win);

        face->SetFlag(cIGZWinTreeView::kFlagRoot, true);
        face->SetFlag(cIGZWinTreeView::kFlagNodeIcons, true);
        face->SetFlag(cIGZWinTreeView::kFlagTreeLines, true);
        face->SetFlag(cIGZWinTreeView::kFlagFillBackground, true);
        face->SetBaseColor(0x00224466u, 1);

        cRZString sRoot("RootItem");
        cRZString sA("FirstLongChildName");
        cRZString sB("SecondChild");
        cRZString sC("ThirdChild");
        cRZString sSub("GrandChild");

        win->Activate();
        win->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&env.drawCtx);
        face->SetNodeText(0, &sRoot);
        uint32_t nA = face->AddNode(0, -3, &sA, 1);
        uint32_t nB = face->AddNode(0, -3, &sB, 2);
        uint32_t nC = face->AddNode(0, -3, &sC, 3);
        uint32_t nSub = face->AddNode(nA, -3, &sSub, 4);
        face->SetNodeExpanded(nA, true);
        face->SetNodeSelected(nB, 1);

        // First Draw: runs UpdateLayout (creates both H and V scrollbars), DrawTreeRecursive, DrawNode.
        Emit(0x4001, win->Draw() ? 1u : 0u);

        // Scrollbar notification via DoMessage (H and V, including clamping mLastVisibleRow) and OnMouseWheel.
        cGZWinTreeView *tv = AsTreeView(win);
        if (tv->mHScrollbar) {
            tv->mHScrollbar->SetValue(12);
            cGZMessage hMsg{3, cGZWinTreeView::kMsgScrollValueChanged,
                            reinterpret_cast<void *>(static_cast<uintptr_t>(cGZWinTreeView::kHScrollId)), 0};
            win->DoMessage(&hMsg);
            Emit(0x4007, static_cast<Word>(tv->mScrollX));
            tv->mHScrollbar->SetValue(20); // must NOT be read by kVScrollId message below
        }
        if (tv->mVScrollbar) {
            tv->mVScrollbar->SetValue(2);
            cGZMessage vMsg{3, cGZWinTreeView::kMsgScrollValueChanged,
                            reinterpret_cast<void *>(static_cast<uintptr_t>(cGZWinTreeView::kVScrollId)), 0};
            win->DoMessage(&vMsg);
            Emit(0x4008, static_cast<Word>(tv->mScrollX), tv->mFirstVisibleRow, tv->mLastVisibleRow);
            // Clamp mLastVisibleRow when scrolled to bottom
            tv->mVScrollbar->SetValue(4);
            win->DoMessage(&vMsg);
            Emit(0x400a, tv->mFirstVisibleRow, tv->mLastVisibleRow);
            tv->mVScrollbar->SetValue(1);
            win->DoMessage(&vMsg);
            Emit(0x400b, tv->mFirstVisibleRow, tv->mLastVisibleRow);
        }
        // With mFirstVisibleRow == 1, wheel down sets 2 and wheel up sets 0 (distinguishes direction).
        win->OnMouseWheel(10, 10, 0, -120);
        Emit(0x4009, tv->mVScrollbar ? static_cast<Word>(tv->mVScrollbar->GetValue()) : 0u);
        win->OnMouseWheel(10, 10, 0, 120);
        Emit(0x4002, static_cast<Word>(tv->mScrollX), tv->mFirstVisibleRow,
             tv->mVScrollbar ? static_cast<Word>(tv->mVScrollbar->GetValue()) : 0u);

        // IsNodeVisible & EnsureNodeVisible (collapsed ancestor + scroll up + scroll down).
        face->SetNodeExpanded(nA, false);
        Emit(0x4003, face->IsNodeVisible(nSub) ? 1u : 0u, face->EnsureNodeVisible(nSub) ? 1u : 0u,
             face->IsNodeExpanded(nA));
        Emit(0x4004, face->EnsureNodeVisible(0) ? 1u : 0u, face->EnsureNodeVisible(nC) ? 1u : 0u);

        // Test PruneDeselectedNodes during Draw when mSelectionDirty is set (BEFORE selecting nC!).
        tv->mNodes[nB]->mSelected = false;
        tv->mSelectionDirty = true;
        win->Draw();
        // Also test mDragInsertAbove blended selection highlight in DrawNode.
        face->SetNodeSelected(nC, 1);
        tv->mDragInsertAbove = true;
        win->Draw();
        tv->mDragInsertAbove = false;

        // Test EnsureNodeVisible(0) returning false when root is hidden, plus scrollbar range clamping.
        face->SetFlag(cIGZWinTreeView::kFlagRoot, false);
        Emit(0x4006, face->EnsureNodeVisible(0) ? 1u : 0u);
        if (tv->mHScrollbar) {
            tv->mHScrollbar->SetValue(9999);
        }
        if (tv->mVScrollbar) {
            tv->mVScrollbar->SetValue(9999);
        }
        tv->mFirstVisibleRow = 99;
        win->SetArea(0, 0, 90, 52);
        win->Draw();

        // Test hidden root (kFlagRoot=false) + no icons (kFlagNodeIcons=false) + large window (scrollbars removed!).
        face->SetFlag(cIGZWinTreeView::kFlagNodeIcons, false);
        win->SetArea(0, 0, 400, 300);
        win->Draw();
        Emit(0x4005, tv->mHasHScroll ? 1u : 0u, tv->mHasVScroll ? 1u : 0u, tv->mTotalVisibleRows);

        // Test even (8, 10) and odd (7) mMinMaxBoxSize for all box +/- barLen branches.
        face->SetFlag(cIGZWinTreeView::kFlagRoot, true);
        face->SetMinMaxBoxSize(7);
        face->SetNodeExpanded(nA, false);
        win->Draw();
        face->SetMinMaxBoxSize(8);
        win->Draw();
        face->SetMinMaxBoxSize(10);
        win->Draw();

        // Trigger scrollbars again with mScrollbarHasImage=false, then Release while BOTH scrollbars exist
        // (covers default scrollbar thickness branches + Teardown releasing H and V scrollbars).
        env.ctrlMgr.mScrollbarHasImage = false;
        win->SetArea(0, 0, 80, 48);
        win->Draw();
        face->Release();
        return gLog;
    };

    VerifyLogs(ctx, "LayoutScrollbarsAndDraw", runSide(true), runSide(false));
}

// ---------------------------------------------------------------------------------------------------------------------
// 5. Keyboard (Esc, Enter, PgUp/PgDn/Home/End/Up/Down/Left/Right) and Mouse (Down, DoubleClick, Ctrl/Shift, Right, Wheel)
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(cGZWinTreeView_KeyboardAndMouseInput, 0x93c8be)
{
    auto runSide = [&](bool useOrig) -> Log {
        gLog.clear();
        QpcScope qpc(ctx);
        IatGuard keyIat(ctx, kIatGetAsyncKeyState, reinterpret_cast<void *>(&FakeGetAsyncKeyState));

        // Save & pre-initialize OnMouseDown click statics on both sides (original: 0x10f4de0..0x10f4e14,
        // ours: cGZWinTreeView::ResetClickStateForTests) so repeated runs in the same process always start fresh.
        uint8_t savedMouseStatics[0x34]{};
        std::memcpy(savedMouseStatics, ctx.image.At<uint8_t>(kMouseDownStopwatchRva), sizeof(savedMouseStatics));
        struct MouseStaticsRestore {
            difftest::Context &c;
            const uint8_t *saved;
            ~MouseStaticsRestore()
            {
                std::memcpy(c.image.At<uint8_t>(kMouseDownStopwatchRva), saved, 0x34);
                cGZWinTreeView::ResetClickStateForTests();
            }
        } mouseRestore{ctx, savedMouseStatics};
        if (useOrig) {
            std::memset(ctx.image.At<uint8_t>(kMouseDownStopwatchRva), 0, 0x34);
            ctx.image.At<cRZStopwatch>(kMouseDownStopwatchRva)->Construct(4);
            *ctx.image.At<uint32_t>(kMouseDownGuardRva) = 1;
        } else {
            cGZWinTreeView::ResetClickStateForTests();
        }
        gFakeQpc = 50000;
        gFakeCtrlDown = false;
        gFakeShiftDown = false;

        TreeViewEnv env(ctx);
        cGZWin *win = useOrig ? CreateOriginalTreeView(ctx) : cGZWinTreeView::Create();
        env.AttachWindow(win, 240, 80);
        cIGZWinTreeView *face = FaceOf(win);
        face->SetFlag(cIGZWinTreeView::kFlagMultiSelect, true);
        face->SetFlag(cIGZWinTreeView::kFlagNodeIcons, true);
        face->SetFlag(cIGZWinTreeView::kFlagTreeLines, true);

        win->Activate();
        win->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&env.drawCtx);
        cRZString sRoot("Root");
        cRZString s1("One");
        cRZString s2("Two");
        cRZString s3("Three");
        cRZString s1a("OneA");
        face->SetNodeText(0, &sRoot);
        uint32_t n1 = face->AddNode(0, -3, &s1, 1);
        uint32_t n2 = face->AddNode(0, -3, &s2, 2);
        uint32_t n3 = face->AddNode(0, -3, &s3, 3);
        uint32_t n1a = face->AddNode(n1, -3, &s1a, 4);
        face->SetNodeExpanded(n1, true);
        win->Draw(); // populates mBoxRect / mIconRect / mTextRect

        // Keyboard navigation: Down, Down, Left (collapse n1), Left (parent), Right (expand), Right (move down),
        // End, Home, PgDn, PgUp, Enter (toggle), Esc (clear), unhandled key.
        win->OnKeyDown(0x28, 0); // Down
        win->OnKeyDown(0x28, 0); // Down -> n1
        win->OnKeyDown(0x25, 0); // Left -> collapse n1
        win->OnKeyDown(0x25, 0); // Left -> parent (root)
        win->OnKeyDown(0x28, 0); // Down -> n1
        win->OnKeyDown(0x27, 0); // Right -> expand n1
        win->OnKeyDown(0x27, 0); // Right -> move to next row
        win->OnKeyDown(0x23, 0); // End
        win->OnKeyDown(0x24, 0); // Home
        win->OnKeyDown(0x22, 0); // PgDn
        win->OnKeyDown(0x21, 0); // PgUp
        win->OnKeyDown(0x26, 0); // Up (clamps to 0)
        win->OnKeyDown(0x41, 0); // unhandled 'A'
        face->SetNodeSelected(n1, 1);
        win->Draw();
        win->OnKeyDown(0x0d, 0); // Enter -> collapse n1
        win->OnKeyDown(0x0d, 0); // Enter -> expand n1
        win->OnKeyDown(0x1b, 0); // Escape -> ClearSelection
        Emit(0x5001, face->GetSelectedCount(), face->IsNodeExpanded(n1), n1a);

        // Mouse wheel down & up
        win->Draw();
        win->OnMouseWheel(10, 10, 0, -120);
        win->OnMouseWheel(10, 10, 0, 120);

        // Click outside viewport -> returns false
        Emit(0x5002, win->OnMouseDown(500, 500, 0) ? 1u : 0u, win->OnMouseDownR(500, 500, 0) ? 1u : 0u);

        // Compute coordinates for n1's +/- box, icon, and text from its drawn rects.
        cGZWinTreeView *tv = AsTreeView(win);
        cGZWinTreeView::TreeNode *node1 = tv->mNodes[n1];
        cGZWinTreeView::TreeNode *node3 = tv->mNodes[n3];
        int32_t boxX = node1->mBoxRect.left + tv->mMarginX - tv->mScrollX;
        int32_t boxY = node1->mBoxRect.top + tv->mMarginY;
        int32_t txt1X = node1->mTextRect.left + tv->mMarginX - tv->mScrollX;
        int32_t txt1Y = node1->mTextRect.top + tv->mMarginY;
        int32_t txt3X = node3->mTextRect.left + tv->mMarginX - tv->mScrollX;
        int32_t txt3Y = node3->mTextRect.top + tv->mMarginY;

        // Click +/- box on n1 (collapses n1, then re-expands)
        win->OnMouseDown(boxX, boxY, 0);
        gFakeQpc += 1000;
        win->OnMouseDown(boxX, boxY, 0);
        win->Draw();

        // Single-click n1 text, then fast double-click n1 text (within 500ms)
        gFakeQpc += 1000;
        win->OnMouseDown(txt1X, txt1Y, 0);
        gFakeQpc += 100;
        win->OnMouseDown(txt1X, txt1Y, 0); // double-click -> activates & collapses n1!
        gFakeQpc += 1000;
        win->OnMouseDown(txt1X, txt1Y, 0); // expand again via SetNodeExpanded
        face->SetNodeExpanded(n1, true);
        win->Draw();

        // Ctrl+click n3 (adds to selection), then Ctrl+click n3 again (deselects)
        gFakeCtrlDown = true;
        gFakeQpc += 1000;
        win->OnMouseDown(txt3X, txt3Y, 0);
        Emit(0x5003, face->GetSelectedCount());
        gFakeQpc += 1000;
        win->OnMouseDown(txt3X, txt3Y, 0);
        Emit(0x5004, face->GetSelectedCount());
        gFakeCtrlDown = false;

        // Shift+click n3 (range selects from n1 through n3 via SelectRangeRecursive)
        gFakeShiftDown = true;
        gFakeQpc += 1000;
        win->OnMouseDown(txt3X, txt3Y, 0);
        Emit(0x5005, face->GetSelectedCount(), face->IsNodeSelected(n2));
        // Reverse-order Shift-click (anchor below clicked node -> hits rangeStart = node->mId branch).
        gFakeShiftDown = false;
        gFakeQpc += 1000;
        win->OnMouseDown(txt3X, txt3Y, 0);
        gFakeShiftDown = true;
        gFakeQpc += 1000;
        win->OnMouseDown(txt1X, txt1Y, 0);
        Emit(0x5007, face->GetSelectedCount(), face->IsNodeSelected(n2));
        gFakeShiftDown = false;

        // Right-click on n1 text
        win->OnMouseDownR(txt1X, txt1Y, 0);
        Emit(0x5006, face->GetFirstSelectedNode());

        face->Release();
        return gLog;
    };

    Log origLog = runSide(true);
    Log oursLog = runSide(false);
    // Both sides reset OnMouseDown click statics via MouseStaticsRestore / ResetClickStateForTests.
    VerifyLogs(ctx, "KeyboardAndMouseInput", origLog, oursLog);

    // Empty laid-out tree safety check (ours only: original 0x93c8be wraps mTotalVisibleRows - 1 and reads OOB).
    {
        TreeViewEnv env(ctx);
        cGZWin *emptyWin = cGZWinTreeView::Create();
        env.AttachWindow(emptyWin, 200, 100);
        emptyWin->Activate(); // kFlagRoot is off by default -> mTotalVisibleRows == 0
        if (!emptyWin->OnKeyDown(0x28, 0) || !emptyWin->OnKeyDown(0x23, 0)) {
            ctx.Fail("OnKeyDown on empty tree should safely return true");
        }
        FaceOf(emptyWin)->Release();
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 6. Drag-and-Drop (OnMouseMove, cGZWinTreeViewDrag Activate/Draw/OnMouseMove/OnMouseUp/Teardown, UpdateDragTarget)
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(cGZWinTreeView_DragAndDrop, 0x93cf6c)
{
    auto runSide = [&](bool useOrig) -> Log {
        gLog.clear();
        TreeViewEnv env(ctx);
        cGZWin *win = useOrig ? CreateOriginalTreeView(ctx) : cGZWinTreeView::Create();
        env.AttachWindow(win, 220, 120);
        cIGZWinTreeView *face = FaceOf(win);

        win->Activate();
        win->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&env.drawCtx);
        cRZString sRoot("Root");
        cRZString s1("Item1");
        cRZString s1Child("Item1Child");
        cRZString s2("Item2");
        cRZString s3("Item3");
        face->SetNodeText(0, &sRoot);
        uint32_t n1 = face->AddNode(0, -3, &s1, 1);
        face->AddNode(n1, -3, &s1Child, 11); // gives n1 a +/- box so mHasBoxRect is true during drag
        uint32_t n2 = face->AddNode(0, -3, &s2, 2);
        uint32_t n3 = face->AddNode(0, -3, &s3, 3);
        face->SetNodeSelected(n1, 1);
        win->Draw();

        // Keep drag overlay aligned with tree view origin so ConvertPointTo maps coordinates directly.
        env.winMgr.mCursorX = 0;
        env.winMgr.mCursorY = 0;

        // Early exits: no left button flag, or cursor still on selected node.
        win->OnMouseMove(10, 10, 0);
        cGZWinTreeView *tv = AsTreeView(win);
        int32_t n1Y = tv->mNodes[n1]->mTextRect.top + tv->mMarginY;
        int32_t n3Y = tv->mNodes[n3]->mTextRect.top + tv->mMarginY;
        win->OnMouseMove(10, n1Y, 0x10); // still over selected n1 -> no drag

        // Owner declines drag.
        env.owner.mAllowDrag = false;
        win->OnMouseMove(10, n3Y, 0x10);
        env.owner.mAllowDrag = true;

        // Owner allows drag -> DoModal exercises cGZWinTreeViewDrag::Activate, Draw, OnMouseMove (UpdateDragTarget
        // over self, over n3 upper half -> mDragInsertAbove=true), OnMouseUp (SendInputEvent), and Teardown!
        env.winMgr.mOnDoModal = [&](cGZWin *dragWin) {
            dragWin->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&env.winMgr);
            dragWin->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&env.drawCtx);
            dragWin->mParent = reinterpret_cast<ifaces::cIGZWin *>(&env.parent);
            Emit(0x6001, dragWin->Activate() ? 1u : 0u);
            dragWin->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&env.drawCtx);
            Emit(0x6002, dragWin->Draw() ? 1u : 0u);
            // Move over dragged node n1 itself (UpdateDragTarget skips validTarget), then over n3 upper half.
            static_cast<cGZWinTreeViewDrag *>(dragWin)->mOffsetX = 4;
            Emit(0x6003, dragWin->OnMouseMove(20, n1Y, 0x10) ? 1u : 0u);
            Emit(0x6008, static_cast<Word>(dragWin->mArea[0]), static_cast<Word>(dragWin->mArea[1]));
            static_cast<cGZWinTreeViewDrag *>(dragWin)->mOffsetX = 0;
            Emit(0x6006, dragWin->OnMouseMove(20, n3Y, 0x10) ? 1u : 0u);
            Emit(0x6004, dragWin->OnMouseUp(20, n3Y, 0) ? 1u : 0u);
        };
        win->OnMouseMove(10, n3Y, 0x10);
        Emit(0x6005, face->GetFirstSelectedNode(), n2);

        // Second drag: no icons, leaf node n2 (exercises bounds = sel->mTextRect), drop onto n1 upper half
        // (first child -> dropAfterId = kPosFirst) and n3 lower half (mDragInsertAbove = false).
        face->SetFlag(cIGZWinTreeView::kFlagNodeIcons, false);
        face->SetNodeSelected(n2, 1);
        win->Draw();
        env.winMgr.mOnDoModal = [&](cGZWin *dragWin) {
            dragWin->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&env.winMgr);
            dragWin->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&env.drawCtx);
            dragWin->mParent = reinterpret_cast<ifaces::cIGZWin *>(&env.parent);
            dragWin->Activate();
            dragWin->OnMouseMove(20, n1Y, 0x10);
            dragWin->OnMouseUp(20, n1Y, 0);
        };
        win->OnMouseMove(10, n1Y, 0x10);

        int32_t n2Y = tv->mNodes[n2]->mTextRect.top + tv->mMarginY + static_cast<int32_t>(tv->mRowHeight / 2);
        env.winMgr.mOnDoModal = [&](cGZWin *dragWin) {
            dragWin->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&env.winMgr);
            dragWin->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&env.drawCtx);
            dragWin->mParent = reinterpret_cast<ifaces::cIGZWin *>(&env.parent);
            dragWin->Activate();
            dragWin->OnMouseMove(20, n2Y, 0x10);
            dragWin->OnMouseUp(20, n2Y, 0);
        };
        win->OnMouseMove(10, n2Y, 0x10);
        Emit(0x6007, face->GetFirstSelectedNode());

        face->Release();
        return gLog;
    };

    VerifyLogs(ctx, "DragAndDrop", runSide(true), runSide(false));
}
