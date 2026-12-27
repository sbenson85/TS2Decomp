// Differential tests for cGZWinPieMenu (src/ui/cGZWinPieMenu.h / src/ui/cGZWinPieMenu.size.cpp):
// whole standalone-shape 2-face MI class (cGZWin at +0, vtable 0xe5979c; cIGZWinPieMenu at +0xf8, vtable 0xe59a5c).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cGZDrawContext.h"
#include "gz/cGZWin.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/cRZString.h"
#include "ui/cGZWinPieMenu.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

namespace {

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

uint32_t ReadWord(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, sizeof(v));
    return v;
}

uint32_t HashBytes(const void *data, uint32_t len)
{
    uint32_t h = 2166136261u;
    if (data != nullptr) {
        const auto *bytes = static_cast<const uint8_t *>(data);
        for (uint32_t i = 0; i < len; ++i) {
            h = (h ^ bytes[i]) * 16777619u;
        }
    }
    return h;
}

// ---- Recording fakes ----

struct FakeFont {
    void **vptr = nullptr;
    uint32_t mTag = 1;
    uint32_t mRefs = 1;
    uint32_t mColour = 0x11223344u;
    int32_t mCharW = 8;
    int32_t mLineH = 14;
    const void *mExpectedBuffer = nullptr;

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
    static uint32_t __fastcall GetColour(FakeFont *self, void *)
    {
        Emit(0x10c, self->mTag, self->mColour);
        return self->mColour;
    }
    static void __fastcall SetColours(FakeFont *self, void *, uint32_t colour, uint32_t shadow)
    {
        self->mColour = colour;
        Emit(0x10e, self->mTag, colour, shadow);
    }
    static void __fastcall GetExtent(FakeFont *self, void *, const void *text, uint32_t len, cGZRect *rect)
    {
        rect->left = 0;
        rect->top = 0;
        rect->right = static_cast<int32_t>(len) * self->mCharW;
        rect->bottom = self->mLineH;
        Emit(0x130, self->mTag, len, HashBytes(text, len), static_cast<Word>(rect->right));
    }
    static bool __fastcall DrawText(FakeFont *self, void *, cIGZBuffer *buffer, int32_t x, int32_t y, const void *text,
                                    uint32_t len, uint32_t colour, uint32_t colour2, const cGZRect *clip, int32_t *pos)
    {
        const uint32_t bufKind = (buffer == nullptr) ? 0u : (buffer == self->mExpectedBuffer ? 2u : 1u);
        Emit(0x134, self->mTag, bufKind, static_cast<Word>(x), static_cast<Word>(y));
        Emit(0x135, len, HashBytes(text, len), colour, colour2);
        Emit(0x136, clip ? 1u : 0u, pos ? 1u : 0u);
        return true;
    }

    static void **Table()
    {
        static void *slots[66]{};
        static bool init = false;
        if (!init) {
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[12] = reinterpret_cast<void *>(&GetColour);
            slots[14] = reinterpret_cast<void *>(&SetColours);
            slots[48] = reinterpret_cast<void *>(&GetExtent);
            slots[52] = reinterpret_cast<void *>(&DrawText);
            init = true;
        }
        return slots;
    }

    FakeFont() : vptr(Table()) {}
};

struct FakeImage final : public cIGZLegacyImage {
    uint32_t mTag = 10;
    uint32_t mRefs = 1;
    int32_t mWidth = 32;
    int32_t mHeight = 24;
    int32_t mRect[4] = {2, 3, 34, 27};

    bool QueryInterface(uint32_t, void **) override { return false; }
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
    int32_t GetWidth() override
    {
        Emit(0x209, mTag, static_cast<Word>(mWidth));
        return mWidth;
    }
    int32_t GetHeight() override
    {
        Emit(0x20a, mTag, static_cast<Word>(mHeight));
        return mHeight;
    }
    void GetImageRect(int32_t *outRect) override { std::memcpy(outRect, mRect, sizeof(mRect)); }
    const int32_t *GetRect() override
    {
        Emit(0x20c, mTag);
        return mRect;
    }
};

struct FakeDrawContext {
    void **vptr = nullptr;
    uint32_t mTag = 0x33u;

    static void __fastcall SetColor(FakeDrawContext *self, void *, uint32_t argb)
    {
        Emit(0x315, self->mTag, argb);
    }
    static void __fastcall FillRect(FakeDrawContext *self, void *, const cGZRect *rect)
    {
        Emit(0x324, self->mTag, static_cast<Word>(rect->left), static_cast<Word>(rect->top),
             static_cast<Word>(rect->right));
        Emit(0x325, static_cast<Word>(rect->bottom));
    }
    static void __fastcall DrawTextureStretched(FakeDrawContext *self, void *, cIGZUnknown *texture, const cGZRect *src,
                                                const cGZRect *dst)
    {
        const uint32_t tag = texture ? static_cast<FakeImage *>(texture)->mTag : 0u;
        Emit(0x327, (self->mTag << 16) | tag, static_cast<Word>(src->left), static_cast<Word>(src->top),
             static_cast<Word>(src->right));
        Emit(0x328, static_cast<Word>(src->bottom), static_cast<Word>(dst->left), static_cast<Word>(dst->top),
             static_cast<Word>(dst->right));
        Emit(0x329, static_cast<Word>(dst->bottom));
    }

    static void **Table()
    {
        static void *slots[49]{};
        static bool init = false;
        if (!init) {
            slots[21] = reinterpret_cast<void *>(&SetColor);
            slots[36] = reinterpret_cast<void *>(&FillRect);
            slots[39] = reinterpret_cast<void *>(&DrawTextureStretched);
            init = true;
        }
        return slots;
    }

    FakeDrawContext() : vptr(Table()) {}
};

struct FakeCtrlMgr {
    void **vptr = nullptr;
    uint32_t mRefs = 1;
    FakeFont *mFont = nullptr;
    FakeImage *mImage = nullptr;

    static uint32_t __fastcall AddRef(FakeCtrlMgr *self, void *)
    {
        ++self->mRefs;
        Emit(0x401, self->mRefs);
        return self->mRefs;
    }
    static uint32_t __fastcall Release(FakeCtrlMgr *self, void *)
    {
        --self->mRefs;
        Emit(0x402, self->mRefs);
        return self->mRefs;
    }
    static void *__fastcall GetFont(FakeCtrlMgr *self, void *, uint32_t fontId)
    {
        Emit(0x405, fontId);
        return self->mFont;
    }
    static void *__fastcall GetImage(FakeCtrlMgr *self, void *, uint32_t imgId)
    {
        Emit(0x407, imgId);
        return self->mImage;
    }

    static void **Table()
    {
        static void *slots[16]{};
        static bool init = false;
        if (!init) {
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[5] = reinterpret_cast<void *>(&GetFont);
            slots[7] = reinterpret_cast<void *>(&GetImage);
            init = true;
        }
        return slots;
    }

    FakeCtrlMgr() : vptr(Table()) {}
};

FakeCtrlMgr *gFakeCtrlMgr = nullptr;

struct ScopedCtrlMgr {
    explicit ScopedCtrlMgr(FakeCtrlMgr *mgr) { gFakeCtrlMgr = mgr; }
    ~ScopedCtrlMgr() { gFakeCtrlMgr = nullptr; }
};

ServiceQueryHolder *__fastcall FakeQueryWithIdsC(ServiceQueryHolder *self, void *)
{
    self->mObject = gFakeCtrlMgr;
    if (gFakeCtrlMgr != nullptr) {
        FakeCtrlMgr::AddRef(gFakeCtrlMgr, nullptr);
    }
    Emit(0x4ff, gFakeCtrlMgr ? 1u : 0u);
    return self;
}

struct FakeWin {
    void **vptr = nullptr;
    uint32_t mTag = 0x50u;
    int32_t mWidth = 800;
    int32_t mHeight = 600;

