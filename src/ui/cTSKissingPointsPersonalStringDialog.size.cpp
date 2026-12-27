// cTSKissingPointsPersonalStringDialog (src/ui/cTSKissingPointsPersonalStringDialog.h). Built /O1 as the game's.
#include "ui/cTSKissingPointsPersonalStringDialog.h"

#include "gz/cIGZWin.h"
#include "rz/cRZString.h"
#include "ts/cTSTradeableRewardsService.h"
#include "ui/NeighborhoodDialogParts.h" // kStringGroup
#include "ui/cTSKissingPointsParts.h"

#pragma comment(linker, "/alternatename:_cTSKissingPointsPersonalStringDialog_Constructor=??0cTSKissingPointsPersonalStringDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSKissingPointsPersonalStringDialog_vftable=??_7cTSKissingPointsPersonalStringDialog@@6BcTSWinProcBaseUIDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSKissingPointsPersonalStringDialog_face_vftable=??_7cTSKissingPointsPersonalStringDialog@@6BcITSKissingPointsPersonalStringDialog@@@")

namespace {

// The texts of the messages: a string table and an entry of it.
constexpr uint32_t kTextMessages = 0xd7, kTextNotValid = 0xe;
constexpr uint32_t kRewardMessages = 0xe6, kTextNotSaved = 0xe;

} // namespace

cTSKissingPointsPersonalStringDialog::cTSKissingPointsPersonalStringDialog() {}

cTSKissingPointsPersonalStringDialog::~cTSKissingPointsPersonalStringDialog() noexcept {}

bool cTSKissingPointsPersonalStringDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSKissingPointsPersonalStringDialog::Run() { return RunModal(kissing_points::kCentered) != 0; }

void cTSKissingPointsPersonalStringDialog::SetReward(cITSTradeableRewardInfo *reward) { mReward = reward; }

bool cTSKissingPointsPersonalStringDialog::OnCommandA()
{
    auto *const window = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    cIGZWin *const edit = kissing_points::FindChild(window, kissing_points::kCodeEdit);
    if (edit && mReward && !SaveText(cRZString(*edit->GetCaption()))) return false;
    return cTSWinProcBaseUIDialog::OnCommandA();
}

bool cTSKissingPointsPersonalStringDialog::SaveText(const cRZString &text)
{
    const auto rewards = kissing_points::Rewards();
    if (!rewards) return true;
    if (!rewards->IsValidCodeText(&text)) {
        kissing_points::ShowMessage(kTextMessages, kTextNotValid, nhood_ui::kStringGroup, 0, 0, 0);
        return false;
    }
    if (!rewards->SetRewardCode(mReward->GetId(), &text)) {
        kissing_points::ShowMessage(kRewardMessages, kTextNotSaved, kissing_points::kTexts, 0, 0, 0);
        return false;
    }
    cRZString saved; // as the service keeps it
    rewards->GetRewardCode(mReward->GetId(), &saved);
    mReward->SetCode(saved);
    return true;
}
