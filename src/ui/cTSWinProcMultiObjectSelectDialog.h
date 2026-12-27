#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/VacationDialogParts.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSUIMultiObjectSelectEntryObject.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

class cIGZLegacyImage;
namespace ifaces {
class cIGZWin;
class cTSObject;
} // namespace ifaces

// cITSWinProcMultiObjectSelectDialog (iid 0xf09bf4fa, 4 slots): the +8 face, which only hands out the object-dialog one.
class cITSWinProcMultiObjectSelectDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xf09bf4fa;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcMultiObjectSelectDialog (0x14c bytes, class id 0x909bf79e; RVAs 1.18.0.187): a modal dialog in which the
// player picks any number of objects from those a behaviour script offers: a list of the available ones, a list of the
// chosen ones, buttons that move the selected row between them, a picture of the selected object and, if the script asks
// for it, a value for each object on a fill bar.
//
// The script passes it by the target object's arguments: 0 the id of the object that owns the id lists, 1 the index of
// its list with the objects' ids, 2 whether the next list says which of them are chosen at first, 3 whether the list
// after that has their values, 4 the largest value allowed. The answer goes back into the list with the ids.
//   +0x00 cRZWinProc4 (vtable 0xdefe68, 36 slots)
//   +0x08 cITSWinProcMultiObjectSelectDialog (0xdefefc, 4 slots)
//   +0x0c cITSObjectDialog (0xdeff10, 13 slots)
//
// Standalone shape: the constructor, the destructor and every slot body of the class's own are hooked to ours. Bodies the
// linker folded with other classes' are overridden here and not hooked (docs/subsystems/ui-game.md).
class cTSWinProcMultiObjectSelectDialog : public cRZWinProc4,
                                          public cITSWinProcMultiObjectSelectDialog,
                                          public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x14c;
    static constexpr uint32_t kOriginalVTable = 0xdefe68;
    static constexpr uint32_t kOriginalFaceVTable = 0xdefefc;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdeff10;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandListSelection = 0x1949781a;
    static constexpr uint32_t kScript = 0xabba4750;

    enum Control : uint32_t {
        kRemoveButton = 0x1000,
        kAddButton = 0x2000,
        kAvailableList = 0x5000,
        kChosenList = 0x6000,
        kPictureFrame = 0x9000,
        kPictureMask = 0x9001,
        kPicture = 0x9002,
        kAvailableTitle = 0xa000,
        kChosenTitle = 0xb000,
        kValueTitle = 0xc000,
        kMessage = 0xd000,
        kAcceptButton = 0xaaaa,
        kCancelButton = 0xbbbb,
        kPropertyHost = 0xcccc,
        kValueText = 0xb09994c5,
        kValueBar = 0xb09994c6,
    };

    // The texts the script gives the dialog (mTexts).
    enum Text { kMessageText, kAvailableTitleText, kChosenTitleText, kValueTitleText, kTextCount };

    using Entry = cITSUIMultiObjectSelectEntryObject;
    using EntryRef = cRZAutoRefCount<Entry>;
    using EntryList = std::vector<EntryRef>;
    using ObjectIds = std::vector<int16_t, GZServiceAllocator<int16_t>>;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();
    static cITSWinProcMultiObjectSelectDialog *__cdecl Create(); // 0x6f6b70: the COM factory

    cTSWinProcMultiObjectSelectDialog();                    // 0x6f6330
    ~cTSWinProcMultiObjectSelectDialog() noexcept override; // 0x6f6481 (deleting: slot 5, 0x6f66bf)

    cTSWinProcMultiObjectSelectDialog(const cTSWinProcMultiObjectSelectDialog &) = delete;
    cTSWinProcMultiObjectSelectDialog &operator=(const cTSWinProcMultiObjectSelectDialog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6f7395
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, folded 0x6f6b44
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6f7cb8: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x6f8446: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x6f8355

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6f81e9
    virtual bool AcceptChoice();                                                 // slot 26, 0x6f6f1e
    virtual bool CancelChoice();                                                 // slot 27, 0x6f6ef7
    virtual bool OnBeforeModal();                                                // slot 28, 0x6f6ffa: fills the window
    virtual bool OnAfterModal();                                                 // slot 29, folded 0x6f6feb
    virtual bool LoadDialog();                                                   // slot 30, 0x6f6de7
    virtual void SetAcceptEnabled(uint32_t enabled);                             // slot 31, folded 0x6dae25
    virtual bool InitListBox(uint32_t id, uint32_t iid, void **out);             // slot 32, 0x6f6bb6
    virtual void GatherEntries();            // slot 33, 0x6f6877: an entry for each object in the owner's list
    virtual void SortByName();               // slot 34, 0x6f7c8d: in the order of the game's language
    virtual Entry *FindEntry(uint32_t guid); // slot 35, 0x6f6d22: the entry of the object with this guid, or null

    // cITSWinProcMultiObjectSelectDialog
    cITSObjectDialog *AsObjectDialog() override { return this; } // folded 0x1f9910

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override; // slot 5, 0x6f73fc
    // slot 6, 0x6f7422: takes the script's request from the target's arguments and loads the four texts of the dialog
    // primitive's parameters (a DialogPrimitiveParameters), with the target expanding their tokens.
    void Bind(cITSObjectHandle *object, const void *parameters) override;
    uint32_t GetState() override { return mState; } // slot 7, folded 0x6f6dd0
    bool Show() override;                           // slot 8, 0x6f7868
    void Accept() override;                         // slot 9, 0x6f66e1: cancels the choice and closes
    void MarkClosed() override;                     // slot 10, 0x6f73f1
    cRZString &GetName() override;                  // slot 11, 0x6f6cc8: an empty string
    cTSObject *GetTarget() override;                // slot 12, folded 0x6f6de0

    bool AddToChosen(uint32_t guid);    // 0x6f66f8: a row for the entry in the list of the chosen; false without either
    bool AddToAvailable(uint32_t guid); // 0x6f679f: the same for the other list
    bool GetChosenIds(ObjectIds &ids);  // 0x6f6d44: the ids of the objects in that list into `ids`; false for none
    void SetChosenSort();               // 0x6f780c: that list is sorted by name
    void SetAvailableSort();            // 0x6f783a
    void UpdatePreview();               // 0x6f79b7: the picture and the value of the object selected in either list
    // 0x6f6eb1 (a SortCompareFn): two rows by the names of their entries; the cells hold the dialog.
    static int8_t __cdecl CompareRows(uint32_t dialogA, uint32_t dialogB, uint32_t guidA, uint32_t guidB, bool);

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                  // +0x10
    cRZAutoRefCount<cIGZWinBtn> mAcceptBtn;                    // +0x14
    cRZAutoRefCount<cIGZWinBtn> mCancelBtn;                    // +0x18
    cRZAutoRefCount<cIGZUnknown> mFont;                        // +0x1c
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer;      // +0x20
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;         // +0x24
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;          // +0x28
    cRZAutoRefCount<cIGZWinBtn> mAddBtn;                       // +0x2c
    cRZAutoRefCount<cIGZWinBtn> mRemoveBtn;                    // +0x30
    cRZAutoRefCount<cITSWinListBox> mAvailableList;            // +0x34: a row's key is its object's guid
    cRZAutoRefCount<cITSWinListBox> mChosenList;               // +0x38
    cRZAutoRefCount<cIGZWinText> mAvailableTitle;              // +0x3c
    cRZAutoRefCount<cIGZWinText> mChosenTitle;                 // +0x40
    cRZAutoRefCount<cIGZWinText> mValueTitle;                  // +0x44
    cRZAutoRefCount<cIGZWinText> mValueText;                   // +0x48
    cRZAutoRefCount<cIGZWinText> mMessage;                     // +0x4c
    cRZAutoRefCount<cITSWinProcStepFillBar> mValueBar;         // +0x50
    bool mShowing = false;                                     // +0x54
    uint32_t mScriptInstance = kScript;                        // +0x58
    cTSUIPropertyTable mProperties;                            // +0x5c
    vacation_ui::ListColors mColors;                           // +0x80
    uint32_t mValueColor = vacation_ui::ListColors::kBlack;    // +0x94
    uint32_t mTooLargeColor = vacation_ui::ListColors::kBlack; // +0x98: of a value over mMaxValue
    // DEVIATION(init): 0x6f6330 leaves mRowHeight, mListIndex, mMaxValue, mHasChosenList and mShowValues unset.
    uint32_t mRowHeight = 0;                                   // +0x9c
    EntryList mEntries;                                        // +0xa0
    cRZString mTexts[kTextCount];                              // +0xac
    uint16_t mListIndex = 0;                                   // +0x12c: of mListOwner's id lists
    uint16_t mMaxValue = 0;                                    // +0x12e
    int32_t mHasChosenList = 0;                                // +0x130
    bool mShowValues = false;                                  // +0x134
    uint32_t mState = kIdle;                                   // +0x138
    ifaces::cTSObject *mTarget = nullptr;                      // +0x13c
    ifaces::cTSObject *mListOwner = nullptr;                   // +0x140
    std::map<uint32_t, EntryRef> mEntriesByGuid;               // +0x144

private:
    void InitObjectList(uint32_t id, cRZAutoRefCount<cITSWinListBox> &list);
    void AddEntryRow(cITSWinListBox *list, Entry &entry);
    void FillList(cITSWinListBox *list, bool chosen);
    uint32_t GetSelectedGuid() const;
    static void MoveSelection(cITSWinListBox *list, uint32_t removedRow, cITSWinListBox *other);
};

