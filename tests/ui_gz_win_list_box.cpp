// Differential tests for cGZWinListBox (src/ui/cGZWinListBox.*), through drawfx recording fakes (tests/drawfx.h).
// Every case builds the same randomized object and fake world twice, runs the original on side 0 and ours on side 1,
// and compares the call log, return values, out-parameters, refcounts, and post-call state.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZLegacyHandlers.h"
#include "gz/cIGZFont.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ui/cGZWinListBox.h"
#include "vt_pairs.h"

#include <array>
#include <bit>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr Slot kUnknown{0, Ret::Int, false, "", ""};

template <size_t N>
struct ScopedImageBytes {
    uint8_t *dst;
    uint8_t saved[N];
    explicit ScopedImageBytes(uint32_t rva) : dst(GameAddress<uint8_t>(rva)) { std::memcpy(saved, dst, N); }
    ~ScopedImageBytes() { std::memcpy(dst, saved, N); }
    ScopedImageBytes(const ScopedImageBytes &) = delete;
    ScopedImageBytes &operator=(const ScopedImageBytes &) = delete;
};

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

// ---------------------------------------------------------------------------------------------------------
// Interface tables for drawfx recording fakes

constexpr std::array<Slot, 3> kUnknownSlots = {{
    {2, Ret::Int, true, "QueryInterface", "ia"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
}};
constexpr Iface kUnknownIface{"cIGZUnknown", 3, kUnknownSlots.data()};

constexpr std::array<Slot, 190> MakeListBoxWinSlots()
{
    std::array<Slot, 190> s{};
    for (size_t i = 0; i < 173; ++i) s[i] = fx_slots::cIGZWin.slots[i];
    s[21] = {1, Ret::Int, true, "DestroyWindow", "a"};
    s[37] = {3, Ret::Int, true, "VisitChildren", "iaa"};
    s[173] = {1, Ret::Int, true, "RemoveElementByString", "a"};
    s[174] = {1, Ret::Int, true, "OnKeyCharJump", "i"};
    s[175] = {1, Ret::Int, true, "SetDropFrameImage", "a"};
    s[176] = {2, Ret::Int, true, "GetElementText", "ia"};
    s[177] = {2, Ret::Int, true, "FindElementIndex", "aa"};
    s[178] = {0, Ret::Int, true, "UpdateLineMetrics", ""};
    s[179] = {1, Ret::Int, true, "GetElementPtr", "i"};
    s[180] = {2, Ret::Int, true, "InsertElementRaw", "ia"};
    s[181] = {0, Ret::Int, true, "UpdateVScrollbarRange", ""};
    s[182] = {0, Ret::Int, true, "LayoutVScrollbar", ""};
    s[183] = {2, Ret::Int, true, "CreateScrollbars", "bb"};
    s[184] = {2, Ret::Int, true, "DestroyScrollbars", "bb"};
    s[185] = {0, Ret::Int, true, "NotifySelectionChanged", ""};
    s[186] = {0, Ret::Int, true, "NotifyDoubleClick", ""};
    s[187] = {1, Ret::Int, true, "NotifyDropSelection", "i"};
    s[188] = {0, Ret::Int, true, "OnSelectionChanged", ""};
    s[189] = {0, Ret::Int, true, "OnDoubleClick", ""};
    return s;
}
constexpr std::array<Slot, 190> kListBoxWinSlots = MakeListBoxWinSlots();
constexpr Iface kListBoxWin{"cGZWinListBox", 190, kListBoxWinSlots.data()};

constexpr std::array<Slot, 72> MakeListBoxFaceSlots()
{
    std::array<Slot, 72> s{};
    for (size_t i = 0; i < 72; ++i) s[i] = fx_slots::cIGZWinListBox.slots[i];
    return s;
}
constexpr std::array<Slot, 72> kListBoxFaceSlots = MakeListBoxFaceSlots();
constexpr Iface kListBoxFace{"cIGZWinListBox", 72, kListBoxFaceSlots.data()};

constexpr std::array<Slot, 13> MakeImageSlots()
{
    std::array<Slot, 13> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[9] = {0, Ret::Int, true, "GetWidth", ""};
    s[10] = {0, Ret::Int, true, "GetHeight", ""};
    s[12] = {0, Ret::Int, true, "GetRect", ""};
    return s;
}
constexpr std::array<Slot, 13> kImageSlots = MakeImageSlots();
constexpr Iface kImage{"cIGZLegacyImage", 13, kImageSlots.data()};

constexpr std::array<Slot, 55> MakeFontSlots()
{
    std::array<Slot, 55> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[35] = {0, Ret::Int, true, "GetLineSpacing", ""};
    s[42] = {4, Ret::Int, true, "FitChars", "aiia"};
    s[50] = {3, Ret::Int, true, "GetTrimmedWidth", "aia"};
    s[52] = {9, Ret::Int, true, "DrawText", "aiiaiiiaa"};
    return s;
}
constexpr std::array<Slot, 55> kFontSlots = MakeFontSlots();
constexpr Iface kFont{"cIGZFont", 55, kFontSlots.data()};

constexpr std::array<Slot, 43> MakeCtrlMgrSlots()
{
    std::array<Slot, 43> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[5] = {1, Ret::Int, true, "GetFont", "i"};
    s[7] = {1, Ret::Int, true, "GetImage", "i"};
    s[17] = {5, Ret::Int, true, "CreateScrollbar", "iiiii"};
    s[32] = {1, Ret::Int, true, "GetColor", "i"};
    s[40] = {0, Ret::Int, true, "GetUnidentifiedD4", ""};
    return s;
}
constexpr std::array<Slot, 43> kCtrlMgrSlots = MakeCtrlMgrSlots();
constexpr Iface kCtrlMgr{"cIGZWinCtrlMgr", 43, kCtrlMgrSlots.data()};

constexpr std::array<Slot, 20> MakeScrollbarSlots()
{
    std::array<Slot, 20> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[3] = {0, Ret::Int, true, "GetWindow", ""};
    s[5] = {1, Ret::Int, true, "SetValue", "i"};
    s[6] = {0, Ret::Int, true, "GetValue", ""};
    s[7] = {2, Ret::Int, true, "SetRange", "ii"};
    s[15] = {2, Ret::Int, true, "SetLinePageCount", "ii"};
    s[17] = {3, Ret::Int, true, "SetImage", "aai"};
    return s;
}
constexpr std::array<Slot, 20> kScrollbarSlots = MakeScrollbarSlots();
constexpr Iface kScrollbar{"cIGZWinScrollbar", 20, kScrollbarSlots.data()};

constexpr std::array<Slot, 40> MakeLangMgrSlots()
{
    std::array<Slot, 40> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[38] = {1, Ret::Int, true, "GetLanguageUtility", "i"};
    return s;
}
constexpr std::array<Slot, 40> kLangMgrSlots = MakeLangMgrSlots();
constexpr Iface kLangMgr{"cIGZLanguageManager", 40, kLangMgrSlots.data()};

constexpr std::array<Slot, 24> MakeLangUtilSlots()
{
    std::array<Slot, 24> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[22] = {3, Ret::Int, true, "Compare", "aab"};
    return s;
}
constexpr std::array<Slot, 24> kLangUtilSlots = MakeLangUtilSlots();
constexpr Iface kLangUtil{"cIGZLanguageUtility", 24, kLangUtilSlots.data()};

// ---------------------------------------------------------------------------------------------------------
// Shared fixture state

Fake gWin, gFace;
Fake gCtrlMgr, gWinMgr, gDc, gTargetBuf, gGraphicSys;
Fake gFont0, gFont1;
Fake gImgDrop, gImgBack, gImgVScroll, gImgHScroll;
Fake gVScroll, gVScrollWin, gHScroll, gHScrollWin;
Fake gParentWin, gFallbackWin;
Fake gLangMgr, gLangUtil;

int32_t gImgRects[4][4];
int32_t gConvertDx = 0;
int32_t gConvertDy = 0;
int32_t gGetAreaRect[4];

void NoteRect(const char *label, uint32_t p)
{
    if (!p) {
        drawfx::Note(label, 0xdead);
        return;
    }
    int32_t r[4];
    std::memcpy(r, reinterpret_cast<const void *>(uintptr_t(p)), 16);
    for (int i = 0; i < 4; ++i) drawfx::Note(label, static_cast<uint32_t>(r[i]));
}

void NoteStr(const char *label, uint32_t ptr, uint32_t len)
{
    drawfx::Note(label, len);
    if (!ptr || len == 0) return;
    const auto *p = reinterpret_cast<const uint8_t *>(uintptr_t(ptr));
    uint32_t hash = 2166136261u;
    for (uint32_t i = 0; i < len; ++i) {
        hash = (hash ^ p[i]) * 16777619u;
    }
    drawfx::Note(label, hash);
}

uint32_t DcFillRect(Fake &f, const uint32_t *a)
{
    NoteRect("fill", a[0]);
    return f.ret[36];
}

uint32_t DcDrawClipped(Fake &f, const uint32_t *a)
{
    NoteRect("clip", a[1]);
    NoteRect("target", a[2]);
    return f.ret[40];
}

uint32_t DcDrawStretched(Fake &f, const uint32_t *a)
{
    NoteRect("src", a[1]);
    NoteRect("dst", a[2]);
    return f.ret[39];
}

uint32_t ImgGetRect0(Fake &, const uint32_t *) { return P(gImgRects[0]); }
uint32_t ImgGetRect1(Fake &, const uint32_t *) { return P(gImgRects[1]); }
uint32_t ImgGetRect2(Fake &, const uint32_t *) { return P(gImgRects[2]); }
uint32_t ImgGetRect3(Fake &, const uint32_t *) { return P(gImgRects[3]); }

uint32_t ColorFromRgbCb(Fake &, const uint32_t *a) { return a[0] ^ 0x55aa3311u; }
uint32_t ColorToRgbCb(Fake &, const uint32_t *a) { return (a[0] ^ 0x1133aa55u) | 0xff000000u; }

uint32_t CtrlGetColor(Fake &, const uint32_t *a) { return a[0] ^ 0x12345678u; }
uint32_t CtrlGetFont(Fake &f, const uint32_t *a)
{
    return (a[0] == cGZWinListBox::kDefaultFontId) ? f.value[0] : f.value[1];
}
uint32_t CtrlGetImage(Fake &f, const uint32_t *) { return f.value[2]; }
uint32_t CtrlCreateScrollbar(Fake &f, const uint32_t *) { return f.value[3]; }

uint32_t WinGetChildInterface(Fake &f, const uint32_t *a)
{
    if (a[1] == cIGZWinScrollbar::kIID) {
        if (a[0] == cGZWinListBox::kVScrollId && f.value[0]) {
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &f.value[0], 4);
            return 1;
        }
        if (a[0] == cGZWinListBox::kHScrollId && f.value[1]) {
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &f.value[1], 4);
            return 1;
        }
    }
    return 0;
}

