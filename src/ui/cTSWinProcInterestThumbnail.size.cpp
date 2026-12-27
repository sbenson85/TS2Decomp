// cTSWinProcInterestThumbnail (src/ui/cTSWinProcInterestThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcInterestThumbnail.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSPerson.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSHoverProxyFilter.h"
#include "ui/cTSWinProcStepFillBar.h"

#pragma comment(linker, "/alternatename:_cTSWinProcInterestThumbnail_Constructor=??0cTSWinProcInterestThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcInterestThumbnail_Destructor=??1cTSWinProcInterestThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInterestThumbnail_vftable=??_7cTSWinProcInterestThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInterestThumbnail_face_vftable=??_7cTSWinProcInterestThumbnail@@6BcITSWinProcInterestThumbnail@@@")

namespace {

constexpr int32_t kMostInterest = 1000;
constexpr int32_t kInterestSteps = 10;

} // namespace

cTSWinProcInterestThumbnail::cTSWinProcInterestThumbnail() {}

cTSWinProcInterestThumbnail::~cTSWinProcInterestThumbnail() noexcept {}

bool cTSWinProcInterestThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcInterestThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcInterestThumbnail *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcInterestThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    AttachBar();
    if (cITSGlobals *const globals = TSGlobals()) mBridge = static_cast<cITSUIBridge *>(globals->GetUIBridge());
    return true;
}

void cTSWinProcInterestThumbnail::AttachBar()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterface(kBar, cIGZWinGen::kIID, host.AsPPVoid())) return;
    mBar = new cTSWinProcStepFillBar;
    mBar->SetOrientation(cITSWinProcFillBar::kHorizontal);
    mBar->SetStyle(cITSWinProcFillBar::kFromLeft);
    mBar->SetMax(kMostInterest);
    mBar->SetMin(0);
    mBar->SetStep(kInterestSteps);
    mBar->SetEditable(TSGlobals()->TestingCheatsEnabled());
    mBar->SetHostWindow(As<ifaces::cIGZWin>(mWindow.Get()));
    if (!host->SetWinProc(mBar->AsWinProc())) return;
    // The bar's window shows its caption as a tooltip.
    cIGZWin *const barWindow = static_cast<cIGZWin *>(host->GetWindow());
    const cRZAutoRefCount<cTSHoverProxyFilter> tooltip(new cTSHoverProxyFilter(barWindow));
    barWindow->AddMessageHook(As<ifaces::cIGZWinMessageFilter>(tooltip.Get()));
}

bool cTSWinProcInterestThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mButton = nullptr;
    mBar = nullptr;
    mBridge = nullptr;
    return true;
}

bool cTSWinProcInterestThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 == cITSWinProcFillBar::kValueChanged) Refresh();
    return false;
}

// ---- the interest ----------------------------------------------------------------------------------------------------

void cTSWinProcInterestThumbnail::SetInterest(uint32_t personData)
{
    mPersonData = personData;
    if (!mWindow) return;
    mWindow->SetFlag(cGZWin::kFlagVisible, personData != 0);
    Refresh();
}

void cTSWinProcInterestThumbnail::SetTexts(const cIGZString &name, const cIGZString &description)
{
    if (mButton) {
        mButton->SetCaption(&name);
        mButton->SetTooltip(&description);
    }
    if (mBar && mBar->GetWindow()) As<cIGZWin>(mBar->GetWindow())->SetCaption(&description);
}

void cTSWinProcInterestThumbnail::Refresh()
{
    if (!mWindow || !mWindow->IsVisible() || !mBridge || mPersonData == 0) return;
    cITSPerson *const person = mBridge->GetSelectedPerson();
    if (!person || !mBar) return;
    if (mBar->IsChanged()) person->SetPersonData(mPersonData, mBar->GetValue(), 1);
    mBar->SetValue(static_cast<int16_t>(person->GetPersonData(mPersonData, 1)), false, false);
    mBar->SetChanged(false);
}
