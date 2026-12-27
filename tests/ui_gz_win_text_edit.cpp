// Differential tests for cGZWinTextEdit (src/ui/cGZWinTextEdit.*): lifecycle, properties, colors, text editing,
// undo/redo, word-wrap, coordinates, scrolling, scrollbars, input/messages, and drawing.
// Supersedes the 11 placeholder tests removed from tests/ui_win_controls.cpp: 0x95079a (QueryInterface),
// 0x9514e0 (SetFlag), 0x95149c (SetBackgroundColorValue), 0x952420 (SetCaretBlinking), 0x94f344 (GetColor),
// 0x94f12d (GetCaretColor), 0x94f84f (GetOutlineColor), 0x9522e6 (SetGutterY), 0x94f14e (GetCaretPeriod),
// 0x95151c (SetFlagBits), 0x94d3d7 (ClearFlagBits).
#include "code_patch.h"
// Also reached and verified by this suite:
// 0x9507d2, 0x951323, 0x952318, 0x9513d7, 0x951479, 0x94d795, 0x94e493, 0x94e741, 0x94e4b6, 0x94e501, 0x94e5ef, 0x94e6b0
// 0x94e629, 0x94e6dc, 0x94fed0, 0x950f26, 0x9510cf, 0x94fb5d, 0x94fa6c, 0x95160c, 0x951693, 0x94f385, 0x95166a, 0x951649
// 0x951465, 0x94f1d0, 0x94d3f1, 0x94f39e, 0x9516e0, 0x94f112, 0x951378, 0x950ff6, 0x950fb1, 0x9511ec, 0x951198, 0x951083
// 0x951028, 0x9517ce, 0x9517db, 0x95229c, 0x950ebc, 0x94fa47, 0x9520c0, 0x9502db, 0x950af1, 0x950cfe, 0x950d55, 0x950d88
// 0x94d75b, 0x94fa9e, 0x94f9b9, 0x951810, 0x950e5f, 0x94f5a3, 0x94f1e6, 0x94f91b, 0x9516ff, 0x94f5de, 0x95171f, 0x95175b
// 0x94f5f7, 0x94fab0, 0x94fc5f, 0x95140d, 0x94fa30, 0x95205b, 0x9525aa, 0x95089f, 0x94fa09, 0x94f9e2, 0x9519bb, 0x95193f
// 0x951f53, 0x951837, 0x950530, 0x9504f9, 0x9520a3, 0x94d524, 0x9513ee, 0x94caa2, 0x94cb0f, 0x94cdd9, 0x94cdf9, 0x94d004
// 0x94d0e7, 0x94d16a, 0x94d1b5, 0x94d306, 0x94d357, 0x94d427, 0x94d6ed, 0x94f15f, 0x94f2c8, 0x94f303, 0x94f51f, 0x94f87f
// 0x950567, 0x950590, 0x9505ce, 0x9509ef, 0x950a32, 0x950c37, 0x95122e, 0x951a37, 0x951d68, 0x952476, 0x952495, 0x9524b1
// 0x952581, 0x9526fa
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZClipboardManager.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZLegacyHandlers.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cRZCursor.h"
#include "gz/cRZKeyboard.h"
#include "rz/RZTextConvert.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "rz_timer_standins.h"
#include "ts_services_fixture.h"
#include "ui/cGZWinTextEdit.h"
#include "vt_pairs.h"
#include "win_messages.h"

#include <array>
#include <bit>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <string_view>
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

struct ScopedStopwatchOverride {
    cRZStopwatch::CounterFn saved;
    explicit ScopedStopwatchOverride(cRZStopwatch::CounterFn fn)
        : saved(cRZStopwatch::sPerformanceCounterOverride)
    {
        cRZStopwatch::sPerformanceCounterOverride = fn;
    }
    ~ScopedStopwatchOverride() { cRZStopwatch::sPerformanceCounterOverride = saved; }
};

uint64_t gFakeTicks = 10000;
void FakePerfCounter(uint64_t *out) { *out = gFakeTicks; }

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
int __cdecl NoAtExit(void *) { return 0; }

// ---------------------------------------------------------------------------------------------------------
// Interface tables for drawfx recording fakes

constexpr std::array<Slot, 13> MakeImageSlots()
{
    std::array<Slot, 13> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[9] = {0, Ret::Int, true, "GetWidth", ""};
    s[10] = {0, Ret::Int, true, "GetHeight", ""};
    s[11] = {1, Ret::Int, true, "GetImageRect", "a"};
    s[12] = {0, Ret::Int, true, "GetRect", ""};
    return s;
}
constexpr std::array<Slot, 13> kImageSlots = MakeImageSlots();
constexpr Iface kImageIface{"cIGZLegacyImage", 13, kImageSlots.data()};

constexpr std::array<Slot, 38> MakeBufferSlots()
{
    std::array<Slot, 38> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[9] = {0, Ret::Int, true, "GetWidth", ""};
    s[10] = {0, Ret::Int, true, "GetHeight", ""};
    s[30] = {3, Ret::Int, true, "ConvertRGBValueToNative", "bbb"};
    s[31] = {4, Ret::Int, true, "ConvertNativeValueToRGB", "iaaa"};
    return s;
}
constexpr std::array<Slot, 38> kBufferSlots = MakeBufferSlots();
constexpr Iface kBufferIface{"cIGZBuffer", 38, kBufferSlots.data()};

