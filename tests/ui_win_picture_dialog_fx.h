#pragma once
// The world of the standard dialog's tests (tests/ui_win_picture_dialog.cpp): a real cTSWinPictureDialog or
// cTSWinObjectDialogWrapper on each side, built by the side's own constructor and called through its own vtables, whose
// window manager, control manager, controls, fonts, command target and timer are recording fakes (drawfx.h). The
// cGZWin parts run for real on both sides.
// fakes: cIGZWinCtrlMgr, cIGZWinTextEdit, cITSUICommandTarget, cITSUICommandTargetWindow, cITSUICommandManager
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "game/game.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "rz_timer_standins.h"
#include "stack_out.h"
#include "ui/GZWinHelpers.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinObjectDialogWrapper.h"
#include "ui/cTSWinPictureDialog.h"
#include "vt_pairs.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace picdlg {

using drawfx::Fake;
using drawfx::Iface;
using drawfx::Note;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

// ---- interfaces without a generated slot table: a test settles the slots the dialog calls ----

constexpr unsigned kBlankSlots = 100;
constexpr std::array<Slot, kBlankSlots> MakeBlankSlots()
{
    std::array<Slot, kBlankSlots> s{};
    for (Slot &x : s) x = {0, Ret::Int, false, "", ""};
    s[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
    s[1] = {0, Ret::Int, true, "AddRef", ""};
    s[2] = {0, Ret::Int, true, "Release", ""};
    return s;
}
inline constexpr std::array<Slot, kBlankSlots> kBlank = MakeBlankSlots();
inline constexpr Iface kControlManager{"cIGZWinCtrlMgr", kBlankSlots, kBlank.data(), false, drawfx::kTestTable};
inline constexpr Iface kTextEdit{"cIGZWinTextEdit", kBlankSlots, kBlank.data(), false, drawfx::kTestTable};
inline constexpr Iface kFrameWork{"cIGZCOM", kBlankSlots, kBlank.data(), false, drawfx::kTestTable};
inline constexpr Iface kTargetWindow{"cITSUICommandTargetWindow", kBlankSlots, kBlank.data(), false, drawfx::kTestTable};
inline constexpr Iface kTarget{"cITSUICommandTarget", kBlankSlots, kBlank.data(), false, drawfx::kTestTable};
inline constexpr Iface kServices{"cITSUIServiceManager", kBlankSlots, kBlank.data(), false, drawfx::kTestTable};
inline constexpr Iface kCommands{"cITSUICommandManager", kBlankSlots, kBlank.data(), false, drawfx::kTestTable};
inline constexpr Iface kCursors{"cIGZCursorManager", kBlankSlots, kBlank.data(), false, drawfx::kTestTable};
inline constexpr Iface kImage{"image", kBlankSlots, kBlank.data(), false, drawfx::kTestTable};
inline constexpr Iface kObjectDialog{"cITSObjectDialog", kBlankSlots, kBlank.data(), false, drawfx::kTestTable};

// The timer's callback is each side's own function: only its presence is logged (the tests call it).
inline constexpr Slot kTimerSlots[] = {
    {0, Ret::Int, false, "", ""},
    {1, Ret::Int, false, "", ""},
    {1, Ret::Int, false, "", ""},
    {1, Ret::Int, false, "", ""},
    {1, Ret::Int, false, "", ""},
    {2, Ret::Int, false, "", ""},
    {2, Ret::Int, true, "StartOnce", "ua"},
    {0, Ret::Int, true, "Stop", ""},
    {0, Ret::Int, false, "", ""},
    {2, Ret::Int, true, "SetCallback", "W0a"},
};
inline constexpr Iface kTimer{"cRZCallbackTimer", 10, kTimerSlots, false, drawfx::kTestTable};

// ---- cells ----

constexpr uint32_t kCellWinMgr = 0x10f51ac;         // the window manager cGZWin's constructor takes
constexpr uint32_t kCellUIDefaults = 0x10f51b0;     // GetCachedServiceObjectB
constexpr uint32_t kCellFramework = 0x10c9378;      // none: cGZWin's destructor finds no window manager
constexpr uint32_t kCellControls = 0x10cc2e0;       // GetCachedWinCtrlMgr
constexpr uint32_t kCellWinMgr2 = 0x10cc2e4;        // GetCachedWinMgr
constexpr uint32_t kCellServices = 0x10cc2a0;       // GetUIServiceManager
constexpr uint32_t kCellButtonSound = 0x10de524;    // ui_secondary_button

// ---- the world ----

// Slot `slot` of the object whose face is `face`.
template <class R, class... A> R Call(void *face, unsigned slot, A... args)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot])(face, args...);
}

