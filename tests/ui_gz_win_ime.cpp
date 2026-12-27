// Differential tests for cGZWinIMEComposition (src/ui/cGZWinIMEComposition.*) and cGZWinIMECandidateList
// (src/ui/cGZWinIMECandidateList.*), standalone-shape classes built by cGZWinIMEProxy and their COM factories.
//
// Every test runs side 0 (original game binary through game vtables) against side 1 (our C++ through compiler-emitted
// vtables), comparing return values, out-parameters, drawfx call logs, normalized object state, and allocation sizes.
//
// Also reached and verified by this suite:
//   cGZWinIMEComposition (71 RVAs):
//     0x92f691 (Create), 0x96ca20 (ctor), 0x96cbcb (dtor), 0x96cd38 (deleting dtor), 0x96ccfe (+8 slot 170 thunk),
//     0x96dbb2 (QI), 0x96cdb6 (AddRef), 0x96dca9 (Release), 0x96d71f (Activate), 0x96ea9a (Teardown),
//     0x96d2c7 (GetFontObject), 0x96e1a6 (SetFontObject), 0x96d2a0 (GetCompositionColor), 0x96dfa7 (SetCompositionColor),
//     0x96d26d (GetCaretColor), 0x96de8f (SetCaretColor), 0x96d283 (GetCaretPeriod), 0x96dead (SetCaretPeriod),
//     0x96d2dd (GetOutlineColor), 0x96e1bc (SetOutlineColor), 0x96d339 (GetGutterX), 0x96e1d2 (SetGutterX),
//     0x96d34b (GetGutterY), 0x96e1e8 (SetGutterY), 0x96dd16 (Autofit), 0x96d30d (GetTextBuffer),
//     0x96d302 (GetText), 0x96d2f3 (GetInitialValue), 0x2309ea (GetTextLength, folded),
//     0x96df34 (SetIMEFlagBits), 0x96df58 (SetIMEFlags), 0x96ce71 (ClearIMEFlagBits), 0x96da33 (IsIMEFlagSet),
//     0x96d299 (GetIMEFlags), 0x96e4a6 (UpdatePosition), 0x96e1fe (UpdateColors), 0x96dfd9 (UpdateComposition),
//     0x96decd (UpdateCursor), 0x96dbd4 (+8 QI), 0x96cdbe (+8 AddRef), 0x96dcb1 (+8 Release),
//     0x96cee9 (DoMessage), 0x96d891 (+8 Activate), 0x96eb48 (+8 Teardown), 0x96d054 (Draw),
//     0x96dbdc (+256 QI), 0x96cdc6 (+256 AddRef), 0x96dcb9 (+256 Release), 0x96d899 (+256 Activate),
//     0x96eb50 (+256 Teardown), 0x96ce04 (+256 GetWindow), 0x95136d (+256 SetArea), 0x96d2d2 (+256 GetFontObject),
//     0x96e1b1 (+256 SetFontObject), 0x96dea2 (+256 SetCaretColor), 0x96d278 (+256 GetCaretColor),
//     0x9514d5 (+256 SetBackgroundColorValue), 0x9514ca (+256 SetBackgroundColor),
//     0x96e1c7 (+256 SetOutlineColor), 0x96d2e8 (+256 GetOutlineColor), 0x96d340 (+256 GetGutterX),
//     0x96e1dd (+256 SetGutterX), 0x96d352 (+256 GetGutterY), 0x96e1f3 (+256 SetGutterY),
//     0x96dd21 (+256 Autofit), 0x96d32e (+256 GetTextBuffer), 0x96d323 (+256 GetText),
//     0x96d318 (+256 GetInitialValue), 0x96d35d (+256 GetTextLength), 0x96deb8 (+256 SetCaretPeriod),
//     0x96d28e (+256 GetCaretPeriod).
//   cGZWinIMECandidateList (30 RVAs):
//     0x92f678 (Create), 0x96c9c9 (ctor), 0x96cb79 (dtor), 0x96cd16 (deleting dtor), 0x96ccf6 (+4 slot 170 thunk),
//     0x96db7d (QI), 0x96cd9b (AddRef), 0x96dc8e (Release), 0x96d368 (Activate), 0x96ea03 (Teardown),
//     0x96d2c0 (GetFontObject, folded), 0x96e188 (SetFontObject), 0x96d248 (GetColor), 0x96de47 (SetColor),
//     0x96de07 (SetIMEFlagBits), 0x96de22 (SetIMEFlags), 0x96ce54 (ClearIMEFlagBits), 0x96da23 (IsIMEFlagSet),
//     0x94f848 (GetIMEFlags, folded), 0x96e6ab (UpdateCandidates), 0x96db9f (+4 QI), 0x96cda3 (+4 AddRef),
//     0x96dc96 (+4 Release), 0x96ce97 (DoMessage), 0x96d717 (+4 Activate), 0x96ea92 (+4 Teardown),
//     0x96dba7 (+252 QI), 0x96cdab (+252 AddRef), 0x96dc9e (+252 Release), 0x96cdf9 (+252 GetWindow).
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinIMEServerW32.h"
#include "gz/cIGZFont.h"
#include "rz/RZTextConvert.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "rz_timer_standins.h"
#include "ts_services_fixture.h"
#include "gz/cGZWinGrid.h"
#include "ui/cGZWinIMECandidateList.h"
#include "ui/cGZWinIMEComposition.h"
#include "vt_pairs.h"
#include "win_messages.h"

#include <array>
#include <bit>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <malloc.h>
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

#pragma comment(linker, "/alternatename:_ts2_cGZWinIMEComposition_vt0=??_7cGZWinIMEComposition@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinIMEComposition_vt8=??_7cGZWinIMEComposition@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinIMEComposition_vt256=??_7cGZWinIMEComposition@@6BcIGZWinTextEdit@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinIMECandidateList_vt0=??_7cGZWinIMECandidateList@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinIMECandidateList_vt4=??_7cGZWinIMECandidateList@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinIMECandidateList_vt252=??_7cGZWinIMECandidateList@@6BcIGZWinGen@@@")

extern "C" {
extern const uint8_t ts2_cGZWinIMEComposition_vt0;
extern const uint8_t ts2_cGZWinIMEComposition_vt8;
extern const uint8_t ts2_cGZWinIMEComposition_vt256;
extern const uint8_t ts2_cGZWinIMECandidateList_vt0;
extern const uint8_t ts2_cGZWinIMECandidateList_vt4;
extern const uint8_t ts2_cGZWinIMECandidateList_vt252;
}

const vtpair::Entry kIMEVtPairs[] = {
    {"cGZWinIMEComposition", 0xe5a474u, []() -> const void * { return &ts2_cGZWinIMEComposition_vt0; }},
    {"cGZWinIMEComposition+8", 0xe5a500u, []() -> const void * { return &ts2_cGZWinIMEComposition_vt8; }},
    {"cGZWinIMEComposition+256", 0xe5a7ccu, []() -> const void * { return &ts2_cGZWinIMEComposition_vt256; }},
    {"cGZWinIMECandidateList", 0xe5a960u, []() -> const void * { return &ts2_cGZWinIMECandidateList_vt0; }},
    {"cGZWinIMECandidateList+4", 0xe5a9acu, []() -> const void * { return &ts2_cGZWinIMECandidateList_vt4; }},
    {"cGZWinIMECandidateList+252", 0xe5ac68u, []() -> const void * { return &ts2_cGZWinIMECandidateList_vt252; }},
};
REGISTER_VT_PAIRS(kIMEVtPairs);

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

// cRZString::Sprintf stand-in on both sides (image's 0x1ad6f7 reaches CRT state not initialised in harness).
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[128];
    va_list args;
    va_start(args, fmt);
    const int n = std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    const uint32_t len = n > 0 ? static_cast<uint32_t>(n < 127 ? n : 127) : 0u;
    reinterpret_cast<cIGZString *>(self)->FromChar(text, len);
    return self;
}

template <class R, class... A> R VCall(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

uint32_t TagPtr(const void *p) { return p ? drawfx::Norm(P(p)) : 0u; }

// ---------------------------------------------------------------------------------------------------------
// Interface tables for drawfx recording fakes

// Copy fx_slots::cIGZWin and declare argument kinds for slots used by IME windows.
constexpr std::array<Slot, 173> MakeWinSlots()
{
    std::array<Slot, 173> s{};
    for (size_t i = 0; i < 173; ++i) s[i] = fx_slots::cIGZWin.slots[i];
    s[3] = {1, Ret::Int, true, "DoMessage", "a"};
    s[66] = {2, Ret::Int, true, "MoveTo", "ii"};
    s[67] = {2, Ret::Int, true, "SetSize", "ii"};
    s[76] = {3, Ret::Int, true, "ConvertPointTo", "aaa"};
    s[83] = {2, Ret::Int, true, "SetFlag", "uu"};
    s[116] = {0, Ret::Int, true, "GetNativeBackgroundColor", ""};
    s[119] = {1, Ret::Int, true, "SetNativeBackgroundColor", "u"};
    return s;
}
constexpr std::array<Slot, 173> kWinSlots = MakeWinSlots();
constexpr Iface kWinIface{"cIGZWin", 173, kWinSlots.data()};

constexpr std::array<Slot, 10> MakeDrawCtxAsBufSlots()
{
    std::array<Slot, 10> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[3] = {0, Ret::Int, true, "GetBuffer", ""};
    s[4] = {0, Ret::Int, true, "GetContext", ""};
    return s;
}
constexpr std::array<Slot, 10> kDrawCtxAsBufSlots = MakeDrawCtxAsBufSlots();
constexpr Iface kDrawCtxAsBufIface{"cIGZDrawContextAsBuffer", 10, kDrawCtxAsBufSlots.data()};

constexpr std::array<Slot, 38> MakeBufferSlots()
{
    std::array<Slot, 38> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[30] = {3, Ret::Int, true, "ConvertRGBValueToNative", "bbb"};
    s[31] = {4, Ret::Int, true, "ConvertNativeValueToRGB", "uaaa"};
    return s;
}
constexpr std::array<Slot, 38> kBufferSlots = MakeBufferSlots();
constexpr Iface kBufferIface{"cIGZBuffer", 38, kBufferSlots.data()};

constexpr Slot kCtrlMgrSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"},       // 0
    {0, Ret::Int, true, "AddRef", ""},                 // 1
    {0, Ret::Int, true, "Release", ""},                // 2
    {0, Ret::Int, false, "", ""},                      // 3
    {0, Ret::Int, false, "", ""},                      // 4
    {1, Ret::Int, true, "GetFont", "u"},               // 5
    {2, Ret::Int, false, "", ""},                      // 6
    {1, Ret::Int, true, "GetImage", "u"},              // 7
    {2, Ret::Int, false, "", ""},                      // 8
    {5, Ret::Int, true, "CreateButtonKind2", "uaaaa"}, // 9
    {6, Ret::Int, false, "", ""},                      // 10
    {5, Ret::Int, false, "", ""},                      // 11
    {5, Ret::Int, false, "", ""},                      // 12
    {2, Ret::Int, true, "CreateText", "ua"},           // 13
    {3, Ret::Int, false, "", ""},                      // 14
    {3, Ret::Int, false, "", ""},                      // 15
    {5, Ret::Int, false, "", ""},                      // 16
    {5, Ret::Int, false, "", ""},                      // 17
    {6, Ret::Int, false, "", ""},                      // 18
    {2, Ret::Int, false, "", ""},                      // 19
    {5, Ret::Int, false, "", ""},                      // 20
    {5, Ret::Int, false, "", ""},                      // 21
    {5, Ret::Int, false, "", ""},                      // 22
    {5, Ret::Int, false, "", ""},                      // 23
    {1, Ret::Int, false, "", ""},                      // 24
    {1, Ret::Int, false, "", ""},                      // 25
    {3, Ret::Int, false, "", ""},                      // 26
    {1, Ret::Int, false, "", ""},                      // 27
    {0, Ret::Int, false, "", ""},                      // 28
    {1, Ret::Int, true, "GetSoundAlias", "u"},         // 29
    {2, Ret::Int, false, "", ""},                      // 30
    {4, Ret::Int, false, "", ""},                      // 31
    {1, Ret::Int, true, "GetColor", "u"},              // 32
    {4, Ret::Int, false, "", ""},                      // 33
    {2, Ret::Int, false, "", ""},                      // 34
    {1, Ret::Int, true, "GetString", "u"},             // 35
};
constexpr Iface kCtrlMgrIface{"cIGZWinCtrlMgr", 36, kCtrlMgrSlots};

