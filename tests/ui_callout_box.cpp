// Differential tests for cTSWinCalloutBox and cTSWinMultiIconCalloutBox (src/ui/cTSWinCalloutBox.h / .cpp):
// whole standalone-shape classes:
//   - cTSWinCalloutBox: cITSWinCalloutBox +0 (0xe88e0c, 25 slots), cGZWin +4 (0xe88e74, 173 slots), sizeof 0x214.
//   - cTSWinMultiIconCalloutBox: +0 (0xe891a0, 25 slots), +4 (0xe89208, 173 slots),
//     cITSWinMultiIconCalloutBox +0x214 (0xe894c0, 27 slots), sizeof 0x22c.
//
// Covered RVAs (all verified through our vtables and factories):
//   cTSWinCalloutBox: 0xb6b5d0 Create, 0xb6b1c0 ctor, 0xb6b3b0 dtor, 0xb6b560 deleting dtor (thunk 0xb6b558),
//     0xb6ba40 QI (thunk 0xb6ba67), 0xb6cda0 SetBackgroundImage, 0xb6d0c0 SetTitle, 0xb6b930 GetTitle,
//     0xb6d020 SetText, 0xb6b920 GetText, 0xb6d100 SetTitleFontId, 0xb6d060 SetTextFontId,
//     0xb6cea0 SetIconImage, 0xb6b8f0 GetIconWidth, 0xb6b8d0 GetIconHeight, 0xb6cf10 SetProgressBar,
//     0xb6cfe0 SetAnchorPoint, 0xb6b910 GetAnchorPoint, 0xb6cd50 SetAnchorOffsetRect, 0xb6b8c0 GetAnchorOffsetRect,
//     0xb6ce40 SetBoundsRect, 0x7c5b30 SetMaxTextWidth (folded, unhooked), 0xb6b590 DoMessage, 0xb6b940 Activate,
//     0xb6d190 Teardown, 0xb6d150 SetVisible, 0xb6b640 Draw, 0xb6ce90 MarkDirty, 0xb6ba70 UpdateLayoutAndRender.
//   cTSWinMultiIconCalloutBox: 0xb6d340 Create, 0xb6d250 ctor, 0xb6d2c0 dtor, 0xb6d300 deleting dtor (thunk 0xb6d2ed),
//     0xb6d6d0 QI (thunks 0xb6d71b, 0xb6d723), 0xb6d770 SetIconImage, 0xb6d650 GetIconWidth, 0xb6d620 GetIconHeight,
//     0xb6d880 SetProgressBar, 0xb6d3b0 Draw, 0xb6d6c0 Activate, 0xb6d910 Teardown,
//     base-forwarding overrides 0xb6d330 0xb6d750 0xb6d5f0 0xb6d8f0 0xb6d6b0 0xb6d8d0 0xb6d690 0xb6d900 0xb6d8e0
//     0xb6d610 0xb6d8c0 0xb6d680 0xb6d740 0xb6d5e0 0xb6d760 0xb6d600 0xb6d8b0 0xb6d6a0,
//     +0x214 thunks 0xb6d323 0xb6d72e 0xb6d335 0xb6d755 0xb6d5f5 0xb6d8f5 0xb6d6b5 0xb6d8d5 0xb6d695 0xb6d905
//     0xb6d8e5 0xb6d870 0xb6d615 0xb6d66a 0xb6d63a 0xb6d89c 0xb6d8c5 0xb6d685 0xb6d745 0xb6d5e5 0xb6d765 0xb6d605
//     0xb6d8b5 0xb6d6a5.
//
// Narrowings (documented per docs/verification.md):
//   - Constructor tests (0xb6b1c0, 0xb6d250) skip comparing fields that 0xb6b1c0 leaves uninitialised
//     (mContentWidth/Height, mBubbleWidth/Height, mAreaRect, mProgressBarRect, mTitleRect, mTextRect,
//     mHeaderHeight, mBubbleRect); ours zero-initialises them (DEVIATION(init)).
//   - Destructor tests assume non-throwing Release() on counted members.
//   - MultiIcon Draw (0xb6d3b0) tests valid layout modes 0, 1, 2 (mode >= 3 leaves a stack rect uninitialised in orig).
//   - FakeBuffer::GetWidth/GetHeight are pure read-only dimension getters and are not call-logged; 0xb6d3b0 makes
//     two discarded GetIconWidth/GetIconHeight calls at 0xb6d3f0/0xb6d3f9 that our MultiIcon::Draw omits.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cGZDrawContext.h"
#include "gz/cGZDrawContextAsBuffer.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgrStub.h"
#include "rz/cRZString.h"
#include "ui/cTSWinCalloutBox.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kCalloutFaceVT = 0xe88e0c;
constexpr uint32_t kCalloutWinVT = 0xe88e74;
constexpr uint32_t kMultiFaceVT = 0xe891a0;
constexpr uint32_t kMultiWinVT = 0xe89208;
constexpr uint32_t kMultiExtVT = 0xe894c0;

const vtpair::Entry kCalloutVtPairs[] = {
    {"cTSWinCalloutBox", kCalloutFaceVT, &cTSWinCalloutBox::OwnFaceVTable},
    {"cTSWinCalloutBox+4", kCalloutWinVT, &cTSWinCalloutBox::OwnVTable},
    {"cTSWinMultiIconCalloutBox", kMultiFaceVT, &cTSWinMultiIconCalloutBox::OwnFaceVTable},
    {"cTSWinMultiIconCalloutBox+4", kMultiWinVT, &cTSWinMultiIconCalloutBox::OwnVTable},
    {"cTSWinMultiIconCalloutBox+532", kMultiExtVT, &cTSWinMultiIconCalloutBox::OwnMultiFaceVTable},
};
REGISTER_VT_PAIRS(kCalloutVtPairs);

using Word = uint32_t;
using Log = std::vector<Word>;

Log gLog;

void Emit(Word tag, Word a = 0, Word b = 0, Word c = 0, Word d = 0)
{
    gLog.push_back(tag);
    gLog.push_back(a);
    gLog.push_back(b);
    gLog.push_back(c);
    gLog.push_back(d);
}

void *__cdecl TestGameNew(uint32_t size)
{
    void *p = ::operator new(size);
    std::memset(p, 0xc5, size);
    return p;
}

void __cdecl TestGameDelete(void *p, uint32_t size)
{
    ::operator delete(p, size);
}

template <typename R, typename... Args> R CallSlot(void *face, size_t slot, Args... args)
{
    using Fn = R(__thiscall *)(void *, Args...);
    void **vt = nullptr;
    std::memcpy(&vt, face, sizeof(vt));
    return reinterpret_cast<Fn>(vt[slot])(face, args...);
}

uint32_t ReadWord(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, sizeof(v));
    return v;
}

uint32_t HashBytes(const void *p, uint32_t len)
{
    uint32_t h = 2166136261u;
    if (p) {
        const auto *b = static_cast<const uint8_t *>(p);
        for (uint32_t i = 0; i < len; ++i) {
            h = (h ^ b[i]) * 16777619u;
        }
    }
    return h;
}

bool SameLogs(difftest::Context &ctx, const Log &a, const Log &b, const char *label, int seed, int step)
{
    if (a == b) {
        return true;
    }
    const size_t n = (a.size() < b.size()) ? a.size() : b.size();
    size_t first = n;
    for (size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) {
            first = i;
            break;
        }
    }
    ctx.Fail("%s (seed=%d step=%d): log mismatch at %zu (orig len=%zu ours len=%zu; orig=0x%x ours=0x%x)", label,
             seed, step, first, a.size(), b.size(), first < a.size() ? a[first] : 0u,
             first < b.size() ? b[first] : 0u);
    return false;
}

// ---- Recording fakes ----

struct FakeDrawContext final : public cIGZDrawContext {
    uint32_t mTag = 0x33u;
    uint32_t mRefs = 1;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return --mRefs; }
    void PushTransform() override { Emit(0x303, mTag); }
    void ResetClip() override {}
    void IntersectClip(const cGZRect *r) override
    {
        Emit(0x305, mTag, static_cast<Word>(r->left), static_cast<Word>(r->top), static_cast<Word>(r->right));
        Emit(0x306, static_cast<Word>(r->bottom));
    }
    void IntersectClipAbsolute(const cGZRect *) override {}
    void Translate(const cGZPoint *) override {}
    void SetOrigin(const cGZPoint *) override {}
    void PopTransform() override { Emit(0x309, mTag); }
    void PushState() override {}
    void PopState() override {}
    cGZRect *GetBounds(cGZRect *r) override { return r; }
    cGZRect *GetClip(cGZRect *r) override { return r; }
    cGZPoint *GetOrigin(cGZPoint *p) override { return p; }
    int32_t GetTransformDepth() override { return 0; }
    bool HasTarget() override { return false; }
    void SetTarget(cIGZBuffer *) override {}
    cIGZDrawContextEngine *GetEngine() override { return nullptr; }
    void ResetState() override {}
    void SetColorAt(uint32_t, uint32_t) override {}
    void SetColor(uint32_t) override {}
    void SetBlendMode(uint32_t) override {}
    void SetPremultipliedAlpha(uint8_t) override {}
    void SetTextureModulate(uint8_t) override {}
    void SetAntialias(uint8_t) override {}
    void SetLineWidth(float) override {}
    void ClearGradient() override {}
    void SetGradient(const float *, float, float) override {}
    void ClearTexture() override {}
    void SetTexture(cIGZUnknown *, float, float, float, float) override {}
    void ClearTextureClip() override {}
    void SetTextureClip(const cGZRect *) override {}
    void FillClip() override {}
    void DrawPoint(int32_t, int32_t) override {}
    void DrawLine(int32_t, int32_t, int32_t, int32_t) override {}
    void FillRect(const cGZRect *) override {}
    void FillEllipse(int32_t, int32_t, int32_t, int32_t) override {}
    void DrawEllipse(int32_t, int32_t, int32_t, int32_t) override {}
    void DrawTextureStretched(cIGZUnknown *texture, const cGZRect *src, const cGZRect *dst) override;
    void DrawTextureClipped(cIGZUnknown *texture, const cGZRect *clip, const cGZRect *dst, int32_t x,
                            int32_t y) override;
    void Flush() override { Emit(0x329, mTag); }
    bool InBatch() override { return false; }
    void BeginBatch() override {}
    void EndBatch() override {}
    void DrawPrimitives(uint32_t, const float *, int32_t) override {}
    void DrawPrimitivesAbsolute(uint32_t, const float *, int32_t) override {}
    bool LockSurface(cGZDrawSurface *, uint32_t) override { return false; }
    void UnlockSurface() override {}
};

struct FakeBuffer;

