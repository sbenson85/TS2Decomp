// cTSUICASComponentClothing (src/ui/cTSUICASComponentClothing.h).
#include "ui/cTSUICASComponentClothing.h"

#include "app/AppInit.h" // HasOptionBits
#include "cas/cTSBinInfo.h"
#include "gz/cRZKeyboard.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "ts/cTSString.h"
#include "ui/CASPartFilters.h"
#include "ui/ClothingDialogShared.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentClothing_vftable=??_7cTSUICASComponentClothing@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentClothing_handler_vftable=??_7cTSUICASComponentClothing@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentClothing_component_vftable=??_7cTSUICASComponentClothing@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentClothing_filter_vftable=??_7cTSUICASComponentClothing@nTSUICAS@@6BcIGZWinMessageFilter@@@")

extern "C" const OwnedVTable ts2_cTSUICASComponentClothing_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentClothing_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentClothing_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentClothing_filter_vftable;

namespace nTSUICAS {
namespace {

using namespace clothespanel;
using namespace nTSCASCore; // the outfits' categories and parts
using Panel = cTSUICASComponentClothing;

// The category of each category tab. The first three are the everyday clothes a Sim can have.
constexpr uint32_t kCategoryOfTab[Panel::kCategoryTabCount] = {
    kCategoryCasual1,   0x2,                0x4,               kCategorySwimwear, kCategorySleepwear, kCategoryFormal,
    kCategoryUnderwear, kCategorySkinTone, kCategoryAthletic, kCategoryOuterwear,
};
// The categories whose tab can be used only when there are clothes for them, and the parts they are looked for in.
constexpr struct {
    uint32_t mTab;
    uint32_t mParts;
} kCheckedTabs[] = {{0, kClothes}, {3, kPartBody}, {4, kPartBody}, {5, kPartBody}, {6, kPartBody}, {8, kPartBody}, {9, kPartBody}};

constexpr uint8_t kPartOfTab[Panel::kPartTabCount] = {kPartTop, kPartBottom, kPartBody};

// The option of a game that has outerwear.
constexpr uint32_t kOptionHasOuterwear = 0x80;

constexpr int kControlKey = 0x11;

struct NoOuterwearTooltip : cTSString {
    NoOuterwearTooltip() { Construct(0xdd, 0x19, 0x7f3a262a, kStringTableType); }
};

} // namespace

const void *cTSUICASComponentClothing::OwnVTable() { return &ts2_cTSUICASComponentClothing_vftable; }
const void *cTSUICASComponentClothing::OwnHandlerVTable() { return &ts2_cTSUICASComponentClothing_handler_vftable; }
const void *cTSUICASComponentClothing::OwnComponentVTable() { return &ts2_cTSUICASComponentClothing_component_vftable; }
const void *cTSUICASComponentClothing::OwnFilterVTable() { return &ts2_cTSUICASComponentClothing_filter_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentClothing::Create() { return new cTSUICASComponentClothing; }

cTSUICASComponentClothing::cTSUICASComponentClothing() : mPart(0) { SetFlags(kOpensOnEveryday | kClosesToEveryday, true); }

cTSUICASComponentClothing::~cTSUICASComponentClothing() noexcept {}

bool cTSUICASComponentClothing::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentClothing::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentClothing *>(this);
    cTSUICASComponentClothing::AddRef();
    return true;
}

bool cTSUICASComponentClothing::Init(cITSUISimEditor *editor)
{
    cTSUICASComponent::Init(editor);
    const cRZAutoRefCount<ifaces::cIGZWin> window(GetChildWindowFromIDRecursive(kGridWindow));
    if (window && window->QueryInterface(cIGZWinGrid::kIID, mGrid.AsPPVoid())) SetUpGrid(mGrid.Get());

    AddTabGroup(&mCategoryTabs);
    AddTabGroup(&mPartTabs);
    const auto onCategoryTab = static_cast<cTSUIButtonHandler>(&cTSUICASComponentClothing::OnCategoryTab);
    mCategoryTabs.Init(Self(), this, kFirstCategoryTab, kCategoryTabCount, kFirstCategoryTab);
    for (uint32_t i = 0; i < kCategoryTabCount; ++i) {
        mCategoryTabs.SetHandlers(kFirstCategoryTab | i, onCategoryTab, onCategoryTab);
        mCategoryTabs.AddWindowToShow(kFirstCategoryTab | i, kFirstCategoryWindow | i);
        mCategoryTabs.AddWindowToHide(kFirstCategoryTab | i, kFirstCategoryWindow | i);
    }
    if (AreFlagsSet(kStartsWithoutCategory)) Deselect(mCategoryTabs);

    const auto onPartTab = static_cast<cTSUIButtonHandler>(&cTSUICASComponentClothing::OnPartTab);
    mPartTabs.Init(Self(), this, kTopTab, kPartTabCount, kTopTab);
    for (uint32_t i = 0; i < kPartTabCount; ++i) mPartTabs.SetHandlers(kTopTab | i, onPartTab, onPartTab);

    mCategory = kNoCategory;
    mPart = kPartTop;
    SetButtonHandler(kNextPageButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentClothing::OnPageButton));
    SetButtonHandler(kPreviousPageButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentClothing::OnPageButton));
    if (SetUpCatalog()) mCatalog->SetTypeMask(kBinClothing);
    SetHeldObject(static_cast<cITSFragmentFilter *>(new cTSClothingFilter));
    return true;
}

