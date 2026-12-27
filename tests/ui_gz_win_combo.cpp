// Differential tests for cGZWinCombo (src/ui/cGZWinCombo.*), through drawfx recording fakes (tests/drawfx.h).
// Every case builds the same object and fake world twice, runs the original on side 0 and ours on side 1,
// and compares the call log, return values, out-parameters, refcounts, and post-call state.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZLegacyHandlers.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "rz/MiscHelpersB.h"
#include "rz/StaticGetters.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "rz_timer_standins.h"
#include "shape.h"
#include "ui/cGZWinCombo.h"
#include "ui/cGZWinListBox.h"
#include "ui/cGZWinTextEdit.h"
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

template <typename R, typename... Args>
R CallSlot(void *obj, uint32_t slot, Args... args)
{
    using Fn = R(__thiscall *)(void *, Args...);
    uintptr_t vtAddr = 0;
    std::memcpy(&vtAddr, obj, sizeof(vtAddr));
    uintptr_t fnAddr = 0;
    std::memcpy(&fnAddr, reinterpret_cast<const uint8_t *>(vtAddr) + slot * sizeof(uintptr_t), sizeof(fnAddr));
    return reinterpret_cast<Fn>(fnAddr)(obj, args...);
}

// ---------------------------------------------------------------------------------------------------------
// Interface tables for drawfx recording fakes

constexpr std::array<Slot, 179> MakeComboWinSlots()
{
    std::array<Slot, 179> s{};
    for (size_t i = 0; i < 173; ++i) s[i] = fx_slots::cIGZWin.slots[i];
    s[173] = {0, Ret::Int, true, "GetTextEditChild", ""};
    s[174] = {0, Ret::Int, true, "CreateTextEdit", ""};
    s[175] = {1, Ret::Int, true, "GetElementPtr", "i"};
    s[176] = {2, Ret::Int, true, "LayoutChildren", "ii"};
    s[177] = {0, Ret::Int, true, "OpenDropList", ""};
    s[178] = {0, Ret::Int, true, "NotifySelectionChanged", ""};
    return s;
}
constexpr std::array<Slot, 179> kComboWinSlots = MakeComboWinSlots();
constexpr Iface kComboWin{"cGZWinCombo", 179, kComboWinSlots.data()};

constexpr std::array<Slot, 51> MakeComboFaceSlots()
{
    std::array<Slot, 51> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[3] = {0, Ret::Int, true, "GetWindow", ""};
    s[4] = {0, Ret::Int, true, "GetTextEdit", ""};
    s[5] = {0, Ret::Int, true, "GetOrCreateTextEdit", ""};
    s[6] = {1, Ret::Int, true, "SetComboFlagBits", "i"};
    s[7] = {1, Ret::Int, true, "SetComboFlags", "i"};
    s[8] = {1, Ret::Int, true, "ClearComboFlagBits", "i"};
    s[9] = {1, Ret::Int, true, "IsComboFlagSet", "i"};
    s[10] = {0, Ret::Int, true, "GetComboFlags", ""};
    s[11] = {1, Ret::Int, true, "SetFontObject", "a"};
    s[12] = {1, Ret::Int, true, "GetFont", "a"};
    s[13] = {1, Ret::Int, true, "SetFont", "i"};
    s[14] = {2, Ret::Int, true, "SetColorRGB", "ii"};
    s[15] = {2, Ret::Int, true, "GetColorRGB", "ia"};
    s[16] = {1, Ret::Int, true, "ResetColorRGB", "i"};
    s[17] = {0, Ret::Int, true, "IsEditable", ""};
    s[18] = {1, Ret::Int, true, "SetEditable", "b"};
    s[19] = {1, Ret::Int, true, "RemoveElementAt", "i"};
    s[20] = {1, Ret::Int, true, "RemoveElement", "a"};
    s[21] = {2, Ret::Int, true, "RemoveElements", "ii"};
    s[22] = {0, Ret::Int, true, "ClearElements", ""};
    s[23] = {3, Ret::Int, true, "AddElement", "aii"};
    s[24] = {2, Ret::Int, true, "SetInitialSelection", "ib"};
    s[25] = {2, Ret::Int, true, "GetSelection", "aa"};
    s[26] = {0, Ret::Int, true, "GetInitialSelection", ""};
    s[27] = {3, Ret::Int, true, "GetElementWithData", "iaa"};
    s[28] = {2, Ret::Int, true, "GetElement", "ia"};
    s[29] = {2, Ret::Int, true, "FindElement", "aa"};
    s[30] = {2, Ret::Int, true, "FindElementByData", "ai"};
    s[31] = {1, Ret::Int, true, "GetElementCount", "a"};
    s[32] = {2, Ret::Int, true, "SetArrowImage", "aa"};
    s[33] = {2, Ret::Int, true, "GetArrowImage", "aa"};
    s[34] = {1, Ret::Int, true, "SetArrowColor", "i"};
    s[35] = {1, Ret::Int, true, "GetArrowColor", "a"};
    s[36] = {1, Ret::Int, true, "SetButtonGutter", "i"};
    s[37] = {1, Ret::Int, true, "GetButtonGutter", "a"};
    s[38] = {2, Ret::Int, true, "SetGutters", "ii"};
    s[39] = {2, Ret::Int, true, "GetGutters", "aa"};
    s[40] = {1, Ret::Int, true, "GetSizeLimits", "a"};
    s[41] = {2, Ret::Int, true, "SetColor", "ii"};
    s[42] = {2, Ret::Int, true, "GetColor", "ia"};
    s[43] = {1, Ret::Int, true, "GetColorNative", "i"};
    s[44] = {1, Ret::Int, true, "ResetColor", "i"};
    s[45] = {1, Ret::Int, true, "SetHighlightColor", "i"};
    s[46] = {1, Ret::Int, true, "GetHighlightColor", "a"};
    s[47] = {1, Ret::Int, true, "SetAlpha", "f"};
    s[48] = {1, Ret::Int, true, "GetAlpha", "a"};
    s[49] = {1, Ret::Int, true, "SetOutlineColor", "i"};
    s[50] = {1, Ret::Int, true, "GetOutlineColor", "a"};
    return s;
}
constexpr std::array<Slot, 51> kComboFaceSlots = MakeComboFaceSlots();
constexpr Iface kComboFace{"cIGZWinCombo", 51, kComboFaceSlots.data()};

constexpr std::array<Slot, 173> MakeWinSlots()
{
    std::array<Slot, 173> s{};
    for (size_t i = 0; i < 173; ++i) s[i] = fx_slots::cIGZWin.slots[i];
    s[62] = {2, Ret::Int, true, "SetSize", "ii"};
    s[66] = {2, Ret::Int, true, "MoveTo", "ii"};
    s[79] = {1, Ret::Int, true, "SetID", "i"};
    s[83] = {2, Ret::Int, true, "SetFlag", "ii"};
    s[119] = {1, Ret::Int, true, "SetNativeBackgroundColor", "i"};
    return s;
}
constexpr std::array<Slot, 173> kWinSlots = MakeWinSlots();
constexpr Iface kWinIface{"cIGZWin", 173, kWinSlots.data()};

constexpr std::array<Slot, 13> MakeImageSlots()
{
    std::array<Slot, 13> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[9] = {0, Ret::Int, true, "GetWidth", ""};
    s[10] = {0, Ret::Int, true, "GetHeight", ""};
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
    s[41] = {5, Ret::Int, true, "BreakLine", "aiiai"};
    s[49] = {2, Ret::Int, true, "GetWidth", "ai"};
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
    return s;
}
constexpr std::array<Slot, 43> kCtrlMgrSlots = MakeCtrlMgrSlots();
constexpr Iface kCtrlMgr{"cIGZWinCtrlMgr", 43, kCtrlMgrSlots.data()};

constexpr std::array<Slot, 100> MakeTextEditFaceSlots()
{
    std::array<Slot, 100> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[5] = {0, Ret::Int, true, "GetWindow", ""};
    s[9] = {1, Ret::Int, true, "SetFontObject", "a"};
    s[12] = {2, Ret::Int, true, "SetColor", "ii"};
    s[15] = {2, Ret::Int, true, "SetColorRGB", "ii"};
    s[42] = {1, Ret::Int, true, "SetGutterX", "i"};
    s[44] = {1, Ret::Int, true, "SetGutterY", "i"};
    s[51] = {3, Ret::Int, true, "SetTextRaw", "aib"};
    s[82] = {1, Ret::Int, true, "SetFlagBits", "i"};
    s[84] = {1, Ret::Int, true, "ClearFlagBits", "i"};
    return s;
}
constexpr std::array<Slot, 100> kTextEditFaceSlots = MakeTextEditFaceSlots();
constexpr Iface kTextEditFace{"cIGZWinTextEdit", 100, kTextEditFaceSlots.data()};

