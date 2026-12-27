// cTSWinProcVanityDialog (src/ui/cTSWinProcVanityDialog.h): the dialog's frame, its window and its tabs. What the sim
// looks like (the head view, the overlays and jewelry offered, taking the changes) is in
// cTSWinProcVanityDialogLook.size.cpp. Built /O1 as the game's.
#include "ui/cTSWinProcVanityDialogHelpers.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZString.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZCursor.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesC.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/GZWinHelpers.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinPersonHead.h"
#include "ui/cTSWinSceneDBShape.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcVanityDialog_vftable=??_7cTSWinProcVanityDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcVanityDialog_face_vftable=??_7cTSWinProcVanityDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcVanityDialog_Constructor=??0cTSWinProcVanityDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcVanityDialog_Destructor=??1cTSWinProcVanityDialog@@UAE@XZ")

using namespace vanity;
using nTSCASCore::SkinKey;
using Window = ifaces::cIGZWin;
using WindowRef = cRZAutoRefCount<Window>;
using ComponentRef = cRZAutoRefCount<cITSUICASComponent>;

namespace {

constexpr uint32_t kWinFlagVisible = 1;
constexpr uint32_t kWinFlagCenter = 0x2000;

// Windows of the script.
constexpr uint32_t kPropertiesWindow = 0xcc73d96;
constexpr uint32_t kHeadWindow = 0xacb91188;
constexpr uint32_t kHairPanel = 0x2cedf326;
constexpr uint32_t kMakeupPanel = 0x2cedf327;
constexpr uint32_t kFaceOverlayPanel = 0x2cedf328;
constexpr uint32_t kFacialHairPanel = 0xad4f1b1c;
constexpr uint32_t kHairColorPanel = 0x2d4f258c;
constexpr uint32_t kHairComponent = 0x2ced6a8d;
constexpr uint32_t kFaceOverlayComponent = 0x6ca52066;
constexpr uint32_t kFacialHairComponent = 0x8d4f1feb;
constexpr uint32_t kMakeupComponents[] = {0x6ca52067, 0x6ca52068, 0x6ca52069, 0xad474c78};
constexpr uint32_t kJewelryComponents[] = {0x6ca52071, 0x6ca52072, 0x6ca52070};
constexpr uint32_t kCompactPanels[] = {0xed2a53c1, 0x8cb8a7a5, 0xacb8a7bb, 0x2cb8a844, 0x4cb8a856, 0x4cb8a868};
constexpr uint32_t kCompactComponents[] = {0x4ca50588, 0xacb8a9ae}; // what a compact panel can hold

constexpr uint32_t kElderAgeCode = 4;
constexpr uint32_t kOutfitTypeId = 0xac598eac; // cTSSimOutfitData
constexpr uint32_t kOutfitIid = 0xac598ea8;

constexpr uint32_t kPersonDataMonsterFlags = 0x54;

// A window's slot 99 with its argument typed (cIGZWin::SetUserData takes a word): the hair colour buttons are told the
// dialog's window.
class cIWindowUserData : public padslots::PurePadAfter<cIGZUnknown, 96> {
public:
    virtual void SetUserWindow(Window *window) = 0; // slot 99
};

Window *ParentOf(Window *window) { return static_cast<Window *>(window->GetParent()); }

void SetMouseCursor(uint32_t id)
{
    ServiceQueryHolder holder;
    holder.QueryWithIdsA();
    auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(holder.mObject);
    static_cast<cIGZCursorManager *>(winMgr->GetCursorManager())->GetCursor(id)->SetCursor(true);
    holder.ReleaseObject();
}

float FloatProperty(const cTSUIPropertyTable &properties, const char *name, float fallback)
{
    return properties.Has(name) ? properties.GetFloat(name) : fallback;
}

// The hair colour a button stands for: its caption is the colour's GUID.
SkinKey CaptionKey(Window *button)
{
    SkinKey key;
    hexparse::ParseGuidText(&key, static_cast<cIGZString *>(button->GetCaption())->ToChar());
    return key;
}

// The second image of a button's frame cut to the shape of the first.
void MaskButtonImage(Window *button)
{
    cRZAutoRefCount<cIGZWinBitmap> shape;
    cRZAutoRefCount<cIGZWinBitmap> color;
    if (!ParentOf(button)->GetChildInterface(0, cIGZWinBitmap::kIID, shape.AsPPVoid())) return;
    if (!ParentOf(button)->GetChildInterface(1, cIGZWinBitmap::kIID, color.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> mask;
    cRZAutoRefCount<cIGZBuffer> image;
    if (!shape->GetImage(cIGZBuffer::kIid, mask.AsPPVoid())) return;
    if (!color->GetImage(cIGZBuffer::kIid, image.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> masked;
    if (!ui_image::CopyBuffer(image.Get(), cIGZBuffer::kIid, masked.AsPPVoid())) return;
    ui_image::ApplyAlphaMask(mask.Get(), masked.Get());
    color->SetImage(reinterpret_cast<cIGZLegacyImage *>(masked.Get()));
}

// A component not yet in the list is given the editor and added.
void AddOnce(std::vector<ComponentRef> &list, cITSUICASComponent *component, vanity::cITSUISimEditor *editor)
{
    const auto isIt = [component](const ComponentRef &other) { return other.Get() == component; };
    if (std::find_if(list.begin(), list.end(), isIt) != list.end()) return;
    if (editor != nullptr) component->SetEditor(editor);
    list.push_back(ComponentRef(component));
}

// The editor under the panels' name for it (the same interface, 0x4bb92320).
::cITSUISimEditor *PanelEditor(vanity::cITSUISimEditor *editor)
{
    return reinterpret_cast<::cITSUISimEditor *>(editor);
}

void ShowComponent(cITSUICASComponent *component)
{
    component->GetWindow()->SetVisible(1);
    component->Activate();
}

uint32_t CompactPanelOfTab(uint32_t tab)
{
    switch (tab) {
    case cTSWinProcVanityDialog::kCompactTab1: return 0x8cb8a7a5;
    case cTSWinProcVanityDialog::kCompactTab2: return 0xacb8a7bb;
    case cTSWinProcVanityDialog::kCompactTab3: return 0x2cb8a844;
    case cTSWinProcVanityDialog::kCompactTab4: return 0x4cb8a856;
    case cTSWinProcVanityDialog::kCompactTab5: return 0x4cb8a868;
    default: return 0xed2a53c1; // kCompactTab6
    }
}

} // namespace

bool __cdecl HasFixedHair(cITSPerson *person)
{
    return person != nullptr && (person->GetPersonData(kPersonDataMonsterFlags, 1) & 0x100) != 0;
}

// 0x6d5f18
void VanityTabSelector::operator()(cIGZWinBtn *button) const
{
    if (reinterpret_cast<Window *>(button->GetWindow())->GetID() == mSelected) {
        button->SetOn();
    } else {
        button->SetOff();
    }
}

cITSObjectDialog *__cdecl cTSWinProcVanityDialog::Create() { return new cTSWinProcVanityDialog; }

cTSWinProcVanityDialog::cTSWinProcVanityDialog()
{
    mMakeupComponents.reserve(4);
    mJewelryComponents.reserve(5);
    mTabButtons.reserve(8);
}

cTSWinProcVanityDialog::~cTSWinProcVanityDialog() noexcept {}

bool cTSWinProcVanityDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// ---- Messages -------------------------------------------------------------------------------------------------------

bool cTSWinProcVanityDialog::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kTick) return cRZWinProc4::DoWinProcMessage(window, message);

    if (mHead) TurnHead();

    const bool changed = mEditor->GetChanges() != 0;
    for (const auto &component : mMakeupComponents) component->Refresh(1);
    for (const auto &component : mJewelryComponents) component->Refresh(1);
    if (mHairComponent) mHairComponent->Refresh(1);
    if (mFaceOverlays) mFaceOverlays->GetComponent()->Update(1);
    if (mFacialHair) mFacialHair->GetComponent()->Update(1);
    if (changed) {
        RefreshHead();
        mEditor->ClearChanged();
    }
    return false;
}

void cTSWinProcVanityDialog::TurnHead()
{
    cRZAutoRefCount<cITSWinSceneDBShape> shape;
    if (!mHead->QueryInterface(cITSWinSceneDBShape::kIid, shape.AsPPVoid())) return;
    if (mRotationSpeed != 0.0f) shape->RotateYaw(mRotationSpeed);
    if (mZoomSpeed == 0.0f) return;

    mZoom += mZoomSpeed;
    float zoomMin = 0.1f;
    float zoomMax = 10.0f;
    if (mProperties.Has("kZoomMin") && mProperties.Has("kZoomMax")) {
        zoomMin = mProperties.GetFloat("kZoomMin");
        zoomMax = mProperties.GetFloat("kZoomMax");
    }
    if (zoomMin > mZoom) mZoom = zoomMin;
    if (mZoom > zoomMax) mZoom = zoomMax;
    mHead->SetZoomScale(mZoom);
    shape->FrameShapeZoom(mZoom, 0.0f);
}

bool cTSWinProcVanityDialog::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mProperties.LoadFromChild(reinterpret_cast<::cIGZWin *>(mWindow.Get()), kPropertiesWindow);
    mWindow->SetFlag(kWinFlagCenter, 1);
    if (!mWindow->GetChildInterfaceRecursive(kHeadWindow, cITSWinPersonHead::kIID, mHead.AsPPVoid())) return true;
    cRZAutoRefCount<cITSWinSceneDBShape> shape;
    if (!mHead->QueryInterface(cITSWinSceneDBShape::kIid, shape.AsPPVoid())) return true;
    shape->LoadLighting("VanityDialog");
    shape->InitAnimation(nullptr);
    mHead->SetCameraAngle(FloatProperty(mProperties, "kFOV", 10.0f));
    shape->ScaleLightIntensities(1.0f);
    shape->SetRotationControl(true, false, FloatProperty(mProperties, "kUpAxisRotationSpeed", 0.01f), 1.0f);
    return true;
}

bool cTSWinProcVanityDialog::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mEditor = nullptr;
    mHead = nullptr;
    mPerson = nullptr;
    mOutfit = nullptr;
    mProperties.mProperties.clear();
    return true;
}

