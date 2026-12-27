// Differential tests for cTSToolTipManager (src/ui/cTSToolTipManager.h/.size.cpp) and
// cTSWinPieMenu + cPieMenuItemWinProc (src/ui/cTSWinPieMenu.h/.size.cpp).
//
// Covered RVAs:
//   cTSToolTipManager: 0x7cce38 ctor, 0x7cce9f dtor, 0x7ce093 Release, 0x7ccf7c DoMessage,
//     0x7cdb4e Init, 0x7ce0ba Shutdown, 0x7ce1c2 OnShowTimer, 0x7ce1da OnHideTimer,
//     folded 0x7ce06f QueryInterface (unhooked), plus helpers 0x741a0c FitTextAndShiftSiblings,
//     0x741b1e ShiftSiblingCallback, 0xb6e230 SetWindowUint32Property (0x741b8f is owned by lane 261219bc).
//   cTSWinPieMenu: 0x5c80ff Create, 0x5c7668 ctor, 0x5c7877 dtor, 0x5c7986 DeletingDestructor,
//     0x5c8b96 QueryInterface (thunk 0x5c8bce), 0x5c8058 DoMessage, 0x5c8434 Activate, 0x5c9023 Teardown,
//     folded 0x1477b0 ContainsScreenPoint (+0 slot 77), 0x5c88c0 RouteMouseMessage, 0x5c83ce Draw,
//     0x5c8148 OnKeyDown, 0x5c816c OnMouseDown, 0x5c818d OnMouseDownR, 0x5c819c OnMouseUp, 0x5c82af OnTick,
//     0x5c7ccf DoModal, 0x5c8bed SetCenter, 0x5c79a8 AddItem, 0x5c8c00 SetPerson, 0x5c8f93 SetHeadSize,
//     0x5c8f7a SetHeadCenter, 0x5c8fbb SetCenterItem, 0x5c80f0 SetAnimateHead, 0x5c8fac SetIsMoreSubMenu,
//     folded 0x5c8be0 SetNestDepth (+248 slot 12), plus internal helpers 0x5c7c8a CollectLeafItems,
//     0x5c88ac IsDisabledItemId, 0x5c9108 PlayIdleAnim, 0x5c929e IsPointInItemWindow,
//     0x5c92e7 CreateCenterItemWindow, 0x5c944c SetItemPartImage, 0x5c9547 CreateItemWindow,
//     0x5ca267 ComputeAngleStep, 0x5ca29e PositionItem, 0x5ca38a EndModalWithMessage, 0x5ca399 FitOnScreen,
//     0x5ca4b1 GetHeadWindow, 0x5ca4d6 UnhighlightItem, 0x5ca658 LayoutItems, 0x5caaec LayoutItemWindow,
//     0x5cac80 HighlightItem, 0x5cae56 CreateSubMenu, PieMenuItem 0x5c7595/0x5c7620, and
//     cPieMenuItemWinProc 0x5c80d9, 0x5c80a4, 0x5c7967.
//
// Narrowings (docs/verification.md):
//   - Constructor tests skip comparing uninitialised fields (cTSWinPieMenu mFontId/mTextColor*/mUnidentified21C/22C;
//     ours zero-initialises them: DEVIATION(init)).
//   - cTSToolTipManager::DoMessage omits a dead WinMgr()->GetCursorPos() read whose results are discarded
//     (DEVIATION(dead)); ToolTipFixture does not log pure getter GetCursorPos.
//   - cTSWinPieMenu::cTSWinPieMenu seeds cRZRandom from UINT32_MAX; tests stand in 0x1b8bc8 / cRZRandom::Construct
//     with a deterministic seed so both sides observe identical RNG state.
//   - cTSWinPieMenu::LayoutItems/ComputeAngleStep/SetPerson/PlayIdleAnim omit dead/redundant pure getter calls
//     (GetScreenAreaPtr, unused property lookup, duplicate GetPersonData(0x54, 1)); test fakes do not log pure getters.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZWinText.h"
#include "misc/Quaternion.h"
#include "misc/SmallVirtuals.h"
#include "rz/MiscHelpersA.h"
#include "rz/cRZCallbackTimer.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "rz/StaticGetters.h"
#include "rz/cRZVariant.h"
#include "simantics/cTSInteraction.h"
#include "ts/cTSString.h"
#include "ui/GZWinHelpers.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSToolTipManager.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIScriptServiceRefs.h"
#include "ui/cTSWinPieMenu.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <list>
#include <map>
#include <new>
#include <set>
#include <string>
#include <vector>

namespace {

const vtpair::Entry kToolTipPieMenuVtPairs[] = {
    {"cTSToolTipManager", cTSToolTipManager::kVTable, &cTSToolTipManager::OwnVTable},
    {"cTSWinPieMenu", cTSWinPieMenu::kVTable, &cTSWinPieMenu::OwnVTable},
    {"cTSWinPieMenu+248", cTSWinPieMenu::kFaceVTable, &cTSWinPieMenu::OwnFaceVTable},
    {"cPieMenuItemWinProc", cPieMenuItemWinProc::kVTable, &cPieMenuItemWinProc::OwnVTable},
};
REGISTER_VT_PAIRS(kToolTipPieMenuVtPairs);

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

constexpr uint32_t kCellFramework = 0x10c9378;
constexpr uint32_t kCellGlobals = 0x10cc288;
constexpr uint32_t kCellToolbar = 0x10cc28c;
constexpr uint32_t kCellMsgServer = 0x10f5198;
constexpr uint32_t kCellWinMgr = 0x10f51ac;
constexpr uint32_t kCellWinCtrlMgr = 0x10f51b0;
constexpr uint32_t kCellSoundProbe = 0x10f51b4;

cIGZCOM *gStandCom = nullptr;
cIGZCOM *__cdecl StandGZCOM() { return gStandCom; }

struct ClockSeedGuard {
    uint32_t (*saved)(int, uint32_t);
    static uint32_t Fixed(int, uint32_t) { return 0x12345678u; }
    ClockSeedGuard() : saved(gRZRandomClockSeedOverride) { gRZRandomClockSeedOverride = &Fixed; }
    ~ClockSeedGuard() { gRZRandomClockSeedOverride = saved; }
};

void WireWinMgrBase(Fake &wm)
{
    static Fake sCursorMgr("cursorMgr");
    static bool sCursorInit = false;
    if (!sCursorInit) {
        sCursorInit = true;
        sCursorMgr.On(9, 1, [](void *, const uint32_t *) { return 0u; });
        sCursorMgr.On(10, 1, [](void *, const uint32_t *) { return 0u; });
    }
    wm.On(18, 1, [](void *, const uint32_t *) { return 0u; }); // RegisterWindow
    wm.On(19, 1, [](void *, const uint32_t *) { return 0u; }); // UnregisterWindow
    wm.On(20, 1, [](void *, const uint32_t *) { return 0u; }); // OnWindowRemoved
    wm.On(22, 1, [](void *, const uint32_t *) { return 1u; }); // IsWindowRegistered
    wm.On(24, 1, [](void *, const uint32_t *) { return 0u; }); // SetMouseOverWindow
    wm.On(25, 0, [](void *, const uint32_t *) { return 0u; }); // GetMouseOverWindow
    wm.On(27, 1, [](void *, const uint32_t *) { return 0u; }); // AddTimerWindow
    wm.On(28, 1, [](void *, const uint32_t *) { return 0u; }); // RemoveTimerWindow
    wm.On(29, 0, [](void *, const uint32_t *) { return 0u; }); // GetCapture
    wm.On(30, 1, [](void *, const uint32_t *) { return 0u; }); // SetCapture
    wm.On(31, 1, [](void *, const uint32_t *) { return 0u; }); // ReleaseCapture
    wm.On(33, 0, [](void *, const uint32_t *) { return U(sCursorMgr.get()); }); // GetCursorManager
    wm.On(37, 0, [](void *, const uint32_t *) { return 0u; }); // GetFocus
    wm.On(38, 1, [](void *, const uint32_t *) { return 0u; }); // SetFocus
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

template <typename R, typename... A>
R CallVSlot(void *obj, unsigned slot, A... args)
{
    void *const *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return reinterpret_cast<R(__thiscall *)(void *, A...)>(vt[slot])(obj, args...);
}

void WriteOutPtr(uint32_t addr, void *val)
{
    std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(addr)), &val, sizeof(val));
}

std::string Dec(int32_t v)
{
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%d", v);
    return buf;
}

std::string StrOf(uint32_t addr)
{
    if (!addr) return "<null>";
    auto *const s = reinterpret_cast<const cIGZString *>(static_cast<uintptr_t>(addr));
    const char *p = s->ToChar();
    return p ? std::string(p) : std::string("<empty>");
}

bool SameLogs(difftest::Context &ctx, const std::vector<std::string> &a, const std::vector<std::string> &b,
              const char *tag)
{
    if (a == b) return true;
    const size_t n = a.size() < b.size() ? a.size() : b.size();
    for (size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) {
            ctx.Fail("%s: log[%zu] orig='%s' ours='%s'", tag, i, a[i].c_str(), b[i].c_str());
            return false;
        }
    }
    ctx.Fail("%s: log size orig=%zu ours=%zu (extra: '%s')", tag, a.size(), b.size(),
             (a.size() > b.size() ? a[n] : b[n]).c_str());
    return false;
}

struct DefaultCbServiceGuard {
    void *saved = nullptr;
    static uint32_t __fastcall NoopRelease(void *, void *) { return 0; }
    void *vt[4] = {nullptr, nullptr, reinterpret_cast<void *>(&NoopRelease), nullptr};
    DefaultCbServiceGuard()
    {
        std::memcpy(&saved, GameAddress<void>(cRZCallbackTimer::kDefaultServiceRva), sizeof(void *));
        void *vtPtr = vt;
        std::memcpy(GameAddress<void>(cRZCallbackTimer::kDefaultServiceRva), &vtPtr, sizeof(void *));
    }
    ~DefaultCbServiceGuard()
    {
        std::memcpy(GameAddress<void>(cRZCallbackTimer::kDefaultServiceRva), &saved, sizeof(void *));
    }
};

struct TimerGlobalsGuard {
    uint8_t savedSet[sizeof(std::set<const cRZCallbackTimer *>)]{};
    uint8_t savedLock[sizeof(cRZCriticalSection)]{};
    TimerGlobalsGuard()
    {
        std::memcpy(savedSet, GameAddress<void>(cRZCallbackTimer::kLiveSetRva), sizeof(savedSet));
        std::memcpy(savedLock, GameAddress<void>(cRZCallbackTimer::kLiveLockRva), sizeof(savedLock));
        ::new (GameAddress<void>(cRZCallbackTimer::kLiveSetRva)) std::set<const cRZCallbackTimer *>();
        GameAddress<cRZCriticalSection>(cRZCallbackTimer::kLiveLockRva)->Construct();
    }
    ~TimerGlobalsGuard()
    {
        GameAddress<cRZCriticalSection>(cRZCallbackTimer::kLiveLockRva)->Destruct();
        std::destroy_at(GameAddress<std::set<const cRZCallbackTimer *>>(cRZCallbackTimer::kLiveSetRva));
        std::memcpy(GameAddress<void>(cRZCallbackTimer::kLiveLockRva), savedLock, sizeof(savedLock));
        std::memcpy(GameAddress<void>(cRZCallbackTimer::kLiveSetRva), savedSet, sizeof(savedSet));
    }
};

// Deterministic cRZRandom::Construct stand-in for cTSWinPieMenu ctor.
cRZRandom *__fastcall StandRandomConstruct(cRZRandom *self, void *, uint32_t seed)
{
    self->mIntegerSeed = (seed == UINT32_MAX) ? 0x12345678u : seed;
    self->mRealSeed = static_cast<int32_t>(self->mIntegerSeed);
    self->mUnknown = 0;
    return self;
}

// ============================================================================
// Part 1: cTSToolTipManager and its helpers (0x741a0c, 0x741b1e, 0x741b8f, 0xb6e230)
// ============================================================================

struct HelperFakeWin {
    Fake win;
    uint32_t id = 0;
    cGZRect area{0, 0, 100, 20};
    cGZRect screenArea{0, 0, 100, 20};
    int32_t offsetX = 0;
    int32_t offsetY = 0;
    cRZString caption;
    bool visible = false;
    std::map<uint32_t, HelperFakeWin *> children;
    std::vector<HelperFakeWin *> visitList;
    Fake *textFace = nullptr;
    Fake *existingVariant = nullptr;
    bool setPropOk = true;
    HelperFakeWin *findInTreeTarget = nullptr;

    explicit HelperFakeWin(const char *label) : win(label)
    {
        uiworld::CountRefs(win);
        win.On(0, 2, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".QI(" + Hex(a[0]) + ")");
            if (a[0] == cIGZWinText::kIID && textFace) {
                WriteOutPtr(a[1], textFace->get());
                return 1u;
            }
            return 0u;
        });
        win.On(19, 1, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".InsertChild(" + std::string(a[0] ? "nonnull" : "null") + ")");
            return 1u;
        });
        win.On(21, 1, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".DestroyWindow(" + std::string(a[0] ? "nonnull" : "null") + ")");
            return 1u;
        });
        win.On(28, 0, [this](void *, const uint32_t *) {
            Log(win.obj.label + ".BringToFront");
            return 1u;
        });
        win.On(37, 3, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".VisitChildren(" + Hex(a[0]) + ")");
            auto visitor = reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, void *)>(
                static_cast<uintptr_t>(a[1]));
            for (HelperFakeWin *c : visitList) {
                visitor(win.get(), c->id, c->win.get(), reinterpret_cast<void *>(static_cast<uintptr_t>(a[2])));
            }
            return 1u;
        });
        win.On(39, 1, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".GetChildRec(" + Hex(a[0]) + ")");
            auto it = children.find(a[0]);
            return it != children.end() ? U(it->second->win.get()) : 0u;
        });
        win.On(41, 1, [this](void *, const uint32_t *a) {
            auto *filter = reinterpret_cast<cTSAnchorFilter *>(static_cast<uintptr_t>(a[0]));
            Log(win.obj.label + ".FindInTree(" + Hex(static_cast<uint32_t>(filter->mType)) + ")");
            return findInTreeTarget ? U(findInTreeTarget->win.get()) : 0u;
        });
        win.On(49, 0, [this](void *, const uint32_t *) {
            Log(win.obj.label + ".GetWidth");
            return static_cast<uint32_t>(area.right - area.left);
        });
        win.On(50, 0, [this](void *, const uint32_t *) {
            Log(win.obj.label + ".GetHeight");
            return static_cast<uint32_t>(area.bottom - area.top);
        });
        win.On(51, 0, [this](void *, const uint32_t *) {
            Log(win.obj.label + ".GetLeft");
            return static_cast<uint32_t>(area.left);
        });
        win.On(52, 0, [this](void *, const uint32_t *) {
            Log(win.obj.label + ".GetTop");
            return static_cast<uint32_t>(area.top);
        });
        win.On(53, 0, [this](void *, const uint32_t *) {
            Log(win.obj.label + ".GetRight");
            return static_cast<uint32_t>(area.right);
        });
        win.On(54, 0, [this](void *, const uint32_t *) {
            Log(win.obj.label + ".GetBottom");
            return static_cast<uint32_t>(area.bottom);
        });
        win.On(55, 1, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".GetArea");
            std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(a[0])), &area, sizeof(area));
            return 0u;
        });
        win.On(58, 1, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".GetScreenArea");
            std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(a[0])), &screenArea, sizeof(screenArea));
            return 0u;
        });
        win.On(63, 1, [this](void *, const uint32_t *a) {
            cGZRect r{};
            std::memcpy(&r, reinterpret_cast<const void *>(static_cast<uintptr_t>(a[0])), sizeof(r));
            area = r;
            Log(win.obj.label + ".SetAreaRect(" + Dec(r.left) + "," + Dec(r.top) + "," + Dec(r.right) + "," +
                Dec(r.bottom) + ")");
            return 0u;
        });
        win.On(64, 4, [this](void *, const uint32_t *a) {
            area = {static_cast<int32_t>(a[0]), static_cast<int32_t>(a[1]), static_cast<int32_t>(a[2]),
                    static_cast<int32_t>(a[3])};
            Log(win.obj.label + ".SetArea(" + Dec(area.left) + "," + Dec(area.top) + "," + Dec(area.right) + "," +
                Dec(area.bottom) + ")");
            return 0u;
        });
        win.On(66, 2, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".MoveTo(" + Dec(static_cast<int32_t>(a[0])) + "," + Dec(static_cast<int32_t>(a[1])) +
                ")");
            return 0u;
        });
        win.On(67, 2, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".MoveBy(" + Dec(static_cast<int32_t>(a[0])) + "," + Dec(static_cast<int32_t>(a[1])) +
                ")");
            return 0u;
        });
        win.On(75, 2, [this](void *, const uint32_t *a) {
            auto *px = reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[0]));
            auto *py = reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[1]));
            *px += offsetX;
            *py += offsetY;
            Log(win.obj.label + ".AddOffset(" + Dec(*px) + "," + Dec(*py) + ")");
            return 0u;
        });
        win.On(78, 0, [this](void *, const uint32_t *) { return id; });
        win.On(82, 1, [](void *, const uint32_t *) { return 0u; }); // GetFlag
        win.On(83, 2, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".SetFlag(" + Hex(a[0]) + "," + Dec(static_cast<int32_t>(a[1] & 0xff)) + ")");
            return 1u;
        });
        win.On(84, 1, [this](void *, const uint32_t *a) {
            visible = (a[0] & 0xff) != 0;
            Log(win.obj.label + ".SetVisible(" + Dec(visible ? 1 : 0) + ")");
            return 0u;
        });
        win.On(85, 0, [this](void *, const uint32_t *) {
            visible = false;
            Log(win.obj.label + ".Hide");
            return 0u;
        });
        win.On(86, 0, [this](void *, const uint32_t *) {
            Log(win.obj.label + ".IsVisible");
            return visible ? 1u : 0u;
        });
        win.On(89, 0, [this](void *, const uint32_t *) { return U(&caption); });
        win.On(90, 1, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".SetCaption(" + StrOf(a[0]) + ")");
            return 1u;
        });
        win.On(105, 0, [this](void *, const uint32_t *) {
            Log(win.obj.label + ".Invalidate");
            return 0u;
        });
        win.On(126, 2, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".GetProperty(" + Hex(a[0]) + ")");
            if (existingVariant) {
                WriteOutPtr(a[1], existingVariant->get());
                return 1u;
            }
            return 0u;
        });
        win.On(127, 2, [this](void *, const uint32_t *a) {
            auto *v = reinterpret_cast<ifaces::cIGZVariant *>(static_cast<uintptr_t>(a[1]));
            uint32_t val = 0;
            if (v) {
                if (existingVariant && a[1] == U(existingVariant->get())) {
                    val = 0xeeeeeeeeu;
                } else {
                    val = reinterpret_cast<cRZVariant *>(v)->ValUint32();
                }
            }
            Log(win.obj.label + ".SetProperty(" + Hex(a[0]) + "," + Hex(val) + ")");
            return setPropOk ? 1u : 0u;
        });
    }
};

