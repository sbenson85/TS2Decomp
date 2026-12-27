// cTSUICASComponentOverlays (src/ui/cTSUICASComponentOverlays.h).
#include "ui/cTSUICASComponentOverlays.h"

#include "cas/AgeBits.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimFragment.h"
#include "cas/cTSSkinFilters.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cIGZWinScrollbar2.h"
#include "misc/HexParse.h" // ParseGuidText
#include "rz/cRZIniFile.h" // TrimBoth, SplitOff
#include "ts/cTSFamily.h"
#include "ts/cTSString.h"
#include "ts/cTSTradeableRewardsService.h"
#include "ui/OverlayThumbnail.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cTSUICASComponentBin.h" // GetFragmentTooltip

#include <algorithm>
#include <cstdlib>

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentOverlays_vftable=??_7cTSUICASComponentOverlays@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentOverlays_handler_vftable=??_7cTSUICASComponentOverlays@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentOverlays_component_vftable=??_7cTSUICASComponentOverlays@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentOverlays_filter_vftable=??_7cTSUICASComponentOverlays@nTSUICAS@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentOverlays_overlays_vftable=??_7cTSUICASComponentOverlays@nTSUICAS@@6B@")

extern "C" const OwnedVTable ts2_cTSUICASComponentOverlays_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentOverlays_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentOverlays_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentOverlays_filter_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentOverlays_overlays_vftable;

