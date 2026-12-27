// cTSUICASComponentModifiers (src/ui/cTSUICASComponentModifiers.h).
#include "ui/cTSUICASComponentModifiers.h"

#include "cas/AgeBits.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSPartModifierEntry.h"
#include "cas/cTSSimFragment.h"
#include "gz/cGZScriptableControlSet.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cIGZWinSlider.h"
#include "ui/cTSUICASComponentBin.h" // GetFragmentTooltip
#include "ui/cTSUIPaintingService.h" // LoadUIImageResource

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentModifiers_vftable=??_7cTSUICASComponentModifiers@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentModifiers_handler_vftable=??_7cTSUICASComponentModifiers@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentModifiers_component_vftable=??_7cTSUICASComponentModifiers@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentModifiers_filter_vftable=??_7cTSUICASComponentModifiers@nTSUICAS@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentModifiers_modifiers_vftable=??_7cTSUICASComponentModifiers@nTSUICAS@@6B@")

extern "C" const OwnedVTable ts2_cTSUICASComponentModifiers_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentModifiers_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentModifiers_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentModifiers_filter_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentModifiers_modifiers_vftable;

namespace nTSUICAS {
namespace {

using nTSCASCore::CASItem;
using nTSCASCore::CASItemVector;
using nTSCASCore::cITSBinInfo;
using nTSCASCore::cITSPartModifierEntry;
using nTSCASCore::cITSSimFragment;

constexpr uint32_t kThumbnailScript = 0xcb980e52; // when the panel's own script names none

// The settings of the panel's script.
constexpr const char *kValidGroup = "kCAFModifiersValidGroup";
constexpr const char *kReversed = "kCAFModifiersReversed";
constexpr const char *kBinName = "kCAFModifierBinName";
constexpr const char *kItemsPerPage = "kCAFModifiersGridNumPerPage";
constexpr const char *kColumnCount = "kCAFModifiersGridNumColumns";
constexpr const char *kThumbnailScriptSetting = "kModifierThumbnailScript";

// The controls of a thumbnail's script.
constexpr uint32_t kThumbnailLeftButton = 1;
constexpr uint32_t kThumbnailRightButton = 2;
constexpr uint32_t kThumbnailSlider = 3;

constexpr int32_t kSliderMinimum = -100;
constexpr int32_t kSliderMaximum = 100;
constexpr float kDefaultLimit = 1.5f; // of a weight on both sides, without a modifier that says
constexpr float kButtonStep = 0.15f;

cITSPartModifierEntry *ModifierOf(const CASItem &item)
{
    return static_cast<cITSPartModifierEntry *>(item.refs[CASItem::kRefModifier].Get());
}

cITSSimFragment *FragmentOf(const CASItem &item)
{
    return static_cast<cITSSimFragment *>(item.refs[CASItem::kRefFragment].Get());
}

bool HasWholeRange(cITSPartModifierEntry *modifier)
{
    using Panel = cTSUICASComponentModifiers;
    const uint32_t range = modifier->GetValidRange();
    return range == 0 || (range & Panel::kWholeRange) == Panel::kWholeRange;
}

// The items of a side, null when there are none.
const CASItemVector *ItemsAt(const cTSUICASComponentModifiers::SideItems &side, uint32_t index)
{
    const auto found = side.find(index);
    return found != side.end() && !found->second.empty() ? &found->second : nullptr;
}

uint32_t PartsOf(const CASItemVector *items)
{
    uint32_t parts = 0;
    if (!items) return parts;
    for (const CASItem &item : *items) {
        if (cITSPartModifierEntry *const modifier = ModifierOf(item)) parts |= modifier->GetSkinEntryBase()->GetParts();
    }
    return parts;
}

// The caption of an item's window: what the body part system knows the modifier by.
const char *NameOf(ifaces::cIGZWin *window) { return As<cIGZString>(window->GetCaption())->ToChar(); }

} // namespace

const void *cTSUICASComponentModifiers::OwnVTable() { return &ts2_cTSUICASComponentModifiers_vftable; }
const void *cTSUICASComponentModifiers::OwnHandlerVTable() { return &ts2_cTSUICASComponentModifiers_handler_vftable; }
const void *cTSUICASComponentModifiers::OwnComponentVTable() { return &ts2_cTSUICASComponentModifiers_component_vftable; }
const void *cTSUICASComponentModifiers::OwnFilterVTable() { return &ts2_cTSUICASComponentModifiers_filter_vftable; }
const void *cTSUICASComponentModifiers::OwnModifiersVTable() { return &ts2_cTSUICASComponentModifiers_modifiers_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentModifiers::Create() { return new cTSUICASComponentModifiers; }

// DEVIATION(init): 0x5f7147 leaves the words Init and Open set as the memory had them.
cTSUICASComponentModifiers::cTSUICASComponentModifiers()
    : mSelectedItem(0), mMinimumWeight(0.0f), mMaximumWeight(0.0f), mSliderPosition{}, mIsApplying(false), mHasMoved(false),
      mIsLetGo(false)
{
}

cTSUICASComponentModifiers::~cTSUICASComponentModifiers() noexcept {}

bool cTSUICASComponentModifiers::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentModifiers::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentModifiers *>(this);
    cTSUICASComponentModifiers::AddRef();
    return true;
}

bool cTSUICASComponentModifiers::Init(cITSUISimEditor *editor)
{
    cTSUICASComponent::Init(editor);
    LoadProperties(kSettings);
    mMinimumWeight = 0.0f;
    mMaximumWeight = 0.0f;
    mSelectedItem = 0;
    mSliderPosition.mMinimum = 0;
    mSliderPosition.mMaximum = 0;
    mIsApplying = false;
    mHasMoved = false;

    const cRZAutoRefCount<ifaces::cIGZWin> window(GetChildWindowFromIDRecursive(kItemGrid));
    if (window && window->QueryInterface(cIGZWinGrid::kIID, mGrid.AsPPVoid())) SetUpGrid(mGrid.Get());
    if (mProperties.Has(kValidGroup)) {
        const std::list<uint32_t> groups{mProperties.GetNumber(kValidGroup, false)};
        SetGroups(&groups);
    }
    mIsReversed = mProperties.Has(kReversed) && mProperties.GetBool(kReversed);
    if (mProperties.Has(kBinName)) SetBin(mProperties.GetText(kBinName));
    SetButtonHandler(kPreviousItemsButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentModifiers::OnPageButton));
    SetButtonHandler(kNextItemsButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentModifiers::OnPageButton));
    return true;
}

