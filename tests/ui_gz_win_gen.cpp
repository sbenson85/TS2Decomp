// Differential tests for cGZWinGen (src/ui/cGZWinGen.h, src/ui/cGZWinGen.size.cpp): the window with a border, title bar,
// side bar, dividers, back image and window procedure.
//
// Each side builds the window with its own constructor in the same block and drives it through its own two vtables with
// random operations; the window manager, cursor manager, control manager, COM framework, draw context, window procedure,
// bars, cursors and images are fakes. After every operation the call log, the result and the whole object are compared.
// A third side ("hooked") is the original's object with our hook table's adapters in its vtables.
// The title bar's three functions are stood in for on every side (shape::StandIn) so cGZWinGen is tested in isolation.
//
// Most functions are reached through the vtables, so the steps name slots; by address (+248 is cIGZWinGen's face):
//   Construct: 0x937b4c (constructor), 0x938d02 (QueryInterface) and 0x62a3ba (its +248 thunk), 0x9386cf
//     (GetWindowClassID), 0x938824 (IsGenFlagSet)
//   Lifecycle: 0x938841 (Activate), 0x9394a0 (Teardown), 0x937c98 (destructor), 0x939293 (SetGenFlag), 0x939392
//     (SetWinProc), 0x939017 (ReplaceBackImage), 0x939045 (SetBackImage)
//   Layout: 0x938dc9 (SetArea), 0x938c51 (ContainsScreenPoint), 0x938c7e (ContainsPoint), 0x9387ca (GetClientArea),
//     0x93920a (SetClientArea), 0x9390ea (SetGutterRect), 0x9390fa (SetGutters), 0x938709 (GetGutterRect), 0x9386f0
//     (GetGutters)
//   Bars: 0x937d50 (AddBar), 0x937ea5 (AddDivider), 0x938d7e (DestroyChildWithID), 0x939f7f (UpdateDividers' visitor)
//   Draw: 0x938397 (Draw)
//   Mouse: 0x938167 (OnMouseDown), 0x938379 (OnMouseUp), 0x9381ad (OnMouseMove), 0x9390bc (SetCursor)
//   Input: 0x937fb7 (DoMessage), 0x9380d2 (OnKeyDown), 0x938132 (OnKeyUp), 0x9380a0 (OnCommand), 0x939083
//     (SetCaption), 0x939fd8 (Close)
//   Data: 0x93921e (SetAttachment), 0x9387de (GetAttachment), 0x938da9 (RemoveAttachment), 0x939271 (SetKeyedUserData),
//     0x938809 (GetKeyedUserData), 0x939288 (InstallWinProc), 0x938831 (GetWinProcInterface), 0x9386a7 (GetBackImage),
//     0x938690 (GetBackImageInfo), 0x9386c1 (GetBackImageType)
//   DeletingDestructor: 0x937d0c
#include "difftest.h"
#include "code_patch.h"
#include "drawfx.h"
#include "game/game.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cRZCursor.h"
#include "hooked_table.h"
#include "rz/MiscHelpersB.h"
#include "rz/StaticGetters.h"
#include "ui/cGZWinGen.h"
#include "vt_pairs.h"

#include <array>
#include <cstring>
#include <initializer_list>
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

constexpr uint32_t kMgrCell = 0x10f51ac;
constexpr uint32_t kCtrlMgrCell = 0x10f51b0;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kBlockTag = 0x7e000000;
constexpr uint32_t kTitleTag = 0x7e100000;
constexpr uint32_t kSentinel = 0xcdcdcdcd;
constexpr size_t kWindowSlots = 174;
constexpr size_t kGenSlots = 32;

alignas(16) uint8_t gBlock[sizeof(cGZWinGen)];
cGZRect gBgBounds = {0, 0, 64, 64};

constexpr Slot kCountedSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
};
constexpr Iface kCounted{"Counted", 3, kCountedSlots};

constexpr Slot kBgBufSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {4, Ret::Int, false, "", ""},                // 3
    {0, Ret::Int, true, "Shutdown", ""},         // 4
    {0, Ret::Int, false, "", ""},                // 5
    {1, Ret::Int, false, "", ""},                // 6
    {1, Ret::Int, false, "", ""},                // 7
    {0, Ret::Int, false, "", ""},                // 8
    {0, Ret::Int, false, "", ""},                // 9
    {0, Ret::Int, false, "", ""},                // 10
    {1, Ret::Int, false, "", ""},                // 11
    {0, Ret::Int, true, "GetBoundsPtr", ""},     // 12
    {0, Ret::Int, false, "", ""},                // 13
    {1, Ret::Int, false, "", ""},                // 14
    {1, Ret::Int, false, "", ""},                // 15
    {0, Ret::Int, false, "", ""},                // 16
    {0, Ret::Int, false, "", ""},                // 17
    {2, Ret::Int, false, "", ""},                // 18
    {6, Ret::Int, false, "", ""},                // 19
    {3, Ret::Int, false, "", ""},                // 20
    {2, Ret::Int, false, "", ""},                // 21
    {3, Ret::Int, false, "", ""},                // 22
    {1, Ret::Int, false, "", ""},                // 23
    {0, Ret::Int, false, "", ""},                // 24
    {2, Ret::Int, false, "", ""},                // 25
    {1, Ret::Int, false, "", ""},                // 26
    {0, Ret::Int, false, "", ""},                // 27
    {6, Ret::Int, false, "", ""},                // 28
    {4, Ret::Int, false, "", ""},                // 29
    {3, Ret::Int, true, "ConvertRGBToNative", "bbb"}, // 30
    {4, Ret::Int, true, "ConvertNativeValueToRGB", "iaaa"}, // 31
    {4, Ret::Int, false, "", ""},                // 32
    {5, Ret::Int, false, "", ""},                // 33
    {0, Ret::Int, false, "", ""},                // 34
    {0, Ret::Int, false, "", ""},                // 35
    {0, Ret::Int, false, "", ""},                // 36
    {0, Ret::Int, false, "", ""},                // 37
    {1, Ret::Int, false, "", ""},                // 38
    {0, Ret::Int, true, "IsReady", ""},          // 39
};
constexpr Iface kBgBufIface{"cIGZBuffer", 40, kBgBufSlots};

