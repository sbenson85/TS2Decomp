// The UI modes (lane 261220c; see ui/cTSUIMode.h).
#include "ui/cTSUIMode.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZWin.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer.h"
#include "misc/UtilitiesC.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SgSystemService.h"
#include "sg/cFloor.h"
#include "sg/cFloorManager.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTerrain.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimulator.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUINotificationPresentationStrategy.h"
#include "ui/cTSUINotificationService.h"
#include "ui/cTSUIServiceManager.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"

#include <cstring>
#include <new>

// Our vtables under C names (the header).
#pragma comment(linker, "/alternatename:_ts2_cITSUIModeObject_vftable=??_7cITSUIModeObject@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIModeBuild_vftable=??_7cTSUIModeBuild@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIModeBuy_vftable=??_7cTSUIModeBuy@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIModeReward_vftable=??_7cTSUIModeReward@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIModeOptions_vftable=??_7cTSUIModeOptions@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIModeNeighborhood_vftable=??_7cTSUIModeNeighborhood@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIModePainting_vftable=??_7cTSUIModePainting@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIModeCAS_vftable=??_7cTSUIModeCAS@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIModeLive_vftable=??_7cTSUIModeLive@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIModeNone_vftable=??_7cTSUIModeNone@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIModeCinematic_vftable=??_7cTSUIModeCinematic@@6B@")

namespace {

// The messages the modes post to the rest of the UI.
constexpr uint32_t kBuildBuyEntered = 0x323a2b18;
constexpr uint32_t kOptionsEntered = 0xb2506ce0;
constexpr uint32_t kPaintingToggled = 0x6cc07514;
constexpr uint32_t kModeEntered = 0x8b;
constexpr uint32_t kModeExited = 0x8c;
constexpr uint32_t kPauseChanged = 0xcbccdece;
constexpr uint32_t kSpeedChanged = 0x4b46aebf;
constexpr uint32_t kCinematicToggled = 0xcd91ece9;
constexpr uint32_t kLivePIPModeToggled = 0x8e00d3c9;

// The tool the user tool handler keeps on key 0x4000000 in every mode that registers tools.
constexpr uint32_t kCommonKey = 0x4000000;
constexpr uint32_t kCommonTool = 0x69518882;
constexpr uint32_t kBuyTool = 0x492def1c;
constexpr uint32_t kFloorPatternTool = 0x897ccf8f;      // cTSUserToolFloorPattern (0x61b61e keeps +0xac for it)
constexpr uint32_t kLiveTool = 0xc6c4c442;
constexpr uint32_t kLiveToolAlt = 0x8946cbb1;
constexpr uint32_t kLiveToolKey3 = 0x692ee271;
constexpr uint32_t kNeighborhoodTool = 0x89628273;
constexpr uint32_t kNeighborhoodTool2 = 0x29638d09;
constexpr uint32_t kPaintingArg = 4;
constexpr uint32_t kCinematicArg = 2;

constexpr uint32_t kSimEditorClassId = 0x6bb9232a;
constexpr uint32_t kSimEditorIid = 0x4bb92320;
constexpr uint32_t kWinFlagModalSkip = 0x800;
constexpr char kLivePIPKey[] = "livePIP";
constexpr char kLiveCameraName[] = "Live";
constexpr char kAnimatedCameraName[] = "Animated";

// Minimal typed views for interfaces without standalone headers yet.
class cITSUIActionQueue : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    virtual void SetEnabled(bool enabled) = 0; // slot 4 (0x6c9284)
};

class cITSUIService10ModeView : public padslots::PadAfter<cIGZUnknown, 15> {
public:
    virtual void SetVisible(bool visible) = 0; // slot 18 (+0x48)
};

class cIObjectTableModeView : public padslots::PadAfter<cIGZUnknown, 77> {
public:
    virtual void SetObjectsVisible(bool visible) = 0; // slot 80 (0x42b9a0)
    virtual bool GetObjectsVisible() = 0;             // slot 81 (0x4283b0)
};

