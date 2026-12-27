#pragma once
// cTSMainToolbar (0x130 bytes; RVAs 1.18.0.187): the system service (id 0xe92db716) that holds what the user interface of a
// lot or a neighbourhood is doing: the panel mode (live, buy, build, Create-a-Sim ...) and that mode's tools, the level and
// the walls shown, the game's speed and its pauses, and the windows and services the modes share. The rest of the game asks
// it through cITSMainToolbar; the keyboard shortcuts, the settings and the UI scripts reach it as messages.
//
// Faces (RTTI order): +0 cRZSystemService (the game's vtable 0xde1cd4, 13 slots), +4 its cRZUnknownMT (0xde1d0c, 6),
// +0x1c cITSMainToolbar (0xde1d28, 94), +0x20 cIGZMessageTarget (0xde1ea4, 4), +0x24 cIGZMessageTarget2 (0xde1eb8, 4),
// +0x28 cIGZSerializable (0xde1ecc, 6). The COM director's creator 0x61e0e9 makes the only one.
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <list>

class cIGZBuffer;
class cIGZMessage2Standard;
class cIGZWinKeyAccelerator;
class cITSCameraGenericController;
class cITSMainToolbarEventSink;
class cITSObjectFileRef;
class cITSUCPState;
class cITSUIBridge;
class cITSUIModeObject;
class cITSUIPauseIndicator;
class cITSUserToolHandler;
class cITSUserToolUndoManager;
class cITSWinAnimationRecorder;
class cITSWinProcPIP;
class cITSWinSceneGraph;
class cTSWinAnimationRecorder;
namespace ifaces {
class cIGZWin;
class cITSPerson;
class cTSObject;
} // namespace ifaces

