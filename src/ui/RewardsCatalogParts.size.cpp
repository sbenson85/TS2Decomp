// What the two rewards catalogs share (src/ui/RewardsCatalogParts.h). Built /O1 as the game's.
#include "ui/RewardsCatalogParts.h"

#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSCustomContentSupportProducts.h" // cIObjectProduct
#include "ts/cTSObjectSelector.h"
#include "ui/ObjectPicture.h" // GetThumbnailService
#include "ui/RewardProducts.h"
#include "ui/UIImageGray.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h" // ApplyAlphaMask
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcInventory.h" // kCommandItemSelected

namespace rewards_catalog {

namespace {

constexpr uint32_t kDescriptionScript = 0x49064815;
constexpr uint32_t kDescriptionDelay = 500; // milliseconds

// The weights of the colours in the gray of a reward that can't be had.
constexpr float kRedWeight = 0.3f;
constexpr float kGreenWeight = 0.6f;
constexpr float kBlueWeight = 0.1f;

} // namespace

void LoadMask(cIGZWin *window, uint32_t control, cRZAutoRefCount<cIGZBuffer> &mask)
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (window->GetChildInterface(control, cIGZWinBitmap::kIID, bitmap.AsPPVoid()))
        bitmap->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());
}

void ShowProductPicture(cIGZWinBitmap *control, cITSProduct *product, bool available, cIGZBuffer *availableMask,
                        cIGZBuffer *unavailableMask)
{
    auto *const window = static_cast<cIGZWin *>(control->GetWindow());
    cRZAutoRefCount<cIGZBuffer> picture;
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (thumbnails && thumbnails->GetScaledProductThumbnail(As<cIProductMaterial>(product), window->GetWidth(),
                                                            window->GetHeight(), cIGZBuffer::kIid, picture.AsPPVoid(),
                                                            true)) {
        if (!available) ui_image::ConvertToGray(picture.Get(), kRedWeight, kGreenWeight, kBlueWeight);
        ui_image::ApplyAlphaMask(available ? availableMask : unavailableMask, picture.Get());
    }
    if (picture) {
        window->SetVisible(1);
        control->SetImage(As<cIGZLegacyImage>(picture.Get()));
    } else {
        window->Hide();
    }
}

void LoadProducts(ProductList &products, bool(__cdecl *isListed)(cITSProduct *))
{
    if (!products.empty() || !TSGlobals()) return;
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    if (!catalog) return;
    const auto count = static_cast<int32_t>(catalog->GetObjectCount());
    for (int32_t i = 0; i < count; ++i) {
        auto *const object = static_cast<cIObjectProduct *>(catalog->GetObjectAt(i));
        // cIContentProduct is the same face of the product as cITSProduct.
        auto *const product = As<cITSProduct>(static_cast<cIContentProduct *>(object));
        if (isListed(product)) products.emplace_back(product);
    }
}

// Inlined in both catalogs' ShowItem (0x66b209, 0x66afbc).
void ShowDescription(cTSWinProcGrid &grid, DescriptionRef &description, cITSProduct *product, bool available,
                     uint32_t cell)
{
    if (!description) {
        description = new cTSWinProcProductDescriptionPopup(kDescriptionScript);
        if (!description->GetPopup()->LoadWindow()) description = nullptr;
    }
    if (!description) return;
    cITSWinProcPopup *const popup = description->GetPopup();
    ifaces::cIGZWin *const header = grid.mHeaderWin[grid.mExpanded].Get();
    ifaces::cIGZWin *const items = grid.mThumbArea[grid.mExpanded].Get();
    if (header && items) {
        const int32_t left = items->GetScreenAreaPtr()[0];
        const auto width = static_cast<uint32_t>(items->GetWidth());
        popup->SetAnchorPosition(left, header->GetScreenAreaPtr()[3], width);
    }
    popup->SetAvoidRect(grid.mWindow->GetScreenAreaPtr());
    description->SetProduct(product, available);
    popup->SetParentWindow(As<cIGZUnknown>(grid.mWindow.Get()));
    popup->RequestShow(grid.mCells[cell].mWindow.Get(), kDescriptionDelay);
}

void HideDescription(const DescriptionRef &description)
{
    if (description) description->GetPopup()->Hide();
}

void ReportSelection(cTSWinProcGrid &grid, cITSProduct *product, bool available)
{
    const cRZAutoRefCount<cIObjectProduct> object = ObjectProductOf(product);
    if (!object) return;
    PostWindowMessageWords(static_cast<cIGZWin *>(grid.mWindow->GetParent()), WindowMessage::kCommand,
                           cTSWinProcInventory::kCommandItemSelected, object->GetSelector()->GetGUID(), available);
}

} // namespace rewards_catalog
