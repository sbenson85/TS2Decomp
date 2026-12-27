// cTSWinProcLotThumbnail (src/ui/cTSWinProcLotThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcLotThumbnail.h"

#include "game/vtable.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "misc/UtilitiesD.h"
#include "rz/cRZString.h"
#include "ts/cTSFamily.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUICASComponent.h" // ProductBadgeImage
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"

#pragma comment(linker, "/alternatename:_cTSWinProcLotThumbnail_Constructor=??0cTSWinProcLotThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcLotThumbnail_Destructor=??1cTSWinProcLotThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotThumbnail_vftable=??_7cTSWinProcLotThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotThumbnail_face_vftable=??_7cTSWinProcLotThumbnail@@6BcITSWinProcLotThumbnail@@@")

namespace {

constexpr uint32_t kBadgeImageGroup = 0x499db772;
constexpr uint16_t kNoPack = 0xffff; // none, or several (cITSLotCatalogEntry::SetSortRank)
constexpr uint16_t kFirstPackWithBadge = 7;

cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

} // namespace

cTSWinProcLotThumbnail::cTSWinProcLotThumbnail() {}

cTSWinProcLotThumbnail::~cTSWinProcLotThumbnail() noexcept {}

bool cTSWinProcLotThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcLotThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcLotThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcLotThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kFrame, cIGZWinBitmap::kIID, mFrame.AsPPVoid());
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    if (mFrame) mFrame->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    const nhood_ui::UIServicesRef services;
    if (services.Get()) mThumbnails = As<cITSUIThumbnailService>(services.Get()->GetService3());
    return true;
}

bool cTSWinProcLotThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mButton = nullptr;
    mFrame = nullptr;
    mMask = nullptr;
    mThumbnails = nullptr;
    mLot = nullptr;
    return true;
}

bool cTSWinProcLotThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (static_cast<uint32_t>(message->param1) != kButtonClicked || message->param2 != kButton) return false;
    // The window's user data is the window to tell.
    if (mWindow && mWindow->GetUserData()) {
        SendWindowMessageValues(reinterpret_cast<ifaces::cIGZWin *>(mWindow->GetUserData()), WindowMessage::kCommand,
                                kLotClicked, mIndex, mWindow->GetID());
    }
    return true;
}

void cTSWinProcLotThumbnail::SetSelected(bool selected)
{
    mSelected = selected;
    if (mWindow) FindChildAndSetEnabled(mWindow.Get(), kButton, selected);
}

void cTSWinProcLotThumbnail::Update()
{
    if (!mLot || !mWindow) return;
    if (mButton) ShowTooltip();
    if (mPicture) ShowPicture();
}

void cTSWinProcLotThumbnail::ShowTooltip()
{
    cITSFamily *const family = mLot->GetFamily();
    if (!family) {
        mButton->SetTooltip(mLot->GetName());
        return;
    }
    cRZString tooltip;
    tooltip.Sprintf("%s|%s", family->GetName()->ToChar(), mLot->GetName()->ToChar());
    mButton->SetTooltip(&tooltip);
}

void cTSWinProcLotThumbnail::ShowPicture()
{
    auto *const thumbnail = static_cast<cIGZBuffer *>(mLot->GetThumbnail());
    if (!thumbnail) {
        WindowOf(mPicture.Get())->Hide();
        return;
    }
    cIGZWin *const window = WindowOf(mPicture.Get());
    cRZAutoRefCount<cIGZBuffer> scaled;
    if (!ui_image::ScaleBuffer(thumbnail, window->GetWidth(), window->GetHeight(), cIGZBuffer::kIid, scaled.AsPPVoid(),
                               false)) {
        return;
    }
    if (mMask) ui_image::ApplyAlphaMask(mMask.Get(), scaled.Get());
    mPicture->SetImage(As<cIGZLegacyImage>(scaled.Get()));
    ShowBadges();
    WindowOf(mPicture.Get())->Invalidate();
    WindowOf(mPicture.Get())->SetVisible(true);
}

void cTSWinProcLotThumbnail::ShowBadges()
{
    if (!mWindow) return;
    const uint16_t pack = mLot ? mLot->GetSortRank() : kNoPack;
    SetChildFlagNotify(As<ifaces::cIGZWin>(mWindow.Get()), kCustomContentBadge, false, 0);
    const bool needsPack = pack != kNoPack && pack > 1;
    SetChildFlagNotify(As<ifaces::cIGZWin>(mWindow.Get()), kPackBadge, needsPack, 0);
    if (!needsPack) return;
    cRZAutoRefCount<cIGZWinBitmap> badge;
    mWindow->GetChildInterface(kPackBadge, cIGZWinBitmap::kIID, badge.AsPPVoid());
    if (!badge) return;
    cRZAutoRefCount<cIGZBuffer> image;
    if (pack >= kFirstPackWithBadge &&
        ui_image::LoadUIImageResource(nTSUICAS::ProductBadgeImage(pack), cIGZBuffer::kIid, image.AsPPVoid(),
                                      kBadgeImageGroup)) {
        badge->SetImage(As<cIGZLegacyImage>(image.Get()));
    } else {
        WindowOf(badge.Get())->SetVisible(false);
    }
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcLotThumbnailAdapters;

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
void __fastcall Adapters::Update(Face *face) { static_cast<Self *>(face)->Self::Update(); }