constexpr std::array<Slot, 10> MakeMsgServerSlots()
{
    std::array<Slot, 10> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[5] = {2, Ret::Int, true, "AddNotification", "au"};
    s[6] = {2, Ret::Int, true, "RemoveNotification", "au"};
    return s;
}
constexpr std::array<Slot, 10> kMsgServerSlots = MakeMsgServerSlots();
constexpr Iface kMsgServerIface{"cIGZMessageServer", 10, kMsgServerSlots.data()};

constexpr std::array<Slot, 10> MakeFrameworkSlots()
{
    std::array<Slot, 10> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ia"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[5] = {3, Ret::Int, true, "GetSystemService", "uua"};
    return s;
}
constexpr std::array<Slot, 10> kFrameworkSlots = MakeFrameworkSlots();
constexpr Iface kFrameworkIface{"cIGZFrameWork", 10, kFrameworkSlots.data()};

constexpr std::array<Slot, 10> MakeTimerSlots()
{
    std::array<Slot, 10> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[3] = {1, Ret::Int, true, "SetPeriod", "u"};
    s[5] = {2, Ret::Int, true, "StartRepeating", "ua"};
    s[7] = {0, Ret::Int, true, "Stop", ""};
    s[8] = {0, Ret::Int, true, "IsActive", ""};
    s[9] = {2, Ret::Int, true, "SetCallback", "aa"};
    return s;
}
constexpr std::array<Slot, 10> kTimerSlots = MakeTimerSlots();
constexpr Iface kTimerIface{"cRZCallbackTimer", 10, kTimerSlots.data()};

constexpr std::array<Slot, 10> MakeKeyboardSlots()
{
    std::array<Slot, 10> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[2] = {1, Ret::Int, true, "IsKeyDown", "u"};
    s[3] = {1, Ret::Int, true, "IsKeyDownNow", "u"};
    return s;
}
constexpr std::array<Slot, 10> kKeyboardSlots = MakeKeyboardSlots();
constexpr Iface kKeyboardIface{"cIGZKeyboard", 10, kKeyboardSlots.data()};

constexpr std::array<Slot, 10> MakeCursorMgrSlots()
{
    std::array<Slot, 10> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[9] = {1, Ret::Int, true, "GetCursor", "u"};
    return s;
}
constexpr std::array<Slot, 10> kCursorMgrSlots = MakeCursorMgrSlots();
constexpr Iface kCursorMgrIface{"cIGZCursorManager", 10, kCursorMgrSlots.data()};

constexpr std::array<Slot, 10> MakeDummySlots()
{
    std::array<Slot, 10> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    return s;
}
constexpr std::array<Slot, 10> kDummySlots = MakeDummySlots();
constexpr Iface kDummyIface{"cIGZUnknown", 10, kDummySlots.data()};

constexpr std::array<Slot, 100> MakeFocusTextEditSlots()
{
    std::array<Slot, 100> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[8] = {0, Ret::Int, true, "GetFontObject", ""};
    s[14] = {2, Ret::Int, true, "GetColor", "ua"};
    s[66] = {4, Ret::Int, true, "LineColToPoint", "uuaa"};
    s[75] = {2, Ret::Int, true, "GetInsertPos", "aa"};
    return s;
}
constexpr std::array<Slot, 100> kFocusTextEditSlots = MakeFocusTextEditSlots();
constexpr Iface kFocusTextEditIface{"cIGZWinTextEdit", 100, kFocusTextEditSlots.data()};

