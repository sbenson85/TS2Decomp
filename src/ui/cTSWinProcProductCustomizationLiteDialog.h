#pragma once
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
class cTSObject;
}

class cIGZWinText;
class cIGZWinTextEdit;

// cITSWinProcProductCustomizationLiteDialog (iid 0xf4191028): inherits cITSObjectDialog (iid 0x797ea13, 13 slots)
// with no extra slots. Face at +8 of cTSWinProcProductCustomizationLiteDialog (game vtable 0xdf2e08).
class cITSWinProcProductCustomizationLiteDialog : public cITSObjectDialog {
public:
    static constexpr uint32_t kIID = 0xf4191028;
};

// cTSWinProcProductCustomizationLiteDialog (0x7c bytes; RVAs 1.18.0.187): modal object dialog for editing a
// customized product's name and description.
//   +0x00 cRZWinProc4 (game vtable 0xdf2d9c, 26 slots)
//   +0x08 cITSWinProcProductCustomizationLiteDialog > cITSObjectDialog (game vtable 0xdf2e08, 13 slots)
//
// Standalone shape: constructor, destructor, factory (0x71a43a), and own slot bodies are hooked to ours.
// Folded bodies on our vtable (0x6ebe9f vf7, 0x6ebed0 vf24, 0x22fca0 vf8_7, 0x6d4e3b vf8_9/10, 0x254bb0 vf8_12)
// are overridden directly without hooking the shared bodies.
class cTSWinProcProductCustomizationLiteDialog : public cRZWinProc4,
                                                 public cITSWinProcProductCustomizationLiteDialog {
public:
    static constexpr uint32_t kSize = 0x7c;
    static constexpr uint32_t kOriginalVTable = 0xdf2d9c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf2e08;

    static constexpr uint32_t kScriptInstance = 0x0bb40021;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kMsgFocusGain = 0x11;
    static constexpr uint32_t kMsgKeyEvent = 0x1a;
    static constexpr uint32_t kMsgEditTextChanged = 0x9b1552d8;
    static constexpr uint32_t kKeyEventDown = 5;
    static constexpr uint32_t kKeyTab = 9;

    static constexpr uint32_t kControlTitleLabel = 0xa6001;
    static constexpr uint32_t kControlOkButton = 0xa6002;
    static constexpr uint32_t kControlCancelButton = 0xa6003;
    static constexpr uint32_t kControlNameEdit = 0x2002;
    static constexpr uint32_t kControlDescEdit = 0x2003;
    static constexpr uint32_t kControlTabActive = 0x7068ec1a;
    static constexpr uint32_t kControlTabInactive = 0x7068ec1b;
    static constexpr uint32_t kWinFlagEnabled = 2;
    static constexpr uint32_t kWinFlagCenter = 0x2000;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcProductCustomizationLiteDialog();                    // 0x71a0c3
    ~cTSWinProcProductCustomizationLiteDialog() noexcept override; // 0x71a12f (deleting dtor 0x71a214)

    cTSWinProcProductCustomizationLiteDialog(const cTSWinProcProductCustomizationLiteDialog &) = delete;
    cTSWinProcProductCustomizationLiteDialog &operator=(const cTSWinProcProductCustomizationLiteDialog &) = delete;

    // 0x71a43a (__cdecl): allocates and constructs the dialog, returning its +8 face (or null).
    static cITSWinProcProductCustomizationLiteDialog *__cdecl Create();

    // cIGZUnknown (both faces; compiler emits +8 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x71a7b0 (+8 thunk 0x71a7f7)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x71a233
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x71ac13
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7 (folded 0x6ebe9f)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x71ae81
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24 (folded 0x6ebed0)

    // New primary-face virtual (slot 25, 0x71a4d7)
    virtual bool LoadWindows();

    // 0x71a5c7: OK was chosen. Writes the name (with mMessage appended) and the description from the two edits into the
    // target object's "Sales Info" data table, which is made if it isn't there.
    __declspec(noinline) void CommitCustomization();

    // cITSObjectDialog overrides (face +8)
    void UnidentifiedObjectDialog3(uint32_t) override {}               // slot 3 (folded 0x300a0)
    void UnidentifiedObjectDialog4(uint32_t) override {}               // slot 4 (folded 0x300a0)
    void SetTarget(cTSObject *target) override;                          // slot 5, 0x71a7ff
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x71a80b
    uint32_t GetState() override { return mState; }                    // slot 7 (folded 0x22fca0)
    bool Show() override;                                              // slot 8, 0x71aa60
    void Accept() override { mState = kClosed; }                       // slot 9 (folded 0x6d4e3b)
    void MarkClosed() override { mState = kClosed; }                   // slot 10 (folded 0x6d4e3b)
    cRZString &GetName() override;                                     // slot 11, 0x71a47d
    cTSObject *GetTarget() override { return As<cTSObject>(mHost.Get()); } // slot 12 (folded 0x254bb0)

    bool mBusy = false;                                // +0x0c (checked/cleared by Show / vf8_8)
    bool mDragging = false;                            // +0x0d (read by OnTick / shared_vf_6ebed0)
    // DEVIATION(init): 0x71a0c3 leaves mReady (+0x0e) uninitialized; initialized to false here.
    bool mReady = false;                               // +0x0e
    // DEVIATION(init): 0x71a0c3 leaves mDragOffsetX (+0x10) and mDragOffsetY (+0x14) uninitialized.
    int32_t mDragOffsetX = 0;                          // +0x10
    int32_t mDragOffsetY = 0;                          // +0x14
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;          // +0x18
    cRZAutoRefCount<ifaces::cIGZWin> mActiveTabButton; // +0x1c
    cRZAutoRefCount<cIGZWinTextEdit> mNameEdit;        // +0x20
    cRZAutoRefCount<cIGZWinTextEdit> mDescEdit;        // +0x24
    cRZAutoRefCount<cIGZWinText> mLabel;               // +0x28
    cRZString mTitle;                                  // +0x2c
    cRZString mMessage;                                // +0x4c
    uint32_t mState = kIdle;                           // +0x6c
    cRZAutoRefCount<ifaces::cTSObject> mHost;          // +0x70: what SetTarget gave
    cRZAutoRefCount<ifaces::cTSObject> mTargetObject;  // +0x74: the script's stack object, whose texts are edited
    cRZAutoRefCount<ifaces::cTSObject> mScriptObject;  // +0x78: the object that runs the script
};