    static bool __fastcall InsertChild(FakeWin *self, void *, ifaces::cIGZWin *child)
    {
        const uint32_t ctag = child ? reinterpret_cast<FakeWin *>(child)->mTag : 0u;
        Emit(0x513, self->mTag, ctag);
        return true;
    }
    static bool __fastcall RemoveChild(FakeWin *self, void *, ifaces::cIGZWin *child)
    {
        const uint32_t ctag = child ? reinterpret_cast<FakeWin *>(child)->mTag : 0u;
        Emit(0x514, self->mTag, ctag);
        return true;
    }
    static int32_t __fastcall GetWidth(FakeWin *self, void *)
    {
        Emit(0x531, self->mTag, static_cast<Word>(self->mWidth));
        return self->mWidth;
    }
    static int32_t __fastcall GetHeight(FakeWin *self, void *)
    {
        Emit(0x532, self->mTag, static_cast<Word>(self->mHeight));
        return self->mHeight;
    }
    static void __fastcall SetArea(FakeWin *self, void *, int32_t l, int32_t t, int32_t r, int32_t b)
    {
        Emit(0x540, self->mTag, static_cast<Word>(l), static_cast<Word>(t), static_cast<Word>(r));
        Emit(0x541, static_cast<Word>(b));
    }
    static uint32_t __fastcall SetFlag(FakeWin *self, void *, uint32_t mask, uint32_t val)
    {
        Emit(0x553, self->mTag, mask, val);
        return val;
    }
    static void __fastcall SetNeedsRedraw(FakeWin *self, void *)
    {
        Emit(0x568, self->mTag);
    }

    static void **Table()
    {
        static void *slots[173]{};
        static bool init = false;
        if (!init) {
            slots[19] = reinterpret_cast<void *>(&InsertChild);
            slots[20] = reinterpret_cast<void *>(&RemoveChild);
            slots[49] = reinterpret_cast<void *>(&GetWidth);
            slots[50] = reinterpret_cast<void *>(&GetHeight);
            slots[64] = reinterpret_cast<void *>(&SetArea);
            slots[83] = reinterpret_cast<void *>(&SetFlag);
            slots[104] = reinterpret_cast<void *>(&SetNeedsRedraw);
            init = true;
        }
        return slots;
    }

    FakeWin() : vptr(Table()) {}
};

struct FakeItemControl final : public cIGZWinPieMenuItemControl {
    uint32_t mTag = 0x60u;
    uint32_t mRefs = 1;
    FakeWin mWin;

    FakeItemControl(uint32_t tag, int32_t w, int32_t h) : mTag(tag)
    {
        mWin.mTag = tag;
        mWin.mWidth = w;
        mWin.mHeight = h;
    }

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
    ifaces::cIGZWin *GetWindow() override
    {
        Emit(0x603, mTag);
        return reinterpret_cast<ifaces::cIGZWin *>(&mWin);
    }
};

struct FakeCustomDraw final : public cIGZWinPieMenuCustomDraw {
    uint32_t mTag = 0x70u;
    uint32_t mRefs = 1;
    bool mMeasureItem = false;
    bool mMeasureTitle = false;
    bool mDrawItem = false;
    bool mDrawTitle = false;
    int32_t mOffsetX = 5;
    int32_t mOffsetY = 7;
    const void *mExpectedMenu = nullptr;
    const void *mExpectedTitle = nullptr;
    const void *mExpectedItemsBase = nullptr;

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
    bool MeasureItem(cIGZWinPieMenu *menu, int32_t idx, const cIGZString *text, cGZRect *outRect) override
    {
        Emit(0x703, mTag, menu == mExpectedMenu ? 1u : 0u, static_cast<Word>(idx),
             HashBytes(text->ToChar(), text->Strlen()));
        if (mMeasureItem) {
            outRect->left = 2;
            outRect->top = 4;
            outRect->right = 42 + idx * 3;
            outRect->bottom = 24;
        }
        return mMeasureItem;
    }
    bool MeasureTitle(cIGZWinPieMenu *menu, const cIGZString *title, cGZRect *outRect) override
    {
        Emit(0x704, mTag, menu == mExpectedMenu ? 1u : 0u, title == mExpectedTitle ? 1u : 0u,
             HashBytes(title->ToChar(), title->Strlen()));
        if (mMeasureTitle) {
            outRect->left = 1;
            outRect->top = 2;
            outRect->right = 61;
            outRect->bottom = 22;
        }
        return mMeasureTitle;
    }
    bool DrawItem(cIGZWinPieMenu *menu, int32_t idx, const cIGZString *title, int32_t x, int32_t y, int32_t w,
                  int32_t h, uint32_t textColor, uint32_t nativeBgColor) override
    {
        Emit(0x705, mTag, menu == mExpectedMenu ? 1u : 0u, static_cast<Word>(idx), title == mExpectedTitle ? 1u : 0u);
        Emit(0x706, static_cast<Word>(x), static_cast<Word>(y), static_cast<Word>(w), static_cast<Word>(h));
        Emit(0x707, textColor, nativeBgColor, mDrawItem ? 1u : 0u);
        return mDrawItem;
    }
    void GetItemTextOffset(cIGZWinPieMenu *menu, int32_t idx, const cIGZString *itemText, int32_t *outX,
                           int32_t *outY) override
    {
        Emit(0x708, mTag, menu == mExpectedMenu ? 1u : 0u, static_cast<Word>(idx),
             HashBytes(itemText->ToChar(), itemText->Strlen()));
        *outX = mOffsetX + idx;
        *outY = mOffsetY;
    }
    void PostDrawItem(cIGZWinPieMenu *menu, int32_t idx, const cIGZString *title, int32_t x, int32_t y, int32_t w,
                      int32_t h, uint32_t textColor, uint32_t nativeBgColor) override
    {
        Emit(0x709, mTag, menu == mExpectedMenu ? 1u : 0u, static_cast<Word>(idx), title == mExpectedTitle ? 1u : 0u);
        Emit(0x70a, static_cast<Word>(x), static_cast<Word>(y), static_cast<Word>(w), static_cast<Word>(h));
        Emit(0x70b, textColor, nativeBgColor);
    }
    bool DrawTitle(cIGZWinPieMenu *menu, const cIGZString *title, int32_t x, int32_t y, int32_t w, int32_t h,
                   uint32_t textColor, uint32_t nativeBgColor) override
    {
        Emit(0x70c, mTag, menu == mExpectedMenu ? 1u : 0u, title == mExpectedTitle ? 1u : 0u, mDrawTitle ? 1u : 0u);
        Emit(0x70d, static_cast<Word>(x), static_cast<Word>(y), static_cast<Word>(w), static_cast<Word>(h));
        Emit(0x70e, textColor, nativeBgColor);
        return mDrawTitle;
    }
    void GetTitleTextOffset(cIGZWinPieMenu *menu, const cIGZString *bogusText, int32_t *outX, int32_t *outY) override
    {
        const uintptr_t expected = reinterpret_cast<uintptr_t>(mExpectedItemsBase) - sizeof(cGZWinPieMenu::PieMenuItem);
        Emit(0x70f, mTag, menu == mExpectedMenu ? 1u : 0u,
             reinterpret_cast<uintptr_t>(bogusText) == expected ? 1u : 0u);
        *outX = mOffsetX + 2;
        *outY = mOffsetY + 3;
    }
    void PostDrawTitle(cIGZWinPieMenu *menu, const cIGZString *title, int32_t x, int32_t y, int32_t w, int32_t h,
                       uint32_t textColor, uint32_t nativeBgColor) override
    {
        Emit(0x710, mTag, menu == mExpectedMenu ? 1u : 0u, title == mExpectedTitle ? 1u : 0u);
        Emit(0x711, static_cast<Word>(x), static_cast<Word>(y), static_cast<Word>(w), static_cast<Word>(h));
        Emit(0x712, textColor, nativeBgColor);
    }
};