constexpr std::array<Slot, 119> MakeWinGridSlots()
{
    std::array<Slot, 119> s{};
    for (Slot &slot : s) slot = kUnknown;
    s[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    s[5] = {0, Ret::Int, true, "GetWindow", ""};
    s[10] = {1, Ret::Int, true, "SetFlags", "u"};
    s[12] = {1, Ret::Int, true, "ClearFlags", "u"};
    s[15] = {1, Ret::Int, true, "SetFontObject", "a"};
    s[20] = {2, Ret::Int, true, "SetColor", "uu"};
    s[28] = {4, Ret::Int, true, "SetMargins", "iiii"};
    s[30] = {4, Ret::Int, true, "SetCellPadding", "iiii"};
    s[36] = {3, Ret::Int, true, "SetSelectionRules", "uib"};
    s[49] = {2, Ret::Int, true, "SelectCell", "ii"};
    s[56] = {1, Ret::Int, true, "GetCellBounds", "a"};
    s[71] = {3, Ret::Int, true, "SetColumn", "iii"};
    s[72] = {1, Ret::Int, true, "SetDefaultRowHeight", "i"};
    s[107] = {3, Ret::Int, true, "DeleteRows", "iiu"};
    s[111] = {2, Ret::Int, true, "EnsureCellVisible", "ii"};
    s[118] = {6, Ret::Int, true, "SetCellText", "iiaubb"};
    return s;
}
constexpr std::array<Slot, 119> kWinGridSlots = MakeWinGridSlots();
constexpr Iface kWinGridIface{"cIGZWinGrid", 119, kWinGridSlots.data()};

// ---------------------------------------------------------------------------------------------------------
// Shared IME test world

struct IMEWorld {
    Fake winMgr;
    Fake parentWin;
    Fake focusWinPlain;
    Fake focusWinEdit;
    Fake focusEditFace;
    Fake fallbackWin;
    Fake drawCtx;
    Fake drawCtxAsBuf;
    Fake targetBuf;
    Fake graphicSys;
    Fake font;
    Fake fontAlt;
    Fake ctrlMgr;
    Fake msgServer;
    Fake framework;
    Fake keyboard;
    Fake cursorMgr;
    Fake cursor;
    Fake caretTimer;
    Fake scrollTimer;
    Fake grid;
    Fake gridWin;

    void *selfObj = nullptr;
    size_t selfWinOffset = 0;

    // Configurable world knobs
    bool hasCapture = false;
    bool hasCtrlMgr = true;
    bool hasMsgServer = true;
    int focusKind = 2; // 0 = null, 1 = plain win, 2 = text edit win
    bool focusEditHasFont = true;
    bool focusDoMsgRet = true;
    // What the grid's window does when the candidate list inserts it (the list takes it in when all three are true).
    bool gridKnown = true, gridTakesParent = true, gridActivates = true;
    int32_t focusWidth = 80;
    int32_t focusHeight = 24;
    int32_t focusInsertLine = 1;
    int32_t focusInsertCol = 3;
    int32_t focusPtX = 40;
    int32_t focusPtY = 12;
    int32_t convertDx = 15;
    int32_t convertDy = 25;
    uint32_t focusBgColor = 0xff112233u;
    uint32_t focusColors[6] = {0xff102030u, 0xff203040u, 0xff304050u, 0xff405060u, 0xff506070u, 0xff607080u};
    int32_t parentWidth = 300;
    int32_t parentHeight = 200;
    int32_t parentArea[4] = {0, 0, 300, 200};
    int32_t gridWinArea[4] = {0, 0, 100, 100};
    bool caretTimerEmbedded = false;
    int32_t fontLineHeight = 14;
    int32_t fontAscent = 11;
    int32_t fontCharWidth = 8;
    cGZRect gridCellBounds = {0, 0, 0, 0};

    void Reset(void *obj, size_t objSize, size_t winOffset)
    {
        selfObj = obj;
        selfWinOffset = winOffset;
        caretTimerEmbedded = false;
        parentArea[0] = 0;
        parentArea[1] = 0;
        parentArea[2] = parentWidth;
        parentArea[3] = parentHeight;

        winMgr.Reset<fx_slots::cIGZWinMgr>(100);
        parentWin.Reset<kWinIface>(101);
        focusWinPlain.Reset<kWinIface>(102);
        focusWinEdit.Reset<kWinIface>(103);
        focusEditFace.Reset<kFocusTextEditIface>(104);
        fallbackWin.Reset<kWinIface>(105);
        drawCtx.Reset<fx_slots::cIGZDrawContext>(106);
        drawCtxAsBuf.Reset<kDrawCtxAsBufIface>(121);
        targetBuf.Reset<kBufferIface>(107);
        graphicSys.Reset<fx_slots::cIGZGraphicSystem>(108);
        font.Reset<fx_slots::cIGZFont>(109);
        fontAlt.Reset<fx_slots::cIGZFont>(110);
        ctrlMgr.Reset<kCtrlMgrIface>(111);
        msgServer.Reset<kMsgServerIface>(112);
        framework.Reset<kFrameworkIface>(113);
        keyboard.Reset<kKeyboardIface>(114);
        cursorMgr.Reset<kCursorMgrIface>(115);
        cursor.Reset<kDummyIface>(116);
        caretTimer.Reset<kTimerIface>(117);
        scrollTimer.Reset<kTimerIface>(118);
        grid.Reset<kWinGridIface>(119);
        gridWin.Reset<kWinIface>(120);

        if (obj) drawfx::AddRange(obj, objSize, 0x10010000u);

        for (Fake *f : {&winMgr, &parentWin, &focusWinPlain, &focusWinEdit, &focusEditFace, &fallbackWin, &drawCtx,
                        &drawCtxAsBuf, &targetBuf, &graphicSys, &font, &fontAlt, &ctrlMgr, &msgServer, &framework,
                        &keyboard, &cursorMgr, &cursor, &caretTimer, &scrollTimer, &grid, &gridWin}) {
            f->owner = this;
        }

        // Buffers / GraphicSystem color conversion
        auto rgbToNative = [](Fake &, const uint32_t *a) {
            return 0xff000000u | ((a[0] & 0xffu) << 16) | ((a[1] & 0xffu) << 8) | (a[2] & 0xffu);
        };
        auto nativeToRgb = [](Fake &, const uint32_t *a) {
            *reinterpret_cast<uint8_t *>(a[1]) = static_cast<uint8_t>((a[0] >> 16) & 0xffu);
            *reinterpret_cast<uint8_t *>(a[2]) = static_cast<uint8_t>((a[0] >> 8) & 0xffu);
            *reinterpret_cast<uint8_t *>(a[3]) = static_cast<uint8_t>(a[0] & 0xffu);
            return 1u;
        };
        targetBuf.On(0, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            if (a[0] == 0xab300b2bu) { // cIGZDrawContextAsBuffer::kIid
                ++w->drawCtxAsBuf.refs;
                *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = P(&w->drawCtxAsBuf);
                return 1u;
            }
            return 0u;
        });
        drawCtxAsBuf.Returns(3, P(&targetBuf));
        drawCtxAsBuf.Returns(4, P(&drawCtx));
        targetBuf.On(30, rgbToNative);
        targetBuf.On(31, nativeToRgb);
        graphicSys.On(34, rgbToNative);
        graphicSys.On(36, nativeToRgb);

        // Timers
        caretTimer.value[0] = 0;
        scrollTimer.value[0] = 0;
        auto wireTimer = [](Fake &t) {
            t.On(5, [](Fake &self, const uint32_t *) {
                self.value[0] = 1;
                return 1u;
            });
            t.On(7, [](Fake &self, const uint32_t *) {
                self.value[0] = 0;
                return 1u;
            });
            t.On(8, [](Fake &self, const uint32_t *) { return self.value[0]; });
        };
        wireTimer(caretTimer);
        wireTimer(scrollTimer);

        // WinMgr
        winMgr.Returns(10, 1);
        winMgr.Returns(11, 1);
        winMgr.On(29, [](Fake &self, const uint32_t *) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            if (!w->hasCapture || !w->selfObj) return 0u;
            return P(static_cast<uint8_t *>(w->selfObj) + w->selfWinOffset);
        });
        winMgr.On(30, [](Fake &self, const uint32_t *) {
            static_cast<IMEWorld *>(self.owner)->hasCapture = true;
            return 1u;
        });
        winMgr.On(31, [](Fake &self, const uint32_t *) {
            static_cast<IMEWorld *>(self.owner)->hasCapture = false;
            return 1u;
        });
        winMgr.Returns(33, P(&cursorMgr));
        winMgr.On(37, [](Fake &self, const uint32_t *) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            if (w->focusKind == 1) return P(&w->focusWinPlain);
            if (w->focusKind == 2) return P(&w->focusWinEdit);
            return 0u;
        });
        winMgr.Returns(38, 1);
        winMgr.Returns(39, P(&keyboard));
        cursorMgr.Returns(9, P(&cursor));
        keyboard.Returns(2, 0u);
        keyboard.Returns(3, 0u);

        // Parent window
        parentWin.On(56, [](Fake &self, const uint32_t *) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            w->parentArea[2] = w->parentWidth;
            w->parentArea[3] = w->parentHeight;
            return P(w->parentArea);
        });
        parentWin.On(59, [](Fake &self, const uint32_t *) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            w->parentArea[2] = w->parentWidth;
            w->parentArea[3] = w->parentHeight;
            return P(w->parentArea);
        });
        parentWin.On(112, [](Fake &self, const uint32_t *) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            w->parentArea[2] = w->parentWidth;
            w->parentArea[3] = w->parentHeight;
            return P(w->parentArea);
        });
        parentWin.On(49, [](Fake &self, const uint32_t *) {
            return static_cast<uint32_t>(static_cast<IMEWorld *>(self.owner)->parentWidth);
        });
        parentWin.On(50, [](Fake &self, const uint32_t *) {
            return static_cast<uint32_t>(static_cast<IMEWorld *>(self.owner)->parentHeight);
        });
        parentWin.Returns(114, P(&targetBuf));

        // Focus windows
        auto wireFocusWin = [](Fake &fw, bool isEdit) {
            fw.On(0, isEdit ? +[](Fake &self, const uint32_t *a) -> uint32_t {
                auto *w = static_cast<IMEWorld *>(self.owner);
                if (a[0] == cIGZWinTextEdit::kIID) {
                    ++w->focusEditFace.refs;
                    *reinterpret_cast<uint32_t *>(a[1]) = P(&w->focusEditFace);
                    return 1u;
                }
                return 0u;
            } : +[](Fake &, const uint32_t *) -> uint32_t { return 0u; });
            fw.On(3, [](Fake &self, const uint32_t *a) {
                auto *w = static_cast<IMEWorld *>(self.owner);
                const auto *msg = reinterpret_cast<const cGZMessage *>(uintptr_t(a[0]));
                winmsg::NoteMessage<>(self, *reinterpret_cast<const WindowMessage *>(msg));
                return w->focusDoMsgRet ? 1u : 0u;
            });
            fw.On(49, [](Fake &self, const uint32_t *) {
                return static_cast<uint32_t>(static_cast<IMEWorld *>(self.owner)->focusWidth);
            });
            fw.On(50, [](Fake &self, const uint32_t *) {
                return static_cast<uint32_t>(static_cast<IMEWorld *>(self.owner)->focusHeight);
            });
            fw.On(76, [](Fake &self, const uint32_t *a) {
                auto *w = static_cast<IMEWorld *>(self.owner);
                auto *px = reinterpret_cast<int32_t *>(uintptr_t(a[1]));
                auto *py = reinterpret_cast<int32_t *>(uintptr_t(a[2]));
                drawfx::Note("conv_in_x", static_cast<uint32_t>(*px));
                drawfx::Note("conv_in_y", static_cast<uint32_t>(*py));
                *px += w->convertDx;
                *py += w->convertDy;
                return 1u;
            });
            fw.On(116, [](Fake &self, const uint32_t *) {
                return static_cast<IMEWorld *>(self.owner)->focusBgColor;
            });
        };
        wireFocusWin(focusWinPlain, false);
        wireFocusWin(focusWinEdit, true);

        // Focus text edit face
        focusEditFace.On(8, [](Fake &self, const uint32_t *) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            return w->focusEditHasFont ? P(&w->fontAlt) : 0u;
        });
        focusEditFace.On(14, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            if (a[0] < 6u) {
                *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = w->focusColors[a[0]];
                return 1u;
            }
            return 0u;
        });
        focusEditFace.On(66, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            *reinterpret_cast<int32_t *>(uintptr_t(a[2])) = w->focusPtX + static_cast<int32_t>(a[1]);
            *reinterpret_cast<int32_t *>(uintptr_t(a[3])) = w->focusPtY + static_cast<int32_t>(a[0]);
            return 1u;
        });
        focusEditFace.On(75, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            *reinterpret_cast<int32_t *>(uintptr_t(a[0])) = w->focusInsertLine;
            *reinterpret_cast<int32_t *>(uintptr_t(a[1])) = w->focusInsertCol;
            return 1u;
        });

        // Fonts (font uses world params; fontAlt uses distinct metrics)
        auto wireFont = [](Fake &f, int32_t lhOffset, int32_t cwOffset) {
            f.value[0] = static_cast<uint32_t>(lhOffset);
            f.value[1] = static_cast<uint32_t>(cwOffset);
            f.On(35, [](Fake &self, const uint32_t *) {
                auto *w = static_cast<IMEWorld *>(self.owner);
                return static_cast<uint32_t>(w->fontLineHeight + static_cast<int32_t>(self.value[0]));
            });
            f.On(37, [](Fake &self, const uint32_t *) {
                auto *w = static_cast<IMEWorld *>(self.owner);
                return static_cast<uint32_t>(w->fontLineHeight + static_cast<int32_t>(self.value[0]));
            });
            f.On(38, [](Fake &self, const uint32_t *) {
                auto *w = static_cast<IMEWorld *>(self.owner);
                return static_cast<uint32_t>(w->fontAscent + static_cast<int32_t>(self.value[0]));
            });
            f.On(40, [](Fake &self, const uint32_t *a) {
                auto *w = static_cast<IMEWorld *>(self.owner);
                const char *s = reinterpret_cast<const char *>(uintptr_t(a[0]));
                const uint32_t n = a[1];
                uint32_t adv = static_cast<uint32_t>(w->fontCharWidth + static_cast<int32_t>(self.value[1]));
                if (n > 0 && s) adv += static_cast<uint8_t>(s[0]) & 7u;
                return adv;
            });
            f.On(41, [](Fake &self, const uint32_t *a) {
                auto *w = static_cast<IMEWorld *>(self.owner);
                const char *text = reinterpret_cast<const char *>(uintptr_t(a[0]));
                const uint32_t len = a[1];
                const uint32_t maxW = a[2];
                const uint32_t cw = static_cast<uint32_t>(w->fontCharWidth + static_cast<int32_t>(self.value[1]));
                uint32_t maxChars = cw > 0 ? maxW / cw : 1u;
                if (maxChars == 0) maxChars = 1;
                uint32_t take = len < maxChars ? len : maxChars;
                for (uint32_t i = 0; i < take; ++i) {
                    if (text[i] == '\n') return i + 1;
                }
                return take;
            });
            f.On(49, [](Fake &self, const uint32_t *a) {
                auto *w = static_cast<IMEWorld *>(self.owner);
                const char *s = reinterpret_cast<const char *>(uintptr_t(a[0]));
                const uint32_t n = a[1];
                const uint32_t cw = static_cast<uint32_t>(w->fontCharWidth + static_cast<int32_t>(self.value[1]));
                uint32_t total = 0;
                uint32_t hash = 2166136261u;
                for (uint32_t i = 0; i < n; ++i) {
                    const uint8_t ch = static_cast<uint8_t>(s[i]);
                    total += cw + (ch & 3u);
                    hash = (hash ^ ch) * 16777619u;
                }
                drawfx::Note("font_width_hash", hash);
                return total;
            });
            f.Returns(52, 1);
        };
        wireFont(font, 0, 0);
        wireFont(fontAlt, 4, 2);

        // CtrlMgr
        ctrlMgr.On(5, [](Fake &self, const uint32_t *) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            return P(&w->font);
        });

        // MessageServer
        msgServer.Returns(5, 1);
        msgServer.Returns(6, 1);

        // Framework
        framework.On(5, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            if (a[0] == 0x22ba0120u || a[1] == 0x22ba0121u) {
                *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&w->winMgr);
                return 1u;
            }
            if (a[0] == 0xc416025cu) {
                *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&w->graphicSys);
                return 1u;
            }
            if (a[0] == 0x64063387u && w->hasMsgServer) {
                ++w->msgServer.refs;
                *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&w->msgServer);
                return 1u;
            }
            if (a[0] == 0xc2c2eb0fu && w->hasCtrlMgr) {
                ++w->ctrlMgr.refs;
                *reinterpret_cast<uint32_t *>(uintptr_t(a[2])) = P(&w->ctrlMgr);
                return 1u;
            }
            return 0u;
        });

        // WinGrid fake
        grid.Returns(5, P(&gridWin));
        gridWin.Returns(56, P(gridWinArea));
        gridWin.Returns(59, P(gridWinArea));
        gridWin.Returns(112, P(gridWinArea));
        winmsg::Adoptable(gridWin);
        winmsg::DestroysWindows(winMgr);
        winmsg::Listen<>(fallbackWin);
        grid.Returns(20, 1);
        grid.Returns(28, 1);
        grid.Returns(30, 1);
        grid.Returns(36, 1);
        grid.Returns(49, 1);
        grid.On(56, [](Fake &self, const uint32_t *a) {
            auto *w = static_cast<IMEWorld *>(self.owner);
            *reinterpret_cast<cGZRect *>(uintptr_t(a[0])) = w->gridCellBounds;
            return 1u;
        });
        grid.Returns(71, 1);
        grid.Returns(107, 1);
        grid.Returns(111, 1);
        grid.On(118, [](Fake &, const uint32_t *a) {
            const char *s = reinterpret_cast<const char *>(uintptr_t(a[2]));
            const uint32_t len = a[3];
            uint32_t hash = 2166136261u;
            for (uint32_t i = 0; i < len; ++i) hash = (hash ^ static_cast<uint8_t>(s[i])) * 16777619u;
            drawfx::Note("grid_cell_col", a[0]);
            drawfx::Note("grid_cell_row", a[1]);
            drawfx::Note("grid_cell_hash", hash);
            return 1u;
        });
    }
};