namespace nTSUICAS {
namespace {

using nTSCASCore::CASItem;
using nTSCASCore::CASItemVector;
using nTSCASCore::cITSBinInfo;
using nTSCASCore::cITSMeshOverlayEntry;
using nTSCASCore::cITSSimFragment;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::cITSTextureOverlayEntry;

constexpr uint32_t kThumbnailScript = 0xcb980e53; // when the panel's own script names none

// The settings of the panel's script.
constexpr const char *kSubtypes = "kOverlaySubType"; // numbers with ";" between them, as the next
constexpr const char *kLayers = "kOverlayBinIndex";
constexpr const char *kJewelryBinName = "kJewelryBinFilePrimary";
constexpr const char *kHasRemoveButton = "kUseRemoveOverlaysButton";
constexpr const char *kDisablesItems = "kOverlayHasDisabledStates";
constexpr const char *kItemsPerPage = "kOverlayGridNumPerPage";
constexpr const char *kColumnCount = "kOverlayGridNumColumns";
constexpr const char *kThumbnailScriptSetting = "kOverlayThumbnailScriptId";
constexpr const char *kKeepsBody = "kCASThumbnailSaveAndRestoreBPS";

// The windows of the panel's script.
constexpr uint32_t kNoneFoundWindow = 0xaa;
constexpr uint32_t kNoItemsWindow = 0xada5fb35;
constexpr uint32_t kItemsWindow = 0xada5fb3d; // takes clicks only when there are items
// The controls of a thumbnail's script.
constexpr uint32_t kThumbnailRemoveSign = 3;
constexpr uint32_t kThumbnailDisabledSign = 0xaa;

constexpr int32_t kFullStrength = 255;
constexpr uint32_t kHumanSpecies = 1; // cTSCommonSkinFilterBase::SetSpecies
constexpr uint16_t kNoProduct = 0xffff;

struct RemoveButtonTooltip : cTSString {
    RemoveButtonTooltip() { Construct(0x87, 0x19, 0x7f549c7f, kStringTableType); }
};

cITSSkinEntryBase *OverlayOf(const CASItem &item)
{
    return static_cast<cITSSkinEntryBase *>(item.refs[CASItem::kRefOverlay].Get());
}

// What a skin entry is besides, null when it is not one.
template <class Entry> cRZAutoRefCount<Entry> EntryAs(cITSSkinEntryBase *overlay)
{
    cRZAutoRefCount<Entry> entry;
    if (overlay) overlay->QueryInterface(Entry::kInterfaceId, entry.AsPPVoid());
    return entry;
}

cRZString CaptionOf(ifaces::cIGZWin *window) { return cRZString(As<cIGZString>(window->GetCaption())->ToChar()); }

cITSTradeableRewardsService *Rewards()
{
    using Service = cTSTradeableRewardsService;
    return CachedService<cITSTradeableRewardsService, ts2_rva_10faf90, Service::kServiceId, Service::kIid>();
}

} // namespace

const void *cTSUICASComponentOverlays::OwnVTable() { return &ts2_cTSUICASComponentOverlays_vftable; }
const void *cTSUICASComponentOverlays::OwnHandlerVTable() { return &ts2_cTSUICASComponentOverlays_handler_vftable; }
const void *cTSUICASComponentOverlays::OwnComponentVTable() { return &ts2_cTSUICASComponentOverlays_component_vftable; }
const void *cTSUICASComponentOverlays::OwnFilterVTable() { return &ts2_cTSUICASComponentOverlays_filter_vftable; }
const void *cTSUICASComponentOverlays::OwnOverlaysVTable() { return &ts2_cTSUICASComponentOverlays_overlays_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentOverlays::Create() { return new cTSUICASComponentOverlays; }

// DEVIATION(init): 0x5f94f3 leaves the categories, the jewelry's layer and the unknown words as the memory had them.
cTSUICASComponentOverlays::cTSUICASComponentOverlays()
    : mIsClicked(false), mHasRemoveButton(false), mDisablesItems(false), mHasOverlay(false), mClickedItem(0),
      mUnidentified29c(0), mCategory(0), mPreviousCategory(0), mJewelryLayer(0), mUnidentified334(0)
{
}

cTSUICASComponentOverlays::~cTSUICASComponentOverlays() noexcept {}

bool cTSUICASComponentOverlays::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentOverlays::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentOverlays *>(this);
    cTSUICASComponentOverlays::AddRef();
    return true;
}

bool cTSUICASComponentOverlays::Init(cITSUISimEditor *editor)
{
    cTSUICASComponent::Init(editor);
    LoadProperties(kSettings);
    mIsClicked = false;
    mHasOverlay = false;
    mClickedItem = 0;
    mJewelryBin.Assign(nullptr);

    const cRZAutoRefCount<ifaces::cIGZWin> window(GetChildWindowFromIDRecursive(kItemGrid));
    if (window && window->QueryInterface(cIGZWinGrid::kIID, mGrid.AsPPVoid())) SetUpGrid(mGrid.Get());
    if (mProperties.Has(kSubtypes)) {
        const std::list<uint32_t> subtypes = ReadNumbers(kSubtypes);
        SetSubtypes(&subtypes);
    }
    if (mProperties.Has(kLayers)) {
        const std::list<uint32_t> layers = ReadNumbers(kLayers);
        SetLayers(&layers);
    }
    if (mProperties.Has(kJewelryBinName)) SetJewelryBin(mProperties.GetText(kJewelryBinName));
    mHasRemoveButton = mProperties.GetBool(kHasRemoveButton);
    mDisablesItems = mProperties.GetBool(kDisablesItems);

    cRZAutoRefCount<cIGZWinScrollbar2> slider;
    if (GetChildInterfaceRecursive(kStrengthSlider, cIGZWinScrollbar2::kIID, slider.AsPPVoid())) {
        // The end of a scroll bar's range is as much further as it shows at a time.
        int32_t shown = 5;
        slider->GetVisibleRange(&shown);
        slider->SetMinValue(0, true);
        slider->SetMaxValue(shown + kFullStrength, false);
        slider->SetValue(shown + kFullStrength, false);
    }
    SetButtonHandler(kNextItemsButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentOverlays::OnPageButton));
    SetButtonHandler(kPreviousItemsButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentOverlays::OnPageButton));
    return true;
}

