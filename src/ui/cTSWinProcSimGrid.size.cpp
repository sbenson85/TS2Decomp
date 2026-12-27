// cTSWinProcSimGrid and its thumbnails (src/ui/cTSWinProcSimGrid.h). Built /O1 as the game's.
#include "ui/cTSWinProcSimGrid.h"

#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZString.h"
#include "ts/cTSNeighbor.h"
#include "ui/NeighborLookup.h"
#include "ui/ObjectPicture.h" // GetThumbnailService
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimGridThumbnail_vftable=??_7cTSWinProcSimGridThumbnail@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcSimGridThumbnail_Constructor=??0cTSWinProcSimGridThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSimGridThumbnail_Destructor=??1cTSWinProcSimGridThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimGrid_vftable=??_7cTSWinProcSimGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimGrid_grid_vftable=??_7cTSWinProcSimGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimGrid_msgtarget_vftable=??_7cTSWinProcSimGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcSimGrid_Constructor=??0cTSWinProcSimGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSimGrid_Destructor=??1cTSWinProcSimGrid@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kWindowIid = 0x22ba0121; // cIGZWin
constexpr uint32_t kMaskPicture = 1;

} // namespace

// ---- cTSWinProcSimGridThumbnail -------------------------------------------------------------------------------------

cTSWinProcSimGridThumbnail::cTSWinProcSimGridThumbnail() {}

cTSWinProcSimGridThumbnail::~cTSWinProcSimGridThumbnail() noexcept {}

bool cTSWinProcSimGridThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr || riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcSimGridThumbnail::OnGenMessage5(Window *window, WindowMessage *message)
{
    if (!cTSWinProcGridThumbnail::OnGenMessage5(window, message)) return false;
    cRZAutoRefCount<cIGZWinBitmap> shape;
    mWindow->GetChildInterface(kMaskPicture, cIGZWinBitmap::kIID, shape.AsPPVoid());
    if (shape) shape->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    FindMark(kGender0Mark);
    FindMark(kGender1Mark);
    return true;
}

bool cTSWinProcSimGridThumbnail::OnGenMessage6(Window *window, WindowMessage *message)
{
    mMask = nullptr;
    mNeighborId = 0;
    mMarks.clear();
    return cTSWinProcGridThumbnail::OnGenMessage6(window, message);
}

void cTSWinProcSimGridThumbnail::FindMark(uint32_t windowId)
{
    cRZAutoRefCount<Window> mark;
    if (mWindow->GetChildInterface(windowId, kWindowIid, mark.AsPPVoid())) mMarks[windowId] = mark;
}

void cTSWinProcSimGridThumbnail::SetNeighbor(int32_t neighborId, bool refresh)
{
    mNeighborId = neighborId;
    if (refresh) Refresh();
}

void cTSWinProcSimGridThumbnail::Refresh()
{
    if (!mPicture) return;
    cITSNeighbor *const neighbor = NeighborById(mNeighborId);
    cRZString name;
    cRZAutoRefCount<cIGZBuffer> image;
    if (neighbor != nullptr) {
        if (cITSUIThumbnailService *const thumbnails = GetThumbnailService()) {
            auto *const picture = static_cast<Window *>(mPicture->GetWindow());
            if (thumbnails->GetScaledSimThumbnail(neighbor->GetPersonDataId(), picture->GetWidth(), picture->GetHeight(),
                                                  cIGZBuffer::kIid, image.AsPPVoid(), true, true) &&
                mMask) {
                ui_image::ApplyAlphaMask(mMask.Get(), image.Get());
            }
        }
        neighbor->BuildDisplayName(&name);
    }
    mPicture->SetImage(reinterpret_cast<cIGZLegacyImage *>(image.Get()));
    SetTooltip(&name);
    // DEVIATION(ub-fix): with a mark and a neighbour nobody knows, the original asks the null neighbour (0x7da9cf).
    if (neighbor == nullptr) return;
    if (const auto mark = mMarks.find(kGender0Mark); mark != mMarks.end()) mark->second->SetVisible(neighbor->IsGender0());
    if (const auto mark = mMarks.find(kGender1Mark); mark != mMarks.end()) mark->second->SetVisible(neighbor->IsGender1());
}

// ---- cTSWinProcSimGrid ----------------------------------------------------------------------------------------------