constexpr Slot kCtrlMgrSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ii"}, // 0
    {0, Ret::Int, true, "AddRef", ""},           // 1
    {0, Ret::Int, true, "Release", ""},          // 2
    {0, Ret::Int, false, "", ""},                // 3
    {0, Ret::Int, false, "", ""},                // 4
    {1, Ret::Int, true, "GetFont", "i"},         // 5
    {2, Ret::Int, false, "", ""},                // 6
    {1, Ret::Int, true, "GetImage", "i"},        // 7
    {2, Ret::Int, false, "", ""},                // 8
    {5, Ret::Int, true, "CreateButtonKind2", "iaaaa"}, // 9
    {6, Ret::Int, false, "", ""},                // 10
    {5, Ret::Int, false, "", ""},                // 11
    {5, Ret::Int, false, "", ""},                // 12
    {2, Ret::Int, true, "CreateText", "ia"},     // 13
    {3, Ret::Int, false, "", ""},                // 14
    {3, Ret::Int, false, "", ""},                // 15
    {5, Ret::Int, false, "", ""},                // 16
    {5, Ret::Int, false, "", ""},                // 17
    {6, Ret::Int, false, "", ""},                // 18
    {2, Ret::Int, false, "", ""},                // 19
    {5, Ret::Int, false, "", ""},                // 20
    {5, Ret::Int, false, "", ""},                // 21
    {5, Ret::Int, false, "", ""},                // 22
    {5, Ret::Int, false, "", ""},                // 23
    {1, Ret::Int, false, "", ""},                // 24
    {1, Ret::Int, false, "", ""},                // 25
    {3, Ret::Int, false, "", ""},                // 26
    {1, Ret::Int, false, "", ""},                // 27
    {0, Ret::Int, false, "", ""},                // 28
    {1, Ret::Int, true, "GetSoundAlias", "i"},   // 29
    {2, Ret::Int, false, "", ""},                // 30
    {4, Ret::Int, false, "", ""},                // 31
    {1, Ret::Int, true, "GetColor", "i"},        // 32
    {4, Ret::Int, false, "", ""},                // 33
    {2, Ret::Int, false, "", ""},                // 34
    {1, Ret::Int, true, "GetString", "i"},       // 35
};
constexpr Iface kCtrlMgrIface{"cIGZWinCtrlMgr", 36, kCtrlMgrSlots};

// fx_slots' tables with the arguments this class passes declared.
template <size_t N> constexpr std::array<Slot, N> CopySlots(const Iface &from)
{
    std::array<Slot, N> s{};
    for (size_t i = 0; i < N; ++i) s[i] = from.slots[i];
    return s;
}
constexpr auto MakeWinSlots()
{
    auto s = CopySlots<fx_slots::cIGZWin.count>(fx_slots::cIGZWin);
    s[12].args = "a";  // SetParent
    s[74].args = "aa"; // ScreenToWindow
    s[119].args = "u"; // SetNativeBackgroundColor
    return s;
}
constexpr auto kWinSlots = MakeWinSlots();
constexpr Iface kWinIface{"cIGZWin", fx_slots::cIGZWin.count, kWinSlots.data()};
constexpr auto MakeMgrSlots()
{
    auto s = CopySlots<fx_slots::cIGZWinMgr.count>(fx_slots::cIGZWinMgr);
    s[0].args = "ua";
    return s;
}
constexpr auto kMgrSlots = MakeMgrSlots();
constexpr Iface kMgrIface{"cIGZWinMgr", fx_slots::cIGZWinMgr.count, kMgrSlots.data()};

constexpr Slot kFlatRectSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {0, Ret::Int, true, "GetWindow", ""},
    {1, Ret::Int, true, "SetNativeBackgroundColor", "u"},
    {3, Ret::Int, true, "SetBackgroundColor", "bbb"},
    {0, Ret::Int, true, "GetNativeBackgroundColor", ""},
    {3, Ret::Int, true, "GetBackgroundRGB", "aaa"},
    {1, Ret::Int, true, "SetNativeBorderColor", "u"},
    {3, Ret::Int, true, "SetBorderColor", "bbb"},
    {4, Ret::Int, true, "SetColor", "ubbb"},
    {4, Ret::Int, true, "GetColor", "uaaa"},
    {1, Ret::Int, true, "SetStyle", "u"},
    {0, Ret::Int, true, "GetStyle", ""},
    {1, Ret::Int, true, "IsStyleSet", "u"},
    {4, Ret::Int, true, "SetNativeBorderColors", "uuuu"},
    {4, Ret::Int, true, "GetNativeBorderColors", "aaaa"},
    {1, Ret::Int, true, "FitToArea", "r"},
    {1, Ret::Int, true, "SetFitMode", "b"},
    {0, Ret::Int, true, "GetFitMode", ""},
};
constexpr Iface kFlatRectIface{"cIGZWinFlatRect", 20, kFlatRectSlots};

constexpr Slot kImageSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},
    {0, Ret::Int, true, "GetWidth", ""},
    {0, Ret::Int, true, "GetHeight", ""},
    {1, Ret::Int, true, "GetImageRect", "a"},
    {0, Ret::Int, true, "GetRect", ""},
};
constexpr Iface kImageIface{"cIGZLegacyImage", 13, kImageSlots};

constexpr Slot kCursorMgrSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {0, Ret::Int, false, "Init", ""},
    {0, Ret::Int, false, "Shutdown", ""},
    {2, Ret::Int, false, "AddCursorFromFile", ""},
    {2, Ret::Int, false, "AddCursor", ""},
    {1, Ret::Int, false, "RemoveCursor", ""},
    {0, Ret::Int, true, "GetCurrentCursor", ""},
    {1, Ret::Int, true, "GetCursor", "u"},
    {1, Ret::Int, true, "SetCurrentCursor", "a"},
    {1, Ret::Int, true, "SetCurrentCursorById", "u"},
};
constexpr Iface kCursorMgrIface{"cIGZCursorManager", 12, kCursorMgrSlots};

// HandlesMessage's two parameters are values or pointers into the window or the stack, by message.
constexpr Slot kProcSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {2, Ret::Int, true, "DoWinProcMessage", "aa"},
    {5, Ret::Int, true, "HandlesMessage", "auiiu"},
};
constexpr Iface kProcIface{"cIGZWinProc", 5, kProcSlots};

constexpr Slot kComSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {3, Ret::Int, true, "GetClassObject", "uua"},
};
constexpr Iface kComIface{"cIGZCOM", 4, kComSlots};

constexpr Slot kFrameworkSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {1, Ret::Int, false, "AddSystemService", ""},
    {1, Ret::Int, false, "RemoveSystemService", ""},
    {3, Ret::Int, true, "GetSystemService", "uua"},
};
constexpr Iface kFrameworkIface{"cIGZFrameWork", 6, kFrameworkSlots};

constexpr Slot kMessageHookSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"},
    {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},
    {2, Ret::Int, true, "FilterMessage", "aa"},
};
constexpr Iface kMessageHookIface{"cIGZWinMessageFilter", 4, kMessageHookSlots};

constexpr int kTitles = 8; // title bars one run may make
constexpr int kBars = 12;  // bars one run may make

Fake gWm, gKeyboard, gMainWin, gDrawCtx, gBgBuf, gCtrlMgr, gCursorMgr, gCom, gFramework, gParent, gMessageHook;
Fake gProc[2], gImage[2], gCursor[3], gThing[3];
Fake gTitleWin[kTitles], gTitleRect[kTitles];
Fake gBarWin[kBars], gBarRect[kBars];
int gTitleCount, gBarCount;
std::vector<void *> gTitleBlocks;
cGZRect gImageRect[2];
cGZWinGen *gObject;

// What the fakes answer: the same sequence on every side while the sides make the same calls.
std::mt19937 gAnswers;
uint32_t gProcYes;       // in 8: how often a procedure handles a message
uint32_t gMgrYes;        // in 8: how often the window manager knows a window
// The message at which the procedure takes itself off the window (0: never). Not kPaintedMessage or kClientAreaMessage:
// the original uses the procedure after those without looking again (0x9385d8, 0x93a16d).
uint32_t gProcRemovesAt;
bool gHasCursorManager; // false only while the mouse steps run: cGZWin::UpdateCursor (0x93328a) needs one
bool Chance(uint32_t inEight) { return gAnswers() % 8 < inEight; }