// The numbers of a setting up to the first that is empty, and what comes after that one as one more.
std::list<uint32_t> cTSUICASComponentOverlays::ReadNumbers(const char *setting) const
{
    std::list<uint32_t> numbers;
    const auto addNumber = [&](cRZString &text) {
        rzini::TrimBoth(text);
        if (text.IsEmpty()) return false;
        numbers.push_back(static_cast<uint32_t>(std::atoi(text.ToChar())));
        return true;
    };
    cRZString rest(mProperties.GetText(setting));
    cRZString number;
    do {
        rzini::SplitOff(rest, ";", number);
    } while (addNumber(number));
    addNumber(rest);
    return numbers;
}

bool cTSUICASComponentOverlays::Shutdown()
{
    mTarget.Assign(nullptr);
    mItems.clear();
    mItemWindows.clear();
    mGrid.Assign(nullptr);
    mJewelryBin.Assign(nullptr);
    return cTSUICASComponent::Shutdown();
}

void cTSUICASComponentOverlays::SetJewelryBin(const char *name)
{
    if (name)
        mCASSystem->FindBinByName(name, cITSBinInfo::kInterfaceId, mJewelryBin.AsPPVoid());
    else
        mJewelryBin.Assign(nullptr);
}

void cTSUICASComponentOverlays::SetSubtypes(const std::list<uint32_t> *subtypes)
{
    SetItemsChanged(true);
    mSubtypes.clear();
    mSubtypes.insert(subtypes->begin(), subtypes->end());
}

void cTSUICASComponentOverlays::SetLayers(const std::list<uint32_t> *layers)
{
    SetItemsChanged(true);
    mLayers.clear();
    mLayers.insert(layers->begin(), layers->end());
}

void cTSUICASComponentOverlays::SetHousehold(cITSFamily *household) { mHousehold.Assign(household); }

void cTSUICASComponentOverlays::SetChosenFamily(const Key *family)
{
    mChosenFamily = *family;
    UpdateToggles();
}

bool cTSUICASComponentOverlays::Update(uint32_t time)
{
    cTSUICASComponent::Update(time);
    if (mIsClicked) {
        ClickItem(mClickedItem);
        mIsClicked = false;
    }
    return true;
}

bool cTSUICASComponentOverlays::Close()
{
    mJewelryChosen.clear();
    return cTSUICASComponent::Close();
}

void cTSUICASComponentOverlays::NotifyPanels(uint32_t event)
{
    cTSUICASComponent::NotifyPanels(event);
    if (event & (kChangedAge | kChangedGender | kChangedHairTone)) {
        SetItemsChanged(true);
        if (HasSubtype(kJewelry)) UpdateJewelryToggles();
        Open();
    } else if (event & (kChangedLook | kChangedEyeColor)) {
        UpdateToggles();
    }
}

// ---- the strength ----

bool cTSUICASComponentOverlays::SetStrength(int32_t strength, bool isShown)
{
    cRZAutoRefCount<cIGZWinScrollbar2> slider;
    if (!mTarget || !GetChildInterfaceRecursive(kStrengthSlider, cIGZWinScrollbar2::kIID, slider.AsPPVoid())) return false;
    slider->SetValue(strength, false);
    if (isShown)
        slider->GetWindow()->SetVisible(1);
    else
        slider->GetWindow()->Hide();
    return true;
}

int32_t cTSUICASComponentOverlays::GetStrength()
{
    cRZAutoRefCount<cIGZWinScrollbar2> slider;
    if (!mTarget || !GetChildInterfaceRecursive(kStrengthSlider, cIGZWinScrollbar2::kIID, slider.AsPPVoid())) {
        return kFullStrength;
    }
    return std::clamp(slider->Value(), 0, kFullStrength);
}

void cTSUICASComponentOverlays::SendToTarget(int32_t command, uint32_t value)
{
    WindowMessage message{WindowMessage::kCommand, {command}, {static_cast<int32_t>(GetID())}, value};
    mTarget->GetWindow()->DoMessage(AsTargetMessage(&message));
}

