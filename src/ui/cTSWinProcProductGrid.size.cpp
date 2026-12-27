// cTSWinProcProductGrid (src/ui/cTSWinProcProductGrid.h). Built /O1 as the game's.
#include "ui/cTSWinProcProductGrid.h"

#include "ui/GridThumbnails.h"
#include "ui/cTSWinProcCatalogThumbnail.h"

#pragma comment(linker, "/alternatename:_cTSWinProcProductGrid_Constructor=??0cTSWinProcProductGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductGrid_vftable=??_7cTSWinProcProductGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductGrid_grid_vftable=??_7cTSWinProcProductGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductGrid_msgtarget_vftable=??_7cTSWinProcProductGrid@@6BcIGZMessageTarget@@@")

cTSWinProcProductGrid::cTSWinProcProductGrid()
{
    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing | kFlagResizeThumbArea, false);
}

cTSWinProcProductGrid::~cTSWinProcProductGrid() noexcept {}

bool cTSWinProcProductGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGrid2::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcProductGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mProducts = nullptr;
    return cTSWinProcGrid2::OnGenMessage6(window, message);
}

uint32_t cTSWinProcProductGrid::GetItemCount() { return mProducts ? static_cast<uint32_t>(mProducts->size()) : 0; }

bool cTSWinProcProductGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= GetItemCount()) return false;
    const auto thumbnail = ThumbnailIn<cTSWinProcCatalogThumbnail>(*cell, cTSWinProcCatalogThumbnail::kIID);
    if (!thumbnail) return false;
    thumbnail->SetProduct(mProducts->at(index).Get(), index, true);
    return true;
}

void cTSWinProcProductGrid::ResetAndRefresh(bool rebuildLayout) { cTSWinProcGrid2::ResetAndRefresh(rebuildLayout); }

cTSWinProcGridThumbnail *cTSWinProcProductGrid::CreateThumbnail() { return new cTSWinProcCatalogThumbnail; }
