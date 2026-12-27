#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include "game/owned.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZCallbackTimer.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUICommandTarget.h"

TS2_OWNED_STATIC(uint32_t, 10de524); // ui_secondary_button

// Asks whether a dialog's typed text is acceptable; the button named with it is enabled only while it is.
using DialogTextValidator = bool(__cdecl *)(const cIGZString *text);

// cITSWinPictureDialog (iid 0x2797d85a, 18 slots): the game's standard dialog, filled in by its caller.
class cITSWinPictureDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2797d85a;

    virtual cIGZWin *GetWindow() = 0;                                                    // slot 3
    virtual bool GetEditText(uint32_t id, cIGZString *text) = 0;                         // slot 4
    virtual void AddButton(const cIGZString *label, int32_t buttonId) = 0;               // slot 5
    virtual void AddPictureButton(uint32_t buttonId, uint32_t imageId) = 0;              // slot 6: at most one
    virtual void AddCloseBox(uint32_t buttonId) = 0;                                     // slot 7: slot 6 with the close box
    virtual void AddTextEdit(const cIGZString *initialText, uint32_t id) = 0;            // slot 8: at most one
    virtual void SetTextValidator(DialogTextValidator validator, uint32_t buttonId) = 0; // slot 9
    virtual void SetMessage(const cIGZString *message) = 0;                              // slot 10
    virtual void SetDialogArea(const int32_t *area) = 0;                                 // slot 11: cIGZWin slot 63
    virtual void SetPicture(cIGZBuffer *picture, const cGZRect *source) = 0;             // slot 12
    virtual void SetWholePicture(cIGZBuffer *picture) = 0;                               // slot 13
    virtual void SetKeyForButton(uint32_t buttonId, uint32_t key) = 0;                   // slot 14
    virtual void SetModeless(bool modeless) = 0;                                         // slot 15
    virtual void SetTimeout(uint32_t buttonId, uint32_t delay) = 0;                      // slot 16
    virtual void SetTitle(const cIGZString *title) = 0;                                  // slot 17
};

// cTSWinPictureDialog: the game's standard dialog window. A title, a message beside an optional picture (the message goes
// on below a picture it is taller than), an optional line of text to type and a row of buttons, sized to what it holds.
// It is also the message box the window toolkit asks for (cIGZWinMsgBox). RVAs are 1.18.0.187; class id 0x2797d85a.
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xdd9734, 180 slots), cITSWinPictureDialog at +0xf8 (0xdd9a08, 18 slots),
// cIGZWinMsgBox at +0xfc (0xdd9a54, 13 slots). Size 0x1a8 (deleting destructor 0x5c4bf6).
class cTSWinPictureDialog : public cGZWin, public cITSWinPictureDialog, public cIGZWinMsgBox {
public:
    static constexpr uint32_t kOriginalVTable = 0xdd9734;
    static constexpr uint32_t kOriginalDialogVTable = 0xdd9a08;
    static constexpr uint32_t kOriginalMsgBoxVTable = 0xdd9a54;
    static constexpr uint32_t kSize = 0x1a8;
    static const void *OwnVTable();
    static const void *OwnDialogVTable();
    static const void *OwnMsgBoxVTable();

    // How LayoutAndPlace places the dialog in the main window.
    enum Placement : uint32_t {
        kPlaceCentered = 0,
        kPlaceAtCorner = 1,     // a corner on the anchor's same corner
        kPlaceAboveOrBelow = 2, // centred, then moved clear of the anchor
    };

    static cITSWinPictureDialog *__cdecl Create(); // 0x5c62be: the COM factory

    cTSWinPictureDialog();                    // 0x5c457c
    ~cTSWinPictureDialog() noexcept override; // 0x5c4a8b (deleting: slot 170, 0x5c4bf6)
    cTSWinPictureDialog(const cTSWinPictureDialog &) = delete;
    cTSWinPictureDialog &operator=(const cTSWinPictureDialog &) = delete;

    // cIGZUnknown, shared by the three faces.
    bool QueryInterface(uint32_t riid, void **ppv) override;  // slot 0, 0x5c6a21 (thunks 0x5c6a76, 0x5c6a81)
    uint32_t AddRef() override { return cGZWin::AddRef(); }   // slot 1 (folded 0x15e520)
    uint32_t Release() override { return cGZWin::Release(); } // slot 2 (0x932619)

    // cGZWin overrides.
    bool DoMessage(cGZMessage *message) override;                                    // slot 3, 0x5c5d8a
    bool Activate() override;                                                        // slot 4, 0x5c6694
    bool Teardown() override;                                                        // slot 5, 0x5c6d49
    void SetAreaRect(const int32_t *rect) override;                                  // slot 63, 0x5c6acd
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // slot 64, 0x5c6af5
    bool Draw() override;                                                            // slot 101, 0x5c63ed
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                       // slot 151, 0x5c6368
    bool OnFocusGained(ifaces::cIGZWin *previous) override;                          // slot 153, 0x5c63b1
    bool OnMouseDown(int32_t, int32_t, uint32_t) override { return true; }           // slot 155 (folded 0x147a70)
    bool OnMouseUp(int32_t, int32_t, uint32_t) override { return true; }             // slot 157 (folded 0x147a70)
    bool OnCommand(uint32_t commandId, uint32_t buttonId) override;                  // slot 165, 0x5c634b

