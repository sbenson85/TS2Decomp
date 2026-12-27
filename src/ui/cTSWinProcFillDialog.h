#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

class cIGZWinBtn;
class cITSNeighbor;
class cITSWinProcFillBar;

// The dialog's own face (+8, iid 0x2cb5fae3, 4 slots).
class cITSWinProcFillDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2cb5fae3;
    static constexpr uint32_t kClassId = 0x2cb5faea;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcFillDialog (0x58 bytes; RVAs 1.18.0.187): the dialog in which the player says with a slider how much of
// something to buy, as when a refrigerator is filled, and sees what it costs. It never lets them take more than the family
// has the money for. The tree that opens it gives the limits and the prices in four locals or more, and gets the amount
// back in the target's first argument.
//   +0x00 cRZWinProc4 (game vtable 0xded278, 34 slots)
//   +0x08 cITSWinProcFillDialog (0xded304, 4 slots)
//   +0x0c cITSObjectDialog (0xded318, 13 slots)
//
// Standalone shape: every instance comes from the COM factory 0x6cc699, which is hooked.
class cTSWinProcFillDialog : public cRZWinProc4, public cITSWinProcFillDialog, public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x58;
    static constexpr uint32_t kOriginalVTable = 0xded278;
    static constexpr uint32_t kOriginalFaceVTable = 0xded304;
    static constexpr uint32_t kOriginalObjectVTable = 0xded318;

    // The kinds of dialog there are, as the dialog primitive numbers them, and their scripts.
    enum Kind : uint8_t {
        kFill = 0x0e,
        kFillForSim = 0x1b, // shows a Sim's name and picture, as the next one does
        kFillForSim2 = 0x1f,
        kFillWithStock = 0x2a, // a second slider shows how much is left of a stock
    };
    static constexpr uint32_t kFillScript = 0x2cb242f8;
    static constexpr uint32_t kFillForSimScript = 0x2cb242f9;
    static constexpr uint32_t kFillForSim2Script = 0xcafe0060;
    static constexpr uint32_t kFillWithStockScript = 0xabba9000;

    enum Control : uint32_t {
        kUnitsText = 0x0cb613b4,
        kUnitPriceText = 0x2cb613d1,
        kBaseCostText = 0x4cb613e7,
        kUnitsCostText = 0x4dadf755,
        kTotalCostText = 0x4cb613f8,
        kStockText = 0x507f4b5e,
        kSliderHost = 0xccb5fd79,
        kStockSliderHost = 0x507f4b5f,
        kSimNameText = 0x0eb03f39, // with a place for the name
        kPortraitHost = 0x9000,
        kCancelButton = 0xacb50200,
        kAcceptButton = 0xacb50208,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectVTable();
    static cITSWinProcFillDialog *__cdecl Create(); // 0x6cc699: a new dialog's own face, not counted

    cTSWinProcFillDialog();                    // 0x6cc500
    ~cTSWinProcFillDialog() noexcept override; // 0x6cc58b (deleting: 0x6cc621)

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6cc86d
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6ccefa: fills the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6cd470: lets go of it
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6cd380

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6cd350
    virtual bool UnidentifiedSlot26(ifaces::cIGZWin *, WindowMessage *) { return false; } // folded 0x1474b0; never called
    virtual bool LoadWindow();                  // slot 27, 0x6cc736: false when it has one already, or gets none
    virtual bool AcceptAmount();                // slot 28, 0x6cc822: hands it to the target and closes with 1
    virtual bool CancelAmount();                // slot 29, 0x6cc7fe: closes with 0
    virtual void EnableAccept(bool enabled);    // slot 30, 0x6cc67a
    virtual void UpdateTexts();                 // slot 31, 0x6ccbef: and whether the player can accept
    virtual int32_t GetUnitPrice();             // slot 32, 0x6cc66c: of one, rounded up
    virtual int32_t GetTotalCost(int32_t units); // slot 33, 0x6cc654

    // cITSWinProcFillDialog
    cITSObjectDialog *AsObjectDialog() override { return this; } // slot 3 (folded)

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x6cc8d1
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6cc8df: reads the tree's locals
    uint32_t GetState() override { return mState; }                       // slot 7 (folded 0x1674c0)
    bool Show() override;                                                 // slot 8, 0x6ccabc: runs the dialog modally
    void Accept() override;                                               // slot 9, 0x6cc640: cancels
    void MarkClosed() override { mState = kClosed; }                      // slot 10, 0x6cc8c9
    cRZString &GetName() override;                                        // slot 11, 0x6cc6dc: an empty static
    cTSObject *GetTarget() override { return mTarget; }                   // slot 12 (folded 0x1674d0)

    using Slider = cRZAutoRefCount<cITSWinProcFillBar>;

    uint32_t mScriptId = kFillScript;         // +0x10
    int32_t mFirstValue = 0;                  // +0x14: what the slider starts at: none is bought
    int32_t mBaseCost = 0;                    // +0x18: to be paid whatever is bought
    int32_t mPrice = 1;                       // +0x1c: of mPriceUnits units
    int32_t mPriceUnits = 1;                  // +0x20
    int32_t mLastValue = 100;                 // +0x24
    int32_t mStock = 0;                       // +0x28: how many units there are to be had
    int32_t mStockCapacity = 0;               // +0x2c
    bool mShowing = false;                    // +0x30
    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x34
    cRZAutoRefCount<cIGZWinBtn> mAcceptButton; // +0x38
    cRZAutoRefCount<cIGZWinBtn> mCancelButton; // +0x3c
    Slider mSlider;                           // +0x40
    Slider mStockSlider;                      // +0x44
    int32_t mNeighborId = -1;                 // +0x48
    uint32_t mState = kIdle;                  // +0x4c
    cTSObject *mTarget = nullptr;             // +0x50, not counted
    cTSObject *mStackObject = nullptr;        // +0x54, not counted

private:
    // A slider from 0 to `max` in the child `hostId`, that can be moved between `first` and `last` and shows `value`.
    void MakeSlider(uint32_t hostId, int32_t max, int32_t first, int32_t last, bool editable, int32_t value,
                    Slider &slider);
    void ShowSim(cITSNeighbor *neighbor);
    void OnSliderMoved();
};
static_assert(sizeof(cTSWinProcFillDialog) == cTSWinProcFillDialog::kSize, "size");
static_assert(offsetof(cTSWinProcFillDialog, mScriptId) == 0x10, "layout");
static_assert(offsetof(cTSWinProcFillDialog, mPrice) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcFillDialog, mStock) == 0x28, "layout");
static_assert(offsetof(cTSWinProcFillDialog, mShowing) == 0x30, "layout");
static_assert(offsetof(cTSWinProcFillDialog, mWindow) == 0x34, "layout");
static_assert(offsetof(cTSWinProcFillDialog, mSlider) == 0x40, "layout");
static_assert(offsetof(cTSWinProcFillDialog, mNeighborId) == 0x48, "layout");
static_assert(offsetof(cTSWinProcFillDialog, mStackObject) == 0x54, "layout");

extern "C" const uint8_t cTSWinProcFillDialog_Constructor; // 0x6cc500
extern "C" const uint8_t cTSWinProcFillDialog_Destructor;  // 0x6cc58b
extern "C" const OwnedVTable ts2_cTSWinProcFillDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFillDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFillDialog_object_vftable;
inline const void *cTSWinProcFillDialog::OwnVTable() { return &ts2_cTSWinProcFillDialog_vftable; }
inline const void *cTSWinProcFillDialog::OwnFaceVTable() { return &ts2_cTSWinProcFillDialog_face_vftable; }
inline const void *cTSWinProcFillDialog::OwnObjectVTable() { return &ts2_cTSWinProcFillDialog_object_vftable; }