struct FakeDCAsBuffer final : public cIGZDrawContextAsBuffer {
    uint32_t mTag = 0x70u;
    uint32_t mRefs = 1;
    FakeDrawContext *mCtx = nullptr;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++mRefs;
        Emit(0x701, mTag, mRefs);
        return mRefs;
    }
    uint32_t Release() override
    {
        --mRefs;
        Emit(0x702, mTag, mRefs);
        return mRefs;
    }
    cIGZBuffer *GetBuffer() override { return nullptr; }
    cIGZDrawContext *GetContext() override
    {
        Emit(0x704, mTag);
        return mCtx;
    }
    cIGZDrawContext *LockContext() override { return mCtx; }
    void UnlockContext() override {}
    void Init(cIGZDrawContext *, cIGZBuffer *) override {}
    void Refresh() override {}
    void SetColorFromShader(cIGZUnknown *src) override;
};

struct FakeBuffer final : public cIGZBuffer {
    uint32_t mTag = 0;
    uint32_t mRefs = 1;
    uint32_t mWidth = 80;
    uint32_t mHeight = 80;
    cGZRect mBounds{0, 0, 80, 80};
    bool mLockOk = true;
    bool mPixelTransparent = false;
    uint32_t mPixelValue = 0x112233u;
    uint8_t mR = 0x12, mG = 0x34, mB = 0x56;
    FakeDCAsBuffer *mDcAsBuf = nullptr;

    void SetSize(uint32_t w, uint32_t h)
    {
        mWidth = w;
        mHeight = h;
        mBounds = {0, 0, static_cast<int32_t>(w), static_cast<int32_t>(h)};
    }

    bool QueryInterface(uint32_t riid, void **out) override
    {
        Emit(0x200, mTag, riid, mDcAsBuf ? 1u : 0u);
        if (riid == cIGZDrawContextAsBuffer::kIid && mDcAsBuf != nullptr) {
            *out = mDcAsBuf;
            mDcAsBuf->AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        ++mRefs;
        Emit(0x201, mTag, mRefs);
        return mRefs;
    }
    uint32_t Release() override
    {
        --mRefs;
        Emit(0x202, mTag, mRefs);
        return mRefs;
    }
    bool Init(uint32_t w, uint32_t h, uint32_t fmt, uint32_t bits) override
    {
        Emit(0x203, mTag, w, h, (fmt << 16) | (bits & 0xffffu));
        SetSize(w, h);
        return true;
    }
    bool Shutdown() override { return true; }
    bool Uninitialize() override { return true; }
    bool Lock(uint32_t flags) override
    {
        Emit(0x206, mTag, flags, mLockOk ? 1u : 0u);
        return mLockOk;
    }
    bool Unlock(uint32_t flags) override
    {
        Emit(0x207, mTag, flags);
        return true;
    }
    bool IsLocked() override { return false; }
    uint32_t GetWidth() override { return mWidth; }
    uint32_t GetHeight() override { return mHeight; }
    cGZRect GetBounds() override { return mBounds; }
    const cGZRect *GetBoundsPtr() override
    {
        Emit(0x20c, mTag, static_cast<Word>(mBounds.right), static_cast<Word>(mBounds.bottom));
        return &mBounds;
    }
    uint32_t GetMemoryUsage() override { return 0; }
    cGZColorType GetColorType() override { return {1, 32}; }
    cGZColorType GetNativeColorType() override { return {1, 32}; }
    uint32_t GetBitsPerPixel() override { return 32; }
    uint32_t GetBytesPerPixel() override { return 4; }
    bool Fill(uint32_t val, const cGZRect *clip) override
    {
        Emit(0x212, mTag, val, clip ? 1u : 0u);
        return true;
    }
    bool FillCoords(uint32_t, int32_t, int32_t, int32_t, int32_t, const cGZRect *) override { return true; }
    bool FillRect(uint32_t val, const cGZRect *rect, const cGZRect *clip) override
    {
        Emit(0x214, mTag, val, static_cast<Word>(rect->left), static_cast<Word>(rect->top));
        Emit(0x215, static_cast<Word>(rect->right), static_cast<Word>(rect->bottom), clip ? 1u : 0u);
        return true;
    }
    uint32_t GetPixel(uint32_t x, uint32_t y) override
    {
        Emit(0x216, mTag, x, y, mPixelValue);
        return mPixelValue;
    }
    void SetPixel(uint32_t, uint32_t, uint32_t) override {}
    void SetTransparency(uint32_t colour) override { Emit(0x217, mTag, colour); }
    bool GetTransparency() override { return false; }
    bool IsPixelTransparent(uint32_t x, uint32_t y) override
    {
        Emit(0x219, mTag, x, y, mPixelTransparent ? 1u : 0u);
        return mPixelTransparent;
    }
    bool GetTransparentColor(uint32_t *) override { return false; }
    void RemoveTransparency() override {}
    bool DrawLine(int32_t, int32_t, int32_t, int32_t, uint32_t, int32_t) override { return true; }
    bool Blt(cIGZBuffer *source, const cGZRect *srcRect, const cGZRect *dstRect, const cGZRect *clip) override
    {
        const uint32_t srcTag = source ? static_cast<FakeBuffer *>(source)->mTag : 0u;
        Emit(0x21d, (mTag << 16) | srcTag, static_cast<Word>(srcRect->left), static_cast<Word>(srcRect->top),
             static_cast<Word>(srcRect->right));
        Emit(0x21e, static_cast<Word>(srcRect->bottom), static_cast<Word>(dstRect->left),
             static_cast<Word>(dstRect->top), static_cast<Word>(dstRect->right));
        Emit(0x21f, static_cast<Word>(dstRect->bottom), clip ? 1u : 0u);
        return true;
    }
    uint32_t ConvertRGBValueToNative(uint8_t r, uint8_t g, uint8_t b) override
    {
        const uint32_t res = (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b | (mTag << 24);
        Emit(0x220, mTag, r, g, b);
        return res;
    }
    bool ConvertNativeValueToRGB(uint32_t val, uint8_t *r, uint8_t *g, uint8_t *b) override
    {
        *r = mR;
        *g = mG;
        *b = mB;
        Emit(0x221, mTag, val, (static_cast<uint32_t>(mR) << 16) | (static_cast<uint32_t>(mG) << 8) | mB);
        return true;
    }
    uint32_t ConvertRGBAValueToNative(uint8_t, uint8_t, uint8_t, uint8_t) override { return 0; }
    bool ConvertNativeValueToRGBA(uint32_t, uint8_t *, uint8_t *, uint8_t *, uint8_t *) override { return false; }
    void *GetColorSurfaceBits() override { return nullptr; }
    uint32_t GetColorSurfaceStride() override { return 0; }
    uint32_t GetChangeCounter() override { return 0; }
    cIGZUnknown *GetHardwareCache() override { return nullptr; }
    bool SetHardwareCache(cIGZUnknown *) override { return false; }
    bool IsReady() override { return true; }
};

void FakeDrawContext::DrawTextureStretched(cIGZUnknown *texture, const cGZRect *src, const cGZRect *dst)
{
    const uint32_t tag = texture ? static_cast<FakeBuffer *>(texture)->mTag : 0u;
    Emit(0x327, (mTag << 16) | tag, static_cast<Word>(src->left), static_cast<Word>(src->top),
         static_cast<Word>(src->right));
    Emit(0x328, static_cast<Word>(src->bottom), static_cast<Word>(dst->left), static_cast<Word>(dst->top),
         static_cast<Word>(dst->right));
    Emit(0x32a, static_cast<Word>(dst->bottom));
}

void FakeDrawContext::DrawTextureClipped(cIGZUnknown *texture, const cGZRect *clip, const cGZRect *dst, int32_t x,
                                         int32_t y)
{
    const uint32_t tag = texture ? static_cast<FakeBuffer *>(texture)->mTag : 0u;
    Emit(0x32b, (mTag << 16) | tag, static_cast<Word>(clip->left), static_cast<Word>(clip->top),
         static_cast<Word>(clip->right));
    Emit(0x32c, static_cast<Word>(clip->bottom), static_cast<Word>(dst->left), static_cast<Word>(dst->top),
         static_cast<Word>(dst->right));
    Emit(0x32d, static_cast<Word>(dst->bottom), static_cast<Word>(x), static_cast<Word>(y));
}

void FakeDCAsBuffer::SetColorFromShader(cIGZUnknown *src)
{
    const uint32_t tag = src ? static_cast<FakeBuffer *>(src)->mTag : 0u;
    Emit(0x709, mTag, tag);
}

struct FakeUnknown final : public cIGZUnknown {
    uint32_t mTag = 0;
    uint32_t mRefs = 1;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++mRefs;
        Emit(0x601, mTag, mRefs);
        return mRefs;
    }
    uint32_t Release() override
    {
        --mRefs;
        Emit(0x602, mTag, mRefs);
        return mRefs;
    }
};

struct FakeFont {
    void **vptr = nullptr;
    uint32_t mTag = 0;
    uint32_t mRefs = 1;
    int32_t mMinFitWidth = 0; // FitRect fails while maxWidth < mMinFitWidth
    int32_t mOutW = 60;
    int32_t mOutH = 14;
    bool mBeginDrawOk = true;

    static uint32_t __fastcall AddRef(FakeFont *self, void *)
    {
        ++self->mRefs;
        Emit(0x101, self->mTag, self->mRefs);
        return self->mRefs;
    }
    static uint32_t __fastcall Release(FakeFont *self, void *)
    {
        --self->mRefs;
        Emit(0x102, self->mTag, self->mRefs);
        return self->mRefs;
    }
    static bool __fastcall FitRect(FakeFont *self, void *, const void *text, uint32_t length, cGZRect *rect,
                                   int32_t lineW, int32_t maxW, int32_t maxH)
    {
        const bool ok = (maxW >= self->mMinFitWidth);
        Emit(0x12e, self->mTag, length, HashBytes(text, length), ok ? 1u : 0u);
        Emit(0x12f, static_cast<Word>(lineW), static_cast<Word>(maxW), static_cast<Word>(maxH));
        if (ok) {
            rect->left = 2;
            rect->top = 3;
            rect->right = 2 + self->mOutW;
            rect->bottom = 3 + self->mOutH;
        }
        return ok;
    }
    static bool __fastcall DrawBox(FakeFont *self, void *, cIGZBuffer *buffer, const cGZRect *rect, const void *text,
                                   uint32_t length, uint32_t align, uint32_t colour, uint32_t colour2,
                                   const cGZRect *clip, int32_t *pos)
    {
        const uint32_t bufTag = buffer ? static_cast<FakeBuffer *>(buffer)->mTag : 0u;
        Emit(0x135, (self->mTag << 16) | bufTag, length, HashBytes(text, length), align);
        Emit(0x136, static_cast<Word>(rect->left), static_cast<Word>(rect->top), static_cast<Word>(rect->right),
             static_cast<Word>(rect->bottom));
        Emit(0x137, colour, colour2, (clip ? 1u : 0u) | (pos ? 2u : 0u));
        return true;
    }
    static bool __fastcall BeginDraw(FakeFont *self, void *, cIGZBuffer *target)
    {
        const uint32_t bufTag = target ? static_cast<FakeBuffer *>(target)->mTag : 0u;
        Emit(0x138, self->mTag, bufTag, self->mBeginDrawOk ? 1u : 0u);
        return self->mBeginDrawOk;
    }
    static bool __fastcall EndDraw(FakeFont *self, void *, cIGZBuffer *target)
    {
        const uint32_t bufTag = target ? static_cast<FakeBuffer *>(target)->mTag : 0u;
        Emit(0x139, self->mTag, bufTag);
        return true;
    }

