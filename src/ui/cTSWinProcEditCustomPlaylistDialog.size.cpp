// cTSWinProcEditCustomPlaylistDialog (src/ui/cTSWinProcEditCustomPlaylistDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcEditCustomPlaylistDialog.h"

#include "audio/cTSAudioCustomPlaylistManager.h"
#include "audio/cTSAudioMusicManager.h"
#include "audio/cTSAudioSoundManager.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZIniFile.h" // TrimBoth
#include "rz/cRZString.h"
#include "ui/CloneControl.h"
#include "ui/PlaylistDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidNonEmptyName
#include "ui/cTSWinProcSongTrack.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEditCustomPlaylistDialog_vftable=??_7cTSWinProcEditCustomPlaylistDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEditCustomPlaylistDialog_face_vftable=??_7cTSWinProcEditCustomPlaylistDialog@@6BcITSWinProcEditCustomPlaylistDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEditCustomPlaylistDialog_msgtarget_vftable=??_7cTSWinProcEditCustomPlaylistDialog@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEditCustomPlaylistDialog_cTSTrackEntry_vftable=??_7cTSTrackEntry@cTSWinProcEditCustomPlaylistDialog@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcEditCustomPlaylistDialog_Constructor=??0cTSWinProcEditCustomPlaylistDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcEditCustomPlaylistDialog_EditConstructor=??0cTSWinProcEditCustomPlaylistDialog@@QAE@PAVcITSAudioSoundPlaylist@@PAVcIGZString@@@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcEditCustomPlaylistDialog_Destructor=??1cTSWinProcEditCustomPlaylistDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcEditCustomPlaylistDialog_cTSTrackEntry_Constructor=??0cTSTrackEntry@cTSWinProcEditCustomPlaylistDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcEditCustomPlaylistDialog_cTSTrackEntry_Destructor=??1cTSTrackEntry@cTSWinProcEditCustomPlaylistDialog@@QAE@XZ")

using playlist_ui::kNoRow;
using playlist_ui::SetEnabled;

namespace {

constexpr uint32_t kIidUnknown = 1;

// Lets the game's music group be heard, and the options show it so, if the player had turned it off.
void TurnMusicOn(cITSAudioSoundManager *sounds)
{
    constexpr uint32_t kMusicGroup = 4;
    const GZServiceString kMusicEnabled("SoundMasterGroupMusicEnabled");
    ScopedRef service;
    AcquireSettingsService(&service);
    auto *const settings = static_cast<cIGZPropertySetString *>(service.mObject);
    gz::AnyBoolean enabled(0);
    settings->GetPropertyValue(&kMusicEnabled, &enabled);
    if (!enabled.mValue) {
        sounds->Request51(kMusicGroup, 1);
        gz::AnyBoolean on(1);
        settings->SetProperty(&kMusicEnabled, &on);
    }
    service.ReleaseObject();
}

} // namespace

// ---- a track ---------------------------------------------------------------------------------------------------------

cTSWinProcEditCustomPlaylistDialog::cTSTrackEntry::cTSTrackEntry() : mName(new cRZString) {}

cTSWinProcEditCustomPlaylistDialog::cTSTrackEntry::~cTSTrackEntry() {}

bool cTSWinProcEditCustomPlaylistDialog::cTSTrackEntry::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv || riid != kIidUnknown) return false;
    *ppv = this;
    AddRef();
    return true;
}

