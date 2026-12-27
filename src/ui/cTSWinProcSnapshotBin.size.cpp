// cTSWinProcSnapshotBin (src/ui/cTSWinProcSnapshotBin.h). Built /O1 as the game's.
#include "ui/cTSWinProcSnapshotBin.h"

#include "gz/cGZClipboardManagerClipboard.h" // GetMessageServer
#include "gz/cGZMessageServer.h"
#include "ifaces/cIGZWin.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/StaticGetters.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSFamily.h"
#include "ui/AlbumPictures.h"
#include "ui/GridThumbnails.h"
#include "ui/cAlbumManager.h"
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cTSUICommandTargetWindow.h" // SendWindowMessageValues
#include "ui/cTSWinProcSnapshotThumbnail.h"

#include <algorithm>
#include <map>
#include <set>
#include <utility>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSnapshotBin_vftable=??_7cTSWinProcSnapshotBin@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSnapshotBin_grid_vftable=??_7cTSWinProcSnapshotBin@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSnapshotBin_msgtarget_vftable=??_7cTSWinProcSnapshotBin@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSnapshotBin_face_vftable=??_7cTSWinProcSnapshotBin@@6BcITSWinProcSnapshotBin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSnapshotBin_msgtarget2_vftable=??_7cTSWinProcSnapshotBin@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcSnapshotBin_Constructor=??0cTSWinProcSnapshotBin@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSnapshotBin_RowsConstructor=??0cTSWinProcSnapshotBin@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcSnapshotBin_Destructor=??1cTSWinProcSnapshotBin@@UAE@XZ")

using Window = ifaces::cIGZWin;
using Thumbnail = cITSWinProcSnapshotThumbnail;
using namespace nTSUI;

namespace {

constexpr uint32_t kThumbnailScript = 0x0c7d4615;

constexpr uint32_t kCommandButtonClick = 0x287259f6;
constexpr uint32_t kCommandSizeChanged = 0x8c73179e;
// UNKNOWN: the button's purpose; no script of the game has a window with this id. OnGridCommand posts kMsgUnidentified
// (0x6c802ae8) with data 1 set to 1 for it, which nothing in the program hears.
constexpr uint32_t kUnidentifiedButton = 0x4c86a430;
constexpr uint32_t kMsgUnidentified = 0x6c802ae8;
constexpr uint32_t kAllButton = 0x4c86a436;
constexpr uint32_t kAtHomeButton = 0x4c86a43c;
constexpr uint32_t kDeleteButton = 0xec80057a;

// The old message server's. OnGenMessage6 (0x764bd2) takes back a registration the class never makes.
constexpr uint32_t kMsgFundsChanged = 0x5ab4fe71;

} // namespace

cTSWinProcSnapshotBin::cTSWinProcSnapshotBin() { SetFlags(kFlagAllowHorizontalResizing, false); }

cTSWinProcSnapshotBin::cTSWinProcSnapshotBin(uint32_t rows) : mGridRows(rows)
{
    SetFlags(kFlagAllowHorizontalResizing, false);
}

cTSWinProcSnapshotBin::~cTSWinProcSnapshotBin() noexcept {}

bool cTSWinProcSnapshotBin::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinProcSnapshotBin::kIid) {
        *ppv = static_cast<cITSWinProcSnapshotBin *>(this);
    } else if (riid == kMessageTarget2Iid) {
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return cTSWinProcGrid::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

bool cTSWinProcSnapshotBin::OnGenMessage5(Window *window, WindowMessage *message)
{
    for (const int mode : {0, 1}) {
        mThumbMarginX[mode] = 4;
        mThumbMarginY[mode] = 4;
        mMaxCells[mode] = 28;
        mRows[mode] = mGridRows;
    }
    return cTSWinProcGrid::OnGenMessage5(window, message);
}

bool cTSWinProcSnapshotBin::OnGenMessage6(Window *window, WindowMessage *message)
{
    GetMessageServer()->RemoveNotification(static_cast<cIGZMessageTarget *>(this), kMsgFundsChanged);
    mNames.clear();
    mAlbum = nullptr;
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcSnapshotBin::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnGridCommand(window, message);
    const uint32_t index = message->param2;
    const uint32_t cell = message->param3;
    if (message->param1 == cTSWinProcSnapshotThumbnail::kCommandPicked && cell < mVisibleCellCount && index < mNames.size())
        Pick(index, cell);
    return cTSWinProcGrid::OnCommand(window, message);
}

void cTSWinProcSnapshotBin::Pick(uint32_t index, uint32_t cell)
{
    if (!mWindow) return;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailIn<Thumbnail>(mCells[i], Thumbnail::kIid))
            thumbnail->SetSelected(thumbnail->GetIndex() == index);
    }
    // ORIGINAL-BUG: 0x764a61 keeps the cell of the page, not the picture's index, which is what PopulateCell and
    // GetSelectedName take it for: on any page but the first the delete button deletes another picture (the first page's).
    mSelected = cell;
    const auto message = album::NewMessage(album::kMsgSnapshotPicked);
    message->SetData1(index);
    message->SetString(mNames[index].Get());
    album::Post(message);
}