    static void **Table()
    {
        static void *slots[66]{};
        static bool init = false;
        if (!init) {
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[46] = reinterpret_cast<void *>(&FitRect);
            slots[53] = reinterpret_cast<void *>(&DrawBox);
            slots[56] = reinterpret_cast<void *>(&BeginDraw);
            slots[57] = reinterpret_cast<void *>(&EndDraw);
            init = true;
        }
        return slots;
    }

    FakeFont() : vptr(Table()) {}
};

struct FakeGraphicSystem {
    void **vptr = nullptr;
    FakeBuffer *mCreatedBuffer = nullptr;
    uint32_t mNativeMask = 0xa0000000u;

    static uint32_t __fastcall CreateBuffer(FakeGraphicSystem *self, void *, void **out)
    {
        Emit(0x803, self->mCreatedBuffer ? self->mCreatedBuffer->mTag : 0u);
        *out = self->mCreatedBuffer;
        if (self->mCreatedBuffer) {
            self->mCreatedBuffer->AddRef();
            return 1u;
        }
        return 0u;
    }
    static uint32_t __fastcall ConvertRGBToNative(FakeGraphicSystem *self, void *, uint8_t r, uint8_t g, uint8_t b)
    {
        const uint32_t res = self->mNativeMask | (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b;
        Emit(0x822, r, g, b, res);
        return res;
    }

    static void **Table()
    {
        static void *slots[40]{};
        static bool init = false;
        if (!init) {
            slots[3] = reinterpret_cast<void *>(&CreateBuffer);
            slots[34] = reinterpret_cast<void *>(&ConvertRGBToNative);
            init = true;
        }
        return slots;
    }

    FakeGraphicSystem() : vptr(Table()) {}
};

struct FakeCtrlMgr {
    void **vptr = nullptr;
    FakeFont *mFontA = nullptr;
    FakeFont *mFontB = nullptr;

    static void *__fastcall GetFont(FakeCtrlMgr *self, void *, uint32_t fontId)
    {
        FakeFont *f = (fontId == 0u) ? nullptr : ((fontId & 1u) ? self->mFontB : self->mFontA);
        Emit(0x405, fontId, f ? f->mTag : 0u);
        return f;
    }

    static void **Table()
    {
        static void *slots[16]{};
        static bool init = false;
        if (!init) {
            slots[5] = reinterpret_cast<void *>(&GetFont);
            init = true;
        }
        return slots;
    }

    FakeCtrlMgr() : vptr(Table()) {}
};

struct FakeMainWin {
    void **vptr = nullptr;
    cGZRect mArea{10, 20, 810, 620};

    static void __fastcall GetArea(FakeMainWin *self, void *, int32_t *out)
    {
        out[0] = self->mArea.left;
        out[1] = self->mArea.top;
        out[2] = self->mArea.right;
        out[3] = self->mArea.bottom;
        Emit(0x437, static_cast<Word>(out[0]), static_cast<Word>(out[1]), static_cast<Word>(out[2]),
             static_cast<Word>(out[3]));
    }

    static void **Table()
    {
        static void *slots[60]{};
        static bool init = false;
        if (!init) {
            slots[55] = reinterpret_cast<void *>(&GetArea);
            init = true;
        }
        return slots;
    }

    FakeMainWin() : vptr(Table()) {}
};

struct FakeWinMgr : public ifaces::cIGZWinMgrStub<FakeWinMgr> {
    FakeMainWin *mMain = nullptr;

    [[noreturn]] void Unasked(const char *iface, const char *slot) const
    {
        std::fprintf(stderr, "FakeWinMgr: unexpected call %s::%s\n", iface, slot);
        std::abort();
    }