uint32_t cTSWinProcEditCustomPlaylistDialog::cTSTrackEntry::Release()
{
    const uint32_t count = --mRefCount;
    if (count == 0) delete this;
    return count;
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

cTSWinProcEditCustomPlaylistDialog::cTSWinProcEditCustomPlaylistDialog() : mName(new cRZString) {}

cTSWinProcEditCustomPlaylistDialog::cTSWinProcEditCustomPlaylistDialog(cITSAudioSoundPlaylist *playlist,
                                                                       cIGZString *name)
    : mPlaylist(playlist), mName(name), mEditing(true)
{
}

cTSWinProcEditCustomPlaylistDialog::~cTSWinProcEditCustomPlaylistDialog() noexcept
{
    mWindow = nullptr;
}

cITSWinProcEditCustomPlaylistDialog *__cdecl cTSWinProcEditCustomPlaylistDialog::Create()
{
    return new cTSWinProcEditCustomPlaylistDialog;
}

bool cTSWinProcEditCustomPlaylistDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcEditCustomPlaylistDialog::kIID) {
        *ppv = static_cast<cITSWinProcEditCustomPlaylistDialog *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcEditCustomPlaylistDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    constexpr uint32_t kTextChanged = 0x9b1552d8;
    switch (message->id) {
    case WindowMessage::kFocusGained:
        if (mNameEdit) {
            ServiceQueryHolder windows;
            windows.QueryWithIdsA();
            As<ifaces::cIGZWinMgr>(windows.mObject)->SetFocus(mNameEdit->GetWindow());
            windows.ReleaseObject();
            mNameEdit->SetSelection(0, mNameEdit->GetTextLength());
        }
        return true;
    case kTextChanged: {
        const bool valid = IsNameValid(mNameEdit.Get());
        if (mAcceptButton) SetEnabled(mAcceptButton.Get(), valid);
        return true;
    }
    default:
        return cRZWinProc4::DoWinProcMessage(window, message);
    }
}

bool cTSWinProcEditCustomPlaylistDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    LoadListStyle();
    LoadListFont();
    FindControls();
    SetEnabled(mRemoveButton.Get(), false);
    if (SetUpListBox(kTrackList, cITSWinListBox::kIid, mList.AsPPVoid())) playlist_ui::AddNameColumns(mList.Get());
    MakeSongTrack();
    MakeStationButtons();
    FillFromPlaylist();
    UpdateAcceptButton();
    if (mName && mNameEdit && !mName->IsEmpty()) mNameEdit->SetText(mName.Get(), false);
    return true;
}

bool cTSWinProcEditCustomPlaylistDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mList = nullptr;
    mPlaylist = nullptr;
    mStationTemplate = nullptr;
    mStationHeader = nullptr;
    mName = nullptr;
    return true;
}

bool cTSWinProcEditCustomPlaylistDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param1)) {
    case kCommandStopTrack:
        StopTrack(static_cast<uint32_t>(message->param2));
        return true;
    case kCommandPlayTrack: {
        SetPreviewActive(true);
        ServiceQueryHolder sounds;
        sounds.QueryWithIdsB();
        if (sounds.mObject) {
            TurnMusicOn(static_cast<cITSAudioSoundManager *>(sounds.mObject));
            const auto sound = static_cast<uint32_t>(message->param2);
            StartTrack(sound, message->param3, sound);
        }
        sounds.ReleaseObject();
        return true;
    }
    case playlist_ui::kCommandRowSelected:
        return OnRowSelected(window, message);
    case playlist_ui::kCommandButtonClick:
        return OnButtonClick(window, message);
    default:
        return false;
    }
}

bool cTSWinProcEditCustomPlaylistDialog::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param2)) {
    case kMoveUpButton:
        MoveTrackUp();
        return true;
    case kMoveDownButton:
        MoveTrackDown();
        return true;
    case kStationsUpButton:
        ScrollStationsUp();
        return true;
    case kStationsDownButton:
        ScrollStationsDown();
        return true;
    case kAddButton:
        AddActiveTrack();
        UpdateAcceptButton();
        return true;
    case playlist_ui::kDeleteButton:
        RemoveTrack();
        UpdateAcceptButton();
        return true;
    case kAcceptButton:
        Save();
        Close();
        return true;
    case playlist_ui::kCancelButton:
        Close();
        return true;
    case kPlayButton:
        mPlayButton->SetOnState(0);
        PlaySelectedTrack();
        break;
    case kStopButton:
        mStopButton->SetOnState(0);
        StopTrack(mPlayingSound);
        break;
    default:
        break;
    }
    OnStationClick(message);
    return false;
}

bool cTSWinProcEditCustomPlaylistDialog::LoadWindow(cIGZScriptableControlSet **controls)
{
    return playlist_ui::LoadDialogWindow(kScriptInstance, this, controls);
}

bool cTSWinProcEditCustomPlaylistDialog::DoMessage(void *message)
{
    if (!playlist_ui::IsCloseMessage(message)) return false;
    Close();
    return true;
}

