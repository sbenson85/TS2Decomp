// cTSUICASComponentBin (src/ui/cTSUICASComponentBin.h).
#include "ui/cTSUICASComponentBin.h"

#include "cas/AgeBits.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSSimFragment.h"
#include "cas/cTSSkinEntry.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StringKeyParser.h"
#include "ts/cTSStringSet.h"
#include "ui/ClothingDialogShared.h" // the services, SetUserDataOfTree
#include "ui/cTSUISimEditor.h"

#include <new>

#pragma comment(linker, "/alternatename:_cTSUICASComponentBin_Constructor=??0cTSUICASComponentBin@nTSUICAS@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUICASComponentBin_Destructor=??1cTSUICASComponentBin@nTSUICAS@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentBin_vftable=??_7cTSUICASComponentBin@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentBin_handler_vftable=??_7cTSUICASComponentBin@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentBin_component_vftable=??_7cTSUICASComponentBin@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentBin_filter_vftable=??_7cTSUICASComponentBin@nTSUICAS@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentBin_bin_vftable=??_7cTSUICASComponentBin@nTSUICAS@@6B@")

namespace nTSUICAS {
namespace {

using clothing::SameKey;
using nTSCASCore::CASItem;
using nTSCASCore::cITSBinInfo;
using nTSCASCore::cITSSimFragment;
using nTSCASCore::cITSSimOutfitData;
using nTSCASCore::SkinKey;

constexpr uint32_t kThumbnailScript = 0xcb980e53; // when the panel's own script names none
constexpr uint16_t kUnknownProduct = 0xffff;

// The settings of the panel's script.
constexpr const char *kItemsPerPage = "kCASBinGridNumPerPage";
constexpr const char *kColumnCount = "kCASBinGridNumColumns";
constexpr const char *kThumbnailScriptId = "kCASBinThumbnailScriptId";
constexpr const char *kKeepsBody = "kCASThumbnailSaveAndRestoreBPS";

// What the undo steps for a picked and an accepted Sim cover.
constexpr uint32_t kPickedHead =
    kChangedLook | kChangedHairTone | kChangedClothes | kChangedShownOutfit | kChangedEyeColor;
constexpr uint32_t kAcceptedHead = kPickedHead | kChangedSkinTone;
constexpr uint32_t kAcceptedSim = kAcceptedHead | kChangedPersonData | kChangedCategory;

cITSSimOutfitData *OutfitOf(const CASItem &item)
{
    return static_cast<cITSSimOutfitData *>(item.refs[CASItem::kRefOutfit].Get());
}

template <class T> bool LoadResource(const cGZPersistResourceKey &key, uint32_t iid, cRZAutoRefCount<T> &resource)
{
    return static_cast<uint8_t>(clothing::PersistSystem()->GetResource(&key.type, iid, resource.AsPPVoid(), 0, 0)) != 0;
}

// Makes the hair worn in a category, or what stands in for it on this Sim, the everyday hair.
void WearHairOf(cITSSimOutfitData &outfit, uint32_t category)
{
    using namespace nTSCASCore;
    const ResourceKeyVector *const keys = outfit.FindPartKeys(kPartHair, category);
    if (!keys || keys->empty()) return;
    cRZAutoRefCount<cITSSkinEntry> hair;
    if (!clothing::CASSystem()->LoadResource(As<SkinKey>(&keys->front()), cITSSkinEntry::kInterfaceId, hair.AsPPVoid())) return;
    auto *const suitable = static_cast<cITSSkinEntry *>(
        clothing::CASSystem()->FindSkinPart(kPartHair, hair.Get(), outfit.GetAges(), outfit.GetGenders(),
                                            As<SkinKey>(outfit.GetSkinTone()), As<SkinKey>(outfit.GetHairTone()), 0));
    if (!suitable) return;
    outfit.ClearPartKeys(kPartHair, category);
    outfit.AddPartKey(kPartHair, kCategoryCasual1, suitable->GetSkinEntryBase()->GetKey());
}

} // namespace

// ---- free helpers of the panels --------------------------------------------------------------------------------------

uint32_t __cdecl CustomContentGroup() { return 0xd1eb1ec7; }

bool __cdecl CopyHeadOfOutfit(nTSCASCore::cITSSimOutfitData *outfit, uint32_t iid, void **out)
{
    using namespace nTSCASCore;
    if (!outfit) return false;
    cRZAutoRefCount<cITSSimOutfitData> head;
    GZCOM()->GetClassObject(clothing::kOutfitTypeId, cITSSimOutfitData::kInterfaceId, head.AsPPVoid());
    if (!head) return false;

    head->SetValidParts(0);
    head->MergeFrom(outfit);
    head->SetPartFlags(0, false);
    head->SetContentGroup(outfit->GetGroup());
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        for (const uint32_t part : {kPartTop, kPartBottom, kPartBody, kPartAccessory}) head->ClearPartKeys(part, 1u << i);
    }
    head->ClearCategory(kCategoryNakedOverlay);
    head->SetKey(outfit->GetKey());
    head->SelectSkinToneParts();
    head->SetValidParts(kAspectSkinTone | kAspectHairTone | kAspectHair | kAspectFace | kAspectAccessories);

