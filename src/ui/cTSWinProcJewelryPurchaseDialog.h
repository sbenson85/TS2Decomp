#pragma once
#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector
#include "cas/cTSSkinCatalog.h"      // SkinKey, SkinKeyLess
#include "game/owned.h"
#include "gz/PadSlots.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSString.h" // GZServiceString
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcJewelryGrid.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <set>

class cITSObjectHandle;
class cITSWinSimView;
class cTSObject;

namespace ifaces {
class cIGZWin;
class cITSPerson;
}
namespace nTSCASCore {
class cITSSimOutfitData;
}

// The dialog in which jewelry is bought, for a Sim's family or as an owned shop's stock. RVAs are 1.18.0.187.
namespace jewelry {

// What cTSShoppingCart (class 0xf1ccc548) and cTSOCLShoppingCart (class 0x31d1ad09) are to the dialog (cITSShoppingCart,
// iid 0xd1ccc541, 28 slots). Neither class is reimplemented yet.
class cITSShoppingCart : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xd1ccc541;
    static constexpr uint32_t kFamilyCartClass = 0xf1ccc548;
    static constexpr uint32_t kShopCartClass = 0x31d1ad09;
    static constexpr uint32_t kIgnoreFunds = 1; // for SetFlag

    using Key = cGZPersistResourceKey;
    using Keys = nTSCASCore::ResourceKeyVector;

    virtual void SetNeighbor(int16_t neighborId) = 0;       // slot 3, 0x4800c0: as SetPerson, for a neighbour's family
    virtual void SetPerson(ifaces::cITSPerson *person) = 0; // slot 4: the family to buy for, and its funds
    virtual void SetProductType(uint32_t value) = 0;    // slot 5, 0x1f9ac0: stores +0x28
    virtual void UnidentifiedSlot6(int32_t value) = 0; // slot 6: cITSShoppingCart.h's SetCategoryIndex (+0x1c)
    virtual void SetGoodsKind(uint32_t kind) = 0;      // slot 7
    virtual void SetUnitPrice(int32_t price) = 0;      // slot 8
    virtual void SetFlag(uint32_t mask, bool on) = 0;  // slot 9
    virtual bool IsEmpty() = 0;                        // slot 10
    virtual bool CanCheckOut() = 0;                    // slot 11: it holds something (a shop's: something new)
    virtual bool Contains(const Key *key) = 0;         // slot 12
    virtual bool IsOwned(const Key *key) = 0;          // slot 13: by the family
    virtual bool CanAdd(const Key *key) = 0;           // slot 14
    virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0;
    virtual int32_t GetUnitPrice() = 0;                // slot 17
    virtual int32_t GetTotal() = 0;                    // slot 18
    virtual int32_t GetCount() = 0;                    // slot 19
    virtual int32_t GetNewCount() = 0;                 // slot 20: a shop's without what its batch had before
    virtual void CopyKeys(Keys *out) = 0;              // slot 21
    virtual void UnidentifiedSlot22() = 0;
    virtual uint32_t GetFamilyId() = 0;                // slot 23
    virtual void Add(const Key *key) = 0;              // slot 24: when CanAdd says so
    virtual bool Remove(const Key *key) = 0;           // slot 25
    virtual void Clear() = 0;                          // slot 26
    virtual bool CheckOut() = 0;                       // slot 27: buys what it holds and empties it
};

// The shop cart's own face (cITSOCLShoppingCart, iid 0xf1d1b6bf, 11 slots), as far as it is used here.
class cITSOCLShoppingCart : public padslots::PurePadAfter<cIGZUnknown, 1> {
public:
    static constexpr uint32_t kIid = 0xf1d1b6bf;
    virtual void LoadBatch() = 0;                    // slot 4: what the lot's inventory has of the batch set
    virtual void SetProductionLevel(int32_t value) = 0; // slot 5: stores +0x14; the primitive's third word
    virtual void SetStock(int32_t count) = 0;        // slot 6: stores +0x18
};