// ============================================================================
// ToolTip_Helpers: 0xb6e230, 0x741a0c, 0x741b1e, 0x741b8f
// ============================================================================
DIFF_TEST(ToolTip_Helpers, 0x741a0c)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    uiworld::Cells cells(ctx);

    // 1. SetWindowUint32Property (0xb6e230)
    for (int mode = 0; mode < 4; ++mode) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            HelperFakeWin w("win");
            Fake var("var");
            uiworld::CountRefs(var);
            var.On(27, 1, [](void *, const uint32_t *a) {
                Log("var.SetUint32(" + Hex(a[0]) + ")");
                return 0u;
            });
            w.existingVariant = (mode == 2) ? &var : nullptr;
            w.setPropOk = (mode != 3);
            cIGZWin *argWin = (mode == 0) ? nullptr : reinterpret_cast<cIGZWin *>(w.win.get());
            const bool ret = side == 0
                ? ctx.Original<bool(__cdecl *)(cIGZWin *, uint32_t, uint32_t)>(0xb6e230)(argWin, 0x300d422u, 0x42u)
                : SetWindowUint32Property(argWin, 0x300d422u, 0x42u);
            Log("ret=" + Dec(ret ? 1 : 0));
            logs[side] = gLog;
        }
        if (!SameLogs(ctx, logs[0], logs[1], "SetWindowUint32Property")) return;
    }

    // 2. FitTextAndShiftSiblings (0x741a0c) + ShiftSiblingCallback (0x741b1e)
    for (int scenario = 0; scenario < 3; ++scenario) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            HelperFakeWin container("container");
            container.area = {10, 20, 210, 120};
            HelperFakeWin textWin("textWin");
            textWin.area = {20, 30, 120, 50};
            Fake textFace("textFace");
            uiworld::CountRefs(textFace);
            textFace.On(3, 0, [&textWin](void *, const uint32_t *) { return U(textWin.win.get()); });
            textFace.On(5, 2, [&textWin, scenario](void *, const uint32_t *a) {
                Log("text.SizeToText(" + Dec(a[0] & 0xff) + "," + Dec(a[1] & 0xff) + ")");
                if (scenario == 1) textWin.area.bottom = 40; // shrank
                else textWin.area.bottom = 75;               // grew by +25
                return 1u;
            });
            textWin.textFace = (scenario == 0) ? nullptr : &textFace;

            HelperFakeWin sAbove("sAbove"), sLeft("sLeft"), sLeftAnchor("sLeftAnchor"), sRight("sRight"),
                sRightAnchor("sRightAnchor"), sOverlap("sOverlap");
            sAbove.id = 1;
            sAbove.area = {30, 50, 100, 60}; // exact boundary: top == origRect.bottom (50)
            sLeft.id = 2;
            sLeft.area = {0, 60, 20, 80}; // right <= 20
            sLeftAnchor.id = 0xaaaau;
            sLeftAnchor.area = {0, 60, 20, 80}; // right <= 20, anchor id!
            sRight.id = 3;
            sRight.area = {120, 60, 180, 80}; // left >= 120
            sRightAnchor.id = 0xaaaau;
            sRightAnchor.area = {120, 60, 180, 80}; // left >= 120, anchor id!
            sOverlap.id = 4;
            sOverlap.area = {40, 65, 110, 85}; // overlaps horizontally, below
            container.visitList = {&sAbove, &sLeft, &sLeftAnchor, &sRight, &sRightAnchor, &sOverlap};

            if (side == 0) {
                ctx.Original<void(__cdecl *)(cIGZWin *, cIGZWin *)>(0x741a0c)(
                    reinterpret_cast<cIGZWin *>(container.win.get()),
                    reinterpret_cast<cIGZWin *>(textWin.win.get()));
            } else {
                FitTextAndShiftSiblings(reinterpret_cast<cIGZWin *>(container.win.get()),
                                        reinterpret_cast<cIGZWin *>(textWin.win.get()));
            }
            logs[side] = gLog;
        }
        if (!SameLogs(ctx, logs[0], logs[1], "FitTextAndShiftSiblings")) return;
    }
}

struct ToolTipFixture;
ToolTipFixture *gTT = nullptr;

// 6-argument trampoline for cIGZFont::FitRect (slot 46), since cfx::Fake::On supports arity 0..5.
bool __fastcall FontFitRectTramp(void *self, void *, const void *, uint32_t len, cGZRect *r, int32_t, int32_t,
                                 int32_t);

// ============================================================================
// Shared ToolTipManager world
// ============================================================================
struct ToolTipFixture {
    Fake com{"com"}, winMgr{"winMgr"}, msgServer{"msgServer"}, ctrlMgr{"ctrlMgr"};
    Fake callout{"callout"}, panelGen{"panelGen"}, leftBmp{"leftBmp"}, rightBmp{"rightBmp"};
    Fake titleText{"titleText"}, bodyText{"bodyText"}, fontTitle{"fontTitle"}, fontBody{"fontBody"};
    Fake imgBg{"imgBg"}, imgPanel{"imgPanel"}, imgLeft{"imgLeft"}, imgRight{"imgRight"};
    Fake scriptSet{"scriptSet"}, customBmp1{"customBmp1"}, customBmp2{"customBmp2"};
    HelperFakeWin mainWin{"mainWin"}, calloutWin{"calloutWin"}, panelWin{"panelWin"};
    HelperFakeWin leftWin{"leftWin"}, rightWin{"rightWin"}, titleWin{"titleWin"}, bodyWin{"bodyWin"};
    HelperFakeWin ucpBar{"ucpBar"}, ucpChild{"ucpChild"};
    HelperFakeWin scriptRoot{"scriptRoot"}, scriptA1{"scriptA1"}, scriptA2{"scriptA2"}, scriptA3{"scriptA3"};
    HelperFakeWin scriptB4{"scriptB4"}, scriptB5{"scriptB5"};
    Fake scriptTextA1{"scriptTextA1"}, scriptTextA2{"scriptTextA2"}, scriptTextA3{"scriptTextA3"};

    bool loadBgOk = true;
    bool loadPanelBgOk = true;
    bool loadLeftOk = true;
    bool loadRightOk = true;
    bool loadScriptOk = true;
    bool hasTitleFont = true;
    bool hasBodyFont = true;
    bool hasScriptRoot = true;
    bool hasScriptA1 = true;
    bool hasScriptA2 = true;
    bool hasScriptA3 = true;
    bool hasScriptB4 = true;
    bool hasScriptB5 = true;
    bool b4IsBmp = true;
    bool b5IsBmp = true;
    bool hasUcpBar = true;
    bool hasUcpChild = true;
    int32_t titleFitW = 80, titleFitH = 16;
    int32_t bodyFitW = 120, bodyFitH = 30;
    int32_t leftImgW = 24, leftImgH = 24;
    int32_t rightImgW = 20, rightImgH = 40;
    int32_t cursorX = 123, cursorY = 456;

    ToolTipFixture()
    {
        for (Fake *f : {&com, &winMgr, &msgServer, &ctrlMgr, &callout, &panelGen, &leftBmp, &rightBmp, &titleText,
                        &bodyText, &fontTitle, &fontBody, &imgBg, &imgPanel, &imgLeft, &imgRight, &scriptSet,
                        &customBmp1, &customBmp2, &scriptTextA1, &scriptTextA2, &scriptTextA3}) {
            uiworld::CountRefs(*f);
        }

        mainWin.area = {0, 0, 1024, 768};
        ucpBar.screenArea = {100, 600, 900, 768};
        ucpChild.screenArea = {200, 650, 800, 740};
        panelWin.area = {0, 0, 200, 80};
        scriptRoot.area = {0, 0, 220, 100};
        scriptA1.area = {10, 10, 180, 26};
        scriptA2.area = {10, 30, 180, 50};
        scriptA3.area = {10, 55, 180, 70};

        winMgr.On(3, 0, [this](void *, const uint32_t *) { return U(mainWin.win.get()); });
        winMgr.On(34, 2, [this](void *, const uint32_t *a) {
            *reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[0])) = cursorX;
            *reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[1])) = cursorY;
            return 0u;
        });

        msgServer.On(4, 2, [](void *, const uint32_t *a) {
            auto *m = reinterpret_cast<const cGZMessage *>(static_cast<uintptr_t>(a[0]));
            Log("msg.Post(" + Hex(m->mId) + "," + Dec(a[1] & 0xff) + ")");
            return 1u;
        });
        msgServer.On(5, 2, [](void *, const uint32_t *a) {
            Log("msg.AddNotif(" + Hex(a[1]) + ")");
            return 1u;
        });
        msgServer.On(6, 2, [](void *, const uint32_t *a) {
            Log("msg.RemNotif(" + Hex(a[1]) + ")");
            return 1u;
        });

        com.On(3, 3, [this](void *, const uint32_t *a) {
            Log("COM.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (a[0] == cTSWinCalloutBox::kClassId) {
                WriteOutPtr(a[2], callout.get());
                return 1u;
            }
            if (a[0] == cIGZWinGen::kClassID) {
                WriteOutPtr(a[2], panelGen.get());
                return 1u;
            }
            return 0u;
        });

        callout.On(3, 0, [this](void *, const uint32_t *) { return U(calloutWin.win.get()); });
        callout.On(4, 3, [](void *, const uint32_t *a) {
            Log("callout.SetBg(" + std::string(a[0] ? "img" : "null") + "," + Dec(a[1]) + "," + Dec(a[2]) + ")");
            return 0u;
        });
        callout.On(6, 1, [](void *, const uint32_t *a) {
            Log("callout.SetTitle(" + StrOf(a[0]) + ")");
            return 0u;
        });
        callout.On(8, 1, [](void *, const uint32_t *a) {
            Log("callout.SetText(" + StrOf(a[0]) + ")");
            return 0u;
        });
        callout.On(10, 1, [](void *, const uint32_t *a) {
            Log("callout.SetTitleFont(" + Hex(a[0]) + ")");
            return 0u;
        });
        callout.On(11, 1, [](void *, const uint32_t *a) {
            Log("callout.SetTextFont(" + Hex(a[0]) + ")");
            return 0u;
        });
        callout.On(12, 1, [](void *, const uint32_t *a) {
            Log("callout.SetIcon(" + std::string(a[0] ? "img" : "null") + ")");
            return 0u;
        });
        callout.On(17, 1, [](void *, const uint32_t *a) {
            auto *pt = reinterpret_cast<const cGZPoint *>(static_cast<uintptr_t>(a[0]));
            Log("callout.SetAnchor(" + Dec(pt->x) + "," + Dec(pt->y) + ")");
            return 0u;
        });
        callout.On(19, 1, [](void *, const uint32_t *a) {
            auto *r = reinterpret_cast<const cGZRect *>(static_cast<uintptr_t>(a[0]));
            Log("callout.SetAnchorOff(" + Dec(r->left) + "," + Dec(r->top) + "," + Dec(r->right) + "," +
                Dec(r->bottom) + ")");
            return 0u;
        });
        callout.On(21, 1, [](void *, const uint32_t *a) {
            auto *r = reinterpret_cast<const cGZRect *>(static_cast<uintptr_t>(a[0]));
            Log("callout.SetBounds(" + Dec(r->left) + "," + Dec(r->top) + "," + Dec(r->right) + "," +
                Dec(r->bottom) + ")");
            return 0u;
        });

        panelGen.On(3, 0, [this](void *, const uint32_t *) { return U(panelWin.win.get()); });
        panelGen.On(6, 2, [](void *, const uint32_t *a) {
            Log("panel.SetGenFlag(" + Hex(a[0]) + "," + Dec(a[1] & 0xff) + ")");
            return 1u;
        });
        panelGen.On(13, 2, [](void *, const uint32_t *a) {
            Log("panel.SetBackImage(" + Dec(a[0]) + "," + std::string(a[1] ? "img" : "null") + ")");
            return 1u;
        });

        auto wireText = [](Fake &t, HelperFakeWin &w, const char *name) {
            t.On(3, 0, [&w](void *, const uint32_t *) { return U(w.win.get()); });
            t.On(4, 1, [name](void *, const uint32_t *a) {
                Log(std::string(name) + ".SetCaption(" + StrOf(a[0]) + ")");
                return 1u;
            });
            t.On(7, 2, [name](void *, const uint32_t *a) {
                Log(std::string(name) + ".SetStyle(" + Hex(a[0]) + "," + Dec(a[1] & 0xff) + ")");
                return 1u;
            });
            t.On(8, 2, [name](void *, const uint32_t *a) {
                Log(std::string(name) + ".SetColorRGB(" + Dec(a[0]) + "," + Hex(a[1]) + ")");
                return 1u;
            });
            t.On(18, 1, [name](void *, const uint32_t *a) {
                Log(std::string(name) + ".SetFont(" + std::string(a[0] ? "font" : "null") + ")");
                return 1u;
            });
            t.On(19, 1, [name](void *, const uint32_t *a) {
                Log(std::string(name) + ".SetFontID(" + Hex(a[0]) + ")");
                return 1u;
            });
            t.On(21, 1, [name](void *, const uint32_t *a) {
                Log(std::string(name) + ".SetAlign(" + Dec(a[0]) + ")");
                return 1u;
            });
        };
        wireText(titleText, titleWin, "titleText");
        wireText(bodyText, bodyWin, "bodyText");

        auto wireBmp = [](Fake &b, HelperFakeWin &w, const char *name) {
            b.On(3, 0, [&w](void *, const uint32_t *) { return U(w.win.get()); });
            b.On(4, 1, [name](void *, const uint32_t *a) {
                Log(std::string(name) + ".SetImage(" + std::string(a[0] ? "img" : "null") + ")");
                return 0u;
            });
        };
        wireBmp(leftBmp, leftWin, "leftBmp");
        wireBmp(rightBmp, rightWin, "rightBmp");
        wireBmp(customBmp1, scriptB4, "customBmp1");
        wireBmp(customBmp2, scriptB5, "customBmp2");

        int createTextCount = 0;
        int createBmpCount = 0;
        ctrlMgr.On(5, 1, [this](void *, const uint32_t *a) {
            Log("ctrlMgr.GetFont(" + Hex(a[0]) + ")");
            if (a[0] == cTSToolTipManager::kTitleFontId) return hasTitleFont ? U(fontTitle.get()) : 0u;
            if (a[0] == cTSToolTipManager::kBodyFontId) return hasBodyFont ? U(fontBody.get()) : 0u;
            return 0u;
        });
        ctrlMgr.On(13, 2, [this, createTextCount](void *, const uint32_t *a) mutable {
            Log("ctrlMgr.CreateText(" + Hex(a[0]) + ")");
            return (createTextCount++ % 2 == 0) ? U(titleText.get()) : U(bodyText.get());
        });
        ctrlMgr.On(15, 3, [this, createBmpCount](void *, const uint32_t *a) mutable {
            Log("ctrlMgr.CreateBitmap(" + Hex(a[0]) + ")");
            return (createBmpCount++ % 2 == 0) ? U(leftBmp.get()) : U(rightBmp.get());
        });

        fontTitle.obj.table[46] = reinterpret_cast<void *>(&FontFitRectTramp);
        fontBody.obj.table[46] = reinterpret_cast<void *>(&FontFitRectTramp);

        imgLeft.On(9, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(leftImgW); });
        imgLeft.On(10, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(leftImgH); });
        imgRight.On(9, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(rightImgW); });
        imgRight.On(10, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(rightImgH); });

        scriptTextA1.On(3, 0, [this](void *, const uint32_t *) { return U(scriptA1.win.get()); });
        scriptTextA1.On(5, 2, [this](void *, const uint32_t *) {
            scriptA1.area.bottom = 36;
            return 1u;
        });
        scriptA1.textFace = &scriptTextA1;
        scriptTextA2.On(3, 0, [this](void *, const uint32_t *) { return U(scriptA2.win.get()); });
        scriptTextA2.On(5, 2, [this](void *, const uint32_t *) {
            scriptA2.area.bottom = 60;
            return 1u;
        });
        scriptA2.textFace = &scriptTextA2;
        scriptTextA3.On(3, 0, [this](void *, const uint32_t *) { return U(scriptA3.win.get()); });
        scriptTextA3.On(5, 2, [this](void *, const uint32_t *) {
            scriptA3.area.bottom = 80;
            return 1u;
        });
        scriptA3.textFace = &scriptTextA3;

        scriptB4.win.On(0, 2, [this](void *, const uint32_t *a) {
            Log("b4.QI(" + Hex(a[0]) + ")");
            if (a[0] == cIGZWinBitmap::kIID && b4IsBmp) {
                WriteOutPtr(a[1], customBmp1.get());
                return 1u;
            }
            return 0u;
        });
        scriptB5.win.On(0, 2, [this](void *, const uint32_t *a) {
            Log("b5.QI(" + Hex(a[0]) + ")");
            if (a[0] == cIGZWinBitmap::kIID && b5IsBmp) {
                WriteOutPtr(a[1], customBmp2.get());
                return 1u;
            }
            return 0u;
        });

        scriptSet.On(7, 1, [this](void *, const uint32_t *a) {
            Log("scriptSet.FindWin(" + Hex(a[0]) + ")");
            if (a[0] == 0xa1u && hasScriptA1) return U(scriptA1.win.get());
            if (a[0] == 0xa2u && hasScriptA2) return U(scriptA2.win.get());
            if (a[0] == 0xa3u && hasScriptA3) return U(scriptA3.win.get());
            if (a[0] == 0xb4u && hasScriptB4) return U(scriptB4.win.get());
            if (a[0] == 0xb5u && hasScriptB5) return U(scriptB5.win.get());
            return 0u;
        });
        scriptSet.On(8, 1, [this](void *, const uint32_t *a) {
            Log("scriptSet.GetWinAt(" + Dec(a[0]) + ")");
            return (a[0] == 0 && hasScriptRoot) ? U(scriptRoot.win.get()) : 0u;
        });
    }

    void WireUcp()
    {
        mainWin.children.clear();
        ucpBar.children.clear();
        if (hasUcpBar) {
            mainWin.children[cTSToolTipManager::kUcpBarId] = &ucpBar;
            if (hasUcpChild) ucpBar.children[cTSToolTipManager::kUcpAnchorChildId] = &ucpChild;
        }
    }
};

