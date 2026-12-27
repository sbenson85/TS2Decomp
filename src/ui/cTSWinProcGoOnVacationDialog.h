#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSUIPhoneBookEntryNeighbor.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

class cIGZBuffer;
class cIGZLegacyImage;
namespace ifaces {
class cIGZWin;
class cTSObject;
} // namespace ifaces

// cITSWinProcGoOnVacationDialog (iid 0x533c4d45, 4 slots): the +8 face, which only hands out the object-dialog one.
class cITSWinProcGoOnVacationDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x533c4d45;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcGoOnVacationDialog (0x154 bytes; RVAs 1.18.0.187): the modal dialog that books a vacation. The player moves
// Sims from the list of those who could come to the list of those who do, picks the day to leave and the number of days,
// and sees the price. Accepting leaves the chosen Sims' ids in the stack object's first id list and the day, the
// duration and the price (in two parts, below and above 10000) in the target object's arguments 0 to 3.
//   +0x00 cRZWinProc4 (vtable 0xdf1b10, 46 slots)
//   +0x08 cITSWinProcGoOnVacationDialog (0xdf1bcc, 4 slots)
//   +0x0c cITSObjectDialog (0xdf1be0, 13 slots)
//
// Standalone shape: the constructor, the destructor, the creator and every slot body of the class's own are hooked to
// ours. Bodies the linker folded with other classes' are overridden here and not hooked (docs/subsystems/ui-game.md).
class cTSWinProcGoOnVacationDialog : public cRZWinProc4,
                                     public cITSWinProcGoOnVacationDialog,
                                     public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x154;
    static constexpr uint32_t kOriginalVTable = 0xdf1b10;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf1bcc;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf1be0;

    static constexpr uint32_t kScriptInstance = 0xacdc6100;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandListSelection = 0x1949781a;
    static constexpr int32_t kKeyEscape = 0x1b;
    static constexpr uint32_t kMaxCompanions = 8;

    // The dialog's children.
    enum Control : uint32_t {
        kRemoveButton = 0x1000,
        kAddButton = 0x2000,
        kAvailableList = 0x5000,
        kChosenList = 0x6000,
        kDurationList = 0x7000,
        kDayList = 0x8000,
        kAcceptButton = 0xaaaa,
        kCancelButton = 0xbbbb,
        kPropertyHost = 0xcccc,
        kAvailableByName = 0xb3000,
        kAvailableByRelationship = 0xb4000,
        kAvailableBySortValue = 0xbe000,
        kChosenByName = 0xb7000,
        kChosenByRelationship = 0xb8000,
        kChosenBySortValue = 0xbf000,
        kCostText = 0xaccdf819,
    };

    // How a list of Sims is ordered.
    enum SortMode : int32_t { kKeepSort = -1, kByRelationship = 1, kByName = 2, kBySortValue = 3 };

    using EntryRef = cRZAutoRefCount<cITSUIPhoneBookEntryNeighbor>;
    using EntryList = std::vector<EntryRef>;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();

    cTSWinProcGoOnVacationDialog();                    // 0x706bfe
    ~cTSWinProcGoOnVacationDialog() noexcept override; // 0x706d37 (deleting: 0x706f70)

    cTSWinProcGoOnVacationDialog(const cTSWinProcGoOnVacationDialog &) = delete;
    cTSWinProcGoOnVacationDialog &operator=(const cTSWinProcGoOnVacationDialog &) = delete;

    // 0x707661 (__cdecl, class 0xf33c73d0): a new dialog's +8 face.
    static cITSWinProcGoOnVacationDialog *__cdecl Create();

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x707cd4
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, folded 0x6f6b44
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x708b10: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x709166: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x709042

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x708f23
    virtual bool AcceptTrip();                                                   // slot 26, 0x70798a
    virtual bool CancelTrip();                                                   // slot 27, 0x707963
    virtual bool OnBeforeModal() { return true; }                                // slot 28, folded
    virtual bool OnAfterModal();                                                 // slot 29, folded 0x6f6feb
    virtual bool LoadDialog();                                                   // slot 30, folded 0x707839
    virtual void SetAcceptEnabled(uint32_t enabled);                             // slot 31, folded 0x6dae25
    // slot 32, 0x707172: an entry for each Sim in the stack object's first id list, all of them available.
    virtual void GatherCandidates();
    virtual void SortByName(EntryList &entries);         // slot 33, 0x7088d8: in the order of the game's language
    virtual void SortByRelationship(EntryList &entries); // slot 34, 0x7088fe
    virtual void SortBySortValue(EntryList &entries);    // slot 35, 0x7088be
    // slot 36, folded 0x707810: the entry of the Sim with this person data id, or null.
    virtual cITSUIPhoneBookEntryNeighbor *FindEntry(uint32_t personDataId);
    virtual void InitLists();                                              // slot 37, 0x706fa9
    virtual bool InitListBox(uint32_t id, uint32_t iid, void **out);       // slot 38, folded 0x7076a7
    // slot 39, 0x707d4f: sorts and refills both lists; kKeepSort leaves a list's order as it was chosen.
    virtual void UpdateLists(int32_t availableSort, int32_t chosenSort, bool keepSelection);
    // slot 40, 0x707903: moves an entry from one list to the end of the other.
    virtual bool MoveEntry(EntryList &from, EntryList &to, int32_t index);
    virtual void FillList(EntryList &entries, cITSWinListBox *list, bool keepSelection); // slot 41, 0x707a9b
    virtual void UpdatePortrait();                                         // slot 42, 0x7086a0: the selected Sim's
    virtual void FillDayList();                                            // slot 43, 0x70824d
    virtual void FillDurationList();                                       // slot 44, 0x7083c0
    virtual void UpdateCost();                                             // slot 45, 0x708918

    // cITSWinProcGoOnVacationDialog
    cITSObjectDialog *AsObjectDialog() override { return this; } // folded 0x1f9910

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                       // slot 5, 0x707d3b
    // slot 6, 0x707ebb: takes the stack object of the tree frame `object` and loads the four texts of the dialog
    // primitive's parameters (a DialogParameters), with the target object expanding their tokens.
    void Bind(cITSObjectHandle *object, const void *parameters) override;
    uint32_t GetState() override { return mState; }                 // slot 7, folded 0x707832
    bool Show() override;                                           // slot 8, 0x708551
    void Accept() override;                                         // slot 9, 0x706f92: cancels the trip and closes
    void MarkClosed() override;                                     // slot 10, 0x707d30
    cRZString &GetName() override;                                  // slot 11, 0x7077b6: an empty string
    cTSObject *GetTarget() override;                                  // slot 12, folded 0x1cc670

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;              // +0x10
    cRZAutoRefCount<cIGZWinBtn> mAcceptBtn;                // +0x14
    cRZAutoRefCount<cIGZWinBtn> mCancelBtn;                // +0x18
    cRZAutoRefCount<cIGZUnknown> mFont;                    // +0x1c
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer;  // +0x20
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;     // +0x24
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;      // +0x28
    cRZAutoRefCount<cIGZBuffer> mEnemyIcon;                // +0x2c
    cRZAutoRefCount<cIGZBuffer> mFriendIcon;               // +0x30
    cRZAutoRefCount<cIGZBuffer> mLoveIcon;                 // +0x34
    cRZAutoRefCount<cIGZBuffer> mCrushIcon;                // +0x38
    cRZAutoRefCount<cIGZBuffer> mPetFriendIcon;            // +0x3c
    bool mShowing = false;                                 // +0x40
    uint32_t mScriptInstance = kScriptInstance;            // +0x44
    cTSUIPropertyTable mProperties;                        // +0x48
    vacation_ui::ListColors mColors;                       // +0x6c
    // The original's constructor leaves the next three and mTotalCost unset; all are set before they are read.
    uint32_t mRowHeight = 0;                               // +0x80
    int32_t mAvailableSort = kByName;                      // +0x84
    int32_t mChosenSort = kByName;                         // +0x88
    // Unused: the constructor (0x706bfe) leaves it unset, and nothing in the class writes or reads it.
    uint32_t mUnused8C = 0;                                // +0x8c
    EntryList mAvailable;                                  // +0x90
    EntryList mChosen;                                     // +0x9c
    cRZString mTexts[4];                                   // +0xa8: loaded by Bind; nothing in the class shows them
    uint32_t mTotalCost = 0;                               // +0x128
    uint32_t mState = kIdle;                               // +0x12c
    ifaces::cTSObject *mTarget = nullptr;                  // +0x130
    ifaces::cTSObject *mStackObject = nullptr;             // +0x134
    cRZAutoRefCount<cITSWinListBox> mAvailableList;        // +0x138
    cRZAutoRefCount<cITSWinListBox> mChosenList;           // +0x13c
    cRZAutoRefCount<cITSWinListBox> mDurationList;         // +0x140: the row keys are the days
    cRZAutoRefCount<cITSWinListBox> mDayList;              // +0x144: the row keys are the days of the week, 0 to 6
    cRZAutoRefCount<cIGZWinText> mCostText;                // +0x148
    std::map<uint32_t, EntryRef> mEntries;                 // +0x14c: by person data id