    // Its own virtuals.
    virtual void LayoutAndPlace();                                                   // slot 173, 0x5c5e1a
    virtual void CancelTimeout() { mTimeout.Stop(); }                                // slot 174, 0x5c630d
    virtual cIGZWinTextEdit *GetTextEdit(uint32_t) { return mTextEdit.Get(); }       // slot 175, 0x5c665e
    // Does nothing (folded 0x1b9a50).
    virtual void Unidentified176(uint32_t, uint32_t) {}                              // slot 176
    virtual void SetPlacement(uint32_t placement, const cGZRect *anchor);            // slot 177, 0x5c6bbe
    virtual void SetUnidentified19c(float value) { mUnidentified19c = value; }       // slot 178, 0x5c6d38
    virtual bool PressButton(uint32_t buttonId);                                     // slot 179, 0x5c5228

    // Slot 3 of both cITSWinPictureDialog and cIGZWinMsgBox (folded 0x5b8509; thunk 0x5c5203).
    cIGZWin *GetWindow() override { return this; }

    // cITSWinPictureDialog.
    bool GetEditText(uint32_t id, cIGZString *text) override;                              // slot 4, 0x5c6667
    void AddButton(const cIGZString *label, int32_t buttonId) override;                    // slot 5, 0x5c4c18
    void AddPictureButton(uint32_t buttonId, uint32_t imageId) override;                   // slot 6, 0x5c4e6b
    void AddCloseBox(uint32_t buttonId) override;                                          // slot 7, 0x5c4e5a
    void AddTextEdit(const cIGZString *initialText, uint32_t id) override;                 // slot 8, 0x5c4fda
    void SetTextValidator(DialogTextValidator validator, uint32_t buttonId) override;      // slot 9, 0x5c51a1
    void SetMessage(const cIGZString *message) override { mMessage->SetCaption(message); } // slot 10, 0x5c51fb
    void SetDialogArea(const int32_t *area) override { SetAreaRect(area); }                // slot 11 (thunk 0x5c6b4c)
    void SetPicture(cIGZBuffer *picture, const cGZRect *source) override;                  // slot 12, 0x5c6b7d
    void SetWholePicture(cIGZBuffer *picture) override;                                    // slot 13, 0x5c6b57
    void SetKeyForButton(uint32_t buttonId, uint32_t key) override { mKeyButtons[key] = buttonId; } // slot 14, 0x5c6b9d
    void SetModeless(bool modeless) override { mModeless = modeless; }                     // slot 15 (folded 0x5b9965)
    void SetTimeout(uint32_t buttonId, uint32_t delay) override;                           // slot 16, 0x5c6bf7
    void SetTitle(const cIGZString *title) override;                                       // slot 17, 0x5c6c08

    // cIGZWinMsgBox.
    bool InitText(const cIGZString *text, uint32_t style) override;                        // slot 4, 0x5c5742
    bool InitTextAndCaption(const cIGZString *text, const cIGZString *caption,
                            uint32_t style) override;                                      // slot 5, 0x5c529a
    bool ShutdownBox() override { return true; }                                           // slot 6 (folded 0x140fe0)
    void SetCaptionBackgroundColorRGB(uint8_t, uint8_t, uint8_t) override {}               // slot 7 (folded 0x377e0)
    void SetCaptionBackgroundColorNative(uint32_t) override {}                             // slot 8 (folded 0x300a0)
    cIGZWinBtn *GetFirstButton() override;                                                 // slot 9, 0x5c6562
    cIGZWinBtn *GetLastButton() override;                                                  // slot 10, 0x5c64d7
    cIGZWinText *GetCaptionLabel() override { return mTitle.Get(); }                       // slot 11 (folded 0x147a30)
    cIGZWinText *GetMessageLabel() override { return mMessage.Get(); }                     // slot 12 (folded 0x46390)

