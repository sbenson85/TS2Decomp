#pragma once
#include "game/owned.h"
#include "ui/ClothingDialogShared.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinProcClothingTryOnGrid.h"
#include "ui/cTSWinProcClothingTryOnThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <set>

class cIGZWinProcHost;
class cTSObject;

// cTSWinProcClothingTryOnDialog (0x7c bytes; RVAs 1.18.0.187): the sim in front of the wardrobe picks what it wears of one
// category: a grid of tops, bottoms or whole-body outfits. The sim's own outfit is changed, in its try-on category, and
// saved when the player accepts.
//   +0x00 cRZWinProc4 (game vtable 0xdeda80, 33 slots)
//   +0x08 cITSWinProcClothingTryOnDialog (game vtable 0xdedb08, 8 slots)
//   +0x0c cITSObjectDialog (game vtable 0xdedb2c, 13 slots)
//
// Standalone shape: every instance comes from the COM factory 0x6d3fab, which is hooked.
class cTSWinProcClothingTryOnDialog : public cRZWinProc4, public cITSWinProcClothingTryOnDialog, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x7c;
    static constexpr uint32_t kOriginalVTable = 0xdeda80;
    static constexpr uint32_t kOriginalFaceVTable = 0xdedb08;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdedb2c;

    static constexpr uint32_t kScriptInstance = 0x8c159255;

    static constexpr uint32_t kButtonAccept = 0x6cc7318b;
    static constexpr uint32_t kButtonCancel = 0x6cc73195;
    static constexpr uint32_t kButtonTops = 0xecc70000;
    static constexpr uint32_t kButtonBottoms = 0xecc70001;
    static constexpr uint32_t kButtonBodies = 0xecc70002;
    static constexpr uint32_t kGridWindow = 0xeccdf759;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();
    static cITSWinProcClothingTryOnDialog *__cdecl Create(); // 0x6d3fab: a new dialog's +0x08 face, not counted

    cTSWinProcClothingTryOnDialog();                    // 0x6d3a89
    ~cTSWinProcClothingTryOnDialog() noexcept override; // 0x6d3c60 (deleting destructor 0x6d3dc7)

    cTSWinProcClothingTryOnDialog(const cTSWinProcClothingTryOnDialog &) = delete;
    cTSWinProcClothingTryOnDialog &operator=(const cTSWinProcClothingTryOnDialog &) = delete;

    // cIGZUnknown (all faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6d4270
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6d5656: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6d5bae: lets go of it
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x62d007)

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6d58de
    // Answers false (folded 0x1474b0): the dialogs with sliders hear them in this slot, and this one has none.
    virtual bool UnidentifiedSlot26(uint32_t, uint32_t) { return false; }
    virtual bool LoadWindows();              // slot 27, 0x6d4147: true when the window took this as its procedure
    virtual bool AcceptChanges();            // slot 28, 0x6d4235: the outfit saved; closes with 1
    virtual bool CancelChanges();            // slot 29, 0x6d4211: closes with 0
    virtual void EnableAccept(bool enabled); // slot 30, 0x6d3f8e
    virtual void UpdateControls();           // slot 31, 0x6d545c
    virtual void LayoutGrid();               // slot 32, 0x6d5379

    // cITSWinProcClothingTryOnDialog (+8)
    clothing::Outfit *GetOutfit() override { return mOutfit.Get(); } // slot 3 (folded)
    uint32_t GetCategory() override { return mCategory; }            // slot 4 (folded)
    bool IsOwned(const clothing::Key *key) override { return mOwned.count(*key) != 0; } // slot 5, 0x6d412f
    void SelectionChanged(bool forgetOtherParts) override;           // slot 6, 0x6d4632
    cITSObjectDialog *AsObjectDialog() override { return this; }     // slot 7 (folded)

    // cITSObjectDialog (+0xc)
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x6d4e43
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6d4e51: the sim, its outfit
    uint32_t GetState() override { return mState; }                       // slot 7 (folded)
    bool Show() override;                                                 // slot 8, 0x6d523e: runs the dialog modally
    void Accept() override;                                               // slot 9, 0x6d3e27: closed, nothing chosen
    void MarkClosed() override { mState = kClosed; }                      // slot 10 (folded 0x6d4e3b)
    cRZString &GetName() override;                                        // slot 11, 0x6d40d5: an empty static
    cTSObject *GetTarget() override { return mTarget; }                   // slot 12 (folded)

    using KeyList = std::list<clothing::Key>;

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                // +0x10
    cRZAutoRefCount<cITSWinProcClothingTryOnGrid> mGrid;     // +0x14
    cRZAutoRefCount<clothing::Outfit> mOutfit;               // +0x18: the sim's
    bool mBusy = false;                                      // +0x1c: Show is running
    uint32_t mCategory = nTSCASCore::kCategoryCasual1;       // +0x20: the one the sim changes
    uint32_t mPart = 0; // +0x24. DEVIATION(init): 0x6d3a89 leaves it unset; Bind sets it before anything reads it
    bool mHasSeparates = false;                              // +0x28: whether the category has tops and bottoms
    cTSUIPropertyTable mProperties;                          // +0x2c
    KeyList mSelectedTops;                                   // +0x50
    KeyList mSelectedBottoms;                                // +0x58
    KeyList mSelectedBodies;                                 // +0x60
    std::set<clothing::Key, clothing::KeyLess> mOwned;       // +0x68: by the sim's family
    uint32_t mState = kIdle;                                 // +0x70
    cTSObject *mTarget = nullptr;                            // +0x74
    cIGZUnknown *mBoundObject = nullptr;                     // +0x78: not counted

private:
    KeyList &SelectedOfPart(uint32_t part);
    void BindSim(cITSPerson *person);
    void SetUpGrid(cIGZWinProcHost *host);
    bool GridHasKeys(uint32_t part);
    void TryOnPart(uint32_t part);
};

static_assert(sizeof(cTSWinProcClothingTryOnDialog) == cTSWinProcClothingTryOnDialog::kSize, "size");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mGrid) == 0x14, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mOutfit) == 0x18, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mBusy) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mCategory) == 0x20, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mPart) == 0x24, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mHasSeparates) == 0x28, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mProperties) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mSelectedTops) == 0x50, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mSelectedBottoms) == 0x58, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mSelectedBodies) == 0x60, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mOwned) == 0x68, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mState) == 0x70, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mTarget) == 0x74, "layout");
static_assert(offsetof(cTSWinProcClothingTryOnDialog, mBoundObject) == 0x78, "layout");

extern "C" const uint8_t cTSWinProcClothingTryOnDialog_Constructor; // 0x6d3a89
extern "C" const uint8_t cTSWinProcClothingTryOnDialog_Destructor;  // 0x6d3c60

extern "C" const OwnedVTable ts2_cTSWinProcClothingTryOnDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingTryOnDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcClothingTryOnDialog_objectdialog_vftable;
inline const void *cTSWinProcClothingTryOnDialog::OwnVTable() { return &ts2_cTSWinProcClothingTryOnDialog_vftable; }
inline const void *cTSWinProcClothingTryOnDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcClothingTryOnDialog_face_vftable;
}
inline const void *cTSWinProcClothingTryOnDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcClothingTryOnDialog_objectdialog_vftable;
}
