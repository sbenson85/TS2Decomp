#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcBaseUIDialog.h"

#include <cstddef>
#include <cstdint>

class cITSTradeableRewardInfo;
class cRZString;

// cITSKissingPointsPersonalStringDialog (5 slots): the dialog's +0x14 face.
class cITSKissingPointsPersonalStringDialog : public cIGZUnknown {
public:
    virtual bool Run() = 0;                                     // slot 3: false when cancelled
    virtual void SetReward(cITSTradeableRewardInfo *reward) = 0; // slot 4: whose text it asks for; eax-ignored: 0x7d9a05 drops it
};

// cTSKissingPointsPersonalStringDialog (0x1c bytes; RVAs 1.18.0.187): the dialog in which the player types the text of their
// own that goes into the code of a reward they have. A text that is no good is said so, and the dialog stays.
//   +0x00 cTSWinProcBaseUIDialog (the game's vtable 0xe0365c, 31 slots)
//   +0x14 cITSKissingPointsPersonalStringDialog (0xe036dc, 5 slots)
class cTSKissingPointsPersonalStringDialog : public cTSWinProcBaseUIDialog, public cITSKissingPointsPersonalStringDialog {
public:
    static constexpr uint32_t kSize = 0x1c;
    static constexpr uint32_t kOriginalVTable = 0xe0365c;
    static constexpr uint32_t kOriginalFaceVTable = 0xe036dc;
    static constexpr uint32_t kIid = 0xf19ecefd; // the class itself

    static constexpr uint32_t kScriptInstance = 0xfeed3202;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSKissingPointsPersonalStringDialog();                    // 0x7dc929
    ~cTSKissingPointsPersonalStringDialog() noexcept override; // 0x7dc966 (deleting: slot 5, 0x7dc9b7)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7dcb25
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x7dc9d6
    bool OnCommandA() override;                                       // slot 27, 0x7dc9dc: saves the text, then closes

    // cITSKissingPointsPersonalStringDialog
    bool Run() override;                                      // slot 3, folded 0x7baf7d
    void SetReward(cITSTradeableRewardInfo *reward) override; // slot 4, folded

    cRZAutoRefCount<cITSTradeableRewardInfo> mReward; // +0x18

private:
    bool SaveText(const cRZString &text); // false, said why, when the text is no good (inline in 0x7dc9dc)
};
static_assert(sizeof(cTSKissingPointsPersonalStringDialog) == cTSKissingPointsPersonalStringDialog::kSize, "size");
static_assert(offsetof(cTSKissingPointsPersonalStringDialog, mReward) == 0x18, "layout");

extern "C" const uint8_t cTSKissingPointsPersonalStringDialog_Constructor; // 0x7dc929
extern "C" const OwnedVTable ts2_cTSKissingPointsPersonalStringDialog_vftable;
extern "C" const OwnedVTable ts2_cTSKissingPointsPersonalStringDialog_face_vftable;
inline const void *cTSKissingPointsPersonalStringDialog::OwnVTable()
{
    return &ts2_cTSKissingPointsPersonalStringDialog_vftable;
}
inline const void *cTSKissingPointsPersonalStringDialog::OwnFaceVTable()
{
    return &ts2_cTSKissingPointsPersonalStringDialog_face_vftable;
}
