#pragma once
#include "game/owned.h"
#include "rz/cRZString.h"
#include "ui/ClothingDialogShared.h"
#include "ui/cITSShoppingCart.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcClothingGrid.h"
#include "ui/cTSWinProcClothingThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <set>

class cIGZWinProcHost;
class cIProgressMeterView;
class cTSObject;
namespace ifaces {
class cTSTreeStackElem;
}

// cTSWinProcClothingPurchaseDialog (0x114 bytes; RVAs 1.18.0.187): the clothing shop: a rack of clothes to choose from, a
// shopping cart, and a view of the sim trying them on. As the dialog of a business (mIsPlan) it stocks the clothing rack
// the sim owns instead: the cart starts with what the rack holds and a meter shows the room left.
//   +0x00 cRZWinProc4 (game vtable 0xded608, 39 slots)
//   +0x08 cITSWinProcClothingPurchaseDialog (game vtable 0xded6a8, 10 slots)
//   +0x0c cITSObjectDialog (game vtable 0xded6d4, 13 slots)
//
// A real class: the constructor, the destructor and every slot body of its own are hooked to ours. The bodies folded
// with other classes' (OnCommand 0x62d007, slot 26, EnableAccept 0x6d0869, GetOutfit, GetCategory, AsObjectDialog,
// GetState, GetTarget, the two nops) are ours in our tables and are not hooked.
class cTSWinProcClothingPurchaseDialog : public cRZWinProc4,
                                         public cITSWinProcClothingPurchaseDialog,
                                         public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x114;
    static constexpr uint32_t kOriginalVTable = 0xded608;
    static constexpr uint32_t kOriginalFaceVTable = 0xded6a8;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xded6d4;

    static constexpr uint32_t kScriptInstance = 0x8c159251;

    static constexpr uint32_t kButtonAccept = 0x6cc7318b;
    static constexpr uint32_t kButtonCancel = 0x6cc73195;
    static constexpr uint32_t kButtonAdd = 0xeccdf663;
    static constexpr uint32_t kButtonRemove = 0x6ccdf7d7;
    static constexpr uint32_t kFirstAgeButton = 0x200; // toddler, child, teen, adult, elder, young adult
    static constexpr uint32_t kFirstGenderButton = 0x400;
    static constexpr uint32_t kButtonTops = 0xecc70000;
    static constexpr uint32_t kButtonBottoms = 0xecc70001;
    static constexpr uint32_t kButtonBodies = 0xecc70002;
    static constexpr uint32_t kTabRack = 0x8ccd0000;
    static constexpr uint32_t kTabCart = 0x8ccd0001;
    static constexpr uint32_t kRackWindow = 0xeccdf759;
    static constexpr uint32_t kCartWindow = 0x2ccdf792;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();

    cTSWinProcClothingPurchaseDialog();                    // 0x6cfc16
    ~cTSWinProcClothingPurchaseDialog() noexcept override; // 0x6cfe0b (deleting destructor 0x6cffc8)

    cTSWinProcClothingPurchaseDialog(const cTSWinProcClothingPurchaseDialog &) = delete;
    cTSWinProcClothingPurchaseDialog &operator=(const cTSWinProcClothingPurchaseDialog &) = delete;

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6d10b3
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6d2e9f: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6d3967: lets go of it
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x62d007)

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6d34f8
    // Answers false (folded 0x1474b0): the dialogs with sliders hear them in this slot, and this one has none.
    virtual bool UnidentifiedSlot26(uint32_t, uint32_t) { return false; }
    virtual bool LoadWindows();                  // slot 27, 0x6d0aff: true when the window took this as its procedure
    virtual bool AcceptChanges();                // slot 28, 0x6d0e01: buys, or stocks the rack; closes with 1
    virtual bool CancelChanges();                // slot 29, 0x6d0dda: closes with 0
    virtual bool AddToCart();                    // slot 30, 0x6d0ca1: the clothes selected on the rack
    virtual bool RemoveFromCart();               // slot 31, 0x6d0e3d: those selected in the cart
    virtual bool AgeOrGenderChanged();           // slot 32, 0x6d0eef
    virtual bool ShowTab(uint32_t host);         // slot 33, 0x6d263e: the rack's window or the cart's
    virtual void EnableAccept(bool enabled);     // slot 34 (folded 0x6d0869)
    virtual cGZPersistResourceKey PickDefaultKey(uint32_t part); // slot 35, 0x6d05a8: worn while no such part is selected
    virtual void Dress(uint32_t part);           // slot 36, 0x6d004c
    virtual void UpdateControls();               // slot 37, 0x6d27cf
    virtual void LayoutCurrentGrid();            // slot 38, 0x6d2695

    // cITSWinProcClothingPurchaseDialog (+8)
    clothing::Outfit *GetOutfit() override { return mOutfit.Get(); }        // slot 3 (folded)
    uint32_t GetCategory() override { return mCategory; }                   // slot 4 (folded)
    int32_t GetPrice() override { return mCart->GetPrice(); }               // slot 5, 0x6d0a4e
    bool IsInCart(const clothing::Key *key) override { return mCart->Contains(key); } // slot 6, 0x6d0a18
    bool IsOwned(const clothing::Key *key) override { return mOwned.count(*key) != 0; } // slot 7, 0x6d0a23
    void SelectionChanged(bool forgetOtherParts) override;                  // slot 8, 0x6d1419
    cITSObjectDialog *AsObjectDialog() override { return this; }            // slot 9 (folded 0x1f9910)

    // cITSObjectDialog (+0xc)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                          // slot 5, 0x6d1cb2
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6d1d4f: the cart, the sim, its outfit
    uint32_t GetState() override { return mState; }                    // slot 7 (folded)
    bool Show() override;                                              // slot 8, 0x6d24bc: runs the dialog modally
    void Accept() override;                                            // slot 9, 0x6d0009: closed, nothing bought
    void MarkClosed() override { mState = kClosed; }                   // slot 10, 0x6d18b9
    cRZString &GetName() override;                                     // slot 11, 0x6d09be: an empty static
    cTSObject *GetTarget() override { return mTarget; }                  // slot 12 (folded)

    int32_t GetTotal();  // 0x6d0a8d: of the cart; 0 without one
    void LoadPlan();     // 0x6d0bd8: the cart starts with what the rack holds
    void StorePlan();    // 0x6d18c4: the cart checked out, the change in its size to the target's first argument
    void Buy();          // 0x6d1907: checks the cart out; asks first when some of it makes no complete outfit
    void UpdateStock();  // 0x6d2d04: the room left on the rack

    using KeyList = std::list<clothing::Key>;

    cRZAutoRefCount<cITSWinSimView> mSimView;           // +0x10
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;           // +0x14
    cRZAutoRefCount<cITSWinProcClothingGrid> mRack;     // +0x18
    cRZAutoRefCount<cITSWinProcClothingGrid> mCartGrid; // +0x1c
    cRZAutoRefCount<clothing::Outfit> mOutfit;          // +0x20: what is tried on
    cRZAutoRefCount<clothing::Outfit> mSimOutfit;       // +0x24: a copy of the shopper's
    cRZAutoRefCount<cIProgressMeterView> mMeter;        // +0x28
    cRZString mCountFormat;                             // +0x2c: the caption the item count goes in
    cRZString mTotalFormat;                             // +0x4c
    bool mBusy = false;                                 // +0x6c: Show is running
    uint32_t mCategory = nTSCASCore::kCategoryCasual1;  // +0x70
    uint32_t mPart = 0; // +0x74. DEVIATION(init): 0x6cfc16 leaves it unset; Bind sets it before anything reads it
    bool mHasSeparates = false;                         // +0x78: tops and bottoms are offered for the category
    cTSUIPropertyTable mProperties;                     // +0x7c
    KeyList mSelectedTops;                              // +0xa0
    KeyList mSelectedBottoms;                           // +0xa8
    KeyList mSelectedBodies;                            // +0xb0
    uint32_t mTab = kTabRack;                           // +0xb8
    bool mIsPlan = false;                               // +0xbc
    uint32_t mSpecies = 0; // +0xc0. DEVIATION(init): 0x6cfc16 leaves these three unset; Bind sets them
    uint32_t mAges = 0;                                 // +0xc4
    uint32_t mGenders = 0;                              // +0xc8
    int32_t mFunds = 0;                                 // +0xcc
    std::set<clothing::Key, clothing::KeyLess> mOwned;  // +0xd0: by the shopper's family
    cRZAutoRefCount<cITSShoppingCart> mCart;            // +0xd8
    bool mRebuildSim = true;                            // +0xdc: the sim in the view is of another age or gender
    int32_t mStockLeft = 0;                             // +0xe0: the room the rack had
    int32_t mStockMax = 0;                              // +0xe4
    clothing::Key mHair{};                              // +0xe8: what the shopper wears
    clothing::Key mUnidentifiedF8{};                    // +0xf8: UNKNOWN; cleared, never read
    uint32_t mState = kIdle;                            // +0x108
    cTSObject *mTarget = nullptr; // +0x10c
    cIGZUnknown *mBoundObject = nullptr;                // +0x110: not counted