// cITSMainToolbar (iid 0x292db38c, 94 slots): the state of the lot's (or the neighbourhood's) user interface.
class cITSMainToolbar : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x292db38c;

    // The panel mode: which cTSUIMode... object is alive (SetPanelMode).
    enum Mode : uint32_t {
        kNoMode = 0,
        kCASMode = 1,
        kLiveMode = 2,
        kBuyMode = 3,
        kBuildMode = 4,
        kAlbumMode = 5,
        kOptionsMode = 6,
        kUnidentifiedMode7 = 7, // unused: 0x621006 makes no mode object for it and 0x61dbc4 has no name for it
        kNeighborhoodMode = 8,
        kTripMode = 9, // the vacation neighbourhood a family picks its trip in
        kCinematicMode = 10,
        kRewardMode = 11,
        kPaintingMode = 12,
    };

    virtual bool Init() = 0;                                       // 3 (thunk 0x61e6d3 to the service's Init)
    virtual void MarkModified() = 0;                               // 4 0x61fed0
    virtual bool IsModified() = 0;                                 // 5 0x61b94c
    virtual bool IsLotChanged() = 0;                               // 6 folded 0x577030: messages 0xdd and 0x98
    virtual bool SaveTo(cITSObjectFileRef *file) = 0;              // 7 0x6208e5: the persist system's slot 72
    virtual bool LoadFrom(cITSObjectFileRef *file) = 0;            // 8 0x61fddd: the persist system's slot 73
    virtual void ResetGameState() = 0;                             // 9 0x61e6db
    virtual void SetControlPanel(ifaces::cIGZWin *window) = 0;     // 10 folded 0x230ec0 (not counted)
    virtual ifaces::cIGZWin *GetControlPanel() = 0;                // 11 folded 0x229b60
    virtual void SetController(cIGZUnknown *view) = 0;             // 12 0x621b33: the lot view (cITSWinSceneGraph)
    virtual cIGZUnknown *GetSceneGraphWindow() = 0;                // 13 0x61e388: the lot view's window, or null
    virtual cITSUCPState *GetControlPanelState() = 0;              // 14 0x61e32f
    // 15 0x61e248: the control panel's window for `panelId`; null without one.
    virtual cIGZUnknown *GetControlPanelWindow(uint32_t panelId) = 0;
    virtual void SetGameSpeed(int32_t speed, bool fromUser, bool sound) = 0; // 16 0x62190a
    virtual void SetPaused(bool paused, bool sound) = 0;           // 17 0x6217a6
    virtual void PushPause() = 0;                                  // 18 0x61fe0f
    virtual void PopPause() = 0;                                   // 19 0x622462
    virtual bool PausePushed() = 0;                                // 20 0x61fc1e
    virtual void SetApplicationActive(bool active) = 0;            // 21 0x620bd9: the game may pause while it is not
    virtual void OnWindowActivated(bool active) = 0;               // 22 folded 0x300a0: nothing
    virtual int32_t PanelMode() = 0;                               // 23 folded 0x1674b0
    virtual uint32_t RequestedPanelMode() = 0;                     // 24 folded 0x1674c0: PanelMode, once SetPanelMode is done
    virtual void SetPanelMode(uint32_t mode, bool tellControlPanel) = 0; // 25 0x621006
    virtual int32_t Level() = 0;                                   // 26 folded 0x147800
    virtual void SetLevel(int32_t level) = 0;                      // 27 0x620c7e
    virtual int32_t View() = 0;                                    // 28 folded 0x1694c0
    virtual void SetView(int32_t view) = 0;                        // 29 0x621ba2
    // The floor pattern's rotation, 1 at the start: cTSUserToolFloorPattern doubles or halves it at each turn, and
    // cTSUserToolUndoableFloorPattern reads it.
    virtual void SetUnidentifiedB4(uint16_t value) = 0;            // 30 0x620f58
    virtual uint16_t UnidentifiedB4() = 0;                         // 31 0x61e017
    virtual void SetQuickTips(bool on) = 0;                        // 32 0x61dfc9: the control panel's buttons show tooltips
    // While set, the tooltips of cTSUserToolObject and cTSUserToolStandardAction name any object pointed at, with its
    // id. Clear at the start; no caller of slot 33 is known.
    virtual void SetUnidentified9F(bool value) = 0;                // 33 0x621a9c
    virtual bool Unidentified9F() = 0;                             // 34 0x62245b
    virtual bool RotatesCameraSims1Way() = 0;                      // 35 folded 0x6208de: the setting "rotateCameraSims1Mode"
    virtual cITSUserToolHandler *GetToolHandler() = 0;             // 36 folded 0x251bf0
    virtual void GoToObject(uint32_t objectId) = 0;                // 37 0x61b1d5
    virtual void FollowPerson(ifaces::cITSPerson *person) = 0;     // 38 0x61b36c
    virtual void FocusSelected() = 0;                              // 39 0x61b33c: FollowPerson for the selected Sim
    virtual void FollowSelectedPerson(bool on) = 0;                // 40 0x61b09a: the same and the camera stays on them, or lets go
    virtual void SetFollowedPerson(ifaces::cITSPerson *person, bool on) = 0; // 41 0x61b120
    virtual void SelectNextPerson() = 0;                           // 42 0x620997
    virtual uint32_t GetFollowedObject() = 0;                      // 43 0x61e1bd: SetFollowedPerson's, while the camera follows
    virtual void ShowLivePicture(uint32_t objectId) = 0;           // 44 0x622301: the picture-in-picture view; 0 hides it
    virtual cRZString *GetGameTitle() = 0;                         // 45 0x61b909: the running product's name, for the dialogs
    virtual cIGZUnknown *GetEventSink() = 0;                       // 46 folded 0x24a310 (cITSMainToolbarEventSink)
    virtual cITSUserToolUndoManager *GetUndoManager() = 0;         // 47 folded 0x24bdc0
    virtual void SetRewardToolActive(bool on) = 0;                 // 48 0x61dfe6
    virtual void PlaceReward(uint32_t id, bool withRewardTool) = 0; // 49 0x6209c2
    virtual void SelectBuildTool(uint32_t toolClass, cIGZUnknown *argument) = 0; // 50 0x620915: in build mode
    virtual void SetTilesUnlocked(bool unlocked) = 0;              // 51 0x621a6b: the setting "lockTiles", the other way round
    // Two flags for work on quarter tiles, each switched by a command of its tool. With the first the floor tool lays
    // quarters of a tile; dragging a rectangle clears it, and so does choosing a build tool (0x61b61e) unless
    // cTSUserToolFloorPattern was in use. With the second cTSUserToolObject places objects on quarter tiles, if they
    // allow it.
    virtual void SetUnidentifiedAC(bool value) = 0;                // 52 folded 0x41a700
    virtual void SetUnidentifiedAD(bool value) = 0;                // 53 folded 0x41a820
    virtual bool ConstrainsFloorElevation() = 0;                   // 54 folded 0x61e010: "constrainFloorElevation"
    virtual bool AreTilesUnlocked() = 0;                           // 55 0x622450
    virtual bool SnapsObjectsToGrid() = 0;                         // 56 0x621f49: "snapObjectsToGrid"
    virtual bool UnidentifiedAC() = 0;                             // 57 folded 0x418a90
    virtual bool UnidentifiedAD() = 0;                             // 58 0x62026e
    // The pitch for single roofs, half the slope's tangent (the cheat individualRoofSlopeAngle sets it; 0x619068 starts it at 0).
    virtual void SetUnidentifiedB0(float roofPitch) = 0;           // 59 0x620ff5: mRoofPitch
    virtual bool UnidentifiedB0(float *roofPitch) = 0;             // 60 0x61e4d0: mRoofPitch; false for zero
    virtual void SelectBuyTool(uint32_t toolClass, cIGZUnknown *argument) = 0; // 61 0x620926: in buy mode
    virtual void PlaceObject(uint32_t id) = 0;                     // 62 0x6201dd: the object placing tool, in buy or build mode
    virtual void SetSeasonView(int32_t value) = 0;                 // 63 0x621cf5
    virtual int32_t SeasonView() = 0;                              // 64 folded 0x145520
    virtual int32_t Unidentified68() = 0;                          // 65 folded 0x169f60 always 2 (0x619068, slot 63)
    virtual int32_t Zoom() = 0;                                    // 66 folded 0x1e0950
    virtual void SetZoom(int32_t value) = 0;                       // 67 folded 0x1e5370
    virtual void StepZoom(int32_t delta) = 0;                      // 68 0x61b59f
    virtual void SwitchDayAndNight() = 0;                          // 69 0x61b910
    virtual void SetBuildMode(bool on) = 0;                        // 70 0x621aa9
    virtual bool IsBuildMode() = 0;                                // 71 0x5bb9f1
    virtual void SetCeilingMode(bool on) = 0;                      // 72 0x620c03
    virtual bool IsCeilingMode() = 0;                              // 73 folded 0x61e327
    virtual bool IsUnidentified129Clear() = 0;                     // 74 0x61e2fd true: only 0x619068 writes the flag
    virtual void SelectTool(uint32_t toolClass, cIGZUnknown *argument) = 0; // 75 0x620937: the tool of the bare left button
    virtual uint32_t PickLotPoint(int32_t x, int32_t y, int32_t *outPoint) = 0; // 76 0x61fc26: the lot point under a window point
    virtual void StartTools(cIGZUnknown *view) = 0;                // 77 0x620448: the tools take the lot view's events
    virtual void RegisterCameraTools() = 0;                        // 78 0x61abfd
    virtual void UnregisterCameraTools() = 0;                      // 79 0x6204bf
    virtual cIGZUnknown *GetSceneGraphWindowUnchecked() = 0;       // 80 0x622554: slot 13 for when there is a lot view
    // 81 0x61df34: shows `window` over the game: modal, with the game paused, and its answer returned; or not, and
    // `fallback` returned. -1 while another is being shown.
    virtual uint32_t RunPaused(void *window, bool modal, uint32_t fallback) = 0;
    // 82 0x61fed5: a message box. The strings are only passed on to the dialog, as strings: callers hand a
    // loaded table text (cTSString) or, for the recorder's two-line body, a plain cRZString. `picture` may be null.
    virtual uint32_t ShowDialog(const cIGZString *body, const cIGZString *title, uint32_t flags, uint32_t dialogId,
                                cIGZBuffer *picture) = 0;
    virtual cITSUIPauseIndicator *GetPauseIndicator() = 0;         // 83 folded 0x24b400
    virtual cITSWinAnimationRecorder *GetAnimationRecorder() = 0;  // 84 0x61e1aa
    // The Sim chooser (cITSWinProcSimChooser): the control panel's (cTSWinProcUCP) or Create-a-Sim's (cTSUISimEditor).
    // cTSWinProcSceneGraph asks for it.
    virtual cIGZUnknown *UnidentifiedD8() = 0;                     // 85 folded 0x24bdb0
    virtual void SetUnidentifiedD8(cIGZUnknown *object) = 0;       // 86 0x62179b (eax-ignored: the assignment's own)
    virtual bool ControlsPets() = 0;                               // 87 0x61af51: the setting "controlPets"
    virtual cIGZUnknown *GetNeighborhoodPanel() = 0;               // 88 folded 0x475440 (cITSWinProcNeighborhoodUCP)
    virtual void SetNeighborhoodPanel(cIGZUnknown *panel) = 0;     // 89 0x621772 (eax-ignored: the same)
    virtual bool ShowsXRayCursor() = 0;                            // 90 0x621f42: the setting "showXRayCursor"
    virtual bool IsRunningDialog() = 0;                            // 91 folded 0x418bc0: in RunPaused
    virtual bool IsLotTerrainEditEnabled() = 0;                    // 92 0x61fc17: message 0xdf; the neighbourhood's lot drag and terrain keys
    virtual void OnWindowSized(bool maximized) = 0;                // 93 0x6200be: message 0x6ca03a37
};

