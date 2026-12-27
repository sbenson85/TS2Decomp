#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcCASSimChooser.h"
#include "ui/cITSWinProcUCP.h"
#include "ui/cTSUIPanelOptionsNeighborhoodName.h"
#include "ui/cTSWinProcDatingScoreMeter.h"
#include "ui/cTSWinProcManageBusiness.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"
#include "ui/cTSWinProcUCPSubPanel.h"
#include "ui/cTSWinProcWallChooser.h"

#include <cstddef>
#include <cstdint>

class cIGZMessage2Standard;
class cIGZString;
class cITSObject;
class cITSWinProcLivePanel;

// cTSWinProcUCP (0x74 bytes; class id 0x37d5d3d7; RVAs 1.18.0.187): the control panel at the bottom of a lot. It has the
// buttons of the modes (live, buy, build, options and the storytelling album), of the camera, the walls and the levels, and
// the family's funds, and it makes the panel of each mode and what else belongs with them: the Sim chooser, the meters of a
// date and an outing, the business window and the value of a lot without Sims. The main toolbar (cTSMainToolbar) holds the
// state itself: a button changes the toolbar, and the panel reads it anew when the toolbar tells it to.
//   +0x00 cRZWinProc4 (the game's vtable 0xde7a48, 26 slots)
//   +0x08 cITSWinProcUCP (0xde7ab4, 7 slots)
//   +0x0c cIGZMessageTarget2 (0xde7ad4, 4 slots; QueryInterface does not answer it)
//
// Standalone shape: every instance comes from the COM factory 0x672620, which is hooked.
class cTSWinProcUCP : public cRZWinProc4, public cITSWinProcUCP, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x74;
    static constexpr uint32_t kClassId = 0x37d5d3d7;
    static constexpr uint32_t kOriginalVTable = 0xde7a48;
    static constexpr uint32_t kOriginalFaceVTable = 0xde7ab4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde7ad4;

    enum Control : uint32_t {
        kRotateRightButton = 0x1000,
        kRotateLeftButton = 0x1001,
        kZoomInButton = 0x1002,
        kZoomOutButton = 0x1003,
        kWallViewButton = 0x1100, // one for each of the toolbar's views, of which the current one's is shown
        kLevelDownButton = 0x2000,
        kLevelUpButton = 0x2001,
        kFundsButton = 0x3000,
        kWallChooserHost = 0x4000,
        kRecorderButton = 0x5000,
        kTakePictureButton = 0x6000,
        kCeilingsButton = 0x7000,
        kLiveButton = 0x37d97b25,
        kBuyButton = 0x67d97b2a,
        kBuildButton = 0x77d97b28,
        kOptionsButton = 0x67d97b2f,
        kAlbumButton = 0x27d97b2d,
        kSimChooserHost = 0x4bdeffab,
        kSimChooserAnchor = 0x4bdeffac,
    };
    static constexpr uint32_t kWallViews = 4;

    enum PanelIndex : uint32_t {
        kLivePanel = 0,    // of a selected human
        kLivePetPanel = 1, // of a selected pet
        kBuyPanel = 2,
        kBuildPanel = 3,
        kSellPanel = 4, // over the buy or the build panel, while an object is held
        kOptionsPanel = 5,
        kPanelCount = 6,
    };
    enum SelectedKind : uint32_t { kNobody = 0, kHuman = 1, kPet = 2 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();
    static cITSWinProcUCP *__cdecl Create(); // 0x672620: a new panel's own face, not counted

    cTSWinProcUCP();                    // 0x671b7e
    ~cTSWinProcUCP() noexcept override; // 0x671d85 (deleting: 0x671f61)
    cTSWinProcUCP(const cTSWinProcUCP &) = delete;
    cTSWinProcUCP &operator=(const cTSWinProcUCP &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x672a43
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x67251c
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6731a0: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x673fde: detached
    bool OnGenMessage3(ifaces::cIGZWin *window, int32_t param1) override;            // slot 8, 0x6748d5: another size
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x673e7e

    virtual void UpdateCeilingsButton(); // slot 25, 0x672e7e: from the setting

    // cITSWinProcUCP (+0x08)
    cIGZWinProc *AsWinProc() override { return this; }                // slot 3 (folded 0x5bde30)
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }   // slot 4 (folded 0x16e970)
    bool RefreshPanels() override;                                    // slot 5, 0x672984
    cIGZUnknown *GetPanelWindow(uint32_t panelId) override;           // slot 6, 0x67267b

    // cIGZMessageTarget2 (+0x0c)
    bool DoMessage(void *message) override; // slot 3, 0x67207e

    // ---- buttons ----
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // 0x67388a (ret 8)
    bool OnButtonHeld(ifaces::cIGZWin *window, WindowMessage *message);  // 0x673cc6 (ret 8): while a camera button is down
    void OnLiveButton(); // 0x6728c9: to live mode, or in it opens and closes the live panel

    // ---- what the panel shows, read anew ----
    bool UpdatePanels();         // 0x674483: the mode's button and its panel; true
    void UpdateSelectedPerson(); // 0x674843: which live panel there is, if any
    void UpdateSimChooser();     // 0x6747c0
    bool UpdateFunds();          // 0x674387: true
    bool UpdateLevelButtons();   // 0x674403: true
    bool UpdateViewButtons();    // 0x67499c: true
    void ShowWantsPausedNote();  // 0x672f25: a window over the lot while wants and fears are paused; it stays

    // 0x674a4f (ret 8): in buy or build mode the held object's price takes the place of the mode's panel. Null: no object.
    void ShowSellPanel(cITSObject *object, const cIGZString *refusal);
    // 0x672b91 (ret 8): hides the panel for the reasons in `reasons`, or drops these. It shows when none is left.
    void SetHiddenFor(uint32_t reasons, bool shown);

    // ---- its panels ----
    // 0x67300a (ret 0x18): makes a panel: a window procedure of class `classId` for the window that `script` lays out in
    // `parent`, which gets the id `windowId`. Its interface `iid` goes to *panel.
    bool LoadPanel(ifaces::cIGZWin *parent, uint32_t windowId, uint32_t script, uint32_t classId, uint32_t iid, void **panel);
    uint32_t PanelWindowId(uint32_t panel); // 0x6726bf (ret 4); this and the next two: 0 past the last
    uint32_t PanelScript(uint32_t panel);   // 0x672710 (ret 4)
    uint32_t PanelClass(uint32_t panel);    // 0x672761 (ret 4)
    cITSWinProcUCPSubPanel *LivePanel();    // 0x672663: the selected person's; null when nobody is selected

    bool CanLive() { return mCanLive; }                        // 0x6729e0 (folded)
    bool HasSelection() { return mSelectedKind != kNobody; }   // 0x6729e4

    // 0x671fbe (static): the buy and the build tools a dormitory has none of (a setting, without the Bon Voyage pack).
    static bool __cdecl AreDormToolsDisabled();

    cRZAutoRefCount<cITSWinProcUCPSubPanel> mPanels[kPanelCount];          // +0x10, by PanelIndex
    cRZAutoRefCount<cITSWinProcSimChooser> mSimChooser;                    // +0x28
    cRZAutoRefCount<cITSWinProcWallChooser> mWallChooser;                  // +0x2c
    cRZAutoRefCount<cITSWinProcDatingScoreMeter> mDateMeter;               // +0x30
    cRZAutoRefCount<cITSWinProcDatingScoreMeter> mOutingMeter;             // +0x34
    cRZAutoRefCount<cITSWinProcSimlessLotValueUI> mLotValue;               // +0x38
    cRZAutoRefCount<cITSWinProcManageBusiness> mBusiness;                  // +0x3c
    cRZAutoRefCount<cITSUIPanelOptionsNeighborhoodName> mNeighborhoodName; // +0x40
    nRZSTD::cNotificationHelp1 mWindowMessages;                            // +0x44: sent to the window (DoWinProcMessage)
    MessageIdSet mMessageIds;                                              // +0x50: sent to this
    cRZAutoRefCount<cIGZWinBtn> mFundsButton;                              // +0x58
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                              // +0x5c
    cRZAutoRefCount<ifaces::cIGZWin> mWantsPausedNote;                     // +0x60
    // Slot 37 of the object table says whether no person on the lot can be played; live mode waits until it says no.
    bool mCanLive = false;            // +0x64
    uint32_t mSelectedKind = kNobody; // +0x68
    bool mIsTutorial = false;         // +0x6c: the neighbourhood is the tutorial's
    uint16_t mHiddenFor = 0;          // +0x6e: SetHiddenFor's reasons
    bool mShowsCeilings = false;      // +0x70

private:
    void SnapToPanel(ifaces::cIGZWin *window);
    void SetSimChooserOnLivePanel(cITSWinProcUCPSubPanel *panel);
    void SetPanelShown(PanelIndex panel, bool shown);
    void EnableButton(uint32_t button, bool enabled);
    void EnableModeButtons(uint32_t flags);
    uint32_t EnabledModeButtons();
    void ToggleCeilings();
    void AttachRouter();
    void MakeSimChooser();
    void MakeWallChooser();
    void MakeMeters();
    void MakeBusiness();
    void DestroyWindow(ifaces::cIGZWin *window);
    void OnRecorderStatus(uint32_t status);
    void PickMode(uint32_t choice);
};
static_assert(sizeof(cTSWinProcUCP) == cTSWinProcUCP::kSize, "size");
static_assert(offsetof(cTSWinProcUCP, mPanels) == 0x10, "layout");
static_assert(offsetof(cTSWinProcUCP, mSimChooser) == 0x28, "layout");
static_assert(offsetof(cTSWinProcUCP, mLotValue) == 0x38, "layout");
static_assert(offsetof(cTSWinProcUCP, mWindowMessages) == 0x44, "layout");
static_assert(offsetof(cTSWinProcUCP, mMessageIds) == 0x50, "layout");
static_assert(offsetof(cTSWinProcUCP, mWindow) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcUCP, mCanLive) == 0x64, "layout");
static_assert(offsetof(cTSWinProcUCP, mSelectedKind) == 0x68, "layout");
static_assert(offsetof(cTSWinProcUCP, mIsTutorial) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcUCP, mHiddenFor) == 0x6e, "layout");
static_assert(offsetof(cTSWinProcUCP, mShowsCeilings) == 0x70, "layout");

extern "C" const uint8_t cTSWinProcUCP_Constructor; // 0x671b7e
extern "C" const uint8_t cTSWinProcUCP_Destructor;  // 0x671d85
extern "C" const OwnedVTable ts2_cTSWinProcUCP_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcUCP_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcUCP_msgtarget_vftable;
inline const void *cTSWinProcUCP::OwnVTable() { return &ts2_cTSWinProcUCP_vftable; }
inline const void *cTSWinProcUCP::OwnFaceVTable() { return &ts2_cTSWinProcUCP_face_vftable; }
inline const void *cTSWinProcUCP::OwnMsgTargetVTable() { return &ts2_cTSWinProcUCP_msgtarget_vftable; }