bool cTSWinProcVanityDialog::OnCommand(Window *window, WindowMessage *message)
{
    const uint32_t command = message->param1;
    const uint32_t detail = message->param2;
    switch (command) {
    case kCommandButtonClick: return OnButtonClick(window, message);
    case kCommandHeadChange: RefreshHead(); return true;
    case kCommandComponentChange:
        for (const auto &component : mMakeupComponents) component->NotifyChange(detail);
        for (const auto &component : mJewelryComponents) component->Refresh(1);
        return true;
    case kCommandButtonHeld: {
        const float rotation = FloatProperty(mProperties, "kUpAxisRotationSpeedButtons", 0.01f);
        const float zoom = FloatProperty(mProperties, "kZoomSpeed", 0.01f);
        const bool held = message->param3 != 0;
        switch (detail) {
        case kButtonRotateRight: mRotationSpeed = held ? rotation : 0.0f; return true;
        case kButtonRotateLeft: mRotationSpeed = held ? -rotation : 0.0f; return true;
        case kButtonZoomOut: mZoomSpeed = held ? -zoom : 0.0f; return true;
        case kButtonZoomIn: mZoomSpeed = held ? zoom : 0.0f; return true;
        default: break;
        }
        break;
    }
    default: break;
    }
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcVanityDialog::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    const uint32_t id = message->param2;
    switch (id) {
    case kButtonAccept: return AcceptChanges();
    case kButtonCancel: return CancelChanges();
    case kCompactTab1:
    case kCompactTab2:
    case kCompactTab3:
    case kCompactTab4:
    case kCompactTab5:
    case kCompactTab6:
    case kTabHair:
    case kTabMakeup:
    case kTabCostumeMakeup:
    case kTabHeadAccessories:
    case kTabBeards:
    case kTabEyebrows:
    case kTabStubble:
    case kTabJewelry: return SelectTab(id);
    default: break;
    }

    if ((id & kFirstHairColorButton) != 0) {
        const WindowRef panel(FindChild(mWindow.Get(), kHairColorPanel));
        const WindowRef button(panel ? FindChild(panel.Get(), id) : nullptr);
        if (button) {
            mFacialHairColor = CaptionKey(button.Get());
            BodyPartSystem()->StoreBlockC8(&mFacialHairColor);
            mFacialHair->GetComponent()->NotifyPanels(cITSUICASComponent::kHairColorChange);
            GZWinEnableOnlyInRange(panel.Get(), kFirstHairColorButton, kHairColorButtonCount, id);
            RefreshHead();
            return true;
        }
    }
    if ((id & kFirstJewelryButton) != 0) {
        const WindowRef panel(FindChild(mWindow.Get(), kJewelryPanel));
        const WindowRef button(panel ? FindChild(panel.Get(), id) : nullptr);
        if (button) {
            constexpr uint32_t kCategoryButtonBase = 0x921bfd00; // the category buttons are in the 256 ids from here
            if ((id & 0xffffff00) == kCategoryButtonBase) {
                SelectCategory(id);
            } else {
                mJewelryTab = id;
                ShowJewelry(id);
                GZWinEnableOnlyInRange(panel.Get(), kFirstJewelryButton, kJewelryButtonCount, id);
                // ORIGINAL-BUG: meant for the category buttons, but those start at 0x921bfda1.
                GZWinEnableOnlyInRange(panel.Get(), kCategoryButtonBase, 6, ButtonOfCategory(mCategory));
            }
            RefreshHead();
            return true;
        }
    }
    return false;
}

