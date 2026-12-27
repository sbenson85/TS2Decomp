#pragma once
#include "game/owned.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
}

// The box with a progress bar that keeps the player waiting while a lot or a neighbourhood is saved or loaded, or a
// family is moved. RVAs are 1.18.0.187.

// cITSWinProcModalProgressDialog (iid 0x2cca6dbb, 5 slots): the dialog's face (+8), as its callers have it.
class cITSWinProcModalProgressDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2cca6dbb;

    // Slot 3 does nothing and answers true (folded 0x144910); the dialog manager calls it on each dialog it makes and
    // ignores the answer; cTSUserToolNeighborhoodMoveIn shows the dialog only if it is true.
    virtual bool UnidentifiedProgressDialog3() = 0;
    virtual bool ShowModal() = 0; // slot 4, 0x79af78: runs the dialog until the work is done
};

// cTSWinProcModalProgressDialog (0x34 bytes): the dialog.
//   +0x00 cRZWinProc4 (game vtable 0xdfe41c, 25 slots)
//   +0x08 cITSWinProcModalProgressDialog (0xdfe484, 5 slots)
//   +0x0c cIGZMessageTarget2 (0xdfe49c, 4 slots)
//
// The bar is not a measure of the work: each tick shows a tenth more of it, up to the whole, and the dialog closes when
// the game says the request is done (kMessageRequestDone).
class cTSWinProcModalProgressDialog : public cRZWinProc4,
                                      public cITSWinProcModalProgressDialog,
                                      public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x34;
    static constexpr uint32_t kOriginalVTable = 0xdfe41c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfe484;
    static constexpr uint32_t kOriginalTargetVTable = 0xdfe49c;

    static constexpr uint32_t kMessageRequestDone = 0x6cce5438; // cTSGameStateController's

    // The scripts, which differ in what the box says.
    static constexpr uint32_t kDefaultScript = 0x49001055;
    static constexpr uint32_t kScriptForRequest10 = 0x49001056;
    static constexpr uint32_t kScriptForRequest8 = 0x49001057;
    static constexpr uint32_t kResetNeighborhoodScript = 0x49065010;

    // UNKNOWN: which of the game state controller's requests have these bits; 0x6c9a3c asks for 8 before 0x10.
    static constexpr uint32_t kRequest8 = 8;
    static constexpr uint32_t kRequest10 = 0x10;

    static constexpr uint32_t kBarArea = 0x6d900059;
    static constexpr uint32_t kBar = 0x6d90005a;
    static constexpr uint32_t kSteps = 10;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnTargetVTable();

    // The dialog manager's slots 19 and 20 (0x6c9a3c, 0x6ca291), which do not use it: the dialog for a request with these
    // flags, and the one for resetting the neighbourhood. Not counted.
    static cITSWinProcModalProgressDialog *__fastcall CreateForRequest(void *dialogManager, void *, uint32_t flags);
    static cITSWinProcModalProgressDialog *__fastcall CreateForReset(void *dialogManager);

    explicit cTSWinProcModalProgressDialog(uint32_t scriptInstance); // 0x79ae17
    ~cTSWinProcModalProgressDialog() noexcept override;              // 0x79ae84 (deleting destructor 0x79aece)
    cTSWinProcModalProgressDialog(const cTSWinProcModalProgressDialog &) = delete;
    cTSWinProcModalProgressDialog &operator=(const cTSWinProcModalProgressDialog &) = delete;

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x79af1c
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x79b16b: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x79b198: lets go of it
    bool OnTick(ifaces::cIGZWin *window) override;                                // slot 24, 0x79b1c6: moves the bar on

    // cITSWinProcModalProgressDialog (+8)
    bool UnidentifiedProgressDialog3() override { return true; }
    bool ShowModal() override;

    // cIGZMessageTarget2 (+0xc)
    bool DoMessage(void *message) override; // slot 3, 0x79aeed: closes the dialog when the request is done

    ifaces::cIGZWin *mWindow = nullptr;                  // +0x10, not counted
    bool mShowing = false;                               // +0x14: ShowModal is running
    uint32_t mScriptInstance;                            // +0x18
    int32_t mBarArea[4] = {};                            // +0x1c: left, top, right, bottom of the full bar
    uint32_t mStep = 1;                                  // +0x2c: the next tick's, of kSteps
    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // +0x30: what the script built
};

static_assert(sizeof(cTSWinProcModalProgressDialog) == cTSWinProcModalProgressDialog::kSize, "size");
static_assert(offsetof(cTSWinProcModalProgressDialog, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcModalProgressDialog, mShowing) == 0x14, "layout");
static_assert(offsetof(cTSWinProcModalProgressDialog, mScriptInstance) == 0x18, "layout");
static_assert(offsetof(cTSWinProcModalProgressDialog, mBarArea) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcModalProgressDialog, mStep) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcModalProgressDialog, mControls) == 0x30, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcModalProgressDialog_Constructor; // 0x79ae17
extern "C" const uint8_t cTSWinProcModalProgressDialog_Destructor;  // 0x79ae84

extern "C" const OwnedVTable ts2_cTSWinProcModalProgressDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcModalProgressDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcModalProgressDialog_target_vftable;
inline const void *cTSWinProcModalProgressDialog::OwnVTable() { return &ts2_cTSWinProcModalProgressDialog_vftable; }
inline const void *cTSWinProcModalProgressDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcModalProgressDialog_face_vftable;
}
inline const void *cTSWinProcModalProgressDialog::OwnTargetVTable()
{
    return &ts2_cTSWinProcModalProgressDialog_target_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcModalProgressDialog.cpp): each runs the member qualified; the calls inside
// stay virtual, as the original's.
struct cTSWinProcModalProgressDialogAdapters {
    using Self = cTSWinProcModalProgressDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnTick(Self *self, void *, ifaces::cIGZWin *window);
    static bool __fastcall ShowModal(cITSWinProcModalProgressDialog *face);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