constexpr std::array<Slot, 66> MakeFontSlots()
{
    std::array<Slot, 66> s{};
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
constexpr std::array<Slot, 66> kFontSlots = MakeFontSlots();
constexpr Iface kFontIface{"cIGZFont", 66, kFontSlots.data()};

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
constexpr Iface kScrollbarIface{"cIGZWinScrollbar", 20, kScrollbarSlots.data()};

constexpr std::array<Slot, 26> MakeScrollbar2Slots()
{
    std::array<Slot, 26> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[3] = {0, Ret::Int, true, "GetWindow", ""};
    s[6] = {2, Ret::Int, true, "SetValue", "ib"};
    s[8] = {0, Ret::Int, true, "Value", ""};
    s[9] = {2, Ret::Int, true, "SetMinValue", "ib"};
    s[11] = {2, Ret::Int, true, "SetMaxValue", "ib"};
    s[13] = {2, Ret::Int, true, "SetVisibleRange", "ib"};
    s[15] = {1, Ret::Int, true, "SetPageOverlap", "i"};
    return s;
}
constexpr std::array<Slot, 26> kScrollbar2Slots = MakeScrollbar2Slots();
constexpr Iface kScrollbar2Iface{"cIGZWinScrollbar2", 26, kScrollbar2Slots.data()};

constexpr std::array<Slot, 32> MakeCtrlMgrSlots()
{
    std::array<Slot, 32> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[5] = {1, Ret::Int, true, "GetFont", "i"};
    s[17] = {5, Ret::Int, true, "CreateScrollbar", "iiiii"};
    return s;
}
constexpr std::array<Slot, 32> kCtrlMgrSlots = MakeCtrlMgrSlots();
constexpr Iface kCtrlMgrIface{"cIGZWinCtrlMgr", 32, kCtrlMgrSlots.data()};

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

constexpr std::array<Slot, 9> MakeKeyboardSlots()
{
    std::array<Slot, 9> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[2] = {1, Ret::Int, true, "IsKeyDown", "i"};
    s[3] = {1, Ret::Int, true, "IsKeyDownNow", "i"};
    return s;
}
constexpr std::array<Slot, 9> kKeyboardSlots = MakeKeyboardSlots();
constexpr Iface kKeyboardIface{"cIGZKeyboard", 9, kKeyboardSlots.data()};

constexpr std::array<Slot, 21> MakeClipboardSlots()
{
    std::array<Slot, 21> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[18] = {2, Ret::Int, true, "GetText", "ai"};
    s[20] = {3, Ret::Int, true, "SetText", "abi"};
    return s;
}
constexpr std::array<Slot, 21> kClipboardSlots = MakeClipboardSlots();
constexpr Iface kClipboardIface{"cIGZClipboardManager", 21, kClipboardSlots.data()};

constexpr std::array<Slot, 15> MakeSndSysSlots()
{
    std::array<Slot, 15> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[12] = {1, Ret::Int, true, "QueueEvent", "a"};
    s[13] = {7, Ret::Int, true, "CreateEvent", "iiaiiii"};
    return s;
}
constexpr std::array<Slot, 15> kSndSysSlots = MakeSndSysSlots();
constexpr Iface kSndSysIface{"cIGZSndSys", 15, kSndSysSlots.data()};

constexpr std::array<Slot, 10> MakeTimerSlots()
{
    std::array<Slot, 10> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[3] = {1, Ret::Int, true, "SetPeriod", "i"};
    s[5] = {2, Ret::Int, true, "StartRepeating", "ia"};
    s[7] = {0, Ret::Int, true, "Stop", ""};
    s[8] = {0, Ret::Int, true, "IsActive", ""};
    s[9] = {2, Ret::Int, true, "SetCallback", "aa"};
    return s;
}
constexpr std::array<Slot, 10> kTimerSlots = MakeTimerSlots();
constexpr Iface kTimerIface{"cRZCallbackTimer", 10, kTimerSlots.data()};

constexpr std::array<Slot, 10> MakeFrameworkSlots()
{
    std::array<Slot, 10> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[5] = {3, Ret::Int, true, "GetSystemService", "iia"};
    return s;
}
constexpr std::array<Slot, 10> kFrameworkSlots = MakeFrameworkSlots();
constexpr Iface kFrameworkIface{"cIGZFrameWork", 10, kFrameworkSlots.data()};

// ---------------------------------------------------------------------------------------------------------
// Shared test world for cGZWinTextEdit

// The window that hears of the edit (the focus fallback): the message, and the edit's text, caret and selection as a handler
// that reads them back finds them. The notifications' first parameter is the edit's cIGZWinTextEdit face.
struct TextEditWorld;
uint32_t FallbackHears(Fake &window, const uint32_t *a);

struct TextEditWorld {
    Fake winMgr;
    Fake keyboard;
    Fake drawCtx;
    Fake targetBuf;
    Fake font;
    Fake fontAlt;
    Fake ctrlMgr;
    Fake cursorMgr;
    Fake cursor;
    Fake clipboard;
    Fake sndSys;
    Fake sndEvent;
    Fake bgImage;
    Fake vScrollImg;
    Fake hScrollImg;
    Fake vScroll;
    Fake hScroll;
    Fake vScrollWin;
    Fake hScrollWin;
    Fake extVScroll;
    Fake extHScroll;
    Fake extVScrollWin;
    Fake extHScrollWin;
    Fake extOldParent;
    Fake fallbackWin;
    Fake framework;
    Fake caretTimer;
    Fake scrollTimer;
    Fake graphicSys;

    bool caretTimerActive = false;
    bool scrollTimerActive = false;

    int32_t bgRect[4] = {0, 0, 30, 30};
    int32_t vImgRect[4] = {0, 0, 16, 48};
    int32_t hImgRect[4] = {0, 0, 48, 16};
    int32_t cursorX = 0;
    int32_t cursorY = 0;
    int32_t lineSpacing = 12;
    int32_t charWidth = 8;
    int32_t vScrollVal = 0;
    int32_t hScrollVal = 0;
    int32_t extVScrollVal = 0;
    int32_t extHScrollVal = 0;
    bool hasCapture = false;
    bool hasFocus = true;
    bool vScrollVisible = true;
    bool hScrollVisible = true;
    bool extVVisible = true;
    bool extHVisible = true;
    bool sndCreateOk = true;
    bool sndQueueOk = true;
    bool clipGetOk = true;
    std::string clipText = "clip";
    std::string lastClipSet;
    void *selfObj = nullptr;

    void Reset(void *obj)
    {
        selfObj = obj;
        hasCapture = false;
        lastClipSet.clear();

        winMgr.Reset<fx_slots::cIGZWinMgr>(100);
        keyboard.Reset<kKeyboardIface>(101);
        drawCtx.Reset<fx_slots::cIGZDrawContext>(102);
        targetBuf.Reset<kBufferIface>(103);
        targetBuf.On(30, [](Fake &, const uint32_t *a) {
            return 0xff000000u | ((a[0] & 0xffu) << 16) | ((a[1] & 0xffu) << 8) | (a[2] & 0xffu);
        });
        targetBuf.On(31, [](Fake &, const uint32_t *a) {
            *reinterpret_cast<uint8_t *>(a[1]) = static_cast<uint8_t>((a[0] >> 16) & 0xffu);
            *reinterpret_cast<uint8_t *>(a[2]) = static_cast<uint8_t>((a[0] >> 8) & 0xffu);
            *reinterpret_cast<uint8_t *>(a[3]) = static_cast<uint8_t>(a[0] & 0xffu);
            return 1u;
        });
        font.Reset<kFontIface>(104);
        fontAlt.Reset<kFontIface>(105);
        ctrlMgr.Reset<kCtrlMgrIface>(106);
        cursorMgr.Reset<kCursorMgrIface>(107);
        cursor.Reset<kImageIface>(108);
        clipboard.Reset<kClipboardIface>(109);
        sndSys.Reset<kSndSysIface>(110);
        sndEvent.Reset<kImageIface>(111);
        bgImage.Reset<kImageIface>(112);
        vScrollImg.Reset<kImageIface>(113);
        hScrollImg.Reset<kImageIface>(114);
        vScroll.Reset<kScrollbarIface>(115);
        hScroll.Reset<kScrollbarIface>(116);
        vScrollWin.Reset<fx_slots::cIGZWin>(117);
        hScrollWin.Reset<fx_slots::cIGZWin>(118);
        extVScroll.Reset<kScrollbar2Iface>(119);
        extHScroll.Reset<kScrollbar2Iface>(120);
        extVScrollWin.Reset<fx_slots::cIGZWin>(121);
        extHScrollWin.Reset<fx_slots::cIGZWin>(122);
        extOldParent.Reset<fx_slots::cIGZWin>(123);
        fallbackWin.Reset<fx_slots::cIGZWin>(124);
        framework.Reset<kFrameworkIface>(125);
        caretTimer.Reset<kTimerIface>(126);
        scrollTimer.Reset<kTimerIface>(127);
        graphicSys.Reset<fx_slots::cIGZGraphicSystem>(128);

        graphicSys.On(34, [](Fake &, const uint32_t *a) {
            return 0xff000000u | ((a[0] & 0xffu) << 16) | ((a[1] & 0xffu) << 8) | (a[2] & 0xffu);
        });
        graphicSys.On(36, [](Fake &, const uint32_t *a) {
            *reinterpret_cast<uint8_t *>(a[1]) = static_cast<uint8_t>((a[0] >> 16) & 0xffu);
            *reinterpret_cast<uint8_t *>(a[2]) = static_cast<uint8_t>((a[0] >> 8) & 0xffu);
            *reinterpret_cast<uint8_t *>(a[3]) = static_cast<uint8_t>(a[0] & 0xffu);
            return 1u;
        });

        caretTimerActive = false;
        scrollTimerActive = false;

        drawfx::AddRange(obj, cGZWinTextEdit::kSize, 0x10010000u);

        for (Fake *f : {&winMgr, &keyboard, &drawCtx, &targetBuf, &font, &fontAlt, &ctrlMgr, &cursorMgr, &cursor,
                        &clipboard, &sndSys, &sndEvent, &bgImage, &vScrollImg, &hScrollImg, &vScroll, &hScroll,
                        &vScrollWin, &hScrollWin, &extVScroll, &extHScroll, &extVScrollWin, &extHScrollWin,
                        &extOldParent, &fallbackWin, &framework, &caretTimer, &scrollTimer}) {
            f->owner = this;
        }

        caretTimer.value[0] = 0;
        scrollTimer.value[0] = 0;

        caretTimer.On(5, [](Fake &self, const uint32_t *) {
            self.value[0] = 1;
            return 1u;
        });
        caretTimer.On(7, [](Fake &self, const uint32_t *) {
            self.value[0] = 0;
            return 1u;
        });
        caretTimer.On(8, [](Fake &self, const uint32_t *) { return self.value[0]; });
        scrollTimer.On(5, [](Fake &self, const uint32_t *) {
            self.value[0] = 1;
            return 1u;
        });
        scrollTimer.On(7, [](Fake &self, const uint32_t *) {
            self.value[0] = 0;
            return 1u;
        });
        scrollTimer.On(8, [](Fake &self, const uint32_t *) { return self.value[0]; });

        // WinMgr
        winmsg::Know(winMgr, {obj, &vScrollWin, &hScrollWin, &extVScrollWin, &extHScrollWin, &extOldParent, &fallbackWin});
        winmsg::DestroysWindows(winMgr);
        winMgr.Returns(10, 1); // SendWinMessage
        winMgr.Returns(11, 1); // SendWinMessageStruct
        winMgr.On(29, [](Fake &self, const uint32_t *) {
            auto *w = static_cast<TextEditWorld *>(self.owner);
            return w->hasCapture ? P(w->selfObj) : 0u;
        });
        winMgr.On(30, [](Fake &self, const uint32_t *) {
            static_cast<TextEditWorld *>(self.owner)->hasCapture = true;
            return 1u;
        });
        winMgr.On(31, [](Fake &self, const uint32_t *) {
            static_cast<TextEditWorld *>(self.owner)->hasCapture = false;
            return 1u;
        });
        winMgr.Returns(33, P(&cursorMgr)); // GetCursorManager
        winMgr.On(35, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<TextEditWorld *>(self.owner);
            *reinterpret_cast<int32_t *>(a[1]) = w->cursorX;
            *reinterpret_cast<int32_t *>(a[2]) = w->cursorY;
            return 0u;
        });
        winMgr.On(37, [](Fake &self, const uint32_t *) {
            auto *w = static_cast<TextEditWorld *>(self.owner);
            return w->hasFocus ? P(w->selfObj) : 0u;
        });
        winMgr.Returns(39, P(&keyboard)); // GetKeyboard

        cursorMgr.Returns(9, P(&cursor));
        keyboard.Returns(2, 0u);
        keyboard.Returns(3, 0u);

        // Fonts (value[0] = charWidth)
        auto setupFont = [](Fake &f, int32_t ls, int32_t cw) {
            f.value[0] = static_cast<uint32_t>(cw);
            f.Returns(35, static_cast<uint32_t>(ls));
            f.On(49, [](Fake &self, const uint32_t *a) { return a[1] * self.value[0]; });
            f.On(41, [](Fake &self, const uint32_t *a) {
                const char *text = reinterpret_cast<const char *>(a[0]);
                const uint32_t len = a[1];
                const uint32_t maxW = a[2];
                const uint32_t cw = self.value[0];
                uint32_t maxChars = cw > 0 ? maxW / cw : 1u;
                if (maxChars == 0) maxChars = 1;
                uint32_t take = len < maxChars ? len : maxChars;
                for (uint32_t i = 0; i < take; ++i) {
                    if (text[i] == '\n') return i + 1;
                }
                return take;
            });
            f.Returns(52, 1);
        };
        setupFont(font, lineSpacing, charWidth);
        setupFont(fontAlt, lineSpacing + 4, charWidth + 2);

        // CtrlMgr
        ctrlMgr.On(5, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<TextEditWorld *>(self.owner);
            return a[0] == 0x1234u ? P(&w->fontAlt) : P(&w->font);
        });
        ctrlMgr.On(17, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<TextEditWorld *>(self.owner);
            return a[1] == 2u ? P(&w->vScroll) : P(&w->hScroll);
        });

        // Images
        bgImage.Returns(12, P(bgRect));
        vScrollImg.Returns(12, P(vImgRect));
        hScrollImg.Returns(12, P(hImgRect));

        // Scrollbars
        vScroll.Returns(3, P(&vScrollWin));
        vScroll.On(6, [](Fake &self, const uint32_t *) {
            return static_cast<uint32_t>(static_cast<TextEditWorld *>(self.owner)->vScrollVal);
        });
        hScroll.Returns(3, P(&hScrollWin));
        hScroll.On(6, [](Fake &self, const uint32_t *) {
            return static_cast<uint32_t>(static_cast<TextEditWorld *>(self.owner)->hScrollVal);
        });
        // The bars' windows can become the edit's children (their own handlers below say whether they are visible).
        winmsg::Adoptable(vScrollWin);
        winmsg::Adoptable(hScrollWin);
        vScrollWin.Returns(49, 16);
        vScrollWin.Returns(50, 100);
        vScrollWin.On(86, [](Fake &self, const uint32_t *) {
            return static_cast<TextEditWorld *>(self.owner)->vScrollVisible ? 1u : 0u;
        });
        hScrollWin.Returns(49, 100);
        hScrollWin.Returns(50, 16);
        hScrollWin.On(86, [](Fake &self, const uint32_t *) {
            return static_cast<TextEditWorld *>(self.owner)->hScrollVisible ? 1u : 0u;
        });

        // The external bars come from another parent, which lets them go.
        winmsg::Adoptable(extVScrollWin, &extOldParent);
        winmsg::Adoptable(extHScrollWin, &extOldParent);
        extOldParent.On(20, [](Fake &, const uint32_t *a) { // RemoveChild
            reinterpret_cast<cIGZWin *>(uintptr_t(a[0]))->SetParent(nullptr);
            return 1u;
        });
        winmsg::Listen<>(fallbackWin);
        fallbackWin.On(3, &FallbackHears);

        extVScroll.Returns(3, P(&extVScrollWin));
        extVScroll.On(8, [](Fake &self, const uint32_t *) {
            return static_cast<uint32_t>(static_cast<TextEditWorld *>(self.owner)->extVScrollVal);
        });
        extHScroll.Returns(3, P(&extHScrollWin));
        extHScroll.On(8, [](Fake &self, const uint32_t *) {
            return static_cast<uint32_t>(static_cast<TextEditWorld *>(self.owner)->extHScrollVal);
        });
        extVScrollWin.Returns(49, 14);
        extVScrollWin.Returns(50, 90);
        extVScrollWin.On(86, [](Fake &self, const uint32_t *) {
            return static_cast<TextEditWorld *>(self.owner)->extVVisible ? 1u : 0u;
        });
        extHScrollWin.Returns(49, 90);
        extHScrollWin.Returns(50, 14);
        extHScrollWin.On(86, [](Fake &self, const uint32_t *) {
            return static_cast<TextEditWorld *>(self.owner)->extHVisible ? 1u : 0u;
        });

        // Clipboard
        clipboard.On(18, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<TextEditWorld *>(self.owner);
            if (!w->clipGetOk) return 0u;
            reinterpret_cast<cIGZString *>(a[0])->FromChar(w->clipText.data(), static_cast<uint32_t>(w->clipText.size()));
            return 1u;
        });
        clipboard.On(20, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<TextEditWorld *>(self.owner);
            auto *s = reinterpret_cast<const cIGZString *>(a[0]);
            w->lastClipSet.assign(s->Data(), s->Strlen());
            return 1u;
        });

        // Sound
        sndSys.On(13, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<TextEditWorld *>(self.owner);
            if (!w->sndCreateOk) return 0u;
            *reinterpret_cast<uint32_t *>(a[2]) = P(&w->sndEvent);
            return 1u;
        });
        sndSys.On(12, [](Fake &self, const uint32_t *) {
            return static_cast<TextEditWorld *>(self.owner)->sndQueueOk ? 1u : 0u;
        });

        // Framework
        framework.On(5, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<TextEditWorld *>(self.owner);
            if (a[0] == cGZClipboardManager::kServiceId) {
                *reinterpret_cast<uint32_t *>(a[2]) = P(&w->clipboard);
                return 1u;
            }
            if (a[0] == 0x22ba0120u || a[1] == 0x22ba0121u) {
                *reinterpret_cast<uint32_t *>(a[2]) = P(&w->winMgr);
                return 1u;
            }
            if (a[0] == 0xc416025cu) {
                *reinterpret_cast<uint32_t *>(a[2]) = P(&w->graphicSys);
                return 1u;
            }
            return 0u;
        });
    }
};

uint32_t FallbackHears(Fake &window, const uint32_t *a)
{
    using Edit = cGZWinTextEdit;
    const auto *const edit = static_cast<const Edit *>(static_cast<TextEditWorld *>(window.owner)->selfObj);
    drawfx::Note("edit as it is told", {edit->mText.Strlen(), edit->mCaretIndex, edit->mSelStart, edit->mSelEnd, edit->mEditStyle,
                                        uint32_t(edit->mUndoStack.size()), uint32_t(edit->mRedoStack.size())});
    return winmsg::Hear<Edit::kNotifyKey, Edit::kNotifyMouseDown, Edit::kNotifyMouseDownR, Edit::kNotifyTextChanged,
                        Edit::kNotifyFocusLost, Edit::kNotifyFocusGained>(window, a);
}

// Snapshot of key cGZWinTextEdit fields to compare both sides cleanly.
struct EditState {
    std::string text;
    std::string mask;
    std::string pending;
    std::string delimiters;
    std::string prompt;
    std::vector<uint32_t> lines;
    uint32_t caretLine, caretCol, caretIndex, selStart, selEnd;
    uint32_t editStyle;
    int32_t encoding, gutterX, gutterY, clientW, clientH, visibleLines, topLine, targetX;
    uint32_t firstVisChar;
    int32_t scrollX;
    uint32_t bgImageTag;
    bool nineSlice;
    uint32_t maxUndo;
    size_t undoSize, redoSize;
    uint32_t fontTag, fontId;
    uint32_t colors[6];
    uint32_t caretColor, hlColor, outlineColor;
    int32_t lineHeight, maxText, maxGlyphs;
    uint32_t vSbTag, hSbTag, vImgTag, hImgTag;
    int32_t vRect[4], hRect[4];
    uint32_t dblClickTime, caretPeriod;
    bool caretVisible;
    uint32_t sounds[4];
    uint32_t clipTag, extVTag, extHTag, savedExtVTag, savedExtHTag;
    int32_t area[4];
    uint32_t winFlags;

    bool operator==(const EditState &o) const = default;
};

uint32_t TagPtr(const void *p) { return p ? drawfx::Norm(P(p)) : 0u; }

