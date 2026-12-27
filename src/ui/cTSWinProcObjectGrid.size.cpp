// The grid of objects by their ids (src/ui/cTSWinProcObjectGrid.h). Built /O1 as the game's.
#include "ui/cTSWinProcObjectGrid.h"

#include "ui/cTSWinProcObjectThumbnail2.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcObjectGrid_vftable=??_7cTSWinProcObjectGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcObjectGrid_grid_vftable=??_7cTSWinProcObjectGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcObjectGrid_msgtarget_vftable=??_7cTSWinProcObjectGrid@@6BcIGZMessageTarget@@@")

cTSWinProcObjectGrid::cTSWinProcObjectGrid() = default;
cTSWinProcObjectGrid::~cTSWinProcObjectGrid() noexcept = default;

bool cTSWinProcObjectGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGrid2::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcObjectGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mItems.clear();
    return cTSWinProcGrid2::OnGenMessage6(window, message);
}

bool cTSWinProcObjectGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cTSWinProcObjectThumbnail2> thumbnail;
    if (!cell->mWinProc->QueryInterface(cTSWinProcObjectThumbnail2::kIID, thumbnail.AsPPVoid())) return false;
    if (mShowsObjects) {
        thumbnail->SetObject(mItems[index], index, true);
    } else {
        thumbnail->SetPerson(mItems[index], index, true);
    }
    return true;
}

cTSWinProcGridThumbnail *cTSWinProcObjectGrid::CreateThumbnail() { return new cTSWinProcObjectThumbnail2; }

void cTSWinProcObjectGrid::AddObject(int32_t objectId, bool update)
{
    mShowsObjects = true;
    mItems.push_back(objectId);
    if (update) UpdateLayout();
}

int32_t cTSWinProcObjectGrid::RemoveSelected(bool)
{
    constexpr uint32_t kNoSelection = 0xffffffff;
    const uint32_t index = GetFirstSelectedIndex();
    if (index == kNoSelection) return 0;
    const int32_t item = mItems[index];
    mItems.erase(mItems.begin() + index);
    if (mItems.empty()) {
        ClearSelection();
    } else {
        SetItemSelected(index == mItems.size() ? index - 1 : index, true, false, true);
    }
    UpdateLayout();
    return item;
}