    cRZAutoRefCount<cIGZWinText> mTitle;               // +0x100
    cRZAutoRefCount<cIGZWinText> mMessage;             // +0x104
    cRZAutoRefCount<cIGZWinText> mOverflow;            // +0x108 what of the message does not fit beside the picture
    cRZAutoRefCount<cIGZWinBtn> mPictureButton;        // +0x10c the close box
    cRZAutoRefCount<cIGZWinTextEdit> mTextEdit;        // +0x110
    std::vector<cRZAutoRefCount<cIGZWinBtn>> mButtons; // +0x114 the row of buttons, left to right
    DialogTextValidator mTextValidator;                // +0x120
    uint32_t mValidatedButton;                         // +0x124 the button mTextValidator enables
    std::map<uint32_t, uint32_t> mKeyButtons;          // +0x128 the button each key presses
    cRZAutoRefCount<cIGZBuffer> mPicture;              // +0x130
    cGZRect mPictureSource;                            // +0x134 the part of mPicture that is drawn
    cRZAutoRefCount<cIGZBuffer> mBackground;           // +0x144 drawn as a nine-part frame
    cRZAutoRefCount<cIGZLegacyImage> mButtonImage;     // +0x148
    // Unused: Activate looks up UI image 0x11110001 for it and Teardown drops it; nothing draws it.
    cRZAutoRefCount<cIGZUnknown> mUnidentified14c;     // +0x14c
    uint32_t mTimeoutDelay;                            // +0x150 milliseconds, 0: none
    uint32_t mTimeoutButton;                           // +0x154 the button a timeout presses
    // Unused: 0 from the constructor (0x5c465b).
    uint32_t mUnidentified158;                         // +0x158
    cRZCallbackTimer mTimeout;                         // +0x15c
    bool mModeless;                                    // +0x184 LayoutAndPlace takes the modal flag off
    uint32_t mPlacement;                               // +0x188 Placement
    cGZRect mAnchor;                                   // +0x18c what SetPlacement places the dialog by
    // Unused: 2.0 from the constructor (0x5c497c), stored by slot 178, read by nothing in the class.
    float mUnidentified19c;                            // +0x19c
    uint32_t mPressCount;                              // +0x1a0 only the first press since LayoutAndPlace is reported
    cRZAutoRefCount<cITSUICommandTarget> mCommandTarget; // +0x1a4 lets the UI commands press the buttons by name

private:
    friend struct cTSWinPictureDialogAdapters;

    struct Size {
        int32_t width;
        int32_t height;
    };

    __declspec(noinline) void Layout();                  // 0x5c5790
    __declspec(noinline) bool MeasureTitle(Size *size);  // 0x5c701b
    __declspec(noinline) bool LayoutButtons(Size *size); // 0x5c6e51
    static void __cdecl OnTimeout(void *dialog);         // 0x5c70b3: mTimeout's callback

    // Parts of the above.
    void CheckText();
    cGZRect CornerPlacement();
    cGZRect AboveOrBelowPlacement();
    void AddLabelledButton(uint16_t table, uint16_t entry, uint32_t group, uint32_t buttonId);
};

static_assert(sizeof(cTSWinPictureDialog) == cTSWinPictureDialog::kSize, "cTSWinPictureDialog size");
static_assert(offsetof(cTSWinPictureDialog, mTitle) == 0x100, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mMessage) == 0x104, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mOverflow) == 0x108, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mPictureButton) == 0x10c, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mTextEdit) == 0x110, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mButtons) == 0x114, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mTextValidator) == 0x120, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mValidatedButton) == 0x124, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mKeyButtons) == 0x128, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mPicture) == 0x130, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mPictureSource) == 0x134, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mBackground) == 0x144, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mButtonImage) == 0x148, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mUnidentified14c) == 0x14c, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mTimeoutDelay) == 0x150, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mTimeoutButton) == 0x154, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mUnidentified158) == 0x158, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mTimeout) == 0x15c, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mModeless) == 0x184, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mPlacement) == 0x188, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mAnchor) == 0x18c, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mUnidentified19c) == 0x19c, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mPressCount) == 0x1a0, "cTSWinPictureDialog layout");
static_assert(offsetof(cTSWinPictureDialog, mCommandTarget) == 0x1a4, "cTSWinPictureDialog layout");

namespace ui_text {

// 0x7432c8: the width of the widest word of `text` in the font `fontId`, 0 without that font. Words end at white space
// and at every byte past ASCII.
uint32_t __cdecl LongestWordWidth(const cIGZString *text, uint32_t fontId);

} // namespace ui_text

extern "C" const OwnedVTable ts2_cTSWinPictureDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinPictureDialog_dialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinPictureDialog_msgbox_vftable;
inline const void *cTSWinPictureDialog::OwnVTable() { return &ts2_cTSWinPictureDialog_vftable; }
inline const void *cTSWinPictureDialog::OwnDialogVTable() { return &ts2_cTSWinPictureDialog_dialog_vftable; }
inline const void *cTSWinPictureDialog::OwnMsgBoxVTable() { return &ts2_cTSWinPictureDialog_msgbox_vftable; }

// The class's code under plain function types, for the differential tests.
struct cTSWinPictureDialogAdapters {
    static cTSWinPictureDialog *__fastcall Construct(void *memory, void *edx);
    static void __fastcall Layout(cTSWinPictureDialog *self, void *edx);
    static bool __fastcall MeasureTitle(cTSWinPictureDialog *self, void *edx, int32_t *size);
    static bool __fastcall LayoutButtons(cTSWinPictureDialog *self, void *edx, int32_t *size);
    static void __cdecl OnTimeout(void *dialog);
};