void NoteStr(const char *tag, const char *s)
{
    uint32_t h = 2166136261u;
    if (s) {
        for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p; ++p) {
            h ^= *p;
            h *= 16777619u;
        }
    }
    drawfx::Note(tag, h);
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct GameHeap {
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
};

class Services {
public:
    Services()
    {
        cells_.Set(kMgrCell, 0u);
        cells_.Set(kCtrlMgrCell, 0u);
        cells_.Set(kFrameworkCell, 0u);
        gCells = &cells_;
    }
    ~Services() { gCells = nullptr; }

    static drawfx::Cells *gCells;

private:
    drawfx::Cells cells_;
};
drawfx::Cells *Services::gCells = nullptr;

template <typename R, typename... Args> R Call(void *face, size_t slot, Args... args)
{
    using Fn = R(__thiscall *)(void *, Args...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}
cIGZWinGen *GenFace() { return gObject; }

uint32_t OutPtr(const void *p) { return P(p) == kSentinel ? kSentinel : drawfx::Ptr(p); }
void NoteRect(const char *tag, const void *rect)
{
    const auto *w = static_cast<const uint32_t *>(rect);
    drawfx::Note(tag, {w[0], w[1], w[2], w[3]});
}

// A window message's id and parameters: numbers, or for kDestroy the window's address.
void NoteWindowMessage(uint32_t message)
{
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(message));
    drawfx::Note("window message", {w[0], w[0] == WindowMessage::kDestroy ? drawfx::Ptr(w[1]) : w[1], w[2], w[3]});
}

// --- fakes of windows: an id and an area that behave -----------------------------------------------------------------
int32_t *AreaOf(Fake &self) { return reinterpret_cast<int32_t *>(&self.value[1]); }
void MakeWindow(Fake &win)
{
    win.On(3, [](Fake &, const uint32_t *a) -> uint32_t { // DoMessage
        NoteWindowMessage(a[0]);
        return Chance(5);
    });
    win.On(79, [](Fake &self, const uint32_t *a) -> uint32_t {
        self.value[0] = a[0];
        return 1;
    });
    win.On(78, [](Fake &self, const uint32_t *) -> uint32_t { return self.value[0]; });
    win.On(56, [](Fake &self, const uint32_t *) -> uint32_t { return P(AreaOf(self)); });
    win.On(49, [](Fake &self, const uint32_t *) -> uint32_t { return uint32_t(AreaOf(self)[2] - AreaOf(self)[0]); });
    win.On(50, [](Fake &self, const uint32_t *) -> uint32_t { return uint32_t(AreaOf(self)[3] - AreaOf(self)[1]); });
    win.On(51, [](Fake &self, const uint32_t *) -> uint32_t { return uint32_t(AreaOf(self)[0]); });
    win.On(52, [](Fake &self, const uint32_t *) -> uint32_t { return uint32_t(AreaOf(self)[1]); });
    win.On(53, [](Fake &self, const uint32_t *) -> uint32_t { return uint32_t(AreaOf(self)[2]); });
    win.On(54, [](Fake &self, const uint32_t *) -> uint32_t { return uint32_t(AreaOf(self)[3]); });
    win.On(64, [](Fake &self, const uint32_t *a) -> uint32_t {
        std::memcpy(AreaOf(self), a, 16);
        return 0;
    });
    // Windows with buffers of their own: cGZWin's walks over a tree treat any other child as a cGZWin and go into its
    // child list, which a fake does not have.
    win.On(82, [](Fake &, const uint32_t *a) -> uint32_t { return (a[0] & cGZWin::kFlagOwnBuffer) != 0; });
    win.Returns(4, 1u); // Activate and SetParent succeed, so that InsertChild does
    win.Returns(12, 1u);
}

// --- the title bar's original functions ------------------------------------------------------------------------------
__declspec(noinline) void *__fastcall StandInTitleCtor(void *memory, void *)
{
    const int i = gTitleCount++;
    if (i >= kTitles) std::abort();
    gTitleBlocks.push_back(memory);
    drawfx::AddRange(memory, cGZWinGenTitleBar::kSize, kTitleTag + uint32_t(i) * 0x1000);
    drawfx::Note("title bar made", uint32_t(i));
    gTitleWin[i].Embed(memory);
    gTitleRect[i].Embed(static_cast<uint8_t *>(memory) + 0xf8);
    return memory;
}
__declspec(noinline) bool __fastcall StandInTitleMinSize(void *title, void *, int32_t *width, int32_t *height)
{
    drawfx::Note("title bar min size", drawfx::Ptr(title));
    *width = int32_t(gAnswers() % 160);
    *height = int32_t(gAnswers() % 90);
    return true;
}
__declspec(noinline) bool __fastcall StandInTitleButton(void *title, void *, uint32_t button, bool on)
{
    drawfx::Note("title bar button", {drawfx::Ptr(title), button, on});
    return true;
}
struct TitleBarStandIns {
    shape::StandIn ctor{0x937be9, &cGZWinGenTitleBar_Constructor, &StandInTitleCtor};
    shape::StandIn minSize{0x93875a, &cGZWinGenTitleBar::GetMinSize, &StandInTitleMinSize};
    shape::StandIn button{0x93910d, &cGZWinGenTitleBar::SetButtonFlags, &StandInTitleButton};
};

__declspec(noinline) decltype(GZCOM()) StandInFramework() { return reinterpret_cast<decltype(GZCOM())>(&gCom); }

uint32_t MakeBar(Fake &, const uint32_t *a)
{
    if (gBarCount >= kBars || gAnswers() % 8 == 0) return 0;
    void *const given = &gBarRect[gBarCount++];
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &given, sizeof(given));
    return 1;
}

// --- the window procedure --------------------------------------------------------------------------------------------
uint32_t DoProcMessage(Fake &self, const uint32_t *args)
{
    auto *words = reinterpret_cast<uint32_t *>(uintptr_t(args[1])); // a WindowMessage: id and three parameters
    drawfx::Note("message", {words[0], words[3]});
    const bool yes = Chance(gProcYes);
    switch (words[0]) {
    case cGZWinGen::kClientAreaMessage: {
        auto *limits = reinterpret_cast<int32_t *>(uintptr_t(words[1]));
        auto *client = reinterpret_cast<int32_t *>(uintptr_t(words[2]));
        NoteRect("limits", limits);
        NoteRect("client", client);
        if (Chance(5)) {
            for (int i = 0; i < 4; ++i) client[i] += int32_t(gAnswers() % 41) - 20;
            limits[0] = int32_t(gAnswers() % 200);
            limits[1] = int32_t(gAnswers() % 200);
            limits[2] = limits[0] + int32_t(gAnswers() % 200);
            limits[3] = limits[1] + int32_t(gAnswers() % 200);
        }
        break;
    }
    case cGZWinGen::kLayoutMessage:
        drawfx::Note("layout", {drawfx::Ptr(words[1]), drawfx::Ptr(words[2])});
        NoteRect("client", reinterpret_cast<void *>(uintptr_t(words[1])));
        NoteRect("area", reinterpret_cast<void *>(uintptr_t(words[2])));
        break;
    case cGZWinGen::kPaintMessage:
    case cGZWinGen::kPaintedMessage:
    case cGZWinGen::kPaintFinishedMessage:
        drawfx::Note("paint", {drawfx::Ptr(words[1]), words[2]});
        NoteRect("area", reinterpret_cast<void *>(uintptr_t(words[1])));
        break;
    case cGZWinGen::kHitTestMessage: {
        auto *inside = reinterpret_cast<uint8_t *>(uintptr_t(words[2]));
        drawfx::Note("hit test", {words[1], *inside});
        *inside = uint8_t(gAnswers() & 1);
        break;
    }
    default: drawfx::Note("params", {words[1], words[2]}); break;
    }
    if (gProcRemovesAt && words[0] == gProcRemovesAt) {
        gProcRemovesAt = 0;
        drawfx::Note("procedure removes itself", self.id);
        Call<bool>(GenFace(), 7, static_cast<void *>(nullptr));
    }
    return yes;
}

