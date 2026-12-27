// cTSWinProcProductDescriptionPopup (src/ui/cITSWinProcProductDescriptionPopup.h). Built /O1 as the game's.
#include "ui/cITSWinProcProductDescriptionPopup.h"

#include "game/vtable.h"
#include "gz/cGZClipboardManagerClipboard.h" // AcquireMessageServer
#include "gz/cGZMessageServer.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSObjectDefinition.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff
#include "rz/cRZMessage2Standard.h"
#include "sg/DesignMode.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSSimSystem.h"
#include "ui/BoolSettings.h"
#include "ui/GZWinHelpers.h" // GZWinTooltipRequest
#include "ui/ObjectPicture.h" // GetThumbnailService
#include "ui/ObjectRewards.h"
#include "ui/RewardProducts.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinProcSelectCollectionDialog.h"
#include "ui/cTSToolTipManager.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIThumbnailServiceProducts.h"
#include "ui/cTSWinProcMaterialThumbnail.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized
#include "ui/cTSWinSceneGraph.h"            // UIMakeMoneyString

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcProductDescriptionPopup_Constructor=??0cTSWinProcProductDescriptionPopup@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductDescriptionPopup_vftable=??_7cTSWinProcProductDescriptionPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductDescriptionPopup_popup_vftable=??_7cTSWinProcProductDescriptionPopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcProductDescriptionPopup_description_vftable=??_7cTSWinProcProductDescriptionPopup@@6B@")

namespace {

using vacation_ui::TableText;

constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr int32_t kButtonClicked = 0x287259f6; // WindowMessage::kCommand, param1
constexpr uint32_t kVisibleFlag = 1;           // cIGZWin::SetFlag

// The game's string tables.
constexpr uint32_t kTextGroup = 0x7fa7dc7c;
constexpr uint32_t kUITextGroup = 0x7f96c284;
constexpr uint16_t kPackNameTable = 1;
constexpr uint16_t kRatingTable = 0xa0;
constexpr uint16_t kAspirationTable = 0x91;
constexpr uint16_t kAspirationRewardNote = 0x24;

// The entries of the ratings' texts. Two of them come from another table, and have their value after the text.
constexpr uint16_t kRatingEntries[] = {1,   2,    3,    4,    5,   6,    0x23, 0x25, 7,    8,    9,   0xa,
                                       0xb, 0xc,  0xd,  0xe,  0x11, 0x10, 0xf,  0x12, 0x13, 0x14, 0x15};
static_assert(std::size(kRatingEntries) == cTSWinProcProductDescriptionPopup::kRatingCount);
constexpr uint16_t kValueRatingTable = 0x82;
constexpr bool IsValueRating(uint32_t rating) { return rating == 6 || rating == 7; }

constexpr uint32_t kProductMaskField = 0xd2; // of an object's definition: the packs that have it

// The kinds of collections the collection button offers.
constexpr uint32_t kObjectCollections = 0x100;
// kBinCommunityLotCollection (cas/cTSBinInfo.h), asked for on a community lot (0x7815c5)
constexpr uint32_t kCommunityLotCollections = 0x400;

constexpr int32_t kGap = 5;
constexpr int32_t kPointerOverlap = 2;
constexpr int32_t kFrameOffset = 2;

// The materials' background is as wide as the thumbnails of the longer list, or as seven.
constexpr int32_t kMaxMaterialsShown = 7;
constexpr int32_t kThumbnailStep = 50;
constexpr int32_t kThumbnailGap = 4;

// A fireplace product, which names the object that stands for it in the world.
class FireplaceObjectProduct : public thumbproduct::Product<7, uint32_t> {
public:
    static constexpr uint32_t kInterfaceId = thumbproduct::FireplaceProduct::kInterfaceId;
    virtual const char *GetObjectName() = 0; // 7
};

void HideAllTooltips()
{
    GZWinTooltipRequest request;
    ScopedRef server{};
    AcquireMessageServer(&server);
    cGZMessage message{cTSToolTipManager::kMsgHideAll, reinterpret_cast<uintptr_t>(&request), nullptr, 0};
    static_cast<cIGZMessageServer *>(server.mObject)->MessageSend(&message);
    server.ReleaseObject();
}

ifaces::cIGZWin *WindowOf(cIGZWinText *text) { return As<ifaces::cIGZWin>(text->GetWindow()); }
ifaces::cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<ifaces::cIGZWin *>(bitmap->GetWindow()); }

