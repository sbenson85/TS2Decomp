#pragma once
// Shared test fixture and fakes for cTSWinSceneGraph (lane 261129h; tests/ui_win_scene_graph.cpp).
// fakes: cIGZFrameWork, cIGZCOM, cIGZCmdLine, cIGZWinMgr, cRZCursorManager, cIGZMessageServer2,
//        cIGZMessage2Standard, cIGZPropertyManagerString, cITSMainToolbar, cITSUserToolHandler,
//        cITSUIServiceManager, cITSUIAcceleratorManager, cITSTutorialManager, cITSCommonSystem,
//        cITSEffectsManager, cITSVisualEffect, cITSSGSystem, cISceneManager, cIViewerRefNode,
//        cICompositionTreeNode, cILightRefNode, cIDrawStateLight, cITSCameraControllerManager,
//        cITSWinCalloutBox, cITSGlobals, cITSGameStateController
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"

#include "app/AppServices2.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cGZEventReflector.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cRZCursorManager.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/QueryInterfaces.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SgSystemService.h"
#include "sg/cDrawStateLight.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cLightRefNode.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSEffectsManager.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUserToolHandler.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinSceneGraph.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

// cGZWin's and the indicator classes' constructors/destructors on our side, named for the linker so the stand-ins below
// replace them on both sides.
#pragma comment(linker, "/alternatename:_GZWINFX_Ctor=??0cGZWin@@QAE@XZ")
#pragma comment(linker, "/alternatename:_GZWINFX_Dtor=??1cGZWin@@UAE@XZ")
#pragma comment(linker, "/alternatename:_COSTIND_Ctor=??0cTSSceneCostIndicator@@QAE@XZ")
#pragma comment(linker, "/alternatename:_DIMIND_Ctor=??0cTSSceneDimensionsIndicator@@QAE@XZ")
extern "C" const uint8_t GZWINFX_Ctor, GZWINFX_Dtor, COSTIND_Ctor, DIMIND_Ctor;


namespace winsg_test {

constexpr uint32_t kGameVT0 = 0xdd89fc;
constexpr uint32_t kGameVT248 = 0xdd8cb8;
constexpr uint32_t kGameVT256 = 0xdd8d88;
constexpr uint32_t kFaceOff[3] = {0x000, 0x0f8, 0x100};

constexpr uint32_t kRvaCreate = 0x5b9972;
constexpr uint32_t kRvaCtor = 0x5b7fff;
constexpr uint32_t kRvaDtor = 0x5b8320;
constexpr uint32_t kRvaDelDtor = 0x5b84c6;
constexpr uint32_t kRvaDelDtor248 = 0x5b845e;
constexpr uint32_t kRvaQI = 0x5bbc7a;
constexpr uint32_t kRvaQI248 = 0x5bbcd2;
constexpr uint32_t kRvaQI256 = 0x5bbcc7;
constexpr uint32_t kRvaAddRef = 0x5b84e8;
constexpr uint32_t kRvaAddRef248 = 0x5b84fe;
constexpr uint32_t kRvaAddRef256 = 0x5b84f3;
constexpr uint32_t kRvaRelease = 0x5bbe91;
constexpr uint32_t kRvaRelease248 = 0x5bbea7;
constexpr uint32_t kRvaRelease256 = 0x5bbe9c;
constexpr uint32_t kRvaGetEventIds = 0x5b8510;
constexpr uint32_t kRvaDoWinMessage = 0x5b8c9b;
constexpr uint32_t kRvaActivate = 0x5bac11;
constexpr uint32_t kRvaTeardown = 0x5bcf5f;
constexpr uint32_t kRvaSetArea = 0x5bc6e7;
constexpr uint32_t kRvaDraw = 0x5b9c09;
constexpr uint32_t kRvaSetF4Bytes = 0x5bc888;
constexpr uint32_t kRvaOnKeyDown = 0x5b99bb;
constexpr uint32_t kRvaOnMouseEnter = 0x5b99f6;
constexpr uint32_t kRvaOnMouseExit = 0x5b9a98;
constexpr uint32_t kRvaOnTick = 0x5b9b3a;
constexpr uint32_t kRvaSlot171 = 0x5bd7ab;
constexpr uint32_t kRvaUpdateHoverPick = 0x5bb92e;
constexpr uint32_t kRvaDoMessage = 0x5b8de0;
constexpr uint32_t kRvaAsIGZWin = 0x5b8509;
constexpr uint32_t kRvaSetCursor = 0x5ba203;
constexpr uint32_t kRvaSetCursorAtPriority = 0x5bc7e9;
constexpr uint32_t kRvaSetHoverPickIncludesWalls = 0x5bc8bb;
constexpr uint32_t kRvaGetCursorAtPriority = 0x5b8b60;
constexpr uint32_t kRvaGetRootSceneNode = 0x169f60;
constexpr uint32_t kRvaAddTooltip = 0x5bcb37;
constexpr uint32_t kRvaRemoveAllTooltips = 0x5ba6ff;
constexpr uint32_t kRvaSetAcceleratorTable = 0x5bc8e5;
constexpr uint32_t kRvaSetUseFrozenCursor = 0x5b9965;
constexpr uint32_t kRvaGetCursorPos = 0x5ba251;
constexpr uint32_t kRvaSetWaitCursor = 0x5bc8d7;
constexpr uint32_t kRvaDetachCostIndicator = 0x5bceee;
constexpr uint32_t kRvaTooltipCtor = 0x5b7fc2;
constexpr uint32_t kRvaTooltipCopyCtor = 0x5b7f5f;
constexpr uint32_t kRvaTooltipDtor = 0x5b82d6;
constexpr uint32_t kRvaTooltipIsExpired = 0x5b9651;
constexpr uint32_t kRvaTooltipInit = 0x5baa68;
constexpr uint32_t kRvaTooltipShutdown = 0x5bcf2a;
constexpr uint32_t kRvaTooltipUpdatePos = 0x5bd3d2;

// ---- Shared log and pointer naming ----
inline std::vector<std::string> *gLog = nullptr;
inline void *gSelf = nullptr;

inline void Log(const char *fmt, ...)
{
    if (!gLog) return;
    difftest::NotCounted nc;
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    gLog->emplace_back(buf);
}

struct NamedPtr {
    const void *ptr;
    const char *name;
};
inline NamedPtr gNames[96];
inline int gNameCount = 0;

inline void ClearNames() { gNameCount = 0; }
inline void Name(const void *p, const char *n)
{
    if (gNameCount < 96) gNames[gNameCount++] = {p, n};
}

inline std::string DescribePtr(const void *p)
{
    if (!p) return "null";
    if (gSelf) {
        const auto base = reinterpret_cast<uintptr_t>(gSelf);
        const auto addr = reinterpret_cast<uintptr_t>(p);
        if (addr >= base && addr < base + cTSWinSceneGraph::kSize) {
            char b[32];
            std::snprintf(b, sizeof(b), "self+0x%x", static_cast<unsigned>(addr - base));
            return b;
        }
    }
    for (int i = 0; i < gNameCount; ++i) {
        if (gNames[i].ptr == p) return gNames[i].name;
    }
    return "ptr";
}

inline bool DiffLogs(difftest::Context &ctx, const char *what, uint32_t seed, const std::vector<std::string> &a,
                     const std::vector<std::string> &b)
{
    const size_t n = a.size() < b.size() ? a.size() : b.size();
    for (size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) {
            ctx.Fail("%s seed %u log[%u]: orig='%s' ours='%s'", what, seed, static_cast<unsigned>(i), a[i].c_str(),
                     b[i].c_str());
            return true;
        }
    }
    if (a.size() != b.size()) {
        ctx.Fail("%s seed %u log len orig=%u ours=%u (next='%s')", what, seed, static_cast<unsigned>(a.size()),
                 static_cast<unsigned>(b.size()), a.size() > n ? a[n].c_str() : b[n].c_str());
        return true;
    }
    return false;
}

template <class R, class... A> R CallSlot(void *face, unsigned slot, A... args)
{
    using Fn = R(__thiscall *)(void *, A...);
    auto *const vt = *reinterpret_cast<void *const *const *>(face);
    return reinterpret_cast<Fn>(vt[slot])(face, args...);
}

// ---- Counted stub base ----
struct FakeUnknown : public cIGZUnknown {
    const char *tag = "unk";
    uint32_t refs = 0;

    bool QueryInterface(uint32_t riid, void **) override
    {
        Log("%s.QI(%08x)", tag, riid);
        return false;
    }
    uint32_t AddRef() override
    {
        ++refs;
        Log("%s.AddRef->%u", tag, refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("%s.Release->%u", tag, refs);
        return refs;
    }
};

// Fake window used for mainWin, parentWin, bubbleWin's AsIGZWin().
struct FakeWin : public cGZWin {
    const char *tag = "win";
    int32_t area[4] = {0, 0, 800, 600};
    int32_t rectA[4] = {0, 0, 800, 600};
    int32_t offsetX = 10;
    int32_t offsetY = 20;
    uint32_t doMsgResult = 0;
    uint32_t refs = 0;

    void ResetWin(const char *t)
    {
        tag = t;
        area[0] = 0;
        area[1] = 0;
        area[2] = 800;
        area[3] = 600;
        rectA[0] = 0;
        rectA[1] = 0;
        rectA[2] = 800;
        rectA[3] = 600;
        offsetX = 10;
        offsetY = 20;
        doMsgResult = 0;
        refs = 0;
    }

    bool QueryInterface(uint32_t riid, void **) override
    {
        Log("%s.QI(%08x)", tag, riid);
        return false;
    }
    uint32_t AddRef() override
    {
        ++refs;
        Log("%s.AddRef->%u", tag, refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("%s.Release->%u", tag, refs);
        return refs;
    }
    bool DoMessage(cGZMessage *msg) override
    {
        const auto *w = reinterpret_cast<const uint32_t *>(msg);
        Log("%s.DoWinMsg(%08x,%08x)->%u", tag, w[0], w[1], doMsgResult);
        return doMsgResult;
    }
    bool InsertChild(ifaces::cIGZWin *child) override
    {
        Log("%s.InsertChild(%s)", tag, DescribePtr(child).c_str());
        return 1;
    }
    bool DestroyWindow(ifaces::cIGZWin *win) override
    {
        Log("%s.DestroyWin(%s)", tag, DescribePtr(win).c_str());
        return 1;
    }
    int32_t GetWidth() override
    {
        const int32_t w = area[2] - area[0];
        Log("%s.GetWidth->%d", tag, w);
        return w;
    }
    int32_t GetHeight() override
    {
        const int32_t h = area[3] - area[1];
        Log("%s.GetHeight->%d", tag, h);
        return h;
    }
    int32_t *GetAreaPtr() override
    {
        Log("%s.GetAreaPtr", tag);
        return area;
    }
    int32_t *GetScreenAreaPtr() override
    {
        Log("%s.GetScreenAreaPtr", tag);
        return rectA;
    }
    void ScreenToWindow(int32_t *x, int32_t *y) override
    {
        Log("%s.ScreenToWin(%d,%d)", tag, *x, *y);
        *x -= offsetX;
        *y -= offsetY;
    }
    void SetVisible(uint32_t v) override { Log("%s.SetVisible(%u)", tag, v & 0xffu); }
    void Hide() override { Log("%s.Hide", tag); }
};

struct FakeCursorManager : public ifaces::cRZCursorManager {
    bool QueryInterface(uint32_t, void **) override { return false; }
    void vf1_cRZCursorManager() override {}
    uint32_t Release() override { return 1; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    bool AddCursorFromFile(void *, uint32_t) override { return true; }
    bool AddCursor(void *, uint32_t) override { return true; }
    bool RemoveCursor(uint32_t) override { return true; }
    void vf8_cRZCursorManager() override {}
    void *GetCursor(uint32_t id) override
    {
        Log("cursorMgr.GetCursor(%u)", id);
        return reinterpret_cast<void *>(static_cast<uintptr_t>(0x44000000u + id * 4u));
    }
    bool SetCurrentCursor(void *) override { return true; }
    bool SetCurrentCursorById(uint32_t) override { return true; }
    bool PushAutoCursor(uint32_t) override { return true; }
    bool PopAutoCursor() override { return true; }
    void ShowCursor() override {}
    void HideCursor() override {}
    bool IsCursorVisible() override { return true; }
};

struct FakeWinMgr : public ifaces::cIGZWinMgr {
    FakeWin *mainWin = nullptr;
    FakeCursorManager *cursorMgr = nullptr;
    int32_t cursorX = 123;
    int32_t cursorY = 456;
    int32_t scaleDiv = 2;

