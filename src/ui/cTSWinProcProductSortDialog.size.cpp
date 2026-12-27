// cTSWinProcProductSortDialog (src/ui/cTSWinProcProductSortDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcProductSortDialog.h"

#include "cas/CollectionNames.h"
#include "game/vtable.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "ifaces/cIGZWinGen.h"
#include "ts/cITSProduct.h"
#include "ui/CollectionDialogParts.h"
#include "ui/cIGZWinGen.h"

#pragma comment(linker, "/alternatename:_cTSWinProcProductSortDialog_Constructor=??0cTSWinProcProductSortDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductSortDialog_vftable=??_7cTSWinProcProductSortDialog@@6BcTSWinProcSortDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductSortDialog_face_vftable=??_7cTSWinProcProductSortDialog@@6BcITSWinProcProductSortDialog@@@")

namespace {

constexpr uint32_t kCentered = 0x100; // cIGZWin::PlaceRelativeTo
constexpr uint32_t kNone = UINT32_MAX;

} // namespace

cTSWinProcProductSortDialog::cTSWinProcProductSortDialog() {}

cTSWinProcProductSortDialog::~cTSWinProcProductSortDialog() noexcept {}

bool cTSWinProcProductSortDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcProductSortDialog::kIid) return cTSWinProcSortDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcProductSortDialog *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcProductSortDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcSortDialog::OnGenMessage5(window, message)) return false;
    cRZAutoRefCount<cIGZWinGen> host;
    if (!Window()->GetChildInterfaceRecursive(kGrid, cIGZWinGen::kIID, host.AsPPVoid())) return false;
    auto *const grid = new cTSWinProcProductGrid;
    grid->AttachToWindow(As<ifaces::cIGZWinGen>(host.Get()), kThumbnailScript);
    mGrid = grid;
    return true;
}

bool cTSWinProcProductSortDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mProducts.clear();
    mItems = nullptr;
    mItemIndices.clear();
    mCollections = nullptr;
    return cTSWinProcSortDialog::OnGenMessage6(window, message);
}

bool cTSWinProcProductSortDialog::LoadWindows()
{
    if (!mCollections) mCollections = collection_dialogs::CollectionsSupport();
    if (mCollections) {
        mItems = mCollections->GetCollectionItemsPtr(mCollection.Get());
        ListProducts();
    }
    cRZAutoRefCount<cTSWinProcProductGrid> grid;
    if (mGrid && mGrid->QueryInterface(cTSWinProcProductGrid::kIID, grid.AsPPVoid())) {
        grid->SetProducts(&mProducts);
        grid->UpdateLayout();
    }
    SetChildFlagNotify(Window(), kProductsTitle, true, false);
    SetChildFlagNotify(Window(), kCollectionsTitle, false, false);
    return true;
}

void cTSWinProcProductSortDialog::SetCollection(cIGZUnknown *collection)
{
    mCollection = static_cast<nTSCASCore::cITSBinInfo *>(collection);
}

bool cTSWinProcProductSortDialog::Run() { return RunModal(kCentered) != 0; }

// ---- the products ----------------------------------------------------------------------------------------------------

cITSProduct *cTSWinProcProductSortDialog::ProductOf(cIGZUnknown *item) const
{
    if (!item) return nullptr;
    return As<cITSProduct>(mCollections->FindProductForItemId(static_cast<cITSCollectionFragment *>(item)->GetItemId()));
}

void cTSWinProcProductSortDialog::ListProducts()
{
    mProducts.clear();
    mItemIndices.clear();
    const uint32_t count = ItemCount();
    mProducts.reserve(count);
    mItemIndices.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        if (cITSProduct *const product = ProductOf((*mItems)[i].Get())) {
            mProducts.emplace_back(product);
            mItemIndices.push_back(i);
        }
    }
}

uint32_t cTSWinProcProductSortDialog::ItemIndexOf(uint32_t productIndex) const
{
    return productIndex < mItemIndices.size() ? mItemIndices[productIndex] : kNone;
}

uint32_t cTSWinProcProductSortDialog::ProductIndexOf(uint32_t itemIndex) const
{
    const uint32_t count = ItemCount();
    if (itemIndex >= count) return kNone;
    if (mItemIndices.size() == count) return itemIndex; // every item is shown
    uint32_t shown = 0;
    for (uint32_t i = 0; i <= itemIndex; ++i)
        if (ProductOf((*mItems)[i].Get())) ++shown;
    return shown - 1;
}

cITSProduct *cTSWinProcProductSortDialog::SelectedProduct() const
{
    const uint32_t index = GetSelectedIndex();
    return index < mProducts.size() ? mProducts[index].Get() : nullptr;
}

bool cTSWinProcProductSortDialog::GetSelectedName(cIGZString *name)
{
    cITSProduct *const product = SelectedProduct();
    if (!product) return false;
    name->FromChar(product->GetNameText());
    return true;
}

bool cTSWinProcProductSortDialog::GetTitle(cIGZString *title)
{
    return mCollection && nTSCASCore::GetCollectionName(mCollection.Get(), title);
}

uint32_t cTSWinProcProductSortDialog::MoveItem(uint32_t index, uint32_t direction)
{
    const uint32_t itemIndex = ItemIndexOf(index);
    const cGZPersistResourceKey key = mCollection->GetKey();
    const nTSCASCore::BinKey collectionKey = {key.type, key.group, key.instance, key.resource};
    const uint32_t newIndex = mCollections->MoveCollectionItem(itemIndex, direction, &collectionKey);
    if (newIndex != itemIndex) ListProducts();
    return ProductIndexOf(newIndex);
}
