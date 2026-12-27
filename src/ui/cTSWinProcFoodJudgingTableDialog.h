#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/FoodDialogShared.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcInventoryGrid.h"

#include <cstddef>
#include <cstdint>

class cITSPerson;

// cITSWinProcFoodJudgingTableDialog (iid 0x73f28fd0): nothing beyond cIGZUnknown.
class cITSWinProcFoodJudgingTableDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x73f28fd0;
};

// cTSWinProcFoodJudgingTableDialog (0x2c bytes; RVAs 1.18.0.187): picks one of the dishes a Sim carries for the judges of
// a food contest.
//   +0x00 cTSWinProcBaseObjectDialog (vtable 0xdf289c, 31 slots; +0x0c cITSObjectDialog 0xdf291c, 13 slots)
//   +0x20 cITSWinProcFoodJudgingTableDialog (vtable 0xdf2954, 3 slots)
class cTSWinProcFoodJudgingTableDialog : public cTSWinProcBaseObjectDialog, public cITSWinProcFoodJudgingTableDialog {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalVTable = 0xdf289c;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf291c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf2954;

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcFoodJudgingTableDialog *__cdecl Create(); // 0x7150fc: a new dialog's +0x20 face, not counted

    cTSWinProcFoodJudgingTableDialog();                    // 0x714fbe
    ~cTSWinProcFoodJudgingTableDialog() noexcept override; // 0x715058 (deleting: 0x7150b0)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x7151bd
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x700cdc
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x700e89: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, folded 0x6f529b: detached

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return food_dialogs::kPlateScript; } // slot 25, 0x700d41
    bool OnCommandA() override;               // slot 27, 0x700d47: tells the object which one was chosen
    void FillDialog() override;               // slot 30, 0x71513f: lists the dishes before the dialog runs

    // cITSObjectDialog
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x71520a

    cRZAutoRefCount<cTSWinProcInventoryGrid> mGrid; // +0x24
    // DEVIATION(init): 0x714fbe leaves it unset; Bind comes before anything that reads it.
    cITSPerson *mPerson = nullptr; // +0x28: the Sim the dialog is for (uncounted)

private:
    void UpdateAcceptButton(); // 0x700e67: accepting needs a selection
};
static_assert(sizeof(cTSWinProcFoodJudgingTableDialog) == cTSWinProcFoodJudgingTableDialog::kSize, "size");
static_assert(offsetof(cTSWinProcFoodJudgingTableDialog, mGrid) == 0x24, "layout");
static_assert(offsetof(cTSWinProcFoodJudgingTableDialog, mPerson) == 0x28, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcFoodJudgingTableDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFoodJudgingTableDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFoodJudgingTableDialog_face_vftable;
inline const void *cTSWinProcFoodJudgingTableDialog::OwnVTable() { return &ts2_cTSWinProcFoodJudgingTableDialog_vftable; }
inline const void *cTSWinProcFoodJudgingTableDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcFoodJudgingTableDialog_objectdialog_vftable;
}
inline const void *cTSWinProcFoodJudgingTableDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcFoodJudgingTableDialog_face_vftable;
}