bool __fastcall FontFitRectTramp(void *self, void *, const void *, uint32_t len, cGZRect *r, int32_t, int32_t, int32_t)
{
    const bool isTitle = (gTT && self == gTT->fontTitle.get());
    Log(std::string(isTitle ? "fontTitle" : "fontBody") + ".FitRect(len=" + Dec(static_cast<int32_t>(len)) + ")");
    if (gTT) {
        r->right = r->left + (isTitle ? gTT->titleFitW : gTT->bodyFitW);
        r->bottom = r->top + (isTitle ? gTT->titleFitH : gTT->bodyFitH);
    }
    return true;
}

bool __cdecl StandLoadUIImage(uint32_t instanceId, uint32_t iid, void **out, uint32_t groupId)
{
    Log("LoadUIImage(" + Hex(instanceId) + "," + Hex(iid) + "," + Hex(groupId) + ")");
    if (!gTT) return false;
    if (instanceId == cTSToolTipManager::kCalloutBgInstanceId) {
        if (!gTT->loadBgOk) return false;
        *out = gTT->imgBg.get();
        return true;
    }
    if (instanceId == cTSToolTipManager::kPanelBgInstanceId) {
        if (!gTT->loadPanelBgOk) return false;
        *out = gTT->imgPanel.get();
        return true;
    }
    if (instanceId == 0x1111u) {
        if (!gTT->loadLeftOk) return false;
        *out = gTT->imgLeft.get();
        return true;
    }
    if (instanceId == 0x2222u) {
        if (!gTT->loadRightOk) return false;
        *out = gTT->imgRight.get();
        return true;
    }
    return false;
}

bool __cdecl StandLoadUIScript(uint32_t instance, cIGZUnknown *scriptArg, cIGZWinProc *, cIGZScriptableControlSet **out,
                               bool show)
{
    Log("LoadUIScript(" + Hex(instance) + "," + std::string(scriptArg ? "parent" : "null") + "," +
        Dec(show ? 1 : 0) + ")");
    if (!gTT || !gTT->loadScriptOk) {
        *out = nullptr;
        return false;
    }
    *out = reinterpret_cast<cIGZScriptableControlSet *>(gTT->scriptSet.get());
    return true;
}

// ============================================================================
// ToolTipMgr_LifecycleAndTimers: 0x7cce38, 0x7cce9f, 0x7ce093, 0x7cdb4e, 0x7ce0ba, 0x7ce1c2, 0x7ce1da, 0x7ce06f
// ============================================================================
DIFF_TEST(ToolTipMgr_LifecycleAndTimers, 0x7cce38)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    TimerGlobalsGuard timerGuard;
    uiworld::Cells cells(ctx);
    shape::StandIn comStand(0x1ae18d, &GZCOM, &StandGZCOM);
    shape::StandIn standImg(0x743877, &ui_image::LoadUIImageResource, &StandLoadUIImage);

    // 1. Timer callbacks 0x7ce1c2 / 0x7ce1da.
    {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            ToolTipFixture fx;
            cells.Set(kCellMsgServer, fx.msgServer.get());
            if (side == 0) {
                ctx.Original<void(__cdecl *)(void *)>(0x7ce1c2)(nullptr);
                ctx.Original<void(__cdecl *)(void *)>(0x7ce1da)(nullptr);
            } else {
                cTSToolTipManager::OnShowTimer(nullptr);
                cTSToolTipManager::OnHideTimer(nullptr);
            }
            logs[side] = gLog;
        }
        if (!SameLogs(ctx, logs[0], logs[1], "ToolTipMgr_Timers")) return;
    }

    // 2. Ctor, QI, AddRef, Release (count>1 and count==1), Init (all edge cases), Shutdown (all edge cases), Dtor.
    struct InitCase {
        bool haveWinMgr;
        bool haveMsgServer;
        bool loadBg;
        bool loadPanelBg;
        bool shutdownWithWinMgr;
        bool shutdownWithMsgServer;
    };
    const InitCase cases[] = {
        {false, true, true, true, true, true},
        {true, false, false, false, false, false},
        {true, true, true, true, true, true},
        {true, true, false, true, true, false},
    };
    for (const InitCase &c : cases) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            ToolTipFixture fx;
            gTT = &fx;
            fx.loadBgOk = c.loadBg;
            fx.loadPanelBgOk = c.loadPanelBg;
            cells.Set(kCellFramework, 0u);
            gStandCom = reinterpret_cast<cIGZCOM *>(fx.com.get());
            cells.Set(kCellWinMgr, c.haveWinMgr ? fx.winMgr.get() : nullptr);
            cells.Set(kCellMsgServer, c.haveMsgServer ? fx.msgServer.get() : nullptr);
            cells.Set(kCellWinCtrlMgr, fx.ctrlMgr.get());

            void *mem = ::operator new(cTSToolTipManager::kSize);
            std::memset(mem, 0, cTSToolTipManager::kSize);
            void *obj = side == 0 ? ctx.Original<void *(__thiscall *)(void *)>(0x7cce38)(mem)
                                  : static_cast<void *>(::new (mem) cTSToolTipManager());

            uint32_t vt = 0;
            std::memcpy(&vt, obj, sizeof(vt));
            if (!vtpair::IsTableOf(vt, side == 0 ? vtpair::Side::Original : vtpair::Side::Ours,
                                   cTSToolTipManager::kVTable)) {
                ctx.Fail("ToolTipMgr vtable mismatch on side %d", side);
                return;
            }

            // AddRef to 2 first so QI's Release and later Release test both non-zero and zero paths.
            Log("AddRef1=" + Dec(static_cast<int32_t>(CallVSlot<uint32_t>(obj, 1))));
            Log("AddRef2=" + Dec(static_cast<int32_t>(CallVSlot<uint32_t>(obj, 1))));

            // QueryInterface (all 3 IIDs + unknown)
            const uint32_t iids[4] = {cIGZWinToolTipMgr::kIID, cIGZMessageTarget::kIid, 1u, 0xdeadbeefu};
            for (uint32_t iid : iids) {
                void *out = nullptr;
                const bool ok = CallVSlot<bool>(obj, 0, iid, &out);
                Log("QI(" + Hex(iid) + ")=" + Dec(ok ? 1 : 0) + (out == obj ? ":self" : ":null"));
                if (ok) {
                    const uint32_t r = CallVSlot<uint32_t>(obj, 2);
                    Log("RelAfterQI=" + Dec(static_cast<int32_t>(r)));
                }
            }

            // Shutdown before Init -> true no-op.
            Log("ShutdownPre=" + Dec(CallVSlot<bool>(obj, 5) ? 1 : 0));

            // Init once, then Init again (already initialized -> no-op).
            Log("Init1=" + Dec(CallVSlot<bool>(obj, 4, static_cast<cIGZFont *>(nullptr), int8_t(4), int8_t(2)) ? 1 : 0));
            Log("Init2=" + Dec(CallVSlot<bool>(obj, 4, static_cast<cIGZFont *>(nullptr), int8_t(4), int8_t(2)) ? 1 : 0));

            auto *asMgr = static_cast<cTSToolTipManager *>(obj);
            Log("inited=" + Dec(asMgr->mInitialized ? 1 : 0));
            Log("showPeriod=" + Dec(static_cast<int32_t>(asMgr->mShowTimer.mPeriod)));
            Log("hidePeriod=" + Dec(static_cast<int32_t>(asMgr->mHideTimer.mPeriod)));

            cells.Set(kCellWinMgr, c.shutdownWithWinMgr ? fx.winMgr.get() : nullptr);
            cells.Set(kCellMsgServer, c.shutdownWithMsgServer ? fx.msgServer.get() : nullptr);
            Log("Shutdown=" + Dec(CallVSlot<bool>(obj, 5) ? 1 : 0));
            Log("initedPost=" + Dec(asMgr->mInitialized ? 1 : 0));

            Log("Rel1=" + Dec(static_cast<int32_t>(CallVSlot<uint32_t>(obj, 2))));
            Log("Rel2=" + Dec(static_cast<int32_t>(CallVSlot<uint32_t>(obj, 2))));
            logs[side] = gLog;
            gTT = nullptr;
            gStandCom = nullptr;
        }
        if (!SameLogs(ctx, logs[0], logs[1], "ToolTipMgr_Lifecycle")) return;
    }
}

// ============================================================================
// ToolTipMgr_DoMessage: 0x7ccf7c (modes 0, 1, 2, show/hide/timer/unknown)
// ============================================================================
DIFF_TEST(ToolTipMgr_DoMessage, 0x7ccf7c)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    TimerGlobalsGuard timerGuard;
    uiworld::Cells cells(ctx);
    shape::StandIn comStand(0x1ae18d, &GZCOM, &StandGZCOM);
    shape::StandIn standImg(0x743877, &ui_image::LoadUIImageResource, &StandLoadUIImage);
    shape::StandIn standScript(0xb41b50, &LoadUIScript, &StandLoadUIScript);

    // Fake callback service + thread via kCellFramework so StartOnce/Stop don't touch real threads.
    DefaultCbServiceGuard defaultCbGuard;
    Fake fw("fw"), cbSysSvc("cbSysSvc"), cbThread("cbThread");
    auto cbSysSvcRef = uiworld::CountRefs(cbSysSvc);
    uiworld::CountRefs(cbThread);
    fw.On(5, 3, [&cbSysSvc, cbSysSvcRef](void *, const uint32_t *a) {
        if (a[0] == cRZCallbackTimer::kServiceIid && a[1] == cRZCallbackTimer::kServiceClsid) {
            cbSysSvcRef->Bump();
            WriteOutPtr(a[2], cbSysSvc.get());
            return 1u;
        }
        return 0u;
    });
    cbSysSvc.On(3, 0, [&cbThread](void *, const uint32_t *) { return U(cbThread.get()); });
    cbThread.On(3, 5, [](void *, const uint32_t *a) {
        Log("cbThread.Add(" + Dec(a[2]) + "," + Dec(a[3]) + ")");
        return 7u;
    });
    cbThread.On(4, 1, [](void *, const uint32_t *a) {
        Log("cbThread.Rem(" + Dec(a[0]) + ")");
        return 1u;
    });

    struct MsgCase {
        const char *name;
        uint32_t msgId;
        const char *text; // nullptr for null req->text
        uint32_t flags;
        bool loadScriptOk;
        bool hasUcpBar;
        bool hasUcpChild;
        bool hasTitleFont;
        bool hasBodyFont;
        int32_t bodyFitH;
        int32_t leftImgH;
        int32_t rightImgH;
        bool showTwice;
    };
    const MsgCase cases[] = {
        {"nullText", cTSToolTipManager::kMsgShow, nullptr, 0, true, true, true, true, true, 30, 24, 40, false},
        {"mode0_basic", cTSToolTipManager::kMsgShow, "Title|Body", 0, true, true, true, true, true, 30, 24, 40, false},
        {"mode0_icon_nohide", cTSToolTipManager::kMsgUpdate, "Title|Body|1111", 2, true, true, true, true, true, 30, 24,
         40, true},
        {"mode1_full", cTSToolTipManager::kMsgShow, "Title|Body|1111|2222|L", 0, true, true, true, true, true, 30, 24,
         60, false},
        {"mode1_titleOnly", cTSToolTipManager::kMsgShow, "OnlyTitle||0|0|L", 0, true, true, false, true, false, 0, 24,
         24, false},
        {"mode1_bodyOnly", cTSToolTipManager::kMsgShow, "|OnlyBody|1111|0|L", 0, true, false, false, false, true, 20,
         50, 10, true},
        {"mode1_empty", cTSToolTipManager::kMsgShow, "||0|0|L", 0, true, true, true, true, true, 0, 10, 10, false},
        {"mode2_4pipes", cTSToolTipManager::kMsgShow, "T|B|1111|2222|cafe", 0, true, true, true, true, true, 30, 24, 40,
         false},
        {"mode2_5pipes", cTSToolTipManager::kMsgShow, "T|B|Extra|1111|2222|cafe", 0, true, true, true, true, true, 30,
         24, 40, false},
        {"mode2_loadFail", cTSToolTipManager::kMsgShow, "T|B|0|0|cafe", 0, false, true, true, true, true, 30, 24, 40,
         false},
    };

    for (const MsgCase &c : cases) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            ToolTipFixture fx;
            gTT = &fx;
            fx.loadScriptOk = c.loadScriptOk;
            fx.hasUcpBar = c.hasUcpBar;
            fx.hasUcpChild = c.hasUcpChild;
            fx.hasTitleFont = c.hasTitleFont;
            fx.hasBodyFont = c.hasBodyFont;
            fx.bodyFitH = c.bodyFitH;
            fx.leftImgH = c.leftImgH;
            fx.rightImgH = c.rightImgH;
            fx.WireUcp();
            cells.Set(kCellFramework, fw.get());
            gStandCom = reinterpret_cast<cIGZCOM *>(fx.com.get());
            cells.Set(kCellWinMgr, fx.winMgr.get());
            cells.Set(kCellMsgServer, fx.msgServer.get());
            cells.Set(kCellWinCtrlMgr, fx.ctrlMgr.get());

            void *mem = ::operator new(cTSToolTipManager::kSize);
            std::memset(mem, 0, cTSToolTipManager::kSize);
            void *obj = side == 0 ? ctx.Original<void *(__thiscall *)(void *)>(0x7cce38)(mem)
                                  : static_cast<void *>(::new (mem) cTSToolTipManager());
            CallVSlot<uint32_t>(obj, 1); // AddRef
            CallVSlot<bool>(obj, 4, static_cast<cIGZFont *>(nullptr), int8_t(4), int8_t(2));
            gLog.clear(); // Compare DoMessage logs cleanly.

            // Unknown message -> false.
            cGZMessage unk{0x12345678u, 0, 0, 0};
            Log("unk=" + Dec(CallVSlot<bool>(obj, 3, &unk) ? 1 : 0));

            // Show timer while !mPendingShow -> no-op, returns true.
            cGZMessage showTimer{cTSToolTipManager::kMsgShowTimer, 0, 0, 0};
            Log("timerIdle=" + Dec(CallVSlot<bool>(obj, 3, &showTimer) ? 1 : 0));

            GZWinTooltipRequest req{};
            req.flags = c.flags;
            req.area[0] = 100;
            req.area[1] = 200;
            req.area[2] = 160;
            req.area[3] = 240;
            cRZString textStr(c.text ? c.text : "");
            req.text = c.text ? &textStr : nullptr;

            cGZMessage showMsg{};
            showMsg.mId = c.msgId;
            showMsg.mData1Ptr = &req;
            Log("show=" + Dec(CallVSlot<bool>(obj, 3, &showMsg) ? 1 : 0) + " id=" + Dec(static_cast<int32_t>(req.id)));

            // Fire show timer (once, and optionally twice to test already-visible path).
            Log("fire1=" + Dec(CallVSlot<bool>(obj, 3, &showTimer) ? 1 : 0));
            if (c.showTwice) Log("fire2=" + Dec(CallVSlot<bool>(obj, 3, &showTimer) ? 1 : 0));

            // Hide, verify showTimer after Hide is a no-op (mPendingShow cleared), then HideAll.
            cGZMessage hideMsg{cTSToolTipManager::kMsgHide, 0, 0, 0};
            Log("hide=" + Dec(CallVSlot<bool>(obj, 3, &hideMsg) ? 1 : 0));
            Log("afterHideTimer=" + Dec(CallVSlot<bool>(obj, 3, &showTimer) ? 1 : 0));
            cGZMessage hideAll{cTSToolTipManager::kMsgHideAll, 0, 0, 0};
            Log("hideAll=" + Dec(CallVSlot<bool>(obj, 3, &hideAll) ? 1 : 0));

            CallVSlot<bool>(obj, 5); // Shutdown
            CallVSlot<uint32_t>(obj, 2); // Release -> delete
            logs[side] = gLog;
            gTT = nullptr;
            gStandCom = nullptr;
        }
        if (!SameLogs(ctx, logs[0], logs[1], c.name)) return;
    }
}

