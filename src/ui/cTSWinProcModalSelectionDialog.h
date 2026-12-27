#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h" // cGZPoint
#include "gz/cIGZUnknown.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;

// The dialog's own face (+8, iid 0x0ba6a8a5, 5 slots).
class cITSWinProcModalSelectionDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0ba6a8a5;
    static constexpr uint32_t kClassId = 0x0ba6a89f;

    // The point of the dialog that is put where the caller says.
    enum Anchor : uint32_t {
        kTopLeft = 0,
        kTop = 1,
        kTopRight = 2,
        kLeft = 3,
        kRight = 4,
        kBottomLeft = 5,
        kBottom = 6,
        kBottomRight = 7,
    };

    // Slot 3: builds the dialog's window from a UI script. *controls, which the caller lets go of, owns the window.
    virtual bool LoadWindow(uint32_t scriptId, cIGZScriptableControlSet **controls) = 0;
    // Slot 4: lets the player choose one of the buttons, whose ids run from 1 to `count`; the button `selected` is on when
    // it opens. The id of the button that was clicked, or 0.
    virtual uint32_t Choose(uint32_t selected, uint32_t count, const cGZPoint *position, uint32_t anchor) = 0;
};

// cTSWinProcModalSelectionDialog (0x14 bytes; RVAs 1.18.0.187): a panel of buttons that pops up at a point and goes away
// with a click on one of them, or outside it.
//   +0x00 cRZWinProc4 (game vtable 0xde4ca0, 29 slots)
//   +0x08 cITSWinProcModalSelectionDialog (0xde4d18, 5 slots)
//
// Standalone shape: every instance comes from the COM factory 0x6320a4, which is hooked.
class cTSWinProcModalSelectionDialog : public cRZWinProc4, public cITSWinProcModalSelectionDialog {
public:
    static constexpr uint32_t kSize = 0x14;
    static constexpr uint32_t kOriginalVTable = 0xde4ca0;
    static constexpr uint32_t kOriginalFaceVTable = 0xde4d18;

    static constexpr uint32_t kNothingChosen = 0;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcModalSelectionDialog *__cdecl Create(); // 0x6320a4: a new dialog's own face, not counted

    cTSWinProcModalSelectionDialog(); // 0x632018 (deleting destructor 0x632046)

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6321a7
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x632065: all of it is hit
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x63227a: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7 (folded 0x6322b6): detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13 (folded 0x5d6cc9)
    bool OnMouseDown(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys) override; // slot 17, 0x6322bf
    bool OnMouseDownR(ifaces::cIGZWin *window, int32_t x, int32_t y, uint32_t keys) override; // slot 18: the same

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);  // slot 25, 0x63229a: the choice is made
    virtual void MoveWindow(const cGZPoint *position, uint32_t anchor);           // slot 26, 0x632311: and to the front
    virtual void ShowSelection(uint32_t selected, uint32_t count);                // slot 27, 0x6323a3
    virtual void HideWindow();                                                    // slot 28, 0x632393

    // cITSWinProcModalSelectionDialog
    bool LoadWindow(uint32_t scriptId, cIGZScriptableControlSet **controls) override;                         // 0x6320e7
    uint32_t Choose(uint32_t selected, uint32_t count, const cGZPoint *position, uint32_t anchor) override; // 0x6321ec

    ifaces::cIGZWin *mWindow = nullptr; // +0x0c, not counted
    bool mBusy = false;                 // +0x10: Choose is running
};
static_assert(sizeof(cTSWinProcModalSelectionDialog) == cTSWinProcModalSelectionDialog::kSize, "size");
static_assert(offsetof(cTSWinProcModalSelectionDialog, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcModalSelectionDialog, mBusy) == 0x10, "layout");

extern "C" const uint8_t cTSWinProcModalSelectionDialog_Constructor; // 0x632018
extern "C" const OwnedVTable ts2_cTSWinProcModalSelectionDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcModalSelectionDialog_face_vftable;
inline const void *cTSWinProcModalSelectionDialog::OwnVTable() { return &ts2_cTSWinProcModalSelectionDialog_vftable; }
inline const void *cTSWinProcModalSelectionDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcModalSelectionDialog_face_vftable;
}