void SetShown(ifaces::cIGZWin *window, bool shown)
{
    if (shown) window->SetVisible(1);
    else window->Hide();
}

void MoveToTop(ifaces::cIGZWin *window, int32_t top) { window->MoveTo(window->GetLeft(), top); }

// The answer is where the text ends.
int32_t SetText(cIGZWinText *text, const cIGZString &caption)
{
    text->SetCaption(&caption);
    text->SizeToText(false, false);
    return WindowOf(text)->GetBottom();
}

int32_t ShowTextAt(cIGZWinText *text, int32_t top, const cIGZString &caption)
{
    WindowOf(text)->SetVisible(1);
    MoveToTop(WindowOf(text), top);
    return SetText(text, caption);
}

} // namespace

cTSWinProcProductDescriptionPopup::cTSWinProcProductDescriptionPopup(uint32_t scriptInstance)
    : mScriptInstance(scriptInstance)
{
}

cTSWinProcProductDescriptionPopup::~cTSWinProcProductDescriptionPopup() noexcept {}

bool cTSWinProcProductDescriptionPopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcProductDescriptionPopup::kIID) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcProductDescriptionPopup *>(this);
    AddRef();
    return true;
}

void cTSWinProcProductDescriptionPopup::SetProduct(cITSProduct *product, bool available)
{
    mProduct.Assign(product);
    mAvailable = available;
}

void cTSWinProcProductDescriptionPopup::SetPrice(int32_t price)
{
    mPrice = price;
    mHasPrice = true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcProductDescriptionPopup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    mMinHeight = Window()->GetHeight();
    if (const auto button = ChildWindow(kCollectionButton))
        mCollectionButtonGap = Window()->GetHeight() - button->GetBottom();

    const uint32_t catalogControls[] = {kFirstMaterials, kSecondMaterials};
    for (uint32_t i = 0; i < std::size(catalogControls); ++i) {
        cRZAutoRefCount<cIGZWinGen> control;
        if (!Window()->GetChildInterface(catalogControls[i], cIGZWinGen::kIID, control.AsPPVoid())) continue;
        auto *const catalog = new cTSWinProcMaterialCatalog;
        mCatalogs[i] = catalog;
        control->SetWinProc(catalog);
    }

    for (uint32_t i = 0; i < kRatingCount; ++i) {
        const TableText text = IsValueRating(i) ? TableText(kValueRatingTable, kRatingEntries[i], kUITextGroup)
                                                : TableText(kRatingTable, kRatingEntries[i], kTextGroup);
        mRatingTexts[i] = text.ToChar();
    }
    return true;
}

bool cTSWinProcProductDescriptionPopup::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mSelector = nullptr;
    mCatalogs[0] = nullptr;
    mCatalogs[1] = nullptr;
    return cTSWinProcPopup::OnGenMessage6(window, message);
}

bool cTSWinProcProductDescriptionPopup::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->param1) {
    case kButtonClicked:
        return OnButton(window, message);
    case cTSWinProcMaterialCatalog::kCommandSelectionChanged:
        OnMaterialChanged();
        return true;
    case cTSWinProcMaterialThumbnail::kCommandPictureRemoved:
        // The large picture is drawn anew as well.
        if (cITSUIThumbnailService *const thumbnails = GetThumbnailService()) {
            if (thumbnails->RemoveObjectThumbnail(mSelector.Get(), ShownMaterial(0), ShownMaterial(1))) OnMaterialChanged();
        }
        return true;
    default:
        return false;
    }
}

