// cTSWinProcCollarGrid and its thumbnails (src/ui/cTSWinProcCollarGrid.h). Built /O1 as the game's.
#include "ui/cTSWinProcCollarGrid.h"

#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinGen.h"
#include "ui/ItemImages.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcJewelryPurchaseDialog.h" // cITSShoppingCart
#include "ui/cTSUIPaintingService.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollarThumbnail_vftable=??_7cTSWinProcCollarThumbnail@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcCollarThumbnail_Destructor=??1cTSWinProcCollarThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollarGrid_vftable=??_7cTSWinProcCollarGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollarGrid_grid_vftable=??_7cTSWinProcCollarGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollarGrid_msgtarget_vftable=??_7cTSWinProcCollarGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcCollarGrid_Constructor=??0cTSWinProcCollarGrid@@QAE@PAVcIGZWinGen@ifaces@@@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcCollarGrid_Destructor=??1cTSWinProcCollarGrid@@UAE@XZ")

using nTSCASCore::cITSMeshOverlayEntry;
using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kMaskPicture = 1;
constexpr uint32_t kNoItem = ~0u;

} // namespace

// ---- cTSWinProcCollarThumbnail --------------------------------------------------------------------------------------

cTSWinProcCollarThumbnail::cTSWinProcCollarThumbnail() {}

cTSWinProcCollarThumbnail::~cTSWinProcCollarThumbnail() noexcept {}

bool cTSWinProcCollarThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr || riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcCollarThumbnail::OnGenMessage5(Window *window, WindowMessage *message)
{
    if (!cTSWinProcGridThumbnail::OnGenMessage5(window, message)) return false;
    cRZAutoRefCount<cIGZWinBitmap> shape;
    mWindow->GetChildInterface(kMaskPicture, cIGZWinBitmap::kIID, shape.AsPPVoid());
    if (shape) shape->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    return true;
}

bool cTSWinProcCollarThumbnail::OnGenMessage6(Window *window, WindowMessage *message)
{
    mMask = nullptr;
    mCollar = nullptr;
    return cTSWinProcGridThumbnail::OnGenMessage6(window, message);
}

void cTSWinProcCollarThumbnail::SetCollar(uint32_t index, cITSMeshOverlayEntry *collar)
{
    mIndex = index;
    mCollar = collar;
    Refresh();
}

void cTSWinProcCollarThumbnail::Refresh()
{
    if (!mPicture) return;
    cRZAutoRefCount<cIGZBuffer> image;
    if (mCollar != nullptr) {
        const ThumbnailSize size = SizeOfPicture(mPicture.Get());
        if (GetOverlayImage(mCollar, image.AsPPVoid(), &size) && mMask) {
            ui_image::ApplyAlphaMask(mMask.Get(), image.Get());
        }
    }
    mPicture->SetImage(reinterpret_cast<cIGZLegacyImage *>(image.Get()));

    const bool isForSale = mCart != nullptr && mCollar != nullptr;
    const cGZPersistResourceKey key = isForSale ? mCollar->GetSkinEntryBase()->GetKey() : cGZPersistResourceKey{};
    SetChildFlagNotify(mWindow.Get(), kInCartMark, isForSale && mCart->Contains(&key), 0);
    SetChildFlagNotify(mWindow.Get(), kOwnedMark, isForSale && mCart->IsOwned(&key), 0);
}

// ---- cTSWinProcCollarGrid -------------------------------------------------------------------------------------------

cTSWinProcCollarGrid::cTSWinProcCollarGrid(ifaces::cIGZWinGen *window)
{
    if (window != nullptr) AttachToWindow(window, 0);
}

cTSWinProcCollarGrid::~cTSWinProcCollarGrid() noexcept {}

bool cTSWinProcCollarGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

uint32_t cTSWinProcCollarGrid::GetItemCount()
{
    return mCollars != nullptr ? static_cast<uint32_t>(mCollars->size()) : 0;
}

bool cTSWinProcCollarGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cTSWinProcCollarThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cTSWinProcCollarThumbnail::kIID, thumbnail.AsPPVoid())) return false;
    thumbnail->SetCart(mCart);
    thumbnail->SetCollar(index, (*mCollars)[index].Get());
    return true;
}

cTSWinProcGridThumbnail *cTSWinProcCollarGrid::CreateThumbnail() { return new cTSWinProcCollarThumbnail; }

void cTSWinProcCollarGrid::SetCollars(const CollarVector *collars)
{
    mCollars = collars;
    UpdateLayout();
}

cITSMeshOverlayEntry *cTSWinProcCollarGrid::GetSelectedCollar() const
{
    const uint32_t selected = GetFirstSelectedId();
    return selected != kNoItem ? mCollars->at(selected).Get() : nullptr;
}

bool cTSWinProcCollarGrid::GetSelectedKey(cGZPersistResourceKey *key) const
{
    const uint32_t selected = GetFirstSelectedId();
    if (selected == kNoItem) return false;
    *key = mCollars->at(selected)->GetSkinEntryBase()->GetKey();
    return true;
}

void cTSWinProcCollarGrid::GetSelectedCollars(CollarVector *out)
{
    for (const uint32_t index : mSelectedIds) {
        if (index < GetItemCount()) out->push_back((*mCollars)[index]);
    }
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using ThumbnailAdapters = cTSWinProcCollarThumbnailAdapters;
using GridAdapters = cTSWinProcCollarGridAdapters;

bool __fastcall ThumbnailAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
ThumbnailAdapters::Self *__fastcall ThumbnailAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall ThumbnailAdapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall ThumbnailAdapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
void __fastcall ThumbnailAdapters::SetCollar(Self *self, void *, uint32_t index, cITSMeshOverlayEntry *collar)
{
    self->SetCollar(index, collar);
}
void __fastcall ThumbnailAdapters::Refresh(Self *self) { self->Refresh(); }

bool __fastcall GridAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
GridAdapters::Self *__fastcall GridAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall GridAdapters::PopulateCell(Self *self, void *, GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
cTSWinProcGridThumbnail *__fastcall GridAdapters::CreateThumbnail(Self *self) { return self->Self::CreateThumbnail(); }
void __fastcall GridAdapters::SetCollars(Self *self, void *, const CollarVector *collars) { self->SetCollars(collars); }
cITSMeshOverlayEntry *__fastcall GridAdapters::GetSelectedCollar(Self *self) { return self->GetSelectedCollar(); }
bool __fastcall GridAdapters::GetSelectedKey(Self *self, void *, cGZPersistResourceKey *key)
{
    return self->GetSelectedKey(key);
}
void __fastcall GridAdapters::GetSelectedCollars(Self *self, void *, CollarVector *out) { self->GetSelectedCollars(out); }