constexpr std::array<Slot, 12> MakeCursorMgrSlots()
{
    std::array<Slot, 12> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[9] = {1, Ret::Int, true, "GetCursor", "i"};
    return s;
}
constexpr std::array<Slot, 12> kCursorMgrSlots = MakeCursorMgrSlots();
constexpr Iface kCursorMgrIface{"cIGZCursorManager", 12, kCursorMgrSlots.data()};

constexpr std::array<Slot, 8> MakeComSlots()
{
    std::array<Slot, 8> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[3] = {3, Ret::Int, true, "GetClassObject", "iia"};
    return s;
}
constexpr std::array<Slot, 8> kComSlots = MakeComSlots();
constexpr Iface kComIface{"cIGZCOM", 8, kComSlots.data()};

// ---------------------------------------------------------------------------------------------------------
// Shared fixture state

Fake gCtrlMgr, gCom, gWinMgr, gDc, gGraphicSys, gCursorMgr;
Fake gFont0, gFont1;
Fake gImgArrow, gImgAlt;
Fake gEditFace, gEditWin;
Fake gMainWin, gFallbackWin;
Fake gWinOverride, gFaceOverride;

bool gCtrlMgrNull = false;
bool gComSucceeds = true;
int32_t gDoModalResult = 0;

void *__cdecl StandCtrlMgr() { return gCtrlMgrNull ? nullptr : static_cast<void *>(&gCtrlMgr); }
cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&gCom); }

Fake gStubTimer;

constexpr std::array<Slot, 12> MakeTimerSlots()
{
    std::array<Slot, 12> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[3] = {1, Ret::Int, true, "SetPeriod", "i"};
    s[5] = {2, Ret::Int, true, "StartRepeating", "ia"};
    s[7] = {0, Ret::Int, true, "Stop", ""};
    s[8] = {0, Ret::Int, true, "IsActive", ""};
    s[9] = {2, Ret::Int, true, "SetCallback", "aa"};
    return s;
}
constexpr std::array<Slot, 12> kTimerSlots = MakeTimerSlots();
constexpr Iface kTimerIface{"cRZCallbackTimer", 12, kTimerSlots.data()};

void *__fastcall StubTimerCtor(void *self, void *)
{
    std::memset(self, 0, sizeof(cRZCallbackTimer));
    gStubTimer.Embed(self);
    return self;
}
void __fastcall StubTimerDtor(void *, void *) {}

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

uint32_t DcDrawStretched(Fake &f, const uint32_t *a)
{
    NoteRect("src", a[1]);
    NoteRect("dst", a[2]);
    return f.ret[39];
}

uint32_t FontGetWidth(Fake &, const uint32_t *a)
{
    NoteStr("fontw", a[0], a[1]);
    return a[1] * 11u + 3u;
}

uint32_t CtrlGetColor(Fake &, const uint32_t *a) { return 0xff000000u | ((a[0] ^ 0x123456u) & 0x00ffffffu); }
uint32_t CtrlGetFont(Fake &f, const uint32_t *a)
{
    return (a[0] == cGZWinCombo::kDefaultFontId) ? f.value[0] : f.value[1];
}
uint32_t CtrlGetImage(Fake &f, const uint32_t *) { return f.value[2]; }

uint32_t ComGetClassObject(Fake &, const uint32_t *a)
{
    if (gComSucceeds && a[0] == cIGZWinTextEdit::kClassID && a[1] == cIGZWinTextEdit::kIID) {
        const uint32_t facePtr = P(&gEditFace);
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &facePtr, 4);
        return 1;
    }
    return 0;
}

uint32_t EditSetTextRaw(Fake &, const uint32_t *a)
{
    NoteStr("settext", a[0], a[1]);
    return 1;
}

uint32_t FallbackDoMessage(Fake &, const uint32_t *a)
{
    const auto *msg = reinterpret_cast<const cGZMessage *>(uintptr_t(a[0]));
    if (msg != nullptr) {
        drawfx::Note("fb_msg_id", msg->mId);
        drawfx::Note("fb_msg_p1", msg->mData1);
        drawfx::Note("fb_msg_p2", msg->mNumber);
        drawfx::Note("fb_msg_p3", msg->mData3);
    }
    return 1;
}

uint32_t WinMgrDoModal(Fake &, const uint32_t *a)
{
    // Inspect the modal drop list box passed in a[0] and record its configured state so mutations
    // to OpenDropList's list configuration are caught.
    auto *list = reinterpret_cast<cGZWinListBox *>(uintptr_t(a[0]));
    if (list != nullptr) {
        drawfx::Note("modal_id", list->mID);
        drawfx::Note("modal_l", static_cast<uint32_t>(list->mArea[0]));
        drawfx::Note("modal_t", static_cast<uint32_t>(list->mArea[1]));
        drawfx::Note("modal_r", static_cast<uint32_t>(list->mArea[2]));
        drawfx::Note("modal_b", static_cast<uint32_t>(list->mArea[3]));
        drawfx::Note("modal_bg", list->mBackgroundColor);
        drawfx::Note("modal_font", list->mFont.Get() ? 1u : 0u);
        for (uint32_t i = 0; i < 6; ++i) drawfx::Note("modal_col", list->mColors[i]);
        drawfx::Note("modal_outline", list->mOutline ? 1u : 0u);
        drawfx::Note("modal_gx", static_cast<uint32_t>(static_cast<uint8_t>(list->mGutterX)));
        drawfx::Note("modal_gy", static_cast<uint32_t>(static_cast<uint8_t>(list->mGutterY)));
        drawfx::Note("modal_count", static_cast<uint32_t>(list->mElementCount));
        drawfx::Note("modal_sel", static_cast<uint32_t>(list->mSelection));
        drawfx::Note("modal_flags", list->mFlags);
        list->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gWinMgr);
    }
    return static_cast<uint32_t>(gDoModalResult);
}

uint32_t GfxNativeToRgb(Fake &, const uint32_t *a)
{
    const uint8_t r = static_cast<uint8_t>((a[0] >> 16) & 0xffu);
    const uint8_t g = static_cast<uint8_t>((a[0] >> 8) & 0xffu);
    const uint8_t b = static_cast<uint8_t>(a[0] & 0xffu);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &r, 1);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &g, 1);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[3])), &b, 1);
    return 1;
}

uint32_t GfxRgbToNative(Fake &, const uint32_t *a)
{
    return 0xff000000u | ((a[0] & 0xffu) << 16) | ((a[1] & 0xffu) << 8) | (a[2] & 0xffu);
}

void ResetFakes()
{
    drawfx::ResetAll();
    gCtrlMgrNull = false;
    gComSucceeds = true;
    gDoModalResult = 0;

    gCtrlMgr.Reset<kCtrlMgr>(1);
    gCom.Reset<kComIface>(2);
    gWinMgr.Reset<fx_slots::cIGZWinMgr>(3);
    gDc.Reset<fx_slots::cIGZDrawContext>(4);
    gGraphicSys.Reset<fx_slots::cIGZGraphicSystem>(5);
    gFont0.Reset<kFont>(6);
    gFont1.Reset<kFont>(7);
    gImgArrow.Reset<kImage>(8);
    gImgAlt.Reset<kImage>(9);
    gEditFace.Reset<kTextEditFace>(10);
    gEditWin.Reset<kWinIface>(11);
    gMainWin.Reset<kWinIface>(12);
    gFallbackWin.Reset<kWinIface>(13);
    gStubTimer.Reset<kTimerIface>(14);
    gCursorMgr.Reset<kCursorMgrIface>(15);

    gGraphicSys.On(34, GfxRgbToNative);
    gGraphicSys.On(36, GfxNativeToRgb);
    const uint32_t gfxPtr = P(&gGraphicSys);
    std::memcpy(GameAddress<uint8_t>(0x10f51a4), &gfxPtr, 4);

    gCtrlMgr.On(5, CtrlGetFont);
    gCtrlMgr.On(7, CtrlGetImage);
    gCtrlMgr.On(32, CtrlGetColor);
    gCtrlMgr.value[0] = P(&gFont0);
    gCtrlMgr.value[1] = P(&gFont1);
    gCtrlMgr.value[2] = P(&gImgArrow);

    gCom.On(3, ComGetClassObject);
    gWinMgr.Returns(22, 1u);
    gWinMgr.Returns(33, P(&gCursorMgr));
    gWinMgr.On(42, WinMgrDoModal);
    gDc.On(36, DcFillRect);
    gDc.On(39, DcDrawStretched);
    gFont0.Returns(35, 14);
    gFont1.Returns(35, 16);
    gFont0.On(49, FontGetWidth);
    gFont1.On(49, FontGetWidth);

    gImgArrow.Returns(9, 48);
    gImgArrow.Returns(10, 14);
    gImgAlt.Returns(9, 64);
    gImgAlt.Returns(10, 20);

    gEditFace.Returns(5, P(&gEditWin));
    gEditFace.On(51, EditSetTextRaw);
    gEditWin.Returns(0, 0u);
    gEditWin.Returns(4, 1u);
    gEditWin.Returns(7, 1u);
    gEditWin.Returns(12, 1u);
    gFallbackWin.On(3, FallbackDoMessage);
    gMainWin.Returns(49, 800);
    drawfx::gLog.clear();
    if (drawfx::gLog.capacity() < 4096) drawfx::gLog.reserve(4096);
}

