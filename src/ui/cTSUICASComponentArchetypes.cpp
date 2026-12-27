// cTSUICASComponentArchetypes (src/ui/cTSUICASComponentArchetypes.h).
#include "ui/cTSUICASComponentArchetypes.h"

#include "app/AppInit.h" // HasOptionBits
#include "cas/AgeBits.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSBodyPartData.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSPartArchetypeEntry.h"
#include "cas/cTSSimFragment.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZCursor.h"
#include "gz/cRZKeyboard.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/cShape.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cIGZWinSlider.h"
#include "ui/cTSUICASComponentBin.h" // GetFragmentTooltip
#include "ui/cTSWinProcStepFillBar.h" // ScaleBetweenRanges

#include <cmath>
#include <cstring>
#include <string>

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentArchetypes_vftable=??_7cTSUICASComponentArchetypes@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentArchetypes_handler_vftable=??_7cTSUICASComponentArchetypes@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentArchetypes_component_vftable=??_7cTSUICASComponentArchetypes@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentArchetypes_filter_vftable=??_7cTSUICASComponentArchetypes@nTSUICAS@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentArchetypes_archetypes_vftable=??_7cTSUICASComponentArchetypes@nTSUICAS@@6B@")

extern "C" const OwnedVTable ts2_cTSUICASComponentArchetypes_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentArchetypes_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentArchetypes_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentArchetypes_filter_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentArchetypes_archetypes_vftable;

