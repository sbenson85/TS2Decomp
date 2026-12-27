// Differential tests for cTSWinListBox (src/ui/cTSWinListBox.h / .cpp) and its cWinListBoxRow helpers
// (src/ui/cWinListBoxRow.h): whole standalone-shape class:
//   - cITSWinListBox +0 (vtable 0xe88730, 63 slots), cGZWin +4 (vtable 0xe88830, 173 slots), sizeof 0x1a4.
//
// Covered RVAs (all verified through our vtables, factory, and helper calls):
//   Lifecycle & COM: 0xb689b0 Create, 0xb66da0 ctor, 0xb67420 dtor, 0xb67a60 deleting dtor (thunk 0xb67a4e),
//     0xb697c0 QueryInterface (thunk 0xb697f5).
//   cITSWinListBox slots: 0xb6a9e0 SetVisibleRowCount, 0xb6a3b0 SetRowHeight, 0xb6a160 SetFont,
//     0xb6a800 SetTransparentBackground, 0xb69f30 SetBackgroundImage, 0xb6a740 SetHorizontalMargin,
//     0xb6a780 SetVerticalMargin, 0x5ccb00 GetVisibleRowCount (folded), 0x6f6de0 GetRowHeight (folded),
//     0xb67ac0 AddColumn, 0xb69370 GetColumnCount, 0xb69840 ClearColumns, 0xb6a040 SetColumnWidth,
//     0xb69380 GetColumnWidth, 0xb6a010 SetColumnAlignment, 0xb69530 GetRowCount, 0xb680f0 AddImageRow,
//     0xb67ea0 AddTextRowWithColors, 0xb67e70 AddTextRow, 0xb68480 AddImageCell, 0xb68360 AddTextCellWithColors,
//     0xb68330 AddTextCell, 0xb69860 ClearRows, 0xb699b0 RemoveRow, 0xb6a380 SetRowEnabled,
//     0xb6a350 SetRowTextColors, 0xb69540 GetRowKey, 0xb694e0 FindRowByKey, 0xb69410 GetCellText,
//     0xb693d0 GetCellImage, 0xb69450 GetCellData, 0xb6a200 SetCellText, 0xb6a1c0 SetCellImage,
//     0xb6a250 SetCellData, 0xb6a330 SetMultiSelect, 0x1e4da0 SetMaxSelections (folded),
//     0x1dff80 GetMaxSelections (folded), 0xb6a430 SelectRow, 0xb69760 IsSelectionEmpty,
//     0xb69590 GetFirstSelectedRow, 0xb695b0 GetFirstSelectedRowKey, 0xb68640 ClearSelection,
//     0xb695e0 GetSelectedRows, 0xb6a1a0 SetDefaultTextColor, 0xb6a3e0 SetSelectedBgColor,
//     0xb69eb0 SetHoverBgColor, 0xb69ef0 SetNormalBgColor, 0xb69e70 SetDisabledBgColor, 0xb6a850 SetScrollbar,
//     0xb69db0 ScrollUp, 0xb69cd0 ScrollDown, 0xb68630 CanScrollUp, 0xb68600 CanScrollDown,
//     0xb69d50 ScrollToRow, 0xb6a7b0 SetTopRow, 0x6f6dd0 GetTopRow (folded), 0xb68690 ClearSortCriteria,
//     0xb6aae0 Sort, 0xb68590 AddSortCriterion.
//   cGZWin overrides: 0xb686b0 DoMessage, 0xb696e0 Activate, 0xb6aa00 Teardown, 0xb69dd0 SetArea,
//     0xb68e00 Draw, 0xb68a20 OnKeyDown, 0xb68da0 OnMouseWheel, 0x1477b0 OnCommand (folded).
//   cTSWinListBox internal helpers: 0xb69720 FindSelectedRow, 0xb69770 PlayListBoxSound,
//     0xb69800 UpdateWindowHeight, 0xb69d10 SetTopRowAndSync, 0xb6ab00 SortRows, 0xb6adc0 LayoutVisibleRows,
//     0xb6ae50 UpdateScrollbar, 0xb67770 RowComparator::operator().
//   cWinListBoxRow helpers: 0xb67280 Cell::Cell, 0xb67150 Cell::Cell(const Cell &), 0xb687f0 ClipCellText,
//     0xb67b60 AddTextCell, 0xb67d20 AddImageCell, 0xb693b0 GetCellCount, 0xb69640 GetCellText,
//     0xb69490 GetCellImage, 0xb69690 GetCellData, 0xb6a620 SetCellText, 0xb6a2c0 SetCellImage,
//     0xb6a810 SetCellData, 0xb69c10 SetColumnWidth, 0xb6a3c0 SetSelected, 0xb69580 IsSelected,
//     0xb6a2a0 SetEnabled, 0xb69f70 SetTextColors, 0xb6a400 SetSelectedBgColor, 0xb69ed0 SetHoverBgColor,
//     0xb69f10 SetNormalBgColor, 0xb69e90 SetDisabledBgColor.
//
// Narrowings (documented per docs/verification.md):
//   - Constructor tests (0xb66da0) skip comparing mDefaultFont (+0x14c) when cIGZWinCtrlMgr is null, because
//     0xb66da0 leaves +0x14c uninitialised while ours zero-initialises it (DEVIATION(init)).
//   - Cell default constructor tests (0xb67280) skip comparing fields 0xb67280 leaves uninitialised
//     (mUnidentified44, mFourStateImage, mFont, mColumnWidth, mAlignment); ours zero-initialises them (DEVIATION(init)).
//   - Destructor tests assume non-throwing Release() on counted members.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/GZCOM.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZWinScrollbar2.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgrStub.h"
#include "misc/UtilitiesE.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSWinListBox.h"
#include "ui/cWinListBoxRow.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

const vtpair::Entry kListBoxVtPairs[] = {
    {"cTSWinListBox", cTSWinListBox::kVTable, &cTSWinListBox::OwnFaceVTable},
    {"cTSWinListBox+4", cTSWinListBox::kWinVTable, &cTSWinListBox::OwnVTable},
};
REGISTER_VT_PAIRS(kListBoxVtPairs);

constexpr uint32_t kGfxCell = 0x10f51a4;
constexpr uint32_t kMgrCell = 0x10f51ac;
constexpr uint32_t kCtrlMgrCell = 0x10f51b0;
constexpr uint32_t kSoundCell = 0x10f51b4;
constexpr uint32_t kFrameworkCell = 0x10c9378;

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
    void *const p = ::operator new(size);
    std::memset(p, 0xc5, size);
    return p;
}

void __cdecl TestGameDelete(void *p, uint32_t /*size*/)
{
    ::operator delete(p);
}

void __cdecl TestGameFree(void *p)
{
    ::operator delete(p);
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

uint32_t HashStr(const char *s, uint32_t len)
{
    uint32_t h = 2166136261u;
    if (s) {
        for (uint32_t i = 0; i < len; ++i) {
            h = (h ^ static_cast<uint8_t>(s[i])) * 16777619u;
        }
    }
    return h;
}

uint32_t HashStr(const cRZString &s) { return HashStr(s.ToChar(), s.Strlen()); }

bool SameLogs(difftest::Context &ctx, const Log &a, const Log &b, const char *label, uint32_t step)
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
    ctx.Fail("%s (step=%u): log mismatch at %zu (orig len=%zu ours len=%zu; orig=0x%x ours=0x%x)", label, step, first,
             a.size(), b.size(), first < a.size() ? a[first] : 0u, first < b.size() ? b[first] : 0u);
    return false;
}

// ---- Recording fakes ----

struct FakeBuffer final : public cIGZBuffer {
    uint32_t mTag = 1;
    uint32_t mRefs = 1;
    bool mLockBltOk = true;
    bool mLockFillOk = true;
    cGZRect mBounds{1, 2, 101, 52};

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
    bool Init(uint32_t, uint32_t, uint32_t, uint32_t) override { return false; }
    bool Shutdown() override { return false; }
    bool Uninitialize() override { return false; }
    bool Lock(uint32_t flags) override
    {
        const bool ok = (flags == cTSWinListBox::kLockBlt) ? mLockBltOk : mLockFillOk;
        Emit(0x106, mTag, flags, ok ? 1u : 0u);
        return ok;
    }
    bool Unlock(uint32_t flags) override
    {
        Emit(0x107, mTag, flags);
        return true;
    }
    bool IsLocked() override { return false; }
    uint32_t GetWidth() override { return static_cast<uint32_t>(mBounds.right - mBounds.left); }
    uint32_t GetHeight() override { return static_cast<uint32_t>(mBounds.bottom - mBounds.top); }
    cGZRect GetBounds() override { return mBounds; }
    const cGZRect *GetBoundsPtr() override
    {
        Emit(0x10c, mTag);
        return &mBounds;
    }
    uint32_t GetMemoryUsage() override { return 0; }
    cGZColorType GetColorType() override { return {}; }
    cGZColorType GetNativeColorType() override { return {}; }
    uint32_t GetBitsPerPixel() override { return 32; }
    uint32_t GetBytesPerPixel() override { return 4; }
    bool Fill(uint32_t, const cGZRect *) override { return false; }
    bool FillCoords(uint32_t, int32_t, int32_t, int32_t, int32_t, const cGZRect *) override { return false; }
    bool FillRect(uint32_t value, const cGZRect *rect, const cGZRect *clip) override
    {
        Emit(0x114, mTag, value, clip ? 1u : 0u);
        Emit(0x115, static_cast<Word>(rect->left), static_cast<Word>(rect->top), static_cast<Word>(rect->right),
             static_cast<Word>(rect->bottom));
        return true;
    }
    uint32_t GetPixel(uint32_t, uint32_t) override { return 0; }
    void SetPixel(uint32_t, uint32_t, uint32_t) override {}
    void SetTransparency(uint32_t) override {}
    bool GetTransparency() override { return false; }
    bool IsPixelTransparent(uint32_t, uint32_t) override { return false; }
    bool GetTransparentColor(uint32_t *) override { return false; }
    void RemoveTransparency() override {}
    bool DrawLine(int32_t, int32_t, int32_t, int32_t, uint32_t, int32_t) override { return false; }
    bool Blt(cIGZBuffer *src, const cGZRect *srcRect, const cGZRect *dst, const cGZRect *clip) override
    {
        const Word srcTag = src ? static_cast<FakeBuffer *>(src)->mTag : 0u;
        Emit(0x11d, mTag, srcTag, clip ? 1u : 0u);
        Emit(0x11e, static_cast<Word>(srcRect->left), static_cast<Word>(srcRect->top),
             static_cast<Word>(srcRect->right), static_cast<Word>(srcRect->bottom));
        Emit(0x11f, static_cast<Word>(dst->left), static_cast<Word>(dst->top), static_cast<Word>(dst->right),
             static_cast<Word>(dst->bottom));
        return true;
    }
    uint32_t ConvertRGBValueToNative(uint8_t r, uint8_t g, uint8_t b) override
    {
        return (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b;
    }
    bool ConvertNativeValueToRGB(uint32_t, uint8_t *, uint8_t *, uint8_t *) override { return false; }
    uint32_t ConvertRGBAValueToNative(uint8_t, uint8_t, uint8_t, uint8_t) override { return 0; }
    bool ConvertNativeValueToRGBA(uint32_t, uint8_t *, uint8_t *, uint8_t *, uint8_t *) override { return false; }
    void *GetColorSurfaceBits() override { return nullptr; }
    uint32_t GetColorSurfaceStride() override { return 0; }
    uint32_t GetChangeCounter() override { return 0; }
    cIGZUnknown *GetHardwareCache() override { return nullptr; }
    bool SetHardwareCache(cIGZUnknown *) override { return false; }
    bool IsReady() override { return true; }
};

struct FakeLegacyImage final : public cIGZUnknown {
    uint32_t mTag = 10;
    uint32_t mRefs = 1;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++mRefs;
        Emit(0x151, mTag, mRefs);
        return mRefs;
    }
    uint32_t Release() override
    {
        --mRefs;
        Emit(0x152, mTag, mRefs);
        return mRefs;
    }
};

