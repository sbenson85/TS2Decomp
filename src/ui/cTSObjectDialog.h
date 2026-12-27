#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSWinObjectDialogWrapper.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

class cITSObjectSelector;
struct DialogPrimitiveParameters;
namespace ifaces {
class cTSObject;
class cTSTreeStackElem;
} // namespace ifaces

// How long an object dialog stays up without an answer, in milliseconds: a fixed part, and more for each character of
// the message. Read from the tuning constants the first time a dialog is filled in (0 until then).
TS2_OWNED_STATIC(int32_t, 10dc514);
TS2_OWNED_STATIC(int32_t, 10dc518);

// cTSObjectDialog (0xf8 bytes, class id 0x3798e2db; RVAs 1.18.0.187): the dialog the dialog primitive of a behaviour
// script opens for an object. It has a title, a message with an optional picture, and one to three buttons or a line of
// text to type; the script then asks which button closed it. The window itself is a cTSWinObjectDialogWrapper, which
// tells the dialog about the button.
//
// One face, cITSObjectDialog (vtable 0xde18a4, 16 slots). Standalone shape: the constructor, the destructor and every
// slot body of the class's own are hooked to ours. Bodies the linker folded with other classes' are overridden here and
// not hooked (docs/subsystems/ui-game.md).
class cTSObjectDialog : public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0xf8;
    static constexpr uint32_t kOriginalVTable = 0xde18a4;

    // The buttons of the window. With the state kIdle or kOpen the dialog is not answered; an answer is its button's id.
    enum Button : uint32_t { kFirstButton = 2, kSecondButton = 3, kThirdButton = 4 };

    // What the dialog asks for (DialogPrimitiveParameters::mType).
    enum Type : uint32_t {
        kNotice = 0,       // one button
        kTwoButtons = 1,
        kThreeButtons = 2,
        kTextEntry = 3,    // one button and a line of text
        kNoTimeout = 4,    // one button, and up until it is pressed
    };

    static const void *OwnVTable();
    static cITSObjectDialog *__cdecl Create(); // 0x6158d1: the COM factory

    cTSObjectDialog(); // 0x614ff3

    cTSObjectDialog(const cTSObjectDialog &) = delete;
    cTSObjectDialog &operator=(const cTSObjectDialog &) = delete;

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x615964
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x151900

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t buttonId) override; // slot 3, 0x6152f0: the window's button was pressed
    void UnidentifiedObjectDialog4(uint32_t selector) override; // slot 4, folded 0x149c60: the subject, a cITSObjectSelector
    void SetTarget(cTSObject *target) override;                 // slot 5, 0x6159ad
    // slot 6, 0x6159ce: takes the texts, the type and the picture from the parameters of the dialog primitive (a
    // DialogPrimitiveParameters) that the tree frame `object` is at. Call it once: the labels add to the ones there.
    void Bind(cITSObjectHandle *object, const void *parameters) override;
    uint32_t GetState() override { return mState; }             // slot 7, folded 0x254bc0
    bool Show() override;                                       // slot 8, 0x616523: whether the dialog was modal
    void Accept() override;                                     // slot 9, 0x615170: closes without an answer
    void MarkClosed() override;                                 // slot 10, 0x61598c: the answer has been used
    cRZString &GetName() override { return mTypedText; }        // slot 11, folded 0x60d707
    cTSObject *GetTarget() override;                            // slot 12, folded 0x46390

    virtual ~cTSObjectDialog() noexcept;                        // slot 13 (deleting 0x61514e; the body 0x615085)
    virtual uint32_t GetType() { return mType; }                // slot 14, folded 0x142860
    virtual bool IsAnswerIgnored() { return mAnswerIgnored; }   // slot 15, 0x61590c (7 bytes)

    // 0x61542d: draws the 40 x 40 thumbnail of an object or a Sim on the dialog's picture frame. False when the picture
    // could not be made; true also when there was nothing to draw it from.
    bool LoadPicture(cITSObjectSelector *selector);
    void FillWindow(); // 0x6161a5: gives the new window its buttons, texts, keys and timeout
    void LoadDefaultLabel(cRZString *label, uint16_t entry); // 0x615913: one of the game's own button labels
    // 0x615229: appends the entry of the dialog's string table in `group`, or without a text there `fallback`.
    static void AppendDialogText(uint32_t group, cIGZString *out, uint32_t entry, const char *fallback);

    uint32_t mRefCount = 0;                           // +0x04
    ifaces::cTSObject *mTarget = nullptr;             // +0x08
    cITSObjectSelector *mSelector = nullptr;          // +0x0c: its name is the title if the script has none
    cRZString mTitle;                                 // +0x10
    cRZString mFirstLabel;                            // +0x30
    cRZString mSecondLabel;                           // +0x50
    cRZString mThirdLabel;                            // +0x70
    cRZString mMessage;                               // +0x90
    cRZString mTypedText;                             // +0xb0
    uint32_t mType = kNotice;                         // +0xd0: a Type
    cRZAutoRefCount<cIGZBuffer> mPicture;             // +0xd4
    // DEVIATION(init): 0x614ff3 leaves mPictureArea unset (Bind writes it before it is read).
    cGZRect mPictureArea{};                           // +0xd8: the part of the picture shown, or empty for all of it
    bool mAnswerIgnored = false;                      // +0xe8: every button closes without an answer
    bool mModal = true;                               // +0xe9
    int16_t mStackObjectId = 0;                       // +0xea
    // Two options that are never on: only the constructor and Bind write them, both 0. +0xec would make the first
    // button of a window that is not modal a picture button (0x6163a2) and drop the timeout (0x6164a8); +0xed would
    // keep the title away (0x616320).
    bool mUnidentifiedEC = false;                     // +0xec
    bool mUnidentifiedED = false;                     // +0xed
    cRZAutoRefCount<cITSWinObjectDialogWrapper> mWrapper; // +0xf0: the window, from Show to the answer
    uint32_t mState = kIdle;                          // +0xf4: a State, or the button pressed