// --- one side ---------------------------------------------------------------------------------------------------------
enum class Who { Original, Ours, Hooked };
void SetupWorld(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 23);
    gAnswers.seed(seed * 104729u + 7);
    for (uint8_t &b : gBlock) b = static_cast<uint8_t>(rng());
    gTitleCount = gBarCount = 0;
    gTitleBlocks.clear();
    gHasCursorManager = true;
    gProcYes = rng() % 3 == 0 ? 0 : 1 + rng() % 7;
    gMgrYes = rng() % 3 ? 8 : 6;
    static constexpr uint32_t kRemovals[] = {0,
                                             0,
                                             0,
                                             cGZWinGen::kPaintMessage,
                                             cGZWinGen::kActivateMessage,
                                             cGZWinGen::kTeardownMessage,
                                             cGZWinGen::kLayoutMessage,
                                             cGZWinGen::kHitTestMessage,
                                             cGZWinGen::kUpdateLayoutMessage,
                                             7,
                                             5};
    gProcRemovesAt = kRemovals[rng() % std::size(kRemovals)];

    gWm.Reset<kMgrIface>(10);
    gKeyboard.Reset<kCounted>(11);
    gMainWin.Reset<kWinIface>(12);
    gDrawCtx.Reset<fx_slots::cIGZDrawContext>(13);
    gBgBuf.Reset<kBgBufIface>(14);
    gCtrlMgr.Reset<kCtrlMgrIface>(15);
    gCursorMgr.Reset<kCursorMgrIface>(16);
    gCom.Reset<kComIface>(17);
    gParent.Reset<kWinIface>(18);
    gFramework.Reset<kFrameworkIface>(19);
    MakeWindow(gParent);
    gMessageHook.Reset<kMessageHookIface>(60);
    gMessageHook.On(3, [](Fake &, const uint32_t *a) -> uint32_t {
        NoteWindowMessage(a[1]);
        return Chance(3);
    });
    for (int i = 0; i < 2; ++i) {
        gProc[i].Reset<kProcIface>(20 + i);
        gProc[i].On(3, &DoProcMessage);
        gProc[i].On(4, [](Fake &, const uint32_t *) -> uint32_t { return Chance(gProcYes); });
        gProc[i].AddFace(0x11223344, gProc[1 - i]);
        gImage[i].Reset<kImageIface>(30 + i);
        gImage[i].Returns(9, 7 + rng() % 90);
        gImage[i].Returns(10, 7 + rng() % 90);
        gImage[i].Returns(12, P(&gImageRect[i]));
        gImageRect[i] = {0, 0, int32_t(7 + rng() % 90), int32_t(7 + rng() % 90)};
    }
    for (int i = 0; i < 3; ++i) gCursor[i].Reset<kCounted>(40 + i);
    for (int i = 0; i < 3; ++i) gThing[i].Reset<kCounted>(50 + i);
    gThing[0].AddFace(0x55667788, gThing[2]);
    for (int i = 0; i < kTitles; ++i) {
        gTitleWin[i].Reset<kWinIface>(100 + i);
        gTitleRect[i].Reset<kFlatRectIface>(120 + i);
        MakeWindow(gTitleWin[i]);
        gTitleWin[i].AddFace(cIGZWinFlatRect::kIID, gTitleRect[i]);
        AreaOf(gTitleWin[i])[2] = int32_t(rng() % 200);
        AreaOf(gTitleWin[i])[3] = int32_t(rng() % 40);
        gTitleRect[i].Returns(3, P(&gTitleWin[i]));
        gTitleRect[i].Returns(19, rng() % 7);
        gTitleWin[i].Returns(90, i & 1); // SetCaption
    }
    for (int i = 0; i < kBars; ++i) {
        gBarWin[i].Reset<kWinIface>(140 + i);
        gBarRect[i].Reset<kFlatRectIface>(160 + i);
        MakeWindow(gBarWin[i]);
        gBarWin[i].AddFace(cIGZWinFlatRect::kIID, gBarRect[i]);
        AreaOf(gBarWin[i])[0] = int32_t(rng() % 20);
        AreaOf(gBarWin[i])[1] = int32_t(rng() % 20);
        AreaOf(gBarWin[i])[2] = int32_t(20 + rng() % 60);
        AreaOf(gBarWin[i])[3] = int32_t(20 + rng() % 60);
        gBarRect[i].Returns(3, P(&gBarWin[i]));
        gBarRect[i].Returns(19, rng() % 7);
    }
    drawfx::AddRange(gBlock, sizeof(gBlock), kBlockTag);

    gWm.Returns(39, P(&gKeyboard));
    for (unsigned slot : {18u, 7u, 31u, 10u, 11u, 20u}) gWm.Returns(slot, 1u);
    gWm.On(13, [](Fake &, const uint32_t *a) -> uint32_t { // PostWinMessageStruct
        NoteWindowMessage(a[1]);
        return 1;
    });
    gWm.On(30, [](Fake &, const uint32_t *) -> uint32_t { return Chance(6); }); // SetCapture
    gWm.On(21, [](Fake &, const uint32_t *a) -> uint32_t { // DestroyWindow takes the window out of its parent
        if (gObject && gObject->mChildren)
            gObject->mChildren->windows.remove(reinterpret_cast<ifaces::cIGZWin *>(uintptr_t(a[0])));
        return 1;
    });
    gWm.On(22, [](Fake &, const uint32_t *a) -> uint32_t { return a[0] != 0 && Chance(gMgrYes); });
    gWm.Returns(3, P(&gMainWin));
    gWm.On(33, [](Fake &, const uint32_t *) -> uint32_t { return gHasCursorManager ? P(&gCursorMgr) : 0; });
    gCursorMgr.On(9, [](Fake &, const uint32_t *) -> uint32_t { return Chance(6) ? P(&gCursor[2]) : 0; });
    gCom.On(3, &MakeBar);
    gFramework.On(5, [](Fake &, const uint32_t *a) -> uint32_t { // the control manager, as a system service
        if (a[0] != 0xc2c2eb0f || !Chance(6)) return 0;
        void *const given = &gCtrlMgr;
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &given, sizeof(given));
        return 1;
    });
    gBgBounds = {int32_t(rng() % 20), int32_t(rng() % 20), int32_t(30 + rng() % 100), int32_t(30 + rng() % 100)};
    gBgBuf.Returns(12, P(&gBgBounds));
    gBgBuf.Returns(39, 1u);
    gBgBuf.On(30, [](Fake &, const uint32_t *a) -> uint32_t {
        return ((a[0] & 0xffu) << 16) | ((a[1] & 0xffu) << 8) | (a[2] & 0xffu);
    });
    gBgBuf.On(31, [](Fake &, const uint32_t *a) -> uint32_t {
        for (int i = 0; i < 3; ++i)
            if (a[1 + i]) *reinterpret_cast<uint8_t *>(uintptr_t(a[1 + i])) = uint8_t(a[0] >> (16 - 8 * i));
        return 1u;
    });
    gMainWin.Returns(107, P(&gBgBuf));
    gParent.Returns(107, P(&gBgBuf));
    gCtrlMgr.On(7, [](Fake &, const uint32_t *) -> uint32_t { return Chance(6) ? P(&gImage[1]) : 0; });
    gCtrlMgr.On(32, [](Fake &, const uint32_t *a) -> uint32_t { return a[0] * 2654435761u; });

    Services::gCells->Set(kMgrCell, P(&gWm));
    Services::gCells->Set(kCtrlMgrCell, P(&gCtrlMgr));
    Services::gCells->Set(kFrameworkCell, rng() % 8 ? P(&gFramework) : 0u);
}