private:
    struct Offer { // what is sold, and for how much
        int32_t mCategoryIndex = 0;
        int32_t mPrice = 1;
        int32_t mSecondPrice = 1;
    };

    KeyList &SelectedOfPart(uint32_t part);
    Offer ReadPlanParameters(ifaces::cTSTreeStackElem *frame, uint32_t firstLocal);
    void BindShopper(cITSPerson *person);
    void SetUpSimView();
    void SetUpRack(cIGZWinProcHost *host);
    void SetUpCart(cIGZWinProcHost *host);
    void SetUpMeter(cIGZWinProcHost *host);
    bool RackHasKeys(uint32_t parts);
    void TryOnHair();
    void TryOnPart(uint32_t part, bool select);
    bool CompletesOutfits(cITSFamily *family);
    void UpdatePartButtons();
    void UpdateShopperButtons();
    void UpdateTotals();
    void SetCaption(uint32_t windowId, cRZString &format, const cRZString &text);
};

static_assert(sizeof(cTSWinProcClothingPurchaseDialog) == cTSWinProcClothingPurchaseDialog::kSize, "size");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mSimView) == 0x10, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mRack) == 0x18, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mCartGrid) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mOutfit) == 0x20, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mSimOutfit) == 0x24, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mMeter) == 0x28, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mCountFormat) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mTotalFormat) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mBusy) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mCategory) == 0x70, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mPart) == 0x74, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mHasSeparates) == 0x78, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mProperties) == 0x7c, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mSelectedTops) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mSelectedBottoms) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mSelectedBodies) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mTab) == 0xb8, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mIsPlan) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mSpecies) == 0xc0, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mAges) == 0xc4, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mGenders) == 0xc8, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mFunds) == 0xcc, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mOwned) == 0xd0, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mCart) == 0xd8, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mRebuildSim) == 0xdc, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mStockLeft) == 0xe0, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mStockMax) == 0xe4, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mHair) == 0xe8, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mUnidentifiedF8) == 0xf8, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mState) == 0x108, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mTarget) == 0x10c, "layout");
static_assert(offsetof(cTSWinProcClothingPurchaseDialog, mBoundObject) == 0x110, "layout");