namespace nTSUICAS {
namespace {

using nTSCASCore::CASItem;
using nTSCASCore::cITSBinInfo;
using nTSCASCore::cITSBodyPartData;
using nTSCASCore::cITSCASBodyPartSystem;
using nTSCASCore::cITSPartArchetypeEntry;
using nTSCASCore::cITSSimFragment;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::PartPointVector;

constexpr uint32_t kThumbnailScript = 0xcb980e51; // when the panel's own script names none

// The settings of the panel's script.
constexpr const char *kRegionMaskSetting = "kCAFArchetypeRegionMask";
constexpr const char *kCameraRegionSetting = "kCAFArchetypeCameraRegion";
constexpr const char *kBinName = "kCAFArchetypeBinName";
constexpr const char *kPackBinName = "kCAFArchetypeBinNameEP6";
constexpr const char *kItemsPerPage = "kCAFArchetypesGridNumPerPage";
constexpr const char *kColumnCount = "kCAFArchetypesGridNumColumns";
constexpr const char *kThumbnailScriptSetting = "kArchetypeThumbnailScript";
constexpr const char *kKeepsBody = "kCASThumbnailSaveAndRestoreBPS";

constexpr uint32_t kPackOption = 0x400; // the option bit of the pack kPackBinName is for

// The controls of a thumbnail's script.
constexpr uint32_t kThumbnailSlider = 3;
constexpr uint32_t kThumbnailButton = 4;
constexpr uint32_t kThumbnailPicture = 6;

constexpr float kFullWeight = 1.0f;
constexpr float kNearlyFull = 0.99f; // a button is on from here
constexpr int32_t kSliderMaximum = 100;

// The spring: a cosine wave that dies out, stronger towards the old shape.
constexpr float kSpringSeconds = 0.75f;
constexpr float kSpringRadians = 21.99115f; // three and a half swings
constexpr float kPullBack = 1.5f;
constexpr uint32_t kLongestStep = 0x20; // ms; also what a step without time takes
constexpr const char *kSpringName = "bounceArchetype"; // what the body part system keeps mSpringShape as

constexpr int32_t kWorkingSnapshot = -1; // the body part system's snapshot for changes in the making
constexpr uint32_t kSharedYoungAdultKind = 7;
constexpr uint32_t kAdultKind = 3;

cITSPartArchetypeEntry *ArchetypeOf(const CASItem &item)
{
    return static_cast<cITSPartArchetypeEntry *>(item.refs[CASItem::kRefArchetype].Get());
}

void MakePartData(cRZAutoRefCount<cITSBodyPartData> &data)
{
    GZCOM()->GetClassObject(nTSCASCore::cTSBodyPartData::kResourceType, cITSBodyPartData::kInterfaceId, data.AsPPVoid());
}

// The picture of a human's part of the face has an outline in the thumbnail's script; 0 for none.
uint32_t OutlineOfRegion(const cRZString &regions)
{
    struct Outline {
        const char *mRegion;
        uint32_t mWindow;
    };
    constexpr Outline kOutlines[] = {{"brow", 7}, {"eyes", 8}, {"nose", 9}, {"mouth", 0x10}, {"jaw", 0x11}};
    for (const Outline &outline : kOutlines) {
        if (regions.StartsWith(outline.mRegion, static_cast<uint32_t>(std::strlen(outline.mRegion)), true)) return outline.mWindow;
    }
    return 0;
}

// The caption of an item's window: what the body part system knows the archetype by.
const char *NameOf(ifaces::cIGZWin *window) { return As<cIGZString>(window->GetCaption())->ToChar(); }

} // namespace

const void *cTSUICASComponentArchetypes::OwnVTable() { return &ts2_cTSUICASComponentArchetypes_vftable; }
const void *cTSUICASComponentArchetypes::OwnHandlerVTable() { return &ts2_cTSUICASComponentArchetypes_handler_vftable; }
const void *cTSUICASComponentArchetypes::OwnComponentVTable() { return &ts2_cTSUICASComponentArchetypes_component_vftable; }
const void *cTSUICASComponentArchetypes::OwnFilterVTable() { return &ts2_cTSUICASComponentArchetypes_filter_vftable; }
const void *cTSUICASComponentArchetypes::OwnArchetypesVTable() { return &ts2_cTSUICASComponentArchetypes_archetypes_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentArchetypes::Create() { return new cTSUICASComponentArchetypes; }

// DEVIATION(init): 0x5f42ef leaves the words Init sets as the memory had them.
cTSUICASComponentArchetypes::cTSUICASComponentArchetypes()
    : mSpringOffset(0.0f), mSpringTime(0), mLastTime(0), mElapsedTime(0), mSelectedItem(0), mMinimumWeight(0.0f),
      mMaximumWeight(0.0f), mSliderPosition{}, mIsStepping(false), mStage(kIdle)
{
}

cTSUICASComponentArchetypes::~cTSUICASComponentArchetypes() noexcept {}

bool cTSUICASComponentArchetypes::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentArchetypes::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentArchetypes *>(this);
    cTSUICASComponentArchetypes::AddRef();
    return true;
}

bool cTSUICASComponentArchetypes::Init(cITSUISimEditor *editor)
{
    cTSUICASComponent::Init(editor);
    mMinimumWeight = 0.0f;
    mMaximumWeight = 0.0f;
    mSelectedItem = 0;
    mSliderPosition.mMinimum = 0;
    mSliderPosition.mMaximum = 0;
    mLastTime = 0;
    mElapsedTime = 0;
    mSpringTime = 0;
    mIsStepping = false;
    mStage = kIdle;
    MakePartData(mOldShape);
    MakePartData(mNewShape);
    MakePartData(mSpringShape);

    if (mProperties.Has(kRegionMaskSetting)) SetRegionMask(mProperties.GetText(kRegionMaskSetting));
    if (mProperties.Has(kCameraRegionSetting))
        SetCameraRegion(mProperties.GetText(kCameraRegionSetting));
    else if (mProperties.Has(kRegionMaskSetting))
        SetCameraRegion(mProperties.GetText(kRegionMaskSetting));
    if (mProperties.Has(kBinName)) SetBin(mProperties.GetText(kBinName));

    const cRZAutoRefCount<ifaces::cIGZWin> window(GetChildWindowFromIDRecursive(kItemGrid));
    if (window && window->QueryInterface(cIGZWinGrid::kIID, mGrid.AsPPVoid())) SetUpGrid(mGrid.Get());
    SetButtonHandler(kPreviousItemsButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentArchetypes::OnPageButton));
    SetButtonHandler(kNextItemsButton, static_cast<cTSUIButtonHandler>(&cTSUICASComponentArchetypes::OnPageButton));
    return true;
}

