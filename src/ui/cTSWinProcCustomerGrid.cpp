// The customers of a business (src/ui/cTSWinProcCustomerGrid.h).
#include "ui/cTSWinProcCustomerGrid.h"

#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ui/cTSWinProcSimThumbnail.h"

#pragma comment(linker, "/alternatename:_cTSWinProcCustomerGrid_Destructor=??1cTSWinProcCustomerGrid@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomerGrid_vftable=??_7cTSWinProcCustomerGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomerGrid_grid_vftable=??_7cTSWinProcCustomerGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomerGrid_msgtarget_vftable=??_7cTSWinProcCustomerGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomerGrid_filter_vftable=??_7cTSWinProcCustomerGrid@@6B@")

cTSWinProcCustomerGrid::cTSWinProcCustomerGrid() {}

cTSWinProcCustomerGrid::~cTSWinProcCustomerGrid() noexcept {}

bool cTSWinProcCustomerGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (mPopup) mPopup->GetPopup()->DestroyWindow();
    mPopup = nullptr;
    return cTSWinProcNeighborGrid::OnGenMessage6(window, message);
}

bool cTSWinProcCustomerGrid::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    const cRZAutoRefCount<cTSWinProcCustomerThumbnail> thumbnail(new cTSWinProcCustomerThumbnail);
    if (!LoadThumbnail(parent, cell, thumbnail.Get())) return false;
    thumbnail->AddChildFilter(cTSWinProcSimThumbnail::kPopupArea, this);
    return true;
}

void cTSWinProcCustomerGrid::DestroyCell(GridCell *cell)
{
    if (cell->mWinProc) ThumbnailOf(*cell)->RemoveChildFilter(cTSWinProcSimThumbnail::kPopupArea, this);
    cTSWinProcNeighborGrid::DestroyCell(cell);
}

// ---- the popup -------------------------------------------------------------------------------------------------------

bool cTSWinProcCustomerGrid::FilterMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    if (message->id == WindowMessage::kMouseEnter) ShowPopup(window);
    if (message->id == WindowMessage::kMouseExit) HidePopup();
    return false;
}

void cTSWinProcCustomerGrid::ShowPopup(ifaces::cIGZWin *window)
{
    if (!mWindow) return;
    if (!mPopup) {
        mPopup = new cTSWinProcCustomerPopup;
        if (!mPopup->GetPopup()->LoadWindow()) mPopup = nullptr;
    }
    if (!mPopup) return;
    cITSWinProcPopup *const popup = mPopup->GetPopup();
    popup->SnapToAnchor(static_cast<ifaces::cIGZWin *>(mWindow->GetParent()));
    if (window) {
        popup->SetAvoidRect(window->GetScreenAreaPtr());
        popup->RequestShow(window, kPopupDelay);
    } else {
        popup->Show();
    }
}

void cTSWinProcCustomerGrid::HidePopup()
{
    if (mPopup) mPopup->GetPopup()->Hide();
}
