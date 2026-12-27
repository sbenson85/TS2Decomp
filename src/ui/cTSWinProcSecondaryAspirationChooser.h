#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "sg/cTSCameraSmoothValue.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cTSWinProcBaseUIDialog.h"
#include "ui/cTSWinProcLTARewardPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZTimerService;
class cIGZWinBitmap;
class cIGZWinBtn;
class cITSNeighbor;
class cITSObjectSelector;
class cITSWinProcThumbnail;
class cITSWinProcWantsCatalog;
namespace ifaces {
class cIGZWin;
class cITSPerson;
} // namespace ifaces

// The chooser's own face (iid 0x93f25999, 4 slots).
class cITSWinProcSecondaryAspirationChooser : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x93f25999;
    virtual bool Show() = 0; // slot 3: runs the dialog modally; whether it was accepted
};

// cTSWinProcSecondaryAspirationChooser (0x90 bytes; RVAs 1.18.0.187): the modal dialog where the player chooses a Sim's
// secondary aspiration, the first lifetime benefit of cTSWinProcLTARewards' last track. A sister of
// cTSWinProcSetAspirationDialog: a panel with the chosen aspiration's description and wants slides out from under the
// aspiration buttons. In place of the attractions it has the three benefits that the aspiration would open.
//   +0x00 cTSWinProcBaseUIDialog (the game's vtable 0xe02b18, 31 slots)
//   +0x14 cITSWinProcSecondaryAspirationChooser (0xe02b98, 4 slots)
//   +0x18 cIGZWinMessageFilter (0xe02bac, 4 slots): on the benefits' buttons, for the popup
class cTSWinProcSecondaryAspirationChooser : public cTSWinProcBaseUIDialog,
                                             public cITSWinProcSecondaryAspirationChooser,
                                             public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x90;
    static constexpr uint32_t kOriginalVTable = 0xe02b18;
    static constexpr uint32_t kOriginalFaceVTable = 0xe02b98;
    static constexpr uint32_t kOriginalFilterVTable = 0xe02bac;

    static constexpr uint32_t kScriptInstance = 0xbb40007;

    static constexpr uint32_t kAcceptId = 0xa000;
    static constexpr uint32_t kCancelId = 0xa001;
    // The aspiration buttons: this and the eight after it, one per bit of person data 0x2e.
    static constexpr uint32_t kFirstAspirationButton = 0xcdc0001;
    static constexpr uint32_t kAspirationButtonCount = 9;

    static constexpr int kBenefitCount = 3;

    // What the tick does with the panel.
    enum PanelMove : uint32_t { kPanelNewAspiration = 0, kPanelIn = 1, kPanelOut = 2 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnFilterVTable();

    explicit cTSWinProcSecondaryAspirationChooser(cITSNeighbor *neighbor); // 0x7d659e
    ~cTSWinProcSecondaryAspirationChooser() noexcept override;             // 0x7d665a (deleting: 0x7d67d5)

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7d6eba
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d74be: fills the window
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7d7d0b
    bool OnTick(ifaces::cIGZWin *window) override;                                // slot 24, 0x7d7d2f: slides the panel

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x7d6de1
    bool OnCommandId(uint32_t id) override;                           // slot 26, 0x7d6de7: a button was clicked
    bool OnCommandA() override;                                       // slot 27, 0x7d6e88: gives the Sim what was chosen

    // cITSWinProcSecondaryAspirationChooser (+0x14): slot 3, folded 0x7d744f
    bool Show() override { return RunModal(kCenter) != 0; }

    // cIGZWinMessageFilter (+0x18): slot 3, 0x7d691f: the popup comes and goes with the pointer.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override;

    bool UpdateAcceptButton();                 // 0x7d7462: enabled, and true, once an aspiration is chosen
    void ShowAspiration();                     // 0x7d6f07: the chosen one's title, description and wants
    void ShowBenefits();                       // 0x7d67f7: the chosen one's, in the three icons
    uint16_t GetAspirationIndex(uint16_t bits); // 0x7d6c02: the last of the nine; 0 also for none
    // 0x7d6c3a: a benefit's picture in an icon, made to fit it; false without the benefits' object.
    bool ShowBenefit(cIGZWinBitmap *icon, uint16_t benefit, cITSObjectSelector *object);

    static constexpr uint32_t kCenter = 0x100; // RunModal's placement
    static constexpr int16_t kNotChosen = -1;

    cRZAutoRefCount<ifaces::cIGZWin> mDialog;                  // +0x1c: the same window as mWindow
    cRZAutoRefCount<cIGZWinBtn> mAcceptButton;                 // +0x20
    cRZAutoRefCount<cIGZWinBtn> mCancelButton;                 // +0x24
    cRZAutoRefCount<cIGZWinBtn> mBenefitButtons[kBenefitCount]; // +0x28
    cRZAutoRefCount<ifaces::cIGZWin> mPanel;                   // +0x34: the panel that slides
    cRZAutoRefCount<cITSNeighbor> mNeighbor;                   // +0x38: the Sim
    cRZAutoRefCount<ifaces::cITSPerson> mPerson;               // +0x3c: the Sim on the running lot
    cRZAutoRefCount<cIGZWinBitmap> mBenefitIcons[kBenefitCount]; // +0x40
    cRZAutoRefCount<cTSWinProcLTARewardPopup> mPopup;          // +0x4c
    // DEVIATION(init): 0x7d659e leaves the aspirations, the margin, the panel's move, the last tick and the two times of
    // the timeout as the block had them. Nothing in the game ever sets the last two.
    int16_t mAspiration = 0;                                   // +0x50: aspiration::Bits, the primary one
    int16_t mSecondaryAspiration = kNotChosen;                 // +0x52: aspiration::Bits, the one chosen
    int32_t mPanelMargin = 0;                                  // +0x54: from the bottom of the wants to the panel's
    uint32_t mPanelMove = kPanelIn;                            // +0x58: PanelMove
    cTSCameraSmoothFloat mPanelLeft;                           // +0x5c
    cRZAutoRefCount<cIGZTimerService> mTimer;                  // +0x78
    uint32_t mLastTick = 0;                                    // +0x7c: the timer's time
    cRZAutoRefCount<cITSWinProcThumbnail> mPortrait;           // +0x80
    cRZAutoRefCount<cITSWinProcWantsCatalog> mWants;           // +0x84
    uint32_t mAutoCancelAfter = 30000;                         // +0x88: ms, with the autoTimeoutDialogs switch
    uint32_t mShownAt = 0;                                     // +0x8c: the timer's time

private:
    void FindControls();
    void LoadAspirations();
    void ShowName();
    void CreatePortrait();
    void CreateWants();
    void EnableAspirationButtons();
    void SelectAspirationButtons();
    void EnableButton(uint32_t id, bool enabled);
    int32_t GetBenefitsBefore(cITSObjectSelector *object); // the first benefit of the chosen aspiration, less one
    void MovePanel(uint32_t now);
    void PlacePanel();
    bool TimedOut(uint32_t now);
};
static_assert(sizeof(cTSWinProcSecondaryAspirationChooser) == cTSWinProcSecondaryAspirationChooser::kSize, "size");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mDialog) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mAcceptButton) == 0x20, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mCancelButton) == 0x24, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mBenefitButtons) == 0x28, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mPanel) == 0x34, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mNeighbor) == 0x38, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mPerson) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mBenefitIcons) == 0x40, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mPopup) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mAspiration) == 0x50, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mSecondaryAspiration) == 0x52, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mPanelMargin) == 0x54, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mPanelMove) == 0x58, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mPanelLeft) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mTimer) == 0x78, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mLastTick) == 0x7c, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mPortrait) == 0x80, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mWants) == 0x84, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mAutoCancelAfter) == 0x88, "layout");
static_assert(offsetof(cTSWinProcSecondaryAspirationChooser, mShownAt) == 0x8c, "layout");