bool cTSUICASComponentArchetypes::Shutdown()
{
    mGrid.Assign(nullptr);
    mSlider.Assign(nullptr);
    mBin.Assign(nullptr);
    mPackBin.Assign(nullptr);
    mItemWindows.clear();
    mItems.clear();
    mFound.clear();
    mOldShape.Assign(nullptr);
    mNewShape.Assign(nullptr);
    mSpringShape.Assign(nullptr);
    return cTSUICASComponent::Shutdown();
}

void cTSUICASComponentArchetypes::SetRegionMask(const char *regions) { mRegionMask = regions ? regions : ""; }

void cTSUICASComponentArchetypes::SetCameraRegion(const char *region) { mCameraRegion = region ? region : ""; }

void cTSUICASComponentArchetypes::SetBin(const char *name)
{
    if (name)
        mCASSystem->FindBinByName(name, cITSBinInfo::kInterfaceId, mBin.AsPPVoid());
    else
        mBin.Assign(nullptr);
    if (!static_cast<uint8_t>(appinit::HasOptionBits(kPackOption))) return;
    if (mProperties.Has(kPackBinName))
        mCASSystem->FindBinByName(mProperties.GetText(kPackBinName), cITSBinInfo::kInterfaceId, mPackBin.AsPPVoid());
    else
        mPackBin.Assign(nullptr);
}

bool cTSUICASComponentArchetypes::Update(uint32_t time)
{
    cTSUICASComponent::Update(time);
    if (IsActive()) Step();
    return true;
}

bool cTSUICASComponentArchetypes::Close()
{
    if (mStage != kIdle) {
        mStage = kSettling;
        Step();
    }
    mSelectedItem = 0;
    return cTSUICASComponent::Close();
}

void cTSUICASComponentArchetypes::NotifyPanels(uint32_t event)
{
    cTSUICASComponent::NotifyPanels(event);
    mStage = kIdle;
    if (event & (kChangedAge | kChangedGender)) {
        SetItemsChanged(true);
        Open();
    } else if (event & kChangedLook) {
        UpdateToggles();
    }
}

// ---- the items ----

bool cTSUICASComponentArchetypes::Open()
{
    const bool wasActive = IsActive();
    if (!wasActive) {
        mSelectedItem = 0;
        SetItemsChanged(true);
    }
    mItemWindows.clear();
    if (!wasActive || mItemsChanged) ListItems();
    mGrid->ClearAllCells();
    ShowPage();
    return cTSUICASComponent::Open();
}

// The bins' archetypes for every kind of Sim. They are read once.
void cTSUICASComponentArchetypes::FindArchetypes()
{
    constexpr uint32_t kAll = 0xffffffffu;
    if (!mFound.empty()) return;
    mCASSystem->GetArchetypes(mBin.Get(), &mFound, kAll, kAll, kAll);
    if (!mPackBin) return;
    nTSCASCore::CASItemVector packFound;
    mCASSystem->GetArchetypes(mPackBin.Get(), &packFound, kAll, kAll, kAll);
    for (const CASItem &item : packFound) mFound.push_back(item);
}