    void vf0_cIGZWinMgr() override {}
    void vf1_cIGZWinMgr() override {}
    void vf2_cIGZWinMgr() override {}
    void *GetMainWindow() override
    {
        Log("winMgr.GetMainWin");
        return mainWin;
    }
    bool SetMainWindow(void *) override { return true; }
    bool QueryMainWindow(uint32_t, void *) override { return false; }
    void UpdateMainWindow() override {}
    bool SendInputEvent(uint32_t type, uint32_t flags, uint32_t param) override
    {
        Log("winMgr.SendInput(%08x,%s,%08x)", type,
            DescribePtr(reinterpret_cast<const void *>(static_cast<uintptr_t>(flags))).c_str(), param);
        return true;
    }
    bool SendMouseInput(uint32_t, int32_t, int32_t, uint32_t) override { return false; }
    bool SendInputEvent2(uint32_t, uint32_t, uint32_t) override { return false; }
    bool SendWinMessage(void *, uint32_t, uint32_t, uint32_t, uint32_t) override { return false; }
    bool SendWinMessageStruct(void *, void *) override { return false; }
    void PostWinMessage(void *, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void PostWinMessageStruct(void *, void *) override {}
    void DispatchPostedMessages() override {}
    bool DispatchMouseEvent(void *) override { return false; }
    bool DispatchKeyEvent(void *) override { return false; }
    uint32_t GetCanvasState() override { return 0; }
    bool RegisterWindow(void *) override { return false; }
    bool UnregisterWindow(void *) override { return false; }
    void OnWindowRemoved(void *) override {}
    bool DestroyWindow(void *win) override
    {
        Log("winMgr.DestroyWin(%s)", DescribePtr(win).c_str());
        return true;
    }
    bool IsWindowRegistered(void *) override { return false; }
    void *WindowAtPoint(int32_t, int32_t) override { return nullptr; }
    bool SetMouseOverWindow(void *) override { return false; }
    void *GetMouseOverWindow() override { return nullptr; }
    void *GetCanvas() override { return nullptr; }
    void AddTimerWindow(void *) override {}
    void RemoveTimerWindow(void *) override {}
    void *GetCapture() override { return nullptr; }
    bool SetCapture(void *) override { return false; }
    bool ReleaseCapture(void *) override { return false; }
    uint32_t ShowCursor(uint32_t) override { return 0; }
    void *GetCursorManager() override
    {
        Log("winMgr.GetCursorMgr");
        return cursorMgr;
    }
    void GetCursorPos(int32_t *x, int32_t *y) override
    {
        *x = cursorX;
        *y = cursorY;
    }
    void GetCursorPosIn(void *win, int32_t *x, int32_t *y) override
    {
        Log("winMgr.GetCursorPosIn(%s)->(%d,%d)", DescribePtr(win).c_str(), cursorX, cursorY);
        *x = cursorX;
        *y = cursorY;
    }
    void SetCursorPos(int32_t, int32_t) override {}
    void *GetFocus() override { return nullptr; }
    void *SetFocus(void *) override { return nullptr; }
    void *GetKeyboard() override { return nullptr; }
    void AddMessageHook(void *) override {}
    void RemoveMessageHook(void *) override {}
    uint32_t DoModal(void *) override { return 0; }
    bool IsModal() override { return false; }
    uint32_t GetModalDepth() override { return 0; }
    uint32_t DoMessageBox(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override { return 0; }
    bool Unused46(uint32_t, uint32_t, uint32_t) override { return false; }
    bool Unused47(uint32_t, uint32_t, uint32_t) override { return false; }
    float GetUIScale(int32_t *) override { return 1.0f; }
    void ScaleDown(int32_t *x, int32_t *y) override
    {
        Log("winMgr.ScaleDown(%d,%d)", *x, *y);
        *x /= scaleDiv;
        *y /= scaleDiv;
    }
    void ScaleUp(int32_t *, int32_t *) override {}
    void ScaleRectDown(int32_t *) override {}
    void ScaleRectUp(int32_t *) override {}
    void SetDesignHeight(float) override {}
    void ApplyUIScale() override {}
    void ReloadUIScale() override {}
    bool Unused56() override { return false; }
    void Unused57(uint32_t) override {}
    bool Unused58() override { return false; }
    void Unused59(uint32_t) override {}
    bool Unused60() override { return false; }
    void Unused61(uint32_t) override {}
    void Unused62() override {}
    bool PostModalResult(void *, uint32_t) override { return false; }
    void UpdateAllWindows() override {}
    bool DestroyWindowNow(void *) override { return false; }
    bool FlushDeferredDestroys() override { return false; }
    bool IsDestroyDeferred(void *) override { return false; }
    int32_t BeginDeferDestroy() override { return 0; }
    int32_t EndDeferDestroy() override { return 0; }
    void SendTimerMessages() override {}
    bool CallMessageHooks(void *) override { return false; }
    void SetModalResult(uint32_t, uint32_t) override {}
    uint32_t RunModalLoop(void *, void *, uint32_t, uint32_t) override { return 0; }
};

struct FakeCmdLine : public cIGZCmdLine {
    bool showStatus = false;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    int32_t ArgC() const override { return 0; }
    const char *ArgV(int32_t) const override { return ""; }
    bool GetCommandLineText(cIGZString &) const override { return false; }
    int32_t Find(const cIGZString &, bool) const override { return -1; }
    int32_t FindSubString(const cIGZString &, bool) const override { return -1; }
    bool IsSwitchPresent(char, cIGZString &, bool) const override { return false; }
    bool IsSwitchPresent(const cIGZString &sw) const override
    {
        const auto *rz = reinterpret_cast<const cRZString *>(&sw);
        Log("cmdLine.IsSwitch('%s')->%u", rz->mString.c_str(), showStatus ? 1u : 0u);
        return showStatus;
    }
    bool IsSwitchPresent(const cIGZString &, cIGZString &, bool) const override { return false; }
    int32_t GetIndexOfSwitch(char, int32_t) const override { return -1; }
    int32_t GetIndexOfSwitch(const cIGZString &, int32_t) const override { return -1; }
    bool InsertArgument(const cIGZString &, int32_t) override { return false; }
    bool EraseArgument(int32_t) override { return false; }
};

struct FakeUserTool : public cITSUserToolHandler {
    bool handleResult = false;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Start(cIGZUnknown *) override { return false; }
    bool Stop() override { return false; }
    cITSUserTool *GetCurrentTool() override { return nullptr; }
    bool RegisterTool(uint32_t, uint32_t, cIGZUnknown *, uint32_t) override { return false; }
    bool SetToolView(uint32_t, uint32_t, uint32_t) override { return false; }
    bool UnregisterTool(uint32_t, uint32_t) override { return false; }
    void UpdateCurrentTool() override {}
    void DispatchQueued() override {}
    bool DoWinMessage(const WindowMessage *msg) override
    {
        const auto *w = reinterpret_cast<const uint32_t *>(msg);
        Log("tool.DoWinMsg(%08x,%08x,%08x,%08x)->%u", w[0], w[1], w[2], w[3], handleResult ? 1u : 0u);
        return handleResult;
    }
};

struct FakeToolbar : public cITSMainToolbar {
    FakeUserTool *tool = nullptr;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return false; }
    void MarkModified() override {}
    bool IsModified() override { return false; }
    bool IsLotChanged() override { return false; }
    bool SaveTo(cITSObjectFileRef *) override { return false; }
    bool LoadFrom(cITSObjectFileRef *) override { return false; }
    void ResetGameState() override {}
    void SetControlPanel(ifaces::cIGZWin *) override {}
    ifaces::cIGZWin *GetControlPanel() override { return nullptr; }
    void SetController(cIGZUnknown *) override {}
    cIGZUnknown *GetSceneGraphWindow() override { return nullptr; }
    cITSUCPState *GetControlPanelState() override { return nullptr; }
    cIGZUnknown *GetControlPanelWindow(uint32_t) override { return 0; }
    void SetGameSpeed(int32_t, bool, bool) override {}
    void SetPaused(bool, bool) override {}
    void PushPause() override {}
    void PopPause() override {}
    bool PausePushed() override { return false; }
    void SetApplicationActive(bool) override {}
    void OnWindowActivated(bool) override {}
    int32_t PanelMode() override { return 0; }
    uint32_t RequestedPanelMode() override { return 0; }
    void SetPanelMode(uint32_t, bool) override {}
    int32_t Level() override { return 0; }
    void SetLevel(int32_t) override {}
    int32_t View() override { return 0; }
    void SetView(int32_t) override {}
    void SetUnidentifiedB4(uint16_t) override {}
    uint16_t UnidentifiedB4() override { return 0; }
    void SetQuickTips(bool) override {}
    void SetUnidentified9F(bool) override {}
    bool Unidentified9F() override { return false; }
    bool RotatesCameraSims1Way() override { return false; }
    cITSUserToolHandler *GetToolHandler() override
    {
        Log("toolbar.GetTool->%s", DescribePtr(tool).c_str());
        return tool;
    }
    void GoToObject(uint32_t) override {}
    void FollowPerson(ifaces::cITSPerson *) override {}
    void FocusSelected() override {}
    void FollowSelectedPerson(bool) override {}
    void SetFollowedPerson(ifaces::cITSPerson *, bool) override {}
    void SelectNextPerson() override {}
    uint32_t GetFollowedObject() override { return 0; }
    void ShowLivePicture(uint32_t) override {}
    cRZString *GetGameTitle() override { return nullptr; }
    cIGZUnknown *GetEventSink() override { return nullptr; }
    cITSUserToolUndoManager *GetUndoManager() override { return nullptr; }
    void SetRewardToolActive(bool) override {}
    void PlaceReward(uint32_t, bool) override {}
    void SelectBuildTool(uint32_t, cIGZUnknown *) override {}
    void SetTilesUnlocked(bool) override {}
    void SetUnidentifiedAC(bool) override {}
    void SetUnidentifiedAD(bool) override {}
    bool ConstrainsFloorElevation() override { return false; }
    bool AreTilesUnlocked() override { return false; }
    bool SnapsObjectsToGrid() override { return false; }
    bool UnidentifiedAC() override { return false; }
    bool UnidentifiedAD() override { return false; }
    void SetUnidentifiedB0(float) override {}
    bool UnidentifiedB0(float *) override { return false; }
    void SelectBuyTool(uint32_t, cIGZUnknown *) override {}
    void PlaceObject(uint32_t) override {}
    void SetSeasonView(int32_t) override {}
    int32_t SeasonView() override { return 0; }
    int32_t Unidentified68() override { return 0; }
    int32_t Zoom() override { return 0; }
    void SetZoom(int32_t) override {}
    void StepZoom(int32_t) override {}
    void SwitchDayAndNight() override {}
    void SetBuildMode(bool) override {}
    bool IsBuildMode() override { return false; }
    void SetCeilingMode(bool) override {}
    bool IsCeilingMode() override { return false; }
    bool IsUnidentified129Clear() override { return false; }
    void SelectTool(uint32_t, cIGZUnknown *) override {}
    uint32_t PickLotPoint(int32_t, int32_t, int32_t *) override { return 0; }
    void StartTools(cIGZUnknown *) override {}
    void RegisterCameraTools() override {}
    void UnregisterCameraTools() override {}
    cIGZUnknown *GetSceneGraphWindowUnchecked() override { return nullptr; }
    uint32_t RunPaused(void *, bool, uint32_t) override { return 0; }
    uint32_t ShowDialog(const cIGZString *, const cIGZString *, uint32_t, uint32_t, cIGZBuffer *) override { return 0; }
    cITSUIPauseIndicator *GetPauseIndicator() override { return nullptr; }
    cITSWinAnimationRecorder *GetAnimationRecorder() override { return nullptr; }
    cIGZUnknown *UnidentifiedD8() override { return nullptr; }
    void SetUnidentifiedD8(cIGZUnknown *) override {}
    bool ControlsPets() override { return false; }
    cIGZUnknown *GetNeighborhoodPanel() override { return nullptr; }
    void SetNeighborhoodPanel(cIGZUnknown *) override {}
    bool ShowsXRayCursor() override { return false; }
    bool IsRunningDialog() override { return false; }
    bool IsLotTerrainEditEnabled() override { return false; }
    void OnWindowSized(bool) override {}
};

// Minimal fake camera controller manager (cITSCameraControllerManager).
struct FakeCameraControllerMgr : public cITSCameraControllerManager {
    uint32_t refs = 0;
    bool translateResult = false;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log("camMgr.AddRef->%u", refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("camMgr.Release->%u", refs);
        return refs;
    }
    void OnEvent(uint32_t, uint32_t, void *, cIGZUnknown *) override {}
    bool OnQuery(uint32_t, uint32_t, void *) override { return false; }
    void NotifyListeners(uint32_t, uint32_t, void *) override {}
    bool AskListeners(uint32_t, uint32_t, void *) override { return false; }
    void SetAttribute(uint32_t, uint32_t, const nGZEvent::cAttributeValue *) override {}
    void Connect(uint32_t, cIGZUnknown *, uint32_t) override {}
    void Disconnect(uint32_t, cIGZUnknown *, uint32_t) override {}
    void GetAttribute(nGZEvent::cAttributeValue *, uint32_t, uint32_t) override {}
    uint32_t IsActive() override { return 0; }
    uint32_t GetEventCount() override { return 0; }
    nGZEvent::cAttributeIDRange GetEventIds() override { return {nullptr, nullptr, nullptr}; }
    nGZEvent::cEventAttribute GetEventAttribute(uint32_t) override { return {}; }
    bool Init() override { return false; }
    bool Shutdown() override { return false; }
    void LoadConfig(cIGZString *) override {}
    void ActivateNext() override {}
    void ActivatePrevious() override {}
    bool ActivateController(const char *) override { return false; }
    void SetActive(int32_t) override {}
    void AddController(cITSCameraGenericController *) override {}
    void RemoveController(int32_t) override {}
    void SetViewer(nGZSceneGraph::cIViewerRefNode *) override {}
    void Update(uint32_t) override {}
    void Hold() override {}
    void Unhold() override {}
    bool TranslateInput(const nGZEvent::cInputRecord *rec) override
    {
        const auto *w = reinterpret_cast<const uint32_t *>(rec);
        Log("camMgr.TranslateInput(%08x,%08x)->%u", w[0], w[1], translateResult ? 1u : 0u);
        return translateResult;
    }
    void SetClearColor(uint8_t r, uint8_t g, uint8_t b) override { Log("camMgr.SetClearColor(%02x,%02x,%02x)", r, g, b); }
    bool SaveState(ifaces::cIGZOStream *) override { return false; }
    bool LoadState(ifaces::cIGZIStream *) override { return false; }
    void SetControllerParam(const char *, uint32_t) override {}
    nGZSceneGraph::cIViewerRefNode *GetViewer() override { return nullptr; }
    uint32_t GetControllerCount() override { return 0; }
    int32_t FindController(const char *) override { return -1; }
    cITSCameraGenericController *GetController(uint32_t) override { return nullptr; }
    cITSCameraGenericController *GetActiveController() override { return nullptr; }
    int32_t GetActiveIndex() override { return -1; }
    bool IsHeld() override { return false; }
    cITSCameraGenericController *GetPreviousController() override { return nullptr; }
};

// Lightweight fake scene node (root node & light ref node) using raw vtable slots matching cILightRefNode (98 slots).
struct FakeSceneNode {
    void **vt = nullptr;
    const char *tag = "node";
    uint32_t refs = 0;

