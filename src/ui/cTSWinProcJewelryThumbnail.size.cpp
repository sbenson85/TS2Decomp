// cTSWinProcJewelryThumbnail (src/ui/cTSWinProcJewelryThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcJewelryThumbnail.h"

#include "cas/AgeBits.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "misc/UtilitiesE.h"
#include "ui/ClothingDialogShared.h"
#include "ui/OverlayThumbnail.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUICASComponent.h" // ProductBadgeImage
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJewelryThumbnail_vftable=??_7cTSWinProcJewelryThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcJewelryThumbnail_face_vftable=??_7cTSWinProcJewelryThumbnail@@6BcITSWinProcJewelryThumbnail@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcJewelryThumbnail_Constructor=??0cTSWinProcJewelryThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcJewelryThumbnail_Destructor=??1cTSWinProcJewelryThumbnail@@UAE@XZ")

using Window = ifaces::cIGZWin;
using OverlayRef = cRZAutoRefCount<nTSCASCore::cITSMeshOverlayEntry>;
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

cTSWinProcJewelryThumbnail::cTSWinProcJewelryThumbnail() {}

cTSWinProcJewelryThumbnail::~cTSWinProcJewelryThumbnail() noexcept {}

bool cTSWinProcJewelryThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcJewelryThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcJewelryThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcJewelryThumbnail::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPictureWindow, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kButtonWindow, cIGZWinBtn::kIID, mButton.AsPPVoid());
    return true;
}

bool cTSWinProcJewelryThumbnail::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mButton = nullptr;
    mOwner = nullptr;
    return true;
}

bool cTSWinProcJewelryThumbnail::OnCommand(Window *, WindowMessage *message)
{
    if (message->param1 != kCommandButtonClick) return false;
    if (message->param2 == kButtonWindow) {
        SetSelected(message->param3 == 1);
        PostWindowMessageWords(static_cast<cIGZWin *>(mWindow->GetParent()), WindowMessage::kCommand,
                               kCommandThumbnailClick, mIndex, message->param3);
    }
    return true;
}

void cTSWinProcJewelryThumbnail::SetKey(const cGZPersistResourceKey *key)
{
    mKey = *key;
    if (!mWindow) return;
    mWindow->SetFlag(kWinFlagVisible, 1);
    Refresh();
}

void cTSWinProcJewelryThumbnail::SetSelected(bool selected)
{
    if (!mButton || mButton->IsOn() == selected) return;
    if (selected) {
        SetEnabled(true);
        mButton->SetOn();
    } else {
        mButton->SetOff();
    }
}

bool cTSWinProcJewelryThumbnail::IsSelected() { return mButton && mButton->IsOn(); }

void cTSWinProcJewelryThumbnail::SetEnabled(bool enabled)
{
    if (mButton) reinterpret_cast<Window *>(mButton->GetWindow())->SetFlag(kWinFlagEnabled, enabled);
}

void cTSWinProcJewelryThumbnail::Refresh()
{
    if (!mWindow) return;
    OverlayRef overlay;
    if (!clothing::SkinCatalog()->ApplyEntry(clothing::AsSkinKey(&mKey), nTSCASCore::cITSMeshOverlayEntry::kInterfaceId,
                                             overlay.AsPPVoid())) {
        return;
    }
    if (mButton && mOwner != nullptr) ShowPurchaseState();
    if (!mPicture) return;
    nTSCASCore::cITSSkinEntryBase *entry = overlay->GetSkinEntryBase();
    ShowProduct(entry->GetProduct());
    ShowPicture(AgeFlagsToCode(entry->GetAge()), GenderFlagsToCode(entry->GetGender()));
}

void cTSWinProcJewelryThumbnail::ShowPurchaseState()
{
    const cRZString price(*UIMakeMoneyString(mOwner->GetUnitPrice()));
    mButton->SetTooltip(&price);
    const bool inCart = mOwner->IsInCart(&mKey);
    const bool owned = mOwner->IsOwned(&mKey);
    SetChildFlagNotify(mWindow.Get(), kInCartWindow, inCart, 0);
    SetChildFlagNotify(mWindow.Get(), kOwnedWindow, owned, 0);
}

// The star of custom content, or the badge of the expansion the overlay came with.
void cTSWinProcJewelryThumbnail::ShowProduct(uint16_t product)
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

void cTSWinProcJewelryThumbnail::ShowPicture(uint32_t age, uint32_t gender)
{
    BufferRef picture;
    if (!GetOverlayThumbnail(&mKey, age, gender, 0, cIGZBuffer::kIid, picture.AsPPVoid())) {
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

using Adapters = cTSWinProcJewelryThumbnailAdapters;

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