// Snapshot the observable state of a cGZWinCombo (normalizing vtable words via vt_pairs and comparing list items
// by value rather than heap pointer addresses).
struct ComboSnapshot {
    uint32_t vt0;
    uint32_t vt248;
    uint32_t flags;
    uint32_t id;
    int32_t area[4];
    int32_t screenArea[4];
    int32_t localArea[4];
    uint32_t nativeBgColor;
    uint32_t comboFlags;
    int32_t selection;
    uint8_t dropDownOpen;
    int32_t elementCount;
    uint32_t fontId;
    uint32_t fontTag;
    uint32_t colors[6];
    uint8_t editable;
    uint32_t arrowImgTag;
    int32_t arrowSrcX;
    int32_t arrowSrcY;
    int32_t arrowWidth;
    int32_t arrowHeight;
    int32_t arrowDrawX;
    int32_t arrowDrawY;
    int32_t arrowFrameX;
    int8_t buttonGutter;
    int8_t gutterX;
    int8_t gutterY;
    uint8_t dropWidthDirty;
    int32_t maxItemWidth;
    std::vector<std::pair<std::string, uint32_t>> items;

    bool operator==(const ComboSnapshot &o) const = default;
};

uint32_t PointerTag(const void *p)
{
    if (!p) return 0;
    if (p == &gFont0) return 6;
    if (p == &gFont1) return 7;
    if (p == &gImgArrow) return 8;
    if (p == &gImgAlt) return 9;
    return 0xbeef;
}

ComboSnapshot SnapshotCombo(const cGZWinCombo *c)
{
    ComboSnapshot s{};
    uint32_t rawVt0 = 0, rawVt248 = 0;
    std::memcpy(&rawVt0, c, 4);
    std::memcpy(&rawVt248, reinterpret_cast<const uint8_t *>(c) + 0xf8, 4);
    s.vt0 = vtpair::ToGame(rawVt0);
    s.vt248 = vtpair::ToGame(rawVt248);
    s.flags = c->mFlags;
    s.id = c->mID;
    std::memcpy(s.area, c->mArea, sizeof(s.area));
    std::memcpy(s.screenArea, c->mScreenArea, sizeof(s.screenArea));
    std::memcpy(s.localArea, c->mLocalArea, sizeof(s.localArea));
    s.nativeBgColor = c->mBackgroundColor;
    s.comboFlags = c->mComboFlags;
    s.selection = c->mSelection;
    s.dropDownOpen = c->mDropDownOpen ? 1 : 0;
    s.elementCount = c->mElementCount;
    s.fontId = c->mFontId;
    s.fontTag = PointerTag(c->mFont.Get());
    std::memcpy(s.colors, c->mColors, sizeof(s.colors));
    s.editable = c->mEditable ? 1 : 0;
    s.arrowImgTag = PointerTag(c->mArrowImage);
    s.arrowSrcX = c->mArrowSrcX;
    s.arrowSrcY = c->mArrowSrcY;
    s.arrowWidth = c->mArrowWidth;
    s.arrowHeight = c->mArrowHeight;
    s.arrowDrawX = c->mArrowDrawX;
    s.arrowDrawY = c->mArrowDrawY;
    s.arrowFrameX = c->mArrowFrameX;
    s.buttonGutter = c->mButtonGutter;
    s.gutterX = c->mGutterX;
    s.gutterY = c->mGutterY;
    s.dropWidthDirty = c->mDropWidthDirty ? 1 : 0;
    s.maxItemWidth = c->mMaxItemWidth;
    for (const auto &item : c->mItems) {
        s.items.emplace_back(item.text.mString, item.data);
    }
    return s;
}

template <typename Fn>
void CallThroughBoth(difftest::Context &ctx, const char *label, Fn &&body)
{
    ScopedImageBytes<4> saveGfx(0x10f51a4);
    ScopedImageBytes<24> saveSwScales(cRZStopwatch::kScalesRva);
    shape::CodePatch patchNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch patchDel{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch patchQpc{0x1c95c4u, &cRZStopwatch::ReadPerformanceCounter};
    shape::StandIn timerCtor{0x9ccf32u, reinterpret_cast<void *>(&cRZCallbackTimer_Constructor), &StubTimerCtor};
    shape::StandIn timerDtor{0x9ccfa9u, reinterpret_cast<void *>(&cRZCallbackTimer_Destructor), &StubTimerDtor};
    TimerStandIns timers;
    shape::StandIn ctrlStand{0x9c5baa, &GetCachedServiceObjectB, &StandCtrlMgr};
    shape::StandIn comStand{0x1ae18d, &GZCOM, &StandGZCOM};

    drawfx::Log logs[2];
    ComboSnapshot snaps[2];
    std::vector<uint32_t> extra[2];

    for (int side = 0; side < 2; ++side) {
        ResetFakes();
        drawfx::gLog.clear();
        auto origCtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9565cb);
        auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0x9566b0);

        alignas(16) uint8_t storage[sizeof(cGZWinCombo)];
        std::memset(storage, 0xaa, sizeof(storage));
        cGZWinCombo *combo = nullptr;
        if (side == 0) {
            combo = static_cast<cGZWinCombo *>(origCtor(storage, 1));
        } else {
            combo = new (storage) cGZWinCombo(true);
        }
        combo->mRefCount = 1;
        combo->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gWinMgr);
        combo->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDc);
        combo->mUserData = P(&gFallbackWin);
        combo->mScreenArea[0] = 10;
        combo->mScreenArea[1] = 20;
        combo->mScreenArea[2] = 110;
        combo->mScreenArea[3] = 44;
        combo->mLocalArea[0] = 0;
        combo->mLocalArea[1] = 0;
        combo->mLocalArea[2] = 100;
        combo->mLocalArea[3] = 24;
        combo->mArea[0] = 10;
        combo->mArea[1] = 20;
        combo->mArea[2] = 110;
        combo->mArea[3] = 44;

        drawfx::gLog.clear();
        body(side, combo, extra[side]);
        logs[side] = drawfx::gLog;
        snaps[side] = SnapshotCombo(combo);

        // Detach static drawfx::Fake child (&gEditWin) before destroying combo so cGZWin's destructor/Hide
        // does not treat the Fake as a real cGZWin subobject; real heap children (e.g. CreateTextEdit fallback)
        // remain attached and are destroyed normally.
        if (combo->mChildren != nullptr) {
            combo->mChildren->windows.remove(reinterpret_cast<ifaces::cIGZWin *>(&gEditWin));
        }

        // Cleanly destroy without polluting the test log.
        drawfx::gLog.clear();
        if (side == 0) {
            origDtor(combo);
        } else {
            combo->~cGZWinCombo();
        }
    }

    // Normalize cGZWinTextEdit's timer callback addresses (original image RVAs vs our compiled functions)
    // recorded when CreateTextEdit constructs a fallback cGZWinTextEdit (same pattern as ui_gz_win_text_edit.cpp).
    const uint32_t origCaretCb = drawfx::Ptr(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ctx.Original<void(__cdecl *)(void *)>(0x94d3a8))));
    const uint32_t origScrollCb = drawfx::Ptr(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(
        ctx.Original<void(__cdecl *)(void *)>(0x951179))));
    const uint32_t ourCaretCb = drawfx::Ptr(P(reinterpret_cast<const void *>(&cGZWinTextEdit::CaretTimerCallback)));
    const uint32_t ourScrollCb = drawfx::Ptr(P(reinterpret_cast<const void *>(&cGZWinTextEdit::ScrollTimerCallback)));
    for (drawfx::Call &c : logs[0]) {
        for (uint32_t &w : c.words) {
            if (w == origCaretCb) w = ourCaretCb;
            if (w == origScrollCb) w = ourScrollCb;
        }
    }

    if (extra[0] != extra[1]) {
        ctx.Fail("%s: return/extra values differ", label);
    }
    if (snaps[0] != snaps[1]) {
        ctx.Fail("%s: post-call state differs", label);
    }
    if (logs[0] != logs[1]) {
        ctx.Fail("%s: call log differs", label);
    }
    ++ctx.cases;
}

