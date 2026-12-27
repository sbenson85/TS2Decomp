#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSUISkillsCtrl.h"
#include "ui/cTSWinProcBadgeGrid.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcManageBusiness.h"
#include "ui/cTSWinProcSetPriceDialog.h"

#include <cstddef>
#include <cstdint>

class cITSPerson;

// The modal dialogs of a business that the game's scripts open (Open for Business): its window, an employee's wage and a
// job offer. RVAs are 1.18.0.187.
//
// Standalone shape: every instance comes from the class's COM factory (Create), which is hooked.

// ---- cTSWinProcManageBusinessDialog ----------------------------------------------------------------------------------

// cITSWinProcManageBusinessDialog (iid 0x10889cd9, 4 slots).
class cITSWinProcManageBusinessDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x10889cd9;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcManageBusinessDialog (0x2c bytes): the window of the business of a lot (cTSWinProcManageBusiness) in a dialog,
// so that it can be looked at from another lot.
//   +0x00 cITSWinProcManageBusinessDialog (vtable 0xdefb80, 4 slots)
//   +0x04 cTSWinProcBaseObjectDialog (vtable 0xdefb94, 31 slots; +0x10 cITSObjectDialog 0xdefc14, 13 slots)
class cTSWinProcManageBusinessDialog : public cITSWinProcManageBusinessDialog, public cTSWinProcBaseObjectDialog {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdefb80;
    static constexpr uint32_t kOriginalVTable = 0xdefb94;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdefc14;

    static constexpr uint32_t kScriptInstance = 0xabba8100;
    enum Control : uint32_t { kAcceptButton = 0xa6002, kCancelButton = 0xa6003, kBusinessWindow = 0x30899910 };

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcManageBusinessDialog *__cdecl Create(); // 0x6f510f: a new dialog, not counted

    cTSWinProcManageBusinessDialog();                    // 0x6f5022
    ~cTSWinProcManageBusinessDialog() noexcept override; // 0x6f506e (deleting: 0x6f50ce)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6f51b0
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cITSWinProcManageBusinessDialog
    cITSObjectDialog *AsObjectDialog() override { return this; } // slot 3 (folded 0x6f5105)

    // cRZWinProc4
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x6f529b): detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6f5264

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x6f5147
    void FillDialog() override;               // slot 30, 0x6f5157: puts the business's window in the dialog's

    // cITSObjectDialog
    // slot 6, 0x6f5209: the calling tree's local that the primitive's operand names is the number of the lot; throws
    // kLocalMissing when the tree has no such local.
    void Bind(cITSObjectHandle *object, const void *parameters) override;

    int32_t mLotNumber = 0;                               // +0x24
    cRZAutoRefCount<cITSWinProcManageBusiness> mBusiness; // +0x28

private:
    ifaces::cIGZWin *Window() const { return static_cast<ifaces::cIGZWin *>(mWindow.mObject); }
};
static_assert(sizeof(cTSWinProcManageBusinessDialog) == cTSWinProcManageBusinessDialog::kSize, "size");

extern "C" const uint8_t cTSWinProcManageBusinessDialog_Constructor; // 0x6f5022
extern "C" const uint8_t cTSWinProcManageBusinessDialog_Destructor;  // 0x6f506e
extern "C" const OwnedVTable ts2_cTSWinProcManageBusinessDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcManageBusinessDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcManageBusinessDialog_face_vftable;
inline const void *cTSWinProcManageBusinessDialog::OwnVTable() { return &ts2_cTSWinProcManageBusinessDialog_vftable; }
inline const void *cTSWinProcManageBusinessDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcManageBusinessDialog_objectdialog_vftable;
}
inline const void *cTSWinProcManageBusinessDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcManageBusinessDialog_face_vftable;
}

// ---- cTSWinProcSetWageDialog -----------------------------------------------------------------------------------------

// cITSWinProcSetWageDialog (iid 0xf08d243b, 4 slots).
class cITSWinProcSetWageDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xf08d243b;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcSetWageDialog (0x68 bytes): the price dialog for what an employee is paid: the levels only, each a share of
// the fair wage that the calling tree gives. The levels are the tree's 0 to 6, the dialog's 1 to 7.
//   +0x00 cTSWinProcSetPriceDialog (vtable 0xdefc70, 32 slots; +0x08 cITSWinProcSetPriceDialog 0xdefcf4, 14 slots)
//   +0x64 cITSWinProcSetWageDialog (vtable 0xdefd30, 4 slots)
class cTSWinProcSetWageDialog : public cTSWinProcSetPriceDialog, public cITSWinProcSetWageDialog {
public:
    static constexpr uint32_t kSize = 0x68;
    static constexpr uint32_t kOriginalVTable = 0xdefc70;
    static constexpr uint32_t kOriginalPriceFaceVTable = 0xdefcf4;
    static constexpr uint32_t kOriginalFaceVTable = 0xdefd30;

    static constexpr uint32_t kWagePage = 0xb0000;

    static const void *OwnVTable();
    static const void *OwnPriceFaceVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcSetWageDialog *__cdecl Create(); // 0x6f5350: a new dialog's +0x64 face, not counted

    cTSWinProcSetWageDialog();                    // 0x6f52bb
    ~cTSWinProcSetWageDialog() noexcept override; // 0x6f5308 (deleting: 0x6f5321)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6f54bf
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6f559f: attached