private:
    vacation_ui::ListStyle GetListStyle() const;
};

static_assert(sizeof(cTSWinProcGoOnVacationDialog) == cTSWinProcGoOnVacationDialog::kSize, "size");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mPetFriendIcon) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mShowing) == 0x40, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mProperties) == 0x48, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mColors) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mRowHeight) == 0x80, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mAvailable) == 0x90, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mTexts) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mTotalCost) == 0x128, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mTarget) == 0x130, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mAvailableList) == 0x138, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mCostText) == 0x148, "layout");
static_assert(offsetof(cTSWinProcGoOnVacationDialog, mEntries) == 0x14c, "layout");

extern "C" const uint8_t cTSWinProcGoOnVacationDialog_Constructor; // 0x706bfe
extern "C" const uint8_t cTSWinProcGoOnVacationDialog_Destructor;  // 0x706d37

extern "C" const OwnedVTable ts2_cTSWinProcGoOnVacationDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGoOnVacationDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGoOnVacationDialog_object_dialog_vftable;
inline const void *cTSWinProcGoOnVacationDialog::OwnVTable() { return &ts2_cTSWinProcGoOnVacationDialog_vftable; }
inline const void *cTSWinProcGoOnVacationDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcGoOnVacationDialog_face_vftable;
}
inline const void *cTSWinProcGoOnVacationDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcGoOnVacationDialog_object_dialog_vftable;
}

