// cTSWinProcTrackItem (src/ui/cTSWinProcTrackItem.h). Built /O1 as the game's (slot bodies hooked to it).
#include "ui/cTSWinProcTrackItem.h"

#include "audio/cTSAudioMusicManager.h"
#include "audio/cTSAudioSoundManager.h"
#include "game/vtable.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesE.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "ui/ElideText.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTrackItem_vftable=??_7cTSWinProcTrackItem@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcTrackItem_face_vftable=??_7cTSWinProcTrackItem@@6BcITSWinProcTrackItem@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcTrackItem_Constructor=??0cTSWinProcTrackItem@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcTrackItem_Destructor=??1cTSWinProcTrackItem@@UAE@XZ")

namespace {

constexpr uint32_t kWinIid = 0x22ba0121;

template <class Control> ifaces::cIGZWin *WindowOf(const cRZAutoRefCount<Control> &control)
{
    return As<ifaces::cIGZWin>(control->GetWindow());
}

} // namespace

// 0x779d9f. The copy constructor (0x779b99) is the compiler's, for the same fields.
cTSTrackInfo &cTSTrackInfo::operator=(const cTSTrackInfo &other)
{
    mName.mString = other.mName.mString; // the text only: a string's reference count is its own
    mTrackGuid = other.mTrackGuid;
    mCategoryId = other.mCategoryId;
    mUnidentified2c = other.mUnidentified2c;
    mStationGuid = other.mStationGuid;
    mEnabled = other.mEnabled;
    mUnidentified39 = other.mUnidentified39;
    return *this;
}

cTSWinProcTrackItem::cTSWinProcTrackItem() = default;

cTSWinProcTrackItem::~cTSWinProcTrackItem() noexcept = default;

bool cTSWinProcTrackItem::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcTrackItem::kIID) {
        *ppv = static_cast<cITSWinProcTrackItem *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcTrackItem::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (mWindow.Get() == nullptr) return false;

    mWindow->GetChildInterface(kControlSelectedImage, cIGZWinBitmap::kIID, mSelectedImage.AsPPVoid());
    mWindow->GetChildInterface(kControlHighlightImage, cIGZWinBitmap::kIID, mHighlightImage.AsPPVoid());
    mWindow->GetChildInterface(kControlEnabledBox, cIGZWinBtn::kIID, mEnabledBox.AsPPVoid());
    mWindow->GetChildInterface(kControlPlayButton, cIGZWinBtn::kIID, mPlayButton.AsPPVoid());
    mWindow->GetChildInterface(kControlStopButton, cIGZWinBtn::kIID, mStopButton.AsPPVoid());
    mWindow->GetChildInterface(kControlNameButton, cIGZWinBtn::kIID, mNameButton.AsPPVoid());

    if (mEnabledBox.Get() != nullptr && mPlayButton.Get() != nullptr && mStopButton.Get() != nullptr) {
        mEnabledBox->SetStyle(cIGZWinBtn::kStyleToggleOnPress, 1);
        mPlayButton->SetStyle(cIGZWinBtn::kStyleToggleOnPress, 1);
        mStopButton->SetStyle(cIGZWinBtn::kStyleToggleOnPress, 1);

        cRZAutoRefCount<cTSUIKeyboardAndMouseRouter> router(new cTSUIKeyboardAndMouseRouter());
        if (router.Get() != nullptr) {
            router->mTarget = reinterpret_cast<cIGZMessageTarget *>(mWindow.Get());
            router->Attach(WindowOf(mEnabledBox));
            router->Attach(WindowOf(mPlayButton));
            router->Attach(WindowOf(mStopButton));
            router->Attach(WindowOf(mNameButton));
        }

        WindowOf(mHighlightImage)->Hide();
        WindowOf(mPlayButton)->Hide();
        WindowOf(mStopButton)->Hide();
    }
    return true;
}

bool cTSWinProcTrackItem::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

