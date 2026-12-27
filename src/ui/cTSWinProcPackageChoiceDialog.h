#pragma once
#include "game/owned.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinMessageFilter.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
}

// The dialog that asks what the lot info dialog is to do with the packaged lot: only saving it to a file still works.
// RVAs are 1.18.0.187.

// cITSWinProcPackageChoiceDialog (iid 0x4dd53cc3, 7 slots): the dialog's face (+8).
class cITSWinProcPackageChoiceDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x4dd53cc3;

    // The disabled choice is "Package Lot to TheSims2.com" (0x7b82d2, which asks, does nothing for it).
    enum Choice : uint32_t { kCancelled = 0, kUploadChoice = 1, kSaveToFile = 2 };

    virtual bool LoadDialog() = 0;            // slot 3, 0x7d88f2: whether it is loaded
    virtual uint32_t ShowModal() = 0;         // slot 4, 0x7d89f0: runs the dialog; the Choice
    virtual void Cancel() = 0;                // slot 5, 0x79b360: closes it as kCancelled
    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 6
};

// cTSWinProcPackageChoiceDialog (0x2c bytes): the dialog.
//   +0x00 cRZWinProc4 (game vtable 0xe02cc0, 26 slots)
//   +0x08 cITSWinProcPackageChoiceDialog (0xe02d2c, 7 slots)
//   +0x0c cIGZWinMessageFilter (0xe02d4c, 4 slots)
//
// Two buttons of which one at most is on, and an accept button that works once one is. The first is always shown
// disabled, and its owner (0x7b82d2) does nothing for it. The bodies of slots 6, 7 and 15, of Cancel and of FilterMessage are one
// with cTSWinProcMergeMoveInChoiceDialog's in the game.
class cTSWinProcPackageChoiceDialog : public cRZWinProc4,
                                      public cITSWinProcPackageChoiceDialog,
                                      public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalVTable = 0xe02cc0;
    static constexpr uint32_t kOriginalFaceVTable = 0xe02d2c;
    static constexpr uint32_t kOriginalFilterVTable = 0xe02d4c;

    static constexpr uint32_t kScriptInstance = 0xefff4500;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kButtonUpload = 1;
    static constexpr uint32_t kButtonSaveToFile = 2;
    static constexpr uint32_t kButtonAccept = 0xa000;
    static constexpr uint32_t kButtonCancel = 0xa001;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnFilterVTable();

    explicit cTSWinProcPackageChoiceDialog(bool load);  // 0x7d87cb: loads the dialog too, if told so
    ~cTSWinProcPackageChoiceDialog() noexcept override; // 0x7d883d (deleting destructor 0x7d88d3)
    cTSWinProcPackageChoiceDialog(const cTSWinProcPackageChoiceDialog &) = delete;
    cTSWinProcPackageChoiceDialog &operator=(const cTSWinProcPackageChoiceDialog &) = delete;

    // cIGZUnknown (every face). It does not answer the message filter's id.
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7d89a3
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x79b622: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x79b7e0: lets go of it
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)
    bool OnKeyDown(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 15, 0x79b822: Enter accepts

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x7d8b22

    // cITSWinProcPackageChoiceDialog (+8)
    bool LoadDialog() override;
    uint32_t ShowModal() override;
    void Cancel() override;
    ifaces::cIGZWin *GetWindow() override { return mWindow; } // folded 0x46390

    // cIGZWinMessageFilter (+0xc)
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x79b373: Enter and Escape

    ifaces::cIGZWin *mWindow = nullptr;                  // +0x10, not counted
    bool mShowing = false;                               // +0x14: ShowModal is running
    cRZAutoRefCount<cIGZWinBtn> mDisabledButton;         // +0x18
    cRZAutoRefCount<cIGZWinBtn> mSaveToFileButton;       // +0x1c
    cRZAutoRefCount<cIGZWinBtn> mAcceptButton;           // +0x20
    cRZAutoRefCount<cIGZUnknown> mUnidentified24;        // +0x24: UNKNOWN, only the constructor and destructor touch it
    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // +0x28: what the script built

private:
    bool CanAccept() const;
    bool IsChoiceMade() const;
};

static_assert(sizeof(cTSWinProcPackageChoiceDialog) == cTSWinProcPackageChoiceDialog::kSize, "size");
static_assert(offsetof(cTSWinProcPackageChoiceDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcPackageChoiceDialog, mShowing) == 0x14, "layout");
static_assert(offsetof(cTSWinProcPackageChoiceDialog, mDisabledButton) == 0x18, "layout");
static_assert(offsetof(cTSWinProcPackageChoiceDialog, mSaveToFileButton) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcPackageChoiceDialog, mAcceptButton) == 0x20, "layout");
static_assert(offsetof(cTSWinProcPackageChoiceDialog, mUnidentified24) == 0x24, "layout");
static_assert(offsetof(cTSWinProcPackageChoiceDialog, mControls) == 0x28, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcPackageChoiceDialog_Constructor; // 0x7d87cb
extern "C" const uint8_t cTSWinProcPackageChoiceDialog_Destructor;  // 0x7d883d

extern "C" const OwnedVTable ts2_cTSWinProcPackageChoiceDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPackageChoiceDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPackageChoiceDialog_filter_vftable;
inline const void *cTSWinProcPackageChoiceDialog::OwnVTable()
{
    return &ts2_cTSWinProcPackageChoiceDialog_vftable;
}
inline const void *cTSWinProcPackageChoiceDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcPackageChoiceDialog_face_vftable;
}
inline const void *cTSWinProcPackageChoiceDialog::OwnFilterVTable()
{
    return &ts2_cTSWinProcPackageChoiceDialog_filter_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcPackageChoiceDialog.cpp): each runs the member qualified; the calls
// inside stay virtual, as the original's.
struct cTSWinProcPackageChoiceDialogAdapters {
    using Self = cTSWinProcPackageChoiceDialog;
    using Face = cITSWinProcPackageChoiceDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadDialog(Face *face);
    static uint32_t __fastcall ShowModal(Face *face);
};
