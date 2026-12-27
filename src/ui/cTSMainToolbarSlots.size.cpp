// cTSMainToolbar: cITSMainToolbar's slots, but for the panel mode's (cTSMainToolbarMode.size.cpp) and the lot view's
// (cTSMainToolbarView.size.cpp).
#include "ui/cTSMainToolbar.h"

#include "gz/PadSlots.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cRZVariant.h"
#include "sg/cFloorManager.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSMainToolbarEventSink.h"
#include "ui/cTSMainToolbarInternal.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSUIMode.h"
#include "ui/cTSUserToolHandler.h"
#include "ui/cTSWinAnimationRecorder.h"
#include "ui/cTSWinProcPIP.h"
#include "ui/cTSWinSceneGraph.h"

#include <limits>

using namespace toolbar;

namespace {

constexpr uint32_t kSpeedChanged = 0x4b46aebf;
constexpr uint32_t kPauseChanged = 0xcbccdece;
constexpr uint32_t kWindowSized = 0x6ca03a37;
constexpr uint32_t kPlaceObjectTool = 0x492def1c;
constexpr uint32_t kPlaceRewardTool = 0x4f5e3d96;

using ToolKey = cITSUserToolHandler::Key;
constexpr uint32_t kAlwaysRightButton = ToolKey::kAlwaysKey | ToolKey::kRightButtonKey;
constexpr uint32_t kAlwaysMiddleButton = ToolKey::kAlwaysKey | ToolKey::kMiddleButtonKey;
constexpr uint32_t kShiftControlKeys = ToolKey::kShiftKey | ToolKey::kControlKey;

// The camera's tools and the keys they are on. By their classes: cTSUserToolInvokeEdith, CameraRightClick,
// CameraMiddleClick and Debug (slot 78 registers them).
struct CameraToolKey {
    uint32_t key;
    uint32_t toolClass;
    uint32_t sameToolAs; // the key whose tool this one gets too; 0 for a tool of its own
};
constexpr CameraToolKey kCameraTools[] = {
    {kShiftControlKeys | ToolKey::kLeftButtonKey, 0x692ee271, 0},
    {kAlwaysRightButton, 0x692ee7ee, 0},
    {kAlwaysRightButton | ToolKey::kShiftKey, 0x692ee7ee, kAlwaysRightButton},
    {kAlwaysRightButton | kShiftControlKeys, 0x692ee7ee, kAlwaysRightButton},
    {kAlwaysMiddleButton, 0x4bb0ef8e, 0},
    {kAlwaysMiddleButton | ToolKey::kShiftKey, 0x4bb0ef8e, kAlwaysMiddleButton},
    {kAlwaysMiddleButton | ToolKey::kControlKey, 0x4bb0ef8e, kAlwaysMiddleButton},
    {kAlwaysMiddleButton | kShiftControlKeys, 0x4bb0ef8e, kAlwaysMiddleButton},
    {kAlwaysRightButton | ToolKey::kControlKey, 0x4bb0ef8e, kAlwaysMiddleButton},
    {ToolKey::kShiftKey | ToolKey::kAltKey, 0xc94fe367, 0},
};

// The control panel (cTSWinProcUCP), asked for by this id; slot 6 finds one of its windows.
class cITSWinProcControlPanel : public padslots::PadAfter<cIGZUnknown, 3> {
public:
    static constexpr uint32_t kIid = 0x17d5d3d7;
    virtual cIGZUnknown *GetWindow(uint32_t panelId) = 0; // slot 6
};

cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

// The sound of the speed's button: play, fast and fastest are speeds 2 to 4.
void PlaySpeedSound(int32_t speed)
{
    switch (speed) {
    case 2: PlayButtonSound(ts2_rva_10de558); break;
    case 3: PlayButtonSound(ts2_rva_10de550); break;
    case 4: PlayButtonSound(ts2_rva_10de54c); break;
    default: break;
    }
}

void SendValue(uint32_t id, uint32_t value)
{
    const cRZAutoRefCount<cIGZMessage2Standard> message = NewMessage(id);
    message->SetData1(value);
    MessageServer()->MessageSend(message.Get());
}

// Slot 32's visitor (0x61e12f): a button shows its caption as a tooltip or stops to; the windows below come next.
bool ShowQuickTips(cIGZWin *, uint32_t, void *child, void *context)
{
    constexpr uint32_t kAnyWindow = 0x22ba0121;
    auto *const window = static_cast<ifaces::cIGZWin *>(child);
    cRZAutoRefCount<cIGZWinBtn> button;
    if (window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid()))
        button->SetStyle(cIGZWinBtn::kStyleTooltip, *static_cast<const bool *>(context));
    window->VisitChildren(kAnyWindow, &ShowQuickTips, context);
    return true;
}

} // namespace

