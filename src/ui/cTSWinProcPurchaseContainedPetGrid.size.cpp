// cTSWinProcPurchaseContainedPetGrid and its thumbnails (src/ui/cTSWinProcPurchaseContainedPetGrid.h). Built /O1 as the
// game's.
#include "ui/cTSWinProcPurchaseContainedPetGrid.h"

#include "cas/cTSMaterialCatalog.h"
#include "cas/cTSModelMaterialEntry.h"
#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinGen.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "sg/DesignMode.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/ItemImages.h"
#include "ui/ObjectPicture.h" // GetThumbnailService
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPetThumbnail_vftable=??_7cTSWinProcPetThumbnail@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPurchaseContainedPetGrid_vftable=??_7cTSWinProcPurchaseContainedPetGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPurchaseContainedPetGrid_grid_vftable=??_7cTSWinProcPurchaseContainedPetGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPurchaseContainedPetGrid_msgtarget_vftable=??_7cTSWinProcPurchaseContainedPetGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcPurchaseContainedPetGrid_Constructor=??0cTSWinProcPurchaseContainedPetGrid@@QAE@PAVcITSObject@@0PAVcIGZWinGen@ifaces@@@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcPurchaseContainedPetGrid_Destructor=??1cTSWinProcPurchaseContainedPetGrid@@UAE@XZ")

using Window = ifaces::cIGZWin;

// ---- cTSWinProcPetThumbnail -----------------------------------------------------------------------------------------

cTSWinProcPetThumbnail::cTSWinProcPetThumbnail() {}

cTSWinProcPetThumbnail::~cTSWinProcPetThumbnail() noexcept {}

bool cTSWinProcPetThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr || riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcPetThumbnail::OnGenMessage5(Window *window, WindowMessage *message)
{
    return cTSWinProcGridThumbnail::OnGenMessage5(window, message);
}

bool cTSWinProcPetThumbnail::OnCommand(Window *window, WindowMessage *message)
{
    return cTSWinProcGridThumbnail::OnCommand(window, message);
}

void cTSWinProcPetThumbnail::SetMaterial(uint32_t index, cITSObjectSelector *selector, cITSModelMaterialEntry *material)
{
    mIndex = index;
    if (selector == nullptr || material == nullptr) return;
    if (TSGlobals()->TestingCheatsEnabled()) {
        cRZString text;
        text.Sprintf("%s\nModel: %s\nSubset: %s\nObject GUID: 0x%x", material->GetMaterialBase()->GetName(),
                     material->GetModelName().c_str(), material->GetSubsetName().c_str(), material->GetObjectGuid());
        SetTooltip(&text);
    }
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (thumbnails == nullptr || !mPicture) return;
    const ThumbnailSize size = SizeOfPicture(mPicture.Get());
    cRZAutoRefCount<cIGZBuffer> image;
    if (thumbnails->GetScaledMaterialThumbnail(selector, material, nullptr, static_cast<uint32_t>(size.width),
                                               static_cast<uint32_t>(size.height), cIGZBuffer::kIid, image.AsPPVoid(),
                                               true, 0)) {
        mPicture->SetImage(reinterpret_cast<cIGZLegacyImage *>(image.Get()));
    }
}

// ---- cTSWinProcPurchaseContainedPetGrid -----------------------------------------------------------------------------

cTSWinProcPurchaseContainedPetGrid::cTSWinProcPurchaseContainedPetGrid(cITSObject *buyer, cITSObject *pet,
                                                                       ifaces::cIGZWinGen *window)
    : mBuyer(buyer), mPet(pet)
{
    if (window != nullptr) AttachToWindow(window, 0);
}

cTSWinProcPurchaseContainedPetGrid::~cTSWinProcPurchaseContainedPetGrid() noexcept {}

bool cTSWinProcPurchaseContainedPetGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcPurchaseContainedPetGrid::OnGenMessage5(Window *window, WindowMessage *message)
{
    if (!cTSWinProcGrid::OnGenMessage5(window, message)) return false;
    LoadMaterials();
    UpdateLayout();
    return true;
}

