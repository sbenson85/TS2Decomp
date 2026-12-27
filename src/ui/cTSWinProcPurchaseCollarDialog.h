#pragma once
#include "cas/CASFragmentFilters.h"
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSUISimpleThumbnail.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcCollarGrid.h"
#include "ui/cTSWinProcJewelryPurchaseDialog.h" // the shopping cart and the stock meter

#include <cstddef>
#include <cstdint>

namespace nTSCASCore {
class cITSSkinCatalog;
}

// cTSCollarFragmentFilter (0x50 bytes, vtable 0xdf0374): of the catalog's fragments, the collars that can be bought.
class cTSCollarFragmentFilter : public nTSCASCore::cTSMeshOverlayFragmentFilter {
public:
    static constexpr uint32_t kOriginalVTable = 0xdf0374;
    static constexpr uint32_t kCollarSubtype = 5; // of a mesh overlay

    static const void *OwnVTable();

    cTSCollarFragmentFilter(); // 0x6f9cd5
    // slot 3, 0x6fa298: a pet's overlay that is not hidden, is a collar and is not a reward still to be unlocked.
    bool Accept(cIGZUnknown *fragment) override;

    nTSCASCore::cITSSkinCatalog *const mCatalog; // +0x4c
};
static_assert(sizeof(cTSCollarFragmentFilter) == 0x50 && offsetof(cTSCollarFragmentFilter, mCatalog) == 0x4c, "layout");

// cITSWinProcPurchaseCollarDialog (iid 0xb1673d12): nothing beyond cIGZUnknown.
class cITSWinProcPurchaseCollarDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xb1673d12;
};

// cTSWinProcPurchaseCollarDialog (0xcc bytes; RVAs 1.18.0.187): the dialog in which collars are bought, for a family's pets
// or as an owned shop's stock. It shows one of two grids: the collars there are for a species, and those in the cart.
//   +0x00 cTSWinProcBaseObjectDialog (vtable 0xdf02ac, 31 slots; +0x0c cITSObjectDialog 0xdf032c, 13 slots)
//   +0x20 cITSWinProcPurchaseCollarDialog (vtable 0xdf0364, 3 slots)
class cTSWinProcPurchaseCollarDialog : public cTSWinProcBaseObjectDialog, public cITSWinProcPurchaseCollarDialog {
public:
    static constexpr uint32_t kSize = 0xcc;
    static constexpr uint32_t kOriginalVTable = 0xdf02ac;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf032c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf0364;

    static constexpr uint32_t kScriptInstance = 0xfeeda009;

    enum Species : uint32_t { kLargeDogs = 0, kSmallDogs = 1, kCats = 2, kSpeciesCount = 3 };
    enum Page : uint32_t { kCollarsPage = 0, kCartPage = 1 };

    enum Control : uint32_t {
        kPicture = 0xd002,
        kPictureMask = 0xd001,
        kCollarsPageWindow = 0x0ccd0000,
        kCartPageWindow = 0x0ccd0001,
        kCollarGridWindow = 0x100000a3,
        kCartGridWindow = 0x100000a4,
        kStockText = 0x507f4b5e,
        kStockMeterWindow = 0x507f4b5f,
        kRemoveButton = 0x6ccdf7d7,
        kCollarsPageButton = 0x8ccd0000,
        kCartPageButton = 0x8ccd0001,
        kTotalText = 0xaccdf819, // the captions of this and the next are the formats of what goes in
        kCountText = 0xcccdf42d,
        kLargeDogsButton = 0xecc70000,
        kSmallDogsButton = 0xecc70001,
        kCatsButton = 0xecc70002,
        kAddButton = 0xeccdf663,
    };

    static constexpr uint32_t kBoughtArgument = 0; // of the target: how many were bought

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcPurchaseCollarDialog *__cdecl Create(); // 0x6f9fe4: a new dialog's +0x20 face, not counted

    cTSWinProcPurchaseCollarDialog();                    // 0x6f9d0e: with a family's cart
    ~cTSWinProcPurchaseCollarDialog() noexcept override; // 0x6f9e00 (deleting: 0x6f9f35)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6fa5c5
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x6f9fc2: another collar was selected.
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6fab84: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6faec6: detached

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x6fa02a
    bool OnCommandId(uint32_t id) override;                           // slot 26, 0x6fa3cc
    bool OnCommandA() override;                                       // slot 27, 0x6fa4d0: buys what is in the cart

    // cITSObjectDialog
    // slot 6, 0x6fa621: `object` is the frame of the tree that opened the dialog; its locals say for whom and at what
    // price. Throws 0x7c when it has too few.
    void Bind(cITSObjectHandle *object, const void *parameters) override;

    bool CanAddSelected();             // 0x6f9f57
    bool CanRemoveSelected() const;    // 0x6f9fa4
    void ReadCollars();                // 0x6fa030: all that can be bought, by species
    void SetUpCart();                  // 0x6fa1f7
    bool HasStockLimit() const { return mStockLimit > 0; } // 0x6fa37e
    void AddSelected();                // 0x6fa389
    void ShowSpecies(uint32_t species); // 0x6fa471
    void ShowPage(uint32_t page);      // 0x6fa4af
    void RemoveSelected();             // 0x6fa507
    void OnCollarSelected();           // 0x6fa5b5
    void UpdateButtons();              // 0x6fa802
    void ReadCart();                   // 0x6fa8a7
    void Refresh();                    // 0x6fa978
    void ShowSelected();               // 0x6fa9f7: in the picture
    void ShowTexts();                  // 0x6faa1b
    void ShowStock();                  // 0x6fab05
    void SwitchPageButtons();          // 0x6fab4d

