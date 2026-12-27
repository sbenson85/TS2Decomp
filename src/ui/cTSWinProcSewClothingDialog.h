#pragma once
#include "game/owned.h"
#include "rz/cRZString.h"
#include "ui/ClothingDialogShared.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcSewClothingGrid.h"
#include "ui/cTSWinProcSewClothingThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <set>

class cIGZWinProcHost;
class cTSObject;
namespace ifaces {
class cTSTreeStackElem;
}

// cTSWinProcSewClothingDialog (0xdc bytes; RVAs 1.18.0.187): the sewing machine's choice of a piece of clothing to make:
// a grid of what can be sewn and a view of the sim trying it on. The clothing shop's cTSWinProcClothingPurchaseDialog
// without the shopping cart: the skin chosen goes into the target's arguments, for the machine's script to make.
//   +0x00 cRZWinProc4 (game vtable 0xdf234c, 37 slots)
//   +0x08 cITSWinProcSewClothingDialog (game vtable 0xdf23e4, 9 slots)
//   +0x0c cITSObjectDialog (game vtable 0xdf240c, 13 slots)
//
// A real class: the constructor, the destructor and every slot body of its own are hooked to ours. The bodies folded
// with other classes' (OnCommand 0x62d007, slot 26, EnableAccept 0x6d0869, GetOutfit, GetCategory, GetPrice,
// AsObjectDialog, GetState, GetTarget, the two nops) are ours in our tables and are not hooked.
class cTSWinProcSewClothingDialog : public cRZWinProc4, public cITSWinProcSewClothingDialog, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0xdc;
    static constexpr uint32_t kOriginalVTable = 0xdf234c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf23e4;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf240c;

    static constexpr uint32_t kScriptInstance = 0x0bb40009;

    static constexpr uint32_t kButtonAccept = 0x6cc7318b;
    static constexpr uint32_t kButtonCancel = 0x6cc73195;
    static constexpr uint32_t kFirstAgeButton = 0x200; // toddler, child, teen, adult, elder, young adult
    static constexpr uint32_t kFirstGenderButton = 0x400;
    static constexpr uint32_t kButtonTops = 0xecc70000;
    static constexpr uint32_t kButtonBottoms = 0xecc70001;
    static constexpr uint32_t kButtonBodies = 0xecc70002;
    static constexpr uint32_t kTabClothes = 0x8ccd0000;
    static constexpr uint32_t kGridWindow = 0xeccdf759;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();

    cTSWinProcSewClothingDialog();                    // 0x70fa3a
    ~cTSWinProcSewClothingDialog() noexcept override; // 0x70fc79 (deleting destructor 0x70fe1e)

    cTSWinProcSewClothingDialog(const cTSWinProcSewClothingDialog &) = delete;
    cTSWinProcSewClothingDialog &operator=(const cTSWinProcSewClothingDialog &) = delete;

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x710b2d
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x711da2: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x71265a: lets go of it
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x62d007)

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x7122f3
    // Answers false (folded 0x1474b0): the dialogs with sliders hear them in this slot, and this one has none.
    virtual bool UnidentifiedSlot26(uint32_t, uint32_t) { return false; }
    virtual bool LoadWindows();              // slot 27, 0x7108a7: true when the window took this as its procedure
    virtual bool AcceptChanges();            // slot 28, 0x710998: the choice handed on; closes with 1
    virtual bool CancelChanges();            // slot 29, 0x710971: closes with 0
    virtual bool AgeOrGenderChanged();       // slot 30, 0x7109c4
    virtual bool ShowTab(uint32_t host);     // slot 31, 0x7118e5: the grid's window
    virtual void EnableAccept(bool enabled); // slot 32 (folded 0x6d0869)
    virtual cGZPersistResourceKey PickDefaultKey(uint32_t part); // slot 33, 0x710407: worn while no such part is selected
    virtual void Dress(uint32_t part);       // slot 34, 0x70fe98
    virtual void UpdateControls();           // slot 35, 0x711a0a
    virtual void LayoutGrid();               // slot 36, 0x711917

    // cITSWinProcSewClothingDialog (+8)
    clothing::Outfit *GetOutfit() override { return mOutfit.Get(); } // slot 3 (folded)
    uint32_t GetCategory() override { return mCategory; }            // slot 4 (folded)
    int32_t GetPrice() override { return mPrice; }                   // slot 5 (folded)
    bool IsOwned(const clothing::Key *key) override { return mOwned.count(*key) != 0; } // slot 6, 0x710885
    void SelectionChanged(bool forgetOtherParts) override;           // slot 7, 0x710c29
    cITSObjectDialog *AsObjectDialog() override { return this; }     // slot 8 (folded 0x1f9910)

    // cITSObjectDialog (+0xc)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x711059
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x71118d: the sim, its outfit
    uint32_t GetState() override { return mState; }                       // slot 7 (folded)
    bool Show() override;                                                 // slot 8, 0x711766: runs the dialog modally
    void Accept() override;                                               // slot 9, 0x70fe81: closed, nothing chosen
    void MarkClosed() override { mState = kClosed; }                      // slot 10, 0x71104e
    cRZString &GetName() override;                                        // slot 11, 0x71082b: an empty static
    cTSObject *GetTarget() override { return mTarget; }                   // slot 12 (folded)

    bool StoreChoice();   // 0x71106d: the selected skin's key into the target's arguments; true
    bool FindServoHair(); // 0x710707: hair for a Servo, any that fits, into mHair

    using KeyList = std::list<clothing::Key>;

    cRZAutoRefCount<cITSWinSimView> mSimView;           // +0x10
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;           // +0x14
    cRZAutoRefCount<cITSWinProcSewClothingGrid> mGrid;  // +0x18
    cRZAutoRefCount<clothing::Outfit> mOutfit;          // +0x1c: what is tried on
    cRZAutoRefCount<clothing::Outfit> mSimOutfit;       // +0x20: a copy of the sim's
    cRZString mTotalFormat;                             // +0x24: the caption the total goes in
    bool mBusy = false;                                 // +0x44: Show is running
    uint32_t mCategory = nTSCASCore::kCategoryCasual1;  // +0x48
    uint32_t mPart = 0; // +0x4c. DEVIATION(init): 0x70fa3a leaves it unset; Bind sets it before anything reads it
    bool mHasSeparates = false;                         // +0x50: always; everything sewn is a whole-body outfit
    cTSUIPropertyTable mProperties;                     // +0x54
    KeyList mSelectedTops;                              // +0x78
    KeyList mSelectedBottoms;                           // +0x80
    KeyList mSelectedBodies;                            // +0x88
    uint32_t mTab = kTabClothes;                        // +0x90
    bool mIsPlan = false;                               // +0x94: nothing sets it; the shop's dialog does for its rack
    uint32_t mSpecies = 0; // +0x98. DEVIATION(init): 0x70fa3a leaves these three unset; Bind sets them
    uint32_t mAges = 0;                                 // +0x9c
    uint32_t mGenders = 0;                              // +0xa0
    int32_t mFunds = 0;                                 // +0xa4
    std::set<clothing::Key, clothing::KeyLess> mOwned;  // +0xa8: by the sim's family
    bool mRebuildSim = true;                            // +0xb0: the sim in the view is of another age or gender
    int32_t mStockLeft = 0;                             // +0xb4: of a plan; not used
    int32_t mStockMax = 0;                              // +0xb8
    clothing::Key mHair{};                              // +0xbc: what the sim wears
    int32_t mPrice = 1;                                 // +0xcc
    uint32_t mState = kIdle;                            // +0xd0
    cTSObject *mTarget = nullptr;                       // +0xd4
    cIGZUnknown *mBoundObject = nullptr;                // +0xd8: not counted

