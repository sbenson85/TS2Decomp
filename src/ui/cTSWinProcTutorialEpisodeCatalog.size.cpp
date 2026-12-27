// cTSWinProcTutorialEpisodeCatalog and its cells (src/ui/cTSWinProcTutorialEpisodeCatalog.h). Built /O1 as the game's.
#include "ui/cTSWinProcTutorialEpisodeCatalog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinProc.h"
#include "misc/UtilitiesD.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cITSTutorialManager.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"

#pragma comment(linker, "/alternatename:_cTSWinProcTutorialEpisodeCatalog_Constructor=??0cTSWinProcTutorialEpisodeCatalog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcTutorialEpisodeCatalog_Destructor=??1cTSWinProcTutorialEpisodeCatalog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTutorialEpisodeCatalog_vftable=??_7cTSWinProcTutorialEpisodeCatalog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTutorialEpisodeCatalog_grid_vftable=??_7cTSWinProcTutorialEpisodeCatalog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTutorialEpisodeCatalog_msgtarget_vftable=??_7cTSWinProcTutorialEpisodeCatalog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTutorialEpisodeCatalog_face_vftable=??_7cTSWinProcTutorialEpisodeCatalog@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcTutorialEpisodeThumbnail_Constructor=??0cTSWinProcTutorialEpisodeThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcTutorialEpisodeThumbnail_Destructor=??1cTSWinProcTutorialEpisodeThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTutorialEpisodeThumbnail_vftable=??_7cTSWinProcTutorialEpisodeThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTutorialEpisodeThumbnail_face_vftable=??_7cTSWinProcTutorialEpisodeThumbnail@@6BcITSWinProcTutorialEpisodeThumbnail@@@")

namespace {

using Thumbnail = cTSWinProcTutorialEpisodeThumbnail;
using ThumbnailFace = cITSWinProcTutorialEpisodeThumbnail;

constexpr uint32_t kUnknownIid = 1;

// Sends a command to the window that `window` keeps as its user data, if it has one.
void SendCommandToOwner(ifaces::cIGZWin *window, uint32_t command, uint32_t value)
{
    if (!window || !window->GetUserData()) return;
    SendWindowMessageValues(reinterpret_cast<ifaces::cIGZWin *>(window->GetUserData()), WindowMessage::kCommand,
                            static_cast<int32_t>(command), static_cast<int32_t>(value), 0);
}

// The thumbnail in a cell; null for a cell without one.
cRZAutoRefCount<ThumbnailFace> ThumbnailOf(const cTSWinProcGrid::GridCell &cell)
{
    cRZAutoRefCount<ThumbnailFace> thumbnail;
    if (cell.mWinProc) cell.mWinProc->QueryInterface(ThumbnailFace::kIID, thumbnail.AsPPVoid());
    return thumbnail;
}

} // namespace

// ---- the cell --------------------------------------------------------------------------------------------------------

cTSWinProcTutorialEpisodeThumbnail::cTSWinProcTutorialEpisodeThumbnail() {}

cTSWinProcTutorialEpisodeThumbnail::~cTSWinProcTutorialEpisodeThumbnail() noexcept {}

bool cTSWinProcTutorialEpisodeThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != ThumbnailFace::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<ThumbnailFace *>(this);
    AddRef();
    return true;
}

bool cTSWinProcTutorialEpisodeThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    cRZAutoRefCount<cIGZWinBitmap> frame;
    if (mWindow->GetChildInterface(kUnplayableFrame, cIGZWinBitmap::kIID, frame.AsPPVoid()))
        frame->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    return true;
}

bool cTSWinProcTutorialEpisodeThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mButton = nullptr;
    mMask = nullptr;
    mEpisode = nullptr;
    return true;
}

bool cTSWinProcTutorialEpisodeThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(kCommandButtonClick) || message->param2 != kButton) return false;
    SendCommandToOwner(mWindow.Get(), cTSWinProcTutorialEpisodeCatalog::kCommandCellClicked, mIndex);
    return true;
}

void cTSWinProcTutorialEpisodeThumbnail::SetEpisode(cITSTutorialEpisodeInfo *episode) { mEpisode = episode; }