constexpr uint32_t kObjectTag = 0x7e000000;
constexpr uint32_t kPictureDialogSize = cTSWinPictureDialog::kSize;
constexpr uint32_t kWrapperSize = cTSWinObjectDialogWrapper::kSize;

inline Fake gWm, gKeyboard, gMain, gOther, gControls, gFrameWork, gTargetWindow, gTarget, gServices, gCommands, gCursors,
    gCursor, gTimer, gDraw, gBackground, gButtonImage, gPicture, gImage, gUnidentified, gFont, gObjectDialog;

// A control the fake control manager hands out: the control's face and its window.
struct Control {
    Fake face, win;
    cRZString caption;
    int32_t textWidth, textHeight; // what SizeToText and GetSizeLimits find
};
constexpr unsigned kControls = 16;
inline Control gControl[kControls];

struct Script {
    unsigned created;      // controls handed out so far
    unsigned asked;        // CreateControl calls so far
    uint32_t failControls; // bit n: the n-th CreateControl fails
    uint32_t failInsert;   // bit n: the n-th control's window refuses to activate
    bool hasControls, hasServices, hasCommands, hasTarget, targetTakesWindow, hasImage, hasFont;
    bool textValid;
    int32_t mainArea[4], otherArea[4];
    int32_t backgroundBounds[4], pictureBounds[4];
    int32_t textWidth[kControls], textHeight[kControls];
    int32_t charWidth, lineSpacing;
    int32_t breakChars; // the characters BreakLine takes at a time, 0: as many as fit
    std::string editText;
    uint32_t messageFont; // what the message label answers for its font
};
inline Script gScript;

inline const cTSWinObjectDialogWrapper *gWrapper; // the object under test, when it is one
inline void *(__cdecl *gTimerCallback)(void *);
inline void *gTimerData;

inline Control &ControlOfFace(Fake &f) { return *reinterpret_cast<Control *>(reinterpret_cast<uint8_t *>(&f) - offsetof(Control, face)); }
inline Control &ControlOfWin(Fake &f) { return *reinterpret_cast<Control *>(reinterpret_cast<uint8_t *>(&f) - offsetof(Control, win)); }

// Window state in a window fake's free words.
enum { kWidth, kHeight, kId, kFlags, kLeft, kTop, kParent };

inline void SetUpWindow(Fake &w, uint32_t id)
{
    w.Reset<fx_slots::cIGZWin>(id);
    w.value[kFlags] = 3;
    w.Settle<7, 1>("a");
    w.Settle<12, 1>("a");
    w.Settle<63, 1>("r");
    w.Settle<90, 1>("S");
    w.Settle<99, 1>("a");
    w.Settle<119, 1>("u");
    w.On(12, [](Fake &f, const uint32_t *a) { return f.value[kParent] = a[0], 1u; });
    w.On(49, [](Fake &f, const uint32_t *) { return f.value[kWidth]; });
    w.On(50, [](Fake &f, const uint32_t *) { return f.value[kHeight]; });
    w.On(60, [](Fake &f, const uint32_t *a) { return f.value[kWidth] = a[0], 0u; });
    w.On(64, [](Fake &f, const uint32_t *a) {
        f.value[kLeft] = a[0];
        f.value[kTop] = a[1];
        f.value[kWidth] = a[2] - a[0];
        f.value[kHeight] = a[3] - a[1];
        return 0u;
    });
    w.On(78, [](Fake &f, const uint32_t *) { return f.value[kId]; });
    w.On(79, [](Fake &f, const uint32_t *a) { return f.value[kId] = a[0], 0u; });
    w.On(82, [](Fake &f, const uint32_t *a) { return uint32_t((f.value[kFlags] & a[0]) != 0); });
    w.On(83, [](Fake &f, const uint32_t *a) {
        return f.value[kFlags] = (a[1] & 0xff) ? f.value[kFlags] | a[0] : f.value[kFlags] & ~a[0];
    });
    w.On(39, [](Fake &f, const uint32_t *a) { return f.value[kId] == a[0] ? P(&f) : 0u; });
}