    void *GetMainWindow() override
    {
        Emit(0x403, mMain ? 1u : 0u);
        return mMain;
    }
    bool RegisterWindow(void *win) override
    {
        Emit(0x412, win ? 1u : 0u);
        return true;
    }
    bool UnregisterWindow(void *win) override
    {
        Emit(0x413, win ? 1u : 0u);
        return true;
    }
    void AddTimerWindow(void *win) override { Emit(0x41b, win ? 1u : 0u); }
    void RemoveTimerWindow(void *win) override { Emit(0x41c, win ? 1u : 0u); }
};

// Stand-ins for cGZWin base methods called by cTSWinCalloutBox.
bool __fastcall FakeBaseActivate(cGZWin *self, void *)
{
    self->mFlags |= cGZWin::kFlagActivated;
    Emit(0x504, self->mFlags);
    return true;
}
bool __fastcall FakeBaseTeardown(cGZWin *self, void *)
{
    self->mFlags &= ~cGZWin::kFlagActivated;
    Emit(0x505, self->mFlags);
    return true;
}
void __fastcall FakeSetVisible(cGZWin *self, void *, uint32_t visible)
{
    if (static_cast<uint8_t>(visible) != 0) {
        self->mFlags |= cGZWin::kFlagVisible;
    } else {
        self->mFlags &= ~cGZWin::kFlagVisible;
    }
    Emit(0x554, visible, self->mFlags);
}
void __fastcall FakeInvalidate(cGZWin *self, void *)
{
    self->mNeedsRedraw = true;
    Emit(0x569, self->mID);
}
void __fastcall FakeSetAreaRect(cGZWin *self, void *, const int32_t *r)
{
    for (int i = 0; i < 4; ++i) {
        self->mArea[i] = r[i];
    }
    Emit(0x53f, static_cast<Word>(r[0]), static_cast<Word>(r[1]), static_cast<Word>(r[2]), static_cast<Word>(r[3]));
}

void DumpRect(Log &out, const cGZRect &r)
{
    out.push_back(static_cast<Word>(r.left));
    out.push_back(static_cast<Word>(r.top));
    out.push_back(static_cast<Word>(r.right));
    out.push_back(static_cast<Word>(r.bottom));
}

void DumpCalloutState(Log &out, const cTSWinCalloutBox *c, bool includeDerivedFields)
{
    out.push_back(vtpair::ToGame(ReadWord(c, 0)));
    out.push_back(vtpair::ToGame(ReadWord(c, 4)));
    out.push_back(c->mRefCount);
    out.push_back(c->mID);
    out.push_back(c->mFlags);
    out.push_back(c->mNeedsRedraw ? 1u : 0u);
    DumpRect(out, c->mBoundsRect);
    out.push_back(static_cast<Word>(c->mAnchorPoint.x));
    out.push_back(static_cast<Word>(c->mAnchorPoint.y));
    out.push_back(c->mTitle.Strlen());
    out.push_back(HashBytes(c->mTitle.ToChar(), c->mTitle.Strlen()));
    out.push_back(c->mText.Strlen());
    out.push_back(HashBytes(c->mText.ToChar(), c->mText.Strlen()));
    DumpRect(out, c->mAnchorOffsetRect);
    out.push_back(static_cast<Word>(c->mMaxTextWidth));
    out.push_back(c->mTextFontId);
    out.push_back(c->mBackgroundImage ? static_cast<FakeBuffer *>(c->mBackgroundImage.Get())->mTag : 0u);
    out.push_back(c->mIconImage ? static_cast<FakeBuffer *>(c->mIconImage.Get())->mTag : 0u);
    out.push_back(c->mTitleFont ? reinterpret_cast<FakeFont *>(c->mTitleFont.Get())->mTag : 0u);
    out.push_back(c->mTextFont ? reinterpret_cast<FakeFont *>(c->mTextFont.Get())->mTag : 0u);
    out.push_back(c->mProgressBarImage ? static_cast<FakeBuffer *>(c->mProgressBarImage.Get())->mTag : 0u);
    out.push_back(c->mUnidentified180 ? static_cast<FakeUnknown *>(c->mUnidentified180.Get())->mTag : 0u);
    out.push_back(c->mOffscreenBuffer ? static_cast<FakeBuffer *>(c->mOffscreenBuffer.Get())->mTag : 0u);
    out.push_back(c->mTailSide);
    DumpRect(out, c->mTailRect);
    out.push_back(c->mProgressBarRepeat);
    out.push_back(std::bit_cast<Word>(c->mProgressFill));
    out.push_back(static_cast<Word>(c->mBorderX));
    out.push_back(static_cast<Word>(c->mBorderY));
    out.push_back(c->mDirtyFlags);
    if (includeDerivedFields) {
        out.push_back(static_cast<Word>(c->mContentWidth));
        out.push_back(static_cast<Word>(c->mContentHeight));
        out.push_back(static_cast<Word>(c->mBubbleWidth));
        out.push_back(static_cast<Word>(c->mBubbleHeight));
        DumpRect(out, c->mAreaRect);
        DumpRect(out, c->mProgressBarRect);
        DumpRect(out, c->mTitleRect);
        DumpRect(out, c->mTextRect);
        out.push_back(static_cast<Word>(c->mHeaderHeight));
        DumpRect(out, c->mBubbleRect);
    }
}

void DumpMultiState(Log &out, const cTSWinMultiIconCalloutBox *m, bool includeDerivedFields)
{
    DumpCalloutState(out, m, includeDerivedFields);
    out.push_back(vtpair::ToGame(ReadWord(m, 0x214)));
    out.push_back(static_cast<Word>(m->mIconImages.size()));
    for (const CountedRefElement &e : m->mIconImages) {
        out.push_back(e.mObject ? static_cast<FakeBuffer *>(e.mObject)->mTag : 0u);
    }
    out.push_back(m->mLayoutMode);
    out.push_back(static_cast<Word>(m->mIconSpacing));
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// 1. Construction, factories, destruction, deleting destructors, and QueryInterface across all faces.
// Covers: 0xb6b1c0, 0xb6b5d0, 0xb6b3b0, 0xb6b560, 0xb6ba40,
//         0xb6d250, 0xb6d340, 0xb6d2c0, 0xb6d300, 0xb6d6d0.
DIFF_TEST(CalloutBox_LifecycleAndQI, 0xb6b1c0)
{
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn baseTear(0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown);

    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0xb6b1c0);
    auto origCreate = ctx.Original<void *(__cdecl *)()>(0xb6b5d0);
    auto origMultiCtor = ctx.Original<void *(__thiscall *)(void *)>(0xb6d250);
    auto origMultiCreate = ctx.Original<void *(__cdecl *)()>(0xb6d340);

    const uint32_t iids[] = {
        0x00000001u, // cIGZUnknown
        cIGZMessageTarget::kIid,
        cIGZWin::kIid,
        cITSWinCalloutBox::kIid,
        cTSWinCalloutBox::kClassId,
        cITSWinMultiIconCalloutBox::kIid,
        cTSWinMultiIconCalloutBox::kClassId,
        0x12345678u,
    };

    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        // A. Placement ctor + all 7 counted refs + SSO & heap strings + non-deleting & deleting dtor (cTSWinCalloutBox).
        for (int activated = 0; activated < 2; ++activated) {
            void *mem = TestGameNew(cTSWinCalloutBox::kSize);
            void *obj = (side == 0) ? origCtor(mem) : ::new (mem) cTSWinCalloutBox();
            auto *box = static_cast<cTSWinCalloutBox *>(obj);
            void *winFace = static_cast<uint8_t *>(obj) + 4;

            // Verify initial vtables & initialised state (skipping uninitialised fields per DEVIATION(init)).
            DumpCalloutState(logs[side], box, false);

            // Populate all 7 counted refs + heap strings (>15 chars) to exercise every destructor Release & string free.
            FakeBuffer bg, icon, prog, off;
            bg.mTag = 10;
            icon.mTag = 11;
            prog.mTag = 12;
            off.mTag = 13;
            FakeFont fTitle, fText;
            fTitle.mTag = 20;
            fText.mTag = 21;
            FakeUnknown unk180;
            unk180.mTag = 30;

            box->mBackgroundImage.Assign(&bg);
            box->mIconImage.Assign(&icon);
            box->mTitleFont.Assign(reinterpret_cast<cIGZFont *>(&fTitle));
            box->mTextFont.Assign(reinterpret_cast<cIGZFont *>(&fText));
            box->mProgressBarImage.Assign(&prog);
            box->mUnidentified180.Assign(&unk180);
            box->mOffscreenBuffer.Assign(&off);
            cRZString longTitle("LongCalloutTitleExceedingSSO12345");
            cRZString longText("LongCalloutBodyTextExceedingSSO1234567890");
            box->mTitle.Copy(longTitle);
            box->mText.Copy(longText);
            if (activated != 0) {
                box->mFlags |= cGZWin::kFlagActivated;
            }

            // QueryInterface on both +0 and +4 faces for every IID.
            for (int faceIdx = 0; faceIdx < 2; ++faceIdx) {
                void *face = (faceIdx == 0) ? obj : winFace;
                for (uint32_t iid : iids) {
                    void *out = reinterpret_cast<void *>(0xdeadbeefu);
                    const bool ok = CallSlot<bool>(face, 0, iid, &out);
                    const intptr_t dist = ok ? (reinterpret_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(obj)) : -1;
                    logs[side].push_back(ok ? 1u : 0u);
                    logs[side].push_back(static_cast<Word>(dist));
                }
            }
            logs[side].push_back(box->mRefCount);

            // Destroy via +4 slot 170 with flags=0 (non-deleting) on activated==0 and flags=1 (deleting) on activated==1.
            CallSlot<void *>(winFace, 170, static_cast<uint32_t>(activated));
            if (activated == 0) {
                TestGameDelete(mem, cTSWinCalloutBox::kSize);
            }
            logs[side].push_back(bg.mRefs);
            logs[side].push_back(icon.mRefs);
            logs[side].push_back(prog.mRefs);
            logs[side].push_back(off.mRefs);
            logs[side].push_back(fTitle.mRefs);
            logs[side].push_back(fText.mRefs);
            logs[side].push_back(unk180.mRefs);
        }

        // B. Factory Create() for cTSWinCalloutBox (0xb6b5d0) + AddRef/Release through +0 and +4 faces.
        {
            void *created = (side == 0) ? origCreate() : cTSWinCalloutBox::Create();
            logs[side].push_back(created != nullptr ? 1u : 0u);
            auto *box = static_cast<cTSWinCalloutBox *>(created);
            DumpCalloutState(logs[side], box, false);
            void *winFace = static_cast<uint8_t *>(created) + 4;
            logs[side].push_back(CallSlot<uint32_t>(created, 1));
            logs[side].push_back(CallSlot<uint32_t>(winFace, 1));
            logs[side].push_back(CallSlot<uint32_t>(created, 1));
            logs[side].push_back(CallSlot<uint32_t>(created, 2));
            logs[side].push_back(CallSlot<uint32_t>(winFace, 2));
            logs[side].push_back(CallSlot<uint32_t>(created, 2)); // count hits 0 -> deletes via slot 170!
        }

        // C. Placement ctor + populated vector + QI on all 3 faces + dtor/deleting dtor for cTSWinMultiIconCalloutBox.
        for (int flags = 0; flags < 2; ++flags) {
            void *mem = TestGameNew(cTSWinMultiIconCalloutBox::kSize);
            void *obj = (side == 0) ? origMultiCtor(mem) : ::new (mem) cTSWinMultiIconCalloutBox();
            auto *multi = static_cast<cTSWinMultiIconCalloutBox *>(obj);
            void *winFace = static_cast<uint8_t *>(obj) + 4;
            void *extFace = static_cast<uint8_t *>(obj) + 0x214;

            DumpMultiState(logs[side], multi, false);

            // Populate vector via SetIconImage so vector grows through _Emplace_reallocate (5 pushes -> multiple growths).
            FakeGraphicSystem gfx;
            globals.SetWord(0x10f51a4, std::bit_cast<uint32_t>(&gfx));
            FakeBuffer icons[5];
            for (int k = 0; k < 5; ++k) {
                icons[k].mTag = static_cast<uint32_t>(40 + k);
            }
            CallSlot<void>(extFace, 25, 1u); // SetLayoutMode(kLayoutVertical)
            for (int k = 0; k < 5; ++k) {
                CallSlot<void>(obj, 12, static_cast<cIGZBuffer *>(&icons[k]));
            }
            DumpMultiState(logs[side], multi, false);

            // QueryInterface through all 3 faces (+0, +4, +0x214) for every IID.
            void *faces[3] = {obj, winFace, extFace};
            for (int f = 0; f < 3; ++f) {
                for (uint32_t iid : iids) {
                    void *out = reinterpret_cast<void *>(0xdeadbeefu);
                    const bool ok = CallSlot<bool>(faces[f], 0, iid, &out);
                    const intptr_t dist =
                        ok ? (reinterpret_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(obj)) : -1;
                    logs[side].push_back(ok ? 1u : 0u);
                    logs[side].push_back(static_cast<Word>(dist));
                }
            }
            logs[side].push_back(multi->mRefCount);

            // Destroy populated multi-icon callout via +4 slot 170 (flags=0 and flags=1).
            CallSlot<void *>(winFace, 170, static_cast<uint32_t>(flags));
            if (flags == 0) {
                TestGameDelete(mem, cTSWinMultiIconCalloutBox::kSize);
            }
            for (int k = 0; k < 5; ++k) {
                logs[side].push_back(icons[k].mRefs);
            }
        }

        // D. Factory Create() for cTSWinMultiIconCalloutBox (0xb6d340): returns +0x214 face!
        // Also verify zero leaked blocks across vector growth, clear, re-growth, and deleting dtor.
        {
            gLog.reserve(gLog.size() + 4096);
            logs[side].reserve(logs[side].size() + 256);
            FakeGraphicSystem gfx;
            globals.SetWord(0x10f51a4, std::bit_cast<uint32_t>(&gfx));
            FakeBuffer icons[5];
            for (int k = 0; k < 5; ++k) {
                icons[k].mTag = static_cast<uint32_t>(50 + k);
            }
            difftest::AllocationCounter heap;
            void *extFace = (side == 0) ? origMultiCreate() : cTSWinMultiIconCalloutBox::Create();
            logs[side].push_back(extFace != nullptr ? 1u : 0u);
            auto *multi = reinterpret_cast<cTSWinMultiIconCalloutBox *>(static_cast<uint8_t *>(extFace) - 0x214);
            DumpMultiState(logs[side], multi, false);
            CallSlot<void>(extFace, 25, 1u);
            for (int k = 0; k < 5; ++k) {
                CallSlot<void>(extFace, 12, static_cast<cIGZBuffer *>(&icons[k]));
            }
            CallSlot<void>(extFace, 12, static_cast<cIGZBuffer *>(nullptr)); // clear
            for (int k = 0; k < 3; ++k) {
                CallSlot<void>(extFace, 12, static_cast<cIGZBuffer *>(&icons[k]));
            }
            // AsIGZWin through the returned +0x214 face must adjust to +4.
            void *asWin = CallSlot<void *>(extFace, 3);
            logs[side].push_back(
                static_cast<Word>(static_cast<uint8_t *>(asWin) - reinterpret_cast<uint8_t *>(multi)));
            CallSlot<void *>(asWin, 170, 1u);
            logs[side].push_back(static_cast<Word>(heap.Blocks()));
        }

        logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
    }

    ++ctx.cases;
    SameLogs(ctx, logs[0], logs[1], "CalloutBox_LifecycleAndQI", 0, 0);
}

// ---------------------------------------------------------------------------------------------------------
// 2. All setters, getters, folded slots, MarkDirty, DoMessage, Activate, Teardown, SetVisible, and MultiIcon slots.
// Covers: 0xb6cda0, 0xb6d0c0, 0xb6b930, 0xb6d020, 0xb6b920, 0xb6d100, 0xb6d060, 0xb6cea0,
//         0xb6b8f0, 0xb6b8d0, 0xb6cf10, 0xb6cfe0, 0xb6b910, 0xb6cd50, 0xb6b8c0, 0xb6ce40,
//         0x7c5b30, 0xb6ce90, 0xb6b590, 0xb6b940, 0xb6d190, 0xb6d150,
//         0xb6d770, 0xb6d650, 0xb6d620, 0xb6d880.
DIFF_TEST(CalloutBox_SlotsAndState, 0xb6cda0)
{
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn baseAct(0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &FakeBaseActivate);
    shape::StandIn baseTear(0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown);
    shape::StandIn baseVis(0x9330b0, shape::OurVirtualBody<cGZWin>(&cGZWin::SetVisible), &FakeSetVisible);
    shape::StandIn baseInv(0x93186a, shape::OurVirtualBody<cGZWin>(&cGZWin::Invalidate), &FakeInvalidate);
    shape::StandIn baseArea(0x62ab36, shape::OurVirtualBody<cGZWin>(&cGZWin::SetAreaRect), &FakeSetAreaRect);

    auto origCreate = ctx.Original<void *(__cdecl *)()>(0xb6b5d0);
    auto origMultiCreate = ctx.Original<void *(__cdecl *)()>(0xb6d340);
    auto origMarkDirty = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xb6ce90);

    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        FakeGraphicSystem gfx;
        FakeBuffer offBuf;
        offBuf.mTag = 99;
        gfx.mCreatedBuffer = &offBuf;
        FakeFont fontA, fontB;
        fontA.mTag = 1;
        fontB.mTag = 2;
        FakeCtrlMgr ctrlMgr;
        ctrlMgr.mFontA = &fontA;
        ctrlMgr.mFontB = &fontB;
        FakeMainWin mainWin;
        FakeWinMgr winMgr;
        winMgr.mMain = &mainWin;
        globals.SetWord(0x10f51a4, std::bit_cast<uint32_t>(&gfx));
        globals.SetWord(0x10f51b0, std::bit_cast<uint32_t>(&ctrlMgr));