// ============================================================================
// Part 2: cTSWinPieMenu and cPieMenuItemWinProc
// ============================================================================

// Minimal fake window for pie menu child controls (supports area, size, move, id, parent, flags, text/bmp/flatrect/gen).
struct PieFakeWin {
    Fake win;
    Fake face; // optional secondary face (cIGZWinGen / cIGZWinText / cIGZWinBitmap / cIGZWinFlatRect / PersonHead)
    Fake face2; // optional second secondary face (cITSWinSceneDBShape)
    uint32_t id = 0;
    cGZRect area{0, 0, 40, 20};
    cGZRect screenArea{10, 10, 50, 30};
    cRZString caption;
    PieFakeWin *parentWin = nullptr;
    void *rawParent = nullptr;
    std::map<uint32_t, PieFakeWin *> children;
    std::vector<PieFakeWin *> childList;
    bool hitActiveSelf = false;
    PieFakeWin *hitActiveChild = nullptr;
    bool qiTextOk = true;
    std::shared_ptr<uiworld::RefState> faceRef, face2Ref;

    explicit PieFakeWin(const char *label) : win(label), face((std::string(label) + ".f").c_str()),
                                             face2((std::string(label) + ".f2").c_str())
    {
        uiworld::CountRefs(win);
        faceRef = uiworld::CountRefs(face);
        face2Ref = uiworld::CountRefs(face2);

        win.On(0, 2, [this](void *, const uint32_t *a) {
            if (a[0] == cIGZWinText::kIID && qiTextOk) {
                faceRef->Bump();
                WriteOutPtr(a[1], face.get());
                return 1u;
            }
            if (a[0] == cTSWinPieMenu::kPersonHeadIid) {
                faceRef->Bump();
                WriteOutPtr(a[1], face.get());
                return 1u;
            }
            if (a[0] == cTSWinPieMenu::kSceneDBShapeIid) {
                face2Ref->Bump();
                WriteOutPtr(a[1], face2.get());
                return 1u;
            }
            return 0u;
        });
        win.On(3, 1, [this](void *, const uint32_t *a) {
            auto *m = reinterpret_cast<const WindowMessage *>(static_cast<uintptr_t>(a[0]));
            Log(win.obj.label + ".DoMessage(" + Hex(m->id) + "," + Hex(m->param1) + "," + Hex(m->param2) + "," +
                Hex(m->param3) + ")");
            return 1u;
        });
        win.On(4, 0, [](void *, const uint32_t *) { return 1u; }); // Activate
        win.On(11, 0, [this](void *, const uint32_t *) {
            if (rawParent) return U(rawParent);
            return parentWin ? U(parentWin->win.get()) : 0u;
        });
        win.On(12, 1, [](void *, const uint32_t *) { return 1u; }); // SetParent
        win.On(19, 1, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".InsertChild");
            if (a[0]) {
                auto *c = reinterpret_cast<PieFakeWin *>(static_cast<uintptr_t>(a[0]));
                (void)c;
            }
            return 1u;
        });
        win.On(29, 0, [this](void *, const uint32_t *) {
            Log(win.obj.label + ".MoveToEnd");
            return 1u;
        });
        win.On(31, 1, [this](void *, const uint32_t *) {
            Log(win.obj.label + ".BringChildToFront");
            return 1u;
        });
        win.On(35, 2, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".MoveNextTo(" + Dec(a[1] & 0xff) + ")");
            return 1u;
        });
        win.On(37, 3, [this](void *, const uint32_t *a) {
            auto visitor = reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, void *)>(
                static_cast<uintptr_t>(a[1]));
            for (PieFakeWin *c : childList) {
                visitor(win.get(), c->id, c->win.get(), reinterpret_cast<void *>(static_cast<uintptr_t>(a[2])));
            }
            return 1u;
        });
        win.On(38, 1, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".GetChild(" + Hex(a[0]) + ")");
            auto it = children.find(a[0]);
            return it != children.end() ? U(it->second->win.get()) : 0u;
        });
        win.On(39, 1, [this](void *, const uint32_t *a) {
            if (a[0] == id) return U(win.get());
            auto it = children.find(a[0]);
            return it != children.end() ? U(it->second->win.get()) : 0u;
        });
        win.On(45, 3, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".GetChildIfaceRec(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            auto it = children.find(a[0]);
            if (it != children.end() && it->second->qiTextOk) {
                it->second->faceRef->Bump();
                WriteOutPtr(a[2], it->second->face.get());
                return 1u;
            }
            return 0u;
        });
        win.On(48, 2, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".FindActiveAt(" + Dec(static_cast<int32_t>(a[0])) + "," +
                Dec(static_cast<int32_t>(a[1])) + ")");
            if (hitActiveChild) return U(hitActiveChild->win.get());
            if (hitActiveSelf) return U(win.get());
            return 0u;
        });
        win.On(49, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(area.right - area.left); });
        win.On(50, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(area.bottom - area.top); });
        win.On(51, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(area.left); });
        win.On(52, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(area.top); });
        win.On(53, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(area.right); });
        win.On(54, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(area.bottom); });
        win.On(55, 1, [this](void *, const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(a[0])), &area, sizeof(area));
            return 0u;
        });
        win.On(56, 0, [this](void *, const uint32_t *) { return U(&area); });
        win.On(59, 0, [this](void *, const uint32_t *) { return U(&screenArea); });
        win.On(62, 2, [this](void *, const uint32_t *a) {
            area.right = area.left + static_cast<int32_t>(a[0]);
            area.bottom = area.top + static_cast<int32_t>(a[1]);
            Log(win.obj.label + ".SetSize(" + Dec(static_cast<int32_t>(a[0])) + "," + Dec(static_cast<int32_t>(a[1])) +
                ")");
            return 0u;
        });
        win.On(63, 1, [this](void *, const uint32_t *a) {
            std::memcpy(&area, reinterpret_cast<const void *>(static_cast<uintptr_t>(a[0])), sizeof(area));
            Log(win.obj.label + ".SetAreaRect(" + Dec(area.left) + "," + Dec(area.top) + "," + Dec(area.right) + "," +
                Dec(area.bottom) + ")");
            return 0u;
        });
        win.On(64, 4, [this](void *, const uint32_t *a) {
            area = {static_cast<int32_t>(a[0]), static_cast<int32_t>(a[1]), static_cast<int32_t>(a[2]),
                    static_cast<int32_t>(a[3])};
            Log(win.obj.label + ".SetArea(" + Dec(area.left) + "," + Dec(area.top) + "," + Dec(area.right) + "," +
                Dec(area.bottom) + ")");
            return 0u;
        });
        win.On(66, 2, [this](void *, const uint32_t *a) {
            const int32_t w = area.right - area.left;
            const int32_t h = area.bottom - area.top;
            area.left = static_cast<int32_t>(a[0]);
            area.top = static_cast<int32_t>(a[1]);
            area.right = area.left + w;
            area.bottom = area.top + h;
            Log(win.obj.label + ".MoveTo(" + Dec(area.left) + "," + Dec(area.top) + ")");
            return 0u;
        });
        win.On(74, 2, [this](void *, const uint32_t *a) {
            auto *px = reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[0]));
            auto *py = reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[1]));
            *px -= 10;
            *py -= 20;
            Log(win.obj.label + ".ScreenToWin(" + Dec(*px) + "," + Dec(*py) + ")");
            return 0u;
        });
        win.On(78, 0, [this](void *, const uint32_t *) { return id; });
        win.On(79, 1, [this](void *, const uint32_t *a) {
            id = a[0];
            Log(win.obj.label + ".SetID(" + Hex(id) + ")");
            return 0u;
        });
        win.On(82, 1, [](void *, const uint32_t *) { return 0u; }); // GetFlag
        win.On(83, 2, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".SetFlag(" + Hex(a[0]) + "," + Dec(a[1] & 0xff) + ")");
            return 1u;
        });
        win.On(84, 1, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".SetVisible(" + Dec(a[0] & 0xff) + ")");
            return 0u;
        });
        win.On(86, 0, [](void *, const uint32_t *) { return 0u; }); // IsVisible
        win.On(89, 0, [this](void *, const uint32_t *) { return U(&caption); });
        win.On(90, 1, [this](void *, const uint32_t *a) {
            Log(win.obj.label + ".SetCaption(" + StrOf(a[0]) + ")");
            return 1u;
        });
        win.On(103, 0, [](void *, const uint32_t *) { return 0u; }); // UpdateScreenArea
        win.On(105, 0, [](void *, const uint32_t *) { return 0u; }); // Invalidate
        win.On(108, 0, [](void *, const uint32_t *) { return 0u; }); // UpdateClip
        win.On(109, 0, [](void *, const uint32_t *) { return 0u; }); // UpdateClipInTree
        win.On(111, 0, [](void *, const uint32_t *) { return 0u; }); // UpdateLocalAreaInTree
        win.On(113, 1, [](void *, const uint32_t *) { return 1u; }); // SetActiveChain
        win.On(114, 0, [](void *, const uint32_t *) { return 0u; }); // GetBuffer

        // Default face slot 3 = GetWindow() -> &win.
        face.On(3, 0, [this](void *, const uint32_t *) { return U(win.get()); });
    }
};

struct PieInteractionFake {
    Fake inter{"inter"};
    Fake entry{"entry"};
    bool hasEntry = true;
    uint32_t facialAnimType = 3;
    bool flag12 = false;
    bool flag13 = false;
    uint16_t typeSubQueue = 0;
    int16_t iconMask = 0;

    PieInteractionFake()
    {
        uiworld::CountRefs(inter);
        uiworld::CountRefs(entry);
        inter.On(20, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(typeSubQueue); });
        inter.On(24, 0, [this](void *, const uint32_t *) { return hasEntry ? U(entry.get()) : 0u; });
        inter.On(57, 0, [this](void *, const uint32_t *) { return flag12 ? 1u : 0u; });
        inter.On(59, 0, [this](void *, const uint32_t *) { return flag13 ? 1u : 0u; });
        inter.On(74, 0, [this](void *, const uint32_t *) { return static_cast<uint32_t>(static_cast<uint16_t>(iconMask)); });
        entry.On(44, 0, [this](void *, const uint32_t *) { return facialAnimType; });
    }
};

void AddChildRaw(cGZWin *parent, ifaces::cIGZWin *child)
{
    if (!parent->mChildren) parent->mChildren = new cGZWin::ChildList{{}, 0};
    parent->mChildren->windows.push_back(child);
}
void ClearChildrenRaw(cGZWin *parent)
{
    if (parent->mChildren) parent->mChildren->windows.clear();
}

cTSWinPieMenu *MakePieMenu(difftest::Context &ctx, int side, void *mem)
{
    std::memset(mem, 0, cTSWinPieMenu::kSize);
    if (side == 0) return ctx.Original<cTSWinPieMenu *(__thiscall *)(void *)>(0x5c7668)(mem);
    return ::new (mem) cTSWinPieMenu();
}

void DestroyPieMenu(difftest::Context &ctx, int side, cTSWinPieMenu *m)
{
    if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0x5c7877)(m);
    else m->~cTSWinPieMenu();
}

// ============================================================================
// PieMenu_LifecycleAndSetters: factory, ctor, populated dtor, deleting dtor, QI, setters, DoMessage, Teardown, WinProc
// ============================================================================
DIFF_TEST(PieMenu_LifecycleAndSetters, 0x5c7668)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    ClockSeedGuard clockSeed;
    shape::StandIn randStand(0x1b8bc8, &cRZRandom::Construct, &StandRandomConstruct);
    uiworld::Cells cells(ctx);
    cells.Set(kCellFramework, 0u);
    cells.Set(kCellWinMgr, 0u);

    // 1. Factory 0x5c80ff, QI (both faces + null out), AddRef/Release, ContainsScreenPoint, setters, populated dtor.
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        cITSWinPieMenu *created =
            side == 0 ? ctx.Original<cITSWinPieMenu *(__cdecl *)()>(0x5c80ff)() : cTSWinPieMenu::Create();
        auto *m = reinterpret_cast<cTSWinPieMenu *>(reinterpret_cast<uint8_t *>(created) - 0xf8);

        uint32_t vt0 = 0, vt248 = 0;
        std::memcpy(&vt0, m, 4);
        std::memcpy(&vt248, created, 4);
        const auto s = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        if (!vtpair::IsTableOf(vt0, s, cTSWinPieMenu::kVTable) ||
            !vtpair::IsTableOf(vt248, s, cTSWinPieMenu::kFaceVTable)) {
            ctx.Fail("PieMenu vtables mismatch on side %d", side);
            return;
        }

        // Check default fields from ctor.
        Log("defaults=" + Dec(m->mSelectedItemId) + "," + Dec(m->mCancelBoundary) + "," +
            Dec(m->mGesturePickBoundary) + "," + Dec(m->mMarginX) + "," + Dec(m->mMarginY) + "," +
            Dec(m->mItemRadius) + "," + Dec(m->mAnimateHead ? 1 : 0) + "," + Dec(m->mCenterItem.mId) + "," +
            Hex(m->mCenterItem.mImagePrefix) + "," + Dec(static_cast<int32_t>(m->mCenterItem.mEmoteType)));

        // Hold a base reference before QueryInterface so Release after QI doesn't destroy m.
        CallVSlot<uint32_t>(m, 1);

        // QueryInterface via +0 and +248 faces.
        void *face248 = reinterpret_cast<uint8_t *>(m) + 0xf8;
        const uint32_t iids[5] = {cITSWinPieMenu::kIID, 1u, cIGZWin::kIid, cIGZMessageTarget::kIid, 0x11223344u};
        for (uint32_t iid : iids) {
            void *out = nullptr;
            const bool ok0 = CallVSlot<bool>(m, 0, iid, &out);
            Log("QI0(" + Hex(iid) + ")=" + Dec(ok0 ? 1 : 0) + ":" +
                Dec(out ? static_cast<int32_t>(reinterpret_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(m)) : -1));
            if (ok0) CallVSlot<uint32_t>(out, 2);

            out = nullptr;
            const bool ok248 = CallVSlot<bool>(face248, 0, iid, &out);
            Log("QI248(" + Hex(iid) + ")=" + Dec(ok248 ? 1 : 0));
            if (ok248) CallVSlot<uint32_t>(out, 2);
        }
        // Null out pointer for cITSWinPieMenu::kIID returns false.
        Log("QInull=" + Dec(CallVSlot<bool>(m, 0, cITSWinPieMenu::kIID, static_cast<void **>(nullptr)) ? 1 : 0));

        // Slot 77 ContainsScreenPoint (folded 0x1477b0 -> true).
        Log("Hit=" + Dec(CallVSlot<bool>(m, 77, -100, -200) ? 1 : 0) + "," + Dec(CallVSlot<bool>(m, 77, 50, 60) ? 1 : 0));

        // Setters via +248 face.
        Log("SetCenter=" + Dec(CallVSlot<bool>(face248, 4, 320, 240) ? 1 : 0));
        Log("SetHeadSize=" + Dec(CallVSlot<bool>(face248, 7, 110, 120) ? 1 : 0));
        Log("SetHeadCenter=" + Dec(CallVSlot<bool>(face248, 8, 300, 220) ? 1 : 0));
        cRZString centerTitle("Talk");
        Log("SetCenterItem=" +
            Dec(CallVSlot<bool>(face248, 9, &centerTitle, 0x96000000u, static_cast<void *>(nullptr), uint16_t(0x5))
                    ? 1
                    : 0));
        Log("SetAnimate=" + Dec(CallVSlot<bool>(face248, 10, false) ? 1 : 0));
        Log("SetMore=" + Dec(CallVSlot<bool>(face248, 11, true) ? 1 : 0));
        CallVSlot<void>(face248, 12, 3u); // SetNestDepth

        Log("afterSet=" + Dec(m->mCenterX) + "," + Dec(m->mCenterY) + "," + Dec(m->mHeadWidth) + "," +
            Dec(m->mHeadHeight) + "," + Dec(m->mHeadCenterX) + "," + Dec(m->mHeadCenterY) + "," + m->mTitle.mString +
            "," + Hex(m->mCenterItem.mImagePrefix) + "," + Dec(m->mCenterItem.mIconMask) + "," +
            Dec(m->mAnimateHead ? 1 : 0) + "," + Dec(m->mIsMoreSubMenu ? 1 : 0) + "," +
            Dec(static_cast<int32_t>(m->mNestDepth)));

        // Populate mItems, mOverflowItems, mItemMap, mScriptSet, mHeadWin, mFont and test Teardown + populated dtor!
        Fake fScript("fScript"), fHead("fHead"), fFont("fFont"), fWinMgr("fWinMgr");
        uiworld::CountRefs(fScript);
        uiworld::CountRefs(fHead);
        uiworld::CountRefs(fFont);
        uiworld::CountRefs(fWinMgr);
        WireWinMgrBase(fWinMgr);
        fWinMgr.On(50, 2, [](void *, const uint32_t *a) {
            auto *px = reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[0]));
            auto *py = reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[1]));
            *px *= 2;
            *py *= 2;
            Log("winMgr.ScaleUp(" + Dec(*px) + "," + Dec(*py) + ")");
            return 0u;
        });
        fWinMgr.On(36, 2, [](void *, const uint32_t *a) {
            Log("winMgr.SetCursorPos(" + Dec(static_cast<int32_t>(a[0])) + "," + Dec(static_cast<int32_t>(a[1])) + ")");
            return 0u;
        });
        m->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(fWinMgr.get());
        m->mScriptSet.Assign(reinterpret_cast<cIGZScriptableControlSet *>(fScript.get()));
        m->mHeadWin.Assign(reinterpret_cast<cIGZWin *>(fHead.get()));
        m->mFont.Assign(reinterpret_cast<cIGZFont *>(fFont.get()));

        PieInteractionFake catInter;
        cRZString p1("Cat/Item1"), p2("Cat/Item2"), p3("TopItem");
        CallVSlot<bool>(face248, 5, 10, &p1, 0x98000000u, catInter.inter.get());
        CallVSlot<bool>(face248, 5, 11, &p2, 0x98000000u, catInter.inter.get());
        CallVSlot<bool>(face248, 5, 12, &p3, 0x98000000u, static_cast<void *>(nullptr));
        m->mItemMap[10] = &m->mItems.front();
        m->mOverflowItems.push_back(m->mItems.back());

        // DoMessage (0x5c8058): matching (3, kModalMore) and non-matching fallback.
        cGZMessage msgMore{};
        msgMore.mId = 3u;
        msgMore.mData1 = cTSWinPieMenu::kModalMore;
        msgMore.mNumber = 100u;
        msgMore.mData3 = 150u;
        Log("DoMsgMore=" + Dec(CallVSlot<bool>(m, 3, &msgMore) ? 1 : 0));
        cGZMessage msgOther{};
        msgOther.mId = 3u;
        msgOther.mData1 = 0x9999u;
        Log("DoMsgOther=" + Dec(CallVSlot<bool>(m, 3, &msgOther) ? 1 : 0));

        // Teardown (0x5c9023): clears mScriptSet, mHeadWin, mFont, mItemMap.
        Log("Teardown=" + Dec(CallVSlot<bool>(m, 5) ? 1 : 0));
        Log("postTeardown=" + Dec(m->mScriptSet ? 1 : 0) + "," + Dec(m->mHeadWin ? 1 : 0) + "," +
            Dec(m->mFont ? 1 : 0) + "," + Dec(static_cast<int32_t>(m->mItemMap.size())));

        // Re-populate mItemMap & mFont so deleting dtor (slot 170, flags 1) destroys populated containers!
        m->mItemMap[12] = &m->mItems.back();
        m->mFont.Assign(reinterpret_cast<cIGZFont *>(fFont.get()));
        m->mWinMgr = nullptr;
        CallVSlot<void *>(m, 170, 1u); // deleting dtor frees m!

        logs[side] = gLog;
    }
    if (!SameLogs(ctx, logs[0], logs[1], "PieMenu_LifecycleAndSetters")) return;

    // 2. cPieMenuItemWinProc: 0x5c80d9, 0x5c80a4, 0x5c7967.
    {
        std::vector<std::string> plogs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            void *pmem = ::operator new(sizeof(cPieMenuItemWinProc));
            cPieMenuItemWinProc *proc = nullptr;
            if (side == 0) {
                std::memset(pmem, 0, sizeof(cPieMenuItemWinProc));
                ctx.Original<void *(__thiscall *)(void *)>(0xb6d920)(pmem);
                void *origVt = ctx.image.At(cPieMenuItemWinProc::kVTable);
                std::memcpy(pmem, &origVt, sizeof(origVt));
                proc = static_cast<cPieMenuItemWinProc *>(pmem);
            } else {
                proc = ::new (pmem) cPieMenuItemWinProc();
            }
            PieFakeWin parent("parent"), child("child");
            child.parentWin = &parent;
            WindowMessage wm{0xdu, 10u, 20u, 30u};
            Log("DoWP=" + Dec(CallVSlot<bool>(proc, 3, child.win.get(), &wm) ? 1 : 0));
            Log("Handles=" + Dec(CallVSlot<bool>(proc, 4, child.win.get(), 0x11u, 1u, 2u, 3u) ? 1 : 0));
            CallVSlot<void *>(proc, 5, 1u); // deleting dtor
            plogs[side] = gLog;
        }
        if (!SameLogs(ctx, plogs[0], plogs[1], "cPieMenuItemWinProc")) return;
    }
}

