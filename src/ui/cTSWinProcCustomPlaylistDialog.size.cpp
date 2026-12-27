// cTSWinProcCustomPlaylistDialog (src/ui/cTSWinProcCustomPlaylistDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcCustomPlaylistDialog.h"

#include "audio/cTSAudioMusicManager.h"
#include "game/vtable.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ui/PlaylistDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcEditCustomPlaylistDialog.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomPlaylistDialog_vftable=??_7cTSWinProcCustomPlaylistDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomPlaylistDialog_face_vftable=??_7cTSWinProcCustomPlaylistDialog@@6BcITSWinProcCustomPlaylistDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomPlaylistDialog_msgtarget_vftable=??_7cTSWinProcCustomPlaylistDialog@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomPlaylistDialog_Constructor=??0cTSWinProcCustomPlaylistDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomPlaylistDialog_Destructor=??1cTSWinProcCustomPlaylistDialog@@UAE@XZ")

using playlist_ui::kNoRow;
using playlist_ui::SetEnabled;
using vacation_ui::TableText;

namespace {

// Asks whether to delete the playlist.
bool PlayerAgreesToDelete()
{
    constexpr uint16_t kTable = 0xbb41;
    constexpr uint16_t kBody = 0x45;
    constexpr uint16_t kTitle = 0x44;
    constexpr uint32_t kGroup = 0x7fa7dc7c;
    constexpr uint32_t kTwoButtons = 1;
    constexpr uint32_t kSecondButton = 0x53018147;
    const TableText body(kTable, kBody, kGroup);
    const TableText title(kTable, kTitle, kGroup);
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    return toolbar->ShowDialog(body.AsInterface(), title.AsInterface(), kTwoButtons, 0, nullptr) != kSecondButton;
}

// Runs `dialog` with the windows of its script.
void RunEditDialog(cTSWinProcEditCustomPlaylistDialog *dialog)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    dialog->LoadWindow(controls.AsOut());
    dialog->Show();
}

} // namespace

cTSWinProcCustomPlaylistDialog::cTSWinProcCustomPlaylistDialog() {}

cTSWinProcCustomPlaylistDialog::~cTSWinProcCustomPlaylistDialog() noexcept {}

bool cTSWinProcCustomPlaylistDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv || riid != cITSWinProcCustomPlaylistDialog::kIID) return false;
    *ppv = static_cast<cITSWinProcCustomPlaylistDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcCustomPlaylistDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (mProperties.LoadFromChild(As<::cIGZWin>(mWindow.Get()), playlist_ui::kProperties)) {
        vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarThumb", mScrollbarThumb);
        vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarArrows", mScrollbarArrows);
        vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarContainer", mScrollbarContainer);
        vacation_ui::LoadListFont(mProperties, mFont);
        mColors.Load(mProperties);
        mRowHeight = mProperties.GetNumber("kListBoxRowHeight", false);
    }
    if (SetUpListBox(kPlaylistList, cITSWinListBox::kIid, mList.AsPPVoid())) playlist_ui::AddNameColumns(mList.Get());

    mWindow->GetChildInterface(kEditButton, cIGZWinBtn::kIID, mEditButton.AsPPVoid());
    mWindow->GetChildInterface(kNewButton, cIGZWinBtn::kIID, mNewButton.AsPPVoid());
    mWindow->GetChildInterface(playlist_ui::kDeleteButton, cIGZWinBtn::kIID, mDeleteButton.AsPPVoid());
    SetEnabled(mEditButton.Get(), false);
    SetEnabled(mDeleteButton.Get(), false);
    return true;
}

bool cTSWinProcCustomPlaylistDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

bool cTSWinProcCustomPlaylistDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param1)) {
    case playlist_ui::kCommandRowSelected:
        return OnRowSelected(window, message);
    case playlist_ui::kCommandButtonClick:
        return OnButtonClick(window, message);
    default:
        return false;
    }
}

bool cTSWinProcCustomPlaylistDialog::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param2)) {
    case kEditButton:
        mEditButton->SetOnState(0);
        mNewButton->SetOnState(0);
        EditPlaylist();
        return true;
    case kNewButton:
        mEditButton->SetOnState(0);
        mNewButton->SetOnState(0);
        MakePlaylist();
        return true;
    case playlist_ui::kCancelButton:
        Close();
        return true;
    case playlist_ui::kDeleteButton:
        mDeleteButton->SetOnState(0);
        DeletePlaylist();
        return false;
    default:
        return false;
    }
}

bool cTSWinProcCustomPlaylistDialog::LoadWindow(cIGZScriptableControlSet **controls)
{
    return playlist_ui::LoadDialogWindow(kScriptInstance, this, controls);
}

bool cTSWinProcCustomPlaylistDialog::DoMessage(void *message)
{
    if (!playlist_ui::IsCloseMessage(message)) return false;
    Close();
    return true;
}

bool cTSWinProcCustomPlaylistDialog::Show()
{
    if (mWindow && !mShowing) {
        ServiceQueryHolder service;
        service.QueryWithIdsA();
        if (auto *const windows = As<ifaces::cIGZWinMgr>(service.mObject)) {
            mShowing = true;
            vacation_ui::CenterInMainWindow(windows, mWindow.Get());
            mWindow->SetVisible(1);
            mWindow->BringToFront();
            FillList();
            windows->DoModal(mWindow.Get());
        }
        service.ReleaseObject();
    }
    mShowing = false;
    return true;
}