    const uint32_t worn = head->GetActiveCategory();
    if (worn != kCategoryCasual1) {
        head->AddPartKeys(kPartFace, kCategoryCasual1, head->FindPartKeys(kPartFace, worn));
        head->ClearPartKeys(kPartFace, worn);
        WearHairOf(*head.Get(), worn);
        head->SetActiveCategory(kCategoryCasual1);
    }
    return head->QueryInterface(iid, out);
}

bool __cdecl CreateOutfitThumbnailContext(nTSCASCore::cITSSimOutfitData *outfit, uint32_t iid, void **out, bool isLotOutfit,
                                          nTSCASCore::cITSSimFragment *fragment)
{
    constexpr uint32_t kLotOutfitThumbnailType = 0x0c7e9a76;
    constexpr uint32_t kWholeSim = 5; // no caspicture::Framing, so all of the Sim

    if (!outfit) return false;
    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
    GZCOM()->GetClassObject(cITSUIThumbnailFactoryCASContext::kClassId, cITSUIThumbnailFactoryCASContext::kIid,
                            context.AsPPVoid());
    const bool hasClothes = (outfit->GetValidParts() & nTSCASCore::kAspectClothes) != 0;
    uint32_t framing = hasClothes ? kWholeSim : caspicture::kFullFace;
    if (SpeciesFlagsToCode(outfit->GetSpecies()) != caspicture::kHuman) framing = caspicture::kWholePet;

    context->SetSubject(caspicture::kOutfit);
    context->SetFraming(framing);
    context->SetOutfit(outfit);
    context->SetFragment(fragment);
    if (isLotOutfit) {
        cGZPersistResourceKey key = outfit->GetKey();
        key.type = kLotOutfitThumbnailType;
        context->SetCacheKey(&key);
    } else {
        cRZString name;
        name.Sprintf("%x-%x-%x-%d", outfit->GetType(), outfit->GetGroup(), outfit->GetInstance(), hasClothes ? 1 : 0);
        context->SetThumbnailId(static_cast<uint64_t>(StringKeyParser::Crc24(name.ToChar(), true)) << 32 |
                                StringKeyParser::Crc32(name.ToChar(), true));
    }
    return context->QueryInterface(iid, out);
}

void __cdecl AppendKey(const cGZPersistResourceKey *key, cIGZString *out, uint32_t format, const char *separator)
{
    const bool isUpperCase = (format & kKeyUpperCase) != 0;
    const char *word = "%u";
    if (format & kKeyHex) {
        if (format & kKeyPadded)
            word = isUpperCase ? "0x%08X" : "0x%08x";
        else
            word = isUpperCase ? "0x%X" : "0x%x";
    }
    cRZString text;
    text.Sprintf(word, key->type);
    out->Append(text);
    out->Append(separator);
    text.Sprintf(word, key->group);
    out->Append(text);
    out->Append(separator);
    text.Sprintf(word, key->instance);
    out->Append(text);
    if (!(format & kKeyWithResource)) return;
    out->Append(separator);
    text.Sprintf(word, key->resource);
    out->Append(text);
}

