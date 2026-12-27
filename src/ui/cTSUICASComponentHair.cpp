// cTSUICASComponentHair (src/ui/cTSUICASComponentHair.h).
#include "ui/cTSUICASComponentHair.h"

#include "cas/cTSSimOutfitData.h"
#include "misc/HexParse.h" // ParseGuidText
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "ui/CASPartFilters.h"
#include "ui/ClothingDialogShared.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h" // ApplyAlphaMask
#include "ui/cTSUIThumbnailService.h" // CopyBuffer
#include "ui/cTSWinProcVanityDialog.h" // CategoryOfButton

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentHair_vftable=??_7cTSUICASComponentHair@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentHair_handler_vftable=??_7cTSUICASComponentHair@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentHair_component_vftable=??_7cTSUICASComponentHair@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentHair_filter_vftable=??_7cTSUICASComponentHair@nTSUICAS@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentHair_hair_vftable=??_7cTSUICASComponentHair@nTSUICAS@@6B@")

extern "C" const OwnedVTable ts2_cTSUICASComponentHair_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentHair_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentHair_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentHair_filter_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentHair_hair_vftable;

namespace nTSUICAS {
namespace {

using namespace clothespanel;
using nTSCASCore::CASItem;
using nTSCASCore::CASItemVector;
using nTSCASCore::cITSSkinEntry;
using Vanity = cTSWinProcVanityDialog;

// The settings of the panel's script.
constexpr const char *kShowsDyedStyles = "kShowDyedHairStyles";
constexpr const char *kShowsGrayTab = "kShowGrayHairTab";
constexpr const char *kItemsPerPage = "kHairGridNumPerPage";
constexpr const char *kColumnCount = "kHairGridNumColumns";
constexpr const char *kThumbnailScript = "kHairTemplateScript";

constexpr uint32_t kCarriesMessage = 0x1a; // a message whose param3 is another one, to be handled in its place

constexpr Key kGrayTone{5, 0, 0, 0}; // the text 0x10dc304 is made from

// The images in a color tab's frame.
constexpr uint32_t kTabMask = 0;
constexpr uint32_t kTabPicture = 1;

// The window of a tab's picture and button.
ifaces::cIGZWin *FrameOf(ifaces::cIGZWin *tab) { return static_cast<ifaces::cIGZWin *>(tab->GetParent()); }

// The hair tone a tab stands for.
Key ToneOfTab(ifaces::cIGZWin *tab)
{
    Key tone;
    hexparse::ParseGuidText(&tone, As<cIGZString>(tab->GetCaption())->ToChar());
    return tone;
}

cRZAutoRefCount<cIGZBuffer> ImageOf(cIGZWinBitmap *bitmap)
{
    cRZAutoRefCount<cIGZBuffer> image;
    bitmap->GetImage(cIGZBuffer::kIid, image.AsPPVoid());
    return image;
}

} // namespace

const void *cTSUICASComponentHair::OwnVTable() { return &ts2_cTSUICASComponentHair_vftable; }
const void *cTSUICASComponentHair::OwnHandlerVTable() { return &ts2_cTSUICASComponentHair_handler_vftable; }
const void *cTSUICASComponentHair::OwnComponentVTable() { return &ts2_cTSUICASComponentHair_component_vftable; }
const void *cTSUICASComponentHair::OwnFilterVTable() { return &ts2_cTSUICASComponentHair_filter_vftable; }
const void *cTSUICASComponentHair::OwnHairVTable() { return &ts2_cTSUICASComponentHair_hair_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentHair::Create() { return new cTSUICASComponentHair; }

cTSUICASComponentHair::cTSUICASComponentHair() = default;
cTSUICASComponentHair::~cTSUICASComponentHair() noexcept {}

bool cTSUICASComponentHair::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentHair::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentHair *>(this);
    cTSUICASComponentHair::AddRef();
    return true;
}

bool cTSUICASComponentHair::DoMessage(cGZMessage *message)
{
    if (!IsActivated()) return false;
    const WindowMessage &wrapper = *AsWindowMessage(message);
    if (wrapper.id == kCarriesMessage) return DoMessage(reinterpret_cast<cGZMessage *>(wrapper.param3));
    return cTSUICASComponent::DoMessage(message);
}

bool cTSUICASComponentHair::Init(cITSUISimEditor *editor)
{
    cTSUICASComponent::Init(editor);
    mAllCategories = true;
    mShowsCustomColors = false;
    mCategory = 0;
    mShownCategory = 0;
    mShowsDyed = mProperties.Has(kShowsDyedStyles) && mProperties.GetBool(kShowsDyedStyles);

    AddTabGroup(&mColorTabs);
    mColorTabs.Init(GetWindow(), this, kFirstColorTab, kColorTabCount, kFirstColorTab);
    if (!IsEmpty(mColorTabs)) {
        const auto handler = static_cast<cTSUIButtonHandler>(&cTSUICASComponentHair::OnColorTab);
        for (uint32_t i = 0; i < kColorTabCount; ++i) mColorTabs.SetHandlers(kFirstColorTab | i, handler, handler);
    }
    MaskColorTabs();

    const cRZAutoRefCount<ifaces::cIGZWin> window(GetChildWindowFromIDRecursive(kGridWindow));
    if (window && window->QueryInterface(cIGZWinGrid::kIID, mGrid.AsPPVoid())) SetUpGrid(mGrid.Get());
    SetButtonHandler(kNextPageButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentHair::OnPageButton));
    SetButtonHandler(kPreviousPageButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentHair::OnPageButton));
    SetCategoryHandlers(*this, static_cast<cTSUIButtonHandler>(&cTSUICASComponentHair::OnCategoryButton),
                        static_cast<cTSUIButtonHandler>(&cTSUICASComponentHair::OnAllCategoriesButton));
    SetHeldObject(static_cast<cITSFragmentFilter *>(new cTSHairFilter(mCASSystem)));
    return true;
}

