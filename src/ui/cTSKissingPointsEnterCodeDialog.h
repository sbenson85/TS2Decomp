#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "ui/cTSWinProcBaseUIDialog.h"

#include <cstdint>

// cITSKissingPointsEnterCodeDialog (4 slots): the dialog's +0x14 face.
class cITSKissingPointsEnterCodeDialog : public cIGZUnknown {
public:
    virtual bool Run() = 0; // slot 3: false when cancelled
};

// cTSKissingPointsEnterCodeDialog (0x18 bytes; RVAs 1.18.0.187): the dialog in which the player types the code of a reward
// to unlock it. A code that is no good is said so, and the dialog stays.
//   +0x00 cTSWinProcBaseUIDialog (the game's vtable 0xe00644, 31 slots)
//   +0x14 cITSKissingPointsEnterCodeDialog (0xe006c4, 4 slots)
class cTSKissingPointsEnterCodeDialog : public cTSWinProcBaseUIDialog, public cITSKissingPointsEnterCodeDialog {
public:
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kOriginalVTable = 0xe00644;
    static constexpr uint32_t kOriginalFaceVTable = 0xe006c4;
    static constexpr uint32_t kIid = 0xb19acd6d; // the class itself

    static constexpr uint32_t kScriptInstance = 0xfeed3204;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSKissingPointsEnterCodeDialog();                    // 0x7bfec6
    ~cTSKissingPointsEnterCodeDialog() noexcept override; // its base's, 0x6c969d (deleting: slot 5, 0x7bfeec)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7d9f97
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x7bff0b
    bool OnCommandA() override;                                       // slot 27, 0x7d9e9d: redeems the code, then closes

    // cITSKissingPointsEnterCodeDialog
    bool Run() override; // slot 3, folded 0x7baf7d
};
static_assert(sizeof(cTSKissingPointsEnterCodeDialog) == cTSKissingPointsEnterCodeDialog::kSize, "size");

extern "C" const uint8_t cTSKissingPointsEnterCodeDialog_Constructor; // 0x7bfec6
extern "C" const OwnedVTable ts2_cTSKissingPointsEnterCodeDialog_vftable;
extern "C" const OwnedVTable ts2_cTSKissingPointsEnterCodeDialog_face_vftable;
inline const void *cTSKissingPointsEnterCodeDialog::OwnVTable() { return &ts2_cTSKissingPointsEnterCodeDialog_vftable; }
inline const void *cTSKissingPointsEnterCodeDialog::OwnFaceVTable()
{
    return &ts2_cTSKissingPointsEnterCodeDialog_face_vftable;
}
