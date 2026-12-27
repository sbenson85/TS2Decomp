#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUICommandTarget.h"

#include <cstddef>
#include <cstdint>

class cIGZScriptableControlSet;
class cIGZString;
namespace ifaces {
class cIGZWin;
}

// The dialog that renames a lot. The UI's dialog manager makes it (cITSUIDialogManager::GetNameLotDialog) and the lot info
// dialog shows it. RVAs are 1.18.0.187.

namespace lot_name {

// 0x1b06e5 (__cdecl): how many characters the text has in this encoding (rz/RZTextConvert.h's numbers).
uint32_t __cdecl CountCharacters(const char *text, uint32_t length, int32_t encoding);

// 0x1c22dd (__cdecl): whether a file's name can have the character. The second argument is never read.
bool __cdecl IsFileNameCharacter(uint32_t character, uint32_t unused);

// 0x7b1be0 (__cdecl): whether a lot's name can: as a file's, less brackets and semicolons; anything past ASCII is fine.
bool __cdecl IsLotNameCharacter(uint32_t character);

} // namespace lot_name

// cITSWinProcNameLotDialog (iid 0xcd0e71ac, 7 slots): the dialog's face (+8).
class cITSWinProcNameLotDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xcd0e71ac;

    virtual bool Create(cIGZScriptableControlSet **controls) = 0; // slot 3, 0x7b1b1e: loads the window
    virtual void SetLotName(const cIGZString *name) = 0;          // slot 4 (folded 0x7b1c75): what it starts with
    virtual bool ShowModal() = 0;                                 // slot 5, 0x7b1c7d: whether the player accepted
    virtual void GetLotName(cIGZString *name) = 0;                // slot 6, 0x7b1c1e: what the player typed
};

// cTSWinProcNameLotDialog (0x44 bytes): the dialog.
//   +0x00 cRZWinProc4 (game vtable 0xdff87c, 26 slots)
//   +0x08 cITSWinProcNameLotDialog (0xdff8e8, 7 slots)
class cTSWinProcNameLotDialog : public cRZWinProc4, public cITSWinProcNameLotDialog {
public:
    static constexpr uint32_t kSize = 0x44;
    static constexpr uint32_t kOriginalVTable = 0xdff87c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdff8e8;

    static constexpr uint32_t kScriptInstance = 0x49001035;
    static constexpr uint32_t kNameEdit = 3; // the window's children
    static constexpr uint32_t kOkButton = 0xa000;
    static constexpr uint32_t kCancelButton = 0xa001;

    // Data1 whether the dialog is up: the lot catalog lets no lot be removed meanwhile (cTSWinProcLotCatalog).
    static constexpr uint32_t kMsgNamingLot = 0x2dfbac2b;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcNameLotDialog();                    // 0x7b1833
    ~cTSWinProcNameLotDialog() noexcept override; // 0x7b188e (deleting destructor 0x7b1906)
    cTSWinProcNameLotDialog(const cTSWinProcNameLotDialog &) = delete;
    cTSWinProcNameLotDialog &operator=(const cTSWinProcNameLotDialog &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7b1c30
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x7b1925: keys and typing
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x7b1eb3: takes the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x7b2451: lets go of it
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13 (folded 0x5d6cc9)

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x7b217d

    // cITSWinProcNameLotDialog (+8)
    bool Create(cIGZScriptableControlSet **controls) override;
    void SetLotName(const cIGZString *name) override { mLotName.Copy(*name); }
    bool ShowModal() override;
    void GetLotName(cIGZString *name) override;

    ifaces::cIGZWin *mWindow = nullptr;                  // +0x0c: not counted
    bool mShowing = false;                               // +0x10
    // DEVIATION(init): 0x7b1833 leaves this byte as the block had it; ShowModal clears it before the edit can tell anything.
    bool mNameRestored = false;                          // +0x11: the edit's text, as it first got the focus
    cRZString mLotName;                                  // +0x14: before the player changes it
    uint32_t mMaxLength = 30;                            // +0x34: in characters; the script's, once there is a window
    cRZAutoRefCount<cIGZWinBtn> mOkBtn;                  // +0x38
    cRZAutoRefCount<cIGZWinTextEdit> mNameEdit;          // +0x3c
    cRZAutoRefCount<cITSUICommandTarget> mCommandTarget; // +0x40: the dialog's commands for UI scripts

private:
    bool ClickButton(ifaces::cIGZWin *window, uint32_t button);
    bool IsTextValid();
    void EnableOk(bool enabled);
    void RegisterCommands();
    void ShowNameTaken();
    void AcceptName(ifaces::cIGZWin *window);
};

static_assert(sizeof(cTSWinProcNameLotDialog) == cTSWinProcNameLotDialog::kSize, "size");
static_assert(offsetof(cTSWinProcNameLotDialog, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcNameLotDialog, mShowing) == 0x10, "layout");
static_assert(offsetof(cTSWinProcNameLotDialog, mNameRestored) == 0x11, "layout");
static_assert(offsetof(cTSWinProcNameLotDialog, mLotName) == 0x14, "layout");
static_assert(offsetof(cTSWinProcNameLotDialog, mMaxLength) == 0x34, "layout");
static_assert(offsetof(cTSWinProcNameLotDialog, mOkBtn) == 0x38, "layout");
static_assert(offsetof(cTSWinProcNameLotDialog, mNameEdit) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcNameLotDialog, mCommandTarget) == 0x40, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcNameLotDialog_Constructor; // 0x7b1833
extern "C" const uint8_t cTSWinProcNameLotDialog_Destructor;  // 0x7b188e

extern "C" const OwnedVTable ts2_cTSWinProcNameLotDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNameLotDialog_face_vftable;
inline const void *cTSWinProcNameLotDialog::OwnVTable() { return &ts2_cTSWinProcNameLotDialog_vftable; }
inline const void *cTSWinProcNameLotDialog::OwnFaceVTable() { return &ts2_cTSWinProcNameLotDialog_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcDialogManagerDialogsA.cpp): each runs the member qualified; the calls inside
// stay virtual, as the original's.
struct cTSWinProcNameLotDialogAdapters {
    using Self = cTSWinProcNameLotDialog;
    using Face = cITSWinProcNameLotDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall Create(Face *face, void *, cIGZScriptableControlSet **controls);
    static bool __fastcall ShowModal(Face *face);
    static void __fastcall GetLotName(Face *face, void *, cIGZString *name);
};