uint32_t WinGetChildFromId(Fake &f, const uint32_t *a)
{
    if (a[0] == cGZWinListBox::kVScrollId) return f.value[2];
    if (a[0] == cGZWinListBox::kHScrollId) return f.value[3];
    return 0;
}

uint32_t WinIsFlagSet(Fake &f, const uint32_t *a) { return (f.value[4] & a[0]) != 0; }

uint32_t WinGetArea(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gGetAreaRect, 16);
    return 0;
}

uint32_t WinConvertPointTo(Fake &, const uint32_t *a)
{
    int32_t x = 0, y = 0;
    std::memcpy(&x, reinterpret_cast<const void *>(uintptr_t(a[1])), 4);
    std::memcpy(&y, reinterpret_cast<const void *>(uintptr_t(a[2])), 4);
    x += gConvertDx;
    y += gConvertDy;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &x, 4);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &y, 4);
    return 1;
}

uint32_t SbWinDoMessage(Fake &f, const uint32_t *a)
{
    int32_t m[4];
    std::memcpy(m, reinterpret_cast<const void *>(uintptr_t(a[0])), 16);
    for (int i = 0; i < 4; ++i) drawfx::Note("sbmsg", static_cast<uint32_t>(m[i]));
    return f.ret[3];
}

uint32_t SbSetImage(Fake &f, const uint32_t *a)
{
    NoteRect("sbimgrect", a[0]);
    return f.ret[17];
}

uint32_t FontFitChars(Fake &, const uint32_t *a)
{
    NoteStr("fit", a[0], a[1]);
    return a[1] > 3 ? a[1] - 1 : a[1];
}

uint32_t FontDrawText(Fake &, const uint32_t *a)
{
    NoteStr("draw", a[3], a[4]);
    return 1;
}

uint32_t FontTrimmedWidth(Fake &, const uint32_t *a)
{
    NoteStr("trim", a[0], a[1]);
    uint32_t used = a[1];
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &used, 4);
    return a[1] * 7 + 5;
}

uint32_t LangCompare(Fake &, const uint32_t *a)
{
    const auto *s1 = reinterpret_cast<const cRZString *>(uintptr_t(a[0]));
    const auto *s2 = reinterpret_cast<const cRZString *>(uintptr_t(a[1]));
    const int cmp = s1->mString.compare(s2->mString);
    return static_cast<uint32_t>(cmp < 0 ? -1 : (cmp > 0 ? 1 : 0));
}

uint32_t GfxNativeToRgb(Fake &, const uint32_t *a)
{
    uint8_t r = static_cast<uint8_t>((a[0] >> 16) & 0xffu);
    uint8_t g = static_cast<uint8_t>((a[0] >> 8) & 0xffu);
    uint8_t b = static_cast<uint8_t>(a[0] & 0xffu);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &r, 1);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &g, 1);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[3])), &b, 1);
    return 1;
}

uint32_t GfxRgbToNative(Fake &, const uint32_t *a)
{
    return 0xff000000u | ((a[0] & 0xffu) << 16) | ((a[1] & 0xffu) << 8) | (a[2] & 0xffu);
}

void ResetFakes(std::mt19937 &rng)
{
    gWin.Reset<kListBoxWin>(1);
    gFace.Reset<kListBoxFace>(2);
    gCtrlMgr.Reset<kCtrlMgr>(3);
    gWinMgr.Reset<fx_slots::cIGZWinMgr>(4);
    gDc.Reset<fx_slots::cIGZDrawContext>(5);
    gTargetBuf.Reset<kUnknownIface>(6);
    gGraphicSys.Reset<fx_slots::cIGZGraphicSystem>(7);
    gGraphicSys.On(34, GfxRgbToNative);
    gGraphicSys.On(36, GfxNativeToRgb);
    uint32_t gfxPtr = P(&gGraphicSys);
    std::memcpy(GameAddress<uint8_t>(0x10f51a4), &gfxPtr, 4);
    gFont0.Reset<kFont>(10);
    gFont1.Reset<kFont>(11);
    gImgDrop.Reset<kImage>(12);
    gImgBack.Reset<kImage>(13);
    gImgVScroll.Reset<kImage>(14);
    gImgHScroll.Reset<kImage>(15);
    gVScroll.Reset<kScrollbar>(16);
    gVScrollWin.Reset<fx_slots::cIGZWin>(17);
    gHScroll.Reset<kScrollbar>(18);
    gHScrollWin.Reset<fx_slots::cIGZWin>(19);
    gParentWin.Reset<fx_slots::cIGZWin>(20);
    gFallbackWin.Reset<fx_slots::cIGZWin>(21);
    gLangMgr.Reset<kLangMgr>(22);
    gLangUtil.Reset<kLangUtil>(23);

    gDc.On(36, DcFillRect);
    gDc.On(39, DcDrawStretched);
    gDc.On(40, DcDrawClipped);

    for (int k = 0; k < 4; ++k) {
        gImgRects[k][0] = static_cast<int32_t>(rng() % 20);
        gImgRects[k][1] = static_cast<int32_t>(rng() % 20);
        gImgRects[k][2] = gImgRects[k][0] + 10 + static_cast<int32_t>(rng() % 30);
        gImgRects[k][3] = gImgRects[k][1] + 10 + static_cast<int32_t>(rng() % 30);
    }
    gImgDrop.Returns(9, 12 + (rng() % 30));
    gImgDrop.Returns(10, 12 + (rng() % 30));
    gImgDrop.On(12, ImgGetRect0);
    gImgBack.Returns(9, 12 + (rng() % 30));
    gImgBack.Returns(10, 6 + (rng() % 24));
    gImgBack.On(12, ImgGetRect1);
    gImgVScroll.On(12, ImgGetRect2);
    gImgHScroll.On(12, ImgGetRect3);

    gFont0.Returns(35, 8 + (rng() % 18));
    gFont0.On(42, FontFitChars);
    gFont0.On(50, FontTrimmedWidth);
    gFont0.On(52, FontDrawText);
    gFont1.Returns(35, 8 + (rng() % 18));
    gFont1.On(42, FontFitChars);
    gFont1.On(50, FontTrimmedWidth);
    gFont1.On(52, FontDrawText);

    gCtrlMgr.On(5, CtrlGetFont);
    gCtrlMgr.On(7, CtrlGetImage);
    gCtrlMgr.On(17, CtrlCreateScrollbar);
    gCtrlMgr.On(32, CtrlGetColor);
    gCtrlMgr.value[0] = P(&gFont0);
    gCtrlMgr.value[1] = P(&gFont1);
    gCtrlMgr.value[2] = P(&gImgDrop);
    gCtrlMgr.value[3] = P(&gVScroll);
    gCtrlMgr.Returns(40, 500);

    gVScroll.Returns(3, P(&gVScrollWin));
    gVScroll.Returns(6, rng() % 5);
    gVScroll.On(17, SbSetImage);
    gVScrollWin.Returns(49, 16);
    gVScrollWin.Returns(50, 100);
    gVScrollWin.Returns(3, rng() & 1);
    gVScrollWin.On(3, SbWinDoMessage);

    gHScroll.Returns(3, P(&gHScrollWin));
    gHScrollWin.Returns(49, 100);
    gHScrollWin.Returns(50, 16);

    gParentWin.Returns(50, 100 + (rng() % 200));

    gWin.On(38, WinGetChildFromId);
    gWin.On(43, WinGetChildInterface);
    gWin.On(55, WinGetArea);
    gWin.On(76, WinConvertPointTo);
    gWin.On(82, WinIsFlagSet);
    gWin.On(143, ColorFromRgbCb);
    gWin.On(144, ColorToRgbCb);
    gWin.Returns(6, P(&gWinMgr));
    gWin.Returns(11, P(&gParentWin));
    gWin.Returns(49, 120 + (rng() % 80));
    gWin.Returns(50, 80 + (rng() % 120));
    gWin.Returns(52, rng() % 40);
    gWin.Returns(78, 0x12345678u);
    gWin.Returns(142, 0xff334455u);

    gLangMgr.Returns(38, P(&gLangUtil));
    gLangUtil.On(22, LangCompare);
}

struct LiveBox {
    cGZWinListBox *box = nullptr;
    void *origVt0 = nullptr;
    void *origVt1 = nullptr;

    void Init(bool isDrop)
    {
        // Fixed aligned storage keeps live.box at an identical address across both sides
        // (avoids Windows LFH address drift when uint32_t event params forward P(live.box)).
        alignas(cGZWinListBox) static uint8_t sStorage[sizeof(cGZWinListBox)];
        box = new (sStorage) cGZWinListBox(isDrop);
        std::memcpy(&origVt0, box, 4);
        std::memcpy(&origVt1, reinterpret_cast<uint8_t *>(box) + 0xf8, 4);
    }

    void InstallFakeVTables()
    {
        gWin.Embed(box);
        gFace.Embed(reinterpret_cast<uint8_t *>(box) + 0xf8);
        drawfx::AddRange(box, sizeof(cGZWinListBox), 0x7e000000u);
    }

    void RestoreRealVTables()
    {
        if (box && origVt0) {
            std::memcpy(box, &origVt0, 4);
            std::memcpy(reinterpret_cast<uint8_t *>(box) + 0xf8, &origVt1, 4);
        }
    }

    ~LiveBox()
    {
        if (box) {
            RestoreRealVTables();
            box->mDropFrameImage = nullptr;
            box->mBackgroundImage = nullptr;
            box->mVScrollImage = nullptr;
            box->mHScrollImage = nullptr;
            void *nullPtr = nullptr;
            std::memcpy(&box->mFont, &nullPtr, 4);
            box->~cGZWinListBox();
        }
    }
};

struct StateSnapshot {
    uint32_t ret = 0;
    std::vector<int32_t> refs;
    std::vector<std::pair<std::string, uint32_t>> items;
    float alpha = 0;
    uint32_t fontPtr = 0;
    uint32_t fontId = 0;
    uint32_t colors[6]{};
    int32_t selection = 0;
    int32_t visibleLines = 0;
    int32_t topLine = 0;
    int32_t lineHeight = 0;
    int32_t minLineHeight = 0;
    uint8_t flags[8]{};
    uint8_t flags2[4]{};
    int32_t lastClicked = 0;
    int8_t gutters[4]{};
    uint32_t imgs[4]{};
    cGZRect vsRect{};
    int32_t elemCount = 0;
    std::vector<uint32_t> extra;

