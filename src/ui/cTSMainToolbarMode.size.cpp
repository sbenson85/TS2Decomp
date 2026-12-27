// cTSMainToolbar: the panel modes (src/ui/cTSMainToolbar.h): changing them, a lot's first one, the pause indicator.
#include "ui/cTSMainToolbar.h"

#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZFrameWork.h"
#include "ifaces/GscObjectTable.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cRZCmdLine.h"
#include "simantics/cEdithObjectModule.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSObject.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/BoolSettings.h"
#include "ui/UIQueries.h"
#include "ui/cTSMainToolbarInternal.h"
#include "ui/cTSUIAcceleratorManager.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIMode.h"
#include "ui/cTSUIPauseIndicator.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinAnimationRecorder.h"
#include "ui/cTSWinProcPIP.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"

#include <algorithm>

using namespace toolbar;

namespace {

constexpr uint32_t kPanelModeChanged = 0x4c3220e7;
constexpr uint32_t kPanelModeNote = 0x89400560; // to the control panel
constexpr uint32_t kModeOnLot = 0xbea28c2;      // cTSGameStateController's modes
constexpr uint32_t kModeLoadingLot = 0x2c1805b0;
constexpr uint32_t kDormitoryLot = 2;           // cITSLotInfo::GetLotType

bool IsBuildOrBuy(uint32_t mode) { return mode == cITSMainToolbar::kBuildMode || mode == cITSMainToolbar::kBuyMode; }

// The apartment's tips run as a tree of the lot's global object.
void StartApartmentTips()
{
    bool subLotToolsDisabled = false;
    bool baseLotToolsDisabled = false;
    ReadBoolSetting("aptSubLotSpecificToolsDisabled", &subLotToolsDisabled);
    ReadBoolSetting("aptBaseLotSpecificToolsDisabled", &baseLotToolsDisabled);
    if (!subLotToolsDisabled && !baseLotToolsDisabled) return;
    if (cITSObject *const object = FindGlobalSimulationObject())
        object->ReportAnimError("CT - EP8 - Gametips - Build Buy Mode", false); // slot 239 runs the tree of this name
}

} // namespace

// Building goes on with the camera it was left with. Live mode shows its own, but remembers which that was.
void cTSMainToolbar::ChangeCameraMode(uint32_t panelMode)
{
    const bool building = IsBuildOrBuy(panelMode);
    switch (mMode) {
    case kBuildCamera:
        SetBuildMode(building);
        if (!building) mMode = kBuildCamera;
        break;
    case kCeilingCamera:
        SetCeilingMode(building);
        if (!building) mMode = kCeilingCamera;
        break;
    default: SetBuildMode(false); break;
    }
}

void cTSMainToolbar::SwitchAccelerators(cIGZWinKeyAccelerator *accelerators)
{
    if (mAccelerators.Get() == accelerators) return;
    cITSUIServiceManager *const services = GetUIServiceManager();
    if (!services) return;
    auto *const manager = static_cast<cITSUIAcceleratorManager *>(services->GetService6());
    if (!manager) return;
    manager->RemoveAccelerator(mAccelerators.Get());
    mAccelerators = accelerators;
    manager->AddAccelerator(accelerators, true);
}

