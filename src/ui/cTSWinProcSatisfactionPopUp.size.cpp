// cTSWinProcSatisfactionPopUp (src/ui/cTSWinProcSatisfactionPopUp.h). Built /O1 as the game's.
#include "ui/cTSWinProcSatisfactionPopUp.h"

#include "gz/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"

#pragma comment(linker, "/alternatename:_cTSWinProcSatisfactionPopUp_Constructor=??0cTSWinProcSatisfactionPopUp@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSatisfactionPopUp_Destructor=??1cTSWinProcSatisfactionPopUp@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSatisfactionPopUp_vftable=??_7cTSWinProcSatisfactionPopUp@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSatisfactionPopUp_popup_vftable=??_7cTSWinProcSatisfactionPopUp@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSatisfactionPopUp_face_vftable=??_7cTSWinProcSatisfactionPopUp@@6B@")

cTSWinProcSatisfactionPopUp::cTSWinProcSatisfactionPopUp() {}

cTSWinProcSatisfactionPopUp::~cTSWinProcSatisfactionPopUp() noexcept {}

bool cTSWinProcSatisfactionPopUp::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcSatisfactionPopUp::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcSatisfactionPopUp *>(this);
    AddRef();
    return true;
}

void cTSWinProcSatisfactionPopUp::OnBeforeShow()
{
    cIGZWin *const window = static_cast<cIGZWin *>(mWindow.mObject);
    if (window && window->GetWinMgr()) window->GetWinMgr()->SetFocus(window);
    UpdateLayout();
}