bool cTSUICASComponentModifiers::Shutdown()
{
    mGrid.Assign(nullptr);
    mSlider.Assign(nullptr);
    mBin.Assign(nullptr);
    mItemWindows.clear();
    mGroups.clear();
    mPositiveItems.clear();
    mNegativeItems.clear();
    return cTSUICASComponent::Shutdown();
}

void cTSUICASComponentModifiers::SetGroups(const std::list<uint32_t> *groups)
{
    SetItemsChanged(true);
    mGroups.clear();
    mGroups.insert(groups->begin(), groups->end());
}

void cTSUICASComponentModifiers::SetBin(const char *name)
{
    if (name)
        mCASSystem->FindBinByName(name, cITSBinInfo::kInterfaceId, mBin.AsPPVoid());
    else
        mBin.Assign(nullptr);
}

bool cTSUICASComponentModifiers::Close()
{
    mPositiveItems.clear();
    mNegativeItems.clear();
    return cTSUICASComponent::Close();
}

void cTSUICASComponentModifiers::NotifyPanels(uint32_t event)
{
    cTSUICASComponent::NotifyPanels(event);
    if (event & (kChangedAge | kChangedGender)) {
        SetItemsChanged(true);
        Open();
    } else if (event & kChangedLook) {
        RefreshItems();
    }
}

// ---- the items ----