struct FakeWinMgr {
    void **vptr = nullptr;
    uint32_t mTag = 0x80u;
    void *mCapture = nullptr;
    int32_t mCursorX = 120;
    int32_t mCursorY = 90;
    uint32_t mModalResult = 0x55aa1234u;
    const void *mExpectedWin = nullptr;

    static bool __fastcall SendInputEvent(FakeWinMgr *self, void *, uint32_t type, uint32_t flags, uint32_t param)
    {
        Emit(0x807, self->mTag, type, flags == reinterpret_cast<uintptr_t>(self->mExpectedWin) ? 1u : 0u, param);
        return true;
    }
    static bool __fastcall RegisterWindow(FakeWinMgr *self, void *, void *)
    {
        Emit(0x812, self->mTag);
        return true;
    }
    static bool __fastcall UnregisterWindow(FakeWinMgr *self, void *, void *)
    {
        Emit(0x813, self->mTag);
        return true;
    }
    static void *__fastcall GetCapture(FakeWinMgr *self, void *)
    {
        Emit(0x81d, self->mTag, self->mCapture ? 1u : 0u);
        return self->mCapture;
    }
    static bool __fastcall SetCapture(FakeWinMgr *self, void *, void *win)
    {
        Emit(0x81e, self->mTag, win == self->mExpectedWin ? 1u : 0u);
        self->mCapture = win;
        return true;
    }
    static bool __fastcall ReleaseCapture(FakeWinMgr *self, void *, void *win)
    {
        Emit(0x81f, self->mTag, win == self->mCapture ? 1u : 0u);
        self->mCapture = nullptr;
        return true;
    }
    static void __fastcall GetCursorPos(FakeWinMgr *self, void *, int32_t *x, int32_t *y)
    {
        *x = self->mCursorX;
        *y = self->mCursorY;
        Emit(0x822, self->mTag, static_cast<Word>(*x), static_cast<Word>(*y));
    }
    static uint32_t __fastcall DoModal(FakeWinMgr *self, void *, void *win)
    {
        Emit(0x82a, self->mTag, win == self->mExpectedWin ? 1u : 0u, self->mModalResult);
        return self->mModalResult;
    }

    static void **Table()
    {
        static void *slots[67]{};
        static bool init = false;
        if (!init) {
            slots[7] = reinterpret_cast<void *>(&SendInputEvent);
            slots[18] = reinterpret_cast<void *>(&RegisterWindow);
            slots[19] = reinterpret_cast<void *>(&UnregisterWindow);
            slots[29] = reinterpret_cast<void *>(&GetCapture);
            slots[30] = reinterpret_cast<void *>(&SetCapture);
            slots[31] = reinterpret_cast<void *>(&ReleaseCapture);
            slots[34] = reinterpret_cast<void *>(&GetCursorPos);
            slots[42] = reinterpret_cast<void *>(&DoModal);
            init = true;
        }
        return slots;
    }

    FakeWinMgr() : vptr(Table()) {}
};

// ---- Stand-ins for cGZWin methods called by cGZWinPieMenu ----

const void *gExpectedSelf = nullptr;

bool __fastcall FakeBaseActivate(cGZWin *self, void *)
{
    self->mFlags |= cGZWin::kFlagActivated;
    Emit(0x904, self->mFlags);
    return true;
}
bool __fastcall FakeBaseTeardown(cGZWin *self, void *)
{
    self->mFlags &= ~cGZWin::kFlagActivated;
    Emit(0x905, self->mFlags);
    return true;
}
void __fastcall FakeSetArea(cGZWin *self, void *, int32_t l, int32_t t, int32_t r, int32_t b)
{
    self->mArea[0] = l;
    self->mArea[1] = t;
    self->mArea[2] = r;
    self->mArea[3] = b;
    Emit(0x940, static_cast<Word>(l), static_cast<Word>(t), static_cast<Word>(r), static_cast<Word>(b));
}
uint32_t __fastcall FakeSetFlag(cGZWin *self, void *, uint32_t mask, uint32_t val)
{
    if (val != 0) {
        self->mFlags |= mask;
    } else {
        self->mFlags &= ~mask;
    }
    Emit(0x953, mask, val, self->mFlags);
    return self->mFlags;
}
void __fastcall FakeSetNeedsRedraw(cGZWin *self, void *)
{
    self->mNeedsRedraw = true;
    Emit(0x968, self->mID);
}
uint32_t __fastcall FakeGetNativeBg(cGZWin *self, void *)
{
    const uint32_t v = self->mBackgroundColor ^ 0x01020304u;
    Emit(0x974, v);
    return v;
}
void __fastcall FakeSetNativeBg(cGZWin *self, void *, uint32_t native)
{
    self->mBackgroundColor = native;
    Emit(0x977, native);
}
uint32_t __fastcall FakeConvertRGBToNative(cGZWin *, void *, uint8_t r, uint8_t g, uint8_t b)
{
    const uint32_t v = 0xff000000u | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
    Emit(0x979, r, g, b, v);
    return v;
}
bool __fastcall FakeSendWindowMessage(cGZWin *, void *, ifaces::cIGZWin *target, uint32_t msgId, uint32_t d1,
                                      uint32_t d2, uint32_t d3)
{
    const uint32_t d2Norm = (d2 == reinterpret_cast<uintptr_t>(gExpectedSelf)) ? 0xfeed0001u : d2;
    Emit(0x9a6, static_cast<Word>(reinterpret_cast<uintptr_t>(target)), msgId, d1, d2Norm);
    Emit(0x9a7, d3);
    return true;
}

void DumpMenu(Log &out, const cGZWinPieMenu *m, bool includeWasClamped = true)
{
    out.push_back(vtpair::ToGame(ReadWord(m, 0)));
    out.push_back(vtpair::ToGame(ReadWord(m, 0xf8)));
    out.push_back(m->mRefCount);
    out.push_back(m->mFlags);
    out.push_back(m->mBackgroundColor);
    out.push_back(static_cast<Word>(m->mSelectedIndex));
    out.push_back(m->mNormalTextColor);
    out.push_back(m->mHighlightTextColor);
    out.push_back(m->mTitleTextColor);
    out.push_back(m->mFont.Get() ? reinterpret_cast<const FakeFont *>(m->mFont.Get())->mTag : 0u);
    out.push_back(m->mCenterImage.Get() ? static_cast<const FakeImage *>(m->mCenterImage.Get())->mTag : 0u);
    out.push_back(m->mTitle.Strlen());
    out.push_back(HashBytes(m->mTitle.ToChar(), m->mTitle.Strlen()));
    out.push_back(static_cast<Word>(m->mCenterImageX));
    out.push_back(static_cast<Word>(m->mCenterImageY));
    out.push_back(static_cast<Word>(m->mCenterImageWidth));
    out.push_back(static_cast<Word>(m->mCenterImageHeight));
    out.push_back(static_cast<Word>(m->mTitleX));
    out.push_back(static_cast<Word>(m->mTitleY));
    out.push_back(static_cast<Word>(m->mTitleWidth));
    out.push_back(static_cast<Word>(m->mTitleHeight));
    out.push_back(static_cast<Word>(m->mAnchorX));
    out.push_back(static_cast<Word>(m->mAnchorY));
    out.push_back(static_cast<Word>(m->mOriginX));
    out.push_back(static_cast<Word>(m->mOriginY));
    out.push_back(static_cast<Word>(m->mMenuLeft));
    out.push_back(static_cast<Word>(m->mMenuTop));
    out.push_back(static_cast<Word>(m->mMenuWidth));
    out.push_back(static_cast<Word>(m->mMenuHeight));
    out.push_back(m->mIsOpen ? 1u : 0u);
    out.push_back(m->mTrackingMouse ? 1u : 0u);
    out.push_back(m->mClickToSelect ? 1u : 0u);
    out.push_back(m->mUnidentified178);
    out.push_back(includeWasClamped ? (m->mWasClamped ? 1u : 0u) : 0u);
    out.push_back(m->mUseTitleColorOnSelect ? 1u : 0u);
    out.push_back(static_cast<Word>(m->mSectorCount));
    out.push_back(static_cast<Word>(m->mStartSector));
    out.push_back(static_cast<Word>(m->mInnerRadius));
    out.push_back(std::bit_cast<Word>(m->mLastDistance));
    out.push_back(std::bit_cast<Word>(m->mLastAngle));
    out.push_back(static_cast<Word>(m->mCenterPadding));
    out.push_back(static_cast<Word>(m->mMouseDownConfirms));
    out.push_back(m->mOuterRadius);
    out.push_back(m->mCancelOutsideOuterRadius);
    out.push_back(static_cast<Word>(m->mAutoClose));
    out.push_back(static_cast<Word>(m->mCardinalRadius));
    out.push_back(static_cast<Word>(m->mDiagonalRadius));
    out.push_back(m->mIsModal ? 1u : 0u);
    out.push_back(m->mCustomDraw ? static_cast<const FakeCustomDraw *>(m->mCustomDraw)->mTag : 0u);
    out.push_back(static_cast<Word>(m->mItems.size()));
    for (const auto &it : m->mItems) {
        out.push_back(it.mText.Strlen());
        out.push_back(HashBytes(it.mText.ToChar(), it.mText.Strlen()));
        out.push_back(it.mControl.Get() ? static_cast<const FakeItemControl *>(it.mControl.Get())->mTag : 0u);
        out.push_back(it.mEnabled ? 1u : 0u);
        out.push_back(std::bit_cast<Word>(it.mAngle));
        out.push_back(static_cast<Word>(it.mX));
        out.push_back(static_cast<Word>(it.mY));
        out.push_back(static_cast<Word>(it.mWidth));
        out.push_back(static_cast<Word>(it.mHeight));
    }
}