cITSMainToolbar *Toolbar() { return As<cITSMainToolbar>(GetCachedSingletonB()); }
cIGZWinMgr *WinMgr() { return As<cIGZWinMgr>(GetCachedServiceObjectD()); }
cITSCameraControllerManager *CameraManager()
{
    return As<cITSCameraControllerManager>(As<nTSSG::cITSSGSystem>(nTSSG::GetCachedStateService())->GetViewService());
}
cIObjectTableModeView *ObjectTable() { return As<cIObjectTableModeView>(TSGlobals()->GetObjectTable()); }

void SetActionQueueEnabled(bool enabled)
{
    cITSUIServiceManager *const uiManager = GetUIServiceManager();
    if (!uiManager || !uiManager->GetService9()) return;
    As<cITSUIActionQueue>(uiManager->GetService9())->SetEnabled(enabled);
}

void SetNotificationsActive(bool active)
{
    auto *const notif = As<cITSUINotificationService>(GetUIServiceManager()->GetService0());
    if (!notif) return;
    notif->SetNotificationsVisible(active);
    if (notif->GetStrategy()) {
        notif->GetStrategy()->SetFlags(1, active);
        notif->GetStrategy()->SetFlags(2, !active);
    }
}

// The toolbar's user tool handler; null without a toolbar or a handler.
cITSUserToolHandler *ToolHandler()
{
    cITSMainToolbar *const toolbar = Toolbar();
    return toolbar ? toolbar->GetToolHandler() : nullptr;
}

void ResetUndo()
{
    if (cITSUserToolUndoManager *const undo = Toolbar()->GetUndoManager()) undo->ClearAll();
}

// A standard message (RZMemory, one reference taken here; used unchecked, as the original does) with its type set,
// sent to the message server by Send and let go at the end of the scope.
class StandardMessage {
public:
    explicit StandardMessage(uint32_t type) : mMessage(new cRZMessage2Standard)
    {
        if (mMessage) As<ifaces::cIGZMessage2Standard>(mMessage)->AddRef();
        As<ifaces::cIGZMessage2Standard>(mMessage)->SetType(type);
    }
    ~StandardMessage()
    {
        if (mMessage) As<cIGZUnknown>(mMessage)->Release();
    }
    StandardMessage(const StandardMessage &) = delete;
    StandardMessage &operator=(const StandardMessage &) = delete;
    void SetType(uint32_t type) { As<ifaces::cIGZMessage2Standard>(mMessage)->SetType(type); }
    void SetData1(uint32_t value) { As<ifaces::cIGZMessage2Standard>(mMessage)->SetData1(value); }
    void SetData2(uint32_t value) { As<ifaces::cIGZMessage2Standard>(mMessage)->SetData2(value); }
    void Send() { As<ifaces::cIGZMessageServer>(GetCachedMessageServer())->MessageSend(mMessage); }

private:
    cRZMessage2Standard *mMessage;
};

// A tool class goes on key 0 and on these keys, each showing a view of its own.
struct ToolKey {
    uint32_t key;
    uint32_t view;
};
constexpr ToolKey kBuyKeys[] = {{0x2000000, 3}, {0x1000000, 2}, {0x3000000, 4}, {0x5000000, 5}, {1, 1},
                                {0x2000001, 3}, {0x1000001, 2}, {0x3000001, 4}, {0x5000001, 5}};
constexpr ToolKey kRewardKeys[] = {{0x2000000, 3}, {0x1000000, 2}, {0x3000000, 4}, {1, 1},
                                   {0x2000001, 3}, {0x1000001, 2}, {0x3000001, 4}};
