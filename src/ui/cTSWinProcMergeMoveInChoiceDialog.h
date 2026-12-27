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

// The dialog that asks what a family put on an apartment building is to do: rent a free apartment there, or join a
// household that has one. RVAs are 1.18.0.187.

// cITSWinProcMergeMoveInChoiceDialog (iid 0xb4dd1905, 7 slots): the dialog's face (+8).
class cITSWinProcMergeMoveInChoiceDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xb4dd1905;

    enum Choice : uint32_t { kCancelled = 0, kMerge = 1, kMoveIn = 2 };

    virtual bool LoadDialog() = 0;            // slot 3, 0x79b3f0: whether it is loaded
    virtual uint32_t ShowModal() = 0;         // slot 4, 0x79b4ee: runs the dialog; the Choice
    virtual void Cancel() = 0;                // slot 5, 0x79b360: closes it as kCancelled
    virtual ifaces::cIGZWin *GetWindow() = 0; // slot 6
};

// cTSWinProcMergeMoveInChoiceDialog (0x2c bytes): the dialog.
//   +0x00 cRZWinProc4 (game vtable 0xdfe4d4, 26 slots)
//   +0x08 cITSWinProcMergeMoveInChoiceDialog (0xdfe540, 7 slots)
//   +0x0c cIGZWinMessageFilter (0xdfe560, 4 slots)
//
// Two buttons of which one at most is on, and an accept button that works once one is. The bodies of slots 6, 7 and 15,
// of Cancel and of FilterMessage are one with cTSWinProcPackageChoiceDialog's in the game.
class cTSWinProcMergeMoveInChoiceDialog : public cRZWinProc4,
                                          public cITSWinProcMergeMoveInChoiceDialog,
                                          public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalVTable = 0xdfe4d4;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfe540;
    static constexpr uint32_t kOriginalFilterVTable = 0xdfe560;

    static constexpr uint32_t kScriptInstance = 0xc11f0005;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kButtonMoveIn = 1;
    static constexpr uint32_t kButtonMerge = 2;
    static constexpr uint32_t kButtonAccept = 0xa000;
    static constexpr uint32_t kButtonCancel = 0xa001;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnFilterVTable();

    explicit cTSWinProcMergeMoveInChoiceDialog(bool load);  // 0x79b239: loads the dialog too, if told so
    ~cTSWinProcMergeMoveInChoiceDialog() noexcept override; // 0x79b2ab (deleting destructor 0x79b341)
    cTSWinProcMergeMoveInChoiceDialog(const cTSWinProcMergeMoveInChoiceDialog &) = delete;
    cTSWinProcMergeMoveInChoiceDialog &operator=(const cTSWinProcMergeMoveInChoiceDialog &) = delete;

    // cIGZUnknown (every face). It does not answer the message filter's id.
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x79b4a1
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x79b622: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x79b7e0: lets go of it
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)
    bool OnKeyDown(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 15, 0x79b822: Enter accepts

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x79b6b2

    // cITSWinProcMergeMoveInChoiceDialog (+8)
    bool LoadDialog() override;
    uint32_t ShowModal() override;
    void Cancel() override;
    ifaces::cIGZWin *GetWindow() override { return mWindow; } // folded 0x46390

    // cIGZWinMessageFilter (+0xc)
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x79b373: Enter and Escape

    ifaces::cIGZWin *mWindow = nullptr;                  // +0x10, not counted
    bool mShowing = false;                               // +0x14: ShowModal is running
    cRZAutoRefCount<cIGZWinBtn> mMoveInButton;           // +0x18
    cRZAutoRefCount<cIGZWinBtn> mMergeButton;            // +0x1c
    cRZAutoRefCount<cIGZWinBtn> mAcceptButton;           // +0x20
    cRZAutoRefCount<cIGZUnknown> mUnidentified24;        // +0x24: UNKNOWN, only the constructor and destructor touch it
    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // +0x28: what the script built

private:
    bool CanAccept() const;
    bool IsChoiceMade() const;
};

static_assert(sizeof(cTSWinProcMergeMoveInChoiceDialog) == cTSWinProcMergeMoveInChoiceDialog::kSize, "size");
static_assert(offsetof(cTSWinProcMergeMoveInChoiceDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcMergeMoveInChoiceDialog, mShowing) == 0x14, "layout");
static_assert(offsetof(cTSWinProcMergeMoveInChoiceDialog, mMoveInButton) == 0x18, "layout");
static_assert(offsetof(cTSWinProcMergeMoveInChoiceDialog, mMergeButton) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcMergeMoveInChoiceDialog, mAcceptButton) == 0x20, "layout");
static_assert(offsetof(cTSWinProcMergeMoveInChoiceDialog, mUnidentified24) == 0x24, "layout");
static_assert(offsetof(cTSWinProcMergeMoveInChoiceDialog, mControls) == 0x28, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcMergeMoveInChoiceDialog_Constructor; // 0x79b239
extern "C" const uint8_t cTSWinProcMergeMoveInChoiceDialog_Destructor;  // 0x79b2ab

extern "C" const OwnedVTable ts2_cTSWinProcMergeMoveInChoiceDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMergeMoveInChoiceDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMergeMoveInChoiceDialog_filter_vftable;
inline const void *cTSWinProcMergeMoveInChoiceDialog::OwnVTable()
{
    return &ts2_cTSWinProcMergeMoveInChoiceDialog_vftable;
}
inline const void *cTSWinProcMergeMoveInChoiceDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcMergeMoveInChoiceDialog_face_vftable;
}
inline const void *cTSWinProcMergeMoveInChoiceDialog::OwnFilterVTable()
{
    return &ts2_cTSWinProcMergeMoveInChoiceDialog_filter_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcMergeMoveInChoiceDialog.cpp): each runs the member qualified; the calls
// inside stay virtual, as the original's.
struct cTSWinProcMergeMoveInChoiceDialogAdapters {
    using Self = cTSWinProcMergeMoveInChoiceDialog;
    using Face = cITSWinProcMergeMoveInChoiceDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall LoadDialog(Face *face);
    static uint32_t __fastcall ShowModal(Face *face);
};