bool cTSUICASComponentClothing::Shutdown()
{
    mItems.clear();
    mGrid = nullptr;
    mCollection = nullptr;
    return cTSUICASComponent::Shutdown();
}

// ---- the items -------------------------------------------------------------------------------------------------------

bool cTSUICASComponentClothing::Open()
{
    if (!IsActive()) StartCategory();
    mGrid->ClearAllCells();
    mCollection = nullptr;
    if (!IsActive() || mItemsChanged) ListItems();
    ShowPage();

    SetEnabled(mCategoryTabs, true);
    SetEnabled(mPartTabs, mHasSeparates);
    if (!static_cast<uint8_t>(appinit::HasOptionBits(kOptionHasOuterwear))) {
        SetWindowEnabled(Self(), kOuterwearTab, false);
        cRZAutoRefCount<cIGZWinBtn> tab;
        if (GetChildInterfaceRecursive(kOuterwearTab, cIGZWinBtn::kIID, tab.AsPPVoid())) {
            const cRZString text(NoOuterwearTooltip().mString.ToChar());
            tab->SetTooltip(text.AsInterface());
        }
    }
    return cTSUICASComponent::Open();
}

// The panel comes up with tops, or with whole outfits when the category has no tops, and only the categories there are
// clothes for can be chosen.
void cTSUICASComponentClothing::StartCategory()
{
    mHasSeparates = true;
    SetItemsChanged(true);
    if (mCategory == kNoCategory) mCategory = kCategoryCasual1;

    mPart = kPartTop;
    uint32_t partTab = kTopTab;
    const bool hasTops = HasPartsOf(kPartTop);
    const bool hasBottoms = HasPartsOf(kPartBottom);
    const bool hasBodies = HasPartsOf(kPartBody);
    mHasSeparates = hasTops && hasBottoms && hasBodies;
    if (!hasTops) {
        mPart = kPartBody;
        partTab = kBodyTab;
    }
    for (const auto &[tab, parts] : kCheckedTabs)
        SetWindowEnabled(Self(), kFirstCategoryTab | tab, HasParts(*this, parts, kCategoryOfTab[tab]));
    mPartTabs.Select(partTab, true, false);

    if (!AreFlagsSet(kOpensOnEveryday)) return;
    mCategoryTabs.HideTabWindows(mCategoryTabs.GetSelected());
    mCategoryTabs.Select(kFirstCategoryTab, true, false);
    mCategoryTabs.ShowTabWindows(mCategoryTabs.GetSelected());
}

