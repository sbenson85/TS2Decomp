#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcGiveGiftCatalog.h"

#include <cstddef>
#include <cstdint>

class cITSInventory;
class cITSObject;

// cITSWinProcGiveGift (iid 0x3224fab9, 4 slots): the +8 face, which only hands out the object-dialog one.
class cITSWinProcGiveGift : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x3224fab9;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcGiveGift (0x48 bytes; RVAs 1.18.0.187): the modal dialog in which one Sim gives another things from their
// inventory. The player moves items between the giver's grid and the grid of the gifts; accepting asks a tree of the
// receiver's, with the gifts' total value, whether they are taken, and then moves them to the receiver's inventory.
//   +0x00 cRZWinProc4 (vtable 0xdf1030, 31 slots)
//   +0x08 cITSWinProcGiveGift (0xdf10b0, 4 slots)
//   +0x0c cITSObjectDialog (0xdf10c4, 13 slots)
//
// Standalone shape: every instance comes from the COM factory (Create), which is hooked, and makes the grids and their
// cells. Bodies the linker folded with other classes' are overridden here (docs/subsystems/ui-game.md).
class cTSWinProcGiveGift : public cRZWinProc4, public cITSWinProcGiveGift, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x48;
    static constexpr uint32_t kOriginalVTable = 0xdf1030;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf10b0;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf10c4;

    static constexpr uint32_t kScript = 0xfeedeabd;
    enum Control : uint32_t {
        kRemoveButton = 0x1000,
        kAddButton = 0x2000,
        kPortraitFrame = 0x9000,
        kPortraitMask = 0x9001,
        kPortrait = 0x9002,
        kAcceptButton = 0xaaaa,
        kCancelButton = 0xbbbb,
        kInventoryGrid = 0x13000000,
        kGiftsGrid = 0x14000000,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();
    static cITSWinProcGiveGift *__cdecl Create(); // 0x6fe89a: a new dialog's +8 face, not counted

    cTSWinProcGiveGift();                    // 0x6fdd62
    ~cTSWinProcGiveGift() noexcept override; // 0x6fded3 (deleting: 0x6fe06b)

    cTSWinProcGiveGift(const cTSWinProcGiveGift &) = delete;
    cTSWinProcGiveGift &operator=(const cTSWinProcGiveGift &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6ff408
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, folded 0x6f6b44
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6fff7a: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x700538: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, folded 0x5d6cc9

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x700286
    virtual bool GiveGifts();     // slot 26, 0x6ff0e4: cancels without a gift
    virtual bool CancelGift();    // slot 27, 0x6ff0b1: always false
    virtual bool OnBeforeModal(); // slot 28, 0x6ff394: fills the grids
    virtual bool OnAfterModal();  // slot 29, folded 0x6f6feb
    virtual bool LoadDialog();    // slot 30, folded 0x6fee34

    // cITSWinProcGiveGift
    cITSObjectDialog *AsObjectDialog() override { return this; } // folded 0x1f9910

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override; // slot 5, 0x6ff584
    // slot 6, 0x6ff986: takes the giver and the receiver from the first two own words of the tree frame's stack object.
    void Bind(cITSObjectHandle *object, const void *parameters) override;
    uint32_t GetState() override { return mState; } // slot 7, folded
    bool Show() override;                           // slot 8, 0x6ffc3c
    void Accept() override;                         // slot 9, 0x6fe0cb: cancels the gift and closes
    void MarkClosed() override;                     // slot 10, 0x6ff57c
    cRZString &GetName() override;                  // slot 11, 0x6fe936: an empty string
    cTSObject *GetTarget() override { return mTarget; } // slot 12, folded

    void ShowReceiverPortrait(); // 0x6ffd88

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;             // +0x10
    cRZAutoRefCount<cIGZWinBtn> mAcceptBtn;               // +0x14
    cRZAutoRefCount<cIGZWinBtn> mCancelBtn;               // +0x18
    cRZAutoRefCount<cIGZWinBtn> mAddBtn;                  // +0x1c
    cRZAutoRefCount<cIGZWinBtn> mRemoveBtn;               // +0x20
    cRZAutoRefCount<cITSWinProcGiveGiftCatalog> mInventory; // +0x24: what the giver has left
    cRZAutoRefCount<cITSWinProcGiveGiftCatalog> mGifts;   // +0x28
    bool mShowing = false;                                // +0x2c
    uint32_t mScriptInstance = kScript;                   // +0x30
    uint32_t mState = kIdle;                              // +0x34
    cTSObject *mTarget = nullptr;                         // +0x38
    cITSObject *mStackObject = nullptr;                   // +0x3c
    // DEVIATION(init): 0x6fdd62 leaves both unset; Bind sets them.
    cITSObject *mGiver = nullptr;                         // +0x40
    cITSObject *mReceiver = nullptr;                      // +0x44

private:
    void CreateGrid(uint32_t window, cRZAutoRefCount<cITSWinProcGiveGiftCatalog> &grid);
    void MoveSelected(cITSWinProcGiveGiftCatalog &from, cITSWinProcGiveGiftCatalog &to);
    static bool AreGiftsTaken(int16_t treeOwnerId, uint16_t value);
    void TransferGifts(cITSInventory *from, cITSInventory *to);
    void SetAcceptEnabled(bool enabled);
};

static_assert(sizeof(cTSWinProcGiveGift) == cTSWinProcGiveGift::kSize, "size");
static_assert(offsetof(cTSWinProcGiveGift, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcGiveGift, mInventory) == 0x24, "layout");
static_assert(offsetof(cTSWinProcGiveGift, mShowing) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcGiveGift, mState) == 0x34, "layout");
static_assert(offsetof(cTSWinProcGiveGift, mReceiver) == 0x44, "layout");

extern "C" const uint8_t cTSWinProcGiveGift_Constructor; // 0x6fdd62
extern "C" const uint8_t cTSWinProcGiveGift_Destructor;  // 0x6fded3

extern "C" const OwnedVTable ts2_cTSWinProcGiveGift_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGiveGift_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGiveGift_object_dialog_vftable;
inline const void *cTSWinProcGiveGift::OwnVTable() { return &ts2_cTSWinProcGiveGift_vftable; }
inline const void *cTSWinProcGiveGift::OwnFaceVTable() { return &ts2_cTSWinProcGiveGift_face_vftable; }
inline const void *cTSWinProcGiveGift::OwnObjectDialogVTable() { return &ts2_cTSWinProcGiveGift_object_dialog_vftable; }
