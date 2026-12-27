// cTSWinProcUCPSubPanel (src/ui/cTSWinProcUCPSubPanel.h).
#include "ui/cTSWinProcUCPSubPanel.h"

#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZWin.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcUCPSubPanel_vftable=??_7cTSWinProcUCPSubPanel@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcUCPSubPanel_face_vftable=??_7cTSWinProcUCPSubPanel@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcUCPSubPanel_Constructor=??0cTSWinProcUCPSubPanel@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcUCPSubPanel_Destructor=??1cTSWinProcUCPSubPanel@@UAE@XZ")

cTSWinProcUCPSubPanel::cTSWinProcUCPSubPanel() : mFirst{nullptr}, mSecond{nullptr} {}

cTSWinProcUCPSubPanel::~cTSWinProcUCPSubPanel()
{
    if (mSecond.mObject != nullptr) static_cast<cIGZUnknown *>(mSecond.mObject)->Release();
    if (mFirst.mObject != nullptr) static_cast<cIGZUnknown *>(mFirst.mObject)->Release();
}

bool cTSWinProcUCPSubPanel::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcUCPSubPanel::kIID) {
        *ppv = static_cast<cITSWinProcUCPSubPanel *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcUCPSubPanel::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mSecond.Assign(window);
    return true;
}

bool cTSWinProcUCPSubPanel::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mFirst.Assign(nullptr);
    mSecond.Assign(nullptr);
    return true;
}

void cTSWinProcUCPSubPanel::SetShown(bool shown)
{
    auto *window = static_cast<ifaces::cIGZWin *>(mSecond.mObject);
    if (window != nullptr) {
        if (!shown) window->Hide();
        else window->SetVisible(1);
    }
    if (shown) UnidentifiedPanel4();
    UnidentifiedPanel9(shown);
}

bool cTSWinProcUCPSubPanel::IsShown()
{
    auto *window = static_cast<ifaces::cIGZWin *>(mSecond.mObject);
    return window != nullptr && window->IsVisible();
}

using Adapters = cTSWinProcUCPSubPanelAdapters;
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
void __fastcall Adapters::SetShown(cITSWinProcUCPSubPanel *face, void *, bool shown)
{
    static_cast<Self *>(face)->Self::SetShown(shown);
}
bool __fastcall Adapters::IsShown(cITSWinProcUCPSubPanel *face) { return static_cast<Self *>(face)->Self::IsShown(); }