class cTSMainToolbar : public rz::cRZSystemService,
                       public cITSMainToolbar,
                       public cIGZMessageTarget,
                       public cIGZMessageTarget2,
                       public cIGZSerializable {
public:
    static constexpr uint32_t kVTable = 0xde1cd4;
    static constexpr uint32_t kVTable4 = 0xde1d0c;
    static constexpr uint32_t kToolbarVTable = 0xde1d28;
    static constexpr uint32_t kMessageVTable = 0xde1ea4;
    static constexpr uint32_t kMessage2VTable = 0xde1eb8;
    static constexpr uint32_t kSerialVTable = 0xde1ecc;
    static constexpr uint32_t kSize = 0x130;
    static constexpr uint32_t kServiceId = 0xe92db716;
    static constexpr uint32_t kSerialIid = 0xe4fda3d4;
    static constexpr uint32_t kClassId = 0x8b0c79d6; // GetGZCLSID

    cTSMainToolbar();                       // 0x619068
    ~cTSMainToolbar() noexcept override;    // 0x61a06b; deleting 0x61aa67 (+4 thunk 0x61aa20)
    cTSMainToolbar(const cTSMainToolbar &) = delete;
    cTSMainToolbar &operator=(const cTSMainToolbar &) = delete;

    // 0x61e0e9 (__cdecl): the COM director's creator: a new service, its cITSMainToolbar face (null when new failed).
    static cITSMainToolbar *__cdecl Create();
    // 0x61838f (__cdecl): the camera controller's interface `iid` into *out (cleared first); returns out.
    static void **__cdecl QueryCameraInterface(void **out, cITSCameraGenericController *camera, uint32_t iid);
    // 0x6206fc: the level-view override set and passed to the scene nodes (cTSMainToolbarView.size.cpp).
    __declspec(noinline) void SetLevelViewOverride(bool on);

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x620275; thunks 0x6202b2 / ba / c2 / ca / d2
    uint32_t AddRef() override;                              // folded 0x1cc320; thunks 0x61acba, 0x61acc2 and folded
    uint32_t Release() override;                             // folded 0x1cd7a0; thunks 0x6204af, 0x6204b7 and folded

    // ---- cIGZSystemService ----
    bool Init() override;                // 0x61e515 (also cITSMainToolbar slot 3)
    bool Shutdown() override;            // 0x62232a
    bool OnTick(uint32_t counter) override; // 0x62013a

    // ---- cITSMainToolbar (+0x1c) ----
    void MarkModified() override;
    bool IsModified() override;
    bool IsLotChanged() override;
    bool SaveTo(cITSObjectFileRef *file) override;
    bool LoadFrom(cITSObjectFileRef *file) override;
    void ResetGameState() override;
    void SetControlPanel(ifaces::cIGZWin *window) override;
    ifaces::cIGZWin *GetControlPanel() override;
    void SetController(cIGZUnknown *view) override;
    cIGZUnknown *GetSceneGraphWindow() override;
    cITSUCPState *GetControlPanelState() override;
    cIGZUnknown *GetControlPanelWindow(uint32_t panelId) override;
    void SetGameSpeed(int32_t speed, bool fromUser, bool sound) override;
    void SetPaused(bool paused, bool sound) override;
    void PushPause() override;
    void PopPause() override;
    bool PausePushed() override;
    void SetApplicationActive(bool active) override;
    void OnWindowActivated(bool active) override;
    int32_t PanelMode() override;
    uint32_t RequestedPanelMode() override;
    void SetPanelMode(uint32_t mode, bool tellControlPanel) override;
    int32_t Level() override;
    void SetLevel(int32_t level) override;
    int32_t View() override;
    void SetView(int32_t view) override;
    void SetUnidentifiedB4(uint16_t value) override;
    uint16_t UnidentifiedB4() override;
    void SetQuickTips(bool on) override;
    void SetUnidentified9F(bool value) override;
    bool Unidentified9F() override;
    bool RotatesCameraSims1Way() override;
    cITSUserToolHandler *GetToolHandler() override;
    void GoToObject(uint32_t objectId) override;
    void FollowPerson(ifaces::cITSPerson *person) override;
    void FocusSelected() override;
    void FollowSelectedPerson(bool on) override;
    void SetFollowedPerson(ifaces::cITSPerson *person, bool on) override;
    void SelectNextPerson() override;
    uint32_t GetFollowedObject() override;
    void ShowLivePicture(uint32_t objectId) override;
    cRZString *GetGameTitle() override;
    cIGZUnknown *GetEventSink() override;
    cITSUserToolUndoManager *GetUndoManager() override;
    void SetRewardToolActive(bool on) override;
    void PlaceReward(uint32_t id, bool withRewardTool) override;
    void SelectBuildTool(uint32_t toolClass, cIGZUnknown *argument) override;
    void SetTilesUnlocked(bool unlocked) override;
    void SetUnidentifiedAC(bool value) override;
    void SetUnidentifiedAD(bool value) override;
    bool ConstrainsFloorElevation() override;
    bool AreTilesUnlocked() override;
    bool SnapsObjectsToGrid() override;
    bool UnidentifiedAC() override;
    bool UnidentifiedAD() override;
    void SetUnidentifiedB0(float roofPitch) override;
    bool UnidentifiedB0(float *roofPitch) override;
    void SelectBuyTool(uint32_t toolClass, cIGZUnknown *argument) override;
    void PlaceObject(uint32_t id) override;
    void SetSeasonView(int32_t value) override;
    int32_t SeasonView() override;
    int32_t Unidentified68() override;
    int32_t Zoom() override;
    void SetZoom(int32_t value) override;
    void StepZoom(int32_t delta) override;
    void SwitchDayAndNight() override;
    void SetBuildMode(bool on) override;
    bool IsBuildMode() override;
    void SetCeilingMode(bool on) override;
    bool IsCeilingMode() override;
    bool IsUnidentified129Clear() override;
    void SelectTool(uint32_t toolClass, cIGZUnknown *argument) override;
    uint32_t PickLotPoint(int32_t x, int32_t y, int32_t *outPoint) override;
    void StartTools(cIGZUnknown *view) override;
    void RegisterCameraTools() override;
    void UnregisterCameraTools() override;
    cIGZUnknown *GetSceneGraphWindowUnchecked() override;
    uint32_t RunPaused(void *window, bool modal, uint32_t fallback) override;
    uint32_t ShowDialog(const cIGZString *body, const cIGZString *title, uint32_t flags, uint32_t dialogId,
                        cIGZBuffer *picture) override;
    cITSUIPauseIndicator *GetPauseIndicator() override;
    cITSWinAnimationRecorder *GetAnimationRecorder() override;
    cIGZUnknown *UnidentifiedD8() override;
    void SetUnidentifiedD8(cIGZUnknown *object) override;
    bool ControlsPets() override;
    cIGZUnknown *GetNeighborhoodPanel() override;
    void SetNeighborhoodPanel(cIGZUnknown *panel) override;
    bool ShowsXRayCursor() override;
    bool IsRunningDialog() override;
    bool IsLotTerrainEditEnabled() override;
    void OnWindowSized(bool maximized) override;

    // ---- cIGZMessageTarget (+0x20) / cIGZMessageTarget2 (+0x24) ----
    bool DoMessage(cGZMessage *message) override; // 0x61b99c: the sound of a window that opens or closes
    bool DoMessage(void *message) override;       // 0x61bc58 (cTSMainToolbarMessages.size.cpp)

    // ---- cIGZSerializable (+0x28) ----
    bool Write(ifaces::cIGZOStream *stream) override; // 0x62255c
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x6202da
    uint32_t GetGZCLSID() override;                   // 0x61e129

private:
    friend struct cTSMainToolbarLayout;
    friend struct cTSMainToolbarAdapters;

    // What mMode says.
    enum CameraMode : int32_t { kLiveCamera = 0, kBuildCamera = 1, kCeilingCamera = 2 };

    // The saved state the "modified" test compares against (Write / Read / the constructor).
    void Snapshot();
    void SetCameraFollows(bool follows);
    static bool IsInRoom(ifaces::cTSObject *object);

    void SetLivePictures(bool on);  // 0x62177d
    void UpdatePauseIndicator();    // 0x6224f4: shown while the game is paused, but not in Create-a-Sim or while recording
    void OpenPieMenu(uint32_t objectId, uint32_t otherObjectId); // 0x621f50
    void StartLot();                // 0x61acca
    void ChangeCameraMode(uint32_t panelMode);
    void SwitchAccelerators(cIGZWinKeyAccelerator *accelerators);

    // The messages of DoMessage (cTSMainToolbarMessages.size.cpp).
    bool HandleMessage(cIGZMessage2Standard *message);
    void Start();
    void Stop();
    void ToggleRecording();
    void StepUndo(bool redo);
    void ShowMovieSaved();
    void ShowMessage(cIGZMessage2Standard *message);
    bool AnswerScriptCondition(cIGZMessage2Standard *message);
    void TellControlPanel(uint32_t note, uint32_t value);

    // +0x00 .. +0x1b: cRZSystemService; +0x1c .. +0x28: the faces' vtables
    int32_t mMode;                    // 0x2c a CameraMode
    bool mLotEntered;                 // 0x30 StartLot has run: a lot's changes count from then on
    bool mModified;                   // 0x31 slot 4
    bool mLotChanged;                 // 0x32
    bool mInteractionChosen;          // 0x33 the player picked something from a pie menu
    bool mSavedPaused;                // 0x34 Snapshot: +0x70
    int32_t mSavedLevel;              // 0x38 Snapshot: +0x50
    int32_t mSavedView;               // 0x3c Snapshot: +0x54
    MessageIdSet mMessageIds;         // 0x40 the message ids the service registers for (Init) and drops (Shutdown)
    cITSUIBridge *mUIBridge;          // 0x48 not counted, never read
    int32_t mPauseCount;              // 0x4c slots 18 / 19
    int32_t mLevel;                   // 0x50
    int32_t mView;                    // 0x54 the walls: 0 down, 1 cut away, 2 up (at the start), 3 with the roof
    uint32_t mPanelMode;              // 0x58 a Mode
    uint32_t mRequestedPanelMode;     // 0x5c
    // 0x60 unused: the constructor leaves it unwritten and nothing in the class touches it
    uint32_t mUnidentified60;
    int32_t mSeasonView;              // 0x64
    int32_t mUnidentified68;          // 0x68 always 2 (0x619068, slot 63)
    int32_t mZoom;                    // 0x6c 4 at the start, 1..7
    bool mPaused;                     // 0x70 at the start
    cITSUIModeObject *mPanel;         // 0x74 the panel mode's object, owned
    ifaces::cIGZWin *mControlPanel;   // 0x78 not counted
    bool mTickPending;                // 0x7c OnTick walks +0x80 when set
    std::list<cRZAutoRefCount<cIGZUnknown>> mTickObjects; // 0x80 windows whose script conditions follow the settings
    bool mPausedWhileInactive;        // 0x88
    cRZAutoRefCount<cITSWinSceneGraph> mController;           // 0x8c the lot view
    cRZAutoRefCount<cITSUserToolHandler> mToolHandler;        // 0x90
    cRZAutoRefCount<cITSUserToolUndoManager> mUndoManager;    // 0x94
    cRZAutoRefCount<cITSMainToolbarEventSink> mEventSink;     // 0x98
    bool mConstrainFloorElevation;    // 0x9c at the start
    bool mTilesLocked;                // 0x9d at the start
    bool mSnapObjectsToGrid;          // 0x9e at the start
    bool mUnidentified9F;             // 0x9f slots 33 / 34: tooltips name every object, with its id
    bool mRotateCameraSims1Mode;      // 0xa0
    uint32_t mFollowedObject;         // 0xa4 the constructor leaves it unwritten (slot 43 clears it when nothing is followed)
    bool mLevelViewOverride;          // 0xa8 while set the level stays put (slot 27) and the scene options show all
    bool mGoToObjectEnabled;          // 0xa9 at the start (slot 37 does nothing while clear)
    bool mRunsWhileInactive;          // 0xaa at the start (slot 21 does nothing while set)
    bool mRunningDialog;              // 0xab slot 81's re-entry guard
    // 0xac slots 52 / 57: the floor tool lays quarter tiles; the constructor leaves it unwritten
    bool mUnidentifiedAC;
    bool mUnidentifiedAD;             // 0xad slots 53 / 58: objects may stand on quarter tiles
    float mRoofPitch;                 // 0xb0 for single roofs; 0 when never set
    uint16_t mUnidentifiedB4;         // 0xb4 slots 30 / 31: the floor pattern's rotation
    cRZAutoRefCount<cITSUIPauseIndicator> mPauseIndicator;    // 0xb8
    cRZAutoRefCount<cTSWinAnimationRecorder> mAnimationRecorder; // 0xbc
    cRZStopwatch mStopwatch;          // 0xc0 since the recorder was last started
    cRZAutoRefCount<cIGZUnknown> mUnidentifiedD8;             // 0xd8 slots 85 / 86: the Sim chooser
    cRZAutoRefCount<cITSWinProcPIP> mLivePicture;             // 0xdc
    cRZAutoRefCount<cIGZUnknown> mNeighborhoodPanel;          // 0xe0
    cRZAutoRefCount<cITSUCPState> mControlPanelState;         // 0xe4
    // The keyboard shortcuts: the ones in use, then each panel mode's.
    cRZAutoRefCount<cIGZWinKeyAccelerator> mAccelerators;             // 0xe8
    cRZAutoRefCount<cIGZWinKeyAccelerator> mNeighborhoodAccelerators; // 0xec
    cRZAutoRefCount<cIGZWinKeyAccelerator> mTripAccelerators;         // 0xf0
    cRZAutoRefCount<cIGZWinKeyAccelerator> mCASAccelerators;          // 0xf4
    cRZAutoRefCount<cIGZWinKeyAccelerator> mLotAccelerators;          // 0xf8
    cRZAutoRefCount<cIGZWinKeyAccelerator> mCinematicAccelerators;    // 0xfc
    cRZAutoRefCount<cIGZWinKeyAccelerator> mPaintingAccelerators;     // 0x100
    cRZString mGameTitle;             // 0x104 the running product's name (Init)
    bool mLivePicturesOn;             // 0x124 at the start: the setting "livePIP"
    bool mControlPets;                // 0x125
    bool mEnteredBuildOrBuy;          // 0x126 the world is told when the player is back in live mode
    bool mShowXRayCursor;             // 0x127 at the start
    bool mLotTerrainEditEnabled;      // 0x128
    bool mUnidentified129;            // 0x129 never set; slot 74 reads it
    uint32_t mUnidentified12C;        // 0x12c unused: never written nor read
};
static_assert(sizeof(cTSMainToolbar) == cTSMainToolbar::kSize, "cTSMainToolbar size");

