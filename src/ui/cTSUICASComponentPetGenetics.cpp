// cTSUICASComponentPetGenetics (src/ui/cTSUICASComponentPetGenetics.h).
#include "ui/cTSUICASComponentPetGenetics.h"

#include "cas/OutfitHelpers.h" // BodyPartSystem
#include "gz/cGZWinMgrW32.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled, FindChildIsOn
#include "rz/TopCallersA.h"  // SetWindowEnabled
#include "ui/CASPetPanelParts.h"
#include "ui/ChildWindows.h"
#include "ui/ClothingDialogShared.h" // SameKey, IsZeroKey
#include "ui/cIGZWinSlider.h"
#include "ui/cITSUISimEditor.h"
#include "ui/cTSUISimEditor.h"

#pragma comment(linker, "/alternatename:_ts2_PetGenetics_vftable=??_7cTSUICASComponentPetGenetics@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_PetGenetics_handler_vftable=??_7cTSUICASComponentPetGenetics@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_PetGenetics_component_vftable=??_7cTSUICASComponentPetGenetics@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_PetGenetics_filter_vftable=??_7cTSUICASComponentPetGenetics@nTSUICAS@@6BcIGZWinMessageFilter@@@")

extern "C" const OwnedVTable ts2_PetGenetics_vftable;
extern "C" const OwnedVTable ts2_PetGenetics_handler_vftable;
extern "C" const OwnedVTable ts2_PetGenetics_component_vftable;
extern "C" const OwnedVTable ts2_PetGenetics_filter_vftable;