    cRZAutoRefCount<cTSWinProcCollarGrid> mCollarGrid;   // +0x24
    cRZAutoRefCount<cTSWinProcCollarGrid> mCartGrid;     // +0x28
    cRZAutoRefCount<ifaces::cIGZWin> mCountText;         // +0x2c
    cRZString mCountFormat;                              // +0x30
    cRZAutoRefCount<ifaces::cIGZWin> mTotalText;         // +0x50
    cRZString mTotalFormat;                              // +0x54
    cRZAutoRefCount<jewelry::cIProgressBar> mStockMeter; // +0x74
    cRZAutoRefCount<ifaces::cIGZWin> mStockText;         // +0x78
    cTSUISimpleThumbnail mPicture;                       // +0x7c
    uint32_t mPage = kCollarsPage;                       // +0x88
    CollarVector mCollars[kSpeciesCount];                // +0x8c
    CollarVector mInCart;                                // +0xb0
    uint32_t mSpecies = kLargeDogs;                      // +0xbc
    cRZAutoRefCount<jewelry::cITSShoppingCart> mCart;    // +0xc0
    int32_t mStockLimit = 0;                             // +0xc4: what the meter goes up to; 0 for a family
    int32_t mStock = 0;                                  // +0xc8: how many a shop can take now

private:
    void ReadLocals(cITSObjectHandle *stackFrame, const void *parameters);
    void SetUpGrids();
    void SetUpTexts();
    void SetUpStockMeter();
    cRZAutoRefCount<cTSWinProcCollarGrid> NewGrid(uint32_t windowId);
};
static_assert(sizeof(cTSWinProcPurchaseCollarDialog) == cTSWinProcPurchaseCollarDialog::kSize, "size");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mCollarGrid) == 0x24, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mCartGrid) == 0x28, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mCountText) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mCountFormat) == 0x30, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mTotalText) == 0x50, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mTotalFormat) == 0x54, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mStockMeter) == 0x74, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mStockText) == 0x78, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mPicture) == 0x7c, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mPage) == 0x88, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mCollars) == 0x8c, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mInCart) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mSpecies) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mCart) == 0xc0, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mStockLimit) == 0xc4, "layout");
static_assert(offsetof(cTSWinProcPurchaseCollarDialog, mStock) == 0xc8, "layout");

extern "C" const uint8_t cTSCollarFragmentFilter_Constructor;        // 0x6f9cd5
extern "C" const uint8_t cTSWinProcPurchaseCollarDialog_Constructor; // 0x6f9d0e
extern "C" const uint8_t cTSWinProcPurchaseCollarDialog_Destructor;  // 0x6f9e00
extern "C" const OwnedVTable ts2_cTSCollarFragmentFilter_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPurchaseCollarDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPurchaseCollarDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPurchaseCollarDialog_face_vftable;
inline const void *cTSCollarFragmentFilter::OwnVTable() { return &ts2_cTSCollarFragmentFilter_vftable; }
inline const void *cTSWinProcPurchaseCollarDialog::OwnVTable() { return &ts2_cTSWinProcPurchaseCollarDialog_vftable; }
inline const void *cTSWinProcPurchaseCollarDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcPurchaseCollarDialog_objectdialog_vftable;
}
inline const void *cTSWinProcPurchaseCollarDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcPurchaseCollarDialog_face_vftable;
}

struct cTSCollarFragmentFilterAdapters {
    using Self = cTSCollarFragmentFilter;
    static bool __fastcall Accept(Self *self, void *, cIGZUnknown *fragment);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags); // 0x6f9f16
};

struct cTSWinProcPurchaseCollarDialogAdapters {
    using Self = cTSWinProcPurchaseCollarDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static bool __fastcall OnCommandId(Self *self, void *, uint32_t id);
    static bool __fastcall OnCommandA(Self *self);
    static void __fastcall Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall CanAddSelected(Self *self);
    static bool __fastcall CanRemoveSelected(Self *self);
    static void __fastcall ReadCollars(Self *self);
    static void __fastcall SetUpCart(Self *self);
    static bool __fastcall HasStockLimit(Self *self);
    static void __fastcall AddSelected(Self *self);
    static void __fastcall ShowSpecies(Self *self, void *, uint32_t species);
    static void __fastcall ShowPage(Self *self, void *, uint32_t page);
    static void __fastcall RemoveSelected(Self *self);
    static void __fastcall OnCollarSelected(Self *self);
    static void __fastcall UpdateButtons(Self *self);
    static void __fastcall ReadCart(Self *self);
    static void __fastcall Refresh(Self *self);
    static void __fastcall ShowSelected(Self *self);
    static void __fastcall ShowTexts(Self *self);
    static void __fastcall ShowStock(Self *self);
    static void __fastcall SwitchPageButtons(Self *self);
};
