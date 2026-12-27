#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/FoodDialogShared.h"
#include "ui/cTSWinProcBaseObjectDialog.h"
#include "ui/cTSWinProcInventoryGrid.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcGrabLeftoverDialog (iid 0x725dde00): nothing beyond cIGZUnknown.
class cITSWinProcGrabLeftoverDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x725dde00;
};

// cTSWinProcGrabLeftoverDialog (0x28 bytes; RVAs 1.18.0.187): picks one of the leftovers the lot's fridge keeps.
//   +0x00 cTSWinProcBaseObjectDialog (vtable 0xdf1494, 31 slots; +0x0c cITSObjectDialog 0xdf1514, 13 slots)
//   +0x20 cITSWinProcGrabLeftoverDialog (vtable 0xdf154c, 3 slots)
class cTSWinProcGrabLeftoverDialog : public cTSWinProcBaseObjectDialog, public cITSWinProcGrabLeftoverDialog {
public:
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kOriginalVTable = 0xdf1494;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf1514;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf154c;

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcGrabLeftoverDialog *__cdecl Create(); // 0x700cfe: a new dialog's +0x20 face, not counted

    cTSWinProcGrabLeftoverDialog();                    // 0x700ba9
    ~cTSWinProcGrabLeftoverDialog() noexcept override; // 0x700bed (deleting: 0x700c45)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x700e1a
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x700cdc
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x700e89: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, folded 0x6f529b: detached

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return food_dialogs::kPlateScript; } // slot 25, 0x700d41
    bool OnCommandA() override;               // slot 27, 0x700d47: tells the object which one was chosen
    void FillDialog() override;               // slot 30, 0x700d7f: lists the leftovers before the dialog runs

    cRZAutoRefCount<cTSWinProcInventoryGrid> mGrid; // +0x24

private:
    void UpdateAcceptButton(); // 0x700e67: accepting needs a selection
};
static_assert(sizeof(cTSWinProcGrabLeftoverDialog) == cTSWinProcGrabLeftoverDialog::kSize, "size");
static_assert(offsetof(cTSWinProcGrabLeftoverDialog, mGrid) == 0x24, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcGrabLeftoverDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGrabLeftoverDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGrabLeftoverDialog_face_vftable;
inline const void *cTSWinProcGrabLeftoverDialog::OwnVTable() { return &ts2_cTSWinProcGrabLeftoverDialog_vftable; }
inline const void *cTSWinProcGrabLeftoverDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcGrabLeftoverDialog_objectdialog_vftable;
}
inline const void *cTSWinProcGrabLeftoverDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcGrabLeftoverDialog_face_vftable;
}
