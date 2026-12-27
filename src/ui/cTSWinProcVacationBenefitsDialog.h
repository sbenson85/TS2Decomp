#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSObjectSelector.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZBuffer;
class cIGZLegacyImage;
namespace ifaces {
class cIGZWin;
class cTSObject;
} // namespace ifaces

// cITSWinProcVacationBenefitsDialog (iid 0x9356d15c, 4 slots): the +0x10 face, which only hands out the object-dialog
// one.
class cITSWinProcVacationBenefitsDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x9356d15c;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// One traveler in the benefits dialog's list, kept as the row's cell data (0x74 bytes; the list owns it until the window
// is detached).
struct VacationBenefitRow {
    static constexpr int32_t kBenefitCount = 6;

    VacationBenefitRow();  // 0x70c984: the original's caller clears the memory first
    ~VacationBenefitRow(); // 0x70cb6a

    // The first two texts are unused: made (0x70c984) and destroyed (0x70cb6a), and nothing sets or shows them.
    cRZString mUnusedTexts[2];
    cRZString mName;                       // +0x40
    int16_t mNeighborId = 0;               // +0x60
    uint32_t mPersonDataId = 0;            // +0x64
    int16_t mBenefits[kBenefitCount] = {}; // +0x68: 1 for each benefit chosen
};
static_assert(sizeof(VacationBenefitRow) == 0x74, "size");
static_assert(offsetof(VacationBenefitRow, mName) == 0x40, "layout");
static_assert(offsetof(VacationBenefitRow, mNeighborId) == 0x60, "layout");
static_assert(offsetof(VacationBenefitRow, mBenefits) == 0x68, "layout");

// cTSWinProcVacationBenefitsPopup (0xd8 bytes; vtables 0xdf206c, 31 slots, and 0xdf20ec): what the dialog shows while
// the pointer is over a benefit: its picture, its title and a description the popup grows to fit.
class cTSWinProcVacationBenefitsPopup : public cTSWinProcPopup {
public:
    static constexpr uint32_t kSize = 0xd8;
    static constexpr uint32_t kOriginalVTable = 0xdf206c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf20ec;
    static constexpr uint32_t kScriptInstance = 0xabba4022;

    enum Control : uint32_t { kPicture = 0x1001, kTitle = 0x2001, kDescription = 0x2003 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcVacationBenefitsPopup();                    // 0x70c92e
    ~cTSWinProcVacationBenefitsPopup() noexcept override; // 0x70cae5 (deleting: 0x70cbb7)

    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;  // slot 7, folded 0x70eb5f
    uint32_t GetScriptInstance() override { return kScriptInstance; }              // slot 25, folded
    // slot 30, 0x70df4f: what to show; the picture is made to fit the popup's own, and cut to its shape.
    virtual void SetContent(cIGZBuffer *image, const cIGZString *title, const cIGZString *description);