// ---- the lot's state -------------------------------------------------------------------------------------------------

void cTSMainToolbar::MarkModified() { mModified = true; }

bool cTSMainToolbar::IsModified()
{
    return mModified || mLotChanged || mInteractionChosen || mSavedPaused != mPaused || mSavedLevel != mLevel ||
           mSavedView != mView;
}

bool cTSMainToolbar::IsLotChanged() { return mLotChanged; }

bool cTSMainToolbar::SaveTo(cITSObjectFileRef *file)
{
    return PersistSystem()->WriteResourceToFileRef(static_cast<cIGZSerializable *>(this), file, 2) == 0;
}
bool cTSMainToolbar::LoadFrom(cITSObjectFileRef *file)
{
    return PersistSystem()->ReadResourceFromSegment(static_cast<cIGZSerializable *>(this), file, 2, 0) == 0;
}

void cTSMainToolbar::ResetGameState()
{
    mPaused = false;
    mLevel = 0;
    mView = 1;
    mSeasonView = 0;
}

// ---- windows ---------------------------------------------------------------------------------------------------------

void cTSMainToolbar::SetControlPanel(ifaces::cIGZWin *window) { mControlPanel = window; }
ifaces::cIGZWin *cTSMainToolbar::GetControlPanel() { return mControlPanel; }

void cTSMainToolbar::SetController(cIGZUnknown *view)
{
    if (!view)
        mController = nullptr;
    else if (!view->QueryInterface(cITSWinSceneGraph::kIid, mController.AsPPVoid()))
        return;
    StartTools(view);
}

cIGZUnknown *cTSMainToolbar::GetSceneGraphWindow()
{
    return mController ? static_cast<cIGZUnknown *>(mController->AsIGZWin()) : nullptr;
}
cIGZUnknown *cTSMainToolbar::GetSceneGraphWindowUnchecked() { return mController->AsIGZWin(); }

cITSUCPState *cTSMainToolbar::GetControlPanelState()
{
    if (!mControlPanelState) mControlPanelState = new cTSUCPState;
    return mControlPanelState.Get();
}

cIGZUnknown *cTSMainToolbar::GetControlPanelWindow(uint32_t panelId)
{
    if (!mControlPanel) return nullptr;
    cRZAutoRefCount<cIGZWinGen> window;
    if (!mControlPanel->QueryInterface(cIGZWinGen::kIID, window.AsPPVoid())) return nullptr;
    cRZAutoRefCount<cITSWinProcControlPanel> procedure;
    if (!window->GetWinProcInterface(cITSWinProcControlPanel::kIid, procedure.AsPPVoid())) return nullptr;
    return procedure->GetWindow(panelId);
}

void cTSMainToolbar::SetQuickTips(bool on)
{
    if (mControlPanel) ShowQuickTips(nullptr, 0, mControlPanel, &on);
}

cITSUIPauseIndicator *cTSMainToolbar::GetPauseIndicator() { return mPauseIndicator.Get(); }
cITSWinAnimationRecorder *cTSMainToolbar::GetAnimationRecorder() { return mAnimationRecorder.Get(); }
cIGZUnknown *cTSMainToolbar::UnidentifiedD8() { return mUnidentifiedD8.Get(); }
void cTSMainToolbar::SetUnidentifiedD8(cIGZUnknown *object) { mUnidentifiedD8 = object; }
cIGZUnknown *cTSMainToolbar::GetNeighborhoodPanel() { return mNeighborhoodPanel.Get(); }
void cTSMainToolbar::SetNeighborhoodPanel(cIGZUnknown *panel) { mNeighborhoodPanel = panel; }
cRZString *cTSMainToolbar::GetGameTitle() { return &mGameTitle; }
cIGZUnknown *cTSMainToolbar::GetEventSink() { return mEventSink.Get(); }

void cTSMainToolbar::OnWindowActivated(bool) {}
void cTSMainToolbar::OnWindowSized(bool)
{
    const cRZAutoRefCount<cIGZMessage2Standard> message = NewMessage(kWindowSized);
    MessageServer()->MessageSend(message.Get());
}