// Every word of the object but the two vtables, the caption's and the hook list's storage and the attachments' tree
// (both walked below), and the words no constructor sets.
void NoteObject()
{
    static const std::string kKinds = std::string("-aauu") + // vtable, manager, keyboard, count, id
                                      "uuuuuuuuuuuuuuuu" +   // anchor, screen, local and clip areas
                                      "-aa" +                // children (walked), parent, user data
                                      "--------" +           // caption
                                      "aaa-aa--" +           // buffers, draw context, cursor, owner
                                      "--------" +           // message hooks
                                      "uu" + "uuuu" + "----" + // drag origin, area
                                      "u--u-" +              // flags, background colour, vtable
                                      "uuuuu" + "a" + "u" + "a" + "uuuu" + "a" + "u" + "u" + "a" + "-" + "u";
    std::vector<uint32_t> words;
    drawfx::Words(words, gObject, sizeof(cGZWinGen) / 4, kKinds.c_str());
    for (uint32_t w : words) drawfx::Note("word", w);
    drawfx::Note("redraw", {gObject->mNeedsRedraw, gObject->mDescendantRootChanged});
    NoteStr("caption", gObject->mCaption.ToChar());
    for (const auto &[id, object] : gObject->mAttachments) drawfx::Note("attachment", {id, drawfx::Ptr(object.Get())});
    for (auto *child : gObject->mChildren->windows) drawfx::Note("child", drawfx::Ptr(child));
}

// The functions no vtable holds.
template <typename R, typename... Args> R Original(difftest::Context &ctx, uint32_t rva, Args... args)
{
    return ctx.Original<R(__thiscall *)(void *, Args...)>(rva)(gObject, args...);
}

using Step = void (*)(difftest::Context &, std::mt19937 &, bool ours);
int32_t Coord(std::mt19937 &rng) { return int32_t(rng() % 260) - 30; }
bool CanMakeTitleBar() { return gTitleCount + 1 < kTitles; }