static_assert(sizeof(cTSWinProcProductCustomizationLiteDialog) == cTSWinProcProductCustomizationLiteDialog::kSize,
              "cTSWinProcProductCustomizationLiteDialog size");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mBusy) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mDragging) == 0x0d, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mReady) == 0x0e, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mDragOffsetX) == 0x10, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mDragOffsetY) == 0x14, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mWindow) == 0x18, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mActiveTabButton) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mNameEdit) == 0x20, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mDescEdit) == 0x24, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mLabel) == 0x28, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mTitle) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mMessage) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mState) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mHost) == 0x70, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mTargetObject) == 0x74, "layout");
static_assert(offsetof(cTSWinProcProductCustomizationLiteDialog, mScriptObject) == 0x78, "layout");

extern "C" const uint8_t cTSWinProcProductCustomizationLiteDialog_Constructor; // 0x71a0c3
extern "C" const uint8_t cTSWinProcProductCustomizationLiteDialog_Destructor;  // 0x71a12f

extern "C" const OwnedVTable ts2_cTSWinProcProductCustomizationLiteDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcProductCustomizationLiteDialog_face_vftable;
inline const void *cTSWinProcProductCustomizationLiteDialog::OwnVTable()
{
    return &ts2_cTSWinProcProductCustomizationLiteDialog_vftable;
}
inline const void *cTSWinProcProductCustomizationLiteDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcProductCustomizationLiteDialog_face_vftable;
}

struct cTSWinProcProductCustomizationLiteDialogAdapters {
    using Self = cTSWinProcProductCustomizationLiteDialog;
    using Face = cITSObjectDialog;
    static cITSWinProcProductCustomizationLiteDialog *__cdecl Create();                               // 0x71a43a
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);             // 0x71a7b0
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                            WindowMessage *message);                                  // 0x71a233
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                   // 0x71a214
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                     // 0x71ac13
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window,
                                     WindowMessage *message);                                         // 0x71ae81
    static bool __fastcall LoadWindows(Self *self);                                                   // 0x71a4d7
    static void __fastcall CommitCustomization(Self *self);                                           // 0x71a5c7
    // eax-ignored: 0x71a7ff tail-calls RZUnknownSlot::Assign (0x142080); indirect slot callers ignore eax.
    static void __fastcall SetTarget(Face *face, void *, cTSObject *target);                            // 0x71a7ff
    static void __fastcall Bind(Face *face, void *, cITSObjectHandle *object, const void *parameters);   // 0x71a80b
    static bool __fastcall Show(Face *face);                                                          // 0x71aa60
    static cRZString *__fastcall GetName(Face *face);                                                 // 0x71a47d
};
