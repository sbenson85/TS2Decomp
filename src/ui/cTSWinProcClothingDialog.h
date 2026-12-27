#pragma once
#include "game/owned.h"
#include "ui/ClothingDialogShared.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>

class cITSInventoryToken;
class cITSPerson;
class cITSWinSimView;
class cTSObject;
namespace ifaces {
class cITSInventory;
class cTSTreeStackElem;
} // namespace ifaces
namespace nTSCASCore {
class cITSSkinEntryBase;
}

// cITSWinProcClothingDialog (iid 0x0cc7335a, 4 slots).
class cITSWinProcClothingDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0cc7335a;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcClothingDialog (0x200 bytes; RVAs 1.18.0.187): the dialog a dresser opens to choose what a sim wears for an
// outfit category, out of the clothes the family owns. It is a grid of thumbnails itself, beside a view of the sim. As
// the dialog of a business (mIsPlan) it offers everything the game has, and what is chosen is not worn but written down:
// a uniform in the lot's inventory.
//   +0x000 cTSWinProcGrid (game vtables 0xded398, 51 slots; +0x08 0xded468; +0x0c 0xded47c)
//   +0x160 cITSWinProcClothingDialog (game vtable 0xded490, 4 slots)
//   +0x164 cITSObjectDialog (game vtable 0xded4a4, 13 slots)
//
// A real class: the constructor, the destructor and every slot body of its own are hooked to ours. The bodies folded
// with other classes' (slot 30 0x1b9a50, slot 46, AsObjectDialog 0x5d722c, GetState, GetTarget, the two nops) are ours in
// our tables and are not hooked.
class cTSWinProcClothingDialog : public cTSWinProcGrid, public cITSWinProcClothingDialog, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x200;
    static constexpr uint32_t kOriginalVTable = 0xded398;
    static constexpr uint32_t kOriginalGridVTable = 0xded468;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xded47c;
    static constexpr uint32_t kOriginalFaceVTable = 0xded490;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xded4a4;

    static constexpr uint32_t kScriptInstance = 0x8c159250;

    static constexpr uint32_t kButtonAccept = 0x6cc7318b;
    static constexpr uint32_t kButtonCancel = 0x6cc73195;
    static constexpr uint32_t kButtonTops = 0xecc70000; // the three kinds of clothes
    static constexpr uint32_t kButtonBottoms = 0xecc70001;
    static constexpr uint32_t kButtonBodies = 0xecc70002;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();

    cTSWinProcClothingDialog();                    // 0x6cd575
    ~cTSWinProcClothingDialog() noexcept override; // 0x6cd689 (deleting destructor 0x6cd758)

    static cIGZUnknown *__cdecl Create(); // 0x6cdba6: the COM director's factory: the +0x160 face, uncounted

    cTSWinProcClothingDialog(const cTSWinProcClothingDialog &) = delete;
    cTSWinProcClothingDialog &operator=(const cTSWinProcClothingDialog &) = delete;

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6ce013
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6cf346: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6cf8c1: lets go of it
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6cf831
    uint32_t GetItemCount() override;                                             // slot 25, 0x6cdc49
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x6cf0c8
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;            // slot 28, 0x6cda49
    void SetCellIndex(GridCell *, uint32_t) override {}                           // slot 30 (folded 0x1b9a50)
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 39, 0x6cf759
    void UpdateLayout() override;                                                 // +8 slot 3, 0x6ce08b

    // Slot 46 does nothing and answers false (folded 0x1474b0).
    virtual bool UnidentifiedSlot46(uint32_t, uint32_t) { return false; }
    virtual void Dress(uint32_t part); // slot 47, 0x6cd797: the selected clothes of a kind put on the sim in the view
    virtual bool LoadWindows();        // slot 48, 0x6cdc8d: true when the window took this as its procedure
    virtual bool AcceptChanges();      // slot 49, 0x6cdd9e: closes with 1, or as CancelChanges when nothing changed
    virtual bool CancelChanges();      // slot 50, 0x6cdd5a: closes with 0

    // cITSWinProcClothingDialog (+0x160)
    cITSObjectDialog *AsObjectDialog() override { return this; } // slot 3 (folded 0x5d722c)

    // cITSObjectDialog (+0x164)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                          // slot 5, 0x6ce6c0
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6ce6d4: the sim, its outfit, the clothes
    uint32_t GetState() override { return mState; }                    // slot 7 (folded)
    bool Show() override;                                              // slot 8, 0x6cf1c4: runs the dialog modally
    void Accept() override;                                            // slot 9, 0x6cd77a: closed, nothing changed
    void MarkClosed() override { mState = kClosed; }                   // slot 10, 0x6ce20b
    cRZString &GetName() override;                                     // slot 11, 0x6cdbef: an empty static
    cTSObject *GetTarget() override { return mTarget; }                  // slot 12 (folded)

    // 0x6ce216: the try-on clothes written into the lot's uniform token, and how many more pieces that makes given to the
    // target's first argument.
    void StorePlan();

    // The clothes of one kind on offer.
    enum Kind : uint32_t { kTops, kBottoms, kBodies, kKindCount };

    cRZAutoRefCount<clothing::Outfit> mOutfit;     // +0x168
    cRZAutoRefCount<cITSPerson> mPerson;           // +0x16c
    cRZAutoRefCount<cITSWinSimView> mSimView;      // +0x170
    cRZAutoRefCount<ifaces::cIGZWin> mDialogWindow; // +0x174: the grid keeps its own reference
    bool mBusy = false;                            // +0x178: Show is running
    uint32_t mCategory = nTSCASCore::kCategoryCasual1; // +0x17c: the outfit category changed
    int32_t mCategoryIndex = 0;                    // +0x180: the same as an index
    uint32_t mPart = 0; // +0x184. DEVIATION(init): 0x6cd575 leaves it unset; Bind sets it before anything reads it
    cTSUIPropertyTable mProperties;                // +0x188
    bool mOutfitFlag = true;                       // +0x1ac: the outfit's slot 19 at Bind, put back on closing
    bool mIsPlan = false;                          // +0x1ad
    int32_t mFirstPrice = 0;                       // +0x1b0: of one piece, for a plan
    int32_t mSecondPrice = 0;                      // +0x1b4
    uint32_t mSelected[kKindCount] = {};           // +0x1b8: the clothes the sim tries on
    clothing::KeyVector mClothes[kKindCount];      // +0x1c4
    // +0x1e8: the scripts of the thumbnails. DEVIATION(init): 0x6cd575 leaves them unset; the window's arrival sets them
    // before the grid is laid out.
    uint32_t mThumbnailScripts[kKindCount] = {};
    uint32_t mState = kIdle;                       // +0x1f4
    cTSObject *mTarget = nullptr; // +0x1f8
    cIGZUnknown *mBoundObject = nullptr;           // +0x1fc: the sim's object, not counted