// The items and their names again: for each archetype the one that fits the edited Sim.
void cTSUICASComponentArchetypes::ListItems()
{
    mItems.clear();
    FindArchetypes();
    const uint32_t ages = nTSCASCore::PartKindBit(GetEditedPartKind());
    const uint32_t genders = nTSCASCore::PartSubKindCode(GetEditedPartSubKind());
    const uint32_t species = AgeIndexBit(GetEditedAgeIndex());
    ItemFamilies families;
    for (const CASItem &item : mFound) {
        cITSPartArchetypeEntry *const archetype = ArchetypeOf(item);
        if (!archetype) continue;
        cITSSkinEntryBase *const skin = archetype->GetSkinEntryBase();
        if ((skin->GetAge() & ages) && (skin->GetGender() & genders) && (skin->GetSpecies() & species))
            families.Add(*archetype->GetFamily(), item);
    }

    mItemNames.clear();
    uint32_t index = 0;
    for (const ItemFamilies::Family &family : families.InOrder()) {
        mItemNames.push_back(KeyText(family.mKey));
        mItems[index++] = family.mItems.front();
    }
    SetItemsChanged(false);
    UpdatePager(static_cast<int32_t>(mItems.size()), static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)),
                kNextItemsButton, kPreviousItemsButton, kItemScrollbar);
}

void cTSUICASComponentArchetypes::ShowPage()
{
    const bool hasBegun = HasRegionsBegun();
    const bool showsHidden = mSimEditor->ShowsHiddenContent();
    GridFiller cells(mGrid.Get(), mProperties.GetNumber(kColumnCount, false));
    auto index = static_cast<uint32_t>(mFirstItem);
    for (const cRZString &name : mPageNames) {
        const float weight = hasBegun ? BodyPartSystem()->TopMorphWeight(name.ToChar()) : 0.0f;
        const CASItem item = mItems[index];

        cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
        const cGZPersistResourceKey key = ArchetypeOf(item)->GetSkinEntryBase()->GetKey();
        CreateArchetypeThumbnailContext(&key, &mCameraRegion, cITSUIThumbnailFactoryCASContext::kIid, context.AsPPVoid());
        if (mProperties.Has(kKeepsBody)) context->SetKeepBody(mProperties.GetBool(kKeepsBody));
        cRZString tooltip;
        if (showsHidden) DescribeItem(item, name.ToChar(), &tooltip);

        cRZAutoRefCount<ifaces::cIGZWin> window;
        MakeThumbnail(name, index | kFirstItemWindow, weight, window.AsPPVoid(), context.Get(), tooltip);
        if (window) {
            cells.Add(window.Get());
            mItemWindows.Add(window.Get(), GetWindow(), mMinimumWeight, mMaximumWeight, weight, false);
        }
        ++index;
    }
}

// For testers.
void cTSUICASComponentArchetypes::DescribeItem(const CASItem &item, const char *name, cRZString *out)
{
    GetFragmentTooltip(static_cast<cITSSimFragment *>(item.refs[CASItem::kRefFragment].Get()), out, true);
    cITSCASBodyPartSystem *const body = BodyPartSystem();
    cRZString vertices;
    body->ReportVertexIds(name, &vertices);
    out->Append(vertices);
    out->Append("\nRegionMask: '");
    out->Append(mRegionMask);
    out->Append("'");
    if (mRegionMask.IsEmpty()) return;
    cRZString regions;
    body->ReportRegionMasks(mRegionMask.ToChar(), &regions);
    out->Append(regions);
}

