// cTSWinProcClothingTryOnThumbnail (src/ui/cTSWinProcClothingTryOnThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcClothingTryOnThumbnail.h"

#include "app/AppServices2.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "misc/UtilitiesE.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ui/ClothingDialogShared.h"
#include "ui/SkinThumbnail.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUICASComponent.h" // ProductBadgeImage
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingTryOnThumbnail_vftable=??_7cTSWinProcClothingTryOnThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcClothingTryOnThumbnail_face_vftable=??_7cTSWinProcClothingTryOnThumbnail@@6BcITSWinProcClothingTryOnThumbnail@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingTryOnThumbnail_Constructor=??0cTSWinProcClothingTryOnThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcClothingTryOnThumbnail_Destructor=??1cTSWinProcClothingTryOnThumbnail@@UAE@XZ")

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

cTSWinProcClothingTryOnThumbnail::cTSWinProcClothingTryOnThumbnail() {}

cTSWinProcClothingTryOnThumbnail::~cTSWinProcClothingTryOnThumbnail() noexcept {}

bool cTSWinProcClothingTryOnThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcClothingTryOnThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcClothingTryOnThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcClothingTryOnThumbnail::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPictureWindow, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kButtonWindow, cIGZWinBtn::kIID, mButton.AsPPVoid());
    return true;
}

bool cTSWinProcClothingTryOnThumbnail::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mButton = nullptr;
    mOwner = nullptr;
    return true;
}

bool cTSWinProcClothingTryOnThumbnail::OnCommand(Window *, WindowMessage *message)
{
    if (message->param1 != kCommandButtonClick) return false;
    if (message->param2 == kButtonWindow) {
        SetSelected(message->param3 == 1);
        PostWindowMessageWords(static_cast<cIGZWin *>(mWindow->GetParent()), WindowMessage::kCommand,
                               kCommandThumbnailClick, mIndex, message->param3);
    }
    return true;
}

void cTSWinProcClothingTryOnThumbnail::SetKey(const cGZPersistResourceKey *key)
{
    mKey = *key;
    if (!mWindow) return;
    mWindow->SetFlag(kWinFlagVisible, 1);
    Refresh();
}

void cTSWinProcClothingTryOnThumbnail::SetSelected(bool selected)
{
    if (!mButton || mButton->IsOn() == selected) return;
    if (selected) {
        SetEnabled(true);
        mButton->SetOn();
    } else {
        mButton->SetOff();
    }
}

bool cTSWinProcClothingTryOnThumbnail::IsSelected() { return mButton && mButton->IsOn(); }

void cTSWinProcClothingTryOnThumbnail::SetEnabled(bool enabled)
{
    if (mButton) reinterpret_cast<Window *>(mButton->GetWindow())->SetFlag(kWinFlagEnabled, enabled);
}

void cTSWinProcClothingTryOnThumbnail::Refresh()
{
    if (!mWindow || mOwner == nullptr) return;
    clothing::SkinEntryRef skin;
    if (!clothing::LoadSkin(mKey, skin) || !mPicture) return;
    SetChildFlagNotify(mWindow.Get(), kOwnedWindow, mOwner->IsOwned(&mKey), 0);
    // DEVIATION(dead-call): 0x6d4ab9 also holds the UI service manager's third service meanwhile, and asks it nothing.
    BufferRef picture;
    GetSkinThumbnail(&mKey, cIGZBuffer::kIid, picture.AsPPVoid());
    if (const std::optional<bool> showName = DebugTryOnClothing()) {
        const cRZString name(*showName ? skin->GetSkinEntryBase()->GetName() : "");
        mButton->SetTooltip(&name);
    }
    ShowProduct(skin->GetSkinEntryBase()->GetProduct());
    ShowPicture(picture.Get());
}

// The star of custom content, or the badge of the expansion the skin came with.
void cTSWinProcClothingTryOnThumbnail::ShowProduct(uint16_t product)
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

void cTSWinProcClothingTryOnThumbnail::ShowPicture(cIGZBuffer *picture)
{
    if (picture == nullptr) {
        WindowOf(mPicture.Get())->Hide();
        return;
    }
    Window *window = WindowOf(mPicture.Get());
    BufferRef fitted;
    ui_image::FitBuffer(picture, window->GetWidth(), window->GetHeight(), cIGZBuffer::kIid, fitted.AsPPVoid());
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

std::optional<bool> DebugTryOnClothing()
{
    if (!TSGlobals()->TestingCheatsEnabled()) return std::nullopt;
    ScopedRef settings;
    as2::AcquireTestingService(settings);
    cIGZPropertySetString *const options =
        static_cast<cIGZPropertyManagerString *>(settings.mObject)->GetPropertySet();
    const GZServiceString key("debugTryOnClothing");
    std::optional<bool> answer;
    if (options->HasProperty(&key)) {
        gz::AnyBoolean value(false);
        options->GetPropertyValue(&key, &value);
        answer = value.mValue != 0;
    }
    settings.ReleaseObject();
    return answer;
}
