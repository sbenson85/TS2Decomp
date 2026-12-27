// cTSWinProcAlbumShotsThumbnail (src/ui/cTSWinProcAlbumShotsThumbnail.h).
// Built /O1 as the game's (slot bodies hooked to it).
#include "ui/cTSWinProcAlbumShotsThumbnail.h"

#include "gz/cIGZFont.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesE.h"
#include "rz/MiscHelpersB.h"
#include "ui/AlbumPictures.h"
#include "ui/ElideText.h"
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cIGZUIDefaults.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumShotsThumbnail_vftable=??_7cTSWinProcAlbumShotsThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcAlbumShotsThumbnail_face_vftable=??_7cTSWinProcAlbumShotsThumbnail@@6BcITSWinProcAlbumShotsThumbnail@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcAlbumShotsThumbnail_Constructor=??0cTSWinProcAlbumShotsThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcAlbumShotsThumbnail_Destructor=??1cTSWinProcAlbumShotsThumbnail@@UAE@XZ")

using namespace nTSUI;

namespace {

// How the button's tooltip lays the entry's text out.
constexpr int32_t kTooltipWidth = 240;
constexpr int32_t kTooltipHeight = 80;
constexpr int32_t kTooltipLineHeight = 20;

} // namespace

cTSWinProcAlbumShotsThumbnail::cTSWinProcAlbumShotsThumbnail() = default;

cTSWinProcAlbumShotsThumbnail::~cTSWinProcAlbumShotsThumbnail() noexcept = default;

bool cTSWinProcAlbumShotsThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinProcAlbumShotsThumbnail::kIID) {
        *ppv = static_cast<cITSWinProcAlbumShotsThumbnail *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

bool cTSWinProcAlbumShotsThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (mWindow.Get() == nullptr) return true;

    mWindow->GetChildInterface(kControlThumbImage, cIGZWinBitmap::kIID, mThumbImage.AsPPVoid());
    mWindow->GetChildInterface(kControlSelectButton, cIGZWinBtn::kIID, mSelectButton.AsPPVoid());
    mWindow->GetChildInterface(kControlTropicalBadge, cIGZWinBitmap::kIID, mTropicalBadge.AsPPVoid());
    mWindow->GetChildInterface(kControlMountainBadge, cIGZWinBitmap::kIID, mMountainBadge.AsPPVoid());
    mWindow->GetChildInterface(kControlFarEastBadge, cIGZWinBitmap::kIID, mFarEastBadge.AsPPVoid());

    if (mSelectButton.Get() != nullptr) {
        mSelectButton->SetFontID(kSelectButtonFontId);
    }

    cRZAutoRefCount<cIGZWinBitmap> maskBitmap;
    mWindow->GetChildInterfaceRecursive(kControlMask, cIGZWinBitmap::kIID, maskBitmap.AsPPVoid());
    maskBitmap->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    return true;
}

bool cTSWinProcAlbumShotsThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mThumbImage = nullptr;
    mSelectButton = nullptr;
    mMask = nullptr;
    mAlbumEntry = nullptr;
    return true;
}

bool cTSWinProcAlbumShotsThumbnail::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == kCommandButtonClick && OnButtonClick(window, message);
}

bool cTSWinProcAlbumShotsThumbnail::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param2 != kControlSelectButton) return false;
    if (mWindow.Get() != nullptr) {
        PostWindowMessageWords(static_cast<cIGZWin *>(mWindow->GetParent()), 3, kCommandThumbSelected, GetShotIndex(),
                               GetAlbumIndex());
    }
    return true;
}

void cTSWinProcAlbumShotsThumbnail::Hide()
{
    if (mWindow.Get() != nullptr) mWindow->Hide();
}

void cTSWinProcAlbumShotsThumbnail::Show()
{
    if (mWindow.Get() != nullptr) mWindow->SetVisible(1);
}

void cTSWinProcAlbumShotsThumbnail::SetSelected(bool selected)
{
    mSelected = selected;
    if (mSelectButton.Get() != nullptr) {
        if (selected) {
            mSelectButton->SetOn();
        } else {
            mSelectButton->SetOff();
        }
    }
}

void cTSWinProcAlbumShotsThumbnail::SetAlbumEntry(cIAlbumEntry *entry)
{
    mAlbumEntry = entry;
    ShowEntry();
}

void cTSWinProcAlbumShotsThumbnail::ShowEntry()
{
    if (!mAlbumEntry) {
        if (mWindow) mWindow->Hide();
        return;
    }
    if (mSelectButton) {
        cRZString text(*mAlbumEntry->GetText());
        const cRZAutoRefCount<cIGZFont> font(
            static_cast<cIGZUIDefaults *>(GetCachedServiceObjectB())->GetFont(kSelectButtonFontId));
        ui_text::ElideText(&text, kSelectButtonFontId, kTooltipWidth, kTooltipHeight, true);
        cGZRect measured;
        if (!font->FitRect(text.ToChar(), text.Strlen(), &measured, 0, kTooltipWidth, kTooltipHeight))
            ui_text::ElideText(&text, kSelectButtonFontId, kTooltipWidth, kTooltipLineHeight, true);
        mSelectButton->SetTooltip(&text);
    }

    cRZString name(*mAlbumEntry->GetThumbnailFilename());
    if (name.IsEmpty()) {
        mWindow->Hide();
        return;
    }
    if (!album::AlbumManager()) return;
    const auto picture = album::LoadedPicture(album::Joined(*CurrentAlbumDirectory(), name));
    if (!picture) return;
    album::ShowPicture(mThumbImage.Get(), picture.Get(), mMask.Get());
    const album::KindBadges badges{mTropicalBadge.Get(), mMountainBadge.Get(), mFarEastBadge.Get()};
    badges.Show(album::SplitOff(name, album::kThumbnailPrefix));
    mWindow->SetVisible(1);
}

using Adapters = cTSWinProcAlbumShotsThumbnailAdapters;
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
void __fastcall Adapters::SetSelected(Face *face, void *, bool selected)
{
    static_cast<Self *>(face)->Self::SetSelected(selected);
}
void __fastcall Adapters::SetAlbumEntry(Face *face, void *, cIAlbumEntry *entry)
{
    static_cast<Self *>(face)->Self::SetAlbumEntry(entry);
}
void __fastcall Adapters::ShowEntry(Self *self, void *) { self->ShowEntry(); }
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->OnButtonClick(window, message);
}