    cRZAutoRefCount<cIGZBuffer> mImage; // +0x90
    cRZAutoRefCount<cIGZBuffer> mMask;  // +0x94: the picture the script puts in the popup
    cRZString mTitle;                   // +0x98
    cRZString mDescription;             // +0xb8
};
static_assert(sizeof(cTSWinProcVacationBenefitsPopup) == cTSWinProcVacationBenefitsPopup::kSize, "size");
static_assert(offsetof(cTSWinProcVacationBenefitsPopup, mImage) == 0x90, "layout");
static_assert(offsetof(cTSWinProcVacationBenefitsPopup, mTitle) == 0x98, "layout");

// cTSWinProcVacationBenefitsDialog (0xa4 bytes; RVAs 1.18.0.187): the modal dialog that hands out the benefits a Sim won
// with their vacations. The list has the travelers, six panels the benefits, and each traveler may have as many of them
// as there are points. Accepting runs the benefit object's own script for each traveler and benefit.
//   +0x00 cRZWinProc4 (vtable 0xdf1f60, 42 slots)
//   +0x08 cITSObjectDialog (0xdf200c, 13 slots)
//   +0x0c cIGZWinMessageFilter (0xdf2044, 4 slots): on every panel's button, for the popup
//   +0x10 cITSWinProcVacationBenefitsDialog (0xdf2058, 4 slots)
//
// Standalone shape: as cTSWinProcGoOnVacationDialog.
class cTSWinProcVacationBenefitsDialog : public cRZWinProc4,
                                         public cITSObjectDialog,
                                         public cIGZWinMessageFilter,
                                         public cITSWinProcVacationBenefitsDialog {
public:
    static constexpr uint32_t kSize = 0xa4;
    static constexpr uint32_t kOriginalVTable = 0xdf1f60;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf200c;
    static constexpr uint32_t kOriginalFilterVTable = 0xdf2044;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf2058;

    static constexpr uint32_t kScriptInstance = 0xacdc6000;
    static constexpr uint32_t kPanelScriptInstance = 0xacdc6001;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandListSelection = 0x1949781a;
    static constexpr int32_t kBenefitCount = VacationBenefitRow::kBenefitCount;

    // The dialog's children.
    enum Control : uint32_t {
        kApplyToAllButton = 0x2000,
        kTravelerList = 0x5000,
        kAcceptButton = 0xaaaa,
        kPointsText = 0xab07,
        kPropertyHost = 0xcccc,
        kPanelHost = 0x1359b998,
        kBenefitButton = 0x10000000, // with the benefit's number, 1 to 6
    };
    // The children of one benefit's panel.
    enum PanelControl : uint32_t {
        kPanelButton = 0xaa03, // until it gets its benefit's id
        kPanelMask = 0xaa0a,
        kPanelDisabledMark = 0xaa0b,
        kPanelIcon = 0xaa0c,
        kPanelChosenMark = 0xaa10,
    };

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFilterVTable();
    static const void *OwnFaceVTable();

    cTSWinProcVacationBenefitsDialog();                    // 0x70c862
    ~cTSWinProcVacationBenefitsDialog() noexcept override; // 0x70c9a6 (deleting: 0x70cb95)

    cTSWinProcVacationBenefitsDialog(const cTSWinProcVacationBenefitsDialog &) = delete;
    cTSWinProcVacationBenefitsDialog &operator=(const cTSWinProcVacationBenefitsDialog &) = delete;

    // 0x70d2ea (__cdecl): a new dialog's +0x10 face.
    static cITSWinProcVacationBenefitsDialog *__cdecl Create();

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x70dd55
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, folded 0x6de199
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x70e729: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x70eac9: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x70ea66

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x70ea03
    // slot 26, 0x70d733: gives the travelers their benefits and closes; false when the player, warned that one of them
    // cannot use a benefit, goes back.
    virtual bool AcceptBenefits();
    virtual bool ApplyToAll();                                       // slot 27, 0x70d643: the selected Sim's choice
    virtual bool LoadDialog();                                       // slot 28, 0x70d577
    virtual void InitList();                                         // slot 29, 0x70cc55
    virtual bool InitListBox(uint32_t id, uint32_t iid, void **out); // slot 30, 0x70d330
    // slot 31, 0x70da08: a row for each traveler, from the vacation token in the stack object's inventory.
    virtual void ListTravelers();
    virtual void UpdateSelection();                                  // slot 32, 0x70e40a: the selected row's Sim
    virtual void CreatePanels();                                     // slot 33, 0x70d03a: two rows of three
    // Benefits are counted from 1 here; the texts of benefit n are entry n + 1.
    virtual void UpdatePanel(uint32_t benefit, ifaces::cIGZWin *panel); // slot 34, 0x70ccb3
    virtual bool SetBenefit(uint32_t benefit, bool chosen);          // slot 35, 0x70ddb9
    virtual bool GetBenefitImage(uint32_t benefit, uint32_t iid, void **out); // slot 36, 0x70d542
    virtual bool GetBenefitTexts(uint32_t entry, cIGZString *title, cIGZString *description); // slot 37, 0x70d496
    virtual void UpdatePanels();                                     // slot 38, 0x70e623: and the points left
    virtual bool CanChoose(uint32_t benefit);                        // slot 39, 0x70dee3
    virtual bool IsChosen(uint32_t benefit);                         // slot 40, 0x70df23
    virtual bool AllPointsSpent();                                   // slot 41, 0x70cbe1: by every traveler

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                       // slot 5, 0x70df41
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x70e274
    uint32_t GetState() override { return mState; }                 // slot 7, folded 0x255730
    bool Show() override;                                           // slot 8, 0x70e2c8
    void Accept() override { mState = kClosed; }                    // slot 9, 0x70cbd9
    void MarkClosed() override { mState = kClosed; }                // slot 10, 0x70cbd9
    cRZString &GetName() override;                                  // slot 11, 0x70d43c: an empty string
    cTSObject *GetTarget() override;                                  // slot 12, folded 0x1d3db0

    // cIGZWinMessageFilter: slot 3, 0x70d148: the popup comes and goes with the pointer.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override;

    // cITSWinProcVacationBenefitsDialog
    cITSObjectDialog *AsObjectDialog() override { return this; } // 0x70cc49

    int32_t mNeighborId = 0;                              // +0x14: the stack object's id, passed to the scripts
    // The original's constructor leaves mPoints, mRowHeight, mTarget and mStackObject unset.
    int32_t mPoints = 0;                                  // +0x18: the benefits each traveler may have
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;             // +0x1c
    cRZAutoRefCount<cIGZWinBtn> mAcceptBtn;               // +0x20
    cRZAutoRefCount<cIGZUnknown> mFont;                   // +0x24
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer; // +0x28
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;    // +0x2c
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;     // +0x30
    bool mShowing = false;                                // +0x34
    cTSUIPropertyTable mProperties;                       // +0x38
    vacation_ui::ListColors mColors;                      // +0x5c
    uint32_t mRowHeight = 0;                              // +0x70
    uint32_t mState = kIdle;                              // +0x74
    ifaces::cTSObject *mTarget = nullptr;                 // +0x78
    ifaces::cTSObject *mStackObject = nullptr;            // +0x7c
    cRZAutoRefCount<cITSObjectSelector> mBenefitObject;   // +0x80: has the benefits' texts, pictures and scripts
    cRZAutoRefCount<cTSWinProcVacationBenefitsPopup> mPopup; // +0x84
    cRZAutoRefCount<cITSWinListBox> mList;                // +0x88
    cRZAutoRefCount<cIGZWinText> mPointsText;             // +0x8c
    cRZAutoRefCount<cIGZWinBtn> mApplyToAllBtn;           // +0x90
    int16_t *mSelectedBenefits = nullptr;                 // +0x94: the selected row's mBenefits
    // Unused: made empty in 0x70c862 and freed in 0x70c9a6; nothing in the class fills it.
    std::vector<VacationBenefitRow> mUnusedRows;          // +0x98

private:
    VacationBenefitRow *GetRow(uint32_t index) const;
    // How many benefits the selected traveler has.
    int32_t CountSelectedBenefits() const;
    // Runs one of the benefit object's scripts; the travelers' and the benefit's numbers are its first two arguments.
    bool RunBenefitScript(ifaces::cTSObject &controller, const char *name, int16_t neighborId, int16_t benefit) const;
    // Whether a traveler was given a benefit a Sim of their kind cannot use.
    bool HasUnusableBenefit(ifaces::cTSObject &controller) const;
    bool ConfirmUnusableBenefit() const;
    void EnableAccept(bool enabled, uint16_t tooltip);
};

static_assert(sizeof(cTSWinProcVacationBenefitsDialog) == cTSWinProcVacationBenefitsDialog::kSize, "size");
static_assert(offsetof(cTSWinProcVacationBenefitsDialog, mNeighborId) == 0x14, "layout");
static_assert(offsetof(cTSWinProcVacationBenefitsDialog, mWindow) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcVacationBenefitsDialog, mProperties) == 0x38, "layout");
static_assert(offsetof(cTSWinProcVacationBenefitsDialog, mColors) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcVacationBenefitsDialog, mState) == 0x74, "layout");
static_assert(offsetof(cTSWinProcVacationBenefitsDialog, mBenefitObject) == 0x80, "layout");
static_assert(offsetof(cTSWinProcVacationBenefitsDialog, mSelectedBenefits) == 0x94, "layout");
static_assert(offsetof(cTSWinProcVacationBenefitsDialog, mUnusedRows) == 0x98, "layout");

