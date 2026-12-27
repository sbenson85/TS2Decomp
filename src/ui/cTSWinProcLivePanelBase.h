#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ts/cTSPerson.h"
#include "ui/cTSWinProcSeasonProgressionCtrl.h"
#include "ui/cTSWinProcThumbnail.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZWin;
class cITSMainToolbar;

// cITSWinProcLivePanelBase (iid 0x9154a270, one slot): what the user control panel asks of the live mode panel.
class cITSWinProcLivePanelBase : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9154a270;

    virtual void TogglePanel() = 0; // slot 3: closes the open sub-panel, or opens the one that was open last
};

// cTSWinProcLivePanelBase (0xb8 bytes; RVAs 1.18.0.187): the live mode panel at the bottom of the screen, as far as the
// panels for Sims and for pets are alike: the speed buttons, the selected Sim's picture and name, the season wheel, and a
// row of sub-panels (motives, relationships, ...) of which one is open at most.
//
// Faces: cRZWinProc4 (the game's vtable 0xdfc040), cITSWinProcUCPSubPanel (0xdfc0c4 at +8), cITSWinProcLivePanelBase
// (0xdfc108 at +0x14) and cIGZMessageTarget2 (0xdfc11c at +0x18). The class is abstract: SelectPanel and TogglePanel are
// the derived panels'. The Sims' is cTSWinProcLivePanel, the pets' cTSWinProcLivePetPanel.
class cTSWinProcLivePanelBase : public cTSWinProcUCPSubPanel,
                                public cITSWinProcLivePanelBase,
                                public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0xb8;
    static constexpr uint32_t kOriginalVTable = 0xdfc040;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfc0c4;
    static constexpr uint32_t kOriginalLiveVTable = 0xdfc108;
    static constexpr uint32_t kOriginalTargetVTable = 0xdfc11c;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    static constexpr int32_t kNoPanel = -1;

    // The children.
    enum Control : uint32_t {
        kPauseButton = 0x27d7258f,
        kNormalSpeedButton = 0x57e01cc1,
        kFastSpeedButton = 0x37e01cc3,
        kFastestSpeedButton = 0x47e01cc5,
        kClockButton = 0x37d82a93,    // the clock; 0x779776 blinks it while kClockMode of the simulator has bit 1
        kSelectedPersonPicture = 0x4bdeffa4,
        kOnActiveLotMark = 0x4bdeffaa,
        kSeasonWheel = 0x7235f4c7,
    };

    // A sub-panel of the row.
    struct PanelEntry {
        cRZAutoRefCount<ifaces::cIGZWin> mWindow;
        cRZAutoRefCount<cITSWinProcUCPSubPanel> mPanel; // the window's procedure
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnLiveVTable();
    static const void *OwnTargetVTable();

    cTSWinProcLivePanelBase();                    // 0x778514
    ~cTSWinProcLivePanelBase() noexcept override; // 0x63e7dc (deleting: 0x778665)
    cTSWinProcLivePanelBase(const cTSWinProcLivePanelBase &) = delete;
    cTSWinProcLivePanelBase &operator=(const cTSWinProcLivePanelBase &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x778d46
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x77889e
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x77920c: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x779525: detached
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24, 0x779776

    // Its own, for the derived panels.
    virtual void SelectPanel(int32_t index, bool sound) = 0;                     // slot 25: kNoPanel closes
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 26, 0x77943c: a speed button
    virtual bool UpdateSpeedButtons();                                           // slot 27, 0x779676: true
    virtual bool UpdateSelectedPerson();                                         // slot 28, 0x7795a2: true
    // The season wheel, from the weather; false when there is no wheel or it does not take the numbers.
    virtual bool UpdateSeason();         // slot 29, 0x778b77
    virtual bool UpdateSeasonQuadrant(); // slot 30, 0x778ca6
    virtual bool UpdateSeasonDays();     // slot 31, 0x778bf7

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel9(uint32_t shown) override; // slot 9, 0x778d1e: shown or hidden, and so is the open sub-panel

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x7786ed

    bool ListenForMessage(uint32_t id);       // 0x778687: DoMessage gets the game's message
    bool ListenForWindowMessage(uint32_t id); // 0x77868f: DoWinProcMessage gets the interface's message
    int32_t AddPanel(ifaces::cIGZWin *window, cITSWinProcUCPSubPanel *panel); // 0x778697: its index in the row
    PanelEntry *GetPanelEntry(int32_t index); // 0x778aac: null outside the row
    cITSWinProcUCPSubPanel *GetOpenPanel();   // 0x778983
    ifaces::cIGZWin *GetOpenPanelWindow();    // 0x778a18
    // 0x63ec59 (ret 0x10): a new bar in steps in the child `childId` of the window `windowId`.
    bool MakeStepBar(uint32_t windowId, uint32_t childId, uint32_t iid, void **out);
    bool MakeAgeBar(uint32_t windowId, uint32_t iid, void **out); // 0x63edcb: one in child 1, as the parts of the ages have
    void SetOpenPanel(int32_t index);         // 0x778daa: kNoPanel or in the row, others are ignored
    void SetLastOpenPanel(int32_t index);     // 0x778dca: the same
    void KeepOpenPanel();                     // 0x7786e4: as the last one
    void CreateSeasonWheel();                 // 0x778acf: when the window has a place for it
    void RefreshSeasonWheel();                // 0x779200
    void UpdateCaption(bool force);           // 0x778dea: under the picture; only when the Sim's state changed, or `force`

    cRZAutoRefCount<cIGZWinBtn> mBlinkingButton;                   // +0x1c
    cRZAutoRefCount<cIGZWinBtn> mPauseButton;                      // +0x20
    cRZAutoRefCount<ifaces::cIGZWin> mOnActiveLotMark;             // +0x24
    // +0x28: unused here and in the derived panels: null from 0x778514, released by 0x63e7dc
    cRZAutoRefCount<cIGZUnknown> mUnidentified28;
    cRZAutoRefCount<cTSWinProcSeasonProgressionCtrl> mSeasonWheel; // +0x2c
    std::vector<PanelEntry> mPanels;                               // +0x30
    int32_t mOpenPanel = kNoPanel;                                 // +0x3c
    int32_t mLastOpenPanel = kNoPanel;                             // +0x40
    MessageIdSet mMessageIds;                                      // +0x44
    nRZSTD::cNotificationHelp1 mWindowMessages;                    // +0x4c
    cRZStopwatch mPauseBlink;                                      // +0x58
    bool mClosedByToggle = false;                                  // +0x70
    cRZAutoRefCount<cITSPerson> mPerson;                           // +0x74: the selected Sim
    cRZString mPersonName;                                         // +0x78
    cRZAutoRefCount<cITSWinProcThumbnail> mPersonPicture;          // +0x98
    int32_t mPersonState = 0;                                      // +0x9c: the person's data 0x34 the caption was made for
    cRZStopwatch mButtonBlink;                                     // +0xa0

private:
    bool IsPanelIndex(int32_t index) { return index == kNoPanel || GetPanelEntry(index) != nullptr; }
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    cITSObjectSelector *PersonInfo(); // the selected Sim's person data, if there is a Sim with one
    bool IsPersonOnActiveLot(cITSMainToolbar *toolbar);
    void ShowPersonInPanels();
    void BlinkPauseButton();
    void BlinkButton();
};
static_assert(sizeof(cTSWinProcLivePanelBase::PanelEntry) == 8, "layout");
static_assert(sizeof(cTSWinProcLivePanelBase) == cTSWinProcLivePanelBase::kSize, "size");
static_assert(offsetof(cTSWinProcLivePanelBase, mBlinkingButton) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcLivePanelBase, mPanels) == 0x30, "layout");
static_assert(offsetof(cTSWinProcLivePanelBase, mMessageIds) == 0x44, "layout");
static_assert(offsetof(cTSWinProcLivePanelBase, mPauseBlink) == 0x58, "layout");
static_assert(offsetof(cTSWinProcLivePanelBase, mPerson) == 0x74, "layout");
static_assert(offsetof(cTSWinProcLivePanelBase, mPersonPicture) == 0x98, "layout");
static_assert(offsetof(cTSWinProcLivePanelBase, mButtonBlink) == 0xa0, "layout");