template <class R, class... Args> R CallSlot(void *face, size_t slot, Args... args)
{
    void **vt = nullptr;
    std::memcpy(&vt, face, sizeof(vt));
    using Fn = R(__thiscall *)(void *, Args...);
    return reinterpret_cast<Fn>(vt[slot])(face, args...);
}

bool SameLogs(difftest::Context &ctx, const Log &a, const Log &b, const char *label)
{
    if (a.size() != b.size()) {
        ctx.Fail("%s: log size orig %zu vs ours %zu", label, a.size(), b.size());
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) {
            ctx.Fail("%s: word %zu orig 0x%x vs ours 0x%x", label, i, a[i], b[i]);
            return false;
        }
    }
    return true;
}

struct PieStandIns {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&TestGameNew)};
    shape::CodePatch gameDel{0x824624, shape::CodeOf(&TestGameDelete)};
    shape::StandIn queryCtrlMgr{0x20dbb3, &ServiceQueryHolder::QueryWithIdsC, &FakeQueryWithIdsC};
    shape::StandIn baseAct{0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &FakeBaseActivate};
    shape::StandIn baseTear{0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &FakeBaseTeardown};
    shape::StandIn setArea{0x932914, shape::OurVirtualBody<cGZWin>(&cGZWin::SetArea), &FakeSetArea};
    shape::StandIn setFlag{0x932c88, shape::OurVirtualBody<cGZWin>(&cGZWin::SetFlag), &FakeSetFlag};
    shape::StandIn setRedraw{0x931862, shape::OurVirtualBody<cGZWin>(&cGZWin::SetNeedsRedraw), &FakeSetNeedsRedraw};
    shape::StandIn getNativeBg{0x9316c1, shape::OurVirtualBody<cGZWin>(&cGZWin::GetNativeBackgroundColor),
                               &FakeGetNativeBg};
    shape::StandIn setNativeBg{0x932c3a, shape::OurVirtualBody<cGZWin>(&cGZWin::SetNativeBackgroundColor),
                               &FakeSetNativeBg};
    shape::StandIn convRgb{0x931c34, shape::OurVirtualBody<cGZWin>(&cGZWin::ConvertRGBToNative),
                           &FakeConvertRGBToNative};
    shape::StandIn sendMsg{0x9328cd, shape::OurVirtualBody<cGZWin>(&cGZWin::SendWindowMessage), &FakeSendWindowMessage};
};

} // namespace

// 1. COM Factory, constructor, QueryInterface, AddRef/Release, destructor, deleting destructor.
DIFF_TEST(WinPieMenu_CreateAndLifecycle, 0x92f7f7)
{
    // Also reaches: 0x9696b2 (ctor), 0x96980e (dtor), 0x9698cd (deleting dtor), 0x96b05c (QI, thunk 0x96b08a),
    // 0x96967a (PieMenuItem ctor), 0x9697f0 (PieMenuItem dtor).
    svcfx::Globals globals;
    PieStandIns standIns;

    auto origCreate = ctx.Original<cIGZWinPieMenu *(__cdecl *)()>(0x92f7f7);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x9696b2);

    Log sideLogs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        FakeWinMgr winMgr;
        globals.SetWord(0x10f50f8, std::bit_cast<uint32_t>(&winMgr));

        // 1a. COM factory Create() -> returns +0xf8 face.
        cIGZWinPieMenu *face = (side == 0) ? origCreate() : cGZWinPieMenu::Create();
        auto *menu = reinterpret_cast<cGZWinPieMenu *>(reinterpret_cast<uint8_t *>(face) - 0xf8);
        gExpectedSelf = menu;
        DumpMenu(sideLogs[side], menu, /*includeWasClamped=*/false);

        // QueryInterface from both faces for all IIDs.
        static constexpr uint32_t kIids[] = {cIGZWinPieMenu::kIID, 1u, 0x22ba0121u, 0xe98b2f57u, 0xbad00001u};
        for (int viaFace = 0; viaFace < 2; ++viaFace) {
            void *target = viaFace ? static_cast<void *>(face) : static_cast<void *>(menu);
            for (uint32_t iid : kIids) {
                void *out = reinterpret_cast<void *>(0x11112222u);
                const bool ok = CallSlot<bool>(target, 0, iid, &out);
                sideLogs[side].push_back(ok ? 1u : 0u);
                sideLogs[side].push_back(out == menu ? 1u : (out == face ? 2u : 0u));
            }
        }
        sideLogs[side].push_back(CallSlot<uint32_t>(face, 1)); // AddRef on +0xf8
        sideLogs[side].push_back(CallSlot<uint32_t>(face, 2)); // Release on +0xf8

        // Attach resources to exercise dtor cleanup (customDraw, items with control & heap string, title, image, font).
        FakeFont font;
        FakeImage img;
        FakeCustomDraw customDraw;
        FakeItemControl ctrl(0x61u, 30, 16);
        CallSlot<void>(face, 35, reinterpret_cast<cIGZFont *>(&font));
        CallSlot<void>(face, 34, static_cast<cIGZLegacyImage *>(&img));
        CallSlot<bool>(face, 56, static_cast<cIGZWinPieMenuCustomDraw *>(&customDraw));
        cRZString longTitle("A very long heap-allocated pie menu title string!");
        CallSlot<void>(face, 32, static_cast<const cIGZString *>(&longTitle));
        cRZString itemStr1("Short");
        cRZString itemStr2("Long heap-allocated item caption string for dtor!");
        CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&itemStr1),
                       static_cast<cIGZWinPieMenuItemControl *>(nullptr));
        CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&itemStr2),
                       static_cast<cIGZWinPieMenuItemControl *>(&ctrl));

        // Deleting destructor with flags=1 frees the 0x1c4 object.
        CallSlot<void *>(menu, 170, 1u);
        sideLogs[side].push_back(font.mRefs);
        sideLogs[side].push_back(img.mRefs);
        sideLogs[side].push_back(customDraw.mRefs);
        sideLogs[side].push_back(ctrl.mRefs);

        // 1b. Direct placement construct + non-deleting dtor (flags=0) with all pointers null.
        void *rawMem = TestGameNew(cGZWinPieMenu::kSize);
        void *obj = (side == 0) ? origCtor(rawMem) : ::new (rawMem) cGZWinPieMenu();
        DumpMenu(sideLogs[side], static_cast<const cGZWinPieMenu *>(obj), /*includeWasClamped=*/false);
        CallSlot<void *>(obj, 170, 0u);
        TestGameDelete(rawMem, cGZWinPieMenu::kSize);

        sideLogs[side].insert(sideLogs[side].end(), gLog.begin(), gLog.end());
    }
    SameLogs(ctx, sideLogs[0], sideLogs[1], "CreateAndLifecycle");
}