cRZString __cdecl BinTypeName(uint32_t type)
{
    using namespace nTSCASCore;
    constexpr uint32_t kToolArchetype = 0x800; // no bin is stored with it (nTSCASCore::BinType)

    const char *name = nullptr;
    switch (type) {
    case 0: name = "None"; break;
    case kBinGameSim: name = "GameSim"; break;
    case kBinGameHead: name = "GameHead"; break;
    case kBinToolSim: name = "ToolSimn"; break;
    case kBinGenetics: name = "Genetics"; break;
    case kBinCosmetics: name = "Cosmetics"; break;
    case kBinArchetype: name = "Archetype"; break;
    case kBinModifier: name = "Modifier"; break;
    case kBinClothing: name = "Clothing"; break;
    case kBinCollection: name = "ResidentialLotCollection"; break;
    case kBinGameNpcSim: name = "GameNPCSim"; break;
    case kBinCommunityLotCollection: name = "CommunityLotCollection"; break;
    case kBinLotCollection: name = "LotCollection"; break;
    case kToolArchetype: name = "ToolArchetype"; break;
    case kBinToolModifier: name = "ToolModifier"; break;
    case kBinGamePetBreed: name = "PetBreedBin"; break;
    case kBinGamePetCoat: name = "PetCoatBin"; break;
    case kBinGameBodyOptions: name = "BodyOptionsBin"; break;
    case kBinBreedCollection: name = "PetBreedCollection"; break;
    case kBinSpecialOutfit: name = "SpecialOutfitsBin"; break;
    case kBinHiddenPetBreed: name = "HiddenPetBreedBin"; break;
    default: break;
    }
    cRZString text;
    if (name)
        text.mString = name;
    else
        text.Sprintf("Unknown (%u)", type);
    return text;
}

void __cdecl DescribeFragment(nTSCASCore::cITSSimFragment *fragment, cIGZString *out)
{
    constexpr uint32_t kFormat = kKeyHex | kKeyPadded | kKeyWithResource;
    constexpr const char *kSeparator = " - ";

    if (!fragment) return;
    if (!out->IsEmpty()) out->Append("\n");
    const cGZPersistResourceKey key = fragment->GetKey();
    out->Append("Frag Key: ");
    AppendKey(&key, out, kFormat, kSeparator);
    out->Append("\nBin Key:  ");
    AppendKey(&fragment->GetBinKey(), out, kFormat, kSeparator);
    out->Append("\nObj Key:  ");
    AppendKey(&fragment->GetObjectKey(), out, kFormat, kSeparator);
    cRZString text;
    text.Sprintf("\nFrag Prod ID = %d\nFrag Sort Idx = %d", fragment->GetProduct(), fragment->GetSortIndex());
    out->Append(text);

    cRZAutoRefCount<cITSBinInfo> bin;
    if (!LoadResource(fragment->GetBinKey(), cITSBinInfo::kInterfaceId, bin)) return;
    cRZAutoRefCount<cITSStringSet> strings;
    if (!LoadResource(bin->GetStringSetKey(), cITSStringSet::kIid, strings)) return;
    cRZString name;
    if (strings->GetStringInto(&name, bin->GetStringIndex(), -1)) {
        text.Sprintf("\nBin Name = %s", name.ToChar());
    } else {
        const cGZPersistResourceKey binKey = bin->GetKey();
        text.Sprintf("\nBin Key = 0x%08X 0x%08X 0x%08X", binKey.type, binKey.group, binKey.instance);
    }
    out->Append(text);
    text.Sprintf("\nBin Prod ID = %d\nBin Type = %s\nBin Sort Idx = %d", bin->GetProduct(),
                 BinTypeName(bin->GetTypeMask()).ToChar(), bin->GetSortIndex());
    out->Append(text);
}