IMEWorld *gActiveWorld = nullptr;
std::vector<void *> gAllocatedGrids;

void *__fastcall TimerCtor(void *self, void *)
{
    std::memset(self, 0, sizeof(cRZCallbackTimer));
    if (gActiveWorld && gActiveWorld->selfWinOffset == 8) {
        if (!gActiveWorld->caretTimerEmbedded) {
            gActiveWorld->caretTimerEmbedded = true;
            gActiveWorld->caretTimer.Embed(self);
        } else {
            gActiveWorld->scrollTimer.Embed(self);
        }
    }
    return self;
}
void __fastcall TimerDtor(void *, void *) {}

void *__fastcall GridCtorStandIn(void *memory, void *, uint32_t flags)
{
    drawfx::Note("grid_ctor_nonnull", memory ? 1u : 0u);
    if (memory) {
        drawfx::Note("grid_alloc_size", static_cast<uint32_t>(_msize(memory)));
        gAllocatedGrids.push_back(memory);
    }
    drawfx::Note("grid_ctor_flags", flags);
    return gActiveWorld ? static_cast<void *>(&gActiveWorld->grid) : nullptr;
}

cIGZWinGrid *__cdecl GridCreateStandIn()
{
    void *const memory = ::operator new(sizeof(cGZWinGrid));
    return static_cast<cIGZWinGrid *>(GridCtorStandIn(memory, nullptr, cGZWinGrid::kDefaultFlags));
}

void FreeAllocatedGrids()
{
    for (void *p : gAllocatedGrids) ::operator delete(p);
    gAllocatedGrids.clear();
}

struct ScopedIMEHooks {
    shape::CodePatch patchNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch patchDel{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch patchAtExit{0x824cbe, shape::CodeOf(&NoAtExit)};
    shape::CodePatch patchQpc{0x1c95c4, &cRZStopwatch::ReadPerformanceCounter};
    shape::CodePatch patchConvert{0x1afd58, reinterpret_cast<const void *>(&RZText::Convert)};
    shape::StandIn sprintfStand{0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf};
    shape::StandIn timerCtor{0x9ccf32, reinterpret_cast<void *>(&cRZCallbackTimer_Constructor), &TimerCtor};
    shape::StandIn timerDtor{0x9ccfa9, reinterpret_cast<void *>(&cRZCallbackTimer_Destructor), &TimerDtor};
    shape::CodePatch patchGridCtor{0x940ae3, shape::CodeOf(&GridCtorStandIn)};
    shape::CodePatch patchOurGridCreate{shape::CodeOf(&cGZWinGrid::Create), shape::CodeOf(&GridCreateStandIn)};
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

// ---------------------------------------------------------------------------------------------------------
// State snapshots

struct CompState {
    uint32_t imeFlags;
    uint32_t compColors[8];
    uint32_t focusWinTag;
    uint32_t focusEditTag;
    uint32_t language;
    std::vector<uint8_t> attributes;
    uint32_t underlineColors[4];
    // Selected base cGZWinTextEdit / cGZWin fields
    std::string text;
    uint32_t editStyle;
    int32_t gutterX;
    int32_t gutterY;
    uint32_t colors[6];
    uint32_t caretColor;
    uint32_t hlColor;
    uint32_t outlineColor;
    uint32_t caretPeriod;
    bool caretVisible;
    uint32_t caretIndex;
    uint32_t fontTag;
    int32_t area[4];
    int32_t localArea[4];
    uint32_t winFlags;
    uint32_t winId;
    uint32_t bgColor;
    uint32_t refCount;

    bool operator==(const CompState &o) const = default;
};

CompState SnapshotComp(const void *obj)
{
    const auto *c = static_cast<const cGZWinIMEComposition *>(obj);
    const auto *e = static_cast<const cGZWinTextEdit *>(c);
    CompState s{};
    s.imeFlags = c->mIMEFlags;
    for (int i = 0; i < 8; ++i) s.compColors[i] = c->mCompositionColors[i];
    s.focusWinTag = TagPtr(c->mFocusWindow.Get());
    s.focusEditTag = TagPtr(c->mFocusTextEdit.Get());
    s.language = c->mLanguage;
    s.attributes = c->mAttributes;
    for (int i = 0; i < 4; ++i) s.underlineColors[i] = c->mUnderlineColors[i];
    s.text = e->mText.mString;
    s.editStyle = e->mEditStyle;
    s.gutterX = e->mGutterX;
    s.gutterY = e->mGutterY;
    for (int i = 0; i < 6; ++i) s.colors[i] = e->mColors[i];
    s.caretColor = e->mCaretColor;
    s.hlColor = e->mHighlightColor;
    s.outlineColor = e->mOutlineColor;
    s.caretPeriod = e->mCaretBlinkPeriod;
    s.caretVisible = e->mCaretVisible;
    s.caretIndex = e->mCaretIndex;
    s.fontTag = TagPtr(e->mFont.Get());
    for (int i = 0; i < 4; ++i) {
        s.area[i] = e->mArea[i];
        s.localArea[i] = e->mLocalArea[i];
    }
    s.winFlags = e->mFlags;
    s.winId = e->mID;
    s.bgColor = e->mBackgroundColor;
    s.refCount = e->mRefCount;
    return s;
}

struct CandState {
    uint32_t imeFlags;
    uint32_t colors[6];
    uint32_t focusWinTag;
    uint32_t gridTag;
    uint32_t fontTag;
    // Selected base cGZWinGen / cGZWin fields
    uint32_t genFlags;
    uint8_t gutterX;
    uint8_t gutterY;
    int32_t area[4];
    int32_t localArea[4];
    uint32_t winFlags;
    uint32_t winId;
    uint32_t bgColor;
    uint32_t refCount;

    bool operator==(const CandState &o) const = default;
};

CandState SnapshotCand(const void *obj)
{
    const auto *c = static_cast<const cGZWinIMECandidateList *>(obj);
    const auto *g = static_cast<const cGZWinGen *>(c);
    CandState s{};
    s.imeFlags = c->mIMEFlags;
    for (int i = 0; i < 6; ++i) s.colors[i] = c->mColors[i];
    s.focusWinTag = TagPtr(c->mFocusWindow.Get());
    s.gridTag = TagPtr(c->mGrid.Get());
    s.fontTag = TagPtr(c->mFont.Get());
    s.genFlags = g->mGenFlags;
    s.gutterX = g->mGutterX;
    s.gutterY = g->mGutterY;
    for (int i = 0; i < 4; ++i) {
        s.area[i] = g->mArea[i];
        s.localArea[i] = g->mLocalArea[i];
    }
    s.winFlags = g->mFlags;
    s.winId = g->mID;
    s.bgColor = g->mBackgroundColor;
    s.refCount = g->mRefCount;
    return s;
}

void WireBaseWindow(cGZWin *win, IMEWorld &w)
{
    win->mRefCount = 1;
    win->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(&w.winMgr);
    win->mParent = reinterpret_cast<ifaces::cIGZWin *>(&w.parentWin);
    win->mKeyboard = reinterpret_cast<cIGZKeyboard *>(&w.keyboard);
    win->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&w.drawCtx);
    win->mTargetBuffer = reinterpret_cast<cIGZBuffer *>(&w.targetBuf);
    win->SetFocusFallback(reinterpret_cast<ifaces::cIGZWin *>(&w.fallbackWin));
    win->mArea[0] = 0;
    win->mArea[1] = 0;
    win->mArea[2] = 120;
    win->mArea[3] = 40;
    win->mLocalArea[0] = 0;
    win->mLocalArea[1] = 0;
    win->mLocalArea[2] = 120;
    win->mLocalArea[3] = 40;
    winmsg::Know(w.winMgr, {win, &w.parentWin, &w.focusWinPlain, &w.focusWinEdit, &w.fallbackWin, &w.gridWin});
}

// The candidate list's one child, once it is activated: its grid's window.
bool HasGridWindow(const cGZWinIMECandidateList *cand, const IMEWorld &w)
{
    const auto &children = static_cast<const cGZWin *>(cand)->mChildren->windows;
    return children.size() == 1 && P(children.front()) == P(&w.gridWin) &&
           w.gridWin.value[0] == P(static_cast<const cGZWin *>(cand));
}

// Helper to run a pair of cGZWinIMEComposition instances (side 0 = original, side 1 = ours).
template <class SetupFn, class ActionFn>
void RunCompPair(difftest::Context &ctx, const char *label, uint32_t seed, bool useFactory, SetupFn &&setup,
                 ActionFn &&action)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using CreateFn = void *(__cdecl *)();
    auto origCtor = ctx.Original<CtorFn>(0x96ca20);
    auto origDtor = ctx.Original<DtorFn>(0x96cbcb);
    auto origCreate = ctx.Original<CreateFn>(0x92f691);
    const uint32_t origCaretCb = P(ctx.image.At(0x94d3a8));
    const uint32_t origScrollCb = P(ctx.image.At(0x951179));