// Cuts the picture of each tab to its shape: a copy of it gets the transparency of the image next to it.
void cTSUICASComponentHair::MaskColorTabs()
{
    for (uint32_t i = 0; i < kColorTabCount; ++i) {
        ifaces::cIGZWin *const tab = GetChildWindowFromIDRecursive(kFirstColorTab | i);
        ifaces::cIGZWin *const frame = tab ? FrameOf(tab) : nullptr;
        if (!frame) continue;
        cRZAutoRefCount<cIGZWinBitmap> mask;
        cRZAutoRefCount<cIGZWinBitmap> picture;
        if (!frame->GetChildInterface(kTabMask, cIGZWinBitmap::kIID, mask.AsPPVoid())) continue;
        if (!frame->GetChildInterface(kTabPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) continue;
        const cRZAutoRefCount<cIGZBuffer> shape = ImageOf(mask.Get());
        const cRZAutoRefCount<cIGZBuffer> image = shape ? ImageOf(picture.Get()) : cRZAutoRefCount<cIGZBuffer>();
        cRZAutoRefCount<cIGZBuffer> copy;
        if (!image || !ui_image::CopyBuffer(image.Get(), cIGZBuffer::kIid, copy.AsPPVoid())) continue;
        ui_image::ApplyAlphaMask(shape.Get(), copy.Get());
        picture->SetImage(As<cIGZLegacyImage>(copy.Get()));
    }
}

bool cTSUICASComponentHair::Shutdown()
{
    mItems.clear();
    return cTSUICASComponent::Shutdown();
}

bool cTSUICASComponentHair::Update(uint32_t time)
{
    cTSUICASComponent::Update(time);
    return true;
}

// ---- the styles ----

bool cTSUICASComponentHair::Open()
{
    mSimEditor->SetCategory(mCategory);
    mSimEditor->SetAllCategories(mAllCategories);
    if (!IsActive() || mCategory != mShownCategory) {
        SetItemsChanged(true);
        mPageNames.clear();
        UpdateToggles();
    }
    mGrid->ClearAllCells();
    if (!IsActive() || mItemsChanged) ListItems();
    ShowPage();
    UpdateCategoryButtons();
    mShownCategory = mCategory;
    return cTSUICASComponent::Open();
}

void cTSUICASComponentHair::ListItems()
{
    UpdateFilter();
    const Key hairTone = *mSimEditor->GetHairTone();
    const bool isCustomColor = !IsEmpty(mColorTabs) && mColorTabs.GetSelected() == kCustomColorTab;
    CASItemVector found;
    FindParts(*this, nullptr, found, isCustomColor ? nullptr : &hairTone, nTSCASCore::kPartHair, 1u << mCategory);

    mItemNames.clear();
    uint32_t id = kFirstItemButton;
    for (const CASItem &item : found) {
        mItems[id++] = item;
        mItemNames.push_back(SkinText("hair_0x%x_0x%x", SkinOf(item)));
    }
    SetItemsChanged(false);
    UpdatePager(static_cast<int32_t>(found.size()), static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)),
                kNextPageButton, kPreviousPageButton, kPageScrollbar);
}