// ---- Loading --------------------------------------------------------------------------------------------------------

void cTSWinProcVanityDialog::AddMakeupComponent(cITSUICASComponent *component)
{
    AddOnce(mMakeupComponents, component, mEditor.Get());
}

void cTSWinProcVanityDialog::AddJewelryComponent(cITSUICASComponent *component)
{
    AddOnce(mJewelryComponents, component, mEditor.Get());
}

bool cTSWinProcVanityDialog::LoadWindows()
{
    SetMouseCursor(cRZCursorManager::kWait);
    nTSCASCore::cITSCASBodyPartSystem *bodyParts = BodyPartSystem();
    if (!mEditor) CreateEditor(bodyParts);
    const bool loaded = !mWindow && LoadScriptWindow();
    SetMouseCursor(cRZCursorManager::kArrow);
    return loaded;
}

void cTSWinProcVanityDialog::CreateEditor(nTSCASCore::cITSCASBodyPartSystem *bodyParts)
{
    bodyParts->ClearData(kAllFaceData);
    GZCOM()->GetClassObject(vanity::cITSUISimEditor::kClassId, vanity::cITSUISimEditor::kIid, mEditor.AsPPVoid());
    if (!mOutfit) return;

    mOriginalHairTone = *mOutfit->GetHairTone();
    mEditor->SetOutfit(mOutfit.Get());
    nTSCASCore::HairColorKey(&mFacialHairColor, mOutfit->GetAges(), mOutfit->GetGenders(),
                             AsSkinKey(&mOriginalHairTone));
    bodyParts->StoreBlockC8(&mFacialHairColor);
    CASSystem()->ShowFace(mOutfit.Get(), 1);
    mFacialHairColor = *static_cast<const SkinKey *>(bodyParts->GetBlockC8());
    bodyParts->ApplyAll(mEditor->GetAgeCode(), mEditor->GetGenderCode(), 1, 0, 0, 0);
    if (mHairAllowed) mEditor->LoadParts(mOutfit.Get());
}

