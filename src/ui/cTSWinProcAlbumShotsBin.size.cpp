// cTSWinProcAlbumShotsBin (src/ui/cTSWinProcAlbumShotsBin.h). Built /O1 as the game's.
#include "ui/cTSWinProcAlbumShotsBin.h"

#include "gz/cGZMessageServer2.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/TopCallersA.h"
#include "ui/AlbumPictures.h"
#include "ui/GridThumbnails.h"
#include "ui/cAlbumManager.h"
#include "ui/cTSWinProcAlbumShotsThumbnail.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumShotsBin_vftable=??_7cTSWinProcAlbumShotsBin@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumShotsBin_grid_vftable=??_7cTSWinProcAlbumShotsBin@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumShotsBin_msgtarget_vftable=??_7cTSWinProcAlbumShotsBin@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumShotsBin_face_vftable=??_7cTSWinProcAlbumShotsBin@@6BcITSWinProcAlbumShotsBin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumShotsBin_msgtarget2_vftable=??_7cTSWinProcAlbumShotsBin@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcAlbumShotsBin_Constructor=??0cTSWinProcAlbumShotsBin@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcAlbumShotsBin_LayoutConstructor=??0cTSWinProcAlbumShotsBin@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcAlbumShotsBin_Destructor=??1cTSWinProcAlbumShotsBin@@UAE@XZ")

using Window = ifaces::cIGZWin;
using Thumbnail = cITSWinProcAlbumShotsThumbnail;
using namespace nTSUI;

namespace {

constexpr uint32_t kThumbnailScript = 0x0c7d4612;

constexpr uint32_t kCommandButtonClick = 0x287259f6;
constexpr uint32_t kMoveLaterButton = 0x4c8006d8;
constexpr uint32_t kMoveEarlierButton = 0x4c8006db;

constexpr uint32_t kHeardMessages[] = {cTSWinProcAlbumShotsThumbnail::kCommandThumbSelected, album::kMsgAlbumEntryRemoved,
                                       album::kMsgBlogEntryPicked};

} // namespace

cTSWinProcAlbumShotsBin::cTSWinProcAlbumShotsBin()
{
    SetFlags(kFlagAllowHorizontalResizing, false);
    SetFlags(kFlagVerticalScrollbar, true);
}

cTSWinProcAlbumShotsBin::cTSWinProcAlbumShotsBin(uint32_t layout) : mLayout(layout)
{
    SetFlags(kFlagAllowHorizontalResizing, layout == kViewLayout);
    SetFlags(kFlagVerticalScrollbar, layout == kEditLayout);
}

cTSWinProcAlbumShotsBin::~cTSWinProcAlbumShotsBin() noexcept {}

bool cTSWinProcAlbumShotsBin::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinProcAlbumShotsBin::kIid) {
        *ppv = static_cast<cITSWinProcAlbumShotsBin *>(this);
    } else if (riid == kMessageTarget2Iid) {
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return cTSWinProcGrid::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

bool cTSWinProcAlbumShotsBin::OnGenMessage5(Window *window, WindowMessage *message)
{
    for (const int mode : {0, 1}) {
        mThumbMarginX[mode] = 0;
        mThumbMarginY[mode] = 4;
        mMaxCells[mode] = 4;
        mRows[mode] = mLayout == kViewLayout ? 3 : 5;
    }
    if (!cTSWinProcGrid::OnGenMessage5(window, message)) return false;
    for (const uint32_t heard : kHeardMessages) album::MessageServer()->AddNotification(this, heard);
    return true;
}

bool cTSWinProcAlbumShotsBin::OnGenMessage6(Window *window, WindowMessage *message)
{
    for (const uint32_t heard : kHeardMessages) album::MessageServer()->RemoveNotification(this, heard);
    mEntries.clear();
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcAlbumShotsBin::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnGridCommand(window, message);
    if (message->param1 != cTSWinProcAlbumShotsThumbnail::kCommandThumbSelected)
        return cTSWinProcGrid::OnCommand(window, message);
    if (uint32_t(message->param3) < mEntries.size()) {
        mSelected = message->param3;
        Highlight(mSelected);
    }
    UpdateMoveButtons();
    album::Post(album::kMsgShotPicked);
    return true;
}

void cTSWinProcAlbumShotsBin::SetPage(uint32_t page)
{
    mCurrentPage = page;
    cTSWinProcGrid::SetPage(page);
    static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD())->SetFocus(mWindow.Get());
    Highlight(mSelected);
}

bool cTSWinProcAlbumShotsBin::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mEntries.size()) return false;
    const auto thumbnail = ThumbnailIn<Thumbnail>(*cell, Thumbnail::kIID);
    if (!thumbnail) return false;
    thumbnail->SetAlbumEntry(mEntries[index].Get());
    thumbnail->SetAlbumIndex(index);
    return true;
}

bool cTSWinProcAlbumShotsBin::CreateCell(Window *window, GridCell *cell)
{
    return FillCell<Thumbnail>(cell, window, kThumbnailScript, new cTSWinProcAlbumShotsThumbnail);
}

void cTSWinProcAlbumShotsBin::SetCellIndex(GridCell *cell, uint32_t index)
{
    if (cell->mWindow) cell->mWindow->SetID(index);
    if (const auto thumbnail = ThumbnailIn<Thumbnail>(*cell, Thumbnail::kIID)) thumbnail->SetShotIndex(index);
}

bool cTSWinProcAlbumShotsBin::OnGridCommand(Window *window, const WindowMessage *message)
{
    switch (uint32_t(message->param2)) {
    case kMoveLaterButton: Move(1); return true;
    case kMoveEarlierButton: Move(-1); return true;
    default: return cTSWinProcGrid::OnGridCommand(window, message);
    }
}