void cTSUICASComponentArchetypes::MakeThumbnail(const cRZString &name, uint32_t id, float weight, void **out,
                                                cITSUIThumbnailFactoryCASContext *context, const cRZString &tooltip)
{
    const ItemThumbnail thumbnail(ThumbnailScript(mProperties, kThumbnailScriptSetting, kThumbnailScript));
    if (!thumbnail.mFrame) return;
    thumbnail.mFrame->QueryInterface(cIGZWin::kIid, out);
    cIGZWin *const window = thumbnail.mFrame->GetWindow();
    window->SetCaption(&name);
    window->SetID(id);
    mMinimumWeight = 0.0f;
    mMaximumWeight = kFullWeight;

    const float shown = ScaleBetweenRanges(weight, 0.0f, kFullWeight, 0.0f, static_cast<float>(kSliderMaximum));
    cRZAutoRefCount<cIGZWinSlider> slider;
    const cRZAutoRefCount<ifaces::cIGZWin> sliderWindow(As<ifaces::cIGZWin>(window->GetChildWindowFromID(kThumbnailSlider)));
    if (sliderWindow && sliderWindow->QueryInterface(cIGZWinSlider::kIID, slider.AsPPVoid())) {
        slider->SetMin(0);
        slider->SetMax(kSliderMaximum);
        slider->SetValue(static_cast<int32_t>(shown));
        As<ifaces::cIGZWin>(slider->GetWindow())->SetID(id | kItemSlider);
    }

    cRZAutoRefCount<cIGZWinBtn> button;
    const cRZAutoRefCount<ifaces::cIGZWin> buttonWindow(As<ifaces::cIGZWin>(window->GetChildWindowFromID(kThumbnailButton)));
    if (buttonWindow && buttonWindow->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) {
        SetContext(id | kItemButton, context);
        button->GetWindow()->SetID(id | kItemButton);
        button->GetWindow()->SetCaption(&name);
        button->SetStyle(cIGZWinBtn::kStyleCaption, false);
        button->SetTooltip(&tooltip);
        cIGZLegacyImage *states = nullptr;
        button->GetImage(&states);
        button->SetImage(3, states, nullptr);
        if (weight > kNearlyFull)
            button->SetOn();
        else
            button->SetOff();
        SetButtonHandler(button->GetWindow()->GetID(),
                         static_cast<cTSUIButtonHandler>(&cTSUICASComponentArchetypes::OnItemButton));
    }

    if (!context) return;
    const uint32_t outline = GetEditedAgeIndex() == kEditorHuman ? OutlineOfRegion(mRegionMask) : 0;
    SetChildFlagNotify(As<ifaces::cIGZWin>(window), kThumbnailPicture, 1, 0);
    if (outline != 0) SetChildFlagNotify(As<ifaces::cIGZWin>(window), outline, 1, 0);
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    const cRZAutoRefCount<cIGZUnknown> picture(thumbnail.mControls->FindWindowById(kThumbnailPicture));
    if (picture && picture->QueryInterface(cIGZWinBitmap::kIID, bitmap.AsPPVoid()))
        mPendingThumbnails.push_back(PendingThumbnail(context, As<ifaces::cIGZWin>(window), button.Get(), bitmap.Get(), nullptr));
}

// Reads back what the Sim's face has of each archetype on the page.
void cTSUICASComponentArchetypes::UpdateToggles()
{
    const bool hasBegun = HasRegionsBegun();
    uint32_t id = kFirstItemWindow | static_cast<uint32_t>(mFirstItem);
    for (size_t i = 0; i < mPageNames.size(); ++i, ++id) {
        auto *const window = As<ifaces::cIGZWin>(mGrid->GetWindow()->GetChildWindowFromIDRecursive(id));
        cRZAutoRefCount<cIGZWinBtn> button;
        if (!window || !window->GetChildInterfaceRecursive(id | kItemButton, cIGZWinBtn::kIID, button.AsPPVoid())) continue;
        const float weight = hasBegun ? BodyPartSystem()->TopMorphWeight(NameOf(window)) : 0.0f;
        if (const auto item = mItemWindows.find(id); item != mItemWindows.end()) item->second.mWeight = weight;
        SetButtonOn(button.Get(), weight > kNearlyFull);
    }
}

// ---- what the controls do ----