bool cTSWinProcVanityDialog::LoadScriptWindow()
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    const uint32_t script = mCompact ? kCompactScriptInstance : kScriptInstance;
    if (!LoadUIScript(script, nullptr, nullptr, controls.AsOut(), true)) return false;
    if (!controls) return false;
    controls->SetOwnsWindows(false);
    auto *window = reinterpret_cast<Window *>(controls->GetWindowAt(0));
    if (window == nullptr) return false;

    if (window->GetParent() != nullptr) ParentOf(window)->RemoveChild(window);
    bool loaded = false;
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) {
        loaded = host->SetWinProc(static_cast<cRZWinProc4 *>(this)); // the window comes back through OnGenMessage5
    }
    mEditor->SetWindow(mWindow.Get());
    if (mCompact) {
        SetUpCompactPanels();
    } else {
        SetUpPanels();
    }
    return loaded;
}

void cTSWinProcVanityDialog::SetUpCompactPanels()
{
    for (const uint32_t panelId : kCompactPanels) SetUpCompactPanel(panelId);
    cRZAutoRefCount<cIGZWinBtn> button;
    for (const uint32_t tab : {kCompactTab6, kCompactTab1, kCompactTab2, kCompactTab3, kCompactTab4, kCompactTab5}) {
        if (mWindow->GetChildInterfaceRecursive(tab, cIGZWinBtn::kIID, button.AsPPVoid())) mTabButtons.push_back(button);
    }
    SelectTab(kCompactTab6);
}