namespace nTSUICAS {

using namespace nTSCASCore;
using clothing::IsZeroKey;

namespace {

// The tabs in the order they are set up: the window each shows, and the view the editor's camera is asked for.
struct TabSetup {
    uint32_t mIndex;
    uint32_t mWindow;
    uint32_t mCamera; // RequestTabCamera's argument: the view of the pet that goes with the tab (0x60002f)
};
using Panel = cTSUICASComponentPetGenetics;
// The tabs, by the script's captions: full pet, full face, brow and eyes, snout and jaw, body, ears, tails, coat shapes
// and fur accessories.
constexpr TabSetup kTabs[] = {
    {Panel::kStartTab, 0xed2a0009, 4}, {0, 0xed2a0001, 5}, {Panel::kEyesTab, 0xed2a0002, 1},
    {2, 0xed2a0003, 3},                {3, 0xed2a0004, 4}, {4, 0xed2a0005, 6},
    {5, 0xed2a0006, 7},                {Panel::kEarShapeTab, 0xed2a000a, 4}, {Panel::kFurAccessoriesTab, 0xed2a0008, 4},
};
constexpr uint32_t kEyesWindow = 0xed2a0002;
constexpr uint32_t kFirstTabWindow = 0xed2a0001;

// The panels in a tab's window.
constexpr uint32_t kTabPanelWindows[] = {0xf139172c, 0x713916a3, 0x31391665, 0x519d219a};
constexpr size_t kOverlaysPanel = 2;

// The shapes of ears by their button, from the one after kNoShapeButton.
constexpr const char *kEarShapes[Panel::kShapeCount] = {
    "647dfc52-aee4-4a52-abc5-291285e5e9bf", "8d617f79-aeee-4797-8d27-1eb3c35b20b9", "e2cacf57-5999-41fd-9527-b7119c006b50",
    "db34d739-31e1-4038-ba31-124c63eee884", "70c712cd-712b-4da6-9d0f-fa02b286fab9", "39b7f14a-34de-4fbc-857f-cc3cd7cc81c4",
    "80221b4c-744c-414f-bc42-5cf658c38e30",
};
constexpr uint32_t kLongRangeShapeButton = Panel::kNoShapeButton + 5;

// 0x5ffa3a: the button of the shape; kNoShapeButton for none, and for one that is unknown.
uint32_t ButtonOfShape(const CoatShapeMod &shape)
{
    for (uint32_t i = 0; i < Panel::kShapeCount; ++i) {
        if (shape.mName.mString == kEarShapes[i]) return Panel::kNoShapeButton + 1 + i;
    }
    return Panel::kNoShapeButton;
}

// 0x5ffc70: how strong the button's shape can be.
struct AmountRange {
    float mLow;
    float mHigh;
};
AmountRange RangeOfShape(uint32_t button) { return {button == kLongRangeShapeButton ? -1.0f : -0.5f, 1.0f}; }

cRZAutoRefCount<cIGZWinSlider> FindSlider(ifaces::cIGZWin *window, uint32_t id)
{
    cRZAutoRefCount<cIGZWinSlider> slider;
    const clothing::WindowRef child(clothing::FindChild(window, id));
    if (child) child->QueryInterface(cIGZWinSlider::kIID, slider.AsPPVoid());
    return slider;
}

void Reselect(cTSUITabGroup &tabs) { tabs.Select(tabs.GetSelected(), true, true); }

} // namespace

const void *cTSUICASComponentPetGenetics::OwnVTable() { return &ts2_PetGenetics_vftable; }
const void *cTSUICASComponentPetGenetics::OwnHandlerVTable() { return &ts2_PetGenetics_handler_vftable; }
const void *cTSUICASComponentPetGenetics::OwnComponentVTable() { return &ts2_PetGenetics_component_vftable; }
const void *cTSUICASComponentPetGenetics::OwnFilterVTable() { return &ts2_PetGenetics_filter_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentPetGenetics::Create() { return new cTSUICASComponentPetGenetics; }

cTSUICASComponentPetGenetics::cTSUICASComponentPetGenetics() {}

cTSUICASComponentPetGenetics::~cTSUICASComponentPetGenetics() noexcept {}

bool cTSUICASComponentPetGenetics::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentPetGenetics::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentPetGenetics *>(this);
    cTSUICASComponentPetGenetics::AddRef();
    return true;
}

// ---- the panel ----

void cTSUICASComponentPetGenetics::SetUpTabs(cTSUITabGroup &tabs, uint32_t firstTab)
{
    AddTabGroup(&tabs);
    tabs.Init(Self(), this, firstTab, kTabCount, firstTab);
    for (const TabSetup &tab : kTabs) {
        auto handler = static_cast<cTSUIButtonHandler>(&cTSUICASComponentPetGenetics::OnTab);
        if (tab.mIndex == kEyesTab) handler = static_cast<cTSUIButtonHandler>(&cTSUICASComponentPetGenetics::OnEyesTab);
        if (tab.mIndex == kEarShapeTab) handler = static_cast<cTSUIButtonHandler>(&cTSUICASComponentPetGenetics::OnEarShapeTab);
        const uint32_t id = firstTab + tab.mIndex;
        tabs.SetHandlers(id, handler, handler);
        tabs.AddWindowToShow(id, tab.mWindow);
        tabs.AddWindowToHide(id, tab.mWindow);
    }
}

bool cTSUICASComponentPetGenetics::Init(cITSUISimEditor *editor)
{
    constexpr auto kOnShapeButton = static_cast<cTSUIButtonHandler>(&cTSUICASComponentPetGenetics::OnShapeButton);

    cTSUICASComponent::Init(editor);
    mRecordsUndo = true;
    mSliderMoved = false;
    mEyeChoice = kBothEyes;
    mIsUpdating = false;
    SetUpTabs(mDogTabs, kFirstDogTab);
    for (uint32_t i = 0; i <= kShapeCount; ++i) mButtonHandlers[kNoShapeButton + i] = kOnShapeButton;
    mButtonHandlers[kWeakerButton] = kOnShapeButton;
    mButtonHandlers[kStrongerButton] = kOnShapeButton;
    SetSliderHandler(*this, kShapeSlider, static_cast<cTSUISliderHandler>(&cTSUICASComponentPetGenetics::OnShapeSlider));
    SetUpTabs(mCatTabs, kFirstCatTab);
    for (const TabSetup &tab : kTabs) TakeTabPanels(tab.mWindow, kFirstDogTab + tab.mIndex, kFirstCatTab + tab.mIndex);
    return true;
}

void cTSUICASComponentPetGenetics::TakeTabPanels(uint32_t windowId, uint32_t dogTab, uint32_t catTab)
{
    const clothing::WindowRef window(GetChildWindowFromIDRecursive(windowId));
    if (!window) return;
    TabPanels panels{};
    for (size_t i = 0; i < panels.size(); ++i) {
        cRZAutoRefCount<cITSUICASComponent> panel;
        if (!window->GetChildInterfaceRecursive(kTabPanelWindows[i], cITSUICASComponent::kIid, panel.AsPPVoid())) continue;
        AddPanel(*this, panel.Get());
        panel->GetWindow()->Hide();
        panels[i] = panel.Get();
        if (i != kOverlaysPanel || windowId != kEyesWindow) continue;
        if (panel->QueryInterface(cITSUICASComponentOverlays::kIid, mEyeOverlays.AsPPVoid())) {
            mEyeOverlays->SetTarget(this);
            mEyeOverlays->GetComponent()->GetWindow()->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
        }
    }
    mDogPanels[dogTab] = panels;
    mCatPanels[catTab] = panels;
}

bool cTSUICASComponentPetGenetics::Shutdown()
{
    if (mEyeOverlays) mEyeOverlays->SetTarget(nullptr);
    mEyeOverlays.Assign(nullptr);
    mDogPanels.clear();
    mCatPanels.clear();
    return cTSUICASComponent::Shutdown();
}

bool cTSUICASComponentPetGenetics::Open()
{
    if (!IsActive()) {
        SetItemsChanged(true);
        ShowSpeciesTabs();
        ShowChild(*this, kFirstDogTab + kFurAccessoriesTab, true);
        ShowChild(*this, kFirstCatTab + kFurAccessoriesTab, true);
        mSimEditor->QueueEvent(cTSUISimEditor::kEditSimFace, 0);
        mCatTabs.Select(kFirstCatTab + kStartTab, true, true);
        mDogTabs.Select(kFirstDogTab + kStartTab, true, true);
    }
    return cTSUICASComponent::Open();
}

bool cTSUICASComponentPetGenetics::Close()
{
    if (IsActive()) mSimEditor->QueueEvent(cTSUISimEditor::kDoneEditSimFace, 0);
    BodyPartSystem()->PushKind0("");
    return cTSUICASComponent::Close();
}

void cTSUICASComponentPetGenetics::NotifyPanels(uint32_t event)
{
    constexpr uint32_t kChangedSpecies = 0x1000;

    cTSUICASComponent::NotifyPanels(event);
    if (event & kChangedSpecies) ShowSpeciesTabs();
    if ((event & (kChangedLook | kChangedEyeColor)) && IsActive()) Reselect(ShownTabs());
}

void cTSUICASComponentPetGenetics::RefreshItems() { Reselect(mSimEditor->GetSpecies() == kEditorCat ? mCatTabs : mDogTabs); }

bool cTSUICASComponentPetGenetics::DoMessage(cGZMessage *message)
{
    constexpr uint32_t kForwarded = 0x1a; // param3: the message, a key forwarded by a child window; read by 0x5ffb6d

    if (!IsActivated()) return false;
    const WindowMessage &command = *AsWindowMessage(message);
    if (command.id == WindowMessage::kCommand && command.param1 == cITSUICASComponentOverlays::kFamilyChosen) {
        if (mEyeOverlays && static_cast<uint32_t>(command.param2) == mEyeOverlays->GetComponent()->GetWindow()->GetID())
            OnEyeColorChosen(static_cast<uint32_t>(command.param2));
        return true;
    }
    if (command.id == kForwarded) return DoMessage(reinterpret_cast<cGZMessage *>(command.param3));
    return cTSUICASComponent::DoMessage(message);
}

// ---- the tabs ----

bool cTSUICASComponentPetGenetics::ShowsCats() { return IsChildVisible(As<cIGZWin>(GetWindow()), kCatTabsWindow); }

// The tab with the same index in the other row is the one to go on with, when the row has it.
void cTSUICASComponentPetGenetics::ShowSpeciesTabs()
{
    const bool showsCats = ShowsCats();
    const bool isCat = mSimEditor->GetSpecies() == kEditorCat;
    if (showsCats != isCat) {
        cTSUITabGroup &tabs = isCat ? mCatTabs : mDogTabs;
        const uint32_t firstTab = isCat ? kFirstCatTab : kFirstDogTab;
        const uint32_t index = isCat ? mDogTabs.GetSelected() - kFirstDogTab : mCatTabs.GetSelected() - kFirstCatTab;
        uint32_t tab = firstTab + index;
        if (!HasTab(tabs, tab)) {
            ShowChild(*this, kFirstTabWindow + index, false);
            tab = firstTab + kStartTab;
        }
        tabs.Select(tab, true, true);
    }
    ShowChild(*this, kDogTabsWindow, !isCat);
    ShowChild(*this, kCatTabsWindow, isCat);
    ShowChild(*this, kFirstDogTab + kEarShapeTab, !isCat);
    ShowChild(*this, kFirstCatTab + kEarShapeTab, !isCat);
}

void cTSUICASComponentPetGenetics::ShowTabPanels(uint32_t tabId)
{
    const bool isDogTab = mDogPanels.contains(tabId);
    if (!isDogTab && !mCatPanels.contains(tabId)) return;
    const TabPanels &panels = isDogTab ? mDogPanels[tabId] : mCatPanels[tabId];
    const bool isSelected = (isDogTab ? mDogTabs : mCatTabs).GetSelected() == tabId;
    for (cITSUICASComponent *const panel : panels) {
        if (!panel) continue;
        if (isSelected) {
            panel->GetWindow()->SetVisible(1);
            panel->Open();
        } else {
            panel->GetWindow()->Hide();
            panel->Close();
        }
    }
}

void cTSUICASComponentPetGenetics::RequestTabCamera(uint32_t tabId)
{
    for (const TabSetup &tab : kTabs) {
        if (tabId == kFirstDogTab + tab.mIndex || tabId == kFirstCatTab + tab.mIndex)
            mSimEditor->QueueEvent(cTSUISimEditor::kCAPChangeCameraRequest, tab.mCamera);
    }
}

void cTSUICASComponentPetGenetics::OnTab(uint32_t tabId)
{
    if (GetWindow() && FindChildIsOn(GetWindow(), tabId)) RequestTabCamera(tabId);
    ShowTabPanels(tabId);
}

void cTSUICASComponentPetGenetics::OnEyesTab(uint32_t tabId)
{
    if (GetWindow() && FindChildIsOn(GetWindow(), tabId)) {
        RequestTabCamera(tabId);
        ChooseEye(IsZeroKey(*mSimEditor->GetAltEyeColor()) ? kBothEyes : kMainEye, true);
    }
    ShowTabPanels(tabId);
}

void cTSUICASComponentPetGenetics::OnEarShapeTab(uint32_t tabId)
{
    mRecordsUndo = true;
    if (GetWindow() && FindChildIsOn(GetWindow(), tabId)) {
        mSliderMoved = false;
        RequestTabCamera(tabId);
        const ShapeMod shape = *mSimEditor->GetCoatShapeMod();
        mShapeAmount = shape.mName.IsEmpty() ? 1.0f : shape.mAmount;
        UpdateShapeControls(shape, true);
    }
    ShowTabPanels(tabId);
}

// ---- the eyes ----

bool cTSUICASComponentPetGenetics::FilterMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kCommand && message->param1 == kButtonClicked) {
        const auto button = static_cast<uint32_t>(message->param2);
        if (button == kBothEyesButton || button == kAltEyeButton || button == kMainEyeButton) {
            OnEyeButton(button);
            return true;
        }
    }
    return cTSUICASComponent::FilterMessage(window, message);
}