// 2. Activate (0x96a88a) & Teardown (0x96b26b) across all branches.
DIFF_TEST(WinPieMenu_ActivateAndTeardown, 0x96a88a)
{
    // Also reaches: 0x96b26b (Teardown).
    svcfx::Globals globals;
    PieStandIns standIns;
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x9696b2);

    for (uint32_t mask = 0; mask < 32; ++mask) {
        Log sideLogs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeWinMgr winMgr;
            globals.SetWord(0x10f50f8, std::bit_cast<uint32_t>(&winMgr));

            FakeFont fontA, fontB;
            fontA.mTag = 1;
            fontB.mTag = 2;
            FakeImage imgA, imgB;
            imgA.mTag = 10;
            imgB.mTag = 11;
            FakeCtrlMgr ctrlMgr;
            ctrlMgr.mFont = &fontA;
            ctrlMgr.mImage = &imgB;

            const bool alreadyAct = (mask & 1u) != 0;
            const bool hasCtrlMgr = (mask & 2u) != 0;
            const bool hasFont = (mask & 4u) != 0;
            const bool hasColors = (mask & 8u) != 0;
            const bool hasImage = (mask & 16u) != 0;
            // Original quirk: when hasImage is true, Activate calls ctrlMgr->GetImage without null-checking ctrlMgr.
            if (hasImage && !hasCtrlMgr) {
                continue;
            }
            ScopedCtrlMgr ctrlScope(hasCtrlMgr ? &ctrlMgr : nullptr);

            void *mem = TestGameNew(cGZWinPieMenu::kSize);
            auto *menu = static_cast<cGZWinPieMenu *>((side == 0) ? origCtor(mem) : ::new (mem) cGZWinPieMenu());
            menu->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&winMgr);
            void *face = static_cast<uint8_t *>(mem) + 0xf8;
            if (alreadyAct) {
                menu->mFlags |= cGZWin::kFlagActivated;
            }
            if (hasFont) {
                CallSlot<void>(face, 35, reinterpret_cast<cIGZFont *>(&fontB));
            }
            if (hasColors) {
                menu->mNormalTextColor = 0x111111u;
                menu->mHighlightTextColor = 0x222222u;
                menu->mTitleTextColor = 0x333333u;
                menu->mBackgroundColor = 0x444444u;
            }
            if (hasImage) {
                CallSlot<void>(face, 34, static_cast<cIGZLegacyImage *>(&imgA));
            }

            const bool actOk = CallSlot<bool>(menu, 4);
            sideLogs[side].push_back(actOk ? 1u : 0u);
            DumpMenu(sideLogs[side], menu, false);

            const bool tearOk = CallSlot<bool>(menu, 5);
            sideLogs[side].push_back(tearOk ? 1u : 0u);
            DumpMenu(sideLogs[side], menu, false);

            CallSlot<void *>(menu, 170, 1u);
            sideLogs[side].push_back(fontA.mRefs);
            sideLogs[side].push_back(fontB.mRefs);
            sideLogs[side].push_back(imgA.mRefs);
            sideLogs[side].push_back(imgB.mRefs);
            sideLogs[side].insert(sideLogs[side].end(), gLog.begin(), gLog.end());
        }
        if (!SameLogs(ctx, sideLogs[0], sideLogs[1], "ActivateAndTeardown")) {
            return;
        }
    }
}