bool cTSWinProcSnapshotBin::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mNames.size()) return false;
    const auto thumbnail = ThumbnailIn<Thumbnail>(*cell, Thumbnail::kIid);
    if (!thumbnail) return false;
    thumbnail->SetPicture(mNames[index]->ToChar(), index);
    thumbnail->SetSelected(index == mSelected);
    return true;
}

bool cTSWinProcSnapshotBin::CreateCell(Window *window, GridCell *cell)
{
    return FillCell<Thumbnail>(cell, window, kThumbnailScript, new cTSWinProcSnapshotThumbnail);
}

void cTSWinProcSnapshotBin::SetCellIndex(GridCell *cell, uint32_t index)
{
    if (cell->mWindow) cell->mWindow->SetID(index);
    if (const auto thumbnail = ThumbnailIn<Thumbnail>(*cell, Thumbnail::kIid)) {
        thumbnail->SetIndex(index);
        thumbnail->SetCell(index);
    }
}

bool cTSWinProcSnapshotBin::OnGridCommand(Window *window, const WindowMessage *message)
{
    switch (uint32_t(message->param2)) {
    case kUnidentifiedButton: album::Post(kMsgUnidentified, 1); return true;
    case kAllButton: Fill(0); return true;
    case kAtHomeButton: Fill(kSnapshotsOfAlbum | kSnapshotsAtHome); return true;
    case kDeleteButton: album::Post(album::kMsgDeleteSnapshot, mSelected); return true;
    default: return cTSWinProcGrid::OnGridCommand(window, message);
    }
}

void cTSWinProcSnapshotBin::OnSizeChanged()
{
    if (mWindow && mWindow->GetUserData() != 0)
        SendWindowMessageValues(reinterpret_cast<Window *>(mWindow->GetUserData()), 3, kCommandSizeChanged, 0, 0);
}

void cTSWinProcSnapshotBin::SetAlbum(cIAlbum *album)
{
    mAlbum = album;
    SetAlbumId(album->GetId());
}

void cTSWinProcSnapshotBin::Fill(uint32_t kinds)
{
    mNames.clear();
    cIAlbum *const album = mAlbum ? mAlbum.Get() : album::AlbumManager()->GetCurrentAlbum();
    if (mAlbumId == 0 && !mAlbum) mAlbumId = album->GetId();

    const cRZString directory(*CurrentAlbumDirectory());
    dscan::PathList files;
    DirectoryScan(&directory, true, false, false).ListFiles(&files);

    auto *const family = As<cITSFamily>(album::GameState()->GetCurrentFamily());
    const uint32_t ownId = family ? family->GetUniqueId(1) : mAlbumId;
    cRZString ownPrefix;
    ownPrefix.Sprintf("thumbnail_%08lx_", ownId);

    // Pictures by the number in their names, which a picture keeps when an album takes it over from another. Of its own an
    // album offers the ones it does not show yet; of all the others' the ones it does not have a copy of.
    const bool onlyOwn = (kinds & (kSnapshotsOfAlbum | kSnapshotsOfOthers)) == kSnapshotsOfAlbum;
    std::set<uint32_t> leftOut;
    if (onlyOwn) {
        const uint32_t count = album ? album->GetEntryCount() : 0;
        for (uint32_t i = 0; i < count; ++i) {
            if (cIAlbumEntry *const entry = album->GetEntry(i))
                leftOut.insert(album::PictureNumber(cRZString(*entry->GetThumbnailFilename())));
        }
    } else {
        for (const dscan::Path &file : files) {
            if (file.s.mString.find(ownPrefix.mString) != std::string::npos) leftOut.insert(album::PictureNumber(file.s));
        }
    }

    const cRZString pattern(onlyOwn ? ownPrefix.ToChar() : album::kThumbnailPrefix);
    std::multimap<uint32_t, cRZAutoRefCount<cRZString>> byTime;
    for (const dscan::Path &file : files) {
        if (!IsWanted(file.s, pattern, kinds) || leftOut.count(album::PictureNumber(file.s)) != 0) continue;
        const cRZString path = album::Joined(directory, file.s);
        byTime.emplace(PathFileTime(&path, 2), new cRZString(file.s));
    }
    for (auto newest = byTime.rbegin(); newest != byTime.rend(); ++newest) mNames.push_back(newest->second);
    UpdateLayout();
}

