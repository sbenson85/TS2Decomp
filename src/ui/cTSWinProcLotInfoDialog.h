#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ui/cITSUIDialogManager.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cTSWinProcBaseDialog.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <unordered_map>

class cIGZScriptableControlSet;
class cIGZWin;
class cIGZWinTextEdit;
class cITSFamily;
class cITSLotInfo;
class cITSWinProcFamilyDetails;
class cITSWinProcPackageChoiceDialog;
class cTSWinZoomConePyramid;
namespace ifaces {
class cIGZWin;
}

// The neighbourhood view's dialog about a lot. RVAs are 1.18.0.187.

// cITSWinProcLotInfoDialog (iid 0xaca3a85e, 8 slots): the dialog's face (+0xc).
class cITSWinProcLotInfoDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xaca3a85e;

    enum Mode : uint32_t {
        kBrowse = 0,        // about a lot, with a button that enters it
        kPickToMoveIn = 1,  // modal: picks a family; those of apartments the dialog's family cannot move into are marked
        kPickHousehold = 2, // modal: picks any family. UNKNOWN: who asks Show (0x7b7b27) for it
        kKeepMode = 3,      // the one it was shown in before; not modal
    };

    virtual bool Create(cIGZScriptableControlSet **controls) = 0; // slot 3, 0x7b6662: loads the window, hidden
    // slot 4, 0x7b7b27: shows the lot. `familyId` is the family the player has in hand, or 0. Modal: the lot of the family
    // picked (cITSFamily::GetBusinessLot), 0 without one; otherwise whether the lot is shown.
    virtual uint32_t Show(uint32_t lotNumber, uint32_t familyId, uint32_t mode) = 0;
    virtual bool Close() = 0;                 // slot 5, 0x7b6484: false without a window
    virtual bool Refresh() = 0;               // slot 6, 0x7b6f59: shows the same lot again; true
    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 7
};

// The cone's setters, which only this dialog calls (methods of cTSWinZoomConePyramid in the game; their RVAs are at the
// adapters below).
namespace zoom_cone {
void SetApex(cTSWinZoomConePyramid *cone, float x, float y);
void SetRect(cTSWinZoomConePyramid *cone, float left, float top, float right, float bottom);
void SetCornerRadius(cTSWinZoomConePyramid *cone, float radius);
} // namespace zoom_cone

