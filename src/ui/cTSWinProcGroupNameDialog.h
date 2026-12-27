#pragma once
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cTSWinProcManageGroups; // the panel this dialog serves (src/ui/cTSWinProcManageGroups.h)

// cTSWinProcGroupNameDialog (0x1c bytes; RVAs 1.18.0.187): cRZWinProc4 (game vtable 0xdeeda8, 32 slots). The small
// window that asks the player for a group's name on behalf of the Manage Groups panel: a text edit and two buttons.
//   +0x08 mOwner      the panel (not counted; set by Attach, cleared by Detach)
//   +0x0c mWindow     the dialog's window (counted)
//   +0x10 mFirstButton, +0x14 mSecondButton  the two buttons (children 0xa000 and 0xa001; counted)
//   +0x18 mNameEdit   the text edit (child 1; counted)
//
// A real class: the constructor, destructor body and slots are hooked to ours (the panel builds the dialog in game
// code); the deleting destructor (0x6e6c85) is the base vtable's only and is trapped. Slot 13 is the shared 0x62d007
// body in the game; here the class overrides it with the same behaviour. Slot 29 is the shared 0x145770 getter.
class cTSWinProcGroupNameDialog : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x1c;
    static constexpr uint32_t kOriginalVTable = 0xdeeda8;
    static const void *OwnVTable();

    static constexpr uint32_t kCommandControl = 0x287259f6; // the window's command (param1); the control's id is param2
    static constexpr uint32_t kFirstButtonId = 0xa000, kSecondButtonId = 0xa001;
    static constexpr uint32_t kEscape = 0x1b;

    cTSWinProcGroupNameDialog();           // 0x6e6709
    ~cTSWinProcGroupNameDialog() override; // 0x6e69de: lets go of the edit, both buttons and the window, then cRZWinProc4's

    cTSWinProcGroupNameDialog(const cTSWinProcGroupNameDialog &) = delete;
    cTSWinProcGroupNameDialog &operator=(const cTSWinProcGroupNameDialog &) = delete;

    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x6e793d (ret 8): Escape (a key press of 0x1b) cancels; everything else is cRZWinProc4's.
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 6, 0x6e9e4d (ret 8): keeps the window (counted) and finds the two buttons and the edit again; true.
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 7, 0x6ea727 (ret 8): lets go of the window and the controls; true.
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 13 (the game's shared 0x62d007, ret 8): the control command goes to OnButton; anything else false.
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;

    // slot 25, 0x6ea4da (ret 8): a button's press: the first accepts, the second cancels; false without a window or for
    // another control.
    virtual bool OnButton(ifaces::cIGZWin *window, WindowMessage *message);
    // slot 26, 0x6e99f5: forgets the panel and tells the service the window is done with (ServiceCallWithHeld).
    virtual void Detach();
    // slot 27, 0x6e7d60 (ret 4): remembers the panel and loads the dialog's script over the panel's window with this as
    // its procedure.
    virtual void Attach(cTSWinProcManageGroups *owner);
    // slot 28, 0x6e976a (ret 4): shows the dialog with `name` in the edit (selected and focused), centred in the panel's
    // window; true.
    virtual bool Show(const cIGZString *name);
    // slot 29 (the game's shared 0x145770): the dialog's window.
    virtual void *GetWindow() { return mWindow.mObject; }
    // slot 30, 0x6e8a2f: the edit's text goes to the panel, then the window hides; false without a window.
    virtual bool Accept();
    // slot 31, 0x6e84a3: tells the panel nothing was named, then the window hides; false without a window.
    virtual bool Cancel();

    cTSWinProcManageGroups *mOwner = nullptr; // +0x08 (DEVIATION(init): the original constructor leaves it as it was)
    RZUnknownSlot mWindow{};                  // +0x0c
    RZUnknownSlot mFirstButton{};             // +0x10
    RZUnknownSlot mSecondButton{};            // +0x14
    RZUnknownSlot mNameEdit{};                // +0x18
};
static_assert(sizeof(cTSWinProcGroupNameDialog) == cTSWinProcGroupNameDialog::kSize, "layout");
static_assert(offsetof(cTSWinProcGroupNameDialog, mOwner) == 0x8, "layout");
static_assert(offsetof(cTSWinProcGroupNameDialog, mWindow) == 0xc, "layout");
static_assert(offsetof(cTSWinProcGroupNameDialog, mFirstButton) == 0x10, "layout");
static_assert(offsetof(cTSWinProcGroupNameDialog, mSecondButton) == 0x14, "layout");
static_assert(offsetof(cTSWinProcGroupNameDialog, mNameEdit) == 0x18, "layout");

extern "C" const uint8_t cTSWinProcGroupNameDialog_Constructor; // 0x6e6709
extern "C" const uint8_t cTSWinProcGroupNameDialog_Destructor;  // 0x6e69de

extern "C" const OwnedVTable ts2_cTSWinProcGroupNameDialog_vftable;
inline const void *cTSWinProcGroupNameDialog::OwnVTable() { return &ts2_cTSWinProcGroupNameDialog_vftable; }

// The game's slot RVAs: `this` in ecx, each running the member qualified.
struct cTSWinProcGroupNameDialogAdapters {
    using Self = cTSWinProcGroupNameDialog;
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x6e793d
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);    // 0x6e9e4d
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);    // 0x6ea727
    static bool __fastcall OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);         // 0x6ea4da
    static void __fastcall Detach(Self *self);                                                                    // 0x6e99f5
    static void __fastcall Attach(Self *self, void *, cTSWinProcManageGroups *owner);                             // 0x6e7d60
    static bool __fastcall Show(Self *self, void *, const cIGZString *name);                                      // 0x6e976a
    static bool __fastcall Accept(Self *self);                                                                    // 0x6e8a2f
    static bool __fastcall Cancel(Self *self);                                                                    // 0x6e84a3
};