// 0x6f274e (__cdecl): the lot's first object with flag 1 in attribute 0x2a, which runs the scripts that belong to no
// object of their own; null without one.
ifaces::cTSObject *__cdecl FindControllerObject();

extern "C" const uint8_t VacationBenefitRow_Constructor;                // 0x70c984
extern "C" const uint8_t VacationBenefitRow_Destructor;                 // 0x70cb6a
extern "C" const uint8_t cTSWinProcVacationBenefitsPopup_Constructor;   // 0x70c92e
extern "C" const uint8_t cTSWinProcVacationBenefitsPopup_Destructor;    // 0x70cae5
extern "C" const uint8_t cTSWinProcVacationBenefitsDialog_Constructor;  // 0x70c862
extern "C" const uint8_t cTSWinProcVacationBenefitsDialog_Destructor;   // 0x70c9a6

extern "C" const OwnedVTable ts2_cTSWinProcVacationBenefitsPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcVacationBenefitsPopup_face_vftable;
inline const void *cTSWinProcVacationBenefitsPopup::OwnVTable()
{
    return &ts2_cTSWinProcVacationBenefitsPopup_vftable;
}
inline const void *cTSWinProcVacationBenefitsPopup::OwnFaceVTable()
{
    return &ts2_cTSWinProcVacationBenefitsPopup_face_vftable;
}