EditState Snapshot(const cGZWinTextEdit *e)
{
    EditState s{};
    s.text = e->mText.mString;
    s.mask = e->mPasswordMask.mString;
    s.pending = e->mPendingLeadBytes.mString;
    s.delimiters = e->mWordDelimiters.mString;
    s.prompt = e->mPromptText.mString;
    s.lines = e->mLineStarts;
    s.caretLine = e->mCaretLine;
    s.caretCol = e->mCaretCol;
    s.caretIndex = e->mCaretIndex;
    s.selStart = e->mSelStart;
    s.selEnd = e->mSelEnd;
    s.editStyle = e->mEditStyle;
    s.encoding = e->mEncoding;
    s.gutterX = e->mGutterX;
    s.gutterY = e->mGutterY;
    s.clientW = e->mClientWidth;
    s.clientH = e->mClientHeight;
    s.visibleLines = e->mVisibleLines;
    s.topLine = e->mTopLine;
    s.targetX = e->mTargetCaretX;
    s.firstVisChar = e->mFirstVisibleChar;
    s.scrollX = e->mScrollX;
    s.bgImageTag = TagPtr(e->mBackgroundImage);
    s.nineSlice = e->mNineSliceBackground;
    s.maxUndo = e->mMaxUndo;
    s.undoSize = e->mUndoStack.size();
    s.redoSize = e->mRedoStack.size();
    s.fontTag = TagPtr(e->mFont.Get());
    s.fontId = e->mFontId;
    for (int i = 0; i < 6; ++i) s.colors[i] = e->mColors[i];
    s.caretColor = e->mCaretColor;
    s.hlColor = e->mHighlightColor;
    s.outlineColor = e->mOutlineColor;
    s.lineHeight = e->mLineHeight;
    s.maxText = e->mMaxText;
    s.maxGlyphs = e->mMaxGlyphs;
    s.vSbTag = TagPtr(e->mVScrollbar);
    s.hSbTag = TagPtr(e->mHScrollbar);
    s.vImgTag = TagPtr(e->mVScrollImage);
    s.hImgTag = TagPtr(e->mHScrollImage);
    s.vRect[0] = e->mVScrollImageRect.left;
    s.vRect[1] = e->mVScrollImageRect.top;
    s.vRect[2] = e->mVScrollImageRect.right;
    s.vRect[3] = e->mVScrollImageRect.bottom;
    s.hRect[0] = e->mHScrollImageRect.left;
    s.hRect[1] = e->mHScrollImageRect.top;
    s.hRect[2] = e->mHScrollImageRect.right;
    s.hRect[3] = e->mHScrollImageRect.bottom;
    s.dblClickTime = e->mDoubleClickTime;
    s.caretPeriod = e->mCaretBlinkPeriod;
    s.caretVisible = e->mCaretVisible;
    for (int i = 0; i < 4; ++i) s.sounds[i] = e->mSoundIds[i];
    s.clipTag = TagPtr(e->mClipboard);
    s.extVTag = TagPtr(e->mExternalVScrollbar.Get());
    s.extHTag = TagPtr(e->mExternalHScrollbar.Get());
    s.savedExtVTag = TagPtr(e->mSavedExternalVScrollbar.Get());
    s.savedExtHTag = TagPtr(e->mSavedExternalHScrollbar.Get());
    for (int i = 0; i < 4; ++i) s.area[i] = e->mArea[i];
    s.winFlags = e->mFlags;
    return s;
}

TextEditWorld *gActiveWorld = nullptr;

void *__fastcall TimerCtor(void *self, void *)
{
    std::memset(self, 0, sizeof(cRZCallbackTimer));
    if (gActiveWorld) {
        if (gActiveWorld->selfObj) {
            auto *edit = reinterpret_cast<cGZWinTextEdit *>(gActiveWorld->selfObj);
            if (self == &edit->mCaretTimer)
                gActiveWorld->caretTimer.Embed(self);
            else if (self == &edit->mScrollTimer)
                gActiveWorld->scrollTimer.Embed(self);
        } else {
            if (!gActiveWorld->caretTimer.owner) {
                gActiveWorld->caretTimer.owner = self;
                gActiveWorld->caretTimer.Embed(self);
            } else {
                gActiveWorld->scrollTimer.Embed(self);
            }
        }
    }
    return self;
}
void __fastcall TimerDtor(void *, void *) {}

struct ScopedTextEditHooks {
    shape::CodePatch patchNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch patchDel{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch patchAtExit{0x824cbe, shape::CodeOf(&NoAtExit)};
    shape::CodePatch patchQpc{0x1c95c4, &cRZStopwatch::ReadPerformanceCounter};
    shape::CodePatch patchConvert{0x1afd58, reinterpret_cast<const void *>(&RZText::Convert)};
    shape::StandIn timerCtor{0x9ccf32, reinterpret_cast<void *>(&cRZCallbackTimer_Constructor), &TimerCtor};
    shape::StandIn timerDtor{0x9ccfa9, reinterpret_cast<void *>(&cRZCallbackTimer_Destructor), &TimerDtor};
    TimerStandIns timers;
};

void NormaliseTimerCallbacks(drawfx::Log &log, uint32_t origCaretCb, uint32_t origScrollCb)
{
    const uint32_t origCaretRec = drawfx::Ptr(origCaretCb);
    const uint32_t origScrollRec = drawfx::Ptr(origScrollCb);
    const uint32_t ourCaretRec = drawfx::Ptr(P(reinterpret_cast<const void *>(&cGZWinTextEdit::CaretTimerCallback)));
    const uint32_t ourScrollRec = drawfx::Ptr(P(reinterpret_cast<const void *>(&cGZWinTextEdit::ScrollTimerCallback)));
    for (drawfx::Call &c : log) {
        if (c.iface == &kTimerIface && c.slot == 9 && !c.words.empty()) {
            if (c.words[0] == origCaretRec || c.words[0] == ourCaretRec) c.words[0] = 0xcafe0001u;
            if (c.words[0] == origScrollRec || c.words[0] == ourScrollRec) c.words[0] = 0xcafe0002u;
        }
    }
}

// Helper to build a pair of cGZWinTextEdit instances (side 0 = original ctor, side 1 = ours), wire the world,
// run an action on both, and compare states + drawfx logs.
template <class SetupFn, class OrigFn, class OursFn>
void RunPair(difftest::Context &ctx, const char *label, uint32_t seed, uint32_t initFlags, SetupFn &&setup,
             OrigFn &&origFn, OursFn &&oursFn)
{
    using CtorFn = void *(__thiscall *)(void *, uint32_t);
    using DtorFn = void(__thiscall *)(void *);
    auto origCtor = ctx.Original<CtorFn>(0x94cb2e);
    auto origDtor = ctx.Original<DtorFn>(0x94cc21);
    const uint32_t origCaretCb = P(ctx.image.At(0x94d3a8));
    const uint32_t origScrollCb = P(ctx.image.At(0x951179));

    alignas(8) uint8_t mem0[cGZWinTextEdit::kSize];
    alignas(8) uint8_t mem1[cGZWinTextEdit::kSize];
    std::memset(mem0, 0xcd, sizeof(mem0));
    std::memset(mem1, 0xcd, sizeof(mem1));

    TextEditWorld w;
    svcfx::Globals globals;
    ScopedImageBytes<24> swScalesSave(cRZStopwatch::kScalesRva);
    ScopedStopwatchOverride swOverride(&FakePerfCounter);

    // Set stopwatch ms scale = 1.0f so Elapsed() == delta ticks.
    for (uint32_t i = 0; i < 5; ++i) globals.SetWord(cRZStopwatch::kScalesRva + i * 4, std::bit_cast<uint32_t>(1.0f));
    globals.SetWord(cRZStopwatch::kOverheadRva, 0);
    globals.SetWord(cRZStopwatch::kOverheadRva + 4, 0);
    globals.SetWord(0x10f4e18, 0);
    cGZWinTextEdit::sRecalcDepth = 0;

    auto wireGlobals = [&](bool present) {
        globals.Set(0x10c9378, present ? static_cast<const void *>(&w.framework) : nullptr);
        globals.Set(0x10f51a4, present ? static_cast<const void *>(&w.graphicSys) : nullptr);
        globals.Set(0x10f51ac, present ? static_cast<const void *>(&w.winMgr) : nullptr);
        globals.Set(0x10f51b0, present ? static_cast<const void *>(&w.ctrlMgr) : nullptr);
        globals.Set(0x10f51b4, present ? static_cast<const void *>(&w.sndSys) : nullptr);
    };

    EditState st0{}, st1{};
    uint32_t res0 = 0, res1 = 0;
    std::string clip0, clip1;

    auto runSide = [&](int side) {
        auto *e = reinterpret_cast<cGZWinTextEdit *>(side == 0 ? mem0 : mem1);
        auto res = drawfx::Side(
            [&] {
                gFakeTicks = 10000;
                globals.SetWord(0x10f4e18, 0);
                cGZWinTextEdit::sRecalcDepth = 0;
                w.Reset(e);
                gActiveWorld = &w;
                wireGlobals(true);

                if (side == 0)
                    origCtor(e, initFlags);
                else
                    ::new (e) cGZWinTextEdit(initFlags);

                e->mRefCount = 1; // keep stack object alive across QueryInterface + Release
                e->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&w.winMgr);
                e->mKeyboard = reinterpret_cast<cIGZKeyboard *>(&w.keyboard);
                e->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&w.drawCtx);
                e->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&w.targetBuf);
                e->SetFocusFallback(reinterpret_cast<ifaces::cIGZWin *>(&w.fallbackWin));
                e->mArea[0] = 0;
                e->mArea[1] = 0;
                e->mArea[2] = 120;
                e->mArea[3] = 60;
                e->mLocalArea[0] = 0;
                e->mLocalArea[1] = 0;
                e->mLocalArea[2] = 120;
                e->mLocalArea[3] = 60;

                setup(e, w, side);
            },
            [&] {
                if (side == 0) {
                    res0 = origFn(e, w);
                    st0 = Snapshot(e);
                    clip0 = w.lastClipSet;
                    origDtor(e);
                } else {
                    res1 = oursFn(e, w);
                    st1 = Snapshot(e);
                    clip1 = w.lastClipSet;
                    e->~cGZWinTextEdit();
                }
            });
        NormaliseTimerCallbacks(res.first, origCaretCb, origScrollCb);
        gActiveWorld = nullptr;
        return res;
    };

    auto log0 = runSide(0);
    auto log1 = runSide(1);

    ++ctx.cases;
    if (res0 != res1) ctx.Fail("%s (seed %u): return differs (orig 0x%x, ours 0x%x)", label, seed, res0, res1);
    drawfx::Same(ctx, log0.first, log1.first, label, seed, log0.second);
    if (clip0 != clip1) ctx.Fail("%s (seed %u): clipboard differs ('%s' vs '%s')", label, seed, clip0.c_str(), clip1.c_str());
    if (!(st0 == st1)) {
        ctx.Fail("%s (seed %u): state differs (text '%s' vs '%s', style 0x%x vs 0x%x, caret (%u,%u,%u) vs (%u,%u,%u), sel (%u,%u) vs (%u,%u), top %d vs %d, scrollX %d vs %d, lines %zu vs %zu, undo %zu/%zu vs %zu/%zu)",
                 label, seed, st0.text.c_str(), st1.text.c_str(), st0.editStyle, st1.editStyle,
                 st0.caretLine, st0.caretCol, st0.caretIndex, st1.caretLine, st1.caretCol, st1.caretIndex,
                 st0.selStart, st0.selEnd, st1.selStart, st1.selEnd, st0.topLine, st1.topLine,
                 st0.scrollX, st1.scrollX, st0.lines.size(), st1.lines.size(),
                 st0.undoSize, st0.redoSize, st1.undoSize, st1.redoSize);
    }
}

cIGZWinTextEdit *Face(cGZWinTextEdit *e) { return static_cast<cIGZWinTextEdit *>(e); }

} // namespace

// ---------------------------------------------------------------------------------------------------------
// 1. Lifecycle: Create, Constructor, ResetDefaults, Activate, Teardown, Destructor, QueryInterface,
//    CaretTimerCallback, ScrollTimerCallback, PlaySound

