// cTSWinProcSims2IntroDialog (src/ui/cTSWinProcSims2IntroDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcSims2IntroDialog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled, FindChildIsOn
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSGameStateController.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService
#include "ui/cTSWinProcTutorialProgressDialog.h" // SetChildCaption

#pragma comment(linker, "/alternatename:_cTSWinProcSims2IntroDialog_Constructor=??0cTSWinProcSims2IntroDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSims2IntroDialog_vftable=??_7cTSWinProcSims2IntroDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSims2IntroDialog_face_vftable=??_7cTSWinProcSims2IntroDialog@@6BcITSWinProcSims2IntroDialog@@@")

using Window = ifaces::cIGZWin;

namespace {

constexpr int32_t kButtonCommand = 0x287259f6;     // param1 of the command a button sends; its id is param2

constexpr const char *kWelcomeSetting = "ShowTutorialWelcome";

} // namespace

// ---- the setting -----------------------------------------------------------------------------------------------------

TutorialWelcomeSetting::TutorialWelcomeSetting() { AcquireSettingsService(&mService); }

TutorialWelcomeSetting::~TutorialWelcomeSetting() { mService.ReleaseObject(); }

bool TutorialWelcomeSetting::Get() const
{
    gz::AnyBoolean value(true);
    const GZServiceString key(kWelcomeSetting);
    static_cast<cIGZPropertySetString *>(mService.mObject)->GetPropertyValue(&key, &value);
    return value.mValue != 0;
}

void TutorialWelcomeSetting::Set(bool show) const
{
    const GZServiceString key(kWelcomeSetting);
    gz::AnyBoolean value(show);
    static_cast<cIGZPropertySetString *>(mService.mObject)->SetProperty(&key, &value);
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

cTSWinProcSims2IntroDialog::cTSWinProcSims2IntroDialog() {}

cTSWinProcSims2IntroDialog::~cTSWinProcSims2IntroDialog() noexcept {}

bool cTSWinProcSims2IntroDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcSims2IntroDialog::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcSims2IntroDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcSims2IntroDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    auto *const controller = static_cast<cITSGameStateController *>(GetGameStateController());
    if (controller->GetModeId() == cTSGameStateController::kModeNeighborhood) {
        ShowNeighborhoodName(*controller->GetNeighborhoodInfo()->GetName());
        FitCheckBox();
    }
    return true;
}

void cTSWinProcSims2IntroDialog::ShowNeighborhoodName(const cRZString &name)
{
    cRZString format;
    nhood_preview::GetChildCaption(mWindow.Get(), kWelcomeText, &format);
    cRZString text;
    text.Sprintf(format.ToChar(), name.ToChar());
    ui_text::SetChildCaption(mWindow.Get(), kWelcomeText, &text);
}

// Makes the check box only as wide as its text asks for, and its parent with it, whose right edge stays where it was. A text
// that asks for more than the script gives the check box changes nothing.
void cTSWinProcSims2IntroDialog::FitCheckBox()
{
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!mWindow->GetChildInterfaceRecursive(kDontShowAgain, cIGZWinBtn::kIID, button.AsPPVoid())) return;

    cIGZWin *const checkBox = button->GetWindow();
    cGZRect area;
    checkBox->GetArea(&area.left);
    button->SizeToFit();
    if (area.right - area.left < checkBox->GetWidth()) {
        checkBox->SetAreaRect(&area.left);
        return;
    }
    auto *const parent = As<cIGZWin>(checkBox->GetParent());
    const int32_t right = parent->GetRight();
    checkBox->SetSize(checkBox->GetWidth(), area.bottom - area.top);
    parent->SetSize(checkBox->GetWidth() + 1, checkBox->GetHeight());
    parent->MoveTo(right - parent->GetWidth(), parent->GetTop());
}

bool cTSWinProcSims2IntroDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

bool cTSWinProcSims2IntroDialog::OnCommand(Window *, WindowMessage *message)
{
    if (message->param1 != kButtonCommand || message->param2 == kDontShowAgain) return false;
    ServiceCallWithHeld(mWindow.Get(), message->param2);
    return true;
}

uint32_t cTSWinProcSims2IntroDialog::ShowModal()
{
    if (mIsRunning) {
        mIsRunning = false; // though the first call still runs
        return 0;
    }
    const nhood_ui::WindowManagerRef manager;
    if (!manager || !LoadUIScript(kScript, nullptr, nullptr, mControls.AsOut(), true)) return 0;
    auto *const window = mControls ? As<Window>(mControls->GetWindowAt(0)) : nullptr;
    if (!window) return 0;
    cRZAutoRefCount<cIGZWinGen> host;
    if (!window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid())) return 0;

    const TutorialWelcomeSetting setting;
    const bool shows = setting.Get();
    host->SetWinProc(this);
    mIsRunning = true;
    FindChildAndSetEnabled(window, kDontShowAgain, !shows);
    if (Window *const main = manager.GetMainWindow()) {
        window->MoveTo((main->GetWidth() - window->GetWidth()) / 2, (main->GetHeight() - window->GetHeight()) / 2);
    }
    const uint32_t button = manager->DoModal(window);
    setting.Set(!FindChildIsOn(window, kDontShowAgain));
    mIsRunning = false;
    mControls = nullptr;
    return button;
}
