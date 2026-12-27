// cTSWinProcNeighborsPhoneBookGrid and its cells (src/ui/cTSWinProcNeighborsPhoneBookGrid.h).
#include "ui/cTSWinProcNeighborsPhoneBookGrid.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinProc.h"
#include "ifaces/cIGZWin.h"
#include "ui/SimPortrait.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUIPaintingService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborsPhoneBookGrid_Constructor=??0cTSWinProcNeighborsPhoneBookGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborsPhoneBookGrid_Destructor=??1cTSWinProcNeighborsPhoneBookGrid@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborsPhoneBookGrid_vftable=??_7cTSWinProcNeighborsPhoneBookGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborsPhoneBookGrid_grid_vftable=??_7cTSWinProcNeighborsPhoneBookGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborsPhoneBookGrid_msgtarget_vftable=??_7cTSWinProcNeighborsPhoneBookGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborsPhoneBookGrid_face_vftable=??_7cTSWinProcNeighborsPhoneBookGrid@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborsPhoneBookGridThumbnail_Constructor=??0cTSWinProcNeighborsPhoneBookGridThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborsPhoneBookGridThumbnail_Destructor=??1cTSWinProcNeighborsPhoneBookGridThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborsPhoneBookGridThumbnail_vftable=??_7cTSWinProcNeighborsPhoneBookGridThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborsPhoneBookGridThumbnail_face_vftable=??_7cTSWinProcNeighborsPhoneBookGridThumbnail@@6BcITSWinProcNeighborsPhoneBookGridThumbnail@@@")

namespace {

using Thumbnail = cTSWinProcNeighborsPhoneBookGridThumbnail;
using ThumbnailFace = cITSWinProcNeighborsPhoneBookGridThumbnail;

// Sends a command to the window that `window` keeps as its user data, if it has one.
void SendCommandToOwner(ifaces::cIGZWin *window, uint32_t command, uint32_t value)
{
    if (!window) return;
    if (auto *const owner = reinterpret_cast<ifaces::cIGZWin *>(window->GetUserData())) {
        SendWindowMessageValues(owner, WindowMessage::kCommand, static_cast<int32_t>(command),
                                static_cast<int32_t>(value), 0);
    }
}

} // namespace

// ---- the cell --------------------------------------------------------------------------------------------------------

cTSWinProcNeighborsPhoneBookGridThumbnail::cTSWinProcNeighborsPhoneBookGridThumbnail() {}

cTSWinProcNeighborsPhoneBookGridThumbnail::~cTSWinProcNeighborsPhoneBookGridThumbnail() noexcept {}

bool cTSWinProcNeighborsPhoneBookGridThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != ThumbnailFace::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<ThumbnailFace *>(this);
    AddRef();
    return true;
}

bool cTSWinProcNeighborsPhoneBookGridThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    mPicture->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    return true;
}

bool cTSWinProcNeighborsPhoneBookGridThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mButton = nullptr;
    mMask = nullptr;
    mEntry = nullptr;
    return true;
}

bool cTSWinProcNeighborsPhoneBookGridThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(kCommandButtonClick) || message->param2 != kButton) return false;
    SendCommandToOwner(mWindow.Get(), cTSWinProcNeighborsPhoneBookGrid::kCommandCellClicked, mIndex);
    return true;
}