    static bool __fastcall QI(FakeSceneNode *, void *, uint32_t, void **) { return false; }
    static uint32_t __fastcall AddRef(FakeSceneNode *s, void *)
    {
        ++s->refs;
        Log("%s.AddRef->%u", s->tag, s->refs);
        return s->refs;
    }
    static uint32_t __fastcall Release(FakeSceneNode *s, void *)
    {
        if (s->refs > 0) --s->refs;
        Log("%s.Release->%u", s->tag, s->refs);
        return s->refs;
    }
    static void __fastcall AddChild(FakeSceneNode *s, void *, void *child)
    {
        Log("%s.AddChild(%s)", s->tag, DescribePtr(child).c_str());
    }
    static void __fastcall RemoveChild(FakeSceneNode *s, void *, void *child)
    {
        Log("%s.RemoveChild(%s)", s->tag, DescribePtr(child).c_str());
    }
    static void __fastcall AddLayerBits(FakeSceneNode *s, void *, uint32_t bits)
    {
        Log("%s.AddLayerBits(%08x)", s->tag, bits);
    }
    static void __fastcall SetLightFlag(FakeSceneNode *s, void *, uint8_t v)
    {
        Log("%s.SetLightFlag(%u)", s->tag, v);
    }
    static void __fastcall SetLight(FakeSceneNode *s, void *, void *light)
    {
        Log("%s.SetLight(%s)", s->tag, DescribePtr(light).c_str());
    }
    static void **Table()
    {
        static void *t[99] = {};
        if (!t[0]) {
            t[0] = reinterpret_cast<void *>(&QI);
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[45] = reinterpret_cast<void *>(&AddChild);
            t[46] = reinterpret_cast<void *>(&RemoveChild);
            t[78] = reinterpret_cast<void *>(&AddLayerBits);
            t[91] = reinterpret_cast<void *>(&SetLightFlag);
            t[93] = reinterpret_cast<void *>(&SetLight);
        }
        return t;
    }
    FakeSceneNode() : vt(Table()) {}
    nGZSceneGraph::cICompositionTreeNode *AsTree() { return reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(this); }
    nGZSceneGraph::cILightRefNode *AsLightRef() { return reinterpret_cast<nGZSceneGraph::cILightRefNode *>(this); }
};

struct FakeDrawStateLight {
    void **vt = nullptr;
    const char *tag = "drawState";
    uint32_t refs = 0;

    static uint32_t __fastcall AddRef(FakeDrawStateLight *s, void *)
    {
        ++s->refs;
        Log("%s.AddRef->%u", s->tag, s->refs);
        return s->refs;
    }
    static uint32_t __fastcall Release(FakeDrawStateLight *s, void *)
    {
        if (s->refs > 0) --s->refs;
        Log("%s.Release->%u", s->tag, s->refs);
        return s->refs;
    }
    static void __fastcall SetFirstFlag(FakeDrawStateLight *s, void *, uint8_t v)
    {
        Log("%s.SetFirstFlag(%u)", s->tag, v);
    }
    static void __fastcall SetSecondFlag(FakeDrawStateLight *s, void *, uint8_t v)
    {
        Log("%s.SetSecondFlag(%u)", s->tag, v);
    }
    static void **Table()
    {
        static void *t[44] = {};
        if (!t[1]) {
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[40] = reinterpret_cast<void *>(&SetFirstFlag);
            t[41] = reinterpret_cast<void *>(&SetSecondFlag);
        }
        return t;
    }
    FakeDrawStateLight() : vt(Table()) {}
};

struct FakeViewer {
    void **vt = nullptr;
    float screenOut[3] = {100.7f, -24.9f, 0.5f};

    static void __fastcall SetViewport(FakeViewer *, void *, uint32_t idx, float x, float y, float w, float h)
    {
        Log("viewer.SetViewport(%u,%.2f,%.2f,%.2f,%.2f)", idx, x, y, w, h);
    }
    static float *__fastcall WorldToScreen(FakeViewer *s, void *, float *out, const float *pt, uint32_t idx)
    {
        Log("viewer.WorldToScreen(%.2f,%.2f,%.2f,%u)", pt[0], pt[1], pt[2], idx);
        out[0] = s->screenOut[0] + pt[0];
        out[1] = s->screenOut[1] + pt[1];
        out[2] = s->screenOut[2] + pt[2];
        return out;
    }
    static void **Table()
    {
        static void *t[147] = {};
        if (!t[128]) {
            t[128] = reinterpret_cast<void *>(&SetViewport);
            t[142] = reinterpret_cast<void *>(&WorldToScreen);
        }
        return t;
    }
    FakeViewer() : vt(Table()) {}
    nGZSceneGraph::cIViewerRefNode *AsViewer() { return reinterpret_cast<nGZSceneGraph::cIViewerRefNode *>(this); }
};

// Test-only minimal slot-matched interface views for Lane 1 fakes.
class TestSceneManagerBase : public padslots::PadAfter<cIGZUnknown, 14> {
public:
    virtual nGZSceneGraph::cICompositionTreeNode *GetRootNode() = 0; // slot 17 (+0x44)
    virtual nGZSceneGraph::cIViewerRefNode *GetViewer() = 0;         // slot 18 (+0x48)
};

class TestSGSystemBase : public padslots::PadAfter<cIGZUnknown, 30> {
public:
    virtual TestSceneManagerBase *GetSceneManager() = 0; // slot 33 (+0x84)
    virtual void pad34() {}
    virtual void pad35() {}
    virtual void pad36() {}
    virtual void pad37() {}
    virtual void pad38() {}
    virtual void pad39() {}
    virtual void pad40() {}
    virtual void pad41() {}
    virtual void pad42() {}
    virtual void pad43() {}
    virtual void pad44() {}
    virtual void pad45() {}
    virtual void pad46() {}
    virtual void pad47() {}
    virtual void pad48() {}
    virtual void pad49() {}
    virtual void pad50() {}
    virtual void pad51() {}
    virtual void pad52() {}
    virtual cITSCameraControllerManager *GetCameraControllerManager() = 0; // slot 53 (+0xd4)
};

class TestTutorialManagerBase : public padslots::PadAfter<cIGZUnknown, 12> {
public:
    virtual bool SetHighlightWindow(cIGZUnknown *win) = 0; // slot 15 (+0x3c)
    virtual void pad16() {}
    virtual void ClearTutorialState() = 0;                 // slot 17 (+0x44)
};

class TestGameStateControllerBase : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual uint32_t GetModeId() = 0; // slot 5 (+0x14)
};

class TestCalloutBoxBase : public cIGZUnknown {
public:
    virtual cGZWin *AsIGZWin() = 0;                                                          // slot 3
    virtual void SetBackgroundImage(cIGZUnknown *img, int32_t borderX, int32_t borderY) = 0; // slot 4
    virtual uint32_t pad5() { return 0; }
    virtual void SetTitle(const cIGZString *title) = 0; // slot 6
    virtual uint32_t pad7() { return 0; }
    virtual void SetText(const cIGZString *text) = 0; // slot 8
    virtual uint32_t pad9() { return 0; }
    virtual void pad10(uint32_t) {}
    virtual void pad11(uint32_t) {}
    virtual void SetIconImage(cIGZUnknown *img) = 0; // slot 12
    virtual uint32_t pad13() { return 0; }
    virtual uint32_t pad14() { return 0; }
    virtual uint32_t pad15() { return 0; }
    virtual void pad16(uint32_t, uint32_t, uint32_t) {}
    virtual void SetAnchorPoint(const int32_t *pt) = 0; // slot 17
    virtual uint32_t pad18() { return 0; }
    virtual void pad19(uint32_t) {}
    virtual uint32_t pad20() { return 0; }
    virtual void SetBoundsRect(const int32_t *rect) = 0; // slot 21
};

struct TestCostIndicatorLayout {
    const void *mVTable;
    uint32_t mRefCount;
    uint32_t mUnused08;
    int32_t mAmount;
    int32_t mState;
    uint32_t mMode;
    float mTimeLeftMs;
    int32_t mStartX;
    int32_t mStartY;
    cRZAutoRefCount<cIGZUnknown> mBuffer;
    cRZAutoRefCount<TestCalloutBoxBase> mWin;
    cGZWin *mOwner;
};
static_assert(sizeof(TestCostIndicatorLayout) == sizeof(cTSSceneCostIndicator), "TestCostIndicatorLayout size");

struct FakeSceneManager : public TestSceneManagerBase {
    FakeSceneNode *rootNode = nullptr;
    FakeViewer *viewer = nullptr;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    nGZSceneGraph::cICompositionTreeNode *GetRootNode() override
    {
        Log("sceneMgr.GetRootNode");
        return rootNode ? rootNode->AsTree() : nullptr;
    }
    nGZSceneGraph::cIViewerRefNode *GetViewer() override
    {
        Log("sceneMgr.GetViewer");
        return viewer ? viewer->AsViewer() : nullptr;
    }
};

struct FakeSGSystem : public TestSGSystemBase {
    FakeSceneManager *sceneMgr = nullptr;
    FakeCameraControllerMgr *camMgr = nullptr;
    uint32_t refs = 0;