void cTSUICASComponentPetGenetics::OnEyeButton(uint32_t buttonId)
{
    ChooseEye(buttonId == kBothEyesButton ? kBothEyes : buttonId == kAltEyeButton ? kAltEye : kMainEye, false);
}

// Eyes of one colour have no alternate colour; choosing one of the two starts it as the main one.
void cTSUICASComponentPetGenetics::ChooseEye(uint32_t choice, bool always)
{
    FindChildAndSetEnabled(GetWindow(), kBothEyesButton, choice == kBothEyes);
    FindChildAndSetEnabled(GetWindow(), kAltEyeButton, choice == kAltEye);
    FindChildAndSetEnabled(GetWindow(), kMainEyeButton, choice == kMainEye);
    if (choice == mEyeChoice && !always) return;
    mEyeChoice = choice;
    if (!GetWindow()) return;

    const bool hasAltColor = !IsZeroKey(*mSimEditor->GetAltEyeColor());
    const bool needsAltColor = choice != kBothEyes;
    if (hasAltColor != needsAltColor)
        mSimEditor->SetAltEyeColor(needsAltColor ? mSimEditor->GetEyeColor() : GetZeroResourceKey());
    mEyeColor = choice == kAltEye ? *mSimEditor->GetAltEyeColor() : *mSimEditor->GetEyeColor();
    if (mEyeOverlays) mEyeOverlays->SetChosenFamily(&mEyeColor);
    if (hasAltColor != needsAltColor) {
        mSimEditor->RecordUndoStep(kChangedEyeColor);
        RefreshBody();
    }
}

