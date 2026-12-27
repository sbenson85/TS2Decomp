// A grid of neighbours in the windows of a Sim's own business (src/ui/cTSWinProcNeighborGrid.h).
#include "ui/cTSWinProcNeighborGrid.h"

#include "gz/LoadUIScript.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZWinGen.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/cTSWinProcSimThumbnail.h"

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborGrid_Constructor=??0cTSWinProcNeighborGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborGrid_Destructor=??1cTSWinProcNeighborGrid@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborGrid_vftable=??_7cTSWinProcNeighborGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborGrid_grid_vftable=??_7cTSWinProcNeighborGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborGrid_msgtarget_vftable=??_7cTSWinProcNeighborGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborGrid_filter_vftable=??_7cTSWinProcNeighborGrid@@6B@")

namespace {

constexpr int32_t kStopwatchMilliseconds = 4; // a cRZStopwatch mode

} // namespace

cTSWinProcNeighborGrid::cTSWinProcNeighborGrid()
{
    mSinceClick.Construct(kStopwatchMilliseconds);
}

cTSWinProcNeighborGrid::~cTSWinProcNeighborGrid() noexcept {}

cTSWinProcSimThumbnail *cTSWinProcNeighborGrid::ThumbnailOf(const GridCell &cell)
{
    return static_cast<cTSWinProcSimThumbnail *>(cell.mWinProc.Get());
}

bool cTSWinProcNeighborGrid::AttachGrid(cIGZWinGen *window, int32_t lotNumber, uint32_t thumbnailScript)
{
    if (!window) return false;
    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing | kFlagResizeThumbArea, false);
    mLotNumber = lotNumber;
    mThumbnailScript = thumbnailScript;
    window->SetWinProc(static_cast<cIGZWinProc *>(this));
    return true;
}

bool cTSWinProcNeighborGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mSinceClick.Stop();
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

// ---- the thumbnails --------------------------------------------------------------------------------------------------

void cTSWinProcNeighborGrid::SetNeighbors(const BusinessPersonIdVector &neighborIds)
{
    if (mNeighborIds == neighborIds) {
        SetPage(mCurrentPage);
        return;
    }
    mNeighborIds = neighborIds;
    UpdateLayout();
}

bool cTSWinProcNeighborGrid::LoadThumbnail(ifaces::cIGZWin *parent, GridCell *cell, cTSWinProcSimThumbnail *thumbnail)
{
    if (!LoadUIScript(mThumbnailScript, reinterpret_cast<cIGZUnknown *>(parent), thumbnail, nullptr, true)) return false;
    cell->mWindow = thumbnail->mWindow;
    thumbnail->QueryInterface(1, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

bool cTSWinProcNeighborGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cTSWinProcSimThumbnail *const thumbnail = ThumbnailOf(*cell);
    const int32_t neighborId = mNeighborIds[index];
    if (thumbnail->mNeighborId == neighborId && thumbnail->mLotNumber == mLotNumber) {
        thumbnail->Update();
    } else {
        thumbnail->SetNeighbor(neighborId, mLotNumber);
        thumbnail->ShowPicture();
    }
    return true;
}

// ---- the clicks ------------------------------------------------------------------------------------------------------

bool cTSWinProcNeighborGrid::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param1)) {
    case cTSWinProcSimThumbnail::kCommandNeighbor: OnNeighborClick(message); return true;
    case cTSWinProcSimThumbnail::kCommandNeighborR: OnNeighborClickR(message); return true;
    default: return cTSWinProcGrid::OnCommand(window, message);
    }
}

void cTSWinProcNeighborGrid::OnNeighborClick(const WindowMessage *message)
{
    if (mLotNumber != business_ui::CurrentLotNumber()) return;
    if (mSinceClick.IsRunning() && mSinceClick.Elapsed() < kDoubleClickTime) {
        business_ui::GoToNeighbor(message->param2);
        mSinceClick.Stop();
    } else {
        mSinceClick.Restart();
    }
}

void cTSWinProcNeighborGrid::OnNeighborClickR(const WindowMessage *message)
{
    if (mLotNumber == business_ui::CurrentLotNumber()) business_ui::ToggleFollowNeighbor(message->param2);
}