bool cTSUICASComponentOverlays::DoMessage(cGZMessage *message)
{
    const WindowMessage &moved = *AsWindowMessage(message);
    if (moved.id != kScrollbarMoved || static_cast<uint32_t>(moved.param2) != kStrengthSlider)
        return cTSUICASComponent::DoMessage(message);
    if (mTarget) SendToTarget(kStrengthChanged, moved.param3);
    return true;
}

// ---- the items ----

bool cTSUICASComponentOverlays::Open()
{
    mClickedItem = 0;
    mIsClicked = false;
    if (!mGrid) return false;
    mGrid->ClearAllCells();
    mItemWindows.clear();
    if (!IsActive() || mItemsChanged) {
        const CASItemVector found = FindOverlays();
        SetChildFlagNotify(As<ifaces::cIGZWin>(this), kNoneFoundWindow, found.empty(), 0);
        if (found.empty()) return true;
        ListItems(found);
    }
    ShowPage();
    return cTSUICASComponent::Open();
}

// The overlays that fit the edited Sim. Of jewelry, only what goes with clothes of the category. With a household, only
// what it has bought.
CASItemVector cTSUICASComponentOverlays::FindOverlays()
{
    constexpr uint32_t kAllFlags = 0xffffffffu;
    constexpr uint32_t kFlagsButHidden = 0xfffffffeu;
    const Key hairTone = *static_cast<const Key *>(BodyPartSystem()->GetBlockC8());
    const Key skinTone = *mSimEditor->GetSkinTone();
    const bool isJewelry = HasSubtype(kJewelry);
    CASItemVector found;
    mCASSystem->GetCosmetics(isJewelry ? mJewelryBin.Get() : nullptr, &found, nTSCASCore::PartKindBit(GetEditedPartKind()),
                             nTSCASCore::PartSubKindCode(GetEditedPartSubKind()), AgeIndexBit(GetEditedAgeIndex()),
                             clothing::AsSkinKey(&skinTone),
                             clothing::IsZeroKey(hairTone) ? nullptr : clothing::AsSkinKey(&hairTone), nullptr,
                             isJewelry ? 1u << mCategory : kAllFlags,
                             mSimEditor->ShowsHiddenContent() ? kAllFlags : kFlagsButHidden);
    if (!mHousehold) return found;
    CASItemVector bought;
    for (const CASItem &item : found) {
        if (!OverlayOf(item)) continue;
        const Key key = OverlayOf(item)->GetKey();
        if (mHousehold->HasObjectInGroup1(reinterpret_cast<const FamilyKey *>(&key))) bought.push_back(item);
    }
    return bought;
}

bool cTSUICASComponentOverlays::ListsOverlay(SkinEntry *overlay) const
{
    const auto isListed = [&](uint32_t subtype, uint32_t layer) {
        return HasSubtype(subtype) && (mLayers.empty() || mLayers.count(layer) != 0);
    };
    if (const auto texture = EntryAs<cITSTextureOverlayEntry>(overlay)) return isListed(texture->GetSubtype(), texture->GetBin());
    if (const auto mesh = EntryAs<cITSMeshOverlayEntry>(overlay)) return isListed(mesh->GetSubtype(), mesh->GetBin());
    return false;
}

// The items and their names again, one for each family of overlays, after the one that takes them off (an empty name).
void cTSUICASComponentOverlays::ListItems(const CASItemVector &found)
{
    mItemNames.clear();
    mItems.clear();
    mHasOverlay = false;
    ItemFamilies families;
    for (const CASItem &item : found) {
        if (ListsOverlay(OverlayOf(item))) families.Add(*OverlayOf(item)->GetFamily(), item);
    }

    if (mHasRemoveButton && !families.InOrder().empty()) mItemNames.push_back(cRZString());
    uint32_t index = mHasRemoveButton ? 1 : 0;
    for (const ItemFamilies::Family &family : families.InOrder()) {
        const cRZString name = KeyText(family.mKey);
        mItems[index++ | kFirstItemButton] = family.mItems;
        mItemNames.push_back(name);
        mHasOverlay |= IsOnOrChosen(name, OverlayOf(family.mItems.front()));
    }
    SetItemsChanged(false);
    UpdatePager(static_cast<int32_t>(index), static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)),
                kNextItemsButton, kPreviousItemsButton, kItemScrollbar);
    if (ifaces::cIGZWin *const window = GetChildWindowFromIDRecursive(kNoItemsWindow))
        window->SetFlag(kFlagVisible, mItemNames.empty());
    if (ifaces::cIGZWin *const window = GetChildWindowFromIDRecursive(kItemsWindow))
        window->SetFlag(kFlagEnabled, !mItemNames.empty());
}