// The stock meter, a progress bar (class 0x4bdf049e, iid 0x8cb60e2d).
namespace meter {
struct Base : cIGZUnknown {
    virtual cIGZWinProc *AsWinProc() = 0;                 // slot 3
    virtual void SetOrientation(uint32_t orientation) = 0; // slot 4
};
struct Range : padslots::PurePadAfter<Base, 1> {
    virtual void SetMin(int32_t value) = 0;                              // slot 6
    virtual void SetMax(int32_t value) = 0;                              // slot 7
    virtual void SetProgress(int32_t value, uint32_t a, uint32_t b) = 0; // slot 8
    virtual void SetPageSize(int32_t value) = 0;                         // slot 9
    virtual void SetValue(int32_t value) = 0;                            // slot 10
    virtual void SetLineStep(int32_t value) = 0;                         // slot 11
    virtual void SetPageStep(int32_t value) = 0;                         // slot 12
};
struct Host : padslots::PurePadAfter<Range, 1> {
    virtual void SetHostWindow(ifaces::cIGZWin *window) = 0; // slot 14
};
} // namespace meter

class cIProgressBar : public padslots::PurePadAfter<meter::Host, 9> {
public:
    static constexpr uint32_t kClassId = 0x4bdf049e;
    static constexpr uint32_t kIid = 0x8cb60e2d;
    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 24
};

} // namespace jewelry

