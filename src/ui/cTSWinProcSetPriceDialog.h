#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/DataTableValue.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

class cIGZWinText;
class cIGZWinTextEdit;
class cITSObject;

namespace ifaces {
class cIGZWin;
}

// cITSWinProcSetPriceDialog (iid 0x90770dd9): cITSObjectDialog and one slot of its own.
class cITSWinProcSetPriceDialog : public cITSObjectDialog {
public:
    static constexpr uint32_t kIID = 0x90770dd9;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 13
};

// The dialog in which a shop owner sets the price of an object (or of a Sim's service: a "ticket"): seven price levels,
// each a share of the object's base price, or, where the caller allows it, a price typed in. RVAs are 1.18.0.187.
//   +0x00 cRZWinProc4 (game vtable 0xdef248, 32 slots)
//   +0x08 cITSWinProcSetPriceDialog > cITSObjectDialog (game vtable 0xdef2cc, 14 slots)
class cTSWinProcSetPriceDialog : public cRZWinProc4, public cITSWinProcSetPriceDialog {
public:
    static constexpr uint32_t kSize = 0x64;
    static constexpr uint32_t kOriginalVTable = 0xdef248;
    static constexpr uint32_t kOriginalFaceVTable = 0xdef2cc;

    static constexpr uint32_t kScriptInstance = 0xabba3900;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kMessageTextChanged = 0x9b1552d8; // param1 the text edit

    static constexpr uint32_t kLevelCount = 7;
    static constexpr uint32_t kMiddleLevel = 4;
    static constexpr uint32_t kCustomPrice = 8; // the selection that is no level

    // The controls of the script.
    static constexpr uint32_t kPageWithCustomPrice = 0xa0000;
    static constexpr uint32_t kPageUnused = 0xb0000;
    static constexpr uint32_t kPageLevelsOnly = 0xc0000;
    static constexpr uint32_t kLevelControls = 0xa0002; // shown while a level is selected
    static constexpr uint32_t kCustomToggleButton = 0xa000a;
    static constexpr uint32_t kLevelButtons = 0xa1000;    // + level (1 to 7)
    static constexpr uint32_t kLevelMarkers = 0xa2000;    // + level: shown for the selected one
    static constexpr uint32_t kLevelLabels = 0xa3000;     // + level: shown for the selected one
    static constexpr uint32_t kCustomLabel = 0xa3008;     // shown while a price is typed in
    static constexpr uint32_t kCustomControls = 0xaa000;  // likewise
    static constexpr uint32_t kPriceEdit = 0xaa002;
    static constexpr uint32_t kRaiseButton = 0xaa051;
    static constexpr uint32_t kLowerButton = 0xaa052;
    static constexpr uint32_t kPriceText = 0xd06255dd;
    static constexpr uint32_t kPicture = 0x30a3f2fa;
    static constexpr uint32_t kCancelButton = 0xacb50200;
    static constexpr uint32_t kAcceptButton = 0xacb50208;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcSetPriceDialog();                    // 0x6eddbe
    ~cTSWinProcSetPriceDialog() noexcept override; // 0x6ede38 (deleting destructor 0x6ededa)
    cTSWinProcSetPriceDialog(const cTSWinProcSetPriceDialog &) = delete;
    cTSWinProcSetPriceDialog &operator=(const cTSWinProcSetPriceDialog &) = delete;

    static cITSWinProcSetPriceDialog *__cdecl Create(); // 0x6edfb7: a new dialog, not counted

    // cIGZUnknown, on both faces
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6ee626
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x6edf01: the typed price
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6eebac: fills the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7 (folded 0x6eef25)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x6eef07

    virtual void LoadPrice();   // slot 25, 0x6ee054: the object's price, base price and levels, and the level it is at
    virtual void ChoosePage();  // slot 26, 0x6ee2d7
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 27, 0x6eee5a
    virtual void ApplyPrice();  // slot 28, 0x6ee41a: hands the chosen price to the object and to the calling tree
    virtual void CancelPrice() {} // slot 29 (folded 0x140fe0)
    virtual void UpdateControls(); // slot 30, 0x6ee709: shows what belongs to the selection
    virtual bool LoadWindow();  // slot 31, 0x6ee2f5: builds the window from the script unless there is one

    // cITSObjectDialog (face +8)
    void UnidentifiedObjectDialog3(uint32_t) override {}                  // slot 3 (folded 0x300a0)
    void UnidentifiedObjectDialog4(uint32_t) override {}                  // slot 4 (folded 0x300a0)
    void SetTarget(cTSObject *target) override;                           // slot 5, 0x6ee675
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6ee812
    uint32_t GetState() override { return mState; }                       // slot 7 (folded)
    bool Show() override;                                                 // slot 8, 0x6ee979: runs it modally
    void Accept() override { mState = kClosed; }                          // slot 9, 0x6edef9
    void MarkClosed() override { mState = kClosed; }                      // slot 10, 0x6edef9
    cRZString &GetName() override;                                        // slot 11, 0x6edffa: an empty text
    cTSObject *GetTarget() override;                                      // slot 12 (folded)
    cITSObjectDialog *AsObjectDialog() override { return this; }          // slot 13 (folded 0x4735b0)