DIFF_TEST(cGZWinTextEdit_Lifecycle, 0x94cb2e)
{
    ScopedTextEditHooks hooks;

    // Factory 0x92f837 + deleting destructor 0x94cdb7
    {
        auto origCreate = ctx.Original<cGZWinTextEdit *(__cdecl *)()>(0x92f837);
        auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x94cdb7);
        svcfx::Globals globals;
        globals.SetWord(0x10c9378, 0);
        globals.SetWord(0x10f51a4, 0);
        globals.SetWord(0x10f51ac, 0);
        globals.SetWord(0x10f51b0, 0);
        globals.SetWord(0x10f51b4, 0);
        globals.SetWord(0x10f4e18, 0);
        cGZWinTextEdit::sRecalcDepth = 0;
        for (uint32_t i = 0; i < 5; ++i) globals.SetWord(cRZStopwatch::kScalesRva + i * 4, 0x3f800000u);
        globals.SetWord(cRZStopwatch::kOverheadRva, 0);
        globals.SetWord(cRZStopwatch::kOverheadRva + 4, 0);
        ScopedStopwatchOverride swOverride(&FakePerfCounter);
        TextEditWorld w;
        EditState sa{}, sb{};
        auto runFactory = [&](int side) {
            return drawfx::Side(
                [&] {
                    gFakeTicks = 10000;
                    w.caretTimer.Reset<kTimerIface>(126);
                    w.scrollTimer.Reset<kTimerIface>(127);
                    w.caretTimer.owner = nullptr;
                    w.scrollTimer.owner = nullptr;
                    w.selfObj = nullptr;
                    gActiveWorld = &w;
                },
                [&] {
                    cGZWinTextEdit *obj = side == 0 ? origCreate() : cGZWinTextEdit::Create();
                    if (side == 0) {
                        sa = Snapshot(obj);
                        origDelDtor(obj, 1);
                    } else {
                        sb = Snapshot(obj);
                        delete obj;
                    }
                });
        };
        auto ra = runFactory(0);
        auto rb = runFactory(1);
        gActiveWorld = nullptr;
        // 0x94cb2e and ResetDefaults leave mSoundIds[4] uninitialized until SetSound is called.
        for (int i = 0; i < 4; ++i) sa.sounds[i] = sb.sounds[i] = 0;
        ++ctx.cases;
        if (!(sa == sb)) ctx.Fail("Create: initial state differs");
    }

    // Activate, Teardown, QueryInterface, PlaySound
    const uint32_t flagSets[] = {0x11ffu, 0x11feu, 0x11bfu, 0x13ffu};
    for (uint32_t i = 0; i < 4; ++i) {
        RunPair(
            ctx, "ActivateTeardown", i, flagSets[i],
            [i](cGZWinTextEdit *e, TextEditWorld &, int) {
                e->mFlags |= cGZWin::kFlagVisible;
                if (i == 1) e->mPromptText.mString = "Enter text";
                if (i == 2) e->mFontId = 0x1234u;
            },
            [&](cGZWinTextEdit *e, TextEditWorld &) {
                auto act = ctx.Original<uint8_t(__thiscall *)(void *)>(0x94fd98);
                auto td = ctx.Original<uint8_t(__thiscall *)(void *)>(0x95232f);
                auto qi = ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, void **)>(0x95079a);
                void *out = nullptr;
                uint32_t r = act(e);
                r |= static_cast<uint32_t>(act(e)) << 1; // already activated
                r |= static_cast<uint32_t>(qi(e, cIGZWinTextEdit::kIID, &out)) << 2;
                if (out) static_cast<cIGZUnknown *>(out)->Release();
                r |= static_cast<uint32_t>(qi(e, 0xdeadbeefu, &out)) << 3;
                r |= static_cast<uint32_t>(td(e)) << 4;
                return r;
            },
            [&](cGZWinTextEdit *e, TextEditWorld &) {
                void *out = nullptr;
                uint32_t r = e->Activate();
                r |= static_cast<uint32_t>(e->Activate()) << 1;
                r |= static_cast<uint32_t>(e->QueryInterface(cIGZWinTextEdit::kIID, &out)) << 2;
                if (out) static_cast<cIGZUnknown *>(out)->Release();
                r |= static_cast<uint32_t>(e->QueryInterface(0xdeadbeefu, &out)) << 3;
                r |= static_cast<uint32_t>(e->Teardown()) << 4;
                return r;
            });
    }

    // PlaySound (0x94f099)
    for (int mode = 0; mode < 4; ++mode) {
        RunPair(
            ctx, "PlaySound", static_cast<uint32_t>(mode), 0x11ffu,
            [mode](cGZWinTextEdit *e, TextEditWorld &w, int) {
                e->mSoundIds[0] = (mode == 0) ? 0u : 0x55aa1122u;
                w.sndCreateOk = (mode != 1);
                w.sndQueueOk = (mode != 2);
            },
            [&](cGZWinTextEdit *e, TextEditWorld &) {
                return ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x94f099)(e, 0);
            },
            [&](cGZWinTextEdit *e, TextEditWorld &) { return e->PlaySound(0) ? 1u : 0u; });
    }

    // Timer callbacks (0x94d3a8, 0x951179)
    {
        svcfx::Globals globals;
        TextEditWorld w;
        int dummy = 0;
        for (int present = 0; present < 2; ++present) {
            auto setupCb = [&] {
                w.Reset(&dummy);
                globals.Set(0x10c9378, present ? static_cast<const void *>(&w.framework) : nullptr);
                globals.Set(0x10f51ac, present ? static_cast<const void *>(&w.winMgr) : nullptr);
            };
            auto a = drawfx::Side(setupCb, [&] {
                ctx.Original<void(__cdecl *)(void *)>(0x94d3a8)(&dummy);
                ctx.Original<void(__cdecl *)(void *)>(0x951179)(&dummy);
            });
            auto b = drawfx::Side(setupCb, [&] {
                cGZWinTextEdit::CaretTimerCallback(&dummy);
                cGZWinTextEdit::ScrollTimerCallback(&dummy);
            });
            ++ctx.cases;
            drawfx::Same(ctx, a.first, b.first, "TimerCallbacks", static_cast<uint32_t>(present), a.second);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------
// 2. Properties, colors, flags, prompt, scroll images, caret blinking

DIFF_TEST(cGZWinTextEdit_PropsAndColors, 0x951537)
{
    ScopedTextEditHooks hooks;

    for (uint32_t seed = 0; seed < 8; ++seed) {
        RunPair(
            ctx, "PropsAndColors", seed, 0x11ffu,
            [seed](cGZWinTextEdit *e, TextEditWorld &w, int) {
                e->mFlags |= cGZWin::kFlagVisible;
                if (seed & 1) e->mFlags |= cGZWin::kFlagActivated;
                e->mFont.Assign(reinterpret_cast<cIGZFont *>(&w.font));
                e->mClientWidth = 100;
                e->mClientHeight = 48;
                e->mLineHeight = 12;
                e->mVisibleLines = 4;
                Face(e)->SetTextRaw("Hello", 0, false);
                if (seed & 2) e->mVScrollbar = reinterpret_cast<cIGZWinScrollbar *>(&w.vScroll);
                if (seed & 4) e->mHScrollbar = reinterpret_cast<cIGZWinScrollbar *>(&w.hScroll);
            },
            [&](cGZWinTextEdit *e, TextEditWorld &w) {
                cIGZWinTextEdit *f = Face(e);
                uint32_t acc = 0;
                cGZRect rc{};
                f->GetClientRect(&rc);
                acc ^= static_cast<uint32_t>(rc.right + rc.bottom * 17);
                f->SetFont(seed & 1 ? 0x1234u : 0u);
                uint32_t fid = 0;
                acc ^= (f->GetFont(&fid) ? fid : 99u);
                f->SetColor(0, 0x00112233u);
                f->SetDefaultTextColor(0x00445566u);
                uint32_t col = 0;
                f->GetColor(0, &col);
                acc ^= col;
                f->SetCaretColor(0x00778899u);
                f->GetCaretColor(&col);
                acc ^= col;
                f->SetBackgroundColorValue(0x00aabbccu);
                f->SetBackgroundColor(0x00ddeeffu);
                f->SetHighlightColor(0x00123456u);
                acc ^= f->GetHighlightColor();
                f->SetBackgroundImage(reinterpret_cast<cIGZLegacyImage *>(&w.bgImage), (seed & 1) != 0);
                cIGZLegacyImage *outImg = nullptr;
                bool outNine = false;
                f->GetBackgroundImage(&outImg, &outNine);
                acc ^= (outNine ? 1u : 0u);
                f->SetMaxText(100 + seed);
                f->SetMaxGlyphs(50 + seed);
                f->SetOutlineColor((seed & 1) != 0, 0x00334455u);
                uint8_t outl = 0;
                acc ^= f->GetOutlineColor(&outl, &col);
                f->SetGutterX(static_cast<int32_t>(seed + 2));
                f->SetGutterY(static_cast<int32_t>(seed + 1));
                f->SetInsertMode((seed & 1) != 0);
                acc ^= (f->GetInsertMode() ? 0x100u : 0u);
                f->SetCaretPeriod(seed == 0 ? 50u : (seed == 1 ? 20000u : 600u));
                uint32_t per = 0;
                f->GetCaretPeriod(&per);
                acc ^= per;
                f->SetMaxUndo(64u + seed);
                f->SetFlagBits(cGZWinTextEdit::kStylePassword);
                f->ClearFlagBits(cGZWinTextEdit::kStylePassword);
                f->SetFlags(0x11ffu ^ (seed << 1));
                acc ^= f->IsEditFlagSet(cGZWinTextEdit::kStyleEditable) ? 0x200u : 0u;
                e->SetFlag(cGZWin::kFlagVisible, (seed & 1) ? 0u : 1u);
                e->SetVisible(1);
                cRZString prompt("Prompt!");
                f->SetPrompt(&prompt, (seed & 1) ? 1 : 0);
                cRZString gotPrompt;
                acc ^= f->GetPrompt(&gotPrompt) ? gotPrompt.Strlen() : 0u;
                int32_t r1[4] = {0, 0, (seed & 1) ? 16 : 0, (seed & 1) ? 16 : 0};
                f->SetVScrollImage(reinterpret_cast<cIGZLegacyImage *>(&w.vScrollImg), r1);
                f->SetHScrollImage(reinterpret_cast<cIGZLegacyImage *>(&w.hScrollImg), r1);
                cIGZLegacyImage *gi = nullptr;
                int32_t gr[4]{};
                acc ^= f->GetVScrollImage(&gi, gr) ? 0x400u : 0u;
                acc ^= f->GetHScrollImage(&gi, gr) ? 0x800u : 0u;
                acc ^= f->SetSound(seed % 5, 0x777u) ? 0x1000u : 0u;
                return acc;
            },
            [&](cGZWinTextEdit *e, TextEditWorld &w) {
                cIGZWinTextEdit *f = Face(e);
                uint32_t acc = 0;
                cGZRect rc{};
                f->GetClientRect(&rc);
                acc ^= static_cast<uint32_t>(rc.right + rc.bottom * 17);
                f->SetFont(seed & 1 ? 0x1234u : 0u);
                uint32_t fid = 0;
                acc ^= (f->GetFont(&fid) ? fid : 99u);
                f->SetColor(0, 0x00112233u);
                f->SetDefaultTextColor(0x00445566u);
                uint32_t col = 0;
                f->GetColor(0, &col);
                acc ^= col;
                f->SetCaretColor(0x00778899u);
                f->GetCaretColor(&col);
                acc ^= col;
                f->SetBackgroundColorValue(0x00aabbccu);
                f->SetBackgroundColor(0x00ddeeffu);
                f->SetHighlightColor(0x00123456u);
                acc ^= f->GetHighlightColor();
                f->SetBackgroundImage(reinterpret_cast<cIGZLegacyImage *>(&w.bgImage), (seed & 1) != 0);
                cIGZLegacyImage *outImg = nullptr;
                bool outNine = false;
                f->GetBackgroundImage(&outImg, &outNine);
                acc ^= (outNine ? 1u : 0u);
                f->SetMaxText(100 + seed);
                f->SetMaxGlyphs(50 + seed);
                f->SetOutlineColor((seed & 1) != 0, 0x00334455u);
                uint8_t outl = 0;
                acc ^= f->GetOutlineColor(&outl, &col);
                f->SetGutterX(static_cast<int32_t>(seed + 2));
                f->SetGutterY(static_cast<int32_t>(seed + 1));
                f->SetInsertMode((seed & 1) != 0);
                acc ^= (f->GetInsertMode() ? 0x100u : 0u);
                f->SetCaretPeriod(seed == 0 ? 50u : (seed == 1 ? 20000u : 600u));
                uint32_t per = 0;
                f->GetCaretPeriod(&per);
                acc ^= per;
                f->SetMaxUndo(64u + seed);
                f->SetFlagBits(cGZWinTextEdit::kStylePassword);
                f->ClearFlagBits(cGZWinTextEdit::kStylePassword);
                f->SetFlags(0x11ffu ^ (seed << 1));
                acc ^= f->IsEditFlagSet(cGZWinTextEdit::kStyleEditable) ? 0x200u : 0u;
                e->SetFlag(cGZWin::kFlagVisible, (seed & 1) ? 0u : 1u);
                e->SetVisible(1);
                cRZString prompt("Prompt!");
                f->SetPrompt(&prompt, (seed & 1) ? 1 : 0);
                cRZString gotPrompt;
                acc ^= f->GetPrompt(&gotPrompt) ? gotPrompt.Strlen() : 0u;
                int32_t r1[4] = {0, 0, (seed & 1) ? 16 : 0, (seed & 1) ? 16 : 0};
                f->SetVScrollImage(reinterpret_cast<cIGZLegacyImage *>(&w.vScrollImg), r1);
                f->SetHScrollImage(reinterpret_cast<cIGZLegacyImage *>(&w.hScrollImg), r1);
                cIGZLegacyImage *gi = nullptr;
                int32_t gr[4]{};
                acc ^= f->GetVScrollImage(&gi, gr) ? 0x400u : 0u;
                acc ^= f->GetHScrollImage(&gi, gr) ? 0x800u : 0u;
                acc ^= f->SetSound(seed % 5, 0x777u) ? 0x1000u : 0u;
                return acc;
            });
    }
}

// ---------------------------------------------------------------------------------------------------------
// 3. Text editing, limits, filtering, reflow, find, and undo/redo

DIFF_TEST(cGZWinTextEdit_TextEditAndUndo, 0x9520ed)
{
    ScopedTextEditHooks hooks;

    const uint32_t modes[] = {
        0x11ffu,                                            // multiline + word-wrap + undo
        0x11ffu | cGZWinTextEdit::kStyleSingleLine,         // single-line (strips < 0x20)
        0x11ffu & ~cGZWinTextEdit::kStyleWordWrap,          // multiline no word-wrap
        0x11ffu | cGZWinTextEdit::kStyleOverwrite,          // overwrite mode
    };
    for (uint32_t m = 0; m < 4; ++m) {
        RunPair(
            ctx, "TextEditAndUndo", m, modes[m],
            [m](cGZWinTextEdit *e, TextEditWorld &w, int) {
                e->mFlags |= cGZWin::kFlagVisible | cGZWin::kFlagActivated;
                e->mFont.Assign(reinterpret_cast<cIGZFont *>(&w.font));
                e->mClientWidth = 80;
                e->mClientHeight = 36;
                e->mLineHeight = 12;
                e->mVisibleLines = 3;
                e->mEncoding = 8;
                if (m == 1) e->mMaxText = 18;
                if (m == 2) e->mMaxGlyphs = 20;
                if (m == 3) e->mMaxUndo = 4;
            },
            [&](cGZWinTextEdit *e, TextEditWorld &) {
                cIGZWinTextEdit *f = Face(e);
                uint32_t acc = 0;
                cRZString init("Hello\nworld\x01!\nLine3 test");
                e->SetCaption(&init);
                f->SetText(&init, true);
                char buf[32]{};
                uint32_t bufLen = 10;
                f->GetTextBuffer(buf, &bufLen);
                acc ^= bufLen;
                acc ^= f->InsertTextAtPos("ABC", 3, 0, 2);
                acc ^= f->FindText("world", 5, 0, true) << 4;
                acc ^= f->FindText("world", 5, 20, false) << 8;
                cRZString delOut;
                f->DeleteCharAt(1, true, &delOut);
                f->DeleteCharAt(f->GetTextLength(), false, &delOut);
                acc ^= delOut.Strlen() << 10;
                // Thai grapheme cluster (consonant + combining vowel) to distinguish singleChar true vs false
                f->InsertText("\xe0\xb8\x81\xe0\xb8\xb4", 6, 0);
                f->DeleteCharAt(0, false, &delOut);
                acc ^= delOut.Strlen() << 12;
                f->DeleteAtPos(0, 1, 2, &delOut);
                f->DeleteRangePos(0, 0, 0, 2, &delOut);
                // Typed insert (including Thai grapheme overwrite) + undo/redo
                auto origInsertTyped = ctx.Original<uint8_t(__thiscall *)(void *, const cRZString *)>(0x95030e);
                f->InsertText("\xe0\xb8\x81\xe0\xb8\xb4", 6, 0);
                f->SetInsertIndex(0);
                {
                    cRZString ov("z");
                    origInsertTyped(e, &ov);
                }
                for (int k = 0; k < 5; ++k) {
                    cRZString s("xy");
                    origInsertTyped(e, &s);
                }
                acc ^= f->Undo() ? 0x10000u : 0u;
                acc ^= f->Undo() ? 0x20000u : 0u;
                acc ^= f->Redo() ? 0x40000u : 0u;
                return acc;
            },
            [&](cGZWinTextEdit *e, TextEditWorld &) {
                cIGZWinTextEdit *f = Face(e);
                uint32_t acc = 0;
                cRZString init("Hello\nworld\x01!\nLine3 test");
                e->SetCaption(&init);
                f->SetText(&init, true);
                char buf[32]{};
                uint32_t bufLen = 10;
                f->GetTextBuffer(buf, &bufLen);
                acc ^= bufLen;
                acc ^= f->InsertTextAtPos("ABC", 3, 0, 2);
                acc ^= f->FindText("world", 5, 0, true) << 4;
                acc ^= f->FindText("world", 5, 20, false) << 8;
                cRZString delOut;
                f->DeleteCharAt(1, true, &delOut);
                f->DeleteCharAt(f->GetTextLength(), false, &delOut);
                acc ^= delOut.Strlen() << 10;
                // Thai grapheme cluster (consonant + combining vowel) to distinguish singleChar true vs false
                f->InsertText("\xe0\xb8\x81\xe0\xb8\xb4", 6, 0);
                f->DeleteCharAt(0, false, &delOut);
                acc ^= delOut.Strlen() << 12;
                f->DeleteAtPos(0, 1, 2, &delOut);
                f->DeleteRangePos(0, 0, 0, 2, &delOut);
                f->InsertText("\xe0\xb8\x81\xe0\xb8\xb4", 6, 0);
                f->SetInsertIndex(0);
                {
                    cRZString ov("z");
                    e->InsertTypedString(&ov);
                }
                for (int k = 0; k < 5; ++k) {
                    cRZString s("xy");
                    e->InsertTypedString(&s);
                }
                acc ^= f->Undo() ? 0x10000u : 0u;
                acc ^= f->Undo() ? 0x20000u : 0u;
                acc ^= f->Redo() ? 0x40000u : 0u;
                return acc;
            });
    }
}

// ---------------------------------------------------------------------------------------------------------
// 4. Caret movement, coordinates, scrolling, SetArea, Autofit, scrollbars

DIFF_TEST(cGZWinTextEdit_CaretCoordsAndScroll, 0x94f69a)
{
    ScopedTextEditHooks hooks;

    for (uint32_t mode = 0; mode < 4; ++mode) {
        RunPair(
            ctx, "CaretCoordsAndScroll", mode,
            mode == 2 ? (0x11ffu | cGZWinTextEdit::kStylePassword)
                      : (mode == 3 ? (0x11ffu & ~cGZWinTextEdit::kStyleWordWrap) : 0x11ffu),
            [&ctx, mode](cGZWinTextEdit *e, TextEditWorld &w, int side) {
                e->mFlags |= cGZWin::kFlagVisible | cGZWin::kFlagActivated;
                e->mFont.Assign(reinterpret_cast<cIGZFont *>(&w.font));
                e->mEncoding = 8;
                if (mode == 1) {
                    if (!Face(e)->SetExternalVScrollbar(reinterpret_cast<cIGZWinScrollbar2 *>(&w.extVScroll)) ||
                        !Face(e)->SetExternalHScrollbar(reinterpret_cast<cIGZWinScrollbar2 *>(&w.extHScroll)))
                        ctx.Fail("CaretCoordsAndScroll side %d: an external scrollbar was not taken in", side);
                }
                e->SetArea(0, 0, 90, 36);
                Face(e)->SetTextRaw("one  two three\nfour  five six\nseven eight nine\nten eleven twelve", 0, false);
            },
            [&](cGZWinTextEdit *e, TextEditWorld &) {
                cIGZWinTextEdit *f = Face(e);
                uint32_t acc = 0;
                uint32_t idx = 0, ln = 0, col = 0;
                int32_t px = 0, py = 0;
                f->PointToIndex(&idx, 24, 14);
                acc ^= idx;
                f->PointToLineCol(&ln, &col, 24, 14);
                acc ^= (ln << 8) ^ col;
                f->LineColToPoint(ln, col, &px, &py);
                acc ^= static_cast<uint32_t>(px + py * 31);
                f->XToLineCol(ln, &col, 20);
                acc ^= col << 4;
                f->SetInsertPos(1, 3);
                int32_t gl = 0, gc = 0;
                f->GetInsertPos(&gl, &gc);
                acc ^= static_cast<uint32_t>(gl + gc);
                f->MoveInsertByChars(3);
                f->MoveInsertByChars(-2);
                f->MoveInsertByWords(2);
                acc ^= e->mCaretIndex << 12;
                f->MoveInsertByWords(-1);
                e->MoveCaretByUnits(2);
                e->MoveCaretByUnits(-1);
                f->SetSelection(2, 10);
                uint32_t s0 = 0, s1 = 0;
                f->GetSelection(&s0, &s1);
                acc ^= (s0 ^ (s1 << 5));
                acc ^= f->ScrollDown() ? 1u : 0u;
                acc ^= f->ScrollUp() ? 2u : 0u;
                acc ^= f->PageDown() ? 4u : 0u;
                acc ^= f->PageUp() ? 8u : 0u;
                acc ^= f->ScrollToBottom() ? 16u : 0u;
                acc ^= f->ScrollToTop() ? 32u : 0u;
                acc ^= e->ScrollRight() ? 64u : 0u;
                acc ^= e->ScrollLeft() ? 128u : 0u;
                acc ^= f->IsVScrollbarVisible() ? 256u : 0u;
                acc ^= f->IsHScrollbarVisible() ? 512u : 0u;
                f->Autofit();
                f->SetExternalVScrollbar(nullptr);
                f->SetExternalHScrollbar(nullptr);
                return acc;
            },
            [&](cGZWinTextEdit *e, TextEditWorld &) {
                cIGZWinTextEdit *f = Face(e);
                uint32_t acc = 0;
                uint32_t idx = 0, ln = 0, col = 0;
                int32_t px = 0, py = 0;
                f->PointToIndex(&idx, 24, 14);
                acc ^= idx;
                f->PointToLineCol(&ln, &col, 24, 14);
                acc ^= (ln << 8) ^ col;
                f->LineColToPoint(ln, col, &px, &py);
                acc ^= static_cast<uint32_t>(px + py * 31);
                f->XToLineCol(ln, &col, 20);
                acc ^= col << 4;
                f->SetInsertPos(1, 3);
                int32_t gl = 0, gc = 0;
                f->GetInsertPos(&gl, &gc);
                acc ^= static_cast<uint32_t>(gl + gc);
                f->MoveInsertByChars(3);
                f->MoveInsertByChars(-2);
                f->MoveInsertByWords(2);
                acc ^= e->mCaretIndex << 12;
                f->MoveInsertByWords(-1);
                e->MoveCaretByUnits(2);
                e->MoveCaretByUnits(-1);
                f->SetSelection(2, 10);
                uint32_t s0 = 0, s1 = 0;
                f->GetSelection(&s0, &s1);
                acc ^= (s0 ^ (s1 << 5));
                acc ^= f->ScrollDown() ? 1u : 0u;
                acc ^= f->ScrollUp() ? 2u : 0u;
                acc ^= f->PageDown() ? 4u : 0u;
                acc ^= f->PageUp() ? 8u : 0u;
                acc ^= f->ScrollToBottom() ? 16u : 0u;
                acc ^= f->ScrollToTop() ? 32u : 0u;
                acc ^= e->ScrollRight() ? 64u : 0u;
                acc ^= e->ScrollLeft() ? 128u : 0u;
                acc ^= f->IsVScrollbarVisible() ? 256u : 0u;
                acc ^= f->IsHScrollbarVisible() ? 512u : 0u;
                f->Autofit();
                f->SetExternalVScrollbar(nullptr);
                f->SetExternalHScrollbar(nullptr);
                return acc;
            });
    }
}

// ---------------------------------------------------------------------------------------------------------
// 5. Input & messages: DoMessage, OnKeyChar, OnKeyDown (all keys), OnKeyUp, Focus, Mouse

DIFF_TEST(cGZWinTextEdit_InputAndMessages, 0x94d879)
{
    ScopedTextEditHooks hooks;

    RunPair(
        ctx, "InputAndMessages", 1, 0x11ffu | cGZWinTextEdit::kStyleNotifyFocusGained |
                                        cGZWinTextEdit::kStyleNotifyFocusLost | cGZWinTextEdit::kStylePromptActive,
        [](cGZWinTextEdit *e, TextEditWorld &w, int) {
            e->mFlags |= cGZWin::kFlagVisible | cGZWin::kFlagActivated;
            e->mFont.Assign(reinterpret_cast<cIGZFont *>(&w.font));
            e->mClipboard = reinterpret_cast<cIGZClipboardManager *>(&w.clipboard);
            e->mEncoding = 8;
            e->SetArea(0, 0, 100, 36);
            Face(e)->SetTextRaw("alpha beta\ngamma delta\nepsilon zeta\neta theta", 0, false);
            e->mEditStyle |= cGZWinTextEdit::kStylePromptActive;
        },
        [&](cGZWinTextEdit *e, TextEditWorld &w) {
            uint32_t acc = 0;
            acc = (acc << 1) ^ (e->OnFocusGained(nullptr) ? 1u : 0u);
            Face(e)->SetTextRaw("alpha beta\ngamma delta\nepsilon zeta\neta theta", 0, false);
            acc = (acc << 1) ^ (e->OnKeyChar('A') ? 1u : 0u);
            acc = (acc << 1) ^ (e->OnKeyChar('\r') ? 1u : 0u);
            acc = (acc << 1) ^ (e->OnKeyChar(0x01) ? 1u : 0u); // ignored control char
            // UTF-8 2-byte sequence (0xc3 0xa9 = U+00E9)
            acc = (acc << 1) ^ (e->OnKeyChar(0xc3) ? 1u : 0u);
            acc = (acc << 1) ^ (e->OnKeyChar(0xa9) ? 1u : 0u);
            const uint32_t keys[] = {0x27, 0x25, 0x28, 0x26, 0x22, 0x21, 0x23, 0x24,
                                     0x2d, 0x2e, 0x08, 0x0d, 0x1b, 0x43, 0x58, 0x56, 0x5a, 0x59};
            for (uint32_t k : keys) {
                acc = (acc * 33u) ^ (e->OnKeyDown(k, 0) ? 1u : 0u) ^ (e->mCaretIndex << 4);
                acc = (acc * 33u) ^ (e->OnKeyDown(k, 1) ? 2u : 0u) ^ (e->mCaretIndex << 4); // shift
                acc = (acc * 33u) ^ (e->OnKeyDown(k, 2) ? 4u : 0u) ^ (e->mCaretIndex << 4); // ctrl
                acc = (acc * 33u) ^ (e->OnKeyDown(k, 4) ? 8u : 0u) ^ (e->mCaretIndex << 4); // alt
            }
            acc = (acc * 33u) ^ (e->OnKeyUp(0x1b, 0) ? 1u : 0u);
            acc = (acc * 33u) ^ (e->OnKeyUp(0x41, 0) ? 2u : 0u);
            acc = (acc * 33u) ^ (e->OnMouseDown(48, 2, 0) ? 4u : 0u) ^ (e->mCaretLine << 8) ^ e->mCaretCol;
            gFakeTicks += 100; // within double-click window
            acc = (acc * 33u) ^ (e->OnMouseDown(48, 2, 0) ? 8u : 0u) ^ (e->mSelStart << 8) ^ e->mSelEnd;
            acc = (acc * 33u) ^ (e->OnMouseMove(40, 20, 0) ? 16u : 0u);
            w.cursorX = -10;
            w.cursorY = -10;
            cGZMessage dragMsg{cGZWinTextEdit::kMsgDragScroll, 0, nullptr, 0};
            acc = (acc * 33u) ^ (e->DoMessage(&dragMsg) ? 32u : 0u);
            acc = (acc * 33u) ^ (e->OnMouseUp(40, 20, 0) ? 64u : 0u);
            acc = (acc * 33u) ^ (e->OnMouseDownR(10, 10, 0) ? 128u : 0u);
            acc = (acc * 33u) ^ (e->OnMouseWheel(10, 10, 0, -200) ? 256u : 0u);
            acc = (acc * 33u) ^ (e->OnMouseWheel(10, 10, 0, 200) ? 512u : 0u);
            cGZMessage blinkMsg{cGZWinTextEdit::kMsgCaretBlink, 0, nullptr, 0};
            acc = (acc * 33u) ^ (e->DoMessage(&blinkMsg) ? 1024u : 0u);
            acc = (acc * 33u) ^ (e->OnFocusLost(nullptr) ? 2048u : 0u);
            return acc;
        },
        [&](cGZWinTextEdit *e, TextEditWorld &w) {
            uint32_t acc = 0;
            acc = (acc << 1) ^ (e->OnFocusGained(nullptr) ? 1u : 0u);
            Face(e)->SetTextRaw("alpha beta\ngamma delta\nepsilon zeta\neta theta", 0, false);
            acc = (acc << 1) ^ (e->OnKeyChar('A') ? 1u : 0u);
            acc = (acc << 1) ^ (e->OnKeyChar('\r') ? 1u : 0u);
            acc = (acc << 1) ^ (e->OnKeyChar(0x01) ? 1u : 0u);
            acc = (acc << 1) ^ (e->OnKeyChar(0xc3) ? 1u : 0u);
            acc = (acc << 1) ^ (e->OnKeyChar(0xa9) ? 1u : 0u);
            const uint32_t keys[] = {0x27, 0x25, 0x28, 0x26, 0x22, 0x21, 0x23, 0x24,
                                     0x2d, 0x2e, 0x08, 0x0d, 0x1b, 0x43, 0x58, 0x56, 0x5a, 0x59};
            for (uint32_t k : keys) {
                acc = (acc * 33u) ^ (e->OnKeyDown(k, 0) ? 1u : 0u) ^ (e->mCaretIndex << 4);
                acc = (acc * 33u) ^ (e->OnKeyDown(k, 1) ? 2u : 0u) ^ (e->mCaretIndex << 4);
                acc = (acc * 33u) ^ (e->OnKeyDown(k, 2) ? 4u : 0u) ^ (e->mCaretIndex << 4);
                acc = (acc * 33u) ^ (e->OnKeyDown(k, 4) ? 8u : 0u) ^ (e->mCaretIndex << 4);
            }
            acc = (acc * 33u) ^ (e->OnKeyUp(0x1b, 0) ? 1u : 0u);
            acc = (acc * 33u) ^ (e->OnKeyUp(0x41, 0) ? 2u : 0u);
            acc = (acc * 33u) ^ (e->OnMouseDown(48, 2, 0) ? 4u : 0u) ^ (e->mCaretLine << 8) ^ e->mCaretCol;
            gFakeTicks += 100;
            acc = (acc * 33u) ^ (e->OnMouseDown(48, 2, 0) ? 8u : 0u) ^ (e->mSelStart << 8) ^ e->mSelEnd;
            acc = (acc * 33u) ^ (e->OnMouseMove(40, 20, 0) ? 16u : 0u);
            w.cursorX = -10;
            w.cursorY = -10;
            cGZMessage dragMsg{cGZWinTextEdit::kMsgDragScroll, 0, nullptr, 0};
            acc = (acc * 33u) ^ (e->DoMessage(&dragMsg) ? 32u : 0u);
            acc = (acc * 33u) ^ (e->OnMouseUp(40, 20, 0) ? 64u : 0u);
            acc = (acc * 33u) ^ (e->OnMouseDownR(10, 10, 0) ? 128u : 0u);
            acc = (acc * 33u) ^ (e->OnMouseWheel(10, 10, 0, -200) ? 256u : 0u);
            acc = (acc * 33u) ^ (e->OnMouseWheel(10, 10, 0, 200) ? 512u : 0u);
            cGZMessage blinkMsg{cGZWinTextEdit::kMsgCaretBlink, 0, nullptr, 0};
            acc = (acc * 33u) ^ (e->DoMessage(&blinkMsg) ? 1024u : 0u);
            acc = (acc * 33u) ^ (e->OnFocusLost(nullptr) ? 2048u : 0u);
            return acc;
        });

    // DoMessage scrollbar notifications + non-editable mouse notifications
    RunPair(
        ctx, "DoMessageScrollbars", 2, 0x0000u,
        [](cGZWinTextEdit *e, TextEditWorld &w, int) {
            e->mVScrollbar = reinterpret_cast<cIGZWinScrollbar *>(&w.vScroll);
            e->mHScrollbar = reinterpret_cast<cIGZWinScrollbar *>(&w.hScroll);
            e->mExternalVScrollbar.Assign(reinterpret_cast<cIGZWinScrollbar2 *>(&w.extVScroll));
            e->mExternalHScrollbar.Assign(reinterpret_cast<cIGZWinScrollbar2 *>(&w.extHScroll));
            w.vScrollVal = 3;
            w.hScrollVal = 12;
            w.extVScrollVal = 5;
            w.extHScrollVal = 20;
        },
        [&](cGZWinTextEdit *e, TextEditWorld &) {
            cGZMessage m1{3, cGZWinTextEdit::kMsgScrollbarValue, nullptr, 0};
            cGZMessage m2{3, cGZWinTextEdit::kMsgScrollbarValue, reinterpret_cast<void *>(1), 0};
            cGZMessage m3{cGZWinTextEdit::kMsgScrollbar2Value, 0, nullptr, 0};
            cGZMessage m4{cGZWinTextEdit::kMsgScrollbar2Value, 0, reinterpret_cast<void *>(1), 0};
            e->DoMessage(&m1);
            e->DoMessage(&m2);
            e->DoMessage(&m3);
            e->DoMessage(&m4);
            e->OnMouseDown(5, 5, 0);
            e->OnMouseDownR(6, 6, 0);
            return 1u;
        },
        [&](cGZWinTextEdit *e, TextEditWorld &) {
            cGZMessage m1{3, cGZWinTextEdit::kMsgScrollbarValue, nullptr, 0};
            cGZMessage m2{3, cGZWinTextEdit::kMsgScrollbarValue, reinterpret_cast<void *>(1), 0};
            cGZMessage m3{cGZWinTextEdit::kMsgScrollbar2Value, 0, nullptr, 0};
            cGZMessage m4{cGZWinTextEdit::kMsgScrollbar2Value, 0, reinterpret_cast<void *>(1), 0};
            e->DoMessage(&m1);
            e->DoMessage(&m2);
            e->DoMessage(&m3);
            e->DoMessage(&m4);
            e->OnMouseDown(5, 5, 0);
            e->OnMouseDownR(6, 6, 0);
            return 1u;
        });
}

// ---------------------------------------------------------------------------------------------------------
// 6. Draw (0x94e7bc) & GetVisibleLineSpan (0x94f3b5)

DIFF_TEST(cGZWinTextEdit_Draw, 0x94e7bc)
{
    ScopedTextEditHooks hooks;

    for (uint32_t mode = 0; mode < 7; ++mode) {
        RunPair(
            ctx, "Draw", mode,
            mode == 4 ? (0x11ffu | cGZWinTextEdit::kStylePassword)
                      : (mode == 3 ? (0x11ffu & ~cGZWinTextEdit::kStyleWordWrap) : 0x11ffu),
            [mode](cGZWinTextEdit *e, TextEditWorld &w, int) {
                e->mFlags |= cGZWin::kFlagVisible | cGZWin::kFlagActivated;
                e->mFont.Assign(reinterpret_cast<cIGZFont *>(&w.font));
                if (mode == 5 || mode == 6) w.lineSpacing = 28; // thick caret (>= 24)
                w.font.Returns(35, static_cast<uint32_t>(w.lineSpacing));
                e->SetArea(0, 0, 100, 48);
                Face(e)->SetTextRaw("Hello world\nSecond line here\nThird line", 0, false);
                e->mCaretVisible = true;
                if (mode == 1) {
                    Face(e)->SetBackgroundImage(reinterpret_cast<cIGZLegacyImage *>(&w.bgImage), false);
                    Face(e)->SetSelection(0, 11); // full first line selected
                } else if (mode == 2) {
                    Face(e)->SetBackgroundImage(reinterpret_cast<cIGZLegacyImage *>(&w.bgImage), true);
                    Face(e)->SetSelection(2, 8); // partial line selected
                } else if (mode == 3) {
                    e->mScrollX = 16; // horizontal scroll -> GetVisibleLineSpan
                    Face(e)->SetSelection(3, 15);
                } else if (mode == 4) {
                    Face(e)->SetSelection(1, 5);
                } else if (mode == 5) {
                    w.hasFocus = false;
                    e->mEditStyle |= cGZWinTextEdit::kStyleShowSelectionAlways;
                    Face(e)->SetSelection(2, 10);
                } else if (mode == 6) {
                    w.hasFocus = true; // focused thick-caret draw path
                }
            },
            [&](cGZWinTextEdit *e, TextEditWorld &) { return e->Draw() ? 1u : 0u; },
            [&](cGZWinTextEdit *e, TextEditWorld &) { return e->Draw() ? 1u : 0u; });
    }
}

// ---------------------------------------------------------------------------------------------------------
// 7. Hooked adapter route (+0 and +0xf8), Thai/mMaxGlyphs, mMaxUndo trim, and 4-way drag scroll

DIFF_TEST(cGZWinTextEdit_AdaptersAndEdgeCases, 0x94d604)
{
    ScopedTextEditHooks hooks;

    // Direct __fastcall adapter route vs original RVAs (both +0 and +0xf8 faces)
    RunPair(
        ctx, "AdapterRoute", 1, 0x11ffu,
        [](cGZWinTextEdit *e, TextEditWorld &w, int) {
            e->mFlags |= cGZWin::kFlagVisible | cGZWin::kFlagActivated;
            e->mFont.Assign(reinterpret_cast<cIGZFont *>(&w.font));
            e->SetArea(0, 0, 100, 48);
        },
        [&](cGZWinTextEdit *e, TextEditWorld &) {
            cIGZWinTextEdit *f = Face(e);
            uint32_t acc = 0;
            acc ^= ctx.Original<uint8_t(__thiscall *)(void *, uint8_t)>(0x952420)(e, 1);
            acc ^= ctx.Original<uint8_t(__thiscall *)(void *, uint8_t)>(0x952420)(e, 0) << 1;
            acc ^= ctx.Original<uint8_t(__thiscall *)(void *, const char *, uint32_t, uint8_t)>(0x9520ed)(
                       f, "Hello\nWorld", 0, 0)
                   << 2;
            acc ^= ctx.Original<uint32_t(__thiscall *)(void *, const char *, uint32_t, uint32_t)>(0x9500d2)(f, "!", 1, 5)
                   << 3;
            acc ^= ctx.Original<uint32_t(__thiscall *)(void *)>(0x94f83e)(f) << 4;
            acc ^= ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x94f19f)(f, 0) << 5;
            uint32_t ln = 0, col = 0, idx = 0;
            ctx.Original<void(__thiscall *)(void *, uint32_t *, uint32_t *, uint32_t)>(0x94f60e)(f, &ln, &col, 6);
            acc ^= (ln << 8) ^ (col << 12);
            acc ^= ctx.Original<uint8_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t *)>(0x94f55a)(f, ln, col,
                                                                                                         &idx)
                   << 16;
            acc ^= idx << 17;
            acc ^= ctx.Original<uint8_t(__thiscall *)(void *, uint32_t)>(0x9504ec)(f, cGZWinTextEdit::kStyleEditable)
                   << 20;
            ctx.Original<void(__thiscall *)(void *, uint32_t, uint32_t)>(0x9514e0)(e, cGZWin::kFlagVisible, 1);
            acc ^= ctx.Original<uint8_t(__thiscall *)(void *)>(0x94e7bc)(e) << 21;
            return acc;
        },
        [&](cGZWinTextEdit *e, TextEditWorld &) {
            cIGZWinTextEdit *f = Face(e);
            uint32_t acc = 0;
            acc ^= cGZWinTextEditAdapters::SetCaretBlinking(e, nullptr, 1) ? 1u : 0u;
            acc ^= (cGZWinTextEditAdapters::SetCaretBlinking(e, nullptr, 0) ? 1u : 0u) << 1;
            acc ^= (cGZWinTextEditAdapters::SetTextRaw(f, nullptr, "Hello\nWorld", 0, 0) ? 1u : 0u) << 2;
            acc ^= cGZWinTextEditAdapters::InsertText(f, nullptr, "!", 1, 5) << 3;
            acc ^= cGZWinTextEditAdapters::GetLineCount(f, nullptr) << 4;
            acc ^= cGZWinTextEditAdapters::GetLineLength(f, nullptr, 0) << 5;
            uint32_t ln = 0, col = 0, idx = 0;
            cGZWinTextEditAdapters::IndexToLineCol(f, nullptr, &ln, &col, 6);
            acc ^= (ln << 8) ^ (col << 12);
            acc ^= (cGZWinTextEditAdapters::LineColToIndex(f, nullptr, ln, col, &idx) ? 1u : 0u) << 16;
            acc ^= idx << 17;
            acc ^= (cGZWinTextEditAdapters::IsEditFlagSet(f, nullptr, cGZWinTextEdit::kStyleEditable) ? 1u : 0u) << 20;
            cGZWinTextEditAdapters::SetFlag(e, nullptr, cGZWin::kFlagVisible, 1);
            acc ^= (cGZWinTextEditAdapters::Draw(e, nullptr) ? 1u : 0u) << 21;
            return acc;
        });

    // Thai WTT filtering + mMaxGlyphs + mMaxUndo trim + 4-way drag scroll
    RunPair(
        ctx, "ThaiAndLimits", 2, 0x11ffu & ~cGZWinTextEdit::kStyleWordWrap,
        [](cGZWinTextEdit *e, TextEditWorld &w, int) {
            e->mFlags |= cGZWin::kFlagVisible | cGZWin::kFlagActivated;
            e->mFont.Assign(reinterpret_cast<cIGZFont *>(&w.font));
            e->mEncoding = 8;
            e->mSoundIds[0] = 0x4444u;
            e->SetArea(0, 0, 60, 24);
        },
        [&](cGZWinTextEdit *e, TextEditWorld &w) {
            cIGZWinTextEdit *f = Face(e);
            uint32_t acc = 0;
            // Leading Thai combining vowel (rejected) + valid consonant + vowel + tone + sara am
            const char thai1[] = "\xe0\xb8\xb4\xe0\xb8\x81\xe0\xb8\xb4\xe0\xb9\x88\xe0\xb8\x81\xe0\xb8\xb3";
            acc ^= f->SetTextRaw(thai1, static_cast<uint32_t>(sizeof(thai1) - 1), false) ? 1u : 0u;
            f->SetMaxGlyphs(3);
            acc ^= f->InsertText("\xe0\xb8\x81\xe0\xb8\xb4\xe0\xb8\x82", 9, 0) << 1;
            f->SetMaxGlyphs(0);
            f->SetMaxUndo(2);
            f->SetTextRaw("line1 very long text\nline2 very long text\nline3\nline4", 0, false);
            for (int i = 0; i < 4; ++i) {
                e->OnKeyChar(static_cast<uint8_t>('a' + i));
            }
            acc ^= f->Undo() ? 16u : 0u;
            acc ^= f->Undo() ? 32u : 0u;
            acc ^= f->Undo() ? 64u : 0u; // should hit bottom of trimmed stack
            acc ^= f->Redo() ? 128u : 0u;
            // 4-way drag scroll
            e->OnMouseDown(10, 10, 0);
            cGZMessage dragMsg{cGZWinTextEdit::kMsgDragScroll, 0, nullptr, 0};
            const int32_t coords[4][2] = {{-15, -15}, {150, 150}, {-15, 150}, {150, -15}};
            for (const auto &pt : coords) {
                w.cursorX = pt[0];
                w.cursorY = pt[1];
                e->DoMessage(&dragMsg);
            }
            e->OnMouseUp(10, 10, 0);
            return acc;
        },
        [&](cGZWinTextEdit *e, TextEditWorld &w) {
            cIGZWinTextEdit *f = Face(e);
            uint32_t acc = 0;
            const char thai1[] = "\xe0\xb8\xb4\xe0\xb8\x81\xe0\xb8\xb4\xe0\xb9\x88\xe0\xb8\x81\xe0\xb8\xb3";
            acc ^= f->SetTextRaw(thai1, static_cast<uint32_t>(sizeof(thai1) - 1), false) ? 1u : 0u;
            f->SetMaxGlyphs(3);
            acc ^= f->InsertText("\xe0\xb8\x81\xe0\xb8\xb4\xe0\xb8\x82", 9, 0) << 1;
            f->SetMaxGlyphs(0);
            f->SetMaxUndo(2);
            f->SetTextRaw("line1 very long text\nline2 very long text\nline3\nline4", 0, false);
            for (int i = 0; i < 4; ++i) {
                e->OnKeyChar(static_cast<uint8_t>('a' + i));
            }
            acc ^= f->Undo() ? 16u : 0u;
            acc ^= f->Undo() ? 32u : 0u;
            acc ^= f->Undo() ? 64u : 0u;
            acc ^= f->Redo() ? 128u : 0u;
            e->OnMouseDown(10, 10, 0);
            cGZMessage dragMsg{cGZWinTextEdit::kMsgDragScroll, 0, nullptr, 0};
            const int32_t coords[4][2] = {{-15, -15}, {150, 150}, {-15, 150}, {150, -15}};
            for (const auto &pt : coords) {
                w.cursorX = pt[0];
                w.cursorY = pt[1];
                e->DoMessage(&dragMsg);
            }
            e->OnMouseUp(10, 10, 0);
            return acc;
        });

    // SetTextRaw with no font set (mFont == nullptr -> ReflowLines returns early, mLineStarts stays empty).
    RunPair(
        ctx, "SetTextNoFont", 4, 0x11ffu,
        [](cGZWinTextEdit *e, TextEditWorld &, int) {
            e->mEncoding = 8;
            e->SetArea(0, 0, 60, 24);
        },
        [&](cGZWinTextEdit *e, TextEditWorld &) {
            cIGZWinTextEdit *f = Face(e);
            uint32_t acc = f->SetTextRaw("no-font text", 0, false) ? 1u : 0u;
            acc ^= f->GetLineCount() << 2;
            acc ^= f->GetTextLength() << 8;
            return acc;
        },
        [&](cGZWinTextEdit *e, TextEditWorld &) {
            cIGZWinTextEdit *f = Face(e);
            uint32_t acc = f->SetTextRaw("no-font text", 0, false) ? 1u : 0u;
            acc ^= f->GetLineCount() << 2;
            acc ^= f->GetTextLength() << 8;
            return acc;
        });

    // Edge cases covering clamping, negative-y hit test, scrolled LineColToPoint, PageUp clamp,
    // RecordUndoDelete redo-stack clear, last-word SelectWordAtCaret, and tiny-height Autofit/RecalculateMetrics.
    RunPair(
        ctx, "EdgeCasesB2", 5, 0x11ffu & ~cGZWinTextEdit::kStyleWordWrap,
        [](cGZWinTextEdit *e, TextEditWorld &w, int) {
            e->mFlags |= cGZWin::kFlagVisible | cGZWin::kFlagActivated;
            e->mFont.Assign(reinterpret_cast<cIGZFont *>(&w.font));
            e->mEncoding = 8;
            e->SetArea(0, 0, 120, 40);
            Face(e)->SetTextRaw("alpha zeta\nline2\nline3\nline4\nline5", 0, false);
        },
        [&](cGZWinTextEdit *e, TextEditWorld &) {
            cIGZWinTextEdit *f = Face(e);
            uint32_t acc = 0;
            // InsertText clamp (index > len) & DeleteRange guard (index == len)
            acc ^= f->InsertText("!", 1, 9999) << 1;
            cRZString delOut;
            acc ^= f->DeleteRange(f->GetTextLength(), 2, &delOut) << 3;
            // PointToLineCol with y < 0 (clamps x to 0)
            uint32_t ln = 0, col = 0, idx = 0;
            f->PointToLineCol(&ln, &col, 24, -5);
            acc ^= (ln << 5) ^ (col << 7);
            // LineColToPoint with non-zero horizontal scroll
            e->mScrollX = 16;
            int32_t px = 0, py = 0;
            f->LineColToPoint(0, 3, &px, &py);
            acc ^= static_cast<uint32_t>(px + py * 13);
            e->mScrollX = 0;
            // LineColToIndex at exact end of text (index == len -> returns true)
            const uint32_t lastLine = f->GetLineCount() - 1;
            acc ^= f->LineColToIndex(lastLine, f->GetLineLength(lastLine), &idx) ? 0x100u : 0u;
            acc ^= idx << 9;
            // SetInsertPos col > lineLen
            f->SetInsertPos(0, 999);
            acc ^= e->mCaretCol << 12;
            // PageUp clamp when 0 < mTopLine < mVisibleLines
            e->mTopLine = 1;
            acc ^= f->PageUp() ? 0x200u : 0u;
            acc ^= static_cast<uint32_t>(e->mTopLine) << 14;
            // RecordUndoDelete clears non-empty mRedoStack
            e->OnKeyChar('Q');
            acc ^= f->Undo() ? 0x400u : 0u;
            e->OnKeyDown(0x2e, 0); // Delete -> RecordUndoDelete
            acc ^= f->Redo() ? 0x800u : 0u;
            // SelectWordAtCaret on last word (mSelEnd reaches len)
            f->SetTextRaw("alpha zeta", 0, false);
            e->OnMouseDown(60, 4, 0);
            gFakeTicks += 100;
            e->OnMouseDown(60, 4, 0);
            acc ^= (e->mSelStart << 16) ^ (e->mSelEnd << 20);
            // ClampCaretAndSelection (mSelEnd > len) + RecalculateMetrics (mVisibleLines 0->1) + Autofit (lines 0->1)
            e->mSelEnd = 999;
            e->SetArea(0, 0, 100, 4);
            acc ^= e->mSelEnd << 24;
            acc ^= static_cast<uint32_t>(e->mVisibleLines) << 28;
            f->Autofit();
            acc ^= static_cast<uint32_t>(e->GetHeight());
            return acc;
        },
        [&](cGZWinTextEdit *e, TextEditWorld &) {
            cIGZWinTextEdit *f = Face(e);
            uint32_t acc = 0;
            acc ^= f->InsertText("!", 1, 9999) << 1;
            cRZString delOut;
            acc ^= f->DeleteRange(f->GetTextLength(), 2, &delOut) << 3;
            uint32_t ln = 0, col = 0, idx = 0;
            f->PointToLineCol(&ln, &col, 24, -5);
            acc ^= (ln << 5) ^ (col << 7);
            e->mScrollX = 16;
            int32_t px = 0, py = 0;
            f->LineColToPoint(0, 3, &px, &py);
            acc ^= static_cast<uint32_t>(px + py * 13);
            e->mScrollX = 0;
            const uint32_t lastLine = f->GetLineCount() - 1;
            acc ^= f->LineColToIndex(lastLine, f->GetLineLength(lastLine), &idx) ? 0x100u : 0u;
            acc ^= idx << 9;
            f->SetInsertPos(0, 999);
            acc ^= e->mCaretCol << 12;
            e->mTopLine = 1;
            acc ^= f->PageUp() ? 0x200u : 0u;
            acc ^= static_cast<uint32_t>(e->mTopLine) << 14;
            e->OnKeyChar('Q');
            acc ^= f->Undo() ? 0x400u : 0u;
            e->OnKeyDown(0x2e, 0);
            acc ^= f->Redo() ? 0x800u : 0u;
            f->SetTextRaw("alpha zeta", 0, false);
            e->OnMouseDown(60, 4, 0);
            gFakeTicks += 100;
            e->OnMouseDown(60, 4, 0);
            acc ^= (e->mSelStart << 16) ^ (e->mSelEnd << 20);
            e->mSelEnd = 999;
            e->SetArea(0, 0, 100, 4);
            acc ^= e->mSelEnd << 24;
            acc ^= static_cast<uint32_t>(e->mVisibleLines) << 28;
            f->Autofit();
            acc ^= static_cast<uint32_t>(e->GetHeight());
            return acc;
        });
}