bool cTSUICASComponentClothing::HasPartsOf(uint32_t part) { return HasParts(*this, part, mCategory); }

bool cTSUICASComponentClothing::HasEveryPart()
{
    const bool hasTops = HasPartsOf(kPartTop);
    const bool hasBottoms = HasPartsOf(kPartBottom);
    const bool hasBodies = HasPartsOf(kPartBody);
    return hasTops && hasBottoms && hasBodies;
}

void cTSUICASComponentClothing::ListItems()
{
    CASItemVector found;
    bool hasSource = true;
    if (mCatalog) {
        mCollection = mCatalog->GetSelectedCollection();
        hasSource = mTabs.GetSelected() == kAllItemsTab || mCatalog->GetCollectionCount() != 0;
    }
    if (hasSource) FindParts(*this, mCollection.Get(), found, GetHairTone(*this), mPart, mCategory);

    mItemNames.clear();
    mItems.clear();
    int32_t count = 0;
    for (const CASItem &item : found) {
        cITSSkinEntry *const skin = SkinOf(item);
        if (!skin) continue;
        mItemNames.push_back(SkinText("skin_0x%x_0x%x", skin));
        mItems[static_cast<uint32_t>(count) | kFirstItemButton] = item;
        ++count;
    }
    SetItemsChanged(false);
    UpdatePager(count, static_cast<int32_t>(GetItemsPerPage()), kNextPageButton, kPreviousPageButton, kPageScrollbar);
}

void cTSUICASComponentClothing::ShowPage()
{
    const PageStyle *const style = GetPageStyle();
    const uint32_t script = style ? mProperties.GetNumber(style->mThumbnailScript, true) : 0;
    ItemCells cells(mGrid.Get(), style ? mProperties.GetNumber(style->mColumnCount, false) : 0);
    auto index = static_cast<uint32_t>(mFirstItem);
    for (const cRZString &name : mPageNames) {
        const uint32_t id = index++ | kFirstItemButton;
        const CASItem &item = mItems[id];
        const cRZAutoRefCount<ifaces::cIGZWin> window = AddSkinThumbnail(*this, name, id, item, IsWorn(item), script, false);
        SetButtonHandler(id, static_cast<cTSUIButtonHandler>(&cTSUICASComponentClothing::OnItemButton));
        if (!window) continue;
        cells.Add(window.Get());
        SetUserDataOfTree(window.Get(), GetWindow());
    }
}

auto cTSUICASComponentClothing::GetPageStyle() const -> const PageStyle *
{
    static constexpr PageStyle kTops{"kClothingBinNumTopPerPage", "kClothingBinNumTopColumns", "kClothingBinTopsThumbnail"};
    static constexpr PageStyle kBodies{"kClothingBinNumBodyPerPage", "kClothingBinNumBodyColumns", "kClothingBinBodyThumbnail"};
    static constexpr PageStyle kBottoms{"kClothingBinNumBottomPerPage", "kClothingBinNumBottomColumns",
                                        "kClothingBinBottomsThumbnail"};
    switch (mPart) {
    case kPartTop: return &kTops;
    case kPartBody: return &kBodies;
    case kPartBottom: return &kBottoms;
    default: return nullptr;
    }
}

uint32_t cTSUICASComponentClothing::GetItemsPerPage() const
{
    const PageStyle *const style = GetPageStyle();
    return style ? mProperties.GetNumber(style->mItemsPerPage, false) : 0;
}

void cTSUICASComponentClothing::OnPageButton(uint32_t buttonId)
{
    Scroll(static_cast<int32_t>(GetItemsPerPage()), buttonId == kNextPageButton, kNextPageButton, kPreviousPageButton,
           kPageScrollbar);
}

// ---- what is worn ----------------------------------------------------------------------------------------------------