    bool operator==(const StateSnapshot &o) const
    {
        return ret == o.ret && refs == o.refs && items == o.items && alpha == o.alpha && fontPtr == o.fontPtr &&
               fontId == o.fontId && std::memcmp(colors, o.colors, sizeof(colors)) == 0 && selection == o.selection &&
               visibleLines == o.visibleLines && topLine == o.topLine && lineHeight == o.lineHeight &&
               minLineHeight == o.minLineHeight && std::memcmp(flags, o.flags, sizeof(flags)) == 0 &&
               std::memcmp(flags2, o.flags2, sizeof(flags2)) == 0 && lastClicked == o.lastClicked &&
               std::memcmp(gutters, o.gutters, sizeof(gutters)) == 0 && std::memcmp(imgs, o.imgs, sizeof(imgs)) == 0 &&
               std::memcmp(&vsRect, &o.vsRect, sizeof(vsRect)) == 0 && elemCount == o.elemCount && extra == o.extra;
    }
};

StateSnapshot Capture(const cGZWinListBox *b, uint32_t ret, const std::vector<uint32_t> &extra = {})
{
    StateSnapshot s;
    s.ret = ret;
    s.refs = {gFont0.refs, gFont1.refs, gImgDrop.refs, gImgBack.refs, gImgVScroll.refs, gImgHScroll.refs,
              gVScroll.refs, gHScroll.refs};
    for (const auto &it : b->mItems) {
        s.items.emplace_back(it.text.mString, it.data);
    }
    s.alpha = b->mAlpha;
    s.fontPtr = P(b->mFont.Get());
    s.fontId = b->mFontId;
    std::memcpy(s.colors, b->mColors, sizeof(s.colors));
    s.selection = b->mSelection;
    s.visibleLines = b->mVisibleLines;
    s.topLine = b->mTopLine;
    s.lineHeight = b->mLineHeight;
    s.minLineHeight = b->mMinLineHeight;
    s.flags[0] = b->mIsSorted ? 1 : 0;
    s.flags[1] = b->mOutline ? 1 : 0;
    s.flags[2] = b->mSunken ? 1 : 0;
    s.flags[3] = b->mIsDrop ? 1 : 0;
    s.flags[4] = b->mFitHeight ? 1 : 0;
    s.flags[5] = b->mFitWidth ? 1 : 0;
    s.flags[6] = b->mDoubleClickPending ? 1 : 0;
    s.flags[7] = b->mPostNotifications ? 1 : 0;
    s.flags2[0] = b->mVScrollbar ? 1 : 0;
    s.flags2[1] = b->mHScrollbar ? 1 : 0;
    s.flags2[2] = b->mShowSelection ? 1 : 0;
    s.flags2[3] = b->mVScrollCaptured ? 1 : 0;
    s.lastClicked = b->mLastClickedLine;
    s.gutters[0] = b->mScrollbarGutterX;
    s.gutters[1] = b->mScrollbarGutterY;
    s.gutters[2] = b->mGutterX;
    s.gutters[3] = b->mGutterY;
    s.imgs[0] = P(b->mDropFrameImage);
    s.imgs[1] = P(b->mBackgroundImage);
    s.imgs[2] = P(b->mVScrollImage);
    s.imgs[3] = P(b->mHScrollImage);
    s.vsRect = b->mVScrollImageRect;
    s.elemCount = b->mElementCount;
    s.extra = extra;
    return s;
}

void SeedBoxState(std::mt19937 &rng, cGZWinListBox *b, int itemCount)
{
    b->mItems.clear();
    static const char *kTexts[] = {"alpha", "Beta", "#ff0088Red", "##Escaped", "#123", "", "zeta", "Gamma"};
    for (int i = 0; i < itemCount; ++i) {
        cGZWinListBox::ListBoxItem item;
        item.text.mString = kTexts[rng() % 8];
        if ((rng() % 3) == 0) item.text.mString += std::to_string(i);
        item.data = 0x100u + static_cast<uint32_t>(i) * 17u + (rng() % 5);
        b->mItems.push_back(item);
    }
    b->mElementCount = itemCount;
    b->mAlpha = (rng() % 3 == 0) ? 0.0f : ((rng() % 2 == 0) ? 1.0f : 0.5f);
    void *fontPtr = (rng() % 3 == 0) ? nullptr : static_cast<void *>(&gFont0);
    std::memcpy(&b->mFont, &fontPtr, 4);
    b->mFontId = (rng() % 2 == 0) ? 0u : 0x11223344u;
    for (uint32_t i = 0; i < 6; ++i) {
        b->mColors[i] = (rng() % 2 == 0) ? cGZWinListBox::kUnsetColor : (0xff000000u | (rng() & 0xffffffu));
    }
    b->mSelection = (itemCount == 0 || (rng() % 4 == 0)) ? -1 : static_cast<int32_t>(rng() % itemCount);
    b->mVisibleLines = 1 + static_cast<int32_t>(rng() % 6);
    b->mTopLine = (itemCount > 0) ? static_cast<int32_t>(rng() % (itemCount + 1)) : 0;
    b->mLineHeight = 8 + static_cast<int32_t>(rng() % 16);
    b->mMinLineHeight = static_cast<int32_t>(rng() % 12);
    b->mIsSorted = (rng() & 1) != 0;
    b->mOutline = (rng() & 1) != 0;
    b->mSunken = (rng() & 1) != 0;
    b->mIsDrop = (rng() & 1) != 0;
    b->mFitHeight = (rng() & 1) != 0;
    b->mFitWidth = (rng() & 1) != 0;
    b->mDropFrameImage = (rng() % 2 == 0) ? nullptr : reinterpret_cast<cIGZLegacyImage *>(&gImgDrop);
    b->mBackgroundImage = (rng() % 2 == 0) ? nullptr : reinterpret_cast<cIGZLegacyImage *>(&gImgBack);
    b->mDoubleClickPending = (rng() & 1) != 0;
    b->mLastClickedLine = (rng() % 3 == 0) ? -1 : static_cast<int32_t>(rng() % 5);
    b->mScrollbarGutterX = static_cast<int8_t>(static_cast<int32_t>(rng() % 11) - 5);
    b->mScrollbarGutterY = static_cast<int8_t>(static_cast<int32_t>(rng() % 11) - 5);
    b->mGutterX = static_cast<int8_t>(static_cast<int32_t>(rng() % 9) - 2);
    b->mGutterY = static_cast<int8_t>(static_cast<int32_t>(rng() % 9) - 2);
    b->mVScrollbar = (rng() & 1) != 0;
    b->mHScrollbar = (rng() & 1) != 0;
    b->mShowSelection = (rng() & 1) != 0;
    b->mVScrollImage = (rng() % 2 == 0) ? nullptr : reinterpret_cast<cIGZLegacyImage *>(&gImgVScroll);
    b->mHScrollImage = (rng() % 2 == 0) ? nullptr : reinterpret_cast<cIGZLegacyImage *>(&gImgHScroll);
    b->mVScrollImageRect = {0, 0, (rng() & 1) ? 10 : 0, (rng() & 1) ? 10 : 0};
    b->mPostNotifications = (rng() & 1) != 0;
    b->mVScrollCaptured = (rng() & 1) != 0;
    b->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gWinMgr);
    b->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDc);
    b->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&gTargetBuf);
    b->SetFocusFallback(reinterpret_cast<ifaces::cIGZWin *>(&gFallbackWin));
    b->mLocalArea[0] = 2;
    b->mLocalArea[1] = 3;
    b->mLocalArea[2] = 120;
    b->mLocalArea[3] = 100;
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// 1. Lifecycle: Create (0x92f7c2), Constructor (0x953f2f), Destructor (0x95407c), Deleting Dtor (0x9540d5)