void cTSWinProcNeighborsPhoneBookGridThumbnail::SetEntry(cITSUIPhoneBookEntryNeighbor *entry, uint32_t index)
{
    mEntry = entry;
    mIndex = index;
    if (!mWindow || !mEntry) return;
    if (mButton) mButton->SetTooltip(mEntry->GetHouseholdName());

    const bool isFriend = mEntry->GetUnidentified8C();
    const bool isEnemy = mEntry->GetUnidentified8D();
    const bool isLove = mEntry->GetUnidentified8E();
    const bool isCrush = mEntry->GetUnidentified8F();
    SetChildFlagNotify(mWindow.Get(), kFriendIcon, isFriend, 0);
    SetChildFlagNotify(mWindow.Get(), kEnemyIcon, isEnemy && !isFriend, 0);
    SetChildFlagNotify(mWindow.Get(), kLoveIcon, isLove, 0);
    SetChildFlagNotify(mWindow.Get(), kCrushIcon, isCrush && !isLove, 0);

    if (!mPicture) return;
    auto *const pictureWindow = static_cast<ifaces::cIGZWin *>(mPicture->GetWindow());
    pictureWindow->Hide();
    const cRZAutoRefCount<cIGZBuffer> portrait =
        LoadSimPortrait(mEntry->GetNeighborId(), static_cast<uint32_t>(pictureWindow->GetWidth()),
                        static_cast<uint32_t>(pictureWindow->GetHeight()));
    if (!portrait) return;
    if (mMask) ui_image::ApplyAlphaMask(mMask.Get(), portrait.Get());
    mPicture->SetImage(As<cIGZLegacyImage>(portrait.Get()));
    pictureWindow->Invalidate();
    pictureWindow->SetVisible(1);
}

void cTSWinProcNeighborsPhoneBookGridThumbnail::SetSelected(bool selected)
{
    if (mWindow && mButton) mButton->SetOnState(selected);
}

// ---- the grid --------------------------------------------------------------------------------------------------------

cTSWinProcNeighborsPhoneBookGrid::cTSWinProcNeighborsPhoneBookGrid() {}

cTSWinProcNeighborsPhoneBookGrid::~cTSWinProcNeighborsPhoneBookGrid() noexcept {}

bool cTSWinProcNeighborsPhoneBookGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcNeighborsPhoneBookGrid::kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcNeighborsPhoneBookGrid *>(this);
    AddRef();
    return true;
}

// The grid keeps the size it was given: the same expanded as collapsed, without margins between the cells.
bool cTSWinProcNeighborsPhoneBookGrid::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    for (int layout = 0; layout < 2; ++layout) {
        mRows[layout] = mRowCount;
        mMaxCells[layout] = mRowCount * mColumnCount;
        mThumbMarginX[layout] = 0;
        mThumbMarginY[layout] = 0;
    }
    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing, false);
    return cTSWinProcGrid::OnGenMessage5(window, message);
}

bool cTSWinProcNeighborsPhoneBookGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mEntries.clear();
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcNeighborsPhoneBookGrid::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(kCommandCellClicked)) return cTSWinProcGrid::OnCommand(window, message);
    mSelectedIndex = message->param2;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        cIGZWinProc *const cell = mCells[i].mWinProc.Get();
        cRZAutoRefCount<ThumbnailFace> thumbnail;
        if (cell && cell->QueryInterface(ThumbnailFace::kIID, thumbnail.AsPPVoid()))
            thumbnail->SetSelected(thumbnail->GetIndex() == mSelectedIndex);
    }
    NotifySelectionChanged();
    return true;
}

uint32_t cTSWinProcNeighborsPhoneBookGrid::GetItemCount() { return static_cast<uint32_t>(mEntries.size()); }

bool cTSWinProcNeighborsPhoneBookGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= mEntries.size()) return false;
    cRZAutoRefCount<ThumbnailFace> thumbnail;
    if (!cell->mWinProc->QueryInterface(ThumbnailFace::kIID, thumbnail.AsPPVoid())) return false;
    thumbnail->SetEntry(mEntries[index].Get(), index);
    thumbnail->SetSelected(index == mSelectedIndex);
    return true;
}

bool cTSWinProcNeighborsPhoneBookGrid::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    const cRZAutoRefCount<ThumbnailFace> thumbnail(new Thumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    if (!LoadUIScript(kThumbnailScript, As<cIGZUnknown>(parent), procedure.Get(), nullptr, true)) return false;
    cell->mWindow = thumbnail->GetWindow(); // the script's window, which the thumbnail was attached to
    cell->mWinProc = procedure;
    return cell->mWindow && cell->mWinProc;
}