void cTSWinProcAlbumShotsBin::SetAlbum(cIAlbum *album)
{
    mAlbum = album;
    SetAlbumId(album->GetId());
}

void cTSWinProcAlbumShotsBin::Refill()
{
    ReadEntries();
    if (mEntries.empty()) {
        mSelected = kNoSelection;
    } else if (mSelected == kNoSelection) {
        mSelected = 0;
        Highlight(mSelected);
    }
    UpdateMoveButtons();
}

void cTSWinProcAlbumShotsBin::Show()
{
    if (mWindow) mWindow->SetVisible(1);
}

void cTSWinProcAlbumShotsBin::Hide()
{
    if (mWindow) mWindow->Hide();
}

bool cTSWinProcAlbumShotsBin::IsVisible() { return mWindow && mWindow->IsVisible(); }

void cTSWinProcAlbumShotsBin::Select(int32_t index)
{
    if (mVisibleCellCount != 0) mCurrentPage = uint32_t(index) / mVisibleCellCount;
    mSelected = index;
    Highlight(index);
}

void cTSWinProcAlbumShotsBin::GetSelectedThumbnail(cIGZString *out)
{
    if (mSelected != kNoSelection) out->Copy(*mEntries[mSelected]->GetThumbnailFilename());
}

bool cTSWinProcAlbumShotsBin::DoMessage(void *message)
{
    auto *const heard = static_cast<cIGZMessage2 *>(message);
    switch (heard->GetType()) {
    case album::kMsgBlogEntryPicked: {
        cRZAutoRefCount<cIGZMessage2Standard> picked;
        heard->QueryInterface(cIGZMessage2Standard::kIid, picked.AsPPVoid());
        if (picked && picked->HasData1()) Select(picked->GetData1());
        return true;
    }
    case album::kMsgAlbumEntryRemoved: Highlight(mSelected); return true;
    default: return false;
    }
}

void cTSWinProcAlbumShotsBin::ReadEntries()
{
    mEntries.clear();
    if (cIAlbumManager *const manager = album::AlbumManager()) {
        cIAlbum *const album = mAlbum ? mAlbum.Get() : manager->GetCurrentAlbum();
        const uint32_t count = album ? album->GetEntryCount() : 0;
        for (uint32_t i = 0; i < count; ++i) mEntries.emplace_back(album->GetEntry(i));
    }
    UpdateLayout();
}

void cTSWinProcAlbumShotsBin::Highlight(int32_t index)
{
    if (!mWindow) return;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailIn<Thumbnail>(mCells[i], Thumbnail::kIID))
            thumbnail->SetSelected(thumbnail->GetAlbumIndex() == uint32_t(index));
    }
}

void cTSWinProcAlbumShotsBin::UpdateMoveButtons()
{
    if (mLayout != kEditLayout) return;
    SetWindowEnabled(mWindow.Get(), kMoveEarlierButton, mSelected > 0);
    // Unsigned, as the original's: without a selection there is nothing to move, and none counts as past the end.
    SetWindowEnabled(mWindow.Get(), kMoveLaterButton, uint32_t(mSelected) < uint32_t(mEntries.size()) - 1);
}

void cTSWinProcAlbumShotsBin::Move(int32_t by)
{
    if (mSelected == kNoSelection) return;
    cIAlbumManager *const manager = album::AlbumManager();
    cIAlbum *const album = manager ? manager->GetCurrentAlbum() : nullptr;
    if (!album) return;
    // The album lets go of the entry before it takes it again; mEntries holds it meanwhile.
    cIAlbumEntry *const entry = album->GetEntry(mSelected);
    album->RemoveEntry(mSelected);
    mSelected += by;
    album->AddEntry(entry, mSelected);
    // DEVIATION(ub-fix): 0x761f6e divides by mVisibleCellCount unchecked; ours stays on its page when 0.
    if (mVisibleCellCount != 0) mCurrentPage = uint32_t(mSelected) / mVisibleCellCount;
    ReadEntries();
    Highlight(mSelected);
    UpdateMoveButtons();
    UpdateLayout();
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcAlbumShotsBinAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall Adapters::SetPage(Self *self, void *, uint32_t page) { self->Self::SetPage(page); }
bool __fastcall Adapters::PopulateCell(Self *self, void *, GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
bool __fastcall Adapters::CreateCell(Self *self, void *, Window *window, GridCell *cell)
{
    return self->Self::CreateCell(window, cell);
}
void __fastcall Adapters::SetCellIndex(Self *self, void *, GridCell *cell, uint32_t index)
{
    self->Self::SetCellIndex(cell, index);
}
bool __fastcall Adapters::OnGridCommand(Self *self, void *, Window *window, const WindowMessage *message)
{
    return self->Self::OnGridCommand(window, message);
}
void __fastcall Adapters::SetAlbum(Face *face, void *, cIAlbum *album) { static_cast<Self *>(face)->Self::SetAlbum(album); }
void __fastcall Adapters::Refill(Face *face, void *) { static_cast<Self *>(face)->Self::Refill(); }
void __fastcall Adapters::Select(Face *face, void *, int32_t index) { static_cast<Self *>(face)->Self::Select(index); }
void __fastcall Adapters::GetSelectedThumbnail(Face *face, void *, cIGZString *out)
{
    static_cast<Self *>(face)->Self::GetSelectedThumbnail(out);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
void __fastcall Adapters::ReadEntries(Self *self, void *) { self->ReadEntries(); }
void __fastcall Adapters::Highlight(Self *self, void *, int32_t index) { self->Highlight(index); }
void __fastcall Adapters::UpdateMoveButtons(Self *self, void *) { self->UpdateMoveButtons(); }
void __fastcall Adapters::Move(Self *self, void *, int32_t by) { self->Move(by); }