// 3. All cIGZWinPieMenu accessors, setters, colors, title, items, selection, customDraw.
DIFF_TEST(WinPieMenu_AccessorsAndItems, 0x96a991)
{
    // Also reaches: 0x96af92 (GetPi), 0x969d4e (ClearItems), 0x96b197 (SetSelection), 0x96a861 (GetItemCount),
    // 0x96a043 (SetItemEnabled), 0x96a85a (GetLastAngle), 0x96a7ea (GetSelectedCenterX), 0x96a822 (GetSelectedCenterY),
    // 0x96b263 (SetTitle), 0x96a874 (GetTitle), 0x96b10d (SetNormalTextColorRGB), 0x96b0e9 (SetHighlightTextColorRGB),
    // 0x96b173 (SetTitleTextColorRGB), 0x96b15c (SetRadii), 0x96b131 (SetCustomDraw), 0x96b0de (SetArea thunk),
    // and all folded getter/setter slots on +0xf8.
    svcfx::Globals globals;
    PieStandIns standIns;
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x9696b2);

    Log sideLogs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        FakeWinMgr winMgr;
        globals.SetWord(0x10f50f8, std::bit_cast<uint32_t>(&winMgr));

        void *mem = TestGameNew(cGZWinPieMenu::kSize);
        auto *menu = static_cast<cGZWinPieMenu *>((side == 0) ? origCtor(mem) : ::new (mem) cGZWinPieMenu());
        menu->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&winMgr);
        void *face = static_cast<uint8_t *>(mem) + 0xf8;
        gExpectedSelf = menu;
        winMgr.mExpectedWin = menu;

        // GetWindow (3), GetPi (4).
        sideLogs[side].push_back(CallSlot<void *>(face, 3) == menu ? 1u : 0u);
        sideLogs[side].push_back(std::bit_cast<Word>(CallSlot<float>(face, 4)));

        // Empty-list GetSelectedCenterX/Y (30, 31) and SetSelection on empty list.
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 30)));
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 31)));
        sideLogs[side].push_back(CallSlot<bool>(face, 7, 0, false) ? 1u : 0u);
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 8)));

        // Add items and test GetItemCount (11), SetItemEnabled (13), GetSelectedCenterX/Y (30, 31).
        FakeItemControl ctrl(0x62u, 20, 12);
        cRZString s0("Alpha"), s1("Beta"), s2("Gamma");
        sideLogs[side].push_back(CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&s0),
                                                static_cast<cIGZWinPieMenuItemControl *>(nullptr))
                                     ? 1u
                                     : 0u);
        sideLogs[side].push_back(CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&s1),
                                                static_cast<cIGZWinPieMenuItemControl *>(&ctrl))
                                     ? 1u
                                     : 0u);
        sideLogs[side].push_back(CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&s2),
                                                static_cast<cIGZWinPieMenuItemControl *>(nullptr))
                                     ? 1u
                                     : 0u);
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 11)));

        // SetItemEnabled bounds: -1, 0, 1, 2, 3.
        CallSlot<void>(face, 13, -1, false);
        CallSlot<void>(face, 13, 0, false);
        sideLogs[side].push_back(menu->mItems[0].mEnabled ? 1u : 0u);
        CallSlot<void>(face, 13, 0, true);
        CallSlot<void>(face, 13, 1, false);
        CallSlot<void>(face, 13, 3, false);
        CallSlot<void>(face, 13, 1, true);

        // Manually set item rects to verify GetSelectedCenterX/Y.
        menu->mItems[2].mX = 15;
        menu->mItems[2].mY = 25;
        menu->mItems[2].mWidth = 41;
        menu->mItems[2].mHeight = 19;

        // SetSelection clamping & notify & confirm & autoClose branches.
        menu->mUserData = 0x12340000u;
        menu->mAutoClose = 0;
        sideLogs[side].push_back(CallSlot<bool>(face, 7, -5, false) ? 1u : 0u); // clamps to 0
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 8)));
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 18)));
        sideLogs[side].push_back(CallSlot<bool>(face, 7, 99, false) ? 1u : 0u); // clamps to 2
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 30)));
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 31)));
        sideLogs[side].push_back(CallSlot<bool>(face, 7, 2, true) ? 1u : 0u);  // confirm with mAutoClose=0
        menu->mAutoClose = 1;
        menu->mIsModal = true;
        sideLogs[side].push_back(CallSlot<bool>(face, 7, -1, true) ? 1u : 0u); // cancel + confirm + autoClose
        menu->mUserData = 0;
        sideLogs[side].push_back(CallSlot<bool>(face, 7, 1, true) ? 1u : 0u);  // confirm with mUserData=0

        // Scalar getters & setters (slots 14..29, 32..46, 53, 56).
        menu->mLastDistance = 12.5f;
        menu->mLastAngle = -0.75f;
        menu->mIsOpen = true;
        menu->mMenuLeft = 10;
        menu->mMenuTop = 20;
        menu->mAnchorX = 30;
        menu->mAnchorY = 40;
        menu->mOriginX = 50;
        menu->mOriginY = 60;

        CallSlot<void>(face, 17, 14);   // SetInnerRadius
        CallSlot<void>(face, 20, 150u); // SetOuterRadius
        CallSlot<void>(face, 22, 1u);   // SetCancelOutsideOuterRadius
        CallSlot<void>(face, 37, uint8_t(0x12), uint8_t(0x34), uint8_t(0x56));
        CallSlot<void>(face, 38, 0x00aabbccu);
        CallSlot<void>(face, 39, uint8_t(0x78), uint8_t(0x9a), uint8_t(0xbc));
        CallSlot<void>(face, 40, 0x00ddeeffu);
        CallSlot<void>(face, 41, uint8_t(0xfe), uint8_t(0xdc), uint8_t(0xba));
        CallSlot<void>(face, 42, 0x00112233u);
        CallSlot<void>(face, 43, 3);  // SetStartSector
        CallSlot<void>(face, 44, 12); // SetCenterPadding
        CallSlot<void>(face, 45, 0);  // SetMouseDownConfirms
        CallSlot<void>(face, 46, 5, 6, 105, 206); // SetArea via +0xf8 thunk
        CallSlot<void>(face, 53, 48, 28);         // SetRadii

        FakeFont font;
        CallSlot<void>(face, 35, reinterpret_cast<cIGZFont *>(&font));
        sideLogs[side].push_back(CallSlot<void *>(face, 36) == &font ? 1u : 0u);

        cRZString titleIn("Pie Title"), titleOut;
        CallSlot<void>(face, 32, static_cast<const cIGZString *>(&titleIn));
        sideLogs[side].push_back(CallSlot<bool>(face, 33, static_cast<cIGZString *>(&titleOut)) ? 1u : 0u);
        sideLogs[side].push_back(HashBytes(titleOut.ToChar(), titleOut.Strlen()));

        sideLogs[side].push_back(std::bit_cast<Word>(CallSlot<float>(face, 14)));
        sideLogs[side].push_back(std::bit_cast<Word>(CallSlot<float>(face, 15)));
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 16)));
        sideLogs[side].push_back(CallSlot<uint32_t>(face, 19));
        sideLogs[side].push_back(CallSlot<uint32_t>(face, 21));
        sideLogs[side].push_back(CallSlot<bool>(face, 23) ? 1u : 0u);
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 24)));
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 25)));
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 26)));
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 27)));
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 28)));
        sideLogs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face, 29)));

        // SetCustomDraw refcount transitions (null->cd1->cd2->null).
        FakeCustomDraw cd1, cd2;
        cd1.mTag = 0x71u;
        cd2.mTag = 0x72u;
        sideLogs[side].push_back(CallSlot<bool>(face, 56, static_cast<cIGZWinPieMenuCustomDraw *>(&cd1)) ? 1u : 0u);
        sideLogs[side].push_back(CallSlot<bool>(face, 56, static_cast<cIGZWinPieMenuCustomDraw *>(&cd2)) ? 1u : 0u);
        sideLogs[side].push_back(CallSlot<bool>(face, 56, static_cast<cIGZWinPieMenuCustomDraw *>(nullptr)) ? 1u : 0u);
        sideLogs[side].push_back(cd1.mRefs);
        sideLogs[side].push_back(cd2.mRefs);

        // ClearItems (5).
        CallSlot<void>(face, 5);
        DumpMenu(sideLogs[side], menu, false);

        CallSlot<void *>(menu, 170, 1u);
        sideLogs[side].push_back(ctrl.mRefs);
        sideLogs[side].insert(sideLogs[side].end(), gLog.begin(), gLog.end());
    }
    SameLogs(ctx, sideLogs[0], sideLogs[1], "AccessorsAndItems");
}