DIFF_TEST(cGZWinListBox_Lifecycle, 0x953f2f)
{
    // Also covers: 0x92f7c2 (Create), 0x95407c (~cGZWinListBox), 0x9540d5 (deleting dtor).
    ScopedImageBytes<4> saveGfx(0x10f51a4);
    ScopedImageBytes<4> saveCtrl(0x10f51b0);
    ScopedImageBytes<4> saveWinMgr(0x10f51ac);
    shape::CodePatch patchNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch patchDel(0x824624, shape::CodeOf(&GameDelete));

    auto origCreate = ctx.Original<void *(__cdecl *)()>(0x92f7c2);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x953f2f);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x95407c);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9540d5);

    for (uint32_t seed = 1; seed <= 60; ++seed) {
        StateSnapshot snap[2];
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 101u);
            auto out = drawfx::Side(
                [&] {
                    ResetFakes(rng);
                    uint32_t ctrlPtr = P(&gCtrlMgr);
                    std::memcpy(GameAddress<uint8_t>(0x10f51b0), &ctrlPtr, 4);
                    uint32_t wmPtr = P(&gWinMgr);
                    std::memcpy(GameAddress<uint8_t>(0x10f51ac), &wmPtr, 4);
                },
                [&] {
                    const bool useFactory = (seed % 3 == 0);
                    const uint32_t rawDrop = (seed & 1) ? (0xabcd0100u | 1u) : 0xabcd0100u;
                    cGZWinListBox *box = nullptr;
                    if (useFactory) {
                        box = side == 0 ? static_cast<cGZWinListBox *>(origCreate()) : cGZWinListBox::Create();
                    } else {
                        void *mem = ::operator new(sizeof(cGZWinListBox));
                        std::memset(mem, 0xa5, sizeof(cGZWinListBox));
                        box = side == 0 ? static_cast<cGZWinListBox *>(origCtor(mem, rawDrop))
                                        : new (mem) cGZWinListBox((rawDrop & 0xffu) != 0);
                    }
                    std::vector<uint32_t> extra;
                    extra.push_back(box->mDoubleClickTimer ? 1u : 0u);
                    if (box->mDoubleClickTimer) {
                        extra.push_back(static_cast<uint32_t>(box->mDoubleClickTimer->mMode));
                    }
                    extra.push_back(box->mBackgroundColor);
                    box->mVScrollImageRect = {0, 0, 0, 0};
                    box->mHScrollImageRect = {0, 0, 0, 0};
                    snap[side] = Capture(box, 1, extra);

                    SeedBoxState(rng, box, static_cast<int>(seed % 4));
                    if (seed % 5 == 0) {
                        delete box->mDoubleClickTimer;
                        box->mDoubleClickTimer = nullptr;
                    }
                    if (seed % 2 == 0) {
                        if (side == 0) origDelDtor(box, 1);
                        else delete box;
                    } else {
                        if (side == 0) origDtor(box);
                        else box->~cGZWinListBox();
                        ::operator delete(box);
                    }
                    snap[side].extra.push_back(static_cast<uint32_t>(gFont0.refs));
                    snap[side].extra.push_back(static_cast<uint32_t>(gImgDrop.refs));
                    snap[side].extra.push_back(static_cast<uint32_t>(gImgBack.refs));
                    snap[side].extra.push_back(static_cast<uint32_t>(gImgVScroll.refs));
                    snap[side].extra.push_back(static_cast<uint32_t>(gImgHScroll.refs));
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        ++ctx.cases;
        if (!drawfx::Same(ctx, logs[0], logs[1], "Lifecycle", seed, errors)) return;
        if (!(snap[0] == snap[1])) {
            ctx.Fail("Lifecycle seed %u state differs", seed);
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 2. Non-virtual helpers: GetHScrollbar (0x95655d), GetVScrollbar (0x956590)

DIFF_TEST(cGZWinListBox_Helpers, 0x956590)
{
    // Also covers: 0x95655d (GetHScrollbar).
    ScopedImageBytes<4> saveGfx(0x10f51a4);
    ScopedImageBytes<4> saveCtrl(0x10f51b0);
    auto origH = ctx.Original<void *(__thiscall *)(void *)>(0x95655d);
    auto origV = ctx.Original<void *(__thiscall *)(void *)>(0x956590);

    for (uint32_t seed = 1; seed <= 80; ++seed) {
        StateSnapshot snap[2];
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 131u);
            LiveBox live;
            auto out = drawfx::Side(
                [&] {
                    ResetFakes(rng);
                    uint32_t ctrlPtr = P(&gCtrlMgr);
                    std::memcpy(GameAddress<uint8_t>(0x10f51b0), &ctrlPtr, 4);
                    live.Init(false);
                    live.box->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gWinMgr);
                    gWin.value[0] = (seed & 1) ? P(&gVScroll) : 0;
                    gWin.value[1] = (seed & 2) ? P(&gHScroll) : 0;
                    live.InstallFakeVTables();
                },
                [&] {
                    uint32_t rH = side == 0 ? P(origH(live.box)) : P(live.box->GetHScrollbar());
                    uint32_t rV = side == 0 ? P(origV(live.box)) : P(live.box->GetVScrollbar());
                    snap[side] = Capture(live.box, rH ^ rV, {rH, rV});
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        ++ctx.cases;
        if (!drawfx::Same(ctx, logs[0], logs[1], "Helpers", seed, errors)) return;
        if (!(snap[0] == snap[1])) {
            ctx.Fail("Helpers seed %u state differs", seed);
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 3. Primary overrides: Activate (0x9550f9), Teardown (0x956213), SetArea (0x955b8f), SetFlag (0x955c5f)

DIFF_TEST(cGZWinListBox_PrimaryOverrides, 0x9550f9)
{
    // Also covers: 0x956213 (Teardown), 0x955b8f (SetArea), 0x955c5f (SetFlag).
    ScopedImageBytes<4> saveGfx(0x10f51a4);
    ScopedImageBytes<4> saveCtrl(0x10f51b0);
    ScopedImageBytes<4> saveWinMgr(0x10f51ac);
    auto origActivate = ctx.Original<uint8_t(__thiscall *)(void *)>(0x9550f9);
    auto origTeardown = ctx.Original<uint8_t(__thiscall *)(void *)>(0x956213);
    auto origSetArea = ctx.Original<void(__thiscall *)(void *, int32_t, int32_t, int32_t, int32_t)>(0x955b8f);
    auto origSetFlag = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x955c5f);

    for (uint32_t seed = 1; seed <= 120; ++seed) {
        const uint32_t op = seed % 4;
        StateSnapshot snap[2];
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 173u);
            LiveBox live;
            auto out = drawfx::Side(
                [&] {
                    ResetFakes(rng);
                    uint32_t validCtrl = P(&gCtrlMgr);
                    uint32_t wmPtr = P(&gWinMgr);
                    std::memcpy(GameAddress<uint8_t>(0x10f51b0), &validCtrl, 4);
                    std::memcpy(GameAddress<uint8_t>(0x10f51ac), &wmPtr, 4);
                    live.Init(false);
                    SeedBoxState(rng, live.box, static_cast<int>(rng() % 4));
                    uint32_t ctrlPtr = (op == 0 && (seed % 12 == 0)) ? 0u : validCtrl;
                    std::memcpy(GameAddress<uint8_t>(0x10f51b0), &ctrlPtr, 4);
                    if (op == 0 && ctrlPtr == 0) live.box->mIsDrop = true;
                    gWin.value[0] = (rng() & 1) ? P(&gVScroll) : 0;
                    gWin.value[1] = (rng() & 1) ? P(&gHScroll) : 0;
                    gWin.value[4] = (rng() % 4 == 0) ? 0x4000u : 0u;
                    live.InstallFakeVTables();
                },
                [&] {
                    uint32_t ret = 0;
                    if (op == 0) {
                        ret = side == 0 ? (origActivate(live.box) & 1u)
                                        : (live.box->cGZWinListBox::Activate() ? 1u : 0u);
                    } else if (op == 1) {
                        ret = side == 0 ? (origTeardown(live.box) & 1u)
                                        : (live.box->cGZWinListBox::Teardown() ? 1u : 0u);
                    } else if (op == 2) {
                        int32_t l = 10, t = 20;
                        int32_t w = static_cast<int32_t>(gWin.ret[49]);
                        int32_t h = static_cast<int32_t>(gWin.ret[50]);
                        int32_t r = l + w + ((seed % 3 == 0) ? 0 : 15);
                        int32_t b = t + h + ((seed % 5 == 0) ? 0 : 11);
                        if (side == 0) origSetArea(live.box, l, t, r, b);
                        else live.box->cGZWinListBox::SetArea(l, t, r, b);
                    } else {
                        uint32_t mask = (seed % 3 != 0) ? 2u : 1u;
                        uint32_t val = (seed >> 2) & 1u;
                        ret = side == 0 ? origSetFlag(live.box, mask, val)
                                        : live.box->cGZWinListBox::SetFlag(mask, val);
                    }
                    snap[side] = Capture(live.box, ret);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        ++ctx.cases;
        if (!drawfx::Same(ctx, logs[0], logs[1], "PrimaryOverrides", seed, errors)) return;
        if (!(snap[0] == snap[1])) {
            ctx.Fail("PrimaryOverrides op=%u seed=%u state differs", op, seed);
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 4. Draw (0x954840)

DIFF_TEST(cGZWinListBox_Draw, 0x954840)
{
    ScopedImageBytes<4> saveGfx(0x10f51a4);
    ScopedImageBytes<4> saveCtrl(0x10f51b0);
    shape::CodePatch patchNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch patchDel(0x824624, shape::CodeOf(&GameDelete));
    auto origDraw = ctx.Original<uint8_t(__thiscall *)(void *)>(0x954840);

    for (uint32_t seed = 1; seed <= 160; ++seed) {
        StateSnapshot snap[2];
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 211u);
            LiveBox live;
            auto out = drawfx::Side(
                [&] {
                    ResetFakes(rng);
                    uint32_t ctrlPtr = P(&gCtrlMgr);
                    std::memcpy(GameAddress<uint8_t>(0x10f51b0), &ctrlPtr, 4);
                    live.Init(false);
                    SeedBoxState(rng, live.box, static_cast<int>(rng() % 7));
                    if (seed <= 16) {
                        live.box->mItems.clear();
                        const char *tags[] = {"#ff1122Colored", "##DoubleHash", "#123", "Plain", ""};
                        for (int k = 0; k < 5; ++k) {
                            cGZWinListBox::ListBoxItem it;
                            it.text.mString = tags[k];
                            it.data = static_cast<uint32_t>(k);
                            live.box->mItems.push_back(it);
                        }
                        live.box->mElementCount = 5;
                        live.box->mTopLine = (seed & 1) ? 0 : 1;
                        live.box->mVisibleLines = 5;
                        live.box->mSelection = 0;
                        live.box->mShowSelection = true;
                        live.box->mAlpha = (seed % 4 == 0) ? 0.0f : ((seed % 4 == 1) ? 0.5f : 1.0f);
                        void *fp = &gFont0;
                        std::memcpy(&live.box->mFont, &fp, 4);
                        live.box->mOutline = (seed % 3 == 1);
                        live.box->mSunken = (seed % 3 == 2);
                        live.box->mIsDrop = (seed % 2 == 0);
                        live.box->mDropFrameImage =
                            (seed % 2 == 0) ? reinterpret_cast<cIGZLegacyImage *>(&gImgDrop) : nullptr;
                        live.box->mBackgroundImage =
                            (seed % 3 == 0) ? reinterpret_cast<cIGZLegacyImage *>(&gImgBack) : nullptr;
                    }
                    gWin.value[0] = (rng() & 1) ? P(&gVScroll) : 0;
                    gWin.value[4] = (seed & 2) ? 2u : 0u;
                    gFace.Returns(27, (rng() % 3 != 0) ? 1u : 0u);
                    live.InstallFakeVTables();
                },
                [&] {
                    uint32_t ret = side == 0 ? (origDraw(live.box) & 1u) : (live.box->cGZWinListBox::Draw() ? 1u : 0u);
                    snap[side] = Capture(live.box, ret);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        ++ctx.cases;
        if (!drawfx::Same(ctx, logs[0], logs[1], "Draw", seed, errors)) return;
        if (!(snap[0] == snap[1])) {
            ctx.Fail("Draw seed %u state differs", seed);
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 5. Input handlers: OnKeyDown (0x9542c2), OnKeyUp (0x9543d5), OnMouseDown (0x9543fc),
//    OnMouseUp (0x9546e3), OnMouseMove (0x954585), OnKeyCharJump (0x9542a1)

DIFF_TEST(cGZWinListBox_Input, 0x9542c2)
{
    // Also covers: 0x9543d5 (OnKeyUp), 0x9543fc (OnMouseDown), 0x9546e3 (OnMouseUp),
    // 0x954585 (OnMouseMove), 0x9542a1 (OnKeyCharJump).
    ScopedImageBytes<4> saveGfx(0x10f51a4);
    ScopedImageBytes<4> saveCtrl(0x10f51b0);
    ScopedImageBytes<4> saveWinMgr(0x10f51ac);
    auto origKeyDown = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x9542c2);
    auto origKeyUp = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x9543d5);
    auto origMouseDown = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t, uint32_t)>(0x9543fc);
    auto origMouseUp = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t, uint32_t)>(0x9546e3);
    auto origMouseMove = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t, uint32_t)>(0x954585);
    auto origKeyChar = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x9542a1);

    static const uint32_t kKeys[] = {0x0du, 0x1bu, 0x21u, 0x22u, 0x26u, 0x28u, 0x41u};

    for (uint32_t seed = 1; seed <= 240; ++seed) {
        const uint32_t op = seed % 6;
        StateSnapshot snap[2];
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 257u);
            LiveBox live;
            static cGZWinListBox *sCurBox = nullptr;
            static bool sBump = false;
            static uint32_t sPostCap = 0;
            uint32_t mods = 0, keys = 0;
            int32_t x = 0, y = 0;
            auto out = drawfx::Side(
                [&] {
                    ResetFakes(rng);
                    uint32_t ctrlPtr = P(&gCtrlMgr);
                    uint32_t wmPtr = P(&gWinMgr);
                    std::memcpy(GameAddress<uint8_t>(0x10f51b0), &ctrlPtr, 4);
                    std::memcpy(GameAddress<uint8_t>(0x10f51ac), &wmPtr, 4);
                    live.Init(false);
                    SeedBoxState(rng, live.box, 4);
                    gWin.value[0] = (rng() % 3 != 0) ? P(&gVScroll) : 0;
                    gWin.Returns(134, (rng() % 3 != 0) ? 1u : 0u);
                    gWin.Returns(166, rng() & 1u);
                    gWin.Returns(186, rng() & 1u);
                    gFace.Returns(13, static_cast<uint32_t>(live.box->mSelection));
                    gFace.Returns(31, 4);
                    gFace.Returns(35, rng() % 5);
                    const bool hasCap = (rng() % 3 != 0);
                    gWinMgr.Returns(29, hasCap ? P(live.box) : ((rng() & 1) ? P(&gVScrollWin) : 0u));
                    gConvertDx = (rng() & 1) ? 0 : -50;
                    gConvertDy = (rng() & 1) ? 0 : -50;
                    gCtrlMgr.Returns(40, (rng() & 1) ? 0xffffffffu : 0u);
                    live.box->mLastClickedLine = (rng() & 1) ? static_cast<int32_t>(gFace.ret[35]) : -1;
                    sCurBox = live.box;
                    sBump = (rng() & 1) != 0;
                    sPostCap = (rng() & 1) ? P(&gVScrollWin) : 0u;
                    auto navCb = [](Fake &, const uint32_t *) -> uint32_t {
                        if (sBump && sCurBox) sCurBox->mSelection += 1;
                        return 1;
                    };
                    gFace.On(21, navCb);
                    gFace.On(22, navCb);
                    gFace.On(25, navCb);
                    gFace.On(26, navCb);
                    gVScrollWin.On(3, [](Fake &f, const uint32_t *a) -> uint32_t {
                        gWinMgr.Returns(29, sPostCap);
                        return SbWinDoMessage(f, a);
                    });
                    mods = rng() & 0xffu;
                    x = static_cast<int32_t>(rng() % 20);
                    y = static_cast<int32_t>(rng() % 80);
                    keys = rng() & 0xffu;
                    live.InstallFakeVTables();
                },
                [&] {
                    uint32_t ret = 0;
                    if (op == 0) {
                        uint32_t key = kKeys[seed % 7];
                        ret = side == 0 ? (origKeyDown(live.box, key, mods) & 1u)
                                        : (live.box->cGZWinListBox::OnKeyDown(key, mods) ? 1u : 0u);
                    } else if (op == 1) {
                        uint32_t key = kKeys[seed % 7];
                        ret = side == 0 ? (origKeyUp(live.box, key, mods) & 1u)
                                        : (live.box->cGZWinListBox::OnKeyUp(key, mods) ? 1u : 0u);
                    } else if (op == 2) {
                        ret = side == 0 ? (origMouseDown(live.box, x, y, keys) & 1u)
                                        : (live.box->cGZWinListBox::OnMouseDown(x, y, keys) ? 1u : 0u);
                    } else if (op == 3) {
                        ret = side == 0 ? (origMouseUp(live.box, x, y, keys) & 1u)
                                        : (live.box->cGZWinListBox::OnMouseUp(x, y, keys) ? 1u : 0u);
                    } else if (op == 4) {
                        if ((seed & 1) == 0) {
                            live.box->mIsDrop = true;
                            live.box->mGutterY = 3;
                            live.box->mLineHeight = 10;
                            live.box->mTopLine = 0;
                            live.box->mSelection = 2;
                            gWin.value[0] = 0;
                            gWin.Returns(58, 1);
                            gWinMgr.Returns(29, P(live.box));
                            y = 11;
                        }
                        ret = side == 0 ? (origMouseMove(live.box, x, y, keys) & 1u)
                                        : (live.box->cGZWinListBox::OnMouseMove(x, y, keys) ? 1u : 0u);
                    } else {
                        uint32_t ch = 'a' + (seed % 26);
                        ret = side == 0 ? (origKeyChar(live.box, ch) & 1u)
                                        : (live.box->cGZWinListBox::OnKeyCharJump(static_cast<char>(ch)) ? 1u : 0u);
                    }
                    snap[side] = Capture(live.box, ret);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        ++ctx.cases;
        if (!drawfx::Same(ctx, logs[0], logs[1], "Input", seed, errors)) return;
        if (!(snap[0] == snap[1])) {
            ctx.Fail("Input op=%u seed=%u state differs", op, seed);
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 6. Own virtuals (+0 slots 173..189)

DIFF_TEST(cGZWinListBox_OwnVirtuals, 0x9540f7)
{
    // Also covers: 0x9556fe (173), 0x955eec (175), 0x95503d (176), 0x954e74 (177), 0x9541e1 (178),
    // 0x954dc4 (179), 0x955293 (180), 0x956025 (181), 0x955f94 (182), 0x9540f7 (183), 0x955675 (184),
    // 0x9564c3 (185), 0x956463 (186), 0x956523 (187), 0x5fc185 (188), 0x9565c3 (189).
    ScopedImageBytes<4> saveGfx(0x10f51a4);
    ScopedImageBytes<4> saveCtrl(0x10f51b0);
    shape::CodePatch patchNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch patchDel(0x824624, shape::CodeOf(&GameDelete));

    auto orig173 = ctx.Original<uint8_t(__thiscall *)(void *, const cRZString *)>(0x9556fe);
    auto orig175 = ctx.Original<void(__thiscall *)(void *, void *)>(0x955eec);
    auto orig176 = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, cIGZString *)>(0x95503d);
    auto orig177 = ctx.Original<uint8_t(__thiscall *)(void *, int32_t *, const cRZString *)>(0x954e74);
    auto orig178 = ctx.Original<void(__thiscall *)(void *)>(0x9541e1);
    auto orig179 = ctx.Original<void *(__thiscall *)(void *, int32_t)>(0x954dc4);
    auto orig180 = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, const cGZWinListBox::ListBoxItem *)>(0x955293);
    auto orig181 = ctx.Original<void(__thiscall *)(void *)>(0x956025);
    auto orig182 = ctx.Original<void(__thiscall *)(void *)>(0x955f94);
    auto orig183 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x9540f7);
    auto orig184 = ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t)>(0x955675);
    auto orig185 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x9564c3);
    auto orig186 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x956463);
    auto orig187 = ctx.Original<uint8_t(__thiscall *)(void *, int32_t)>(0x956523);
    auto orig188 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x5fc185);
    auto orig189 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x9565c3);

    for (uint32_t seed = 1; seed <= 256; ++seed) {
        const uint32_t op = seed % 16;
        StateSnapshot snap[2];
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 307u);
            LiveBox live;
            cGZWinListBox::ListBoxItem sampleItem;
            sampleItem.text.mString = "SampleText";
            sampleItem.data = 0x9988u;
            static uint32_t sFound177 = 0;
            static int32_t sIdx177 = 0;
            auto out = drawfx::Side(
                [&] {
                    ResetFakes(rng);
                    uint32_t ctrlPtr = P(&gCtrlMgr);
                    std::memcpy(GameAddress<uint8_t>(0x10f51b0), &ctrlPtr, 4);
                    live.Init(false);
                    SeedBoxState(rng, live.box, static_cast<int>(rng() % 5));
                    gWin.value[0] = (rng() & 1) ? P(&gVScroll) : 0;
                    gWin.value[2] = (rng() & 1) ? P(&gVScrollWin) : 0;
                    gWin.value[3] = (rng() & 1) ? P(&gHScrollWin) : 0;
                    gWin.Returns(24, (rng() % 3 == 0) ? 1u : 0u);
                    gFace.Returns(31, static_cast<uint32_t>(live.box->mElementCount));
                    gFace.Returns(34, static_cast<uint32_t>(live.box->mTopLine));
                    gFace.Returns(13, static_cast<uint32_t>(live.box->mSelection));
                    gFace.Returns(3, P(live.box));
                    gFace.Returns(4, rng() & 1u);
                    sFound177 = rng() & 1u;
                    sIdx177 = static_cast<int32_t>(rng() % 4);
                    gWin.On(177, [](Fake &, const uint32_t *a) -> uint32_t {
                        if (sFound177) std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &sIdx177, 4);
                        return sFound177;
                    });
                    gWin.Returns(179, (rng() & 1) ? P(&sampleItem) : 0u);
                    gWin.Returns(185, rng() & 1u);
                    gWin.Returns(186, rng() & 1u);
                    live.InstallFakeVTables();
                },
                [&] {
                    uint32_t ret = 0;
                    std::vector<uint32_t> extra;
                    switch (op) {
                    case 0: {
                        cRZString s;
                        s.mString = "query";
                        ret = side == 0 ? (orig173(live.box, &s) & 1u)
                                        : (live.box->cGZWinListBox::RemoveElementByString(&s) ? 1u : 0u);
                        break;
                    }
                    case 1: {
                        auto *img = (rng() & 1) ? reinterpret_cast<cIGZLegacyImage *>(&gImgDrop) : nullptr;
                        if (side == 0) orig175(live.box, img);
                        else live.box->cGZWinListBox::SetDropFrameImage(img);
                        break;
                    }
                    case 2: {
                        cRZString outS;
                        outS.mString = "init";
                        int32_t idx = static_cast<int32_t>(rng() % 5) - 1;
                        ret = side == 0 ? (orig176(live.box, idx, &outS) & 1u)
                                        : (live.box->cGZWinListBox::GetElementText(idx, &outS) ? 1u : 0u);
                        extra.push_back(static_cast<uint32_t>(outS.mString.size()));
                        for (char c : outS.mString) extra.push_back(static_cast<uint8_t>(c));
                        break;
                    }
                    case 3: {
                        cRZString target;
                        if (!live.box->mItems.empty() && (rng() & 1)) {
                            target.mString = live.box->mItems.back().text.mString;
                        } else {
                            target.mString = "not_found_xyz";
                        }
                        int32_t outIdx = -77;
                        ret = side == 0 ? (orig177(live.box, &outIdx, &target) & 1u)
                                        : (live.box->cGZWinListBox::FindElementIndex(&outIdx, &target) ? 1u : 0u);
                        extra.push_back(static_cast<uint32_t>(outIdx));
                        break;
                    }
                    case 4: {
                        if (seed % 32 == 4) {
                            live.box->mMinLineHeight = 0;
                            live.box->mBackgroundImage = nullptr;
                            void *np = nullptr;
                            std::memcpy(&live.box->mFont, &np, 4);
                        }
                        if (side == 0) orig178(live.box);
                        else live.box->cGZWinListBox::UpdateLineMetrics();
                        break;
                    }
                    case 5: {
                        int32_t idx = static_cast<int32_t>(rng() % 7) - 1;
                        auto *ptr = side == 0 ? static_cast<cGZWinListBox::ListBoxItem *>(orig179(live.box, idx))
                                              : live.box->cGZWinListBox::GetElementPtr(idx);
                        ret = ptr ? 1u : 0u;
                        if (ptr) extra.push_back(ptr->data);
                        break;
                    }
                    case 6: {
                        static const int32_t kPos[] = {-1, 0, 1, 2, -2, 10};
                        int32_t pos = kPos[rng() % 6];
                        cGZWinListBox::ListBoxItem item;
                        item.text.mString = "Inserted";
                        item.data = 0x4242u;
                        ret = side == 0 ? (orig180(live.box, pos, &item) & 1u)
                                        : (live.box->cGZWinListBox::InsertElementRaw(pos, &item) ? 1u : 0u);
                        break;
                    }
                    case 7: {
                        if (seed % 32 == 7) {
                            live.box->mVisibleLines = 0;
                        } else {
                            gWin.value[0] = P(&gVScroll);
                            if (live.box->mVisibleLines <= 0) live.box->mVisibleLines = 2;
                        }
                        if (side == 0) orig181(live.box);
                        else live.box->cGZWinListBox::UpdateVScrollbarRange();
                        break;
                    }
                    case 8: {
                        if (side == 0) orig182(live.box);
                        else live.box->cGZWinListBox::LayoutVScrollbar();
                        break;
                    }
                    case 9: {
                        uint32_t v = (rng() % 4 != 0) ? 1u : 0u;
                        uint32_t h = rng() & 1u;
                        ret = side == 0 ? (orig183(live.box, v, h) & 1u)
                                        : (live.box->cGZWinListBox::CreateScrollbars(v != 0, h != 0) ? 1u : 0u);
                        break;
                    }
                    case 10: {
                        uint32_t v = rng() & 1u;
                        uint32_t h = rng() & 1u;
                        if (side == 0) orig184(live.box, v, h);
                        else live.box->cGZWinListBox::DestroyScrollbars(v != 0, h != 0);
                        break;
                    }
                    case 11:
                        ret = side == 0 ? (orig185(live.box) & 1u)
                                        : (live.box->cGZWinListBox::NotifySelectionChanged() ? 1u : 0u);
                        break;
                    case 12:
                        ret = side == 0 ? (orig186(live.box) & 1u)
                                        : (live.box->cGZWinListBox::NotifyDoubleClick() ? 1u : 0u);
                        break;
                    case 13: {
                        int32_t idx = static_cast<int32_t>(rng() % 5) - 1;
                        ret = side == 0 ? (orig187(live.box, idx) & 1u)
                                        : (live.box->cGZWinListBox::NotifyDropSelection(idx) ? 1u : 0u);
                        break;
                    }
                    case 14:
                        ret = side == 0 ? (orig188(live.box) & 1u)
                                        : (live.box->cGZWinListBox::OnSelectionChanged() ? 1u : 0u);
                        break;
                    case 15:
                        ret = side == 0 ? (orig189(live.box) & 1u)
                                        : (live.box->cGZWinListBox::OnDoubleClick() ? 1u : 0u);
                        break;
                    }
                    snap[side] = Capture(live.box, ret, extra);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        ++ctx.cases;
        if (!drawfx::Same(ctx, logs[0], logs[1], "OwnVirtuals", seed, errors)) return;
        if (!(snap[0] == snap[1])) {
            ctx.Fail("OwnVirtuals op=%u seed=%u state differs", op, seed);
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 7. Face elements: vf248_4..17, vf248_50..51

DIFF_TEST(cGZWinListBox_FaceElements, 0x955307)
{
    // Also covers: 0x955732 (4), 0x9556be (5), 0x95562d (6), 0x955307 (7), 0x9554c3 (8), 0x955443 (9),
    // 0x955a2a (10), 0x9560ca (11), 0x956152 (12), 0x954fd0 (14), 0x9561c5 (15), 0x95628a (17),
    // 0x955003 (50), 0x954eb4 (51).
    ScopedImageBytes<4> saveGfx(0x10f51a4);
    ScopedImageBytes<4> saveCtrl(0x10f51b0);
    ScopedImageBytes<4> saveLang(0x10f51c8);
    shape::CodePatch patchNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch patchDel(0x824624, shape::CodeOf(&GameDelete));

    auto orig4 = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, uint32_t)>(0x955732);
    auto orig5 = ctx.Original<uint8_t(__thiscall *)(void *, const cIGZString *)>(0x9556be);
    auto orig6 = ctx.Original<void(__thiscall *)(void *)>(0x95562d);
    auto orig7 = ctx.Original<uint8_t(__thiscall *)(void *, const cIGZString *, int32_t, uint32_t)>(0x955307);
    auto orig8 = ctx.Original<uint8_t(__thiscall *)(void *, const cIGZString *, int32_t, uint32_t)>(0x9554c3);
    auto orig9 = ctx.Original<uint8_t(__thiscall *)(void *, const cIGZString *, int32_t)>(0x955443);
    auto orig10 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x955a2a);
    auto orig11 = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, uint32_t)>(0x9560ca);
    auto orig12 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x956152);
    auto orig14 = ctx.Original<uint32_t(__thiscall *)(void *)>(0x954fd0);
    auto orig15 = ctx.Original<void(__thiscall *)(void *)>(0x9561c5);
    auto orig17 = ctx.Original<void(__thiscall *)(void *)>(0x95628a);
    auto orig50 = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, cIGZString *, uint32_t *)>(0x955003);
    auto orig51 = ctx.Original<uint8_t(__thiscall *)(void *, int32_t *, const cIGZString *)>(0x954eb4);

    for (uint32_t seed = 1; seed <= 280; ++seed) {
        const uint32_t op = seed % 14;
        StateSnapshot snap[2];
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 353u);
            LiveBox live;
            cGZWinListBox::ListBoxItem targetItem;
            targetItem.text.mString = "Existing";
            targetItem.data = 0x776655u;
            static cGZWinListBox *sSortBox = nullptr;
            auto out = drawfx::Side(
                [&] {
                    ResetFakes(rng);
                    uint32_t ctrlPtr = P(&gCtrlMgr);
                    uint32_t langPtr = P(&gLangMgr);
                    std::memcpy(GameAddress<uint8_t>(0x10f51b0), &ctrlPtr, 4);
                    std::memcpy(GameAddress<uint8_t>(0x10f51c8), &langPtr, 4);
                    live.Init(false);
                    SeedBoxState(rng, live.box, static_cast<int>(rng() % 6));
                    gWin.value[0] = (rng() & 1) ? P(&gVScroll) : 0;
                    gFace.Returns(31, static_cast<uint32_t>(live.box->mElementCount));
                    gFace.Returns(27, rng() & 1u);
                    gWin.Returns(173, rng() & 1u);
                    gWin.Returns(179, (rng() % 4 != 0) ? P(&targetItem) : 0u);
                    if (op == 11) {
                        sSortBox = live.box;
                        gWin.On(176, [](Fake &, const uint32_t *a) -> uint32_t {
                            if (auto *p = sSortBox->cGZWinListBox::GetElementPtr(static_cast<int32_t>(a[0]))) {
                                reinterpret_cast<cIGZString *>(uintptr_t(a[1]))->Copy(p->text);
                                return 1;
                            }
                            return 0;
                        });
                        gWin.On(177, [](Fake &, const uint32_t *a) -> uint32_t {
                            return sSortBox->cGZWinListBox::FindElementIndex(
                                       reinterpret_cast<int32_t *>(uintptr_t(a[0])),
                                       reinterpret_cast<const cRZString *>(uintptr_t(a[1])))
                                       ? 1u
                                       : 0u;
                        });
                    }
                    live.InstallFakeVTables();
                },
                [&] {
                    void *facePtr = reinterpret_cast<uint8_t *>(live.box) + 0xf8;
                    uint32_t ret = 0;
                    std::vector<uint32_t> extra;
                    switch (op) {
                    case 0: {
                        int32_t start = static_cast<int32_t>(rng() % 8) - 1;
                        uint32_t cnt = rng() % 5;
                        if ((seed / 14) % 3 == 0 && live.box->mElementCount >= 2) {
                            start = 0;
                            cnt = 1;
                            live.box->mSelection = 1;
                        }
                        ret = side == 0 ? (orig4(facePtr, start, cnt) & 1u)
                                        : (live.box->cGZWinListBox::RemoveElements(start, cnt) ? 1u : 0u);
                        break;
                    }
                    case 1: {
                        cRZString s;
                        s.mString = "RemoveMe";
                        ret = side == 0 ? (orig5(facePtr, &s) & 1u)
                                        : (live.box->cGZWinListBox::RemoveElement(&s) ? 1u : 0u);
                        break;
                    }
                    case 2:
                        if (side == 0) orig6(facePtr);
                        else live.box->cGZWinListBox::ClearElements();
                        break;
                    case 3: {
                        static const int32_t kPos[] = {-2, -1, 0, 1, 10};
                        cRZString s;
                        s.mString = "AddedItem";
                        int32_t pos = kPos[rng() % 5];
                        uint32_t data = rng();
                        ret = side == 0 ? (orig7(facePtr, &s, pos, data) & 1u)
                                        : (live.box->cGZWinListBox::AddElement(&s, pos, data) ? 1u : 0u);
                        break;
                    }
                    case 4: {
                        static const int32_t kIdx[] = {-2, -1, 0, 2, 10};
                        cRZString s;
                        s.mString = "Replaced";
                        int32_t idx = kIdx[rng() % 5];
                        uint32_t data = rng();
                        ret = side == 0 ? (orig8(facePtr, &s, idx, data) & 1u)
                                        : (live.box->cGZWinListBox::SetElement(&s, idx, data) ? 1u : 0u);
                        extra.push_back(targetItem.data);
                        extra.push_back(static_cast<uint32_t>(targetItem.text.mString.size()));
                        break;
                    }
                    case 5: {
                        static const int32_t kIdx[] = {-2, -1, 0, 2, 10};
                        cRZString s;
                        s.mString = "NewText";
                        int32_t idx = kIdx[rng() % 5];
                        ret = side == 0 ? (orig9(facePtr, &s, idx) & 1u)
                                        : (live.box->cGZWinListBox::SetElementText(&s, idx) ? 1u : 0u);
                        extra.push_back(static_cast<uint32_t>(targetItem.text.mString.size()));
                        break;
                    }
                    case 6:
                        if (seed % 28 == 6) live.box->mLineHeight = 0;
                        ret = side == 0 ? (orig10(facePtr) & 1u) : (live.box->cGZWinListBox::FitStep1() ? 1u : 0u);
                        break;
                    case 7: {
                        static const int32_t kIdx[] = {-2, -1, 0, 1, 3, 10};
                        int32_t idx = kIdx[rng() % 6];
                        uint32_t notify = rng() & 1u;
                        ret = side == 0 ? (orig11(facePtr, idx, notify) & 1u)
                                        : (live.box->cGZWinListBox::SetInitialSelection(idx, notify != 0) ? 1u : 0u);
                        break;
                    }
                    case 8: {
                        uint32_t data = (!live.box->mItems.empty() && (rng() & 1)) ? live.box->mItems.back().data
                                                                                   : 0xdead9999u;
                        uint32_t notify = rng() & 1u;
                        ret = side == 0 ? (orig12(facePtr, data, notify) & 1u)
                                        : (live.box->cGZWinListBox::SelectByData(data, notify != 0) ? 1u : 0u);
                        break;
                    }
                    case 9:
                        ret = side == 0 ? orig14(facePtr) : live.box->cGZWinListBox::GetSelectedData();
                        break;
                    case 10:
                        if (side == 0) orig15(facePtr);
                        else live.box->cGZWinListBox::SortStep1();
                        break;
                    case 11:
                        if (side == 0) orig17(facePtr);
                        else live.box->cGZWinListBox::SortStep2();
                        break;
                    case 12: {
                        cRZString outS;
                        outS.mString = "old";
                        uint32_t outData = 0x1111u;
                        const bool passData = (rng() & 1) != 0;
                        int32_t idx = static_cast<int32_t>(rng() % 5) - 1;
                        ret = side == 0 ? (orig50(facePtr, idx, &outS, passData ? &outData : nullptr) & 1u)
                                        : (live.box->cGZWinListBox::GetElement(idx, &outS,
                                                                               passData ? &outData : nullptr)
                                               ? 1u
                                               : 0u);
                        extra.push_back(outData);
                        extra.push_back(static_cast<uint32_t>(outS.mString.size()));
                        break;
                    }
                    case 13: {
                        cRZString query;
                        if (!live.box->mItems.empty() && (rng() & 1)) {
                            query.mString = live.box->mItems.back().text.mString;
                            if ((rng() & 1) && !query.mString.empty()) {
                                char &c = query.mString[0];
                                if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
                                else if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                            }
                        } else {
                            query.mString = "missing";
                        }
                        int32_t outIdx = -99;
                        ret = side == 0 ? (orig51(facePtr, &outIdx, &query) & 1u)
                                        : (live.box->cGZWinListBox::FindElement(&outIdx, &query) ? 1u : 0u);
                        extra.push_back(static_cast<uint32_t>(outIdx));
                        break;
                    }
                    }
                    snap[side] = Capture(live.box, ret, extra);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        ++ctx.cases;
        if (!drawfx::Same(ctx, logs[0], logs[1], "FaceElements", seed, errors)) return;
        if (!(snap[0] == snap[1])) {
            ctx.Fail("FaceElements op=%u seed=%u state differs", op, seed);
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 8. Face navigation & layout: vf248_18..35, vf248_48..49

DIFF_TEST(cGZWinListBox_FaceNavigation, 0x95586a)
{
    // Also covers: 0x955c55 (18), 0x954dc0 (19), 0x955060 (20), 0x955577 (21), 0x95554e (22),
    // 0x955b72 (23), 0x955b0b (24), 0x955ad9 (25), 0x955aa0 (26), 0x955427 (27), 0x95559d (28),
    // 0x955b2f (29), 0x955de3 (30), 0x954ef6 (35), 0x95586a (48), 0x95598a (49).
    ScopedImageBytes<4> saveGfx(0x10f51a4);
    ScopedImageBytes<4> saveCtrl(0x10f51b0);
    auto orig18 = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x955c55);
    auto orig19 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x954dc0);
    auto orig20 = ctx.Original<void(__thiscall *)(void *, cGZRect *)>(0x955060);
    auto orig21 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x955577);
    auto orig22 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x95554e);
    auto orig23 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x955b72);
    auto orig24 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x955b0b);
    auto orig25 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x955ad9);
    auto orig26 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x955aa0);
    auto orig27 = ctx.Original<uint8_t(__thiscall *)(void *, int32_t)>(0x955427);
    auto orig28 = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x95559d);
    auto orig29 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x955b2f);
    auto orig30 = ctx.Original<void(__thiscall *)(void *, int32_t)>(0x955de3);
    auto orig35 = ctx.Original<int32_t(__thiscall *)(void *, int32_t, int32_t, uint32_t)>(0x954ef6);
    auto orig48 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x95586a);
    auto orig49 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x95598a);

    for (uint32_t seed = 1; seed <= 288; ++seed) {
        const uint32_t op = seed % 16;
        StateSnapshot snap[2];
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 401u);
            LiveBox live;
            static cGZWinListBox *sFit3Box = nullptr;
            auto out = drawfx::Side(
                [&] {
                    ResetFakes(rng);
                    uint32_t ctrlPtr = P(&gCtrlMgr);
                    std::memcpy(GameAddress<uint8_t>(0x10f51b0), &ctrlPtr, 4);
                    live.Init(false);
                    SeedBoxState(rng, live.box, static_cast<int>(rng() % 6));
                    gWin.value[0] = (rng() & 1) ? P(&gVScroll) : 0;
                    gWin.Returns(11, (rng() % 3 == 0) ? 0u : P(&gParentWin));
                    gParentWin.Returns(50, (rng() & 1) ? 40u : 400u);
                    gFace.Returns(31, static_cast<uint32_t>(live.box->mElementCount));
                    gGetAreaRect[0] = 10;
                    gGetAreaRect[1] = 20;
                    gGetAreaRect[2] = 130;
                    gGetAreaRect[3] = 110;
                    if (op == 15) {
                        sFit3Box = live.box;
                        gFace.On(41, [](Fake &, const uint32_t *a) -> uint32_t {
                            void *p = reinterpret_cast<void *>(uintptr_t(a[0]));
                            std::memcpy(&sFit3Box->mFont, &p, 4);
                            return 0;
                        });
                    }
                    live.InstallFakeVTables();
                },
                [&] {
                    void *facePtr = reinterpret_cast<uint8_t *>(live.box) + 0xf8;
                    uint32_t ret = 0;
                    std::vector<uint32_t> extra;
                    switch (op) {
                    case 0: {
                        uint32_t d = rng() & 1u;
                        if (side == 0) orig18(facePtr, d);
                        else live.box->cGZWinListBox::SetDrop(d != 0);
                        break;
                    }
                    case 1:
                        ret = side == 0 ? (orig19(facePtr) & 1u) : (live.box->cGZWinListBox::IsDrop() ? 1u : 0u);
                        break;
                    case 2: {
                        cGZRect r{1, 2, 3, 4};
                        if (side == 0) orig20(facePtr, &r);
                        else live.box->cGZWinListBox::GetContentRect(&r);
                        extra = {static_cast<uint32_t>(r.left), static_cast<uint32_t>(r.top),
                                 static_cast<uint32_t>(r.right), static_cast<uint32_t>(r.bottom)};
                        break;
                    }
                    case 3:
                        ret = side == 0 ? (orig21(facePtr) & 1u) : (live.box->cGZWinListBox::SelectPrevious() ? 1u : 0u);
                        break;
                    case 4:
                        ret = side == 0 ? (orig22(facePtr) & 1u) : (live.box->cGZWinListBox::SelectNext() ? 1u : 0u);
                        break;
                    case 5:
                        ret = side == 0 ? (orig23(facePtr) & 1u) : (live.box->cGZWinListBox::ScrollToTop() ? 1u : 0u);
                        break;
                    case 6:
                        ret = side == 0 ? (orig24(facePtr) & 1u)
                                        : (live.box->cGZWinListBox::ScrollToBottom() ? 1u : 0u);
                        break;
                    case 7:
                        ret = side == 0 ? (orig25(facePtr) & 1u) : (live.box->cGZWinListBox::PageUp() ? 1u : 0u);
                        break;
                    case 8:
                        ret = side == 0 ? (orig26(facePtr) & 1u) : (live.box->cGZWinListBox::PageDown() ? 1u : 0u);
                        break;
                    case 9: {
                        int32_t line = static_cast<int32_t>(rng() % 10) - 2;
                        ret = side == 0 ? (orig27(facePtr, line) & 1u)
                                        : (live.box->cGZWinListBox::IsLineVisible(line) ? 1u : 0u);
                        break;
                    }
                    case 10: {
                        int32_t line = static_cast<int32_t>(rng() % 12) - 2;
                        if (side == 0) orig28(facePtr, line);
                        else live.box->cGZWinListBox::SetLineVisible(line);
                        break;
                    }
                    case 11: {
                        static const char kChars[] = {'a', 'b', '#', 'z', 'q'};
                        char ch = kChars[rng() % 5];
                        ret = side == 0 ? (orig29(facePtr, static_cast<uint8_t>(ch)) & 1u)
                                        : (live.box->cGZWinListBox::SelectByFirstChar(ch) ? 1u : 0u);
                        break;
                    }
                    case 12: {
                        int32_t line = static_cast<int32_t>(rng() % 12) - 3;
                        if (side == 0) orig30(facePtr, line);
                        else live.box->cGZWinListBox::SetLineOnTop(line);
                        break;
                    }
                    case 13: {
                        int32_t y = static_cast<int32_t>(rng() % 200) - 20;
                        uint32_t clamp = rng() & 1u;
                        ret = static_cast<uint32_t>(side == 0 ? orig35(facePtr, 5, y, clamp)
                                                              : live.box->cGZWinListBox::HitTestLine(5, y, clamp != 0));
                        break;
                    }
                    case 14:
                        if ((seed / 16) % 2 == 0 && live.box->mElementCount >= 2) {
                            live.box->mIsDrop = true;
                            live.box->mLineHeight = 20;
                            live.box->mVisibleLines = 1;
                            gParentWin.Returns(50, 35);
                            gWin.Returns(52, 5);
                        }
                        ret = side == 0 ? (orig48(facePtr) & 1u) : (live.box->cGZWinListBox::FitStep2() ? 1u : 0u);
                        break;
                    case 15:
                        ret = side == 0 ? (orig49(facePtr) & 1u) : (live.box->cGZWinListBox::FitStep3() ? 1u : 0u);
                        break;
                    }
                    snap[side] = Capture(live.box, ret, extra);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        ++ctx.cases;
        if (!drawfx::Same(ctx, logs[0], logs[1], "FaceNavigation", seed, errors)) return;
        if (!(snap[0] == snap[1])) {
            ctx.Fail("FaceNavigation op=%u seed=%u state differs", op, seed);
            return;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 9. Face appearance & settings: vf248_36..47, vf248_52..71

DIFF_TEST(cGZWinListBox_FaceAppearance, 0x955cde)
{
    // Also covers: 0x955e45 (38), 0x955d22 (39), 0x954e31 (40), 0x955cbd (41), 0x955cde (42),
    // 0x954dfe (43), 0x955d9a (45), 0x954e70 (46), 0x955da4 (47), 0x954dbc (55), 0x95609b (56),
    // 0x954fb9 (57), 0x9561d5 (58), 0x9550e2 (59), 0x955e6c (60), 0x955f19 (61), 0x956204 (63),
    // 0x955c07 (65), 0x954d98 (66), 0x955d70 (68), 0x954e47 (69), 0x955e95 (70), 0x954f6b (71).
    // Slots 36, 37, 44, 52, 54 are tested in tests/ui_win_controls.cpp.
    ScopedImageBytes<4> saveGfx(0x10f51a4);
    ScopedImageBytes<4> saveCtrl(0x10f51b0);
    auto orig38 = ctx.Original<void(__thiscall *)(void *, void *)>(0x955e45);
    auto orig39 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x955d22);
    auto orig40 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t *)>(0x954e31);
    auto orig41 = ctx.Original<void(__thiscall *)(void *, void *)>(0x955cbd);
    auto orig42 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x955cde);
    auto orig43 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t *)>(0x954dfe);
    auto orig45 = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x955d9a);
    auto orig46 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x954e70);
    auto orig47 = ctx.Original<void(__thiscall *)(void *, float)>(0x955da4);
    auto orig55 = ctx.Original<uint8_t(__thiscall *)(void *)>(0x954dbc);
    auto orig56 = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t)>(0x95609b);
    auto orig57 = ctx.Original<uint8_t(__thiscall *)(void *, int8_t *, int8_t *)>(0x954fb9);
    auto orig58 = ctx.Original<uint8_t(__thiscall *)(void *, int32_t, int32_t)>(0x9561d5);
    auto orig59 = ctx.Original<uint8_t(__thiscall *)(void *, int8_t *, int8_t *)>(0x9550e2);
    auto orig60 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x955e6c);
    auto orig61 = ctx.Original<uint8_t(__thiscall *)(void *, void *, const cGZRect *)>(0x955f19);
    auto orig63 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x956204);
    auto orig65 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t)>(0x955c07);
    auto orig66 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t *)>(0x954d98);
    auto orig68 = ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x955d70);
    auto orig69 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t *)>(0x954e47);
    auto orig70 = ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t)>(0x955e95);
    auto orig71 = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t *, uint32_t *)>(0x954f6b);

    for (uint32_t seed = 1; seed <= 368; ++seed) {
        const uint32_t op = seed % 23;
        StateSnapshot snap[2];
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 457u);
            LiveBox live;
            auto out = drawfx::Side(
                [&] {
                    ResetFakes(rng);
                    uint32_t ctrlPtr = P(&gCtrlMgr);
                    std::memcpy(GameAddress<uint8_t>(0x10f51b0), &ctrlPtr, 4);
                    live.Init(false);
                    SeedBoxState(rng, live.box, 2);
                    gWin.value[0] = (rng() & 1) ? P(&gVScroll) : 0;
                    gWin.value[4] = (rng() & 1) ? 0x4000u : 0u;
                    live.InstallFakeVTables();
                },
                [&] {
                    void *facePtr = reinterpret_cast<uint8_t *>(live.box) + 0xf8;
                    uint32_t ret = 0;
                    std::vector<uint32_t> extra;
                    switch (op) {
                    case 0: {
                        auto *img = (rng() & 1) ? reinterpret_cast<cIGZLegacyImage *>(&gImgBack) : nullptr;
                        if (side == 0) orig38(facePtr, img);
                        else live.box->cGZWinListBox::SetBackgroundImage(img);
                        break;
                    }
                    case 1: {
                        uint32_t fid = (rng() & 1) ? 0u : 0x55667788u;
                        ret = side == 0 ? (orig39(facePtr, fid) & 1u)
                                        : (live.box->cGZWinListBox::SetFont(fid) ? 1u : 0u);
                        break;
                    }
                    case 2: {
                        uint32_t outF = 0xaaaa1111u;
                        ret = side == 0 ? (orig40(facePtr, &outF) & 1u)
                                        : (live.box->cGZWinListBox::GetFont(&outF) ? 1u : 0u);
                        extra.push_back(outF);
                        break;
                    }
                    case 3: {
                        cIGZUnknown *f = (live.box->mFont.Get() == reinterpret_cast<cIGZFont *>(&gFont0))
                                             ? ((rng() & 1) ? reinterpret_cast<cIGZUnknown *>(&gFont1) : nullptr)
                                             : reinterpret_cast<cIGZUnknown *>(&gFont0);
                        if (side == 0) orig41(facePtr, f);
                        else live.box->cGZWinListBox::SetFontObject(f);
                        break;
                    }
                    case 4: {
                        uint32_t idx = rng() % 8;
                        uint32_t col =
                            (rng() & 1) ? ((live.box->mColors[idx < 6 ? idx : 0] ^ 0x1133aa55u)) : rng();
                        ret = side == 0 ? (orig42(facePtr, idx, col) & 1u)
                                        : (live.box->cGZWinListBox::SetColor(idx, col) ? 1u : 0u);
                        break;
                    }
                    case 5: {
                        uint32_t idx = rng() % 8;
                        uint32_t outC = 0xbbbb2222u;
                        ret = side == 0 ? (orig43(facePtr, idx, &outC) & 1u)
                                        : (live.box->cGZWinListBox::GetColor(idx, &outC) ? 1u : 0u);
                        extra.push_back(outC);
                        break;
                    }
                    case 6: {
                        uint32_t show = rng() & 1u;
                        if (side == 0) orig45(facePtr, show);
                        else live.box->cGZWinListBox::SetShowSelection(show != 0);
                        break;
                    }
                    case 7:
                        ret = side == 0 ? (orig46(facePtr) & 1u)
                                        : (live.box->cGZWinListBox::GetShowSelection() ? 1u : 0u);
                        break;
                    case 8: {
                        static const float kAlphas[] = {-0.5f, 0.0f, 0.35f, 1.0f, 1.75f};
                        float a = kAlphas[rng() % 5];
                        if (side == 0) orig47(facePtr, a);
                        else live.box->cGZWinListBox::SetAlpha(a);
                        break;
                    }
                    case 9:
                        ret = side == 0 ? (orig55(facePtr) & 1u) : (live.box->cGZWinListBox::IsSunken() ? 1u : 0u);
                        break;
                    case 10: {
                        int32_t x = static_cast<int32_t>(rng() % 20) - 5;
                        int32_t y = static_cast<int32_t>(rng() % 20) - 5;
                        ret = side == 0 ? (orig56(facePtr, x, y) & 1u)
                                        : (live.box->cGZWinListBox::SetScrollbarGutters(x, y) ? 1u : 0u);
                        break;
                    }
                    case 11: {
                        int8_t x = 99, y = 99;
                        ret = side == 0 ? (orig57(facePtr, &x, &y) & 1u)
                                        : (live.box->cGZWinListBox::GetScrollbarGutters(&x, &y) ? 1u : 0u);
                        extra = {static_cast<uint8_t>(x), static_cast<uint8_t>(y)};
                        break;
                    }
                    case 12: {
                        int32_t x = static_cast<int32_t>(rng() % 20) - 5;
                        int32_t y = static_cast<int32_t>(rng() % 20) - 5;
                        ret = side == 0 ? (orig58(facePtr, x, y) & 1u)
                                        : (live.box->cGZWinListBox::SetGutters(x, y) ? 1u : 0u);
                        break;
                    }
                    case 13: {
                        int8_t x = 99, y = 99;
                        ret = side == 0 ? (orig59(facePtr, &x, &y) & 1u)
                                        : (live.box->cGZWinListBox::GetGutters(&x, &y) ? 1u : 0u);
                        extra = {static_cast<uint8_t>(x), static_cast<uint8_t>(y)};
                        break;
                    }
                    case 14: {
                        uint32_t h = rng() & 0xfffu;
                        ret = side == 0 ? (orig60(facePtr, h) & 1u)
                                        : (live.box->cGZWinListBox::SetMinLineHeight(h) ? 1u : 0u);
                        break;
                    }
                    case 15: {
                        auto *img = (rng() & 1) ? reinterpret_cast<cIGZLegacyImage *>(&gImgVScroll) : nullptr;
                        cGZRect r{(rng() & 1) ? 0 : 10, 0, (rng() & 1) ? 20 : 0, (rng() & 1) ? 20 : 0};
                        ret = side == 0 ? (orig61(facePtr, img, &r) & 1u)
                                        : (live.box->cGZWinListBox::SetVScrollImage(img, &r) ? 1u : 0u);
                        break;
                    }
                    case 16: {
                        uint32_t p = rng() & 1u;
                        ret = side == 0 ? (orig63(facePtr, p) & 1u)
                                        : (live.box->cGZWinListBox::SetPostNotifications(p != 0) ? 1u : 0u);
                        break;
                    }
                    case 17: {
                        uint32_t idx = rng() % 8;
                        uint32_t rgb = (rng() & 1) ? live.box->mColors[idx < 6 ? idx : 0] : rng();
                        ret = side == 0 ? (orig65(facePtr, idx, rgb) & 1u)
                                        : (live.box->cGZWinListBox::SetColorRGB(idx, rgb) ? 1u : 0u);
                        break;
                    }
                    case 18: {
                        uint32_t idx = rng() % 8;
                        uint32_t outC = 0xcccc3333u;
                        ret = side == 0 ? (orig66(facePtr, idx, &outC) & 1u)
                                        : (live.box->cGZWinListBox::GetColorRGB(idx, &outC) ? 1u : 0u);
                        extra.push_back(outC);
                        break;
                    }
                    case 19: {
                        uint32_t col = rng();
                        if (side == 0) orig68(facePtr, col);
                        else live.box->cGZWinListBox::SetHighlightColor(col);
                        break;
                    }
                    case 20: {
                        uint32_t outC = 0xdddd4444u;
                        ret = side == 0 ? (orig69(facePtr, &outC) & 1u)
                                        : (live.box->cGZWinListBox::GetHighlightColor(&outC) ? 1u : 0u);
                        extra.push_back(outC);
                        break;
                    }
                    case 21: {
                        uint32_t c1 = rng(), c2 = rng();
                        if (side == 0) orig70(facePtr, c1, c2);
                        else live.box->cGZWinListBox::SetOutlineColors(c1, c2);
                        break;
                    }
                    case 22: {
                        uint32_t o1 = 0xeeee5555u, o2 = 0xffff6666u;
                        ret = side == 0 ? (orig71(facePtr, &o1, &o2) & 1u)
                                        : (live.box->cGZWinListBox::GetOutlineColors(&o1, &o2) ? 1u : 0u);
                        extra = {o1, o2};
                        break;
                    }
                    }
                    snap[side] = Capture(live.box, ret, extra);
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        ++ctx.cases;
        if (!drawfx::Same(ctx, logs[0], logs[1], "FaceAppearance", seed, errors)) return;
        if (!(snap[0] == snap[1])) {
            ctx.Fail("FaceAppearance op=%u seed=%u state differs", op, seed);
            return;
        }
    }
}