// What AddThumbnail is given for an item.
struct cTSUICASComponentOverlays::Thumbnail {
    bool mIsOn = false;
    bool mIsDisabled = false;
    bool mIsCustom = false;
    uint16_t mProduct = kNoProduct;
    cRZString mTooltip;
    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> mContext;
    cRZAutoRefCount<cIGZBuffer> mImage;
};

void cTSUICASComponentOverlays::ShowPage()
{
    const bool showsHidden = mSimEditor->ShowsHiddenContent();
    const uint32_t ownScript = mProperties.GetNumber(kThumbnailScriptSetting, true);
    GridFiller cells(mGrid.Get(), mProperties.GetNumber(kColumnCount, false));
    uint32_t id = static_cast<uint32_t>(mFirstItem) | kFirstItemButton;
    for (const cRZString &name : mPageNames) {
        const bool isRemoveButton = name.IsEmpty() && mHasRemoveButton;
        Thumbnail thumbnail;
        if (isRemoveButton) {
            thumbnail.mIsOn = !mHasOverlay;
            thumbnail.mTooltip.Copy(RemoveButtonTooltip().mString);
        } else {
            DescribeItem(name, mItems[id], showsHidden, thumbnail);
        }

        cRZAutoRefCount<ifaces::cIGZWin> window;
        AddThumbnail(&name, id, true, thumbnail.mIsOn, ownScript != 0 ? ownScript : kThumbnailScript, window.AsPPVoid(),
                     thumbnail.mContext.Get(), &thumbnail.mTooltip, thumbnail.mProduct, thumbnail.mImage.Get(),
                     thumbnail.mIsCustom);
        const auto handler =
            thumbnail.mIsDisabled ? &cTSUICASComponentOverlays::OnDisabledItemButton : &cTSUICASComponentOverlays::OnItemButton;
        SetButtonHandler(id, static_cast<cTSUIButtonHandler>(handler));
        if (window) {
            SetChildFlagNotify(window.Get(), kThumbnailRemoveSign, isRemoveButton, 1);
            if (mDisablesItems) SetChildFlagNotify(window.Get(), kThumbnailDisabledSign, thumbnail.mIsDisabled, 1);
            cells.Add(window.Get());
            mItemWindows.Add(window.Get(), GetWindow(), 0.0f, 0.0f, 0.0f, false);
        }
        ++id;
    }
}

void cTSUICASComponentOverlays::DescribeItem(const cRZString &name, const CASItemVector &items, bool showsHidden,
                                             Thumbnail &thumbnail)
{
    const CASItem &item = items.front();
    SkinEntry *const overlay = OverlayOf(item);
    thumbnail.mIsOn = IsOnOrChosen(name, overlay);
    const Key key = overlay->GetKey();
    CreateOverlayThumbnailContext(&key, GetEditedPartKind(), GetEditedPartSubKind(), GetEditedAgeIndex(),
                                  cITSUIThumbnailFactoryCASContext::kIid, thumbnail.mContext.AsPPVoid());
    if (mProperties.Has(kKeepsBody)) thumbnail.mContext->SetKeepBody(mProperties.GetBool(kKeepsBody));

    auto *const fragment = static_cast<cITSSimFragment *>(item.refs[CASItem::kRefFragment].Get());
    thumbnail.mProduct = overlay->GetProduct();
    if (thumbnail.mProduct == 0 || showsHidden) GetFragmentTooltip(fragment, &thumbnail.mTooltip, showsHidden);
    if (fragment) {
        LoadImageByKey(&fragment->GetIconKey(), cIGZBuffer::kIid, thumbnail.mImage.AsPPVoid());
        cITSTradeableRewardsService *const rewards = Rewards();
        thumbnail.mIsCustom = rewards && rewards->IsMappedValue(&fragment->GetBinKey());
    }
    thumbnail.mIsDisabled = mDisablesItems && GetEditedAgeIndex() != kEditorHuman && !CanBeSeen(items);
}