        // ---- cTSWinCalloutBox slots ----
        void *obj = (side == 0) ? origCreate() : cTSWinCalloutBox::Create();
        auto *box = static_cast<cTSWinCalloutBox *>(obj);
        void *winFace = static_cast<uint8_t *>(obj) + 4;
        box->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&winMgr);

        // Slot 3 AsIGZWin
        void *asW = CallSlot<void *>(obj, 3);
        logs[side].push_back(static_cast<Word>(static_cast<uint8_t *>(asW) - static_cast<uint8_t *>(obj)));

        // Slot 4/5 SetBackgroundImage / GetBackgroundImage: negative, zero, positive borders; same vs diff vs null img.
        FakeBuffer bg1, bg2;
        bg1.mTag = 10;
        bg1.SetSize(80, 80);
        bg2.mTag = 11;
        bg2.SetSize(50, 50);
        CallSlot<void>(obj, 4, static_cast<cIGZBuffer *>(&bg1), -5, -1);
        logs[side].push_back(CallSlot<cIGZBuffer *>(obj, 5) == &bg1 ? 1u : 0u);
        logs[side].push_back(static_cast<Word>(box->mBorderX));
        logs[side].push_back(static_cast<Word>(box->mBorderY));
        logs[side].push_back(box->mDirtyFlags);
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 4, static_cast<cIGZBuffer *>(&bg1), 0, 12); // same img: no dirty, updates borders
        logs[side].push_back(static_cast<Word>(box->mBorderX));
        logs[side].push_back(static_cast<Word>(box->mBorderY));
        logs[side].push_back(box->mDirtyFlags);
        CallSlot<void>(obj, 4, static_cast<cIGZBuffer *>(&bg2), 10, -2);
        CallSlot<void>(obj, 4, static_cast<cIGZBuffer *>(nullptr), -1, 4);
        logs[side].push_back(CallSlot<cIGZBuffer *>(obj, 5) == nullptr ? 1u : 0u);

        // Slot 6/7 SetTitle / GetTitle & Slot 8/9 SetText / GetText (equal, case-diff, changed).
        cRZString sA("Hello"), sALower("hello"), sB("WorldCalloutText");
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 6, static_cast<const cIGZString *>(&sA));
        logs[side].push_back(box->mDirtyFlags);
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 6, static_cast<const cIGZString *>(&sA)); // equal -> no dirty
        logs[side].push_back(box->mDirtyFlags);
        CallSlot<void>(obj, 6, static_cast<const cIGZString *>(&sALower)); // case-sensitive diff -> dirty
        logs[side].push_back(box->mDirtyFlags);
        logs[side].push_back(CallSlot<cIGZString *>(obj, 7)->Strlen());

        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 8, static_cast<const cIGZString *>(&sB));
        logs[side].push_back(box->mDirtyFlags);
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 8, static_cast<const cIGZString *>(&sB));
        logs[side].push_back(box->mDirtyFlags);
        logs[side].push_back(CallSlot<cIGZString *>(obj, 9)->Strlen());

        // Slot 10/11/24 SetTitleFontId / SetTextFontId / GetTextFontId (null, fontA, same fontA, fontB).
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 10, 0u);
        logs[side].push_back(box->mDirtyFlags);
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 10, 2u);
        logs[side].push_back(box->mDirtyFlags);
        CallSlot<void>(obj, 10, 2u);
        CallSlot<void>(obj, 10, 3u);
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 11, 0u);
        logs[side].push_back(box->mDirtyFlags);
        CallSlot<void>(obj, 11, 4u);
        CallSlot<void>(obj, 11, 4u);
        CallSlot<void>(obj, 11, 5u);
        logs[side].push_back(CallSlot<uint32_t>(obj, 24));

        // Slot 12/13/14/15 SetIconImage / GetIconImage / GetIconWidth / GetIconHeight.
        FakeBuffer ic1, ic2;
        ic1.mTag = 20;
        ic1.SetSize(24, 32);
        ic2.mTag = 21;
        ic2.SetSize(16, 18);
        logs[side].push_back(CallSlot<uint32_t>(obj, 14));
        logs[side].push_back(CallSlot<uint32_t>(obj, 15));
        CallSlot<void>(obj, 12, static_cast<cIGZBuffer *>(&ic1));
        logs[side].push_back(CallSlot<cIGZBuffer *>(obj, 13) == &ic1 ? 1u : 0u);
        logs[side].push_back(CallSlot<uint32_t>(obj, 14));
        logs[side].push_back(CallSlot<uint32_t>(obj, 15));
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 12, static_cast<cIGZBuffer *>(&ic1)); // same -> no dirty
        logs[side].push_back(box->mDirtyFlags);
        CallSlot<void>(obj, 12, static_cast<cIGZBuffer *>(&ic2));
        CallSlot<void>(obj, 12, static_cast<cIGZBuffer *>(nullptr));

        // Slot 16 SetProgressBar: clamp <0, 0, mid, 1, >1; repeatCount same/changed; img null/non-null/same/swap.
        FakeBuffer pb1, pb2;
        pb1.mTag = 30;
        pb1.SetSize(12, 16);
        pb2.mTag = 31;
        pb2.SetSize(8, 10);
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 16, static_cast<cIGZBuffer *>(&pb1), 3u, -0.5f);
        logs[side].push_back(box->mDirtyFlags);
        logs[side].push_back(std::bit_cast<Word>(box->mProgressFill));
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 16, static_cast<cIGZBuffer *>(&pb1), 3u, 0.5f); // fill only -> not dirty
        logs[side].push_back(box->mDirtyFlags);
        logs[side].push_back(std::bit_cast<Word>(box->mProgressFill));
        CallSlot<void>(obj, 16, static_cast<cIGZBuffer *>(&pb1), 5u, 1.5f); // repeat changed -> dirty, clamped to 1
        logs[side].push_back(box->mDirtyFlags);
        logs[side].push_back(std::bit_cast<Word>(box->mProgressFill));
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 16, static_cast<cIGZBuffer *>(&pb1), 5u, 1.0f); // identical clamped -> no change
        logs[side].push_back(box->mDirtyFlags);
        CallSlot<void>(obj, 16, static_cast<cIGZBuffer *>(&pb2), 5u, 0.25f);
        CallSlot<void>(obj, 16, static_cast<cIGZBuffer *>(nullptr), 5u, 0.0f);

        // Slot 17/18 SetAnchorPoint / GetAnchorPoint.
        cGZPoint p1{100, 200}, p2{101, 200}, p3{101, 205};
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 17, &p1);
        logs[side].push_back(box->mDirtyFlags);
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 17, &p1); // same -> no dirty
        logs[side].push_back(box->mDirtyFlags);
        CallSlot<void>(obj, 17, &p2); // x changed
        logs[side].push_back(box->mDirtyFlags);
        box->mDirtyFlags = 0;
        CallSlot<void>(obj, 17, &p3); // y changed
        logs[side].push_back(box->mDirtyFlags);
        const cGZPoint *gp = CallSlot<cGZPoint *>(obj, 18);
        logs[side].push_back(static_cast<Word>(gp->x));
        logs[side].push_back(static_cast<Word>(gp->y));

        // Slot 19/20 SetAnchorOffsetRect / GetAnchorOffsetRect (each coordinate differing individually).
        cGZRect ao0{-28, -28, 28, 28}, ao1{-20, -28, 28, 28}, ao2{-20, -10, 28, 28}, ao3{-20, -10, 30, 28},
            ao4{-20, -10, 30, 40};
        for (const cGZRect *r : {&ao0, &ao1, &ao2, &ao3, &ao4, &ao4}) {
            box->mDirtyFlags = 0;
            CallSlot<void>(obj, 19, r);
            logs[side].push_back(box->mDirtyFlags);
        }
        DumpRect(logs[side], *CallSlot<cGZRect *>(obj, 20));

        // Slot 21/22 SetBoundsRect / GetBoundsRect (each coordinate differing individually).
        cGZRect b0{0, 0, 0, 0}, b1{5, 0, 0, 0}, b2{5, 6, 0, 0}, b3{5, 6, 400, 0}, b4{5, 6, 400, 300};
        for (const cGZRect *r : {&b0, &b1, &b2, &b3, &b4, &b4}) {
            box->mDirtyFlags = 0;
            CallSlot<void>(obj, 21, r);
            logs[side].push_back(box->mDirtyFlags);
        }
        DumpRect(logs[side], *CallSlot<cGZRect *>(obj, 22));

        // Slot 23 SetMaxTextWidth (folded 0x7c5b30).
        CallSlot<void>(obj, 23, 320);
        logs[side].push_back(static_cast<Word>(box->mMaxTextWidth));

        // MarkDirty (0xb6ce90) directly.
        box->mDirtyFlags = 0;
        if (side == 0) {
            origMarkDirty(obj, 1u);
            origMarkDirty(obj, 4u);
        } else {
            box->MarkDirty(1u);
            box->MarkDirty(4u);
        }
        logs[side].push_back(box->mDirtyFlags);

        // DoMessage (0xb6b590): wrong id, right id clean, right id dirty.
        cGZMessage msg{};
        msg.mId = 0x1bu;
        logs[side].push_back(CallSlot<bool>(winFace, 3, &msg) ? 1u : 0u);
        msg.mId = 0x1cu;
        box->mDirtyFlags = 0;
        logs[side].push_back(CallSlot<bool>(winFace, 3, &msg) ? 1u : 0u);
        box->mDirtyFlags = 7u;
        logs[side].push_back(CallSlot<bool>(winFace, 3, &msg) ? 1u : 0u);
        logs[side].push_back(box->mDirtyFlags);

        // SetVisible (0xb6d150): 0 (hide), 0x100 (low byte 0!), nonzero clean, nonzero already visible, nonzero hidden+dirty.
        box->mFlags &= ~cGZWin::kFlagVisible;
        box->mDirtyFlags = 7u;
        CallSlot<void>(winFace, 84, 0u);
        logs[side].push_back(box->mDirtyFlags);
        CallSlot<void>(winFace, 84, 0x100u); // low byte 0 -> must NOT rebuild
        logs[side].push_back(box->mDirtyFlags);
        box->mFlags |= cGZWin::kFlagVisible;
        CallSlot<void>(winFace, 84, 1u); // already visible -> must NOT rebuild
        logs[side].push_back(box->mDirtyFlags);
        box->mFlags &= ~cGZWin::kFlagVisible;
        box->mDirtyFlags = 0;
        CallSlot<void>(winFace, 84, 1u); // not dirty -> must NOT rebuild
        box->mFlags &= ~cGZWin::kFlagVisible;
        box->mDirtyFlags = 7u;
        CallSlot<void>(winFace, 84, 0x101u); // hidden & dirty & low byte nonzero -> rebuilds!
        logs[side].push_back(box->mDirtyFlags);

        // Activate (0xb6b940): empty bounds + null fonts + dirty -> fills fonts & bounds & rebuilds; second call no-op.
        box->mTitleFont.Assign(nullptr);
        box->mTextFont.Assign(nullptr);
        box->mBoundsRect = {10, 10, 10, 200}; // right == left triggers mainWin->GetArea
        box->mDirtyFlags = 0;
        logs[side].push_back(CallSlot<bool>(winFace, 4) ? 1u : 0u);
        DumpCalloutState(logs[side], box, true);
        logs[side].push_back(CallSlot<bool>(winFace, 4) ? 1u : 0u); // already activated -> early true

        // Activate when fonts & bounds already set & dirty==0.
        box->mFlags &= ~cGZWin::kFlagActivated;
        box->mBoundsRect = {1, 2, 300, 200};
        box->mDirtyFlags = 0;
        logs[side].push_back(CallSlot<bool>(winFace, 4) ? 1u : 0u);

        // Teardown (0xb6d190): activated (releases 6 refs, NOT mProgressBarImage) vs not activated.
        FakeUnknown unk;
        unk.mTag = 55;
        box->mBackgroundImage.Assign(&bg1);
        box->mIconImage.Assign(&ic1);
        box->mProgressBarImage.Assign(&pb1);
        box->mUnidentified180.Assign(&unk);
        logs[side].push_back(CallSlot<bool>(winFace, 5) ? 1u : 0u);
        logs[side].push_back(box->mProgressBarImage.Get() == &pb1 ? 1u : 0u); // ORIGINAL-BUG: still held
        logs[side].push_back(CallSlot<bool>(winFace, 5) ? 1u : 0u);          // already torn down -> early true

        CallSlot<void *>(winFace, 170, 1u);

        // ---- cTSWinMultiIconCalloutBox slots (including all +0x214 forwarded slots & modes 0/1/2/3) ----
        void *extFace = (side == 0) ? origMultiCreate() : cTSWinMultiIconCalloutBox::Create();
        auto *multi = reinterpret_cast<cTSWinMultiIconCalloutBox *>(static_cast<uint8_t *>(extFace) - 0x214);
        void *mObj = multi;
        void *mWin = static_cast<uint8_t *>(mObj) + 4;

        // Exercise every forwarded slot 3..26 on +0x214 face!
        CallSlot<void>(extFace, 4, static_cast<cIGZBuffer *>(&bg1), 6, 4);
        logs[side].push_back(CallSlot<cIGZBuffer *>(extFace, 5) == &bg1 ? 1u : 0u);
        CallSlot<void>(extFace, 6, static_cast<const cIGZString *>(&sA));
        logs[side].push_back(CallSlot<cIGZString *>(extFace, 7)->Strlen());
        CallSlot<void>(extFace, 8, static_cast<const cIGZString *>(&sB));
        logs[side].push_back(CallSlot<cIGZString *>(extFace, 9)->Strlen());
        CallSlot<void>(extFace, 10, 2u);
        CallSlot<void>(extFace, 11, 5u);
        logs[side].push_back(CallSlot<uint32_t>(extFace, 24));
        CallSlot<void>(extFace, 16, static_cast<cIGZBuffer *>(&pb1), 2u, 0.75f);
        CallSlot<void>(extFace, 17, &p1);
        logs[side].push_back(static_cast<Word>(CallSlot<cGZPoint *>(extFace, 18)->x));
        CallSlot<void>(extFace, 19, &ao1);
        logs[side].push_back(static_cast<Word>(CallSlot<cGZRect *>(extFace, 20)->left));
        CallSlot<void>(extFace, 21, &b4);
        logs[side].push_back(static_cast<Word>(CallSlot<cGZRect *>(extFace, 22)->right));
        CallSlot<void>(extFace, 23, 280);
        logs[side].push_back(static_cast<Word>(multi->mMaxTextWidth));

        // Mode 0 (single): SetIconImage delegates to base & clears vector.
        CallSlot<void>(extFace, 25, 0u);
        CallSlot<void>(extFace, 26, 7);
        CallSlot<void>(extFace, 12, static_cast<cIGZBuffer *>(&ic1));
        logs[side].push_back(CallSlot<cIGZBuffer *>(extFace, 13) == &ic1 ? 1u : 0u);
        logs[side].push_back(CallSlot<uint32_t>(extFace, 14)); // empty vector -> base GetIconWidth
        logs[side].push_back(CallSlot<uint32_t>(extFace, 15)); // empty vector -> base GetIconHeight

        // Mode 1 (vertical) & Mode 2 (horizontal): pushes icons, GetIconWidth/Height reads vector[0].
        CallSlot<void>(extFace, 25, 1u);
        CallSlot<void>(extFace, 12, static_cast<cIGZBuffer *>(&ic2));
        CallSlot<void>(extFace, 25, 2u);
        CallSlot<void>(mObj, 12, static_cast<cIGZBuffer *>(&ic1));
        logs[side].push_back(CallSlot<uint32_t>(extFace, 14)); // ic2 width
        logs[side].push_back(CallSlot<uint32_t>(extFace, 15)); // ic2 height

        // Mode 3 (unknown): SetIconImage with non-null img does nothing.
        CallSlot<void>(extFace, 25, 3u);
        CallSlot<void>(extFace, 12, static_cast<cIGZBuffer *>(&ic1));
        logs[side].push_back(static_cast<Word>(multi->mIconImages.size()));

        // Null img clears vector even when mode == 3!
        CallSlot<void>(extFace, 12, static_cast<cIGZBuffer *>(nullptr));
        logs[side].push_back(static_cast<Word>(multi->mIconImages.size()));
        logs[side].push_back(CallSlot<uint32_t>(extFace, 14));
        logs[side].push_back(CallSlot<uint32_t>(extFace, 15));

        // AddRef/Release + Activate (0xb6d6c0) & Teardown (0xb6d910) on cTSWinMultiIconCalloutBox.
        multi->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&winMgr);
        logs[side].push_back(CallSlot<bool>(mWin, 4) ? 1u : 0u);
        logs[side].push_back(CallSlot<bool>(mWin, 5) ? 1u : 0u);
        logs[side].push_back(CallSlot<uint32_t>(extFace, 1));
        logs[side].push_back(CallSlot<uint32_t>(extFace, 1));
        logs[side].push_back(CallSlot<uint32_t>(extFace, 2));

        CallSlot<void *>(mWin, 170, 1u);
        logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
    }

    ++ctx.cases;
    SameLogs(ctx, logs[0], logs[1], "CalloutBox_SlotsAndState", 0, 0);
}