bool cTSWinProcTrackItem::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 == kCommandHoverEnter) {
        if (!WindowOf(mHighlightImage)->IsVisible()) {
            SetHighlighted(true);
        }
        return true;
    }
    if (message->param1 == kCommandHoverExit) {
        if (WindowOf(mHighlightImage)->IsVisible()) {
            SetHighlighted(false);
        }
        return true;
    }
    if (message->param1 == kCommandButtonClick) {
        return OnButtonClick(message);
    }
    return false;
}

bool cTSWinProcTrackItem::OnButtonClick(const WindowMessage *message)
{
    const bool enabled = mEnabledBox->IsOn();
    switch (message->param2) {
    case kControlEnabledBox: {
        ScopedRef music;
        AcquireAudioMusicManager(&music);
        if (auto *const manager = static_cast<cITSAudioMusicManager *>(music.mObject)) {
            manager->SetTrackEnabled(mTrackInfo.mStationGuid, mTrackInfo.mTrackGuid, enabled);
            mTrackInfo.mEnabled = enabled;
        }
        PostTrackToggled(enabled);
        music.ReleaseObject();
        break;
    }
    case kControlPlayButton:
        SendToPreviewWindow(kCommandPlayTrack, static_cast<uint32_t>(mTrackInfo.mTrackGuid),
                            static_cast<uint32_t>(mTrackInfo.mTrackGuid >> 32));
        ShowPlaying(true);
        break;
    case kControlStopButton:
        SendToPreviewWindow(kCommandStopTrack, mTrackInfo.mCategoryId, 0);
        ShowPlaying(false);
        break;
    case kControlNameButton:
        SetSelected(true, true);
        PostTrackToggled(enabled);
        break;
    }
    return true;
}

void cTSWinProcTrackItem::PostTrackToggled(bool enabled)
{
    if (!mWindow) return;
    PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand, kCommandTrackToggled,
                           enabled ? 1 : 0, GetSlotId());
}

// The window that plays the previews is the user data of the row's parent.
void cTSWinProcTrackItem::SendToPreviewWindow(uint32_t command, uint32_t param2, uint32_t param3)
{
    if (!mWindow) return;
    auto *const parent = As<ifaces::cIGZWin>(mWindow->GetParent());
    if (auto *const target = reinterpret_cast<ifaces::cIGZWin *>(parent->GetUserData())) {
        SendWindowMessageValues(target, WindowMessage::kCommand, static_cast<int32_t>(command),
                                static_cast<int32_t>(param2), param3);
    }
}

// The play button gives way to the stop button while the track can be heard.
void cTSWinProcTrackItem::ShowPlaying(bool playing)
{
    if (playing) {
        WindowOf(mPlayButton)->Hide();
        WindowOf(mStopButton)->SetVisible(1);
    } else {
        WindowOf(mPlayButton)->SetVisible(1);
        WindowOf(mStopButton)->Hide();
    }
}

void cTSWinProcTrackItem::Hide()
{
    if (mWindow.Get() != nullptr) mWindow->Hide();
}

void cTSWinProcTrackItem::Show()
{
    if (mWindow.Get() != nullptr) mWindow->SetVisible(1);
}

void cTSWinProcTrackItem::RefreshLabelCaption(bool useFullWidth)
{
    cRZAutoRefCount<ifaces::cIGZWin> bgWin;
    mWindow->GetChildInterface(kControlBgWin, kWinIid, bgWin.AsPPVoid());
    if (bgWin.Get() == nullptr || mHighlightImage.Get() == nullptr || mNameButton.Get() == nullptr) return;

    const int32_t maxWidth = useFullWidth ? WindowOf(mHighlightImage)->GetWidth() : bgWin->GetWidth();
    cRZString elided(mDisplayName);
    uint32_t fontId = 0;
    mNameButton->GetFontID(&fontId);
    const int32_t maxHeight = bgWin->GetHeight();
    ui_text::ElideText(&elided, fontId, maxWidth, maxHeight, true);
    mNameButton->SetCaption(&elided);
}