// Helper to attach a child edit window to a cGZWinCombo using real cGZWin::InsertChild.
// Note: gEditWin's QueryInterface returns gEditFace when asked for cIGZWinTextEdit::kIID.
void AttachFakeEditChild(cGZWinCombo *combo)
{
    gEditWin.Returns(7, 1u);
    gEditWin.Returns(78, cGZWinCombo::kTextEditId);
    gEditWin.On(0, [](Fake &, const uint32_t *a) -> uint32_t {
        if (a[0] == cIGZWinTextEdit::kIID) {
            const uint32_t facePtr = P(&gEditFace);
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &facePtr, 4);
            return 1;
        }
        return 0;
    });
    combo->InsertChild(reinterpret_cast<ifaces::cIGZWin *>(&gEditWin));
}

} // namespace

// =========================================================================================================
// 1. Lifecycle: Create (0x92f716), Construct (0x9565cb), Destruct (0x9566b0), DeletingDestructor (0x9566ea),
//    QueryInterface (0x956da8 / thunk 0x956de2), AddRef/Release on both faces, Adapter Construct.

DIFF_TEST(cGZWinCombo_Lifecycle, 0x92f716)
{
    // Also covers: 0x9565cb (cGZWinCombo::cGZWinCombo), 0x9566b0 (~cGZWinCombo), 0x9566ea (DeletingDestructor),
    // 0x956da8 (QueryInterface), 0x956de2 (QueryInterface +0xf8 thunk).
    ScopedImageBytes<4> saveGfx(0x10f51a4);
    shape::CodePatch patchNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch patchDel{0x824624u, shape::CodeOf(&GameDelete)};
    shape::StandIn ctrlStand{0x9c5baa, &GetCachedServiceObjectB, &StandCtrlMgr};

    auto origCreate = ctx.Original<void *(__cdecl *)()>(0x92f716);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9565cb);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x9566ea);

    // 1a. COM factory Create() and DeletingDestructor(flags=1)
    {
        drawfx::Log logs[2];
        ComboSnapshot snaps[2];
        for (int side = 0; side < 2; ++side) {
            ResetFakes();
            drawfx::gLog.clear();
            cGZWinCombo *obj = side == 0 ? static_cast<cGZWinCombo *>(origCreate()) : cGZWinCombo::Create();
            snaps[side] = SnapshotCombo(obj);
            obj->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gWinMgr);
            if (side == 0) {
                origDelDtor(obj, 1);
            } else {
                CallSlot<void *>(obj, 170, 1u);
            }
            logs[side] = drawfx::gLog;
        }
        if (snaps[0] != snaps[1] || logs[0] != logs[1]) {
            ctx.Fail("Create/DeletingDestructor(1) mismatch");
        }
        ++ctx.cases;
    }

    // 1b. Construct(editable) with 0, 1, 0x100 (low byte 0), 0x101 (low byte 1), plus Adapter check
    const uint32_t editVals[] = {0u, 1u, 0x100u, 0x101u};
    for (uint32_t ev : editVals) {
        drawfx::Log logs[2];
        ComboSnapshot snaps[2];
        for (int side = 0; side < 2; ++side) {
            ResetFakes();
            drawfx::gLog.clear();
            alignas(16) uint8_t mem[sizeof(cGZWinCombo)];
            std::memset(mem, 0x55, sizeof(mem));
            cGZWinCombo *obj = side == 0
                                   ? static_cast<cGZWinCombo *>(origCtor(mem, ev))
                                   : cGZWinComboAdapters::Construct(mem, nullptr, ev);
            snaps[side] = SnapshotCombo(obj);
            obj->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gWinMgr);
            if (side == 0) {
                origDelDtor(obj, 0);
            } else {
                CallSlot<void *>(obj, 170, 0u);
            }
            logs[side] = drawfx::gLog;
        }
        if (snaps[0] != snaps[1] || logs[0] != logs[1]) {
            ctx.Fail("Construct(editable) mismatch");
        }
        ++ctx.cases;
    }

    // 1c. QueryInterface (both +0 and +0xf8 faces) and AddRef/Release through +0xf8 thunk
    CallThroughBoth(ctx, "QueryInterface", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        auto *face = static_cast<cIGZWinCombo *>(combo);
        const uint32_t iids[] = {cIGZWinCombo::kIID, cIGZWin::kIid, 0x00000001u, 0x11223344u};
        for (uint32_t iid : iids) {
            void *p0 = reinterpret_cast<void *>(0xdeadbeefu);
            const bool ok0 = CallSlot<uint8_t>(combo, 0, iid, &p0) != 0;
            out.push_back(ok0 ? 1u : 0u);
            out.push_back(ok0 ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p0) -
                                                      reinterpret_cast<uintptr_t>(combo))
                              : 0xffffu);
            if (ok0) CallSlot<uint32_t>(p0, 2);

            // Through +0xf8 face (exercises 0x956de2 adjustor thunk)
            void *p1 = reinterpret_cast<void *>(0xdeadbeefu);
            const bool ok1 = CallSlot<uint8_t>(face, 0, iid, &p1) != 0;
            out.push_back(ok1 ? 1u : 0u);
            out.push_back(ok1 ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p1) -
                                                      reinterpret_cast<uintptr_t>(combo))
                              : 0xffffu);
            if (ok1) CallSlot<uint32_t>(p1, 2);
        }
        // Null ppv on matching and non-matching IID
        out.push_back(CallSlot<uint8_t>(combo, 0, cIGZWinCombo::kIID, static_cast<void **>(nullptr)));
        out.push_back(CallSlot<uint8_t>(face, 0, cIGZWinCombo::kIID, static_cast<void **>(nullptr)));
        out.push_back(CallSlot<uint8_t>(combo, 0, 0x11223344u, static_cast<void **>(nullptr)));

        // AddRef / Release through +0xf8 face
        out.push_back(CallSlot<uint32_t>(face, 1));
        out.push_back(CallSlot<uint32_t>(face, 2));
    });

    // 1d. Destructor with mArrowImage, mFont, and mItems populated
    CallThroughBoth(ctx, "DestructPopulated", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        auto *face = static_cast<cIGZWinCombo *>(combo);
        CallSlot<uint8_t>(face, 32, reinterpret_cast<cIGZLegacyImage *>(&gImgArrow),
                                 static_cast<const int32_t *>(nullptr));
        CallSlot<void>(face, 11, reinterpret_cast<cIGZUnknown *>(&gFont0));
        cRZString itemText("Alpha");
        CallSlot<uint8_t>(face, 23, itemText.AsInterface(), -2, 42u);
        out.push_back(static_cast<uint32_t>(combo->mElementCount));
    });
}

// =========================================================================================================
// 2. Primary cGZWin overrides: DoMessage (0x956738), Activate (0x956b72), Teardown (0x95747c),
//    SetArea (0x956efb), SetFlag (0x9571c4), Draw (0x9567fd), SetNativeBackgroundColor (0x957195),
//    OnKeyDown (0x95677c), OnKeyUp (0x93755f), OnMouseDown (0x9567f0).