// What a pet wears can hide the parts an overlay is on.
bool cTSUICASComponentOverlays::CanBeSeen(const CASItemVector &items)
{
    uint32_t parts = 0;
    for (const CASItem &item : items) parts |= OverlayOf(item)->GetParts();
    return (parts & mSimEditor->GetAllowedParts()) != 0;
}

void cTSUICASComponentOverlays::OnPageButton(uint32_t buttonId)
{
    if (buttonId != kPreviousItemsButton && buttonId != kNextItemsButton) return;
    Scroll(static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)), buttonId == kNextItemsButton, kNextItemsButton,
           kPreviousItemsButton, kItemScrollbar);
}

// ---- what is on or chosen ----

// The overlay of an item, null for the button that takes them off. All of a family are one item: the first will do.
cITSSkinEntryBase *cTSUICASComponentOverlays::OverlayOfItem(uint32_t id) const
{
    const auto item = mItems.find(id);
    return item != mItems.end() ? OverlayOf(item->second.front()) : nullptr;
}

bool cTSUICASComponentOverlays::IsOnSim(const cRZString &name)
{
    return BodyPartSystem()->IsGuidApplied(GetEditedPartKind(), GetEditedPartSubKind(), name.ToChar()) != 0;
}

bool cTSUICASComponentOverlays::IsOnOrChosen(const cRZString &name, SkinEntry *overlay)
{
    return mTarget ? clothing::SameKey(*overlay->GetFamily(), mChosenFamily) : IsOnSim(name);
}

bool cTSUICASComponentOverlays::GetSelectedKey(Key *)
{
    uint32_t id = static_cast<uint32_t>(mFirstItem) | kFirstItemButton;
    for (const cRZString &name : mPageNames) {
        SkinEntry *const overlay = OverlayOfItem(id++);
        if (overlay && IsOnOrChosen(name, overlay)) return true;
    }
    return false;
}

void cTSUICASComponentOverlays::UpdateToggles()
{
    const cRZString chosen = KeyText(mChosenFamily);
    if (mTarget) {
        mHasOverlay = !clothing::IsZeroKey(mChosenFamily);
    } else if (mHasRemoveButton) {
        mHasOverlay = std::any_of(mItemNames.begin(), mItemNames.end(),
                                  [&](const cRZString &name) { return !name.IsEmpty() && IsOnSim(name); });
    }
    for (const auto &[id, item] : mItemWindows) {
        cRZAutoRefCount<cIGZWinBtn> button;
        if (!item.mWindow->GetChildInterface(item.mWindow->GetID(), cIGZWinBtn::kIID, button.AsPPVoid())) continue;
        const cRZString name = CaptionOf(item.mWindow);
        if (name.IsEmpty())
            SetButtonOn(button.Get(), !mHasOverlay);
        else if (mTarget)
            SetButtonOn(button.Get(), mHasOverlay && name.IsEqual(chosen.ToChar(), 0xffffffffu, true));
        else
            SetButtonOn(button.Get(), IsOnSim(name));
    }
}

