#pragma once
#include "game/vtable.h" // As
#include "gz/LoadUIScript.h"
#include "ifaces/cIGZWin.h"
#include "ui/cTSWinProcGrid.h"

// What the grids of the story album and its snapshots do with the thumbnails in their cells.

// The cell's window procedure as a thumbnail of the kind; null when the cell is empty or holds another kind.
template <class Thumbnail> cRZAutoRefCount<Thumbnail> ThumbnailIn(const cTSWinProcGrid::GridCell &cell, uint32_t iid)
{
    cRZAutoRefCount<Thumbnail> thumbnail;
    if (cell.mWinProc && !cell.mWinProc->QueryInterface(iid, thumbnail.AsPPVoid())) thumbnail = nullptr;
    return thumbnail;
}

// Gives a cell its window, made from the UI script, with the new thumbnail as its window procedure.
template <class Thumbnail>
bool FillCell(cTSWinProcGrid::GridCell *cell, ifaces::cIGZWin *parent, uint32_t script, Thumbnail *made)
{
    const cRZAutoRefCount<Thumbnail> thumbnail(made);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    if (!LoadUIScript(script, As<cIGZUnknown>(parent), procedure.Get(), nullptr, true)) return false;
    cell->mWindow = thumbnail->GetWindow();
    thumbnail->QueryInterface(1, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}