    alignas(8) uint8_t mem0[cGZWinIMEComposition::kSize];
    alignas(8) uint8_t mem1[cGZWinIMEComposition::kSize];
    std::memset(mem0, 0xc5, sizeof(mem0));
    std::memset(mem1, 0xc5, sizeof(mem1));

    IMEWorld w;
    svcfx::Globals globals;
    ScopedImageBytes<24> swScalesSave(cRZStopwatch::kScalesRva);
    ScopedStopwatchOverride swOverride(&FakePerfCounter);
    for (uint32_t i = 0; i < 5; ++i) globals.SetWord(cRZStopwatch::kScalesRva + i * 4, std::bit_cast<uint32_t>(1.0f));
    globals.SetWord(cRZStopwatch::kOverheadRva, 0);
    globals.SetWord(cRZStopwatch::kOverheadRva + 4, 0);
    globals.SetWord(0x10f4e18, 0);
    cGZWinTextEdit::sRecalcDepth = 0;

    CompState st0{}, st1{};
    std::vector<uint32_t> vals0, vals1;

    auto runSide = [&](int side) {
        void *obj = nullptr;
        auto res = drawfx::Side(
            [&] {
                gFakeTicks = 10000;
                globals.SetWord(0x10f4e18, 0);
                cGZWinTextEdit::sRecalcDepth = 0;
                obj = useFactory ? nullptr : static_cast<void *>(side == 0 ? mem0 : mem1);
                w.Reset(obj, cGZWinIMEComposition::kSize, 8);
                gActiveWorld = &w;
                globals.Set(0x10c9378, static_cast<const void *>(&w.framework));
                globals.Set(0x10f51a4, static_cast<const void *>(&w.graphicSys));
                globals.Set(0x10f51ac, static_cast<const void *>(&w.winMgr));
                globals.Set(0x10f51b0, static_cast<const void *>(&w.ctrlMgr));

                if (useFactory) {
                    obj = side == 0 ? origCreate() : static_cast<void *>(cGZWinIMEComposition::Create());
                    w.selfObj = obj;
                    drawfx::AddRange(obj, cGZWinIMEComposition::kSize, 0x10010000u);
                } else {
                    if (side == 0) origCtor(obj);
                    else ::new (obj) cGZWinIMEComposition();
                }

                // Verify all 3 vtable words match the side's expected class tables.
                const vtpair::Side vtSide = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
                const auto vt0 = vtpair::WordAt(obj, 0);
                const auto vt8 = vtpair::WordAt(obj, 8);
                const auto vt256 = vtpair::WordAt(obj, 0x100);
                if (!vtpair::IsTableOf(vt0, vtSide, 0xe5a474u) || !vtpair::IsTableOf(vt8, vtSide, 0xe5a500u) ||
                    !vtpair::IsTableOf(vt256, vtSide, 0xe5a7ccu)) {
                    ctx.Fail("%s (seed %u side %d): vtable mismatch (0x%x / 0x%x / 0x%x)", label, seed, side, vt0, vt8,
                             vt256);
                }
                if (useFactory) {
                    drawfx::Note("factory_alloc_size", static_cast<uint32_t>(_msize(obj)));
                }

                auto *comp = static_cast<cGZWinIMEComposition *>(obj);
                WireBaseWindow(static_cast<cGZWin *>(comp), w);
                setup(comp, w, side);
            },
            [&] {
                auto *comp = static_cast<cGZWinIMEComposition *>(obj);
                auto &vals = side == 0 ? vals0 : vals1;
                action(comp, w, vals, side);
                if (side == 0) st0 = SnapshotComp(obj);
                else st1 = SnapshotComp(obj);

                if (useFactory) {
                    // Destroy through +8 face slot 170 (deleting destructor thunk 0x96ccfe -> 0x96cd38).
                    VCall<void>(static_cast<uint8_t *>(obj) + 8, 170, 1u);
                } else {
                    if (side == 0) origDtor(obj);
                    else comp->~cGZWinIMEComposition();
                }
            });
        NormaliseTimerCallbacks(res.first, origCaretCb, origScrollCb);
        gActiveWorld = nullptr;
        return res;
    };

    auto log0 = runSide(0);
    auto log1 = runSide(1);

    ++ctx.cases;
    if (vals0 != vals1) {
        size_t idx = 0;
        while (idx < vals0.size() && idx < vals1.size() && vals0[idx] == vals1[idx]) ++idx;
        ctx.Fail("%s (seed %u): values differ at %zu (orig %zu / 0x%x, ours %zu / 0x%x)", label, seed, idx,
                 vals0.size(), idx < vals0.size() ? vals0[idx] : 0u, vals1.size(),
                 idx < vals1.size() ? vals1[idx] : 0u);
    }
    drawfx::Same(ctx, log0.first, log1.first, label, seed, log0.second);
    if (!(st0 == st1)) {
        ctx.Fail("%s (seed %u): CompState differs (imeFlags 0x%x/0x%x, lang %u/%u, text '%s'/'%s', attrs %zu/%zu, "
                 "style 0x%x/0x%x, area [%d,%d,%d,%d]/[%d,%d,%d,%d], flags 0x%x/0x%x, id 0x%x/0x%x, bg 0x%x/0x%x)",
                 label, seed, st0.imeFlags, st1.imeFlags, st0.language, st1.language, st0.text.c_str(),
                 st1.text.c_str(), st0.attributes.size(), st1.attributes.size(), st0.editStyle, st1.editStyle,
                 st0.area[0], st0.area[1], st0.area[2], st0.area[3], st1.area[0], st1.area[1], st1.area[2],
                 st1.area[3], st0.winFlags, st1.winFlags, st0.winId, st1.winId, st0.bgColor, st1.bgColor);
    }
}

// Helper to run a pair of cGZWinIMECandidateList instances (side 0 = original, side 1 = ours).
template <class SetupFn, class ActionFn>
void RunCandPair(difftest::Context &ctx, const char *label, uint32_t seed, bool useFactory, SetupFn &&setup,
                 ActionFn &&action)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using CreateFn = void *(__cdecl *)();
    auto origCtor = ctx.Original<CtorFn>(0x96c9c9);
    auto origDtor = ctx.Original<DtorFn>(0x96cb79);
    auto origCreate = ctx.Original<CreateFn>(0x92f678);

    alignas(8) uint8_t mem0[cGZWinIMECandidateList::kSize];
    alignas(8) uint8_t mem1[cGZWinIMECandidateList::kSize];
    std::memset(mem0, 0xc5, sizeof(mem0));
    std::memset(mem1, 0xc5, sizeof(mem1));

    IMEWorld w;
    svcfx::Globals globals;
    CandState st0{}, st1{};
    std::vector<uint32_t> vals0, vals1;

    auto runSide = [&](int side) {
        void *obj = nullptr;
        auto res = drawfx::Side(
            [&] {
                obj = useFactory ? nullptr : static_cast<void *>(side == 0 ? mem0 : mem1);
                w.Reset(obj, cGZWinIMECandidateList::kSize, 4);
                gActiveWorld = &w;
                globals.Set(0x10c9378, static_cast<const void *>(&w.framework));
                globals.Set(0x10f51a4, static_cast<const void *>(&w.graphicSys));
                globals.Set(0x10f51ac, static_cast<const void *>(&w.winMgr));
                globals.Set(0x10f51b0, static_cast<const void *>(&w.ctrlMgr));

                if (useFactory) {
                    obj = side == 0 ? origCreate() : static_cast<void *>(cGZWinIMECandidateList::Create());
                    w.selfObj = obj;
                    drawfx::AddRange(obj, cGZWinIMECandidateList::kSize, 0x10010000u);
                } else {
                    if (side == 0) origCtor(obj);
                    else ::new (obj) cGZWinIMECandidateList();
                }

                const vtpair::Side vtSide = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
                const auto vt0 = vtpair::WordAt(obj, 0);
                const auto vt4 = vtpair::WordAt(obj, 4);
                const auto vt252 = vtpair::WordAt(obj, 0xfc);
                if (!vtpair::IsTableOf(vt0, vtSide, 0xe5a960u) || !vtpair::IsTableOf(vt4, vtSide, 0xe5a9acu) ||
                    !vtpair::IsTableOf(vt252, vtSide, 0xe5ac68u)) {
                    ctx.Fail("%s (seed %u side %d): vtable mismatch (0x%x / 0x%x / 0x%x)", label, seed, side, vt0, vt4,
                             vt252);
                }
                if (useFactory) {
                    drawfx::Note("factory_alloc_size", static_cast<uint32_t>(_msize(obj)));
                }

                auto *cand = static_cast<cGZWinIMECandidateList *>(obj);
                WireBaseWindow(static_cast<cGZWin *>(cand), w);
                setup(cand, w, side);
            },
            [&] {
                auto *cand = static_cast<cGZWinIMECandidateList *>(obj);
                auto &vals = side == 0 ? vals0 : vals1;
                action(cand, w, vals, side);
                if (side == 0) st0 = SnapshotCand(obj);
                else st1 = SnapshotCand(obj);

                if (useFactory) {
                    // Destroy through +4 face slot 170 (deleting destructor thunk 0x96ccf6 -> 0x96cd16).
                    VCall<void>(static_cast<uint8_t *>(obj) + 4, 170, 1u);
                } else {
                    if (side == 0) origDtor(obj);
                    else cand->~cGZWinIMECandidateList();
                }
                FreeAllocatedGrids();
            });
        gActiveWorld = nullptr;
        return res;
    };

    auto log0 = runSide(0);
    auto log1 = runSide(1);

    ++ctx.cases;
    if (vals0 != vals1) {
        size_t idx = 0;
        while (idx < vals0.size() && idx < vals1.size() && vals0[idx] == vals1[idx]) ++idx;
        ctx.Fail("%s (seed %u): values differ at %zu (orig %zu / 0x%x, ours %zu / 0x%x)", label, seed, idx,
                 vals0.size(), idx < vals0.size() ? vals0[idx] : 0u, vals1.size(),
                 idx < vals1.size() ? vals1[idx] : 0u);
    }
    drawfx::Same(ctx, log0.first, log1.first, label, seed, log0.second);
    if (!(st0 == st1)) {
        ctx.Fail("%s (seed %u): CandState differs (imeFlags 0x%x/0x%x, genFlags 0x%x/0x%x, "
                 "area [%d,%d,%d,%d]/[%d,%d,%d,%d], gutter (%u,%u)/(%u,%u), flags 0x%x/0x%x, bg 0x%x/0x%x)",
                 label, seed, st0.imeFlags, st1.imeFlags, st0.genFlags, st1.genFlags, st0.area[0], st0.area[1],
                 st0.area[2], st0.area[3], st1.area[0], st1.area[1], st1.area[2], st1.area[3], st0.gutterX,
                 st0.gutterY, st1.gutterX, st1.gutterY, st0.winFlags, st1.winFlags, st0.bgColor, st1.bgColor);
    }
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// 1. cGZWinIMEComposition: factory, ctor/dtor, QI/AddRef/Release on all 3 faces, and all property/flag slots