void cTSUICASComponentOverlays::UpdateJewelryToggles()
{
    const SimOverlayKeys &worn = *mSimEditor->GetOverlayKeys(mCategory);
    uint32_t id = static_cast<uint32_t>(mFirstItem) | kFirstItemButton;
    for (size_t i = 0; i < mPageNames.size(); ++i, ++id) {
        SkinEntry *const overlay = OverlayOfItem(id);
        if (!overlay) continue;
        bool isWorn = false;
        if (const auto mesh = EntryAs<cITSMeshOverlayEntry>(overlay)) {
            // DEVIATION(ub-fix): 0x5fbb53 compares what follows the map's head node when nothing is worn in the layer.
            const auto inLayer = worn.find(mesh->GetBin());
            isWorn = inLayer != worn.end() && clothing::SameKey(inLayer->second, overlay->GetKey());
        }
        ifaces::cIGZWin *const window = clothing::FindChild(mGrid->GetWindow(), id);
        cRZAutoRefCount<cIGZWinBtn> button;
        if (window && window->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid()))
            SetButtonOn(button.Get(), isWorn);
    }
}

// ---- putting overlays on the Sim -------------------------------------------------------------------------------------

// The next Update does what a click asks for: that can make the button again.
void cTSUICASComponentOverlays::OnItemButton(uint32_t buttonId)
{
    mClickedItem = buttonId;
    mIsClicked = true;
}

void cTSUICASComponentOverlays::ClickItem(uint32_t id)
{
    const auto item = mItemWindows.find(id);
    if (item == mItemWindows.end() || !item->second.mWindow) return;
    const cRZString name = CaptionOf(item->second.mWindow);
    const cRZAutoRefCount<ifaces::cIGZWin> window(clothing::FindChild(item->second.mWindow, id));
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!window || !window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) return;
    if (mTarget)
        ChooseForTarget(id, name);
    else if (name.IsEmpty())
        TakeAllOff();
    else
        ToggleOnSim(id, name, button.Get());
    UpdateToggles();
}

void cTSUICASComponentOverlays::ChooseForTarget(uint32_t id, const cRZString &name)
{
    if (name.IsEmpty()) {
        mHasOverlay = false;
        mChosenFamily = *nTSCASCore::GetZeroResourceKey();
    } else if (SkinEntry *const overlay = OverlayOfItem(id)) {
        mChosenFamily = *overlay->GetFamily();
        mHasOverlay = true;
    }
    SendToTarget(kFamilyChosen, 0);
}

void cTSUICASComponentOverlays::TakeAllOff()
{
    mHasOverlay = false;
    bool hasChanged = false;
    for (const cRZString &name : mItemNames) {
        if (name.IsEmpty() || !IsOnSim(name)) continue;
        TakeOff(name);
        hasChanged = true;
    }
    if (hasChanged) ShowOnSim(kChangedLook);
}

void cTSUICASComponentOverlays::ToggleOnSim(uint32_t id, const cRZString &name, cIGZWinBtn *button)
{
    const bool wasOn = IsOnSim(name);
    SkinEntry *const overlay = OverlayOfItem(id);
    const auto texture = EntryAs<cITSTextureOverlayEntry>(overlay);
    const bool isEyeColor = texture && texture->GetSubtype() == kEyeColor;
    const bool isJewelry = overlay && HasSubtype(kJewelry);
    if (isJewelry) WearJewelry(overlay);

    if (button->IsOn() == wasOn) {
        if (isJewelry) ShowOnSim(kChangedLook);
    } else if (isEyeColor && wasOn) {
        button->SetOn(); // a Sim has some colour of eyes
    } else if (isEyeColor) {
        Key color;
        hexparse::ParseGuidText(&color, name.ToChar());
        mSimEditor->SetEyeColor(&color);
        ShowOnSim(kChangedLook | kChangedEyeColor);
    } else {
        if (wasOn) {
            TakeOff(name);
        } else {
            mHasOverlay = true;
            BodyPartSystem()->ApplyGuidText(name.ToChar(), true, false);
        }
        ShowOnSim(kChangedLook);
    }
}

// The outfit category the editor changes jewelry in.
uint32_t cTSUICASComponentOverlays::EditedCategory()
{
    return mSimEditor->GetAllCategories() ? kEveryCategoryIndex : mCategory;
}