private:
    static Kind KindOfPart(uint32_t part);
    void TryOnSelected(Kind kind);
    void ShowSim();
    bool HasChanges();
    void WearTryOnClothes();
    void ReadPlanParameters(ifaces::cTSTreeStackElem *frame, uint32_t firstLocal);
    bool LoadOutfit();
    void FindWornClothes(clothing::Key (&worn)[kKindCount]);
    void OfferAllClothes(const clothing::Key (&worn)[kKindCount]);
    void OfferOwnedClothes(const clothing::Key (&worn)[kKindCount]);
    bool Suits(nTSCASCore::cITSSkinEntry *skin);
    void Offer(nTSCASCore::cITSSkinEntryBase *entry, const clothing::Key *worn);
    int32_t WritePlan(ifaces::cITSInventory *inventory, uint16_t owner, const clothing::KeyVector &keys);
    cITSInventoryToken *FindPlan(ifaces::cITSInventory *inventory, uint16_t owner);
};

static_assert(sizeof(cTSWinProcClothingDialog) == cTSWinProcClothingDialog::kSize, "size");
static_assert(offsetof(cTSWinProcClothingDialog, mOutfit) == 0x168, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mPerson) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mSimView) == 0x170, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mDialogWindow) == 0x174, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mBusy) == 0x178, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mCategory) == 0x17c, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mCategoryIndex) == 0x180, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mPart) == 0x184, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mProperties) == 0x188, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mOutfitFlag) == 0x1ac, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mIsPlan) == 0x1ad, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mFirstPrice) == 0x1b0, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mSecondPrice) == 0x1b4, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mSelected) == 0x1b8, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mClothes) == 0x1c4, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mThumbnailScripts) == 0x1e8, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mState) == 0x1f4, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mTarget) == 0x1f8, "layout");
static_assert(offsetof(cTSWinProcClothingDialog, mBoundObject) == 0x1fc, "layout");

extern "C" const uint8_t cTSWinProcClothingDialog_Constructor; // 0x6cd575
extern "C" const uint8_t cTSWinProcClothingDialog_Destructor;  // 0x6cd689

extern "C" const OwnedVTable ts2_cTSWinProcClothingDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingDialog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingDialog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingDialog_objectdialog_vftable;
inline const void *cTSWinProcClothingDialog::OwnVTable() { return &ts2_cTSWinProcClothingDialog_vftable; }
inline const void *cTSWinProcClothingDialog::OwnGridVTable() { return &ts2_cTSWinProcClothingDialog_grid_vftable; }
inline const void *cTSWinProcClothingDialog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcClothingDialog_msgtarget_vftable;
}
inline const void *cTSWinProcClothingDialog::OwnFaceVTable() { return &ts2_cTSWinProcClothingDialog_face_vftable; }
inline const void *cTSWinProcClothingDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcClothingDialog_objectdialog_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcClothingDialogs.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcClothingDialogAdapters {
    using Self = cTSWinProcClothingDialog;
    using Face = cITSObjectDialog;
    using GridCell = cTSWinProcGrid::GridCell;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetItemCount(Self *self);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *window, GridCell *cell);
    static bool __fastcall OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message);
    static void __fastcall UpdateLayout(cITSWinProcGrid *face);
    static void __fastcall Dress(Self *self, void *, uint32_t part);
    static bool __fastcall LoadWindows(Self *self);
    static bool __fastcall AcceptChanges(Self *self);
    static bool __fastcall CancelChanges(Self *self);
    static void __fastcall SetTarget(Face *face, void *, cTSObject *target);
    static void __fastcall Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(Face *face);
    static void __fastcall Accept(Face *face);
    static void __fastcall MarkClosed(Face *face);
    static cRZString *__fastcall GetName(Face *face);
    static void __fastcall StorePlan(Self *self);
};
