#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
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

// cITSWinProcPhoneBookDialog (iid 0x8c16c50c, 4 slots): the +8 face, which only hands out the object-dialog one.
class cITSWinProcPhoneBookDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x8c16c50c;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcPhoneBookDialog (0x124 bytes; RVAs 1.18.0.187): what the phone's four dialogs share. It is a modal dialog that a
// behaviour script opens for a target object (usually the Sim at the phone); the Sims or services to choose from are in the
// stack object's first id list, and the choice goes back into that list. The dialogs: cTSWinProcPhoneBookNeighbors (call
// one Sim), cTSWinProcPhoneBookParty (invite several), cTSWinProcPhoneBookServices and cTSWinProcPhoneServices (hire).
//   +0x00 cRZWinProc4 (vtable 0xe00bd0, 38 slots)
//   +0x08 cITSWinProcPhoneBookDialog (0xe00c6c, 4 slots)
//   +0x0c cITSObjectDialog (0xe00c80, 13 slots)
//
// Standalone shape: the constructor, the destructor and every slot body of the class's own are hooked to ours. Bodies the
// linker folded with other classes' are overridden here and not hooked (docs/subsystems/ui-game.md).
class cTSWinProcPhoneBookDialog : public cRZWinProc4, public cITSWinProcPhoneBookDialog, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x124;
    static constexpr uint32_t kOriginalVTable = 0xe00bd0;
    static constexpr uint32_t kOriginalFaceVTable = 0xe00c6c;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xe00c80;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandListSelection = 0x1949781a;
    static constexpr int32_t kKeyEscape = 0x1b;
    // The string table with the phone's own texts.
    static constexpr uint32_t kTextGroup = 0x7fa7dc7c;
    static constexpr uint16_t kTextTable = 0xab;

    // The children every one of the dialogs has.
    enum Control : uint32_t {
        kAcceptButton = 0xaaaa,
        kCancelButton = 0xbbbb,
        kPropertyHost = 0xcccc,
    };

    using EntryRef = cRZAutoRefCount<cITSUIPhoneBookEntryNeighbor>;
    using EntryList = std::vector<EntryRef>;
    using ObjectIds = std::vector<int16_t, GZServiceAllocator<int16_t>>;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();

    cTSWinProcPhoneBookDialog();                    // 0x7c0d80
    ~cTSWinProcPhoneBookDialog() noexcept override; // 0x7c0ecd (deleting: 0x7c1074)

    cTSWinProcPhoneBookDialog(const cTSWinProcPhoneBookDialog &) = delete;
    cTSWinProcPhoneBookDialog &operator=(const cTSWinProcPhoneBookDialog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7c1794
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, folded 0x6f6b44
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7c1d96: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x7c20a3: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, folded 0x5d6cc9

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, folded 0x70f928
    virtual bool AcceptChoice();                                                 // slot 26, 0x7c1728
    virtual bool CancelChoice();                                                 // slot 27, 0x7c1701
    virtual bool OnBeforeModal() { return true; }                                // slot 28, folded
    virtual bool OnAfterModal();                                                 // slot 29, folded 0x6f6feb
    virtual bool LoadDialog();                                                   // slot 30, folded 0x707839
    virtual void SetAcceptEnabled(uint32_t enabled);                             // slot 31, folded 0x6dae25
    virtual bool InitListBox(uint32_t id, uint32_t iid, void **out);             // slot 32, folded 0x7076a7
    virtual void GatherEntries();      // slot 33, 0x7c1173: an entry for each Sim in the stack object's first id list
    virtual void SortByName();         // slot 34, 0x7c1d52: in the order of the game's language
    virtual void SortByRelationship(); // slot 35, 0x7c1d7d
    virtual void SortBySortValue();    // slot 36, 0x7c1d39
    // slot 37, 0x7c16ca: the entry of the Sim with this person data id, or null.
    virtual cITSUIPhoneBookEntryNeighbor *FindEntry(uint32_t personDataId);

    // cITSWinProcPhoneBookDialog
    cITSObjectDialog *AsObjectDialog() override { return this; } // folded 0x1f9910

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override; // slot 5, 0x7c17fb
    // slot 6, 0x7c1824: takes the stack object of the tree frame `object` and loads the four texts of the dialog
    // primitive's parameters (a DialogParameters), with the target object expanding their tokens.
    void Bind(cITSObjectHandle *object, const void *parameters) override;
    uint32_t GetState() override { return mState; } // slot 7, folded 0x418aa0
    bool Show() override;                           // slot 8, 0x7c1bea
    void Accept() override;                         // slot 9, 0x7c1096: cancels the choice and closes
    void MarkClosed() override;                     // slot 10, 0x7c17f0
    cRZString &GetName() override;                  // slot 11, 0x7c1670: an empty string
    cTSObject *GetTarget() override;                // slot 12, folded 0x418b60

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;             // +0x10
    cRZAutoRefCount<cIGZWinBtn> mAcceptBtn;               // +0x14
    cRZAutoRefCount<cIGZWinBtn> mCancelBtn;               // +0x18
    cRZAutoRefCount<cIGZUnknown> mFont;                   // +0x1c
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer; // +0x20
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;    // +0x24
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;     // +0x28
    cRZAutoRefCount<cIGZBuffer> mEnemyIcon;               // +0x2c
    cRZAutoRefCount<cIGZBuffer> mFriendIcon;              // +0x30
    cRZAutoRefCount<cIGZBuffer> mLoveIcon;                // +0x34
    cRZAutoRefCount<cIGZBuffer> mCrushIcon;               // +0x38
    cRZAutoRefCount<cIGZBuffer> mPetFriendIcon;           // +0x3c
    bool mShowing = false;                                // +0x40
    // DEVIATION(init): 0x7c0d80 leaves mScriptInstance (the derived classes set it) and mRowHeight unset.
    uint32_t mScriptInstance = 0;               // +0x44
    cTSUIPropertyTable mProperties;             // +0x48
    vacation_ui::ListColors mColors;            // +0x6c
    uint32_t mRowHeight = 0;                    // +0x80
    EntryList mEntries;                         // +0x84
    cRZString mTexts[4];                        // +0x90: from Bind; an empty one means the dialog's own text
    uint32_t mState = kIdle;                    // +0x110
    ifaces::cTSObject *mTarget = nullptr;       // +0x114
    ifaces::cTSObject *mStackObject = nullptr;  // +0x118
    std::map<uint32_t, EntryRef> mEntriesById;  // +0x11c: by person data id

protected:
    // What the dialogs do alike and the game has inlined in each of them.

    // The stack object's first id list, or null when it has none.
    ObjectIds *GetIdList() const;
    // The script's text at `index` of mTexts, or without one the phone texts' `defaultEntry`.
    cRZString GetTextOr(size_t index, uint16_t defaultEntry) const;
    // Sets up the list `id` with the columns of a list of Sims: a margin, the name and two icons.
    void InitSimList(uint32_t id, cRZAutoRefCount<cITSWinListBox> &list);
    // Gives the last row of a list its next cell: a text in the dialog's colours, or an icon (an empty text without one).
    void AddTextToLastRow(cITSWinListBox *list, const cIGZString *text, const void *cellData = nullptr) const;
    static void AddIconToLastRow(cITSWinListBox *list, cIGZBuffer *icon);
    // A new last row with an empty first cell.
    static void AddRow(cITSWinListBox *list, const void *cellData, uint32_t rowKey);
    // The icon for a Sim the caller loves or has a crush on, or null.
    cIGZBuffer *GetRomanceIcon(cITSUIPhoneBookEntryNeighbor &entry) const;
};

