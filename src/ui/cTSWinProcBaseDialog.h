#pragma once
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcBaseDialog (0xc bytes' worth of base: cRZWinProc4's 8 plus the window at +8; RVAs 1.18.0.187): the window
// procedure of a dialog that owns one window. RTTI-only in the game (no vtable of its own: the derived classes' tables
// carry its bodies), so this is an abstract intermediate; the derived classes (cTSWinProcBaseUIDialog,
// cTSWinProcBaseObjectDialog, and the game-built dialogs under them) call the slot bodies below directly.
//
// Slots 6, 7, 13 and 26 to 28 override cRZWinProc4's; 25 (the script a dialog loads) is pure here; 29 and 30 are empty
// here and the derived classes fill them. The hooks (src/hook/tables/cTSWinProcBaseDialog.cpp) put each body, and
// the destructor body 0x6c9659 the derived destructors call, under the game-built derived objects too.
class cTSWinProcBaseDialog : public cRZWinProc4 {
public:
    static constexpr uint32_t kCommandPickWindow = 0x287259f6; // the command OnCommand hands to slot 26 (param1; param2 the id)
    static constexpr uint32_t kCommandShown = 0x11111111;      // slot 26's two ids (the game's literals)
    static constexpr uint32_t kCommandHidden = 0x22222222;

    cTSWinProcBaseDialog() = default;
    ~cTSWinProcBaseDialog() override; // 0x6c9659: releases the window, then cRZWinProc4's

    // slot 6, 0x7b2617 (ret 8): keeps the window (counted); true when it is not null.
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 7, 0x7b264c (ret 8): lets go of the window; true.
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 13, 0x7b2630 (ret 8): a message whose param1 is kCommandPickWindow goes to slot 26 with its param2; anything else false.
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;

    // slot 25 (0x8261ba, pure): the UI script instance the dialog's window comes from.
    virtual uint32_t GetScriptInstance() = 0;
    // slot 26, 0x7b24f0 (ret 4): kCommandShown runs slot 27, kCommandHidden slot 28; else false.
    virtual bool OnCommandId(uint32_t id);
    // slots 27 (0x7b2526) and 28 (0x7b2517): ask the service (ServiceCallWithHeld) with the window and 1 / 0; true.
    virtual bool OnCommandA();
    virtual bool OnCommandB();
    // slot 29 (shared nop here): false; the object dialog loads the window.
    virtual bool LoadWindows();
    // Slot 30: the dialog fills its window (nothing here). The object dialog calls it between showing the window and
    // running it modal.
    virtual void FillDialog();

    // 0x7b24b0: enables or disables a child of the window, at any depth; false without it or without a window.
    bool SetChildEnabled(uint32_t id, bool enabled);

    RZUnknownSlot mWindow{}; // +8: the dialog's window (counted)
};
static_assert(sizeof(cTSWinProcBaseDialog) == 0xc, "layout");
static_assert(offsetof(cTSWinProcBaseDialog, mWindow) == 8, "layout");

// The destructor as a C name for its hook row (`??1`, cTSWinProcBaseDialog.cpp, /alternatename).
extern "C" const uint8_t cTSWinProcBaseDialog_Destructor; // 0x6c9659

// The game's slot RVAs: `this` in ecx (a game-built derived object or ours), each running the member qualified.
struct cTSWinProcBaseDialogAdapters {
    using Self = cTSWinProcBaseDialog;
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x7b2617
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x7b264c
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);     // 0x7b2630
    static bool __fastcall OnCommandId(Self *self, void *, uint32_t id);                                       // 0x7b24f0
    static bool __fastcall OnCommandA(Self *self);                                                            // 0x7b2526
    static bool __fastcall OnCommandB(Self *self);                                                            // 0x7b2517
};