private:
    KeyList &SelectedOfPart(uint32_t part);
    int32_t ReadPlanParameters(ifaces::cTSTreeStackElem *frame, uint32_t firstLocal);
    void BindSim(cITSPerson *person);
    void SetUpSimView();
    void SetUpGrid(cIGZWinProcHost *host);
    bool GridHasKeys(uint32_t parts);
    void TryOnHair();
    void TryOnPart(uint32_t part, bool select);
    void UpdatePartButtons();
    void UpdateSimButtons();
    void UpdateTotal(int32_t total);
};

static_assert(sizeof(cTSWinProcSewClothingDialog) == cTSWinProcSewClothingDialog::kSize, "size");
static_assert(offsetof(cTSWinProcSewClothingDialog, mSimView) == 0x10, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mGrid) == 0x18, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mOutfit) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mSimOutfit) == 0x20, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mTotalFormat) == 0x24, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mBusy) == 0x44, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mCategory) == 0x48, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mPart) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mHasSeparates) == 0x50, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mProperties) == 0x54, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mSelectedTops) == 0x78, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mSelectedBottoms) == 0x80, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mSelectedBodies) == 0x88, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mTab) == 0x90, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mIsPlan) == 0x94, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mSpecies) == 0x98, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mAges) == 0x9c, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mGenders) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mFunds) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mOwned) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mRebuildSim) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mStockLeft) == 0xb4, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mStockMax) == 0xb8, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mHair) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mPrice) == 0xcc, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mState) == 0xd0, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mTarget) == 0xd4, "layout");
static_assert(offsetof(cTSWinProcSewClothingDialog, mBoundObject) == 0xd8, "layout");