extern "C" const uint8_t cTSWinProcClothingPurchaseDialog_Constructor; // 0x6cfc16
extern "C" const uint8_t cTSWinProcClothingPurchaseDialog_Destructor;  // 0x6cfe0b

extern "C" const OwnedVTable ts2_cTSWinProcClothingPurchaseDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingPurchaseDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingPurchaseDialog_objectdialog_vftable;
inline const void *cTSWinProcClothingPurchaseDialog::OwnVTable()
{
    return &ts2_cTSWinProcClothingPurchaseDialog_vftable;
}
inline const void *cTSWinProcClothingPurchaseDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcClothingPurchaseDialog_face_vftable;
}
inline const void *cTSWinProcClothingPurchaseDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcClothingPurchaseDialog_objectdialog_vftable;
}

// 0x6d0886 (__cdecl): a new clothing shop dialog; the caller gets no reference.
cITSWinProcClothingPurchaseDialog *__cdecl CreateClothingPurchaseDialog();

// The game's RVAs (src/hook/tables/cTSWinProcClothingDialogs.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcClothingPurchaseDialogAdapters {
    using Self = cTSWinProcClothingPurchaseDialog;
    using Face = cITSWinProcClothingPurchaseDialog;
    using ObjectFace = cITSObjectDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadWindows(Self *self);
    static bool __fastcall AcceptChanges(Self *self);
    static bool __fastcall CancelChanges(Self *self);
    static bool __fastcall AddToCart(Self *self);
    static bool __fastcall RemoveFromCart(Self *self);
    static bool __fastcall AgeOrGenderChanged(Self *self);
    static bool __fastcall ShowTab(Self *self, void *, uint32_t host);
    static clothing::Key *__fastcall PickDefaultKey(Self *self, void *, clothing::Key *out, uint32_t part);
    static void __fastcall Dress(Self *self, void *, uint32_t part);
    static void __fastcall UpdateControls(Self *self);
    static void __fastcall LayoutCurrentGrid(Self *self);
    static int32_t __fastcall GetPrice(Face *face);
    static bool __fastcall IsInCart(Face *face, void *, const clothing::Key *key);
    static bool __fastcall IsOwned(Face *face, void *, const clothing::Key *key);
    static void __fastcall SelectionChanged(Face *face, void *, bool forgetOtherParts);
    static void __fastcall SetTarget(ObjectFace *face, void *, cTSObject *target);
    static void __fastcall Bind(ObjectFace *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(ObjectFace *face);
    static void __fastcall Accept(ObjectFace *face);
    static void __fastcall MarkClosed(ObjectFace *face);
    static cRZString *__fastcall GetName(ObjectFace *face);
    static int32_t __fastcall GetTotal(Self *self);
    static void __fastcall LoadPlan(Self *self);
    static void __fastcall StorePlan(Self *self);
    static void __fastcall Buy(Self *self);
    static void __fastcall UpdateStock(Self *self);
};