// ============================================================================
// PieMenu_AddItemAndCollect: 0x5c88ac, 0x5c79a8, 0x5c7c8a, PieMenuItem 0x5c7595 / 0x5c7620
// ============================================================================
DIFF_TEST(PieMenu_AddItemAndCollect, 0x5c79a8)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    ClockSeedGuard clockSeed;
    shape::StandIn randStand(0x1b8bc8, &cRZRandom::Construct, &StandRandomConstruct);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgr, 0u);

    // 1. IsDisabledItemId (0x5c88ac)
    const int32_t testIds[] = {-6, -5, -4, -3, -2, -1, 0, 1, 99};
    for (int32_t id : testIds) {
        const bool orig = ctx.Original<bool(__thiscall *)(void *, int32_t)>(0x5c88ac)(nullptr, id);
        const bool ours = cTSWinPieMenu::IsDisabledItemId(id);
        if (orig != ours) {
            ctx.Fail("IsDisabledItemId(%d): orig=%d ours=%d", id, orig, ours);
            return;
        }
    }

    // 2. AddItem (0x5c79a8) + CollectLeafItems (0x5c7c8a)
    for (int animProp = 0; animProp < 2; ++animProp) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            alignas(16) uint8_t buf[cTSWinPieMenu::kSize];
            cTSWinPieMenu *m = MakePieMenu(ctx, side, buf);
            void *face248 = reinterpret_cast<uint8_t *>(m) + 0xf8;
            if (animProp == 1) m->mProps.SetProperty("kEnableItemAnimations", "true");

            PieInteractionFake iNorm, iDis12, iDis13, iEmote0, iEmote1, iEmote2, iNoEntry;
            iNorm.iconMask = 0x0001;
            iDis12.flag12 = true;
            iDis12.iconMask = 0x0002;
            iDis13.flag13 = true;
            iDis13.iconMask = 0x0004;
            iEmote0.facialAnimType = 0;
            iEmote0.iconMask = 0x0008;
            iEmote1.facialAnimType = 1;
            iEmote2.facialAnimType = 2; // >= 2 -> clamped to 3
            iNoEntry.hasEntry = false;

            auto add = [&](int32_t id, const char *p, PieInteractionFake *inf) {
                cRZString s(p);
                CallVSlot<bool>(face248, 5, id, &s, 0x98000000u, inf ? inf->inter.get() : nullptr);
            };
            // Category starts disabled (-4), then gets promoted by enabled child, then another disabled (-4) doesn't overwrite.
            add(1, "Talk/Insult", &iDis12);
            add(2, "Talk/Chat", &iEmote0);
            add(3, "Talk/Nag", &iDis12);
            // flag13 with '/' vs without '/'
            add(4, "Play/Chess", &iDis13);
            add(5, "SoloDisabled13", &iDis13);
            // More items to push past 12 into overflow, plus one matching existing "Talk/"!
            add(6, "Emote1", &iEmote1);
            add(7, "Emote2", &iEmote2);
            add(8, "NoEntry", &iNoEntry);
            add(9, "NullInter", nullptr);
            add(-3, "MoreSpecial", &iDis12); // -3 bypasses flag12!
            for (int k = 10; k <= 16; ++k) {
                char nm[32];
                std::snprintf(nm, sizeof(nm), "Item%d", k);
                add(k, nm, &iNorm);
            }
            add(17, "Talk/ExtraInFullMenu", &iNorm); // Matches existing "Talk" even when mItems.size() >= 12!
            add(18, "NewCat/InOverflow", &iNorm);    // Doesn't match -> goes to mOverflowItems!

            auto dumpItem = [](const PieMenuItem &it, const char *tag) {
                Log(std::string(tag) + ":" + it.mLabel.mString + "|" + it.mRemainingPath.mString + "|" +
                    it.mFullPath.mString + " id=" + Dec(it.mId) + " em=" + Dec(static_cast<int32_t>(it.mEmoteType)) +
                    " mask=" + Hex(it.mIconMask) + " ch=" + Dec(static_cast<int32_t>(it.mChildren.size())));
            };
            Log("items=" + Dec(static_cast<int32_t>(m->mItems.size())) + " ovf=" +
                Dec(static_cast<int32_t>(m->mOverflowItems.size())));
            for (const PieMenuItem &it : m->mItems) {
                dumpItem(it, "I");
                for (const PieMenuItem &ch : it.mChildren) dumpItem(ch, "  C");
            }
            for (const PieMenuItem &it : m->mOverflowItems) dumpItem(it, "O");

            // Test CollectLeafItems (0x5c7c8a) on category "Talk" and on a leaf.
            std::list<PieMenuItem> leaves;
            if (side == 0) {
                ctx.Original<void(__thiscall *)(void *, const PieMenuItem *, std::list<PieMenuItem> *)>(0x5c7c8a)(
                    m, &m->mItems.front(), &leaves);
                ctx.Original<void(__thiscall *)(void *, const PieMenuItem *, std::list<PieMenuItem> *)>(0x5c7c8a)(
                    m, &m->mItems.back(), &leaves);
            } else {
                m->CollectLeafItems(m->mItems.front(), leaves);
                m->CollectLeafItems(m->mItems.back(), leaves);
            }
            Log("leaves=" + Dec(static_cast<int32_t>(leaves.size())));
            for (const PieMenuItem &lf : leaves) dumpItem(lf, "L");

            DestroyPieMenu(ctx, side, m);
            logs[side] = gLog;
        }
        if (!SameLogs(ctx, logs[0], logs[1], animProp ? "AddItem_animOn" : "AddItem_animOff")) return;
    }
}

// ============================================================================
// PieMenu_SetPersonAndAnims: 0x5c8c00, 0x5c9108, 0x5c83ce
// ============================================================================
DIFF_TEST(PieMenu_SetPersonAndAnims, 0x5c8c00)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    ClockSeedGuard clockSeed;
    shape::StandIn randStand(0x1b8bc8, &cRZRandom::Construct, &StandRandomConstruct);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgr, 0u);

    struct PersonCase {
        const char *name;
        bool hasPerson;
        bool hasHeadChild;
        bool qiPersonOk;
        int16_t age;
        uint16_t flags54;
        bool customTilt;
        bool customCam;
        int32_t headW, headH;
        bool animateHead;
        int32_t reqCount;
        int32_t selectedId;
        uint32_t itemEmote;
    };
    const PersonCase cases[] = {
        {"nullPerson", false, true, true, 20, 0, false, false, 0, 0, true, 1, -1, 3},
        {"noHeadChild", true, false, true, 20, 0, false, false, 0, 0, true, 1, -1, 3},
        {"adult_resize", true, true, true, 25, 0, false, true, 90, 100, true, 1, -1, 3},
        {"age3_adult_boundary", true, true, true, 3, 0, false, false, 0, 0, true, 1, -1, 3},
        {"child_idle", true, true, true, 2, 0, false, false, 0, 0, true, 1, 5, 3},
        {"zombie_defaultTilt", true, true, true, 25, 1, false, false, 0, 0, true, 1, -1, 3},
        {"zombie_customTilt", true, true, true, 25, 1, true, false, 80, 80, true, 1, -1, 3},
        {"vampire_idle", true, true, true, 25, 4, false, false, 0, 0, true, 1, -1, 3},
        {"animDisabled", true, true, true, 25, 0, false, false, 0, 0, false, 1, -1, 3},
        {"busyQueue", true, true, true, 25, 0, false, false, 0, 0, true, 2, -1, 3},
        {"selectedEmote", true, true, true, 25, 0, false, false, 0, 0, true, 1, 5, 0},
        {"selectedMissing", true, true, true, 25, 0, false, false, 0, 0, true, 1, 99, 3},
        {"qiPersonFail", true, true, false, 25, 0, false, false, 0, 0, true, 1, -1, 3},
    };

    for (const PersonCase &c : cases) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            alignas(16) uint8_t buf[cTSWinPieMenu::kSize];
            cTSWinPieMenu *m = MakePieMenu(ctx, side, buf);
            void *face248 = reinterpret_cast<uint8_t *>(m) + 0xf8;
            if (c.customTilt) m->mProps.SetProperty("kZombieTiltAngle", "0.4");
            if (c.customCam) m->mProps.SetProperty("kCameraTranslationFactor", "2.5");
            m->mHeadWidth = c.headW;
            m->mHeadHeight = c.headH;
            m->mAnimateHead = c.animateHead;

            PieFakeWin headWin("headWin");
            headWin.id = cTSWinPieMenu::kHeadChildId;
            headWin.area = {10, 20, 150, 180};
            Fake person("person"), personFace("personFace"), queue("queue");
            uiworld::CountRefs(person);
            auto personFaceRef = uiworld::CountRefs(personFace);
            uiworld::CountRefs(queue);

            person.On(0, 2, [&personFace, personFaceRef, &c](void *, const uint32_t *a) {
                Log("person.QI(" + Hex(a[0]) + ")");
                if (a[0] == cTSWinPieMenu::kPersonIid && c.qiPersonOk) {
                    personFaceRef->Bump();
                    WriteOutPtr(a[1], personFace.get());
                    return 1u;
                }
                return 0u;
            });
            personFace.On(10, 2, [&c](void *, const uint32_t *a) {
                if (a[0] == 0x3au) return static_cast<uint32_t>(static_cast<uint16_t>(c.age));
                if (a[0] == 0x54u) return static_cast<uint32_t>(c.flags54);
                return 0u;
            });
            queue.On(58, 0, [&c](void *, const uint32_t *) {
                Log("queue.RequestCount");
                return static_cast<uint32_t>(c.reqCount);
            });

            // Head face (cITSWinPersonHead): 3 AsWin, 6 SetPerson, 8 SetAnimate, 10 SetFov, 12 SetCamFactor, 14 GetOrient, 15 SetOrient
            headWin.face.On(6, 2, [](void *, const uint32_t *a) {
                Log("head.SetPerson(" + std::string(a[0] ? "p" : "null") + "," + Dec(a[1]) + ")");
                return 1u;
            });
            headWin.face.On(8, 1, [](void *, const uint32_t *a) {
                Log("head.SetAnimate(" + Dec(a[0] & 0xff) + ")");
                return 1u;
            });
            headWin.face.On(10, 1, [](void *, const uint32_t *a) {
                Log("head.SetFov(" + Hex(a[0]) + ")");
                return 1u;
            });
            headWin.face.On(12, 1, [](void *, const uint32_t *a) {
                Log("head.SetCamFactor(" + Hex(a[0]) + ")");
                return 1u;
            });
            headWin.face.On(14, 1, [](void *, const uint32_t *a) {
                math::Quaternion q{0.0f, 0.1f, 0.0f, 0.9949874f};
                std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(a[0])), &q, sizeof(q));
                Log("head.GetOrient");
                return 0u;
            });
            headWin.face.On(15, 1, [](void *, const uint32_t *a) {
                math::Quaternion q{};
                std::memcpy(&q, reinterpret_cast<const void *>(static_cast<uintptr_t>(a[0])), sizeof(q));
                char bufQ[96];
                std::snprintf(bufQ, sizeof(bufQ), "head.SetOrient(%.3f,%.3f,%.3f,%.3f)", q.x, q.y, q.z, q.w);
                Log(bufQ);
                return 0u;
            });

            // SceneDBShape face (face2): 14 LoadLighting, 15 SetLightingId, 16 GetAnimatable, 17 PlayAnim, 18 StopAnims
            headWin.face2.On(14, 1, [](void *, const uint32_t *a) {
                Log("shape.LoadLighting(" +
                    std::string(reinterpret_cast<const char *>(static_cast<uintptr_t>(a[0]))) + ")");
                return 1u;
            });
            headWin.face2.On(15, 1, [](void *, const uint32_t *a) {
                Log("shape.SetLightingId(" + Dec(a[0]) + ")");
                return 1u;
            });
            headWin.face2.On(16, 0, [&queue](void *, const uint32_t *) { return U(queue.get()); });
            headWin.face2.On(17, 4, [](void *, const uint32_t *a) {
                Log("shape.PlayAnim(" + StrOf(a[0]) + "," + Dec(a[1]) + "," + Dec(a[2]) + "," + Hex(a[3]) + ")");
                return 1u;
            });
            headWin.face2.On(18, 0, [](void *, const uint32_t *) {
                Log("shape.StopAnims");
                return 0u;
            });

            if (c.hasHeadChild) {
                AddChildRaw(m, reinterpret_cast<ifaces::cIGZWin *>(headWin.win.get()));
            }

            // Call SetPerson (slot 6 on +248 face).
            CallVSlot<bool>(face248, 6, c.hasPerson ? person.get() : nullptr);

            // Prepare an item in mItemMap for Draw test.
            PieMenuItem dummy;
            dummy.mId = 5;
            dummy.mEmoteType = c.itemEmote;
            m->mItemMap[5] = &dummy;
            m->mSelectedItemId = c.selectedId;

            // Call Draw (slot 101 on +0 face -> calls PlayIdleAnim 0x5c9108).
            CallVSlot<bool>(m, 101);

            ClearChildrenRaw(m);
            m->mPerson = nullptr;
            DestroyPieMenu(ctx, side, m);
            logs[side] = gLog;
        }
        if (!SameLogs(ctx, logs[0], logs[1], c.name)) return;
    }
}