// cTSWinProcJewelryPurchaseDialog (0x104 bytes): the dialog.
//   +0x00 cRZWinProc4 (game vtable 0xdf1674, 38 slots)
//   +0x08 cITSWinProcJewelryPurchaseDialog (0xdf1710, 13 slots), here jewelry::cITSJewelryBuyer
//   +0x0c cITSObjectDialog (0xdf1748, 13 slots)
//
// Two grids share the window: the jewelry for sale, by kind (the tabs), and the shopping cart. A mannequin of the age and
// gender chosen wears what is selected, in the clothes of the Sim that buys when it fits the mannequin.
class cTSWinProcJewelryPurchaseDialog : public cRZWinProc4,
                                        public jewelry::cITSJewelryBuyer,
                                        public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x104;
    static constexpr uint32_t kOriginalVTable = 0xdf1674;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf1710;
    static constexpr uint32_t kOriginalObjectVTable = 0xdf1748;

    static constexpr uint32_t kScriptInstance = 0xacdc3000;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;

    // The buttons.
    static constexpr uint32_t kButtonAccept = 0x6cc7318b;
    static constexpr uint32_t kButtonCancel = 0x6cc73195;
    static constexpr uint32_t kButtonAddToCart = 0xeccdf663;
    static constexpr uint32_t kButtonRemoveFromCart = 0x6ccdf7d7;
    static constexpr uint32_t kFirstAgeButton = 0x200; // toddler, child, teen, adult, elder, young adult
    static constexpr uint32_t kAgeButtonCount = 6;
    static constexpr uint32_t kButtonFemale = 0x400;
    static constexpr uint32_t kButtonMale = 0x401;
    static constexpr uint32_t kFirstTab = 0x6600; // five kinds of jewelry
    static constexpr uint32_t kTabCount = 5;
    static constexpr uint32_t kButtonJewelry = 0x8ccd0000; // which of the two grids is shown
    static constexpr uint32_t kButtonCart = 0x8ccd0001;
    // The outfit category buttons.
    static constexpr uint32_t kButtonEveryday = 0x921bfda1;
    static constexpr uint32_t kButtonFormal = 0x921bfda2;
    static constexpr uint32_t kButtonUnderwear = 0x921bfda3;
    static constexpr uint32_t kButtonSleepwear = 0x921bfda4;
    static constexpr uint32_t kButtonSwimwear = 0x921bfda5;
    static constexpr uint32_t kButtonAthletic = 0x921bfda6;
    static constexpr uint32_t kButtonOuterwear = 0x921bfda7;
    static constexpr uint32_t kCategoryButtonCount = 7;

    // The windows of the two grids; the jewelry's also has the tabs and the category buttons.
    static constexpr uint32_t kJewelryWindow = 0xeccdf759;
    static constexpr uint32_t kCartWindow = 0x2ccdf792;

    static constexpr uint32_t kGoodsJewelry = 1;

    using Key = cGZPersistResourceKey;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectVTable();

    static jewelry::cITSJewelryBuyer *__cdecl Create(); // 0x701d3c: a new one's own face, not counted

    cTSWinProcJewelryPurchaseDialog();                    // 0x70109e
    ~cTSWinProcJewelryPurchaseDialog() noexcept override; // 0x70127e (deleting destructor 0x70144b)
    cTSWinProcJewelryPurchaseDialog(const cTSWinProcJewelryPurchaseDialog &) = delete;
    cTSWinProcJewelryPurchaseDialog &operator=(const cTSWinProcJewelryPurchaseDialog &) = delete;

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x702b4f
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x704a73: fills the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x705608: lets go of it all
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x62d007)

    // slot 25, 0x7050c8: false for a button that is not the dialog's, and for a tab.
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);
    virtual bool UnidentifiedSlot26(ifaces::cIGZWin *, WindowMessage *) { return false; } // slot 26 (folded 0x1474b0)
    virtual bool LoadWindow();   // slot 27, 0x70262d: whether the script's window took this as its procedure
    virtual bool AcceptCart();   // slot 28, 0x70292c: buys what is in the cart and closes with 1
    virtual bool CancelCart();   // slot 29, 0x702905: closes with 0
    // slot 30, 0x7027ca: what is selected in the grid, unless it is in the cart, the family has it, or a shop has no
    // room for more.
    virtual bool AddToCart(jewelry::cITSWinProcJewelryGrid *grid);
    virtual bool RemoveFromCart();                // slot 31, 0x702968: what is selected in the cart's grid
    virtual bool ChangeMannequin();               // slot 32, 0x702a18: to the age and gender chosen
    virtual bool ShowGrid(uint32_t windowId);     // slot 33, 0x70404c: one of the two grids' windows
    virtual void EnableAcceptButton(bool enable); // slot 34 (folded 0x6d0869)
    virtual void RefreshMannequin();              // slot 35, 0x7014cf
    virtual void UpdateControls();                // slot 36, 0x704125: buttons, prices and the camera
    virtual void RefillGrid();                    // slot 37, 0x7040ae: the grid that is shown

    // cITSWinProcJewelryPurchaseDialog (+8)
    nTSCASCore::cITSSimOutfitData *GetOutfit() override { return mOutfit.Get(); } // slot 3 (folded 0x15e550)
    uint32_t GetGoodsKind() override { return mGoodsKind; }                       // slot 4 (folded 0x22e983)
    int32_t GetUnitPrice() override;                                              // slot 5, 0x702057
    bool IsInCart(const Key *key) override;                                       // slot 6, 0x701e83
    bool IsOwned(const Key *key) override;       // slot 7, 0x701e8e: by the family of the Sim that buys
    void OnSelectionChanged() override;          // slot 8, 0x702f37
    cITSObjectDialog *AsObjectDialog() override { return this; } // slot 9 (folded 0x1f9910)
    uint32_t GetAgeCode() override;              // slot 10, 0x701d82
    uint32_t GetGenderCode() override;           // slot 11, 0x701e71: 1 male
    BinSet GetBins() override;                   // slot 12, 0x7020fb: the mesh overlay bins of the tab

    // cITSObjectDialog (+0xc)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                          // slot 5, 0x70353d: the object of the Sim that buys
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x703749
    uint32_t GetState() override { return mState; }                    // slot 7 (folded 0x22e983)
    bool Show() override;                                              // slot 8, 0x703e13: runs the dialog modally
    void Accept() override;                                            // slot 9, 0x70148c: cancels
    void MarkClosed() override { mState = kClosed; }                   // slot 10, 0x70336a
    cRZString &GetName() override;                                     // slot 11, 0x701e17: an empty static
    cTSObject *GetTarget() override { return mTarget; }                  // slot 12 (folded 0x418b80)

    // The outfit category buttons and the category indices they stand for (everyday for any other value).
    static uint32_t __stdcall CategoryOfButton(uint32_t button);   // 0x702062
    static uint32_t __stdcall ButtonOfCategory(uint32_t category); // 0x701dbe

    // 0x7045c8 eax-ignored: 0x7014cf, the only caller, drops it. The mannequin's face, with the selected jewelry
    void AttachFace();
    void SelectCategory(uint32_t button);             // 0x702168: what the mannequin wears
    void BuyForFamily();                              // 0x7033b8
    void BuyForShop();                                // 0x703375: tells the shop's object how many
    void SelectBins();                                // 0x702348: those of the tab
    void RefillJewelryGrid();                         // 0x703f8a
    void UpdateStockMeter();                          // 0x7048d7
    bool HasJewelry(uint32_t ages, uint32_t genders); // 0x7024f4
    void LoadShopCart();                              // 0x702701: with what the shop has of its batch
    int32_t GetCartTotal();                           // 0x7020e9: 0 without a cart
    void LoadBins();                                  // 0x703551: the bins named in the window's properties
    void UpdateCategoryButtons();                     // 0x70362f

    cRZAutoRefCount<cITSWinSimView> mMannequin;                        // +0x10
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                          // +0x14
    cRZAutoRefCount<jewelry::cITSWinProcJewelryGrid> mJewelryGrid;     // +0x18
    cRZAutoRefCount<jewelry::cITSWinProcJewelryGrid> mCartGrid;        // +0x1c
    cRZAutoRefCount<cIGZUnknown> mBin;                                 // +0x20: cTSBinInfo
    cRZAutoRefCount<cIGZUnknown> mVacationBin;                         // +0x24: on a vacation, what is sold there
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> mOutfit;            // +0x28: the mannequin's
    cRZAutoRefCount<nTSCASCore::cITSSimOutfitData> mBuyerOutfit;       // +0x2c: a copy of the buying Sim's
    cRZAutoRefCount<jewelry::cIProgressBar> mStockMeter;               // +0x30
    cRZString mCountFormat;                                            // +0x34: the captions the script gave the two texts
    cRZString mTotalFormat;                                            // +0x54
    bool mBusy = false;                                                // +0x74: Show is running
    bool mUnidentified75 = false;                                      // +0x75: UNKNOWN, only set to false
    cTSUIPropertyTable mProperties;                                    // +0x78
    uint32_t mGridButton = kButtonJewelry;                             // +0x9c: kButtonJewelry or kButtonCart
    bool mForShop = false;                                             // +0xa0
    uint32_t mSpecies = 0;                                             // +0xa4: the mannequin's
    uint32_t mAges = 0;                                                // +0xa8
    uint32_t mGenders = 0;                                             // +0xac
    int32_t mFunds = 0;                                                // +0xb0
    std::set<nTSCASCore::SkinKey, nTSCASCore::SkinKeyLess> mFamilyJewelry; // +0xb4
    cRZAutoRefCount<jewelry::cITSShoppingCart> mCart;                  // +0xbc
    bool mClothesStale = true;                                         // +0xc0: the mannequin must be dressed again
    int32_t mStock = 0;                                                // +0xc4: how many a shop can order now
    int32_t mStockLimit = 0;                                           // +0xc8: what the meter goes up to; 0 for no limit
    Key mBuyerHair{};                                                  // +0xcc: never read
    uint32_t mTab = 0;                                                 // +0xdc
    uint32_t mGoodsKind = kGoodsJewelry;                               // +0xe0: also the parts asked of the bins
    uint32_t mState = kIdle;                                           // +0xe4
    cTSObject *mTarget = nullptr; // +0xe8
    std::list<uint32_t> mBins;      // +0xec
    uint32_t mCategory = 0;         // +0xf4: an outfit category index
    uint32_t mPreviousCategory = 0; // +0xf8
    uint32_t mUnidentifiedFC[2];    // +0xfc: unused: neither the constructor 0x70109e nor any other method touches it