// cTSUserToolObject::kPlaceMoreFlag: the tool stays in hand after placing something.
constexpr uint32_t kPlaceMore = 0x10000;
constexpr ToolKey kBuildKeys[] = {{0x2000000, kPlaceMore | 3}, {0x1000000, kPlaceMore | 2}, {0x3000000, kPlaceMore | 4},
                                  {0x5000000, kPlaceMore | 5}, {0x7000000, kPlaceMore | 6}, {1, kPlaceMore | 1},
                                  {0x2000001, kPlaceMore | 3}, {0x1000001, kPlaceMore | 2}, {0x3000001, kPlaceMore | 4},
                                  {0x5000001, kPlaceMore | 5}, {0x7000001, kPlaceMore | 6}};

template <size_t N> void UnregisterTool(cITSUserToolHandler *handler, uint32_t toolClass, const ToolKey (&keys)[N])
{
    handler->UnregisterTool(0, toolClass);
    for (const ToolKey &key : keys) handler->UnregisterTool(key.key, toolClass);
    handler->UnregisterTool(kCommonKey, kCommonTool);
}

template <size_t N>
void RegisterTool(cITSUserToolHandler *handler, uint32_t toolClass, cIGZUnknown *argument, uint32_t view,
                  const ToolKey (&keys)[N])
{
    handler->RegisterTool(0, toolClass, argument, view);
    for (const ToolKey &key : keys) handler->SetToolView(0, key.key, key.view);
    handler->RegisterTool(kCommonKey, kCommonTool, nullptr, 0);
}

} // namespace

// ---- 0x61942b -------------------------------------------------------------------------------------------------------

cTSUIModePauseHold::cTSUIModePauseHold()
{
    if (cITSMainToolbar *const toolbar = Toolbar()) toolbar->PushPause();
}
cTSUIModePauseHold::~cTSUIModePauseHold()
{
    if (cITSMainToolbar *const toolbar = Toolbar()) toolbar->PopPause();
}

// ---- 0x620f67 -------------------------------------------------------------------------------------------------------

void SetBuildModeDisplay(bool on)
{
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    const int32_t first = world->GetMinLevel();
    const int32_t last = world->GetMaxLevel();
    if (auto *const system = As<nTSSG::cITSSGSystem>(nTSSG::GetCachedStateService())) {
        if (auto *const floors = As<nTSSG::cIFloorManager>(system->GetFloorManager())) {
            floors->ShowGrid(on, false, 0);
            for (int32_t level = first; level <= last; ++level) {
                if (nTSSG::cIFloor *const floor = floors->GetFloor(level)) floor->SetThickness(on, false);
            }
        }
        if (auto *const terrain = As<nTSSG::cITerrain>(system->GetTerrain())) terrain->SetCollisionEnabled(on);
    }
}

// ---- the tool class Build and Buy keep -----------------------------------------------------------------------------

void cTSUIModeToolHolder::ReleaseTool()
{
    cITSUserToolHandler *const handler = ToolHandler();
    if (mToolClass != 0 && handler) {
        UnregisterTool(handler, mToolClass, kBuyKeys);
        mToolClass = 0;
    }
}

void cTSUIModeToolHolder::SelectTool(uint32_t toolClass, cIGZUnknown *argument)
{
    if (cITSUserToolHandler *const handler = ToolHandler()) {
        ReleaseTool();
        RegisterTool(handler, toolClass, argument, 1, kBuyKeys);
        mToolClass = toolClass;
    }
}

cTSUIModeBuild::cTSUIModeBuild()
{
    SetBuildModeDisplay(true);
    StandardMessage message(kBuildBuyEntered);
    message.Send();
}
cTSUIModeBuild::~cTSUIModeBuild()
{
    ReleaseTool();
    SetBuildModeDisplay(false);
}

void cTSUIModeBuild::SelectTool(uint32_t toolClass, cIGZUnknown *argument)
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (mToolClass != kFloorPatternTool) toolbar->SetUnidentifiedAC(false);
    if (!toolbar) return;
    cITSUserToolHandler *const handler = toolbar->GetToolHandler();
    if (!handler) return;
    // ORIGINAL-BUG: ReleaseTool knows the buy mode's keys only, so a build tool stays on Shift+Control+Alt.
    ReleaseTool();
    RegisterTool(handler, toolClass, argument, kPlaceMore | 1, kBuildKeys);
    mToolClass = toolClass;
}