void StepMessage(difftest::Context &, std::mt19937 &rng, bool)
{
    static constexpr uint32_t kIds[] = {3, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 0xa2bf0001, cGZWinGen::kUpdateLayoutMessage};
    uint32_t words[4] = {kIds[rng() % std::size(kIds)], uint32_t(rng() % 120), uint32_t(rng() % 120), uint32_t(rng() % 8)};
    if (words[0] == cGZWinGen::kUpdateLayoutMessage && rng() % 3) words[1] = gObject->mID;
    if (words[0] == 3 && rng() % 2) words[1] = 0x287259f6, words[2] = cGZWinGen::kResultClose;
    switch (rng() % 6) {
    case 0: Call<bool>(gObject, 129, static_cast<void *>(&gMessageHook)); break;
    case 1: Call<bool>(gObject, 130, static_cast<void *>(&gMessageHook)); break;
    default: break;
    }
    drawfx::Note("DoMessage", words[0]);
    drawfx::Note("result", Call<bool>(gObject, 3, static_cast<void *>(words)));
}
void StepSetArea(difftest::Context &, std::mt19937 &rng, bool)
{
    const int32_t l = Coord(rng), t = Coord(rng);
    int32_t r = l + int32_t(rng() % 250), b = t + int32_t(rng() % 250);
    if (rng() % 4 == 0) { // moved only
        r = l + gObject->mArea[2] - gObject->mArea[0];
        b = t + gObject->mArea[3] - gObject->mArea[1];
    }
    if (rng() % 3 == 0) {
        gObject->mMinWidth = int32_t(rng() % 200);
        gObject->mMinHeight = int32_t(rng() % 200);
    }
    drawfx::Note("SetArea", 0u);
    Call<void>(gObject, 64, l, t, r, b);
}
void StepContains(difftest::Context &, std::mt19937 &rng, bool)
{
    const int32_t x = Coord(rng), y = Coord(rng);
    drawfx::Note("ContainsScreenPoint", Call<bool>(gObject, 77, x, y));
    drawfx::Note("ContainsPoint", Call<bool>(gObject, 134, uint32_t(x), uint32_t(y)));
}
void StepCaption(difftest::Context &, std::mt19937 &rng, bool)
{
    static const char *const kTexts[] = {"", "Lot", "a caption that does not fit in the string's own buffer"};
    static cRZString text;
    text = kTexts[rng() % 3];
    drawfx::AddRange(&text, sizeof(text), 0x7e200000);
    const bool set = Call<bool>(gObject, 90, static_cast<void *>(&text));
    // Without a title bar the original's answer is what the string's assignment (0x932bdd) leaves in al: the low byte
    // of an address.
    drawfx::Note("SetCaption", gObject->mTitleBar ? set : 1u);
}
void StepCursor(difftest::Context &, std::mt19937 &rng, bool)
{
    const int i = int(rng() % 3);
    const bool apply = rng() % 2 == 0;
    drawfx::Note("SetCursor", 0u);
    Call<void>(gObject, 98, static_cast<void *>(i == 2 ? nullptr : &gCursor[i]), apply);
}
void StepDraw(difftest::Context &, std::mt19937 &rng, bool)
{
    auto *const kept = gObject->mDrawContext;
    gObject->mDrawContext = reinterpret_cast<decltype(gObject->mDrawContext)>(&gDrawCtx);
    const uint32_t flags = gObject->mGenFlags;
    if (rng() % 2) gObject->mBackgroundColor = rng() & 0xffffff;
    for (uint32_t flag : {cIGZWinGen::kFlagNoPaint, cIGZWinGen::kFlagNoFill, cIGZWinGen::kFlagNoOutline})
        if (rng() % 3 == 0) gObject->mGenFlags ^= flag;
    drawfx::Note("Draw", Call<bool>(gObject, 101));
    gObject->mGenFlags = flags;
    gObject->mDrawContext = kept;
}
void StepKeys(difftest::Context &, std::mt19937 &rng, bool)
{
    static constexpr uint32_t kKeys[] = {0x1b, 0x73, 0x41, 0x0d};
    const uint32_t key = kKeys[rng() % 4], mods = rng() % 8;
    if (rng() % 3 == 0) gObject->mGenFlags ^= cIGZWinGen::kFlagDefaultKeys;
    if (rng() % 3 == 0) gObject->mGenFlags ^= cIGZWinGen::kFlagCloseDisabled;
    if (rng() % 3 == 0) gObject->mGenFlags ^= cIGZWinGen::kFlagCloseVisible;
    if (rng() % 3 == 0) gObject->mFlags ^= 0x1000; // modal
    if (rng() % 2) gObject->SetFocusFallback(reinterpret_cast<ifaces::cIGZWin *>(&gParent));
    drawfx::Note("OnKeyDown", Call<bool>(gObject, 151, key, mods));
    const uint32_t up = rng() % 2 ? key : kKeys[rng() % 4];
    drawfx::Note("OnKeyUp", Call<bool>(gObject, 152, up, mods));
}
// A point on or near an edge of the window as often as inside it.
void EdgePoint(std::mt19937 &rng, int32_t &x, int32_t &y)
{
    const auto pick = [&](int32_t size) {
        switch (rng() % 4) {
        case 0: return int32_t(rng() % 24) - 2;
        case 1: return size - int32_t(rng() % 24) + 2;
        default: return int32_t(rng() % uint32_t(size > 0 ? size : 1));
        }
    };
    x = pick(gObject->mArea[2] - gObject->mArea[0]);
    y = pick(gObject->mArea[3] - gObject->mArea[1]);
}
void StepMouse(difftest::Context &, std::mt19937 &rng, bool)
{
    if (rng() % 3 == 0) gObject->mGenFlags ^= cIGZWinGen::kFlagSizeable;
    if (rng() % 4 == 0) gObject->mGenFlags ^= cIGZWinGen::kFlagMoveable;
    if (rng() % 6 == 0) gObject->mHoveredRegion = cGZWinGen::Region(rng() % 10);
    gHasCursorManager = rng() % 8 != 0;
    int32_t x, y;
    const uint32_t keys = rng() % 8;
    EdgePoint(rng, x, y);
    drawfx::Note("OnMouseMove", Call<bool>(gObject, 159, x, y, keys));
    if (rng() % 4) EdgePoint(rng, x, y);
    drawfx::Note("OnMouseDown", Call<bool>(gObject, 155, x, y, keys));
    if (rng() % 4 == 0) gObject->mDraggedRegion = cGZWinGen::Region(rng() % 10);
    for (int i = 0; i < 2; ++i) {
        x += int32_t(rng() % 61) - 30;
        y += int32_t(rng() % 61) - 30;
        gObject->mNeedsRedraw = false;
        drawfx::Note("OnMouseMove", Call<bool>(gObject, 159, x, y, keys));
        NoteObject();
    }
    if (rng() % 5) drawfx::Note("OnMouseUp", Call<bool>(gObject, 157, x, y, keys));
    gHasCursorManager = true;
}
void StepCommand(difftest::Context &, std::mt19937 &rng, bool)
{
    static constexpr uint32_t kButtons[] = {cGZWinGen::kResultClose, cGZWinGen::kResultClose + 1,
                                            cGZWinGen::kResultClose + 2, cGZWinGen::kResultGoBack, 5};
    if (rng() % 2 == 0) gObject->mFlags ^= 0x1000; // modal
    const uint32_t command = rng() % 5 ? 0x287259f6u : 9u, button = kButtons[rng() % 5];
    drawfx::Note("OnCommand", Call<bool>(gObject, 165, command, button));
}
void StepProcedure(difftest::Context &, std::mt19937 &rng, bool)
{
    const int i = int(rng() % 4);
    void *const proc = i == 3 ? nullptr : static_cast<void *>(&gProc[i & 1]);
    if (rng() % 2) drawfx::Note("InstallWinProc", Call<bool>(gObject, 173, proc));
    else drawfx::Note("SetWinProc", Call<bool>(GenFace(), 7, proc));
    drawfx::Note("GetWinProc", drawfx::Ptr(Call<void *>(GenFace(), 8)));
    void *out = reinterpret_cast<void *>(kSentinel);
    const uint32_t iid = rng() % 2 ? 0x11223344u : 5u;
    drawfx::Note("GetWinProcInterface", Call<bool>(GenFace(), 9, iid, &out));
    drawfx::Note("out", OutPtr(out));
}
void StepFlags(difftest::Context &, std::mt19937 &rng, bool)
{
    static constexpr uint32_t kFlags[] = {1,      2,      4,      0x10,    0x20,    0x40,     0x100,  0x200, 0x400,
                                          0x1000, 0x1000, 0x2000, 0x4000,  0x8000,  0x10000,  0x10000, 0x10770, 0x80000000};
    const uint32_t mask = kFlags[rng() % std::size(kFlags)], asked = kFlags[rng() % std::size(kFlags)];
    const bool on = rng() % 2 == 0;
    if (!CanMakeTitleBar()) return;
    drawfx::Note("SetGenFlag", mask);
    drawfx::Note("result", Call<bool>(GenFace(), 6, mask, on));
    drawfx::Note("IsGenFlagSet", Call<bool>(GenFace(), 5, asked));
}
void StepGetters(difftest::Context &, std::mt19937 &rng, bool)
{
    drawfx::Note("GetWindow", drawfx::Ptr(Call<void *>(GenFace(), 3)));
    drawfx::Note("GetWindowClassID", Call<uint32_t>(GenFace(), 4));
    uint32_t rect[4] = {kSentinel, kSentinel, kSentinel, kSentinel};
    drawfx::Note("GetClientArea", Call<bool>(GenFace(), 10, static_cast<void *>(rect)));
    NoteRect("out", rect);
    int32_t g[4] = {-9, -9, -9, -9};
    int32_t *p[4];
    for (int i = 0; i < 4; ++i) p[i] = &g[i];
    drawfx::Note("GetGutters", Call<bool>(GenFace(), 28, p[0], p[1]));
    NoteRect("out", g);
    if (rng() % 2) drawfx::Note("GetGutterRect", Call<bool>(GenFace(), 27, p[0], p[1], p[2], p[3]));
    NoteRect("out", g);
}
void StepGutters(difftest::Context &, std::mt19937 &rng, bool)
{
    const int32_t a = int32_t(rng() % 30), b = int32_t(rng() % 30), c = int32_t(rng() % 300), d = int32_t(rng() % 300);
    const bool narrow = rng() % 5 != 0;
    if (rng() % 2) drawfx::Note("SetGutterRect", Call<bool>(GenFace(), 25, a, b, c, d));
    else drawfx::Note("SetGutters", Call<bool>(GenFace(), 26, narrow ? a : c, narrow ? b : d));
}
void StepClientArea(difftest::Context &, std::mt19937 &rng, bool)
{
    const int32_t l = Coord(rng), t = Coord(rng);
    const int32_t r = l + int32_t(rng() % 220), b = t + int32_t(rng() % 220);
    const cGZRect area = {l, t, r, b};
    drawfx::Note("SetClientArea", Call<bool>(GenFace(), 11, static_cast<const void *>(&area)));
}
void StepImage(difftest::Context &, std::mt19937 &rng, bool)
{
    void *const image = rng() % 4 ? static_cast<void *>(&gImage[rng() % 2]) : nullptr;
    const int32_t type = int32_t(rng() % 4);
    switch (rng() % 4) {
    case 0: drawfx::Note("ReplaceBackImage", Call<bool>(GenFace(), 12, image)); break;
    case 1: drawfx::Note("SetBackImageType", Call<bool>(GenFace(), 16, type)); break;
    default: drawfx::Note("SetBackImage", Call<bool>(GenFace(), 13, type, image)); break;
    }
    void *out = reinterpret_cast<void *>(kSentinel);
    int32_t outType = -9;
    drawfx::Note("GetBackImageType", Call<bool>(GenFace(), 17, &outType));
    drawfx::Note("out", uint32_t(outType));
    drawfx::Note("GetBackImage null", Call<bool>(GenFace(), 14, static_cast<void **>(nullptr)));
    if (!gObject->mBackImage) return;
    drawfx::Note("GetBackImage", Call<bool>(GenFace(), 14, &out));
    drawfx::Note("out", OutPtr(out));
    outType = -9;
    out = reinterpret_cast<void *>(kSentinel);
    drawfx::Note("GetBackImageInfo", Call<bool>(GenFace(), 15, &outType, &out));
    drawfx::Note("out", {uint32_t(outType), OutPtr(out)});
}
void StepAttachments(difftest::Context &, std::mt19937 &rng, bool)
{
    const uint32_t id = 1 + rng() % 4;
    const int i = int(rng() % 4);
    if (rng() % 4) Call<void>(GenFace(), 18, id, static_cast<void *>(i == 3 ? nullptr : &gThing[i]));
    else Call<void>(GenFace(), 24, id);
    for (uint32_t wanted = 1; wanted < 5; ++wanted) {
        void *out = reinterpret_cast<void *>(kSentinel);
        drawfx::Note("GetAttachment", Call<bool>(GenFace(), 21, wanted, 0x55667788u, &out));
        drawfx::Note("out", OutPtr(out));
    }
}
void StepUserData(difftest::Context &, std::mt19937 &rng, bool)
{
    const uint32_t value = rng(), key = rng() % 4, keyed = rng(), asked = rng() % 4;
    drawfx::Note("SetGenUserData", Call<bool>(GenFace(), 19, value));
    drawfx::Note("GetGenUserData", Call<uint32_t>(GenFace(), 22));
    drawfx::Note("SetKeyedUserData", Call<bool>(GenFace(), 20, key, keyed));
    uint32_t out = kSentinel;
    drawfx::Note("GetKeyedUserData", Call<bool>(GenFace(), 23, asked, &out));
    drawfx::Note("out", out);
}
void StepBars(difftest::Context &, std::mt19937 &rng, bool)
{
    const int32_t l = Coord(rng), t = Coord(rng);
    const int32_t r = l + int32_t(rng() % 90), b = t + int32_t(rng() % 90);
    const cGZRect area = {l, t, r, b};
    const uint32_t id = rng() % 5 ? 200 + rng() % 5 : cGZWinGen::kSideBarId;
    const uint8_t fitMode = uint8_t(rng() % 7), style = uint8_t(rng());
    if (rng() % 4 == 0) drawfx::Note("SetGenFlag", Call<bool>(GenFace(), 6, cIGZWinGen::kFlagSideBar, rng() % 3 != 0));
    switch (rng() % 4) {
    case 0: drawfx::Note("AddDivider", Call<bool>(GenFace(), 30, id, l)); break;
    case 1: drawfx::Note("DestroyChildWithID", Call<bool>(GenFace(), 31, id)); break;
    default:
        drawfx::Note("AddBar", Call<bool>(GenFace(), 29, id, fitMode, style, static_cast<const void *>(&area)));
        break;
    }
}
void StepActivate(difftest::Context &, std::mt19937 &rng, bool)
{
    if (!CanMakeTitleBar()) return;
    if (rng() % 3) drawfx::Note("Activate", Call<bool>(gObject, 4));
    else drawfx::Note("Teardown", Call<bool>(gObject, 5));
}
void StepQueryInterface(difftest::Context &, std::mt19937 &, bool)
{
    for (uint32_t iid : {1u, 0x22ba0121u, 0xe98b2f57u, cIGZWinGen::kIID, 0x99887766u}) {
        for (void *face : {static_cast<void *>(gObject), static_cast<void *>(GenFace())}) {
            void *out = reinterpret_cast<void *>(kSentinel);
            const bool found = Call<bool>(face, 0, iid, &out);
            drawfx::Note("QueryInterface", found);
            drawfx::Note("out", OutPtr(out));
            if (found) drawfx::Note("Release", Call<uint32_t>(out, 2));
        }
    }
    drawfx::Note("AddRef", Call<uint32_t>(GenFace(), 1));
    drawfx::Note("Release", Call<uint32_t>(GenFace(), 2));
}
void StepHelpers(difftest::Context &ctx, std::mt19937 &rng, bool ours)
{
    int32_t x, y;
    EdgePoint(rng, x, y);
    const int32_t l = Coord(rng), t = Coord(rng), r = Coord(rng), b = Coord(rng);
    const cGZRect in = {l, t, r, b};
    cGZRect out = {-1, -2, -3, -4};
    switch (rng() % 9) {
    case 0:
        drawfx::Note("RegionAt", ours ? uint32_t(gObject->RegionAt(x, y)) : Original<uint32_t>(ctx, 0x9397d0, x, y));
        break;
    case 1:
        drawfx::Note("ComputeClientArea",
                     ours ? gObject->ComputeClientArea(x, y, &out) : Original<bool>(ctx, 0x9398c1, x, y, &out));
        NoteRect("out", &out);
        break;
    case 2:
        drawfx::Note("AreaAroundClient",
                     ours ? gObject->AreaAroundClient(&in, &out) : Original<bool>(ctx, 0x93994b, &in, &out));
        NoteRect("out", &out);
        break;
    case 3: drawfx::Note("CreateSideBar", ours ? gObject->CreateSideBar() : Original<bool>(ctx, 0x939a9e)); break;
    case 4:
        if (gObject->mTitleBar || !CanMakeTitleBar()) break;
        drawfx::Note("CreateTitleBar", ours ? gObject->CreateTitleBar() : Original<bool>(ctx, 0x939b93));
        break;
    case 5: drawfx::Note("DestroySideBar", ours ? gObject->DestroySideBar() : Original<bool>(ctx, 0x939ec3)); break;
    case 6: drawfx::Note("DestroyTitleBar", ours ? gObject->DestroyTitleBar() : Original<bool>(ctx, 0x939ee3)); break;
    case 7: drawfx::Note("UpdateLayout", ours ? gObject->UpdateLayout() : Original<bool>(ctx, 0x93a030)); break;
    case 8: drawfx::Note("UpdateDividers", ours ? gObject->UpdateDividers() : Original<bool>(ctx, 0x93a1b2)); break;
    }
}

