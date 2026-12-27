// cTSUICASComponentBodyOptions (src/ui/cTSUICASComponentBodyOptions.h).
#include "ui/cTSUICASComponentBodyOptions.h"

#include "cas/AgeBits.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSPartBodyOptionEntry.h"
#include "cas/cTSSimFragment.h"
#include "ts/cTSSimDNA.h" // SkinKeyToGZString
#include "ui/CASPanelParts.h"
#include "ui/ClothingDialogShared.h"
#include "ui/cTSUICASComponentBin.h" // GetFragmentTooltip

#include <cstring>
#include <map>

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentBodyOptions_vftable=??_7cTSUICASComponentBodyOptions@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentBodyOptions_handler_vftable=??_7cTSUICASComponentBodyOptions@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentBodyOptions_component_vftable=??_7cTSUICASComponentBodyOptions@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentBodyOptions_filter_vftable=??_7cTSUICASComponentBodyOptions@nTSUICAS@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentBodyOptions_options_vftable=??_7cTSUICASComponentBodyOptions@nTSUICAS@@6B@")

extern "C" const OwnedVTable ts2_cTSUICASComponentBodyOptions_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentBodyOptions_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentBodyOptions_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentBodyOptions_filter_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentBodyOptions_options_vftable;

namespace nTSUICAS {
namespace {

using namespace clothespanel;
using nTSCASCore::CASItem;
using nTSCASCore::CASItemVector;
using nTSCASCore::cITSPartBodyOptionEntry;
using nTSCASCore::cITSSimFragment;
using nTSCASCore::cITSSkinEntryBase;

// The settings of the panel's script.
constexpr const char *kSubtype = "kCAFBodyOptionSubType";
constexpr const char *kItemsPerPage = "kCAFBodyOptionGridNumPerPage";
constexpr const char *kColumnCount = "kCAFBodyOptionGridNumColumns";
constexpr const char *kThumbnailScript = "kCAFBodyOptionThumbnailScriptId";
constexpr uint32_t kDefaultThumbnailScript = 0xcb980e53;

// GetBodyOptions' last argument: which options, by their flags.
constexpr uint32_t kEveryOption = 0xffffffff;
constexpr uint32_t kUnhiddenOptions = 0xfffffffe;

// UNKNOWN: 0x606305 tests the bit with those of the look, the age and the gender; no function of the editor marks it
constexpr uint32_t kChangedUnidentified1000 = 0x1000;

// The order of the options: their families' bytes, as memcmp compares them.
struct FamilyLess {
    bool operator()(const Key &a, const Key &b) const { return std::memcmp(&a, &b, sizeof(Key)) < 0; }
};

cITSPartBodyOptionEntry *OptionOf(const CASItem &item)
{
    return static_cast<cITSPartBodyOptionEntry *>(item.refs[CASItem::kRefBodyOptions].Get());
}

bool IsOfFamily(const CASItem &item, const Key &family)
{
    cITSPartBodyOptionEntry *const option = OptionOf(item);
    return option && clothing::SameKey(*option->GetFamily(), family);
}

// 0x75888d, a member of cTSUICASComponent: the image a key names, asked for `iid`. False without one.
bool LoadIcon(cTSUICASComponent &, const Key &key, uint32_t iid, void **out)
{
    return LoadImageByKey(&key, iid, out);
}

cRZString NameOf(const Key &family)
{
    cRZString name;
    nTSCASCore::SkinKeyToGZString(&family.type, &name);
    return name;
}

} // namespace

const void *cTSUICASComponentBodyOptions::OwnVTable() { return &ts2_cTSUICASComponentBodyOptions_vftable; }
const void *cTSUICASComponentBodyOptions::OwnHandlerVTable() { return &ts2_cTSUICASComponentBodyOptions_handler_vftable; }
const void *cTSUICASComponentBodyOptions::OwnComponentVTable() { return &ts2_cTSUICASComponentBodyOptions_component_vftable; }
const void *cTSUICASComponentBodyOptions::OwnFilterVTable() { return &ts2_cTSUICASComponentBodyOptions_filter_vftable; }
const void *cTSUICASComponentBodyOptions::OwnOptionsVTable() { return &ts2_cTSUICASComponentBodyOptions_options_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentBodyOptions::Create() { return new cTSUICASComponentBodyOptions; }

cTSUICASComponentBodyOptions::cTSUICASComponentBodyOptions() = default;
cTSUICASComponentBodyOptions::~cTSUICASComponentBodyOptions() noexcept {}

bool cTSUICASComponentBodyOptions::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentBodyOptions::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentBodyOptions *>(this);
    cTSUICASComponentBodyOptions::AddRef();
    return true;
}

bool cTSUICASComponentBodyOptions::Init(cITSUISimEditor *editor)
{
    cTSUICASComponent::Init(editor);
    LoadProperties(kSettings);
    mIsClicked = false;
    mHasChosen = false;
    mClickedItem = 0;
    const cRZAutoRefCount<ifaces::cIGZWin> window(GetChildWindowFromIDRecursive(kGridWindow));
    if (window && window->QueryInterface(cIGZWinGrid::kIID, mGrid.AsPPVoid())) SetUpGrid(mGrid.Get());
    if (mProperties.Has(kSubtype)) SetSubtype(mProperties.GetNumber(kSubtype, false));
    SetButtonHandler(kNextPageButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentBodyOptions::OnPageButton));
    SetButtonHandler(kPreviousPageButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentBodyOptions::OnPageButton));
    return true;
}