// ---------------------------------------------------------------------------------------------------------
// 3. Exhaustive UpdateLayoutAndRender (0xb6ba70) with its tiles (TileBlit, 0x92c990).
// Covers all dirty flag combos (0..7), FitRect retry loops, progress bar sizing, all 7 side-selection
// branches, all 4 tail sides + side 4 (none), clamping, buffer reuse/recreate/null/lock-fail,
// TileBlit 1x1 fast path (in-bounds, transparent, opaque), DCAsBuffer path, software tiled Blt loop,
// headerFillH<=0, bodyFillH<0/==0/>0, BeginDraw false/true, and text horizontal centering.
DIFF_TEST(CalloutBox_UpdateLayoutAndRender, 0xb6ba70)
{
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn baseArea(0x62ab36, shape::OurVirtualBody<cGZWin>(&cGZWin::SetAreaRect), &FakeSetAreaRect);

    auto origCreate = ctx.Original<void *(__cdecl *)()>(0xb6b5d0);
    auto origUpdate = ctx.Original<void(__thiscall *)(void *)>(0xb6ba70);

    struct Scenario {
        uint32_t dirty;
        bool hasBg;
        uint32_t bgW, bgH;
        bool hasTitle, hasText, hasIcon, hasBar;
        int32_t titleMinFit, textMinFit;
        int32_t titleW, titleH, textW, textH;
        uint32_t iconW, iconH;
        uint32_t barW, barH, barRepeat;
        int32_t borderX, borderY;
        cGZRect bounds;
        cGZPoint anchor;
        cGZRect anchorOff;
        uint8_t initTailSide;
        bool hasGfx;
        bool createBufOk;
        bool preExistBuf;
        uint32_t preBufW, preBufH;
        bool lockOk;
        bool useDcAsBuf;
        bool bgTransparent1x1;
        bool beginDrawOk;
    };

    const Scenario cases[] = {
        // 0: All 3 stages, side 1 (above, distTop > bh - ao.top), FitRect retries on both title & text, bar wider than text.
        {7, true, 80, 80, true, true, true, true, 260, 255, 50, 14, 70, 20, 18, 12, 30, 10, 4, 8, 4,
         {0, 0, 800, 600}, {400, 300}, {-28, -28, 28, 28}, 4, true, true, false, 0, 0, true, false, false, true},
        // 1: Side 2 via distLeft < tileW && distTop > tileW && distBottom > tileW; title wider than text; icon taller than content.
        {7, true, 75, 60, true, true, true, false, 0, 0, 120, 12, 40, 14, 20, 90, 0, 0, 0, 6, 3,
         {10, 10, 800, 600}, {15, 300}, {-20, -20, 20, 20}, 4, true, true, false, 0, 0, true, false, false, true},
        // 2: Side 0 via distRight < tileW && distTop > tileW && distBottom > tileW; no bg (default 16x16 tiles).
        {7, false, 0, 0, true, false, false, false, 0, 0, 20, 10, 0, 0, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 500, 400}, {495, 200}, {-28, -28, 28, 28}, 4, true, true, false, 0, 0, true, false, false, true},
        // 3: Side 3 via distTop <= bh - ao.top && distBottom > bh + ao.bottom; bodyFillH < 0 clamped to 0.
        {7, true, 80, 80, true, false, false, false, 0, 0, 12, 8, 0, 0, 0, 0, 0, 0, 0, 4, 2,
         {0, 0, 800, 600}, {400, 25}, {-28, -28, 28, 28}, 4, true, true, false, 0, 0, true, false, false, true},
        // 4: Side 0 via distLeft > bw - ao.left (top & bottom tight); text only (no title, mContentHeight==0 before text).
        {7, true, 50, 50, false, true, false, true, 0, 0, 0, 0, 60, 16, 0, 0, 10, 8, 2, 8, 3,
         {0, 0, 800, 90}, {500, 45}, {-28, -28, 28, 28}, 4, true, true, false, 0, 0, true, false, false, true},
        // 5: Side 2 via distRight > bw + ao.right (left/top/bottom tight).
        {7, true, 50, 50, true, true, false, false, 0, 0, 30, 12, 35, 16, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 800, 90}, {60, 45}, {-28, -28, 28, 28}, 4, true, true, false, 0, 0, true, false, false, true},
        // 6: Fallback Side 1 (all 4 distances too small!), bounds clamping (lo > hi & anchor outside bounds), tail clamped.
        {7, true, 60, 60, true, true, false, false, 0, 0, 40, 12, 50, 12, 0, 0, 0, 0, 0, 8, 3,
         {100, 100, 120, 130}, {50, 115}, {-28, -28, 28, 28}, 4, true, true, false, 0, 0, true, false, false, true},
        // 7: 5x5 bg image -> 1x1 tile! Exercises TileBlit 1x1 opaque FillRect fast path.
        {7, true, 5, 5, true, true, false, false, 0, 0, 30, 12, 30, 14, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 4, true, true, false, 0, 0, true, false, false, true},
        // 8: 5x5 bg image with transparent pixel -> TileBlit 1x1 transparent skip path.
        {7, true, 5, 5, true, true, false, false, 0, 0, 30, 12, 30, 14, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 4, true, true, false, 0, 0, true, false, true, true},
        // 9: Offscreen buffer exposes cIGZDrawContextAsBuffer -> exercises TileBlit DCAsBuffer path!
        {7, true, 40, 40, true, true, false, false, 0, 0, 50, 20, 50, 24, 0, 0, 0, 0, 0, 8, 4,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 4, true, true, false, 0, 0, true, true, false, true},
        // 10: Pre-existing matching-size offscreen buffer (no recreate!), BeginDraw returns false.
        {4, true, 40, 40, true, true, false, false, 0, 0, 40, 14, 40, 14, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 4, true, true, true, 120, 80, true, false, false, false},
        // 11: Pre-existing wrong-width buffer, gfx == nullptr (reuses existing buffer, calls Init).
        {4, true, 40, 40, false, false, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 1, false, false, true, 99, 80, true, false, false, true},
        // 12: Pre-existing matching width but wrong height -> triggers recreate via gfx->CreateBuffer.
        {4, true, 40, 40, false, false, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 2, true, true, true, 120, 79, true, false, false, true},
        // 13: CreateBuffer fails (leaves mOffscreenBuffer null) -> skips Lock/render, still clears mDirtyFlags.
        {7, true, 40, 40, true, false, false, false, 0, 0, 30, 12, 0, 0, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 4, true, false, false, 0, 0, true, false, false, true},
        // 14: Lock returns false -> skips render/Unlock, still clears mDirtyFlags.
        {7, true, 40, 40, true, false, false, false, 0, 0, 30, 12, 0, 0, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 4, true, true, false, 0, 0, false, false, false, true},
        // 15: dirty == 0 (no-op) & dirty == 2 with unchanged side & unchanged tailRect (does NOT set dirty 4!).
        {2, true, 40, 40, false, false, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 1, true, true, false, 0, 0, true, false, false, true},
        // 16: dirty == 0 pure no-op.
        {0, false, 0, 0, false, false, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 4, true, true, false, 0, 0, true, false, false, true},
        // 17: Side 3 (below) with anchor at right edge so bubble & tail clamp against bounds.right; headerFillH <= 0.
        {7, true, 100, 100, true, true, false, false, 0, 0, 20, 8, 180, 40, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 400, 500}, {395, 20}, {-28, -28, 28, 28}, 4, true, true, false, 0, 0, true, false, false, true},
        // 18: Side 0 (left) with small bubble height < 2*tileW (triggers minH clamping) and anchor near top/bottom edge.
        {7, true, 100, 100, false, true, false, false, 0, 0, 0, 0, 40, 10, 0, 0, 0, 0, 0, 4, 2,
         {0, 0, 500, 120}, {490, 25}, {-10, -60, 10, 60}, 4, true, true, false, 0, 0, true, false, false, true},
        // 19: Side 2 (right) with small bubble height < 2*tileW (triggers minH clamping) and anchor near bottom edge.
        {7, true, 100, 100, false, true, false, false, 0, 0, 0, 0, 40, 10, 0, 0, 0, 0, 0, 4, 2,
         {0, 0, 500, 120}, {10, 115}, {-10, -60, 10, 60}, 4, true, true, false, 0, 0, true, false, false, true},
        // 20: dirty == 4 with mBubbleRect shifted left/up of mAreaRect -> exercises TileBlit left<0 & top<0 clipping!
        {4, true, 40, 40, false, false, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 1, true, true, true, 120, 80, true, false, false, true},
        // 21: 5x5 bg image (1x1 tiles) with shrunk src bounds -> exercises TileBlit 1x1 out-of-bounds return false!
        {4, true, 5, 5, false, false, false, false, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 3,
         {0, 0, 600, 400}, {300, 250}, {-10, -10, 10, 10}, 1, true, true, true, 120, 80, true, false, false, true},
    };

    for (size_t idx = 0; idx < sizeof(cases) / sizeof(cases[0]); ++idx) {
        const Scenario &sc = cases[idx];
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeDrawContext drawCtx;
            FakeDCAsBuffer dcAsBuf;
            dcAsBuf.mCtx = &drawCtx;

            FakeBuffer newOff, existingOff, bg, icon, bar;
            newOff.mTag = 50;
            newOff.mLockOk = sc.lockOk;
            newOff.mDcAsBuf = sc.useDcAsBuf ? &dcAsBuf : nullptr;
            existingOff.mTag = 51;
            existingOff.SetSize(sc.preBufW, sc.preBufH);
            existingOff.mLockOk = sc.lockOk;
            existingOff.mDcAsBuf = sc.useDcAsBuf ? &dcAsBuf : nullptr;
            bg.mTag = 60;
            bg.SetSize(sc.bgW, sc.bgH);
            bg.mPixelTransparent = sc.bgTransparent1x1;
            icon.mTag = 61;
            icon.SetSize(sc.iconW, sc.iconH);
            bar.mTag = 62;
            bar.SetSize(sc.barW, sc.barH);

            FakeFont fTitle, fText;
            fTitle.mTag = 1;
            fTitle.mMinFitWidth = sc.titleMinFit;
            fTitle.mOutW = sc.titleW;
            fTitle.mOutH = sc.titleH;
            fTitle.mBeginDrawOk = sc.beginDrawOk;
            fText.mTag = 2;
            fText.mMinFitWidth = sc.textMinFit;
            fText.mOutW = sc.textW;
            fText.mOutH = sc.textH;

            FakeGraphicSystem gfx;
            gfx.mCreatedBuffer = sc.createBufOk ? &newOff : nullptr;
            globals.SetWord(0x10f51a4, sc.hasGfx ? std::bit_cast<uint32_t>(&gfx) : 0u);

            void *obj = (side == 0) ? origCreate() : cTSWinCalloutBox::Create();
            auto *box = static_cast<cTSWinCalloutBox *>(obj);
            void *winFace = static_cast<uint8_t *>(obj) + 4;

            box->mTitleFont.Assign(reinterpret_cast<cIGZFont *>(&fTitle));
            box->mTextFont.Assign(reinterpret_cast<cIGZFont *>(&fText));
            if (sc.hasBg) box->mBackgroundImage.Assign(&bg);
            if (sc.hasIcon) box->mIconImage.Assign(&icon);
            if (sc.hasBar) {
                box->mProgressBarImage.Assign(&bar);
                box->mProgressBarRepeat = sc.barRepeat;
            }
            if (sc.hasTitle) {
                cRZString t("TitleLine");
                box->mTitle.Copy(t);
            }
            if (sc.hasText) {
                cRZString t("BodyLineText");
                box->mText.Copy(t);
            }
            box->mBorderX = sc.borderX;
            box->mBorderY = sc.borderY;
            box->mBoundsRect = sc.bounds;
            box->mAnchorPoint = sc.anchor;
            box->mAnchorOffsetRect = sc.anchorOff;
            box->mTailSide = sc.initTailSide;
            // Seed deterministic derived fields for partial-dirty (dirty == 2 or 4) scenarios.
            box->mContentWidth = 60;
            box->mContentHeight = 30;
            box->mBubbleWidth = 120;
            box->mBubbleHeight = 80;
            box->mAreaRect = {200, 100, 320, 180};
            box->mBubbleRect = (idx == 20) ? cGZRect{188, 86, 308, 166} : cGZRect{200, 100, 320, 180};
            if (idx == 21) {
                bg.mBounds = {0, 0, 1, 1}; // force 1x1 source tiles at x>=1 or y>=1 out of bounds
            }
            box->mTailRect = {296, 176, 304, 192};
            box->mProgressBarRect = {10, 18, 50, 26};
            box->mTitleRect = {0, 0, 40, 14};
            box->mTextRect = {0, 0, 50, 14};
            box->mHeaderHeight = 20;
            if (sc.preExistBuf) {
                box->mOffscreenBuffer.Assign(&existingOff);
            }
            box->mDirtyFlags = sc.dirty;

            if (side == 0) {
                origUpdate(obj);
            } else {
                box->UpdateLayoutAndRender();
            }

            // For scenario 15 (dirty==2), run a second dirty==2 with identical inputs to exercise unchanged tailRect!
            if (idx == 15) {
                box->mDirtyFlags = 2u;
                if (side == 0) {
                    origUpdate(obj);
                } else {
                    box->UpdateLayoutAndRender();
                }
            }

            DumpCalloutState(logs[side], box, true);
            CallSlot<void *>(winFace, 170, 1u);
            logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
        }

        ++ctx.cases;
        if (!SameLogs(ctx, logs[0], logs[1], "CalloutBox_UpdateLayoutAndRender", static_cast<int>(idx), 0)) {
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 4. Draw for both cTSWinCalloutBox (0xb6b640) and cTSWinMultiIconCalloutBox (0xb6d3b0).
// Covers all combinations of mOffscreenBuffer, mIconImage, mProgressBarImage (varied mProgressFill),
// mDirtyFlags (0 vs nonzero), MultiIcon vector sizes (0/1/2/3) and layout modes (0/1/2) with spacing.
DIFF_TEST(CalloutBox_Draw, 0xb6b640)
{
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));

    auto origCreate = ctx.Original<void *(__cdecl *)()>(0xb6b5d0);
    auto origMultiCreate = ctx.Original<void *(__cdecl *)()>(0xb6d340);

    // Part A: cTSWinCalloutBox::Draw across all 8 combinations of (hasOffscreen, hasIcon, hasBar) + fill values.
    {
        const float fills[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
        for (int mask = 0; mask < 8; ++mask) {
            Log logs[2];
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                FakeDrawContext drawCtx;
                FakeBuffer off, icon, bar;
                off.mTag = 70;
                off.SetSize(140, 90);
                icon.mTag = 71;
                icon.SetSize(24, 30);
                bar.mTag = 72;
                bar.SetSize(16, 12);

                void *obj = (side == 0) ? origCreate() : cTSWinCalloutBox::Create();
                auto *box = static_cast<cTSWinCalloutBox *>(obj);
                void *winFace = static_cast<uint8_t *>(obj) + 4;

                box->mDrawContext = &drawCtx;
                box->mArea[0] = 15;
                box->mArea[1] = 25;
                box->mArea[2] = 155;
                box->mArea[3] = 115;
                box->mLocalArea[0] = 3;
                box->mLocalArea[1] = 5;
                box->mLocalArea[2] = 143;
                box->mLocalArea[3] = 95;
                box->mBubbleRect = {20, 30, 150, 105};
                box->mProgressBarRect = {4, 18, 68, 24};
                box->mBorderX = 9;
                box->mBorderY = 4;

                if (mask & 1) box->mOffscreenBuffer.Assign(&off);
                if (mask & 2) box->mIconImage.Assign(&icon);
                if (mask & 4) box->mProgressBarImage.Assign(&bar);

                for (float f : fills) {
                    box->mProgressFill = f;
                    logs[side].push_back(CallSlot<bool>(winFace, 101) ? 1u : 0u);
                }

                CallSlot<void *>(winFace, 170, 1u);
                logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
            }
            ++ctx.cases;
            if (!SameLogs(ctx, logs[0], logs[1], "CalloutBox_Draw_Base", mask, 0)) {
                return;
            }
        }
    }

    // Part B: cTSWinMultiIconCalloutBox::Draw across modes 0, 1, 2; icon counts 0, 1, 2, 3; dirty 0 vs 1.
    for (uint32_t mode = 0; mode <= 2; ++mode) {
        for (int count = 0; count <= 3; ++count) {
            for (int dirty = 0; dirty < 2; ++dirty) {
                Log logs[2];
                for (int side = 0; side < 2; ++side) {
                    gLog.clear();
                    FakeGraphicSystem gfx;
                    globals.SetWord(0x10f51a4, std::bit_cast<uint32_t>(&gfx));
                    FakeDrawContext drawCtx;
                    FakeBuffer off, icons[3];
                    off.mTag = 80;
                    off.SetSize(180, 120);
                    icons[0].mTag = 81;
                    icons[0].SetSize(20, 16);
                    icons[1].mTag = 82;
                    icons[1].SetSize(24, 18);
                    icons[2].mTag = 83;
                    icons[2].SetSize(18, 22);

                    void *extFace = (side == 0) ? origMultiCreate() : cTSWinMultiIconCalloutBox::Create();
                    auto *multi =
                        reinterpret_cast<cTSWinMultiIconCalloutBox *>(static_cast<uint8_t *>(extFace) - 0x214);
                    void *winFace = reinterpret_cast<uint8_t *>(multi) + 4;

                    multi->mDrawContext = &drawCtx;
                    multi->mArea[0] = 10;
                    multi->mArea[1] = 20;
                    multi->mArea[2] = 190;
                    multi->mArea[3] = 140;
                    multi->mLocalArea[0] = 2;
                    multi->mLocalArea[1] = 4;
                    multi->mLocalArea[2] = 182;
                    multi->mLocalArea[3] = 124;
                    multi->mBubbleRect = {14, 26, 184, 134};
                    multi->mBorderX = 8;
                    multi->mBorderY = 3;
                    multi->mOffscreenBuffer.Assign(&off);

                    // Populate icons in vertical mode first, then switch to target layout mode so mode 0 with non-empty
                    // vector is also exercised.
                    CallSlot<void>(extFace, 25, 1u);
                    CallSlot<void>(extFace, 26, 5);
                    for (int k = 0; k < count; ++k) {
                        CallSlot<void>(extFace, 12, static_cast<cIGZBuffer *>(&icons[k]));
                    }
                    CallSlot<void>(extFace, 25, mode);
                    multi->mDirtyFlags = dirty ? 1u : 0u;

                    logs[side].push_back(CallSlot<bool>(winFace, 101) ? 1u : 0u);
                    CallSlot<void *>(winFace, 170, 1u);
                    logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
                }
                ++ctx.cases;
                if (!SameLogs(ctx, logs[0], logs[1], "CalloutBox_Draw_Multi", static_cast<int>(mode * 10 + count),
                              dirty)) {
                    return;
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 5. Randomized multi-step stateful sweep using orthogonal PRNG draws (no modulo-coupled seed predicates).
DIFF_TEST(CalloutBox_RandomSweep, 0xb6d770)
{
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    shape::StandIn baseAct(0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &FakeBaseActivate);
    shape::StandIn baseTear(0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown);
    shape::StandIn baseVis(0x9330b0, shape::OurVirtualBody<cGZWin>(&cGZWin::SetVisible), &FakeSetVisible);
    shape::StandIn baseInv(0x93186a, shape::OurVirtualBody<cGZWin>(&cGZWin::Invalidate), &FakeInvalidate);
    shape::StandIn baseArea(0x62ab36, shape::OurVirtualBody<cGZWin>(&cGZWin::SetAreaRect), &FakeSetAreaRect);

    auto origCreate = ctx.Original<void *(__cdecl *)()>(0xb6b5d0);
    auto origMultiCreate = ctx.Original<void *(__cdecl *)()>(0xb6d340);

    for (int seed = 0; seed < 12; ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(0x261219au + static_cast<uint32_t>(seed) * 0x9e3779b9u);
            gLog.clear();

            FakeDrawContext drawCtx;
            FakeBuffer offBuf, bgBuf, pbBuf, icons[4];
            offBuf.mTag = 100;
            bgBuf.mTag = 101;
            bgBuf.SetSize(50 + (rng() % 3) * 15, 45 + (rng() % 3) * 15);
            pbBuf.mTag = 102;
            pbBuf.SetSize(12 + (rng() % 8), 8 + (rng() % 6) * 2);
            for (int k = 0; k < 4; ++k) {
                icons[k].mTag = static_cast<uint32_t>(110 + k);
                icons[k].SetSize(12 + (rng() % 20), 12 + (rng() % 20));
            }
            FakeFont fTitle, fText;
            fTitle.mTag = 1;
            fTitle.mOutW = 30 + static_cast<int32_t>(rng() % 80);
            fTitle.mOutH = 10 + static_cast<int32_t>(rng() % 14);
            fText.mTag = 2;
            fText.mOutW = 40 + static_cast<int32_t>(rng() % 120);
            fText.mOutH = 12 + static_cast<int32_t>(rng() % 30);
            FakeGraphicSystem gfx;
            gfx.mCreatedBuffer = &offBuf;
            FakeCtrlMgr ctrlMgr;
            ctrlMgr.mFontA = &fTitle;
            ctrlMgr.mFontB = &fText;
            FakeMainWin mainWin;
            FakeWinMgr winMgr;
            winMgr.mMain = &mainWin;
            globals.SetWord(0x10f51a4, std::bit_cast<uint32_t>(&gfx));
            globals.SetWord(0x10f51b0, std::bit_cast<uint32_t>(&ctrlMgr));

            const bool isMulti = (rng() & 1u) != 0;
            void *root = nullptr;
            void *face = nullptr;
            if (isMulti) {
                face = (side == 0) ? origMultiCreate() : cTSWinMultiIconCalloutBox::Create();
                root = static_cast<uint8_t *>(face) - 0x214;
            } else {
                face = (side == 0) ? origCreate() : cTSWinCalloutBox::Create();
                root = face;
            }
            auto *box = static_cast<cTSWinCalloutBox *>(root);
            void *winFace = static_cast<uint8_t *>(root) + 4;
            box->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&winMgr);
            box->mDrawContext = &drawCtx;

            CallSlot<bool>(winFace, 4); // Activate

            const char *titles[] = {"", "Tip", "Header Title", "Longer Callout Box Title String"};
            const char *texts[] = {"", "Hi", "Short body text.", "A longer body line for callout wrapping tests."};

            for (int step = 0; step < 18; ++step) {
                const uint32_t op = rng() % 12u;
                switch (op) {
                case 0: {
                    const bool useBg = (rng() & 1u) != 0;
                    const int32_t bx = static_cast<int32_t>(rng() % 16) - 4;
                    const int32_t by = static_cast<int32_t>(rng() % 12) - 4;
                    CallSlot<void>(face, 4, static_cast<cIGZBuffer *>(useBg ? &bgBuf : nullptr), bx, by);
                    break;
                }
                case 1: {
                    cRZString s(titles[rng() % 4u]);
                    CallSlot<void>(face, 6, static_cast<const cIGZString *>(&s));
                    break;
                }
                case 2: {
                    cRZString s(texts[rng() % 4u]);
                    CallSlot<void>(face, 8, static_cast<const cIGZString *>(&s));
                    break;
                }
                case 3: {
                    const uint32_t pick = rng() % 5u;
                    CallSlot<void>(face, 12, static_cast<cIGZBuffer *>(pick < 4 ? &icons[pick] : nullptr));
                    break;
                }
                case 4: {
                    const bool usePb = (rng() & 1u) != 0;
                    const uint32_t rep = 1u + (rng() % 5u);
                    const float fill = static_cast<float>(static_cast<int32_t>(rng() % 140) - 20) / 100.0f;
                    CallSlot<void>(face, 16, static_cast<cIGZBuffer *>(usePb ? &pbBuf : nullptr), rep, fill);
                    break;
                }
                case 5: {
                    cGZPoint pt{static_cast<int32_t>(rng() % 800), static_cast<int32_t>(rng() % 600)};
                    CallSlot<void>(face, 17, &pt);
                    break;
                }
                case 6: {
                    cGZRect ao{-static_cast<int32_t>(rng() % 40), -static_cast<int32_t>(rng() % 40),
                               static_cast<int32_t>(rng() % 40), static_cast<int32_t>(rng() % 40)};
                    CallSlot<void>(face, 19, &ao);
                    break;
                }
                case 7: {
                    cGZRect b{static_cast<int32_t>(rng() % 40), static_cast<int32_t>(rng() % 40),
                              300 + static_cast<int32_t>(rng() % 500), 200 + static_cast<int32_t>(rng() % 400)};
                    CallSlot<void>(face, 21, &b);
                    break;
                }
                case 8: {
                    cGZMessage msg{};
                    msg.mId = (rng() & 1u) ? 0x1cu : 0x1du;
                    logs[side].push_back(CallSlot<bool>(winFace, 3, &msg) ? 1u : 0u);
                    break;
                }
                case 9: {
                    const uint32_t vis = (rng() & 1u) ? 1u : 0u;
                    CallSlot<void>(winFace, 84, vis);
                    break;
                }
                case 10: {
                    if (isMulti) {
                        CallSlot<void>(face, 25, rng() % 3u);
                        CallSlot<void>(face, 26, static_cast<int32_t>(rng() % 10));
                    } else {
                        CallSlot<void>(face, 23, 120 + static_cast<int32_t>(rng() % 200));
                    }
                    break;
                }
                case 11: {
                    if (box->mDirtyFlags != 0) {
                        cGZMessage msg{};
                        msg.mId = 0x1cu;
                        CallSlot<bool>(winFace, 3, &msg);
                    }
                    CallSlot<bool>(winFace, 101);
                    break;
                }
                }
            }

            if (isMulti) {
                DumpMultiState(logs[side], static_cast<cTSWinMultiIconCalloutBox *>(box), true);
            } else {
                DumpCalloutState(logs[side], box, true);
            }
            CallSlot<void *>(winFace, 170, 1u);
            logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
        }

        ++ctx.cases;
        if (!SameLogs(ctx, logs[0], logs[1], "CalloutBox_RandomSweep", seed, 0)) {
            return;
        }
    }
}