private:
    void SetUpMannequin();
    void SetUpJewelryGrid();
    void SetUpCartGrid();
    void SetUpStockMeter();
    void FillJewelryGrid();
    void ReadShopParameters(cITSObjectHandle *stackFrame, const void *parameters);
    void ReadPerson(ifaces::cITSPerson *person);
    void ShowTotal();
    void ShowCount();
    void AimCamera();
    void DressMannequin();
    void WearBuyersClothes(uint32_t category);
    void WearMatchingClothes(uint32_t category, const Key &skinTone);
    void WearSomeClothes(uint32_t category, const Key &skinTone);
    void WearBuyersHair(uint32_t category);
};

static_assert(sizeof(cTSWinProcJewelryPurchaseDialog) == cTSWinProcJewelryPurchaseDialog::kSize, "size");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mMannequin) == 0x10, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mJewelryGrid) == 0x18, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mCartGrid) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mBin) == 0x20, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mVacationBin) == 0x24, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mOutfit) == 0x28, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mBuyerOutfit) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mStockMeter) == 0x30, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mCountFormat) == 0x34, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mTotalFormat) == 0x54, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mBusy) == 0x74, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mProperties) == 0x78, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mGridButton) == 0x9c, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mForShop) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mSpecies) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mAges) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mGenders) == 0xac, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mFunds) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mFamilyJewelry) == 0xb4, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mCart) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mClothesStale) == 0xc0, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mStock) == 0xc4, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mStockLimit) == 0xc8, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mBuyerHair) == 0xcc, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mTab) == 0xdc, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mGoodsKind) == 0xe0, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mState) == 0xe4, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mTarget) == 0xe8, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mBins) == 0xec, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mCategory) == 0xf4, "layout");
static_assert(offsetof(cTSWinProcJewelryPurchaseDialog, mPreviousCategory) == 0xf8, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcJewelryPurchaseDialog_Constructor; // 0x70109e
extern "C" const uint8_t cTSWinProcJewelryPurchaseDialog_Destructor;  // 0x70127e

extern "C" const OwnedVTable ts2_cTSWinProcJewelryPurchaseDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcJewelryPurchaseDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcJewelryPurchaseDialog_object_vftable;
inline const void *cTSWinProcJewelryPurchaseDialog::OwnVTable()
{
    return &ts2_cTSWinProcJewelryPurchaseDialog_vftable;
}
inline const void *cTSWinProcJewelryPurchaseDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcJewelryPurchaseDialog_face_vftable;
}
inline const void *cTSWinProcJewelryPurchaseDialog::OwnObjectVTable()
{
    return &ts2_cTSWinProcJewelryPurchaseDialog_object_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcJewelryAspirationDialogs.cpp): each runs the member qualified; the calls
