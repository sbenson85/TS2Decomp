// cTSWinProcCatalogThumbnail (src/ui/cTSWinProcCatalogThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcCatalogThumbnail.h"

#include "game/vtable.h"
#include "gz/cRZKeyboard.h"
#include "ifaces/cITSFamily.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/TSNeighborhoodHelpers.h" // PriceForLotBusiness
#include "ts/cITSCatalogProduct.h"    // cIProductMaterial
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ui/BoolSettings.h"
#include "ui/CatalogProducts.h"
#include "ui/RewardsCatalogParts.h" // LoadMask
#include "ui/UIImageGray.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSUIPaintingService.h" // ApplyAlphaMask
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#pragma comment(linker, "/alternatename:_cTSWinProcCatalogThumbnail_Constructor=??0cTSWinProcCatalogThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCatalogThumbnail_vftable=??_7cTSWinProcCatalogThumbnail@@6B@")

namespace {

// The router's commands for the mouse (cTSUIKeyboardAndMouseRouter::FilterMessage); param2 is the window's id.
constexpr int32_t kMouseEntered = 0x1000;
constexpr int32_t kMouseLeft = 0x2000;
constexpr int32_t kButtonClicked = 0x287259f0; // the button's own command; param2 is its id
constexpr uint32_t kControlKey = 0x11; // VK_CONTROL

constexpr uint32_t kFourImageButton = 3; // cIGZWinBtn::SetType
constexpr uint32_t kFrameCount = 4;

// The weights of the colours in the gray of a product that can't be had.
constexpr float kRedWeight = 0.3f;
constexpr float kGreenWeight = 0.6f;
constexpr float kBlueWeight = 0.1f;

// What the tooltip says instead of a price for what a business can't buy.
constexpr uint16_t kTextTable = 0x91;
constexpr uint16_t kNotForSaleText = 0x1f;
constexpr uint32_t kTextGroup = 0x7f606c7a;

cIGZWin *WindowOf(const cRZAutoRefCount<cIGZWinBitmap> &bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

void Show(const cRZAutoRefCount<cIGZWinBitmap> &bitmap)
{
    if (bitmap) WindowOf(bitmap)->SetVisible(1);
}

void Hide(const cRZAutoRefCount<cIGZWinBitmap> &bitmap)
{
    if (bitmap) WindowOf(bitmap)->Hide();
}

} // namespace

cTSWinProcCatalogThumbnail::cTSWinProcCatalogThumbnail() {}

cTSWinProcCatalogThumbnail::~cTSWinProcCatalogThumbnail() noexcept {}

bool cTSWinProcCatalogThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcCatalogThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcGridThumbnail::OnGenMessage5(window, message) || !mWindow) return false;
    mWindow->GetChildInterface(kFrame, cIGZWinBitmap::kIID, mFrame.AsPPVoid());
    mWindow->GetChildInterface(kBusinessFrame, cIGZWinBitmap::kIID, mBusinessFrame.AsPPVoid());
    mWindow->GetChildInterface(kNotForSaleFrame, cIGZWinBitmap::kIID, mNotForSaleFrame.AsPPVoid());
    mWindow->GetChildInterface(kSortsFirstMark, cIGZWin::kIid, mSortsFirstMark.AsPPVoid());
    if (mButton) {
        mButton->SetType(kFourImageButton);
        mButton->SetStyle(cIGZWinBtn::kStyleToggleOnPress, 1);
        const cRZAutoRefCount<cTSUIKeyboardAndMouseRouter> router(new cTSUIKeyboardAndMouseRouter);
        router->mTarget = As<cIGZMessageTarget>(mWindow.Get());
        router->Attach(As<ifaces::cIGZWin>(mButton->GetWindow()));
    }
    if (cITSUIServiceManager *const services = GetUIServiceManager())
        mThumbnails = static_cast<cITSUIThumbnailService *>(services->GetService3());
    return true;
}

bool cTSWinProcCatalogThumbnail::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mProduct = nullptr;
    mThumbnails = nullptr;
    mFrame = nullptr;
    mBusinessFrame = nullptr;
    mNotForSaleFrame = nullptr;
    mSortsFirstMark = nullptr;
    return cTSWinProcGridThumbnail::OnGenMessage6(window, message);
}

bool cTSWinProcCatalogThumbnail::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    const bool isForButton = static_cast<uint32_t>(message->param2) == GetButtonId();
    switch (message->param1) {
    case kMouseEntered:
        if (isForButton) OnMouseEntered();
        return true;
    case kMouseLeft:
        if (isForButton) OnMouseLeft();
        return true;
    case kButtonClicked:
        // With the control key held down the picture is made anew.
        if (isForButton && cRZKeyboard::AsyncKeyDown(kControlKey) && mProduct && mThumbnails &&
            mThumbnails->RemoveProductThumbnail(As<cIProductMaterial>(mProduct.Get())))
            ShowPicture();
        break;
    default:
        break;
    }
    return cTSWinProcGridThumbnail::OnCommand(window, message);
}

// ---- the product -----------------------------------------------------------------------------------------------------

bool cTSWinProcCatalogThumbnail::SetProduct(cITSProduct *product, uint32_t index, bool available)
{
    mProduct = product;
    if (!mWindow || !mProduct) return false;
    mIsAvailable = available;
    mUsesBusinessPrice = UsesBusinessPrices();
    mIsNotForSale = mUsesBusinessPrice && !IsForSaleToBusinesses(product);
    mItemIndex = index;
    ShowPicture();
    if (static_cast<int32_t>(product->GetPrice()) >= 0 && mButton) ShowPrice();
    if (mSortsFirstMark) {
        if (product->SortsFirst()) mSortsFirstMark->SetVisible(1);
        else mSortsFirstMark->Hide();
    }
    UpdateAffordable();
    return true;
}