const hookedtable::HookedTable &HookedWindow()
{
    static const hookedtable::HookedTable table(cGZWinGen::kVTable, kWindowSlots);
    return table;
}
const hookedtable::HookedTable &HookedGen()
{
    static const hookedtable::HookedTable table(cGZWinGen::kGenVTable, kGenSlots);
    return table;
}
void *Construct(difftest::Context &ctx, void *memory, Who who)
{
    if (who == Who::Ours) return ::new (memory) cGZWinGen();
    return ctx.Original<void *(__thiscall *)(void *)>(0x937b4c)(memory);
}
// The faces' vtable words (the second at +0xf8).
uint32_t &TableWord(void *object, bool gen) { return static_cast<uint32_t *>(object)[gen ? 0xf8 / 4 : 0]; }

void RunSide(difftest::Context &ctx, Who who, uint32_t seed, const std::vector<Step> &steps, int count)
{
    std::mt19937 rng(seed * 31337u + 5);
    const bool ours = who == Who::Ours;
    const vtpair::Side side = ours ? vtpair::Side::Ours : vtpair::Side::Original;
    void *const made = Construct(ctx, gBlock, who);
    gObject = reinterpret_cast<cGZWinGen *>(gBlock);
    drawfx::Note("constructed", drawfx::Ptr(made));
    drawfx::Note("vtables", {vtpair::IsTableOf(TableWord(gBlock, false), side, cGZWinGen::kVTable),
                             vtpair::IsTableOf(TableWord(gBlock, true), side, cGZWinGen::kGenVTable)});
    gObject->AddRef(); // the manager's count: QueryInterface below must not be the only one
    if (who == Who::Hooked) {
        TableWord(gBlock, false) = HookedWindow().Word();
        TableWord(gBlock, true) = HookedGen().Word();
    }
    NoteObject(); // the client area, which the constructor leaves, is the block's old bytes

    const int32_t l = int32_t(rng() % 40), t = int32_t(rng() % 40);
    const int32_t r = 40 + int32_t(rng() % 250), b = 40 + int32_t(rng() % 250);
    Call<void>(gObject, 64, l, t, r, b);
    gObject->mID = 77;
    if (rng() % 3) gObject->mParent = reinterpret_cast<decltype(gObject->mParent)>(&gParent);
    if (rng() % 4) Call<bool>(GenFace(), 7, static_cast<void *>(&gProc[0]));
    if (rng() % 4) drawfx::Note("Activate", Call<bool>(gObject, 4));
    NoteObject();
    for (int i = 0; i < count; ++i) {
        steps[rng() % steps.size()](ctx, rng, ours);
        NoteObject();
    }

    // The manager tears a window down before it goes; the destructor does it for a window that nobody did.
    gProcRemovesAt = 0;
    gObject->mParent = nullptr;
    if (rng() % 4) Call<bool>(gObject, 5);
    NoteObject();
    if (gObject->mChildren) gObject->mChildren->windows.clear();
    Call<void *>(gObject, 170, 0u);
    drawfx::Note("destroyed", 1u);
    for (void *block : gTitleBlocks) ::operator delete(block);
    gTitleBlocks.clear();
    gObject = nullptr;
}