DIFF_TEST(IMEComposition_FactoryAndSlots, 0x96ca20)
{
    ScopedIMEHooks hooks;

    for (uint32_t seed = 0; seed < 4; ++seed) {
        const bool useFactory = (seed & 1u) != 0;
        const bool activateFirst = (seed & 2u) != 0;
        RunCompPair(
            ctx, "IMEComposition_FactoryAndSlots", seed, useFactory,
            [&](cGZWinIMEComposition *, IMEWorld &w, int) {
                w.focusKind = 2;
                w.hasCtrlMgr = true;
                w.hasMsgServer = true;
            },
            [&](cGZWinIMEComposition *comp, IMEWorld &w, std::vector<uint32_t> &vals, int) {
                auto *f0 = reinterpret_cast<uint8_t *>(comp);
                auto *f8 = f0 + 8;
                auto *f256 = f0 + 0x100;

                // QueryInterface / AddRef / Release on all 3 faces (+0, +8, +0x100)
                const uint32_t iids[] = {cIGZWinIMEComposition::kIid, cIGZWinTextEdit::kIID, 0x1u, 0xdeadbeefu};
                void *faces[] = {f0, f8, f256};
                for (void *face : faces) {
                    for (uint32_t iid : iids) {
                        void *out = reinterpret_cast<void *>(0x5a5a5a5au);
                        const bool ok = VCall<bool>(face, 0, iid, &out);
                        vals.push_back(ok ? 1u : 0u);
                        vals.push_back(ok ? TagPtr(out) : 0x5a5a5a5au);
                        if (ok) vals.push_back(VCall<uint32_t>(out, 2));
                    }
                    vals.push_back(VCall<uint32_t>(face, 1));
                    vals.push_back(VCall<uint32_t>(face, 2));
                }

                // GetWindow (+0 slot 3 and +0x100 slot 5)
                vals.push_back(TagPtr(VCall<void *>(f0, 3)));
                vals.push_back(TagPtr(VCall<void *>(f256, 5)));

                // Activate through +0x100 or +8 if requested
                if (activateFirst) {
                    vals.push_back(VCall<bool>(seed == 2 ? f8 : f256, seed == 2 ? 4 : 3) ? 1u : 0u);
                    // Re-activate (already active early-return path)
                    vals.push_back(VCall<bool>(f0, 4) ? 1u : 0u);
                }

                // Font object through +0 (slots 6, 7) and +0x100 (slots 8, 9)
                VCall<void>(f0, 7, static_cast<void *>(&w.font));
                vals.push_back(TagPtr(VCall<void *>(f0, 6)));
                VCall<void>(f256, 9, static_cast<void *>(&w.fontAlt));
                vals.push_back(TagPtr(VCall<void *>(f256, 8)));

                // Composition colors 0..7 and out-of-range 8, 9 (+0 slots 8, 9)
                for (int32_t idx : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}) {
                    const bool setOk = VCall<bool>(f0, 9, idx, 0xff010200u + static_cast<uint32_t>(idx) * 0x11u);
                    vals.push_back(setOk ? 1u : 0u);
                    uint32_t got = 0x77777777u;
                    const bool getOk = VCall<bool>(f0, 8, idx, &got);
                    vals.push_back(getOk ? 1u : 0u);
                    vals.push_back(got);
                }

                // Caret color (+0 slots 10/11 and +0x100 slots 19/18; tests ORIGINAL-BUG in SetCaretColor)
                VCall<void>(f0, 11, 0xffaabbccu);
                uint32_t cc = 0;
                vals.push_back(VCall<bool>(f0, 10, &cc) ? 1u : 0u);
                vals.push_back(cc);
                VCall<void>(f256, 18, 0xff112233u);
                uint32_t cc2 = 0;
                vals.push_back(VCall<bool>(f256, 19, &cc2) ? 1u : 0u);
                vals.push_back(cc2);

                // Caret period (+0 slots 12/13 and +0x100 slots 79/78)
                vals.push_back(VCall<bool>(f0, 13, 450u) ? 1u : 0u);
                uint32_t cp = 0;
                vals.push_back(VCall<bool>(f0, 12, &cp) ? 1u : 0u);
                vals.push_back(cp);
                vals.push_back(VCall<bool>(f256, 78, 600u) ? 1u : 0u);
                vals.push_back(VCall<bool>(f256, 79, &cp) ? 1u : 0u);
                vals.push_back(cp);

                // Outline color (+0 slots 14/15 and +0x100 slots 40/39)
                VCall<void>(f0, 15, true, 0xff334455u);
                uint8_t outl = 99;
                uint32_t outc = 0;
                vals.push_back(VCall<uint32_t>(f0, 14, &outl, &outc));
                vals.push_back(outl);
                vals.push_back(outc);
                VCall<void>(f256, 39, false, 0xff667788u);
                vals.push_back(VCall<uint32_t>(f256, 40, &outl, &outc));
                vals.push_back(outl);
                vals.push_back(outc);

                // Gutters (+0 slots 16..19 and +0x100 slots 41..44)
                VCall<void>(f0, 17, 5);
                VCall<void>(f0, 19, 7);
                vals.push_back(static_cast<uint32_t>(VCall<int32_t>(f0, 16)));
                vals.push_back(static_cast<uint32_t>(VCall<int32_t>(f0, 18)));
                VCall<void>(f256, 42, 3);
                VCall<void>(f256, 44, 4);
                vals.push_back(static_cast<uint32_t>(VCall<int32_t>(f256, 41)));
                vals.push_back(static_cast<uint32_t>(VCall<int32_t>(f256, 43)));

                // Inherited +0x100 thunks: SetArea (slot 6), SetBackgroundColorValue (slot 20), SetBackgroundColor (slot 21)
                VCall<void>(f256, 6, 4, 6, 140, 50);
                vals.push_back(VCall<bool>(f256, 20, 0xff223344u) ? 1u : 0u);
                VCall<void>(f256, 21, 0xff556677u);

                // Autofit (+0 slot 20 and +0x100 slot 45)
                VCall<void>(f0, 20);
                VCall<void>(f256, 45);

                // Text accessors (+0 slots 21..24 and +0x100 slots 46..49)
                cRZString sample("HelloIME");
                VCall<bool>(f256, 50, sample.AsInterface(), false);
                char buf[32]{};
                uint32_t len = sizeof(buf);
                VCall<void>(f0, 21, buf, &len);
                vals.push_back(len);
                for (uint32_t i = 0; i < len && i < sizeof(buf); ++i) vals.push_back(static_cast<uint8_t>(buf[i]));
                cRZString out0;
                VCall<void>(f0, 22, out0.AsInterface());
                vals.push_back(out0.Strlen());
                const char *init0 = VCall<const char *>(f0, 23);
                vals.push_back(static_cast<uint32_t>(std::strlen(init0)));
                vals.push_back(VCall<uint32_t>(f0, 24));

                len = sizeof(buf);
                VCall<void>(f256, 46, buf, &len);
                vals.push_back(len);
                cRZString out1;
                VCall<void>(f256, 47, out1.AsInterface());
                vals.push_back(out1.Strlen());
                const char *init1 = VCall<const char *>(f256, 48);
                vals.push_back(static_cast<uint32_t>(std::strlen(init1)));
                vals.push_back(VCall<uint32_t>(f256, 49));

                // IME flags (+0 slots 25..29): same/different, bit 0 toggle, non-bit-0 toggle, ORIGINAL-BUG paths
                // Record cIGZWinTextEdit::GetFlags (+0x100 slot 86) after each toggle so kStyleOutline changes
                // are observed before SetIMEFlagBits/ClearIMEFlagBits overwrite mEditStyle.
                VCall<void>(f0, 26, 0u); // unchanged no-op
                vals.push_back(VCall<uint32_t>(f256, 86));
                VCall<void>(f0, 26, 1u); // bit 0 set (sets kStyleOutline if activated)
                vals.push_back(VCall<uint32_t>(f256, 86));
                vals.push_back(VCall<uint32_t>(f0, 29));
                vals.push_back(VCall<bool>(f0, 28, 1u) ? 1u : 0u);
                vals.push_back(VCall<bool>(f0, 28, 2u) ? 1u : 0u);
                VCall<void>(f0, 26, 3u); // bit 0 unchanged, bit 1 set
                vals.push_back(VCall<uint32_t>(f256, 86));
                vals.push_back(VCall<uint32_t>(f0, 29));
                VCall<void>(f0, 26, 2u); // bit 0 cleared (clears kStyleOutline if activated)
                vals.push_back(VCall<uint32_t>(f256, 86));
                vals.push_back(VCall<uint32_t>(f0, 29));
                VCall<void>(f0, 25, 2u); // already set -> no-op
                VCall<void>(f0, 25, 4u); // not set -> ORIGINAL-BUG dispatches to cIGZWinTextEdit::SetFlags(mIMEFlags | 4)
                vals.push_back(VCall<uint32_t>(f256, 86));
                VCall<void>(f0, 27, 8u); // not set -> no-op
                VCall<void>(f0, 27, 2u); // set -> ORIGINAL-BUG dispatches to cIGZWinTextEdit::SetFlags(mIMEFlags & ~2)
                vals.push_back(VCall<uint32_t>(f256, 86));

                // Teardown through +0 / +8 / +0x100
                if (activateFirst) {
                    vals.push_back(VCall<bool>(seed == 2 ? f8 : f256, seed == 2 ? 5 : 4) ? 1u : 0u);
                } else {
                    vals.push_back(VCall<bool>(f0, 5) ? 1u : 0u); // inactive teardown
                }
            });
    }
}

// ---------------------------------------------------------------------------------------------------------
// 2. cGZWinIMEComposition: Activate, UpdateColors, UpdatePosition, UpdateComposition, UpdateCursor,
//    DoMessage, Draw, Teardown across randomized and targeted configurations

