// cTSWinProcReagentGrid (src/ui/cTSWinProcReagentGrid.h). Built /O1 as the game's.
#include "ui/cTSWinProcReagentGrid.h"

#include "ui/RewardsCatalogParts.h" // ThumbnailOf
#include "ui/cTSWinProcWitchSpellbook.h"

#pragma comment(linker, "/alternatename:_cTSWinProcReagentGrid_Constructor=??0cTSWinProcReagentGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcReagentGrid_Destructor=??1cTSWinProcReagentGrid@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcReagentGrid_vftable=??_7cTSWinProcReagentGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcReagentGrid_grid_vftable=??_7cTSWinProcReagentGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcReagentGrid_msgtarget_vftable=??_7cTSWinProcReagentGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcReagentGrid_face_vftable=??_7cTSWinProcReagentGrid@@6B@")

cTSWinProcReagentGrid::cTSWinProcReagentGrid() {}

cTSWinProcReagentGrid::~cTSWinProcReagentGrid() noexcept {}

bool cTSWinProcReagentGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcReagentGrid::kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcReagentGrid *>(this);
    AddRef();
    return true;
}

bool cTSWinProcReagentGrid::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindow = window;
    const bool attached = cTSWinProcGrid::OnGenMessage5(window, message);
    SetFlags(kFlagsOff, false);
    return attached;
}

bool cTSWinProcReagentGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mDialog = nullptr;
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcReagentGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    const auto thumbnail = rewards_catalog::ThumbnailOf<cTSWitchReagentThumbnail>(*cell);
    if (!thumbnail || index >= GetItemCount()) return false;
    thumbnail->SetReagent(mReagents[index], index);
    return true;
}

cTSWinProcGridThumbnail *cTSWinProcReagentGrid::CreateThumbnail() { return new cTSWitchReagentThumbnail; }

void cTSWinProcReagentGrid::SetReagents(const ReagentList *reagents)
{
    mReagents = *reagents;
    SetPage(0);
}

void cTSWinProcReagentGrid::SetThumbnailScript(uint32_t script)
{
    mReagentScript = script;
    mThumbnailScriptId = script;
}

void cTSWinProcReagentGrid::SetLayout(uint32_t rows, uint32_t columns)
{
    mThumbMarginX[0] = 0;
    mThumbMarginY[0] = 0;
    mRows[0] = rows;
    mMaxCells[0] = rows * columns;
}

void cTSWinProcReagentGrid::SetDialog(cITSWinProcWitchSpellbook *dialog) { mDialog = dialog; }

void cTSWinProcReagentGrid::RebuildCells()
{
    mUnidentified17c.clear();
    for (GridCell &cell : mCells) DestroyCell(&cell);
    mCurrentPage = 0;
    mCells.clear();
    UpdateLayout();
}