void cTSWinProcVanityDialog::SetUpPanels()
{
    ComponentRef component;
    const auto findComponent = [this, &component](uint32_t id) {
        return mWindow->GetChildInterfaceRecursive(id, cITSUICASComponent::kIid, component.AsPPVoid());
    };
    for (const uint32_t id : kJewelryComponents) {
        if (findComponent(id)) AddJewelryComponent(component.Get());
    }
    mCategory = 0;
    mPreviousCategory = 0;
    for (const uint32_t id : kMakeupComponents) {
        if (findComponent(id)) AddMakeupComponent(component.Get());
    }
    if (findComponent(kHairComponent)) {
        mHairComponent = component;
        mHairComponent->SetEditor(mEditor.Get());
    }
    if (mWindow->GetChildInterfaceRecursive(kFaceOverlayComponent, cITSUICASComponentOverlays::kIid,
                                            mFaceOverlays.AsPPVoid())) {
        mFaceOverlays->GetComponent()->Init(PanelEditor(mEditor.Get()));
    }
    if (mWindow->GetChildInterfaceRecursive(kFacialHairComponent, cITSUICASComponentOverlays::kIid,
                                            mFacialHair.AsPPVoid())) {
        mFacialHair->GetComponent()->Init(PanelEditor(mEditor.Get()));
    }

    const WindowRef hairColorPanel(FindChild(mWindow.Get(), kHairColorPanel));
    if (hairColorPanel) SetUpHairColors(hairColorPanel.Get());
    SetUpTabs();
}

// Elders are shown the last hair colour button only, everyone else the others. The button of the sim's colour is
// switched on, the first when there is none.
void cTSWinProcVanityDialog::SetUpHairColors(Window *panel)
{
    uint32_t selected = kFirstHairColorButton;
    for (uint32_t i = 0; i < kHairColorButtonCount; ++i) {
        const uint32_t id = kFirstHairColorButton | i;
        Window *button = FindChild(panel, id);
        if (button == nullptr || button->GetParent() == nullptr) continue;
        reinterpret_cast<cIWindowUserData *>(button)->SetUserWindow(mWindow.Get());
        if (selected == kFirstHairColorButton && SameKey(CaptionKey(button), mFacialHairColor)) selected = id;
        const bool isElder = mEditor->GetAgeCode() == kElderAgeCode;
        ParentOf(button)->SetFlag(kWinFlagVisible, isElder == (id == kElderHairColorButton));
        if (ParentOf(button)->IsVisible()) MaskButtonImage(button);
    }
    GZWinEnableOnlyInRange(panel, kFirstHairColorButton, kHairColorButtonCount, selected);
}

