// cTSKissingPointsCodesDialog (src/ui/cTSKissingPointsCodesDialog.h). Built /O1 as the game's.
#include "ui/cTSKissingPointsCodesDialog.h"

#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinGen.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSKissingPointsEnterCodeDialog.h"
#include "ui/cTSKissingPointsParts.h"

#pragma comment(linker, "/alternatename:_cTSKissingPointsCodesDialog_Constructor=??0cTSKissingPointsCodesDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSKissingPointsCodesDialog_vftable=??_7cTSKissingPointsCodesDialog@@6BcTSWinProcBaseUIDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSKissingPointsCodesDialog_face_vftable=??_7cTSKissingPointsCodesDialog@@6BcITSKissingPointsCodesDialog@@@")

cTSKissingPointsCodesDialog::cTSKissingPointsCodesDialog() {}

cTSKissingPointsCodesDialog::~cTSKissingPointsCodesDialog() noexcept {}

bool cTSKissingPointsCodesDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSKissingPointsCodesDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseUIDialog::OnGenMessage5(window, message)) return false;
    auto *const own = static_cast<ifaces::cIGZWin *>(mWindow.mObject);
    cRZAutoRefCount<cIGZWinGen> gridWindow;
    if (own->GetChildInterfaceRecursive(kGridWindow, cIGZWinGen::kIID, gridWindow.AsPPVoid())) {
        mGrid = new cTSKissingPointsCodesGrid(As<ifaces::cIGZWinGen>(gridWindow.Get()));
        mGrid->UpdateLayout();
    }
    return true;
}

bool cTSKissingPointsCodesDialog::OnCommandId(uint32_t id)
{
    return id == kEnterCodeButton ? EnterCode() : cTSWinProcBaseUIDialog::OnCommandId(id);
}

bool cTSKissingPointsCodesDialog::EnterCode()
{
    const cRZAutoRefCount<cTSKissingPointsEnterCodeDialog> dialog(new cTSKissingPointsEnterCodeDialog);
    dialog->LoadWindow();
    dialog->Run();
    if (mGrid) mGrid->UpdateLayout();
    return true;
}

bool cTSKissingPointsCodesDialog::Run()
{
    if (mGrid) mGrid->UpdateLayout();
    return RunModal(kissing_points::kCentered) != 0;
}
