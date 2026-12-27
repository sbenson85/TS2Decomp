// cTSKissingPointsEnterCodeDialog (src/ui/cTSKissingPointsEnterCodeDialog.h). Built /O1 as the game's.
#include "ui/cTSKissingPointsEnterCodeDialog.h"

#include "gz/cIGZWin.h"
#include "rz/StringKeyParser.h" // rzstring::UpperCase
#include "rz/cRZString.h"
#include "ts/cTSTradeableRewardsService.h"
#include "ui/cTSKissingPointsParts.h"
#include "ui/cTSUIWinHandler.h" // cTSUIWaitCursor

#pragma comment(linker, "/alternatename:_cTSKissingPointsEnterCodeDialog_Constructor=??0cTSKissingPointsEnterCodeDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSKissingPointsEnterCodeDialog_vftable=??_7cTSKissingPointsEnterCodeDialog@@6BcTSWinProcBaseUIDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSKissingPointsEnterCodeDialog_face_vftable=??_7cTSKissingPointsEnterCodeDialog@@6BcITSKissingPointsEnterCodeDialog@@@")

namespace {

constexpr uint32_t kMessages = 0xe6; // the string table
constexpr uint32_t kCodeNotValid = 0xc;

// Whether the code unlocked its reward.
bool Redeem(cITSTradeableRewardsService *rewards, cRZString &code)
{
    const cTSUIWaitCursor waitCursor;
    rzstring::UpperCase(code);
    return rewards->RedeemCode(&code);
}

} // namespace

cTSKissingPointsEnterCodeDialog::cTSKissingPointsEnterCodeDialog() {}

cTSKissingPointsEnterCodeDialog::~cTSKissingPointsEnterCodeDialog() noexcept {}

bool cTSKissingPointsEnterCodeDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSKissingPointsEnterCodeDialog::Run() { return RunModal(kissing_points::kCentered) != 0; }

bool cTSKissingPointsEnterCodeDialog::OnCommandA()
{
    auto *const window = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    if (cIGZWin *const edit = kissing_points::FindChild(window, kissing_points::kCodeEdit)) {
        cRZString code(*edit->GetCaption());
        const auto rewards = kissing_points::Rewards();
        if (rewards && !Redeem(rewards.Get(), code)) {
            kissing_points::ShowMessage(kMessages, kCodeNotValid, kissing_points::kTexts, 0, 0, 0);
            return true;
        }
    }
    return cTSWinProcBaseUIDialog::OnCommandA();
}
