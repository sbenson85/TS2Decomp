// cTSWinProcAlbumBlogBin (src/ui/cTSWinProcAlbumBlogBin.h). Built /O1 as the game's.
#include "ui/cTSWinProcAlbumBlogBin.h"

#include "gz/cGZMessageServer2.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "ui/AlbumPictures.h"
#include "ui/GridThumbnails.h"
#include "ui/cAlbumManager.h"
#include "ui/cTSWinProcAlbumBlogBinThumbnail.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumBlogBin_vftable=??_7cTSWinProcAlbumBlogBin@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumBlogBin_grid_vftable=??_7cTSWinProcAlbumBlogBin@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumBlogBin_msgtarget_vftable=??_7cTSWinProcAlbumBlogBin@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumBlogBin_face_vftable=??_7cTSWinProcAlbumBlogBin@@6BcITSWinProcAlbumBlogBin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumBlogBin_msgtarget2_vftable=??_7cTSWinProcAlbumBlogBin@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcAlbumBlogBin_Constructor=??0cTSWinProcAlbumBlogBin@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcAlbumBlogBin_Destructor=??1cTSWinProcAlbumBlogBin@@UAE@XZ")

using Window = ifaces::cIGZWin;
using Thumbnail = cITSWinProcAlbumBlogBinThumbnail;
using namespace nTSUI;

namespace {

constexpr uint32_t kThumbnailScript = 0x0c7d4613;
constexpr uint32_t kCommandButtonClick = 0x287259f6;

constexpr uint32_t kHeardMessages[] = {cTSWinProcAlbumBlogBinThumbnail::kCommandThumbSelected,
                                       album::kMsgHighlightBlogEntry};

} // namespace

cTSWinProcAlbumBlogBin::cTSWinProcAlbumBlogBin()
{
    SetFlags(kFlagAllowHorizontalResizing, false);
    SetFlags(kFlagVerticalScrollbar, true);
}

cTSWinProcAlbumBlogBin::~cTSWinProcAlbumBlogBin() noexcept {}

bool cTSWinProcAlbumBlogBin::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinProcAlbumBlogBin::kIid) {
        *ppv = static_cast<cITSWinProcAlbumBlogBin *>(this);
    } else if (riid == kMessageTarget2Iid) {
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return cTSWinProcGrid::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

bool cTSWinProcAlbumBlogBin::OnGenMessage5(Window *window, WindowMessage *message)
{
    mBinWindow = window;
    for (const int mode : {0, 1}) {
        mThumbMarginX[mode] = 0;
        mThumbMarginY[mode] = 2;
        mMaxCells[mode] = 4;
        mRows[mode] = 4;
    }
    if (!cTSWinProcGrid::OnGenMessage5(window, message)) return false;
    for (const uint32_t heard : kHeardMessages) album::MessageServer()->AddNotification(this, heard);
    return true;
}

bool cTSWinProcAlbumBlogBin::OnGenMessage6(Window *window, WindowMessage *message)
{
    for (const uint32_t heard : kHeardMessages) album::MessageServer()->RemoveNotification(this, heard);
    mEntries.clear();
    mBinWindow = nullptr;
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcAlbumBlogBin::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnGridCommand(window, message);
    if (message->param1 != cTSWinProcAlbumBlogBinThumbnail::kCommandThumbSelected)
        return cTSWinProcGrid::OnCommand(window, message);
    if (uint32_t(message->param3) < mEntries.size()) {
        mSelected = message->param3;
        Highlight(mSelected);
    }
    album::Post(album::kMsgBlogEntryPicked, mSelected);
    return true;
}

void cTSWinProcAlbumBlogBin::SetPage(uint32_t page)
{
    mCurrentPage = page;
    static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD())->SetFocus(mBinWindow.Get());
    cTSWinProcGrid::SetPage(page);
    Highlight(mSelected);
}

bool cTSWinProcAlbumBlogBin::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mEntries.size()) return false;
    const auto thumbnail = ThumbnailIn<Thumbnail>(*cell, Thumbnail::kIID);
    if (!thumbnail) return false;
    thumbnail->SetSlotId(index);
    thumbnail->SetAlbumEntry(mEntries[index].Get());
    return true;
}

bool cTSWinProcAlbumBlogBin::CreateCell(Window *window, GridCell *cell)
{
    return FillCell<Thumbnail>(cell, window, kThumbnailScript, new cTSWinProcAlbumBlogBinThumbnail);
}

void cTSWinProcAlbumBlogBin::SetCellIndex(GridCell *cell, uint32_t index)
{
    if (cell->mWindow) cell->mWindow->SetID(index);
    if (const auto thumbnail = ThumbnailIn<Thumbnail>(*cell, Thumbnail::kIID)) thumbnail->SetAlbumIndex(index);
}

void cTSWinProcAlbumBlogBin::Refill()
{
    ReadEntries();
    if (mEntries.empty()) {
        mSelected = kNoSelection;
    } else if (mSelected == kNoSelection) {
        mSelected = 0;
        Highlight(mSelected);
    }
}

void cTSWinProcAlbumBlogBin::Show()
{
    if (mBinWindow) mBinWindow->SetVisible(1);
}

void cTSWinProcAlbumBlogBin::Hide()
{
    if (mBinWindow) mBinWindow->Hide();
}

bool cTSWinProcAlbumBlogBin::IsVisible() { return mBinWindow && mBinWindow->IsVisible(); }

void cTSWinProcAlbumBlogBin::Select(int32_t index)
{
    mSelected = index;
    if (mVisibleCellCount != 0) mCurrentPage = uint32_t(index) / mVisibleCellCount;
    UpdateLayout();
    Highlight(mSelected);
}

bool cTSWinProcAlbumBlogBin::DoMessage(void *message)
{
    if (static_cast<cIGZMessage2 *>(message)->GetType() != album::kMsgHighlightBlogEntry) return false;
    Highlight(mSelected);
    return true;
}

void cTSWinProcAlbumBlogBin::ReadEntries()
{
    mEntries.clear();
    if (cIAlbumManager *const manager = album::AlbumManager()) {
        cIAlbum *const album = manager->GetCurrentAlbum();
        const uint32_t count = album ? album->GetEntryCount() : 0;
        for (uint32_t i = 0; i < count; ++i) mEntries.emplace_back(album->GetEntry(i));
    }
    UpdateLayout();
}

void cTSWinProcAlbumBlogBin::Highlight(int32_t index)
{
    if (!mBinWindow) return;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailIn<Thumbnail>(mCells[i], Thumbnail::kIID))
            thumbnail->SetSelected(thumbnail->GetSlotId() == uint32_t(index));
    }
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcAlbumBlogBinAdapters;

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
void __fastcall Adapters::Refill(Face *face, void *) { static_cast<Self *>(face)->Self::Refill(); }
void __fastcall Adapters::Show(Face *face, void *) { static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::Hide(Face *face, void *) { static_cast<Self *>(face)->Self::Hide(); }
bool __fastcall Adapters::IsVisible(Face *face, void *) { return static_cast<Self *>(face)->Self::IsVisible(); }
uint32_t __fastcall Adapters::GetCount(Face *face, void *) { return static_cast<Self *>(face)->Self::GetCount(); }
void __fastcall Adapters::Select(Face *face, void *, int32_t index) { static_cast<Self *>(face)->Self::Select(index); }
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
void __fastcall Adapters::ReadEntries(Self *self, void *) { self->ReadEntries(); }
void __fastcall Adapters::Highlight(Self *self, void *, int32_t index) { self->Highlight(index); }