bool cTSWinProcPurchaseContainedPetGrid::LoadMaterials()
{
    if (!mBuyer || !mPet || mCatalog) return false;
    mCatalog = new cTSWinProcMaterialCatalog;
    FillCatalog();
    mPetsOwn.clear();
    for (uint32_t i = 0; i < mPet->GetMaterialOverrideCount(); ++i) {
        if (cITSModelMaterialEntry *const material = mPet->GetMaterialOverrideAt(i)) mPetsOwn.emplace_back(material);
    }
    return true;
}

// The materials of the first of the pet's two design parts that has some.
void cTSWinProcPurchaseContainedPetGrid::FillCatalog()
{
    cITSObjectSelector *const selector = mPet->GetObjectInfo();
    if (selector == nullptr || selector->GetMaster() == nullptr) return;
    if (CachedServiceGetter<ts2_rva_10faf7c, 0xac6965bc, 0x6c69658c>() == nullptr) return;
    cRZString firstPart;
    cRZString firstModel;
    cRZString secondPart;
    cRZString secondModel;
    DesignMode::GetPortalDesignModeNames(mPet.Get(), &firstPart, &firstModel, &secondPart, &secondModel);
    if (!mCatalog->SetObject(mPet.Get(), &firstModel, &firstPart)) {
        mCatalog->SetObject(mPet.Get(), &secondModel, &secondPart);
    }
}

uint32_t cTSWinProcPurchaseContainedPetGrid::GetItemCount() { return mCatalog->GetMaterialCount(); }

bool cTSWinProcPurchaseContainedPetGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cTSWinProcPetThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cTSWinProcPetThumbnail::kIID, thumbnail.AsPPVoid())) return false;
    cITSModelMaterialEntry *const material = mCatalog->GetMaterialAt(index);
    if (mPet && material != nullptr) thumbnail->SetMaterial(index, mPet->GetObjectInfo(), material);
    return true;
}

cTSWinProcGridThumbnail *cTSWinProcPurchaseContainedPetGrid::CreateThumbnail() { return new cTSWinProcPetThumbnail; }

void cTSWinProcPurchaseContainedPetGrid::UpdateLayout()
{
    cTSWinProcGrid::UpdateLayout();
    if (GetItemCount() != 0) SetItemSelected(0, true, false, true);
}

cITSModelMaterialEntry *cTSWinProcPurchaseContainedPetGrid::GetSelectedMaterial()
{
    return mCatalog && !mSelectedIds.empty() ? mCatalog->GetMaterialAt(GetFirstSelectedId()) : nullptr;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using ThumbnailAdapters = cTSWinProcPetThumbnailAdapters;
using GridAdapters = cTSWinProcPurchaseContainedPetGridAdapters;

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
bool __fastcall ThumbnailAdapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall ThumbnailAdapters::SetMaterial(Self *self, void *, uint32_t index, cITSObjectSelector *selector,
                                               cITSModelMaterialEntry *material)
{
    self->SetMaterial(index, selector, material);
}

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
bool __fastcall GridAdapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
uint32_t __fastcall GridAdapters::GetItemCount(Self *self) { return self->Self::GetItemCount(); }
bool __fastcall GridAdapters::PopulateCell(Self *self, void *, GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
cTSWinProcGridThumbnail *__fastcall GridAdapters::CreateThumbnail(Self *self) { return self->Self::CreateThumbnail(); }
void __fastcall GridAdapters::UpdateLayout(cITSWinProcGrid *face) { static_cast<Self *>(face)->Self::UpdateLayout(); }
bool __fastcall GridAdapters::LoadMaterials(Self *self) { return self->LoadMaterials(); }
cITSModelMaterialEntry *__fastcall GridAdapters::GetSelectedMaterial(Self *self) { return self->GetSelectedMaterial(); }