inline uint32_t CreateControl(Fake &, const uint32_t *a)
{
    const unsigned n = gScript.asked++;
    if (gScript.failControls >> n & 1) return 0;
    if (gScript.created >= kControls) {
        drawfx::gErrors.emplace_back("CreateControl: out of test controls");
        return 0;
    }
    const unsigned i = gScript.created++;
    Control &c = gControl[i];
    c.textWidth = gScript.textWidth[i];
    c.textHeight = gScript.textHeight[i];
    c.caption = "";
    SetUpWindow(c.win, 400 + i);
    c.win.Returns(4, !(gScript.failInsert >> i & 1));
    c.win.value[kWidth] = uint32_t(c.textWidth);
    c.win.value[kHeight] = uint32_t(c.textHeight);
    c.win.On(89, [](Fake &f, const uint32_t *) { return P(static_cast<cIGZString *>(&ControlOfWin(f).caption)); });
    c.win.On(90, [](Fake &f, const uint32_t *t) {
        ControlOfWin(f).caption = *reinterpret_cast<const cIGZString *>(uintptr_t(t[0]));
        return 1u;
    });
    switch (a[0]) {
    case 0x48963e33: // a text label
        c.face.Reset<fx_slots::cIGZWinText>(300 + i);
        c.face.Settle<4, 1>("S");
        c.face.On(4, [](Fake &f, const uint32_t *t) {
            ControlOfFace(f).caption = *reinterpret_cast<const cIGZString *>(uintptr_t(t[0]));
            return 1u;
        });
        c.face.On(5, [](Fake &f, const uint32_t *) {
            Control &label = ControlOfFace(f);
            label.win.value[kWidth] = uint32_t(label.textWidth);
            label.win.value[kHeight] = uint32_t(label.textHeight);
            return 1u;
        });
        c.face.On(20, [](Fake &, const uint32_t *out) {
            *reinterpret_cast<uint32_t *>(uintptr_t(out[0])) = gScript.messageFont;
            difftest::FillOut(reinterpret_cast<void *>(uintptr_t(out[0])), 4);
            return 1u;
        });
        c.face.Returns(3, &c.win);
        break;
    case 0x88963e15: // a button
        c.face.Reset<fx_slots::cIGZWinBtn>(300 + i);
        c.face.On(34, [](Fake &f, const uint32_t *t) { // 0x935cbb writes the four words
            const Control &button = ControlOfFace(f);
            auto *const out = reinterpret_cast<int32_t *>(uintptr_t(t[0]));
            const int32_t limits[4] = {button.textWidth, button.textHeight, button.textWidth + 3, button.textHeight + 5};
            std::memcpy(out, limits, sizeof(limits));
            difftest::FillOut(out, sizeof(limits));
            return 1u;
        });
        c.face.Returns(3, &c.win);
        c.win.AddFace(cIGZWinBtn::kIID, c.face);
        break;
    case 0x68963e45: // a text edit
        c.face.Reset<kTextEdit>(300 + i);
        c.face.Settle<4, 0>();
        c.face.Settle<5, 0>();
        c.face.Settle<15, 2>("uu");
        c.face.Settle<33, 1>("u");
        c.face.Settle<42, 1>("u");
        c.face.Settle<44, 1>("u");
        c.face.Settle<47, 1>("S");
        c.face.Settle<50, 2>("Sb");
        c.face.Settle<82, 1>("u");
        c.face.On(47, [](Fake &, const uint32_t *t) {
            *reinterpret_cast<cIGZString *>(uintptr_t(t[0])) = cRZString(gScript.editText.c_str());
            return 0u;
        });
        c.face.Returns(5, &c.win);
        break;
    default:
        drawfx::gErrors.emplace_back("CreateControl: a class the dialog does not use");
        return 0;
    }
    *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[2]))) = &c.face;
    ++c.face.refs;
    return 1;
}

// A font whose characters are all gScript.charWidth wide.
inline uint32_t FontCountLines(Fake &, const uint32_t *a)
{
    const uint32_t width = a[1] * uint32_t(gScript.charWidth);
    return a[2] ? (width + a[2] - 1) / a[2] : a[1];
}
inline uint32_t FontGetWidth(Fake &, const uint32_t *a) { return a[1] * uint32_t(gScript.charWidth); }
inline uint32_t FontBreakLine(Fake &, const uint32_t *a)
{
    const uint32_t fit = gScript.breakChars ? uint32_t(gScript.breakChars) : a[2] / uint32_t(gScript.charWidth);
    return fit < a[1] ? fit : a[1];
}