static_assert(sizeof(cTSWinProcPhoneBookDialog) == cTSWinProcPhoneBookDialog::kSize, "size");
static_assert(offsetof(cTSWinProcPhoneBookDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcPhoneBookDialog, mPetFriendIcon) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcPhoneBookDialog, mShowing) == 0x40, "layout");
static_assert(offsetof(cTSWinProcPhoneBookDialog, mProperties) == 0x48, "layout");
static_assert(offsetof(cTSWinProcPhoneBookDialog, mColors) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcPhoneBookDialog, mRowHeight) == 0x80, "layout");
static_assert(offsetof(cTSWinProcPhoneBookDialog, mEntries) == 0x84, "layout");
static_assert(offsetof(cTSWinProcPhoneBookDialog, mTexts) == 0x90, "layout");
static_assert(offsetof(cTSWinProcPhoneBookDialog, mState) == 0x110, "layout");
static_assert(offsetof(cTSWinProcPhoneBookDialog, mEntriesById) == 0x11c, "layout");

extern "C" const uint8_t cTSWinProcPhoneBookDialog_Constructor; // 0x7c0d80
extern "C" const uint8_t cTSWinProcPhoneBookDialog_Destructor;  // 0x7c0ecd

extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookDialog_object_dialog_vftable;
inline const void *cTSWinProcPhoneBookDialog::OwnVTable() { return &ts2_cTSWinProcPhoneBookDialog_vftable; }
inline const void *cTSWinProcPhoneBookDialog::OwnFaceVTable() { return &ts2_cTSWinProcPhoneBookDialog_face_vftable; }
inline const void *cTSWinProcPhoneBookDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcPhoneBookDialog_object_dialog_vftable;
}

// The game's slot RVAs (src/hook/tables/cTSWinProcPhoneBookDialog.cpp): `this`, or for the object-dialog slots that face,
// in ecx.
struct cTSWinProcPhoneBookDialogAdapters {
    using Self = cTSWinProcPhoneBookDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall AcceptChoice(Self *self);
    static bool __fastcall CancelChoice(Self *self);
    static void __fastcall GatherEntries(Self *self);
    static void __fastcall SortByName(Self *self);
    static void __fastcall SortByRelationship(Self *self);
    static void __fastcall SortBySortValue(Self *self);
    static cITSUIPhoneBookEntryNeighbor *__fastcall FindEntry(Self *self, void *, uint32_t personDataId);

    static void __fastcall SetTarget(cITSObjectDialog *face, void *, cTSObject *target);
    static void __fastcall Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(cITSObjectDialog *face);
    static void __fastcall Accept(cITSObjectDialog *face);
    static void __fastcall MarkClosed(cITSObjectDialog *face);
    static cRZString *__fastcall GetName(cITSObjectDialog *face);
};