uint32_t cTSMainToolbar::RunPaused(void *window, bool modal, uint32_t fallback)
{
    if (mRunningDialog) return 0xffffffff;
    mRunningDialog = true;
    uint32_t result = fallback;
    auto *const windows = static_cast<cIGZWinMgr *>(GetCachedServiceObjectD());
    if (modal) {
        PushPause();
        result = windows->DoModal(static_cast<cIGZUnknown *>(window));
        PopPause();
    } else if (windows && windows->GetMainWindow()) {
        auto *const shown = static_cast<ifaces::cIGZWin *>(window);
        As<ifaces::cIGZWin>(windows->GetMainWindow())->InsertChild(shown);
        shown->SetFlag(0x1000, true);
    }
    mRunningDialog = false;
    return result;
}
bool cTSMainToolbar::IsRunningDialog() { return mRunningDialog; }

// ---- speed and pauses ------------------------------------------------------------------------------------------------

void cTSMainToolbar::SetGameSpeed(int32_t speed, bool fromUser, bool sound)
{
    cITSSimulator *const simulator = Simulator();
    if (!simulator) return;
    if (speed == simulator->GetGameSpeed()) {
        if (fromUser && simulator->IsPaused()) SetPaused(false, sound);
        return;
    }
    if (fromUser && simulator->IsPaused()) SetPaused(false, false);
    SendValue(kSpeedChanged, static_cast<uint32_t>(speed));
    if (sound && !simulator->IsPaused()) PlaySpeedSound(speed);
}

void cTSMainToolbar::SetPaused(bool paused, bool sound)
{
    const bool wasPaused = mPaused;
    mPaused = paused;
    if (!paused && PausePushed() && PanelMode() != kRewardMode) return;
    const cRZAutoRefCount<cIGZMessage2Standard> message = NewMessage(kPauseChanged);
    message->SetData1(paused);
    MessageServer()->MessageSend(message.Get());
    if (!sound || wasPaused == paused) return;
    if (mPaused)
        PlayButtonSound(ts2_rva_10de554);
    else if (cITSSimulator *const simulator = Simulator())
        PlaySpeedSound(simulator->GetGameSpeed());
}

// The first of the pushed pauses pauses the game and the last one taken back lets it run, unless the player paused it.
void cTSMainToolbar::PushPause()
{
    if (mPauseCount++ == 0 && !mPaused) SendValue(kPauseChanged, 1);
}
void cTSMainToolbar::PopPause()
{
    if (--mPauseCount == 0 && !mPaused) SendValue(kPauseChanged, 0);
}
bool cTSMainToolbar::PausePushed() { return mPauseCount != 0; }

void cTSMainToolbar::SetApplicationActive(bool active)
{
    if (mRunsWhileInactive || mPausedWhileInactive != active) return;
    mPausedWhileInactive = !active;
    if (active)
        PopPause();
    else
        PushPause();
}

void cTSMainToolbar::SwitchDayAndNight()
{
    cITSSimulator *const simulator = Simulator();
    if (!simulator) return;
    switch (simulator->GetStoredClockState()) {
    case 0:
    case 3: simulator->SetClockState(2); break;
    case 1:
    case 2: simulator->SetClockState(0); break;
    default: break;
    }
}

// ---- what the user interface is set to -------------------------------------------------------------------------------

int32_t cTSMainToolbar::PanelMode() { return static_cast<int32_t>(mPanelMode); }
uint32_t cTSMainToolbar::RequestedPanelMode() { return mRequestedPanelMode; }
int32_t cTSMainToolbar::Level() { return mLevel; }
int32_t cTSMainToolbar::View() { return mView; }
void cTSMainToolbar::SetUnidentifiedB4(uint16_t value) { mUnidentifiedB4 = value; }
uint16_t cTSMainToolbar::UnidentifiedB4() { return mUnidentifiedB4; }
void cTSMainToolbar::SetUnidentified9F(bool value) { mUnidentified9F = value; }
bool cTSMainToolbar::Unidentified9F() { return mUnidentified9F; }
bool cTSMainToolbar::RotatesCameraSims1Way() { return mRotateCameraSims1Mode; }
void cTSMainToolbar::SetUnidentifiedAC(bool value) { mUnidentifiedAC = value; }
void cTSMainToolbar::SetUnidentifiedAD(bool value) { mUnidentifiedAD = value; }
bool cTSMainToolbar::UnidentifiedAC() { return mUnidentifiedAC; }
bool cTSMainToolbar::UnidentifiedAD() { return mUnidentifiedAD; }
bool cTSMainToolbar::ConstrainsFloorElevation() { return mConstrainFloorElevation; }
bool cTSMainToolbar::SnapsObjectsToGrid() { return mSnapObjectsToGrid; }
bool cTSMainToolbar::ControlsPets() { return mControlPets; }
bool cTSMainToolbar::ShowsXRayCursor() { return mShowXRayCursor; }
bool cTSMainToolbar::IsLotTerrainEditEnabled() { return mLotTerrainEditEnabled; }
bool cTSMainToolbar::IsUnidentified129Clear() { return !mUnidentified129; }