bool cTSUICASComponentArchetypes::DoMessage(cGZMessage *message)
{
    if (!IsActivated()) return false;
    const WindowMessage &command = *AsWindowMessage(message);
    const auto controlId = static_cast<uint32_t>(command.param2);
    if (command.id == WindowMessage::kCommand) {
        if (command.param1 == kThumbnailClicked && !cRZKeyboard::AsyncKeyDown(cRZKeyboard::kControl)) {
            OnItemButton((controlId & ~kItemButton) | kClickedPicture);
            return true;
        }
        if (command.param1 == kSliderChanged) {
            OnSliderMoved(controlId);
            return true;
        }
    }
    return cTSUICASComponent::DoMessage(message);
}

void cTSUICASComponentArchetypes::OnPageButton(uint32_t buttonId)
{
    if (buttonId != kPreviousItemsButton && buttonId != kNextItemsButton) return;
    Scroll(static_cast<int32_t>(mProperties.GetNumber(kItemsPerPage, false)), buttonId == kNextItemsButton, kNextItemsButton,
           kPreviousItemsButton, kItemScrollbar);
}

void cTSUICASComponentArchetypes::OnItemButton(uint32_t buttonId)
{
    constexpr float kClickedPictureStep = 0.1f;

    if (mIsStepping) return;
    mSliderPosition.mMinimum = 0;
    mSliderPosition.mMaximum = kSliderMaximum;
    if (buttonId & kItemButton) {
        mSliderPosition.mValue = kSliderMaximum;
        mStage = kReplacing;
        mSelectedItem = buttonId & ~kItemButton;
    } else {
        mSelectedItem = buttonId & ~kClickedPicture;
        if (const auto item = mItemWindows.find(mSelectedItem); item != mItemWindows.end()) {
            mMinimumWeight = item->second.mMinimum;
            mMaximumWeight = item->second.mMaximum;
            mSliderPosition.mValue =
                static_cast<int32_t>(ScaleBetweenRanges(item->second.mWeight + kClickedPictureStep, mMinimumWeight,
                                                        mMaximumWeight, 0.0f, static_cast<float>(kSliderMaximum)));
            mStage = kMixing;
        }
    }
    UpdateToggles();
}

void cTSUICASComponentArchetypes::OnSliderMoved(uint32_t sliderId)
{
    auto *const window = As<ifaces::cIGZWin>(GetChildWindowFromIDRecursive(sliderId));
    cRZAutoRefCount<cIGZWinSlider> slider;
    if (!window || !window->QueryInterface(cIGZWinSlider::kIID, slider.AsPPVoid())) return;
    mSelectedItem = sliderId & ~kItemSlider;
    ItemWindow &item = mItemWindows.find(mSelectedItem)->second;
    if ((sliderId & kFirstItemWindow) == kFirstItemWindow) {
        if (mStage == kIdle) mStage = kMixing;
        item.mWeight = BodyPartSystem()->TopMorphWeight(NameOf(item.mWindow));
    }
    mSliderPosition.Read(slider.Get());
    mSlider = slider;
}

// ---- changing the face ----

void cTSUICASComponentArchetypes::Step()
{
    if (mIsStepping) return;
    cRZAutoRefCount<cIGZTimerService> clock;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(clock.AsPPVoid());
    const uint32_t now = clock->GetTime();
    mElapsedTime = now - mLastTime;
    mLastTime = now;

    // What a stage does tells the panels of the change, this one too.
    mIsStepping = true;
    switch (mStage) {
    case kMixing:
        MixIn();
        mStage = kIdle;
        break;
    case kReplacing: mStage = Replace() ? kStartingToSpring : kIdle; break;
    case kStartingToSpring:
        mSpringTime = 0;
        mSpringOffset = 1.0f;
        mStage = kSpringing;
        SetEditorBusy(true);
        break;
    case kSpringing: Spring(); break;
    case kSettling:
        Settle();
        mStage = kIdle;
        break;
    case kIdle: break;
    }
    mIsStepping = false;
}