void __cdecl GetFragmentTooltip(nTSCASCore::cITSSimFragment *fragment, cIGZString *out, bool details)
{
    if (!fragment) return;
    cRZString text;
    const cGZPersistResourceKey &key = fragment->GetStringSetKey();
    if (!SameKey(key, cGZPersistResourceKey{})) {
        cRZAutoRefCount<cITSStringSet> strings;
        if (LoadResource(key, cITSStringSet::kIid, strings)) strings->GetStringInto(&text, fragment->GetStringIndex(), -1);
    }
    if (details) DescribeFragment(fragment, &text);
    *out = text;
}

// ---- cTSUICASComponentBin -------------------------------------------------------------------------------------------

cITSUICASComponent *__cdecl cTSUICASComponentBin::Create() { return new cTSUICASComponentBin; }

cTSUICASComponentBin::cTSUICASComponentBin() {}

cTSUICASComponentBin::~cTSUICASComponentBin() noexcept {}

bool cTSUICASComponentBin::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentBin::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentBin *>(this);
    cTSUICASComponentBin::AddRef();
    return true;
}

bool cTSUICASComponentBin::Init(cITSUISimEditor *editor)
{
    cTSUICASComponent::Init(editor);
    const cRZAutoRefCount<ifaces::cIGZWin> window(GetChildWindowFromIDRecursive(kGridWindow));
    if (window && window->QueryInterface(cIGZWinGrid::kIID, mGrid.AsPPVoid())) SetUpGrid(mGrid.Get());
    SetButtonHandler(kNextPageButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentBin::OnPageButton));
    SetButtonHandler(kPreviousPageButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentBin::OnPageButton));
    SetButtonHandler(kCancelButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentBin::Cancel));
    SetButtonHandler(kAcceptButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentBin::Accept));
    if (SetUpCatalog()) mCatalog->SetTypeMask(nTSCASCore::kBinGameSim);
    return true;
}

bool cTSUICASComponentBin::Shutdown()
{
    mGrid.Assign(nullptr);
    mItems.clear();
    mSelectedOutfit.Assign(nullptr);
    return cTSUICASComponent::Shutdown();
}

bool cTSUICASComponentBin::Open()
{
    const bool wasActive = IsActive();
    if (!wasActive) {
        mHasPicked = false;
        mSelectedOutfit.Assign(nullptr);
        if (!mShowsWholeSims) mSimEditor->QueueEvent(cTSUISimEditor::kEditSimFace, 0);
    }
    mGrid->ClearAllCells();
    if (!wasActive || mItemsChanged) ListItems();
    UpdateAcceptButton();
    ShowPage();
    UpdateToggles();
    return cTSUICASComponent::Open();
}

bool cTSUICASComponentBin::Close()
{
    if (IsActive() && !mShowsWholeSims) mSimEditor->QueueEvent(cTSUISimEditor::kDoneEditSimFace, 0);
    return cTSUICASComponent::Close();
}

void cTSUICASComponentBin::NotifyPanels(uint32_t event)
{
    cTSUICASComponent::NotifyPanels(event);
    // The Sims listed are those of the age and the gender, the heads those of the skin tone too.
    const uint32_t listedBy = kChangedAge | kChangedGender | (mShowsWholeSims ? 0 : kChangedSkinTone);
    if (event & listedBy) {
        SetItemsChanged(true);
        Open();
    } else {
        RefreshItems();
    }
}

void cTSUICASComponentBin::SetShowsWholeSims(bool whole)
{
    mShowsWholeSims = whole;
    SetItemsChanged(true);
}

// ---- the items ----

cITSSimOutfitData *cTSUICASComponentBin::FindItemOutfit(uint32_t id) const
{
    const auto item = mItems.find(id);
    return item != mItems.end() ? OutfitOf(item->second) : nullptr;
}

bool cTSUICASComponentBin::IsSelected(Outfit *outfit) const
{
    return outfit && mSelectedOutfit && SameKey(mSelectedOutfit->GetKey(), outfit->GetKey());
}

cITSSimOutfitData *cTSUICASComponentBin::FindOutfit(const cGZPersistResourceKey *key)
{
    for (const auto &item : mItems) {
        cITSSimOutfitData *const outfit = OutfitOf(item.second);
        if (outfit && SameKey(outfit->GetKey(), *key)) return outfit;
    }
    return nullptr;
}

