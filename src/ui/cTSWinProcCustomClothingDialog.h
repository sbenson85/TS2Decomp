#pragma once
#include "game/owned.h"
#include "gz/cIGZWinBtn.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/ClothingDialogShared.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <set>
#include <vector>

class cTSObject;
namespace ifaces {
class cTSTreeStackElem;
}

// The custom clothing dialog's own interface (cITSWinProcCustomClothingDialog, iid 0xf3ea4f53, 7 slots).
class cITSWinProcCustomClothingDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xf3ea4f53;

    virtual bool IsOwned(const cGZPersistResourceKey *key) = 0; // slot 3: by the sim's family
    virtual nTSCASCore::cITSSimOutfitData *GetOutfit() = 0;     // slot 4
    virtual void SelectionChanged(bool forgetOtherParts) = 0;   // slot 5: does nothing (cITSWinProcSewClothingDialog's 7)
    virtual cITSObjectDialog *AsObjectDialog() = 0;             // slot 6
};

// cTSWinProcCustomClothingDialog (0x164 bytes; RVAs 1.18.0.187): the sewing machine's own design: an outfit in three
// pieces, for each of which one of six fabrics is chosen from two pages of three swatches. Accepted, the outfit becomes
// a new skin in the package of sewn outfits, and its key goes into the target's arguments.
//   +0x00 cRZWinProc4 (game vtable 0xdf266c, 31 slots)
//   +0x08 cITSWinProcCustomClothingDialog (game vtable 0xdf26ec, 7 slots)
//   +0x0c cITSObjectDialog (game vtable 0xdf270c, 13 slots)
//
// A real class: the constructor, the destructor and every slot body of its own are hooked to ours. The bodies folded
// with other classes' (OnCommand 0x62d007, slot 26, GetOutfit, SelectionChanged, AsObjectDialog, GetState, GetTarget,
// the two nops) are ours in our tables and are not hooked.
class cTSWinProcCustomClothingDialog : public cRZWinProc4,
                                       public cITSWinProcCustomClothingDialog,
                                       public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x164;
    static constexpr uint32_t kOriginalVTable = 0xdf266c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf26ec;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf270c;

    static constexpr uint32_t kScriptInstance = 0x0bb40018;

    static constexpr uint32_t kButtonAccept = 0x6cc7318b;
    static constexpr uint32_t kButtonCancel = 0x6cc73195;
    static constexpr uint32_t kPieceCount = 3;
    static constexpr uint32_t kSwatchesPerPage = 3;
    static constexpr uint32_t kSwatchesPerPiece = 6;
    // The buttons that turn a piece's page back and on: kFirstPageButton + 2 * piece, and the one after it.
    static constexpr uint32_t kFirstPageButton = 0x4004;

    // The radio button of a swatch: 0x1a, 0x2a and 0x3a for the first piece, 0x1b ... for the second, 0x1c ... the third.
    static constexpr uint32_t SwatchButton(uint32_t piece, uint32_t place) { return (place + 1) * 0x10 + 0xa + piece; }

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();

    cTSWinProcCustomClothingDialog();                    // 0x71269e
    ~cTSWinProcCustomClothingDialog() noexcept override; // 0x7128cd (deleting destructor 0x7129c3)

    cTSWinProcCustomClothingDialog(const cTSWinProcCustomClothingDialog &) = delete;
    cTSWinProcCustomClothingDialog &operator=(const cTSWinProcCustomClothingDialog &) = delete;

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7137c3
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7129fc
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x71473f: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x714ae4: lets go of it
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13 (folded 0x62d007)

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x7147bc
    // Answers false (folded 0x1474b0): the dialogs with sliders hear them in this slot, and this one has none.
    virtual bool UnidentifiedSlot26(uint32_t, uint32_t) { return false; }
    virtual bool LoadWindows();                 // slot 27, 0x712ecb: true when the window took this as its procedure
    virtual bool AcceptChanges();               // slot 28, 0x7134ac: sews the outfit; closes with 1
    virtual bool CancelChanges();               // slot 29, 0x713485: closes with 0
    virtual bool SelectSwatch(uint32_t button); // slot 30, 0x7134d8: false when it is no swatch's button

    // cITSWinProcCustomClothingDialog (+8)
    bool IsOwned(const clothing::Key *key) override { return mOwned.count(*key) != 0; } // slot 3, 0x712ba6
    clothing::Outfit *GetOutfit() override { return mOutfit.Get(); }                    // slot 4 (folded)
    void SelectionChanged(bool) override {}                                             // slot 5 (folded)
    cITSObjectDialog *AsObjectDialog() override { return this; }                        // slot 6 (folded 0x1f9910)

    // cITSObjectDialog (+0xc)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x71382a
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x714008: the age and gender to sew for
    uint32_t GetState() override { return mState; }                       // slot 7 (folded)
    bool Show() override;                                                 // slot 8, 0x714333: runs the dialog modally
    void Accept() override;                                               // slot 9, 0x7129e5: closed, nothing sewn
    void MarkClosed() override { mState = kClosed; }                      // slot 10, 0x71381f
    cRZString &GetName() override;                                        // slot 11, 0x712a63: an empty static
    cTSObject *GetTarget() override { return mTarget; }                   // slot 12 (folded)

    static constexpr uint32_t kSwatchImage = 0;
    static constexpr uint32_t kPatternImage = 0x2c;
    // 0x712abd: the UI image of one of the eighteen fabrics, or with kPatternImage of the whole outfit in outline (`swatch`
    // is not used then); 0 for no such age.
    uint32_t Image(uint32_t swatch, uint32_t kind);
    void ShowSwatches(uint32_t piece, uint32_t firstSwatch); // 0x7135c5: three of the eighteen in the piece's strip
    void TurnPage(uint32_t button);          // 0x712d5a: one of the page buttons
    void UpdateSwatchButtons(uint32_t piece, bool secondPage); // 0x71448e: the choice shown if it is on the page
    // 0x712bc1: the material of a piece (1 to 3) in a fabric (1 to 6), in mMaterialName; "" for no such age.
    const char *MaterialName(uint32_t pieceNumber, uint32_t fabricNumber);
    void SewOutfit();                        // 0x71383e

    using KeyList = std::list<clothing::Key>;

    cRZAutoRefCount<cITSWinSimView> mSimView;          // +0x10: never set; the dialog has no view of the sim
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;          // +0x14
    cRZAutoRefCount<clothing::Outfit> mOutfit;         // +0x18
    cRZAutoRefCount<clothing::Outfit> mSimOutfit;      // +0x1c: never set
    cRZString mTotalFormat;                            // +0x20: not used
    bool mBusy = false;                                // +0x40: Show is running
    uint32_t mCategory = nTSCASCore::kCategoryCasual1; // +0x44
    uint32_t mPart = 0; // +0x48. DEVIATION(init): 0x71269e leaves it unset; Bind sets it before anything reads it
    bool mHasSeparates = false;                        // +0x4c
    cTSUIPropertyTable mProperties;                    // +0x50: not used
    KeyList mSelectedTops;                             // +0x74: these three not used
    KeyList mSelectedBottoms;                          // +0x7c
    KeyList mSelectedBodies;                           // +0x84
    // +0x8c. Written by Bind (0x714008) alone and never read. DEVIATION(init): 0x71269e leaves it unset
    uint32_t mUnidentified8c = 0;
    bool mIsPlan = false;                              // +0x90: nothing sets it
    uint32_t mSpecies = 0; // +0x94. DEVIATION(init): 0x71269e leaves these three unset; Bind sets them
    uint32_t mAge = 0;                                 // +0x98: to sew for
    uint32_t mGender = 0;                              // +0x9c
    int32_t mFunds = 0;                                // +0xa0
    std::set<clothing::Key, clothing::KeyLess> mOwned; // +0xa4: by the sim's family
    bool mUnidentifiedAc = true;                       // +0xac: UNKNOWN; never read (mRebuildSim in the other dialogs)
    int32_t mStockLeft = 0;                            // +0xb0: of a plan; not used
    int32_t mStockMax = 0;                             // +0xb4
    clothing::Key mUnidentifiedB8{};                   // +0xb8: UNKNOWN; these two are never read
    clothing::Key mUnidentifiedC8{};                   // +0xc8
    cITSFamily *mFamily = nullptr; // +0xd8: not counted. DEVIATION(init): 0x71269e leaves it unset
    std::vector<cRZAutoRefCount<cIGZWinBtn>> mSwatchButtons[kPieceCount]; // +0xdc: of each piece
    uint32_t mSelectedButton[kPieceCount] = {SwatchButton(0, 0), SwatchButton(1, 0), SwatchButton(2, 0)}; // +0x100
    uint32_t mCurrentPiece = 1;                        // +0x10c: 1 to 3, whose fabric was chosen last
    uint32_t mSelectedSwatch[kPieceCount] = {};        // +0x110: 0 to 5
    uint32_t mState = kIdle;                           // +0x11c
    cTSObject *mTarget = nullptr;                      // +0x120
    cIGZUnknown *mBoundObject = nullptr;               // +0x124: not counted
    clothing::Key mUnidentified128{};                  // +0x128: UNKNOWN; never read
    cRZString mMaterialName;                           // +0x138: MaterialName's answer
    uint32_t mFirstSwatch[kPieceCount] = {};           // +0x158: of the page shown, 0 or 3