bool cTSUICASComponentModifiers::Open()
{
    const bool wasActive = IsActive();
    mIsLetGo = true;
    if (!wasActive) {
        mSelectedItem = 0;
        mItemWindows.clear();
        SetItemsChanged(true);
        mHasMoved = false;
    }
    if (!wasActive || mItemsChanged) ListItems();
    mGrid->ClearAllCells();
    ShowPage();
    return cTSUICASComponent::Open();
}

// The items and their names again, from the modifiers of the panel's groups that fit the edited Sim. One item is all
// modifiers of a family: one for the whole range, or one for each side of zero.
void cTSUICASComponentModifiers::ListItems()
{
    mItemWindows.clear();
    mPositiveItems.clear();
    mNegativeItems.clear();
    mItemNames.clear();
    CASItemVector found;
    mCASSystem->GetModifiers(mBin.Get(), &found, nTSCASCore::PartKindBit(GetEditedPartKind()),
                             nTSCASCore::PartSubKindCode(GetEditedPartSubKind()), AgeIndexBit(GetEditedAgeIndex()));
    ItemFamilies families;
    for (const CASItem &item : found) {
        cITSPartModifierEntry *const modifier = ModifierOf(item);
        if (modifier && (mGroups.empty() || mGroups.count(modifier->GetGroupIndex()) != 0))
            families.Add(*modifier->GetFamily(), item);
    }

    uint32_t index = 0;
    for (const ItemFamilies::Family &family : families.InOrder()) {
        for (const CASItem &item : family.mItems) {
            cITSPartModifierEntry *const modifier = ModifierOf(item);
            const uint32_t range = modifier->GetValidRange();
            if (HasWholeRange(modifier)) {
                mPositiveItems[index].push_back(item);
                mNegativeItems.erase(index);
            } else if (range & kPositiveRange) {
                mPositiveItems[index].push_back(item);
            } else if (range & kNegativeRange) {
                mNegativeItems[index].push_back(item);
            }
        }
        mItemNames.push_back(KeyText(family.mKey));
        ++index;
    }
    SetItemsChanged(false);
    UpdatePager(static_cast<int32_t>(index), static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)),
                kNextItemsButton, kPreviousItemsButton, kItemScrollbar);
}

void cTSUICASComponentModifiers::ShowPage()
{
    const bool showsHidden = mSimEditor->ShowsHiddenContent();
    const cRZString groups = showsHidden ? GroupsText() : cRZString();
    GridFiller cells(mGrid.Get(), mProperties.GetNumber(kColumnCount, false));
    auto index = static_cast<uint32_t>(mFirstItem);
    for (const cRZString &name : mPageNames) {
        PageItem item{name, ItemsAt(mPositiveItems, index), ItemsAt(mNegativeItems, index), nullptr};
        const uint32_t id = index++ | kFirstItemWindow;
        if (item.mPositive) item.mModifier = ModifierOf(item.mPositive->front());
        if (!item.mModifier && item.mNegative) item.mModifier = ModifierOf(item.mNegative->front());
        if (!item.mModifier) continue;

        Tooltips tooltips;
        DescribeItem(item, groups, showsHidden, tooltips);
        const float weight = BodyPartSystem()->SumNamedWeights(name.ToChar(), 1);
        cRZAutoRefCount<ifaces::cIGZWin> window;
        MakeThumbnail(item, id, weight, tooltips, IsAllowed(item), window.AsPPVoid());
        if (!window) continue;
        cells.Add(window.Get());
        mItemWindows.Add(window.Get(), GetWindow(), mMinimumWeight, mMaximumWeight, weight, true);
    }
}

// What a pet wears can leave none of the parts a modifier changes to be seen.
bool cTSUICASComponentModifiers::IsAllowed(const PageItem &item) const
{
    if (mSimEditor->GetSpecies() == kEditorHuman) return true;
    const uint32_t parts = PartsOf(item.mPositive) | PartsOf(item.mNegative);
    return parts == 0 || (parts & mSimEditor->GetAllowedParts()) != 0;
}