    nTSSG::cITSSGSystem *AsSGSystem() { return reinterpret_cast<nTSSG::cITSSGSystem *>(this); }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log("sgSys.AddRef->%u", refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("sgSys.Release->%u", refs);
        return refs;
    }
    TestSceneManagerBase *GetSceneManager() override
    {
        Log("sgSys.GetSceneMgr");
        return sceneMgr;
    }
    cITSCameraControllerManager *GetCameraControllerManager() override
    {
        Log("sgSys.GetCamMgr->%s", DescribePtr(camMgr).c_str());
        return camMgr;
    }
};

struct FakePropertyManager : public cIGZPropertyManagerString {
    uint32_t refs = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log("propMgr.AddRef->%u", refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("propMgr.Release->%u", refs);
        return refs;
    }
    cIGZPropertySetString *GetPropertySet() override { return nullptr; }
    bool AddNotification(cIGZMessageTarget2 *target, uint32_t msgType, const GZServiceString *key,
                         void *defaultValue) override
    {
        const auto *any = static_cast<const cIGZAny *>(defaultValue);
        if (any && any->GetType() == 0xcba908e1u) {
            const uint8_t b = *reinterpret_cast<const uint8_t *>(static_cast<const uint8_t *>(defaultValue) + 4);
            Log("propMgr.AddNotif(%s,%08x,'%s',bool=%u)", DescribePtr(target).c_str(), msgType, key->c_str(), b);
        } else if (any && any->GetType() == 0xabc78708u) {
            float f = 0.0f;
            std::memcpy(&f, static_cast<const uint8_t *>(defaultValue) + 4, 4);
            Log("propMgr.AddNotif(%s,%08x,'%s',f32=%.2f)", DescribePtr(target).c_str(), msgType, key->c_str(), f);
        } else {
            Log("propMgr.AddNotif(%s,%08x,'%s',other)", DescribePtr(target).c_str(), msgType, key->c_str());
        }
        return true;
    }
    bool RemoveNotification(cIGZMessageTarget2 *target, uint32_t msgType, const GZServiceString *key) override
    {
        Log("propMgr.RemNotif(%s,%08x,'%s')", DescribePtr(target).c_str(), msgType, key->c_str());
        return true;
    }
    bool RemoveAllNotifications(cIGZMessageTarget2 *) override { return true; }
};

struct FakeAccelMgr : public cITSUIAcceleratorManager {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool LoadAcceleratorResource(uint32_t, void **) override { return false; }
    void AddAccelerator(cIGZWinKeyAccelerator *accel, bool flag) override
    {
        Log("accelMgr.Add(%s,%u)", DescribePtr(accel).c_str(), flag ? 1u : 0u);
    }
    void RemoveAccelerator(cIGZWinKeyAccelerator *accel) override
    {
        Log("accelMgr.Remove(%s)", DescribePtr(accel).c_str());
    }
    void AddNotifications(cIGZMessageTarget2 *, const uint32_t *, int32_t) override {}
    void RemoveNotifications(cIGZMessageTarget2 *, const uint32_t *, int32_t) override {}
    bool TranslateWindowMessage(const WindowMessage *) override { return false; }
};

struct FakeTutorialMgr : public TestTutorialManagerBase {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool SetHighlightWindow(cIGZUnknown *win) override
    {
        Log("tutMgr.SetHighlight(%s)", DescribePtr(win).c_str());
        return true;
    }
    void ClearTutorialState() override { Log("tutMgr.Clear"); }
};

struct FakeUIServiceMgr : public cITSUIServiceManager {
    FakeAccelMgr *accelMgr = nullptr;
    FakeTutorialMgr *tutMgr = nullptr;
    uint32_t refs = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log("uiSvc.AddRef->%u", refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("uiSvc.Release->%u", refs);
        return refs;
    }
    cIGZUnknown *GetService0() override { return nullptr; }
    cIGZUnknown *GetService3() override { return nullptr; }
    cIGZUnknown *GetService2() override { return nullptr; }
    cIGZUnknown *GetService4() override { return nullptr; }
    cIGZUnknown *GetService5() override { return nullptr; }
    cIGZUnknown *GetService6() override
    {
        Log("uiSvc.GetService6->%s", DescribePtr(accelMgr).c_str());
        return accelMgr;
    }
    cIGZUnknown *GetService7() override { return nullptr; }
    cIGZUnknown *GetService8() override { return nullptr; }
    cIGZUnknown *GetService9() override { return nullptr; }
    cIGZUnknown *GetService10() override
    {
        Log("uiSvc.GetService10->%s", DescribePtr(tutMgr).c_str());
        return tutMgr;
    }
    bool AddTickService(cIGZUnknown *) override { return false; }
    bool RemoveTickService(cIGZUnknown *) override { return false; }
};

struct FakeVisualEffect : public cITSVisualEffect {
    uint32_t refs = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log("fx.AddRef->%u", refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("fx.Release->%u", refs);
        return refs;
    }
    void Slot3(uint32_t a) override { Log("fx.Start(%u)", a); }
    void Slot4(uint32_t) override {}
    bool Slot5() override { return false; }
    bool Slot6() override { return false; }
    void SetSuspended(uint32_t) override {}
    void SetHidden(uint32_t) override {}
    void UpdateInside(const fx::EffectsTransform *) override {}
    void UpdateFrom(const fx::EffectsTransform *) override {}
};

struct FakeEffectsManager : public cITSEffectsManager {
    FakeVisualEffect *effect = nullptr;
    bool createResult = true;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return false; }
    bool Shutdown() override { return false; }
    void SetPaths(const char *, const char *) override {}
    void AddPaths(const char *, const char *) override {}
    void SetFlag(uint32_t, bool) override {}
    bool GetFlag(uint32_t) override { return false; }
    void LoadEffects() override {}
    void ParseResources(const void *) override {}
    bool HasEffectVariant(const void *) override { return false; }
    bool HasEffect(const char *) override { return false; }
    bool CreateEffect(uint32_t, uint32_t, void **) override { return false; }
    bool CreateVisualEffect(const char *name, void **out) override
    {
        Log("fxMgr.CreateVisualEffect('%s')->%u", name ? name : "<null>", createResult ? 1u : 0u);
        if (createResult && effect) {
            *out = effect;
            effect->AddRef();
        }
        return createResult;
    }
    void SetState(int32_t) override {}
    void SetMaxDetail(uint32_t) override {}
    void SetDetail(float) override {}
    void SetTimeMode(int32_t) override {}
    void Update(float, float) override {}
    void UpdateMs(uint32_t, uint32_t) override {}
    EffectsParameters *GetParams() override { return nullptr; }
    EffectsParameters *GetParams2() override { return nullptr; }
    int32_t GetState() override { return 0; }
    void *GetBCC() override { return nullptr; }
    void SetSlotObject(int32_t, cIGZUnknown *) override {}
    cIGZUnknown *GetSlotObject(int32_t) override { return nullptr; }
    void SetNamedA(const char *, cIGZUnknown *) override {}
    cIGZUnknown *GetNamedA(const char *) override { return nullptr; }
    void SetNamedB(const char *, cIGZUnknown *) override {}
    cIGZUnknown *GetNamedB(const char *) override { return nullptr; }
    void SetDebugBit(uint32_t, bool) override {}
    bool GetDebugBit(uint32_t) override { return false; }
    void *GetRendererBase() override { return nullptr; }
    uint32_t GetEffectNameCount() override { return 0; }
    void PrintStats(void *) override {}
    void ListActive(void *, const char *) override {}
    void ListEffects(void *, const char *) override {}
    int32_t CopyEffectNames(char **, int32_t, int32_t, const char *) override { return 0; }
    void SetScene(cIGZUnknown *) override {}
    void SetCamera(cIGZUnknown *) override {}
    void SetCameraAndRefresh(cIGZUnknown *) override {}
    cIGZUnknown *GetScene() override { return nullptr; }
    cIGZUnknown *GetCamera() override { return nullptr; }
    int32_t GetDebugValue() override { return 0; }
};

struct FakeCommonSystem : public cITSCommonSystem {
    FakeEffectsManager *fxMgr = nullptr;
    uint32_t refs = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log("commonSys.AddRef->%u", refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("commonSys.Release->%u", refs);
        return refs;
    }
    cIGZUnknown *GetCameraControllerManager() override { return nullptr; }
    cIGZUnknown *GetEffectsManager() override
    {
        Log("commonSys.GetEffectsMgr->%s", DescribePtr(fxMgr).c_str());
        return fxMgr;
    }
    cIGZUnknown *GetRenderTargetTextureManager() override { return nullptr; }
    bool CollectTextureKeys(cIGZUnknown *, CommonTextureKeys *) override { return false; }
    uint32_t NextId() override { return 0; }
    bool IsValidId(uint32_t) override { return false; }
    bool ReadAppDword(const char *, uint32_t *, const char *) override { return false; }
    bool ReadAppString(const char *, cIGZString *, const char *) override { return false; }
    bool ReadAppStringAny(const char *, cIGZString *, const char *) override { return false; }
    bool WriteAppString(const char *, cIGZString *, const char *) override { return false; }
    bool ReadProductDword(const char *, const char *, uint32_t *, const char *) override { return false; }
    bool ReadProductString(const char *, const char *, cIGZString *, const char *) override { return false; }
    bool ReadProductStringAny(const char *, const char *, cIGZString *, const char *) override { return false; }
    bool WriteProductString(const char *, const char *, cIGZString *, const char *) override { return false; }
    bool GetRegionCode(cIGZString *) override { return false; }
    uint32_t GetRegion() override { return 1; }
    bool GetContentVersions(cIGZString *) override { return false; }
    cIGZUnknown *GetStringPool() override { return nullptr; }
    bool GetUserGuid(uint32_t *) override { return false; }
};

struct FakeGameStateController : public TestGameStateControllerBase {
    uint32_t modeId = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetModeId() override
    {
        Log("stateCtrl.GetModeId->%08x", modeId);
        return modeId;
    }
};

struct FakeGlobals {
    void **vt = nullptr;
    FakeGameStateController *stateCtrl = nullptr;