cTSUIModeBuy::cTSUIModeBuy()
{
    ToolHandler();
    SetBuildModeDisplay(true);
    StandardMessage message(kBuildBuyEntered);
    message.Send();
    SelectTool(kBuyTool, nullptr);
}
cTSUIModeBuy::~cTSUIModeBuy()
{
    ReleaseTool();
    SetBuildModeDisplay(false);
}

// ---- Reward ---------------------------------------------------------------------------------------------------------

void cTSUIModeReward::ReleaseTool()
{
    cITSUserToolHandler *const handler = ToolHandler();
    if (mToolClass != 0 && handler) {
        UnregisterTool(handler, mToolClass, kRewardKeys);
        mToolClass = 0;
    }
}

void cTSUIModeReward::SelectTool(uint32_t toolClass, cIGZUnknown *argument)
{
    if (cITSUserToolHandler *const handler = ToolHandler()) {
        ReleaseTool();
        RegisterTool(handler, toolClass, argument, 1, kRewardKeys);
        mToolClass = toolClass;
    }
}

cTSUIModeReward::cTSUIModeReward()
{
    ToolHandler();
    ResetUndo();
    SetBuildModeDisplay(true);
    StandardMessage message(kBuildBuyEntered);
    message.Send();
    SelectTool(kBuyTool, nullptr);
}
cTSUIModeReward::~cTSUIModeReward()
{
    ReleaseTool();
    SetBuildModeDisplay(false);
}

// ---- Options, Neighborhood, Painting --------------------------------------------------------------------------------

cTSUIModeOptions::cTSUIModeOptions()
{
    if (cITSUserToolHandler *const handler = ToolHandler()) handler->RegisterTool(kCommonKey, kCommonTool, nullptr, 0);
    StandardMessage message(kOptionsEntered);
    message.Send();
}
cTSUIModeOptions::~cTSUIModeOptions()
{
    if (cITSUserToolHandler *const handler = ToolHandler()) handler->UnregisterTool(kCommonKey, kCommonTool);
}

cTSUIModeNeighborhood::cTSUIModeNeighborhood()
{
    ResetUndo();
    if (cITSUserToolHandler *const handler = ToolHandler()) {
        handler->RegisterTool(0, kNeighborhoodTool, 0, 0);
        handler->SetToolView(0, 1, 0);
        handler->RegisterTool(kCommonKey, kCommonTool, nullptr, 0);
    }
}
cTSUIModeNeighborhood::~cTSUIModeNeighborhood()
{
    if (cITSUserToolHandler *const handler = ToolHandler()) {
        handler->UnregisterTool(0, kNeighborhoodTool);
        handler->UnregisterTool(1, kNeighborhoodTool);
        handler->UnregisterTool(0, kNeighborhoodTool2);
        handler->UnregisterTool(1, kNeighborhoodTool2);
        handler->UnregisterTool(kCommonKey, kCommonTool);
    }
}

cTSUIModePainting::cTSUIModePainting()
{
    GetCachedSingletonB();
    StandardMessage message(kPaintingToggled);
    message.SetData1(0);
    message.SetData2(kPaintingArg);
    message.Send();
}
cTSUIModePainting::~cTSUIModePainting()
{
    GetCachedSingletonB();
    StandardMessage message(kPaintingToggled);
    message.SetData1(1);
    message.SetData2(kPaintingArg);
    message.Send();
}

// ---- CAS, Live, None, Cinematic -------------------------------------------------------------------------------------