// The members' places, and the tests' way to them.
struct cTSMainToolbarLayout {
    using Self = cTSMainToolbar;
    static void StartLot(Self &toolbar) { toolbar.StartLot(); }
    static void SetLivePictures(Self &toolbar, bool on) { toolbar.SetLivePictures(on); }
    static void UpdatePauseIndicator(Self &toolbar) { toolbar.UpdatePauseIndicator(); }
    static void OpenPieMenu(Self &toolbar, uint32_t objectId, uint32_t otherObjectId)
    {
        toolbar.OpenPieMenu(objectId, otherObjectId);
    }
    static constexpr auto kStartLot = &Self::StartLot;
    static constexpr auto kSetLivePictures = &Self::SetLivePictures;
    static constexpr auto kUpdatePauseIndicator = &Self::UpdatePauseIndicator;
    static constexpr auto kOpenPieMenu = &Self::OpenPieMenu;
    static_assert(offsetof(Self, mMode) == 0x2c && offsetof(Self, mLotEntered) == 0x30, "state");
    static_assert(offsetof(Self, mSavedPaused) == 0x34 && offsetof(Self, mMessageIds) == 0x40, "saved state");
    static_assert(offsetof(Self, mUIBridge) == 0x48 && offsetof(Self, mPanelMode) == 0x58, "panel mode");
    static_assert(offsetof(Self, mZoom) == 0x6c && offsetof(Self, mPaused) == 0x70, "zoom");
    static_assert(offsetof(Self, mPanel) == 0x74 && offsetof(Self, mControlPanel) == 0x78, "panels");
    static_assert(offsetof(Self, mTickObjects) == 0x80 && offsetof(Self, mController) == 0x8c, "tick objects");
    static_assert(offsetof(Self, mToolHandler) == 0x90 && offsetof(Self, mUndoManager) == 0x94, "tools");
    static_assert(offsetof(Self, mEventSink) == 0x98 && offsetof(Self, mConstrainFloorElevation) == 0x9c, "settings");
    static_assert(offsetof(Self, mFollowedObject) == 0xa4 && offsetof(Self, mRoofPitch) == 0xb0, "camera");
    static_assert(offsetof(Self, mPauseIndicator) == 0xb8 && offsetof(Self, mAnimationRecorder) == 0xbc, "recorder");
    static_assert(offsetof(Self, mStopwatch) == 0xc0 && offsetof(Self, mUnidentifiedD8) == 0xd8, "stopwatch");
    static_assert(offsetof(Self, mLivePicture) == 0xdc && offsetof(Self, mAccelerators) == 0xe8, "windows");
    static_assert(offsetof(Self, mPaintingAccelerators) == 0x100 && offsetof(Self, mGameTitle) == 0x104, "accelerators");
    static_assert(offsetof(Self, mLivePicturesOn) == 0x124 && offsetof(Self, mUnidentified129) == 0x129, "flags");
};

// The constructor's hook: placement new of ours.
struct cTSMainToolbarAdapters {
    static cTSMainToolbar *__fastcall Construct(void *memory, void *edx); // 0x619068
};