void cTSMainToolbar::SetTilesUnlocked(bool unlocked)
{
    if (AreTilesUnlocked() == unlocked) return;
    mTilesLocked = !unlocked;
    if (auto *const floors = static_cast<nTSSG::cIFloorManager *>(SceneSystem()->GetFloorManager())) floors->RefreshAll();
}
bool cTSMainToolbar::AreTilesUnlocked() { return !mTilesLocked; }

void cTSMainToolbar::SetUnidentifiedB0(float roofPitch) { mRoofPitch = roofPitch; }
bool cTSMainToolbar::UnidentifiedB0(float *roofPitch)
{
    // As good as zero: fewer than 32 floats away from it.
    constexpr float kNearZero = 32 * std::numeric_limits<float>::denorm_min();
    if (mRoofPitch >= -kNearZero && mRoofPitch < kNearZero) return false;
    if (roofPitch) *roofPitch = mRoofPitch;
    return true;
}

void cTSMainToolbar::SetSeasonView(int32_t value)
{
    mSeasonView = value;
    if (value == 2) mUnidentified68 = 2;
}
int32_t cTSMainToolbar::SeasonView() { return mSeasonView; }
int32_t cTSMainToolbar::Unidentified68() { return mUnidentified68; }

int32_t cTSMainToolbar::Zoom() { return mZoom; }
void cTSMainToolbar::SetZoom(int32_t value) { mZoom = value; }
void cTSMainToolbar::StepZoom(int32_t delta)
{
    const int32_t zoom = mZoom + delta;
    if (zoom >= 1 && zoom <= 7) mZoom = zoom;
}

// ---- the camera ------------------------------------------------------------------------------------------------------

// Build mode on, or back to the mode before it: the ceiling's camera when that is the one in use, else the live one.
void cTSMainToolbar::SetBuildMode(bool on)
{
    int32_t mode = mMode != kBuildCamera ? mMode : kLiveCamera;
    if (cITSCameraControllerManager *const cameras = Cameras()) {
        cameras->ActivateController(on ? "Build" : mode != kLiveCamera ? "Ceiling" : "Live");
        if (on && !ts2_rva_10dc598) {
            ts2_rva_10dc598 = true;
            cameras->Update(0xffffffff);
            FocusSelected();
        }
    }
    if (on) mode = kBuildCamera;
    mMode = mode;
}
bool cTSMainToolbar::IsBuildMode() { return mMode == kBuildCamera; }

void cTSMainToolbar::SetCeilingMode(bool on)
{
    int32_t mode = mMode != kCeilingCamera ? mMode : kLiveCamera;
    if (cITSCameraControllerManager *const cameras = Cameras()) {
        cameras->ActivateController(on ? "Ceiling" : mode != kLiveCamera ? "Build" : "Live");
        if (on && !ts2_rva_10dc599) {
            ts2_rva_10dc599 = true;
            cameras->Update(0xffffffff);
        }
    }
    if (on) mode = kCeilingCamera;
    mMode = mode;
}
bool cTSMainToolbar::IsCeilingMode() { return mMode == kCeilingCamera; }

void cTSMainToolbar::SetCameraFollows(bool follows)
{
    if (cITSCameraSmoothSims1Controller *const camera = AcquireLotCamera()) {
        camera->SetFollowEnabled(follows);
        camera->Release();
    }
}

void cTSMainToolbar::FocusSelected()
{
    if (ifaces::GscObjectTable *const objects = ObjectTable()) FollowPerson(objects->GetSelectedPerson());
}

void cTSMainToolbar::FollowSelectedPerson(bool on)
{
    if (on) FocusSelected();
    SetCameraFollows(on);
}

void cTSMainToolbar::SetFollowedPerson(ifaces::cITSPerson *person, bool on)
{
    uint32_t followed = 0;
    if (on && person) {
        FollowPerson(person);
        auto *const info = As<cITSObjectSelector>(person->GetSimObject()->GetObjectInfo());
        followed = static_cast<uint32_t>(info->GetGUID());
    }
    mFollowedObject = followed;
    SetCameraFollows(on);
}

