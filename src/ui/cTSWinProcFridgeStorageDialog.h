#pragma once
#include "ui/cTSWinProcTwoGridsDialogBase.h"

#include <cstddef>
#include <cstdint>
#include <set>

// cITSWinProcFridgeStorageDialog (iid 0x9201af78): nothing beyond cIGZUnknown.
class cITSWinProcFridgeStorageDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9201af78;
};

// cTSWinProcFridgeStorageDialog (0x38 bytes; RVAs 1.18.0.187): puts fresh food from the Sim's inventory into the fridge.
//   +0x00 cTSWinProcTwoGridsDialogBase (vtable 0xdf0f24, 34 slots; +0x0c cITSObjectDialog 0xdf0fb0, 13 slots)
//   +0x2c cITSWinProcFridgeStorageDialog (vtable 0xdf0fe8, 3 slots)
class cTSWinProcFridgeStorageDialog : public cTSWinProcTwoGridsDialogBase, public cITSWinProcFridgeStorageDialog {
public:
    static constexpr uint32_t kSize = 0x38;
    static constexpr uint32_t kOriginalVTable = 0xdf0f24;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf0fb0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf0fe8;

    static constexpr uint32_t kScriptInstance = 0xfeedeabf;

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcFridgeStorageDialog *__cdecl Create(); // 0x6fd7e2: a new dialog's +0x2c face, not counted

    cTSWinProcFridgeStorageDialog();                    // 0x6fd6cf
    ~cTSWinProcFridgeStorageDialog() noexcept override; // 0x6fd72b (deleting: 0x6fd772)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6fdb7a
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6fdbfa: attached

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x6fd910
    bool OnCommandA() override;               // slot 27, 0x6fd990: what was put in goes into the fridge
    void FillDialog() override;               // slot 30, 0x6fdb26: lists the food before the dialog runs

    // cTSWinProcTwoGridsDialogBase
    void PutInSelected() override;    // slot 31, 0x6fd916
    void TakeBackSelected() override; // slot 32, 0x6fda91
    void UpdateButtons() override;    // slot 33, 0x6fdbc7

    std::set<Item> mItems; // +0x30: what was put in

private:
    void UpdateAcceptButton();
};
static_assert(sizeof(cTSWinProcFridgeStorageDialog) == cTSWinProcFridgeStorageDialog::kSize, "size");
static_assert(offsetof(cTSWinProcFridgeStorageDialog, mItems) == 0x30, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcFridgeStorageDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFridgeStorageDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFridgeStorageDialog_face_vftable;
inline const void *cTSWinProcFridgeStorageDialog::OwnVTable() { return &ts2_cTSWinProcFridgeStorageDialog_vftable; }
inline const void *cTSWinProcFridgeStorageDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcFridgeStorageDialog_objectdialog_vftable;
}
inline const void *cTSWinProcFridgeStorageDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcFridgeStorageDialog_face_vftable;
}