bool cTSWinProcProductDescriptionPopup::OnButton(ifaces::cIGZWin *, const WindowMessage *message)
{
    if (message->param2 != int32_t{kCollectionButton}) return false;
    FindChildAndSetEnabled(Window(), kCollectionButton, true); // pressed while the dialog runs
    AddToCollection();
    FindChildAndSetEnabled(Window(), kCollectionButton, false);
    return true;
}

// Asks for a collection and puts the product in it. The callout stays open meanwhile.
void cTSWinProcProductDescriptionPopup::AddToCollection()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    if (!services || !services->GetService2()) return;
    auto *const dialog = static_cast<cITSUIDialogService *>(services->GetService2())->GetSelectCollectionDialog();
    if (!dialog) return;
    dialog->SetTypeMask(mIsForCommunityLot ? kCommunityLotCollections : kObjectCollections);
    SetAutoHide(false);
    if (dialog->Run(&mCollectionItem)) {
        cIGZUnknown *const collection = dialog->GetSelectedCollection();
        auto *const collections = static_cast<cITSUICollectionsSupport *>(services->GetService7());
        if (collection && collections) collections->AddItemToCollection(collection, &mCollectionItem);
    }
    SetAutoHide(true);
}

void cTSWinProcProductDescriptionPopup::UpdateLayout()
{
    cTSWinProcPopup::UpdateLayout();
    for (uint32_t i = 0; i < std::size(mCatalogs); ++i) {
        if (ifaces::cIGZWin *const catalog = ShownCatalogWindow(i)) UnionAvoidRect(catalog->GetScreenAreaPtr());
    }
    const auto button = ChildWindow(kCollectionButton);
    if (button && button->IsVisible()) UnionAvoidRect(button->GetScreenAreaPtr());
}

cITSProduct *cTSWinProcProductDescriptionPopup::Product() const { return As<cITSProduct>(mProduct.Get()); }

cRZAutoRefCount<cIGZWinText> cTSWinProcProductDescriptionPopup::TextControl(uint32_t id) const
{
    cRZAutoRefCount<cIGZWinText> text;
    Window()->GetChildInterface(id, cIGZWinText::kIID, text.AsPPVoid());
    return text;
}

cRZAutoRefCount<ifaces::cIGZWin> cTSWinProcProductDescriptionPopup::ChildWindow(uint32_t id) const
{
    cRZAutoRefCount<ifaces::cIGZWin> window;
    Window()->GetChildInterface(id, kWindowIid, window.AsPPVoid());
    return window;
}

// ---- the texts -------------------------------------------------------------------------------------------------------

void cTSWinProcProductDescriptionPopup::OnBeforeShow()
{
    if (!mProduct.Get() || !Window()) return;
    HideAllTooltips();
    mSelector = FindSelector();

    const auto name = TextControl(kNameText);
    const auto description = TextControl(kDescriptionText);
    const auto ratings = TextControl(kRatingsText);
    const auto path = TextControl(kPathText);
    const auto priceText = TextControl(kPriceText);
    for (const uint32_t id : {kOneCatalogFrame, kTwoCatalogsFrame}) {
        if (const auto frame = ChildWindow(id)) frame->Hide();
    }

    const int32_t price = GetShownPrice();
    cRZString priceSuffix;
    if (priceText) {
        ShowPrice(priceText.Get(), name.Get(), price);
    } else if (price >= 0 && !IsCareerReward(Product())) {
        priceSuffix = "   ";
        priceSuffix.Append(*UIMakeMoneyString(price));
    }

    // The texts and the materials stand below each other, and the window grows with them.
    int32_t bottom = 0;
    if (name) bottom = ShowName(name.Get(), priceSuffix);
    if (description) bottom = ShowDescription(description.Get(), bottom);
    bottom = ShowPackFlags(bottom);
    if (ratings) bottom = ShowRatings(ratings.Get(), bottom);
    if (mCatalogs[0] && mCatalogs[1]) bottom = ShowMaterials(bottom);
    if (path) bottom = ShowPath(path.Get(), bottom);
    int32_t height = bottom;
    if (name) height += WindowOf(name.Get())->GetTop();
    if (PointerWindow()) height += PointerWindow()->GetHeight() - kPointerOverlap;
    Window()->SetHeight(static_cast<int32_t>(std::max(static_cast<uint32_t>(height), mMinHeight)));

    ShowCollectionButton(description.Get());
    UpdateLayout();
    ShowPicture();
    CenterPictureFrame();
}

