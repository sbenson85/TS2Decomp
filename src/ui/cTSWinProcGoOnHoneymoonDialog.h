#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

class cIGZLegacyImage;
namespace ifaces {
class cIGZWin;
class cTSObject;
} // namespace ifaces

// cITSWinProcGoOnHoneymoonDialog (iid 0x53910e0e, 4 slots): the +8 face, which only hands out the object-dialog one.
class cITSWinProcGoOnHoneymoonDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x53910e0e;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcGoOnHoneymoonDialog (0x100 bytes; RVAs 1.18.0.187): the modal dialog that books a honeymoon. The player picks
// only how many days it lasts, from the same durations as cTSWinProcGoOnVacationDialog offers; accepting leaves the
// number in the target object's argument 0.
//   +0x00 cRZWinProc4 (vtable 0xdf21a8, 34 slots)
//   +0x08 cITSWinProcGoOnHoneymoonDialog (0xdf2234, 4 slots)
//   +0x0c cITSObjectDialog (0xdf2248, 13 slots)
//
// Standalone shape: every instance comes from the COM factory (Create), which is hooked. Bodies the linker folded with
// other classes' are overridden here (docs/subsystems/ui-game.md).
class cTSWinProcGoOnHoneymoonDialog : public cRZWinProc4,
                                      public cITSWinProcGoOnHoneymoonDialog,
                                      public cITSObjectDialog {
public:
    static constexpr uint32_t kSize = 0x100;
    static constexpr uint32_t kOriginalVTable = 0xdf21a8;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf2234;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf2248;

    static constexpr uint32_t kScript = 0xacdc6400;
    enum Control : uint32_t {
        kDurationList = 0x7000,
        kAcceptButton = 0xaaaa,
        kCancelButton = 0xbbbb,
        kPropertyHost = 0xcccc,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();
    static cITSWinProcGoOnHoneymoonDialog *__cdecl Create(); // 0x70edb4: a new dialog's +8 face, not counted

    cTSWinProcGoOnHoneymoonDialog();                    // 0x70eb8f
    ~cTSWinProcGoOnHoneymoonDialog() noexcept override; // 0x70ec5c (deleting: 0x70ed7b)

    cTSWinProcGoOnHoneymoonDialog(const cTSWinProcGoOnHoneymoonDialog &) = delete;
    cTSWinProcGoOnHoneymoonDialog &operator=(const cTSWinProcGoOnHoneymoonDialog &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x70efd2
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, folded 0x6f6b44
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x70f6b9: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x70f958: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, folded 0x5d6cc9

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, folded 0x70f928
    virtual bool AcceptTrip();                                                   // slot 26, 0x70ef87
    virtual bool CancelTrip();                                                   // slot 27, 0x70ef60
    virtual bool OnBeforeModal() { return true; }                                // slot 28, folded 0x147750
    virtual bool OnAfterModal();                                                 // slot 29, folded 0x6f6feb
    virtual bool LoadDialog();                                                   // slot 30, folded 0x6fee34
    virtual void SetAcceptEnabled(uint32_t enabled);                             // slot 31, folded 0x6dae25
    virtual bool InitListBox(uint32_t id, uint32_t iid, void **out);             // slot 32, 0x70edfa
    virtual void FillDurationList();                                             // slot 33, 0x70f3d9

    // cITSWinProcGoOnHoneymoonDialog
    cITSObjectDialog *AsObjectDialog() override { return this; } // folded 0x1f9910

    // cITSObjectDialog
    void UnidentifiedObjectDialog3(uint32_t) override {}
    void UnidentifiedObjectDialog4(uint32_t) override {}
    void SetTarget(cTSObject *target) override; // slot 5, 0x70f039
    // slot 6, 0x70f04d: takes the stack object of the tree frame `object` and loads the four texts of the dialog
    // primitive's parameters (a DialogPrimitiveParameters), with the target expanding their tokens.
    void Bind(cITSObjectHandle *object, const void *parameters) override;
    uint32_t GetState() override { return mState; } // slot 7, folded
    bool Show() override;                           // slot 8, 0x70f56a
    void Accept() override;                         // slot 9, 0x70ed9d: cancels the trip and closes
    void MarkClosed() override;                     // slot 10, 0x70f02e
    cRZString &GetName() override;                  // slot 11, 0x70ef06: an empty string
    cTSObject *GetTarget() override;                // slot 12, folded

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;             // +0x10
    cRZAutoRefCount<cIGZWinBtn> mAcceptBtn;               // +0x14
    cRZAutoRefCount<cIGZWinBtn> mCancelBtn;               // +0x18
    cRZAutoRefCount<cIGZUnknown> mFont;                   // +0x1c
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer; // +0x20
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;    // +0x24
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;     // +0x28
    bool mShowing = false;                                // +0x2c
    uint32_t mScriptInstance = kScript;                   // +0x30
    cTSUIPropertyTable mProperties;                       // +0x34
    vacation_ui::ListColors mColors;                      // +0x58
    // DEVIATION(init): 0x70eb8f leaves mRowHeight unset; it is set before it is read.
    uint32_t mRowHeight = 0;                              // +0x6c
    cRZString mTexts[4];                                  // +0x70: loaded by Bind; nothing in the class shows them
    uint32_t mState = kIdle;                              // +0xf0
    ifaces::cTSObject *mTarget = nullptr;                 // +0xf4
    ifaces::cTSObject *mStackObject = nullptr;            // +0xf8: set by Bind and not read
    cRZAutoRefCount<cITSWinListBox> mDurationList;        // +0xfc: the row keys are the days
};

static_assert(sizeof(cTSWinProcGoOnHoneymoonDialog) == cTSWinProcGoOnHoneymoonDialog::kSize, "size");
static_assert(offsetof(cTSWinProcGoOnHoneymoonDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcGoOnHoneymoonDialog, mShowing) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcGoOnHoneymoonDialog, mProperties) == 0x34, "layout");
static_assert(offsetof(cTSWinProcGoOnHoneymoonDialog, mColors) == 0x58, "layout");
static_assert(offsetof(cTSWinProcGoOnHoneymoonDialog, mTexts) == 0x70, "layout");
static_assert(offsetof(cTSWinProcGoOnHoneymoonDialog, mState) == 0xf0, "layout");
static_assert(offsetof(cTSWinProcGoOnHoneymoonDialog, mDurationList) == 0xfc, "layout");

extern "C" const uint8_t cTSWinProcGoOnHoneymoonDialog_Constructor; // 0x70eb8f
extern "C" const uint8_t cTSWinProcGoOnHoneymoonDialog_Destructor;  // 0x70ec5c

extern "C" const OwnedVTable ts2_cTSWinProcGoOnHoneymoonDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGoOnHoneymoonDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGoOnHoneymoonDialog_object_dialog_vftable;
inline const void *cTSWinProcGoOnHoneymoonDialog::OwnVTable() { return &ts2_cTSWinProcGoOnHoneymoonDialog_vftable; }
inline const void *cTSWinProcGoOnHoneymoonDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcGoOnHoneymoonDialog_face_vftable;
}
inline const void *cTSWinProcGoOnHoneymoonDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcGoOnHoneymoonDialog_object_dialog_vftable;
}