DIFF_TEST(IMEComposition_LifecycleAndDraw, 0x96d71f)
{
    ScopedIMEHooks hooks;

    for (uint32_t seed = 0; seed < 24; ++seed) {
        RunCompPair(
            ctx, "IMEComposition_LifecycleAndDraw", seed, (seed % 5) == 0,
            [&](cGZWinIMEComposition *comp, IMEWorld &w, int) {
                std::mt19937 rng(seed * 2654435761u + 3u);
                w.focusKind = static_cast<int>(seed % 3); // 0=null, 1=plain, 2=textedit
                w.focusEditHasFont = (seed & 1u) != 0;
                w.hasCtrlMgr = (seed % 4) != 0;
                w.hasMsgServer = (seed % 6) != 0;
                w.focusDoMsgRet = (seed & 2u) != 0;
                w.focusWidth = 40 + static_cast<int32_t>(rng() % 40);
                w.focusHeight = 16 + static_cast<int32_t>(rng() % 20);
                // Exercise both clamped (x > w, y > h), exact boundary, and unclamped positions
                // (decoupled from seed % 3 so focusKind == 2 hits all 3 cases)
                const uint32_t ptMode = (seed / 3u) % 3u;
                w.focusPtX = (ptMode == 0u) ? (w.focusWidth + 15) : (ptMode == 1u ? w.focusWidth : 12);
                w.focusPtY = ((seed / 3u) % 4u == 0u) ? (w.focusHeight + 10)
                                                      : (((seed / 3u) % 4u == 1u) ? w.focusHeight : 6);
                w.fontLineHeight = 10 + static_cast<int32_t>(seed % 15); // covers non-multiples of 5
                w.fontAscent = w.fontLineHeight - 3;
                w.focusBgColor = 0xff000000u | (rng() & 0x00ffffffu);
                for (int i = 0; i < 6; ++i) w.focusColors[i] = 0xff000000u | (rng() & 0x00ffffffu);

                // Pre-set mFont on an orthogonal cadence from hasCtrlMgr so all 4
                // (presetFont x hasCtrlMgr) combinations execute in Activate.
                if ((seed / 4u) % 2u == 0) {
                    VCall<void>(comp, 7, static_cast<void *>(&w.font));
                }
            },
            [&](cGZWinIMEComposition *comp, IMEWorld &w, std::vector<uint32_t> &vals, int) {
                auto *f0 = reinterpret_cast<uint8_t *>(comp);
                auto *f8 = f0 + 8;

                // Activate (+0 slot 4)
                vals.push_back(VCall<bool>(f0, 4) ? 1u : 0u);
                // Ensure a font is installed if ctrlMgr was absent so UpdateComposition/Draw are safe
                if (!VCall<void *>(f0, 6)) VCall<void>(f0, 7, static_cast<void *>(&w.font));

                // Non-zero gutter to cover mGutterX * 2 + 4 in UpdateComposition
                VCall<void>(f0, 17, static_cast<int32_t>(seed % 5));

                // Null composition guards in UpdateComposition (slot 32) and UpdateCursor (slot 33)
                VCall<void>(f0, 32, static_cast<const cGZIMEComposition *>(nullptr));
                VCall<void>(f0, 33, static_cast<const cGZIMEComposition *>(nullptr));

                // UpdateComposition with text=null, attrs!=null and vice versa
                uint8_t partialAttrs[2] = {1, 4};
                cGZIMEComposition partial{};
                partial.length = 2;
                partial.cursor = 0;
                partial.attributes = partialAttrs;
                partial.language = 0x11;
                VCall<void>(f0, 32, &partial);

                char16_t asciiText[] = {u'A', u'B', 0};
                cGZIMEComposition textOnly{};
                textOnly.text = asciiText;
                textOnly.length = 2;
                textOnly.cursor = 1;
                textOnly.language = 0x11;
                VCall<void>(f0, 32, &textOnly);

                // Full UTF-16 composition with ASCII + CJK multi-byte UTF-8 chars + attributes 0,1,2,3,4,255
                char16_t wideText[] = {u'a', 0x3042, 0x6F22, u'Z', 0xAC00, 0x4E2D, 0};
                uint8_t attrs[] = {0, 1, 2, 3, 4, 255};
                cGZIMEComposition full{};
                full.text = wideText;
                full.length = 6;
                full.cursor = seed % 7;
                full.attributes = attrs;
                full.language = (seed % 3 == 0) ? cGZWinIMEComposition::kLangKorean : (0x11u + (seed % 3));

                // DoMessage: kMsgCompositionChanged (language change triggers UpdateColors), then again (same language)
                cGZMessage msgComp{cGZWinIMEServerW32::kMsgCompositionChanged,
                                   std::bit_cast<uint32_t>(&full), nullptr};
                vals.push_back(VCall<bool>(f8, 3, &msgComp) ? 1u : 0u);
                vals.push_back(VCall<bool>(f8, 3, &msgComp) ? 1u : 0u);

                // DoMessage: kMsgCursorMoved
                full.cursor = (seed + 3) % 7;
                cGZMessage msgCur{cGZWinIMEServerW32::kMsgCursorMoved, std::bit_cast<uint32_t>(&full), nullptr};
                vals.push_back(VCall<bool>(f8, 3, &msgCur) ? 1u : 0u);

                // DoMessage: kMsgResult -> UpdatePosition
                cGZMessage msgRes{cGZWinIMEServerW32::kMsgResult, 0, nullptr};
                vals.push_back(VCall<bool>(f8, 3, &msgRes) ? 1u : 0u);

                // DoMessage: kMsgKeyEvent (forwarded to focus window if present, else cGZWin::DoMessage)
                cGZMessage msgKey{cGZWinIMEComposition::kMsgKeyEvent, 0x41u + seed, nullptr};
                vals.push_back(VCall<bool>(f8, 3, &msgKey) ? 1u : 0u);

                // DoMessage: unknown message ID
                cGZMessage msgOther{0x12345678u, 0, nullptr};
                vals.push_back(VCall<bool>(f8, 3, &msgOther) ? 1u : 0u);

                // Draw (+8 slot 101): set distinct underline colors, non-zero mLocalArea, and test both clamped and
                // unclamped underlineOff + attr >= 4 fallback in Draw
                comp->mUnderlineColors[0] = 0xff110000u;
                comp->mUnderlineColors[1] = 0xff002200u;
                comp->mUnderlineColors[2] = 0xff000033u;
                comp->mUnderlineColors[3] = 0xff445500u;
                comp->mAttributes[5] = 4; // exercises attr >= 4 fallback inside Draw
                comp->mLocalArea[0] = 3 + static_cast<int32_t>(seed % 5);
                comp->mLocalArea[1] = 2 + static_cast<int32_t>(seed % 4);
                comp->mLocalArea[2] = comp->mLocalArea[0] + 120;
                const uint32_t rawOff = static_cast<uint32_t>(w.fontAscent) + static_cast<uint32_t>(w.fontLineHeight) / 5u;
                // Cover underlineOff < localBottom, underlineOff == localBottom, and underlineOff > localBottom
                // (decoupled from seed % 3 so non-Korean languages hit underlineOff == localBottom!)
                const uint32_t clampMode = (seed / 3u) % 3u;
                comp->mLocalArea[3] = (clampMode == 0u)
                                          ? static_cast<int32_t>(rawOff)
                                          : ((clampMode == 1u) ? static_cast<int32_t>(rawOff - 2)
                                                               : static_cast<int32_t>(rawOff + 10));
                vals.push_back(VCall<bool>(f8, 101) ? 1u : 0u);

                // Also test Korean language Draw early return and non-Korean UpdatePosition/UpdateColors
                comp->mLanguage = (comp->mLanguage == cGZWinIMEComposition::kLangKorean)
                                      ? 0x11u
                                      : cGZWinIMEComposition::kLangKorean;
                VCall<void>(f0, 31); // UpdateColors
                VCall<void>(f0, 30); // UpdatePosition
                vals.push_back(VCall<bool>(f8, 101) ? 1u : 0u);

                // Teardown (+0 slot 5): cover both HasCapture()==true and HasCapture()==false
                if (seed % 2 == 1) w.hasCapture = false;
                vals.push_back(VCall<bool>(f0, 5) ? 1u : 0u);
            });
    }
}

// ---------------------------------------------------------------------------------------------------------
// 3. cGZWinIMECandidateList: factory, ctor/dtor, QI/AddRef/Release on all 3 faces, and all property/flag slots