struct FakeFont {
    void **vptr = nullptr;
    uint32_t mTag = 20;
    int32_t mLineSpacing = 18;
    int32_t mFitThreshold = 80; // FitRect succeeds when maxW >= mFitThreshold

    static int32_t __fastcall GetLineSpacing(FakeFont *self, void *)
    {
        Emit(0x223, self->mTag, static_cast<Word>(self->mLineSpacing));
        return self->mLineSpacing;
    }
    static bool __fastcall FitRect(FakeFont *self, void *, const void *text, uint32_t len, cGZRect *rect, int32_t lineW,
                                   int32_t maxW, int32_t maxH)
    {
        const bool ok = (maxW >= self->mFitThreshold);
        Emit(0x22e, self->mTag, len, HashStr(static_cast<const char *>(text), len), ok ? 1u : 0u);
        Emit(0x22f, static_cast<Word>(lineW), static_cast<Word>(maxW), static_cast<Word>(maxH),
             static_cast<Word>(rect->left | rect->top | rect->right | rect->bottom));
        return ok;
    }
    static uint32_t __fastcall ClipText(FakeFont *self, void *, cIGZString *text, const cIGZString *suffix,
                                        const cGZRect *rect, bool wrap)
    {
        const uint32_t origLen = text->Strlen();
        Emit(0x233, self->mTag, origLen, suffix ? HashStr(suffix->ToChar(), suffix->Strlen()) : 0u, wrap ? 1u : 0u);
        Emit(0x234, static_cast<Word>(rect->left), static_cast<Word>(rect->top), static_cast<Word>(rect->right),
             static_cast<Word>(rect->bottom));
        std::string clipped(text->ToChar(), origLen > 3 ? 3 : origLen);
        if (suffix) {
            clipped.append(suffix->ToChar(), suffix->Strlen());
        }
        text->FromChar(clipped.c_str(), static_cast<uint32_t>(clipped.size()));
        return origLen;
    }

    static void **Table()
    {
        static void *slots[66]{};
        static bool init = false;
        if (!init) {
            slots[35] = reinterpret_cast<void *>(&GetLineSpacing);
            slots[46] = reinterpret_cast<void *>(&FitRect);
            slots[51] = reinterpret_cast<void *>(&ClipText);
            init = true;
        }
        return slots;
    }
    FakeFont() : vptr(Table()) {}
};

struct FakeCtrlMgr {
    void **vptr = nullptr;
    uint32_t mRefs = 1;
    FakeFont *mDefaultFont = nullptr;
    cRZString mEllipsis{"~~"};

    static uint32_t __fastcall AddRef(FakeCtrlMgr *self, void *)
    {
        ++self->mRefs;
        Emit(0x301, self->mRefs);
        return self->mRefs;
    }
    static uint32_t __fastcall Release(FakeCtrlMgr *self, void *)
    {
        --self->mRefs;
        Emit(0x302, self->mRefs);
        return self->mRefs;
    }
    static void *__fastcall GetFont(FakeCtrlMgr *self, void *, uint32_t id)
    {
        Emit(0x305, id, self->mDefaultFont ? self->mDefaultFont->mTag : 0u);
        return self->mDefaultFont;
    }
    static void *__fastcall GetUnidentified8C(FakeCtrlMgr *self, void *, uint32_t id)
    {
        Emit(0x323, id);
        return &self->mEllipsis;
    }

    static void **Table()
    {
        static void *slots[43]{};
        static bool init = false;
        if (!init) {
            slots[1] = reinterpret_cast<void *>(&AddRef);
            slots[2] = reinterpret_cast<void *>(&Release);
            slots[5] = reinterpret_cast<void *>(&GetFont);
            slots[35] = reinterpret_cast<void *>(&GetUnidentified8C);
            init = true;
        }
        return slots;
    }
    FakeCtrlMgr() : vptr(Table()) {}
};

struct FakeFramework {
    void **vptr = nullptr;
    FakeCtrlMgr *mCtrlMgr = nullptr;

    static bool __fastcall GetSystemService(FakeFramework *self, void *, uint32_t serviceId, uint32_t iid, void **out)
    {
        Emit(0x355, serviceId, iid, self->mCtrlMgr ? 1u : 0u);
        if (serviceId == cGZWinCtrlMgr::kServiceId && iid == cIGZWinCtrlMgr::kIid && self->mCtrlMgr) {
            self->mCtrlMgr->mRefs++;
            *out = self->mCtrlMgr;
            return true;
        }
        *out = nullptr;
        return false;
    }

    static void **Table()
    {
        static void *slots[16]{};
        static bool init = false;
        if (!init) {
            slots[5] = reinterpret_cast<void *>(&GetSystemService);
            init = true;
        }
        return slots;
    }
    FakeFramework() : vptr(Table()) {}
};

struct FakeSndSys {
    void **vptr = nullptr;

    static bool __fastcall PostEvent(FakeSndSys *, void *, uint32_t type, uint32_t d1, uint32_t d2, uint32_t d3,
                                     uint32_t d4)
    {
        Emit(0x38b, type, d1, d2, d3 | d4);
        return true;
    }

    static void **Table()
    {
        static void *slots[16]{};
        static bool init = false;
        if (!init) {
            slots[11] = reinterpret_cast<void *>(&PostEvent);
            init = true;
        }
        return slots;
    }
    FakeSndSys() : vptr(Table()) {}
};

struct FakeGraphicSystem {
    void **vptr = nullptr;
    uint32_t mNativeMask = 0xb0000000u;

    static uint32_t __fastcall ConvertRGBToNative(FakeGraphicSystem *self, void *, uint8_t r, uint8_t g, uint8_t b)
    {
        const uint32_t res = self->mNativeMask | (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b;
        Emit(0x3a2, r, g, b, res);
        return res;
    }

    static void **Table()
    {
        static void *slots[40]{};
        static bool init = false;
        if (!init) {
            slots[34] = reinterpret_cast<void *>(&ConvertRGBToNative);
            init = true;
        }
        return slots;
    }
    FakeGraphicSystem() : vptr(Table()) {}
};

// Minimal fake cGZWin for scrollbar's window face and parent window.
// Derives from cGZWin (not just cIGZWinStub) because cGZWin's tree walks (Hide/Teardown/SetActiveChain)
// legitimately downcast children in mChildren to cGZWin* (e.g., LockChildren).
struct FakeWin : public cGZWin {
    uint32_t mTag = 50;
    uint32_t mRefs = 1;
    int32_t mFakeWidth = 16;
    int32_t mFakeHeight = 100;

    FakeWin() : cGZWin(nullptr, nullptr)
    {
        mFlags = cGZWin::kFlagVisible | cGZWin::kFlagEnabled;
        mArea[0] = 0;
        mArea[1] = 0;
        mArea[2] = 16;
        mArea[3] = 100;
        mScreenArea[2] = 16;
        mScreenArea[3] = 100;
        mLocalArea[2] = 16;
        mLocalArea[3] = 100;
    }

    uint32_t AddRef() override
    {
        ++mRefs;
        Emit(0x401, mTag, mRefs);
        return mRefs;
    }
    uint32_t Release() override
    {
        --mRefs;
        Emit(0x402, mTag, mRefs);
        return mRefs;
    }
    bool Activate() override
    {
        mFlags |= cGZWin::kFlagActivated;
        Emit(0x404, mTag);
        return true;
    }
    bool Teardown() override
    {
        mFlags &= ~cGZWin::kFlagActivated;
        Emit(0x405, mTag);
        return true;
    }
    bool AttachWinMgr(ifaces::cIGZWinMgr *mgr) override
    {
        Emit(0x407, mTag, mgr ? 1u : 0u);
        return true;
    }
    bool SetKeyboard(cIGZKeyboard *kb) override
    {
        Emit(0x409, mTag, kb ? 1u : 0u);
        return true;
    }
    bool SetParent(ifaces::cIGZWin *parent) override
    {
        mParent = parent;
        Emit(0x40c, mTag, parent ? 1u : 0u);
        return true;
    }
    bool RemoveChild(ifaces::cIGZWin *child) override
    {
        Emit(0x414, mTag, child ? 1u : 0u);
        return true;
    }
    int32_t GetWidth() override
    {
        Emit(0x431, mTag, static_cast<Word>(mFakeWidth));
        return mFakeWidth;
    }
    int32_t GetHeight() override { return mFakeHeight; }
    void SetHeight(int32_t h) override
    {
        mFakeHeight = h;
        mArea[3] = mArea[1] + h;
        Emit(0x43d, mTag, static_cast<Word>(h));
    }
    void MoveTo(int32_t x, int32_t y) override { Emit(0x442, mTag, static_cast<Word>(x), static_cast<Word>(y)); }
    void SetID(uint32_t id) override
    {
        mID = id;
        Emit(0x44f, mTag, id);
    }
    uint32_t SetFlag(uint32_t flag, uint32_t set) override
    {
        if (set != 0) {
            mFlags |= flag;
        } else {
            mFlags &= ~flag;
        }
        Emit(0x453, mTag, flag, set ? 1u : 0u);
        return 1u;
    }
    void SetVisible(uint32_t visible) override { Emit(0x454, mTag, visible & 0xffu); }
    void Hide() override { Emit(0x455, mTag); }
    void SetNeedsRedraw() override { Emit(0x468, mTag); }
    void Invalidate() override { Emit(0x469, mTag); }
    void UpdateClipInTree() override { Emit(0x46d, mTag); }
    void UpdateLocalAreaInTree() override { Emit(0x46f, mTag); }
    bool SetActiveChain(bool active) override
    {
        Emit(0x471, mTag, active ? 1u : 0u);
        return true;
    }
};

struct FakeScrollbar final : public cIGZWinScrollbar2 {
    uint32_t mTag = 60;
    uint32_t mRefs = 1;
    FakeWin mWin;
    int32_t mValue = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++mRefs;
        Emit(0x501, mTag, mRefs);
        return mRefs;
    }
    uint32_t Release() override
    {
        --mRefs;
        Emit(0x502, mTag, mRefs);
        return mRefs;
    }
    cIGZWin *GetWindow() override
    {
        Emit(0x503, mTag);
        return reinterpret_cast<cIGZWin *>(&mWin);
    }
    bool SetVertical(uint32_t v) override
    {
        Emit(0x504, mTag, v);
        return true;
    }
    bool GetVertical(uint32_t *v) override
    {
        *v = 1;
        return true;
    }
    bool SetValue(int32_t val, bool notify) override
    {
        mValue = val;
        Emit(0x506, mTag, static_cast<Word>(val), notify ? 1u : 0u);
        return true;
    }
    bool GetValue(int32_t *val) override
    {
        *val = mValue;
        return true;
    }
    int32_t Value() override
    {
        Emit(0x508, mTag, static_cast<Word>(mValue));
        return mValue;
    }
    bool SetMinValue(int32_t val, bool notify) override
    {
        Emit(0x509, mTag, static_cast<Word>(val), notify ? 1u : 0u);
        return true;
    }
    bool GetMinValue(int32_t *) override { return true; }
    bool SetMaxValue(int32_t val, bool notify) override
    {
        Emit(0x50b, mTag, static_cast<Word>(val), notify ? 1u : 0u);
        return true;
    }
    bool GetMaxValue(int32_t *) override { return true; }
    bool SetVisibleRange(int32_t val, bool notify) override
    {
        Emit(0x50d, mTag, static_cast<Word>(val), notify ? 1u : 0u);
        return true;
    }
    bool GetVisibleRange(int32_t *) override { return true; }
    bool SetPageOverlap(int32_t) override { return true; }
    bool GetPageOverlap(int32_t *) override { return true; }
    bool SetIncrement(int32_t) override { return true; }
    bool GetIncrement(int32_t *) override { return true; }
    bool SetArrowsImage(cIGZLegacyImage *img) override
    {
        Emit(0x513, mTag, img ? reinterpret_cast<FakeLegacyImage *>(img)->mTag : 0u);
        return true;
    }
    cIGZLegacyImage *GetArrowsImage() override { return nullptr; }
    bool SetContainerImage(cIGZLegacyImage *img) override
    {
        Emit(0x515, mTag, img ? reinterpret_cast<FakeLegacyImage *>(img)->mTag : 0u);
        return true;
    }
    cIGZLegacyImage *GetContainerImage() override { return nullptr; }
    bool SetThumbImage(cIGZLegacyImage *img) override
    {
        Emit(0x517, mTag, img ? reinterpret_cast<FakeLegacyImage *>(img)->mTag : 0u);
        return true;
    }
    cIGZLegacyImage *GetThumbImage() override { return nullptr; }
    bool GetMinSize(int32_t *) override { return true; }
};