bool cTSWinProcCustomPlaylistDialog::SetUpListBox(uint32_t id, uint32_t iid, void **out)
{
    const vacation_ui::ListStyle style{mFont.Get(),
                                       mRowHeight,
                                       mScrollbarArrows.Get(),
                                       mScrollbarContainer.Get(),
                                       mScrollbarThumb.Get(),
                                       mColors.mSelectedRow};
    return vacation_ui::SetUpListBox(mWindow.Get(), id, style, iid, out);
}

bool cTSWinProcCustomPlaylistDialog::OnRowSelected(ifaces::cIGZWin *, WindowMessage *message)
{
    if (mList && message->param2 == kPlaylistList && mList->GetFirstSelectedRow() != kNoRow) {
        SetEnabled(mEditButton.Get(), true);
        SetEnabled(mDeleteButton.Get(), true);
    }
    return false;
}

void cTSWinProcCustomPlaylistDialog::FetchPlaylists()
{
    ScopedRef music;
    AcquireAudioMusicManager(&music);
    auto *const manager = static_cast<cITSAudioMusicManager *>(music.mObject)->GetPlaylistManager();
    // The manager hands its list out to be read; DeletePlaylist takes a playlist out of it all the same.
    mPlaylists = const_cast<cITSAudioCustomPlaylistManager::PlaylistVector *>(manager->GetPlaylists());
    music.ReleaseObject();
}

void cTSWinProcCustomPlaylistDialog::FillList()
{
    if (mList) {
        mList->ClearRows(true);
        FetchPlaylists();
        for (const CustomPlaylist *const playlist : *mPlaylists) {
            playlist_ui::AddNameRow(mList.Get(), playlist->name.Get(), 0);
        }
    }
    UpdateButtons();
}

void cTSWinProcCustomPlaylistDialog::UpdateButtons()
{
    const bool selected = mList && mList->GetFirstSelectedRow() != kNoRow;
    SetEnabled(mEditButton.Get(), selected);
    SetEnabled(mDeleteButton.Get(), selected);
}

void cTSWinProcCustomPlaylistDialog::MakePlaylist()
{
    const cRZAutoRefCount<cTSWinProcEditCustomPlaylistDialog> dialog(new cTSWinProcEditCustomPlaylistDialog);
    RunEditDialog(dialog.Get());
    FillList();
}

void cTSWinProcCustomPlaylistDialog::EditPlaylist()
{
    const int32_t row = mList->GetFirstSelectedRow();
    if (row != kNoRow) {
        const CustomPlaylist *const playlist = (*mPlaylists)[row];
        const cRZAutoRefCount<cTSWinProcEditCustomPlaylistDialog> dialog(
            new cTSWinProcEditCustomPlaylistDialog(playlist->playlist.Get(), playlist->name.Get()));
        RunEditDialog(dialog.Get());
    }
    FillList();
}

void cTSWinProcCustomPlaylistDialog::DeletePlaylist()
{
    if (!PlayerAgreesToDelete()) return;

    const int32_t row = mList->GetFirstSelectedRow();
    if (row != kNoRow) {
        const cRZAutoRefCount<cIGZString> name = (*mPlaylists)[row]->name;
        // ORIGINAL-BUG: (0x77b4bf) the playlist is gone from the list before RemovePlaylist looks for its name, so another
        // of the same name would go as well. Neither frees the list entry.
        mPlaylists->erase(mPlaylists->begin() + row);

        ScopedRef music;
        AcquireAudioMusicManager(&music);
        const cRZAutoRefCount<cITSAudioCustomPlaylistManager> manager(
            static_cast<cITSAudioMusicManager *>(music.mObject)->GetPlaylistManager());
        if (manager) {
            manager->RemovePlaylist(name.Get());
            manager->Save();
        }
        music.ReleaseObject();
    }
    FillList();
}

bool cTSWinProcCustomPlaylistDialog::HideWindow()
{
    if (mWindow) {
        mWindow->Hide();
        mShowing = false;
    }
    return true;
}

void cTSWinProcCustomPlaylistDialog::Close()
{
    constexpr uint32_t kModalResult = 1;
    HideWindow();
    ServiceCallWithHeld(mWindow.Get(), kModalResult);
}

// ---- the game's old addresses ----------------------------------------------------------------------------------------

using Adapters = cTSWinProcCustomPlaylistDialogAdapters;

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
bool __fastcall Adapters::SetUpListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out)
{
    return self->SetUpListBox(id, iid, out);
}
bool __fastcall Adapters::OnRowSelected(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->OnRowSelected(window, message);
}
void __fastcall Adapters::FetchPlaylists(Self *self) { self->FetchPlaylists(); }
void __fastcall Adapters::FillList(Self *self) { self->FillList(); }
void __fastcall Adapters::UpdateButtons(Self *self) { self->UpdateButtons(); }
void __fastcall Adapters::MakePlaylist(Self *self) { self->MakePlaylist(); }
void __fastcall Adapters::EditPlaylist(Self *self) { self->EditPlaylist(); }
void __fastcall Adapters::DeletePlaylist(Self *self) { self->DeletePlaylist(); }
bool __fastcall Adapters::HideWindow(Self *self) { return self->HideWindow(); }
void __fastcall Adapters::Close(Self *self) { self->Close(); }