void cTSUICASComponentHair::ShowPage()
{
    const Key worn = *mSimEditor->GetHairKey(mCategory);
    const uint32_t script = mProperties.GetNumber(kThumbnailScript, true);
    ItemCells cells(mGrid.Get(), mProperties.GetNumber(kColumnCount, false));
    uint32_t id = static_cast<uint32_t>(mFirstItem) | kFirstItemButton;
    for (const cRZString &name : mPageNames) {
        const CASItem &item = mItems[id];
        const bool isWorn = clothing::SameKey(worn, KeyOf(SkinOf(item)));
        const cRZAutoRefCount<ifaces::cIGZWin> window = AddSkinThumbnail(*this, name, id, item, isWorn, script, true);
        SetButtonHandler(id, static_cast<cTSUIButtonHandler>(&cTSUICASComponentHair::OnItemButton));
        if (window) {
            SetUserDataOfTree(window.Get(), GetWindow());
            cells.Add(window.Get());
        }
        ++id;
    }
}

void cTSUICASComponentHair::OnPageButton(uint32_t buttonId)
{
    if (buttonId != kNextPageButton && buttonId != kPreviousPageButton) return;
    Scroll(static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)), buttonId == kNextPageButton, kNextPageButton,
           kPreviousPageButton, kPageScrollbar);
}

bool cTSUICASComponentHair::GetSelectedKey(Key *key)
{
    *key = *mSimEditor->GetHairKey(mCategory);
    uint32_t id = static_cast<uint32_t>(mFirstItem) | kFirstItemButton;
    for (size_t i = 0; i < mPageNames.size(); ++i, ++id) {
        const auto item = mItems.find(id);
        if (item != mItems.end() && clothing::SameKey(*key, KeyOf(SkinOf(item->second)))) return true;
    }
    return false;
}

void cTSUICASComponentHair::UpdateFilter()
{
    const cRZAutoRefCount<cIGZUnknown> held(GetHeldObject());
    cRZAutoRefCount<cTSHairFilter> filter;
    if (!held || !held->QueryInterface(cTSHairFilter::kIid, filter.AsPPVoid())) return;
    filter->SetAge(GetEditedPartKind());
    filter->SetGender(GetEditedPartSubKind());
    filter->SetOnlyCustom(mShowsCustomColors);
    filter->SetShowsDyed(mShowsDyed);
}

void cTSUICASComponentHair::NotifyPanels(uint32_t event)
{
    cTSUICASComponent::NotifyPanels(event);
    if (event & (kChangedAge | kChangedGender | kChangedHairTone)) {
        SetItemsChanged(true);
        UpdateToggles();
        Open();
    } else if (event & kChangedClothes) {
        UpdateToggles();
    }
}

void cTSUICASComponentHair::UpdateToggles()
{
    // The filter lists the custom styles alone for as long as it takes to see whether there are any.
    mShowsCustomColors = true;
    UpdateFilter();
    CASItemVector custom;
    const int32_t customCount = FindParts(*this, nullptr, custom, nullptr, nTSCASCore::kPartHair, nTSCASCore::kCategoryCasual1);
    SetWindowEnabled(GetWindow(), kCustomColorTab, customCount > 0);
    SelectColorTab();

    const Key worn = *mSimEditor->GetHairKey(mCategory);
    uint32_t id = static_cast<uint32_t>(mFirstItem) | kFirstItemButton;
    for (size_t i = 0; i < mPageNames.size(); ++i, ++id) {
        const bool isWorn = clothing::SameKey(worn, KeyOf(SkinOf(mItems[id])));
        if (const auto button = FindItemButton(mGrid.Get(), id)) SetPressed(button.Get(), isWorn);
    }
}

// The tab of the hair tone the Sim shows, or the one of the custom colours when no tab has it. An elder has the gray tab in
// place of the others, when the script says so.
void cTSUICASComponentHair::SelectColorTab()
{
    const Key shownTone = *mSimEditor->GetShownHairTone();
    mShowsCustomColors = !IsEmpty(mColorTabs);
    const bool hasGrayTab = mProperties.GetBool(kShowsGrayTab) && GetChildWindowFromIDRecursive(kGrayTab);
    for (uint32_t i = 0; i < kColorTabCount; ++i) {
        const uint32_t id = kFirstColorTab | i;
        ifaces::cIGZWin *const tab = GetChildWindowFromIDRecursive(id);
        if (!tab || tab->GetID() == kCustomColorTab) continue;
        if (clothing::SameKey(ToneOfTab(tab), shownTone)) {
            FrameOf(tab)->SetVisible(1);
            mColorTabs.Select(id, true, false);
            mShowsCustomColors = false;
        } else if (hasGrayTab && GetEditedPartKind() == kEditorElder) {
            if (id == kGrayTab)
                FrameOf(tab)->SetVisible(1);
            else
                FrameOf(tab)->Hide();
        }
    }
    if (mShowsCustomColors) mColorTabs.Select(kCustomColorTab, true, false);
}