    static void *__fastcall GetGameStateController(FakeGlobals *s, void *)
    {
        Log("globals.GetStateCtrl->%s", DescribePtr(s->stateCtrl).c_str());
        return s->stateCtrl;
    }
    static void **Table()
    {
        static void *t[24] = {};
        if (!t[23]) t[23] = reinterpret_cast<void *>(&GetGameStateController);
        return t;
    }
    FakeGlobals() : vt(Table()) {}
};

// Fake for unknown service (0x9c55e5f5, 0x1c55e5ec) with slot 5 (+0x14, ret 4).
struct FakeUnknownService {
    void **vt = nullptr;
    uint32_t refs = 0;

    static uint32_t __fastcall AddRef(FakeUnknownService *s, void *)
    {
        ++s->refs;
        Log("unkSvc.AddRef->%u", s->refs);
        return s->refs;
    }
    static uint32_t __fastcall Release(FakeUnknownService *s, void *)
    {
        if (s->refs > 0) --s->refs;
        Log("unkSvc.Release->%u", s->refs);
        return s->refs;
    }
    static void __fastcall Slot5(FakeUnknownService *, void *, uint32_t v) { Log("unkSvc.Slot5(%u)", v); }
    static void **Table()
    {
        static void *t[6] = {};
        if (!t[1]) {
            t[1] = reinterpret_cast<void *>(&AddRef);
            t[2] = reinterpret_cast<void *>(&Release);
            t[5] = reinterpret_cast<void *>(&Slot5);
        }
        return t;
    }
    FakeUnknownService() : vt(Table()) {}
};

struct FakeCalloutBox : public TestCalloutBoxBase {
    const char *tag = "callout";
    FakeWin win;
    uint32_t refs = 0;

    void ResetBox(const char *t, const char *wt)
    {
        tag = t;
        refs = 0;
        win.ResetWin(wt);
    }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        ++refs;
        Log("%s.AddRef->%u", tag, refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("%s.Release->%u", tag, refs);
        return refs;
    }
    cGZWin *AsIGZWin() override
    {
        Log("%s.AsIGZWin", tag);
        return &win;
    }
    void SetBackgroundImage(cIGZUnknown *img, int32_t bx, int32_t by) override
    {
        Log("%s.SetBg(%s,%d,%d)", tag, DescribePtr(img).c_str(), bx, by);
    }
    void SetTitle(const cIGZString *title) override
    {
        const auto *rz = reinterpret_cast<const cRZString *>(title);
        Log("%s.SetTitle('%s')", tag, rz ? rz->mString.c_str() : "<null>");
    }
    void SetText(const cIGZString *text) override
    {
        const auto *rz = reinterpret_cast<const cRZString *>(text);
        Log("%s.SetText('%s')", tag, rz ? rz->mString.c_str() : "<null>");
    }
    void SetIconImage(cIGZUnknown *img) override { Log("%s.SetIcon(%s)", tag, DescribePtr(img).c_str()); }
    void SetAnchorPoint(const int32_t *pt) override { Log("%s.SetAnchor(%d,%d)", tag, pt[0], pt[1]); }
    void SetBoundsRect(const int32_t *r) override
    {
        Log("%s.SetBounds(%d,%d,%d,%d)", tag, r[0], r[1], r[2], r[3]);
    }
};

struct FakeMessage2 : public cIGZMessage2Standard {
    const char *tag = "msg";
    bool acceptQI = true;
    uint32_t type = 0;
    uint32_t data1 = 0;
    void *void1 = nullptr;
    bool hasData2 = false;
    void *void2 = nullptr;
    uint32_t refs = 0;

    bool QueryInterface(uint32_t riid, void **out) override
    {
        Log("%s.QI(%08x)->%u", tag, riid, (acceptQI && riid == cIGZMessage2Standard::kIid) ? 1u : 0u);
        if (acceptQI && riid == cIGZMessage2Standard::kIid) {
            *out = this;
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        ++refs;
        Log("%s.AddRef->%u", tag, refs);
        return refs;
    }
    uint32_t Release() override
    {
        if (refs > 0) --refs;
        Log("%s.Release->%u", tag, refs);
        return refs;
    }
    bool Create(uint32_t, void **) override { return false; }
    uint32_t GetType() override
    {
        Log("%s.GetType->%08x", tag, type);
        return type;
    }
    uint32_t SetType(uint32_t t) override
    {
        type = t;
        return t;
    }
    bool IsEqual(cIGZMessage2 *) override { return false; }
    bool IsLess(cIGZMessage2 *) override { return false; }
    bool HasData1() override { return true; }
    uint32_t GetData1() override
    {
        Log("%s.GetData1->%08x", tag, data1);
        return data1;
    }
    void *GetVoid1() override
    {
        Log("%s.GetVoid1", tag);
        return void1;
    }
    void SetData1(uint32_t v) override { data1 = v; }
    void SetVoid1(void *v) override { void1 = v; }
    bool HasData2() override
    {
        Log("%s.HasData2->%u", tag, hasData2 ? 1u : 0u);
        return hasData2;
    }
    uint32_t GetData2() override { return 0; }
    void *GetVoid2() override
    {
        Log("%s.GetVoid2->%s", tag, DescribePtr(void2).c_str());
        return void2;
    }
    void SetData2(uint32_t) override {}
    void SetVoid2(void *v) override { void2 = v; }
    bool HasData3() override { return false; }
    uint32_t GetData3() override { return 0; }
    void *GetVoid3() override { return nullptr; }
    void SetData3(uint32_t) override {}
    void SetVoid3(void *) override {}
    bool HasData4() override { return false; }
    uint32_t GetData4() override { return 0; }
    void *GetVoid4() override { return nullptr; }
    void SetData4(uint32_t) override {}
    void SetVoid4(void *) override {}
    bool HasString() override { return false; }
    bool GetString(uint32_t, void **) override { return false; }
    void SetString(const cIGZString *) override {}
    bool HasIGZUnknown() override { return false; }
    cIGZUnknown *GetIGZUnknown() override { return nullptr; }
    void SetIGZUnknown(cIGZUnknown *) override {}
    bool HasExtra() override { return false; }
    bool GetExtra(uint32_t, void **) override { return false; }
    void SetExtra(cIGZUnknown *) override {}
};

struct FakeMessageServer : public ifaces::cIGZMessageServer2 {
    bool QueryInterface(uint32_t, void **) override { return false; }
    void vf1_cIGZMessageServer2() override {}
    uint32_t Release() override { return 1; }
    bool MessageSend(void *m) override
    {
        auto *const msg = reinterpret_cast<cIGZMessage2Standard *>(m);
        Log("msgSrv.Send(type=%08x,hasD1=%u,d1=%08x)", msg->GetType(), msg->HasData1() ? 1u : 0u, msg->GetData1());
        return true;
    }
    bool MessagePost(void *, bool) override { return true; }
    bool AddNotification(ifaces::cIGZMessageTarget2 *, uint32_t) override { return true; }
    bool RemoveNotification(ifaces::cIGZMessageTarget2 *, uint32_t) override { return true; }
    int32_t GeneralMessagePostToTarget(void *, ifaces::cIGZMessageTarget2 *) override { return 0; }
    int32_t CancelGeneralMessagePostsToTarget(ifaces::cIGZMessageTarget2 *) override { return 0; }
    bool OnTick(uint32_t) override { return true; }
    uint32_t GetMessageQueueSize() override { return 0; }
    void vf11_cIGZMessageServer2() override {}
    void vf12_cIGZMessageServer2() override {}
    bool CreateMessage(uint32_t, uint32_t, void **) override { return false; }
};

struct FakeCOM : public cIGZCOM {
    FakeSceneNode *lightRefNode = nullptr;
    FakeDrawStateLight *drawStateLight = nullptr;
    FakeCalloutBox *callouts[4] = {};
    int calloutNext = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetClassObject(uint32_t clsid, uint32_t iid, void **ppv) override
    {
        Log("com.GetClassObject(%08x,%08x)", clsid, iid);
        if (clsid == cTSWinSceneGraph::kLightRefNodeClassId && iid == cTSWinSceneGraph::kLightRefNodeIid &&
            lightRefNode) {
            *ppv = lightRefNode;
            FakeSceneNode::AddRef(lightRefNode, nullptr);
            return 1;
        }
        if (clsid == cTSWinSceneGraph::kDrawStateLightClassId && iid == cTSWinSceneGraph::kDrawStateLightIid &&
            drawStateLight) {
            *ppv = drawStateLight;
            FakeDrawStateLight::AddRef(drawStateLight, nullptr);
            return 1;
        }
        if (clsid == cTSWinSceneGraph::kCalloutClassId && iid == cTSWinSceneGraph::kCalloutIid) {
            FakeCalloutBox *c = callouts[calloutNext % 4];
            ++calloutNext;
            *ppv = c;
            if (c) c->AddRef();
            return c != nullptr ? 1u : 0u;
        }
        *ppv = nullptr;
        return 0;
    }
    cIGZFrameWork *FrameWork() override { return nullptr; }
    bool AddLibrary(const cIGZString &) override { return false; }
    void FreeUnusedLibraries() override {}
    bool CreateGuid(uint32_t *) override { return false; }
    bool CreateGuids(uint32_t *, uint32_t) override { return false; }
    bool RealInit() override { return false; }
    void RealShutdown() override {}
    void SetServiceRunning(bool) override {}
    uint32_t EnumerateLibraries(LibraryCallback, void *) override { return 0; }
    uint32_t EnumerateLibrariesToArray(void **, uint32_t *) override { return 0; }
};

struct FakeFramework : public cIGZFrameWork {
    FakeCmdLine *cmdLine = nullptr;
    FakePropertyManager *propMgr = nullptr;
    FakeUIServiceMgr *uiSvcMgr = nullptr;
    FakeCommonSystem *commonSys = nullptr;
    FakeUnknownService *unkSvc = nullptr;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool AddSystemService(cIGZSystemService *) override { return false; }
    bool RemoveSystemService(cIGZSystemService *) override { return false; }
    bool GetSystemService(uint32_t id, uint32_t iid, void **out) override
    {
        Log("fw.GetService(%08x,%08x)", id, iid);
        if (id == 0x0ac1887e && iid == cIGZPropertyManagerString::kIid && propMgr) {
            *out = propMgr;
            propMgr->AddRef();
            return true;
        }
        if (id == cTSUIServiceManager::kServiceId && iid == cITSUIServiceManager::kIid && uiSvcMgr) {
            *out = uiSvcMgr;
            uiSvcMgr->AddRef();
            return true;
        }
        if (id == cTSCommonSystem::kServiceId && iid == cITSCommonSystem::kIid && commonSys) {
            *out = commonSys;
            commonSys->AddRef();
            return true;
        }
        if (id == 0x9c55e5f5 && iid == 0x1c55e5ec && unkSvc) {
            *out = unkSvc;
            FakeUnknownService::AddRef(unkSvc, nullptr);
            return true;
        }
        *out = nullptr;
        return false;
    }
    bool EnumSystemServices(cIGZUnknownEnumerator *, uint32_t, uint32_t) override { return false; }
    bool AddHook(cIGZFrameWorkHooks *) override { return false; }
    bool RemoveHook(cIGZFrameWorkHooks *) override { return false; }
    bool AddToTick(cIGZSystemService *) override { return false; }
    bool RemoveFromTick(cIGZSystemService *) override { return false; }
    bool AddToOnIdle(cIGZSystemService *) override { return false; }
    bool RemoveFromOnIdle(cIGZSystemService *) override { return false; }
    uint32_t GetOnIdleInterval() override { return 0; }
    void SetOnIdleInterval(int32_t) override {}
    void OnTick(uint32_t) override {}
    void OnIdle() override {}
    uint8_t IsTickEnabled() override { return 0; }
    void ToggleTick(uint32_t) override {}
    void Quit(int32_t) override {}
    void AbortiveQuit(int32_t) override {}
    cIGZCmdLine *CommandLine() override
    {
        Log("fw.CommandLine");
        return cmdLine;
    }
    uint8_t IsInstall() override { return 0; }
    cIGZCOM *GetCOMObject() override { return nullptr; }
    uint32_t GetState() override { return 0; }
    void *GetDebugStream() override { return nullptr; }
    void *DefaultDebugStream() override { return nullptr; }
    void *DebugStream() override { return nullptr; }
    void SetDebugStream(void *) override {}
    bool SetDebugLevel(int32_t) override { return false; }
    int32_t GetDebugLevel() override { return 0; }
    void *StdOut() override { return nullptr; }
    void *StdErr() override { return nullptr; }
    void *StdIn() override { return nullptr; }
    bool GetStream(uint32_t, uint32_t, void **) override { return false; }
    bool SetStream(uint32_t, void *) override { return false; }
    void SetApplication(cIGZApp *) override {}
    cIGZApp *Application() override { return nullptr; }
    void ReportException(const char *) override {}
    void *ExceptionNotificationObj() override { return nullptr; }
};

// ---- World & stand-ins ----
struct World {
    FakeFramework fw;
    FakeCOM com;
    FakeCmdLine cmdLine;
    FakeWinMgr winMgr;
    FakeCursorManager cursorMgr;
    FakeWin mainWin, parentWin;
    FakePropertyManager propMgr;
    FakeUIServiceMgr uiSvcMgr;
    FakeAccelMgr accelMgr;
    FakeTutorialMgr tutMgr;
    FakeCommonSystem commonSys;
    FakeEffectsManager fxMgr;
    FakeVisualEffect visualFx;
    FakeGlobals globals;
    FakeGameStateController stateCtrl;
    FakeUnknownService unkSvc;
    FakeToolbar toolbar;
    FakeUserTool userTool;
    FakeSGSystem sgSys;
    FakeSceneManager sceneMgr;
    FakeCameraControllerMgr camMgr;
    FakeSceneNode rootNode, lightRefNode;
    FakeDrawStateLight drawStateLight;
    FakeViewer viewer;
    FakeMessageServer msgSrv;
    FakeCalloutBox callouts[4];
    FakeUnknown bgA, bgB, iconRes, accelRes, accelOld, costBuf, costRes, dimRes, floatCost1, floatCost2;