// The buttons of the tabs that have something to offer this sim are enabled, every tab is hidden and the first enabled
// one (the hair tab when the sim's hair may change) is selected.
void cTSWinProcVanityDialog::SetUpTabs()
{
    uint32_t firstTab = mHairAllowed ? kTabHair : 0;
    cRZAutoRefCount<cIGZWinBtn> button;
    const auto findTab = [this, &button](uint32_t tab) {
        if (!mWindow->GetChildInterfaceRecursive(tab, cIGZWinBtn::kIID, button.AsPPVoid())) return false;
        mTabButtons.push_back(button);
        return true;
    };
    const auto enableTab = [this, &firstTab](uint32_t tab, bool enabled) {
        SetWindowEnabled(mWindow.Get(), tab, enabled);
        if (firstTab == 0 && enabled) firstTab = tab;
    };

    if (findTab(kTabHair)) SetWindowEnabled(mWindow.Get(), kTabHair, mHairAllowed);
    HideTab(kTabHair);

    if (findTab(kTabJewelry)) {
        const IdSet jewelryBins[] = { // one set per jewelry button
            {0x32, 0x33}, {0x34}, {0x35, 0x36}, {0x37, 0x38, 0x39}, {0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40},
        };
        bool owned = false;
        for (const IdSet &bins : jewelryBins) owned |= HasFamilyJewelry(&bins);
        enableTab(kTabJewelry, owned);
        UpdateCategoryButtons();
    }
    HideTab(kTabJewelry);

    if (findTab(kTabMakeup)) {
        const IdSet subtypes{2, 6, 7};
        const IdSet anyBin;
        mCosmeticsBin = nullptr;
        enableTab(kTabMakeup, HasCosmetics(&subtypes, &anyBin));
    }
    HideTab(kTabMakeup);

    const struct {
        uint32_t tab;
        IdSet subtypes;
        IdSet bins;
    } overlayTabs[] = {
        {kTabCostumeMakeup, {4}, {}},    {kTabHeadAccessories, {5}, {}},     {kTabBeards, {0}, {2}},
        {kTabEyebrows, {1}, {}}, {kTabStubble, {0}, {1}},
    };
    for (const auto &overlay : overlayTabs) {
        if (findTab(overlay.tab)) {
            const bool offered = HasCosmetics(&overlay.subtypes, &overlay.bins);
            mCosmeticsBin = nullptr;
            enableTab(overlay.tab, offered);
        }
        HideTab(overlay.tab);
    }

    if (firstTab != kTabHair && mHairComponent) mHairComponent->Activate();
    SelectTab(firstTab);
}

// ---- Tabs -----------------------------------------------------------------------------------------------------------

bool cTSWinProcVanityDialog::SelectTab(uint32_t tab)
{
    const VanityTabSelector select{tab};
    for (const auto &button : mTabButtons) select(button.Get());
    HideTab(mCurrentTab);
    ShowTab(tab);
    return true;
}

bool cTSWinProcVanityDialog::ShowTab(uint32_t tab)
{
    WindowRef panel;
    switch (tab) {
    case kCompactTab1:
    case kCompactTab2:
    case kCompactTab3:
    case kCompactTab4:
    case kCompactTab5:
    case kCompactTab6:
        if (!ShowCompactPanel(CompactPanelOfTab(tab), true)) return false;
        break;
    case kTabHair:
        if (!FindPanel(mWindow.Get(), kHairPanel, panel)) return false;
        panel->SetVisible(mHairAllowed);
        if (mHairComponent && mHairAllowed) ShowComponent(mHairComponent.Get());
        break;
    case kTabMakeup:
        if (!FindPanel(mWindow.Get(), kMakeupPanel, panel)) return false;
        panel->SetVisible(1);
        for (const auto &component : mMakeupComponents) ShowComponent(component.Get());
        break;
    case kTabCostumeMakeup:
    case kTabHeadAccessories: {
        if (!FindPanel(mWindow.Get(), kFaceOverlayPanel, panel)) return false;
        panel->SetVisible(1);
        const IdList subtypes{tab == kTabCostumeMakeup ? 4u : 5u};
        mFaceOverlays->SetSubtypes(&subtypes);
        mFaceOverlays->GetComponent()->Open();
        mFaceOverlays->GetComponent()->GetWindow()->SetVisible(1);
        break;
    }
    case kTabBeards:
    case kTabEyebrows:
    case kTabStubble: {
        if (!FindPanel(mWindow.Get(), kFacialHairPanel, panel)) return false;
        panel->SetVisible(1);
        SetChildFlagNotify(panel.Get(), kHairColorPanel, 1, 0);
        const IdList subtypes{tab == kTabEyebrows ? 1u : 0u};
        IdList bins;
        if (tab == kTabBeards) bins.push_back(2);
        if (tab == kTabStubble) bins.push_back(1);
        mFacialHair->SetSubtypes(&subtypes);
        mFacialHair->SetLayers(&bins);
        mFacialHair->GetComponent()->Open();
        mFacialHair->GetComponent()->GetWindow()->SetVisible(1);
        break;
    }
    case kTabJewelry:
        if (!FindPanel(mWindow.Get(), kJewelryPanel, panel)) return false;
        panel->SetVisible(1);
        ShowJewelry(mJewelryTab);
        GZWinEnableOnlyInRange(panel.Get(), kFirstJewelryButton, kJewelryButtonCount, mJewelryTab);
        break;
    default: return false;
    }
    mCurrentTab = tab;
    return true;
}