// The object that the product sells, or that stands for the fireplace in the world.
cITSObjectSelector *cTSWinProcProductDescriptionPopup::FindSelector() const
{
    if (const auto object = ObjectProductOf(Product())) return object->GetSelector();

    cRZAutoRefCount<FireplaceObjectProduct> fireplace;
    if (!Product()->QueryInterface(FireplaceObjectProduct::kInterfaceId, fireplace.AsPPVoid()) || !fireplace) return nullptr;
    ifaces::GscObjectDefTable *const definitions = TSGlobals() ? TSGlobals()->GetObjectDefTable() : nullptr;
    const char *const name = definitions ? fireplace->GetObjectName() : nullptr;
    return name && *name ? static_cast<cITSObjectSelector *>(definitions->SelectByName(name)) : nullptr;
}

int32_t cTSWinProcProductDescriptionPopup::GetShownPrice() const
{
    auto price = static_cast<int32_t>(Product()->GetPrice());
    if (mHasPrice) price = mPrice;
    else if (mUsesBusinessPrice && price > 0) price = PriceForLotBusiness(price);

    auto *const controller = As<cITSGameStateController>(TSGlobals()->GetGameStateController());
    ifaces::cITSFamily *const family = controller ? controller->GetActiveFamily() : nullptr;
    return family ? family->ScaleByLotModifiers(price) : price;
}

// The price with its icon, at the right of the name, which gets the space that is left. A career reward has no price.
void cTSWinProcProductDescriptionPopup::ShowPrice(cIGZWinText *text, cIGZWinText *name, int32_t price)
{
    ifaces::cIGZWin *const window = WindowOf(text);
    const auto icon = ChildWindow(kPriceIcon);
    const bool hasPrice = !IsCareerReward(Product());
    window->SetFlag(kVisibleFlag, hasPrice);
    if (icon) icon->SetFlag(kVisibleFlag, hasPrice);

    int32_t nameRight = window->GetRight();
    if (hasPrice) {
        text->SetCaption(FormatIntegerLocalized(price));
        const int32_t oldWidth = window->GetWidth();
        text->SizeToText(true, false);
        const int32_t shrinkage = oldWidth - window->GetWidth();
        window->MoveBy(shrinkage, 0);
        if (icon) icon->MoveBy(shrinkage, 0);
        nameRight = icon ? icon->GetLeft() : window->GetLeft();
    }
    if (name) WindowOf(name)->SetWidth(nameRight - WindowOf(name)->GetLeft());
}

int32_t cTSWinProcProductDescriptionPopup::ShowName(cIGZWinText *text, const cRZString &priceSuffix)
{
    const uint32_t colorControl = mAvailable ? kAvailableNameColor : kUnavailableNameColor;
    if (auto *const color = static_cast<ifaces::cIGZWin *>(WindowOf(text)->GetChildWindowFromID(colorControl)))
        text->SetTextColor(color->GetNativeBackgroundColor());
    cRZString caption;
    if (const char *const name = Product()->GetNameText()) caption = name;
    caption.Append(priceSuffix);
    return SetText(text, caption);
}

int32_t cTSWinProcProductDescriptionPopup::ShowDescription(cIGZWinText *text, int32_t top)
{
    MoveToTop(WindowOf(text), top);
    cRZString caption;
    if (const char *const description = Product()->GetDescription()) caption = description;
    return SetText(text, caption);
}