    // cTSWinProcSetPriceDialog
    void LoadPrice() override;      // slot 25, 0x6f5393: the fair wage and what each level makes of it
    void ChoosePage() override;     // slot 26, 0x6f547f
    void ApplyPrice() override;     // slot 28, 0x6f548a: hands the level to the calling tree
    void UpdateControls() override; // slot 30, 0x6f5523

    // cITSWinProcSetPriceDialog's slot 13 (folded 0x4735b0) and cITSWinProcSetWageDialog's slot 3 (0x6f5348)
    cITSObjectDialog *AsObjectDialog() override { return cTSWinProcSetPriceDialog::AsObjectDialog(); }

private:
    void SetMultiplier(uint32_t index, float multiplier); // 0x6ee88e: nothing past the last level
};
static_assert(sizeof(cTSWinProcSetWageDialog) == cTSWinProcSetWageDialog::kSize, "size");

extern "C" const uint8_t cTSWinProcSetWageDialog_Constructor; // 0x6f52bb
extern "C" const uint8_t cTSWinProcSetWageDialog_Destructor;  // 0x6f5308
extern "C" const OwnedVTable ts2_cTSWinProcSetWageDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSetWageDialog_priceface_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSetWageDialog_face_vftable;
inline const void *cTSWinProcSetWageDialog::OwnVTable() { return &ts2_cTSWinProcSetWageDialog_vftable; }
inline const void *cTSWinProcSetWageDialog::OwnPriceFaceVTable() { return &ts2_cTSWinProcSetWageDialog_priceface_vftable; }
inline const void *cTSWinProcSetWageDialog::OwnFaceVTable() { return &ts2_cTSWinProcSetWageDialog_face_vftable; }

// ---- cTSWinProcOfferJobDialog ----------------------------------------------------------------------------------------

// cITSWinProcOfferJobDialog (iid 0x9098368d, 4 slots).
class cITSWinProcOfferJobDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9098368d;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcOfferJobDialog (0x58 bytes): whether to hire a Sim on the lot: their name, the wage they ought to get, the job
// they have, their skills and their badges.
//   +0x00 cTSWinProcBaseObjectDialog (vtable 0xdefd70, 31 slots; +0x0c cITSObjectDialog 0xdefdf0, 13 slots)
//   +0x20 cITSWinProcOfferJobDialog (vtable 0xdefe28, 4 slots)
class cTSWinProcOfferJobDialog : public cTSWinProcBaseObjectDialog, public cITSWinProcOfferJobDialog {
public:
    static constexpr uint32_t kSize = 0x58;
    static constexpr uint32_t kOriginalVTable = 0xdefd70;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdefdf0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdefe28;

    static constexpr uint32_t kScriptInstance = 0xabba9500;
    enum Control : uint32_t {
        kNameText = 0x1000,
        kWageText = 0x1001,
        kJobText = 0x1002,
        kBadgesWindow = 0x2000,
        kAcceptButton = 0xaaaa,
        kCancelButton = 0xbbbb,
        kFirstSkillBar = 0x50983300,
    };

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcOfferJobDialog *__cdecl Create(); // 0x6f56ce: a new dialog's +0x20 face, not counted

    cTSWinProcOfferJobDialog();                    // 0x6f55e4
    ~cTSWinProcOfferJobDialog() noexcept override; // 0x6f563c (deleting: 0x6f56af)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6f57fa
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6f5890: false without a Sim
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6f5afd: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6f5adc

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x6f57f4

    // cITSObjectDialog
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6f5856

    // cITSWinProcOfferJobDialog
    cITSObjectDialog *AsObjectDialog() override { return this; } // slot 3 (folded 0x6ef146)

    cRZAutoRefCount<cITSPerson> mPerson;           // +0x24
    cTSUISkillsCtrl mSkills;                       // +0x28
    cRZAutoRefCount<cITSWinProcBadgeGrid> mBadges; // +0x54

private:
    ifaces::cIGZWin *Window() const { return static_cast<ifaces::cIGZWin *>(mWindow.mObject); }
    // 0x7b24d6: the child `id`, null without it or without a window. Looks at any depth: the original has a second argument,
    // always true here, that it does not read.
    ifaces::cIGZWin *FindChild(uint32_t id, bool isRecursive = true) const;
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // 0x6f5aac
    cRZString GetPersonName() const; // 0x6f5711
    cRZString GetJobTitle() const;   // 0x6f5763: the career's own, or the text for a Sim without a job
};
static_assert(sizeof(cTSWinProcOfferJobDialog) == cTSWinProcOfferJobDialog::kSize, "size");

extern "C" const uint8_t cTSWinProcOfferJobDialog_Constructor; // 0x6f55e4
extern "C" const uint8_t cTSWinProcOfferJobDialog_Destructor;  // 0x6f563c
extern "C" const OwnedVTable ts2_cTSWinProcOfferJobDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOfferJobDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOfferJobDialog_face_vftable;
inline const void *cTSWinProcOfferJobDialog::OwnVTable() { return &ts2_cTSWinProcOfferJobDialog_vftable; }
inline const void *cTSWinProcOfferJobDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcOfferJobDialog_objectdialog_vftable;
}
inline const void *cTSWinProcOfferJobDialog::OwnFaceVTable() { return &ts2_cTSWinProcOfferJobDialog_face_vftable; }
