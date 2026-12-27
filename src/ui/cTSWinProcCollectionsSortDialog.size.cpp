// cTSWinProcCollectionsSortDialog (src/ui/cTSWinProcCollectionsSortDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcCollectionsSortDialog.h"

#include "cas/CollectionNames.h"
#include "game/vtable.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "ifaces/cIGZWinGen.h"
#include "ui/CollectionDialogParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSWinProcCollectionsGrid.h"

#pragma comment(linker, "/alternatename:_cTSWinProcCollectionsSortDialog_Constructor=??0cTSWinProcCollectionsSortDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionsSortDialog_vftable=??_7cTSWinProcCollectionsSortDialog@@6BcTSWinProcSortDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionsSortDialog_face_vftable=??_7cTSWinProcCollectionsSortDialog@@6BcITSWinProcCollectionsSortDialog@@@")

using nTSCASCore::cITSBinInfo;

namespace {

constexpr uint32_t kCentered = 0x100; // cIGZWin::PlaceRelativeTo

} // namespace

cTSWinProcCollectionsSortDialog::cTSWinProcCollectionsSortDialog() {}

cTSWinProcCollectionsSortDialog::~cTSWinProcCollectionsSortDialog() noexcept {}

bool cTSWinProcCollectionsSortDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcCollectionsSortDialog::kIid) return cTSWinProcSortDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcCollectionsSortDialog *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcCollectionsSortDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcSortDialog::OnGenMessage5(window, message)) return false;
    cRZAutoRefCount<cIGZWinGen> host;
    if (!Window()->GetChildInterfaceRecursive(kGrid, cIGZWinGen::kIID, host.AsPPVoid())) return false;
    auto *const grid = new cTSWinProcCollectionsGrid;
    grid->AttachToWindow(As<ifaces::cIGZWinGen>(host.Get()), kThumbnailScript);
    mGrid = grid;
    SetChildFlagNotify(Window(), kProductsTitle, false, false);
    SetChildFlagNotify(Window(), kCollectionsTitle, true, false);
    return true;
}

bool cTSWinProcCollectionsSortDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mListed.clear();
    mCollections = nullptr;
    mFilter = nullptr;
    return cTSWinProcSortDialog::OnGenMessage6(window, message);
}

bool cTSWinProcCollectionsSortDialog::LoadWindows()
{
    mListed.clear();
    if (!mCollections) mCollections = collection_dialogs::CollectionsSupport();
    if (mCollections) mCollections->GetCollectionsOfType(&mListed, mFilter.Get(), true);
    cRZAutoRefCount<cTSWinProcCollectionsGrid> grid;
    if (mGrid && mGrid->QueryInterface(cTSWinProcCollectionsGrid::kIID, grid.AsPPVoid())) {
        grid->SetCollections(&mListed);
        grid->UpdateLayout();
        grid->SelectCollection(mFirstSelection);
    }
    return true;
}

bool cTSWinProcCollectionsSortDialog::Run() { return RunModal(kCentered) != 0; }

// ---- the collections -------------------------------------------------------------------------------------------------

void cTSWinProcCollectionsSortDialog::SetFilter(nTSCASCore::cITSBinFilter *filter)
{
    mFilter = filter;
    mListed.clear();
}

void cTSWinProcCollectionsSortDialog::SelectCollection(const cGZPersistResourceKey *key) { mFirstSelection = *key; }

cITSBinInfo *cTSWinProcCollectionsSortDialog::SelectedCollection() const
{
    const uint32_t index = GetSelectedIndex();
    return index < mListed.size() ? static_cast<cITSBinInfo *>(mListed[index].Get()) : nullptr;
}

bool cTSWinProcCollectionsSortDialog::GetSelectedKey(cGZPersistResourceKey *key)
{
    cITSBinInfo *const collection = SelectedCollection();
    if (!collection) return false;
    *key = collection->GetKey();
    return true;
}

bool cTSWinProcCollectionsSortDialog::GetSelectedName(cIGZString *name)
{
    cITSBinInfo *const collection = SelectedCollection();
    return collection && nTSCASCore::GetCollectionName(collection, name);
}

uint32_t cTSWinProcCollectionsSortDialog::MoveItem(uint32_t index, uint32_t direction)
{
    return mCollections->MoveCollectionAt(index, direction, &mListed);
}
