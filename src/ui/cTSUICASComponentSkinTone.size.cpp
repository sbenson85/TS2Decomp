// cTSUICASComponentSkinTone (src/ui/cTSUICASComponentSkinTone.h).
#include "ui/cTSUICASComponentSkinTone.h"

#include "cas/AgeBits.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSSimFragment.h"
#include "ifaces/cIGZWin.h"
#include "ts/cTSSimDNA.h"            // SkinKeyToText
#include "ui/CASPanelParts.h"
#include "ui/ClothingDialogShared.h" // SetUserDataOfTree
#include "ui/cTSUICASComponentBin.h" // GetFragmentTooltip

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentSkinTone_vftable=??_7cTSUICASComponentSkinTone@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentSkinTone_handler_vftable=??_7cTSUICASComponentSkinTone@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentSkinTone_component_vftable=??_7cTSUICASComponentSkinTone@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentSkinTone_filter_vftable=??_7cTSUICASComponentSkinTone@nTSUICAS@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentSkinTone_own_vftable=??_7cTSUICASComponentSkinTone@nTSUICAS@@6B@")

extern "C" const OwnedVTable ts2_cTSUICASComponentSkinTone_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentSkinTone_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentSkinTone_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentSkinTone_filter_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentSkinTone_own_vftable;

namespace nTSUICAS {

const void *cTSUICASComponentSkinTone::OwnVTable() { return &ts2_cTSUICASComponentSkinTone_vftable; }
const void *cTSUICASComponentSkinTone::OwnHandlerVTable() { return &ts2_cTSUICASComponentSkinTone_handler_vftable; }
const void *cTSUICASComponentSkinTone::OwnComponentVTable() { return &ts2_cTSUICASComponentSkinTone_component_vftable; }
const void *cTSUICASComponentSkinTone::OwnFilterVTable() { return &ts2_cTSUICASComponentSkinTone_filter_vftable; }
const void *cTSUICASComponentSkinTone::OwnSkinToneVTable() { return &ts2_cTSUICASComponentSkinTone_own_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentSkinTone::Create() { return new cTSUICASComponentSkinTone; }

cTSUICASComponentSkinTone::cTSUICASComponentSkinTone() {}

cTSUICASComponentSkinTone::~cTSUICASComponentSkinTone() noexcept {}

namespace {

using clothing::IsZeroKey;
using clothing::SameKey;
using nTSCASCore::CASItem;
using nTSCASCore::cITSSimFragment;
using nTSCASCore::cITSSkinToneEntry;

constexpr uint32_t kThumbnailScript = 0xcb980e53; // when the panel's own script names none
constexpr uint16_t kUnknownProduct = 0xffff;
constexpr uint32_t kHiddenPart = 1; // of cITSSkinEntryBase::GetFlags

// The settings of the panel's script.
constexpr const char *kItemsPerPage = "kGridNumPerPage";
constexpr const char *kColumnCount = "kGridNumColumns";
constexpr const char *kThumbnailScriptId = "kThumbnailScriptId";

cITSSkinToneEntry *ToneOf(const CASItem &item)
{
    return static_cast<cITSSkinToneEntry *>(item.refs[CASItem::kRefSkinTone].Get());
}

bool LoadImageByKey(cTSUICASComponent *, const cGZPersistResourceKey *key, uint32_t iid, void **out)
{
    return nTSUICAS::LoadImageByKey(key, iid, out);
}

} // namespace

bool cTSUICASComponentSkinTone::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentSkinTone::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentSkinTone *>(this);
    cTSUICASComponentSkinTone::AddRef();
    return true;
}

bool cTSUICASComponentSkinTone::Init(cITSUISimEditor *editor)
{
    cTSUICASComponent::Init(editor);
    LoadProperties(kSettings);
    mHasPicked = false;
    const cRZAutoRefCount<ifaces::cIGZWin> window(GetChildWindowFromIDRecursive(kGridWindow));
    if (window && window->QueryInterface(cIGZWinGrid::kIID, mGrid.AsPPVoid())) SetUpGrid(mGrid.Get());
    SetButtonHandler(kNextPageButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentSkinTone::OnPageButton));
    SetButtonHandler(kPreviousPageButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentSkinTone::OnPageButton));
    SetButtonHandler(kCancelButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentSkinTone::Cancel));
    SetButtonHandler(kAcceptButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentSkinTone::Accept));
    return true;
}

