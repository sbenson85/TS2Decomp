// cTSUICASComponentAccessories (src/ui/cTSUICASComponentAccessories.h).
#include "ui/cTSUICASComponentAccessories.h"

#include "cas/AgeBits.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZStd.h"
#include "ui/CASClothesPanelParts.h"
#include "ui/CASPetPanelParts.h"
#include "ui/ClothingDialogShared.h"
#include "ui/NeighborhoodPreviewParts.h" // IsChildEnabled
#include "ui/cTSUISimEditor.h" // Event
#include "ui/cTSWinProcVanityDialog.h" // CategoryOfButton

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentAccessories_vftable=??_7cTSUICASComponentAccessories@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentAccessories_handler_vftable=??_7cTSUICASComponentAccessories@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentAccessories_component_vftable=??_7cTSUICASComponentAccessories@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentAccessories_filter_vftable=??_7cTSUICASComponentAccessories@nTSUICAS@@6BcIGZWinMessageFilter@@@")

extern "C" const OwnedVTable ts2_cTSUICASComponentAccessories_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentAccessories_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentAccessories_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentAccessories_filter_vftable;

namespace nTSUICAS {
namespace {

using namespace clothespanel;
using namespace nTSCASCore;
using Panel = cTSUICASComponentAccessories;
using Vanity = cTSWinProcVanityDialog;
using PanelRef = cRZAutoRefCount<cITSUICASComponentOverlays>;

// The other subtypes are numbers here (0x5eff0e): OutfitVariant in cas/cTSSimOutfitData.h.
constexpr uint32_t kJewelry = 8;

// The bins jewelry is painted or worn in, by the part of the body.
enum JewelryBin : uint32_t {
    kLeftEar = 0x32,
    kRightEar = 0x33,
    kNeck = 0x34,
    kLeftWrist = 0x35,
    kRightWrist = 0x36,
    kFace1 = 0x37,
    kFace2 = 0x38,
    kFace3 = 0x39,
    kFinger1 = 0x3a, // of the left hand, as 0x3d and 0x3f; the others of the right one
    kFinger2 = 0x3b,
    kFinger3 = 0x3c,
    kFinger4 = 0x3d,
    kFinger5 = 0x3e,
    kFinger6 = 0x3f,
    kFinger7 = 0x40,
};

// GetCosmetics' last two arguments.
constexpr uint32_t kEveryPart = 0xffffffff;
constexpr uint32_t kUnhiddenParts = 0xfffffffe; // cTSUICASComponent::mListedPartFlags

// 0x7569dd, a member of cTSUICASComponent: `inner` is one of the panel's own from now on, and edits the Sim it edits.
void AddInnerPanel(cTSUICASComponent &panel, cITSUICASComponent *inner)
{
    AddPanel(panel, inner);
}

PanelRef FindPanel(cTSUICASComponent &panel, uint32_t id)
{
    PanelRef found;
    panel.GetChildInterfaceRecursive(id, cITSUICASComponentOverlays::kIid, found.AsPPVoid());
    return found;
}

void ReportBins()
{
    constexpr uint32_t kReportMode = 8;
    constexpr int32_t kReportLevel = 7;
    cRZStd(kReportMode, "C:\\dev\\sims2remaster\\DL\\TS\\TSUID\\source\\TSUICASComponentAccessories.cpp", 0x23e)
        .Report("CAS Cosmetics", kReportLevel, "BinIndices are NOT empty!\n");
}

} // namespace

const void *cTSUICASComponentAccessories::OwnVTable() { return &ts2_cTSUICASComponentAccessories_vftable; }
const void *cTSUICASComponentAccessories::OwnHandlerVTable() { return &ts2_cTSUICASComponentAccessories_handler_vftable; }
const void *cTSUICASComponentAccessories::OwnComponentVTable() { return &ts2_cTSUICASComponentAccessories_component_vftable; }
const void *cTSUICASComponentAccessories::OwnFilterVTable() { return &ts2_cTSUICASComponentAccessories_filter_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentAccessories::Create() { return new cTSUICASComponentAccessories; }

cTSUICASComponentAccessories::cTSUICASComponentAccessories() = default;
cTSUICASComponentAccessories::~cTSUICASComponentAccessories() noexcept {}

bool cTSUICASComponentAccessories::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentAccessories::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentAccessories *>(this);
    cTSUICASComponentAccessories::AddRef();
    return true;
}

// ---- set-up ----------------------------------------------------------------------------------------------------------

bool cTSUICASComponentAccessories::Init(cITSUISimEditor *editor)
{
    cTSUICASComponent::Init(editor);
    AddTabGroup(&mFaceTabs);
    mFaceTabs.Init(Self(), this, kFirstTab, kTabCount, kStartTab);
    const auto onTab = static_cast<cTSUIButtonHandler>(&cTSUICASComponentAccessories::OnTab);
    for (uint32_t i = 0; i < kTabCount; ++i) {
        const uint32_t tab = kFirstTab | i;
        mFaceTabs.SetHandlers(tab, onTab, onTab);
        const uint32_t window = GetChildWindowFromIDRecursive(tab | kTabWindowBit) ? tab | kTabWindowBit : kSharedTabWindow;
        mFaceTabs.AddWindowToShow(tab, window);
        mFaceTabs.AddWindowToHide(tab, window);
        mFaceTabs.AddWindowToShow(tab, kFirstTabWindow | i);
        mFaceTabs.AddWindowToHide(tab, kFirstTabWindow | i);
    }
    // After the first, by the script's captions: lipstick, blush, eye shadow and eyeliner.
    for (const uint32_t id : {kOverlaysPanel, 0x6ca52067u, 0x6ca52068u, 0x6ca52069u, 0xad474c78u}) AddOverlaysPanel(id);
    SetUpJewelry();
    return true;
}

void cTSUICASComponentAccessories::AddOverlaysPanel(uint32_t id)
{
    if (const PanelRef panel = FindPanel(*this, id)) AddInnerPanel(*this, panel->GetComponent());
}

void cTSUICASComponentAccessories::SetUpJewelry()
{
    AddTabGroup(&mJewelryTabs);
    mJewelryTabs.Init(Self(), this, kEarringsTab, kJewelryTabCount, kEarringsTab);
    const auto onTab = static_cast<cTSUIButtonHandler>(&cTSUICASComponentAccessories::OnJewelryTab);
    for (uint32_t i = 0; i < kJewelryTabCount; ++i) mJewelryTabs.SetHandlers(kEarringsTab | i, onTab, onTab);
    for (const uint32_t tab : {kEarringsTab, kBraceletsTab, kRingsTab}) {
        mJewelryTabs.AddWindowToShow(tab, kPairWindow);
        mJewelryTabs.AddWindowToHide(tab, kPairWindow);
    }
    for (const uint32_t tab : {kNecklacesTab, kFaceJewelryTab}) {
        mJewelryTabs.AddWindowToShow(tab, kSingleWindow);
        mJewelryTabs.AddWindowToHide(tab, kSingleWindow);
    }
    for (const uint32_t id : {kLeftPanel, kRightPanel, kSinglePanel}) AddOverlaysPanel(id);

    mCategory = 0;
    mPreviousCategory = 0;
    mAllCategories = true;
    SetCategoryHandlers(*this, static_cast<cTSUIButtonHandler>(&cTSUICASComponentAccessories::OnCategoryButton),
                        static_cast<cTSUIButtonHandler>(&cTSUICASComponentAccessories::OnAllCategoriesButton));
}

// ---- opening and closing ---------------------------------------------------------------------------------------------

bool cTSUICASComponentAccessories::Open()
{
    if (!IsActive()) {
        EnableTabs();
        SelectFirstTab();
        mSimEditor->QueueEvent(cTSUISimEditor::kEditSimFace, 0);
    }
    return cTSUICASComponent::Open();
}

// Only the tabs of what the Sim can wear can be used.
void cTSUICASComponentAccessories::EnableTabs()
{
    const auto enable = [this](uint32_t tab, const std::set<uint32_t> &subtypes, const std::set<uint32_t> &bins) {
        SetWindowEnabled(Self(), kFirstTab | tab, HasOverlays(subtypes, bins));
    };
    enable(4, {0}, {1});
    enable(5, {0}, {2});
    enable(0, {1}, {});
    enable(1, {5}, {});
    enable(3, {4}, {});
    enable(2, {2, 6, 7}, {});
    EnableJewelryTabs();
}

void cTSUICASComponentAccessories::EnableJewelryTabs()
{
    const bool hasEarrings = HasOverlays({kJewelry}, {kLeftEar, kRightEar});
    const bool hasNecklaces = HasOverlays({kJewelry}, {kNeck});
    const bool hasBracelets = HasOverlays({kJewelry}, {kLeftWrist, kRightWrist});
    const bool hasFaceJewelry = HasOverlays({kJewelry}, {kFace1, kFace2, kFace3});
    const bool hasRings =
        HasOverlays({kJewelry}, {kFinger1, kFinger2, kFinger3, kFinger4, kFinger5, kFinger6, kFinger7});
    const bool hasJewelry = hasEarrings || hasNecklaces || hasBracelets || hasFaceJewelry || hasRings;
    SetWindowEnabled(Self(), kJewelryTab, hasJewelry);
    if (!hasJewelry) return;
    SetWindowEnabled(GetWindow(), kEarringsTab, hasEarrings);
    SetWindowEnabled(GetWindow(), kNecklacesTab, hasNecklaces);
    SetWindowEnabled(GetWindow(), kBraceletsTab, hasBracelets);
    SetWindowEnabled(GetWindow(), kFaceJewelryTab, hasFaceJewelry);
    SetWindowEnabled(GetWindow(), kRingsTab, hasRings);
    UpdateCategoryButtons();
}

// The start tab, or without it the first that can be used.
void cTSUICASComponentAccessories::SelectFirstTab()
{
    uint32_t tab = kStartTab;
    if (!nhood_preview::IsChildEnabled(Self(), kStartTab)) {
        for (uint32_t i = 0; i < kTabCount; ++i) {
            if (!nhood_preview::IsChildEnabled(Self(), kFirstTab | i)) continue;
            tab = kFirstTab | i;
            break;
        }
    }
    mFaceTabs.Select(tab, true, true);
    if (tab == kJewelryTab) mJewelryTabs.Select(kEarringsTab, true, true);
}

bool cTSUICASComponentAccessories::HasOverlays(const std::set<uint32_t> &subtypes, const std::set<uint32_t> &bins)
{
    const uint32_t ages = PartKindBit(GetEditedPartKind());
    const uint32_t genders = PartSubKindCode(GetEditedPartSubKind());
    SkinKey hairColor;
    HairColorKey(&hairColor, ages, genders, clothing::AsSkinKey(mSimEditor->GetHairTone()));
    const Key skinTone = *mSimEditor->GetSkinTone();
    CASItemVector found;
    mCASSystem->GetCosmetics(nullptr, &found, ages, genders, AgeIndexBit(GetEditedAgeIndex()), clothing::AsSkinKey(&skinTone),
                             &hairColor, nullptr, kEveryPart, kUnhiddenParts);

    for (const CASItem &item : found) {
        cIGZUnknown *const overlay = item.refs[CASItem::kRefOverlay].Get();
        const uint32_t type = static_cast<cITSSkinEntryBase *>(overlay)->GetSkinType();
        if (type == cTSMeshOverlayEntry::kSkinTypeMeshOverlay) {
            cRZAutoRefCount<cITSMeshOverlayEntry> mesh;
            overlay->QueryInterface(cITSMeshOverlayEntry::kInterfaceId, mesh.AsPPVoid());
            if (!mesh) continue;
            const bool hasSubtype = subtypes.count(mesh->GetSubtype()) != 0;
            if (!bins.empty()) ReportBins();
            if (hasSubtype && (bins.empty() || bins.count(mesh->GetBin()) != 0)) return true;
        } else if (type == cTSTextureOverlayEntry::kSkinTypeTextureOverlay) {
            cRZAutoRefCount<cITSTextureOverlayEntry> texture;
            overlay->QueryInterface(cITSTextureOverlayEntry::kInterfaceId, texture.AsPPVoid());
            if (!texture || subtypes.count(texture->GetSubtype()) == 0) continue;
            if (bins.empty() || bins.count(texture->GetBin()) != 0) return true;
        }
    }
    return false;
}

bool cTSUICASComponentAccessories::Close()
{
    if (IsActive()) {
        if (mCategory != 0) {
            mSimEditor->SetActiveCategory(kCategoryCasual1);
            mCategory = 0;
            mPreviousCategory = 0;
            UpdateCategoryButtons();
        }
        mSimEditor->QueueEvent(cTSUISimEditor::kDoneEditSimFace, 0);
    }
    return cTSUICASComponent::Close();
}

// ---- the tabs --------------------------------------------------------------------------------------------------------

void cTSUICASComponentAccessories::RefreshItems()
{
    mFaceTabs.Select(mFaceTabs.GetSelected(), true, true);
    if (mFaceTabs.GetSelected() == kJewelryTab) mJewelryTabs.Select(kEarringsTab, true, true);
}

void cTSUICASComponentAccessories::OnTab(uint32_t tabId)
{
    const PanelRef panel = FindPanel(*this, kOverlaysPanel);
    if (!panel) return;
    if (mFaceTabs.GetSelected() != tabId) {
        panel->GetComponent()->Close();
        return;
    }
    if (tabId == kJewelryTab) {
        panel->GetComponent()->GetWindow()->Hide();
        mJewelryTabs.Select(kEarringsTab, true, true);
        return;
    }
    if (tabId == kStartTab) {
        panel->GetComponent()->GetWindow()->Hide();
    } else {
        Numbers subtypes;
        Numbers bins;
        switch (tabId - kFirstTab) {
        case 0: subtypes = {1}; break;
        case 1: subtypes = {5}; break;
        case 3: subtypes = {4}; break;
        case 4:
            subtypes = {0};
            bins = {1};
            break;
        case 5:
            subtypes = {0};
            bins = {2};
            break;
        }
        panel->SetSubtypes(&subtypes);
        panel->SetLayers(&bins);
        panel->GetComponent()->Open();
        panel->GetComponent()->GetWindow()->SetVisible(1);
    }
    mSimEditor->QueueEvent(cTSUISimEditor::kEditSimFace, 0);
}

void cTSUICASComponentAccessories::OnJewelryTab(uint32_t tabId)
{
    if (!IsActive() || mJewelryTabs.GetSelected() != tabId) return;
    const Numbers subtypes = {kJewelry};
    // The camera the lot shows the Sim with.
    const auto requestCamera = [this](uint32_t camera) {
        mSimEditor->QueueEvent(cTSUISimEditor::kJewelryChangeCameraRequest, camera);
    };
    switch (tabId) {
    case kEarringsTab:
        ShowPair(subtypes, {kLeftEar}, {kRightEar});
        requestCamera(1);
        break;
    case kNecklacesTab:
        ShowSingle(subtypes, {kNeck});
        requestCamera(2);
        break;
    case kBraceletsTab:
        ShowPair(subtypes, {kLeftWrist}, {kRightWrist});
        requestCamera(3);
        break;
    case kRingsTab:
        ShowPair(subtypes, {kFinger1, kFinger4, kFinger6}, {kFinger2, kFinger3, kFinger5, kFinger7});
        requestCamera(4);
        break;
    case kFaceJewelryTab:
        ShowSingle(subtypes, {kFace1, kFace2, kFace3});
        requestCamera(5);
        break;
    }
    mPreviousCategory = mCategory;
}

void cTSUICASComponentAccessories::ShowSingle(Numbers subtypes, Numbers bins)
{
    if (ifaces::cIGZWin *const window = clothing::FindChild(Self(), kSingleWindow)) window->SetVisible(1);
    if (ifaces::cIGZWin *const window = clothing::FindChild(Self(), kPairWindow)) window->Hide();
    OpenJewelryPanel(kSinglePanel, subtypes, bins);
    SetPanelCategory(kLeftPanel);
    SetPanelCategory(kRightPanel);
}

void cTSUICASComponentAccessories::ShowPair(Numbers subtypes, Numbers left, Numbers right)
{
    if (ifaces::cIGZWin *const window = clothing::FindChild(Self(), kSingleWindow)) window->Hide();
    if (ifaces::cIGZWin *const window = clothing::FindChild(Self(), kPairWindow)) window->SetVisible(1);
    OpenJewelryPanel(kLeftPanel, subtypes, left);
    OpenJewelryPanel(kRightPanel, subtypes, right);
    SetPanelCategory(kSinglePanel);
}

void cTSUICASComponentAccessories::OpenJewelryPanel(uint32_t id, const Numbers &subtypes, const Numbers &bins)
{
    const PanelRef panel = FindPanel(*this, id);
    if (!panel) return;
    panel->SetSubtypes(&subtypes);
    panel->SetLayers(&bins);
    panel->SetCategory(mCategory);
    mSimEditor->SetAllCategories(mAllCategories);
    panel->GetComponent()->Open();
}

void cTSUICASComponentAccessories::SetPanelCategory(uint32_t id)
{
    if (const PanelRef panel = FindPanel(*this, id)) panel->SetCategory(mCategory);
}

// ---- the outfit categories -------------------------------------------------------------------------------------------

void cTSUICASComponentAccessories::UpdateCategoryButtons()
{
    SetChildFlagNotify(GetWindow(), Vanity::kButtonAllCategories, mAllCategories, 0);
    SetChildFlagNotify(GetWindow(), Vanity::kButtonOneCategory, !mAllCategories, 0);
    clothespanel::UpdateCategoryButtons(*this, mCategory, mAllCategories);
    OnJewelryTab(mJewelryTabs.GetSelected());
}

void cTSUICASComponentAccessories::OnCategoryButton(uint32_t buttonId)
{
    mPreviousCategory = mCategory;
    mCategory = Vanity::CategoryOfButton(buttonId);
    mSimEditor->SetCategory(mCategory);
    PressCategoryButton(*this, buttonId);
    mSimEditor->SetActiveCategory(1u << mCategory);
    // The one that is chosen answers twice.
    for (uint32_t i = 0; i < kJewelryTabCount; ++i) OnJewelryTab(kEarringsTab | i);
    OnJewelryTab(mJewelryTabs.GetSelected());
}

void cTSUICASComponentAccessories::OnAllCategoriesButton(uint32_t)
{
    mAllCategories = !mAllCategories;
    mSimEditor->SetAllCategories(mAllCategories);
    UpdateCategoryButtons();
    if (mAllCategories) OnCategoryButton(Vanity::kButtonEveryday);
}

bool __fastcall cTSUICASComponentAccessoriesAdapters::QueryInterface(cTSUICASComponentAccessories *self, void *, uint32_t riid,
                                                                     void **ppv)
{
    return self->cTSUICASComponentAccessories::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
