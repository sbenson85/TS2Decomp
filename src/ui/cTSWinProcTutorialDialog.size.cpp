// cTSWinProcTutorialDialog (src/ui/cTSWinProcTutorialDialog.h). Built /O1 as the game's (slot bodies hooked to it).
#include "ui/cTSWinProcTutorialDialog.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinProc.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSObjectSelector.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTutorialDialog_vftable=??_7cTSWinProcTutorialDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTutorialDialog_face_vftable=??_7cTSWinProcTutorialDialog@@6BcITSWinProcTutorialDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcTutorialDialog_Constructor=??0cTSWinProcTutorialDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcTutorialDialog_Destructor=??1cTSWinProcTutorialDialog@@UAE@XZ")

namespace {
constexpr uint32_t kScriptInstance = 0xed0aa720; // the dialog's UI script
constexpr uint32_t kWinProcHostIid = 0x5386d516; // cIGZWinProcHost

// Shows `image` in `picture`, or hides it when there is none.
void ShowPicture(cIGZWinBitmap *picture, cIGZBuffer *image)
{
    auto *const window = static_cast<ifaces::cIGZWin *>(picture->GetWindow());
    if (!image) {
        window->Hide();
        return;
    }
    picture->SetImage(As<cIGZLegacyImage>(image));
    window->Invalidate();
    window->SetVisible(1);
}

// What the game's object with this guid is, for its picture and name; null for none.
ifaces::cITSObjectSelector *FindObject(uint32_t guid)
{
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectDefTable *const objects = globals ? globals->GetObjectDefTable() : nullptr;
    return objects ? static_cast<ifaces::cITSObjectSelector *>(objects->FindRecord(guid)) : nullptr;
}
} // namespace

cTSWinProcTutorialDialog::cTSWinProcTutorialDialog() = default;

cTSWinProcTutorialDialog::~cTSWinProcTutorialDialog() noexcept {}

bool cTSWinProcTutorialDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcTutorialDialog::kIID) {
        *ppv = static_cast<cITSWinProcTutorialDialog *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcTutorialDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (mWindow->GetChildInterfaceRecursive(kCatalogId, kWinProcHostIid, host.AsPPVoid())) {
        mCatalog = new cTSWinProcTutorialEpisodeCatalog;
        mCatalog->SetSize(1, 6);
        cRZAutoRefCount<cIGZWinProc> procedure;
        if (mCatalog->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) host->SetWinProc(procedure.Get());
    }
    return true;
}

bool cTSWinProcTutorialDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mCatalog = nullptr;
    return true;
}

bool cTSWinProcTutorialDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandControl) return OnButton(window, message);
    if (message->param1 != kSelectionChanged) return false;
    if (mCatalog) ShowEpisode(mCatalog->GetChosenEpisode());
    return true;
}

bool cTSWinProcTutorialDialog::OnButton(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    uint32_t answer;
    if (message->param2 == kStartButtonId) answer = 0;
    else if (message->param2 == kCancelButtonId) answer = 2;
    else return false;
    ServiceCallWithHeld(window, answer);
    return true;
}

bool cTSWinProcTutorialDialog::LoadWindow(cIGZScriptableControlSet **out)
{
    if (out == nullptr) return false;
    if (!LoadUIScript(kScriptInstance, nullptr, nullptr, out, true)) return false;
    if (*out == nullptr) return false;
    cIGZUnknown *window = (*out)->GetWindowAt(0);
    if (window == nullptr) return false;
    auto *win = reinterpret_cast<ifaces::cIGZWin *>(window);
    if (win->GetParent() != nullptr) static_cast<ifaces::cIGZWin *>(win->GetParent())->RemoveChild(win);
    void *found = nullptr;
    bool result = false;
    if (window->QueryInterface(kWinProcHostIid, &found)) result = static_cast<cIGZWinProcHost *>(found)->SetWinProc(static_cast<cIGZWinProc *>(this));
    if (found != nullptr) static_cast<cIGZWinProcHost *>(found)->Release();
    return result;
}

void cTSWinProcTutorialDialog::SyncList()
{
    if (mCatalog) mCatalog->ShowEpisodes(static_cast<uint32_t>(mSelected));
}