// ---- changing the Sim ----

void cTSUICASComponentHair::OnItemButton(uint32_t buttonId)
{
    const auto item = mItems.find(buttonId);
    if (item == mItems.end()) return;
    cITSSkinEntry *const skin = SkinOf(item->second);
    const Key hair = KeyOf(skin);
    const Key worn = *mSimEditor->GetHairKey(mCategory);
    const Key tone = *skin->GetHairTone();
    uint32_t changes = 0;
    if (!clothing::SameKey(tone, *mSimEditor->GetHairTone()) && !clothing::IsZeroKey(tone)) {
        mSimEditor->SetHairTone(&tone);
        changes |= kChangedHairTone;
    }
    if (!clothing::SameKey(hair, worn)) {
        SetHair(hair);
        changes |= kChangedClothes;
    }
    if (changes != 0) mSimEditor->RecordUndoStep(changes);
    UpdateToggles();
}

void cTSUICASComponentHair::SetHair(const Key &hair)
{
    // The categories that have a button, and those the Sim itself is shown in. With everyday hair come all the others.
    constexpr uint32_t kOwnHair = nTSCASCore::kCategoryCasual1 | nTSCASCore::kCategorySwimwear |
                                  nTSCASCore::kCategorySleepwear | nTSCASCore::kCategoryFormal |
                                  nTSCASCore::kCategoryUnderwear | nTSCASCore::kBareCategories |
                                  nTSCASCore::kCategoryAthletic | nTSCASCore::kCategoryOuterwear;
    if (mAllCategories) {
        mSimEditor->SetHairKey(&hair, kEveryCategoryIndex);
        return;
    }
    mSimEditor->SetHairKey(&hair, mCategory);
    if (mCategory != 0) return;
    for (uint32_t category = 0; category < kEveryCategoryIndex; ++category) {
        if (((1u << category) & kOwnHair) == 0) mSimEditor->SetHairKey(&hair, category);
    }
}

void cTSUICASComponentHair::OnColorTab(uint32_t tabId)
{
    if (!IsActive() || mColorTabs.GetSelected() != tabId) return;
    const Key shownTone = *mSimEditor->GetShownHairTone();
    ifaces::cIGZWin *const tab = GetChildWindowFromIDRecursive(tabId);
    if (!tab) return;
    mShowsCustomColors = tabId == kCustomColorTab;
    if (!mShowsCustomColors) {
        const Key tone = ToneOfTab(tab);
        if (clothing::SameKey(tone, kGrayTone) || (!clothing::SameKey(tone, shownTone) && !clothing::IsZeroKey(tone))) {
            mSimEditor->SetHairTone(&tone);
            mSimEditor->RecordUndoStep(kChangedHairTone);
        }
        // The editor tells the panels of the new tone, and that chooses a tab.
        mShowsCustomColors = false;
    }
    SetItemsChanged(true);
    Open();
}

// ---- the outfit categories ----

bool cTSUICASComponentHair::Close()
{
    if (mCategory != 0) {
        mSimEditor->SetActiveCategory(nTSCASCore::kCategoryCasual1);
        mCategory = 0;
        mShownCategory = 0;
        UpdateCategoryButtons();
    }
    return cTSUICASComponent::Close();
}

void cTSUICASComponentHair::UpdateCategoryButtons()
{
    SetChildFlagNotify(GetWindow(), Vanity::kButtonAllCategories, !mAllCategories, 0);
    SetChildFlagNotify(GetWindow(), Vanity::kButtonOneCategory, mAllCategories, 0);
    clothespanel::UpdateCategoryButtons(*this, mCategory, mAllCategories);
}

void cTSUICASComponentHair::OnCategoryButton(uint32_t buttonId)
{
    mShownCategory = mCategory;
    mCategory = Vanity::CategoryOfButton(buttonId);
    mSimEditor->SetCategory(mCategory);
    PressCategoryButton(*this, buttonId);
    mSimEditor->SetActiveCategory(1u << mCategory);
    Open();
}

void cTSUICASComponentHair::OnAllCategoriesButton(uint32_t)
{
    mAllCategories = !mAllCategories;
    mSimEditor->SetAllCategories(mAllCategories);
    UpdateCategoryButtons();
    if (mAllCategories) OnCategoryButton(Vanity::kButtonEveryday);
}

bool __fastcall cTSUICASComponentHairAdapters::QueryInterface(cTSUICASComponentHair *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSUICASComponentHair::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