// 4. Layout (0x96a9c6), UpdateLayoutAndArea (0x96b095), and HitTest (0x969b6a).
DIFF_TEST(WinPieMenu_LayoutAndHitTest, 0x96a9c6)
{
    // Also reaches: 0x96b095 (UpdateLayoutAndArea), 0x969b6a (HitTest).
    svcfx::Globals globals;
    PieStandIns standIns;
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x9696b2);

    static constexpr int kCounts[] = {0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 12};
    for (int ci = 0; ci < 11; ++ci) {
        const int itemCount = kCounts[ci];
        Log sideLogs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeWinMgr winMgr;
            globals.SetWord(0x10f50f8, std::bit_cast<uint32_t>(&winMgr));

            FakeFont font;
            FakeImage img;
            img.mWidth = (ci % 3 == 0) ? 1 : ((ci % 3 == 1) ? 30 : 18);
            img.mHeight = (ci % 3 == 0) ? 1 : ((ci % 3 == 1) ? 20 : 40);
            FakeCtrlMgr ctrlMgr;
            ctrlMgr.mFont = &font;
            ctrlMgr.mImage = &img;
            ScopedCtrlMgr ctrlScope(&ctrlMgr);

            void *mem = TestGameNew(cGZWinPieMenu::kSize);
            auto *menu = static_cast<cGZWinPieMenu *>((side == 0) ? origCtor(mem) : ::new (mem) cGZWinPieMenu());
            menu->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&winMgr);
            void *face = static_cast<uint8_t *>(mem) + 0xf8;
            menu->mFlags |= cGZWin::kFlagActivated;
            CallSlot<void>(face, 35, reinterpret_cast<cIGZFont *>(&font));
            if (ci != 0) {
                CallSlot<void>(face, 34, static_cast<cIGZLegacyImage *>(&img));
            }
            if (ci == 2) {
                CallSlot<void>(face, 17, 15); // pre-set mInnerRadius != 0
            }
            CallSlot<void>(face, 43, ci % 8); // vary mStartSector across all 8 values

            cRZString title("Center");
            CallSlot<void>(face, 32, static_cast<const cIGZString *>(&title));

            FakeCustomDraw cd;
            cd.mExpectedMenu = face;
            cd.mExpectedTitle = &menu->mTitle;
            cd.mMeasureTitle = (ci % 2 == 1);
            cd.mMeasureItem = (ci % 3 == 2);
            if (ci % 2 == 1 || ci % 3 == 2) {
                CallSlot<bool>(face, 56, static_cast<cIGZWinPieMenuCustomDraw *>(&cd));
            }

            FakeItemControl ctrl(0x63u, 36, 18);
            for (int i = 0; i < itemCount; ++i) {
                char buf[32];
                std::snprintf(buf, sizeof(buf), "Item_%d", i);
                cRZString s(buf);
                cIGZWinPieMenuItemControl *c = (i == 2 && itemCount >= 4) ? &ctrl : nullptr;
                CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&s), c);
                if (i == 1 && itemCount >= 3) {
                    CallSlot<void>(face, 13, i, false); // disabled item
                }
            }

            menu->mAnchorX = 200;
            menu->mAnchorY = 180;
            const bool updOk = CallSlot<bool>(face, 10); // UpdateLayoutAndArea -> calls Layout()
            sideLogs[side].push_back(updOk ? 1u : 0u);
            DumpMenu(sideLogs[side], menu, false);

            // HitTest probes: center (dist < 1), inside innerRadius, item bbox, sectors all around, outside outerRadius.
            const int32_t cx = menu->mOriginX;
            const int32_t cy = menu->mOriginY;
            const int32_t probes[][2] = {
                {cx, cy},
                {cx + 2, cy + 2},
                {cx + 50, cy},
                {cx - 50, cy},
                {cx, cy - 50},
                {cx, cy + 50},
                {cx + 35, cy - 35},
                {cx - 35, cy + 35},
                {cx + 200, cy},
            };
            for (int outerMode = 0; outerMode < 2; ++outerMode) {
                CallSlot<void>(face, 20, outerMode ? 80u : 0u);
                for (const auto &p : probes) {
                    const int32_t hit = CallSlot<int32_t>(face, 12, p[0], p[1]);
                    sideLogs[side].push_back(static_cast<Word>(hit));
                    sideLogs[side].push_back(std::bit_cast<Word>(menu->mLastDistance));
                    sideLogs[side].push_back(std::bit_cast<Word>(menu->mLastAngle));
                }
            }
            // HitTest with negative mStartSector to exercise the `sectorPos >= sectors` wrap-around loop.
            if (itemCount >= 4) {
                CallSlot<void>(face, 43, -4);
                CallSlot<void>(face, 20, 0u);
                const int32_t hitWrap = CallSlot<int32_t>(face, 12, cx + 50, cy + 50);
                sideLogs[side].push_back(static_cast<Word>(hitWrap));
                CallSlot<void>(face, 43, ci % 8);
            }
            // Direct bounding-box hits on each item (enabled & disabled).
            for (const auto &it : menu->mItems) {
                const int32_t hit = CallSlot<int32_t>(face, 12, it.mX + 1, it.mY + 1);
                sideLogs[side].push_back(static_cast<Word>(hit));
            }

            CallSlot<void *>(menu, 170, 1u);
            sideLogs[side].insert(sideLogs[side].end(), gLog.begin(), gLog.end());
        }
        if (!SameLogs(ctx, sideLogs[0], sideLogs[1], "LayoutAndHitTest")) {
            return;
        }
    }
}

// 5. Draw (0x96a38c), DrawRoundedRect (0x969e5d), DrawLabelBox (0x969d71).
DIFF_TEST(WinPieMenu_Draw, 0x96a38c)
{
    // Also reaches: 0x969e5d (DrawRoundedRect), 0x969d71 (DrawLabelBox).
    svcfx::Globals globals;
    PieStandIns standIns;
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x9696b2);

    for (uint32_t mode = 0; mode < 8; ++mode) {
        Log sideLogs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeWinMgr winMgr;
            globals.SetWord(0x10f50f8, std::bit_cast<uint32_t>(&winMgr));

            FakeFont font;
            FakeImage img;
            FakeDrawContext drawCtx;
            uint32_t fakeTargetBuf = 0xdeadbeefu;
            font.mExpectedBuffer = &fakeTargetBuf;

            void *mem = TestGameNew(cGZWinPieMenu::kSize);
            auto *menu = static_cast<cGZWinPieMenu *>((side == 0) ? origCtor(mem) : ::new (mem) cGZWinPieMenu());
            void *face = static_cast<uint8_t *>(mem) + 0xf8;
            menu->mFlags |= cGZWin::kFlagActivated;
            menu->mLocalArea[0] = 7;
            menu->mLocalArea[1] = 11;
            menu->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&drawCtx);
            menu->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&fakeTargetBuf);
            menu->mNormalTextColor = 0x00112233u;
            menu->mHighlightTextColor = 0x00445566u;
            menu->mTitleTextColor = 0x00778899u;
            menu->mBackgroundColor = 0x00aabbccu;
            CallSlot<void>(face, 35, reinterpret_cast<cIGZFont *>(&font));

            if ((mode & 1u) != 0) {
                CallSlot<void>(face, 34, static_cast<cIGZLegacyImage *>(&img));
            }
            if ((mode & 2u) != 0) {
                cRZString t("HeaderTitle");
                CallSlot<void>(face, 32, static_cast<const cIGZString *>(&t));
            }

            FakeItemControl ctrl(0x64u, 28, 16);
            cRZString s0("One"), s1("TwoLongTextItem123456"), s2("Disabled"), s3("Ctrl");
            CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&s0),
                           static_cast<cIGZWinPieMenuItemControl *>(nullptr));
            CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&s1),
                           static_cast<cIGZWinPieMenuItemControl *>(nullptr));
            CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&s2),
                           static_cast<cIGZWinPieMenuItemControl *>(nullptr));
            CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&s3),
                           static_cast<cIGZWinPieMenuItemControl *>(&ctrl));
            CallSlot<void>(face, 13, 2, false);

            CallSlot<bool>(face, 9); // Layout

            FakeCustomDraw cd;
            cd.mExpectedMenu = face;
            cd.mExpectedTitle = &menu->mTitle;
            cd.mExpectedItemsBase = menu->mItems.data();
            cd.mDrawTitle = (mode == 7);
            cd.mDrawItem = (mode == 5 || mode == 7);
            if ((mode & 4u) != 0) {
                CallSlot<bool>(face, 56, static_cast<cIGZWinPieMenuCustomDraw *>(&cd));
            }

            menu->mSelectedIndex = 1;
            menu->mUseTitleColorOnSelect = (mode % 2 == 1);

            const bool drawOk = CallSlot<bool>(menu, 101);
            sideLogs[side].push_back(drawOk ? 1u : 0u);

            CallSlot<void *>(menu, 170, 1u);
            sideLogs[side].insert(sideLogs[side].end(), gLog.begin(), gLog.end());
        }
        if (!SameLogs(ctx, sideLogs[0], sideLogs[1], "Draw")) {
            return;
        }
    }
}

