#pragma once
#include "ui/cTSWinProcTwoGridsDialogBase.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cITSWinProcJuicerDialog (iid 0x523116c0): nothing beyond cIGZUnknown.
class cITSWinProcJuicerDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x523116c0;
};

// cTSWinProcJuicerDialog (0x44 bytes; RVAs 1.18.0.187): puts food from the Sim's inventory into the juicer, as much as it
// holds; or empties the juicer, when all of what is in it has to be taken out.
//   +0x00 cTSWinProcTwoGridsDialogBase (vtable 0xdf1384, 34 slots; +0x0c cITSObjectDialog 0xdf1410, 13 slots)
//   +0x2c cITSWinProcJuicerDialog (vtable 0xdf1448, 3 slots)
class cTSWinProcJuicerDialog : public cTSWinProcTwoGridsDialogBase, public cITSWinProcJuicerDialog {
public:
    static constexpr uint32_t kSize = 0x44;
    static constexpr uint32_t kOriginalVTable = 0xdf1384;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf1410;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf1448;

    static constexpr uint32_t kScriptInstance = 0xdafeaa01;

    // The arguments of the Sim the dialog is for.
    enum Argument : int16_t { kModeArgument = 0, kCountArgument = 1, kCapacityArgument = 2 };
    static constexpr int16_t kEmptyMode = 1; // of kModeArgument; anything else fills the juicer

    static constexpr int16_t kContentsArray = 0; // the juicer's object array with what is in it

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcJuicerDialog *__cdecl Create(); // 0x70070c: a new dialog's +0x2c face, not counted

    cTSWinProcJuicerDialog();                    // 0x700613
    ~cTSWinProcJuicerDialog() noexcept override; // 0x700652 (deleting: 0x700679)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x700a1a
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6fdbfa: attached

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x70074f
    bool OnCommandA() override;               // slot 27, 0x7007db: the juicer takes the items in, or gives them out
    void FillDialog() override;               // slot 30, 0x70092b: fills the grids before the dialog runs

    // cITSObjectDialog
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x700aa8

    // cTSWinProcTwoGridsDialogBase
    void PutInSelected() override;    // slot 31, 0x700755
    void TakeBackSelected() override; // slot 32, 0x7008af
    void UpdateButtons() override;    // slot 33, 0x700b15

    bool mIsFilling = true;   // +0x30: false when the juicer is emptied
    uint16_t mCount = 0;      // +0x32: what is in the juicer, with what the player put in
    uint16_t mCapacity = 0;   // +0x34
    std::vector<Item> mItems; // +0x38: what was put in; or, emptying, what was taken out (without tokens)

private:
    bool RemoveItem(int32_t objectId); // 0x700a67: false when it is not among mItems
};
static_assert(sizeof(cTSWinProcJuicerDialog) == cTSWinProcJuicerDialog::kSize, "size");
static_assert(offsetof(cTSWinProcJuicerDialog, mIsFilling) == 0x30, "layout");
static_assert(offsetof(cTSWinProcJuicerDialog, mCount) == 0x32, "layout");
static_assert(offsetof(cTSWinProcJuicerDialog, mCapacity) == 0x34, "layout");
static_assert(offsetof(cTSWinProcJuicerDialog, mItems) == 0x38, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcJuicerDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcJuicerDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcJuicerDialog_face_vftable;
inline const void *cTSWinProcJuicerDialog::OwnVTable() { return &ts2_cTSWinProcJuicerDialog_vftable; }
inline const void *cTSWinProcJuicerDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcJuicerDialog_objectdialog_vftable;
}
inline const void *cTSWinProcJuicerDialog::OwnFaceVTable() { return &ts2_cTSWinProcJuicerDialog_face_vftable; }