extern "C" const uint8_t cTSWinProcLivePanelBase_Constructor; // 0x778514
extern "C" const uint8_t cTSWinProcLivePanelBase_Destructor;  // 0x63e7dc

extern "C" const OwnedVTable ts2_cTSWinProcLivePanelBase_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLivePanelBase_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLivePanelBase_live_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLivePanelBase_target_vftable;
inline const void *cTSWinProcLivePanelBase::OwnVTable() { return &ts2_cTSWinProcLivePanelBase_vftable; }
inline const void *cTSWinProcLivePanelBase::OwnFaceVTable() { return &ts2_cTSWinProcLivePanelBase_face_vftable; }
inline const void *cTSWinProcLivePanelBase::OwnLiveVTable() { return &ts2_cTSWinProcLivePanelBase_live_vftable; }
inline const void *cTSWinProcLivePanelBase::OwnTargetVTable() { return &ts2_cTSWinProcLivePanelBase_target_vftable; }

// The game's slot RVAs (src/hook/tables/cTSUIBridgeLivePanelBase.cpp).
struct cTSWinProcLivePanelBaseAdapters {
    using Self = cTSWinProcLivePanelBase;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnTick(Self *self, void *, ifaces::cIGZWin *window);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall UpdateSpeedButtons(Self *self);
    static bool __fastcall UpdateSelectedPerson(Self *self);
    static bool __fastcall UpdateSeason(Self *self);
    static bool __fastcall UpdateSeasonQuadrant(Self *self);
    static bool __fastcall UpdateSeasonDays(Self *self);
    static void __fastcall UnidentifiedPanel9(cITSWinProcUCPSubPanel *face, void *, uint32_t shown);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