DIFF_TEST(cGZWinCombo_PrimaryOverrides, 0x956738)
{
    // Also covers: 0x956b72 (Activate), 0x95747c (Teardown), 0x956efb (SetArea), 0x9571c4 (SetFlag),
    // 0x9567fd (Draw), 0x957195 (SetNativeBackgroundColor), 0x95677c (OnKeyDown), 0x93755f (OnKeyUp),
    // 0x9567f0 (OnMouseDown).

    // 2a. DoMessage: kNotifyKey, kNotifyMouseDown (editable 0 & 1), kNotifyMouseDownR (editable 0 & 1), unknown msg
    CallThroughBoth(ctx, "DoMessage", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        combo->mFont.Assign(reinterpret_cast<cIGZFont *>(&gFont0));
        cGZMessage msg{};
        msg.mId = cGZWinTextEdit::kNotifyKey;
        out.push_back(CallSlot<uint8_t>(combo, 3, &msg));

        combo->mEditable = true;
        msg.mId = cGZWinTextEdit::kNotifyMouseDown;
        out.push_back(CallSlot<uint8_t>(combo, 3, &msg));
        msg.mId = cGZWinTextEdit::kNotifyMouseDownR;
        out.push_back(CallSlot<uint8_t>(combo, 3, &msg));

        drawfx::Note("do_msg_editable_false", 0);
        combo->mEditable = false;
        msg.mId = cGZWinTextEdit::kNotifyMouseDown;
        out.push_back(CallSlot<uint8_t>(combo, 3, &msg));
        msg.mId = cGZWinTextEdit::kNotifyMouseDownR;
        out.push_back(CallSlot<uint8_t>(combo, 3, &msg));

        msg.mId = 0x12345678u;
        out.push_back(CallSlot<uint8_t>(combo, 3, &msg));
    });

    // 2b. Activate: full default setup, already activated, CtrlMgr null, no font failure, pre-configured values
    CallThroughBoth(ctx, "Activate_Defaults", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        AttachFakeEditChild(combo);
        cRZString s0("  One  ");
        CallSlot<uint8_t>(static_cast<cIGZWinCombo *>(combo), 23, s0.AsInterface(), -2, 1u);
        combo->mSelection = 0;
        out.push_back(CallSlot<uint8_t>(combo, 4));
        // Second call hits IsActivated() early return
        out.push_back(CallSlot<uint8_t>(combo, 4));
    });

    CallThroughBoth(ctx, "Activate_CustomFontAndPreset", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        AttachFakeEditChild(combo);
        combo->mFontId = 0x11223344u;
        combo->mFlags |= 2u;
        combo->mColors[1] = 0xff111111u;
        combo->mColors[2] = 0xff222222u;
        combo->mColors[3] = 0xff333333u;
        combo->mColors[5] = 0xff555555u;
        CallSlot<uint8_t>(static_cast<cIGZWinCombo *>(combo), 32,
                                 reinterpret_cast<cIGZLegacyImage *>(&gImgAlt),
                                 static_cast<const int32_t *>(nullptr));
        out.push_back(CallSlot<uint8_t>(combo, 4));
    });

    CallThroughBoth(ctx, "Activate_NoFontFails", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        gCtrlMgr.value[0] = 0;
        gCtrlMgr.value[1] = 0;
        out.push_back(CallSlot<uint8_t>(combo, 4));
    });

    CallThroughBoth(ctx, "Activate_CtrlMgrNull", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        gCtrlMgrNull = true;
        out.push_back(CallSlot<uint8_t>(combo, 4));
        // Now with mFont already set and CtrlMgr null
        AttachFakeEditChild(combo);
        combo->mFont.Assign(reinterpret_cast<cIGZFont *>(&gFont0));
        out.push_back(CallSlot<uint8_t>(combo, 4));
    });

    // 2c. Teardown: with and without arrow image & font
    CallThroughBoth(ctx, "Teardown", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        out.push_back(CallSlot<uint8_t>(combo, 5));
        CallSlot<uint8_t>(static_cast<cIGZWinCombo *>(combo), 32,
                                 reinterpret_cast<cIGZLegacyImage *>(&gImgArrow),
                                 static_cast<const int32_t *>(nullptr));
        combo->mFont.Assign(reinterpret_cast<cIGZFont *>(&gFont0));
        out.push_back(CallSlot<uint8_t>(combo, 5));
    });

    // 2d. SetArea: clamped below min, unchanged size, changed width, changed height
    CallThroughBoth(ctx, "SetArea", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        AttachFakeEditChild(combo);
        // Same size as current (100x24) -> skips LayoutChildren
        CallSlot<void>(combo, 64, 5, 6, 105, 30);
        // Smaller than min limits -> clamped to minWidth/minHeight, calls LayoutChildren
        CallSlot<void>(combo, 64, 10, 20, 12, 22);
        // Asymmetric min limits (left = 16 + 8 + 1 = 25 > top = 16): width=20 must clamp to left, not top
        combo->mButtonGutter = 8;
        CallSlot<void>(combo, 64, 10, 20, 30, 50);
        out.push_back(static_cast<uint32_t>(combo->mArea[2] - combo->mArea[0]));
        out.push_back(static_cast<uint32_t>(combo->mArea[3] - combo->mArea[1]));
        // Larger -> calls LayoutChildren
        CallSlot<void>(combo, 64, 10, 20, 160, 60);
        out.push_back(static_cast<uint32_t>(combo->mArea[2] - combo->mArea[0]));
        out.push_back(static_cast<uint32_t>(combo->mArea[3] - combo->mArea[1]));
    });

    // 2e. SetFlag: mask=2 with mDropDownOpen, mask!=2, mask=2 value=0/1/0x100/0x101
    CallThroughBoth(ctx, "SetFlag", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        AttachFakeEditChild(combo);
        combo->mArrowSrcX = 4;
        combo->mArrowWidth = 12;
        combo->mDropDownOpen = true;
        out.push_back(CallSlot<uint32_t>(combo, 83, 2u, 1u));
        out.push_back(CallSlot<uint32_t>(combo, 83, 6u, 1u));
        out.push_back(CallSlot<uint32_t>(combo, 83, 4u, 1u));
        combo->mDropDownOpen = false;
        out.push_back(CallSlot<uint32_t>(combo, 83, 2u, 1u));
        out.push_back(static_cast<uint32_t>(combo->mArrowFrameX));
        out.push_back(CallSlot<uint32_t>(combo, 83, 2u, 0u));
        out.push_back(static_cast<uint32_t>(combo->mArrowFrameX));
        out.push_back(CallSlot<uint32_t>(combo, 83, 2u, 0x100u));
        out.push_back(static_cast<uint32_t>(combo->mArrowFrameX));
        out.push_back(CallSlot<uint32_t>(combo, 83, 2u, 0x101u));
        out.push_back(static_cast<uint32_t>(combo->mArrowFrameX));
    });

    // 2f. Draw: bevel (dropped=false & dropped=true) and image blit
    CallThroughBoth(ctx, "Draw", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        combo->mLocalArea[0] = 3;
        combo->mLocalArea[1] = 5;
        combo->mArrowDrawX = 80;
        combo->mArrowDrawY = 2;
        combo->mArrowWidth = 16;
        combo->mArrowHeight = 14;
        combo->mColors[5] = 0xff336699u;
        combo->mDropDownOpen = false;
        out.push_back(CallSlot<uint8_t>(combo, 101));
        combo->mDropDownOpen = true;
        out.push_back(CallSlot<uint8_t>(combo, 101));

        // Now with arrow image
        combo->mDropDownOpen = false;
        combo->mArrowImage = reinterpret_cast<cIGZLegacyImage *>(&gImgArrow);
        combo->mArrowSrcX = 4;
        combo->mArrowSrcY = 8;
        combo->mArrowFrameX = 20;
        out.push_back(CallSlot<uint8_t>(combo, 101));
    });

    // 2g. SetNativeBackgroundColor: without and with edit child
    CallThroughBoth(ctx, "SetNativeBackgroundColor", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        CallSlot<void>(combo, 119, 0xff112233u);
        AttachFakeEditChild(combo);
        CallSlot<void>(combo, 119, 0xff445566u);
        out.push_back(combo->mBackgroundColor);
    });

    // 2h. OnKeyDown, OnKeyUp (folded 0x93755f), OnMouseDown
    CallThroughBoth(ctx, "InputHandlers", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        AttachFakeEditChild(combo);
        combo->mFont.Assign(reinterpret_cast<cIGZFont *>(&gFont0));
        cRZString a("A"), b("B"), c("C");
        auto *face = static_cast<cIGZWinCombo *>(combo);
        CallSlot<uint8_t>(face, 23, a.AsInterface(), -2, 1u);
        CallSlot<uint8_t>(face, 23, b.AsInterface(), -2, 2u);
        CallSlot<uint8_t>(face, 23, c.AsInterface(), -2, 3u);
        combo->mSelection = 1;

        out.push_back(CallSlot<uint8_t>(combo, 151, 0x26u, 0u)); // VK_UP -> 0
        out.push_back(static_cast<uint32_t>(combo->mSelection));
        out.push_back(CallSlot<uint8_t>(combo, 151, 0x28u, 0u)); // VK_DOWN -> 1
        out.push_back(static_cast<uint32_t>(combo->mSelection));
        gDoModalResult = 2;
        out.push_back(CallSlot<uint8_t>(combo, 151, 0x28u, 4u)); // Alt+VK_DOWN -> OpenDropList
        out.push_back(static_cast<uint32_t>(combo->mSelection));
        out.push_back(CallSlot<uint8_t>(combo, 151, 0x41u, 1u)); // Other key -> forward
        out.push_back(CallSlot<uint8_t>(combo, 152, 0x41u, 2u)); // OnKeyUp (folded 0x93755f) -> forward
        gDoModalResult = 0;
        out.push_back(CallSlot<uint8_t>(combo, 155, 5, 5, 1u));  // OnMouseDown -> OpenDropList
        out.push_back(static_cast<uint32_t>(combo->mSelection));
    });
}