inline drawfx::Cells *gCells;

inline int32_t Pick(std::mt19937 &rng, int32_t lo, int32_t hi) { return lo + int32_t(rng() % uint32_t(hi - lo + 1)); }

inline bool Validate(const cIGZString *text)
{
    const uint32_t length = text->Strlen();
    uint32_t hash = 2166136261u;
    for (uint32_t i = 0; i < length; ++i) hash = (hash ^ uint8_t(text->ToChar()[i])) * 16777619u;
    Note("validate", {length, hash});
    return gScript.textValid;
}

// Resets every fake to a world the seed draws; a test changes gScript after it.
inline void Build(uint32_t seed)
{
    std::mt19937 rng(seed * 7919u + 23);
    gScript = {};
    gScript.hasControls = gScript.hasServices = gScript.hasCommands = gScript.hasTarget = gScript.targetTakesWindow = true;
    gScript.hasImage = gScript.hasFont = true;
    gScript.textValid = rng() % 2 != 0;
    const int32_t left = Pick(rng, -20, 20), top = Pick(rng, -20, 20);
    const int32_t mainArea[4] = {left, top, left + Pick(rng, 700, 1700), top + Pick(rng, 500, 1100)};
    std::memcpy(gScript.mainArea, mainArea, sizeof(mainArea));
    for (int32_t &v : gScript.backgroundBounds) v = Pick(rng, 1, 200);
    for (int i = 0; i < 2; ++i) {
        gScript.pictureBounds[i] = Pick(rng, 0, 30);
        gScript.pictureBounds[i + 2] = gScript.pictureBounds[i] + Pick(rng, 1, 260);
    }
    for (unsigned i = 0; i < kControls; ++i) {
        gScript.textWidth[i] = Pick(rng, 10, 180);
        gScript.textHeight[i] = Pick(rng, 11, 50);
    }
    gScript.charWidth = Pick(rng, 3, 11);
    gScript.lineSpacing = Pick(rng, 8, 24);
    gScript.editText = rng() % 2 ? "typed" : "a rather longer text that was typed";
    gScript.messageFont = 0x8d2a495c;
    gTimerCallback = nullptr;
    gTimerData = nullptr;

    gWm.Reset<fx_slots::cIGZWinMgr>(10);
    gWm.Settle<7, 3>("uau");
    gWm.Settle<10, 5>("auauu");
    gWm.Settle<12, 5>("auuuu");
    gWm.Returns(3, &gMain);
    gWm.On(13, [](Fake &, const uint32_t *a) { // PostWinMessageStruct: the message is the caller's local
        const auto &message = *reinterpret_cast<const WindowMessage *>(uintptr_t(a[1]));
        Note("posted", {message.id, uint32_t(message.param1), uint32_t(message.param2), uint32_t(message.param3)});
        return 0u;
    });
    gWm.On(21, [](Fake &, const uint32_t *a) { // as the manager's (0x972ea1): the window's parent lets it go
        const uint32_t parent = reinterpret_cast<Fake *>(uintptr_t(a[0]))->value[kParent];
        return uint32_t(Call<bool>(reinterpret_cast<void *>(uintptr_t(parent)), 20, a[0]));
    });
    gWm.Returns(22, 1);
    gWm.Returns(33, &gCursors);
    gWm.Returns(39, &gKeyboard);
    gKeyboard.Reset<kImage>(11);
    SetUpWindow(gMain, 12);
    gMain.On(56, [](Fake &, const uint32_t *) { return P(gScript.mainArea); });
    SetUpWindow(gOther, 13);
    gOther.On(56, [](Fake &, const uint32_t *) { return P(gScript.otherArea); });
    gControls.Reset<kControlManager>(14);
    gControls.Settle<5, 1>("u");
    gControls.Settle<7, 1>("u");
    gControls.Settle<26, 3>("uua");
    gControls.Settle<32, 1>("u");
    gControls.On(5, [](Fake &, const uint32_t *) { return gScript.hasFont ? P(&gFont) : 0u; });
    gControls.On(7, [](Fake &, const uint32_t *a) {
        return !gScript.hasImage ? 0u : a[0] == 0x11110001u ? P(&gUnidentified) : P(&gImage);
    });
    gControls.On(26, &CreateControl);
    gControls.On(32, [](Fake &, const uint32_t *a) { return a[0] * 3u + 1u; });
    gFrameWork.Reset<kFrameWork>(15);
    gFrameWork.Settle<3, 3>("uua");
    gFrameWork.On(3, [](Fake &, const uint32_t *a) {
        if (!gScript.hasTarget) return 0u;
        *static_cast<void **>(reinterpret_cast<void *>(uintptr_t(a[2]))) = &gTargetWindow;
        ++gTargetWindow.refs;
        return 1u;
    });
    gTargetWindow.Reset<kTargetWindow>(16);
    gTargetWindow.Settle<3, 0>();
    gTargetWindow.Settle<4, 2>("ab");
    gTargetWindow.Returns(3, &gTarget);
    gTargetWindow.On(4, [](Fake &, const uint32_t *) { return uint32_t(gScript.targetTakesWindow); });
    gTarget.Reset<kTarget>(17);
    gTarget.Settle<4, 1>("u");
    gTarget.Settle<8, 1>("S");
    gTarget.Settle<10, 1>("S");
    gTarget.Settle<11, 5>("uuaSS");
    gServices.Reset<kServices>(18);
    gServices.Settle<6, 0>();
    gServices.On(6, [](Fake &, const uint32_t *) { return gScript.hasCommands ? P(&gCommands) : 0u; });
    gCommands.Reset<kCommands>(19);
    gCommands.Settle<4, 1>("a");
    gCommands.Settle<5, 1>("a");
    gCommands.On(5, [](Fake &, const uint32_t *) { // UnregisterTarget: called while the dialog closes
        if (gWrapper) Note("object dialog while closing", drawfx::Ptr(gWrapper->mObjectDialog));
        return 1u;
    });
    gCursors.Reset<kCursors>(20);
    gCursors.Settle<8, 0>();
    gCursors.Settle<9, 1>("u");
    gCursors.Settle<10, 1>("a");
    gCursors.Returns(9, &gCursor);
    gCursor.Reset<kImage>(21);
    gTimer.Reset<kTimer>(22);
    gTimer.On(9, [](Fake &, const uint32_t *a) {
        gTimerCallback = reinterpret_cast<void *(__cdecl *)(void *)>(uintptr_t(a[0]));
        gTimerData = reinterpret_cast<void *>(uintptr_t(a[1]));
        return 1u;
    });
    gDraw.Reset<fx_slots::cIGZDrawContext>(23);
    gDraw.Settle<22, 1>("u");
    gDraw.Settle<23, 1>("b");
    for (Fake *f : {&gBackground, &gButtonImage, &gPicture, &gImage, &gUnidentified}) {
        f->Reset<kImage>(uint32_t(24 + (f == &gButtonImage) + 2 * (f == &gPicture) + 3 * (f == &gImage) +
                                  4 * (f == &gUnidentified)));
        f->Settle<12, 0>();
    }
    gBackground.On(12, [](Fake &, const uint32_t *) { return P(gScript.backgroundBounds); });
    gPicture.On(12, [](Fake &, const uint32_t *) { return P(gScript.pictureBounds); });
    gFont.Reset<fx_slots::cIGZFont>(30);
    gFont.Settle<41, 5>("suuau");
    gFont.Settle<44, 3>("suu");
    gFont.Settle<49, 2>("su");
    gFont.On(35, [](Fake &, const uint32_t *) { return uint32_t(gScript.lineSpacing); });
    gFont.On(41, &FontBreakLine);
    gFont.On(44, &FontCountLines);
    gFont.On(49, &FontGetWidth);
    gObjectDialog.Reset<kObjectDialog>(31);
    gObjectDialog.Settle<3, 1>("u");
}

