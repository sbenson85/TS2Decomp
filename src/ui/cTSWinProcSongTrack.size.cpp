// cTSWinProcSongTrack (src/ui/cTSWinProcSongTrack.h). Built /O1 as the game's.
#include "ui/cTSWinProcSongTrack.h"

#include "audio/cTSAudioMusicManager.h"
#include "audio/cTSAudioSoundManager.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinScrollbar2.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesC.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSongTrack_vftable=??_7cTSWinProcSongTrack@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSongTrack_face_vftable=??_7cTSWinProcSongTrack@@6BcITSWinProcSongTrack@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSongTrack_msgtarget_vftable=??_7cTSWinProcSongTrack@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcSongTrack_Constructor=??0cTSWinProcSongTrack@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSongTrack_Destructor=??1cTSWinProcSongTrack@@UAE@XZ")

namespace {

constexpr uint32_t kFlagVisible = 1;
constexpr uint32_t kFlagEnabled = 2;
// cGZWin::kFlagBlended; 0x779e92 sets it on the list's scroll bar, as cTSWinProcGrid does
constexpr uint32_t kFlagBlended = 4;

constexpr uint32_t kScrollbarImageGroup = 0x499db772;

// The UI script of a row; the options panel has rows of its own.
constexpr uint32_t kRowScript = 0x49060f04;
constexpr uint32_t kOptionsPanelRowScript = 0x49060f07;
constexpr uint32_t kOptionsPanelSoundWindow = 0x800600;

constexpr uint32_t kIidUnknown = 1;
constexpr int32_t kNoTrack = -1;

ifaces::cIGZWin *WindowOf(cIGZWinScrollbar2 *scrollbar)
{
    return As<ifaces::cIGZWin>(scrollbar->GetWindow());
}

} // namespace

cTSWinProcSongTrack::cTSWinProcSongTrack() {}

cTSWinProcSongTrack::~cTSWinProcSongTrack() noexcept {}

bool cTSWinProcSongTrack::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcSongTrack::kIID) {
        // ORIGINAL-BUG: (0x77a3c1) hands out the window procedure, not the +8 face the iid names; nobody asks for it.
        *ppv = this;
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcSongTrack::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == kMsgScrollbarValueChanged) {
        if (mScrollbar) SetPage(static_cast<uint32_t>(mScrollbar->Value()));
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcSongTrack::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;

    BindScrollbar(mWindow, kScrollbar, cIGZWinScrollbar2::kIID, mScrollbar.AsPPVoid());
    mRowContainer = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(kRowContainer));

    // The first row tells how many fit.
    Cell first;
    if (CreateCell(mWindow, &first)) mCells.push_back(first);
    if (first.mWindow && mRowContainer) {
        const auto spacing = static_cast<int32_t>(mTrackSpacingY);
        const int32_t height = mRowContainer->GetHeight() - spacing;
        mVisibleCells = static_cast<uint32_t>(height / (first.mWindow->GetHeight() + spacing));
        if (mVisibleCells < 1) mVisibleCells = 1;
    }
    for (uint32_t i = 1; i < mVisibleCells; ++i) {
        Cell cell;
        if (CreateCell(mWindow, &cell)) mCells.push_back(cell);
    }
    return true;
}

bool cTSWinProcSongTrack::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mTracks.clear();
    return true;
}

bool cTSWinProcSongTrack::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->param1) {
    case kCommandButtonClick:
        return OnButtonClick(window, message);
    case kCommandTrackToggled:
        mActiveTrack = message->param3;
        mTracks[mActiveTrack].mEnabled = message->param2 == 1;
        SetPage(mPage);
        return true;
    default:
        return false;
    }
}

void cTSWinProcSongTrack::AddTrack(cTSTrackInfo track)
{
    mTracks.push_back(track);
}

cTSTrackInfo cTSWinProcSongTrack::GetTrack(uint32_t index)
{
    return mTracks[index];
}

uint32_t cTSWinProcSongTrack::GetTrackCount()
{
    return static_cast<uint32_t>(mTracks.size());
}

