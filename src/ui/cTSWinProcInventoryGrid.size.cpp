// cTSWinProcInventoryGrid (src/ui/cTSWinProcInventoryGrid.h).
#include "ui/cTSWinProcInventoryGrid.h"

#include "game/vtable.h"
#include "ifaces/cIGZWin.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ui/cTSWinProcObjectThumbnail2.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryGrid_vftable=??_7cTSWinProcInventoryGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryGrid_grid_vftable=??_7cTSWinProcInventoryGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryGrid_msgtarget_vftable=??_7cTSWinProcInventoryGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcInventoryGrid_Constructor=??0cTSWinProcInventoryGrid@@QAE@_N@Z")

namespace {

constexpr uint32_t kNoSelection = 0xffffffff;

} // namespace

cTSWinProcInventoryGrid::cTSWinProcInventoryGrid(bool resetAtDetach) : mResetAtDetach(resetAtDetach)
{
    mManager = new cTSInventoryManager(true);
}

cTSWinProcInventoryGrid::~cTSWinProcInventoryGrid() noexcept {}

bool cTSWinProcInventoryGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGrid2::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcInventoryGrid::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcGrid2::OnGenMessage5(window, message)) return false;
    if (!mManager) mManager = new cTSInventoryManager(true);
    return true;
}

bool cTSWinProcInventoryGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (mManager && mResetAtDetach) mManager->Reset();
    mManager = nullptr;
    mTokens.clear();
    return cTSWinProcGrid2::OnGenMessage6(window, message);
}

cTSWinProcGridThumbnail *cTSWinProcInventoryGrid::CreateThumbnail() { return new cTSWinProcObjectThumbnail2; }

bool cTSWinProcInventoryGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cTSWinProcObjectThumbnail2> thumbnail;
    if (!cell->mWinProc->QueryInterface(cTSWinProcObjectThumbnail2::kIID, thumbnail.AsPPVoid())) return false;
    cITSObject *const object = mManager->LoadObject(mTokens[index]);
    if (!object) return false;
    thumbnail->SetDrawnAnew(mPicturesDrawnAnew);
    thumbnail->SetObject(static_cast<int16_t>(object->GetObjectId()), index, true);
    return true;
}

void cTSWinProcInventoryGrid::ResetAndRefresh(bool rebuildLayout)
{
    mTokens.clear();
    cTSWinProcGrid2::ResetAndRefresh(rebuildLayout);
}

void cTSWinProcInventoryGrid::LoadInventory(cITSInventory *inventory, cITSInventoryTokenFilter *filter, bool update)
{
    mManager->SetInventory(inventory);
    mTokens.clear();
    const auto count = static_cast<int16_t>(inventory ? inventory->TokenCount() : 0);
    for (int16_t i = 0; i < count; ++i) {
        cITSInventoryToken *const token = inventory->GetTokenAt(i);
        if (token && (!filter || filter->Accept(token))) mTokens.push_back(i);
    }
    if (update) UpdateLayout();
}

void cTSWinProcInventoryGrid::LoadPerson(cITSPerson *person, cITSInventoryTokenFilter *filter, bool update)
{
    LoadInventory(person ? As<cITSInventory>(person->GetSimInventory()) : nullptr, filter, update);
}

void cTSWinProcInventoryGrid::AddToken(int16_t token, bool update)
{
    if (std::find(mTokens.begin(), mTokens.end(), token) == mTokens.end()) mTokens.push_back(token);
    if (update) UpdateLayout();
}

void cTSWinProcInventoryGrid::AddObject(int16_t objectId, bool update)
{
    AddToken(mManager->ReturnObject(objectId), update);
}

void cTSWinProcInventoryGrid::RemoveSelected(bool)
{
    const uint32_t index = GetFirstSelectedIndex();
    const int16_t token = GetSelectedToken();
    if (token < 0) return;
    mTokens.erase(std::find(mTokens.begin(), mTokens.end(), token));
    if (mTokens.empty()) {
        ClearSelection();
    } else if (index == mTokens.size()) {
        SetItemSelected(index - 1, true, false, true);
    }
    UpdateLayout();
}

int32_t cTSWinProcInventoryGrid::GetSelectedObjectId()
{
    const uint32_t index = GetFirstSelectedIndex();
    if (index == kNoSelection) return 0;
    cITSObject *const object = mManager->LoadObject(mTokens[index]);
    return object ? static_cast<int16_t>(object->GetObjectId()) : 0;
}

int16_t cTSWinProcInventoryGrid::GetSelectedToken()
{
    const uint32_t index = GetFirstSelectedIndex();
    return index == kNoSelection ? -1 : mTokens[index];
}

void __fastcall cTSWinProcInventoryGridAdapters::RemoveSelected(Self *self, void *, bool update)
{
    self->RemoveSelected(update);
}