// Puts the cells where gScript wants them; the constructor and the methods read them.
inline void PlaceCells()
{
    gCells->Set(kCellWinMgr, &gWm);
    gCells->Set(kCellWinMgr2, &gWm);
    gCells->Set(kCellFramework, 0u);
    gCells->Set(kCellUIDefaults, &gControls);
    gCells->Set(kCellControls, gScript.hasControls ? P(&gControls) : 0u);
    gCells->Set(kCellServices, gScript.hasServices ? P(&gServices) : 0u);
    gCells->Set(kCellButtonSound, 0x5eed5eedu);
}

// ---- stand-ins ----

inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }
inline void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

inline void *__fastcall StandTimerConstructor(void *self, void *)
{
    gTimer.Embed(self);
    return self;
}
inline void __fastcall StandTimerDestructor(void *, void *) { Note("timer destroyed", 1); }
inline uint32_t __fastcall StandStartOnce(void *timer, void *, uint32_t delay, void *holder)
{
    return reinterpret_cast<uint32_t(__thiscall *)(void *, uint32_t, void *)>(timer_standins::Table(timer)[6])(
        timer, delay, holder);
}

inline void *__cdecl StandGZCOM() { return &gFrameWork; }

inline bool __cdecl StandLoadUIImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    Note("LoadUIImageResource", {instance, iid, group, uint32_t(*out != nullptr)});
    if (!gScript.hasImage) return false;
    Fake &image = instance == 0xa9500615u ? gBackground : gButtonImage;
    ++image.refs;
    *out = &image;
    return true;
}