// Puts a piece of jewelry in the Sim's outfits in place of what is worn there.
void cTSUICASComponentOverlays::WearJewelry(SkinEntry *overlay)
{
    const auto mesh = EntryAs<cITSMeshOverlayEntry>(overlay);
    if (!mesh) return;
    mJewelryLayer = mesh->GetBin();
    mJewelryChosen[mCategory][mJewelryLayer] = *mesh->GetFamily();
    mSimEditor->SetOverlayKey(overlay->GetKey(), mJewelryLayer, EditedCategory());
}

void cTSUICASComponentOverlays::TakeOff(const cRZString &name)
{
    BodyPartSystem()->ApplyGuidText(name.ToChar(), false, false);
    if (GetEditedAgeIndex() == kEditorHuman) ForgetJewelry(GetEditedPartKind(), GetEditedPartSubKind(), name.ToChar());
}

void cTSUICASComponentOverlays::ForgetJewelry(uint32_t partKind, uint32_t partSubKind, const char *name)
{
    Key family;
    hexparse::ParseGuidText(&family, name);
    nTSCASCore::cITSCASBodyPartSystem *const body = BodyPartSystem();
    const cRZAutoRefCount<nTSCASCore::cTSOverlayFilter> filter(new nTSCASCore::cTSOverlayFilter);
    filter->Reset();
    filter->SetAges(nTSCASCore::PartKindBit(partKind));
    filter->SetGenders(nTSCASCore::PartSubKindCode(partSubKind));
    filter->SetSpecies(kHumanSpecies);
    filter->SetSkinTone(*static_cast<const Key *>(body->GetBlockB8()));
    filter->SetHairTone(*static_cast<const Key *>(body->GetBlockC8()));
    filter->SetFamily(family);
    nTSCASCore::SkinPtrVector found;
    clothing::SkinCatalog()->FindOverlayPropsMatching(&found, static_cast<nTSCASCore::cITSSkinBaseFilter *>(filter.Get()), true,
                                                      1);
    for (void *const entry : found) {
        const auto mesh = EntryAs<cITSMeshOverlayEntry>(static_cast<SkinEntry *>(entry));
        if (mesh && mesh->GetSubtype() == kJewelry) mSimEditor->SetOverlayKey(Key{}, mesh->GetBin(), EditedCategory());
    }
}

// What the editor and the Sim's model need after a change of the body part system's overlays.
void cTSUICASComponentOverlays::ShowOnSim(int32_t changes)
{
    BodyPartSystem()->ApplyAll(GetEditedPartKind(), GetEditedPartSubKind(), 1, 0, 0, 0);
    mSimEditor->MarkChanged(changes);
    mSimEditor->RecordUndoStep(static_cast<uint32_t>(changes));
    mSimEditor->DressModel();
}

// The Sim changes into clothes of another category: the jewelry chosen for the last goes and this one's comes.
void cTSUICASComponentOverlays::SetCategory(uint32_t category)
{
    mPreviousCategory = mCategory;
    mCategory = category;
    if (IsActive() && mCategory == mPreviousCategory) return;
    SetItemsChanged(true);
    mPageNames.clear();
    UpdateJewelryToggles();
    mSimEditor->MarkChanged(kChangedLook);
    mSimEditor->DressModel();
    WearCategoryJewelry(mPreviousCategory, false);
    WearCategoryJewelry(mCategory, true);
    ShowOnSim(kChangedLook);
    UpdateToggles();
}

void cTSUICASComponentOverlays::WearCategoryJewelry(uint32_t category, bool on)
{
    for (const auto &[layer, family] : mJewelryChosen[category]) {
        if (layer < kFirstJewelryLayer || layer > kLastJewelryLayer || clothing::IsZeroKey(family)) continue;
        BodyPartSystem()->ApplyPartGuid(&family.type, on, false);
    }
}

bool __fastcall cTSUICASComponentOverlaysAdapters::QueryInterface(cTSUICASComponentOverlays *self, void *, uint32_t riid,
                                                                  void **ppv)
{
    return self->cTSUICASComponentOverlays::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
