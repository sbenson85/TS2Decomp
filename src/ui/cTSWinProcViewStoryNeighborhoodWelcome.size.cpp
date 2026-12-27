// nTSUI::cTSWinProcViewStoryNeighborhoodWelcome (src/ui/cTSWinProcViewStoryNeighborhoodWelcome.h). Built /O1 as the game's.
#include "ui/cTSWinProcViewStoryNeighborhoodWelcome.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZMessageServer2.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersA.h" // ServiceCallWithHeld
#include "ts/cTSGameStateController.h" // the game's modes
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/AlbumPictures.h"
#include "ui/ElideText.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cAlbumManager.h"
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcLotInfoDialog.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_vftable=??_7cTSWinProcViewStoryNeighborhoodWelcome@nTSUI@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_face_vftable=??_7cTSWinProcViewStoryNeighborhoodWelcome@nTSUI@@6BcITSWinProcViewStoryNeighborhoodWelcome@1@@")
#pragma comment(linker, "/alternatename:_ts2_nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_msgtarget2_vftable=??_7cTSWinProcViewStoryNeighborhoodWelcome@nTSUI@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_Constructor=??0cTSWinProcViewStoryNeighborhoodWelcome@nTSUI@@QAE@XZ")
#pragma comment(linker, "/alternatename:_nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_Destructor=??1cTSWinProcViewStoryNeighborhoodWelcome@nTSUI@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace nTSUI {
namespace {

using namespace album;
using nhood_preview::kCommandButtonClick;
using nhood_preview::kFlagEnabled;
using nhood_preview::kFlagShown;
using nhood_preview::UIServicesRef;
using nhood_preview::WindowManagerRef;

constexpr uint32_t kWelcomeScript = 0x49001030;

// The script's controls.
constexpr uint32_t kPageLabel = 0x2d0e41dc;
constexpr uint32_t kTitleLabel = 0x2d0a8e57;
constexpr uint32_t kPicture = 0x4d0a8d83;
constexpr uint32_t kEntryEdit = 0xcd0a8ef7;
constexpr uint32_t kEmptyAlbumText = 0x4d7407b2;
constexpr uint32_t kPreviousButton = 0x2d0a8f5a;
constexpr uint32_t kNextButton = 0x2d0a8f55;
constexpr uint32_t kShowAlbumButton = 0x0cb23b3c;
constexpr uint32_t kDoneButton = 0x2d0a8c5f;
constexpr uint32_t kCloseButton = 0xcc800571;

// The message server's.
constexpr uint32_t kMsgQuit = 0x4beb45bb;
constexpr uint32_t kMsgModeChange = 0xcdafda21;
constexpr uint32_t kMsgMainWindowResized = 0x8dde6e6f;
constexpr uint32_t kMsgShowAlbum = 0x2cbfccef;
constexpr uint32_t kMsgWelcomeShown = 0x8cdf154c; // Show (0x6129a2) sends it; nothing in the program hears it

// The title of an album without one when there is no neighbourhood to name either.
constexpr const char *kNoTitle = "storytelling error";

// Modes in which nothing is to come up: the game is between two others, asks the player something, or ends.
bool IsGameBusy()
{
    switch (GlobalGameState()->GetModeId()) {
    case cTSGameStateController::kModeAskingPlayer:
    case cTSGameStateController::kModeShuttingDown:
    case cTSGameStateController::kModeShutDown:
    case cTSGameStateController::kModeLeavingNeighborhood:
    case cTSGameStateController::kModeLeavingLot: return true;
    default: return false;
    }
}

void CloseLotInfo()
{
    const UIServicesRef services;
    if (!services) return;
    auto *const dialogs = static_cast<cITSUIDialogManager *>(services->GetService2());
    if (auto *const lotInfo = dialogs ? dialogs->GetLotInfoDialog() : nullptr) lotInfo->Close();
}

void CenterInMain(Window *window)
{
    const WindowManagerRef windows;
    if (windows) vacation_ui::CenterInMainWindow(windows.Get(), window);
}

cITSNeighborhoodInfo *CurrentNeighborhood()
{
    cITSGlobals *const globals = TSGlobals();
    auto *const gameState = globals ? As<cITSGameStateController>(globals->GetGameStateController()) : nullptr;
    return gameState ? gameState->GetNeighborhoodInfo() : nullptr;
}

} // namespace