// =========================================================================================================
// 3. Own virtual slots (+0, slots 173..178): GetTextEditChild (0x957a3a), CreateTextEdit (0x9574b2),
//    GetElementPtr (0x957a06), LayoutChildren (0x957a6d), OpenDropList (0x957628),
//    NotifySelectionChanged (0x957ae8).

DIFF_TEST(cGZWinCombo_OwnVirtuals, 0x9574b2)
{
    // Also covers: 0x957a3a (GetTextEditChild), 0x957a06 (GetElementPtr), 0x957a6d (LayoutChildren),
    // 0x957628 (OpenDropList), 0x957ae8 (NotifySelectionChanged).

    // 3a. CreateTextEdit via COM GetClassObject (succeeds), already exists, and fallback new cGZWinTextEdit
    CallThroughBoth(ctx, "CreateTextEdit_COM", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        combo->mFont.Assign(reinterpret_cast<cIGZFont *>(&gFont0));
        combo->mGutterX = -2;
        combo->mGutterY = 4;
        combo->mEditable = false;
        gComSucceeds = true;
        // Make gEditWin answer QI for cIGZWinTextEdit after InsertChild so second call sees it!
        gEditWin.Returns(7, 1u);
        gEditWin.Returns(78, cGZWinCombo::kTextEditId);
        gEditWin.On(0, [](Fake &, const uint32_t *a) -> uint32_t {
            if (a[0] == cIGZWinTextEdit::kIID) {
                const uint32_t facePtr = P(&gEditFace);
                std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &facePtr, 4);
                return 1;
            }
            return 0;
        });
        out.push_back(CallSlot<uint8_t>(combo, 174));
        // Second call finds existing edit child and returns 1 immediately
        out.push_back(CallSlot<uint8_t>(combo, 174));
    });

    CallThroughBoth(ctx, "CreateTextEdit_Fallback", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        combo->mFont.Assign(reinterpret_cast<cIGZFont *>(&gFont0));
        combo->mEditable = true;
        gComSucceeds = false;
        // Return 0 from IsWindowRegistered so InsertChild exercises the fallback creation + all setup calls
        // and returns false without activating a full cGZWinTextEdit (which is verified in its own test).
        gWinMgr.Returns(22, 0u);
        const bool ok = CallSlot<uint8_t>(combo, 174) != 0;
        out.push_back(ok ? 1u : 0u);
    });

    // 3b. GetElementPtr: empty, negative, 0, middle, last, out-of-range
    CallThroughBoth(ctx, "GetElementPtr", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        out.push_back(CallSlot<void *>(combo, 175, 0) != nullptr ? 1u : 0u);
        auto *face = static_cast<cIGZWinCombo *>(combo);
        cRZString s0("Zero"), s1("One"), s2("Two");
        CallSlot<uint8_t>(face, 23, s0.AsInterface(), -2, 10u);
        CallSlot<uint8_t>(face, 23, s1.AsInterface(), -2, 20u);
        CallSlot<uint8_t>(face, 23, s2.AsInterface(), -2, 30u);
        const int32_t idxs[] = {-1, 0, 1, 2, 3};
        for (int32_t idx : idxs) {
            auto *ptr = CallSlot<cGZWinCombo::ComboItem *>(combo, 175, idx);
            out.push_back(ptr ? ptr->data : 0xffffffffu);
        }
    });

    // 3c. LayoutChildren: without/with arrow image, without/with edit child
    CallThroughBoth(ctx, "LayoutChildren", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        combo->mArrowWidth = 18;
        combo->mArrowHeight = 10;
        combo->mButtonGutter = 2;
        out.push_back(CallSlot<uint8_t>(combo, 176, 120, 30));
        AttachFakeEditChild(combo);
        combo->mArrowImage = reinterpret_cast<cIGZLegacyImage *>(&gImgArrow);
        combo->mArrowHeight = 14;
        out.push_back(CallSlot<uint8_t>(combo, 176, 140, 30));
    });

    // 3d. OpenDropList: already open, normal, auto-size dirty + cached + mainWin clamp + fallback 1024 clamp
    CallThroughBoth(ctx, "OpenDropList_Branches", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        AttachFakeEditChild(combo);
        combo->mFont.Assign(reinterpret_cast<cIGZFont *>(&gFont0));
        auto *face = static_cast<cIGZWinCombo *>(combo);
        cRZString s0("Short"), s1("MuchLongerItemText");
        CallSlot<uint8_t>(face, 23, s0.AsInterface(), -2, 100u);
        CallSlot<uint8_t>(face, 23, s1.AsInterface(), -2, 200u);

        // Already open -> returns false
        combo->mDropDownOpen = true;
        out.push_back(CallSlot<uint8_t>(combo, 177));
        combo->mDropDownOpen = false;

        // Normal (flag 1 off), all colors set
        combo->mColors[0] = 0xff101010u;
        combo->mColors[1] = 0xff202020u;
        combo->mColors[2] = 0xff303030u;
        combo->mColors[3] = 0xff404040u;
        combo->mColors[4] = 0xff505050u;
        gDoModalResult = 1;
        out.push_back(CallSlot<uint8_t>(combo, 177));

        // Auto-size on, dirty, no main window (clamps to 1024), unset colors
        combo->mColors[0] = cGZWinCombo::kUnsetColor;
        combo->mColors[1] = cGZWinCombo::kUnsetColor;
        combo->mColors[2] = cGZWinCombo::kUnsetColor;
        combo->mColors[3] = cGZWinCombo::kUnsetColor;
        combo->mColors[4] = cGZWinCombo::kUnsetColor;
        combo->mComboFlags = cGZWinCombo::kFlagAutoSizeDropWidth;
        combo->mDropWidthDirty = true;
        gDoModalResult = 0;
        out.push_back(CallSlot<uint8_t>(combo, 177));

        // Auto-size on, not dirty (uses cached mMaxItemWidth), with main window narrower than dropWidth
        gWinMgr.Returns(3, P(&gMainWin));
        gMainWin.Returns(49, 120); // maxWidth = 104 < mMaxItemWidth + 8
        gDoModalResult = -1;
        out.push_back(CallSlot<uint8_t>(combo, 177));
        gWinMgr.Returns(3, 0u);
    });

    // 3e. NotifySelectionChanged
    CallThroughBoth(ctx, "NotifySelectionChanged", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        combo->mID = 0xabcdef01u;
        out.push_back(CallSlot<uint8_t>(combo, 178));
    });
}

// =========================================================================================================
// 4. cIGZWinCombo (+0xf8) face slots 3..50