void cTSUICASComponentModifiers::DescribeItem(const PageItem &item, const cRZString &groups, bool showsHidden,
                                              Tooltips &tooltips)
{
    const auto isShown = [](const CASItemVector *items) {
        return items && ModifierOf(items->front()) && FragmentOf(items->front());
    };
    bool isWhole = false;
    if (isShown(item.mPositive)) {
        const CASItem &side = item.mPositive->front();
        isWhole = HasWholeRange(ModifierOf(side));
        GetFragmentTooltip(FragmentOf(side), &tooltips.mPositive, showsHidden);
        if (showsHidden) DescribeSide(side, item, isWhole ? "Whole" : "Positive", 0, groups, &tooltips.mPositive);
    } else if (showsHidden) {
        tooltips.mPositive = "\nPositive Entry Missing ****";
    }

    if (isShown(item.mNegative)) {
        const CASItem &side = item.mNegative->front();
        GetFragmentTooltip(FragmentOf(side), &tooltips.mNegative, showsHidden);
        if (showsHidden) DescribeSide(side, item, "Negative", 1, groups, &tooltips.mNegative);
    } else if (isWhole) {
        tooltips.mNegative = tooltips.mPositive.ToChar();
    } else if (showsHidden) {
        tooltips.mNegative = "\nNegative Entry Missing ****";
    }
}

// For testers.
void cTSUICASComponentModifiers::DescribeSide(const CASItem &side, const PageItem &item, const char *title, uint32_t sideIndex,
                                              const cRZString &groups, cRZString *out)
{
    cRZString text;
    text.Sprintf("\n\n---%s Range---\n%s", title, ModifierOf(side)->GetSkinEntryBase()->GetName());
    out->Append(text);
    cRZString vertices;
    BodyPartSystem()->ReportGroupVertexIds(item.mName.ToChar(), sideIndex, &vertices);
    out->Append(vertices);
    text.Sprintf("\nGroups: '%s'\nLimits:  neg %f, pos %f", groups.ToChar(), item.mModifier->GetNegativeLimit(),
                 item.mModifier->GetPositiveLimit());
    out->Append(text);
    if (mIsReversed) out->Append("\nReversed in UI");
}

cRZString cTSUICASComponentModifiers::GroupsText() const
{
    cRZString groups;
    for (const uint32_t group : mGroups) {
        cRZString number;
        number.Sprintf("%d", group);
        if (!groups.IsEmpty()) groups.Append(",");
        groups.Append(number);
    }
    return groups;
}

// How far an item's weight goes each way.
void cTSUICASComponentModifiers::ReadLimits(uint32_t index)
{
    mMinimumWeight = -kDefaultLimit;
    mMaximumWeight = kDefaultLimit;
    const CASItemVector *const items = ItemsAt(mPositiveItems.count(index) != 0 ? mPositiveItems : mNegativeItems, index);
    cITSPartModifierEntry *const modifier = items ? ModifierOf(items->front()) : nullptr;
    if (!modifier) return;
    mMinimumWeight = modifier->GetNegativeLimit();
    mMaximumWeight = modifier->GetPositiveLimit();
}

