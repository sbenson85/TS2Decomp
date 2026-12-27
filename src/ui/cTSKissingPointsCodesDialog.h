#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSKissingPointsCodesGrid.h"
#include "ui/cTSWinProcBaseUIDialog.h"

#include <cstddef>
#include <cstdint>

// cITSKissingPointsCodesDialog (4 slots): the dialog's +0x14 face.
class cITSKissingPointsCodesDialog : public cIGZUnknown {
public:
    virtual bool Run() = 0; // slot 3, 0x7bfff5: lists the rewards again and runs the dialog; false when cancelled
};

// cTSKissingPointsCodesDialog (0x1c bytes; RVAs 1.18.0.187): the dialog with the codes of the rewards the player has, and a
// button to enter one. The UI's dialog manager keeps it (cITSUIDialogManager::GetKissingPointsCodesDialog), and makes it.
//   +0x00 cTSWinProcBaseUIDialog (the game's vtable 0xdecf0c, 31 slots)
//   +0x14 cITSKissingPointsCodesDialog (0xdecf8c, 4 slots)
class cTSKissingPointsCodesDialog : public cTSWinProcBaseUIDialog, public cITSKissingPointsCodesDialog {
public:
    static constexpr uint32_t kSize = 0x1c;
    static constexpr uint32_t kOriginalVTable = 0xdecf0c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdecf8c;
    static constexpr uint32_t kIid = 0x319a9e23; // the class itself

    static constexpr uint32_t kScriptInstance = 0xfeed3200;
    static constexpr uint32_t kGridWindow = 0x1001;
    static constexpr uint32_t kEnterCodeButton = 0x2000;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSKissingPointsCodesDialog();                    // inline in the game (0x6c9c0b)
    ~cTSKissingPointsCodesDialog() noexcept override; // 0x6c9421 (deleting: slot 5, 0x6c96e1)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7bffbf
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcBaseDialog
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7c001b: attached
    uint32_t GetScriptInstance() override { return kScriptInstance; }             // slot 25, 0x6ca3a6
    bool OnCommandId(uint32_t id) override;                                       // slot 26, 0x7bff11

    // cITSKissingPointsCodesDialog
    bool Run() override;

    bool EnterCode(); // 0x7bff29: asks the player for one; true

    cRZAutoRefCount<cTSKissingPointsCodesGrid> mGrid; // +0x18
};
static_assert(sizeof(cTSKissingPointsCodesDialog) == cTSKissingPointsCodesDialog::kSize, "size");
static_assert(offsetof(cTSKissingPointsCodesDialog, mGrid) == 0x18, "layout");

extern "C" const uint8_t cTSKissingPointsCodesDialog_Constructor;
extern "C" const OwnedVTable ts2_cTSKissingPointsCodesDialog_vftable;
extern "C" const OwnedVTable ts2_cTSKissingPointsCodesDialog_face_vftable;
inline const void *cTSKissingPointsCodesDialog::OwnVTable() { return &ts2_cTSKissingPointsCodesDialog_vftable; }
inline const void *cTSKissingPointsCodesDialog::OwnFaceVTable() { return &ts2_cTSKissingPointsCodesDialog_face_vftable; }