// cTSWinProcLotInfoDialog (0x128 bytes): the dialog.
//   +0x00 cTSWinProcBaseDialog (game vtable 0xdff968, 29 slots)
//   +0x0c cITSWinProcLotInfoDialog (0xdff9e0, 8 slots)
//   +0x10 cIGZMessageTarget2 (0xdffa04, 4 slots)
//   +0x14 cIGZWinMessageFilter (0xdffa18, 4 slots)
//
// One script holds a page for each kind of lot, and one page is shown: a family's (short, with its story, or with the
// players' options), an empty lot's, a community lot's, a vacation home's, a hotel's, an empty apartment building's, or an
// apartment building's with up to four families. The window stands beside the lot, and a cone from the lot to the window's
// outline (cTSWinZoomConePyramid) shows which lot it is about.
class cTSWinProcLotInfoDialog : public cTSWinProcBaseDialog,
                                public cITSWinProcLotInfoDialog,
                                public cIGZMessageTarget2,
                                public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x128;
    static constexpr uint32_t kOriginalVTable = 0xdff968;
    static constexpr uint32_t kOriginalFaceVTable = 0xdff9e0;
    static constexpr uint32_t kOriginalTargetVTable = 0xdffa04;
    static constexpr uint32_t kOriginalFilterVTable = 0xdffa18;

    static constexpr uint32_t kScriptInstance = 0x49001000;
    // The camera man was switched on or off (the control panel hears it too, 0x67207e); with data1 0 the dialog forgets
    // what it kept (0x7b54c1).
    static constexpr uint32_t kMsgNeighborhoodChanged = 0x6cc07514;
    static constexpr uint32_t kMsgDialogShown = 0x2ccf4bf9;         // sent as the dialog opens, data1 0
    static constexpr uint32_t kMsgPickCancelled = 0xe3;             // posted when a modal pick is closed, data1 1
    static constexpr uint32_t kMsgLoadLot = 0x2bea2063;

    // The families the dialog can show: the lot's own, or one for each apartment.
    static constexpr int kLotFamily = 0, kFirstApartment = 1, kApartments = 4, kFamilies = 5;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnTargetVTable();
    static const void *OwnFilterVTable();

    // The dialog manager's slot 13 (0x6c9cbc): its dialog, made and loaded when first asked for. Only the game's
    // table of the manager has it; ours has cTSUIDialogManager::GetLotInfoDialog, which does the same.
    struct DialogManagerPart {
        uint8_t mOthers[0x3c];                                // from the manager's face at +8
        cRZAutoRefCount<cITSWinProcLotInfoDialog> mLotInfo;   // +0x3c
        cRZAutoRefCount<cIGZScriptableControlSet> mControls;  // +0x40: what its script built
    };
    static cITSWinProcLotInfoDialog *__fastcall GetFrom(DialogManagerPart *manager);

    cTSWinProcLotInfoDialog();                    // 0x7b288a
    ~cTSWinProcLotInfoDialog() noexcept override; // 0x7b2a6f (deleting destructor 0x7b2ba8)
    cTSWinProcLotInfoDialog(const cTSWinProcLotInfoDialog &) = delete;
    cTSWinProcLotInfoDialog &operator=(const cTSWinProcLotInfoDialog &) = delete;

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7b6ed7
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 and cTSWinProcBaseDialog, whose OnCommand (slot 13, 0x7b2630) and slots 27 and 28 it keeps
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7b56b7: the descriptions' focus
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7b87e1
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x7b8c66
    uint32_t GetScriptInstance() override;                                           // slot 25, 0x7b647e
    bool OnCommandId(uint32_t id) override;                                          // slot 26, 0x7b6728

    // cITSWinProcLotInfoDialog (+0xc)
    bool Create(cIGZScriptableControlSet **controls) override;
    uint32_t Show(uint32_t lotNumber, uint32_t familyId, uint32_t mode) override;
    bool Close() override;
    bool Refresh() override;
    ifaces::cIGZWin *GetWindow() override; // 0x7b647a

    bool DoMessage(void *message) override;                                       // cIGZMessageTarget2 (+0x10) slot 3, 0x7b54c1
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // cIGZWinMessageFilter (+0x14) slot 3, 0x7b557a

    // The pages. Each hides the others, takes the window to its own size and, when `outline` is given, sets *outline to the
    // window the cone goes to.
    void ShowCommunityPage(cIGZWin **outline);         // 0x7b2bec: with the owner and the business, when there are any
    void ShowApartmentsPage(cIGZWin **outline);        // 0x7b3297
    void ShowFamilyOptionsPage(cIGZWin **outline);     // 0x7b3bb8
    void ShowFamilyStoryPage(cIGZWin **outline);       // 0x7b4096
    void ShowFamilyPage(cIGZWin **outline);            // 0x7b457b
    void ShowEmptyPage(cIGZWin **outline);             // 0x7b498e: a lot or an apartment building without a family
    void ShowHotelPage(cIGZWin **outline);             // 0x7b4f87
    void ShowVacationHomePage(cIGZWin **outline);      // 0x7b5194
    void HidePages();                                          // 0x7b6572

    // 0x7b585f: has the lot loaded, with this family (-1 for the lot's own). Says so instead when the lot cannot be entered,
    // and asks first when the family is at a lot of another neighbourhood. False without a lot.
    bool EnterLot(uint32_t familyId);
    int32_t CountRelatedNeighbors();     // 0x7b66b5: the Sims related to the selected family
    void ShowRelations(bool show);       // 0x7b8367: the arches from the selected family's lot to its relations'
    void OnApartmentClick(int family);   // 0x7b6e0f: selects the family; a double click takes it
    void SelectApartment(int family);    // 0x7b842f
    void AskAndPackageLot();             // 0x7b82d2
    void PackageLot();                   // 0x7b6bc7

    // 0x7b7637 (__cdecl): takes an apartment whose lot is gone off its building; whether it had to.
    static bool __cdecl RemoveLostApartment(cITSLotInfo *building, uint32_t lotNumber);

    cITSFamily *SelectedFamily() const { return mFamilies[mSelected].Get(); }

    cRZAutoRefCount<cITSLotInfo> mLot;                                // +0x18: an apartment's when one is selected
    cRZAutoRefCount<cITSFamily> mFamilies[kFamilies];                 // +0x1c
    cRZAutoRefCount<cITSWinProcFamilyDetails> mDetails[kFamilies];    // +0x30
    cRZAutoRefCount<cITSWinProcPackageChoiceDialog> mPackageDialog;   // +0x44
    cRZStopwatch mSinceClick;                                         // +0x48: since a click on an apartment
    uint32_t mMode = kBrowse;                                         // +0x60
    uint32_t mFamilyId = 0;                                           // +0x64: Show's
    uint32_t mLotNumber = 0;                                          // +0x68: Show's
    int32_t mSelected = 0;                                            // +0x6c: in mFamilies
    bool mShowsRelations = false;                                     // +0x70
    // DEVIATION(init): the game's constructor leaves this as the block had it.
    bool mShowsPrompt = false;                                        // +0x71: the description is the prompt for one
    bool mFromBuilding = false;                                       // +0x72: a family's options, opened on its building's page
    // What the script's edits held: the prompts for a story and for a description.
    cRZString mStoryPrompt;                                           // +0x74
    cRZString mDormitoryStoryPrompt;                                  // +0x94
    cRZString mDescriptionPrompt;                                     // +0xb4
    cRZString mEmptyLotPrompt;                                        // +0xd4
    int32_t mPanelMode = kNoPanelMode;                                // +0xf4: the control panel's, to go back to
    std::unordered_map<uint32_t, cRZString> mFormats;                 // +0xf8: captions as the script has them, by control
    cRZAutoRefCount<cIGZWin> mCone;                                   // +0x118
    float mLotCenter[3];                                              // +0x11c: in the world, for the cone

    static constexpr int32_t kNoPanelMode = -1;

