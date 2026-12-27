// The base of the neighbourhood panel's pages (src/ui/cTSWinProcNeighborhoodSubPanel.h). Built /O1 as the game's.
#include "ui/cTSWinProcNeighborhoodSubPanel.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "ifaces/cIGZWin.h"

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodSubPanel_Destructor=??1cTSWinProcNeighborhoodSubPanel@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodSubPanel_face_vftable=??_7cTSWinProcNeighborhoodSubPanel@@6BcITSWinProcNeighborhoodSubPanel@@@")

cTSWinProcNeighborhoodSubPanel::cTSWinProcNeighborhoodSubPanel() {}

cTSWinProcNeighborhoodSubPanel::~cTSWinProcNeighborhoodSubPanel() noexcept {}

bool cTSWinProcNeighborhoodSubPanel::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcNeighborhoodSubPanel::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcNeighborhoodSubPanel *>(this);
    AddRef();
    return true;
}

void cTSWinProcNeighborhoodSubPanel::SetShown(bool shown)
{
    if (mWindow) mWindow->SetFlag(cGZWin::kFlagVisible, shown);
    if (shown) Refresh();
}

bool cTSWinProcNeighborhoodSubPanel::IsShown() { return mWindow && mWindow->IsVisible(); }

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcNeighborhoodSubPanelAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
void __fastcall Adapters::SetShown(Face *face, void *, bool shown) { static_cast<Self *>(face)->Self::SetShown(shown); }
bool __fastcall Adapters::IsShown(Face *face) { return static_cast<Self *>(face)->Self::IsShown(); }