extern "C" const OwnedVTable ts2_cTSWinProcVacationBenefitsDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcVacationBenefitsDialog_object_dialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcVacationBenefitsDialog_filter_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcVacationBenefitsDialog_face_vftable;
inline const void *cTSWinProcVacationBenefitsDialog::OwnVTable()
{
    return &ts2_cTSWinProcVacationBenefitsDialog_vftable;
}
inline const void *cTSWinProcVacationBenefitsDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcVacationBenefitsDialog_object_dialog_vftable;
}
inline const void *cTSWinProcVacationBenefitsDialog::OwnFilterVTable()
{
    return &ts2_cTSWinProcVacationBenefitsDialog_filter_vftable;
}
inline const void *cTSWinProcVacationBenefitsDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcVacationBenefitsDialog_face_vftable;
}

// The game's slot RVAs (src/hook/tables/cTSWinProcVacationDialogs.cpp): the object or, for the faces' slots, the face in
// ecx.
struct cTSWinProcVacationBenefitsPopupAdapters {
    using Self = cTSWinProcVacationBenefitsPopup;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall SetContent(Self *self, void *, cIGZBuffer *image, const cIGZString *title,
                                      const cIGZString *description);
};

struct cTSWinProcVacationBenefitsDialogAdapters {
    using Self = cTSWinProcVacationBenefitsDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall AcceptBenefits(Self *self);
    static bool __fastcall ApplyToAll(Self *self);
    static bool __fastcall LoadDialog(Self *self);
    static void __fastcall InitList(Self *self);
    static bool __fastcall InitListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out);
    static void __fastcall ListTravelers(Self *self);
    static void __fastcall UpdateSelection(Self *self);
    static void __fastcall CreatePanels(Self *self);
    static void __fastcall UpdatePanel(Self *self, void *, uint32_t benefit, ifaces::cIGZWin *panel);
    static bool __fastcall SetBenefit(Self *self, void *, uint32_t benefit, bool chosen);
    static bool __fastcall GetBenefitImage(Self *self, void *, uint32_t benefit, uint32_t iid, void **out);
    static bool __fastcall GetBenefitTexts(Self *self, void *, uint32_t entry, cIGZString *title,
                                           cIGZString *description);
    static void __fastcall UpdatePanels(Self *self);
    static bool __fastcall CanChoose(Self *self, void *, uint32_t benefit);
    static bool __fastcall IsChosen(Self *self, void *, uint32_t benefit);
    static bool __fastcall AllPointsSpent(Self *self);

    static void __fastcall SetTarget(cITSObjectDialog *face, void *, cTSObject *target);
    static void __fastcall Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(cITSObjectDialog *face);
    static void __fastcall MarkClosed(cITSObjectDialog *face);
    static cRZString *__fastcall GetName(cITSObjectDialog *face);
    static bool __fastcall FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);
    static cITSObjectDialog *__fastcall AsObjectDialog(cITSWinProcVacationBenefitsDialog *face);
};