// ============================================================================
// PieMenu_LayoutAndItemWindows: 0x5ca267, 0x5ca29e, 0x5c944c, 0x5c9547, 0x5caaec, 0x5c92e7, 0x5ca399, 0x5ca658, 0x5ca4b1
// ============================================================================
struct PieLayoutWorld {
    Fake com{"com"}, winMgr{"winMgr"};
    PieFakeWin mainWin{"mainWin"}, headWin{"headWin"};
    Fake scriptSet{"scriptSet"}, imgRes{"imgRes"};
    std::shared_ptr<uiworld::RefState> imgResRef;
    cGZRect imgRect{0, 0, 18, 22};
    std::vector<PieFakeWin *> allocWins;
    bool loadImgOk = true;
    bool comBmpNull = false;
    int32_t textW = 60;

    PieLayoutWorld()
    {
        uiworld::CountRefs(com);
        uiworld::CountRefs(winMgr);
        WireWinMgrBase(winMgr);
        uiworld::CountRefs(scriptSet);
        imgResRef = uiworld::CountRefs(imgRes);

        mainWin.screenArea = {0, 0, 800, 600};
        headWin.area = {0, 0, 80, 80};
        headWin.screenArea = {100, 100, 180, 180};

        winMgr.On(3, 0, [this](void *, const uint32_t *) { return U(mainWin.win.get()); });
        winMgr.On(50, 2, [](void *, const uint32_t *a) {
            auto *px = reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[0]));
            auto *py = reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[1]));
            Log("winMgr.ScaleUp(" + Dec(*px) + "," + Dec(*py) + ")");
            return 0u;
        });

        scriptSet.On(8, 1, [this](void *, const uint32_t *a) { return a[0] == 0 ? U(headWin.win.get()) : 0u; });
        imgRes.On(12, 0, [this](void *, const uint32_t *) { return U(&imgRect); });

        com.On(3, 3, [this](void *, const uint32_t *a) {
            Log("COM.Create(" + Hex(a[0]) + ")");
            if (a[0] == cIGZWinBitmap::kClassID && comBmpNull) {
                WriteOutPtr(a[2], nullptr);
                return 0u;
            }
            char nm[32];
            std::snprintf(nm, sizeof(nm), "w%u", static_cast<unsigned>(allocWins.size()));
            auto *w = new PieFakeWin(nm);
            allocWins.push_back(w);
            if (a[0] == cIGZWinGen::kClassID) {
                w->face.On(6, 2, [w](void *, const uint32_t *b) {
                    Log(w->win.obj.label + ".SetGenFlag(" + Hex(b[0]) + "," + Dec(b[1] & 0xff) + ")");
                    return 1u;
                });
                w->face.On(7, 1, [w](void *, const uint32_t *b) {
                    Log(w->win.obj.label + ".SetWinProc");
                    // Release passed winproc immediately so nothing leaks in test!
                    if (b[0]) {
                        auto *p = reinterpret_cast<cIGZUnknown *>(static_cast<uintptr_t>(b[0]));
                        p->AddRef();
                        p->Release();
                    }
                    return 1u;
                });
            } else if (a[0] == 0x592u) {
                w->area = {0, 0, textW, 14};
                w->face.On(5, 2, [w, this](void *, const uint32_t *) {
                    w->area = {0, 0, textW, 14};
                    return 1u;
                });
                w->face.On(7, 2, [w](void *, const uint32_t *b) {
                    Log(w->win.obj.label + ".SetStyle(" + Hex(b[0]) + "," + Dec(b[1] & 0xff) + ")");
                    return 1u;
                });
                w->face.On(10, 1, [w](void *, const uint32_t *b) {
                    Log(w->win.obj.label + ".SetTextColor(" + Hex(b[0]) + ")");
                    return 1u;
                });
                w->face.On(16, 1, [w](void *, const uint32_t *b) {
                    Log(w->win.obj.label + ".SetFill(" + Dec(b[0] & 0xff) + ")");
                    return 1u;
                });
                w->face.On(18, 1, [w](void *, const uint32_t *) { return 1u; });
            } else if (a[0] == cIGZWinFlatRect::kClassID) {
                w->area = {0, 0, 0, 0};
                w->face.On(12, 1, [w](void *, const uint32_t *b) {
                    Log(w->win.obj.label + ".FlatStyle(" + Hex(b[0]) + ")");
                    return 1u;
                });
            } else if (a[0] == cIGZWinBitmap::kClassID) {
                w->area = {0, 0, 16, 20};
                w->face.On(4, 1, [w](void *, const uint32_t *b) {
                    Log(w->win.obj.label + ".SetImg(" + std::string(b[0] ? "ok" : "null") + ")");
                    return 0u;
                });
                w->face.On(11, 2, [w](void *, const uint32_t *b) {
                    Log(w->win.obj.label + ".BmpFlag(" + Hex(b[0]) + "," + Dec(b[1] & 0xff) + ")");
                    return 0u;
                });
            }
            WriteOutPtr(a[2], w->face.get());
            return 1u;
        });
    }

    ~PieLayoutWorld()
    {
        for (PieFakeWin *w : allocWins) delete w;
    }
};

PieLayoutWorld *gPLW = nullptr;

bool __cdecl StandPieLoadImage(uint32_t instanceId, uint32_t iid, void **out, uint32_t groupId)
{
    Log("PieLoadImg(" + Hex(instanceId) + "," + Hex(iid) + "," + Hex(groupId) + ")");
    if (!gPLW || !gPLW->loadImgOk) return false;
    gPLW->imgResRef->Bump();
    *out = gPLW->imgRes.get();
    return true;
}

DIFF_TEST(PieMenu_LayoutAndItemWindows, 0x5c9547)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    ClockSeedGuard clockSeed;
    shape::StandIn randStand(0x1b8bc8, &cRZRandom::Construct, &StandRandomConstruct);
    shape::StandIn comStand(0x1ae18d, &GZCOM, &StandGZCOM);
    shape::StandIn imgStand(0x743877, &ui_image::LoadUIImageResource, &StandPieLoadImage);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgr, 0u);

    // 1. PositionItem (0x5ca29e): all 9 placements (0..8) including exact boundary angles.
    {
        struct PosCase {
            int32_t x, y;
            float angle;
        };
        const PosCase pcases[] = {
            {200, 200, 0.0f},       // center -> 0
            {200, 132, 0.0f},       // top -> 1
            {240, 150, 0.5f},       // top-right -> 2
            {268, 200, 1.57f},      // right -> 3
            {240, 250, 2.5f},       // bottom-right -> 4
            {200, 268, 3.1415927f}, // bottom -> 5
            {160, 250, 3.5f},       // bottom-left -> 6
            {132, 200, 4.71f},      // left -> 7
            {160, 150, 5.8f},       // top-left -> 8
        };
        alignas(16) uint8_t b0[cTSWinPieMenu::kSize], b1[cTSWinPieMenu::kSize];
        cTSWinPieMenu *m0 = MakePieMenu(ctx, 0, b0);
        cTSWinPieMenu *m1 = MakePieMenu(ctx, 1, b1);
        m0->mCenterX = m1->mCenterX = 200;
        m0->mCenterY = m1->mCenterY = 200;
        for (const PosCase &p : pcases) {
            PieMenuItem it0, it1;
            ctx.Original<bool(__thiscall *)(void *, PieMenuItem *, int32_t, int32_t, int32_t, int32_t, float)>(
                0x5ca29e)(m0, &it0, p.x, p.y, p.x - 200, 200 - p.y, p.angle);
            m1->PositionItem(&it1, p.x, p.y, p.x - 200, 200 - p.y, p.angle);
            if (it0.mPlacement != it1.mPlacement || it0.mPosX != it1.mPosX || it0.mPosY != it1.mPosY) {
                ctx.Fail("PositionItem(%.3f): orig=%u ours=%u", p.angle, it0.mPlacement, it1.mPlacement);
                return;
            }
        }
        DestroyPieMenu(ctx, 0, m0);
        DestroyPieMenu(ctx, 1, m1);
    }

    // 2. SetItemPartImage (0x5c944c): imageId==0, comBmpNull, loadImgOk false/true.
    for (int mode = 0; mode < 4; ++mode) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            PieLayoutWorld lw;
            gPLW = &lw;
            lw.comBmpNull = (mode == 1);
            lw.loadImgOk = (mode == 3);
            gStandCom = reinterpret_cast<cIGZCOM *>(lw.com.get());
            alignas(16) uint8_t buf[cTSWinPieMenu::kSize];
            cTSWinPieMenu *m = MakePieMenu(ctx, side, buf);
            cIGZWinBitmap *outBmp = nullptr;
            const uint32_t imgId = (mode == 0) ? 0u : 0x98000100u;
            const bool ok = side == 0
                ? ctx.Original<bool(__thiscall *)(void *, uint32_t, cIGZWinBitmap **)>(0x5c944c)(m, imgId, &outBmp)
                : m->SetItemPartImage(imgId, &outBmp);
            Log("ok=" + Dec(ok ? 1 : 0) + " bmp=" + std::string(outBmp ? "yes" : "no"));
            DestroyPieMenu(ctx, side, m);
            logs[side] = gLog;
            gPLW = nullptr;
        }
        if (!SameLogs(ctx, logs[0], logs[1], "SetItemPartImage")) return;
    }

    // 3. CreateItemWindow (0x5c9547) + LayoutItemWindow (0x5caaec) across ALL 9 placements, icons, disabled, narrow text.
    for (uint32_t placement = 0; placement <= 8; ++placement) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            PieLayoutWorld lw;
            gPLW = &lw;
            lw.textW = (placement == 2) ? 2 : 64; // hit stretchW <= 3 and > 3
            gStandCom = reinterpret_cast<cIGZCOM *>(lw.com.get());
            alignas(16) uint8_t buf[cTSWinPieMenu::kSize];
            cTSWinPieMenu *m = MakePieMenu(ctx, side, buf);
            m->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(lw.winMgr.get());
            m->mTextColorNormal = 0xff112233u;
            m->mTextColorDisabled = 0xff445566u;
            m->mProps.SetProperty("kIcon0", "0x99100001");
            m->mProps.SetProperty("kIcon2", "0x99100002");

            PieInteractionFake inter;
            inter.typeSubQueue = (placement == 1 || placement == 6) ? 1 : 0;

            PieMenuItem item;
            item.mLabel.mString = "Action";
            item.mId = (placement == 4) ? cTSWinPieMenu::kItemDisabledFlag12 : static_cast<int32_t>(10 + placement);
            item.mImagePrefix = cTSWinPieMenu::kPrefixPrimary;
            item.mPosX = 300;
            item.mPosY = 250;
            item.mPlacement = placement;
            item.mInteraction = (placement == 1 || placement == 3 || placement == 6)
                                    ? reinterpret_cast<cITSInteraction *>(inter.inter.get())
                                    : nullptr;
            item.mIconMask = (placement == 1 || placement == 3 || placement == 6) ? 0x0005u : 0u;

            if (side == 0) {
                ctx.Original<bool(__thiscall *)(void *, PieMenuItem *)>(0x5c9547)(m, &item);
                ctx.Original<bool(__thiscall *)(void *, PieMenuItem *)>(0x5caaec)(m, &item);
            } else {
                m->CreateItemWindow(&item);
                m->LayoutItemWindow(&item);
            }
            Log("itemPos=" + Dec(item.mWindowX) + "," + Dec(item.mWindowY));
            ClearChildrenRaw(m);
            m->mWinMgr = nullptr;
            DestroyPieMenu(ctx, side, m);
            logs[side] = gLog;
            gPLW = nullptr;
        }
        if (!SameLogs(ctx, logs[0], logs[1], "CreateAndLayoutItemWindow")) return;
    }

    // 4. LayoutItems (0x5ca658) + ComputeAngleStep (0x5ca267) + CreateCenterItemWindow (0x5c92e7) + FitOnScreen (0x5ca399) + GetHeadWindow (0x5ca4b1)
    struct LayoutCase {
        int32_t centerX, centerY;
        int32_t radius;
        const char *title;
        int count;
        bool hasWinMgr;
    };
    const LayoutCase lcases[] = {
        {400, 300, 68, "SubTitle", 6, true},
        {5, 5, 68, "", 4, true},         // clamps left & top
        {795, 595, 68, "", 3, true},     // clamps right & bottom
        {400, 300, 68, "", 1, true},     // single item without title
    };
    for (int ci = 0; ci < 4; ++ci) {
        LayoutCase lc = lcases[ci];
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            PieLayoutWorld lw;
            gPLW = &lw;
            gStandCom = reinterpret_cast<cIGZCOM *>(lw.com.get());
            alignas(16) uint8_t buf[cTSWinPieMenu::kSize];
            cTSWinPieMenu *m = MakePieMenu(ctx, side, buf);
            m->mWinMgr = lc.hasWinMgr ? reinterpret_cast<ifaces::cIGZWinMgr *>(lw.winMgr.get()) : nullptr;
            m->mParent = reinterpret_cast<ifaces::cIGZWin *>(lw.mainWin.win.get());
            m->mScriptSet.Assign(reinterpret_cast<cIGZScriptableControlSet *>(lw.scriptSet.get()));
            m->mCenterX = lc.centerX;
            m->mCenterY = lc.centerY;
            m->mHeadCenterX = lc.centerX;
            m->mHeadCenterY = lc.centerY;
            m->mItemRadius = lc.radius;
            m->mTitle.mString = lc.title;
            for (int k = 0; k < lc.count; ++k) {
                PieMenuItem it;
                it.mId = 100 + k;
                it.mLabel.mString = "Opt";
                it.mImagePrefix = cTSWinPieMenu::kPrefixPrimary;
                m->mItems.push_back(it);
            }
            if (side == 0) {
                ctx.Original<bool(__thiscall *)(void *, std::list<PieMenuItem> *)>(0x5ca658)(m, &m->mItems);
            } else {
                m->LayoutItems(&m->mItems);
            }
            Log("finalCenter=" + Dec(m->mCenterX) + "," + Dec(m->mCenterY) + " orig=" + Dec(m->mOrigCenterX) + "," +
                Dec(m->mOrigCenterY) + " mapSz=" + Dec(static_cast<int32_t>(m->mItemMap.size())));
            ClearChildrenRaw(m);
            m->mParent = nullptr;
            m->mWinMgr = nullptr;
            DestroyPieMenu(ctx, side, m);
            logs[side] = gLog;
            gPLW = nullptr;
        }
        if (!SameLogs(ctx, logs[0], logs[1], "LayoutItems")) return;
    }
}

// ============================================================================
// PieMenu_ActivateAndInput: 0x5c8434, 0x5cac80, 0x5ca4d6, 0x5c88c0, 0x5c929e, 0x5c8148, 0x5c816c, 0x5c818d, 0x5c819c, 0x5c82af, 0x5ca38a
// ============================================================================
struct PieActivateGlobals {
    Fake scriptSvc{"scriptSvc"}, legacySvc{"legacySvc"}, ctrlMgr{"ctrlMgr"}, font1{"font1"}, fontDef{"fontDef"};
    bool compileOk = true;
    bool customFontOk = true;
    PieLayoutWorld *lw = nullptr;
    void *expectedWin = nullptr;

    PieActivateGlobals()
    {
        for (Fake *f : {&scriptSvc, &legacySvc, &ctrlMgr, &font1, &fontDef}) uiworld::CountRefs(*f);
        scriptSvc.On(0, 2, [this](void *, const uint32_t *a) {
            if (a[0] == cIGZUILegacyScriptService::kIID) {
                WriteOutPtr(a[1], legacySvc.get());
                return 1u;
            }
            return 0u;
        });
        legacySvc.On(3, 1, [this](void *, const uint32_t *a) {
            Log(a[0] == U(expectedWin) ? "legacy.PushNewScript" : "legacy.PushNewScript(BAD_WIN)");
            return 1u;
        });
        scriptSvc.On(7, 1, [this](void *, const uint32_t *) {
            Log("scriptSvc.CompileNode");
            return (compileOk && lw) ? U(lw->scriptSet.get()) : 0u;
        });
        ctrlMgr.On(5, 1, [this](void *, const uint32_t *a) {
            Log("ctrlMgr.GetFont(" + Hex(a[0]) + ")");
            if (a[0] == 0x11223344u) return customFontOk ? U(font1.get()) : 0u;
            return U(fontDef.get());
        });
    }
};

PieActivateGlobals *gPAG = nullptr;

cTSString *__fastcall StandTSStringConstruct(cTSString *self, void *, uint16_t tbl, uint16_t entry, uint32_t grp,
                                             uint32_t rtype)
{
    Log("cTSString(" + Hex(tbl) + "," + Hex(entry) + "," + Hex(grp) + "," + Hex(rtype) + ")");
    self->mString.Construct();
    self->mString.mString = "More...";
    self->mResourceType = rtype;
    self->mGroup = grp;
    self->mEntry = entry;
    self->mTable = tbl;
    self->mKeyWord3 = 0;
    self->mLoaded = 1;
    self->mLoadFlags = 0;
    return self;
}