void cTSWinProcTutorialEpisodeThumbnail::SetSelected(bool selected)
{
    mSelected = selected;
    if (mWindow) FindChildAndSetEnabled(mWindow.Get(), kButton, selected);
}

void cTSWinProcTutorialEpisodeThumbnail::Refresh()
{
    if (!mWindow || !mEpisode) return;
    if (mButton) mButton->SetTooltip(mEpisode->GetTitle());
    const uint32_t state = mEpisode->GetUnidentified90();
    const bool isPlayable = tutorial_ui::IsPlayable(mEpisode.Get());
    SetChildFlagNotify(mWindow.Get(), kCompleteMark, state == tutorial_ui::kEpisodeComplete, 0);
    SetChildFlagNotify(mWindow.Get(), kLockedMark, state == tutorial_ui::kEpisodeLocked, 0);
    SetChildFlagNotify(mWindow.Get(), kPlayableFrame, isPlayable, 0);
    SetChildFlagNotify(mWindow.Get(), kUnplayableFrame, !isPlayable, 0);
    if (mPicture) ShowPicture();
}

void cTSWinProcTutorialEpisodeThumbnail::ShowPicture()
{
    auto *const pictureWindow = static_cast<ifaces::cIGZWin *>(mPicture->GetWindow());
    cIGZBuffer *const picture = mEpisode->GetThumbnail();
    if (!picture) {
        pictureWindow->Hide();
        return;
    }
    cRZAutoRefCount<cIGZBuffer> scaled;
    nhood_ui::ScaleToWindow(picture, pictureWindow, scaled);
    if (!scaled) return;
    if (mMask) ui_image::ApplyAlphaMask(mMask.Get(), scaled.Get());
    mPicture->SetImage(As<cIGZLegacyImage>(scaled.Get()));
    pictureWindow->Invalidate();
    pictureWindow->SetVisible(1);
}

// ---- the catalog -----------------------------------------------------------------------------------------------------

cTSWinProcTutorialEpisodeCatalog::cTSWinProcTutorialEpisodeCatalog() {}

cTSWinProcTutorialEpisodeCatalog::~cTSWinProcTutorialEpisodeCatalog() noexcept {}

bool cTSWinProcTutorialEpisodeCatalog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcTutorialEpisodeCatalog::kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcTutorialEpisodeCatalog *>(this);
    AddRef();
    return true;
}

// The grid keeps the size it was given: the same expanded as collapsed.
bool cTSWinProcTutorialEpisodeCatalog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    for (int layout = 0; layout < 2; ++layout) {
        mRows[layout] = mRowCount;
        mMaxCells[layout] = mRowCount * mColumnCount;
        mThumbMarginX[layout] = 1;
        mThumbMarginY[layout] = 1;
    }
    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing, false);
    return cTSWinProcGrid::OnGenMessage5(window, message);
}

bool cTSWinProcTutorialEpisodeCatalog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mEpisodes.clear();
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcTutorialEpisodeCatalog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(kCommandCellClicked)) return cTSWinProcGrid::OnCommand(window, message);
    mChosen = message->param2;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailOf(mCells[i])) thumbnail->SetSelected(thumbnail->GetIndex() == mChosen);
    }
    NotifyEpisodeChosen();
    return true;
}

uint32_t cTSWinProcTutorialEpisodeCatalog::GetItemCount() { return static_cast<uint32_t>(mEpisodes.size()); }

bool cTSWinProcTutorialEpisodeCatalog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mEpisodes.size()) return false;
    const auto thumbnail = ThumbnailOf(*cell);
    if (!thumbnail) return false;
    thumbnail->SetEpisode(mEpisodes[index].Get());
    thumbnail->SetIndex(index);
    thumbnail->SetSelected(index == mChosen);
    thumbnail->Refresh();
    return true;
}

