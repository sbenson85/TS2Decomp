#pragma once
// The main toolbar (service 0xe92db716) as the build tools ask it: the undo manager, whether the ground's rules hold
// and whether the lot's fixed tiles are open. Anything else stops the program and names itself.
#include "lot_world_load.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/cTSMainToolbar.h"

namespace golden::build {

using lotcatalog::Unasked;

class Toolbar final : public cITSMainToolbar, public rz::cRZSystemService {
public:
    Toolbar() : rz::cRZSystemService(0xe92db716, 0) {}

    // What a player's cheats and settings change; a case that sets one leaves it to Lot::Clear to put back.
    bool constrainsFloors = true;
    bool tilesUnlocked = false;

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != cITSMainToolbar::kIID) return rz::cRZSystemService::QueryInterface(iid, out);
        *out = static_cast<cITSMainToolbar *>(this);
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return rz::cRZSystemService::AddRef(); }
    uint32_t Release() override { return rz::cRZSystemService::Release(); }
    bool Init() override { return true; }

    int32_t PanelMode() override { return kBuildMode; }
    int32_t Level() override { return 0; }
    int32_t View() override { return static_cast<int32_t>(lotstandins::WallView::kUp); }
    int32_t SeasonView() override { return 0; }
    bool AreTilesUnlocked() override { return tilesUnlocked; }
    bool ConstrainsFloorElevation() override { return constrainsFloors; }
    cITSUserToolUndoManager *GetUndoManager() override { return &mUndo; }
    uint16_t UnidentifiedB4() override { return 1; } // the quarter turns of the next floor laid

    void MarkModified() override { Unasked("toolbar", "MarkModified"); }
    bool IsModified() override { return Unasked("toolbar", "IsModified"); }
    bool IsLotChanged() override { return Unasked("toolbar", "IsLotChanged"); }
    bool SaveTo(cITSObjectFileRef *) override { return Unasked("toolbar", "SaveTo"); }
    bool LoadFrom(cITSObjectFileRef *) override { return Unasked("toolbar", "LoadFrom"); }
    void ResetGameState() override { Unasked("toolbar", "ResetGameState"); }
    void SetControlPanel(ifaces::cIGZWin *) override { Unasked("toolbar", "SetControlPanel"); }
    ifaces::cIGZWin *GetControlPanel() override { return Unasked("toolbar", "GetControlPanel"); }
    void SetController(cIGZUnknown *) override { Unasked("toolbar", "SetController"); }
    cIGZUnknown *GetSceneGraphWindow() override { return Unasked("toolbar", "GetSceneGraphWindow"); }
    cITSUCPState *GetControlPanelState() override { return Unasked("toolbar", "GetControlPanelState"); }
    cIGZUnknown *GetControlPanelWindow(uint32_t) override { return Unasked("toolbar", "GetControlPanelWindow"); }
    void SetGameSpeed(int32_t, bool, bool) override { Unasked("toolbar", "SetGameSpeed"); }
    void SetPaused(bool, bool) override { Unasked("toolbar", "SetPaused"); }
    void PushPause() override { Unasked("toolbar", "PushPause"); }
    void PopPause() override { Unasked("toolbar", "PopPause"); }
    bool PausePushed() override { return Unasked("toolbar", "PausePushed"); }
    void SetApplicationActive(bool) override { Unasked("toolbar", "SetApplicationActive"); }
    void OnWindowActivated(bool) override { Unasked("toolbar", "OnWindowActivated"); }
    uint32_t RequestedPanelMode() override { return Unasked("toolbar", "RequestedPanelMode"); }
    void SetPanelMode(uint32_t, bool) override { Unasked("toolbar", "SetPanelMode"); }
    void SetLevel(int32_t) override { Unasked("toolbar", "SetLevel"); }
    void SetView(int32_t) override { Unasked("toolbar", "SetView"); }
    void SetUnidentifiedB4(uint16_t) override { Unasked("toolbar", "SetUnidentifiedB4"); }
    void SetQuickTips(bool) override { Unasked("toolbar", "SetQuickTips"); }
    void SetUnidentified9F(bool) override { Unasked("toolbar", "SetUnidentified9F"); }
    bool Unidentified9F() override { return Unasked("toolbar", "Unidentified9F"); }
    bool RotatesCameraSims1Way() override { return Unasked("toolbar", "RotatesCameraSims1Way"); }
    cITSUserToolHandler *GetToolHandler() override { return Unasked("toolbar", "GetToolHandler"); }
    void GoToObject(uint32_t) override { Unasked("toolbar", "GoToObject"); }
    void FollowPerson(ifaces::cITSPerson *) override { Unasked("toolbar", "FollowPerson"); }
    void FocusSelected() override { Unasked("toolbar", "FocusSelected"); }
    void FollowSelectedPerson(bool) override { Unasked("toolbar", "FollowSelectedPerson"); }
    void SetFollowedPerson(ifaces::cITSPerson *, bool) override { Unasked("toolbar", "SetFollowedPerson"); }
    void SelectNextPerson() override { Unasked("toolbar", "SelectNextPerson"); }
    uint32_t GetFollowedObject() override { return Unasked("toolbar", "GetFollowedObject"); }
    void ShowLivePicture(uint32_t) override { Unasked("toolbar", "ShowLivePicture"); }
    cRZString *GetGameTitle() override { return Unasked("toolbar", "GetGameTitle"); }
    cIGZUnknown *GetEventSink() override { return Unasked("toolbar", "GetEventSink"); }
    void SetRewardToolActive(bool) override { Unasked("toolbar", "SetRewardToolActive"); }
    void PlaceReward(uint32_t, bool) override { Unasked("toolbar", "PlaceReward"); }
    void SelectBuildTool(uint32_t, cIGZUnknown *) override { Unasked("toolbar", "SelectBuildTool"); }
    void SetTilesUnlocked(bool) override { Unasked("toolbar", "SetTilesUnlocked"); }
    void SetUnidentifiedAC(bool) override { Unasked("toolbar", "SetUnidentifiedAC"); }
    void SetUnidentifiedAD(bool) override { Unasked("toolbar", "SetUnidentifiedAD"); }
    bool SnapsObjectsToGrid() override { return Unasked("toolbar", "SnapsObjectsToGrid"); }
    bool UnidentifiedAC() override { return Unasked("toolbar", "UnidentifiedAC"); }
    bool UnidentifiedAD() override { return Unasked("toolbar", "UnidentifiedAD"); }
    void SetUnidentifiedB0(float) override { Unasked("toolbar", "SetUnidentifiedB0"); }
    bool UnidentifiedB0(float *) override { return Unasked("toolbar", "UnidentifiedB0"); }
    void SelectBuyTool(uint32_t, cIGZUnknown *) override { Unasked("toolbar", "SelectBuyTool"); }
    void PlaceObject(uint32_t) override { Unasked("toolbar", "PlaceObject"); }
    void SetSeasonView(int32_t) override { Unasked("toolbar", "SetSeasonView"); }
    int32_t Unidentified68() override { return Unasked("toolbar", "Unidentified68"); }
    int32_t Zoom() override { return Unasked("toolbar", "Zoom"); }
    void SetZoom(int32_t) override { Unasked("toolbar", "SetZoom"); }
    void StepZoom(int32_t) override { Unasked("toolbar", "StepZoom"); }
    void SwitchDayAndNight() override { Unasked("toolbar", "SwitchDayAndNight"); }
    void SetBuildMode(bool) override { Unasked("toolbar", "SetBuildMode"); }
    bool IsBuildMode() override { return Unasked("toolbar", "IsBuildMode"); }
    void SetCeilingMode(bool) override { Unasked("toolbar", "SetCeilingMode"); }
    bool IsCeilingMode() override { return Unasked("toolbar", "IsCeilingMode"); }
    bool IsUnidentified129Clear() override { return Unasked("toolbar", "IsUnidentified129Clear"); }
    void SelectTool(uint32_t, cIGZUnknown *) override { Unasked("toolbar", "SelectTool"); }
    uint32_t PickLotPoint(int32_t, int32_t, int32_t *) override { return Unasked("toolbar", "PickLotPoint"); }
    void StartTools(cIGZUnknown *) override { Unasked("toolbar", "StartTools"); }
    void RegisterCameraTools() override { Unasked("toolbar", "RegisterCameraTools"); }
    void UnregisterCameraTools() override { Unasked("toolbar", "UnregisterCameraTools"); }
    cIGZUnknown *GetSceneGraphWindowUnchecked() override { return Unasked("toolbar", "GetSceneGraphWindowUnchecked"); }
    uint32_t RunPaused(void *, bool, uint32_t) override { return Unasked("toolbar", "RunPaused"); }
    uint32_t ShowDialog(const cIGZString *, const cIGZString *, uint32_t, uint32_t, cIGZBuffer *) override
    {
        return Unasked("toolbar", "ShowDialog");
    }
    cITSUIPauseIndicator *GetPauseIndicator() override { return Unasked("toolbar", "GetPauseIndicator"); }
    cITSWinAnimationRecorder *GetAnimationRecorder() override { return Unasked("toolbar", "GetAnimationRecorder"); }
    cIGZUnknown *UnidentifiedD8() override { return Unasked("toolbar", "UnidentifiedD8"); }
    void SetUnidentifiedD8(cIGZUnknown *) override { Unasked("toolbar", "SetUnidentifiedD8"); }
    bool ControlsPets() override { return Unasked("toolbar", "ControlsPets"); }
    cIGZUnknown *GetNeighborhoodPanel() override { return Unasked("toolbar", "GetNeighborhoodPanel"); }
    void SetNeighborhoodPanel(cIGZUnknown *) override { Unasked("toolbar", "SetNeighborhoodPanel"); }
    bool ShowsXRayCursor() override { return Unasked("toolbar", "ShowsXRayCursor"); }
    bool IsRunningDialog() override { return Unasked("toolbar", "IsRunningDialog"); }
    bool IsLotTerrainEditEnabled() override { return Unasked("toolbar", "IsLotTerrainEditEnabled"); }
    void OnWindowSized(bool) override { Unasked("toolbar", "OnWindowSized"); }

private:
    cTSUserToolUndoManager mUndo;
};

} // namespace golden::build