void cTSUICASComponentModifiers::MakeThumbnail(const PageItem &item, uint32_t id, float weight, const Tooltips &tooltips,
                                               bool isEnabled, void **out)
{
    const ItemThumbnail thumbnail(ThumbnailScript(mProperties, kThumbnailScriptSetting, kThumbnailScript));
    if (!thumbnail.mFrame) return;
    thumbnail.mFrame->QueryInterface(cIGZWin::kIid, out);
    cIGZWin *const window = thumbnail.mFrame->GetWindow();
    window->SetCaption(&item.mName);
    window->SetID(id);
    window->SetFlag(kFlagEnabled, isEnabled);

    ReadLimits(id & ~kFirstItemWindow);
    const float shown = ScaleAboutZero(weight, mMinimumWeight, mMaximumWeight, static_cast<float>(kSliderMinimum),
                                       static_cast<float>(kSliderMaximum), mIsReversed);
    cRZAutoRefCount<cIGZWinSlider> slider;
    window->GetChildWindowFromID(kThumbnailSlider)->QueryInterface(cIGZWinSlider::kIID, slider.AsPPVoid());
    slider->SetMin(kSliderMinimum);
    slider->SetMax(kSliderMaximum);
    slider->SetValue(static_cast<int32_t>(shown));
    As<cIGZWin>(slider->GetWindow())->SetID(id | kItemSlider);
    As<cIGZWin>(slider->GetWindow())->SetFlag(kFlagEnabled, isEnabled);

    struct StepButton {
        uint32_t mControl;
        uint32_t mId;
        const cRZString &mTooltip;
        uint32_t mImage; // 0: the script's
    };
    const StepButton buttons[] = {
        {mIsReversed ? kThumbnailRightButton : kThumbnailLeftButton, id | kLessButton, tooltips.mNegative,
         item.mModifier->GetImageId(0)},
        {mIsReversed ? kThumbnailLeftButton : kThumbnailRightButton, id | kMoreButton, tooltips.mPositive,
         item.mModifier->GetImageId(1)},
    };
    for (const StepButton &made : buttons) {
        cRZAutoRefCount<cIGZWinBtn> button;
        window->GetChildWindowFromID(made.mControl)->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid());
        button->GetWindow()->SetID(made.mId);
        button->GetWindow()->SetCaption(&item.mName);
        button->SetStyle(cIGZWinBtn::kStyleCaption, false);
        if (!made.mTooltip.IsEmpty()) button->SetTooltip(&made.mTooltip);
        SetButtonHandler(button->GetWindow()->GetID(),
                         static_cast<cTSUIButtonHandler>(&cTSUICASComponentModifiers::OnStepButton));
        if (made.mImage != 0) {
            cRZAutoRefCount<cIGZLegacyImage> image;
            ui_image::LoadUIImageResource(made.mImage, cIGZBuffer::kIid, image.AsPPVoid(), clothing::kUIImageGroup);
            button->SetImageResource(image.Get());
        }
        button->GetWindow()->SetFlag(kFlagEnabled, isEnabled);
    }
}

// ---- what the controls do ----

bool cTSUICASComponentModifiers::DoMessage(cGZMessage *message)
{
    if (!IsActivated()) return false;
    const WindowMessage &command = *AsWindowMessage(message);
    if (command.id == WindowMessage::kCommand) {
        if (command.param1 == kSliderChanged) {
            mIsLetGo = false;
            OnSliderMoved(static_cast<uint32_t>(command.param2));
            return true;
        }
        if (command.param1 == kSliderReleased) {
            mIsLetGo = true;
            mSimEditor->RecordUndoStep(kChangedLook);
            mSimEditor->NotifyComponentChange(kChangedLook);
            As<ifaces::cIGZWinMgr>(GetCachedServiceObjectD())->SetFocus(GetMainWindow());
            return true;
        }
    }
    return cTSUICASComponent::DoMessage(message);
}

void cTSUICASComponentModifiers::OnPageButton(uint32_t buttonId)
{
    if (buttonId != kPreviousItemsButton && buttonId != kNextItemsButton) return;
    Scroll(static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)), buttonId == kNextItemsButton, kNextItemsButton,
           kPreviousItemsButton, kItemScrollbar);
}

// Moves the item's slider a step; the slider's own message does the rest.
void cTSUICASComponentModifiers::OnStepButton(uint32_t buttonId)
{
    const bool isLess = (buttonId & kLessButton) != 0;
    const float step = isLess ? -kButtonStep : kButtonStep;
    mSelectedItem = buttonId & ~(isLess ? kLessButton : kMoreButton);
    const auto item = mItemWindows.find(mSelectedItem);
    if (item == mItemWindows.end()) return;
    mMinimumWeight = item->second.mMinimum;
    mMaximumWeight = item->second.mMaximum;
    const cRZAutoRefCount<ifaces::cIGZWin> window(
        As<ifaces::cIGZWin>(item->second.mWindow->GetChildWindowFromID(mSelectedItem | kItemSlider)));
    cRZAutoRefCount<cIGZWinSlider> slider;
    if (window && window->QueryInterface(cIGZWinSlider::kIID, slider.AsPPVoid())) {
        mSliderPosition.mMinimum = slider->GetMin();
        mSliderPosition.mMaximum = slider->GetMax();
        mSliderPosition.mValue = static_cast<int32_t>(
            ScaleAboutZero(item->second.mWeight + step, mMinimumWeight, mMaximumWeight,
                           static_cast<float>(mSliderPosition.mMinimum), static_cast<float>(mSliderPosition.mMaximum),
                           mIsReversed));
        slider->SetValue(mSliderPosition.mValue);
    }
    mIsLetGo = true;
}