bool cTSWinProcSnapshotBin::IsWanted(cRZString name, cRZString pattern, uint32_t kinds) const
{
    if (name.mString.find(pattern.mString) == std::string::npos) return false;
    if ((kinds & (kSnapshotsOfAlbum | kSnapshotsOfOthers)) == 0) return true;
    const cRZString letter = album::SplitOff(name, pattern.ToChar());
    if (letter.IsEmpty() || (kinds & kSnapshotsAtHome) != 0) return letter.IsEmpty() && (kinds & kSnapshotsAtHome) != 0;
    const std::pair<const char *, SnapshotKind> kindOf[] = {
        {"f", kSnapshotsFarEast}, {"m", kSnapshotsMountain}, {"t", kSnapshotsTropical}, {"n", kSnapshotsElsewhere}};
    return std::any_of(std::begin(kindOf), std::end(kindOf), [&](const auto &entry) {
        return letter.mString == entry.first && (kinds & entry.second) != 0;
    });
}

void cTSWinProcSnapshotBin::Show()
{
    if (mWindow) mWindow->SetVisible(1);
}

void cTSWinProcSnapshotBin::Hide()
{
    if (mWindow) mWindow->Hide();
}

bool cTSWinProcSnapshotBin::IsVisible() { return mWindow && mWindow->IsVisible(); }

const char *cTSWinProcSnapshotBin::GetPictureName(uint32_t index)
{
    return index < mNames.size() ? mNames[index]->ToChar() : nullptr;
}

void cTSWinProcSnapshotBin::Clear()
{
    mNames.clear();
    Reset();
}

void cTSWinProcSnapshotBin::Reset()
{
    mCurrentPage = 0;
    mSelected = kNoSelection;
    UpdateLayout();
}

void cTSWinProcSnapshotBin::SelectByName(const char *)
{
    // ORIGINAL-BUG: 0x763ccd compares the address of a new string, made of the name, with those of the bin's strings, so no
    // picture is ever found and the bin just turns to the last page. The original leaks a string per picture as well
    // (0x763ca7); ours makes none.
    mSelected = kNoSelection;
    if (mVisibleCellCount != 0) SetPage(mSelected / mVisibleCellCount);
}

void cTSWinProcSnapshotBin::ShowIndex(uint32_t index)
{
    // DEVIATION(ub-fix): 0x763d18 divides by the number of cells unchecked; without any, ours stays on its page.
    if (mVisibleCellCount != 0) mCurrentPage = index / mVisibleCellCount;
    UpdateLayout();
}

bool cTSWinProcSnapshotBin::GetSelectedName(cIGZString *out)
{
    // DEVIATION(ub-fix): the original checks for kNoSelection only (0x7633d7) and reads past the end for a selection the last Fill left behind.
    if (mSelected >= mNames.size() || !mNames[mSelected]) return false;
    out->Copy(*mNames[mSelected].Get());
    return true;
}

// Takes no message: the original asks each for its standard interface and does nothing with it.
bool cTSWinProcSnapshotBin::DoMessage(void *) { return false; }

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSnapshotBinAdapters;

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
void __fastcall Adapters::OnSizeChanged(Self *self, void *) { self->Self::OnSizeChanged(); }
void __fastcall Adapters::SetAlbum(Face *face, void *, cIAlbum *album) { static_cast<Self *>(face)->Self::SetAlbum(album); }
void __fastcall Adapters::Fill(Face *face, void *, uint32_t kinds) { static_cast<Self *>(face)->Self::Fill(kinds); }
const char *__fastcall Adapters::GetPictureName(Face *face, void *, uint32_t index)
{
    return static_cast<Self *>(face)->Self::GetPictureName(index);
}
uint32_t __fastcall Adapters::GetCount(Face *face, void *) { return static_cast<Self *>(face)->Self::GetCount(); }
void __fastcall Adapters::Clear(Face *face, void *) { static_cast<Self *>(face)->Self::Clear(); }
void __fastcall Adapters::SelectByName(Face *face, void *, const char *name)
{
    static_cast<Self *>(face)->Self::SelectByName(name);
}
void __fastcall Adapters::ShowIndex(Face *face, void *, uint32_t index) { static_cast<Self *>(face)->Self::ShowIndex(index); }
bool __fastcall Adapters::GetSelectedName(Face *face, void *, cIGZString *out)
{
    return static_cast<Self *>(face)->Self::GetSelectedName(out);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
void __fastcall Adapters::Reset(Self *self, void *) { self->Reset(); }
void __fastcall Adapters::Pick(Self *self, void *, uint32_t index, uint32_t cell) { self->Pick(index, cell); }
bool __fastcall Adapters::IsWanted(Self *self, void *, cRZString name, cRZString pattern, uint32_t kinds)
{
    return self->IsWanted(std::move(name), std::move(pattern), kinds);
}