private:
    void ReadPlanParameters(ifaces::cTSTreeStackElem *frame, uint32_t firstLocal);
    void BindSim(cITSPerson *person);
    void CollectSwatchButtons();
    void ShowPattern();
    void PressSwatch(uint32_t button);
    void SetMaterials(nTSCASCore::cTSSkinEntry &skin, nTSCASCore::cITSSkinEntry *pattern);
    clothing::Key KeyOfDesign(const clothing::Key &pattern) const;
    bool SaveOutfit(nTSCASCore::cTSSkinEntry &skin);
};

static_assert(sizeof(cTSWinProcCustomClothingDialog) == cTSWinProcCustomClothingDialog::kSize, "size");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mSimView) == 0x10, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mWindow) == 0x14, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mOutfit) == 0x18, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mSimOutfit) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mTotalFormat) == 0x20, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mBusy) == 0x40, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mCategory) == 0x44, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mPart) == 0x48, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mHasSeparates) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mProperties) == 0x50, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mSelectedTops) == 0x74, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mSelectedBottoms) == 0x7c, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mSelectedBodies) == 0x84, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mUnidentified8c) == 0x8c, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mIsPlan) == 0x90, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mSpecies) == 0x94, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mAge) == 0x98, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mGender) == 0x9c, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mFunds) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mOwned) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mUnidentifiedAc) == 0xac, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mStockLeft) == 0xb0, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mStockMax) == 0xb4, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mUnidentifiedB8) == 0xb8, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mUnidentifiedC8) == 0xc8, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mFamily) == 0xd8, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mSwatchButtons) == 0xdc, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mSelectedButton) == 0x100, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mCurrentPiece) == 0x10c, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mSelectedSwatch) == 0x110, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mState) == 0x11c, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mTarget) == 0x120, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mBoundObject) == 0x124, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mUnidentified128) == 0x128, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mMaterialName) == 0x138, "layout");
static_assert(offsetof(cTSWinProcCustomClothingDialog, mFirstSwatch) == 0x158, "layout");