void cTSUICASComponentModifiers::OnSliderMoved(uint32_t sliderId)
{
    ifaces::cIGZWin *const window = GetChildWindowFromIDRecursive(sliderId);
    cRZAutoRefCount<cIGZWinSlider> slider;
    if (!window || !window->QueryInterface(cIGZWinSlider::kIID, slider.AsPPVoid())) return;
    mSelectedItem = sliderId & ~kItemSlider;
    ItemWindow &item = mItemWindows.find(mSelectedItem)->second;
    if ((sliderId & kFirstItemWindow) == kFirstItemWindow) {
        mHasMoved = true;
        item.mWeight = BodyPartSystem()->SumNamedWeights(NameOf(item.mWindow), 1);
    }
    mSliderPosition.Read(slider.Get());
    mSlider = slider;
}

bool cTSUICASComponentModifiers::Update(uint32_t time)
{
    cTSUICASComponent::Update(time);
    if (!IsActive()) return true;
    if (mSlider) SnapSliderToZero();
    mSlider.Assign(nullptr);
    if (mHasMoved && !mIsApplying) {
        mIsApplying = true;
        ApplySlider();
        mIsApplying = false;
        mHasMoved = false;
    }
    return true;
}

// A slider near the middle goes to it.
void cTSUICASComponentModifiers::SnapSliderToZero()
{
    if (!As<cIGZWin>(mSlider->GetWindow())->IsVisible() || mSelectedItem == 0) return;
    const int32_t reach = mItemWindows.find(mSelectedItem)->second.mIsTwoSided ? 10 : 5;
    const int32_t value = mSlider->GetValue();
    if (value != 0 && value > -reach && value < reach) mSlider->SetValue(0);
}

void cTSUICASComponentModifiers::ApplySlider()
{
    if (mSelectedItem == 0) return;
    const auto item = mItemWindows.find(mSelectedItem);
    if (item == mItemWindows.end()) return;
    mMinimumWeight = item->second.mMinimum;
    mMaximumWeight = item->second.mMaximum;
    const float change = item->second.WeightAt(mSliderPosition, mIsReversed) - item->second.mWeight;
    if (change != 0.0f) ChangeWeight(mSelectedItem, change);
}

void cTSUICASComponentModifiers::ChangeWeight(uint32_t itemId, float change)
{
    const auto item = mItemWindows.find(itemId);
    if (item == mItemWindows.end() || !item->second.mWindow) return;
    nTSCASCore::cITSCASBodyPartSystem *const body = BodyPartSystem();
    const cRZString name(NameOf(item->second.mWindow)); // telling of the change makes the window again
    const uint32_t kind = GetEditedPartKind();
    const uint32_t gender = GetEditedPartSubKind();
    body->AddNamedWeight(name.ToChar(), change);
    body->ApplyAllPasses(kind, gender, 0, 0);
    body->VisitIds(kind, gender);
    mSimEditor->ApplyBodyToModel();
    if (mIsLetGo) {
        mSimEditor->RecordUndoStep(kChangedLook);
        mSimEditor->NotifyComponentChange(kChangedLook);
    }
    item->second.mWeight = body->SumNamedWeights(name.ToChar(), 1);
}

bool __fastcall cTSUICASComponentModifiersAdapters::QueryInterface(cTSUICASComponentModifiers *self, void *, uint32_t riid,
                                                                   void **ppv)
{
    return self->cTSUICASComponentModifiers::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