extern "C" const uint8_t cTSWinProcSecondaryAspirationChooser_Constructor; // 0x7d659e
extern "C" const uint8_t cTSWinProcSecondaryAspirationChooser_Destructor;  // 0x7d665a

extern "C" const OwnedVTable ts2_cTSWinProcSecondaryAspirationChooser_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSecondaryAspirationChooser_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSecondaryAspirationChooser_filter_vftable;
inline const void *cTSWinProcSecondaryAspirationChooser::OwnVTable()
{
    return &ts2_cTSWinProcSecondaryAspirationChooser_vftable;
}
inline const void *cTSWinProcSecondaryAspirationChooser::OwnFaceVTable()
{
    return &ts2_cTSWinProcSecondaryAspirationChooser_face_vftable;
}
inline const void *cTSWinProcSecondaryAspirationChooser::OwnFilterVTable()
{
    return &ts2_cTSWinProcSecondaryAspirationChooser_filter_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcLTARewards.cpp): each runs the member qualified.
struct cTSWinProcSecondaryAspirationChooserAdapters {
    using Self = cTSWinProcSecondaryAspirationChooser;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnTick(Self *self, void *, ifaces::cIGZWin *window);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static bool __fastcall OnCommandId(Self *self, void *, uint32_t id);
    static bool __fastcall OnCommandA(Self *self);
    static bool __fastcall FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);
    static bool __fastcall UpdateAcceptButton(Self *self);
    static void __fastcall ShowAspiration(Self *self);
    static void __fastcall ShowBenefits(Self *self);
    static uint32_t __fastcall GetAspirationIndex(Self *self, void *, uint16_t bits);
    static bool __fastcall ShowBenefit(Self *self, void *, cIGZWinBitmap *icon, uint16_t benefit,
                                       cITSObjectSelector *object);
};