void cTSUICASComponentPetGenetics::OnEyeColorChosen(uint32_t)
{
    if (!GetWindow() || !mEyeOverlays) return;
    const Key &color = *mEyeOverlays->GetChosenFamily();
    if (IsZeroKey(color) || clothing::SameKey(mEyeColor, color)) return;
    mEyeColor = color;
    if (mEyeChoice == kAltEye) {
        mSimEditor->SetAltEyeColor(&mEyeColor);
    } else {
        mSimEditor->SetEyeColor(&mEyeColor);
        if (mEyeChoice == kBothEyes && !IsZeroKey(*mSimEditor->GetAltEyeColor()))
            mSimEditor->SetAltEyeColor(GetZeroResourceKey());
    }
    mSimEditor->RecordUndoStep(kChangedEyeColor);
    RefreshBody();
}

void cTSUICASComponentPetGenetics::RefreshBody()
{
    BodyPartSystem()->ApplyAll(GetEditedPartKind(), GetEditedPartSubKind(), 1, 0, 0, 0);
}

// ---- the ears ----

void cTSUICASComponentPetGenetics::OnShapeButton(uint32_t buttonId)
{
    constexpr float kStep = 0.1f;

    ShapeMod shape = *mSimEditor->GetCoatShapeMod();
    if (buttonId >= kWeakerButton) {
        if (buttonId == kWeakerButton) shape.mAmount -= kStep;
        if (buttonId == kStrongerButton) shape.mAmount += kStep;
        const AmountRange range = RangeOfShape(ButtonOfShape(shape));
        if (shape.mAmount < range.mLow) shape.mAmount = range.mLow;
        if (shape.mAmount > range.mHigh) shape.mAmount = range.mHigh;
    } else {
        if (shape.mName.IsEmpty()) shape.mAmount = mShapeAmount;
        if (buttonId == kNoShapeButton) {
            shape.mName = "";
            shape.mAmount = 0.0f;
        } else if (buttonId > kNoShapeButton && buttonId <= kNoShapeButton + kShapeCount) {
            shape.mName = kEarShapes[buttonId - kNoShapeButton - 1];
        }
    }
    UpdateShapeControls(shape, false);
    mSimEditor->SetCoatShapeMod(shape, false);

    cITSCASBodyPartSystem *const body = BodyPartSystem();
    const NamedWeight weight{shape.mName, shape.mAmount};
    body->PushKind6(&weight);
    body->ApplyAllPasses(GetEditedPartKind(), GetEditedPartSubKind(), 0, 1);
    body->VisitIds(GetEditedPartKind(), GetEditedPartSubKind());
    mSimEditor->ApplyBodyToModel();
    mSimEditor->RecordUndoStep(kChangedLook);
    mSimEditor->NotifyComponentChange(kChangedLook);
    mRecordsUndo = true;
}