// ---------------------------------------------------------------------------------------------------------
// 8. The scrollbars the edit is given (0x951f53, 0x951837): taken in as a child, hidden, renumbered and kept, the bars it had
//    before torn down; or refused, and then nothing of it kept.

DIFF_TEST(cGZWinTextEdit_ExternalScrollbars, 0x951f53)
{
    ScopedTextEditHooks hooks;

    enum Case { kFromOldParent, kWithoutParent, kReplacing, kOverOwnBar, kOverShownBar, kAlreadyChild, kOwnBuffer,
                kUnregistered, kKeepsParent, kInactive, kCases };
    for (uint32_t seed = 0; seed < 2 * kCases; ++seed) {
        const uint32_t which = seed / 2;
        const bool vertical = seed % 2 == 0;
        const bool taken = which <= kOwnBuffer; // an edit that is the window's parent already lets it go first, like any other
        auto put = [vertical](cGZWinTextEdit *e, Fake *bar) {
            auto *const scrollbar = reinterpret_cast<cIGZWinScrollbar2 *>(bar);
            return vertical ? Face(e)->SetExternalVScrollbar(scrollbar) : Face(e)->SetExternalHScrollbar(scrollbar);
        };
        auto act = [&](cGZWinTextEdit *e, TextEditWorld &w) {
            Fake &bar = vertical ? w.extVScroll : w.extHScroll;
            Fake &window = vertical ? w.extVScrollWin : w.extHScrollWin;
            const bool result = put(e, &bar);
            drawfx::Note("children", {uint32_t(e->mChildren->windows.size()),
                                      e->mChildren->windows.empty() ? 0 : drawfx::Ptr(e->mChildren->windows.front())});
            drawfx::Note("parent", drawfx::Ptr(window.value[0]));
            drawfx::Note("counts", {uint32_t(bar.refs), uint32_t(window.refs)});
            return uint32_t(result);
        };
        RunPair(
            ctx, "ExternalScrollbars", seed, 0x11ffu & ~cGZWinTextEdit::kStyleWordWrap,
            [&](cGZWinTextEdit *e, TextEditWorld &w, int) {
                Fake &window = vertical ? w.extVScrollWin : w.extHScrollWin;
                Fake &own = vertical ? w.vScroll : w.hScroll;
                e->mFlags |= cGZWin::kFlagVisible | cGZWin::kFlagActivated;
                e->mFont.Assign(reinterpret_cast<cIGZFont *>(&w.font));
                e->SetArea(0, 0, 90, 36);
                switch (which) {
                case kWithoutParent: window.value[0] = 0; break;
                case kReplacing: put(e, vertical ? &w.extHScroll : &w.extVScroll); break; // the other bar, first
                case kOverOwnBar:
                case kOverShownBar:
                    // More text than the area holds: the edit makes a bar of its own, or shows the one it was given.
                    if (which == kOverShownBar) put(e, vertical ? &w.extHScroll : &w.extVScroll);
                    Face(e)->SetTextRaw("one two three four five six seven\n2\n3\n4\n5\n6\n7", 0, false);
                    if (which == kOverOwnBar && (vertical ? e->mVScrollbar : e->mHScrollbar) != reinterpret_cast<cIGZWinScrollbar *>(&own))
                        ctx.Fail("ExternalScrollbars seed %u: the edit made no bar of its own", seed);
                    break;
                case kAlreadyChild:
                    put(e, vertical ? &w.extVScroll : &w.extHScroll);
                    (vertical ? e->mSavedExternalVScrollbar : e->mSavedExternalHScrollbar).Assign(nullptr); // forgotten, still a child
                    break;
                case kOwnBuffer: window.value[1] = cGZWin::kFlagOwnBuffer | cGZWin::kFlagDrawsItself; break;
                case kUnregistered: winmsg::Know(w.winMgr, {e, &w.extOldParent, &w.fallbackWin}); break;
                case kKeepsParent:
                    window.value[0] = 0;
                    window.Returns(12, 0u);
                    break;
                case kInactive: window.Returns(4, 0u); break;
                default: break;
                }
            },
            [&](cGZWinTextEdit *e, TextEditWorld &w) {
                const uint32_t result = act(e, w);
                const Fake &bar = vertical ? w.extVScroll : w.extHScroll;
                const Fake &window = vertical ? w.extVScrollWin : w.extHScrollWin;
                const void *const saved = vertical ? e->mSavedExternalVScrollbar.Get() : e->mSavedExternalHScrollbar.Get();
                const bool child = !e->mChildren->windows.empty() && P(e->mChildren->windows.front()) == P(&window);
                if (result != uint32_t(taken) || (saved == &bar) != taken || (window.value[0] == P(e) && child) != taken)
                    ctx.Fail("ExternalScrollbars seed %u: the original returned %u, keeps the bar %d, has its window %d", seed, result,
                             saved == &bar, child);
                return result;
            },
            act);
        // Told to have none again: the window goes, and with it the bar.
        if (!taken) continue;
        RunPair(
            ctx, "ExternalScrollbarsRemoved", seed, 0x11ffu,
            [&](cGZWinTextEdit *e, TextEditWorld &w, int side) {
                e->mFont.Assign(reinterpret_cast<cIGZFont *>(&w.font));
                e->SetArea(0, 0, 90, 36);
                if (!put(e, vertical ? &w.extVScroll : &w.extHScroll))
                    ctx.Fail("ExternalScrollbarsRemoved seed %u side %d: not taken in", seed, side);
            },
            [&](cGZWinTextEdit *e, TextEditWorld &w) {
                const bool result = put(e, nullptr);
                const Fake &window = vertical ? w.extVScrollWin : w.extHScrollWin;
                if (!result || !e->mChildren->windows.empty() || window.value[0])
                    ctx.Fail("ExternalScrollbarsRemoved seed %u: the original still has the window", seed);
                return uint32_t(result);
            },
            [&](cGZWinTextEdit *e, TextEditWorld &) { return uint32_t(put(e, nullptr)); });
    }
}