// Makes the items and their names again, from the bin or from the collection chosen in the catalog. In the game's Open an
// item found is copied by 0x5f421d and stored by 0x5002a0 (CASItem's copy constructor and assignment).
void cTSUICASComponentBin::ListItems()
{
    const uint32_t ages = nTSCASCore::PartKindBit(GetEditedPartKind());
    const uint32_t genders = nTSCASCore::PartSubKindCode(GetEditedPartSubKind());
    if (!mBin) ChooseBin();
    cITSBinInfo *bin = mBin.Get();
    bool hasSource = true;
    if (mCatalog && (!bin || (mPrefersCollection && mCatalog->GetCollectionCount() != 0))) {
        bin = mCatalog->GetSelectedCollection();
        hasSource = mTabs.GetSelected() == kAllItemsTab || mCatalog->GetCollectionCount() != 0;
    }

    nTSCASCore::CASItemVector found;
    if (hasSource) {
        const cGZPersistResourceKey *const skinTone = mShowsWholeSims ? nullptr : GetEditedSkinTone();
        mCASSystem->FilterFragments(bin, &found, ages, genders, AgeIndexBit(GetEditedAgeIndex()), As<SkinKey>(skinTone), nullptr,
                                    bin ? bin->GetTypeMask() : mBinType);
    }
    mItemNames.clear();
    mItems.clear();
    uint32_t id = kFirstItemId;
    for (CASItem item : found) {
        cITSSimOutfitData *const outfit = OutfitOf(item);
        cRZString name;
        name.Sprintf("%x-%x-%x", outfit->GetType(), outfit->GetGroup(), outfit->GetInstance());
        mItemNames.push_back(name);
        cRZAutoRefCount<cITSSimOutfitData> head;
        if (mShowsWholeSims) {
            mItems[id] = item;
        } else if (CopyHeadOfOutfit(outfit, cITSSimOutfitData::kInterfaceId, head.AsPPVoid())) {
            item.refs[CASItem::kRefOutfit].Assign(head.Get());
            mItems[id] = item;
        }
        ++id;
    }
    SetItemsChanged(false);
    UpdatePager(static_cast<int32_t>(mItems.size()), static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)),
                kNextPageButton, kPreviousPageButton, kPageScrollbar);
}

// Fills the grid's cells, row by row, with the items on the page.
void cTSUICASComponentBin::ShowPage()
{
    const bool showsHidden = mSimEditor->ShowsHiddenContent();
    uint32_t id = kFirstItemId | static_cast<uint32_t>(mFirstItem);
    uint32_t column = 0;
    int32_t row = 0;
    for (const cRZString &name : mPageNames) {
        ShowItem(name, id++, static_cast<int32_t>(column), row, showsHidden);
        if (++column < mProperties.GetNumber(kColumnCount, false)) continue;
        column = 0;
        ++row;
    }
}