// For the developers' setting: the packs of the game that have the object.
int32_t cTSWinProcProductDescriptionPopup::ShowPackFlags(int32_t top)
{
    const auto text = TextControl(kPackFlagsText);
    if (!text) return top;
    WindowOf(text.Get())->Hide();
    bool isShown = false;
    ReadBoolSetting("showCatalogEPFlags", &isShown);
    if (!isShown || !mSelector) return top;

    cRZString caption("\nAvailable in: ");
    auto packs = static_cast<uint32_t>(mSelector->GetDefinition()->GetField(kProductMaskField));
    for (uint16_t pack = 0; packs != 0; ++pack, packs >>= 1) {
        if ((packs & 1) == 0) continue;
        caption += TableText(kPackNameTable, pack + 1, kTextGroup).ToChar();
        caption += " ";
    }
    return ShowTextAt(text.Get(), top, caption);
}

int32_t cTSWinProcProductDescriptionPopup::ShowRatings(cIGZWinText *text, int32_t top)
{
    WindowOf(text)->Hide();
    if (!mSelector) return top;
    const cRZString ratings = GetRatingsText();
    return ratings.IsEmpty() ? top : ShowTextAt(text, top, ratings);
}

// The object's ratings, each on a line of its own, and a note under those of an aspiration reward.
cRZString cTSWinProcProductDescriptionPopup::GetRatingsText() const
{
    cRZString ratings;
    for (uint32_t i = 0; i < kRatingCount; ++i) {
        const int32_t value = mSelector->GetCatalogFlag(i);
        if (value == 0) continue;
        cRZString line;
        line.Sprintf(mRatingTexts[i].ToChar(), value);
        ratings.Append(line);
        if (IsValueRating(i)) {
            line.Sprintf(": %d \n", value);
            ratings.Append(line);
        } else {
            ratings += "\n";
        }
    }
    if (IsAspirationReward(mSelector.Get())) {
        if (!ratings.IsEmpty()) ratings += "\n";
        ratings += TableText(kAspirationTable, kAspirationRewardNote, kUITextGroup).ToChar();
    }
    return ratings;
}

// For the developers' setting: where the product comes from.
int32_t cTSWinProcProductDescriptionPopup::ShowPath(cIGZWinText *text, int32_t top)
{
    const cRZString path = GetPathText();
    if (!path.IsEmpty()) return ShowTextAt(text, top + kGap, path);
    WindowOf(text)->Hide();
    return top;
}

// An object's package: its path without the first of the parts that '+' separates, each of the others on a line of its
// own. Of a product without an object, the name of its file.
cRZString cTSWinProcProductDescriptionPopup::GetPathText() const
{
    cRZString text;
    bool isShown = false;
    ReadBoolSetting("showObjectPath", &isShown);
    if (!isShown) return text;
    if (!mSelector) {
        if (const char *const file = Product()->GetFileName()) text += file;
        return text;
    }
    cITSObjectFileRef *const package = mSelector->GetSourceFileRef();
    if (!package) return text;
    cRZString rest;
    package->GetPath(&rest);
    cRZString part;
    rzini::SplitOff(rest, "+", part);
    while (!rest.IsEmpty()) {
        rzini::SplitOff(rest, "+", part);
        const bool isLast = part.IsEmpty();
        if (isLast && rest.IsEmpty()) break;
        text.Append(isLast ? rest : part);
        text += "\n";
        if (isLast) break;
    }
    return text;
}

// ---- the materials ---------------------------------------------------------------------------------------------------

// The catalog's window, null for one that is not shown.
ifaces::cIGZWin *cTSWinProcProductDescriptionPopup::ShownCatalogWindow(uint32_t catalog) const
{
    ifaces::cIGZWin *const window = mCatalogs[catalog] ? mCatalogs[catalog]->GetWindow() : nullptr;
    return window && window->IsVisible() ? window : nullptr;
}

// The material selected in a catalog that is shown.
cITSModelMaterialEntry *cTSWinProcProductDescriptionPopup::ShownMaterial(uint32_t catalog) const
{
    return ShownCatalogWindow(catalog) ? mCatalogs[catalog]->GetSelectedMaterial() : nullptr;
}

