// cTSWinProcCustomerPopup (src/ui/cTSWinProcCustomerPopup.h).
#include "ui/cTSWinProcCustomerPopup.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomerPopup_vftable=??_7cTSWinProcCustomerPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomerPopup_popup_vftable=??_7cTSWinProcCustomerPopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomerPopup_customer_vftable=??_7cTSWinProcCustomerPopup@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomerPopup_Constructor=??0cTSWinProcCustomerPopup@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomerPopup_Destructor=??1cTSWinProcCustomerPopup@@UAE@XZ")

cTSWinProcCustomerPopup::cTSWinProcCustomerPopup(uint32_t scriptInstance)
    : mScriptInstance(scriptInstance != 0 ? scriptInstance : kDefaultScriptInstance)
{
}

cTSWinProcCustomerPopup::~cTSWinProcCustomerPopup() = default;

bool cTSWinProcCustomerPopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcCustomerPopup::kIID) {
        *ppv = static_cast<cITSWinProcCustomerPopup *>(this);
        AddRef();
        return true;
    }
    return cTSWinProcPopup::QueryInterface(riid, ppv);
}