bool cTSUICASComponentSkinTone::Shutdown()
{
    mItems.clear();
    mGrid = nullptr;
    return cTSUICASComponent::Shutdown();
}

bool cTSUICASComponentSkinTone::Update(uint32_t time)
{
    cTSUICASComponent::Update(time);
    return true;
}

bool cTSUICASComponentSkinTone::Open()
{
    const bool wasActive = IsActive();
    if (!wasActive) mHasPicked = false;
    if (!wasActive || mItemsChanged) {
        SetVisible(true);
        ListItems();
    }

    // The page's items, row by row.
    mGrid->ClearAllCells();
    const bool showsHidden = mSimEditor->ShowsHiddenContent();
    uint32_t number = static_cast<uint32_t>(mFirstItem);
    uint32_t column = 0;
    int32_t row = 0;
    for (size_t i = 0; i < mPageNames.size(); ++i) {
        ShowItem(kFirstItemId | number++, static_cast<int32_t>(column), row, showsHidden);
        if (++column < mProperties.GetNumber(kColumnCount, false)) continue;
        column = 0;
        ++row;
    }
    return cTSUICASComponent::Open();
}

bool cTSUICASComponentSkinTone::Close()
{
    Hide();
    return cTSUICASComponent::Close();
}

void cTSUICASComponentSkinTone::NotifyPanels(uint32_t event)
{
    cTSUICASComponent::NotifyPanels(event);
    if (!(event & kChangedSkinTone)) return;
    SetItemsChanged(true);
    Open();
}

// ---- the items ----

cITSSkinToneEntry *cTSUICASComponentSkinTone::FindTone(uint32_t id) const
{
    const auto item = mItems.find(id);
    return item != mItems.end() ? ToneOf(item->second) : nullptr;
}

bool cTSUICASComponentSkinTone::IsEdited(cITSSkinToneEntry *tone) { return SameKey(*tone->GetFamily(), *GetEditedSkinTone()); }

// Makes the items and their names again: the skin tones for the edited Sim's age and gender that name their creator, and
// for testers the hidden ones too.
void cTSUICASComponentSkinTone::ListItems()
{
    const bool showsHidden = mSimEditor->ShowsHiddenContent();
    nTSCASCore::CASItemVector found;
    mCASSystem->GetSkinTones(nullptr, &found, nTSCASCore::PartKindBit(GetEditedPartKind()),
                             nTSCASCore::PartSubKindCode(GetEditedPartSubKind()), AgeIndexBit(GetEditedAgeIndex()),
                             showsHidden ? 0 : ~kHiddenPart);
    mItems.clear();
    mItemNames.clear();
    uint32_t number = 0;
    for (const CASItem &item : found) {
        cITSSkinToneEntry *const tone = ToneOf(item);
        if (!tone) continue;
        if (IsZeroKey(*tone->GetSkinEntryBase()->GetCreator()) &&
            !(showsHidden && (tone->GetSkinEntryBase()->GetFlags() & kHiddenPart)))
            continue;
        mItems[kFirstItemId | number++] = item;
        GZServiceString name;
        nTSCASCore::SkinKeyToText(tone->GetFamily(), &name);
        mItemNames.push_back(cRZString(name.c_str()));
    }
    SetItemsChanged(false);
    UpdatePager(static_cast<int32_t>(mItems.size()), static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)),
                kNextPageButton, kPreviousPageButton, kPageScrollbar);
}