// The game's slot RVAs (src/hook/tables/cTSWinProcVacationDialogs.cpp): `this`, or for the object-dialog slots that face,
// in ecx.
struct cTSWinProcGoOnVacationDialogAdapters {
    using Self = cTSWinProcGoOnVacationDialog;
    using Entries = Self::EntryList;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall AcceptTrip(Self *self);
    static bool __fastcall CancelTrip(Self *self);
    static void __fastcall GatherCandidates(Self *self);
    static void __fastcall SortByName(Self *self, void *, Entries &entries);
    static void __fastcall SortByRelationship(Self *self, void *, Entries &entries);
    static void __fastcall SortBySortValue(Self *self, void *, Entries &entries);
    static void __fastcall InitLists(Self *self);
    static void __fastcall UpdateLists(Self *self, void *, int32_t availableSort, int32_t chosenSort, bool keepSelection);
    static bool __fastcall MoveEntry(Self *self, void *, Entries &from, Entries &to, int32_t index);
    static void __fastcall FillList(Self *self, void *, Entries &entries, cITSWinListBox *list, bool keepSelection);
    static void __fastcall UpdatePortrait(Self *self);
    static void __fastcall FillDayList(Self *self);
    static void __fastcall FillDurationList(Self *self);
    static void __fastcall UpdateCost(Self *self);

    static void __fastcall SetTarget(cITSObjectDialog *face, void *, cTSObject *target);
    static void __fastcall Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(cITSObjectDialog *face);
    static void __fastcall Accept(cITSObjectDialog *face);
    static void __fastcall MarkClosed(cITSObjectDialog *face);
    static cRZString *__fastcall GetName(cITSObjectDialog *face);
};