bool cTSUICASComponentBodyOptions::Shutdown()
{
    mItems.clear();
    mGrid = nullptr;
    return cTSUICASComponent::Shutdown();
}

void cTSUICASComponentBodyOptions::SetSubtype(uint32_t subtype)
{
    SetItemsChanged(true);
    mSubtype = subtype;
}

// ---- the options -----------------------------------------------------------------------------------------------------

bool cTSUICASComponentBodyOptions::Open()
{
    mClickedItem = 0;
    mIsClicked = false;
    mGrid->ClearAllCells();
    if ((!IsActive() || mItemsChanged) && !ListItems()) return true;
    ShowPage();
    return cTSUICASComponent::Open();
}

bool cTSUICASComponentBodyOptions::ListItems()
{
    mChosen = *mSimEditor->GetPetBodyOption(mSubtype);
    CASItemVector found;
    mCASSystem->GetBodyOptions(nullptr, &found, nTSCASCore::PartKindBit(GetEditedPartKind()),
                               nTSCASCore::PartSubKindCode(GetEditedPartSubKind()), AgeIndexBit(GetEditedAgeIndex()),
                               mSimEditor->ShowsHiddenContent() ? kEveryOption : kUnhiddenOptions);
    if (found.empty()) return false;

    // One button for each family.
    mItems.clear();
    mHasChosen = false;
    std::map<Key, CASItem, FamilyLess> families;
    for (const CASItem &item : found) {
        cITSPartBodyOptionEntry *const option = OptionOf(item);
        if (option && option->GetSubtype() == mSubtype) families.emplace(*option->GetFamily(), item);
    }
    mItemNames.clear();
    uint32_t count = 0;
    for (const auto &[family, item] : families) {
        mItems[count++ | kFirstItemButton] = item;
        if (clothing::SameKey(family, mChosen)) mHasChosen = true;
        mItemNames.push_back(NameOf(family));
    }
    SetItemsChanged(false);
    UpdatePager(static_cast<int32_t>(count), static_cast<int32_t>(GetItemsPerPage()), kNextPageButton, kPreviousPageButton,
                kPageScrollbar);
    return true;
}

void cTSUICASComponentBodyOptions::ShowPage()
{
    const uint32_t itemsPerPage = GetItemsPerPage();
    const uint32_t columnCount = mProperties.GetNumber(kColumnCount, false);
    const uint32_t rowCount = columnCount ? itemsPerPage / columnCount : 1;
    ItemCells cells(mGrid.Get(), columnCount);
    for (auto i = static_cast<uint32_t>(mFirstItem); i < mItems.size(); ++i) {
        const uint32_t id = i | kFirstItemButton;
        const CASItem &item = mItems[id];
        if (!OptionOf(item)) continue;
        const cRZAutoRefCount<ifaces::cIGZWin> window = AddItemThumbnail(id, item);
        SetButtonHandler(id, static_cast<cTSUIButtonHandler>(&cTSUICASComponentBodyOptions::OnItemButton));
        if (!window) continue;
        cells.Add(window.Get());
        SetUserDataOfTree(window.Get(), GetWindow());
        if (cells.GetRow() >= rowCount) break;
    }
}