    void *sgSystemAnswer = nullptr;
    void *toolbarAnswer = nullptr;
    void *msgSrvAnswer = nullptr;
    bool gzWinActivateAnswer = true;
    bool gzWinTeardownAnswer = true;
    uint32_t gzWinDoMsgAnswer = 0;
    bool gzWinQIAnswer = false;
    bool loadAccelSucceed = true;
    uint32_t elapsedAnswer = 1000;
    uint32_t tooltipElapsed[8] = {50, 50, 50, 50, 50, 50, 50, 50};
    int tooltipElapsedIdx = 0;
    int32_t initArea[4] = {0, 0, 800, 600};
    uint32_t initF4 = 0x00112233u;

    void Reset(uint32_t seed)
    {
        std::mt19937 rng(seed);
        ClearNames();
        fw = FakeFramework{};
        com = FakeCOM{};
        cmdLine = FakeCmdLine{};
        winMgr = FakeWinMgr{};
        cursorMgr = FakeCursorManager{};
        mainWin.ResetWin("mainWin");
        parentWin.ResetWin("parentWin");
        propMgr = FakePropertyManager{};
        uiSvcMgr = FakeUIServiceMgr{};
        accelMgr = FakeAccelMgr{};
        tutMgr = FakeTutorialMgr{};
        commonSys = FakeCommonSystem{};
        fxMgr = FakeEffectsManager{};
        visualFx = FakeVisualEffect{};
        globals = FakeGlobals{};
        stateCtrl = FakeGameStateController{};
        unkSvc = FakeUnknownService{};
        toolbar = FakeToolbar{};
        userTool = FakeUserTool{};
        sgSys = FakeSGSystem{};
        sceneMgr = FakeSceneManager{};
        camMgr = FakeCameraControllerMgr{};
        rootNode = FakeSceneNode{};
        lightRefNode = FakeSceneNode{};
        drawStateLight = FakeDrawStateLight{};
        viewer = FakeViewer{};
        msgSrv = FakeMessageServer{};

        rootNode.tag = "rootNode";
        lightRefNode.tag = "lightRef";
        drawStateLight.tag = "drawState";
        bgA.tag = "bgA";
        bgB.tag = "bgB";
        iconRes.tag = "iconRes";
        accelRes.tag = "accelRes";
        accelOld.tag = "accelOld";
        costBuf.tag = "costBuf";
        costRes.tag = "costRes";
        dimRes.tag = "dimRes";
        floatCost1.tag = "floatCost1";
        floatCost2.tag = "floatCost2";
        bgA.refs = bgB.refs = iconRes.refs = accelRes.refs = accelOld.refs = 0;
        costBuf.refs = costRes.refs = dimRes.refs = floatCost1.refs = floatCost2.refs = 0;

        static const char *kCalloutTags[4] = {"callout0", "callout1", "callout2", "callout3"};
        static const char *kCalloutWinTags[4] = {"calloutWin0", "calloutWin1", "calloutWin2", "calloutWin3"};
        for (int i = 0; i < 4; ++i) {
            callouts[i].ResetBox(kCalloutTags[i], kCalloutWinTags[i]);
            com.callouts[i] = &callouts[i];
            Name(&callouts[i], kCalloutTags[i]);
            Name(&callouts[i].win, kCalloutWinTags[i]);
        }

        winMgr.mainWin = &mainWin;
        winMgr.cursorMgr = &cursorMgr;
        sceneMgr.rootNode = &rootNode;
        sceneMgr.viewer = &viewer;
        sgSys.sceneMgr = &sceneMgr;
        sgSys.camMgr = &camMgr;
        toolbar.tool = &userTool;
        uiSvcMgr.accelMgr = &accelMgr;
        uiSvcMgr.tutMgr = &tutMgr;
        commonSys.fxMgr = &fxMgr;
        fxMgr.effect = &visualFx;
        globals.stateCtrl = &stateCtrl;

        fw.cmdLine = &cmdLine;
        fw.propMgr = &propMgr;
        fw.uiSvcMgr = &uiSvcMgr;
        fw.commonSys = &commonSys;
        fw.unkSvc = &unkSvc;

        com.lightRefNode = &lightRefNode;
        com.drawStateLight = &drawStateLight;
        com.calloutNext = 0;

        sgSystemAnswer = &sgSys;
        toolbarAnswer = &toolbar;
        msgSrvAnswer = &msgSrv;
        gzWinActivateAnswer = true;
        gzWinTeardownAnswer = true;
        gzWinDoMsgAnswer = 0;
        gzWinQIAnswer = false;
        loadAccelSucceed = true;
        elapsedAnswer = 1000u + (rng() % 500u);
        tooltipElapsedIdx = 0;
        for (int i = 0; i < 8; ++i) tooltipElapsed[i] = 50u;
        initArea[0] = 0;
        initArea[1] = 0;
        initArea[2] = 800;
        initArea[3] = 600;
        initF4 = 0xaa112233u;

        Name(&winMgr, "winMgr");
        Name(&mainWin, "mainWin");
        Name(&parentWin, "parentWin");
        Name(&sgSys, "sgSys");
        Name(&sceneMgr, "sceneMgr");
        Name(&camMgr, "camMgr");
        Name(&rootNode, "rootNode");
        Name(&lightRefNode, "lightRef");
        Name(&drawStateLight, "drawState");
        Name(&toolbar, "toolbar");
        Name(&userTool, "userTool");
        Name(&uiSvcMgr, "uiSvc");
        Name(&accelMgr, "accelMgr");
        Name(&tutMgr, "tutMgr");
        Name(&commonSys, "commonSys");
        Name(&fxMgr, "fxMgr");
        Name(&visualFx, "fx");
        Name(&stateCtrl, "stateCtrl");
        Name(&unkSvc, "unkSvc");
        Name(&bgA, "bgA");
        Name(&bgB, "bgB");
        Name(&iconRes, "iconRes");
        Name(&accelRes, "accelRes");
        Name(&accelOld, "accelOld");
        Name(&costBuf, "costBuf");
        Name(&costRes, "costRes");
        Name(&dimRes, "dimRes");
        Name(&floatCost1, "floatCost1");
        Name(&floatCost2, "floatCost2");

        *GameAddress<void *>(0x10c9378) = &fw;
        ts2_rva_10dc090 = nullptr;
    }
};

inline World *gW = nullptr;

// ---- Stand-in functions ----
inline void __fastcall StandGZWinCtor(void *self, void *)
{
    Log("cGZWin.ctor(%s)", DescribePtr(self).c_str());
    std::memset(static_cast<uint8_t *>(self) + 4, 0, 0xf4);
    *reinterpret_cast<void **>(self) = GameAddress<void>(cGZWin::kVTable);
    if (gW) {
        *reinterpret_cast<void **>(static_cast<uint8_t *>(self) + 0x04) = &gW->winMgr;
        *reinterpret_cast<void **>(static_cast<uint8_t *>(self) + 0x58) = &gW->parentWin;
        std::memcpy(static_cast<uint8_t *>(self) + 0xc8, gW->initArea, 16);
        *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(self) + 0xf4) = gW->initF4;
    }
}

inline void __fastcall StandGZWinDtor(void *self, void *)
{
    Log("cGZWin.dtor(%s)", DescribePtr(self).c_str());
    *reinterpret_cast<void **>(self) = GameAddress<void>(cGZWin::kVTable);
}

inline bool __fastcall StandGZWinQI(void *self, void *, uint32_t riid, void **ppv)
{
    Log("cGZWin.QI(%s,%08x,ppv=%s)->%u", DescribePtr(self).c_str(), riid, ppv ? "nonnull" : "null",
        (gW && gW->gzWinQIAnswer) ? 1u : 0u);
    if (gW && gW->gzWinQIAnswer && ppv) {
        *ppv = self;
        return true;
    }
    return false;
}

inline uint32_t __fastcall StandGZWinDoMsg(void *self, void *, void *msg)
{
    const auto *w = static_cast<const uint32_t *>(msg);
    const uint32_t r = gW ? gW->gzWinDoMsgAnswer : 0u;
    Log("cGZWin.DoMsg(%s,%08x)->%u", DescribePtr(self).c_str(), w[0], r);
    return r;
}

inline bool __fastcall StandGZWinActivate(void *self, void *)
{
    const bool r = gW ? gW->gzWinActivateAnswer : true;
    Log("cGZWin.Activate(%s)->%u", DescribePtr(self).c_str(), r ? 1u : 0u);
    return r;
}

inline bool __fastcall StandGZWinTeardown(void *self, void *)
{
    const bool r = gW ? gW->gzWinTeardownAnswer : true;
    Log("cGZWin.Teardown(%s)->%u", DescribePtr(self).c_str(), r ? 1u : 0u);
    return r;
}

inline uint32_t __fastcall StandGZWinSetArea(void *self, void *, int32_t l, int32_t t, int32_t r, int32_t b)
{
    Log("cGZWin.SetArea(%s,%d,%d,%d,%d)", DescribePtr(self).c_str(), l, t, r, b);
    auto *area = reinterpret_cast<int32_t *>(static_cast<uint8_t *>(self) + 0xc8);
    area[0] = l;
    area[1] = t;
    area[2] = r;
    area[3] = b;
    return 1;
}

inline uint32_t __fastcall StandGZWinSetFlag(void *self, void *, uint32_t mask, uint32_t value)
{
    Log("cGZWin.SetFlag(%08x,%u)", mask, value & 0xffu);
    auto *flags = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(self) + 0xe8);
    if (value & 0xffu) *flags |= mask;
    else *flags &= ~mask;
    return *flags;
}

inline uint32_t __fastcall StandGZWinInsertChild(void *self, void *, void *child)
{
    Log("cGZWin.InsertChild(%s,%s)", DescribePtr(self).c_str(), DescribePtr(child).c_str());
    return 1;
}

inline uint32_t __fastcall StandGZWinDestroyWin(void *self, void *, void *win)
{
    Log("cGZWin.DestroyWin(%s,%s)", DescribePtr(self).c_str(), DescribePtr(win).c_str());
    return 1;
}

inline void __fastcall StandGZWinSetCursor(void *self, void *, void *cursor, bool apply)
{
    Log("cGZWin.SetCursor(%08x,%u)", static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cursor)), apply ? 1u : 0u);
    static_cast<cGZWin *>(self)->mCursor = static_cast<cIGZCursor *>(cursor);
}