void RunMachine(difftest::Context &ctx, const char *name, uint32_t seeds, const std::vector<Step> &steps, int count = 12)
{
    Services services;
    GameHeap heap;
    TitleBarStandIns titleBar;
    shape::StandIn framework(0x1ae18d, &GZCOM, &StandInFramework);
    const std::string hookedName = std::string(name) + " (hooked)";
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        drawfx::Log logs[3];
        std::vector<std::string> errors;
        for (int side = 0; side < 3; ++side) {
            auto out = drawfx::Side([&] { SetupWorld(seed); }, [&] { RunSide(ctx, Who(side), seed, steps, count); });
            logs[side] = std::move(out.first);
            for (auto &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], name, seed, errors)) return;
        if (!drawfx::Same(ctx, logs[0], logs[2], hookedName.c_str(), seed, errors)) return;
    }
}

} // namespace

DIFF_TEST(cGZWinGen_Construct, 0x937b4c)
{
    RunMachine(ctx, "cGZWinGen_Construct", 200, {&StepQueryInterface, &StepGetters}, 2);
}
DIFF_TEST(cGZWinGen_Lifecycle, 0x938841)
{
    RunMachine(ctx, "cGZWinGen_Lifecycle", 1000,
               {&StepActivate, &StepActivate, &StepFlags, &StepImage, &StepProcedure, &StepAttachments});
}
DIFF_TEST(cGZWinGen_Layout, 0x938dc9)
{
    RunMachine(ctx, "cGZWinGen_Layout", 1500,
               {&StepSetArea, &StepGutters, &StepClientArea, &StepFlags, &StepContains, &StepHelpers, &StepGetters});
}
DIFF_TEST(cGZWinGen_Bars, 0x937d50)
{
    RunMachine(ctx, "cGZWinGen_Bars", 1500, {&StepBars, &StepBars, &StepHelpers, &StepActivate, &StepGutters});
}
DIFF_TEST(cGZWinGen_Draw, 0x938397)
{
    RunMachine(ctx, "cGZWinGen_Draw", 1000, {&StepDraw, &StepDraw, &StepImage, &StepProcedure, &StepSetArea});
}
DIFF_TEST(cGZWinGen_Mouse, 0x938167)
{
    RunMachine(ctx, "cGZWinGen_Mouse", 2000,
               {&StepMouse, &StepMouse, &StepCursor, &StepFlags, &StepContains, &StepProcedure});
}
DIFF_TEST(cGZWinGen_Input, 0x937fb7)
{
    RunMachine(ctx, "cGZWinGen_Input", 1500,
               {&StepMessage, &StepMessage, &StepKeys, &StepCommand, &StepCaption, &StepProcedure});
}
DIFF_TEST(cGZWinGen_Data, 0x93921e)
{
    RunMachine(ctx, "cGZWinGen_Data", 600,
               {&StepAttachments, &StepUserData, &StepProcedure, &StepImage, &StepGetters, &StepQueryInterface});
}

// The deleting destructor returns the object and frees it only when asked to (flag 1).
DIFF_TEST(cGZWinGen_DeletingDestructor, 0x937d0c)
{
    Services services;
    GameHeap heap;
    shape::DeleteRecorder deletes;
    for (uint32_t flags = 0; flags < 4; ++flags) {
        for (Who who : {Who::Original, Who::Ours, Who::Hooked}) {
            auto out = drawfx::Side([&] { SetupWorld(flags); },
                                    [&] {
                                        void *const memory = ::operator new(sizeof(cGZWinGen));
                                        Construct(ctx, memory, who);
                                        if (who == Who::Hooked) TableWord(memory, false) = HookedWindow().Word();
                                        deletes.Begin();
                                        void *const result = Call<void *>(memory, 170, flags);
                                        deletes.End();
                                        const bool freed = deletes.Deleted(memory);
                                        deletes.Release();
                                        if (result != memory) ctx.Fail("flags %u side %d: another object returned", flags, int(who));
                                        if (freed != ((flags & 1) != 0)) ctx.Fail("flags %u side %d: freed %d", flags, int(who), freed);
                                        if (!freed) ::operator delete(memory);
                                    });
            for (const auto &e : out.second) ctx.Fail("%s", e.c_str());
        }
    }
}
