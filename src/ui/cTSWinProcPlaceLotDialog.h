#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUICommandTarget.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;
class cIGZString;
namespace ifaces {
class cIGZWin;
}

// 0x744884 (__cdecl): returns true if `name` contains none of the 9 forbidden filename characters
// (\ / : ; * ? < > |).
bool __cdecl IsValidLotName(const cIGZString *name);

// 0x7448c5 (__cdecl): the same for a name that must not be empty either (dialogs that rename an object).
bool __cdecl IsValidNonEmptyName(const cIGZString *name);

// cITSWinProcPlaceLotDialog (iid 0xebfc0eff, 7 slots): face at +8 of cTSWinProcPlaceLotDialog (game vtable 0xdff6d8).
class cITSWinProcPlaceLotDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xebfc0eff;

    virtual bool LoadDialog(cIGZScriptableControlSet **outSet) = 0; // slot 3, 0x7b0cbc
    virtual bool ShowModal() = 0;                              // slot 4, 0x7b0ddd
    virtual void GetLotName(cIGZString *outName) = 0;          // slot 5, 0x7b0d7e
    virtual bool IsCommunityLot() = 0;                         // slot 6, 0x7b0c8e
};

// cTSWinProcPlaceLotDialog (0x2c bytes; RVAs 1.18.0.187): modal dialog prompting for a new lot's name and type
// (residential vs. community), validating forbidden characters and duplicate lot names.
//   +0x00 cRZWinProc4 (vtable 0xdff66c, 26 slots)
//   +0x08 cITSWinProcPlaceLotDialog (vtable 0xdff6d8, 7 slots)
//   +0x0c cIGZWinMessageFilter (vtable 0xdff6f8, 4 slots)
//
// Standalone shape: constructor, destructor, IsValidLotName (0x744884), and every own virtual slot body are
// hooked to ours. cTSUIDialogManager::GetPlaceLotDialog makes it. Folded shared_vf_5d6cc9 (slot 13, OnCommand) is
// overridden cleanly without hooking the shared body.
class cTSWinProcPlaceLotDialog : public cRZWinProc4,
                                 public cITSWinProcPlaceLotDialog,
                                 public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kOriginalVTable = 0xdff66c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdff6d8;
    static constexpr uint32_t kOriginalFilterVTable = 0xdff6f8;

    static constexpr uint32_t kScriptInstance = 0x49001002;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kMsgEditKeyDown = 0x9b1552d5;
    static constexpr uint32_t kMsgEditTextChanged = 0x9b1552d8;
    static constexpr uint32_t kControlResBtn = 1;
    static constexpr uint32_t kControlCommBtn = 2;
    static constexpr uint32_t kControlNameEdit = 3;
    static constexpr uint32_t kControlOkBtn = 0xa000;
    static constexpr uint32_t kControlCancelBtn = 0xa001;
    static constexpr uint32_t kKeyReturn = 0x0d;
    static constexpr uint32_t kKeyEscape = 0x1b;
    static constexpr uint32_t kKeyShift = 0x10;
    static constexpr uint32_t kKeyControl = 0x11;
    static constexpr uint32_t kKeyMenu = 0x12;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnFilterVTable();

    cTSWinProcPlaceLotDialog();                    // 0x7b0796
    ~cTSWinProcPlaceLotDialog() noexcept override; // 0x7b07f9 (deleting dtor 0x7b088f)

    cTSWinProcPlaceLotDialog(const cTSWinProcPlaceLotDialog &) = delete;
    cTSWinProcPlaceLotDialog &operator=(const cTSWinProcPlaceLotDialog &) = delete;

    // cIGZUnknown (all three faces; compiler emits +8 and +12 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7b0d90 (thunks 0x7b0dcd, 0x7b0dd5)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7b0a43
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7b0fb6
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x7b1738
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13 (folded 0x5d6cc9)
    bool OnKeyDown(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 15, 0x7b17bf

    // New primary-face virtual (slot 25, 0x7b13c3)
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);

    // cITSWinProcPlaceLotDialog (face +8)
    bool LoadDialog(cIGZScriptableControlSet **outSet) override; // slot 3, 0x7b0cbc
    bool ShowModal() override;                              // slot 4, 0x7b0ddd
    void GetLotName(cIGZString *outName) override;          // slot 5, 0x7b0d7e
    bool IsCommunityLot() override;                         // slot 6, 0x7b0c8e

    // cIGZWinMessageFilter (face +12)
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7b08ae

    ifaces::cIGZWin *mWindow = nullptr;                 // +0x10 (non-owning raw pointer)
    bool mShowing = false;                              // +0x14
    cRZAutoRefCount<cIGZWinBtn> mResBtn;                // +0x18
    cRZAutoRefCount<cIGZWinBtn> mCommBtn;               // +0x1c
    cRZAutoRefCount<cIGZWinBtn> mOkBtn;                 // +0x20
    cRZAutoRefCount<cIGZWinTextEdit> mNameEdit;         // +0x24
    cRZAutoRefCount<cITSUICommandTarget> mCommandTarget; // +0x28
};