inline void *__cdecl StandGetDirectorFramework() { return gW ? static_cast<void *>(&gW->com) : nullptr; }
inline void *__cdecl StandGetCachedStateService() { return gW ? gW->sgSystemAnswer : nullptr; }
inline void *__cdecl StandGetCachedSingletonB() { return gW ? gW->toolbarAnswer : nullptr; }
inline void *__cdecl StandGetCachedSingleton() { return gW ? static_cast<void *>(&gW->globals) : nullptr; }
inline void *__cdecl StandGetCachedMessageServer() { return gW ? gW->msgSrvAnswer : nullptr; }
inline void *__cdecl StandGetCachedServiceObjectD() { return gW ? static_cast<void *>(&gW->winMgr) : nullptr; }

inline void __fastcall StandWalkSlot5(MessageIdSet *self, void *, uint32_t arg, void *obj)
{
    auto *set = reinterpret_cast<const std::set<uint32_t> *>(self);
    Log("walk5(%s,%s,n=%u)", DescribePtr(reinterpret_cast<const void *>(static_cast<uintptr_t>(arg))).c_str(),
        DescribePtr(obj).c_str(), static_cast<unsigned>(set->size()));
    for (uint32_t id : *set) Log("  walk5.id=%08x", id);
}

inline void __fastcall StandWalkSlot6(MessageIdSet *self, void *, uint32_t arg, void *obj)
{
    auto *set = reinterpret_cast<const std::set<uint32_t> *>(self);
    Log("walk6(%s,%s,n=%u)", DescribePtr(reinterpret_cast<const void *>(static_cast<uintptr_t>(arg))).c_str(),
        DescribePtr(obj).c_str(), static_cast<unsigned>(set->size()));
    for (uint32_t id : *set) Log("  walk6.id=%08x", id);
}

inline void __fastcall StandStopwatchStart(cRZStopwatch *self, void *)
{
    Log("sw.Start(%s)", DescribePtr(self).c_str());
    self->mStart = 12345;
}

inline void __fastcall StandStopwatchStop(cRZStopwatch *self, void *)
{
    Log("sw.Stop(%s)", DescribePtr(self).c_str());
    self->mStart = 0;
}

inline uint32_t __fastcall StandStopwatchElapsed(const cRZStopwatch *self, void *)
{
    uint32_t v = gW ? gW->elapsedAnswer : 0;
    if (gW && gSelf) {
        const auto addr = reinterpret_cast<uintptr_t>(self);
        const auto base = reinterpret_cast<uintptr_t>(gSelf);
        if (addr < base || addr >= base + cTSWinSceneGraph::kSize) {
            v = gW->tooltipElapsed[gW->tooltipElapsedIdx % 8];
            ++gW->tooltipElapsedIdx;
        }
    }
    Log("sw.Elapsed(%s)->%u", DescribePtr(self).c_str(), v);
    return v;
}

inline bool __cdecl StandLoadUIRes(uint32_t resId, uint32_t resType, void **out, uint32_t group)
{
    Log("LoadUIRes(%08x,%08x,%08x)", resId, resType, group);
    if (!gW || !out) return false;
    FakeUnknown *obj = nullptr;
    if (resId == cTSWinSceneGraph::kTooltipBgAResId) obj = &gW->bgA;
    else if (resId == cTSWinSceneGraph::kTooltipBgBResId) obj = &gW->bgB;
    else obj = &gW->iconRes;
    *out = obj;
    obj->AddRef();
    return true;
}

inline bool __cdecl StandLoadAccelRes(uint32_t resId, void **out)
{
    Log("LoadAccelRes(%08x)", resId);
    if (!gW || !out || !gW->loadAccelSucceed) return false;
    *out = &gW->accelRes;
    gW->accelRes.AddRef();
    return true;
}

// Stand-ins for Lane 2/3 callees invoked by TS-WIN-1.
inline uint32_t __fastcall StandCostIndAddRef(void *p, void *)
{
    auto *rc = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(p) + 4);
    ++(*rc);
    Log("costIndObj.AddRef->%u", *rc);
    return *rc;
}
inline uint32_t __fastcall StandCostIndRelease(void *p, void *)
{
    auto *rc = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(p) + 4);
    const uint32_t n = --(*rc);
    Log("costIndObj.Release->%u", n);
    if (n == 0) ::operator delete(p, 0x30);
    return n;
}
inline void *__fastcall StandCostIndCtor(void *raw, void *)
{
    Log("costInd.ctor");
    std::memset(raw, 0, 0x30);
    static void *vt[4] = {};
    if (!vt[1]) {
        vt[1] = reinterpret_cast<void *>(&StandCostIndAddRef);
        vt[2] = reinterpret_cast<void *>(&StandCostIndRelease);
    }
    *reinterpret_cast<void **>(raw) = vt;
    return raw;
}

inline bool __fastcall StandCostIndInit(void *, void *, void *owner)
{
    Log("costInd.Init(%s)", DescribePtr(owner).c_str());
    return true;
}

inline uint32_t __fastcall StandDimIndAddRef(void *p, void *)
{
    auto *rc = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(p) + 4);
    ++(*rc);
    Log("dimIndObj.AddRef->%u", *rc);
    return *rc;
}
inline uint32_t __fastcall StandDimIndRelease(void *p, void *)
{
    auto *rc = reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(p) + 4);
    const uint32_t n = --(*rc);
    Log("dimIndObj.Release->%u", n);
    if (n == 0) ::operator delete(p, 0x38);
    return n;
}
inline void *__fastcall StandDimIndCtor(void *raw, void *)
{
    Log("dimInd.ctor");
    std::memset(raw, 0, 0x38);
    static void *vt[4] = {};
    if (!vt[1]) {
        vt[1] = reinterpret_cast<void *>(&StandDimIndAddRef);
        vt[2] = reinterpret_cast<void *>(&StandDimIndRelease);
    }
    *reinterpret_cast<void **>(raw) = vt;
    return raw;
}

inline bool __fastcall StandDimIndInit(void *, void *, void *owner)
{
    Log("dimInd.Init(%s)", DescribePtr(owner).c_str());
    return true;
}

inline void __fastcall StandCostShow(void *ind, void *) { Log("costInd.Show(%s)", DescribePtr(ind).c_str()); }
inline void __fastcall StandCostHide(void *ind, void *) { Log("costInd.Hide(%s)", DescribePtr(ind).c_str()); }
inline void __fastcall StandTickCosts(void *self, void *, float dt)
{
    Log("tickCosts(%s,%.4f)", DescribePtr(self).c_str(), dt);
}
inline void __fastcall StandTickDims(void *self, void *, float dt)
{
    Log("tickDims(%s,%.4f)", DescribePtr(self).c_str(), dt);
}
inline void __fastcall StandFloatCostWorld(void *self, void *, int32_t amount, void *pos)
{
    Log("floatCostWorld(%s,%d,%s)", DescribePtr(self).c_str(), amount, DescribePtr(pos).c_str());
}
inline void __fastcall StandFloatCostCursor(void *self, void *, int32_t amount)
{
    Log("floatCostCursor(%s,%d)", DescribePtr(self).c_str(), amount);
}

inline void *__cdecl StandRZMalloc(uint32_t size) { return std::malloc(size ? size : 1); }
inline void __cdecl StandRZFree(void *p) { std::free(p); }
inline void *__stdcall StandSvcAlloc(uint32_t size, uint32_t) { return std::malloc(size ? size : 1); }
inline void __stdcall StandSvcFree(void *p, uint32_t) { std::free(p); }

struct StandIns {
    void *savedFw = nullptr;
    nGZEvent::cIConnectionManager *savedConnMgr = nullptr;

    shape::StandIn gzCtor{0x92ff2a, const_cast<uint8_t *>(&GZWINFX_Ctor), &StandGZWinCtor};
    shape::StandIn gzDtor{0x930094, const_cast<uint8_t *>(&GZWINFX_Dtor), &StandGZWinDtor};
    shape::StandIn gzDoMsg{0x930c91, shape::OurVirtualBody<cGZWin>(&cGZWin::DoMessage), &StandGZWinDoMsg};
    shape::StandIn gzSetArea{0x932914, shape::OurVirtualBody<cGZWin>(&cGZWin::SetArea), &StandGZWinSetArea};
    shape::StandIn gzSetFlag{0x932c88, shape::OurVirtualBody<cGZWin>(&cGZWin::SetFlag), &StandGZWinSetFlag};
    shape::StandIn gzInsertChild{0x93061a, shape::OurVirtualBody<cGZWin>(&cGZWin::InsertChild), &StandGZWinInsertChild};
    shape::StandIn loadUi{0x743877, &ui_image::LoadUIImageResource, &StandLoadUIRes};
    shape::StandIn loadAccel{0x74376f, &LoadAcceleratorResource, &StandLoadAccelRes};
    shape::StandIn costCtor{0x5b7ecf, const_cast<uint8_t *>(&COSTIND_Ctor), &StandCostIndCtor};
    shape::StandIn costInit{0x5ba780, &cTSSceneCostIndicator::Init, &StandCostIndInit};
    shape::StandIn dimCtor{0x5b7f14, const_cast<uint8_t *>(&DIMIND_Ctor), &StandDimIndCtor};
    shape::StandIn dimInit{0x5ba8f4, &cTSSceneDimensionsIndicator::Init, &StandDimIndInit};
    shape::StandIn costShow{0x5bc98d, &cTSSceneCostIndicator::ShowWindow, &StandCostShow};
    shape::StandIn costHide{0x5ba6ed, &cTSSceneCostIndicator::HideWindow, &StandCostHide};
    shape::StandIn tickCosts{0x5bd298, &cTSWinSceneGraph::TickCostIndicators, &StandTickCosts};
    shape::StandIn tickDims{0x5bd3c4, &cTSWinSceneGraph::TickDimensionsIndicator, &StandTickDims};
    shape::StandIn floatWorld{0x5bbcdd, &cTSWinSceneGraph::SpawnFloatingCostAtWorldPos, &StandFloatCostWorld};
    shape::StandIn floatCursor{0x5bbd93, &cTSWinSceneGraph::SpawnFloatingCostAtCursor, &StandFloatCostCursor};