// ---------------------------------------------------------------------------------------------------------
// 9. Where the bars go (0x951a37): none, its own, a given one or both, each way

DIFF_TEST(cGZWinTextEdit_ScrollbarLayout, 0x951a37)
{
    ScopedTextEditHooks hooks;

    enum Bars { kNone, kOwn = 1, kGiven = 2, kEvery = 4 };
    constexpr int32_t kWidth = 90, kHeight = 36;
    constexpr unsigned kSetArea = 64; // cIGZWin's
    using Areas = std::vector<std::vector<uint32_t>>; // window, left, top, right, bottom
    for (uint32_t seed = 0; seed < kEvery * kEvery; ++seed) {
        const uint32_t v = seed % kEvery, h = seed / kEvery;
        RunPair(
            ctx, "ScrollbarLayout", seed, 0x11ffu,
            [&](cGZWinTextEdit *e, TextEditWorld &w, int) {
                e->SetArea(0, 0, kWidth, kHeight);
                if (v & kOwn) e->mVScrollbar = reinterpret_cast<cIGZWinScrollbar *>(&w.vScroll);
                if (h & kOwn) e->mHScrollbar = reinterpret_cast<cIGZWinScrollbar *>(&w.hScroll);
                if (v & kGiven) e->mExternalVScrollbar.Assign(reinterpret_cast<cIGZWinScrollbar2 *>(&w.extVScroll));
                if (h & kGiven) e->mExternalHScrollbar.Assign(reinterpret_cast<cIGZWinScrollbar2 *>(&w.extHScroll));
                drawfx::gLog.clear();
            },
            [&](cGZWinTextEdit *e, TextEditWorld &w) {
                ctx.Original<void(__thiscall *)(void *)>(0x951a37)(e);
                Areas placed;
                for (const drawfx::Call &call : drawfx::gLog) {
                    if (call.iface != &fx_slots::cIGZWin || call.slot != kSetArea) continue;
                    placed.push_back({call.object});
                    placed.back().insert(placed.back().end(), call.words.begin(), call.words.end());
                }
                // Two bars leave each other room only when they are of a kind; of a mixed pair only the vertical one is placed. Its
                // own bars go before the given ones.
                const bool pair = (v & h) != 0;
                const bool vOwn = pair ? (v & h & kOwn) != 0 : (v & kOwn) != 0, hOwn = pair ? vOwn : (h & kOwn) != 0;
                const uint32_t vWindow = vOwn ? w.vScrollWin.id : w.extVScrollWin.id;
                const uint32_t hWindow = hOwn ? w.hScrollWin.id : w.extHScrollWin.id;
                const int32_t vWidth = vOwn ? 16 : 14, hHeight = hOwn ? 16 : 14; // as TextEditWorld has them
                Areas expected;
                if (h != kNone && (pair || v == kNone))
                    expected.push_back({hWindow, 0, uint32_t(kHeight - hHeight), uint32_t(kWidth - (pair ? vWidth : 0)), uint32_t(kHeight)});
                if (v != kNone)
                    expected.push_back({vWindow, uint32_t(kWidth + 1 - vWidth), 0, uint32_t(kWidth), uint32_t(kHeight - (pair ? hHeight : 0))});
                if (placed != expected)
                    ctx.Fail("ScrollbarLayout seed %u: the original placed %u windows, not where it should", seed, unsigned(placed.size()));
                return 1u;
            },
            [](cGZWinTextEdit *e, TextEditWorld &) {
                e->LayoutScrollbars();
                return 1u;
            });
    }
}