    void SelectPage(uint32_t pageId);              // 0x6ee681: shows that page and no other
    bool SelectLevel(uint32_t level);              // 0x6ee7df: false for one that does not exist
    void SetPrice(int32_t price);                  // 0x6ee87f
    void SetLevelPrice(uint32_t level);            // 0x6ee8a6
    void AdjustPrice(int32_t delta);               // 0x6ee8fe: never below 0; the text edit follows
    void SetButton(uint32_t buttonId, bool on);    // 0x6eeabb
    void UpdateAcceptButton();                     // 0x6eeb76: a typed price must be above 0
    static bool __cdecl IsAllDigits(const cRZString &text); // 0x6ee3e5: also for an empty text

    bool mBusy = false;                                                      // +0x0c: shown modally
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                                // +0x10
    cRZAutoRefCount<ifaces::cIGZWin> mPage;                                  // +0x14
    cRZAutoRefCount<cIGZWinText> mPriceText;                                 // +0x18
    cRZAutoRefCount<cIGZWinTextEdit> mPriceEdit;                             // +0x1c
    uint32_t mSelection = kMiddleLevel;                                      // +0x20: a level, or kCustomPrice
    uint32_t mLastLevel = kMiddleLevel;                                      // +0x24: what leaving kCustomPrice returns to
    float mMultipliers[kLevelCount] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f}; // +0x28: of the base price, by level
    int32_t mBasePrice = 0;                                                  // +0x44
    int32_t mPrice = 0;                                                      // +0x48
    bool mAllowsCustomPrice = true;                                          // +0x4c
    bool mStoresPrice = true; // +0x4d: the price is written to the object's table; else only the level's constant is given
    // DEVIATION(init): 0x6eddbe leaves +0x50 as the block had it; LoadPrice writes it when the object has a price.
    uint32_t mPriceKind = DataTableValue::kInt;                              // +0x50: how the object keeps its price
    uint32_t mState = kIdle;                                                 // +0x54
    cRZAutoRefCount<cITSObject> mTarget;                                     // +0x58: whose tree asks
    cRZAutoRefCount<cITSObject> mObject;                                     // +0x5c: what is priced
    uint32_t mPictureKind = 0;                                               // +0x60: kScenePicture or another

private:
    static constexpr uint32_t kScenePicture = 5;

    int32_t GetLevelPrice(uint32_t level) const;
    void ShowPicture();
};

static_assert(sizeof(cTSWinProcSetPriceDialog) == cTSWinProcSetPriceDialog::kSize, "size");
static_assert(offsetof(cTSWinProcSetPriceDialog, mBusy) == 0x0c && offsetof(cTSWinProcSetPriceDialog, mWindow) == 0x10 &&
                  offsetof(cTSWinProcSetPriceDialog, mPriceEdit) == 0x1c &&
                  offsetof(cTSWinProcSetPriceDialog, mSelection) == 0x20 &&
                  offsetof(cTSWinProcSetPriceDialog, mMultipliers) == 0x28 &&
                  offsetof(cTSWinProcSetPriceDialog, mBasePrice) == 0x44 &&
                  offsetof(cTSWinProcSetPriceDialog, mAllowsCustomPrice) == 0x4c &&
                  offsetof(cTSWinProcSetPriceDialog, mPriceKind) == 0x50 &&
                  offsetof(cTSWinProcSetPriceDialog, mState) == 0x54 &&
                  offsetof(cTSWinProcSetPriceDialog, mObject) == 0x5c &&
                  offsetof(cTSWinProcSetPriceDialog, mPictureKind) == 0x60,
              "layout");

extern "C" const uint8_t cTSWinProcSetPriceDialog_Constructor; // 0x6eddbe
extern "C" const uint8_t cTSWinProcSetPriceDialog_Destructor;  // 0x6ede38

extern "C" const OwnedVTable ts2_cTSWinProcSetPriceDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSetPriceDialog_face_vftable;
inline const void *cTSWinProcSetPriceDialog::OwnVTable() { return &ts2_cTSWinProcSetPriceDialog_vftable; }
inline const void *cTSWinProcSetPriceDialog::OwnFaceVTable() { return &ts2_cTSWinProcSetPriceDialog_face_vftable; }

struct cTSWinProcSetPriceDialogAdapters {
    using Self = cTSWinProcSetPriceDialog;
    using Face = cITSWinProcSetPriceDialog;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, Window *window, WindowMessage *message);
    static void __fastcall LoadPrice(Self *self);
    static void __fastcall ChoosePage(Self *self);
    static bool __fastcall OnButtonClick(Self *self, void *, Window *window, WindowMessage *message);
    static void __fastcall ApplyPrice(Self *self);
    static void __fastcall UpdateControls(Self *self);
    static bool __fastcall LoadWindow(Self *self);
    static void __fastcall SetTarget(Face *face, void *, cTSObject *target); // eax-ignored: RZUnknownSlot::Assign's
    static void __fastcall Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(Face *face);
    static void __fastcall MarkClosed(Face *face); // slots 9 and 10
    static cRZString *__fastcall GetName(Face *face);
    static void __fastcall SelectPage(Self *self, void *, uint32_t pageId);
    static bool __fastcall SelectLevel(Self *self, void *, uint32_t level);
    static void __fastcall SetPrice(Self *self, void *, int32_t price);
    static void __fastcall SetLevelPrice(Self *self, void *, uint32_t level);
    static void __fastcall AdjustPrice(Self *self, void *, int32_t delta);
    static void __fastcall SetButton(Self *self, void *, uint32_t buttonId, bool on);
    static void __fastcall UpdateAcceptButton(Self *self);
};