struct FakeCOM {
    void **vptr = nullptr;
    FakeScrollbar *mScrollbar = nullptr;

    static uint32_t __fastcall GetClassObject(FakeCOM *self, void *, uint32_t clsid, uint32_t iid, void **out)
    {
        Emit(0x603, clsid, iid, self->mScrollbar ? 1u : 0u);
        if (clsid == cTSWinListBox::kScrollbarClassId && iid == cIGZWinScrollbar2::kIID && self->mScrollbar) {
            self->mScrollbar->AddRef();
            *out = self->mScrollbar;
            return 1u;
        }
        *out = nullptr;
        return 0u;
    }

    static void **Table()
    {
        static void *slots[16]{};
        static bool init = false;
        if (!init) {
            slots[3] = reinterpret_cast<void *>(&GetClassObject);
            init = true;
        }
        return slots;
    }
    FakeCOM() : vptr(Table()) {}
};

FakeCOM *gActiveCOM = nullptr;
cIGZCOM *FakeGZCOM() { return reinterpret_cast<cIGZCOM *>(gActiveCOM); }

bool __cdecl FakePostWindowMessageWords(cIGZWin *win, uint32_t id, uint32_t a, uint32_t b, uint32_t c)
{
    const Word wTag = win ? reinterpret_cast<FakeWin *>(win)->mTag : 0u;
    Emit(0x700, wTag, id, a, b);
    Emit(0x701, c);
    return true;
}

struct FakeWinMgr : public ifaces::cIGZWinMgrStub<FakeWinMgr> {
    bool mRegisterOk = true;
    bool mAllowChildRegister = true;
    void *mLastSentTarget = nullptr;

    [[noreturn]] void Unasked(const char *iface, const char *slot) const
    {
        std::fprintf(stderr, "FakeWinMgr: unexpected call %s::%s\n", iface, slot);
        std::fflush(stderr);
        std::abort();
    }

    bool RegisterWindow(void *win) override
    {
        Emit(0x812, win ? 1u : 0u);
        return mRegisterOk;
    }
    bool UnregisterWindow(void *win) override
    {
        Emit(0x813, win ? 1u : 0u);
        return true;
    }
    bool IsWindowRegistered(void *win) override { return win != nullptr && mAllowChildRegister; }
    bool DestroyWindow(void *win) override
    {
        Emit(0x815, win ? 1u : 0u);
        if (win) {
            auto *const w = static_cast<ifaces::cIGZWin *>(win);
            w->AddRef();
            w->Teardown();
            if (auto *const parent = static_cast<ifaces::cIGZWin *>(w->GetParent())) {
                parent->RemoveChild(win);
            }
            w->Release();
        }
        return true;
    }
    void OnWindowRemoved(void *win) override { Emit(0x814, win ? 1u : 0u); }
    void *GetKeyboard() override { return nullptr; }
    void *GetFocus() override { return nullptr; }
    void *SetFocus(void *) override { return nullptr; }
    void *GetCapture() override { return nullptr; }
    bool ReleaseCapture(void *) override { return true; }
    void *GetMouseOverWindow() override { return nullptr; }
    bool SetMouseOverWindow(void *) override { return true; }
    void RemoveTimerWindow(void *) override {}
    void RemoveMessageHook(void *) override {}
    bool SendWinMessage(void *target, uint32_t msg, uint32_t p1, uint32_t p2, uint32_t p3) override
    {
        Emit(0x81f, target ? 1u : 0u, msg, p1, p2);
        Emit(0x820, p3);
        return true;
    }
    bool SendWinMessageStruct(void *target, void *msg) override
    {
        const auto *w = static_cast<const uint32_t *>(msg);
        Emit(0x821, target ? 1u : 0u, w[0], w[1], w[2]);
        Emit(0x822, w[3]);
        return true;
    }
    void PostWinMessage(void *target, uint32_t msg, uint32_t p1, uint32_t p2, uint32_t p3) override
    {
        Emit(0x823, target ? 1u : 0u, msg, p1, p2);
        Emit(0x824, p3);
    }
    void PostWinMessageStruct(void *target, void *msg) override
    {
        const auto *w = static_cast<const uint32_t *>(msg);
        Emit(0x825, target ? 1u : 0u, w[0], w[1], w[2]);
        Emit(0x826, w[3]);
    }
};

// GameHeap patches the original binary's CRT operator new/delete so containers and rows cross cleanly.
struct GameHeap {
    shape::CodePatch news{0x824632, shape::CodeOf(&TestGameNew)};
    shape::CodePatch newArr{0x8252b1, shape::CodeOf(&TestGameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&TestGameDelete)};
    shape::CodePatch frees{0x6c4b50, shape::CodeOf(&TestGameFree)};
};

void DumpListBoxState(Log &out, const cTSWinListBox *lb, bool includeDefaultFont)
{
    out.push_back(vtpair::ToGame(ReadWord(lb, 0)));
    out.push_back(vtpair::ToGame(ReadWord(lb, 4)));
    out.push_back(lb->mRefCount);
    out.push_back(lb->mID);
    out.push_back(lb->mFlags);
    out.push_back(static_cast<Word>(lb->mArea[0]));
    out.push_back(static_cast<Word>(lb->mArea[1]));
    out.push_back(static_cast<Word>(lb->mArea[2]));
    out.push_back(static_cast<Word>(lb->mArea[3]));
    out.push_back(lb->mNeedsRedraw ? 1u : 0u);
    out.push_back(static_cast<Word>(lb->mRows.size()));
    for (const auto &r : lb->mRows) {
        out.push_back(r ? 1u : 0u);
        if (r) {
            out.push_back(vtpair::ToGame(ReadWord(r.Get(), 0)));
            out.push_back(r->mID);
            out.push_back(r->mRowKey);
            out.push_back(r->mCellsWidth);
            out.push_back(r->mSelected ? 1u : 0u);
            out.push_back(r->mDisabled ? 1u : 0u);
            out.push_back(r->mDrawSelectedBg ? 1u : 0u);
            out.push_back(r->mDrawHoveredBg ? 1u : 0u);
            out.push_back(r->mDrawNormalBg ? 1u : 0u);
            out.push_back(r->mDrawDisabledBg ? 1u : 0u);
            out.push_back(r->mHoverBgColor);
            out.push_back(r->mDisabledBgColor);
            out.push_back(r->mNormalBgColor);
            out.push_back(r->mBackgroundColor);
            out.push_back(static_cast<Word>(r->mArea[0]));
            out.push_back(static_cast<Word>(r->mArea[1]));
            out.push_back(static_cast<Word>(r->mArea[2]));
            out.push_back(static_cast<Word>(r->mArea[3]));
            out.push_back(r->mFlags & cGZWin::kFlagVisible);
            out.push_back(static_cast<Word>(r->mCells.size()));
            for (const cWinListBoxRow::Cell &c : r->mCells) {
                out.push_back(HashStr(c.mText));
                out.push_back(HashStr(c.mUnidentified20));
                out.push_back(c.mImage ? static_cast<FakeBuffer *>(c.mImage)->mTag : 0u);
                out.push_back(c.mUnidentified44);
                out.push_back(c.mFourStateImage ? 1u : 0u);
                out.push_back(c.mFont ? reinterpret_cast<FakeFont *>(c.mFont)->mTag : 0u);
                out.push_back(c.mColumnWidth);
                for (int k = 0; k < 4; ++k) {
                    out.push_back(c.mTextColors[k]);
                }
                out.push_back(c.mAlignment);
            }
        }
    }
    out.push_back(static_cast<Word>(lb->mColumns.size()));
    for (const auto &col : lb->mColumns) {
        out.push_back(col.mWidth);
        out.push_back(col.mAlignment);
    }
    out.push_back(lb->mScrollbar ? 1u : 0u);
    out.push_back(lb->mScrollbarContainerImage ? reinterpret_cast<FakeLegacyImage *>(lb->mScrollbarContainerImage.Get())->mTag : 0u);
    out.push_back(lb->mScrollbarArrowsImage ? reinterpret_cast<FakeLegacyImage *>(lb->mScrollbarArrowsImage.Get())->mTag : 0u);
    out.push_back(lb->mScrollbarThumbImage ? reinterpret_cast<FakeLegacyImage *>(lb->mScrollbarThumbImage.Get())->mTag : 0u);
    out.push_back(static_cast<Word>(lb->mScrollbarPadding));
    out.push_back(lb->mVisibleRowCount);
    out.push_back(lb->mTopRow);
    out.push_back(lb->mRowHeight);
    out.push_back(lb->mMultiSelect ? 1u : 0u);
    out.push_back(lb->mMaxSelections);
    out.push_back(static_cast<Word>(lb->mSelectedRows.size()));
    for (int32_t idx : lb->mSelectedRows) {
        out.push_back(static_cast<Word>(idx));
    }
    out.push_back(lb->mMultiSelectRequiresModifier ? 1u : 0u);
    out.push_back(lb->mEnableAutoScrollbar ? 1u : 0u);
    out.push_back(lb->mAlwaysShowScrollbar ? 1u : 0u);
    out.push_back(lb->mTransparentBg ? 1u : 0u);
    if (includeDefaultFont) {
        out.push_back(lb->mDefaultFont ? reinterpret_cast<FakeFont *>(lb->mDefaultFont)->mTag : 0u);
    }
    out.push_back(lb->mBackgroundImage ? static_cast<FakeBuffer *>(lb->mBackgroundImage.Get())->mTag : 0u);
    out.push_back(lb->mBackgroundImageTiled ? 1u : 0u);
    out.push_back(static_cast<Word>(lb->mHorizontalMargin));
    out.push_back(static_cast<Word>(lb->mVerticalMargin));
    out.push_back(lb->mUseSelectedBgColor ? 1u : 0u);
    out.push_back(lb->mSelectedBgColor);
    out.push_back(lb->mUseHoverBgColor ? 1u : 0u);
    out.push_back(lb->mUseNormalBgColor ? 1u : 0u);
    out.push_back(lb->mUseDisabledBgColor ? 1u : 0u);
    out.push_back(lb->mHoverBgColor);
    out.push_back(lb->mDisabledBgColor);
    out.push_back(lb->mNormalBgColor);
    for (int k = 0; k < 4; ++k) {
        out.push_back(lb->mDefaultTextColors[k]);
    }
    out.push_back(lb->mLayoutDirty ? 1u : 0u);
    out.push_back(static_cast<Word>(lb->mSortCriteria.size()));
    for (const auto &sc : lb->mSortCriteria) {
        out.push_back(sc.mColumn);
        out.push_back(sc.mAscending ? 1u : 0u);
        out.push_back(sc.mCompare ? 1u : 0u);
    }
    out.push_back(lb->mSortDirty ? 1u : 0u);
    out.push_back(static_cast<Word>(lb->mKeyToRowIndex.size()));
    for (const auto &kv : lb->mKeyToRowIndex) {
        out.push_back(kv.first);
        out.push_back(kv.second);
    }
}