// ---------------------------------------------------------------------------------------------------------
// 10. Every message the edit sends its focus fallback, as that window gets it

DIFF_TEST(cGZWinTextEdit_FallbackMessages, 0x94e741)
{
    // Also covers the sends in 0x94e4b6, 0x94e501, 0x94e5ef, 0x94e493, 0x94d879, 0x9520ed's callers (SetText), 0x95089f (Redo),
    // Undo and InsertTypedString.
    ScopedTextEditHooks hooks;
    using Edit = cGZWinTextEdit;

    constexpr uint32_t kBackspace = 0x08, kReturn = 0x0d, kEscape = 0x1b, kUp = 0x26, kDown = 0x28, kDelete = 0x2e;
    constexpr uint32_t kChange = Edit::kStyleNotifyChange;
    struct Send {
        const char *label;
        uint32_t style; // added to an editable, selectable edit with undo; without kStyleEditable: neither
        uint32_t quiet; // the style without which it says nothing (0: it always speaks)
        uint32_t (*act)(Edit *);
        winmsg::Expected heard; // param1 0: the edit's face
    };
    static const Send kSends[] = {
        {"focus gained", 0, Edit::kStyleNotifyFocusGained, [](Edit *e) { return uint32_t(e->OnFocusGained(nullptr)); }, {Edit::kNotifyFocusGained, 0, 0, 0}},
        {"focus lost", 0, Edit::kStyleNotifyFocusLost, [](Edit *e) { return uint32_t(e->OnFocusLost(nullptr)); }, {Edit::kNotifyFocusLost, 0, 0, 0}},
        {"escape up", 0, 0, [](Edit *e) { return uint32_t(e->OnKeyUp(kEscape, 6)); }, {WindowMessage::kKeyUp, kEscape, 6, 0}},
        {"escape down", 0, 0, [](Edit *e) { return uint32_t(e->OnKeyDown(kEscape, 5)); }, {WindowMessage::kKeyDown, kEscape, 5, 0}},
        {"backspace", 0, kChange, [](Edit *e) { return uint32_t(e->OnKeyDown(kBackspace, 0)); }, {Edit::kNotifyTextChanged, 0, 0, 0}},
        {"delete", 0, kChange, [](Edit *e) { return uint32_t(e->OnKeyDown(kDelete, 0)); }, {Edit::kNotifyTextChanged, 0, 0, 0}},
        {"return", 0, Edit::kStyleNotifyReturn, [](Edit *e) { return uint32_t(e->OnKeyDown(kReturn, 0)); }, {Edit::kNotifyKey, 0, kReturn, 0}},
        {"up in a single line", Edit::kStyleSingleLine, kChange, [](Edit *e) { return uint32_t(e->OnKeyDown(kUp, 0)); }, {Edit::kNotifyKey, 0, kUp, 0}},
        {"down in a single line", Edit::kStyleSingleLine, kChange, [](Edit *e) { return uint32_t(e->OnKeyDown(kDown, 1)); }, {Edit::kNotifyKey, 0, kDown, 0}},
        {"a letter", 0, kChange, [](Edit *e) { return uint32_t(e->OnKeyChar('x')); }, {Edit::kNotifyTextChanged, 0, 0, 0}},
        {"text set", 0, 0, [](Edit *e) { cRZString text("other"); return uint32_t(Face(e)->SetText(&text, true)); }, {Edit::kNotifyTextChanged, 0, 0, 0}},
        {"undo", 0, kChange, [](Edit *e) { return uint32_t(Face(e)->Undo()); }, {Edit::kNotifyTextChanged, 0, 0, 0}},
        {"redo", 0, kChange, [](Edit *e) { return uint32_t(Face(e)->Redo()); }, {Edit::kNotifyTextChanged, 0, 0, 0}},
    };
    for (uint32_t seed = 0; seed < std::size(kSends) * 4; ++seed) {
        const Send &send = kSends[seed % std::size(kSends)];
        const uint32_t variant = seed / uint32_t(std::size(kSends)); // 0, 1: heard (answered 1, 0); 2: style off; 3: the window is gone
        const bool heard = variant < 2 || (variant == 2 && !send.quiet);
        RunPair(
            ctx, send.label, seed, 0x11ffu | send.style | (variant == 2 ? 0 : send.quiet),
            [&](Edit *e, TextEditWorld &w, int) {
                e->mFlags |= cGZWin::kFlagVisible | cGZWin::kFlagActivated;
                e->mFont.Assign(reinterpret_cast<cIGZFont *>(&w.font));
                e->mEncoding = 8;
                e->SetArea(0, 0, 100, 36);
                Face(e)->SetTextRaw("alpha beta", 0, false);
                Face(e)->SetInsertIndex(4);
                w.fallbackWin.Returns(3, uint32_t(variant != 1));
                const bool redoes = std::string_view(send.label) == "redo", undoes = std::string_view(send.label) == "undo";
                if (undoes || redoes) e->OnKeyChar('q');
                if (redoes) Face(e)->Undo();
                if (variant == 3) winmsg::Know(w.winMgr, {e});
                drawfx::gLog.clear(); // what setting up said is not the case's
            },
            [&](Edit *e, TextEditWorld &w) {
                const uint32_t result = send.act(e);
                winmsg::Expected expected = send.heard;
                if (!expected.param1) expected.param1 = drawfx::Ptr(Face(e));
                const unsigned times = winmsg::Heard(drawfx::gLog, w.fallbackWin.id, expected);
                if (times != unsigned(heard))
                    ctx.Fail("%s (seed %u): the original's fallback window heard it %u times", send.label, seed, times);
                return result;
            },
            [&](Edit *e, TextEditWorld &) { return send.act(e); });
    }

    // Neither editable nor selectable: the presses are the other window's.
    for (uint32_t seed = 0; seed < 4; ++seed) {
        const bool right = seed % 2 != 0, known = seed < 2;
        const int32_t x = 5 + int32_t(seed), y = -6 - int32_t(seed);
        auto press = [&](Edit *e, TextEditWorld &) { return uint32_t(right ? e->OnMouseDownR(x, y, 3) : e->OnMouseDown(x, y, 3)); };
        RunPair(
            ctx, "press on a label", seed, 0, [&](Edit *e, TextEditWorld &w, int) { if (!known) winmsg::Know(w.winMgr, {e}); },
            [&](Edit *e, TextEditWorld &w) {
                const uint32_t result = press(e, w);
                const unsigned times = winmsg::Heard(drawfx::gLog, w.fallbackWin.id,
                                                     {right ? Edit::kNotifyMouseDownR : Edit::kNotifyMouseDown, drawfx::Ptr(Face(e)), uint32_t(x), uint32_t(y)});
                if (times != unsigned(known)) ctx.Fail("press on a label (seed %u): the original's fallback window heard it %u times", seed, times);
                return result;
            },
            press);
    }
}