void cTSWinProcNeighborsPhoneBookGrid::HideCell(GridCell *cell)
{
    if (cell->mWindow) cell->mWindow->Hide();
    cRZAutoRefCount<ThumbnailFace> thumbnail;
    if (cell->mWinProc && cell->mWinProc->QueryInterface(ThumbnailFace::kIID, thumbnail.AsPPVoid()))
        thumbnail->SetEntry(nullptr, 0);
}

void cTSWinProcNeighborsPhoneBookGrid::SetEntries(const EntryList &entries, uint32_t selectedPersonDataId)
{
    mSelectedIndex = kNoSelection;
    mEntries.clear();
    for (const auto &entry : entries) {
        if (!entry) continue;
        if (entry->GetNeighborId() == selectedPersonDataId) mSelectedIndex = static_cast<uint32_t>(mEntries.size());
        mEntries.push_back(entry);
    }
    if (mSelectedIndex == kNoSelection) mSelectedIndex = 0;

    UpdateLayout();
    if (mVisibleCellCount != 0) SetPage(mSelectedIndex / mVisibleCellCount);
    NotifySelectionChanged();
}

void cTSWinProcNeighborsPhoneBookGrid::SetSize(uint32_t rows, uint32_t columns)
{
    mRowCount = rows;
    mColumnCount = columns;
}

cITSUIPhoneBookEntryNeighbor *cTSWinProcNeighborsPhoneBookGrid::GetSelectedEntry()
{
    return mSelectedIndex < mEntries.size() ? mEntries[mSelectedIndex].Get() : nullptr;
}

void cTSWinProcNeighborsPhoneBookGrid::NotifySelectionChanged()
{
    SendCommandToOwner(mWindow.Get(), kCommandSelectionChanged, 0);
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using GridAdapters = cTSWinProcNeighborsPhoneBookGridAdapters;
using ThumbnailAdapters = cTSWinProcNeighborsPhoneBookGridThumbnailAdapters;

bool __fastcall GridAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcNeighborsPhoneBookGrid *__fastcall GridAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcNeighborsPhoneBookGrid::~cTSWinProcNeighborsPhoneBookGrid(); // not through the table: its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall GridAdapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall GridAdapters::PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
bool __fastcall GridAdapters::CreateCell(Self *self, void *, ifaces::cIGZWin *parent, Self::GridCell *cell)
{
    return self->Self::CreateCell(parent, cell);
}
void __fastcall GridAdapters::HideCell(Self *self, void *, Self::GridCell *cell) { self->Self::HideCell(cell); }
void __fastcall GridAdapters::SetEntries(Face *face, void *, const Self::EntryList &entries, uint32_t selectedPersonDataId)
{
    static_cast<Self *>(face)->Self::SetEntries(entries, selectedPersonDataId);
}
cITSUIPhoneBookEntryNeighbor *__fastcall GridAdapters::GetSelectedEntry(Face *face)
{
    return static_cast<Self *>(face)->Self::GetSelectedEntry();
}

bool __fastcall ThumbnailAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcNeighborsPhoneBookGridThumbnail *__fastcall ThumbnailAdapters::DeletingDestructor(Self *self, void *,
                                                                                            uint32_t flags)
{
    self->cTSWinProcNeighborsPhoneBookGridThumbnail::~cTSWinProcNeighborsPhoneBookGridThumbnail(); // its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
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
void __fastcall ThumbnailAdapters::SetEntry(Face *face, void *, cITSUIPhoneBookEntryNeighbor *entry, uint32_t index)
{
    static_cast<Self *>(face)->Self::SetEntry(entry, index);
}
void __fastcall ThumbnailAdapters::SetSelected(Face *face, void *, bool selected)
{
    static_cast<Self *>(face)->Self::SetSelected(selected);
}