    shape::StandIn gzQI{0x9325d8, &qi::GZWinQueryInterface, &StandGZWinQI};
    shape::StandIn gzAct{0x9317d9, shape::OurVirtualBody<cGZWin>(&cGZWin::Activate), &StandGZWinActivate};
    shape::StandIn gzTear{0x9330c1, shape::OurVirtualBody<cGZWin>(&cGZWin::Teardown), &StandGZWinTeardown};
    shape::StandIn gzSetCursor{0x932be5, shape::OurVirtualBody<cGZWin>(&cGZWin::SetCursor), &StandGZWinSetCursor};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGetDirectorFramework};
    shape::StandIn sgSys{0x211da3, &nTSSG::GetCachedStateService, &StandGetCachedStateService};
    shape::StandIn tb{0x20de51, &GetCachedSingletonB, &StandGetCachedSingletonB};
    shape::StandIn glob{0x20ddfb, &TSGlobals, &StandGetCachedSingleton};
    shape::StandIn msgSrv{0x9c5a89, &GetCachedMessageServer, &StandGetCachedMessageServer};
    shape::StandIn svcD{0x9c5bd6, &GetCachedServiceObjectD, &StandGetCachedServiceObjectD};
    shape::StandIn walk5{0x1c0458, &MessageIdSet::AddNotifications, &StandWalkSlot5};
    shape::StandIn walk6{0x1c081e, &MessageIdSet::RemoveNotifications, &StandWalkSlot6};
    shape::StandIn swStart{0x1c982b, &cRZStopwatch::Start, &StandStopwatchStart};
    shape::StandIn swStop{0x1c9842, &cRZStopwatch::Stop, &StandStopwatchStop};
    shape::StandIn swElap{0x1c9256, &cRZStopwatch::Elapsed, &StandStopwatchElapsed};
    shape::StandIn rzMalloc{0x1be3b0, &RZMemory::Malloc, &StandRZMalloc};
    shape::StandIn rzFree{0x1be3a1, &RZMemory::Free, &StandRZFree};
    shape::StandIn svcAlloc{0x1bf795, &as2::AllocateViaAllocatorService, &StandSvcAlloc};
    shape::StandIn svcFree{0x1bf84e, &as2::FreeViaAllocatorService, &StandSvcFree};

    StandIns()
    {
        savedFw = *GameAddress<void *>(0x10c9378);
        savedConnMgr = ts2_rva_10dc090;
    }
    ~StandIns()
    {
        *GameAddress<void *>(0x10c9378) = savedFw;
        ts2_rva_10dc090 = savedConnMgr;
    }
};

// ---- Object construction & comparison helpers ----
struct TooltipSnap {
    float worldPos[3];
    uint32_t durationMs;
    std::string bubble;
    std::string owner;
    bool operator==(const TooltipSnap &o) const
    {
        return std::memcmp(worldPos, o.worldPos, sizeof(worldPos)) == 0 && durationMs == o.durationMs &&
               bubble == o.bubble && owner == o.owner;
    }
};

struct ObjSnapshot {
    uint32_t vt[3];
    uint32_t refCount;
    std::vector<uint32_t> msgIds;
    std::vector<std::pair<int32_t, uint32_t>> cursorStack;
    std::vector<TooltipSnap> tooltips;
    uint32_t floatingCostCount;
    std::string sgSys, rootNode, debugAxes, bgA, bgB, costInd, dimInd, accelTbl;
    uint8_t rawScalars[0x1b8];
};

inline ObjSnapshot CaptureState(const void *obj, const shape::OurTables<3> &oursVT)
{
    ObjSnapshot s{};
    const auto *b = static_cast<const uint8_t *>(obj);
    static constexpr uint32_t kGameVTRvas[3] = {kGameVT0, kGameVT248, kGameVT256};
    const shape::GameTables gameVT{kGameVTRvas};
    for (int f = 0; f < 3; ++f) {
        const auto w = *reinterpret_cast<const uint32_t *>(b + kFaceOff[f]);
        s.vt[f] = shape::VtCode(w, 3, gameVT, oursVT.face);
    }
    const auto *o = static_cast<const cTSWinSceneGraph *>(obj);
    s.refCount = o->cGZWin::mRefCount;
    s.msgIds.assign(o->mMessageIds.begin(), o->mMessageIds.end());
    for (const auto &kv : o->mCursorStack) s.cursorStack.emplace_back(kv.first, kv.second);
    for (const auto &tt : o->mTooltips) {
        TooltipSnap ts{};
        std::memcpy(ts.worldPos, tt.mWorldPos, sizeof(ts.worldPos));
        ts.durationMs = tt.mDurationMs;
        ts.bubble = DescribePtr(tt.mBubbleWin.Get());
        ts.owner = DescribePtr(tt.mOwner);
        s.tooltips.push_back(std::move(ts));
    }
    s.floatingCostCount = static_cast<uint32_t>(o->mFloatingCosts.size());
    s.sgSys = DescribePtr(o->mSGSystem.Get());
    s.rootNode = DescribePtr(o->mRootSceneNode.Get());
    s.debugAxes = DescribePtr(o->mDebugAxesNode.Get());
    s.bgA = DescribePtr(o->mTooltipBgA.Get());
    s.bgB = DescribePtr(o->mTooltipBgB.Get());
    s.costInd = o->mCostIndicator ? "nonnull" : "null";
    s.dimInd = o->mDimensionsIndicator ? "nonnull" : "null";
    s.accelTbl = DescribePtr(o->mAcceleratorTable.Get());

    std::memcpy(s.rawScalars, b, sizeof(s.rawScalars));
    // Zero dynamic pointer/container/vtable slots that are compared semantically above.
    auto zero = [&](size_t off, size_t len) { std::memset(s.rawScalars + off, 0, len); };
    zero(0x000, 4);    // +0 vptr
    zero(0x0f8, 4);    // +248 vptr
    zero(0x100, 4);    // +256 vptr
    zero(0x104, 12);   // mSGSystem, mMessageIds
    zero(0x13c, 16);   // mCursorStack, mRootSceneNode, mDebugAxesNode
    zero(0x160, 32);   // mTooltips, bgA, bgB, mFloatingCosts, mCostInd, mDimInd
    zero(0x1ac, 4);    // mAcceleratorTable
    return s;
}

inline bool CompareState(difftest::Context &ctx, const char *what, uint32_t seed, const ObjSnapshot &a,
                         const ObjSnapshot &b)
{
    for (int f = 0; f < 3; ++f) {
        if (a.vt[f] != b.vt[f]) {
            ctx.Fail("%s seed %u vt[%d]: orig=%08x ours=%08x", what, seed, f, a.vt[f], b.vt[f]);
            return true;
        }
    }
    if (a.refCount != b.refCount) {
        ctx.Fail("%s seed %u refCount: orig=%08x ours=%08x", what, seed, a.refCount, b.refCount);
        return true;
    }
    if (a.msgIds != b.msgIds) {
        ctx.Fail("%s seed %u msgIds differ (orig=%u ours=%u)", what, seed, static_cast<unsigned>(a.msgIds.size()),
                 static_cast<unsigned>(b.msgIds.size()));
        return true;
    }
    if (a.cursorStack != b.cursorStack) {
        ctx.Fail("%s seed %u cursorStack differs", what, seed);
        return true;
    }
    if (a.tooltips != b.tooltips || a.floatingCostCount != b.floatingCostCount) {
        ctx.Fail("%s seed %u list contents differ: tt(%u/%u) fc(%u/%u)", what, seed,
                 static_cast<unsigned>(a.tooltips.size()), static_cast<unsigned>(b.tooltips.size()),
                 a.floatingCostCount, b.floatingCostCount);
        return true;
    }
    if (a.sgSys != b.sgSys || a.rootNode != b.rootNode || a.debugAxes != b.debugAxes || a.bgA != b.bgA ||
        a.bgB != b.bgB || a.costInd != b.costInd || a.dimInd != b.dimInd || a.accelTbl != b.accelTbl) {
        ctx.Fail("%s seed %u refs differ", what, seed);
        return true;
    }
    if (std::memcmp(a.rawScalars, b.rawScalars, sizeof(a.rawScalars)) != 0) {
        for (size_t i = 0; i < sizeof(a.rawScalars); ++i) {
            if (a.rawScalars[i] != b.rawScalars[i]) {
                ctx.Fail("%s seed %u byte +0x%x: orig=%02x ours=%02x", what, seed, static_cast<unsigned>(i),
                         a.rawScalars[i], b.rawScalars[i]);
                return true;
            }
        }
    }
    return false;
}

// Allocate and construct a paired object on either original or ours side with identical initial byte pattern.
inline void *MakeOrig(difftest::Context &ctx, const uint8_t *fill)
{
    void *raw = ::operator new(cTSWinSceneGraph::kSize);
    std::memcpy(raw, fill, cTSWinSceneGraph::kSize);
    gSelf = raw;
    ctx.Original<void *(__thiscall *)(void *)>(kRvaCtor)(raw);
    return raw;
}

inline cTSWinSceneGraph *MakeOurs(const uint8_t *fill)
{
    void *raw = ::operator new(cTSWinSceneGraph::kSize);
    std::memcpy(raw, fill, cTSWinSceneGraph::kSize);
    gSelf = raw;
    return ::new (raw) cTSWinSceneGraph();
}

inline void DestroyOrig(difftest::Context &ctx, void *obj)
{
    gSelf = obj;
    ctx.Original<void(__thiscall *)(void *)>(kRvaDtor)(obj);
    ::operator delete(obj, cTSWinSceneGraph::kSize);
}

inline void DestroyOurs(cTSWinSceneGraph *obj)
{
    gSelf = obj;
    obj->~cTSWinSceneGraph();
    ::operator delete(obj, cTSWinSceneGraph::kSize);
}

inline const shape::OurTables<3> &OursVT()
{
    static const shape::OurTables<3> vt = [] {
        World w;
        StandIns s;
        gW = &w;
        gLog = nullptr;
        w.Reset(1);
        return shape::Ours<cTSWinSceneGraph>(kFaceOff);
    }();
    return vt;
}

template <class Fn>
inline void CompareSides(difftest::Context &ctx, const char *what, uint32_t seed, World &world,
                         const shape::OurTables<3> &oursVT, Fn &&body)
{
    ++ctx.cases;
    alignas(8) uint8_t initFill[cTSWinSceneGraph::kSize];
    std::mt19937 rng(seed ^ 0x5a5a5a5au);
    for (auto &b : initFill) b = static_cast<uint8_t>(rng());

    std::vector<std::string> logs[2];
    ObjSnapshot snaps[2];
    std::string extras[2];
    long long blocks[2] = {0, 0};

    for (int side = 0; side < 2; ++side) {
        const bool ours = side == 1;
        world.Reset(seed);
        gW = &world;
        gLog = &logs[side];
        difftest::AllocationCounter alloc;
        void *obj = ours ? static_cast<void *>(MakeOurs(initFill)) : MakeOrig(ctx, initFill);
        {
            std::string r = body(static_cast<cTSWinSceneGraph *>(obj), ours, world);
            difftest::NotCounted nc;
            extras[side] = std::move(r);
            snaps[side] = CaptureState(obj, oursVT);
        }
        if (ours) DestroyOurs(static_cast<cTSWinSceneGraph *>(obj));
        else DestroyOrig(ctx, obj);
        alloc.Stop();
        blocks[side] = alloc.Blocks();
        gSelf = nullptr;
        gLog = nullptr;
    }
    if (extras[0] != extras[1]) {
        ctx.Fail("%s seed %u result: orig='%s' ours='%s'", what, seed, extras[0].c_str(), extras[1].c_str());
    }
    DiffLogs(ctx, what, seed, logs[0], logs[1]);
    CompareState(ctx, what, seed, snaps[0], snaps[1]);
    if (blocks[0] != blocks[1]) {
        ctx.Fail("%s seed %u alloc balance orig=%lld ours=%lld", what, seed, blocks[0], blocks[1]);
    }
}

} // namespace winsg_test