// ---- Life ---------------------------------------------------------------------------------------------------------

cTSWinProcViewStoryNeighborhoodWelcome::cTSWinProcViewStoryNeighborhoodWelcome()
{
    for (const uint32_t type : {uint32_t(kMsgViewerClosed), kMsgQuit, kMsgMainWindowResized, kMsgModeChange}) {
        mHeardMessages.insert(type);
    }
}

// The controls go before the window, which is theirs, by the order of the members.
cTSWinProcViewStoryNeighborhoodWelcome::~cTSWinProcViewStoryNeighborhoodWelcome() noexcept = default;

cITSWinProcViewStoryNeighborhoodWelcome *cTSWinProcViewStoryNeighborhoodWelcome::Create()
{
    return new cTSWinProcViewStoryNeighborhoodWelcome;
}

bool cTSWinProcViewStoryNeighborhoodWelcome::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcViewStoryNeighborhoodWelcome::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcViewStoryNeighborhoodWelcome *>(this);
    AddRef();
    return true;
}

// ---- The window ---------------------------------------------------------------------------------------------------

bool cTSWinProcViewStoryNeighborhoodWelcome::Init()
{
    mHeardMessages.AddNotifications(this, nullptr);
    const UIServicesRef services;
    mManager = static_cast<cIAlbumManager *>(services->GetService5());
    if (mControls) return true;

    LoadUIScript(kWelcomeScript, nullptr, this, mControls.AsOut(), true);
    mScriptWindow = As<Window>(mControls->GetWindowAt(0));
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (mScriptWindow->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) {
        host->SetWinProc(static_cast<cRZWinProc4 *>(this));
    }
    CenterInMain(mScriptWindow.Get());

    FindLabel(kPageLabel, mPageLabel, mPageFormat);
    FindLabel(kTitleLabel, mTitleLabel, mTitleFormat);
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (mScriptWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) {
        picture->GetImage(cIGZBuffer::kIid, mPictureMask.AsPPVoid());
    }
    return static_cast<bool>(mControls);
}

// The caption the script gives a label is the format of its text.
void cTSWinProcViewStoryNeighborhoodWelcome::FindLabel(uint32_t id, cRZAutoRefCount<cIGZWinText> &label, cRZString &format)
{
    mScriptWindow->GetChildInterfaceRecursive(id, cIGZWinText::kIID, label.AsPPVoid());
    if (label) format = *label->GetWindow()->GetCaption();
}

bool cTSWinProcViewStoryNeighborhoodWelcome::Shutdown()
{
    OnAlbumClosed();
    return mWindow && mWindow->Teardown();
}

bool cTSWinProcViewStoryNeighborhoodWelcome::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    return true;
}

bool cTSWinProcViewStoryNeighborhoodWelcome::OnGenMessage6(Window *, WindowMessage *)
{
    mHeardMessages.RemoveNotifications(this, nullptr);
    mManager = nullptr;
    mUnidentified44 = nullptr;
    mUnidentified48 = nullptr;
    mPictureMask = nullptr;
    mScriptWindow = nullptr;
    mUnidentified54 = nullptr;
    mPageLabel = nullptr;
    mTitleLabel = nullptr;
    return true;
}

bool cTSWinProcViewStoryNeighborhoodWelcome::OnAlbumClosed()
{
    auto *const parent = mWindow ? static_cast<Window *>(mWindow->GetParent()) : nullptr;
    return parent && parent->RemoveChild(mWindow);
}