bool cTSWinProcTutorialEpisodeCatalog::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    const cRZAutoRefCount<ThumbnailFace> thumbnail(new Thumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    if (!LoadUIScript(kThumbnailScript, As<cIGZUnknown>(parent), procedure.Get(), nullptr, true)) return false;
    cell->mWindow = thumbnail->GetWindow(); // the script's window, which the thumbnail was attached to
    thumbnail->QueryInterface(kUnknownIid, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

void cTSWinProcTutorialEpisodeCatalog::HideCell(GridCell *cell)
{
    if (cell->mWindow) cell->mWindow->Hide();
    if (const auto thumbnail = ThumbnailOf(*cell)) thumbnail->SetEpisode(nullptr);
}

void cTSWinProcTutorialEpisodeCatalog::ShowEpisodes(uint32_t group)
{
    mChosen = kNoEpisode;
    mEpisodes.clear();
    const nhood_ui::UIServicesRef services;
    if (auto *const tutorials = services.Get() ? As<cITSTutorialManager>(services.Get()->GetService10()) : nullptr) {
        for (uint32_t i = 0; i < tutorials->GetEpisodeCount(); ++i) {
            cITSTutorialEpisodeInfo *const episode = tutorials->GetEpisode(i);
            if (!episode || episode->GetEpisodeGroup() != group) continue;
            mEpisodes.push_back(cRZAutoRefCount<cITSTutorialEpisodeInfo>(episode));
            // ORIGINAL-BUG: the episode's place among those of all groups, where the one in mEpisodes is meant.
            if (mChosen == kNoEpisode && tutorial_ui::IsPlayable(episode)) mChosen = i;
        }
    }
    if (mChosen == kNoEpisode) mChosen = 0;
    NotifyEpisodeChosen();
    UpdateLayout();
}

void cTSWinProcTutorialEpisodeCatalog::Show()
{
    if (mWindow) mWindow->SetVisible(1);
}

void cTSWinProcTutorialEpisodeCatalog::Hide()
{
    if (mWindow) mWindow->Hide();
}

bool cTSWinProcTutorialEpisodeCatalog::IsShown() { return mWindow->IsVisible(); }

ifaces::cIGZWin *cTSWinProcTutorialEpisodeCatalog::GetWindow() { return mWindow.Get(); }

void cTSWinProcTutorialEpisodeCatalog::SetSize(uint32_t rows, uint32_t columns)
{
    mRowCount = rows;
    mColumnCount = columns;
}

cITSTutorialEpisodeInfo *cTSWinProcTutorialEpisodeCatalog::GetChosenEpisode()
{
    return mChosen < mEpisodes.size() ? mEpisodes[mChosen].Get() : nullptr;
}

void cTSWinProcTutorialEpisodeCatalog::NotifyEpisodeChosen()
{
    SendCommandToOwner(mWindow.Get(), kCommandEpisodeChosen, 0);
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using CatalogAdapters = cTSWinProcTutorialEpisodeCatalogAdapters;

bool __fastcall CatalogAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
CatalogAdapters::Self *__fastcall CatalogAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall CatalogAdapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall CatalogAdapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall CatalogAdapters::PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
bool __fastcall CatalogAdapters::CreateCell(Self *self, void *, ifaces::cIGZWin *parent, Self::GridCell *cell)
{
    return self->Self::CreateCell(parent, cell);
}
void __fastcall CatalogAdapters::HideCell(Self *self, void *, Self::GridCell *cell) { self->Self::HideCell(cell); }
void __fastcall CatalogAdapters::ShowEpisodes(Face *face, void *, uint32_t group)
{
    static_cast<Self *>(face)->Self::ShowEpisodes(group);
}
cITSTutorialEpisodeInfo *__fastcall CatalogAdapters::GetChosenEpisode(Face *face)
{
    return static_cast<Self *>(face)->Self::GetChosenEpisode();
}

using ThumbnailAdapters = cTSWinProcTutorialEpisodeThumbnailAdapters;

ThumbnailAdapters::Self *__fastcall ThumbnailAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall ThumbnailAdapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall ThumbnailAdapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall ThumbnailAdapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall ThumbnailAdapters::SetEpisode(Face *face, void *, cITSTutorialEpisodeInfo *episode)
{
    static_cast<Self *>(face)->Self::SetEpisode(episode);
}
void __fastcall ThumbnailAdapters::SetSelected(Face *face, void *, bool selected)
{
    static_cast<Self *>(face)->Self::SetSelected(selected);
}
void __fastcall ThumbnailAdapters::Refresh(Face *face) { static_cast<Self *>(face)->Self::Refresh(); }