inline void __cdecl StandDraw9Slice(cIGZDrawContext *context, cIGZUnknown *image, const cGZRect *corner, const cGZRect *dest,
                                    bool fill)
{
    Note("GZWinDraw9SliceImage", {drawfx::Ptr(context), drawfx::Ptr(image), uint32_t(corner->left), uint32_t(corner->top),
                                  uint32_t(corner->right), uint32_t(corner->bottom), uint32_t(dest->left),
                                  uint32_t(dest->top), uint32_t(dest->right), uint32_t(dest->bottom), uint32_t(fill)});
}

// Showing and hiding the window tells its descendants as cGZWin objects (0x9335b5), which the control fakes are not.
inline bool __fastcall StandSetActiveInChildren(cGZWin *, void *, bool on)
{
    Note("SetActiveInChildren", uint32_t(on));
    return true;
}

// The services and game functions of one test; the image's CRT heap and its timers are not running in the harness.
struct World {
    World() { gCells = &cells; }
    ~World() { gCells = nullptr; }

    drawfx::Cells cells;
    shape::CodePatch news{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&GameDelete)};
    shape::StandIn timerConstructor{0x9ccf32, reinterpret_cast<void *>(&cRZCallbackTimer_Constructor),
                                    &StandTimerConstructor};
    shape::StandIn timerDestructor{0x9ccfa9, reinterpret_cast<void *>(&cRZCallbackTimer_Destructor), &StandTimerDestructor};
    TimerStandIns timers;
    shape::CodePatch startOnce{TimerBody(&cRZCallbackTimer::StartOnce), shape::CodeOf(&StandStartOnce)};
    shape::StandIn activeChildren{0x9335b5, &cGZWin::SetActiveInChildren, &StandSetActiveInChildren};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadUIImage};
    shape::StandIn drawFrame{0x92bd70, &GZWinDraw9SliceImage, &StandDraw9Slice};
};

// ---- the object under test ----

alignas(16) inline uint8_t gBlock[kWrapperSize];

struct Object {
    cTSWinPictureDialog *dialog;
    bool ours;
    bool wrapper;

    void *Main() const { return dialog; }
    void *Dialog() const { return reinterpret_cast<uint8_t *>(dialog) + 0xf8; }
    void *MsgBox() const { return reinterpret_cast<uint8_t *>(dialog) + 0xfc; }
    void *Wrapper() const { return reinterpret_cast<uint8_t *>(dialog) + 0x1a8; }
    void Delete(uint32_t flags = 0) const { Note("deleted", drawfx::Ptr(Call<void *>(Main(), 170, flags))); }
};

// The fields the original's constructors leave as the memory was; ours are 0 (Narrowings, ui_win_picture_dialog.cpp).
inline void SettleUnset(const Object &object)
{
    object.dialog->mAnchor = {};
    if (!gScript.hasControls) {
        object.dialog->mUnidentified19c = 0;
        object.dialog->mPressCount = 0;
    }
    if (object.wrapper) static_cast<cTSWinObjectDialogWrapper *>(object.dialog)->mObjectDialog = nullptr;
}