DIFF_TEST(cGZWinCombo_FaceSlots, 0x956b29)
{
    // Also covers all cIGZWinCombo (+0xf8) slots:
    // 0x956b29 (5), 0x95724c (6), 0x957264 (7), 0x956721 (8), 0x95727f (11), 0x956994 (12), 0x9572d9 (13),
    // 0x956fc7 (14), 0x9568b5 (15), 0x95670c (16/44), 0x957159 (18), 0x956e3a (19), 0x956e0b (20),
    // 0x956e94 (21), 0x956ded (22), 0x956cfd (23), 0x957352 (24), 0x956ab0 (25), 0x956af3 (27),
    // 0x956aca (28), 0x956a0c (29), 0x9569e0 (30), 0x95692a (31), 0x957058 (32), 0x9568d4 (33),
    // 0x957137 (34), 0x956919 (35), 0x956f93 (36), 0x9568a7 (37), 0x95740f (38), 0x956b5b (39),
    // 0x956a4e (40), 0x9572b0 (41), 0x956966 (42), 0x956949 (43), 0x957324 (45), 0x9569aa (46),
    // 0x957335 (47), 0x9569bb (48), 0x957148 (49), 0x956938 (50).

    // 4a. GetWindow (3), GetTextEdit (4), GetOrCreateTextEdit (5), ComboFlags (6..10)
    CallThroughBoth(ctx, "Face_EditAndFlags", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        auto *face = static_cast<cIGZWinCombo *>(combo);
        out.push_back(CallSlot<void *>(face, 3) == static_cast<cGZWin *>(combo) ? 1u : 0u);

        // GetOrCreateTextEdit returns nullptr when CreateTextEdit fails (InsertChild returns false)
        combo->mFont.Assign(reinterpret_cast<cIGZFont *>(&gFont0));
        gWinMgr.Returns(22, 0u);
        out.push_back(CallSlot<void *>(face, 5) == nullptr ? 1u : 0u);
        gWinMgr.Returns(22, 1u);

        // GetOrCreateTextEdit creates when absent, returns existing when present
        gEditWin.Returns(7, 1u);
        gEditWin.Returns(78, cGZWinCombo::kTextEditId);
        gEditWin.On(0, [](Fake &, const uint32_t *a) -> uint32_t {
            if (a[0] == cIGZWinTextEdit::kIID) {
                const uint32_t facePtr = P(&gEditFace);
                std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &facePtr, 4);
                return 1;
            }
            return 0;
        });
        out.push_back(CallSlot<void *>(face, 4) == &gEditFace ? 1u : 0u);
        out.push_back(CallSlot<void *>(face, 5) == &gEditFace ? 1u : 0u);

        // ComboFlags: SetComboFlagBits, SetComboFlags, ClearComboFlagBits, IsComboFlagSet, GetComboFlags
        CallSlot<void>(face, 6, 0x2u); // bit 1 unchanged -> dirty stays false
        out.push_back(combo->mDropWidthDirty ? 1u : 0u);
        CallSlot<void>(face, 6, 0x2u); // already set -> no-op
        CallSlot<void>(face, 6, 0x1u); // bit 0 toggled -> dirty becomes true
        out.push_back(combo->mDropWidthDirty ? 1u : 0u);
        combo->mDropWidthDirty = false;
        CallSlot<void>(face, 7, 0x3u); // same value -> no-op
        CallSlot<void>(face, 8, 0x4u); // not set -> no-op
        CallSlot<void>(face, 8, 0x1u); // clears bit 0 -> dirty becomes true
        out.push_back(combo->mDropWidthDirty ? 1u : 0u);
        out.push_back(CallSlot<uint8_t>(face, 9, 0x2u));
        out.push_back(CallSlot<uint8_t>(face, 9, 0x1u));
        out.push_back(CallSlot<uint32_t>(face, 10));
    });

    // 4b. Font slots (11..13) and Editable slots (17..18)
    CallThroughBoth(ctx, "Face_FontAndEditable", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        auto *face = static_cast<cIGZWinCombo *>(combo);
        uint32_t fid = 0xdeadbeefu;
        out.push_back(CallSlot<uint8_t>(face, 12, &fid)); // false when 0
        out.push_back(fid);
        // SetFont before activation and with null mFont -> only stores mFontId
        out.push_back(CallSlot<uint8_t>(face, 13, 0x12345678u));
        out.push_back(CallSlot<uint8_t>(face, 12, &fid));
        out.push_back(fid);
        // SetFontObject without edit child, then with edit child
        CallSlot<void>(face, 11, reinterpret_cast<cIGZUnknown *>(&gFont0));
        AttachFakeEditChild(combo);
        CallSlot<void>(face, 11, reinterpret_cast<cIGZUnknown *>(&gFont1));
        // SetFont when mFont != null -> reloads font (both nonzero and 0 -> default)
        out.push_back(CallSlot<uint8_t>(face, 13, 0u));
        out.push_back(CallSlot<uint8_t>(face, 13, 0x99887766u));

        // IsEditable / SetEditable
        out.push_back(CallSlot<uint8_t>(face, 17));
        out.push_back(CallSlot<uint8_t>(face, 18, 0u));
        out.push_back(CallSlot<uint8_t>(face, 17));
        out.push_back(CallSlot<uint8_t>(face, 18, 1u));
    });

    // 4c. Elements & Selection (19..31)
    CallThroughBoth(ctx, "Face_ElementsAndSelection", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        AttachFakeEditChild(combo);
        auto *face = static_cast<cIGZWinCombo *>(combo);
        cRZString sA("  Alpha  "), sB("Beta"), sC("Gamma"), sD("Delta"), sMissing("Missing");

        // AddElement: front (0), append (-2), past-end (99), middle (1), invalid negative (-1)
        out.push_back(CallSlot<uint8_t>(face, 23, sB.AsInterface(), -2, 20u));
        out.push_back(CallSlot<uint8_t>(face, 23, sA.AsInterface(), 0, 10u));
        out.push_back(CallSlot<uint8_t>(face, 23, sD.AsInterface(), 99, 40u));
        out.push_back(CallSlot<uint8_t>(face, 23, sC.AsInterface(), 2, 30u));
        out.push_back(CallSlot<uint8_t>(face, 23, sMissing.AsInterface(), -1, 99u));

        int32_t count = -1;
        out.push_back(CallSlot<uint8_t>(face, 31, &count));
        out.push_back(static_cast<uint32_t>(count));

        // FindElement & FindElementByData (including case-sensitivity check)
        int32_t found = -1;
        cRZString sCUpper("GAMMA");
        out.push_back(CallSlot<uint8_t>(face, 29, &found, sC.AsInterface()));
        out.push_back(static_cast<uint32_t>(found));
        out.push_back(CallSlot<uint8_t>(face, 29, &found, sCUpper.AsInterface()));
        out.push_back(CallSlot<uint8_t>(face, 29, &found, sMissing.AsInterface()));
        out.push_back(CallSlot<uint8_t>(face, 30, &found, 30u));
        out.push_back(static_cast<uint32_t>(found));
        out.push_back(CallSlot<uint8_t>(face, 30, &found, 999u));

        // SetInitialSelection (invalid <0, invalid >=count, valid notify=0, valid notify=1)
        out.push_back(CallSlot<uint8_t>(face, 24, -1, 1u));
        out.push_back(CallSlot<uint8_t>(face, 24, 10, 1u));
        out.push_back(CallSlot<uint8_t>(face, 24, 0, 0u));
        out.push_back(CallSlot<uint8_t>(face, 24, 2, 1u));
        out.push_back(static_cast<uint32_t>(CallSlot<int32_t>(face, 26)));

        // GetSelection, GetElement, GetElementWithData
        cRZString got;
        int32_t selIdx = -99;
        uint32_t data = 0;
        out.push_back(CallSlot<uint8_t>(face, 25, &selIdx, got.AsInterface()));
        out.push_back(static_cast<uint32_t>(selIdx));
        out.push_back(static_cast<uint32_t>(got.Strlen()));
        out.push_back(CallSlot<uint8_t>(face, 27, 1, got.AsInterface(), &data));
        out.push_back(data);
        out.push_back(CallSlot<uint8_t>(face, 27, 99, got.AsInterface(), &data));
        out.push_back(CallSlot<uint8_t>(face, 28, 99, got.AsInterface()));

        // RemoveElementAt (0, middle, out of range, negative)
        out.push_back(CallSlot<uint8_t>(face, 19, 99));
        out.push_back(CallSlot<uint8_t>(face, 19, -1));
        out.push_back(CallSlot<uint8_t>(face, 19, 0));
        out.push_back(CallSlot<uint8_t>(face, 19, 1));
        out.push_back(static_cast<uint32_t>(combo->mItems.size()));
        for (const auto &it : combo->mItems) out.push_back(it.data);

        // RemoveElement (found, not found)
        out.push_back(CallSlot<uint8_t>(face, 20, sMissing.AsInterface()));
        out.push_back(CallSlot<uint8_t>(face, 20, sB.AsInterface()));

        // Re-populate and test RemoveElements & ClearElements
        CallSlot<uint8_t>(face, 23, sA.AsInterface(), -2, 1u);
        CallSlot<uint8_t>(face, 23, sB.AsInterface(), -2, 2u);
        CallSlot<uint8_t>(face, 23, sC.AsInterface(), -2, 3u);
        out.push_back(CallSlot<uint8_t>(face, 21, -1, 2u));
        out.push_back(CallSlot<uint8_t>(face, 21, 99, 2u));
        out.push_back(CallSlot<uint8_t>(face, 21, 1, 1u));  // count <= available
        out.push_back(CallSlot<uint8_t>(face, 21, 1, 10u)); // count > available (clamped)
        out.push_back(static_cast<uint32_t>(combo->mElementCount));
        out.push_back(static_cast<uint32_t>(combo->mItems.size()));
        for (const auto &it : combo->mItems) out.push_back(it.data);
        CallSlot<void>(face, 22);
    });

    // 4d. Arrow image, gutters, size limits (32..40)
    CallThroughBoth(ctx, "Face_ArrowGuttersLimits", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        auto *face = static_cast<cIGZWinCombo *>(combo);
        cIGZLegacyImage *img = nullptr;
        int32_t rect[4] = {};
        out.push_back(CallSlot<uint8_t>(face, 33, &img, rect));

        // SetArrowImage with rect, then without rect, then null
        const int32_t srcRect[4] = {4, 8, 44, 24};
        out.push_back(CallSlot<uint8_t>(face, 32, reinterpret_cast<cIGZLegacyImage *>(&gImgArrow), srcRect));
        out.push_back(CallSlot<uint8_t>(face, 33, &img, rect));
        for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint32_t>(rect[i]));

        out.push_back(CallSlot<uint8_t>(face, 32, reinterpret_cast<cIGZLegacyImage *>(&gImgAlt),
                                               static_cast<const int32_t *>(nullptr)));
        out.push_back(CallSlot<uint8_t>(face, 33, &img, rect));
        for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint32_t>(rect[i]));

        // GetSizeLimits with image, without/with edit child, and with mArrowHeight <= 0
        cGZRect lim{};
        out.push_back(CallSlot<uint8_t>(face, 40, &lim));
        out.push_back(static_cast<uint32_t>(lim.left));
        out.push_back(static_cast<uint32_t>(lim.top));
        AttachFakeEditChild(combo);
        combo->mArrowHeight = 0;
        out.push_back(CallSlot<uint8_t>(face, 40, &lim));
        out.push_back(static_cast<uint32_t>(lim.left));
        out.push_back(static_cast<uint32_t>(lim.top));

        // SetArrowImage(null)
        out.push_back(CallSlot<uint8_t>(face, 32, static_cast<cIGZLegacyImage *>(nullptr),
                                               static_cast<const int32_t *>(nullptr)));
        out.push_back(CallSlot<uint8_t>(face, 40, &lim));
        out.push_back(static_cast<uint32_t>(lim.left));
        out.push_back(static_cast<uint32_t>(lim.top));

        // Button gutter & text gutters
        out.push_back(CallSlot<uint8_t>(face, 36, 5u));
        int8_t bg = 0, gx = 0, gy = 0;
        out.push_back(CallSlot<uint8_t>(face, 37, &bg));
        out.push_back(static_cast<uint32_t>(static_cast<uint8_t>(bg)));
        out.push_back(CallSlot<uint8_t>(face, 38, -3, 7));
        out.push_back(CallSlot<uint8_t>(face, 39, &gx, &gy));
        out.push_back(static_cast<uint32_t>(static_cast<uint8_t>(gx)));
        out.push_back(static_cast<uint32_t>(static_cast<uint8_t>(gy)));
    });

    // 4d-self. Deliberate UB-fix narrowing (0x957058): original SetArrowImage releases mArrowImage before
    // AddRefing `image`, which is a refcount-1 UAF when re-setting the same image (or round-tripping
    // GetArrowImage -> SetArrowImage). Verify our self-assign guard avoids Release/AddRef on the same pointer
    // while still updating the arrow tile rect.
    {
        ScopedImageBytes<4> saveGfx(0x10f51a4);
        shape::StandIn ctrlStand{0x9c5baa, &GetCachedServiceObjectB, &StandCtrlMgr};
        ResetFakes();
        alignas(16) uint8_t storage[sizeof(cGZWinCombo)];
        std::memset(storage, 0, sizeof(storage));
        auto *combo = new (storage) cGZWinCombo(true);
        combo->mRefCount = 1;
        combo->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&gWinMgr);
        auto *face = static_cast<cIGZWinCombo *>(combo);
        auto *imgPtr = reinterpret_cast<cIGZLegacyImage *>(&gImgArrow);

        const int32_t rect1[4] = {0, 0, 40, 12};
        const int32_t rect2[4] = {4, 2, 52, 16};
        if (!face->SetArrowImage(imgPtr, rect1)) {
            ctx.Fail("SetArrowImage_SelfAssign: initial SetArrowImage failed");
        }
        drawfx::gLog.clear();
        // Set the same image twice with a new rect: must not Release or AddRef.
        if (!face->SetArrowImage(imgPtr, rect2)) {
            ctx.Fail("SetArrowImage_SelfAssign: second SetArrowImage failed");
        }
        // Round-trip GetArrowImage -> SetArrowImage with the same pointer: must not Release or AddRef.
        cIGZLegacyImage *gotImg = nullptr;
        int32_t gotRect[4] = {};
        if (!face->GetArrowImage(&gotImg, gotRect) || gotImg != imgPtr) {
            ctx.Fail("SetArrowImage_SelfAssign: GetArrowImage returned unexpected image");
        }
        if (gotRect[0] != 4 || gotRect[1] != 2 || gotRect[2] != 52 || gotRect[3] != 16) {
            ctx.Fail("SetArrowImage_SelfAssign: updated rect mismatch");
        }
        if (!face->SetArrowImage(gotImg, gotRect)) {
            ctx.Fail("SetArrowImage_SelfAssign: GetArrowImage->SetArrowImage round-trip failed");
        }
        for (const drawfx::Call &c : drawfx::gLog) {
            if (c.object == gImgArrow.id && (c.slot == 1 || c.slot == 2)) {
                ctx.Fail("SetArrowImage_SelfAssign: unexpected AddRef/Release (slot %u) on self-assign", c.slot);
            }
        }
        combo->~cGZWinCombo();
    }

    // 4e. Colors & Alpha (14..16, 34..35, 41..50)
    CallThroughBoth(ctx, "Face_ColorsAndAlpha", [](int, cGZWinCombo *combo, std::vector<uint32_t> &out) {
        auto *face = static_cast<cIGZWinCombo *>(combo);

        // SetColorRGB out-of-range, without edit child, then with edit child (all 6 indices + same value)
        out.push_back(CallSlot<uint8_t>(face, 14, 6u, 0xff112233u));
        out.push_back(CallSlot<uint8_t>(face, 14, 0u, 0xff112233u));
        out.push_back(CallSlot<uint8_t>(face, 14, 0u, 0xff112233u)); // unchanged early return
        AttachFakeEditChild(combo);
        for (uint32_t i = 0; i < 6; ++i) {
            out.push_back(CallSlot<uint8_t>(face, 14, i, 0xff102030u + i * 0x010203u));
            uint32_t rgb = 0;
            out.push_back(CallSlot<uint8_t>(face, 15, i, &rgb));
            out.push_back(rgb);
        }
        // ResetColorRGB (16) and ResetColor (44)
        out.push_back(CallSlot<uint8_t>(face, 16, 0u));
        uint32_t rgb = 0x12345678u;
        out.push_back(CallSlot<uint8_t>(face, 15, 0u, &rgb));
        out.push_back(CallSlot<uint8_t>(face, 44, 1u));
        out.push_back(CallSlot<uint8_t>(face, 42, 1u, &rgb));

        // SetColor / GetColor / GetColorNative / Arrow / Highlight / Outline
        out.push_back(CallSlot<uint8_t>(face, 41, 0u, 0xffaabbccu));
        out.push_back(CallSlot<uint8_t>(face, 42, 0u, &rgb));
        out.push_back(rgb);
        out.push_back(CallSlot<uint32_t>(face, 43, 0u));

        out.push_back(CallSlot<uint8_t>(face, 34, 0xff123456u));
        out.push_back(CallSlot<uint8_t>(face, 35, &rgb));
        out.push_back(rgb);

        out.push_back(CallSlot<uint8_t>(face, 45, 0xff654321u));
        out.push_back(CallSlot<uint8_t>(face, 46, &rgb));
        out.push_back(rgb);

        out.push_back(CallSlot<uint8_t>(face, 49, 0xff778899u));
        out.push_back(CallSlot<uint8_t>(face, 50, &rgb));
        out.push_back(rgb);

        // SetAlpha / GetAlpha (verifying high byte of mColors[3] and low 24 bits preserved)
        const float alphas[] = {0.0f, 0.25f, 0.5f, 1.0f};
        for (float a : alphas) {
            out.push_back(CallSlot<uint8_t>(face, 47, a));
            float gotA = -1.0f;
            out.push_back(CallSlot<uint8_t>(face, 48, &gotA));
            out.push_back(std::bit_cast<uint32_t>(gotA));
            out.push_back(combo->mColors[3]);
        }
    });
}