bool cTSUICASComponentClothing::IsWorn(const CASItem &item) { return mSimEditor->WearsPart(KeyOf(SkinOf(item)), mPart, mCategory); }

bool cTSUICASComponentClothing::GetSelectedKey(Key *key)
{
    auto index = static_cast<uint32_t>(mFirstItem);
    for (size_t i = 0; i < mPageNames.size(); ++i) {
        const auto item = mItems.find(index++ | kFirstItemButton);
        if (item == mItems.end() || !IsWorn(item->second)) continue;
        *key = KeyOf(SkinOf(item->second));
        return true;
    }
    return false;
}

void cTSUICASComponentClothing::OnItemButton(uint32_t buttonId)
{
    const auto item = mItems.find(buttonId);
    if (item == mItems.end()) return;
    // For testers: with the control key down the item goes over the bare body.
    uint32_t category = mCategory;
    if (mSimEditor->ShowsHiddenContent() && cRZKeyboard::AsyncKeyDown(kControlKey)) category = kCategoryNakedOverlay;

    const Key key = KeyOf(SkinOf(item->second));
    if (!mSimEditor->WearsPart(key, mPart, category) || category == kCategoryNakedOverlay) {
        mSimEditor->WearPart(key, category, mPart);
        mSimEditor->RecordUndoStep(kChangedCategory);
    }
    UpdateToggles();
}

void cTSUICASComponentClothing::UpdateToggles()
{
    auto index = static_cast<uint32_t>(mFirstItem);
    for (size_t i = 0; i < mPageNames.size(); ++i) {
        const uint32_t id = index++ | kFirstItemButton;
        const bool isWorn = IsWorn(mItems[id]);
        if (const auto button = FindItemButton(mGrid.Get(), id)) SetPressed(button.Get(), isWorn);
    }
}

void cTSUICASComponentClothing::NotifyPanels(uint32_t event)
{
    cTSUICASComponent::NotifyPanels(event);
    if (event & (kChangedAge | kChangedGender)) {
        SetItemsChanged(true);
        Open();
    } else if (event & kChangedCategory) {
        UpdateToggles();
    }
}

// ---- the tabs --------------------------------------------------------------------------------------------------------

bool cTSUICASComponentClothing::Close()
{
    Deselect(mCategoryTabs);
    mCategory = kNoCategory;
    if (AreFlagsSet(kClosesToEveryday)) mSimEditor->SetActiveCategory(kCategoryCasual1);
    return cTSUICASComponent::Close();
}

void cTSUICASComponentClothing::OnCategoryTab(uint32_t tabId)
{
    if (mCategoryTabs.GetSelected() != tabId) return;
    const uint32_t tab = tabId - kFirstCategoryTab;
    if (tab < kCategoryTabCount && mCategory != kCategoryOfTab[tab]) {
        mCategory = kCategoryOfTab[tab];
        SetItemsChanged(true);
    }
    if (!mItemsChanged) return;
    if (tab < kEverydayTabCount) {
        mHasSeparates = HasEveryPart();
    } else {
        // The clothes of the other categories cover all of the body.
        mPartTabs.Select(kBodyTab, true, true);
        mHasSeparates = false;
    }
    SetEnabled(mPartTabs, mHasSeparates);
    Open();
    mSimEditor->SetActiveCategory(mCategory);
}

void cTSUICASComponentClothing::OnPartTab(uint32_t tabId)
{
    if (mPartTabs.GetSelected() != tabId) return;
    const uint32_t tab = tabId - kTopTab;
    if (tab < kPartTabCount && mPart != kPartOfTab[tab]) {
        mPart = kPartOfTab[tab];
        SetItemsChanged(true);
    }
    if (mItemsChanged) Open();
}

bool __fastcall cTSUICASComponentClothingAdapters::QueryInterface(cTSUICASComponentClothing *self, void *, uint32_t riid,
                                                                  void **ppv)
{
    return self->cTSUICASComponentClothing::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