void cTSUICASComponentBin::ShowItem(const cRZString &name, uint32_t id, int32_t column, int32_t row, bool showsHidden)
{
    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
    cRZString tooltip;
    uint16_t product = kUnknownProduct;
    bool isCustom = false;
    bool isOn = false;
    if (const auto item = mItems.find(id); item != mItems.end()) {
        auto *const fragment = static_cast<cITSSimFragment *>(item->second.refs[CASItem::kRefFragment].Get());
        cITSSimOutfitData *const outfit = OutfitOf(item->second);
        const cGZPersistResourceKey key = outfit->GetKey();
        const bool isLotOutfit =
            IsLotOutfitKey(&key) || mBinType == nTSCASCore::kBinGamePetBreed || mBinType == nTSCASCore::kBinGamePetCoat;
        isCustom = outfit->GetGroup() == CustomContentGroup();
        CreateOutfitThumbnailContext(outfit, cITSUIThumbnailFactoryCASContext::kIid, context.AsPPVoid(), isLotOutfit, fragment);
        if (AreFlagsSet(kFlagOnlyOutfitParts)) context->SetDefaultParts(1, caspicture::kWithoutDefaultParts);
        if (mProperties.Has(kKeepsBody)) context->SetKeepBody(mProperties.GetBool(kKeepsBody));
        isOn = IsSelected(outfit);
        product = outfit->GetProduct();
        if (product == 0 || showsHidden) GetFragmentTooltip(fragment, &tooltip, showsHidden);
    }

    uint32_t script = mProperties.GetNumber(kThumbnailScriptId, true);
    if (script == 0) script = kThumbnailScript;
    if (AreFlagsSet(kFlagHidesProduct)) product = kUnknownProduct;
    cRZAutoRefCount<ifaces::cIGZWin> window;
    AddThumbnail(&name, id, true, isOn, script, window.AsPPVoid(), context.Get(), &tooltip, product, nullptr, isCustom);
    SetButtonHandler(id, static_cast<cTSUIButtonHandler>(&cTSUICASComponentBin::OnItemButton));
    SetUserDataOfTree(window.Get(), GetWindow());
    mGrid->SetColumnWidth(column, 1, window->GetWidth());
    mGrid->SetRowHeight(row, 1, window->GetHeight());
    mGrid->SetCellWindow(column, row, As<cIGZWin>(window.Get()), true, true, 1);
}

void cTSUICASComponentBin::UpdateToggles()
{
    uint32_t id = kFirstItemId | static_cast<uint32_t>(mFirstItem);
    for (size_t i = 0; i < mPageNames.size(); ++i, ++id) {
        cITSSimOutfitData *const outfit = FindItemOutfit(id);
        if (!outfit) continue;
        const bool isSelected = IsSelected(outfit);
        auto *const window = As<ifaces::cIGZWin>(mGrid->GetWindow()->GetChildWindowFromIDRecursive(id));
        cRZAutoRefCount<cIGZWinBtn> button;
        if (!window || !window->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid())) continue;
        const bool isOn = button->IsOn();
        if (isOn && !isSelected)
            button->SetOff();
        else if (!isOn && isSelected)
            button->SetOn();
    }
}

void cTSUICASComponentBin::OnPageButton(uint32_t buttonId)
{
    Scroll(static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)), buttonId == kNextPageButton, kNextPageButton,
           kPreviousPageButton, kPageScrollbar);
}

// ---- the selected Sim ----

bool cTSUICASComponentBin::GetSelectedKey(cGZPersistResourceKey *key)
{
    uint32_t id = kFirstItemId | static_cast<uint32_t>(mFirstItem);
    for (size_t i = 0; i < mPageNames.size(); ++i, ++id) {
        if (!IsSelected(FindItemOutfit(id))) continue;
        *key = mSelectedOutfit->GetKey();
        return true;
    }
    return false;
}

bool cTSUICASComponentBin::SelectItem(const cGZPersistResourceKey *key)
{
    const cRZAutoRefCount<cITSSimOutfitData> outfit(FindOutfit(key));
    if (!outfit) return false;
    SelectOutfit(outfit.Get());
    return true;
}

void cTSUICASComponentBin::OnItemButton(uint32_t buttonId)
{
    if (!mGrid) return;
    const cRZAutoRefCount<cITSSimOutfitData> outfit(FindItemOutfit(buttonId));
    if (outfit) SelectOutfit(outfit.Get());
}

void cTSUICASComponentBin::SelectOutfit(Outfit *outfit)
{
    if (!outfit) return;
    mHasPicked = true;
    mSimEditor->MergeOutfit(outfit);
    if (!mShowsWholeSims) mSimEditor->RecordUndoStep(kPickedHead);
    mSelectedOutfit.Assign(outfit);
    UpdateAcceptButton();
    mSimEditor->QueueEvent(mShowsWholeSims ? cTSUISimEditor::kUsedSimBin : cTSUISimEditor::kUsedHeadBin, 0);
    UpdateToggles();
}

void cTSUICASComponentBin::UpdateAcceptButton()
{
    if (ifaces::cIGZWin *const button = GetChildWindowFromIDRecursive(kAcceptButton)) button->SetFlag(kFlagEnabled, mHasPicked);
}