cTSUIModeCAS::cTSUIModeCAS()
{
    auto *const mainWin = As<cIGZWin>(WinMgr()->GetMainWindow());
    if (cITSMainToolbar *const toolbar = Toolbar()) {
        toolbar->UnregisterCameraTools();
        if (auto *const undo = As<cITSUserToolUndoManager>(toolbar->GetUndoManager())) undo->ClearAll();
    }
    if (!mSimEditor) {
        void *editor = nullptr;
        GZCOM()->GetClassObject(kSimEditorClassId, kSimEditorIid, &editor);
        mSimEditor = static_cast<cIGZUnknown *>(editor);
    }
    cRZAutoRefCount<cIGZWin> simEditorWin;
    if (mSimEditor && mSimEditor->QueryInterface(cIGZWin::kIid, simEditorWin.AsPPVoid())) {
        mainWin->InsertChild(reinterpret_cast<ifaces::cIGZWin *>(simEditorWin.Get()));
        simEditorWin->SetFlag(kWinFlagModalSkip, 1);
        simEditorWin->BringToFront();
        simEditorWin->SetFlag(kWinFlagModalSkip, 0);
        simEditorWin->SetVisible(1);
    }
    StandardMessage message(kModeEntered);
    message.Send();
    message.SetType(kPauseChanged);
    message.SetData1(0);
    message.Send();
    message.SetType(kSpeedChanged);
    message.SetData1(2);
    message.Send();
    SetActionQueueEnabled(false);
}

cTSUIModeCAS::~cTSUIModeCAS()
{
    auto *const mainWin = As<cIGZWin>(WinMgr()->GetMainWindow());
    cRZAutoRefCount<cIGZWin> simEditorWin;
    if (mSimEditor && mSimEditor->QueryInterface(cIGZWin::kIid, simEditorWin.AsPPVoid())) {
        mainWin->DestroyWindow(reinterpret_cast<ifaces::cIGZWin *>(simEditorWin.Get()));
    }
    if (mSimEditor) {
        cIGZUnknown *const old = mSimEditor;
        mSimEditor = nullptr;
        old->Release();
    }
    StandardMessage message(kModeExited);
    message.Send();
}

cTSUIModeLive::cTSUIModeLive()
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar) {
        if (auto *const handler = toolbar->GetToolHandler()) {
            handler->RegisterTool(0, kLiveTool, 0, 0);
            handler->SetToolView(0, 1, 0);
            handler->SetToolView(0, 0x2000000, 0);
            handler->SetToolView(0, 0x2000001, 0);
            handler->RegisterTool(2, kLiveToolAlt, 0, 0);
            handler->RegisterTool(0x3000001, kLiveToolKey3, 0, 0);
            handler->RegisterTool(kCommonKey, kCommonTool, nullptr, 0);
        }
    }
    StandardMessage message(kModeEntered);
    message.Send();
    if (auto *const undo = As<cITSUserToolUndoManager>(toolbar->GetUndoManager())) undo->ClearAll();
    if (cITSCameraControllerManager *const view = CameraManager()) {
        view->ActivateController(kLiveCameraName);
    }
    SetActionQueueEnabled(true);
}

cTSUIModeLive::~cTSUIModeLive()
{
    StandardMessage message(kModeExited);
    message.Send();
    if (cITSUserToolHandler *const handler = ToolHandler()) {
        handler->UnregisterTool(0, kLiveTool);
        handler->UnregisterTool(1, kLiveTool);
        handler->UnregisterTool(0x2000000, kLiveTool);
        handler->UnregisterTool(0x2000001, kLiveTool);
        handler->UnregisterTool(2, kLiveToolAlt);
        handler->UnregisterTool(kCommonKey, kCommonTool);
    }
    SetActionQueueEnabled(false);
}

cTSUIModeNone::cTSUIModeNone()
{
    if (cITSMainToolbar *const toolbar = Toolbar()) toolbar->UnregisterCameraTools();
    if (GetCachedMessageServer()) {
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        if (auto *const settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject)) {
            {
                GZServiceString key(kLivePIPKey);
                settings->GetPropertyValue(&key, &mSavedLivePIP);
            }
            StandardMessage message(kLivePIPModeToggled);
            message.SetData1(0);
            message.Send();
        }
        settingsRef.ReleaseObject();
    }
    mSavedObjectsHidden = true;
    if (cIObjectTableModeView *const objectTable = ObjectTable()) {
        mSavedObjectsHidden = objectTable->GetObjectsVisible();
        objectTable->SetObjectsVisible(false);
    }
    SetNotificationsActive(false);
}