static_assert(sizeof(cTSWinProcPlaceLotDialog) == cTSWinProcPlaceLotDialog::kSize, "cTSWinProcPlaceLotDialog size");
static_assert(offsetof(cTSWinProcPlaceLotDialog, mWindow) == 0x10, "mWindow offset");
static_assert(offsetof(cTSWinProcPlaceLotDialog, mShowing) == 0x14, "mShowing offset");
static_assert(offsetof(cTSWinProcPlaceLotDialog, mResBtn) == 0x18, "mResBtn offset");
static_assert(offsetof(cTSWinProcPlaceLotDialog, mCommBtn) == 0x1c, "mCommBtn offset");
static_assert(offsetof(cTSWinProcPlaceLotDialog, mOkBtn) == 0x20, "mOkBtn offset");
static_assert(offsetof(cTSWinProcPlaceLotDialog, mNameEdit) == 0x24, "mNameEdit offset");
static_assert(offsetof(cTSWinProcPlaceLotDialog, mCommandTarget) == 0x28, "mCommandTarget offset");

extern "C" const uint8_t cTSWinProcPlaceLotDialog_Constructor; // 0x7b0796
extern "C" const uint8_t cTSWinProcPlaceLotDialog_Destructor;  // 0x7b07f9

extern "C" const OwnedVTable ts2_cTSWinProcPlaceLotDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPlaceLotDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPlaceLotDialog_filter_vftable;
inline const void *cTSWinProcPlaceLotDialog::OwnVTable() { return &ts2_cTSWinProcPlaceLotDialog_vftable; }
inline const void *cTSWinProcPlaceLotDialog::OwnFaceVTable() { return &ts2_cTSWinProcPlaceLotDialog_face_vftable; }
inline const void *cTSWinProcPlaceLotDialog::OwnFilterVTable() { return &ts2_cTSWinProcPlaceLotDialog_filter_vftable; }

struct cTSWinProcPlaceLotDialogAdapters {
    using Self = cTSWinProcPlaceLotDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);              // 0x7b0d90
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                            WindowMessage *message);                                   // 0x7b0a43
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x7b088f
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x7b0fb6
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x7b1738
    static bool __fastcall OnKeyDown(Self *self, void *, ifaces::cIGZWin *window,
                                     WindowMessage *message);                                          // 0x7b17bf
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x7b13c3
    static bool __fastcall LoadDialog(cITSWinProcPlaceLotDialog *face, void *,
                                      cIGZScriptableControlSet **outSet);                              // 0x7b0cbc
    static bool __fastcall ShowModal(cITSWinProcPlaceLotDialog *face);                                 // 0x7b0ddd
    static void __fastcall GetLotName(cITSWinProcPlaceLotDialog *face, void *, cIGZString *outName);   // 0x7b0d7e
    static bool __fastcall IsCommunityLot(cITSWinProcPlaceLotDialog *face);                            // 0x7b0c8e
    static bool __fastcall FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x7b08ae
};