bool cTSWinProcEditCustomPlaylistDialog::Show()
{
    if (mWindow && !mShowing) {
        ServiceQueryHolder service;
        service.QueryWithIdsA();
        if (auto *const windows = As<ifaces::cIGZWinMgr>(service.mObject)) {
            mShowing = true;
            vacation_ui::CenterInMainWindow(windows, mWindow.Get());
            mWindow->SetVisible(1);
            mWindow->BringToFront();
            windows->DoModal(mWindow.Get());
        }
        service.ReleaseObject();
    }
    mShowing = false;
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

void cTSWinProcEditCustomPlaylistDialog::LoadListStyle()
{
    if (!mProperties.LoadFromChild(As<::cIGZWin>(mWindow.Get()), playlist_ui::kProperties)) return;
    vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarThumb", mScrollbarThumb);
    vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarArrows", mScrollbarArrows);
    vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarContainer", mScrollbarContainer);
    mColors.Load(mProperties);
    mRowHeight = mProperties.GetNumber("kListBoxRowHeight", false);
}

void cTSWinProcEditCustomPlaylistDialog::LoadListFont()
{
    vacation_ui::LoadListFont(mProperties, mFont);
}

void cTSWinProcEditCustomPlaylistDialog::FindControls()
{
    mWindow->GetChildInterface(kAddButton, cIGZWinBtn::kIID, mAddButton.AsPPVoid());
    mWindow->GetChildInterface(playlist_ui::kDeleteButton, cIGZWinBtn::kIID, mRemoveButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kStationsUpButton, cIGZWinBtn::kIID, mStationsUpButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kStationsDownButton, cIGZWinBtn::kIID, mStationsDownButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kFirstStationButton, cIGZWinBtn::kIID, mStationTemplate.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kStationHeader, cIGZWinBtn::kIID, mStationHeader.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kNameEdit, cIGZWinTextEdit::kIID, mNameEdit.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kMoveUpButton, cIGZWinBtn::kIID, mMoveUpButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kMoveDownButton, cIGZWinBtn::kIID, mMoveDownButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPlayButton, cIGZWinBtn::kIID, mPlayButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kStopButton, cIGZWinBtn::kIID, mStopButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptButton.AsPPVoid());
}

bool cTSWinProcEditCustomPlaylistDialog::SetUpListBox(uint32_t id, uint32_t iid, void **out)
{
    const vacation_ui::ListStyle style{mFont.Get(),
                                       mRowHeight,
                                       mScrollbarArrows.Get(),
                                       mScrollbarContainer.Get(),
                                       mScrollbarThumb.Get(),
                                       mColors.mSelectedRow};
    return vacation_ui::SetUpListBox(mWindow.Get(), id, style, iid, out);
}

bool cTSWinProcEditCustomPlaylistDialog::HideWindow()
{
    if (mWindow) {
        mWindow->Hide();
        mShowing = false;
    }
    return true;
}

void cTSWinProcEditCustomPlaylistDialog::Close()
{
    constexpr uint32_t kModalResult = 1;
    StopTrack(mPlayingSound);
    HideWindow();
    ServiceCallWithHeld(mWindow.Get(), kModalResult);
}

// ---- the stations ----------------------------------------------------------------------------------------------------

void cTSWinProcEditCustomPlaylistDialog::MakeSongTrack()
{
    mSongTrack = new cTSWinProcSongTrack;
    mSongTrack->SetHidePlay(true);
    mSongTrack->SetTrackSpacingY(mTrackSpacingY);
    cRZAutoRefCount<cIGZWinGen> host;
    mWindow->GetChildInterfaceRecursive(kSongTrackHost, cIGZWinGen::kIID, host.AsPPVoid());
    if (!host) return;
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (mSongTrack->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) host->SetWinProc(procedure.Get());
}

void cTSWinProcEditCustomPlaylistDialog::MakeStationButtons()
{
    ScopedRef service;
    AcquireAudioMusicManager(&service);
    if (auto *const music = static_cast<cITSAudioMusicManager *>(service.mObject)) {
        auto *const first = As<ifaces::cIGZWin>(mStationTemplate->GetWindow());
        auto *const parent = As<ifaces::cIGZWin>(first->GetParent());
        const music::NameList &titles = *music->GetStationTitles();
        mStationTitleCount = static_cast<uint32_t>(titles.size());
        mStations.clear();

        uint32_t count = 0;
        for (const cRZAutoRefCount<cIGZString> title : titles) {
            const uint64_t station = music->FindStationId(title.Get());
            if (music->GetStationTracks(station)->empty()) continue;
            if (mFirstStation == 0) mFirstStation = station;

            cRZAutoRefCount<cIGZWinBtn> button;
            CloneControl(mStationTemplate.Get(), cIGZWinBtn::kIID, button.AsPPVoid());
            button->SetCaption(title.Get());
            auto *const window = As<ifaces::cIGZWin>(button->GetWindow());
            window->MoveTo(first->GetLeft(), first->GetTop() + first->GetHeight() * static_cast<int32_t>(count));
            window->SetVisible(1);
            button->SetButtonID(kFirstStationButton + count);
            parent->InsertChild(window);

            mStations[count] = station;
            ++count;
        }
        mSongTrack->SetStation(mFirstStation);
        mStationCount = count;
        SelectStationButton(kFirstStationButton);
        mSelectedStation = 0;
        mScrollOffset = 0;
        mFirstVisibleButton = kFirstStationButton;
        mVisibleStations = static_cast<uint32_t>(parent->GetHeight()) / static_cast<uint32_t>(first->GetHeight());
        SetEnabled(mStationsDownButton.Get(), mScrollOffset + mVisibleStations < mStationCount);
        SetEnabled(mStationsUpButton.Get(), mScrollOffset != 0);
    }
    service.ReleaseObject();
}

void cTSWinProcEditCustomPlaylistDialog::OnStationClick(WindowMessage *message)
{
    const auto id = static_cast<uint32_t>(message->param2);
    if (id < kFirstStationButton || id > kFirstStationButton + mStationTitleCount) return;
    mSelectedStation = static_cast<int32_t>(id - kFirstStationButton);
    SelectStationButton(id);
    ShowStation();
}

void cTSWinProcEditCustomPlaylistDialog::SelectStationButton(uint32_t id)
{
    if (!mWindow) return;
    for (uint32_t i = 0; i < mStationTitleCount; ++i) {
        cRZAutoRefCount<cIGZWinBtn> button;
        const uint32_t buttonId = kFirstStationButton + i;
        if (mWindow->GetChildInterfaceRecursive(buttonId, cIGZWinBtn::kIID, button.AsPPVoid())) {
            button->SetOnState(buttonId == id ? 1 : 0);
        }
    }
}

void cTSWinProcEditCustomPlaylistDialog::LayOutStationButtons()
{
    if (!mWindow || mStationTitleCount == 0) return;

    int32_t left = 0;
    int32_t top = 0;
    int32_t height = 0;
    cRZAutoRefCount<cIGZWinBtn> firstVisible;
    if (mWindow->GetChildInterfaceRecursive(mFirstVisibleButton, cIGZWinBtn::kIID, firstVisible.AsPPVoid())) {
        auto *const window = As<ifaces::cIGZWin>(firstVisible->GetWindow());
        top = window->GetTop();
        left = window->GetLeft();
        height = window->GetHeight();
    }
    for (uint32_t i = 0; i < mStationCount; ++i) {
        int32_t row = static_cast<int32_t>(i) - mScrollOffset;
        if (row < 0) --row; // a row further up, clear of the first one shown
        cRZAutoRefCount<cIGZWinBtn> button;
        if (mWindow->GetChildInterfaceRecursive(kFirstStationButton + i, cIGZWinBtn::kIID, button.AsPPVoid())) {
            As<ifaces::cIGZWin>(button->GetWindow())->MoveTo(left, row * height + top);
        }
    }
}

void cTSWinProcEditCustomPlaylistDialog::ScrollStationsDown()
{
    // ORIGINAL-BUG: (0x719640) lets go of the other button, so the one the player pressed stays down.
    mStationsUpButton->SetOnState(0);
    ++mSelectedStation;
    SelectStationButton(kFirstStationButton + mSelectedStation);
    ++mScrollOffset;
    LayOutStationButtons();
    mFirstVisibleButton = kFirstStationButton + mScrollOffset;
    SetEnabled(mStationsUpButton.Get(), mScrollOffset != 0);
    SetEnabled(mStationsDownButton.Get(), mVisibleStations + mScrollOffset < mStationCount);
    ShowStation();
}

void cTSWinProcEditCustomPlaylistDialog::ScrollStationsUp()
{
    mStationsUpButton->SetOnState(0);
    --mSelectedStation;
    SelectStationButton(kFirstStationButton + mSelectedStation);
    --mScrollOffset;
    LayOutStationButtons();
    mFirstVisibleButton = kFirstStationButton + mScrollOffset;
    SetEnabled(mStationsUpButton.Get(), mScrollOffset != 0);
    SetEnabled(mStationsDownButton.Get(), mVisibleStations + mScrollOffset < mStationCount);
    ShowStation();
}

void cTSWinProcEditCustomPlaylistDialog::ShowStation()
{
    if (!mSongTrack) return;
    mSongTrack->SetLeft(As<ifaces::cIGZWin>(mStationHeader->GetWindow())->GetRight());
    mSongTrack->SetStation(mStations[static_cast<uint32_t>(mSelectedStation)]);
}

// ---- the playlist ----------------------------------------------------------------------------------------------------

void cTSWinProcEditCustomPlaylistDialog::FillFromPlaylist()
{
    mTracks.clear();
    ScopedRef service;
    AcquireAudioMusicManager(&service);
    auto *const music = static_cast<cITSAudioMusicManager *>(service.mObject);
    if (mPlaylist && music) {
        for (const uint64_t track : *mPlaylist->GetSoundIds()) {
            const cRZAutoRefCount<cIGZString> name(new cRZString);
            if (!music->GetTrackName(name.Get(), track)) continue;
            playlist_ui::AddNameRow(mList.Get(), name.Get(), static_cast<uint32_t>(track));
            const cRZAutoRefCount<cTSTrackEntry> entry(new cTSTrackEntry);
            entry->mName = name;
            entry->mTrack = track;
            mTracks.push_back(entry);
        }
    }
    service.ReleaseObject();
    SetEnabled(mMoveUpButton.Get(), false);
    SetEnabled(mMoveDownButton.Get(), false);
    SetEnabled(mAddButton.Get(), mList->GetRowCount() <= kMaxTracks);
}

void cTSWinProcEditCustomPlaylistDialog::RefillList()
{
    mList->ClearRows(true);
    for (const cRZAutoRefCount<cTSTrackEntry> &track : mTracks) {
        playlist_ui::AddNameRow(mList.Get(), track->mName.Get(), 0);
    }
}

void cTSWinProcEditCustomPlaylistDialog::AddActiveTrack()
{
    if (!mSongTrack) return;
    const cTSTrackInfo track = mSongTrack->GetActiveTrack();
    if (!track.mName.IsEmpty() && mList) {
        playlist_ui::AddNameRow(mList.Get(), &track.mName, track.mCategoryId);
        const cRZAutoRefCount<cTSTrackEntry> entry(new cTSTrackEntry);
        entry->mName = new cRZString(track.mName);
        entry->mTrack = track.mTrackGuid;
        mTracks.push_back(entry);
    }
    SetEnabled(mAddButton.Get(), mList->GetRowCount() <= kMaxTracks);
}

void cTSWinProcEditCustomPlaylistDialog::RemoveTrack()
{
    if (!mList) return;
    mSelectedRow = mList->GetFirstSelectedRow();
    if (mSelectedRow != kNoRow && static_cast<uint32_t>(mSelectedRow) != mTracks.size()) {
        mTracks.erase(mTracks.begin() + mSelectedRow);
        RefillList();
    }
    SetEnabled(mAddButton.Get(), mList->GetRowCount() <= kMaxTracks);
}

void cTSWinProcEditCustomPlaylistDialog::MoveTrackDown()
{
    mMoveDownButton->SetOnState(0);
    if (mSelectedRow != kNoRow && static_cast<uint32_t>(mSelectedRow) != mTracks.size()) {
        const cRZAutoRefCount<cTSTrackEntry> track = mTracks[mSelectedRow];
        mTracks.erase(mTracks.begin() + mSelectedRow);
        mTracks.insert(mTracks.begin() + mSelectedRow + 1, track);
    }
    RefillList();
    ++mSelectedRow;
    mList->SelectRow(mSelectedRow, true, true, false);
}

void cTSWinProcEditCustomPlaylistDialog::MoveTrackUp()
{
    mMoveUpButton->SetOnState(0);
    if (mSelectedRow != kNoRow && static_cast<uint32_t>(mSelectedRow) != mTracks.size()) {
        const cRZAutoRefCount<cTSTrackEntry> track = mTracks[mSelectedRow];
        mTracks.erase(mTracks.begin() + mSelectedRow);
        mTracks.insert(mTracks.begin() + mSelectedRow - 1, track);
    }
    RefillList();
    --mSelectedRow;
    mList->SelectRow(mSelectedRow, true, true, false);
}

bool cTSWinProcEditCustomPlaylistDialog::OnRowSelected(ifaces::cIGZWin *, WindowMessage *message)
{
    if (!mList || message->param2 != kTrackList) return false;
    const int32_t row = mList->GetFirstSelectedRow();
    const bool selected = row != kNoRow;
    if (mRemoveButton) SetEnabled(mRemoveButton.Get(), selected);
    SetEnabled(mMoveUpButton.Get(), selected && row != 0);
    SetEnabled(mMoveDownButton.Get(), selected && row != static_cast<int32_t>(mList->GetRowCount()) - 1);
    mSelectedRow = row;
    return true;
}

void cTSWinProcEditCustomPlaylistDialog::Save()
{
    ScopedRef music;
    AcquireAudioMusicManager(&music);
    const cRZAutoRefCount<cITSAudioCustomPlaylistManager> playlists(
        static_cast<cITSAudioMusicManager *>(music.mObject)->GetPlaylistManager());
    if (playlists) {
        cRZString name(mNameEdit->GetInitialValue());
        rzini::TrimBoth(name);
        if (name.IsEmpty()) name = "New Station";
        if (mEditing && mName) playlists->RemovePlaylist(mName.Get());

        const cRZAutoRefCount<cIGZString> unique(new cRZString(name));
        for (int32_t i = 1; playlists->FindPlaylist(unique.Get()); ++i) unique->Sprintf("%s%d", name.ToChar(), i);
        mName->Copy(*unique.Get());

        cITSAudioCustomPlaylistManager::SoundIdVector tracks;
        for (const cRZAutoRefCount<cTSTrackEntry> &track : mTracks) tracks.push_back(track->mTrack);
        playlists->AddSounds(mName.Get(), &tracks, true);
        playlists->Save();
    }
    music.ReleaseObject();
}

void cTSWinProcEditCustomPlaylistDialog::UpdateAcceptButton()
{
    if (!mList || !mAcceptButton) return;
    SetEnabled(mAcceptButton.Get(), mList->GetRowCount() != 0 && IsNameValid(mNameEdit.Get()));
}

bool __stdcall cTSWinProcEditCustomPlaylistDialog::IsNameValid(cIGZWinTextEdit *edit)
{
    if (!edit) return true;
    cRZString name(*static_cast<const cIGZString *>(As<ifaces::cIGZWin>(edit->GetWindow())->GetCaption()));
    rzini::TrimBoth(name);
    return IsValidNonEmptyName(&name) && name.mString.find('_') == std::string::npos;
}

// ---- listening to a track --------------------------------------------------------------------------------------------

void cTSWinProcEditCustomPlaylistDialog::SetPreviewActive(bool active)
{
    constexpr float kFadeSeconds = 0.1f;
    ScopedRef service;
    AcquireAudioMusicManager(&service);
    if (auto *const music = static_cast<cITSAudioMusicManager *>(service.mObject)) {
        if (active && !mPreviewActive) music->Pause(kFadeSeconds);
        if (!active && mPreviewActive) {
            music->Resume(0.0f);
            StopTrack(mPlayingSound);
        }
        mPreviewActive = active;
    }
    service.ReleaseObject();
}

void cTSWinProcEditCustomPlaylistDialog::PlaySelectedTrack()
{
    if (!mList) return;
    SetPreviewActive(true);
    ServiceQueryHolder sounds;
    sounds.QueryWithIdsB();
    if (sounds.mObject) TurnMusicOn(static_cast<cITSAudioSoundManager *>(sounds.mObject));
    const int32_t row = mList->GetFirstSelectedRow();
    if (row != kNoRow && static_cast<uint32_t>(row) < mTracks.size()) {
        const uint64_t track = mTracks[row]->mTrack;
        const auto sound = static_cast<uint32_t>(track);
        StartTrack(sound, static_cast<uint32_t>(track >> 32), sound);
    }
    sounds.ReleaseObject();
}

void cTSWinProcEditCustomPlaylistDialog::StartTrack(uint32_t low, uint32_t high, uint32_t sound)
{
    constexpr uint32_t kMusicGroup = 4;
    if (mPlayingSound != 0) StopTrack(mPlayingSound);
    mPlayingSound = sound;
    ServiceQueryHolder sounds;
    sounds.QueryWithIdsB();
    if (auto *const manager = static_cast<cITSAudioSoundManager *>(sounds.mObject)) {
        manager->Request25(low, high, sound, 0, kMusicGroup, 0);
    }
    sounds.ReleaseObject();
}

void cTSWinProcEditCustomPlaylistDialog::StopTrack(uint32_t sound)
{
    if (sound != mPlayingSound) return;
    ServiceQueryHolder sounds;
    sounds.QueryWithIdsB();
    if (auto *const manager = static_cast<cITSAudioSoundManager *>(sounds.mObject)) manager->Request27(sound, 1);
    mPlayingSound = 0;
    sounds.ReleaseObject();
}

// ---- the game's old addresses ----------------------------------------------------------------------------------------

using Adapters = cTSWinProcEditCustomPlaylistDialogAdapters;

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
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::LoadWindow(Self *self, void *, cIGZScriptableControlSet **controls)
{
    return self->Self::LoadWindow(controls);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
bool __fastcall Adapters::Show(Self *self) { return self->Show(); }
void __fastcall Adapters::LoadListStyle(Self *self) { self->LoadListStyle(); }
void __fastcall Adapters::LoadListFont(Self *self) { self->LoadListFont(); }
void __fastcall Adapters::FindControls(Self *self) { self->FindControls(); }
bool __fastcall Adapters::SetUpListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out)
{
    return self->SetUpListBox(id, iid, out);
}
bool __fastcall Adapters::HideWindow(Self *self) { return self->HideWindow(); }
void __fastcall Adapters::Close(Self *self) { self->Close(); }
void __fastcall Adapters::MakeSongTrack(Self *self) { self->MakeSongTrack(); }
void __fastcall Adapters::MakeStationButtons(Self *self) { self->MakeStationButtons(); }
void __fastcall Adapters::OnStationClick(Self *self, void *, WindowMessage *message)
{
    self->OnStationClick(message);
}
void __fastcall Adapters::SelectStationButton(Self *self, void *, uint32_t id)
{
    self->SelectStationButton(id);
}
void __fastcall Adapters::LayOutStationButtons(Self *self) { self->LayOutStationButtons(); }
void __fastcall Adapters::ScrollStationsDown(Self *self) { self->ScrollStationsDown(); }
void __fastcall Adapters::ScrollStationsUp(Self *self) { self->ScrollStationsUp(); }
void __fastcall Adapters::ShowStation(Self *self) { self->ShowStation(); }
void __fastcall Adapters::FillFromPlaylist(Self *self) { self->FillFromPlaylist(); }
void __fastcall Adapters::RefillList(Self *self) { self->RefillList(); }
void __fastcall Adapters::AddActiveTrack(Self *self) { self->AddActiveTrack(); }
void __fastcall Adapters::RemoveTrack(Self *self) { self->RemoveTrack(); }
void __fastcall Adapters::MoveTrackDown(Self *self) { self->MoveTrackDown(); }
void __fastcall Adapters::MoveTrackUp(Self *self) { self->MoveTrackUp(); }
bool __fastcall Adapters::OnRowSelected(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->OnRowSelected(window, message);
}
void __fastcall Adapters::Save(Self *self) { self->Save(); }
void __fastcall Adapters::UpdateAcceptButton(Self *self) { self->UpdateAcceptButton(); }
void __fastcall Adapters::SetPreviewActive(Self *self, void *, bool active)
{
    self->SetPreviewActive(active);
}
void __fastcall Adapters::PlaySelectedTrack(Self *self) { self->PlaySelectedTrack(); }
void __fastcall Adapters::StartTrack(Self *self, void *, uint32_t low, uint32_t high, uint32_t sound)
{
    self->StartTrack(low, high, sound);
}
void __fastcall Adapters::StopTrack(Self *self, void *, uint32_t sound)
{
    self->StopTrack(sound);
}
uint32_t __fastcall Adapters::ReleaseEntry(Entry *self) { return self->Entry::Release(); }