private:
    void CloseWindow();
    void LoadLabels(uint32_t group, uint32_t first, uint32_t second, uint32_t third);
    cITSObjectSelector *FindIcon(const DialogPrimitiveParameters &dialog, ifaces::cTSTreeStackElem *frame,
                                 cITSObjectSelector *named) const;
};

static_assert(sizeof(cTSObjectDialog) == cTSObjectDialog::kSize, "size");
static_assert(offsetof(cTSObjectDialog, mTarget) == 0x08, "layout");
static_assert(offsetof(cTSObjectDialog, mTitle) == 0x10, "layout");
static_assert(offsetof(cTSObjectDialog, mMessage) == 0x90, "layout");
static_assert(offsetof(cTSObjectDialog, mType) == 0xd0, "layout");
static_assert(offsetof(cTSObjectDialog, mPictureArea) == 0xd8, "layout");
static_assert(offsetof(cTSObjectDialog, mAnswerIgnored) == 0xe8, "layout");
static_assert(offsetof(cTSObjectDialog, mStackObjectId) == 0xea, "layout");
static_assert(offsetof(cTSObjectDialog, mUnidentifiedEC) == 0xec, "layout");
static_assert(offsetof(cTSObjectDialog, mWrapper) == 0xf0, "layout");
static_assert(offsetof(cTSObjectDialog, mState) == 0xf4, "layout");

extern "C" const uint8_t cTSObjectDialog_Constructor; // 0x614ff3
extern "C" const uint8_t cTSObjectDialog_Destructor;  // 0x615085

extern "C" const OwnedVTable ts2_cTSObjectDialog_vftable;
inline const void *cTSObjectDialog::OwnVTable() { return &ts2_cTSObjectDialog_vftable; }

// The game's RVAs (src/hook/tables/cTSObjectDialogMultiSelect.cpp), with the arguments the bodies do not read.
struct cTSObjectDialogAdapters {
    using Self = cTSObjectDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static void __fastcall ButtonPressed(Self *self, void *, uint32_t buttonId);
    static void __fastcall SetTarget(Self *self, void *, cTSObject *target);
    static void __fastcall Bind(Self *self, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall Show(Self *self);
    static void __fastcall Accept(Self *self);
    static void __fastcall MarkClosed(Self *self);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall IsAnswerIgnored(Self *self);
    static bool __fastcall LoadPicture(Self *self, void *, cITSObjectSelector *selector, uint32_t unused);
    static void __fastcall FillWindow(Self *self);
    static void __fastcall LoadDefaultLabel(Self *self, void *, cRZString *label, uint32_t entry);
    static void __cdecl AppendDialogText(uint32_t group, cIGZString *out, uint32_t entry, const char *fallback,
                                         uint32_t unused);
};