bool cTSWinProcVanityDialog::HideTab(uint32_t tab)
{
    mEditor->SetCategory(0);
    WindowRef panel;
    switch (tab) {
    case kCompactTab1:
    case kCompactTab2:
    case kCompactTab3:
    case kCompactTab4:
    case kCompactTab5:
    case kCompactTab6:
        if (!ShowCompactPanel(CompactPanelOfTab(tab), false)) return false;
        break;
    case kTabHair:
        if (!FindPanel(mWindow.Get(), kHairPanel, panel)) return false;
        if (mHairComponent) {
            mHairComponent->Deactivate();
            mHairComponent->GetWindow()->Hide();
        }
        panel->Hide();
        break;
    case kTabMakeup:
        if (!FindPanel(mWindow.Get(), kMakeupPanel, panel)) return false;
        panel->Hide();
        for (const auto &component : mMakeupComponents) {
            component->Deactivate();
            component->GetWindow()->Hide();
        }
        break;
    case kTabCostumeMakeup:
    case kTabHeadAccessories:
        if (!FindPanel(mWindow.Get(), kFaceOverlayPanel, panel)) return false;
        panel->Hide();
        mFaceOverlays->GetComponent()->Close();
        mFaceOverlays->GetComponent()->GetWindow()->Hide();
        break;
    case kTabBeards:
    case kTabEyebrows:
    case kTabStubble:
        if (!FindPanel(mWindow.Get(), kFacialHairPanel, panel)) return false;
        panel->Hide();
        mFacialHair->GetComponent()->Close();
        mFacialHair->GetComponent()->GetWindow()->Hide();
        break;
    case kTabJewelry:
        if (!FindPanel(mWindow.Get(), kJewelryPanel, panel)) return false;
        for (const auto &component : mJewelryComponents) component->Deactivate();
        panel->Hide();
        break;
    default: return false;
    }
    mCurrentTab = 0;
    return true;
}

void cTSWinProcVanityDialog::SetUpCompactPanel(uint32_t panelId)
{
    if (!mWindow) return;
    const WindowRef panel(FindChild(mWindow.Get(), panelId));
    if (!panel) return;
    ComponentRef component;
    for (const uint32_t id : kCompactComponents) {
        if (!panel->GetChildInterfaceRecursive(id, cITSUICASComponent::kIid, component.AsPPVoid())) continue;
        AddMakeupComponent(component.Get());
        component->GetWindow()->Hide();
    }
}

bool cTSWinProcVanityDialog::ShowCompactPanel(uint32_t panelId, bool show)
{
    if (!mWindow) return false;
    const WindowRef panel(FindChild(mWindow.Get(), panelId));
    if (!panel) return false;
    panel->SetFlag(kWinFlagVisible, show);
    bool found = false;
    ComponentRef component;
    for (const uint32_t id : kCompactComponents) {
        if (!panel->GetChildInterfaceRecursive(id, cITSUICASComponent::kIid, component.AsPPVoid())) continue;
        found = true;
        if (show) {
            ShowComponent(component.Get());
        } else {
            component->GetWindow()->Hide();
            component->Deactivate();
        }
    }
    return found;
}

// ---- The object dialog ----------------------------------------------------------------------------------------------

