#pragma once
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;

// cITSWinProcBulldozeDialog (iid 0x8bf573c9, 5 slots): the bulldoze confirmation dialog as the game asks for it: load
// the window, then show it modally for a lot.
class cITSWinProcBulldozeDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x8bf573c9;

    // slot 3, 0x7b03ed (ret 4): loads the dialog's script into *out, takes its first window out of its parent and makes
    // this its window procedure; false when anything of that fails.
    virtual bool LoadWindow(cIGZScriptableControlSet **out) = 0;
    // slot 4, 0x7b04f4 (ret 4): words the dialog for the lot called `lotName`, centres it in the main window and runs it
    // modally; the result of the modal run. Zero (nothing shown) when there is no window, a run is under way, or there
    // is no window manager.
    virtual uint32_t Show(const cIGZString *lotName) = 0;
};

// cTSWinProcBulldozeDialog (0x2c bytes; RVAs 1.18.0.187): cRZWinProc4 (game vtable 0xdff5ac, 26 slots) and
// cITSWinProcBulldozeDialog (0xdff618 at +8). What the bulldoze tool shows before it removes a lot: a window with two
// texts and a lower panel; the texts say whether the lot is a home with or without a family, or a community lot, and the
// panel moves up or down to meet them.
//   +0x0c mBusy          a modal run is under way (the face's byte at +4)
//   +0x10 mMode          1..4: which wording was chosen (set by ArrangeForLot); 0 before a lot is shown
//   +0x14 mTopGap        the panel's top below the second text's bottom, measured when the window arrives
//   +0x18 mBottomGap     the window's height below the panel's bottom, measured when the window arrives
//   +0x1c mWindow        the dialog's window (counted)
//   +0x20 mFirstText     the first text window (child 0xa1; counted)
//   +0x24 mSecondText    the second text window (child 0xa2; counted)
//   +0x28 mPanel         the lower panel (child 0xa3; counted)
//
// A real class: the constructor, destructor body and slots are hooked to ours (the bulldoze tool's game-built dialog
// calls them); the deleting destructor (0x7b007b) is the base vtable's only and is trapped. Slot 13 is the shared
// 0x5d6cc9 body in the game; here the class overrides it with the same behaviour.
class cTSWinProcBulldozeDialog : public cRZWinProc4, public cITSWinProcBulldozeDialog {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalVTable = 0xdff5ac;
    static constexpr uint32_t kOriginalFaceVTable = 0xdff618;
    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    // The command the window sends a dialog (param1), with the control's id in param2 (the buttons' ids below).
    static constexpr uint32_t kCommandControl = 0x287259f6;
    static constexpr uint32_t kButtonA = 0xa1, kButtonB = 0xa2, kButtonC = 0xa3;
    // What the controls' ids ask of the service: the answers the tool reads back (our names).
    static constexpr uint32_t kAnswerFirst = 1, kAnswerThird = 3, kAnswerFourth = 4, kAnswerCancel = 0;

    cTSWinProcBulldozeDialog();           // 0x7affb5
    ~cTSWinProcBulldozeDialog() override; // 0x7affff: lets go of the panel, both texts and the window, then cRZWinProc4's

    cTSWinProcBulldozeDialog(const cTSWinProcBulldozeDialog &) = delete;
    cTSWinProcBulldozeDialog &operator=(const cTSWinProcBulldozeDialog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0 (0x7b04af; the face's thunk goes here)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 6, 0x7b060b (ret 8): keeps the window (counted); false without one. Otherwise finds the three child controls
    // (iid 0x22ba0121) and measures the panel's gaps.
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 7, 0x7b0765 (ret 8): lets go of the window and the three controls; true.
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 13 (the game's shared 0x5d6cc9, ret 8): the control command goes to OnButton; anything else false.
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;

    // slot 25, 0x7b0702 (ret 8): a control's press; asks the service (ServiceCallWithHeld) with the window and the
    // answer that control means in this wording; false without a window or for an unknown control.
    virtual bool OnButton(ifaces::cIGZWin *window, WindowMessage *message);

    // cITSWinProcBulldozeDialog
    bool LoadWindow(cIGZScriptableControlSet **out) override; // 0x7b03ed
    uint32_t Show(const cIGZString *lotName) override;        // 0x7b04f4

    // 0x7b009a (ret 4): picks the wording for the lot named `lotName` (its family, and a flag of the lot's), shows or
    // hides the two texts to match, and moves the lower panel and the window's height to fit.
    void ArrangeForLot(const cIGZString *lotName);

    bool mBusy = false;               // +0x0c
    uint32_t mMode = 0;               // +0x10 (DEVIATION(init): the original constructor leaves +0x10..+0x18 as they were)
    int32_t mTopGap = 0;              // +0x14
    int32_t mBottomGap = 0;           // +0x18
    RZUnknownSlot mWindow{};          // +0x1c
    RZUnknownSlot mFirstText{};       // +0x20
    RZUnknownSlot mSecondText{};      // +0x24
    RZUnknownSlot mPanel{};           // +0x28
};
static_assert(sizeof(cTSWinProcBulldozeDialog) == cTSWinProcBulldozeDialog::kSize, "layout");
static_assert(offsetof(cTSWinProcBulldozeDialog, mBusy) == 0xc, "layout");
static_assert(offsetof(cTSWinProcBulldozeDialog, mMode) == 0x10, "layout");
static_assert(offsetof(cTSWinProcBulldozeDialog, mTopGap) == 0x14, "layout");
static_assert(offsetof(cTSWinProcBulldozeDialog, mBottomGap) == 0x18, "layout");
static_assert(offsetof(cTSWinProcBulldozeDialog, mWindow) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcBulldozeDialog, mFirstText) == 0x20, "layout");
static_assert(offsetof(cTSWinProcBulldozeDialog, mSecondText) == 0x24, "layout");
static_assert(offsetof(cTSWinProcBulldozeDialog, mPanel) == 0x28, "layout");

extern "C" const uint8_t cTSWinProcBulldozeDialog_Constructor; // 0x7affb5
extern "C" const uint8_t cTSWinProcBulldozeDialog_Destructor;  // 0x7affff

extern "C" const OwnedVTable ts2_cTSWinProcBulldozeDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBulldozeDialog_face_vftable;
inline const void *cTSWinProcBulldozeDialog::OwnVTable() { return &ts2_cTSWinProcBulldozeDialog_vftable; }
inline const void *cTSWinProcBulldozeDialog::OwnFaceVTable() { return &ts2_cTSWinProcBulldozeDialog_face_vftable; }

// The game's slot RVAs: `this` in ecx (the face's address for the face bodies), each running the member qualified.
struct cTSWinProcBulldozeDialogAdapters {
    using Self = cTSWinProcBulldozeDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);                       // 0x7b04af
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x7b060b
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x7b0765
    static bool __fastcall OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);      // 0x7b0702
    static bool __fastcall LoadWindow(cITSWinProcBulldozeDialog *face, void *, cIGZScriptableControlSet **out); // 0x7b03ed
    static uint32_t __fastcall Show(cITSWinProcBulldozeDialog *face, void *, const cIGZString *lotName);       // 0x7b04f4
    static void __fastcall ArrangeForLot(Self *self, void *, const cIGZString *lotName);                       // 0x7b009a
};