cTSUIModeNone::~cTSUIModeNone()
{
    if (GetCachedMessageServer()) {
        StandardMessage message(kLivePIPModeToggled);
        message.SetData1(mSavedLivePIP.mValue);
        message.Send();
    }
    if (cIObjectTableModeView *const objectTable = ObjectTable()) {
        objectTable->SetObjectsVisible(mSavedObjectsHidden);
    }
    SetNotificationsActive(true);
}

cTSUIModeCinematic::cTSUIModeCinematic()
{
    if (cITSCameraControllerManager *const view = CameraManager()) {
        const char *const activeName = view->GetActiveController() ? view->GetActiveController()->GetName() : "";
        mSavedCameraName = activeName;
        view->ActivateController(kAnimatedCameraName);
    }
    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar) toolbar->UnregisterCameraTools();
    StandardMessage paintingMsg(kPaintingToggled);
    paintingMsg.SetData1(0);
    paintingMsg.SetData2(kCinematicArg);
    paintingMsg.Send();
    StandardMessage cineMsg(kCinematicToggled);
    cineMsg.SetData1(0);
    cineMsg.Send();
    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    if (auto *const settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject)) {
        {
            GZServiceString readKey(kLivePIPKey);
            settings->GetPropertyValue(&readKey, &mSavedLivePIP);
        }
        {
            GZServiceString writeKey(kLivePIPKey);
            gz::AnyBoolean off(0);
            settings->SetProperty(&writeKey, &off);
        }
    }
    cITSGlobals *const globals = TSGlobals();
    mSavedObjectsHidden = true;
    if (auto *const objectTable = As<cIObjectTableModeView>(globals->GetObjectTable())) {
        mSavedObjectsHidden = objectTable->GetObjectsVisible();
        objectTable->SetObjectsVisible(false);
    }
    if (auto *const svc10 = As<cITSUIService10ModeView>(GetUIServiceManager()->GetService10())) {
        svc10->SetVisible(false);
    }
    SetNotificationsActive(false);
    mSavedSpeed = As<cITSSimulator>(globals->GetSimulator())->GetGameSpeed();
    mSavedPaused = As<cITSSimulator>(globals->GetSimulator())->IsPaused();
    if (toolbar) {
        toolbar->SetGameSpeed(2, false, false);
        toolbar->SetPaused(false, false);
    }
    if (auto *const cursorMgr = As<cIGZCursorManager>(WinMgr()->GetCursorManager())) {
        cursorMgr->HideCursor();
    }
    settingsRef.ReleaseObject();
}

cTSUIModeCinematic::~cTSUIModeCinematic()
{
    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar) toolbar->RegisterCameraTools();
    StandardMessage paintingMsg(kPaintingToggled);
    paintingMsg.SetData1(1);
    paintingMsg.SetData2(kCinematicArg);
    paintingMsg.Send();
    StandardMessage cineMsg(kCinematicToggled);
    cineMsg.SetData1(1);
    cineMsg.Send();
    if (mSavedLivePIP.mValue == 1) {
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        if (auto *const settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject)) {
            GZServiceString key(kLivePIPKey);
            gz::AnyBoolean on(1);
            settings->SetProperty(&key, &on);
        }
        settingsRef.ReleaseObject();
    }
    if (cIObjectTableModeView *const objectTable = ObjectTable()) {
        objectTable->SetObjectsVisible(mSavedObjectsHidden);
    }
    if (auto *const svc10 = As<cITSUIService10ModeView>(GetUIServiceManager()->GetService10())) {
        svc10->SetVisible(true);
    }
    SetNotificationsActive(true);
    if (cITSCameraControllerManager *const view = CameraManager()) {
        if (view->GetActiveController() && _stricmp(view->GetActiveController()->GetName(), kAnimatedCameraName) == 0) {
            view->ActivateController(mSavedCameraName.ToChar());
            mSavedCameraName = "";
        }
    }
    if (toolbar) {
        toolbar->SetGameSpeed(mSavedSpeed, false, false);
        toolbar->SetPaused(mSavedPaused, false);
    }
    if (auto *const cursorMgr = As<cIGZCursorManager>(WinMgr()->GetCursorManager())) {
        cursorMgr->ShowCursor();
    }
}