void cTSUICASComponentArchetypes::MixIn()
{
    if (mSelectedItem == 0) return;
    const auto item = mItemWindows.find(mSelectedItem);
    if (item == mItemWindows.end()) return;
    mMinimumWeight = item->second.mMinimum;
    mMaximumWeight = item->second.mMaximum;
    const float change = item->second.WeightAt(mSliderPosition, false) - item->second.mWeight;
    if (change == 0.0f) return;
    ChangeWeight(mSelectedItem, change);
    mSimEditor->RecordUndoStep(kChangedLook);
}

// Gives the Sim all of the archetype, keeping its face from before and after for the spring. False when it has it.
bool cTSUICASComponentArchetypes::Replace()
{
    const auto item = mItemWindows.find(mSelectedItem);
    if (item == mItemWindows.end() || !item->second.mWindow) return false;
    mMinimumWeight = item->second.mMinimum;
    mMaximumWeight = item->second.mMaximum;
    const float change = item->second.WeightAt(mSliderPosition, false) - item->second.mWeight;
    if (change == 0.0f) return false;

    cITSCASBodyPartSystem *const body = BodyPartSystem();
    SetEditorBusy(true);
    RecordOldShape();
    ChangeWeight(mSelectedItem, change);
    body->SaveSnapshot(kWorkingSnapshot);
    mSimEditor->RecordUndoStep(kChangedLook);
    RecordNewShape();
    body->PopEntry(0);
    mSimEditor->MarkChanged(kChangedLook);
    mSimEditor->Refresh(true, true);
    return true;
}

void cTSUICASComponentArchetypes::Spring()
{
    mSpringTime += mElapsedTime == 0 || mElapsedTime > kLongestStep ? kLongestStep : mElapsedTime;
    const float seconds = static_cast<float>(static_cast<double>(mSpringTime)) * 0.001f;
    const float rest = (kSpringSeconds - seconds) / kSpringSeconds;
    const double angle = seconds * kSpringRadians / kSpringSeconds;
    mSpringOffset = static_cast<float>(std::cos(angle)) * rest;
    if (mSpringOffset < 0.0f) mSpringOffset *= kPullBack;
    if (rest <= 0.0f) {
        mSpringOffset = 0.0f;
        mStage = kSettling;
    }
    OffsetSpringShape(-mSpringOffset);
    ShowSpringShape();
}

void cTSUICASComponentArchetypes::Settle()
{
    BodyPartSystem()->RestoreSnapshot(kWorkingSnapshot);
    SetEditorBusy(false);
    mSimEditor->MarkChanged(kChangedLook);
    mSimEditor->Refresh(true, true);
    mSimEditor->NotifyComponentChange(kChangedLook);
}

void cTSUICASComponentArchetypes::ChangeWeight(uint32_t itemId, float change)
{
    const auto item = mItemWindows.find(itemId);
    if (item == mItemWindows.end() || !item->second.mWindow) return;
    ifaces::cIGZWin *const window = item->second.mWindow;
    if (!HasRegionsBegun()) BeginRegions();
    BodyPartSystem()->AddMorph(NameOf(window), change, 1);
    ApplyToBody();
    mSimEditor->ApplyBodyToModel();
    item->second.mWeight = BodyPartSystem()->TopMorphWeight(NameOf(window));
    mSimEditor->NotifyComponentChange(kChangedLook);
}

void cTSUICASComponentArchetypes::RecordOldShape()
{
    mOldShape->Clear();
    mNewShape->Clear();
    mSpringShape->Clear();
    ApplyToBody();
    BodyPartSystem()->ApplyToAllParts(mOldShape.Get());
    BodyPartSystem()->ApplyToAllParts(mSpringShape.Get());
}

void cTSUICASComponentArchetypes::RecordNewShape()
{
    ApplyToBody();
    BodyPartSystem()->ApplyToAllParts(mNewShape.Get());
}

