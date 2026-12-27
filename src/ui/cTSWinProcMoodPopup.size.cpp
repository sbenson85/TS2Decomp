// cTSWinProcMoodPopup (src/ui/cTSWinProcMoodPopup.h). Built /O1 as the game's.
#include "ui/cTSWinProcMoodPopup.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "ui/CalloutParts.h"

#pragma comment(linker, "/alternatename:_cTSWinProcMoodPopup_Constructor=??0cTSWinProcMoodPopup@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcMoodPopup_Destructor=??1cTSWinProcMoodPopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMoodPopup_vftable=??_7cTSWinProcMoodPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMoodPopup_popup_vftable=??_7cTSWinProcMoodPopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMoodPopup_own_vftable=??_7cTSWinProcMoodPopup@@6B@")

namespace {
constexpr uint32_t kIidGZWin = 0x22ba0121;
}

cTSWinProcMoodPopup::cTSWinProcMoodPopup(uint32_t scriptInstance) : mScriptInstance(scriptInstance) {}

cTSWinProcMoodPopup::~cTSWinProcMoodPopup() noexcept {}

bool cTSWinProcMoodPopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcMoodPopup::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcMoodPopup *>(this);
    AddRef();
    return true;
}

uint32_t cTSWinProcMoodPopup::GetScriptInstance() { return mScriptInstance ? mScriptInstance : kDefaultScript; }

bool cTSWinProcMoodPopup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    cIGZWin *const popup = callout::WindowOf(*this);
    popup->GetChildInterfaceRecursive(kHeaderText, cIGZWinText::kIID, mHeader.AsPPVoid());
    popup->GetChildInterfaceRecursive(kDescriptionText, cIGZWinText::kIID, mDescription.AsPPVoid());
    popup->GetChildInterfaceRecursive(kDescriptionFrame, kIidGZWin, mDescriptionFrame.AsPPVoid());

    // The margin below the last text there is.
    if (mHeader) mBottomMargin = callout::MarginBelow(popup, callout::WindowOf(mHeader.Get()));
    if (mDescription) mBottomMargin = callout::MarginBelow(popup, callout::WindowOf(mDescription.Get()));
    return true;
}

void cTSWinProcMoodPopup::OnBeforeShow()
{
    cIGZWin *const window = callout::WindowOf(*this);
    if (!window) return;
    callout::TextColumn column(window);
    if (mHeader) column.Fit(mHeader.Get());
    if (mDescription) {
        cIGZWin *const description = callout::WindowOf(mDescription.Get());
        callout::MoveTo(description, column.Bottom());
        column.Fit(mDescription.Get());
        if (mDescriptionFrame) mDescriptionFrame->SetAreaRect(description->GetAreaPtr());
    }
    window->SetHeight(mBottomMargin + column.Bottom());
    UpdateLayout();
}