extern "C" const uint8_t cTSWinProcCustomClothingDialog_Constructor; // 0x71269e
extern "C" const uint8_t cTSWinProcCustomClothingDialog_Destructor;  // 0x7128cd

extern "C" const OwnedVTable ts2_cTSWinProcCustomClothingDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomClothingDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomClothingDialog_objectdialog_vftable;
inline const void *cTSWinProcCustomClothingDialog::OwnVTable() { return &ts2_cTSWinProcCustomClothingDialog_vftable; }
inline const void *cTSWinProcCustomClothingDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcCustomClothingDialog_face_vftable;
}
inline const void *cTSWinProcCustomClothingDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcCustomClothingDialog_objectdialog_vftable;
}

// 0x712a1d (__cdecl): a new custom clothing dialog; the caller gets no reference.
cITSWinProcCustomClothingDialog *__cdecl CreateCustomClothingDialog();

// The game's RVAs (src/hook/tables/cTSWinProcSewingDialogs.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcCustomClothingDialogAdapters {
    using Self = cTSWinProcCustomClothingDialog;
    using Face = cITSWinProcCustomClothingDialog;
    using ObjectFace = cITSObjectDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadWindows(Self *self);
    static bool __fastcall AcceptChanges(Self *self);
    static bool __fastcall CancelChanges(Self *self);
    static bool __fastcall SelectSwatch(Self *self, void *, uint32_t button);
    static bool __fastcall IsOwned(Face *face, void *, const clothing::Key *key);
    static void __fastcall SetTarget(ObjectFace *face, void *, cTSObject *target);
    static void __fastcall Bind(ObjectFace *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(ObjectFace *face);
    static void __fastcall Accept(ObjectFace *face);
    static void __fastcall MarkClosed(ObjectFace *face);
    static cRZString *__fastcall GetName(ObjectFace *face);
    static uint32_t __fastcall Image(Self *self, void *, uint32_t swatch, uint32_t kind);
    static void __fastcall ShowSwatches(Self *self, void *, uint32_t piece, uint32_t firstSwatch);
    static void __fastcall TurnPage(Self *self, void *, uint32_t button);
    static void __fastcall UpdateSwatchButtons(Self *self, void *, bool secondPage, uint32_t pieceNumber);
    static const char *__fastcall MaterialName(Self *self, void *, uint32_t pieceNumber, uint32_t fabricNumber);
    static void __fastcall SewOutfit(Self *self);
};