private:
    // The parts of the pages. `page` is the page's window, `outline` as for the pages.
    cIGZWin *OpenPage(uint32_t pageId);                                           // null without a window or a lot
    void FitWindowTo(cIGZWin *page, uint32_t outlineId, cIGZWin **outline);
    void ShowFamilyFacts(cIGZWin *page, uint32_t pageId);                         // its name, family, money, relations
    void ShowFamilyPicture(cIGZWin *page, uint32_t control);
    void ShowDescription(cIGZWinTextEdit *edit, const cIGZString *description, const cRZString &prompt);
    void ShowStory(cIGZWinTextEdit *edit);
    void ShowLotDescription(cIGZWin *page, uint32_t control, const cRZString &prompt);
    void ShowOwner(cIGZWin *page);
    void ShowPackageButtonWithoutFamily(cIGZWin *page, uint32_t control);
    void ReadFormats(cIGZWin *page, std::initializer_list<uint32_t> controls);
    void ShowTenant(cIGZWin *page, int row, uint32_t apartment);
    void ShowNoTenant(cIGZWin *page, int row);
    bool IsClosedToFamily(uint32_t apartment);
    int32_t LotValue();
    // The parts of Show.
    bool OpenLot(uint32_t lotNumber); // false without the lot
    void HideControlPanel();
    void ShowApartmentBuilding(cITSLotInfo *building, cIGZWin **outline);
    void ShowFamily(cIGZWin **outline);
    void ShowLotWithoutFamily(cITSLotInfo *lot, cIGZWin **outline);
    std::array<float, 3> LotOnScreen();
    void PlaceBeside(int32_t x);
    void ShowCone(cIGZWin *outline);
    void DestroyCone();
    // The buttons.
    bool IsPicking() const { return mMode == kPickToMoveIn || mMode == kPickHousehold; }
    void TakeSelected();
    void OnRename();
    bool RefuseToEnter();
    void ReadPrompt(uint32_t control, cRZString *prompt);
    void AttachDetails(ifaces::cIGZWin *window, uint32_t control, int family);
};

static_assert(sizeof(cTSWinProcLotInfoDialog) == cTSWinProcLotInfoDialog::kSize, "size");
static_assert(offsetof(cTSWinProcLotInfoDialog, mLot) == 0x18, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mFamilies) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mDetails) == 0x30, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mPackageDialog) == 0x44, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mSinceClick) == 0x48, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mMode) == 0x60, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mSelected) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mShowsPrompt) == 0x71, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mStoryPrompt) == 0x74, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mEmptyLotPrompt) == 0xd4, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mPanelMode) == 0xf4, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mFormats) == 0xf8, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mCone) == 0x118, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog, mLotCenter) == 0x11c, "layout");
static_assert(offsetof(cTSWinProcLotInfoDialog::DialogManagerPart, mControls) == 0x40, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcLotInfoDialog_Constructor; // 0x7b288a
extern "C" const uint8_t cTSWinProcLotInfoDialog_Destructor;  // 0x7b2a6f

extern "C" const OwnedVTable ts2_cTSWinProcLotInfoDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotInfoDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotInfoDialog_target_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLotInfoDialog_filter_vftable;
inline const void *cTSWinProcLotInfoDialog::OwnVTable() { return &ts2_cTSWinProcLotInfoDialog_vftable; }
inline const void *cTSWinProcLotInfoDialog::OwnFaceVTable() { return &ts2_cTSWinProcLotInfoDialog_face_vftable; }
inline const void *cTSWinProcLotInfoDialog::OwnTargetVTable() { return &ts2_cTSWinProcLotInfoDialog_target_vftable; }
inline const void *cTSWinProcLotInfoDialog::OwnFilterVTable() { return &ts2_cTSWinProcLotInfoDialog_filter_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcLotInfoDialog.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcLotInfoDialogAdapters {
    using Self = cTSWinProcLotInfoDialog;
    using Face = cITSWinProcLotInfoDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static bool __fastcall OnCommandId(Self *self, void *, uint32_t id);
    static bool __fastcall Create(Face *face, void *, cIGZScriptableControlSet **controls);
    static uint32_t __fastcall Show(Face *face, void *, uint32_t lotNumber, uint32_t familyId, uint32_t mode);
    static bool __fastcall Close(Face *face);
    static bool __fastcall Refresh(Face *face);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static bool __fastcall FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window, WindowMessage *message);
    // 0x7b77bb
    static void __fastcall SetConeApex(cTSWinZoomConePyramid *cone, void *, float x, float y);
    // 0x7b7780
    static void __fastcall SetConeRect(cTSWinZoomConePyramid *cone, void *, float left, float top, float right, float bottom);
    // 0x7b766b
    static void __fastcall SetConeCornerRadius(cTSWinZoomConePyramid *cone, void *, float radius);
};