static_assert(sizeof(cTSWinProcMultiObjectSelectDialog) == cTSWinProcMultiObjectSelectDialog::kSize, "size");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mAvailableList) == 0x34, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mValueBar) == 0x50, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mShowing) == 0x54, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mProperties) == 0x5c, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mColors) == 0x80, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mValueColor) == 0x94, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mEntries) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mTexts) == 0xac, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mListIndex) == 0x12c, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mHasChosenList) == 0x130, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mState) == 0x138, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mListOwner) == 0x140, "layout");
static_assert(offsetof(cTSWinProcMultiObjectSelectDialog, mEntriesByGuid) == 0x144, "layout");

extern "C" const uint8_t cTSWinProcMultiObjectSelectDialog_Constructor; // 0x6f6330
extern "C" const uint8_t cTSWinProcMultiObjectSelectDialog_Destructor;  // 0x6f6481

extern "C" const OwnedVTable ts2_cTSWinProcMultiObjectSelectDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMultiObjectSelectDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMultiObjectSelectDialog_object_dialog_vftable;
inline const void *cTSWinProcMultiObjectSelectDialog::OwnVTable()
{
    return &ts2_cTSWinProcMultiObjectSelectDialog_vftable;
}
inline const void *cTSWinProcMultiObjectSelectDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcMultiObjectSelectDialog_face_vftable;
}
inline const void *cTSWinProcMultiObjectSelectDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcMultiObjectSelectDialog_object_dialog_vftable;
}

// The game's slot RVAs (src/hook/tables/cTSObjectDialogMultiSelect.cpp): `this`, or for the object-dialog slots that face,
// in ecx.
struct cTSWinProcMultiObjectSelectDialogAdapters {
    using Self = cTSWinProcMultiObjectSelectDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall AcceptChoice(Self *self);
    static bool __fastcall CancelChoice(Self *self);
    static bool __fastcall OnBeforeModal(Self *self);
    static bool __fastcall LoadDialog(Self *self);
    static bool __fastcall InitListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out);
    static void __fastcall GatherEntries(Self *self);
    static void __fastcall SortByName(Self *self);
    static cITSUIMultiObjectSelectEntryObject *__fastcall FindEntry(Self *self, void *, uint32_t guid);

    static void __fastcall SetTarget(cITSObjectDialog *face, void *, cTSObject *target);
    static void __fastcall Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(cITSObjectDialog *face);
    static void __fastcall Accept(cITSObjectDialog *face);
    static void __fastcall MarkClosed(cITSObjectDialog *face);
    static cRZString *__fastcall GetName(cITSObjectDialog *face);
};