void cTSMainToolbar::SetPanelMode(uint32_t mode, bool tellControlPanel)
{
    auto *const windows = static_cast<cIGZWinMgr *>(GetCachedServiceObjectD());
    mRequestedPanelMode = mode;
    delete mPanel;
    mPanel = nullptr;
    if (windows && windows->GetMainWindow()) windows->SetFocus(windows->GetMainWindow());
    if (mController) {
        if (mode == kLiveMode)
            mController->SetWaitCursor();
        else
            mController->SetCursor(0);
    }

    if (IsBuildOrBuy(mode) || mode == kLiveMode) ChangeCameraMode(mode);
    if (IsBuildOrBuy(mode)) {
        StartApartmentTips();
        mEnteredBuildOrBuy = true;
    }
    if (IsBuildOrBuy(mPanelMode) && !IsBuildOrBuy(mode)) {
        if (cITSSimulator *const simulator = Simulator()) simulator->SetClockState(simulator->GetClockState());
    }
    if (mode == kLiveMode && mEnteredBuildOrBuy) {
        mEnteredBuildOrBuy = false;
        if (auto *const outside = worldsvc::GetWorldDB()->GetOutsideSupport()) outside->Rebuild();
    }
    if (mPanelMode == kRewardMode && IsBuildOrBuy(mode)) {
        if (cITSUserToolUndoManager *const undo = GetUndoManager()) undo->ClearAll();
    }

    const int32_t view = View();
    SetView(2);
    mPanelMode = mode;
    SetView(view);

    // the engine's "Mode", the simulator's global 19 (0x621006): 0 live, 1 build, 2 buy, 3 options, 4 camera.
    int16_t simulationMode;
    switch (mode) {
    case kNoMode: mPanel = new cTSUIModeNone; simulationMode = 3; break;
    case kCASMode: mPanel = new cTSUIModeCAS; simulationMode = 0; break;
    case kLiveMode: mPanel = new cTSUIModeLive; simulationMode = 0; break;
    case kBuyMode: mPanel = new cTSUIModeBuy; simulationMode = 2; break;
    case kBuildMode: mPanel = new cTSUIModeBuild; simulationMode = 1; break;
    case kAlbumMode: mPanel = new cTSUIModeAlbum; simulationMode = 4; break;
    case kOptionsMode: mPanel = new cTSUIModeOptions; simulationMode = 3; break;
    case kNeighborhoodMode:
    case kTripMode: mPanel = new cTSUIModeNeighborhood; simulationMode = 3; break;
    case kCinematicMode: mPanel = new cTSUIModeCinematic; simulationMode = 0; break;
    case kRewardMode: mPanel = new cTSUIModeReward; simulationMode = 2; break;
    case kPaintingMode: mPanel = new cTSUIModePainting; simulationMode = 0; break;
    default: simulationMode = tellControlPanel; break; // ORIGINAL-BUG: 0x62153b has no number for the rest and passes this on
    }

    switch (mode) {
    case kCASMode: SwitchAccelerators(mCASAccelerators.Get()); break;
    case kNeighborhoodMode: SwitchAccelerators(mNeighborhoodAccelerators.Get()); break;
    case kTripMode: SwitchAccelerators(mTripAccelerators.Get()); break;
    case kCinematicMode: SwitchAccelerators(mCinematicAccelerators.Get()); break;
    case kPaintingMode: SwitchAccelerators(mPaintingAccelerators.Get()); break;
    default: SwitchAccelerators(mLotAccelerators.Get()); break;
    }

    Simulator()->SetGlobals19And55(simulationMode, static_cast<int16_t>(mode));
    if (mLivePicture)
        PostWindowMessageWords(As<cIGZWin>(mLivePicture->GetWindow()), WindowMessage::kCommand, kPanelModeChanged, mode, 0);
    const cRZAutoRefCount<cIGZMessage2Standard> message = NewMessage(kPanelModeChanged);
    message->SetData1(mode);
    MessageServer()->MessagePost(message.Get(), 0);
    if (mPauseIndicator) mPauseIndicator->SetState(mPanelMode == kLiveMode);
    if (tellControlPanel) TellControlPanel(kPanelModeNote, mode);
}

// The player's way into a lot: the mode it opens in, the speed the command line asks for, and the level and walls it was
// left with.
void cTSMainToolbar::StartLot()
{
    cITSGameStateController *const game = GameState();
    cITSGlobals *const globals = TSGlobals();
    if (game->GetModeId() != kModeOnLot && game->GetModeId() != kModeLoadingLot) return;

    // Live, with somebody there to play; else buy, or in a dormitory build.
    uint32_t mode = kLiveMode;
    auto *const objects = As<cIEdithObjectModule>(globals->GetObjectTable());
    auto *const bridge = static_cast<cITSUIBridge *>(globals->GetUIBridge());
    if (bridge && objects) {
        objects->UpdateSelectablePersons();
        if (!bridge->GetSelectedPerson()) {
            mode = kBuyMode;
            if (game->CurrentLot() && game->CurrentLot()->GetLotType() == kDormitoryLot) {
                bool dormitoryToolsDisabled = true;
                ReadBoolSetting("dormSpecificToolsDisabled", &dormitoryToolsDisabled);
                if (dormitoryToolsDisabled) mode = kBuildMode;
            }
        }
    }
    SetPanelMode(mode, true);

    const cIGZCmdLine *const commandLine = RZFramework()->CommandLine();
    if (globals->TestingCheatsEnabled() && commandLine->IsSwitchPresent(cRZString("startPaused"))) mPaused = true;
    if (globals->TestingCheatsEnabled() && commandLine->IsSwitchPresent(cRZString("startUnpaused"))) mPaused = false;
    SetPaused(mPaused, false);
    SetView(mView);

    // Every level is shown once, from the lowest up, before the saved one is.
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    const int32_t lowest = world->GetMinLevel();
    const int32_t highest = world->GetMaxLevel();
    const int32_t level = std::clamp(mLevel, lowest, highest);
    mLevel = lowest;
    SetLevel(highest);
    SetLevel(level);
    mLotEntered = true;
}

void cTSMainToolbar::UpdatePauseIndicator()
{
    cITSSimulator *const simulator = Simulator();
    if (!simulator || !mPauseIndicator) return;
    const bool recording = mAnimationRecorder && mAnimationRecorder->IsVisible();
    mPauseIndicator->SetVisible(mPanelMode != kCASMode && simulator->IsPaused() && !recording);
}
