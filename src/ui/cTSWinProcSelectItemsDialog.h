#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSObject.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cITSWinProcProductDescriptionPopup.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>

class cIGZWinGen;
class cITSWinProcObjectThumbnail;

// cITSWinProcSelectItemsDialog (iid 0x4cb25916, 6 slots): the +0x160 face.
class cITSWinProcSelectItemsDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4cb25916;

    virtual cITSObjectDialog *AsObjectDialog() = 0;    // slot 3
    virtual void SetMultiSelect(bool multiSelect) = 0; // slot 4
    virtual void SetSpendsFunds(bool spends) = 0;      // slot 5
};

// cTSWinProcSelectItemsDialog (0x1d0 bytes, class id 0x6cb2591d; RVAs 1.18.0.187): a modal grid of objects from which the
// player picks one or several: what a behaviour script offers for sale, or to take or serve. A bar shows how many more
// can be picked, and the object picked last is described beside the dialog.
//
// The script passes it by the target object's arguments: 0 whether the objects cost the family money (1), 1 whether
// several can be picked (1), 2 how many, 3 the largest number the bar shows. The objects are those whose ids are in the
// list 0 of the object the dialog is bound to; an accepted dialog leaves -1 there for each that was not picked.
//   +0x000 cTSWinProcGrid (vtables 0xded024, 52 slots; +0x08 0xded0f8; +0x0c 0xded10c)
//   +0x160 cITSWinProcSelectItemsDialog (0xded120, 6 slots)
//   +0x164 cITSObjectDialog (0xded13c, 13 slots)
//
// A real class. Its constructor and factory are hooked, so nothing of the game's own tables is reached.
class cTSWinProcSelectItemsDialog : public cTSWinProcGrid,
                                    public cITSWinProcSelectItemsDialog,
                                    public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x1d0;
    static constexpr uint32_t kOriginalVTable = 0xded024;
    static constexpr uint32_t kOriginalGridVTable = 0xded0f8;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xded10c;
    static constexpr uint32_t kOriginalSelectItemsVTable = 0xded120;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xded13c;

    static constexpr uint32_t kScript = 0x2cb242f6;
    static constexpr uint32_t kBusinessScript = 0xabba9100;
    static constexpr uint32_t kCellScript = 0x2cb242f7;
    static constexpr uint32_t kDescriptionScript = 0x49063005;
    static constexpr int32_t kNoObject = -1;

    enum Control : uint32_t {
        kAcceptButton = 0xa000,
        kCancelButton = 0xa001,
        kRemainingText = 0x507f4b5e,
        kRemainingBar = 0x507f4b5f,
    };

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnSelectItemsVTable();
    static const void *OwnObjectDialogVTable();
    static cITSWinProcSelectItemsDialog *__cdecl Create(); // 0x6caf7d: the COM factory

    cTSWinProcSelectItemsDialog();                    // 0x6cab36
    ~cTSWinProcSelectItemsDialog() noexcept override; // 0x6caceb (deleting: slot 5, 0x6cadd0)
    cTSWinProcSelectItemsDialog(const cTSWinProcSelectItemsDialog &) = delete;
    cTSWinProcSelectItemsDialog &operator=(const cTSWinProcSelectItemsDialog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6cb299
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6cbfdc: attached
    // slot 7, 0x6cc48c: detached. The grid keeps its windows, so a dialog is shown only once.
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;           // slot 13, 0x6cc271
    uint32_t GetItemCount() override;                                                   // slot 25, 0x6cb022
    void SetPage(uint32_t page) override;                                               // slot 26, 0x6cb55a
    bool PopulateCell(GridCell *cell, uint32_t index) override;                         // slot 27, 0x6cb7c1
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;                  // slot 28, 0x6cae2b
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 39, 0x6cc1e3

    virtual bool LoadDialog(); // slot 46, 0x6cb0be
    // slot 47, 0x6cbcc0: takes the price of the object that was picked (or given back) into account, then enables the
    // cells whose object can still be paid. kNoObject only does the latter.
    virtual void UpdateFunds(int32_t id, bool picked);
    virtual void ShowDescription(int32_t id, bool show); // slot 48, 0x6cba81
    virtual bool AcceptChoice();                         // slot 49, 0x6cb1bf
    virtual bool CancelChoice();                         // slot 50, 0x6cb198
    virtual void SetAcceptEnabled(bool enabled);         // slot 51, 0x6caf5b

    // cITSWinProcSelectItemsDialog
    cITSObjectDialog *AsObjectDialog() override { return this; }                   // slot 3, folded 0x5d722c
    void SetMultiSelect(bool multiSelect) override { mMultiSelect = multiSelect; } // slot 4, folded 0x1f0e90
    void SetSpendsFunds(bool spends) override { mSpendsFunds = spends; }           // slot 5, 0x6cb66d

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x6cb580
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6cb6a6
    uint32_t GetState() override { return mState; }                       // slot 7, folded 0x230120
    bool Show() override;                                                 // slot 8, 0x6cb8d0
    void Accept() override;                                               // slot 9, 0x6cadf2: cancels and closes
    void MarkClosed() override;                                           // slot 10, 0x6cb578
    cRZString &GetName() override;                                        // slot 11, 0x6cafc8: an empty string
    cTSObject *GetTarget() override;                                      // slot 12, folded 0x22fca0

    bool CanAfford(int32_t price) const; // 0x6cae0c
    void ShowRemaining();                // 0x6cbdc1: how many more can be picked, as a text and on the bar

    uint32_t mScriptInstance = kScript;                              // +0x168
    bool mMultiSelect = false;                                       // +0x16c
    bool mSpendsFunds = false;                                       // +0x16d
    bool mShowing = false;                                           // +0x16e
    bool mBusinessPrices = false;                                    // +0x16f
    int32_t mFunds = 0;                                              // +0x170: the family's
    int32_t mSpent = 0;                                              // +0x174: what the picked objects cost
    int32_t mMaxPicked = 100;                                        // +0x178
    int32_t mBarMaximum = 100;                                       // +0x17c
    cRZAutoRefCount<cIGZWinBtn> mAcceptBtn;                          // +0x180
    cRZAutoRefCount<cIGZWinBtn> mCancelBtn;                          // +0x184
    std::set<int32_t> mPicked;                                       // +0x188: object ids
    std::map<int32_t, cITSWinProcObjectThumbnail *> mThumbnails;     // +0x190: by object id; the cells hold them
    cRZAutoRefCount<cITSWinProcFillBar> mRemainingBar;               // +0x198
    cRZAutoRefCount<cITSWinProcProductDescriptionPopup> mDescription; // +0x19c
    cTSUIPropertyTable mProperties;                                  // +0x1a0
    uint32_t mState = kIdle;                                         // +0x1c4
    cITSObject *mTarget = nullptr;                                   // +0x1c8
    cITSObject *mListOwner = nullptr;                                // +0x1cc

private:
    TSObjectWordArray *GetItemIds() const; // null without an object or its list
    void MakeRemainingBar(cIGZWinGen *host);
    void MoveIntoMainWindow(ifaces::cIGZWin *main);
};