bool cTSWinProcSongTrack::CreateCell(ifaces::cIGZWin *parent, Cell *cell)
{
    const cRZAutoRefCount<cITSWinProcTrackItem> item(new cTSWinProcTrackItem);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!item->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;

    const uint32_t owner = As<ifaces::cIGZWin>(mWindow->GetParent())->GetID();
    const uint32_t script = owner == kOptionsPanelSoundWindow ? kOptionsPanelRowScript : kRowScript;
    if (!LoadUIScript(script, As<cIGZUnknown>(parent), procedure.Get(), nullptr, true)) return false;

    cell->mWindow = As<ifaces::cIGZWin>(item->GetWindow());
    item->QueryInterface(kIidUnknown, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

void cTSWinProcSongTrack::ShowCell(Cell *cell)
{
    if (cell->mWindow) cell->mWindow->SetVisible(1);
}

void cTSWinProcSongTrack::HideCell(Cell *cell)
{
    if (cell->mWindow) cell->mWindow->Hide();
}

bool cTSWinProcSongTrack::PopulateCell(Cell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= mTracks.size()) return false;
    cRZAutoRefCount<cITSWinProcTrackItem> item;
    if (!cell->mWinProc->QueryInterface(cITSWinProcTrackItem::kIID, item.AsPPVoid())) return false;

    const cTSTrackInfo &track = mTracks[index];
    item->SetTrackInfo(&track, index, mHidePlay);
    item->SetSelected(static_cast<int32_t>(index) == mActiveTrack, true);
    item->SetIndex(static_cast<uint32_t>(track.mTrackGuid));
    return true;
}

void cTSWinProcSongTrack::Show()
{
    if (mWindow) mWindow->SetVisible(1);
}

void cTSWinProcSongTrack::Hide()
{
    if (mWindow) mWindow->Hide();
}

bool cTSWinProcSongTrack::IsVisible()
{
    return mWindow && mWindow->IsVisible();
}

void cTSWinProcSongTrack::SetPage(uint32_t page)
{
    if (!mWindow) return;

    const uint32_t count = GetTrackCount();
    uint32_t index = mVisibleCells * page;
    while (index != 0 && index >= count) { // back to the last page there is
        --page;
        index -= mVisibleCells;
    }
    for (uint32_t i = 0; i < mVisibleCells; ++i, ++index) {
        Cell cell = mCells[i];
        if (index < count && PopulateCell(&cell, index)) {
            ShowCell(&cell);
        } else {
            HideCell(&cell);
        }
    }

    if (mScrollbar) {
        uint32_t pages = 1;
        if (mVisibleCells != 0) pages = count / mVisibleCells + (count % mVisibleCells != 0 ? 1 : 0);
        if (pages > 1) {
            WindowOf(mScrollbar.Get())->SetVisible(1);
            mScrollbar->SetMinValue(0, true);
            mScrollbar->SetMaxValue(static_cast<int32_t>(pages), true);
            mScrollbar->SetVisibleRange(1, true);
            mScrollbar->SetValue(static_cast<int32_t>(page), false);
            WindowOf(mScrollbar.Get())->SetFlag(kFlagEnabled, 1);
            WindowOf(mScrollbar.Get())->SetFlag(kFlagVisible, 1);
        } else {
            mScrollbar->SetMinValue(0, true);
            mScrollbar->SetMaxValue(0, true);
            mScrollbar->SetVisibleRange(0, true);
            mScrollbar->SetValue(0, false);
            WindowOf(mScrollbar.Get())->SetFlag(kFlagEnabled, 0);
            WindowOf(mScrollbar.Get())->SetFlag(kFlagVisible, 0);
        }
    }
    mPage = page;
}

void cTSWinProcSongTrack::SetStation(uint64_t station)
{
    if (station == mStation) return;
    mStation = station;

    ScopedRef music;
    AcquireAudioMusicManager(&music);
    ServiceQueryHolder sound;
    sound.QueryWithIdsB();
    auto *const musicManager = static_cast<cITSAudioMusicManager *>(music.mObject);
    auto *const soundManager = static_cast<cITSAudioSoundManager *>(sound.mObject);
    if (musicManager && soundManager) {
        mTracks.clear();
        int32_t playing = kNoTrack;
        int32_t index = 0;
        for (const cRZAutoRefCount<cIGZString> name : *musicManager->GetStationTracks(station)) {
            cTSTrackInfo track; // DEVIATION(init): 0x77a22a leaves its +0x39 as it was
            track.mName.Copy(*name.Get());
            track.mTrackGuid = musicManager->FindTrackId(station, name.Get());
            track.mCategoryId = static_cast<uint32_t>(track.mTrackGuid);
            track.mUnidentified2c = 4;
            track.mStationGuid = station;
            track.mEnabled = musicManager->IsTrackEnabled(station, track.mTrackGuid);
            if (soundManager->Query41(track.mCategoryId)) playing = index;
            mTracks.push_back(track);
            ++index;
        }
        SetActiveTrack(playing);
        Refresh();
    }
    sound.ReleaseObject();
    music.ReleaseObject();
}

void cTSWinProcSongTrack::SetLeft(int32_t left)
{
    mWindow->MoveTo(left, mWindow->GetTop());
}

void cTSWinProcSongTrack::Refresh()
{
    constexpr uint32_t kDefaultRowStep = 25;
    int32_t left = 0;
    int32_t top = 0;
    uint32_t step = kDefaultRowStep;
    if (mRowContainer) {
        left = mRowContainer->GetLeft();
        top = mRowContainer->GetTop();
        mRowContainer->Hide();
        step = (static_cast<uint32_t>(mRowContainer->GetHeight()) - mTrackSpacingY) / mVisibleCells;
    }
    top += static_cast<int32_t>(mTrackSpacingY);
    for (uint32_t i = 0; i < mVisibleCells; ++i) {
        if (ifaces::cIGZWin *const row = mCells[i].mWindow.Get()) {
            row->MoveTo(left, top);
            top += static_cast<int32_t>(step);
        }
    }
    SetPage(mPage);
}

cTSTrackInfo cTSWinProcSongTrack::GetActiveTrack()
{
    // DEVIATION(init): 0x77a12e leaves all of an empty song but its name as it was.
    if (mActiveTrack == kNoTrack) return cTSTrackInfo();
    return GetTrack(static_cast<uint32_t>(mActiveTrack));
}

bool cTSWinProcSongTrack::BindScrollbar(ifaces::cIGZWin *root, uint32_t id, uint32_t iid, void **out)
{
    cRZAutoRefCount<cIGZWinScrollbar2> scrollbar;
    if (!root->GetChildInterfaceRecursive(id, cIGZWinScrollbar2::kIID, scrollbar.AsPPVoid())) return false;
    WindowOf(scrollbar.Get())->SetFlag(kFlagBlended, 1);
    if (!scrollbar->GetContainerImage()) {
        cRZAutoRefCount<cIGZLegacyImage> image;
        if (ui_image::LoadUIImageResource(GetScrollbarTrackImageId(), cIGZBuffer::kIid, image.AsPPVoid(),
                                          kScrollbarImageGroup)) {
            scrollbar->SetContainerImage(image.Get());
        }
    }
    if (!scrollbar->GetThumbImage()) {
        cRZAutoRefCount<cIGZLegacyImage> image;
        if (ui_image::LoadUIImageResource(GetScrollbarThumbImageId(), cIGZBuffer::kIid, image.AsPPVoid(),
                                          kScrollbarImageGroup)) {
            scrollbar->SetThumbImage(image.Get());
        }
    }
    return scrollbar->QueryInterface(iid, out);
}

// ---- the game's old addresses ----------------------------------------------------------------------------------------

using Adapters = cTSWinProcSongTrackAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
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
void __fastcall Adapters::AddTrack(Self *self, void *, cTSTrackInfo track) { self->Self::AddTrack(track); }
cTSTrackInfo *__fastcall Adapters::GetTrack(Self *self, void *, cTSTrackInfo *out, uint32_t index)
{
    return ::new (out) cTSTrackInfo(self->Self::GetTrack(index));
}
bool __fastcall Adapters::CreateCell(Self *self, void *, Window *parent, Self::Cell *cell)
{
    return self->Self::CreateCell(parent, cell);
}
uint32_t __fastcall Adapters::GetTrackCount(Self *self) { return self->Self::GetTrackCount(); }
bool __fastcall Adapters::PopulateCell(Self *self, void *, Self::Cell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
uint32_t __fastcall Adapters::GetScrollbarTrackImageId(Self *self) { return self->Self::GetScrollbarTrackImageId(); }
uint32_t __fastcall Adapters::GetScrollbarThumbImageId(Self *self) { return self->Self::GetScrollbarThumbImageId(); }
void __fastcall Adapters::SetPage(Self *self, void *, uint32_t page) { self->Self::SetPage(page); }
void __fastcall Adapters::ClearTracks(Face *face) { static_cast<Self *>(face)->Self::ClearTracks(); }
void __fastcall Adapters::SetStation(Face *face, void *, uint64_t station)
{
    static_cast<Self *>(face)->Self::SetStation(station);
}
void __fastcall Adapters::SetLeft(Face *face, void *, int32_t left) { static_cast<Self *>(face)->Self::SetLeft(left); }
void __fastcall Adapters::Refresh(Face *face) { static_cast<Self *>(face)->Self::Refresh(); }
cTSTrackInfo *__fastcall Adapters::GetActiveTrack(Face *face, void *, cTSTrackInfo *out)
{
    return ::new (out) cTSTrackInfo(static_cast<Self *>(face)->Self::GetActiveTrack());
}
void __fastcall Adapters::SetHidePlay(Face *face, void *, bool hide)
{
    static_cast<Self *>(face)->Self::SetHidePlay(hide);
}
bool __fastcall Adapters::BindScrollbar(Self *self, void *, Window *root, uint32_t id, uint32_t iid, void **out)
{
    return self->Self::BindScrollbar(root, id, iid, out);
}