void cTSWinProcVanityDialog::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcVanityDialog::Bind(cITSObjectHandle *object, const void *)
{
    if (mTarget == nullptr || object == nullptr) return;
    cITSGlobals *globals = TSGlobals();
    if (globals == nullptr) return;
    ifaces::GscObjectTable *objects = globals->GetObjectTable();
    FetchSkinCatalog();
    if (objects != nullptr) mBoundObject = static_cast<cIGZUnknown *>(objects->FindObject(object->GetObjectId()));
    mCompact = mTarget->GetArgument(0) == 1;
    if (mBoundObject == nullptr) return;

    mBoundObject->QueryInterface(cITSPerson::kIid, mPerson.AsPPVoid());
    if (!mPerson) return;
    mHairAllowed = !HasFixedHair(mPerson.Get());

    const uint32_t group = mPerson->GetSimObject()->GetObjectInfo()->GetSourceFileRef()->GetGroup();
    const cGZPersistResourceKey outfitKey{kOutfitTypeId, group, 1, 0};
    const uint32_t loaded = PersistSystem()->GetResource(&outfitKey.type, kOutfitIid, mOutfit.AsPPVoid(), 0, 0);
    if (!static_cast<uint8_t>(loaded)) return;
    mOutfitFlag = mOutfit->WearsOverrides();
    for (const uint32_t part : kOutfitParts) {
        mOutfit->ClearPartKeys(part, nTSCASCore::kCategoryTryOn);
        if (part == nTSCASCore::kPartFace) continue;
        AddPartKeys(mOutfit.Get(), part, nTSCASCore::kCategoryTryOn,
                    mOutfit->FindPartKeys(part, nTSCASCore::kCategoryFormal));
    }
}

bool cTSWinProcVanityDialog::Show()
{
    LoadWindows();
    if (!mWindow || mBusy) {
        mBusy = false;
        return false;
    }
    ServiceQueryHolder winMgrHolder;
    winMgrHolder.QueryWithIdsA();
    auto *winMgr = static_cast<ifaces::cIGZWinMgr *>(winMgrHolder.mObject);
    if (winMgr == nullptr) {
        mBusy = false;
        return false;
    }
    mBusy = true;
    mState = kOpen;
    if (auto *mainWindow = static_cast<Window *>(winMgr->GetMainWindow())) {
        mWindow->MoveTo((mainWindow->GetWidth() - mWindow->GetWidth()) / 2,
                        (mainWindow->GetHeight() - mWindow->GetHeight()) / 2);
    }
    auto *toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    if (toolbar != nullptr) toolbar->PushPause();
    RefreshHead();
    winMgr->DoModal(mWindow.Get());
    mWindow->Teardown();
    if (toolbar != nullptr) toolbar->PopPause();
    mBusy = false;
    winMgrHolder.ReleaseObject();
    return true;
}

cRZString &cTSWinProcVanityDialog::GetName()
{
    static cRZString sName;
    return sName;
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcVanityDialogAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
void __fastcall Adapters::AddMakeupComponent(Self *self, void *, Component *component)
{
    self->Self::AddMakeupComponent(component);
}
void __fastcall Adapters::AddJewelryComponent(Self *self, void *, Component *component)
{
    self->Self::AddJewelryComponent(component);
}
bool __fastcall Adapters::LoadWindows(Self *self) { return self->Self::LoadWindows(); }
bool __fastcall Adapters::SelectTab(Self *self, void *, uint32_t tab) { return self->Self::SelectTab(tab); }
bool __fastcall Adapters::ShowTab(Self *self, void *, uint32_t tab) { return self->Self::ShowTab(tab); }
bool __fastcall Adapters::HideTab(Self *self, void *, uint32_t tab) { return self->Self::HideTab(tab); }
void __fastcall Adapters::SetUpCompactPanel(Self *self, void *, uint32_t panelId)
{
    self->Self::SetUpCompactPanel(panelId);
}
bool __fastcall Adapters::ShowCompactPanel(Self *self, void *, uint32_t panelId, bool show)
{
    return self->Self::ShowCompactPanel(panelId, show);
}
void __fastcall Adapters::SetTarget(Face *face, void *, cTSObject *target)
{
    static_cast<Self *>(face)->Self::SetTarget(target);
}
void __fastcall Adapters::Bind(Face *face, void *, cITSObjectHandle *object, const void *unused)
{
    static_cast<Self *>(face)->Self::Bind(object, unused);
}
bool __fastcall Adapters::Show(Face *face) { return static_cast<Self *>(face)->Self::Show(); }
void __fastcall Adapters::MarkClosed(Face *face) { static_cast<Self *>(face)->Self::MarkClosed(); }
cRZString *__fastcall Adapters::GetName(Face *face) { return &static_cast<Self *>(face)->Self::GetName(); }
void __fastcall Adapters::SelectButton(const VanityTabSelector *selector, void *, cIGZWinBtn *button)
{
    (*selector)(button);
}