void __cdecl StandServiceCallWithHeld(const void *win, uint32_t msgId)
{
    Log("EndModal(" + std::string(win ? "win" : "null") + "," + Hex(msgId) + ")");
}

DIFF_TEST(PieMenu_ActivateAndInput, 0x5c8434)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    ClockSeedGuard clockSeed;
    shape::StandIn randStand(0x1b8bc8, &cRZRandom::Construct, &StandRandomConstruct);
    shape::StandIn comStand(0x1ae18d, &GZCOM, &StandGZCOM);
    shape::StandIn imgStand(0x743877, &ui_image::LoadUIImageResource, &StandPieLoadImage);
    shape::StandIn strStand(0x1d0e90,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(
                                &cTSString::Construct),
                            &StandTSStringConstruct);
    shape::StandIn endStand(0xb41750, &ServiceCallWithHeld, &StandServiceCallWithHeld);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgr, 0u);

    // 1. Activate (0x5c8434): compile fail, custom props + leaf overflow, category overflow, already-has-More, already active.
    for (int mode = 0; mode < 5; ++mode) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            PieLayoutWorld lw;
            PieActivateGlobals pag;
            Fake fw("fw");
            fw.On(5, 3, [&pag](void *, const uint32_t *a) {
                if (a[0] == 0x5a356e15u && a[1] == 0xfa3562fau) {
                    WriteOutPtr(a[2], pag.scriptSvc.get());
                    return 1u;
                }
                return 0u;
            });
            pag.lw = &lw;
            pag.compileOk = (mode != 0);
            pag.customFontOk = (mode != 2);
            gPLW = &lw;
            gPAG = &pag;
            cells.Set(kCellFramework, fw.get());
            gStandCom = reinterpret_cast<cIGZCOM *>(lw.com.get());
            cells.Set(kCellWinCtrlMgr, pag.ctrlMgr.get());
            cells.Set(cTSWinPieMenu::kColorNormalRva, 0xffdee8e3u);
            cells.Set(cTSWinPieMenu::kColorDisabledRva, 0xffaaaaaa);
            cells.Set(cTSWinPieMenu::kColorHighlightedRva, 0xffffffffu);

            lw.winMgr.On(36, 2, [](void *, const uint32_t *a) {
                Log("winMgr.SetCursor(" + Dec(static_cast<int32_t>(a[0])) + "," + Dec(static_cast<int32_t>(a[1])) +
                    ")");
                return 0u;
            });

            alignas(16) uint8_t buf[cTSWinPieMenu::kSize];
            cTSWinPieMenu *m = MakePieMenu(ctx, side, buf);
            pag.expectedWin = static_cast<cGZWin *>(m);
            m->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(lw.winMgr.get());
            m->mParent = reinterpret_cast<ifaces::cIGZWin *>(lw.mainWin.win.get());
            m->mCenterX = 400;
            m->mCenterY = 300;
            m->mHeadCenterX = 400;
            m->mHeadCenterY = 300;

            // Property bag child window for mode 1 & 2.
            PieFakeWin propBag("propBag"), p1("p1"), p2("p2"), p3("p3"), p4("p4"), p5("p5"), p6("p6"), p7("p7"),
                pNoEq("pNoEq");
            propBag.id = cTSWinPieMenu::kPropBagChildId;
            p1.caption.mString = "kPieMenuFont=11223344";
            p2.caption.mString = "kPieMenuTextColorNormal=10,20,30";
            p3.caption.mString = "kPieMenuTextColorDisabled=40,50,60";
            p4.caption.mString = "kPieMenuTextColorHighlited=70,80,90";
            p5.caption.mString = "kItemRadius=84";
            p6.caption.mString = "kCancelBoundary=45";
            p7.caption.mString = "kGesturePickBoundary=55";
            pNoEq.caption.mString = "ignoredNoEquals";
            propBag.childList = {&p1, &p2, &p3, &p4, &p5, &p6, &p7, &pNoEq};
            if (mode == 1 || mode == 2) {
                AddChildRaw(m, reinterpret_cast<ifaces::cIGZWin *>(propBag.win.get()));
            }

            // Populate items + overflow for modes 1, 2, 3.
            if (mode == 1 || mode == 2 || mode == 3) {
                PieMenuItem a, b, ov;
                a.mId = (mode == 3) ? cTSWinPieMenu::kItemMore : 1;
                a.mLabel.mString = "First";
                a.mFullPath.mString = "First";
                a.mImagePrefix = cTSWinPieMenu::kPrefixPrimary;
                b.mId = 2;
                b.mLabel.mString = "Last";
                b.mFullPath.mString = "Last";
                b.mImagePrefix = cTSWinPieMenu::kPrefixPrimary;
                if (mode == 2) {
                    PieMenuItem ch1, ch2;
                    ch1.mId = 21;
                    ch1.mFullPath.mString = "Last/Sub1";
                    ch2.mId = 22;
                    ch2.mFullPath.mString = "Last/Sub2";
                    b.mChildren.push_back(ch1);
                    b.mChildren.push_back(ch2);
                }
                ov.mId = 30;
                ov.mLabel.mString = "Ovf";
                ov.mFullPath.mString = "Ovf";
                m->mItems.push_back(a);
                m->mItems.push_back(b);
                m->mOverflowItems.push_back(ov);
            }
            if (mode == 4) m->mFlags |= cGZWin::kFlagActivated; // already activated (IsActivated == true)

            const bool ok = CallVSlot<bool>(m, 4);
            Log("act=" + Dec(ok ? 1 : 0) + " font=" + Hex(m->mFontId) + " col=" + Hex(m->mTextColorNormal) + "," +
                Hex(m->mTextColorDisabled) + "," + Hex(m->mTextColorHighlighted) + " rad=" + Dec(m->mItemRadius) + "," +
                Dec(m->mCancelBoundary) + "," + Dec(m->mGesturePickBoundary) + " items=" +
                Dec(static_cast<int32_t>(m->mItems.size())) + " ovf=" +
                Dec(static_cast<int32_t>(m->mOverflowItems.size())));
            if (!m->mOverflowItems.empty()) Log("ovfFront=" + m->mOverflowItems.front().mLabel.mString);

            ClearChildrenRaw(m);
            m->mFlags &= ~cGZWin::kFlagActivated; // Clear IsActivated before detaching mWinMgr for dtor
            m->mParent = nullptr;
            m->mWinMgr = nullptr;
            DestroyPieMenu(ctx, side, m);
            logs[side] = gLog;
            gPLW = nullptr;
            gPAG = nullptr;
            cells.Set(kCellFramework, 0u);
        }
        if (!SameLogs(ctx, logs[0], logs[1], "PieMenu_Activate")) return;
    }

    // 2. RouteMouseMessage (0x5c88c0), HighlightItem (0x5cac80), UnhighlightItem (0x5ca4d6), IsPointInItemWindow (0x5c929e)
    {
        struct MouseCase {
            const char *name;
            uint32_t msgId;
            int32_t mx, my;
            uint32_t param3;
            bool centerHit;
            bool item1Hit;
            int32_t prevSel;
            bool animHead;
        };
        const MouseCase mcases[] = {
            {"nonMove", 0xbu, 200, 200, 0, false, false, -1, true},
            {"outsideCancel", 0xdu, 900, 900, 0, false, false, 10, true},
            {"centerHit", 0xdu, 210, 220, 0, true, false, 10, true},
            {"insideGesture", 0xdu, 215, 225, 0, false, false, 10, true},
            {"directItemHit", 0xdu, 300, 220, 0x00100000u, false, true, -1, true},
            {"dotPickItem2", 0xdu, 100, 220, 0, false, false, 10, true},
            {"sameSelection", 0xdu, 300, 220, 0, false, true, 10, false},
        };
        for (const MouseCase &mc : mcases) {
            std::vector<std::string> logs[2];
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                alignas(16) uint8_t buf[cTSWinPieMenu::kSize];
                cTSWinPieMenu *m = MakePieMenu(ctx, side, buf);

                PieFakeWin parent("parent"), headWin("headWin"), wCenter("wCenter"), w1("w1"), w2("w2");
                PieFakeWin w1Hl("w1Hl"), w1Norm("w1Norm"), w1Txt("w1Txt"), w2Hl("w2Hl"), w2Norm("w2Norm"), w2Txt("w2Txt");
                PieFakeWin hitDummy("hitDummy");
                Fake winMgr("winMgr");
                uiworld::CountRefs(winMgr);
                WireWinMgrBase(winMgr);
                winMgr.On(50, 2, [](void *, const uint32_t *) { return 0u; });

                headWin.id = cTSWinPieMenu::kHeadChildId;
                headWin.screenArea = {180, 180, 220, 220};
                headWin.face.On(9, 2, [](void *, const uint32_t *a) {
                    Log("head.SetLookAt(" + Dec(static_cast<int32_t>(a[0])) + "," + Dec(static_cast<int32_t>(a[1])) +
                        ")");
                    return 1u;
                });
                headWin.face2.On(16, 0, [](void *, const uint32_t *) { return 0u; });
                headWin.face2.On(17, 4, [](void *, const uint32_t *a) {
                    Log("shape.PlayAnim(" + StrOf(a[0]) + ")");
                    return 1u;
                });
                headWin.face2.On(18, 0, [](void *, const uint32_t *) {
                    Log("shape.StopAnims");
                    return 0u;
                });

                w1Txt.face.On(10, 1, [](void *, const uint32_t *a) {
                    Log("w1Txt.Color(" + Hex(a[0]) + ")");
                    return 1u;
                });
                w2Txt.face.On(10, 1, [](void *, const uint32_t *a) {
                    Log("w2Txt.Color(" + Hex(a[0]) + ")");
                    return 1u;
                });
                w1.children[1] = &w1Hl;
                w1.children[2] = &w1Norm;
                w1.children[cTSWinPieMenu::kItemTextChildId] = &w1Txt;
                w2.children[1] = &w2Hl;
                w2.children[2] = &w2Norm;
                w2.children[cTSWinPieMenu::kItemTextChildId] = &w2Txt;

                if (mc.centerHit) wCenter.hitActiveChild = &hitDummy;
                if (mc.item1Hit) w1.hitActiveChild = &hitDummy;

                m->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(winMgr.get());
                m->mParent = reinterpret_cast<ifaces::cIGZWin *>(parent.win.get());
                m->mArea[0] = 100;
                m->mArea[1] = 100;
                m->mArea[2] = 300;
                m->mArea[3] = 300;
                m->mCenterX = m->mOrigCenterX = 200;
                m->mCenterY = m->mOrigCenterY = 200;
                m->mCancelBoundary = 30;
                m->mGesturePickBoundary = 35;
                m->mSelectedItemId = mc.prevSel;
                m->mAnimateHead = mc.animHead;
                m->mTextColorNormal = 0xff111111u;
                m->mTextColorHighlighted = 0xff222222u;
                AddChildRaw(m, reinterpret_cast<ifaces::cIGZWin *>(headWin.win.get()));

                m->mCenterItem.mId = cTSWinPieMenu::kItemCenter;
                m->mCenterItem.mWindow = reinterpret_cast<cIGZWin *>(wCenter.win.get());
                m->mItemMap[cTSWinPieMenu::kItemCenter] = &m->mCenterItem;

                PieMenuItem it1, it2;
                it1.mId = 10;
                it1.mPosX = 270;
                it1.mPosY = 200;
                it1.mEmoteType = 0; // disgust emote
                it1.mWindow = reinterpret_cast<cIGZWin *>(w1.win.get());
                it2.mId = 20;
                it2.mPosX = 130;
                it2.mPosY = 200;
                it2.mEmoteType = 3; // idle
                it2.mWindow = reinterpret_cast<cIGZWin *>(w2.win.get());
                m->mItems.push_back(it1);
                m->mItems.push_back(it2);
                auto it = m->mItems.begin();
                m->mItemMap[10] = &(*it++);
                m->mItemMap[20] = &(*it);

                WindowMessage wm{mc.msgId, mc.mx, mc.my, mc.param3};
                const bool ret = CallVSlot<bool>(m, 96, &wm);
                Log("ret=" + Dec(ret ? 1 : 0) + " sel=" + Dec(m->mSelectedItemId) + " drag=" +
                    Dec(m->mGestureDragActive ? 1 : 0));

                if (std::strcmp(mc.name, "directItemHit") == 0) {
                    // Direct entry-point checks for HighlightItem (0x5cac80), UnhighlightItem (0x5ca4d6),
                    // IsPointInItemWindow (0x5c929e), ComputeAngleStep (0x5ca267), EndModalWithMessage (0x5ca38a).
                    m->mHeadWin.Assign(reinterpret_cast<cIGZWin *>(headWin.win.get()));
                    if (side == 0) {
                        ctx.Original<void(__thiscall *)(void *, int32_t)>(0x5cac80)(m, cTSWinPieMenu::kItemNone);
                        ctx.Original<void(__thiscall *)(void *, int32_t)>(0x5cac80)(m, 10);
                        ctx.Original<void(__thiscall *)(void *, int32_t)>(0x5cac80)(m, 20);
                        ctx.Original<void(__thiscall *)(void *, int32_t)>(0x5ca4d6)(m, cTSWinPieMenu::kItemNone);
                        ctx.Original<void(__thiscall *)(void *, int32_t)>(0x5ca4d6)(m, 10);
                        Log("inItem=" + Dec(ctx.Original<bool(__thiscall *)(void *, int32_t, int32_t, int32_t)>(
                                                0x5c929e)(m, 10, 290, 200)
                                                ? 1
                                                : 0));
                        Log("step=" + Dec(static_cast<int32_t>(
                                          ctx.Original<float(__thiscall *)(void *, uint32_t)>(0x5ca267)(m, 4) * 1000)));
                        ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x5ca38a)(m, cTSWinPieMenu::kModalSelect);
                    } else {
                        m->HighlightItem(cTSWinPieMenu::kItemNone);
                        m->HighlightItem(10);
                        m->HighlightItem(20);
                        m->UnhighlightItem(cTSWinPieMenu::kItemNone);
                        m->UnhighlightItem(10);
                        Log("inItem=" + Dec(m->IsPointInItemWindow(10, 290, 200) ? 1 : 0));
                        Log("step=" + Dec(static_cast<int32_t>(m->ComputeAngleStep(4) * 1000)));
                        m->EndModalWithMessage(cTSWinPieMenu::kModalSelect);
                    }
                    m->mHeadWin = nullptr;
                }

                ClearChildrenRaw(m);
                m->mParent = nullptr;
                m->mWinMgr = nullptr;
                DestroyPieMenu(ctx, side, m);
                logs[side] = gLog;
            }
            if (!SameLogs(ctx, logs[0], logs[1], mc.name)) return;
        }
    }

    // 3. OnKeyDown (0x5c8148), OnMouseDown (0x5c816c), OnMouseDownR (0x5c818d), OnMouseUp (0x5c819c)
    {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            Fake soundProbe("sound");
            soundProbe.On(11, 5, [](void *, const uint32_t *a) {
                Log("sound.Post(" + Dec(a[0]) + "," + Hex(a[1]) + ")");
                return 0u;
            });
            cells.Set(cTSWinPieMenu::kSoundSecondaryRva, 0xff222222u);

            alignas(16) uint8_t buf[cTSWinPieMenu::kSize];
            cTSWinPieMenu *m = MakePieMenu(ctx, side, buf);

            // KeyDown: Tab (9), Shift (0x10), Escape (0x1b)
            Log("key9=" + Dec(CallVSlot<bool>(m, 151, 9u, 0u) ? 1 : 0));
            Log("key16=" + Dec(CallVSlot<bool>(m, 151, 0x10u, 0u) ? 1 : 0));
            Log("key27=" + Dec(CallVSlot<bool>(m, 151, 0x1bu, 0u) ? 1 : 0));

            // MouseDown: selected -1 vs 5; MouseDownR
            m->mSelectedItemId = -1;
            CallVSlot<bool>(m, 155, 0, 0, 0u);
            Log("downInItem0=" + Dec(m->mMouseDownInItem ? 1 : 0));
            m->mSelectedItemId = 5;
            CallVSlot<bool>(m, 155, 0, 0, 0u);
            Log("downInItem1=" + Dec(m->mMouseDownInItem ? 1 : 0));
            CallVSlot<bool>(m, 156, 0, 0, 0u);

            // MouseUp: every branch with sound probe null and non-null.
            for (int hasSound = 0; hasSound < 2; ++hasSound) {
                cells.Set(kCellSoundProbe, hasSound ? soundProbe.get() : nullptr);
                // Drag active: sel <= 0 vs sel > 0
                m->mGestureDragActive = true;
                m->mSelectedItemId = 0;
                CallVSlot<bool>(m, 157, 0, 0, 0u);
                m->mGestureDragActive = true;
                m->mSelectedItemId = 7;
                CallVSlot<bool>(m, 157, 0, 0, 0u);
                // Drag inactive, mouseDownInItem false -> no-op
                m->mMouseDownInItem = false;
                m->mSelectedItemId = 7;
                CallVSlot<bool>(m, 157, 0, 0, 0u);
                // Drag inactive, mouseDownInItem true: -1, -2, -3, -4, -5, 42
                const int32_t ids[] = {-1, -2, -3, -4, -5, 42};
                for (int32_t id : ids) {
                    m->mMouseDownInItem = true;
                    m->mSelectedItemId = id;
                    CallVSlot<bool>(m, 157, 0, 0, 0u);
                }
            }
            DestroyPieMenu(ctx, side, m);
            logs[side] = gLog;
        }
        if (!SameLogs(ctx, logs[0], logs[1], "PieMenu_KeyAndMouse")) return;
    }

    // 4. OnTick (0x5c82af): every cancel / keep-open branch.
    {
        struct TickCase {
            const char *name;
            bool hasGlobals;
            int16_t targetObjId;
            bool objExists;
            bool objBusy;
            bool objAvail;
            bool hasToolbar;
            int32_t panelMode;
            bool hasPerson;
            bool qiPersonOk;
            bool autonomy;
            bool bit1;
            bool tableCancel;
        };
        const TickCase tcases[] = {
            {"okAll", true, 12, true, false, true, true, 2, true, true, true, false, false},
            {"noObj", true, 12, false, false, true, true, 2, false, false, true, false, false},
            {"objBusy", true, 12, true, true, true, true, 2, false, false, true, false, false},
            {"objUnavail", true, 12, true, false, false, true, 2, false, false, true, false, false},
            {"badToolbar", true, 0, false, false, false, true, 1, false, false, true, false, false},
            {"noAutonomy", true, 0, false, false, false, false, 2, true, true, false, false, false},
            {"personBit1", true, 0, false, false, false, true, 2, true, true, true, true, false},
            {"tableCancel", true, 0, false, false, false, true, 2, true, false, true, false, true},
            {"nullGlobals", false, 0, false, false, false, false, 2, false, false, true, false, false},
        };
        struct FakeTSObject {
            void **vptr;
            void *vt[200]{};
            bool avail = true;
            bool busy = false;
            static uint8_t __fastcall IsAvail(FakeTSObject *self, void *)
            {
                Log("obj.IsAvail");
                return self->avail ? 1 : 0;
            }
            static uint8_t __fastcall IsBusy(FakeTSObject *self, void *, uint32_t a)
            {
                Log("obj.IsBusy(" + Dec(a) + ")");
                return self->busy ? 1 : 0;
            }
            FakeTSObject(bool a, bool b) : vptr(vt), avail(a), busy(b)
            {
                vt[188] = reinterpret_cast<void *>(&IsAvail);
                vt[190] = reinterpret_cast<void *>(&IsBusy);
            }
        };
        for (const TickCase &tc : tcases) {
            std::vector<std::string> logs[2];
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                Fake globals("globals"), objTable("objTable"), toolbar("toolbar"), person("person"),
                    personFace("personFace");
                FakeTSObject obj(tc.objAvail, tc.objBusy);
                uiworld::CountRefs(person);
                auto personFaceRef = uiworld::CountRefs(personFace);
                globals.On(26, 0, [&objTable](void *, const uint32_t *) { return U(objTable.get()); });
                objTable.On(29, 1, [&obj, &tc](void *, const uint32_t *a) {
                    Log("table.Find(" + Dec(static_cast<int32_t>(a[0])) + ")");
                    return tc.objExists ? U(&obj) : 0u;
                });
                objTable.On(79, 0, [&tc](void *, const uint32_t *) {
                    Log("table.Slot79");
                    return tc.tableCancel ? 1u : 0u;
                });
                toolbar.On(23, 0, [&tc](void *, const uint32_t *) {
                    Log("toolbar.PanelMode");
                    return static_cast<uint32_t>(tc.panelMode);
                });
                person.On(0, 2, [&personFace, personFaceRef, &tc](void *, const uint32_t *a) {
                    if (a[0] == cTSWinPieMenu::kPersonIid && tc.qiPersonOk) {
                        personFaceRef->Bump();
                        WriteOutPtr(a[1], personFace.get());
                        return 1u;
                    }
                    return 0u;
                });
                personFace.On(31, 0, [&tc](void *, const uint32_t *) {
                    Log("person.IsAutonomy");
                    return tc.autonomy ? 1u : 0u;
                });
                personFace.On(32, 0, [&tc](void *, const uint32_t *) {
                    Log("person.Bit1");
                    return tc.bit1 ? 1u : 0u;
                });

                cells.Set(kCellFramework, 0u);
                cells.Set(kCellGlobals, tc.hasGlobals ? globals.get() : nullptr);
                cells.Set(kCellToolbar, tc.hasToolbar ? toolbar.get() : nullptr);

                alignas(16) uint8_t buf[cTSWinPieMenu::kSize];
                cTSWinPieMenu *m = MakePieMenu(ctx, side, buf);
                m->mTargetObjectId = tc.targetObjId;
                if (tc.hasPerson) m->mPerson.Assign(reinterpret_cast<cIGZUnknown *>(person.get()));

                Log("tick=" + Dec(CallVSlot<bool>(m, 164, 1u) ? 1 : 0));
                m->mPerson = nullptr;
                DestroyPieMenu(ctx, side, m);
                logs[side] = gLog;
            }
            if (!SameLogs(ctx, logs[0], logs[1], tc.name)) return;
        }
    }
}

