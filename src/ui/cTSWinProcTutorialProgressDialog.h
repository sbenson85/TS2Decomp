#pragma once
#include "game/owned.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
}

namespace ui_text {

// 0x935247 (40 bytes, __cdecl): finds child `childId` recursively under `window` and sets its caption to `caption`.
// Returns true if found, false otherwise.
bool __cdecl SetChildCaption(ifaces::cIGZWin *window, uint32_t childId, const cIGZString *caption);

} // namespace ui_text

// cTSWinProcTutorialProgressDialog (0x34 bytes; RVAs 1.18.0.187): cRZWinProc4 (game vtable 0xe01cbc, 30 slots). The
// tutorial's progress panel ("step n of m" window shown over the game). Loads its layout from UI script 0x2cdb7cbd,
// formats the step counter and optional illustration/wrapped body text, and optionally runs modally while pausing the
// main toolbar.
//   +8    mLoaded: set once Show has built and displayed the layout
//   +0xc  mWindow: the attached window (counted), set by OnGenMessage5 (slot 6), cleared by OnGenMessage6 (slot 7)
//   +0x10 mControls: the loaded control set (counted), dropped by Unload
//   +0x14 mText: the caption format template cached from child 0xa9000007 (cRZString, 0x20 bytes)
class cTSWinProcTutorialProgressDialog : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x34;
    static constexpr uint32_t kOriginalVTable = 0xe01cbc;
    static const void *OwnVTable();

    cTSWinProcTutorialProgressDialog();           // 0x7c8773
    ~cTSWinProcTutorialProgressDialog() override; // 0x7c87b1 (deleting: slot 5, 0x7c881d)

    cTSWinProcTutorialProgressDialog(const cTSWinProcTutorialProgressDialog &) = delete;
    cTSWinProcTutorialProgressDialog &operator=(const cTSWinProcTutorialProgressDialog &) = delete;

    // cRZWinProc4 overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7c883c
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7c9350
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7 (folded 0x674378)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x7c9361

    // Dialog-specific virtuals (slots 25..29)
    // Slot 25 does nothing and answers true (folded 0x144910); cTSTutorialManager calls it on the panel it makes and
    // ignores the answer.
    virtual bool UnidentifiedProgress25() { return true; } // slot 25 (folded 0x144910)
    virtual bool Dismiss();                                // slot 26, 0x7c9348
    // slot 27, 0x7c8947 (ret 0x1c): loads UI script 0x2cdb7cbd, populates title/step/picture/body text, resizes the
    // dialog + scrollbar, positions it in the top-right corner, and optionally runs modally.
    // The one caller (cTSTutorialManager::ShowMessage) gives the played episode's title first; 0x7c8947 never reads it.
    virtual bool Show(const cIGZString *episodeTitle, const cIGZString *title, const cRZString *bodyText,
                      uint32_t pictureInstance, int32_t step, int32_t total, bool modal);
    virtual bool Unload();             // slot 28, 0x7c8891
    virtual void SetShown(bool shown); // slot 29, 0x7c8924

    uint8_t mLoaded;             // +0x08
    RZUnknownSlot mWindow;       // +0x0c
    RZUnknownSlot mControls;     // +0x10
    cRZString mText;             // +0x14
};
static_assert(sizeof(cTSWinProcTutorialProgressDialog) == cTSWinProcTutorialProgressDialog::kSize, "layout");
static_assert(offsetof(cTSWinProcTutorialProgressDialog, mLoaded) == 0x08, "layout");
static_assert(offsetof(cTSWinProcTutorialProgressDialog, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcTutorialProgressDialog, mControls) == 0x10, "layout");
static_assert(offsetof(cTSWinProcTutorialProgressDialog, mText) == 0x14, "layout");

extern "C" const uint8_t cTSWinProcTutorialProgressDialog_Constructor; // 0x7c8773
extern "C" const uint8_t cTSWinProcTutorialProgressDialog_Destructor;  // 0x7c87b1

extern "C" const OwnedVTable ts2_cTSWinProcTutorialProgressDialog_vftable;
inline const void *cTSWinProcTutorialProgressDialog::OwnVTable()
{
    return &ts2_cTSWinProcTutorialProgressDialog_vftable;
}

namespace cTSWinProcTutorialProgressDialogAdapters {
cTSWinProcTutorialProgressDialog *__fastcall DeletingDestruct(void *self, void *, uint32_t flags); // 0x7c881d
bool __fastcall DoWinProcMessage(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message); // 0x7c883c
bool __fastcall OnGenMessage5(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message);    // 0x7c9350
bool __fastcall OnCommand(void *self, void *, ifaces::cIGZWin *window, WindowMessage *message);        // 0x7c9361
bool __fastcall Dismiss(void *self, void *);                                                           // 0x7c9348
bool __fastcall Show(void *self, void *, const cIGZString *episodeTitle, const cIGZString *title, const cRZString *bodyText,
                     uint32_t pictureInstance, int32_t step, int32_t total, uint32_t modal);           // 0x7c8947
bool __fastcall Unload(void *self, void *);                                                            // 0x7c8891
void __fastcall SetShown(void *self, void *, uint32_t shown);                                          // 0x7c8924
} // namespace cTSWinProcTutorialProgressDialogAdapters