void cTSWinProcTrackItem::SetSelected(bool selected, bool updatePreview)
{
    cRZAutoRefCount<ifaces::cIGZWin> bgWin;
    mSelected = selected;
    // Preserved for its real GetChildInterface side effect (original fetches kControlBgWin unconditionally here).
    mWindow->GetChildInterface(kControlBgWin, kWinIid, bgWin.AsPPVoid());
    if (!selected) {
        RefreshLabelCaption(true);
        WindowOf(mSelectedImage)->Hide();
        WindowOf(mPlayButton)->Hide();
        WindowOf(mStopButton)->Hide();
        return;
    }
    WindowOf(mSelectedImage)->SetVisible(1);
    if (updatePreview) {
        RefreshLabelCaption(false);
        ServiceQueryHolder sound;
        sound.QueryWithIdsB();
        ShowPlaying(static_cast<cITSAudioSoundManager *>(sound.mObject)->Query41(mTrackInfo.mCategoryId));
        sound.ReleaseObject();
    }
}

void cTSWinProcTrackItem::SetHighlighted(bool highlighted)
{
    mHighlighted = highlighted;
    if (highlighted) {
        WindowOf(mHighlightImage)->SetVisible(1);
    } else {
        WindowOf(mHighlightImage)->Hide();
    }
}

bool cTSWinProcTrackItem::SetTrackInfo(const cTSTrackInfo *info, uint32_t index, bool hidePlay)
{
    ScopedRef music;
    AcquireAudioMusicManager(&music);
    bool ok = false;
    mTrackInfo = *info;
    if (mWindow.Get() != nullptr) {
        mSlotId = index;
        mIndex = index;
        mDisplayName.Copy(info->mName);
        ok = true;
        RefreshLabelCaption(true);
        if (hidePlay) {
            WindowOf(mEnabledBox)->Hide();
        } else {
            const bool enabled = static_cast<cITSAudioMusicManager *>(music.mObject)
                                     ->IsTrackEnabled(info->mStationGuid, info->mTrackGuid);
            if (enabled) {
                mEnabledBox->SetOn();
            } else {
                mEnabledBox->SetOff();
            }
            mEnabledFlag = enabled ? 1 : 0;
        }
    }
    music.ReleaseObject();
    return ok;
}

void cTSWinProcTrackItem::HideControls()
{
    if (mPlayButton.Get() != nullptr) WindowOf(mPlayButton)->Hide();
    if (mStopButton.Get() != nullptr) WindowOf(mStopButton)->Hide();
    if (mSelectedImage.Get() != nullptr) WindowOf(mSelectedImage)->Hide();
}

cTSTrackInfo *__fastcall cTSTrackInfoAdapters::CopyConstruct(cTSTrackInfo *self, void *, const cTSTrackInfo &other)
{
    return ::new (self) cTSTrackInfo(other);
}
cTSTrackInfo *__fastcall cTSTrackInfoAdapters::Assign(cTSTrackInfo *self, void *, const cTSTrackInfo &other)
{
    return &(*self = other);
}

using Adapters = cTSWinProcTrackItemAdapters;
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
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *, WindowMessage *message)
{
    return self->OnButtonClick(message);
}
void __fastcall Adapters::SetSelected(Face *face, void *, bool selected, bool updatePreview)
{
    static_cast<Self *>(face)->Self::SetSelected(selected, updatePreview);
}
void __fastcall Adapters::SetHighlighted(Face *face, void *, bool highlighted)
{
    static_cast<Self *>(face)->Self::SetHighlighted(highlighted);
}
bool __fastcall Adapters::SetTrackInfo(Face *face, void *, const cTSTrackInfo *info, uint32_t index, bool hidePlay)
{
    return static_cast<Self *>(face)->Self::SetTrackInfo(info, index, hidePlay);
}
void __fastcall Adapters::HideControls(Face *face) { static_cast<Self *>(face)->Self::HideControls(); }
bool __fastcall Adapters::IsSelected(Face *face) { return static_cast<Self *>(face)->Self::IsSelected(); }