// ============================================================================
// PieMenu_DoModalAndSubMenu: 0x5c7ccf, 0x5cae56
// ============================================================================
DIFF_TEST(PieMenu_DoModalAndSubMenu, 0x5c7ccf)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    ClockSeedGuard clockSeed;
    shape::StandIn randStand(0x1b8bc8, &cRZRandom::Construct, &StandRandomConstruct);
    shape::StandIn comStand(0x1ae18d, &GZCOM, &StandGZCOM);
    shape::StandIn strStand(0x1d0e90,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(
                                &cTSString::Construct),
                            &StandTSStringConstruct);
    uiworld::Cells cells(ctx);
    cells.Set(kCellWinMgr, 0u);

    // 1. CreateSubMenu (0x5cae56): empty, single -3, submenu with centerItem, More submenu with cursor restore.
    for (int mode = 0; mode < 4; ++mode) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            Fake com("com"), winMgr("winMgr"), subMenu("subMenu"), subWin("subWin");
            PieFakeWin headWin("headWin");
            uiworld::CountRefs(com);
            uiworld::CountRefs(winMgr);
            WireWinMgrBase(winMgr);
            uiworld::CountRefs(subMenu);
            auto subWinRef = uiworld::CountRefs(subWin);
            headWin.screenArea = {100, 200, 180, 280};

            winMgr.On(34, 2, [](void *, const uint32_t *a) {
                *reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[0])) = 321;
                *reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[1])) = 654;
                Log("winMgr.GetCursorPos");
                return 0u;
            });
            winMgr.On(12, 5, [](void *, const uint32_t *a) {
                Log("winMgr.PostMsg(" + Dec(a[1]) + "," + Hex(a[2]) + "," + Dec(a[3]) + "," + Dec(a[4]) + ")");
                return 0u;
            });
            com.On(3, 3, [&subMenu](void *, const uint32_t *a) {
                Log("COM.CreateSub(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
                WriteOutPtr(a[2], subMenu.get());
                return 1u;
            });
            subMenu.On(0, 2, [&subWin, subWinRef](void *, const uint32_t *a) {
                Log("subMenu.QI(" + Hex(a[0]) + ")");
                if (a[0] == cIGZWin::kIid) {
                    subWinRef->Bump();
                    WriteOutPtr(a[1], subWin.get());
                    return 1u;
                }
                return 0u;
            });
            subMenu.On(3, 4, [](void *, const uint32_t *a) {
                Log("subMenu.DoModal(" + Dec(static_cast<int32_t>(a[0])) + "," + Dec(static_cast<int32_t>(a[1])) + "," +
                    Dec(static_cast<int32_t>(a[2])) + ")");
                *reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[3])) = 777;
                return cTSWinPieMenu::kModalSelect;
            });
            subMenu.On(5, 4, [](void *, const uint32_t *a) {
                Log("subMenu.AddItem(" + Dec(static_cast<int32_t>(a[0])) + "," + StrOf(a[1]) + "," + Hex(a[2]) + ")");
                return 1u;
            });
            subMenu.On(6, 1, [](void *, const uint32_t *) {
                Log("subMenu.SetPerson");
                return 1u;
            });
            subMenu.On(7, 2, [](void *, const uint32_t *a) {
                Log("subMenu.SetHeadSize(" + Dec(a[0]) + "," + Dec(a[1]) + ")");
                return 1u;
            });
            subMenu.On(8, 2, [](void *, const uint32_t *a) {
                Log("subMenu.SetHeadCenter(" + Dec(a[0]) + "," + Dec(a[1]) + ")");
                return 1u;
            });
            subMenu.On(9, 4, [](void *, const uint32_t *a) {
                Log("subMenu.SetCenterItem(" + StrOf(a[0]) + "," + Hex(a[1]) + "," + Hex(a[3] & 0xffff) + ")");
                return 1u;
            });
            subMenu.On(10, 1, [](void *, const uint32_t *a) {
                Log("subMenu.SetAnimate(" + Dec(a[0] & 0xff) + ")");
                return 1u;
            });
            subMenu.On(11, 1, [](void *, const uint32_t *a) {
                Log("subMenu.SetIsMore(" + Dec(a[0] & 0xff) + ")");
                return 1u;
            });
            subMenu.On(12, 1, [](void *, const uint32_t *a) {
                Log("subMenu.SetNestDepth(" + Dec(a[0]) + ")");
                return 0u;
            });
            gStandCom = reinterpret_cast<cIGZCOM *>(com.get());

            alignas(16) uint8_t buf[cTSWinPieMenu::kSize];
            cTSWinPieMenu *m = MakePieMenu(ctx, side, buf);
            m->mWinMgr = reinterpret_cast<ifaces::cIGZWinMgr *>(winMgr.get());
            m->mHeadWin.Assign(reinterpret_cast<cIGZWin *>(headWin.win.get()));
            m->mHeadWidth = 80;
            m->mHeadHeight = 90;
            m->mNestDepth = 1;

            std::list<PieMenuItem> subItems;
            PieMenuItem centerItem;
            centerItem.mLabel.mString = "ParentCat";
            centerItem.mImagePrefix = cTSWinPieMenu::kPrefixPrimary;
            centerItem.mIconMask = 0x12u;

            if (mode == 1) {
                PieMenuItem more;
                more.mId = cTSWinPieMenu::kItemMore;
                subItems.push_back(more);
            } else if (mode == 2) {
                PieMenuItem e;
                e.mId = 55;
                e.mRemainingPath.mString = "SubLeaf";
                e.mImagePrefix = cTSWinPieMenu::kPrefixPrimary;
                subItems.push_back(e);
            } else if (mode == 3) {
                PieMenuItem more, e;
                more.mId = cTSWinPieMenu::kItemMore;
                more.mRemainingPath.mString = "More...";
                more.mImagePrefix = cTSWinPieMenu::kPrefixPrimary;
                e.mId = 56;
                e.mRemainingPath.mString = "Page2Item";
                e.mImagePrefix = cTSWinPieMenu::kPrefixSecondary;
                subItems.push_back(more);
                subItems.push_back(e);
            }

            int32_t outId = -1;
            const PieMenuItem *cPtr = (mode == 2) ? &centerItem : nullptr;
            const bool isMore = (mode == 3);
            int32_t ret = 0;
            if (side == 0) {
                ret = ctx.Original<int32_t(__thiscall *)(void *, int32_t, std::list<PieMenuItem>, int32_t, int32_t,
                                                         int32_t *, const PieMenuItem *, bool)>(0x5cae56)(
                    m, 42, subItems, 200, 300, &outId, cPtr, isMore);
            } else {
                ret = m->CreateSubMenu(42, subItems, 200, 300, &outId, cPtr, isMore);
            }
            Log("ret=" + Hex(static_cast<uint32_t>(ret)) + " outId=" + Dec(outId));
            m->mWinMgr = nullptr;
            DestroyPieMenu(ctx, side, m);
            logs[side] = gLog;
        }
        if (!SameLogs(ctx, logs[0], logs[1], "CreateSubMenu")) return;
    }

    // 2. DoModal (0x5c7ccf): null winMgr, leaf select, submenu->back->leaf loop, More->wrap->cancel, back/other.
    for (int mode = 0; mode < 5; ++mode) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            Fake com("com"), winMgr("winMgr"), soundProbe("sound"), subMenu("subMenu"), subWin("subWin");
            PieFakeWin itemWin("itemWin"), textChild("textChild"), headWin("headWin");
            uiworld::CountRefs(com);
            uiworld::CountRefs(winMgr);
            WireWinMgrBase(winMgr);
            uiworld::CountRefs(subMenu);
            auto subWinRef = uiworld::CountRefs(subWin);
            itemWin.screenArea = {120, 140, 200, 180};
            itemWin.children[cTSWinPieMenu::kItemTextChildId] = &textChild;
            headWin.screenArea = {100, 100, 160, 160};

            soundProbe.On(11, 5, [](void *, const uint32_t *a) {
                Log("sound.Post(" + Dec(a[0]) + "," + Hex(a[1]) + ")");
                return 0u;
            });
            cells.Set(kCellSoundProbe, soundProbe.get());
            cells.Set(cTSWinPieMenu::kSoundPrimaryRva, 0xff111111u);
            gStandCom = reinterpret_cast<cIGZCOM *>(com.get());

            com.On(3, 3, [&subMenu](void *, const uint32_t *a) {
                WriteOutPtr(a[2], subMenu.get());
                return 1u;
            });
            subMenu.On(0, 2, [&subWin, subWinRef](void *, const uint32_t *a) {
                if (a[0] == cIGZWin::kIid) {
                    subWinRef->Bump();
                    WriteOutPtr(a[1], subWin.get());
                    return 1u;
                }
                return 0u;
            });
            subMenu.On(3, 4, [mode](void *, const uint32_t *a) {
                Log("sub.DoModal");
                if (mode == 2) return cTSWinPieMenu::kModalBack;
                if (mode == 3) return cTSWinPieMenu::kModalMoreWrap;
                *reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[3])) = 88;
                return cTSWinPieMenu::kModalSelect;
            });
            subMenu.On(5, 4, [](void *, const uint32_t *a) {
                Log("sub.Add(" + Dec(static_cast<int32_t>(a[0])) + ")");
                return 1u;
            });
            subMenu.On(6, 1, [](void *, const uint32_t *) { return 1u; });
            subMenu.On(7, 2, [](void *, const uint32_t *) { return 1u; });
            subMenu.On(8, 2, [](void *, const uint32_t *) { return 1u; });
            subMenu.On(9, 4, [](void *, const uint32_t *) { return 1u; });
            subMenu.On(10, 1, [](void *, const uint32_t *) { return 1u; });
            subMenu.On(11, 1, [](void *, const uint32_t *) { return 1u; });
            subMenu.On(12, 1, [](void *, const uint32_t *) { return 0u; });

            alignas(16) uint8_t buf[cTSWinPieMenu::kSize];
            cTSWinPieMenu *m = MakePieMenu(ctx, side, buf);
            void *face248 = reinterpret_cast<uint8_t *>(m) + 0xf8;
            m->mHeadWin.Assign(reinterpret_cast<cIGZWin *>(headWin.win.get()));

            PieMenuItem leaf, cat, catChild, ovf;
            leaf.mId = 10;
            cat.mId = 20;
            cat.mWindow = reinterpret_cast<cIGZWin *>(itemWin.win.get());
            catChild.mId = 21;
            catChild.mRemainingPath.mString = "Child";
            cat.mChildren.push_back(catChild);
            ovf.mId = 30;
            ovf.mRemainingPath.mString = "OvfItem";
            m->mItems.push_back(leaf);
            m->mItems.push_back(cat);
            auto it = m->mItems.begin();
            m->mItemMap[10] = &(*it++);
            m->mItemMap[20] = &(*it);
            if (mode == 3) m->mOverflowItems.push_back(ovf);

            int modalCalls = 0;
            winMgr.On(42, 1, [m, mode, modalCalls](void *, const uint32_t *) mutable {
                ++modalCalls;
                Log("winMgr.DoModal#" + Dec(modalCalls));
                if (mode == 1) {
                    m->mSelectedItemId = 10;
                    return cTSWinPieMenu::kModalSelect;
                }
                if (mode == 2) {
                    if (modalCalls == 1) {
                        m->mSelectedItemId = 20;
                        return cTSWinPieMenu::kModalSelect;
                    }
                    m->mSelectedItemId = 10;
                    return cTSWinPieMenu::kModalSelect;
                }
                if (mode == 3) {
                    return modalCalls == 1 ? cTSWinPieMenu::kModalMore : cTSWinPieMenu::kModalCancel;
                }
                return 0x1234u; // unknown modal code -> normalized to kModalCancel
            });
            winMgr.On(34, 2, [](void *, const uint32_t *a) {
                *reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[0])) = 50;
                *reinterpret_cast<int32_t *>(static_cast<uintptr_t>(a[1])) = 60;
                return 0u;
            });
            winMgr.On(12, 5, [](void *, const uint32_t *a) {
                Log("winMgr.Post(" + Hex(a[2]) + ")");
                return 0u;
            });

            m->mWinMgr = (mode == 0) ? nullptr : reinterpret_cast<ifaces::cIGZWinMgr *>(winMgr.get());
            int32_t outId = -99;
            const int32_t ret = CallVSlot<int32_t>(face248, 3, 7, 300, 400, &outId);
            Log("ret=" + Hex(static_cast<uint32_t>(ret)) + " outId=" + Dec(outId) + " head=" + Dec(m->mHeadCenterX) +
                "," + Dec(m->mHeadCenterY));

            m->mWinMgr = nullptr;
            DestroyPieMenu(ctx, side, m);
            logs[side] = gLog;
        }
        if (!SameLogs(ctx, logs[0], logs[1], "DoModal")) return;
    }
}

} // namespace
