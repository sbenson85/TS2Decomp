// cTSWinProcSelectCollectionDialog (src/ui/cTSWinProcSelectCollectionDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcSelectCollectionDialog.h"

#include "cas/cTSBinInfo.h"
#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/TopCallersA.h"  // SetWindowEnabled
#include "ui/ChildWindows.h"
#include "ui/CollectionDialogParts.h"
#include "ui/cTSWinProcCollectionsCatalog.h"

#pragma comment(linker, "/alternatename:_cTSWinProcSelectCollectionDialog_Constructor=??0cTSWinProcSelectCollectionDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSelectCollectionDialog_vftable=??_7cTSWinProcSelectCollectionDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSelectCollectionDialog_face_vftable=??_7cTSWinProcSelectCollectionDialog@@6BcITSWinProcSelectCollectionDialog@@@")

cTSWinProcSelectCollectionDialog::cTSWinProcSelectCollectionDialog() {}

cTSWinProcSelectCollectionDialog::~cTSWinProcSelectCollectionDialog() noexcept {}

bool cTSWinProcSelectCollectionDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcSelectCollectionDialog::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcSelectCollectionDialog *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcSelectCollectionDialog::LoadWindow(cIGZScriptableControlSet **controls)
{
    return collection_dialogs::LoadDialogWindow(kScript, this, controls);
}

bool cTSWinProcSelectCollectionDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mCatalog = new cTSWinProcCollectionsCatalog;
    mCatalog->SetGridSize(3, 5);
    mCatalog->SetTypeMask(mTypeMask);
    AttachChildWinProc(As<cIGZWin>(mWindow.Get()), kCatalogWindow, mCatalog.Get());
    return true;
}

bool cTSWinProcSelectCollectionDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

bool cTSWinProcSelectCollectionDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param1)) {
    case cTSWinProcGrid::kCommandGrid:
        return OnButton(window, message);
    case cTSWinProcCollectionsCatalog::kSelectionChanged:
        if (mCatalog) UpdateAcceptButton();
        return true;
    default:
        return cRZWinProc4::OnCommand(window, message);
    }
}

bool cTSWinProcSelectCollectionDialog::OnButton(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (message->param2) {
    case collection_dialogs::kCancelButton:
        ServiceCallWithHeld(window, false);
        return true;
    case collection_dialogs::kAcceptButton:
        ServiceCallWithHeld(window, true);
        return true;
    default:
        return false;
    }
}

void cTSWinProcSelectCollectionDialog::UpdateAcceptButton()
{
    SetWindowEnabled(mWindow.Get(), collection_dialogs::kAcceptButton, GetSelectedCollection() != nullptr);
}

void cTSWinProcSelectCollectionDialog::CenterOn(ifaces::cIGZWin *other)
{
    mWindow->MoveTo((other->GetWidth() - mWindow->GetWidth()) / 2, (other->GetHeight() - mWindow->GetHeight()) / 2);
}

bool cTSWinProcSelectCollectionDialog::Run(CollectionItemId *item)
{
    bool accepted = false;
    if (mWindow && !mIsRunning) {
        collection_dialogs::ShowPartForPanelMode(mWindow.Get());
        if (auto *const windows = As<ifaces::cIGZWinMgr>(GetCachedServiceObjectD())) {
            mIsRunning = true;
            if (auto *const mainWindow = As<ifaces::cIGZWin>(windows->GetMainWindow())) CenterOn(mainWindow);
            if (mCatalog) {
                mCatalog->SetItem(item);
                mCatalog->Refresh();
                mCatalog->SelectFirstWithoutItem(false);
            }
            UpdateAcceptButton();
            accepted = windows->DoModal(mWindow.Get()) != 0;
        }
    }
    mIsRunning = false;
    return accepted;
}

// ---- the collections -------------------------------------------------------------------------------------------------

void cTSWinProcSelectCollectionDialog::SetTypeMask(uint32_t types)
{
    mTypeMask = types;
    if (mCatalog) mCatalog->SetTypeMask(types);
}

void cTSWinProcSelectCollectionDialog::SetShowsHidden(bool shows)
{
    mShowsHidden = shows;
    if (mCatalog) mCatalog->SetShowsHidden(shows);
}

cIGZUnknown *cTSWinProcSelectCollectionDialog::GetSelectedCollection()
{
    return mCatalog ? mCatalog->GetSelectedCollection() : nullptr;
}