void cTSUICASComponentBin::Accept(uint32_t)
{
    if (mHasPicked) mSimEditor->RecordUndoStep(mShowsWholeSims ? kAcceptedSim : kAcceptedHead);
    mSimEditor->OnCoveringPanelClosed(1, 0); // accepted
    Close();
}

void cTSUICASComponentBin::Cancel(uint32_t)
{
    if (mHasPicked && mShowsWholeSims) {
        mHasPicked = false;
        mSimEditor->RecordUndoStep(static_cast<uint32_t>(kChangedEverything));
        mSimEditor->Undo(0, 1, 0);
    }
    mSimEditor->OnCoveringPanelClosed(0, 0);
    Close();
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

namespace {
cTSUICASComponentBin *BinOf(cITSUICASComponent *face) { return static_cast<cTSUICASComponentBin *>(face); }
} // namespace

bool __fastcall cTSUICASComponentBinAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSUICASComponentBin::QueryInterface(riid, ppv);
}
cTSUICASComponentBin *__fastcall cTSUICASComponentBinAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSUICASComponentBin::~cTSUICASComponentBin();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
void __fastcall cTSUICASComponentBinAdapters::SelectOutfit(Self *self, void *, Self::Outfit *outfit)
{
    self->cTSUICASComponentBin::SelectOutfit(outfit);
}
void __fastcall cTSUICASComponentBinAdapters::Accept(Self *self, void *, uint32_t buttonId)
{
    self->cTSUICASComponentBin::Accept(buttonId);
}
void __fastcall cTSUICASComponentBinAdapters::Cancel(Self *self, void *, uint32_t buttonId)
{
    self->cTSUICASComponentBin::Cancel(buttonId);
}
bool __fastcall cTSUICASComponentBinAdapters::Init(Face *face, void *, cITSUISimEditor *editor)
{
    return BinOf(face)->cTSUICASComponentBin::Init(editor);
}
bool __fastcall cTSUICASComponentBinAdapters::Shutdown(Face *face) { return BinOf(face)->cTSUICASComponentBin::Shutdown(); }
bool __fastcall cTSUICASComponentBinAdapters::Open(Face *face) { return BinOf(face)->cTSUICASComponentBin::Open(); }
bool __fastcall cTSUICASComponentBinAdapters::Close(Face *face) { return BinOf(face)->cTSUICASComponentBin::Close(); }
void __fastcall cTSUICASComponentBinAdapters::NotifyPanels(Face *face, void *, uint32_t event)
{
    BinOf(face)->cTSUICASComponentBin::NotifyPanels(event);
}
bool __fastcall cTSUICASComponentBinAdapters::GetSelectedKey(Face *face, void *, cGZPersistResourceKey *key)
{
    return BinOf(face)->cTSUICASComponentBin::GetSelectedKey(key);
}
bool __fastcall cTSUICASComponentBinAdapters::SelectItem(Face *face, void *, const cGZPersistResourceKey *key)
{
    return BinOf(face)->cTSUICASComponentBin::SelectItem(key);
}
void __fastcall cTSUICASComponentBinAdapters::SetShowsWholeSims(cITSUICASComponentBin *face, void *, bool whole)
{
    static_cast<Self *>(face)->cTSUICASComponentBin::SetShowsWholeSims(whole);
}
cITSSimOutfitData *__fastcall cTSUICASComponentBinAdapters::FindOutfit(Self *self, void *, const cGZPersistResourceKey *key)
{
    return self->FindOutfit(key);
}
void __fastcall cTSUICASComponentBinAdapters::OnPageButton(Self *self, void *, uint32_t buttonId) { self->OnPageButton(buttonId); }
void __fastcall cTSUICASComponentBinAdapters::OnItemButton(Self *self, void *, uint32_t buttonId) { self->OnItemButton(buttonId); }
void __fastcall cTSUICASComponentBinAdapters::UpdateAcceptButton(Self *self) { self->UpdateAcceptButton(); }
void __fastcall cTSUICASComponentBinAdapters::UpdateToggles(Self *self) { self->UpdateToggles(); }

} // namespace nTSUICAS