DIFF_TEST(IMECandidateList_FactoryAndSlots, 0x96c9c9)
{
    ScopedIMEHooks hooks;

    for (uint32_t seed = 0; seed < 4; ++seed) {
        const bool useFactory = (seed & 1u) != 0;
        const bool activateFirst = (seed & 2u) != 0;
        RunCandPair(
            ctx, "IMECandidateList_FactoryAndSlots", seed, useFactory,
            [&](cGZWinIMECandidateList *, IMEWorld &w, int) {
                w.focusKind = 1;
                w.hasCtrlMgr = true;
                w.hasMsgServer = true;
            },
            [&](cGZWinIMECandidateList *cand, IMEWorld &w, std::vector<uint32_t> &vals, int side) {
                auto *f0 = reinterpret_cast<uint8_t *>(cand);
                auto *f4 = f0 + 4;
                auto *f252 = f0 + 0xfc;

                // QueryInterface / AddRef / Release on all 3 faces (+0, +4, +0xfc)
                const uint32_t iids[] = {cIGZWinIMECandidateList::kIid, cIGZWinGen::kIID, 0x1u, 0xdeadbeefu};
                void *faces[] = {f0, f4, f252};
                for (void *face : faces) {
                    for (uint32_t iid : iids) {
                        void *out = reinterpret_cast<void *>(0x5a5a5a5au);
                        const bool ok = VCall<bool>(face, 0, iid, &out);
                        vals.push_back(ok ? 1u : 0u);
                        vals.push_back(ok ? TagPtr(out) : 0x5a5a5a5au);
                        if (ok) vals.push_back(VCall<uint32_t>(out, 2));
                    }
                    vals.push_back(VCall<uint32_t>(face, 1));
                    vals.push_back(VCall<uint32_t>(face, 2));
                }

                // GetWindow (+0 slot 3 -> 0x1c04e0, +0xfc slot 3 -> 0x96cdf9)
                vals.push_back(TagPtr(VCall<void *>(f0, 3)));
                vals.push_back(TagPtr(VCall<void *>(f252, 3)));

                // Activate through +4 thunk (0x96d717) if requested, then re-activate via +0
                if (activateFirst) {
                    vals.push_back(VCall<bool>(f4, 4) ? 1u : 0u);
                    vals.push_back(VCall<bool>(f0, 4) ? 1u : 0u);
                    if (!HasGridWindow(cand, w)) ctx.Fail("IMECandidateList_FactoryAndSlots seed %u side %d: no grid window", seed, side);
                }

                // Font object (+0 slots 6, 7)
                vals.push_back(TagPtr(VCall<void *>(f0, 6)));
                VCall<void>(f0, 7, static_cast<void *>(&w.font));
                vals.push_back(TagPtr(VCall<void *>(f0, 6)));
                VCall<void>(f0, 7, static_cast<void *>(&w.fontAlt));
                vals.push_back(TagPtr(VCall<void *>(f0, 6)));
                VCall<void>(f0, 7, static_cast<void *>(nullptr));
                vals.push_back(TagPtr(VCall<void *>(f0, 6)));

                // Colors 0..5 and out-of-range 6, 7 (+0 slots 8, 9)
                for (int32_t idx : {0, 1, 2, 3, 4, 5, 6, 7}) {
                    const bool setOk = VCall<bool>(f0, 9, idx, 0xff220000u + static_cast<uint32_t>(idx) * 0x101u);
                    vals.push_back(setOk ? 1u : 0u);
                    uint32_t got = 0x88888888u;
                    const bool getOk = VCall<bool>(f0, 8, idx, &got);
                    vals.push_back(getOk ? 1u : 0u);
                    vals.push_back(got);
                }

                // IME flags (+0 slots 10..14) + verify +4 slot 82 cGZWin::IsFlagSet is separate
                vals.push_back(VCall<uint32_t>(f0, 14));
                VCall<void>(f0, 11, 0u); // unchanged no-op
                VCall<void>(f0, 10, 0x5u);
                vals.push_back(VCall<uint32_t>(f0, 14));
                vals.push_back(VCall<bool>(f0, 13, 0x1u) ? 1u : 0u);
                vals.push_back(VCall<bool>(f0, 13, 0x2u) ? 1u : 0u);
                vals.push_back(VCall<bool>(f0, 13, 0x4u) ? 1u : 0u);
                VCall<void>(f0, 10, 0x1u); // already set -> no-op
                VCall<void>(f0, 10, 0x8u); // not set -> sets bit 3
                vals.push_back(VCall<uint32_t>(f0, 14));
                VCall<void>(f0, 12, 0x2u); // not set -> no-op
                VCall<void>(f0, 12, 0x4u); // set -> clears bit 2
                vals.push_back(VCall<uint32_t>(f0, 14));
                VCall<void>(f0, 11, 0x1234u);
                vals.push_back(VCall<uint32_t>(f0, 14));
                // Verify cGZWin::IsFlagSet (+4 slot 82) reads window flags, not mIMEFlags
                vals.push_back(VCall<bool>(f4, 82, 0x10000u) ? 1u : 0u);

                // Teardown through +4 thunk (0x96ea92) or +0
                if (activateFirst) {
                    vals.push_back(VCall<bool>(f4, 5) ? 1u : 0u);
                } else {
                    vals.push_back(VCall<bool>(f0, 5) ? 1u : 0u);
                }
            });
    }
}

// ---------------------------------------------------------------------------------------------------------
// 4. cGZWinIMECandidateList: Activate, DoMessage, OnCandidatesChanged, OnSelectionChanged,
//    UpdateCandidates (formatting, row cap, width/height, parent clamping), Teardown

DIFF_TEST(IMECandidateList_LifecycleAndCandidates, 0x96d368)
{
    ScopedIMEHooks hooks;

    // Candidate UTF-16 strings (short, medium, CJK)
    static const char16_t kItem0[] = u"a";
    static const char16_t kItem1[] = u"alpha";
    static const char16_t kItem2[] = {0x3042, 0x6F22, 0x5B57, 0};
    static const char16_t kItem3[] = u"long_candidate_entry_name";
    static const char16_t kItem4[] = {0xAC00, 0xB098, 0};
    static const char16_t kItem5[] = u"six";
    static const char16_t kItem6[] = u"seven";
    static const char16_t kItem7[] = u"eight";
    static const char16_t kItem8[] = u"nine";
    static const char16_t kItem9[] = u"ten";
    static const char16_t kItem10[] = u"eleven";
    static const char16_t kItem11[] = u"twelve";
    static const char16_t *const kAllItems[12] = {kItem0, kItem1, kItem2, kItem3, kItem4,  kItem5,
                                                  kItem6, kItem7, kItem8, kItem9, kItem10, kItem11};

    for (uint32_t seed = 0; seed < 24; ++seed) {
        RunCandPair(
            ctx, "IMECandidateList_LifecycleAndCandidates", seed, (seed % 5) == 0,
            [&](cGZWinIMECandidateList *cand, IMEWorld &w, int) {
                w.focusKind = (seed % 3 == 0) ? 0 : 1; // null vs focus window
                w.hasCtrlMgr = (seed % 4) != 0;
                w.hasMsgServer = (seed % 6) != 0;
                w.focusDoMsgRet = (seed & 1u) != 0;
                w.focusHeight = 14 + static_cast<int32_t>(seed % 11);
                w.convertDx = (seed % 4 == 0) ? -20 : ((seed % 4 == 1) ? 0 : 250);
                w.convertDy = (seed % 5 == 0) ? -30 : ((seed % 5 == 1) ? 0 : 180);
                w.parentWidth = 260;
                w.parentHeight = 220;
                // Vary lineHeight across 8, 12, 15, 16, 23, 24 to test truncating lineHeight / 8
                static const int32_t kHeights[6] = {8, 12, 15, 16, 23, 24};
                w.fontLineHeight = kHeights[seed % 6];
                w.fontCharWidth = (seed % 3 == 0) ? 1 : 8; // seed%3==0 keeps widths <= 12 (tests minimum 12)
                w.gridCellBounds = (seed % 2 == 0) ? cGZRect{0, 0, 2, 0} : cGZRect{0, 2, 2, 7};
                w.gridKnown = seed != 7;
                w.gridTakesParent = seed != 13;
                w.gridActivates = seed != 17;
                if (!w.gridKnown) winmsg::Know(w.winMgr, {static_cast<cGZWin *>(cand), &w.parentWin, &w.focusWinPlain, &w.fallbackWin});
                w.gridWin.Returns(12, uint32_t(w.gridTakesParent));
                w.gridWin.Returns(4, uint32_t(w.gridActivates));

                // Pre-set mFont on an orthogonal cadence from hasCtrlMgr so all 4
                // (presetFont x hasCtrlMgr) combinations execute in Activate.
                if ((seed / 4u) % 2u == 0) {
                    VCall<void>(cand, 7, static_cast<void *>(&w.font));
                }
            },
            [&](cGZWinIMECandidateList *cand, IMEWorld &w, std::vector<uint32_t> &vals, int side) {
                auto *f0 = reinterpret_cast<uint8_t *>(cand);
                auto *f4 = f0 + 4;

                // Activate (+0 slot 4)
                vals.push_back(VCall<bool>(f0, 4) ? 1u : 0u);
                const bool inserted = w.gridKnown && w.gridTakesParent && w.gridActivates;
                if (HasGridWindow(cand, w) != inserted)
                    ctx.Fail("IMECandidateList_LifecycleAndCandidates seed %u side %d: the grid's window is%s a child", seed, side,
                             inserted ? " not" : "");
                vals.push_back(HasGridWindow(cand, w));
                vals.push_back(static_cast<uint32_t>(w.gridWin.refs));
                if (!VCall<void *>(f0, 6)) VCall<void>(f0, 7, static_cast<void *>(&w.font));

                // Prepare candidate list payload
                static const uint32_t kCounts[6] = {0, 1, 4, 9, 10, 12};
                const uint32_t count = kCounts[(seed + seed / 6u) % 6u];
                const char16_t *items[12]{};
                for (uint32_t i = 0; i < count; ++i) items[i] = kAllItems[(i + seed) % 12];
                cGZIMECandidates cands{};
                cands.count = count;
                cands.selection = count ? (seed % count) : 0u;
                cands.items = count ? items : nullptr;

                // Position window specifically to test all 4 parent-clamp branches + interior no-move case
                switch (seed % 6) {
                case 0: // left <= 0 (exact 0) and top <= 0 (negative)
                    VCall<void>(f4, 66, 0, -5);
                    break;
                case 1: // left < 0 and top == 0
                    VCall<void>(f4, 66, -12, 0);
                    break;
                case 2: // right >= parentWidth and bottom >= parentHeight
                    VCall<void>(f4, 66, w.parentWidth - 5, w.parentHeight - 5);
                    break;
                case 3: // strictly inside parent -> moved == false (no SetArea call!)
                    VCall<void>(f4, 66, 10, 10);
                    w.parentWidth = 2000;
                    w.parentHeight = 2000;
                    break;
                case 4: // right == parentWidth exact boundary after sizing
                    VCall<void>(f4, 66, 100, 10);
                    break;
                default: // bottom >= parentHeight only
                    VCall<void>(f4, 66, 10, w.parentHeight - 2);
                    break;
                }

                // DoMessage: kMsgCandidatesChanged -> slot 15 (OnCandidatesChanged 0x96de02) -> slot 17
                cGZMessage msgCands{cGZWinIMEServerW32::kMsgCandidatesChanged, std::bit_cast<uint32_t>(&cands), nullptr};
                vals.push_back(VCall<bool>(f4, 3, &msgCands) ? 1u : 0u);

                // DoMessage: kMsgCandidateSelectionChanged -> slot 16 (OnSelectionChanged 0x96de02) -> slot 17
                w.gridCellBounds = {0, 0, 2, 0};
                if (count > 1) cands.selection = (cands.selection + 1) % count;
                cGZMessage msgSel{cGZWinIMECandidateList::kMsgCandidateSelectionChanged,
                                  std::bit_cast<uint32_t>(&cands), nullptr};
                vals.push_back(VCall<bool>(f4, 3, &msgSel) ? 1u : 0u);

                // Direct slot 17 call (UpdateCandidates)
                VCall<void>(f0, 17, &cands);

                // DoMessage: kMsgKeyEvent (forwarded to focus window if present, else cGZWin::DoMessage)
                cGZMessage msgKey{cGZWinIMECandidateList::kMsgKeyEvent, 0x28u + seed, nullptr};
                vals.push_back(VCall<bool>(f4, 3, &msgKey) ? 1u : 0u);

                // DoMessage: unknown message ID
                cGZMessage msgOther{0x87654321u, 0, nullptr};
                vals.push_back(VCall<bool>(f4, 3, &msgOther) ? 1u : 0u);

                // Teardown (+0 slot 5): cover both HasCapture()==true and false
                w.hasCapture = (seed % 2 == 0);
                vals.push_back(VCall<bool>(f0, 5) ? 1u : 0u);
                if (HasGridWindow(cand, w))
                    ctx.Fail("IMECandidateList_LifecycleAndCandidates seed %u side %d: still has the grid's window", seed, side);
                vals.push_back(static_cast<uint32_t>(w.gridWin.refs));
            });
    }
}