bool cTSWinProcViewStoryNeighborhoodWelcome::Show()
{
    if (mIsShowing) return true;
    if (IsGameBusy()) return false;
    CloseLotInfo();
    if (!mScriptWindow) return true;

    mScriptWindow->SetVisible(1);
    mScriptWindow->BringToFront();
    mIsShowing = true;
    Refresh();
    MessageServer()->MessageSend(NewMessage(kMsgWelcomeShown).Get());
    WindowManagerRef()->DoModal(mScriptWindow.Get());
    Post(kMsgViewerClosed);
    mIsShowing = false;
    return true;
}

bool cTSWinProcViewStoryNeighborhoodWelcome::Hide()
{
    if (mScriptWindow) mScriptWindow->Hide();
    return true;
}

void cTSWinProcViewStoryNeighborhoodWelcome::Close()
{
    Hide();
    ServiceCallWithHeld(mWindow, 1);
}

// ---- What it is told ----------------------------------------------------------------------------------------------

bool cTSWinProcViewStoryNeighborhoodWelcome::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyChar && message->param1 == nhood_preview::kKeyEscape) Close();
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcViewStoryNeighborhoodWelcome::DoMessage(void *message)
{
    switch (static_cast<cIGZMessage2 *>(message)->GetType()) {
    case kMsgQuit:
    case kMsgModeChange: Close(); break;
    case kMsgViewerClosed: Refresh(); break; // the album may have other entries now
    case kMsgMainWindowResized:
        if (mIsShowing) CenterInMain(mWindow);
        break;
    default: break;
    }
    return false;
}

bool cTSWinProcViewStoryNeighborhoodWelcome::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == kCommandButtonClick && OnButton(window, message);
}

bool cTSWinProcViewStoryNeighborhoodWelcome::OnButton(Window *, WindowMessage *message)
{
    switch (message->param2) {
    case kPreviousButton:
        --mEntryIndex;
        Refresh();
        return true;
    case kNextButton:
        ++mEntryIndex;
        Refresh();
        return true;
    case kDoneButton:
        Close();
        [[fallthrough]];
    case kCloseButton:
        Close();
        ServiceCallWithHeld(mScriptWindow.Get(), 1);
        return true;
    case kShowAlbumButton: MessageServer()->MessageSend(NewMessage(kMsgShowAlbum).Get()); return false;
    default: return false;
    }
}

// ---- What it shows ------------------------------------------------------------------------------------------------

bool cTSWinProcViewStoryNeighborhoodWelcome::SelectEntry(int32_t index)
{
    mEntryIndex = index;
    return true;
}

bool cTSWinProcViewStoryNeighborhoodWelcome::Refresh()
{
    mManager->SelectContextAlbum();
    if (!mScriptWindow || !mScriptWindow->IsVisible()) return false;
    CenterInMain(mWindow);

    cIAlbum *const album = mManager->GetCurrentAlbum();
    const int32_t entryCount = int32_t(album->GetEntryCount());
    SetChildFlagNotify(mScriptWindow.Get(), kEmptyAlbumText, entryCount == 0, 0);
    if (album != mAlbum) {
        mEntryIndex = 0;
        mAlbum = album;
    }
    mScriptWindow->SetVisible(1);
    mScriptWindow->BringToFront();

    mEntryIndex = std::min(std::max(mEntryIndex, 0), entryCount - 1);
    cIAlbumEntry *const entry = album->GetEntry(mEntryIndex);
    ShowPageNumber(entryCount);
    ShowTitle(album);
    EnablePageButton(kPreviousButton, mEntryIndex > 0);
    EnablePageButton(kNextButton, mEntryIndex < entryCount - 1);
    ShowEntryText(entry, entryCount != 0);
    ShowEntryPicture(entry);
    return true;
}