// Only an object in the world knows its parts and their materials, so one is made for the question.
void cTSWinProcProductDescriptionPopup::GetNewObjectDesign(Design (&designs)[2]) const
{
    ifaces::GscObjectTable *const objects = TSGlobals() ? TSGlobals()->GetObjectTable() : nullptr;
    if (!objects) return;
    auto *const simSystem = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (simSystem) simSystem->PushB0();
    const int16_t id = objects->CreateObject(mSelector.Get(), 0, 0, 0);
    if (auto *const object = static_cast<cITSObject *>(objects->FindObject(id))) {
        DesignMode::GetPortalDesignModeNames(object, &designs[0].mSubset, &designs[0].mModel, &designs[1].mSubset,
                                             &designs[1].mModel);
        for (Design &design : designs) design.mMaterial = object->GetMaterialOverride(&design.mSubset);
        objects->DeleteObject(static_cast<uint16_t>(id));
    }
    if (simSystem) simSystem->PopB0();
}

// Each part of the object that has materials to choose from gets a catalog, the first one first.
int32_t cTSWinProcProductDescriptionPopup::ShowMaterials(int32_t top)
{
    for (const auto &catalog : mCatalogs) catalog->Hide();
    if (!mSelector) return top;

    Design designs[2];
    GetNewObjectDesign(designs);
    uint32_t used = 0;
    for (const Design &design : designs) {
        cITSWinProcMaterialCatalog &catalog = *mCatalogs[used].Get();
        if (!catalog.SetMaterials(mSelector.Get(), &design.mModel, &design.mSubset)) continue;
        catalog.Show();
        catalog.SelectMaterial(design.mMaterial.Get());
        ++used;
    }

    int32_t bottom = top;
    for (const auto &catalog : mCatalogs) {
        if (!catalog->IsVisible()) continue;
        MoveToTop(catalog->GetWindow(), bottom + kGap);
        bottom = catalog->GetWindow()->GetBottom();
    }
    if (mCatalogs[1]->IsVisible()) {
        cRZAutoRefCount<cIGZWinBitmap> background;
        if (mCatalogs[1]->GetWindow()->GetChildInterfaceRecursive(kMaterialsBackground, cIGZWinBitmap::kIID,
                                                                  background.AsPPVoid())) {
            const uint32_t longer = std::max(mCatalogs[0]->GetMaterialCount(), mCatalogs[1]->GetMaterialCount());
            const int32_t shown = std::min(static_cast<int32_t>(longer), kMaxMaterialsShown);
            WindowOf(background.Get())->SetWidth(shown * kThumbnailStep - kThumbnailGap);
        }
    }
    return bottom;
}

void cTSWinProcProductDescriptionPopup::OnMaterialChanged()
{
    if (!mSelector) return;
    cRZAutoRefCount<cIGZWinBitmap> control;
    if (!Window()->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, control.AsPPVoid())) return;
    if (const cRZAutoRefCount<cIGZBuffer> picture = MakePicture(WindowOf(control.Get())))
        control->SetImage(As<cIGZLegacyImage>(picture.Get()));
    PostShownMaterials();
}

void cTSWinProcProductDescriptionPopup::PostShownMaterials() const
{
    cITSModelMaterialEntry *const first = ShownMaterial(0);
    cITSModelMaterialEntry *const second = ShownMaterial(1);
    if (!first && !second) return;
    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    if (!server) return;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kMsgMaterialsShown);
    if (first) message->SetVoid1(first);
    if (second) message->SetVoid2(second);
    server->MessagePost(message.Get(), false);
}

// ---- the picture and the collection button ---------------------------------------------------------------------------

// Shown for a product that can be in a collection.
void cTSWinProcProductDescriptionPopup::ShowCollectionButton(cIGZWinText *description)
{
    const auto button = ChildWindow(kCollectionButton);
    if (!button) return;
    button->Hide();
    cITSUIServiceManager *const services = GetUIServiceManager();
    auto *const collections = services ? static_cast<cITSUICollectionsSupport *>(services->GetService7()) : nullptr;
    if (!collections || !collections->GetItemIdForProduct(As<cIGZUnknown>(mProduct.Get()), &mCollectionItem)) return;
    button->SetVisible(1);
    if (ShownCatalogWindow(0) || ShownCatalogWindow(1)) PlaceBesideMaterials(button.Get());
    else PlaceBelowDescription(button.Get(), description);
}