cTSWinListBox *ConstructBox(difftest::Context &ctx, int side, void *mem)
{
    if (side == 0) {
        return ctx.Original<cTSWinListBox *(__thiscall *)(void *)>(0xb66da0)(mem);
    }
    return ::new (mem) cTSWinListBox();
}

cTSWinListBox *CreateBox(difftest::Context &ctx, int side)
{
    if (side == 0) {
        return static_cast<cTSWinListBox *>(ctx.Original<void *(__cdecl *)()>(0xb689b0)());
    }
    return static_cast<cTSWinListBox *>(cTSWinListBox::Create());
}

void DestroyBox(void *winFace, uint32_t flags) { CallSlot<void *>(winFace, 170, flags); }

// Custom sort comparator used by SortLayoutAndDraw tests.
int8_t __cdecl CustomCellDataCompare(uint32_t dataA, uint32_t dataB, uint32_t keyA, uint32_t keyB, bool ascending)
{
    Emit(0x950, dataA, dataB, keyA, keyB | (ascending ? 0x80000000u : 0u));
    int8_t diff = 0;
    if (dataA < dataB) {
        diff = -1;
    } else if (dataA > dataB) {
        diff = 1;
    } else if (keyA < keyB) {
        diff = -1;
    } else if (keyA > keyB) {
        diff = 1;
    }
    return ascending ? diff : static_cast<int8_t>(-diff);
}

