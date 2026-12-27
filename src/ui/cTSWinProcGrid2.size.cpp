// cTSWinProcGrid2 (src/ui/cTSWinProcGrid2.h).
#include "ui/cTSWinProcGrid2.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cIGZWinProc.h"
#include "ifaces/cIGZWin.h"
#include "ui/cTSWinProcGridThumbnail.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGrid2_vftable=??_7cTSWinProcGrid2@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGrid2_grid_vftable=??_7cTSWinProcGrid2@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGrid2_msgtarget_vftable=??_7cTSWinProcGrid2@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcGrid2_Constructor=??0cTSWinProcGrid2@@QAE@XZ")

namespace {

constexpr uint32_t kUnknownIid = 1; // cIGZUnknown

} // namespace

cTSWinProcGrid2::cTSWinProcGrid2() {}

cTSWinProcGrid2::~cTSWinProcGrid2() noexcept {}

bool cTSWinProcGrid2::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    const cRZAutoRefCount<cTSWinProcGridThumbnail> thumbnail(CreateThumbnail());
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    if (!LoadUIScript(mThumbnailScriptId, As<cIGZUnknown>(parent), procedure.Get(), nullptr, true)) return false;
    cell->mWindow = thumbnail->mWindow; // the script's window, which the thumbnail was attached to
    thumbnail->QueryInterface(kUnknownIid, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

bool __fastcall cTSWinProcGrid2Adapters::CreateCell(Self *self, void *, ifaces::cIGZWin *parent, Self::GridCell *cell)
{
    return self->Self::CreateCell(parent, cell);
}