// In the middle of the height the catalogs take up, with the frame for one or for two of them.
void cTSWinProcProductDescriptionPopup::PlaceBesideMaterials(ifaces::cIGZWin *button)
{
    int32_t top = 0;
    int32_t bottom = 0;
    for (uint32_t i = 0; i < std::size(mCatalogs); ++i) {
        ifaces::cIGZWin *const catalog = ShownCatalogWindow(i);
        if (!catalog) continue;
        if (top == 0) top = catalog->GetTop();
        bottom = catalog->GetBottom();
    }
    const auto center = [top, bottom](ifaces::cIGZWin *window) {
        MoveToTop(window, (bottom - top - window->GetHeight()) / 2 + top);
    };

    const bool hasBoth = ShownCatalogWindow(0) && ShownCatalogWindow(1);
    const auto oneFrame = ChildWindow(kOneCatalogFrame);
    const auto twoFrame = ChildWindow(kTwoCatalogsFrame);
    if (oneFrame) SetShown(oneFrame.Get(), !hasBoth);
    if (twoFrame) SetShown(twoFrame.Get(), hasBoth);
    center(button);
    const auto &shownFrame = hasBoth ? twoFrame : oneFrame;
    if (shownFrame) center(shownFrame.Get());
}

// As far from the window's bottom edge as the script has it; the window grows when that is too close to the description.
void cTSWinProcProductDescriptionPopup::PlaceBelowDescription(ifaces::cIGZWin *button, cIGZWinText *description)
{
    int32_t height = Window()->GetHeight();
    MoveToTop(button, height - button->GetHeight() - mCollectionButtonGap);
    if (!description) return;
    const int32_t space = button->GetTop() - WindowOf(description)->GetBottom();
    if (space >= kGap) return;
    height += kGap - space;
    MoveToTop(button, height - button->GetHeight() - mCollectionButtonGap);
    Window()->SetHeight(height);
}

// The object in the materials that are selected, or the product's own picture, in the size of `control`.
cRZAutoRefCount<cIGZBuffer> cTSWinProcProductDescriptionPopup::MakePicture(ifaces::cIGZWin *control) const
{
    cRZAutoRefCount<cIGZBuffer> picture;
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return picture;
    const auto width = static_cast<uint32_t>(control->GetWidth());
    const auto height = static_cast<uint32_t>(control->GetHeight());
    if (mSelector) {
        thumbnails->GetScaledMaterialThumbnail(mSelector.Get(), ShownMaterial(0), ShownMaterial(1), width, height,
                                               cIGZBuffer::kIid, picture.AsPPVoid(), false, 0);
    } else {
        thumbnails->GetScaledProductThumbnail(As<cIProductMaterial>(mProduct.Get()), width, height, cIGZBuffer::kIid,
                                              picture.AsPPVoid(), false);
    }
    return picture;
}

void cTSWinProcProductDescriptionPopup::ShowPicture()
{
    cRZAutoRefCount<cIGZWinBitmap> control;
    if (!Window()->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, control.AsPPVoid())) return;
    if (!GetThumbnailService()) return;
    if (const cRZAutoRefCount<cIGZBuffer> picture = MakePicture(WindowOf(control.Get()))) {
        WindowOf(control.Get())->SetVisible(1);
        control->SetImage(As<cIGZLegacyImage>(picture.Get()));
    } else {
        WindowOf(control.Get())->Hide();
    }
}

void cTSWinProcProductDescriptionPopup::CenterPictureFrame()
{
    const cRZAutoRefCount<ifaces::cIGZWin> frame(static_cast<ifaces::cIGZWin *>(Window()->GetChildWindowFromID(kPictureFrame)));
    if (!frame) return;
    const int32_t pointerHeight = PointerWindow() ? PointerWindow()->GetHeight() : 0;
    const int32_t space = Window()->GetHeight() - pointerHeight - frame->GetHeight();
    MoveToTop(frame.Get(), space / 2 + kFrameOffset);
}