int8_t __cdecl AlwaysEqualCompare(uint32_t dataA, uint32_t dataB, uint32_t, uint32_t, bool)
{
    Emit(0x951, dataA, dataB);
    return 0;
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// 1. Lifecycle, Factory, Destructor, Deleting Destructor, QueryInterface, Activate, Teardown, Simple Setters.
// Covers: 0xb689b0, 0xb66da0, 0xb67420, 0xb67a60 (thunk 0xb67a4e), 0xb697c0 (thunk 0xb697f5),
//         0xb696e0, 0xb6aa00, 0x1477b0, 0xb6a9e0, 0xb6a3b0, 0xb6a160, 0xb6a800, 0xb69f30,
//         0xb6a740, 0xb6a780, 0xb69800, 0x5ccb00, 0x6f6de0, 0x1e4da0, 0x1dff80, 0x6f6dd0,
//         0xb6a1a0, 0xb6a3e0, 0xb69eb0, 0xb69ef0, 0xb69e70.
DIFF_TEST(ui_win_list_box_LifecycleAndSettings, 0xb66da0)
{
    svcfx::Globals globals;
    GameHeap heap;
    shape::StandIn comStandIn(0x1ae18d, &GZCOM, &FakeGZCOM);
    shape::StandIn postStandIn(0xb6dfe0, &PostWindowMessageWords, &FakePostWindowMessageWords);

    const uint32_t iids[] = {
        0x00000001u, // cIGZUnknown
        cIGZMessageTarget::kIid,
        cIGZWin::kIid,
        cITSWinListBox::kIid,
        0x12345678u,
    };

    // Test constructor with: (0) null framework, (1) framework returning null ctrlMgr, (2) framework returning ctrlMgr+font.
    for (uint32_t ctorMode = 0; ctorMode < 3; ++ctorMode) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeWinMgr winMgr;
            FakeFont defaultFont;
            defaultFont.mTag = 21;
            defaultFont.mLineSpacing = 22;
            FakeCtrlMgr ctrlMgr;
            ctrlMgr.mDefaultFont = &defaultFont;
            FakeFramework fw;
            fw.mCtrlMgr = (ctorMode == 2) ? &ctrlMgr : nullptr;
            FakeCOM com;
            gActiveCOM = &com;

            FakeGraphicSystem gfx;
        globals.Set(kGfxCell, &gfx);
        globals.Set(kMgrCell, &winMgr);
            globals.Set(kCtrlMgrCell, nullptr);
            globals.Set(kSoundCell, nullptr);
            globals.Set(kFrameworkCell, (ctorMode == 0) ? nullptr : &fw);

            cTSWinListBox *lb = nullptr;
            void *rawMem = nullptr;
            if (ctorMode == 2) {
                lb = CreateBox(ctx, side);
            } else {
                rawMem = TestGameNew(cTSWinListBox::kSize);
                lb = ConstructBox(ctx, side, rawMem);
            }
            void *const face0 = lb;
            void *const face4 = static_cast<uint8_t *>(face0) + 4;

            DumpListBoxState(logs[side], lb, ctorMode == 2);

            // AsIGZWin (slot 3), AddRef/Release, OnCommand (+4 slot 165, 0x1477b0).
            void *const asWin = CallSlot<void *>(face0, 3);
            logs[side].push_back(asWin == face4 ? 1u : 0u);
            logs[side].push_back(CallSlot<uint32_t>(face0, 1)); // AddRef -> 1
            logs[side].push_back(CallSlot<uint32_t>(face0, 1)); // AddRef -> 2
            logs[side].push_back(CallSlot<uint32_t>(face0, 2)); // Release -> 1
            logs[side].push_back(CallSlot<bool>(face4, 165, 0x11u, 0x22u) ? 1u : 0u);

            // QueryInterface on both +0 and +4 faces, including null out-pointer.
            for (int f = 0; f < 2; ++f) {
                void *const face = (f == 0) ? face0 : face4;
                logs[side].push_back(CallSlot<bool>(face, 0, cITSWinListBox::kIid, static_cast<void **>(nullptr)) ? 1u : 0u);
                for (uint32_t iid : iids) {
                    void *out = reinterpret_cast<void *>(0xdeadbeefu);
                    const bool ok = CallSlot<bool>(face, 0, iid, &out);
                    const intptr_t off = ok ? (reinterpret_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(face0)) : -1;
                    logs[side].push_back(ok ? 1u : 0u);
                    logs[side].push_back(static_cast<Word>(off));
                }
            }

            // Exercise all simple getters/setters in both inactive and active states.
            FakeFont altFont;
            altFont.mTag = 22;
            altFont.mLineSpacing = 17;
            FakeBuffer bgA, bgB;
            bgA.mTag = 11;
            bgB.mTag = 12;

            for (int actPass = 0; actPass < 2; ++actPass) {
                if (actPass == 1) {
                    logs[side].push_back(CallSlot<bool>(face4, 4) ? 1u : 0u); // Activate (first time)
                    logs[side].push_back(CallSlot<bool>(face4, 4) ? 1u : 0u); // Activate (already active)
                }
                logs[side].push_back(CallSlot<bool>(face0, 6, &altFont) ? 1u : 0u);   // SetFont (non-null)
                logs[side].push_back(CallSlot<uint32_t>(face0, 12));                  // GetRowHeight (0x6f6de0)
                logs[side].push_back(CallSlot<bool>(face0, 6, nullptr) ? 1u : 0u);    // SetFont (null)
                logs[side].push_back(CallSlot<uint32_t>(face0, 12));                  // GetRowHeight == 0
                logs[side].push_back(CallSlot<bool>(face0, 5, 20u) ? 1u : 0u);        // SetRowHeight
                logs[side].push_back(CallSlot<bool>(face0, 4, 5u) ? 1u : 0u);         // SetVisibleRowCount
                logs[side].push_back(static_cast<Word>(lb->mArea[3] - lb->mArea[1])); // height after UpdateWindowHeight
                logs[side].push_back(CallSlot<uint32_t>(face0, 11));                  // GetVisibleRowCount (0x5ccb00)
                logs[side].push_back(CallSlot<bool>(face0, 7, actPass != 0) ? 1u : 0u); // SetTransparentBackground

                // SetHorizontalMargin / SetVerticalMargin (changed and unchanged; observe Invalidate via mNeedsRedraw).
                lb->mNeedsRedraw = false;
                CallSlot<void>(face0, 9, 6 + actPass * 4);
                logs[side].push_back(lb->mNeedsRedraw ? 1u : 0u);
                lb->mNeedsRedraw = false;
                CallSlot<void>(face0, 9, 6 + actPass * 4);
                logs[side].push_back(lb->mNeedsRedraw ? 1u : 0u);
                lb->mNeedsRedraw = false;
                CallSlot<void>(face0, 10, 3 + actPass * 2);
                logs[side].push_back(lb->mNeedsRedraw ? 1u : 0u);
                lb->mNeedsRedraw = false;
                CallSlot<void>(face0, 10, 3 + actPass * 2);
                logs[side].push_back(lb->mNeedsRedraw ? 1u : 0u);

                // SetBackgroundImage (null -> bgA -> bgA -> bgB -> null, tiled false/true).
                CallSlot<void>(face0, 8, &bgA, false);
                CallSlot<void>(face0, 8, &bgA, true);
                CallSlot<void>(face0, 8, &bgB, false);
                if (actPass == 0) {
                    CallSlot<void>(face0, 8, nullptr, true);
                }
            }

            // Default text colors (states 0..4, including OOB 4) and row bg colors (true then false so false must keep prior color).
            for (uint32_t st = 0; st <= 4; ++st) {
                CallSlot<void>(face0, 47, st, 0xff112230u + st);
            }
            CallSlot<void>(face0, 48, 0xff101010u, true);
            CallSlot<void>(face0, 48, 0xff202020u, false);
            logs[side].push_back(lb->mSelectedBgColor);
            CallSlot<void>(face0, 48, 0xff222222u, true);
            CallSlot<void>(face0, 49, 0xff303030u, true);
            CallSlot<void>(face0, 49, 0xff404040u, false);
            logs[side].push_back(lb->mHoverBgColor);
            CallSlot<void>(face0, 49, 0xff444444u, true);
            CallSlot<void>(face0, 50, 0xff505050u, true);
            CallSlot<void>(face0, 50, 0xff606060u, false);
            logs[side].push_back(lb->mNormalBgColor);
            CallSlot<void>(face0, 50, 0xff666666u, true);
            CallSlot<void>(face0, 51, 0xff707070u, true);
            CallSlot<void>(face0, 51, 0xff808080u, false);
            logs[side].push_back(lb->mDisabledBgColor);
            CallSlot<void>(face0, 51, 0xff888888u, true);

            // MaxSelections (folded 0x1e4da0 / 0x1dff80) and TopRow getter (0x6f6dd0).
            CallSlot<void>(face0, 39, 7u);
            logs[side].push_back(CallSlot<uint32_t>(face0, 40));
            logs[side].push_back(CallSlot<uint32_t>(face0, 59));

            // Populate containers + scrollbar/images so Teardown and destructor exercise full populated cleanup.
            FakeScrollbar sb;
            sb.mTag = 61;
            sb.mWin.mTag = 51;
            sb.mWin.mFakeWidth = 14;
            FakeLegacyImage imgA, imgC, imgT;
            imgA.mTag = 13;
            imgC.mTag = 14;
            imgT.mTag = 15;
            com.mScrollbar = &sb;
            CallSlot<void>(face4, 60, 200); // SetWidth
            CallSlot<bool>(face0, 13, 80u); // AddColumn
            CallSlot<void>(face0, 52, true, true, &imgA, &imgC, &imgT, 4);
            cRZString rowTxt("PopulatedLifetimeRowTextExceedingSSO");
            CallSlot<bool>(face0, 22, &rowTxt, &altFont, 99u, 777u);
            CallSlot<bool>(face0, 41, 0, true, false, false);
            CallSlot<void>(face0, 62, 0u, true, nullptr);

            // Teardown: test both activated (ctorMode != 1) and deactivated (ctorMode == 1) paths.
            if (ctorMode == 1) {
                lb->mFlags &= ~cGZWin::kFlagActivated;
            }
            logs[side].push_back(CallSlot<bool>(face4, 5) ? 1u : 0u);
            DumpListBoxState(logs[side], lb, true);

            // Deleting destructor: flags=1 for heap Create(), flags=0 for placement ctor.
            gLog.reserve(gLog.size() + 1024);
            difftest::FreeRecorder rec;
            DestroyBox(face4, (ctorMode == 2) ? 1u : 0u);
            rec.Stop();
            const bool deleted = rec.Freed(lb);
            logs[side].push_back(deleted ? 1u : 0u);
            if (!deleted) {
                TestGameDelete(rawMem, cTSWinListBox::kSize);
            }
            logs[side].push_back(bgA.mRefs);
            logs[side].push_back(bgB.mRefs);
            logs[side].push_back(sb.mRefs);
            logs[side].push_back(imgA.mRefs);
            logs[side].push_back(imgC.mRefs);
            logs[side].push_back(imgT.mRefs);
            logs[side].push_back(ctrlMgr.mRefs);
            logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
            gActiveCOM = nullptr;
        }
        ++ctx.cases;
        if (!SameLogs(ctx, logs[0], logs[1], "LifecycleAndSettings", ctorMode)) {
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 2. Columns, Rows, Cells, Reallocation, ClipCellText, Cell ctors, RemoveRow, ClearRows.
// Covers: 0xb67ac0, 0xb69370, 0xb69840, 0xb6a040, 0xb69380, 0xb6a010, 0xb69530,
//         0xb680f0, 0xb67ea0, 0xb67e70, 0xb68480, 0xb68360, 0xb68330, 0xb69860, 0xb699b0,
//         0xb6a380, 0xb6a350, 0xb69540, 0xb694e0, 0xb69410, 0xb693d0, 0xb69450,
//         0xb6a200, 0xb6a1c0, 0xb6a250, 0xb687f0, 0xb67280, 0xb67150, 0xb67b60, 0xb67d20,
//         0xb693b0, 0xb69640, 0xb69490, 0xb69690, 0xb6a620, 0xb6a2c0, 0xb6a810, 0xb69c10,
//         0xb6a2a0, 0xb69f70, 0xb6a400, 0xb69ed0, 0xb69f10, 0xb69e90.
DIFF_TEST(ui_win_list_box_RowsCellsAndClipping, 0xb67ea0)
{
    svcfx::Globals globals;
    GameHeap heap;
    shape::StandIn comStandIn(0x1ae18d, &GZCOM, &FakeGZCOM);
    shape::StandIn postStandIn(0xb6dfe0, &PostWindowMessageWords, &FakePostWindowMessageWords);

    // Part A: Direct Cell::Cell (0xb67280), Cell::Cell(const Cell&) (0xb67150), ClipCellText (0xb687f0).
    {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeFont font;
            font.mTag = 30;
            font.mLineSpacing = 15;
            font.mFitThreshold = 50;
            FakeCtrlMgr ctrlMgr;
            ctrlMgr.mEllipsis.FromChar("..", 2);
            FakeBuffer img;
            img.mTag = 31;

            // ClipCellText: null font, maxWidth==0, FitRect ok, FitRect fail (ctrlMgr null vs non-null).
            const cRZString longInput("ABCDEFGHIJKLMNOPQRSTUVWX");
            for (int mode = 0; mode < 5; ++mode) {
                globals.Set(kCtrlMgrCell, (mode == 4) ? &ctrlMgr : nullptr);
                cIGZFont *f = (mode == 0) ? nullptr : reinterpret_cast<cIGZFont *>(&font);
                const uint32_t maxW = (mode == 1) ? 0u : ((mode == 2) ? 60u : 30u);
                cRZString res;
                if (side == 0) {
                    using ClipFn = cRZString *(__stdcall *)(cRZString *, cIGZFont *, const cRZString *, uint32_t);
                    alignas(8) uint8_t buf[sizeof(cRZString)];
                    auto *p = ctx.Original<ClipFn>(0xb687f0)(reinterpret_cast<cRZString *>(buf), f, &longInput, maxW);
                    res.mString = p->mString;
                    p->~cRZString();
                } else {
                    const cRZString tmp = cWinListBoxRow::ClipCellText(f, longInput, maxW);
                    res.mString = tmp.mString;
                }
                logs[side].push_back(res.Strlen());
                logs[side].push_back(HashStr(res));
            }

            // Cell default ctor (0xb67280) + copy ctor (0xb67150) with null and non-null image + heap strings.
            for (int withImg = 0; withImg < 2; ++withImg) {
                alignas(8) uint8_t mem1[sizeof(cWinListBoxRow::Cell)];
                alignas(8) uint8_t mem2[sizeof(cWinListBoxRow::Cell)];
                std::memset(mem1, 0xaa, sizeof(mem1));
                std::memset(mem2, 0xbb, sizeof(mem2));
                auto *c1 = (side == 0) ? ctx.Original<cWinListBoxRow::Cell *(__thiscall *)(void *)>(0xb67280)(mem1)
                                       : ::new (mem1) cWinListBoxRow::Cell();
                logs[side].push_back(c1->mText.Strlen());
                logs[side].push_back(c1->mUnidentified20.Strlen());
                logs[side].push_back(c1->mImage == nullptr ? 1u : 0u);
                for (int k = 0; k < 4; ++k) {
                    logs[side].push_back(c1->mTextColors[k]);
                }
                c1->mText.FromChar("HeapDisplayStringOver15Chars!", 29);
                c1->mUnidentified20.FromChar("HeapFullStringOver15CharsToo!", 29);
                c1->mImage = withImg ? &img : nullptr;
                if (withImg) {
                    img.AddRef();
                }
                c1->mUnidentified44 = 0x12345678u;
                c1->mFourStateImage = (withImg != 0);
                c1->mFont = reinterpret_cast<cIGZFont *>(&font);
                c1->mColumnWidth = 42;
                c1->mAlignment = 2;

                auto *c2 =
                    (side == 0)
                        ? ctx.Original<cWinListBoxRow::Cell *(__thiscall *)(void *, const cWinListBoxRow::Cell *)>(
                              0xb67150)(mem2, c1)
                        : ::new (mem2) cWinListBoxRow::Cell(*c1);
                logs[side].push_back(HashStr(c2->mText));
                logs[side].push_back(HashStr(c2->mUnidentified20));
                logs[side].push_back(c2->mImage ? static_cast<FakeBuffer *>(c2->mImage)->mTag : 0u);
                logs[side].push_back(c2->mUnidentified44);
                logs[side].push_back(c2->mFourStateImage ? 1u : 0u);
                logs[side].push_back(c2->mColumnWidth);
                logs[side].push_back(c2->mAlignment);
                for (int k = 0; k < 4; ++k) {
                    logs[side].push_back(c2->mTextColors[k]);
                }
                c2->~Cell();
                c1->~Cell();
            }
            logs[side].push_back(img.mRefs);
            logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
        }
        ++ctx.cases;
        if (!SameLogs(ctx, logs[0], logs[1], "CellAndClipCellText", 0)) {
            return;
        }
    }

    // Part B: Full column / row / cell / resize / remove / clear workflow.
    {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeWinMgr winMgr;
            FakeFont defFont, customFont;
            defFont.mTag = 40;
            defFont.mLineSpacing = 16;
            defFont.mFitThreshold = 70;
            customFont.mTag = 41;
            customFont.mLineSpacing = 14;
            customFont.mFitThreshold = 40;
            FakeCtrlMgr ctrlMgr;
            ctrlMgr.mDefaultFont = &defFont;
            FakeFramework fw;
            fw.mCtrlMgr = &ctrlMgr;
            FakeCOM com;
            FakeScrollbar sb;
            sb.mTag = 62;
            sb.mWin.mTag = 52;
            sb.mWin.mFakeWidth = 12;
            com.mScrollbar = &sb;
            gActiveCOM = &com;
            FakeBuffer img1, img2;
            img1.mTag = 71;
            img2.mTag = 72;
            FakeWin parentWin;
            parentWin.mTag = 90;

            FakeGraphicSystem gfx;
        globals.Set(kGfxCell, &gfx);
        globals.Set(kMgrCell, &winMgr);
            globals.Set(kCtrlMgrCell, &ctrlMgr);
            globals.Set(kSoundCell, nullptr);
            globals.Set(kFrameworkCell, &fw);

            cTSWinListBox *const lb = CreateBox(ctx, side);
            void *const face0 = lb;
            void *const face4 = static_cast<uint8_t *>(face0) + 4;
            lb->mParent = reinterpret_cast<ifaces::cIGZWin *>(&parentWin);
            lb->mID = 0x55aa11u;

            CallSlot<void>(face4, 60, 260); // SetWidth(260)
            CallSlot<bool>(face0, 4, 2u);   // SetVisibleRowCount(2)
            CallSlot<bool>(face0, 5, 16u);  // SetRowHeight(16)
            CallSlot<void>(face0, 9, 5);    // SetHorizontalMargin(5) -> usable width 250

            // Adding rows with 0 columns fails.
            cRZString s0("FirstCellLongString123456");
            logs[side].push_back(CallSlot<bool>(face0, 22, &s0, nullptr, 1u, 100u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 20, &img1, 1u, 100u, false) ? 1u : 0u);

            // AddColumn: 4 columns that fit (50+60+40+50 = 200 <= 250), plus one that overflows only when margin*2 is counted (52 -> 252 > 250, <= 255).
            logs[side].push_back(CallSlot<bool>(face0, 13, 50u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 13, 60u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 13, 40u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 13, 50u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 13, 52u) ? 1u : 0u); // fails (200 + 52 + 10 > 260)
            logs[side].push_back(CallSlot<uint32_t>(face0, 14));            // GetColumnCount == 4
            logs[side].push_back(CallSlot<uint32_t>(face0, 17, 1u));        // GetColumnWidth(1) == 60
            logs[side].push_back(CallSlot<uint32_t>(face0, 17, 9u));        // GetColumnWidth(OOB) == 0
            logs[side].push_back(CallSlot<bool>(face0, 18, 0u, 1u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 18, 1u, 2u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 18, 9u, 1u) ? 1u : 0u); // OOB

            // Configure all 4 row background color flags so AddTextRow/AddImageRow propagate them.
            CallSlot<void>(face0, 48, 0xff112233u, true);
            CallSlot<void>(face0, 49, 0xff445566u, true);
            CallSlot<void>(face0, 50, 0xff778899u, true);
            CallSlot<void>(face0, 51, 0xffaabbccu, true);

            // InsertChild failure on AddTextRow and AddImageRow (via unregistered child).
            winMgr.mAllowChildRegister = false;
            logs[side].push_back(CallSlot<bool>(face0, 22, &s0, &customFont, 10u, 1001u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 20, &img1, 11u, 1002u, true) ? 1u : 0u);
            winMgr.mAllowChildRegister = true;

            // AddTextCell / AddImageCell width-overflow failure inside AddTextRow / AddImageRow (after InsertChild succeeds).
            CallSlot<void>(face0, 9, 120); // usable width = 260 - 240 = 20 < col0(50)
            logs[side].push_back(CallSlot<bool>(face0, 22, &s0, &customFont, 10u, 1003u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 20, &img1, 11u, 1004u, true) ? 1u : 0u);
            CallSlot<void>(face0, 9, 5); // restore usable width = 250

            // Add 5 rows (text default colors, text custom colors, image 4-state, key==0, key!=0) to trigger scrollbar + vector growth.
            const uint32_t customColors[4] = {0xff010203u, 0xff040506u, 0xff070809u, 0xff0a0b0cu};
            cRZString s1("Short");
            cRZString s2("SecondRowLongTextForClipping");
            cRZString s3("CellTwo");
            cRZString s4("CellThreeLongString");
            logs[side].push_back(CallSlot<bool>(face0, 22, &s0, nullptr, 10u, 101u) ? 1u : 0u);          // row 0 (text, def font)
            logs[side].push_back(CallSlot<bool>(face0, 21, &s2, customColors, &customFont, 20u, 0u) ? 1u : 0u); // row 1 (key 0)
            logs[side].push_back(CallSlot<bool>(face0, 20, &img1, 30u, 103u, true) ? 1u : 0u);           // row 2 (image, triggers scrollbar)
            logs[side].push_back(CallSlot<bool>(face0, 22, &s1, &customFont, 40u, 104u) ? 1u : 0u);      // row 3 (with scrollbar)
            logs[side].push_back(CallSlot<bool>(face0, 20, nullptr, 50u, 105u, false) ? 1u : 0u);        // row 4 (null image, with scrollbar)
            logs[side].push_back(CallSlot<uint32_t>(face0, 19));                                         // GetRowCount == 5

            // AddImageCell / AddTextCell / AddTextCellWithColors on row 0 across all 4 columns + overflow + OOB row.
            logs[side].push_back(CallSlot<bool>(face0, 25, 0u, &s3, nullptr, 11u) ? 1u : 0u);                   // col 1
            lb->mSortDirty = false;
            logs[side].push_back(CallSlot<bool>(face0, 23, 0u, &img2, 12u, false) ? 1u : 0u);                   // col 2
            logs[side].push_back(lb->mSortDirty ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 24, 0u, &s4, customColors, &customFont, 13u) ? 1u : 0u); // col 3
            logs[side].push_back(CallSlot<bool>(face0, 25, 0u, &s3, nullptr, 14u) ? 1u : 0u);                   // col 4 == full -> false
            logs[side].push_back(CallSlot<bool>(face0, 23, 0u, &img2, 15u, false) ? 1u : 0u);                   // col 4 == full -> false
            logs[side].push_back(CallSlot<bool>(face0, 25, 99u, &s3, nullptr, 14u) ? 1u : 0u);                  // OOB row -> false
            logs[side].push_back(CallSlot<bool>(face0, 23, 99u, &img2, 15u, false) ? 1u : 0u);                  // OOB row -> false

            // Width overflow inside cWinListBoxRow::AddTextCell / AddImageCell (shrink row 3 width below col1 width).
            lb->mRows[3]->mArea[2] = lb->mRows[3]->mArea[0] + 55; // used=50, col1=60 -> 110 > 55 -> fails
            logs[side].push_back(CallSlot<bool>(face0, 25, 3u, &s3, nullptr, 41u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 23, 3u, &img1, 42u, false) ? 1u : 0u);

            // SetColumnWidth: OOB col, overflow width, valid width (re-clips text cells & skips null-font image cells).
            logs[side].push_back(CallSlot<bool>(face0, 16, 9u, 30u) ? 1u : 0u);   // OOB col
            logs[side].push_back(CallSlot<bool>(face0, 16, 0u, 200u) ? 1u : 0u);  // 200+60+40+50=350 > 250
            logs[side].push_back(CallSlot<bool>(face0, 16, 0u, 65u) ? 1u : 0u);   // valid (65 < defFont.mFitThreshold=70 -> triggers ClipCellText)
            logs[side].push_back(CallSlot<bool>(face0, 16, 2u, 45u) ? 1u : 0u);   // valid -> row 0 col 2 is image, others have <3 cells

            // Row/cell getters and setters (valid & OOB row/col).
            uint32_t outKey = 0, outIdx = 0, outData = 0;
            cIGZBuffer *outImg = nullptr;
            cRZString outTxt;
            logs[side].push_back(CallSlot<bool>(face0, 30, 0u, &outKey) ? 1u : 0u);
            logs[side].push_back(outKey);
            logs[side].push_back(CallSlot<bool>(face0, 30, 99u, &outKey) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 31, 103u, &outIdx) ? 1u : 0u);
            logs[side].push_back(outIdx);
            logs[side].push_back(CallSlot<bool>(face0, 31, 9999u, &outIdx) ? 1u : 0u);

            logs[side].push_back(CallSlot<bool>(face0, 32, 0u, 0u, &outTxt) ? 1u : 0u);
            logs[side].push_back(HashStr(outTxt));
            logs[side].push_back(CallSlot<bool>(face0, 32, 0u, 9u, &outTxt) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 32, 9u, 0u, &outTxt) ? 1u : 0u);

            logs[side].push_back(CallSlot<bool>(face0, 33, 0u, 2u, &outImg) ? 1u : 0u);
            logs[side].push_back(outImg ? static_cast<FakeBuffer *>(outImg)->mTag : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 33, 0u, 9u, &outImg) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 33, 9u, 0u, &outImg) ? 1u : 0u);

            logs[side].push_back(CallSlot<bool>(face0, 34, 0u, 3u, &outData) ? 1u : 0u);
            logs[side].push_back(outData);
            logs[side].push_back(CallSlot<bool>(face0, 34, 0u, 9u, &outData) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 34, 9u, 0u, &outData) ? 1u : 0u);

            cRZString updatedTxt("UpdatedLongCellTextValue!");
            lb->mSortDirty = false;
            logs[side].push_back(CallSlot<bool>(face0, 35, 0u, 0u, &updatedTxt) ? 1u : 0u);
            logs[side].push_back(lb->mSortDirty ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 35, 0u, 9u, &updatedTxt) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 35, 9u, 0u, &updatedTxt) ? 1u : 0u);

            // SetCellImage: img2 -> img2 (same), img2 -> img1 (replace), img1 -> nullptr (clear), OOB col/row.
            logs[side].push_back(CallSlot<bool>(face0, 36, 0u, 2u, &img2) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 36, 0u, 2u, &img1) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 36, 0u, 2u, nullptr) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 36, 0u, 9u, &img1) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 36, 9u, 0u, &img1) ? 1u : 0u);

            lb->mSortDirty = false;
            logs[side].push_back(CallSlot<bool>(face0, 37, 0u, 1u, 0x7788u) ? 1u : 0u);
            logs[side].push_back(lb->mSortDirty ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 37, 0u, 9u, 0x7788u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 37, 9u, 0u, 0x7788u) ? 1u : 0u);

            // SetRowEnabled & SetRowTextColors (valid + OOB).
            logs[side].push_back(CallSlot<bool>(face0, 28, 0u, false) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 28, 0u, true) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 28, 9u, false) ? 1u : 0u);
            const uint32_t newRowColors[4] = {0xffaaaaaa, 0xffbbbbbb, 0xffcccccc, 0xffdddddd};
            logs[side].push_back(CallSlot<bool>(face0, 29, 0u, newRowColors) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 29, 9u, newRowColors) ? 1u : 0u);

            DumpListBoxState(logs[side], lb, true);

            // RemoveRow: OOB, middle row when mTopRow >= count - visible (clamps mTopRow), then remove down to <= visible (resets mTopRow=0).
            lb->mTopRow = 3; // count=5, visible=2 -> remove row 1 -> count=4, 4-2=2 <= 3 -> mTopRow becomes 2
            logs[side].push_back(CallSlot<bool>(face0, 27, 99u) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 27, 1u) ? 1u : 0u);
            logs[side].push_back(lb->mTopRow);
            for (const auto &r : lb->mRows) {
                logs[side].push_back(r->mID); // observe renumbering of shifted rows
            }
            logs[side].push_back(CallSlot<bool>(face0, 27, 0u) ? 1u : 0u); // count=3, mTopRow=2 >= 1 -> 1
            logs[side].push_back(lb->mTopRow);
            logs[side].push_back(CallSlot<bool>(face0, 27, 0u) ? 1u : 0u); // count=2 <= visible(2) -> mTopRow=0
            logs[side].push_back(lb->mTopRow);

            // ClearRows (both sendSelectionMessage=false and true) + ClearColumns (populated and already empty).
            logs[side].push_back(CallSlot<bool>(face0, 26, true) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face0, 26, false) ? 1u : 0u);
            CallSlot<void>(face0, 15);
            CallSlot<void>(face0, 15);

            DumpListBoxState(logs[side], lb, true);
            DestroyBox(face4, 1u);
            logs[side].push_back(img1.mRefs);
            logs[side].push_back(img2.mRefs);
            logs[side].push_back(sb.mRefs);
            logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
            gActiveCOM = nullptr;
        }
        ++ctx.cases;
        if (!SameLogs(ctx, logs[0], logs[1], "RowsCellsAndResize", 1)) {
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 3. Selection, Scrolling, Scrollbar Management, SetArea, DoMessage, OnKeyDown, OnMouseWheel.
// Covers: 0xb6a330, 0xb6a430, 0xb69760, 0xb69590, 0xb695b0, 0xb68640, 0xb695e0, 0xb6a850,
//         0xb69db0, 0xb69cd0, 0xb68630, 0xb68600, 0xb69d50, 0xb6a7b0, 0xb69dd0, 0xb686b0,
//         0xb68a20, 0xb68da0, 0xb69720, 0xb69770, 0xb69d10, 0xb6ae50, 0xb6a3c0, 0xb69580.
DIFF_TEST(ui_win_list_box_SelectionScrollAndInput, 0xb6a430)
{
    svcfx::Globals globals;
    GameHeap heap;
    shape::StandIn comStandIn(0x1ae18d, &GZCOM, &FakeGZCOM);
    shape::StandIn postStandIn(0xb6dfe0, &PostWindowMessageWords, &FakePostWindowMessageWords);

    // Part A: Selection, scrolling, SetScrollbar, UpdateScrollbar, SetArea, PlayListBoxSound.
    {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeWinMgr winMgr;
            FakeSndSys sndSys;
            FakeCOM com;
            FakeScrollbar sb;
            sb.mTag = 63;
            sb.mWin.mTag = 53;
            sb.mWin.mFakeWidth = 16;
            FakeLegacyImage imgA, imgC, imgT;
            imgA.mTag = 81;
            imgC.mTag = 82;
            imgT.mTag = 83;
            FakeWin parentWin;
            parentWin.mTag = 91;
            gActiveCOM = &com;

            FakeGraphicSystem gfx;
        globals.Set(kGfxCell, &gfx);
        globals.Set(kMgrCell, &winMgr);
            globals.Set(kCtrlMgrCell, nullptr);
            globals.Set(kSoundCell, &sndSys);
            globals.Set(kFrameworkCell, nullptr);

            cTSWinListBox *const lb = CreateBox(ctx, side);
            void *const face0 = lb;
            void *const face4 = static_cast<uint8_t *>(face0) + 4;
            CallSlot<bool>(face0, 6, nullptr); // clear uninitialised mDefaultFont when framework is null
            lb->mParent = reinterpret_cast<ifaces::cIGZWin *>(&parentWin);
            lb->mID = 0x777u;

            CallSlot<void>(face4, 60, 200);
            CallSlot<bool>(face0, 4, 3u);  // visible = 3
            CallSlot<bool>(face0, 5, 18u); // rowHeight = 18
            CallSlot<bool>(face0, 13, 150u);

            // SetArea without scrollbar.
            CallSlot<void>(face4, 64, 10, 20, 210, 120);

            // Scrollbar creation paths: GZCOM fails, then GZCOM succeeds + InsertChild fails, then succeeds.
            com.mScrollbar = nullptr;
            CallSlot<void>(face0, 52, true, true, &imgA, &imgC, &imgT, 4); // GZCOM returns false
            com.mScrollbar = &sb;
            winMgr.mAllowChildRegister = false;
            CallSlot<void>(face0, 52, true, true, &imgA, &imgC, &imgT, 4); // InsertChild fails -> drops sb
            winMgr.mAllowChildRegister = true;
            CallSlot<void>(face0, 52, true, true, &imgA, &imgC, &imgT, 4); // succeeds!
            // Update existing scrollbar with new images & padding, then null images.
            CallSlot<void>(face0, 52, true, true, &imgT, &imgA, &imgC, 6);
            CallSlot<void>(face0, 52, true, false, nullptr, nullptr, nullptr, 2); // hides since 0 rows <= 3

            // SetArea with scrollbar.
            CallSlot<void>(face4, 64, 5, 10, 225, 130);

            // Add 6 rows (keys 500..505).
            for (uint32_t i = 0; i < 6; ++i) {
                cRZString t("Row");
                t.Append(std::to_string(i).c_str());
                CallSlot<bool>(face0, 22, &t, nullptr, i * 10u, 500u + i);
            }

            // Single-select mode: empty queries, select, re-select, switch row, deselect, out-of-range, sound null vs non-null.
            logs[side].push_back(CallSlot<bool>(face0, 42) ? 1u : 0u);  // IsSelectionEmpty == true
            logs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face0, 43))); // -1
            logs[side].push_back(CallSlot<uint32_t>(face0, 44));        // key == 0

            CallSlot<bool>(face0, 41, 4, true, true, true);             // select 4 -> scrolls to 2, plays sound
            logs[side].push_back(CallSlot<bool>(face0, 42) ? 1u : 0u);
            logs[side].push_back(static_cast<Word>(CallSlot<int32_t>(face0, 43)));
            logs[side].push_back(CallSlot<uint32_t>(face0, 44));        // key 504
            CallSlot<bool>(face0, 41, 4, true, false, true);            // already selected -> no sound
            CallSlot<bool>(face0, 41, 1, true, true, true);             // switches to 1 -> scrolls up to 1
            CallSlot<bool>(face0, 41, 1, false, true, false);           // deselect
            CallSlot<bool>(face0, 41, 99, true, true, false);           // OOB -> clamped to -1, clears
            CallSlot<bool>(face0, 41, -5, true, false, false);          // negative -> -1

            // PlayListBoxSound with null sound probe, null name, and non-null name directly.
            globals.Set(kSoundCell, nullptr);
            CallSlot<bool>(face0, 41, 2, true, false, true);
            globals.Set(kSoundCell, &sndSys);
            if (side == 0) {
                auto origPlay = ctx.Original<void(__thiscall *)(void *, const char *)>(0xb69770);
                origPlay(lb, nullptr);
                origPlay(lb, "ui_secondary_button");
            } else {
                lb->PlayListBoxSound(nullptr);
                lb->PlayListBoxSound("ui_secondary_button");
            }

            // Multi-select mode with maxSelections = 2: add 3 rows -> evicts oldest; re-select existing moves to front; deselect middle.
            CallSlot<void>(face0, 38, true, true);
            CallSlot<void>(face0, 39, 2u);
            CallSlot<void>(face0, 45);                                  // ClearSelection
            CallSlot<bool>(face0, 41, 0, true, false, false);
            CallSlot<bool>(face0, 41, 3, true, false, false);
            CallSlot<bool>(face0, 41, 5, true, false, false);           // exceeds max=2 -> evicts 0
            CallSlot<bool>(face0, 41, 3, true, false, false);           // already selected -> moves 3 to front
            CallSlot<bool>(face0, 41, 2, false, false, false);          // not selected, selected=false -> no-op
            CallSlot<bool>(face0, 41, 3, false, false, false);          // deselects 3
            std::vector<int32_t> selOut;
            CallSlot<void>(face0, 46, &selOut);                         // GetSelectedRows (distinct)
            CallSlot<void>(face0, 46, &lb->mSelectedRows);              // GetSelectedRows (self-assign)
            logs[side].push_back(static_cast<Word>(selOut.size()));
            for (int32_t v : selOut) {
                logs[side].push_back(static_cast<Word>(v));
            }

            // Scrolling API: SetTopRow (same & changed), CanScrollUp/Down, ScrollUp/Down, ScrollToRow (all branches).
            CallSlot<void>(face0, 58, 0u);
            CallSlot<void>(face0, 58, 0u); // unchanged -> no notify
            logs[side].push_back(CallSlot<bool>(face0, 55) ? 1u : 0u); // CanScrollUp == false
            logs[side].push_back(CallSlot<bool>(face0, 56) ? 1u : 0u); // CanScrollDown == true
            logs[side].push_back(CallSlot<bool>(face0, 53) ? 1u : 0u); // ScrollUp == false
            logs[side].push_back(CallSlot<bool>(face0, 54) ? 1u : 0u); // ScrollDown -> top=1
            logs[side].push_back(CallSlot<bool>(face0, 55) ? 1u : 0u); // CanScrollUp == true
            logs[side].push_back(CallSlot<bool>(face0, 54) ? 1u : 0u); // top=2
            logs[side].push_back(CallSlot<bool>(face0, 54) ? 1u : 0u); // top=3 (max = 6-3)
            logs[side].push_back(CallSlot<bool>(face0, 56) ? 1u : 0u); // CanScrollDown == false
            logs[side].push_back(CallSlot<bool>(face0, 54) ? 1u : 0u); // ScrollDown == false
            logs[side].push_back(CallSlot<bool>(face0, 53) ? 1u : 0u); // ScrollUp -> top=2

            // ScrollToRow: OOB, near-bottom already visible (returns true without scrolling), near-bottom below visible (clamps), normal row, count <= visible.
            logs[side].push_back(CallSlot<bool>(face0, 57, 99u) ? 1u : 0u); // OOB -> false
            logs[side].push_back(CallSlot<bool>(face0, 57, 4u) ? 1u : 0u);  // 4+3>6, 4 < 2+3 -> already visible -> true
            CallSlot<void>(face0, 58, 0u);
            logs[side].push_back(CallSlot<bool>(face0, 57, 5u) ? 1u : 0u);  // 5+3>6, 5 >= 0+3 -> scrolls to 3
            logs[side].push_back(CallSlot<bool>(face0, 57, 1u) ? 1u : 0u);  // 1+3<=6 -> scrolls to 1
            CallSlot<bool>(face0, 4, 10u);                                  // visible=10 >= count=6
            logs[side].push_back(CallSlot<bool>(face0, 56) ? 1u : 0u);      // CanScrollDown == false
            logs[side].push_back(CallSlot<bool>(face0, 54) ? 1u : 0u);      // ScrollDown == false
            logs[side].push_back(CallSlot<bool>(face0, 57, 2u) ? 1u : 0u);  // ScrollToRow == false

            DumpListBoxState(logs[side], lb, true);
            DestroyBox(face4, 1u);
            logs[side].push_back(sb.mRefs);
            logs[side].push_back(imgA.mRefs);
            logs[side].push_back(imgC.mRefs);
            logs[side].push_back(imgT.mRefs);
            logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
            gActiveCOM = nullptr;
        }
        ++ctx.cases;
        if (!SameLogs(ctx, logs[0], logs[1], "SelectionAndScrolling", 0)) {
            return;
        }
    }

    // Part B: DoMessage, OnKeyDown (all keys & modes, empty & populated), OnMouseWheel.
    {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeWinMgr winMgr;
            FakeSndSys sndSys;
            FakeCOM com;
            FakeScrollbar sb;
            sb.mTag = 64;
            sb.mWin.mTag = 54;
            com.mScrollbar = &sb;
            FakeWin parentWin, fallbackWin;
            parentWin.mTag = 92;
            fallbackWin.mTag = 93;
            gActiveCOM = &com;

            FakeGraphicSystem gfx;
        globals.Set(kGfxCell, &gfx);
        globals.Set(kMgrCell, &winMgr);
            globals.Set(kCtrlMgrCell, nullptr);
            globals.Set(kSoundCell, &sndSys);
            globals.Set(kFrameworkCell, nullptr);

            cTSWinListBox *const lb = CreateBox(ctx, side);
            void *const face0 = lb;
            void *const face4 = static_cast<uint8_t *>(face0) + 4;
            CallSlot<bool>(face0, 6, nullptr); // clear uninitialised mDefaultFont when framework is null
            lb->mParent = reinterpret_cast<ifaces::cIGZWin *>(&parentWin);
            lb->mUserData = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&fallbackWin));
            lb->mID = 0x888u;

            CallSlot<void>(face4, 60, 200);
            CallSlot<bool>(face0, 4, 2u);
            CallSlot<bool>(face0, 5, 16u);
            CallSlot<bool>(face0, 13, 150u);

            // OnKeyDown on empty listbox (all 6 navigation keys + default key).
            const uint32_t allKeys[] = {0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u, 0x28u, 0x41u};
            for (uint32_t k : allKeys) {
                logs[side].push_back(CallSlot<bool>(face4, 151, k, 0u) ? 1u : 0u);
            }

            // DoMessage: scrollbar message with null scrollbar, wrong ID, unknown message -> cGZWin::DoMessage.
            cGZMessage msg{};
            msg.mId = cTSWinListBox::kMsgScrollbarValueChanged;
            msg.mNumber = cTSWinListBox::kScrollbarWindowId;
            logs[side].push_back(CallSlot<bool>(face4, 3, &msg) ? 1u : 0u); // null scrollbar
            msg.mNumber = 0x1234u;
            logs[side].push_back(CallSlot<bool>(face4, 3, &msg) ? 1u : 0u); // wrong ID
            msg.mId = 0xdead0001u;
            logs[side].push_back(CallSlot<bool>(face4, 3, &msg) ? 1u : 0u); // forwarded to cGZWin::DoMessage

            // Populate 5 rows (creates scrollbar).
            for (uint32_t i = 0; i < 5; ++i) {
                cRZString t("Item");
                t.Append(std::to_string(i).c_str());
                CallSlot<bool>(face0, 22, &t, nullptr, i, 600u + i);
            }

            // DoMessage: scrollbar value changed with active scrollbar (wrong ID ignored, matching ID updates topRow).
            sb.mValue = 3;
            msg = {};
            msg.mId = cTSWinListBox::kMsgScrollbarValueChanged;
            msg.mNumber = 0x1234u;
            logs[side].push_back(CallSlot<bool>(face4, 3, &msg) ? 1u : 0u);
            logs[side].push_back(lb->mTopRow);
            sb.mValue = 2;
            msg.mNumber = cTSWinListBox::kScrollbarWindowId;
            logs[side].push_back(CallSlot<bool>(face4, 3, &msg) ? 1u : 0u);
            logs[side].push_back(lb->mTopRow);

            // DoMessage: row clicks (left, right, double, unknown click kind) across single-select and multi-select modes.
            const uint32_t clickKinds[] = {cTSWinListBox::kClickLeft, cTSWinListBox::kClickRight,
                                           cTSWinListBox::kClickDouble, 0x11111111u};
            for (int ms = 0; ms < 4; ++ms) {
                const bool multi = (ms & 1) != 0;
                const bool reqMod = (ms & 2) != 0;
                CallSlot<void>(face0, 38, multi, reqMod);
                for (uint32_t mod : {0u, 1u, 2u}) {
                    for (uint32_t ck : clickKinds) {
                        msg = {};
                        msg.mId = cTSWinListBox::kMsgRowClick;
                        msg.mData1 = ck;
                        msg.mNumber = 2u;
                        msg.mData3 = mod;
                        logs[side].push_back(CallSlot<bool>(face4, 3, &msg) ? 1u : 0u);
                    }
                }
            }

            // OnKeyDown across all 4 multiSelect/requiresModifier combos and modifier 0 vs 1, starting at mid/ends.
            for (int ms = 0; ms < 4; ++ms) {
                const bool multi = (ms & 1) != 0;
                const bool reqMod = (ms & 2) != 0;
                CallSlot<void>(face0, 38, multi, reqMod);
                for (uint32_t mod : {0u, 1u}) {
                    for (uint32_t k : allKeys) {
                        CallSlot<void>(face0, 45); // ClearSelection
                        CallSlot<bool>(face0, 41, 2, true, false, false);
                        logs[side].push_back(CallSlot<bool>(face4, 151, k, mod) ? 1u : 0u);
                    }
                    // Boundary cases: Up at 0, Down at last (4), PageUp clamping to 0, PageDown clamping to 4.
                    CallSlot<void>(face0, 45);
                    CallSlot<bool>(face0, 41, 0, true, false, false);
                    logs[side].push_back(CallSlot<bool>(face4, 151, 0x26u, mod) ? 1u : 0u);
                    logs[side].push_back(CallSlot<bool>(face4, 151, 0x21u, mod) ? 1u : 0u);
                    CallSlot<void>(face0, 45);
                    CallSlot<bool>(face0, 41, 4, true, false, false);
                    logs[side].push_back(CallSlot<bool>(face4, 151, 0x28u, mod) ? 1u : 0u);
                    logs[side].push_back(CallSlot<bool>(face4, 151, 0x22u, mod) ? 1u : 0u);
                    // Exact target == count boundary: row 3 + visible 2 == 5 rows must clamp to 4.
                    CallSlot<void>(face0, 45);
                    CallSlot<bool>(face0, 41, 3, true, false, false);
                    logs[side].push_back(CallSlot<bool>(face4, 151, 0x22u, mod) ? 1u : 0u);
                    logs[side].push_back(static_cast<uint32_t>(CallSlot<int32_t>(face0, 43)));
                }
            }

            // OnMouseWheel: delta < 0 (ScrollDown), delta == 0 (ScrollUp), delta > 0 (ScrollUp).
            CallSlot<void>(face0, 58, 1u);
            logs[side].push_back(CallSlot<bool>(face4, 160, 10, 20, 0u, -120) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face4, 160, 10, 20, 0u, 120) ? 1u : 0u);
            logs[side].push_back(CallSlot<bool>(face4, 160, 10, 20, 0u, 0) ? 1u : 0u);

            DumpListBoxState(logs[side], lb, true);
            DestroyBox(face4, 1u);
            logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
            gActiveCOM = nullptr;
        }
        ++ctx.cases;
        if (!SameLogs(ctx, logs[0], logs[1], "DoMessageKeyWheel", 1)) {
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 4. Sorting (>32 rows for introsort, text asc/desc, custom comparator, multi-key tie-break), Layout, Draw.
// Covers: 0xb68590, 0xb68690, 0xb6aae0, 0xb6ab00, 0xb67770, 0xb6adc0, 0xb68e00.
DIFF_TEST(ui_win_list_box_SortLayoutAndDraw, 0xb6ab00)
{
    svcfx::Globals globals;
    GameHeap heap;
    shape::StandIn comStandIn(0x1ae18d, &GZCOM, &FakeGZCOM);
    shape::StandIn postStandIn(0xb6dfe0, &PostWindowMessageWords, &FakePostWindowMessageWords);

    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        FakeWinMgr winMgr;
        FakeCOM com;
        FakeScrollbar sb;
        sb.mTag = 65;
        sb.mWin.mTag = 55;
        com.mScrollbar = &sb;
        gActiveCOM = &com;
        FakeBuffer targetBuf, bgImg;
        targetBuf.mTag = 100;
        bgImg.mTag = 101;
        bgImg.mBounds = {0, 0, 180, 90};

        FakeGraphicSystem gfx;
        globals.Set(kGfxCell, &gfx);
        globals.Set(kMgrCell, &winMgr);
        globals.Set(kCtrlMgrCell, nullptr);
        globals.Set(kSoundCell, nullptr);
        globals.Set(kFrameworkCell, nullptr);

        cTSWinListBox *const lb = CreateBox(ctx, side);
        void *const face0 = lb;
        void *const face4 = static_cast<uint8_t *>(face0) + 4;
        CallSlot<bool>(face0, 6, nullptr); // clear uninitialised mDefaultFont when framework is null
        lb->mTargetBuffer = &targetBuf;
        lb->mLocalArea[0] = 3;
        lb->mLocalArea[1] = 4;
        lb->mLocalArea[2] = 203;
        lb->mLocalArea[3] = 104;
        lb->mBackgroundColor = 0x00224466u;

        CallSlot<void>(face4, 60, 220);
        CallSlot<bool>(face0, 4, 4u);  // visible = 4
        CallSlot<bool>(face0, 5, 15u); // rowHeight = 15
        CallSlot<bool>(face0, 13, 80u);
        CallSlot<bool>(face0, 13, 80u);

        // Sort/Layout on empty list and with empty criteria (no-ops).
        CallSlot<void>(face0, 61); // Sort with 0 criteria, 0 rows
        lb->mLayoutDirty = true;
        CallSlot<bool>(face4, 101); // Draw on empty list

        // Add 38 rows (>32 so std::sort runs both partition + insertion sort), mixing case, empty text, duplicate primary keys, and key==0.
        const char *const words[10] = {"delta", "Alpha", "charlie", "BRAVO", "", "echo", "alpha", "Foxtrot", "bravo", "Golf"};
        for (uint32_t i = 0; i < 38; ++i) {
            cRZString col0(words[i % 10]);
            if (i % 10 != 4) {
                col0.Append(std::to_string((37 - i) % 5).c_str());
            }
            const uint32_t rowKey = (i % 7 == 0) ? 0u : (2000u + i);
            CallSlot<bool>(face0, 22, &col0, nullptr, (37u - i) % 9u, rowKey);
            cRZString col1("Sub");
            col1.Append(std::to_string(i % 4).c_str());
            CallSlot<bool>(face0, 25, i, &col1, nullptr, i * 3u);
        }
        // Select a few rows so SortRows exercises mSelectedRows and mKeyToRowIndex rebuilding.
        CallSlot<void>(face0, 38, true, false);
        CallSlot<bool>(face0, 41, 3, true, false, false);
        CallSlot<bool>(face0, 41, 17, true, false, false);
        CallSlot<bool>(face0, 41, 30, true, false, false);

        // Sort 1: Default text ascending on col 0, tie-break custom comparator descending on col 1.
        CallSlot<void>(face0, 62, 0u, true, nullptr);
        CallSlot<void>(face0, 62, 1u, false, &CustomCellDataCompare);
        CallSlot<void>(face0, 61); // Sort
        DumpListBoxState(logs[side], lb, true);

        // Sort 2: ClearSortCriteria, then AlwaysEqual + OOB column + text descending on col 0 + custom ascending on col 0.
        CallSlot<void>(face0, 60); // ClearSortCriteria (populated)
        CallSlot<void>(face0, 60); // ClearSortCriteria (already empty)
        CallSlot<void>(face0, 62, 0u, true, &AlwaysEqualCompare);
        CallSlot<void>(face0, 62, 5u, true, &CustomCellDataCompare); // OOB column -> skipped
        CallSlot<void>(face0, 62, 5u, true, nullptr);                // OOB text column -> skipped
        CallSlot<void>(face0, 62, 0u, false, nullptr);               // text descending
        CallSlot<void>(face0, 62, 0u, true, &CustomCellDataCompare); // custom ascending tie-break
        lb->mTopRow = 5;
        // Draw triggers both mSortDirty (SortRows) and mLayoutDirty (LayoutVisibleRows).
        CallSlot<bool>(face4, 101);
        DumpListBoxState(logs[side], lb, true);

        // Draw background branches:
        // 1) mTransparentBg = true -> no Lock/Blt/FillRect
        CallSlot<bool>(face0, 7, true);
        logs[side].push_back(CallSlot<bool>(face4, 101) ? 1u : 0u);

        // 2) mTransparentBg = false, no bg image, LockFill succeeds then fails
        CallSlot<bool>(face0, 7, false);
        CallSlot<void>(face0, 8, nullptr, false);
        targetBuf.mLockFillOk = true;
        logs[side].push_back(CallSlot<bool>(face4, 101) ? 1u : 0u);
        targetBuf.mLockFillOk = false;
        logs[side].push_back(CallSlot<bool>(face4, 101) ? 1u : 0u);

        // 3) mBackgroundImage set: LockBlt ok + tiled=false (Blt+Unlock), LockBlt ok + tiled=true (early return), LockBlt fail -> falls through to FillRect!
        CallSlot<void>(face0, 8, &bgImg, false);
        targetBuf.mLockBltOk = true;
        targetBuf.mLockFillOk = true;
        logs[side].push_back(CallSlot<bool>(face4, 101) ? 1u : 0u);
        CallSlot<void>(face0, 8, &bgImg, true);
        logs[side].push_back(CallSlot<bool>(face4, 101) ? 1u : 0u);
        targetBuf.mLockBltOk = false;
        logs[side].push_back(CallSlot<bool>(face4, 101) ? 1u : 0u);

        // Direct RowComparator::operator() null-row edge cases (0xb67770).
        cTSWinListBox::RowComparator cmp{lb->mSortCriteria};
        cRZAutoRefCount<cWinListBoxRow> nullRow;
        cRZAutoRefCount<cWinListBoxRow> validRow = lb->mRows[0];
        if (side == 0) {
            using CmpFn = bool(__thiscall *)(void *, cWinListBoxRow *, cWinListBoxRow *);
            auto origCmp = ctx.Original<CmpFn>(0xb67770);
            logs[side].push_back(origCmp(&cmp, nullptr, validRow.Get()) ? 1u : 0u);
            logs[side].push_back(origCmp(&cmp, validRow.Get(), nullptr) ? 1u : 0u);
        } else {
            logs[side].push_back(cmp(nullRow, validRow) ? 1u : 0u);
            logs[side].push_back(cmp(validRow, nullRow) ? 1u : 0u);
        }

        DestroyBox(face4, 1u);
        logs[side].push_back(bgImg.mRefs);
        logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
        gActiveCOM = nullptr;
    }
    ++ctx.cases;
    SameLogs(ctx, logs[0], logs[1], "SortLayoutAndDraw", 0);
}