uint32_t cTSMainToolbar::GetFollowedObject()
{
    cITSCameraSmoothSims1Controller *const camera = AcquireLotCamera();
    if (!camera || !camera->GetFollowEnabled()) mFollowedObject = 0;
    if (camera) camera->Release();
    return mFollowedObject;
}

void cTSMainToolbar::SelectNextPerson()
{
    if (ObjectTable()) As<cIEdithObjectModule>(ObjectTable())->SelectNextPerson();
}

void cTSMainToolbar::ShowLivePicture(uint32_t objectId)
{
    if (!mLivePicture) return;
    if (objectId != 0 && mLivePicturesOn)
        mLivePicture->Follow(objectId);
    else
        mLivePicture->StopFollowing();
}

void cTSMainToolbar::SetLivePictures(bool on)
{
    mLivePicturesOn = on;
    if (!on) ShowLivePicture(0);
}

// ---- the tools -------------------------------------------------------------------------------------------------------

cITSUserToolHandler *cTSMainToolbar::GetToolHandler() { return mToolHandler.Get(); }
cITSUserToolUndoManager *cTSMainToolbar::GetUndoManager() { return mUndoManager.Get(); }

void cTSMainToolbar::SetRewardToolActive(bool on)
{
    if (mPanelMode != kRewardMode || !mPanel) return;
    auto *const mode = static_cast<cTSUIModeReward *>(mPanel);
    if (on)
        mode->SelectTool(kPlaceRewardTool, nullptr);
    else
        mode->ReleaseTool();
}

void cTSMainToolbar::PlaceReward(uint32_t id, bool withRewardTool)
{
    if (mPanelMode != kRewardMode) {
        SetPanelMode(kRewardMode, true);
        if (mPanelMode != kRewardMode) return;
    }
    const cRZAutoRefCount<cRZVariant> reward(new cRZVariant(id));
    static_cast<cTSUIModeReward *>(mPanel)->SelectTool(withRewardTool ? kPlaceRewardTool : kPlaceObjectTool, reward.Get());
}

void cTSMainToolbar::SelectBuildTool(uint32_t toolClass, cIGZUnknown *argument)
{
    if (mPanelMode == kBuildMode) static_cast<cTSUIModeBuild *>(mPanel)->SelectTool(toolClass, argument);
}
void cTSMainToolbar::SelectBuyTool(uint32_t toolClass, cIGZUnknown *argument)
{
    if (mPanelMode == kBuyMode) static_cast<cTSUIModeBuy *>(mPanel)->SelectTool(toolClass, argument);
}

// ORIGINAL-BUG: the variant is made without a reference here, so it is only freed when the tool counts it.
void cTSMainToolbar::PlaceObject(uint32_t id)
{
    if (mPanelMode == kBuyMode)
        static_cast<cTSUIModeBuy *>(mPanel)->SelectTool(kPlaceObjectTool, new cRZVariant(id));
    else if (mPanelMode == kBuildMode)
        static_cast<cTSUIModeBuild *>(mPanel)->SelectTool(kPlaceObjectTool, new cRZVariant(id));
}

void cTSMainToolbar::SelectTool(uint32_t toolClass, cIGZUnknown *argument)
{
    cITSUserToolHandler *const handler = GetToolHandler();
    if (!handler) return;
    handler->UnregisterTool(0, 0);
    handler->UnregisterTool(ToolKey::kControlKey, 0);
    handler->UnregisterTool(ToolKey::kLeftButtonKey, 0);
    handler->UnregisterTool(ToolKey::kControlKey | ToolKey::kLeftButtonKey, 0);
    handler->RegisterTool(0, toolClass, argument, 0);
    handler->SetToolView(0, ToolKey::kLeftButtonKey, 0);
}

void cTSMainToolbar::StartTools(cIGZUnknown *view)
{
    if (GetToolHandler()->Start(view)) RegisterCameraTools();
}

void cTSMainToolbar::RegisterCameraTools()
{
    cITSUserToolHandler *const handler = GetToolHandler();
    if (!handler) return;
    for (const CameraToolKey &tool : kCameraTools) {
        if (tool.sameToolAs != 0)
            handler->SetToolView(tool.sameToolAs, tool.key, 0);
        else
            handler->RegisterTool(tool.key, tool.toolClass, nullptr, 0);
    }
}
void cTSMainToolbar::UnregisterCameraTools()
{
    cITSUserToolHandler *const handler = GetToolHandler();
    if (!handler) return;
    for (const CameraToolKey &tool : kCameraTools) handler->UnregisterTool(tool.key, tool.toolClass);
}