void cTSWinProcCatalogThumbnail::Clear()
{
    mProduct = nullptr;
    mItemIndex = kNoItem;
}

void cTSWinProcCatalogThumbnail::ShowPicture()
{
    if (!mWindow || !mProduct || !mPicture || !mThumbnails) return;
    cRZAutoRefCount<cIGZBuffer> picture;
    if (mThumbnails->GetScaledProductThumbnail(As<cIProductMaterial>(mProduct.Get()), WindowOf(mPicture)->GetWidth(),
                                               WindowOf(mPicture)->GetHeight(), cIGZBuffer::kIid, picture.AsPPVoid(),
                                               true)) {
        if ((mUsesBusinessPrice && mIsNotForSale) || !mIsAvailable)
            ui_image::ConvertToGray(picture.Get(), kRedWeight, kGreenWeight, kBlueWeight);
        if (!mIsAvailable) {
            rewards_catalog::LoadMask(As<cIGZWin>(mWindow.Get()), kUnavailableMask, mUnavailableMask);
            if (mUnavailableMask) ui_image::ApplyAlphaMask(mUnavailableMask.Get(), picture.Get());
        }
        mPicture->SetImage(As<cIGZLegacyImage>(picture.Get()));
        WindowOf(mPicture)->SetVisible(1);
        WindowOf(mPicture)->Invalidate();
        if (mButton) mButton->SetCaption(cRZString().AsInterface());
    } else {
        WindowOf(mPicture)->Hide();
        if (mButton) mButton->SetCaption(cRZString("No Pic").AsInterface());
    }
}

// The price as the family would pay it, in the button's tooltip; after the product's key text for who looks for it.
void cTSWinProcCatalogThumbnail::ShowPrice()
{
    auto price = static_cast<int32_t>(mProduct->GetPrice());
    if (mUsesBusinessPrice) price = PriceForLotBusiness(price);
    if (auto *const state = As<cITSGameStateController>(TSGlobals()->GetGameStateController())) {
        if (ifaces::cITSFamily *const family = state->GetActiveFamily()) price = family->ScaleByLotModifiers(price);
    }
    cRZString text(*UIMakeMoneyString(price));
    if (mIsNotForSale) text = vacation_ui::TableText(kTextTable, kNotForSaleText, kTextGroup).ToChar();

    ScopedRef service;
    AcquireSettingsService(&service);
    if (auto *const settings = static_cast<cIGZPropertySetString *>(service.mObject)) {
        gz::AnyBoolean showsKeyText(false);
        const GZServiceString key("showCatalogID");
        if (settings->GetPropertyValue(&key, &showsKeyText) && showsKeyText.mValue != 0) {
            cRZString withKeyText;
            withKeyText.Sprintf("%s (%s)", mProduct->GetKeyText(), text.ToChar());
            mButton->SetTooltip(withKeyText.AsInterface());
        } else {
            mButton->SetTooltip(text.AsInterface());
        }
    }
    service.ReleaseObject();
}

// ---- the frame -------------------------------------------------------------------------------------------------------

void cTSWinProcCatalogThumbnail::UpdateAffordable()
{
    mIsAffordable = CanAfford(mProduct.Get(), mUsesBusinessPrice);
    if (mIsAffordable) SetSelected(mIsSelected);
    else ShowFrame(ThumbnailFrame::Unaffordable);
}

void cTSWinProcCatalogThumbnail::SetSelected(bool selected)
{
    mIsSelected = selected;
    if (mIsAffordable) ShowFrame(selected ? ThumbnailFrame::Selected : ThumbnailFrame::Normal);
    if (!mButton) return;
    if (mIsSelected) mButton->SetOn();
    else mButton->SetOff();
}

void cTSWinProcCatalogThumbnail::SetUnderMouse(bool under)
{
    if (mIsAffordable) ShowFrame(under ? ThumbnailFrame::UnderMouse : ThumbnailFrame::Normal);
}

void cTSWinProcCatalogThumbnail::OnMouseEntered()
{
    if (!mButton || !mButton->IsChecked()) SetUnderMouse(true);
}

void cTSWinProcCatalogThumbnail::OnMouseLeft()
{
    if (!mButton || !mButton->IsChecked()) SetUnderMouse(false);
}

void cTSWinProcCatalogThumbnail::ShowFrame(ThumbnailFrame frame)
{
    if (mIsNotForSale) {
        Show(mNotForSaleFrame);
        Hide(mBusinessFrame);
        Hide(mFrame);
        return;
    }
    Hide(mNotForSaleFrame);
    if (frame != ThumbnailFrame::Unaffordable && mUsesBusinessPrice) {
        Show(mBusinessFrame);
        Hide(mFrame);
        return;
    }
    Hide(mBusinessFrame);
    if (!mFrame) return;
    cRZAutoRefCount<cIGZBuffer> image;
    if (mFrame->GetImage(cIGZBuffer::kIid, image.AsPPVoid())) {
        const auto width = static_cast<int32_t>(image->GetWidth() / kFrameCount);
        const auto height = static_cast<int32_t>(image->GetHeight());
        const int32_t left = width * static_cast<int32_t>(frame);
        const int32_t rect[4] = {left, 0, left + width, height};
        mFrame->SetImageRect(rect);
        WindowOf(mFrame)->Invalidate();
    }
    WindowOf(mFrame)->SetVisible(1);
}

// ---- The game's RVA --------------------------------------------------------------------------------------------------

bool __fastcall cTSWinProcCatalogThumbnailAdapters::SetProduct(cTSWinProcCatalogThumbnail *self, void *,
                                                               cITSProduct *product, uint32_t index, bool available)
{
    return self->SetProduct(product, index, available);
}
