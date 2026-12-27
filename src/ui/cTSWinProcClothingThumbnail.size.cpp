// cTSWinProcClothingThumbnail (src/ui/cTSWinProcClothingThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcClothingThumbnail.h"

#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "misc/UtilitiesE.h"
#include "ui/ClothingDialogShared.h"
#include "ui/SkinThumbnail.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUICASComponent.h" // ProductBadgeImage
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingThumbnail_vftable=??_7cTSWinProcClothingThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingThumbnail_face_vftable=??_7cTSWinProcClothingThumbnail@@6BcITSWinProcClothingThumbnail@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingThumbnail_Constructor=??0cTSWinProcClothingThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingThumbnail_Destructor=??1cTSWinProcClothingThumbnail@@UAE@XZ")

using Window = ifaces::cIGZWin;
using BitmapRef = cRZAutoRefCount<cIGZWinBitmap>;
using BufferRef = cRZAutoRefCount<cIGZBuffer>;

namespace {

constexpr uint32_t kWinFlagVisible = 1;
constexpr uint32_t kWinFlagEnabled = 2;

constexpr uint16_t kCustomContent = 0;
constexpr uint16_t kBaseGame = 1;
constexpr uint16_t kNoProduct = 0xffff;

Window *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<Window *>(bitmap->GetWindow()); }

void SetImage(cIGZWinBitmap *bitmap, cIGZBuffer *image)
{
    bitmap->SetImage(reinterpret_cast<cIGZLegacyImage *>(image));
}

} // namespace

cTSWinProcClothingThumbnail::cTSWinProcClothingThumbnail() {}

cTSWinProcClothingThumbnail::~cTSWinProcClothingThumbnail() noexcept {}

bool cTSWinProcClothingThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcClothingThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcClothingThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcClothingThumbnail::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPictureWindow, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kButtonWindow, cIGZWinBtn::kIID, mButton.AsPPVoid());
    return true;
}

bool cTSWinProcClothingThumbnail::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mButton = nullptr;
    mOwner = nullptr;
    return true;
}

bool cTSWinProcClothingThumbnail::OnCommand(Window *, WindowMessage *message)
{
    if (message->param1 != kCommandButtonClick) return false;
    if (message->param2 == kButtonWindow) {
        SetSelected(message->param3 == 1);
        PostWindowMessageWords(static_cast<cIGZWin *>(mWindow->GetParent()), WindowMessage::kCommand,
                               kCommandThumbnailClick, mIndex, message->param3);
    }
    return true;
}

void cTSWinProcClothingThumbnail::SetKey(const cGZPersistResourceKey *key)
{
    mKey = *key;
    if (!mWindow) return;
    mWindow->SetFlag(kWinFlagVisible, 1);
    Refresh();
}

void cTSWinProcClothingThumbnail::SetSelected(bool selected)
{
    if (!mButton || mButton->IsOn() == selected) return;
    if (selected) {
        SetEnabled(true);
        mButton->SetOn();
    } else {
        mButton->SetOff();
    }
}

bool cTSWinProcClothingThumbnail::IsSelected() { return mButton && mButton->IsOn(); }

void cTSWinProcClothingThumbnail::SetEnabled(bool enabled)
{
    if (mButton) reinterpret_cast<Window *>(mButton->GetWindow())->SetFlag(kWinFlagEnabled, enabled);
}

void cTSWinProcClothingThumbnail::Refresh()
{
    if (!mWindow) return;
    clothing::SkinEntryRef skin;
    if (!clothing::FindSkin(mKey, skin)) return;
    if (mButton && mOwner != nullptr) ShowPurchaseState();
    if (!mPicture) return;
    ShowProduct(skin->GetSkinEntryBase()->GetProduct());
    ShowPicture();
}

void cTSWinProcClothingThumbnail::ShowPurchaseState()
{
    const cRZString price(*UIMakeMoneyString(mOwner->GetPrice()));
    mButton->SetTooltip(&price);
    const bool inCart = mOwner->IsInCart(&mKey);
    const bool owned = mOwner->IsOwned(&mKey);
    SetChildFlagNotify(mWindow.Get(), kInCartWindow, inCart, 0);
    SetChildFlagNotify(mWindow.Get(), kOwnedWindow, owned, 0);
}

// The star of custom content, or the badge of the expansion the skin came with.
void cTSWinProcClothingThumbnail::ShowProduct(uint16_t product)
{
    SetChildFlagNotify(mWindow.Get(), kCustomContentWindow, product == kCustomContent, 0);
    const bool hasBadge = product != kNoProduct && product > kBaseGame;
    SetChildFlagNotify(mWindow.Get(), kProductBadgeWindow, hasBadge, 0);
    if (!hasBadge) return;
    BitmapRef badge;
    mWindow->GetChildInterface(kProductBadgeWindow, cIGZWinBitmap::kIID, badge.AsPPVoid());
    if (!badge) return;
    BufferRef image;
    if (ui_image::LoadUIImageResource(nTSUICAS::ProductBadgeImage(product), cIGZBuffer::kIid, image.AsPPVoid(),
                                      clothing::kUIImageGroup)) {
        SetImage(badge.Get(), image.Get());
    } else {
        WindowOf(badge.Get())->SetVisible(0);
    }
}

void cTSWinProcClothingThumbnail::ShowPicture()
{
    BufferRef picture;
    if (!GetSkinThumbnail(&mKey, cIGZBuffer::kIid, picture.AsPPVoid())) {
        WindowOf(mPicture.Get())->Hide();
        return;
    }
    Window *window = WindowOf(mPicture.Get());
    BufferRef fitted;
    ui_image::FitBuffer(picture.Get(), window->GetWidth(), window->GetHeight(), cIGZBuffer::kIid, fitted.AsPPVoid());
    BitmapRef frame;
    mWindow->GetChildInterface(kFrameWindow, cIGZWinBitmap::kIID, frame.AsPPVoid());
    if (frame) {
        BufferRef mask;
        frame->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());
        ui_image::ApplyAlphaMask(mask.Get(), fitted.Get());
    }
    SetImage(mPicture.Get(), fitted.Get());
    window->SetNeedsRedraw();
    window->SetVisible(1);
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcClothingThumbnailAdapters;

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
void __fastcall Adapters::Refresh(Face *face) { static_cast<Self *>(face)->Self::Refresh(); }