// Puts every point of the spring's shape `amount` of the way from the old shape to the new one past the new one.
void cTSUICASComponentArchetypes::OffsetSpringShape(float amount)
{
    cITSCASBodyPartSystem *const body = BodyPartSystem();
    uint32_t kind = GetEditedPartKind();
    if (kind == kSharedYoungAdultKind) kind = kAdultKind;
    // Only humans have shapes of their own for each gender.
    const uint32_t gender = AgeIndexBit(GetEditedAgeIndex()) == 1 ? GetEditedPartSubKind() : 0;
    for (const uint32_t part : *body->GetIds()) {
        nGZSceneGraph::ShapeLodVector levels;
        static_cast<nGZSceneGraph::cIShape *>(body->GetPart(kind, gender, part))->GetPartLods(&levels);
        for (const int32_t level : levels) {
            if (level != 0 && !body->GetByte120()) continue;
            const auto pointsOf = [&](const cRZAutoRefCount<cITSBodyPartData> &shape) {
                return shape->GetPoints(
                    shape->MakeId(kind, static_cast<uint8_t>(gender), static_cast<uint8_t>(level), part, true));
            };
            const PartPointVector *const oldPoints = pointsOf(mOldShape);
            const PartPointVector *const newPoints = oldPoints ? pointsOf(mNewShape) : nullptr;
            const PartPointVector *const shownPoints = newPoints ? pointsOf(mSpringShape) : nullptr;
            if (!shownPoints) continue;
            PartPointVector points(*shownPoints);
            ExtendPoints(*oldPoints, *newPoints, points, amount);
            mSpringShape->SetPoints(
                mSpringShape->MakeId(kind, static_cast<uint8_t>(gender), static_cast<uint8_t>(level), part, true), &points);
        }
    }
}

void cTSUICASComponentArchetypes::ShowSpringShape()
{
    BodyPartSystem()->ImportPartData(mSpringShape.Get(), kSpringName);
    BeginRegions();
    BodyPartSystem()->AddMorph(kSpringName, kFullWeight, 1);
    ApplyToBody();
    mSimEditor->ApplyBodyToModel();
}

void cTSUICASComponentArchetypes::ApplyToBody()
{
    cITSCASBodyPartSystem *const body = BodyPartSystem();
    const uint32_t kind = GetEditedPartKind();
    const uint32_t gender = GetEditedPartSubKind();
    body->ApplyAllPasses(kind, gender, 0, 0);
    body->VisitIds(kind, gender);
}

// The changes that follow are to this panel's regions of the body.
void cTSUICASComponentArchetypes::BeginRegions()
{
    if (mRegionMask.IsEmpty()) {
        BodyPartSystem()->PushKind0("");
        return;
    }
    cRZString regions(mRegionMask);
    regions.Append(";");
    BodyPartSystem()->PushKind0(regions.ToChar());
}

// Whether the last changes were: the system then has them under the mask's text, as it was or as BeginRegions gave it.
bool cTSUICASComponentArchetypes::HasRegionsBegun() const
{
    const char *const regions = BodyPartSystem()->GetText();
    return regions && (mRegionMask.mString == regions || mRegionMask.mString + ";" == regions);
}

// While the face springs the editor's window takes no input.
void cTSUICASComponentArchetypes::SetEditorBusy(bool busy)
{
    cRZAutoRefCount<ifaces::cIGZWin> window(mSimEditor->GetWindow());
    if (!window && !mSimEditor->QueryInterface(cIGZWin::kIid, window.AsPPVoid())) return;
    ShowUICursor(cRZCursorManager::kWait); // ORIGINAL-BUG: 0x5f57a8 shows the wait cursor when it is over, too
    window->SetFlag(kFlagIgnoresMouse, busy);
    window->SetFlag(kFlagEnabled, !busy);
}

bool __fastcall cTSUICASComponentArchetypesAdapters::QueryInterface(cTSUICASComponentArchetypes *self, void *, uint32_t riid,
                                                                    void **ppv)
{
    return self->cTSUICASComponentArchetypes::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