// ---- the hook adapters ----------------------------------------------------------------------------------------------

cTSUIModePauseHold *__fastcall cTSUIModeAdapters::ConstructPauseHold(void *memory) { return ::new (memory) cTSUIModePauseHold; }
void __cdecl cTSUIModeAdapters::SetBuildModeDisplay(bool on) { ::SetBuildModeDisplay(on); }
cTSUIModeBuild *__fastcall cTSUIModeAdapters::ConstructBuild(void *memory) { return ::new (memory) cTSUIModeBuild; }
cTSUIModeBuy *__fastcall cTSUIModeAdapters::ConstructBuy(void *memory) { return ::new (memory) cTSUIModeBuy; }
cTSUIModeReward *__fastcall cTSUIModeAdapters::ConstructReward(void *memory) { return ::new (memory) cTSUIModeReward; }
cTSUIModeOptions *__fastcall cTSUIModeAdapters::ConstructOptions(void *memory) { return ::new (memory) cTSUIModeOptions; }
cTSUIModeNeighborhood *__fastcall cTSUIModeAdapters::ConstructNeighborhood(void *memory)
{
    return ::new (memory) cTSUIModeNeighborhood;
}
cTSUIModePainting *__fastcall cTSUIModeAdapters::ConstructPainting(void *memory) { return ::new (memory) cTSUIModePainting; }
cTSUIModeCAS *__fastcall cTSUIModeAdapters::ConstructCAS(void *memory) { return ::new (memory) cTSUIModeCAS; }
cTSUIModeLive *__fastcall cTSUIModeAdapters::ConstructLive(void *memory) { return ::new (memory) cTSUIModeLive; }
cTSUIModeNone *__fastcall cTSUIModeAdapters::ConstructNone(void *memory) { return ::new (memory) cTSUIModeNone; }
cTSUIModeCinematic *__fastcall cTSUIModeAdapters::ConstructCinematic(void *memory)
{
    return ::new (memory) cTSUIModeCinematic;
}
void __fastcall cTSUIModeAdapters::ReleaseTool(cTSUIModeToolHolder *mode) { mode->ReleaseTool(); }
void __fastcall cTSUIModeAdapters::SelectTool(cTSUIModeToolHolder *mode, void *, uint32_t toolClass,
                                                      cIGZUnknown *argument)
{
    mode->SelectTool(toolClass, argument);
}
void __fastcall cTSUIModeAdapters::SelectBuildTool(cTSUIModeBuild *mode, void *, uint32_t toolClass,
                                                      cIGZUnknown *argument)
{
    mode->SelectTool(toolClass, argument);
}
void __fastcall cTSUIModeAdapters::ReleaseRewardTool(cTSUIModeReward *mode) { mode->ReleaseTool(); }
void __fastcall cTSUIModeAdapters::SelectRewardTool(cTSUIModeReward *mode, void *, uint32_t toolClass,
                                                      cIGZUnknown *argument)
{
    mode->SelectTool(toolClass, argument);
}
cTSUIModeAlbum *__fastcall cTSUIModeAdapters::DeleteAlbum(cTSUIModeAlbum *mode, void *, uint32_t flags)
{
    mode->cTSUIModeAlbum::~cTSUIModeAlbum();
    if (flags & 1) ::operator delete(mode, sizeof(cTSUIModeAlbum));
    return mode;
}