// Builds the object in gBlock, whose bytes are random and the same on both sides.
inline Object Make(difftest::Context &ctx, int side, bool wrapper, uint32_t seed)
{
    std::mt19937 rng(seed ^ 0x51d3u);
    for (uint8_t &b : gBlock) b = uint8_t(rng());
    PlaceCells();
    drawfx::AddRange(gBlock, sizeof(gBlock), kObjectTag);
    void *made;
    if (side == 0) {
        made = ctx.Original<void *(__thiscall *)(void *)>(wrapper ? 0x5c453c : 0x5c457c)(gBlock);
    } else {
        made = wrapper ? static_cast<void *>(cTSWinObjectDialogWrapperAdapters::Construct(gBlock, nullptr))
                       : static_cast<void *>(cTSWinPictureDialogAdapters::Construct(gBlock, nullptr));
    }
    Note("constructed", drawfx::Ptr(made));
    const Object object{reinterpret_cast<cTSWinPictureDialog *>(gBlock), side == 1, wrapper};
    SettleUnset(object);
    gWrapper = wrapper ? reinterpret_cast<cTSWinObjectDialogWrapper *>(gBlock) : nullptr;
    return object;
}

inline void NoteRect(const char *label, const int32_t *r)
{
    Note(label, {uint32_t(r[0]), uint32_t(r[1]), uint32_t(r[2]), uint32_t(r[3])});
}

// Every field of the dialog's own, and the window state its methods change.
inline void Dump(const Object &object)
{
    const cTSWinPictureDialog &d = *object.dialog;
    Note("counted", {drawfx::Ptr(d.mTitle.Get()), drawfx::Ptr(d.mMessage.Get()), drawfx::Ptr(d.mOverflow.Get()),
                     drawfx::Ptr(d.mPictureButton.Get()), drawfx::Ptr(d.mTextEdit.Get()), drawfx::Ptr(d.mPicture.Get()),
                     drawfx::Ptr(d.mBackground.Get()), drawfx::Ptr(d.mButtonImage.Get()),
                     drawfx::Ptr(d.mUnidentified14c.Get()), drawfx::Ptr(d.mCommandTarget.Get())});
    Note("buttons", uint32_t(d.mButtons.size()));
    for (const auto &button : d.mButtons) Note("button", drawfx::Ptr(button.Get()));
    Note("validator", {uint32_t(d.mTextValidator == &Validate), uint32_t(d.mTextValidator == nullptr), d.mValidatedButton});
    for (const auto &[key, button] : d.mKeyButtons) Note("key", {key, button});
    NoteRect("source", &d.mPictureSource.left);
    Note("timeout", {d.mTimeoutDelay, d.mTimeoutButton, d.mUnidentified158});
    Note("placement", {uint32_t(d.mModeless), d.mPlacement, std::bit_cast<uint32_t>(d.mUnidentified19c), d.mPressCount});
    NoteRect("anchor", &d.mAnchor.left);
    NoteRect("area", d.mArea);
    NoteRect("local area", d.mLocalArea);
    Note("window", {d.mFlags, d.mID, d.mRefCount, uint32_t(d.mChildren->windows.size()), uint32_t(d.mProperties.size()),
                    drawfx::Ptr(d.mCursor)});
    if (object.wrapper) {
        Note("object dialog", drawfx::Ptr(static_cast<const cTSWinObjectDialogWrapper &>(d).mObjectDialog));
    }
}

// The fakes' reference counts: a reference kept or dropped too often shows even where the calls balance out elsewhere.
inline void NoteRefs()
{
    std::vector<uint32_t> refs;
    for (const Fake *f : drawfx::gFakes) refs.push_back(uint32_t(f->refs));
    uint32_t sum = 0;
    for (uint32_t r : refs) sum = sum * 31 + r;
    Note("references", {uint32_t(refs.size()), sum});
}

// Runs `test(object, rng)` for each seed on both sides and compares the logs. `script` changes the drawn world.
template <class ScriptFn, class Test>
void Check(difftest::Context &ctx, const char *what, uint32_t seeds, ScriptFn &&script, Test &&test)
{
    World world;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    Build(seed);
                    std::mt19937 rng(seed * 104729u + 3);
                    script(seed, rng);
                },
                [&] {
                    std::mt19937 rng(seed * 6311u + 19);
                    const Object object = Make(ctx, side, seed % 4 == 3, seed);
                    test(object, seed, rng);
                    Dump(object);
                    object.Delete();
                    // The wrapper's destructor clears its object dialog (0x5c4a6b), whose word nothing destroys after it.
                    if (gWrapper) Note("object dialog left", drawfx::Ptr(gWrapper->mObjectDialog));
                    gWrapper = nullptr;
                    NoteRefs();
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], what, seed, errors)) break;
    }
}
inline void NoScript(uint32_t, std::mt19937 &) {}

} // namespace picdlg