void cTSUICASComponentSkinTone::ShowItem(uint32_t id, int32_t column, int32_t row, bool showsHidden)
{
    bool isOn = false;
    uint16_t product = kUnknownProduct;
    cRZString tooltip;
    cRZAutoRefCount<cIGZBuffer> image;
    if (cITSSkinToneEntry *const tone = FindTone(id)) {
        auto *const fragment = static_cast<cITSSimFragment *>(mItems[id].refs[CASItem::kRefFragment].Get());
        isOn = IsEdited(tone);
        product = tone->GetSkinEntryBase()->GetProduct();
        if (product == 0 || showsHidden) GetFragmentTooltip(fragment, &tooltip, showsHidden);
        if (fragment) {
            const cGZPersistResourceKey key = fragment->GetIconKey();
            LoadImageByKey(this, &key, cIGZBuffer::kIid, image.AsPPVoid());
        }
    }

    uint32_t script = mProperties.GetNumber(kThumbnailScriptId, true);
    if (script == 0) script = kThumbnailScript;
    const cRZString noName;
    cRZAutoRefCount<ifaces::cIGZWin> window;
    AddThumbnail(&noName, id, true, isOn, script, window.AsPPVoid(), nullptr, &tooltip, product, image.Get(), false);
    SetButtonHandler(id, static_cast<cTSUIButtonHandler>(&cTSUICASComponentSkinTone::OnItemButton));
    SetUserDataOfTree(window.Get(), GetWindow());
    mGrid->SetColumnWidth(column, 1, window->GetWidth());
    mGrid->SetRowHeight(row, 1, window->GetHeight());
    mGrid->SetCellWindow(column, row, As<cIGZWin>(window.Get()), true, true, 1);
}

void cTSUICASComponentSkinTone::OnPageButton(uint32_t buttonId)
{
    Scroll(static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)), buttonId == kNextPageButton, kNextPageButton,
           kPreviousPageButton, kPageScrollbar);
}

// ---- the skin tone ----

bool cTSUICASComponentSkinTone::GetSelectedKey(cGZPersistResourceKey *key)
{
    uint32_t number = static_cast<uint32_t>(mFirstItem);
    for (size_t i = 0; i < mPageNames.size(); ++i) {
        cITSSkinToneEntry *const tone = FindTone(kFirstItemId | number++);
        if (!tone || !IsEdited(tone)) continue;
        *key = tone->GetSkinEntryBase()->GetKey();
        return true;
    }
    return false;
}

void cTSUICASComponentSkinTone::OnItemButton(uint32_t buttonId)
{
    if (!mGrid) return;
    cITSSkinToneEntry *const picked = FindTone(buttonId);
    if (!picked) return;
    mHasPicked = true;
    mSimEditor->SetSkinTone(picked->GetFamily());

    uint32_t number = static_cast<uint32_t>(mFirstItem);
    for (size_t i = 0; i < mPageNames.size(); ++i) {
        const uint32_t id = kFirstItemId | number++;
        if (!mItems.contains(id)) continue;
        auto *const window = As<ifaces::cIGZWin>(mGrid->GetWindow()->GetChildWindowFromIDRecursive(id));
        cRZAutoRefCount<cIGZWinBtn> button;
        if (!window || !window->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid())) continue;
        const bool isOn = button->IsOn();
        if (isOn && id != buttonId)
            button->SetOff();
        else if (!isOn && id == buttonId)
            button->SetOn();
    }
}

void cTSUICASComponentSkinTone::Accept(uint32_t)
{
    mSimEditor->RecordUndoStep(kChangedSkinTone);
    mSimEditor->OnCoveringPanelClosed(1, 0); // accepted
    Close();
}

void cTSUICASComponentSkinTone::Cancel(uint32_t)
{
    if (mHasPicked) {
        mHasPicked = false;
        mSimEditor->RecordUndoStep(kChangedSkinTone);
        mSimEditor->Undo(false, true, 0);
    }
    mSimEditor->OnCoveringPanelClosed(0, 0); // slot 8 as in Accept, with 0
    Close();
}

bool __fastcall cTSUICASComponentSkinToneAdapters::QueryInterface(cTSUICASComponentSkinTone *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSUICASComponentSkinTone::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