void cTSWinProcViewStoryNeighborhoodWelcome::ShowPageNumber(int32_t entryCount)
{
    cRZString text;
    text.Sprintf(mPageFormat.ToChar(), entryCount != 0 ? mEntryIndex + 1 : 0, entryCount);
    mPageLabel->GetWindow()->SetCaption(&text);
    mPageLabel->GetWindow()->SetFlag(kFlagShown, entryCount != 0);
}

void cTSWinProcViewStoryNeighborhoodWelcome::ShowTitle(cIAlbum *album)
{
    cRZString title(*album->GetTitle());
    if (title.IsEmpty()) {
        if (auto *const neighborhood = CurrentNeighborhood()) {
            title.Sprintf(mTitleFormat.ToChar(), neighborhood->GetName()->ToChar());
        }
    }
    cIGZWin *const window = mTitleLabel->GetWindow();
    if (title.IsEmpty()) {
        title = kNoTitle;
    } else {
        uint32_t font = 0;
        mTitleLabel->GetFontID(&font);
        ui_text::ElideText(&title, font, window->GetWidth(), window->GetHeight(), true);
    }
    window->SetCaption(&title);
}

void cTSWinProcViewStoryNeighborhoodWelcome::EnablePageButton(uint32_t id, bool enabled)
{
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!mScriptWindow->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    button->GetWindow()->SetFlag(kFlagEnabled, enabled);
    button->GetWindow()->SetFlag(kFlagShown, enabled);
}

void cTSWinProcViewStoryNeighborhoodWelcome::ShowEntryText(cIAlbumEntry *entry, bool hasEntries)
{
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (!mScriptWindow->GetChildInterfaceRecursive(kEntryEdit, cIGZWinTextEdit::kIID, edit.AsPPVoid())) return;
    cRZString text;
    if (entry) text = *entry->GetText();
    edit->SetText(&text, false);
    edit->ScrollToTop();
    auto *const window = static_cast<Window *>(edit->GetWindow());
    window->SetFlag(kFlagEnabled, entry != nullptr);
    window->SetFlag(kFlagShown, hasEntries);
}

// The entry's snapshot is in the neighbourhood's own album folder or else in the player's.
void cTSWinProcViewStoryNeighborhoodWelcome::ShowEntryPicture(cIAlbumEntry *entry)
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (!mScriptWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, bitmap.AsPPVoid())) return;
    WindowOf(bitmap.Get())->Hide();
    if (!entry || entry->GetSnapshot()->IsEmpty()) return;

    const cRZString fileName(*entry->GetSnapshot());
    auto picture = LoadedPicture(Joined(*mManager->GetNeighborhoodDirectory(), fileName));
    if (!picture) picture = LoadedPicture(Joined(*mManager->GetUserDirectory(), fileName));
    if (!picture) return;
    ShowPicture(bitmap.Get(), picture.Get(), mPictureMask.Get());
    bitmap->SetFlag(cIGZWinBitmap::kFlagNotify, true);
}

// ---- The game's RVAs ----------------------------------------------------------------------------------------------

using Adapters = cTSWinProcViewStoryNeighborhoodWelcomeAdapters;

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
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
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
bool __fastcall Adapters::Init(Face *face, void *) { return static_cast<Self *>(face)->Self::Init(); }
bool __fastcall Adapters::Shutdown(Face *face, void *) { return static_cast<Self *>(face)->Self::Shutdown(); }
bool __fastcall Adapters::Hide(Face *face, void *) { return static_cast<Self *>(face)->Self::Hide(); }
bool __fastcall Adapters::Show(Face *face, void *) { return static_cast<Self *>(face)->Self::Show(); }
bool __fastcall Adapters::Refresh(Face *face, void *) { return static_cast<Self *>(face)->Self::Refresh(); }
bool __fastcall Adapters::SelectEntry(Face *face, void *, int32_t index)
{
    return static_cast<Self *>(face)->Self::SelectEntry(index);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
void __fastcall Adapters::Close(Self *self, void *) { self->Close(); }
bool __fastcall Adapters::OnButton(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->OnButton(window, message);
}

} // namespace nTSUI