// inside stay virtual, as the original's.
struct cTSWinProcJewelryPurchaseDialogAdapters {
    using Self = cTSWinProcJewelryPurchaseDialog;
    using Face = jewelry::cITSJewelryBuyer;
    using ObjectFace = cITSObjectDialog;
    using Key = cGZPersistResourceKey;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadWindow(Self *self);
    static bool __fastcall AcceptCart(Self *self);
    static bool __fastcall CancelCart(Self *self);
    static bool __fastcall AddToCart(Self *self, void *, jewelry::cITSWinProcJewelryGrid *grid);
    static bool __fastcall RemoveFromCart(Self *self);
    static bool __fastcall ChangeMannequin(Self *self);
    static bool __fastcall ShowGrid(Self *self, void *, uint32_t windowId);
    static void __fastcall RefreshMannequin(Self *self);
    static void __fastcall UpdateControls(Self *self);
    static void __fastcall RefillGrid(Self *self);
    static int32_t __fastcall GetUnitPrice(Face *face);
    static bool __fastcall IsInCart(Face *face, void *, const Key *key);
    static bool __fastcall IsOwned(Face *face, void *, const Key *key);
    static void __fastcall OnSelectionChanged(Face *face);
    static uint32_t __fastcall GetAgeCode(Face *face);
    static uint32_t __fastcall GetGenderCode(Face *face);
    static Face::BinSet *__fastcall GetBins(Face *face, void *, Face::BinSet *out);
    static void __fastcall SetTarget(ObjectFace *face, void *, cTSObject *target);
    static void __fastcall Bind(ObjectFace *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(ObjectFace *face);
    static void __fastcall Accept(ObjectFace *face);
    static void __fastcall MarkClosed(ObjectFace *face);
    static cRZString *__fastcall GetName(ObjectFace *face);
    // The helpers.
    static void __fastcall AttachFace(Self *self); // 0x7045c8 eax-ignored: 0x7014cf, the only caller, drops it
    static void __fastcall SelectCategory(Self *self, void *, uint32_t button);
    static void __fastcall BuyForFamily(Self *self);
    static void __fastcall BuyForShop(Self *self);
    static void __fastcall SelectBins(Self *self);
    static void __fastcall RefillJewelryGrid(Self *self);
    static void __fastcall UpdateStockMeter(Self *self);
    static bool __fastcall HasJewelry(Self *self, void *, uint32_t ages, uint32_t genders);
    static void __fastcall LoadShopCart(Self *self);
    static int32_t __fastcall GetCartTotal(Self *self);
    static void __fastcall LoadBins(Self *self);
    static void __fastcall UpdateCategoryButtons(Self *self);
};