cRZAutoRefCount<ifaces::cIGZWin> cTSUICASComponentBodyOptions::AddItemThumbnail(uint32_t id, const CASItem &item)
{
    cITSSkinEntryBase *const skin = OptionOf(item)->GetSkinEntryBase();
    const uint32_t ownScript = mProperties.GetNumber(kThumbnailScript, true);
    const Key key = skin->GetKey();
    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
    CreateBodyOptionThumbnailContext(&key, cITSUIThumbnailFactoryCASContext::kIid, context.AsPPVoid());
    ApplyKeepsBody(*this, context.Get());

    auto *const fragment = static_cast<cITSSimFragment *>(item.refs[CASItem::kRefFragment].Get());
    const bool showsHidden = mSimEditor->ShowsHiddenContent();
    const uint16_t product = fragment->GetProduct();
    cRZString tooltip;
    if (product == 0 || showsHidden) GetFragmentTooltip(fragment, &tooltip, showsHidden);
    cRZAutoRefCount<cIGZBuffer> icon; // drawn instead of the picture, when the option has one
    LoadIcon(*this, fragment->GetIconKey(), cIGZBuffer::kIid, icon.AsPPVoid());

    const cRZString name(skin->GetName());
    cRZAutoRefCount<ifaces::cIGZWin> window;
    AddThumbnail(&name, id, true, IsOfFamily(item, mChosen), ownScript ? ownScript : kDefaultThumbnailScript, window.AsPPVoid(),
                 context.Get(), &tooltip, product, icon.Get(), false);
    return window;
}

uint32_t cTSUICASComponentBodyOptions::GetItemsPerPage() const { return mProperties.GetNumber(kItemsPerPage, false); }

void cTSUICASComponentBodyOptions::OnPageButton(uint32_t buttonId)
{
    Scroll(static_cast<int32_t>(GetItemsPerPage()), buttonId == kNextPageButton, kNextPageButton, kPreviousPageButton,
           kPageScrollbar);
}

void cTSUICASComponentBodyOptions::NotifyPanels(uint32_t event)
{
    cTSUICASComponent::NotifyPanels(event);
    if ((event & (kChangedLook | kChangedAge | kChangedGender | kChangedUnidentified1000)) == 0) return;
    SetItemsChanged(true);
    Open();
}

// ---- the chosen one --------------------------------------------------------------------------------------------------

void cTSUICASComponentBodyOptions::SetChosen(const Key *family)
{
    mChosen = *family;
    UpdateToggles();
}

bool cTSUICASComponentBodyOptions::GetSelectedKey(Key *key)
{
    bool isListed = false;
    for (const auto &[id, item] : mItems) {
        if (!IsOfFamily(item, mChosen)) continue;
        *key = OptionOf(item)->GetSkinEntryBase()->GetKey();
        isListed = true;
    }
    return isListed;
}

void cTSUICASComponentBodyOptions::OnItemButton(uint32_t buttonId)
{
    mClickedItem = buttonId;
    mIsClicked = true;
}

bool cTSUICASComponentBodyOptions::Update(uint32_t time)
{
    cTSUICASComponent::Update(time);
    if (mIsClicked) {
        ChooseItem(mClickedItem);
        mIsClicked = false;
    }
    return true;
}

void cTSUICASComponentBodyOptions::ChooseItem(uint32_t id)
{
    const cRZAutoRefCount<ifaces::cIGZWin> window(clothing::FindChild(mGrid->GetWindow(), id));
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!window || !window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) return;
    const auto item = mItems.find(id);
    mHasChosen = item != mItems.end();
    mChosen = mHasChosen ? *OptionOf(item->second)->GetFamily() : Key{};
    mSimEditor->SetPetBodyOption(mSubtype, &mChosen, false);
    mSimEditor->Refresh(true, true);
    mSimEditor->RecordUndoStep(kChangedLook);
    mSimEditor->NotifyComponentChange(kChangedLook);
    UpdateToggles();
}

void cTSUICASComponentBodyOptions::UpdateToggles()
{
    mHasChosen = !clothing::IsZeroKey(mChosen);
    for (auto i = static_cast<uint32_t>(mFirstItem); i < mItems.size(); ++i) {
        const uint32_t id = i | kFirstItemButton;
        const CASItem &item = mItems[id];
        cRZAutoRefCount<cIGZWinBtn> button; // the option's window answers as one
        if (mGrid->GetWindow()->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid()))
            SetPressed(button.Get(), IsOfFamily(item, mChosen));
    }
}

bool __fastcall cTSUICASComponentBodyOptionsAdapters::QueryInterface(cTSUICASComponentBodyOptions *self, void *, uint32_t riid,
                                                                     void **ppv)
{
    return self->cTSUICASComponentBodyOptions::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