void cTSUICASComponentPetGenetics::OnShapeSlider(uint32_t, bool released)
{
    mSliderMoved = true;
    mRecordsUndo = released;
    if (!released) return;
    mSimEditor->RecordUndoStep(kChangedLook);
    mSimEditor->NotifyComponentChange(kChangedLook);
    static_cast<cIGZWinMgr *>(GetCachedServiceObjectD())->SetFocus(As<cIGZUnknown>(GetMainWindow()));
}

bool cTSUICASComponentPetGenetics::Update(uint32_t time)
{
    cTSUICASComponent::Update(time);
    if (!IsActive() || !mSliderMoved || mIsUpdating) return true;
    mIsUpdating = true;
    ShapeMod shape = *mSimEditor->GetCoatShapeMod();
    if (const cRZAutoRefCount<cIGZWinSlider> slider = FindSlider(GetWindow(), kShapeSlider)) {
        const int32_t steps = slider->GetValue() - slider->GetMin();
        const float place = static_cast<float>(steps) / static_cast<float>(slider->GetMax() - slider->GetMin());
        const AmountRange range = RangeOfShape(ButtonOfShape(shape));
        shape.mAmount = (1.0f - place) * range.mLow + range.mHigh * place;
    }
    mShapeAmount = shape.mAmount;

    cITSCASBodyPartSystem *const body = BodyPartSystem();
    body->PushKind0("");
    mSimEditor->SetCoatShapeMod(shape, false);
    body->ApplyAllPasses(GetEditedPartKind(), GetEditedPartSubKind(), 0, 0);
    body->VisitIds(GetEditedPartKind(), GetEditedPartSubKind());
    mSimEditor->ApplyBodyToModel();
    if (mRecordsUndo) {
        mSimEditor->RecordUndoStep(kChangedLook);
        mSimEditor->NotifyComponentChange(kChangedLook);
    }
    mSliderMoved = false;
    mIsUpdating = false;
    return true;
}