static_assert(sizeof(cTSWinProcSelectItemsDialog) == cTSWinProcSelectItemsDialog::kSize, "size");
static_assert(offsetof(cTSWinProcSelectItemsDialog, mScriptInstance) == 0x168, "layout");
static_assert(offsetof(cTSWinProcSelectItemsDialog, mShowing) == 0x16e, "layout");
static_assert(offsetof(cTSWinProcSelectItemsDialog, mFunds) == 0x170, "layout");
static_assert(offsetof(cTSWinProcSelectItemsDialog, mAcceptBtn) == 0x180, "layout");
static_assert(offsetof(cTSWinProcSelectItemsDialog, mPicked) == 0x188, "layout");
static_assert(offsetof(cTSWinProcSelectItemsDialog, mThumbnails) == 0x190, "layout");
static_assert(offsetof(cTSWinProcSelectItemsDialog, mRemainingBar) == 0x198, "layout");
static_assert(offsetof(cTSWinProcSelectItemsDialog, mProperties) == 0x1a0, "layout");
static_assert(offsetof(cTSWinProcSelectItemsDialog, mState) == 0x1c4, "layout");
static_assert(offsetof(cTSWinProcSelectItemsDialog, mListOwner) == 0x1cc, "layout");

extern "C" const uint8_t cTSWinProcSelectItemsDialog_Constructor; // 0x6cab36
extern "C" const uint8_t cTSWinProcSelectItemsDialog_Destructor;  // 0x6caceb
extern "C" const OwnedVTable ts2_cTSWinProcSelectItemsDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSelectItemsDialog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSelectItemsDialog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSelectItemsDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSelectItemsDialog_object_dialog_vftable;
inline const void *cTSWinProcSelectItemsDialog::OwnVTable() { return &ts2_cTSWinProcSelectItemsDialog_vftable; }
inline const void *cTSWinProcSelectItemsDialog::OwnGridVTable()
{
    return &ts2_cTSWinProcSelectItemsDialog_grid_vftable;
}
inline const void *cTSWinProcSelectItemsDialog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcSelectItemsDialog_msgtarget_vftable;
}
inline const void *cTSWinProcSelectItemsDialog::OwnSelectItemsVTable()
{
    return &ts2_cTSWinProcSelectItemsDialog_face_vftable;
}
inline const void *cTSWinProcSelectItemsDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcSelectItemsDialog_object_dialog_vftable;
}

// The game's slot RVAs (src/hook/tables/cTSWinProcSelectItemsDialog.cpp): `this`, or for the object-dialog slots that
// face, in ecx.
struct cTSWinProcSelectItemsDialogAdapters {
    using Self = cTSWinProcSelectItemsDialog;
    using GridCell = cTSWinProcGrid::GridCell;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetItemCount(Self *self);
    static void __fastcall SetPage(Self *self, void *, uint32_t page);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *parent, GridCell *cell);
    static bool __fastcall OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message);
    static bool __fastcall LoadDialog(Self *self);
    static void __fastcall UpdateFunds(Self *self, void *, int32_t id, bool picked);
    static void __fastcall ShowDescription(Self *self, void *, int32_t id, bool show);
    static bool __fastcall AcceptChoice(Self *self);
    static bool __fastcall CancelChoice(Self *self);
    static void __fastcall SetAcceptEnabled(Self *self, void *, bool enabled);
    static void __fastcall Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(cITSObjectDialog *face);
    static void __fastcall Accept(cITSObjectDialog *face);
    static cRZString *__fastcall GetName(cITSObjectDialog *face);
};