// 6. Input handlers (OnKeyChar, OnKeyDown, OnMouseDown, OnMouseUp, OnMouseMove) & Popup/Modal lifecycle.
DIFF_TEST(WinPieMenu_InputAndPopup, 0x9698ef)
{
    // Also reaches: 0x96a135 (OnKeyChar), 0x96a168 (OnKeyDown), 0x96a1ca (OnMouseDown), 0x96a312 (OnMouseUp),
    // 0x96a220 (OnMouseMove), 0x96af99 (DoModalPopup), 0x96afd2 (StartPopup), 0x96b03e (RunModal),
    // 0x96b02c (FinishPopup), 0x96a0b9 (Hide), 0x96a075 (EndModal), 0x96a0ad (Close).
    svcfx::Globals globals;
    PieStandIns standIns;
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x9696b2);

    Log sideLogs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        FakeWinMgr winMgr;
        globals.SetWord(0x10f50f8, std::bit_cast<uint32_t>(&winMgr));

        FakeFont font;
        FakeWin parent;
        parent.mTag = 0x55u;
        parent.mWidth = 400;
        parent.mHeight = 300;

        void *mem = TestGameNew(cGZWinPieMenu::kSize);
        auto *menu = static_cast<cGZWinPieMenu *>((side == 0) ? origCtor(mem) : ::new (mem) cGZWinPieMenu());
        menu->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&winMgr);
        void *face = static_cast<uint8_t *>(mem) + 0xf8;
        gExpectedSelf = menu;
        winMgr.mExpectedWin = menu;
        menu->mFlags |= cGZWin::kFlagActivated;
        menu->mParent = reinterpret_cast<ifaces::cIGZWin *>(&parent);
        CallSlot<void>(face, 35, reinterpret_cast<cIGZFont *>(&font));

        FakeItemControl ctrl(0x65u, 24, 16);
        cRZString s0("North"), s1("South"), s2("Sub");
        CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&s0),
                       static_cast<cIGZWinPieMenuItemControl *>(nullptr));
        CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&s1),
                       static_cast<cIGZWinPieMenuItemControl *>(nullptr));
        CallSlot<bool>(face, 6, static_cast<const cIGZString *>(&s2),
                       static_cast<cIGZWinPieMenuItemControl *>(&ctrl));

        // 6a. DoModalPopup (unclamped, with previous capture, autoClose=1).
        uint32_t dummyCap = 1;
        winMgr.mCapture = &dummyCap;
        winMgr.mCursorX = 200;
        winMgr.mCursorY = 100;
        sideLogs[side].push_back(CallSlot<uint32_t>(face, 47, 200, 150, 0, 1));
        DumpMenu(sideLogs[side], menu);

        // 6b. StartPopup with no capture, clamped to top-left (x=0, y=0) & FinishPopup with autoClose=-1 and 0.
        winMgr.mCapture = nullptr;
        CallSlot<void>(face, 48, 0, 0, 1, -1);
        DumpMenu(sideLogs[side], menu);
        CallSlot<void>(face, 50); // mAutoClose < 0 -> no-op
        sideLogs[side].push_back(menu->mIsOpen ? 1u : 0u);
        menu->mAutoClose = 0;
        CallSlot<void>(face, 50); // mAutoClose == 0 -> calls Hide()
        sideLogs[side].push_back(menu->mIsOpen ? 1u : 0u);

        // 6c. Popup clamped to bottom-right (x=399, y=299).
        CallSlot<void>(face, 51, 399, 299, 0, 1);
        DumpMenu(sideLogs[side], menu);

        // 6d. EndModal when mIsModal=false (calls FinishPopup) vs mIsModal=true (calls SendInputEvent).
        menu->mIsModal = false;
        CallSlot<void>(face, 54, 2);
        DumpMenu(sideLogs[side], menu);
        menu->mIsModal = true;
        menu->mIsOpen = true;
        menu->mTrackingMouse = true;
        CallSlot<void>(face, 55); // Close -> EndModal(mSelectedIndex)
        DumpMenu(sideLogs[side], menu);

        // 6e. OnKeyChar (mUserData=0 and !=0, positive & high-bit char).
        menu->mUserData = 0;
        sideLogs[side].push_back(CallSlot<bool>(menu, 150, uint8_t('A')) ? 1u : 0u);
        menu->mUserData = 0x22220000u;
        sideLogs[side].push_back(CallSlot<bool>(menu, 150, uint8_t('Z')) ? 1u : 0u);
        sideLogs[side].push_back(CallSlot<bool>(menu, 150, uint8_t(0xe9)) ? 1u : 0u);

        // 6f. OnKeyDown (non-ESC and ESC, with mUserData != 0 and == 0).
        sideLogs[side].push_back(CallSlot<bool>(menu, 151, 0x41u, 0u) ? 1u : 0u);
        sideLogs[side].push_back(CallSlot<bool>(menu, 151, 0x1bu, 0u) ? 1u : 0u);
        menu->mUserData = 0;
        sideLogs[side].push_back(CallSlot<bool>(menu, 151, 0x41u, 0u) ? 1u : 0u);
        sideLogs[side].push_back(CallSlot<bool>(menu, 151, 0x1bu, 0u) ? 1u : 0u);

        // 6g. OnMouseMove / OnMouseDown / OnMouseUp across all branches.
        menu->mUserData = 0x33330000u;
        menu->mTrackingMouse = false;
        sideLogs[side].push_back(CallSlot<bool>(menu, 159, 10, 10, 0u) ? 1u : 0u);
        sideLogs[side].push_back(CallSlot<bool>(menu, 157, 10, 10, 0u) ? 1u : 0u);

        // Tracking active, clamped -> uses GetCursorPos, cancel outside outer radius.
        CallSlot<void>(face, 51, 200, 150, 0, 1);
        menu->mWasClamped = true;
        winMgr.mCursorX = 200;
        winMgr.mCursorY = 10;
        CallSlot<void>(face, 20, 60u); // mOuterRadius = 60
        CallSlot<void>(face, 22, 1u);  // mCancelOutsideOuterRadius = 1
        sideLogs[side].push_back(CallSlot<bool>(menu, 159, 0, 0, 0u) ? 1u : 0u);

        // OnMouseDown: clickToSelect=false -> moves & sets clickToSelect=true;
        // then clickToSelect=true with mMouseDownConfirms=0 -> moves;
        // then clickToSelect=true with mMouseDownConfirms=1 -> calls OnMouseUp.
        menu->mTrackingMouse = true;
        menu->mWasClamped = false;
        menu->mClickToSelect = false;
        menu->mUseTitleColorOnSelect = true;
        CallSlot<void>(face, 22, 0u);
        sideLogs[side].push_back(CallSlot<bool>(menu, 155, menu->mOriginX + 5, menu->mOriginY, 0u) ? 1u : 0u);
        CallSlot<void>(face, 45, 0); // mMouseDownConfirms = 0
        sideLogs[side].push_back(CallSlot<bool>(menu, 155, menu->mOriginX + 40, menu->mOriginY, 0u) ? 1u : 0u);
        CallSlot<void>(face, 45, 1); // mMouseDownConfirms = 1
        sideLogs[side].push_back(CallSlot<bool>(menu, 155, menu->mOriginX + 40, menu->mOriginY, 0u) ? 1u : 0u);

        // OnMouseUp: clickToSelect=false, clamped=false, inside/at innerRadius -> sets clickToSelect=true;
        // then clickToSelect=false, clamped=false, outside innerRadius -> confirms!
        menu->mTrackingMouse = true;
        menu->mClickToSelect = false;
        menu->mWasClamped = false;
        sideLogs[side].push_back(CallSlot<bool>(menu, 157, menu->mOriginX + 1, menu->mOriginY, 0u) ? 1u : 0u);
        menu->mClickToSelect = false;
        menu->mWasClamped = false;
        sideLogs[side].push_back(
            CallSlot<bool>(menu, 157, menu->mOriginX + menu->mInnerRadius, menu->mOriginY, 0u) ? 1u : 0u);
        menu->mClickToSelect = false;
        menu->mWasClamped = false;
        sideLogs[side].push_back(CallSlot<bool>(menu, 157, menu->mOriginX + 40, menu->mOriginY, 0u) ? 1u : 0u);

        // OnMouseUp with mWasClamped=true and clickToSelect=false -> sets clickToSelect=true, clears mWasClamped.
        menu->mTrackingMouse = true;
        menu->mClickToSelect = false;
        menu->mWasClamped = true;
        winMgr.mCursorX = menu->mMenuLeft + menu->mOriginX + 40;
        winMgr.mCursorY = menu->mMenuTop + menu->mOriginY;
        sideLogs[side].push_back(CallSlot<bool>(menu, 157, 0, 0, 0u) ? 1u : 0u);
        DumpMenu(sideLogs[side], menu);

        CallSlot<void *>(menu, 170, 1u);
        sideLogs[side].insert(sideLogs[side].end(), gLog.begin(), gLog.end());
    }
    SameLogs(ctx, sideLogs[0], sideLogs[1], "InputAndPopup");
}