void cTSWinProcTutorialDialog::ShowEpisode(cITSTutorialEpisodeInfo *episode)
{
    mEpisode = episode;
    if (!mEpisode || !mWindow) return;
    cRZAutoRefCount<cIGZWinText> title;
    if (mWindow->GetChildInterfaceRecursive(kTitleId, cIGZWinText::kIID, title.AsPPVoid()))
        title->SetCaption(mEpisode->GetTitle());
    cRZAutoRefCount<cIGZWinTextEdit> description;
    if (mWindow->GetChildInterfaceRecursive(kDescriptionId, cIGZWinTextEdit::kIID, description.AsPPVoid()))
        description->SetText(mEpisode->GetDescription(), false);
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (mWindow->GetChildInterfaceRecursive(kPictureId, cIGZWinBitmap::kIID, picture.AsPPVoid())) {
        cIGZBuffer *const thumbnail = mEpisode->GetThumbnail();
        cRZAutoRefCount<cIGZBuffer> scaled;
        if (thumbnail) nhood_ui::ScaleToWindow(thumbnail, static_cast<ifaces::cIGZWin *>(picture->GetWindow()), scaled);
        // A picture that cannot be scaled leaves the last one there.
        if (scaled || !thumbnail) ShowPicture(picture.Get(), scaled.Get());
    }
    cRZAutoRefCount<cIGZWinBitmap> rewardPicture;
    if (mWindow->GetChildInterfaceRecursive(kRewardPictureId, cIGZWinBitmap::kIID, rewardPicture.AsPPVoid()))
        ShowReward(rewardPicture.Get());
    if (auto *const startButton = static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromIDRecursive(kStartButtonId)))
        startButton->SetFlag(cGZWin::kFlagEnabled, tutorial_ui::IsPlayable(mEpisode.Get()));
}

// The object the episode gives when it is complete: its picture, and its name as the tooltip of the button there.
void cTSWinProcTutorialDialog::ShowReward(cIGZWinBitmap *picture)
{
    cRZAutoRefCount<cIGZBuffer> mask;
    cRZAutoRefCount<cIGZWinBitmap> frame;
    if (mWindow->GetChildInterfaceRecursive(kRewardFrameId, cIGZWinBitmap::kIID, frame.AsPPVoid()))
        frame->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());

    ifaces::cITSObjectSelector *const reward = FindObject(mEpisode->GetRewardObjectGuid());
    cRZAutoRefCount<cIGZBuffer> image;
    if (reward) {
        const nhood_ui::UIServicesRef services;
        if (auto *const thumbnails = As<cITSUIThumbnailService>(services.Get()->GetService3())) {
            auto *const window = static_cast<ifaces::cIGZWin *>(picture->GetWindow());
            const bool rendered = thumbnails->RenderScaledSelectorThumbnail(
                As<cITSObjectSelector>(reward), static_cast<uint32_t>(window->GetWidth()),
                static_cast<uint32_t>(window->GetHeight()), cIGZBuffer::kIid, image.AsPPVoid(), true, 0);
            if (rendered && mask) ui_image::ApplyAlphaMask(mask.Get(), image.Get());
        }
    }
    ShowPicture(picture, image.Get());

    cRZAutoRefCount<cIGZWinBtn> button;
    if (!mWindow->GetChildInterfaceRecursive(kRewardButtonId, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    button->GetWindow()->SetFlag(cGZWin::kFlagEnabled, image ? 1 : 0);
    cRZString name;
    if (image) reward->CopyCatalogName(&name);
    button->SetTooltip(&name);
}

bool cTSWinProcTutorialDialog::Show(void **episode, uint32_t *result)
{
    if (!mWindow || mBusy) {
        mBusy = false;
        return false;
    }
    ServiceQueryHolder holder;
    holder.QueryWithIdsA();
    if (holder.mObject == nullptr) {
        holder.ReleaseObject();
        mBusy = false;
        return false;
    }
    auto *manager = static_cast<ifaces::cIGZWinMgr *>(holder.mObject);
    SyncList();
    ifaces::cIGZWin *const window = mWindow.Get();
    if (manager->GetMainWindow() != nullptr) {
        // Centre the window in the main one.
        auto *mainForHeight = static_cast<ifaces::cIGZWin *>(manager->GetMainWindow());
        auto *mainForWidth = static_cast<ifaces::cIGZWin *>(manager->GetMainWindow());
        int32_t mainHeight = mainForHeight->GetHeight();
        int32_t y = (mainHeight - window->GetHeight()) / 2;
        int32_t mainWidth = mainForWidth->GetWidth();
        int32_t x = (mainWidth - window->GetWidth()) / 2;
        window->MoveTo(x, y);
    }
    mBusy = true;
    *result = manager->DoModal(window);
    window->Hide();
    mBusy = false;
    if (*result == 0 && episode != nullptr && mEpisode) {
        *episode = mEpisode.Get();
        holder.ReleaseObject();
        return true;
    }
    holder.ReleaseObject();
    mBusy = false;
    return false;
}

using Adapters = cTSWinProcTutorialDialogAdapters;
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
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButton(window, message);
}
bool __fastcall Adapters::LoadWindow(cITSWinProcTutorialDialog *face, void *, cIGZScriptableControlSet **out)
{
    return static_cast<Self *>(face)->Self::LoadWindow(out);
}
bool __fastcall Adapters::Show(cITSWinProcTutorialDialog *face, void *, void **episode, uint32_t *result)
{
    return static_cast<Self *>(face)->Self::Show(episode, result);
}
void __fastcall Adapters::SyncList(Self *self) { self->Self::SyncList(); }
void __fastcall Adapters::ShowEpisode(Self *self, void *, cITSTutorialEpisodeInfo *episode)
{
    self->Self::ShowEpisode(episode);
}