// The slider is at its end for ears without a shape, so that one starts at its strongest.
void cTSUICASComponentPetGenetics::UpdateShapeControls(const ShapeMod &shape, bool isNewTab)
{
    for (uint32_t i = 0; i <= kShapeCount; ++i) FindChildAndSetEnabled(GetWindow(), kNoShapeButton + i, false);
    const uint32_t button = ButtonOfShape(shape);
    const bool hasShape = button != kNoShapeButton;
    if (hasShape || isNewTab) {
        if (const cRZAutoRefCount<cIGZWinSlider> slider = FindSlider(GetWindow(), kShapeSlider)) {
            if (hasShape) {
                const AmountRange range = RangeOfShape(button);
                const float place = (shape.mAmount - range.mLow) / (range.mHigh - range.mLow);
                const float low = static_cast<float>(slider->GetMin()) * (1.0f - place);
                slider->SetValue(static_cast<int32_t>(static_cast<float>(slider->GetMax()) * place + low));
            } else {
                slider->SetValue(slider->GetMax());
            }
        }
    }
    FindChildAndSetEnabled(GetWindow(), button, true);
    SetWindowEnabled(GetWindow(), kWeakerButton, hasShape);
    SetWindowEnabled(GetWindow(), kStrongerButton, hasShape);
    SetWindowEnabled(GetWindow(), kShapeSlider, hasShape);
}

bool __fastcall cTSUICASComponentPetGeneticsAdapters::QueryInterface(cTSUICASComponentPetGenetics *self, void *, uint32_t riid,
                                                                     void **ppv)
{
    return self->cTSUICASComponentPetGenetics::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