cTSWinProcSimGrid::cTSWinProcSimGrid() {}

cTSWinProcSimGrid::~cTSWinProcSimGrid() noexcept {}

bool cTSWinProcSimGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcSimGrid::OnGenMessage6(Window *window, WindowMessage *message)
{
    mSharedIds = nullptr;
    mOwnIds.clear();
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

uint32_t cTSWinProcSimGrid::GetItemCount() { return static_cast<uint32_t>(Ids().size()); }

bool cTSWinProcSimGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cTSWinProcSimGridThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cTSWinProcSimGridThumbnail::kIID, thumbnail.AsPPVoid())) return false;
    thumbnail->SetNeighbor(GetNeighborId(index), true);
    return true;
}

uint32_t cTSWinProcSimGrid::GetItemIndex(uint32_t itemId)
{
    const IdVector &ids = Ids();
    const auto found = std::find(ids.begin(), ids.end(), static_cast<int32_t>(itemId));
    return found != ids.end() ? static_cast<uint32_t>(found - ids.begin()) : ~0u;
}

bool cTSWinProcSimGrid::IsValidItemId(uint32_t itemId)
{
    const IdVector &ids = Ids();
    return std::find(ids.begin(), ids.end(), static_cast<int32_t>(itemId)) != ids.end();
}

cTSWinProcGridThumbnail *cTSWinProcSimGrid::CreateThumbnail() { return new cTSWinProcSimGridThumbnail; }

void cTSWinProcSimGrid::SetIds(const IdVector *ids, bool copy, bool refresh)
{
    if (copy) {
        CopyIds(ids, refresh);
        return;
    }
    mOwnIds.clear();
    mSharedIds = ids;
    if (refresh) UpdateLayout();
}

void cTSWinProcSimGrid::CopyIds(const IdVector *ids, bool refresh)
{
    mSharedIds = nullptr;
    mOwnIds.clear();
    if (ids != nullptr) mOwnIds = *ids;
    if (refresh) UpdateLayout();
}

int32_t cTSWinProcSimGrid::GetNeighborId(uint32_t index) { return index < GetItemCount() ? Ids()[index] : 0; }

void cTSWinProcSimGrid::SelectNeighbor(int32_t neighborId)
{
    SetItemSelected(static_cast<uint32_t>(neighborId), true, false, true);
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using ThumbnailAdapters = cTSWinProcSimGridThumbnailAdapters;
using GridAdapters = cTSWinProcSimGridAdapters;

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
void __fastcall ThumbnailAdapters::SetNeighbor(Self *self, void *, int32_t neighborId, bool refresh)
{
    self->SetNeighbor(neighborId, refresh);
}
void __fastcall ThumbnailAdapters::Refresh(Self *self) { self->Refresh(); }
void __fastcall ThumbnailAdapters::FindMark(Self *self, void *, uint32_t windowId) { self->FindMark(windowId); }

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
bool __fastcall GridAdapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
uint32_t __fastcall GridAdapters::GetItemCount(Self *self) { return self->Self::GetItemCount(); }
bool __fastcall GridAdapters::PopulateCell(Self *self, void *, GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
uint32_t __fastcall GridAdapters::GetItemIndex(Self *self, void *, uint32_t itemId)
{
    return self->Self::GetItemIndex(itemId);
}
bool __fastcall GridAdapters::IsValidItemId(Self *self, void *, uint32_t itemId)
{
    return self->Self::IsValidItemId(itemId);
}
cTSWinProcGridThumbnail *__fastcall GridAdapters::CreateThumbnail(Self *self) { return self->Self::CreateThumbnail(); }
void __fastcall GridAdapters::SetIds(Self *self, void *, const Self::IdVector *ids, bool copy, bool refresh)
{
    self->SetIds(ids, copy, refresh);
}
void __fastcall GridAdapters::CopyIds(Self *self, void *, const Self::IdVector *ids, bool refresh)
{
    self->CopyIds(ids, refresh);
}
int32_t __fastcall GridAdapters::GetNeighborId(Self *self, void *, uint32_t index) { return self->GetNeighborId(index); }
void __fastcall GridAdapters::SelectNeighbor(Self *self, void *, int32_t neighborId) { self->SelectNeighbor(neighborId); }
