#pragma once
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcBaseDialog.h"

class cIGZScriptableControlSet;

// cTSWinProcBaseUIDialog (0x14 bytes; game vtable 0xe00060, 31 slots; RVAs 1.18.0.187): cTSWinProcBaseDialog with the
// UI script's controls, the loading of the window and the modal run. Nothing of its own overrides a slot: the derived
// classes fill 25 and the rest, and ours is abstract for the same reason (slot 25 stays pure).
//
// A real class: the constructor and the destructor body are hooked to ours by C names, so the derived game-built
// dialogs run ours; the deleting destructor (slot 5, 0x7baa3d) is only the base vtable's.
class cTSWinProcBaseUIDialog : public cTSWinProcBaseDialog {
public:
    static constexpr uint32_t kSize = 0x14;
    static constexpr uint32_t kOriginalVTable = 0xe00060;
    static const void *OwnVTable();

    cTSWinProcBaseUIDialog();                    // 0x7baa07
    ~cTSWinProcBaseUIDialog() noexcept override; // 0x6c969d: releases the controls, then cTSWinProcBaseDialog's
    // Slots 6, 7 and 13 are cTSWinProcBaseDialog's (0x7b2617, 0x7b264c, 0x7b2630), kept as they are.

    cTSWinProcBaseUIDialog(const cTSWinProcBaseUIDialog &) = delete;
    cTSWinProcBaseUIDialog &operator=(const cTSWinProcBaseUIDialog &) = delete;

    // 0x7baac4: builds the window of the dialog's script (slot 25), takes it from its parent and becomes its window
    // procedure; false without the script, the window or that. The window comes back through slot 6.
    bool LoadWindow();
    // 0x7baa5c: places the window against the main window by the `placement` bits (cIGZWin slot 70; 0 leaves it where it
    // is) and runs it modally; what it was closed with, or 0 when it is not loaded or running already.
    uint32_t RunModal(uint32_t placement);

    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // +0xc: the script's
    bool mIsRunning = false;                             // +0x10
};
static_assert(sizeof(cTSWinProcBaseUIDialog) == cTSWinProcBaseUIDialog::kSize, "layout");
static_assert(offsetof(cTSWinProcBaseUIDialog, mControls) == 0xc, "layout");
static_assert(offsetof(cTSWinProcBaseUIDialog, mIsRunning) == 0x10, "layout");

extern "C" const uint8_t cTSWinProcBaseUIDialog_Constructor; // 0x7baa07
extern "C" const uint8_t cTSWinProcBaseUIDialog_Destructor;  // 0x6c969d

extern "C" const OwnedVTable ts2_cTSWinProcBaseUIDialog_vftable;
inline const void *cTSWinProcBaseUIDialog::OwnVTable() { return &ts2_cTSWinProcBaseUIDialog_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcBaseUIDialog.cpp): the derived dialogs' code calls the last two directly.
struct cTSWinProcBaseUIDialogAdapters {
    using Self = cTSWinProcBaseUIDialog;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags); // 0x7baa3d
    static bool __fastcall LoadWindow(Self *self);                                 // 0x7baac4
    static uint32_t __fastcall RunModal(Self *self, void *, uint32_t placement);   // 0x7baa5c
};