extern "C" const uint8_t cTSWinProcSewClothingDialog_Constructor; // 0x70fa3a
extern "C" const uint8_t cTSWinProcSewClothingDialog_Destructor;  // 0x70fc79

extern "C" const OwnedVTable ts2_cTSWinProcSewClothingDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSewClothingDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSewClothingDialog_objectdialog_vftable;
inline const void *cTSWinProcSewClothingDialog::OwnVTable() { return &ts2_cTSWinProcSewClothingDialog_vftable; }
inline const void *cTSWinProcSewClothingDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcSewClothingDialog_face_vftable;
}
inline const void *cTSWinProcSewClothingDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcSewClothingDialog_objectdialog_vftable;
}

// 0x7106c1 (__cdecl): a new sewing dialog; the caller gets no reference.
cITSWinProcSewClothingDialog *__cdecl CreateSewClothingDialog();

// The game's RVAs (src/hook/tables/cTSWinProcSewingDialogs.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcSewClothingDialogAdapters {
    using Self = cTSWinProcSewClothingDialog;
    using Face = cITSWinProcSewClothingDialog;
    using ObjectFace = cITSObjectDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadWindows(Self *self);
    static bool __fastcall AcceptChanges(Self *self);
    static bool __fastcall CancelChanges(Self *self);
    static bool __fastcall AgeOrGenderChanged(Self *self);
    static bool __fastcall ShowTab(Self *self, void *, uint32_t host);
    static clothing::Key *__fastcall PickDefaultKey(Self *self, void *, clothing::Key *out, uint32_t part);
    static void __fastcall Dress(Self *self, void *, uint32_t part);
    static void __fastcall UpdateControls(Self *self);
    static void __fastcall LayoutGrid(Self *self);
    static bool __fastcall IsOwned(Face *face, void *, const clothing::Key *key);
    static void __fastcall SelectionChanged(Face *face, void *, bool forgetOtherParts);
    static void __fastcall SetTarget(ObjectFace *face, void *, cTSObject *target);
    static void __fastcall Bind(ObjectFace *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(ObjectFace *face);
    static void __fastcall Accept(ObjectFace *face);
    static void __fastcall MarkClosed(ObjectFace *face);
    static cRZString *__fastcall GetName(ObjectFace *face);
    static bool __fastcall StoreChoice(Self *self);
    static bool __fastcall FindServoHair(Self *self);
};
