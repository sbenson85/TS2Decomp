// cTSUICASComponentPetCoatColors (src/ui/cTSUICASComponentPetCoatColors.h).
#include "ui/cTSUICASComponentPetCoatColors.h"

#include "cas/CASFragmentFilters.h"
#include "cas/OutfitHelpers.h" // BodyPartSystem
#include "cas/cTSBinCatalog.h"
#include "cas/cTSBinCatalogFilters.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSSimFragment.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/TopCallersA.h"  // SetWindowEnabled
#include "ts/cTSSimDNA.h"    // SkinKeyToText
#include "ui/CASPetPanelParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUICASComponentBin.h" // GetFragmentTooltip

#include <algorithm>
#include <iterator>
#include <utility>

#pragma comment(linker, "/alternatename:_ts2_PetCoatColors_vftable=??_7cTSUICASComponentPetCoatColors@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_PetCoatColors_handler_vftable=??_7cTSUICASComponentPetCoatColors@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_PetCoatColors_component_vftable=??_7cTSUICASComponentPetCoatColors@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_PetCoatColors_filter_vftable=??_7cTSUICASComponentPetCoatColors@nTSUICAS@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_PetCoatColors_coat_vftable=??_7cTSUICASComponentPetCoatColors@nTSUICAS@@6B@")

extern "C" const OwnedVTable ts2_PetCoatColors_vftable;
extern "C" const OwnedVTable ts2_PetCoatColors_handler_vftable;
extern "C" const OwnedVTable ts2_PetCoatColors_component_vftable;
extern "C" const OwnedVTable ts2_PetCoatColors_filter_vftable;
extern "C" const OwnedVTable ts2_PetCoatColors_coat_vftable;

namespace nTSUICAS {

using namespace nTSCASCore;

namespace {

// The buttons that turn a part of the coat on, and the coat's flag of each. A cat has only the first three.
struct CoatFlagButton {
    uint32_t mId;
    uint32_t mFlag;
};
constexpr CoatFlagButton kCoatFlagButtons[] = {
    {0x91882dbf, 0x01}, {0x51883085, 0x08}, {0x7188309a, 0x04}, {0xb1882de1, 0x02}, {0x718830ac, 0x10},
};
constexpr size_t kCatCoatFlagCount = 3;

// The texture a new layer starts with.
constexpr char kNewDogLayerTexture[] = "4d7b1f8e-0d23-4f13-b5d3-343f2dc9f1ee";
constexpr char kNewCatLayerTexture[] = "815e9f4a-2c5f-42eb-950d-5060cbd2567d";

// The overlays a coat is made of (cITSTextureOverlayEntry::GetSubtype).
constexpr uint32_t kCoatMask = 10;
constexpr uint32_t kCoatTexture = 12;

bool FindOverlay(cITSSimFragment *fragment, cRZAutoRefCount<cITSTextureOverlayEntry> &overlay)
{
    return clothing::SkinCatalog()->ApplyEntry(clothing::AsSkinKey(&fragment->GetObjectKey()),
                                               cITSTextureOverlayEntry::kInterfaceId, overlay.AsPPVoid());
}

// The fragments of coats (an unnamed namespace's cTSFragsOfTypeFilter in the game).
class cTSFragsOfTypeFilter : public cTSSimFragmentFilterBase {
public:
    cTSFragsOfTypeFilter(uint32_t subtype, uint32_t otherSubtype)
        : cTSSimFragmentFilterBase(true), mSubtype(subtype), mOtherSubtype(otherSubtype)
    {
    }

    bool Accept(cIGZUnknown *fragment) override // slot 3, 0x602e37 (slot 4, the deleting destructor: 0x601e33)
    {
        cRZAutoRefCount<cITSTextureOverlayEntry> overlay;
        if (!FindOverlay(As<cITSSimFragment>(fragment), overlay) || !overlay) return false;
        return overlay->GetSubtype() == mSubtype || overlay->GetSubtype() == mOtherSubtype;
    }

private:
    uint32_t mSubtype;      // +0x14
    uint32_t mOtherSubtype; // +0x18
};

// The text a coat's layers name a family by: its GUID, or nothing for the zero key.
cRZString FamilyText(const cGZPersistResourceKey &family)
{
    if (clothing::IsZeroKey(family)) return {};
    GZServiceString text;
    SkinKeyToText(&family, &text);
    return cRZString(text.c_str());
}

cGZPersistResourceKey ParseFamily(const cRZString &text)
{
    cGZPersistResourceKey family;
    hexparse::ParseGuidText(&family, text.ToChar());
    return family;
}

void OpenOverlays(cITSUICASComponentOverlays *overlays)
{
    if (!overlays->GetComponent()->IsActive()) overlays->GetComponent()->Open();
}

bool IsFrom(const WindowMessage &command, cITSUICASComponentOverlays *overlays)
{
    return overlays && static_cast<uint32_t>(command.param2) == overlays->GetComponent()->GetWindow()->GetID();
}

} // namespace

const void *cTSUICASComponentPetCoatColors::OwnVTable() { return &ts2_PetCoatColors_vftable; }
const void *cTSUICASComponentPetCoatColors::OwnHandlerVTable() { return &ts2_PetCoatColors_handler_vftable; }
const void *cTSUICASComponentPetCoatColors::OwnComponentVTable() { return &ts2_PetCoatColors_component_vftable; }
const void *cTSUICASComponentPetCoatColors::OwnFilterVTable() { return &ts2_PetCoatColors_filter_vftable; }
const void *cTSUICASComponentPetCoatColors::OwnCoatColorsVTable() { return &ts2_PetCoatColors_coat_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentPetCoatColors::Create() { return new cTSUICASComponentPetCoatColors; }

cTSUICASComponentPetCoatColors::cTSUICASComponentPetCoatColors() {}

cTSUICASComponentPetCoatColors::~cTSUICASComponentPetCoatColors() noexcept {}

bool cTSUICASComponentPetCoatColors::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentPetCoatColors::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentPetCoatColors *>(this);
    cTSUICASComponentPetCoatColors::AddRef();
    return true;
}

// ---- the panel -------------------------------------------------------------------------------------------------------

bool cTSUICASComponentPetCoatColors::Init(cITSUISimEditor *editor)
{
    using Panel = cTSUICASComponentPetCoatColors;

    cTSUICASComponent::Init(editor);
    mTextures = TakeOverlaysPanel(*this, kTexturesPanel);
    mMasks = TakeOverlaysPanel(*this, kMasksPanel);
    const clothing::WindowRef layersWindow(GetChildWindowFromIDRecursive(kLayersWindow));
    cRZAutoRefCount<cIGZWinGen> window;
    if (layersWindow && layersWindow->QueryInterface(cIGZWinGen::kIID, window.AsPPVoid())) {
        mGrid.Assign(new cTSUICASComponentPetCoatLayersGrid(&mLayers));
        cRZAutoRefCount<cIGZWinProc> procedure;
        if (mGrid->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) window->SetWinProc(procedure.Get());
    }
    UpdateLayerButtons();
    UpdateMasksPanel();

    SetButtonHandler(kMoveDownButton, static_cast<cTSUIButtonHandler>(&Panel::OnMoveDown));
    SetButtonHandler(kMoveUpButton, static_cast<cTSUIButtonHandler>(&Panel::OnMoveUp));
    SetButtonHandler(kAddButton, static_cast<cTSUIButtonHandler>(&Panel::OnAdd));
    SetButtonHandler(kRemoveButton, static_cast<cTSUIButtonHandler>(&Panel::OnRemove));
    SetButtonHandler(kCloseButton, static_cast<cTSUIButtonHandler>(&Panel::OnClose));
    for (const CoatFlagButton &button : kCoatFlagButtons) {
        SetButtonHandler(button.mId, static_cast<cTSUIButtonHandler>(&Panel::OnCoatFlag));
        ShowChild(*this, button.mId, true);
    }
    return true;
}

bool cTSUICASComponentPetCoatColors::Shutdown()
{
    if (mTextures) mTextures->SetTarget(nullptr);
    mTextures.Assign(nullptr);
    if (mMasks) mMasks->SetTarget(nullptr);
    mMasks.Assign(nullptr);
    mGrid.Assign(nullptr);
    return cTSUICASComponent::Shutdown();
}

bool cTSUICASComponentPetCoatColors::Open()
{
    if (mGrid) {
        ReadLayers();
        mGrid->SelectLayer(0, true);
        UpdateFlagButtons();
        UpdateLayerButtons();
        UpdateMasksPanel();
        ShowLayer();
    }
    return cTSUICASComponent::Open();
}

bool cTSUICASComponentPetCoatColors::Update(uint32_t time)
{
    cTSUICASComponent::Update(time);
    if (std::exchange(mLayersChanged, false)) ApplyLayers();
    return true;
}

void cTSUICASComponentPetCoatColors::NotifyPanels(uint32_t event)
{
    cTSUICASComponent::NotifyPanels(event);
    if (!(event & kChangedLook)) return;
    SetItemsChanged(true);
    Open();
}

bool cTSUICASComponentPetCoatColors::DoMessage(cGZMessage *message)
{
    const WindowMessage &command = *AsWindowMessage(message);
    if (command.id == cTSWinProcGrid::kMsgSelectionChanged) {
        OnLayerSelected();
        return true;
    }
    if (command.id == WindowMessage::kCommand && command.param1 == cITSUICASComponentOverlays::kFamilyChosen) {
        if (IsFrom(command, mTextures.Get()))
            OnTextureChosen(static_cast<uint32_t>(command.param2));
        else if (IsFrom(command, mMasks.Get()))
            OnMaskChosen(static_cast<uint32_t>(command.param2));
        return true;
    }
    if (command.id == WindowMessage::kCommand && command.param1 == cITSUICASComponentOverlays::kStrengthChanged) {
        if (IsFrom(command, mMasks.Get())) OnMaskAmountChanged(static_cast<uint32_t>(command.param2));
        return true;
    }
    return cTSUICASComponent::DoMessage(message);
}

// ---- the layers ------------------------------------------------------------------------------------------------------

uint32_t cTSUICASComponentPetCoatColors::GetSelectedIndex() const { return mGrid ? mGrid->GetFirstSelectedId() : 0; }

cTSUICASComponentPetCoatLayerEntry *cTSUICASComponentPetCoatColors::GetSelectedLayer() const
{
    const uint32_t index = GetSelectedIndex();
    return index < mLayers.size() ? mLayers[index].Get() : nullptr;
}

void cTSUICASComponentPetCoatColors::ReadLayers()
{
    mLayers.clear();
    for (const CoatLayer &layer : *mSimEditor->GetCoatLayers()) {
        cRZAutoRefCount<LayerEntry> entry(new LayerEntry(this));
        entry->SetTexture(layer.mTexture);
        entry->SetMask(layer.mMask);
        entry->SetMaskAmount(layer.mMaskAmount);
        mLayers.push_back(entry);
    }
    mLayersChanged = false;
}

void cTSUICASComponentPetCoatColors::ApplyLayers()
{
    CoatLayerVector layers;
    for (const cRZAutoRefCount<LayerEntry> &entry : mLayers)
        layers.push_back({entry->GetTexture(), entry->GetMask(), entry->GetMaskAmount()});
    if (layers.empty()) return;
    if (mSimEditor->SetCoatLayers(layers, false)) mSimEditor->RecordUndoStep(kChangedLook);
    RefreshBody();
}

void cTSUICASComponentPetCoatColors::RefreshBody()
{
    BodyPartSystem()->ApplyAll(GetEditedPartKind(), GetEditedPartSubKind(), 1, 0, 0, 0);
}

void cTSUICASComponentPetCoatColors::ShowLayer()
{
    LayerEntry *const layer = GetSelectedLayer();
    if (mTextures) {
        OpenOverlays(mTextures.Get());
        const Key texture = layer ? ParseFamily(layer->GetTexture()) : *GetZeroResourceKey();
        mTextures->SetChosenFamily(&texture);
    }
    if (mMasks) {
        OpenOverlays(mMasks.Get());
        const Key mask = layer ? ParseFamily(layer->GetMask()) : *GetZeroResourceKey();
        if (layer) {
            const bool hasMask = GetSelectedIndex() != 0;
            mMasks->SetStrength(static_cast<int32_t>(hasMask ? layer->GetMaskAmount() : LayerEntry::kFullMask), hasMask);
        }
        mMasks->SetChosenFamily(&mask);
    }
}

void cTSUICASComponentPetCoatColors::OnLayerSelected()
{
    ShowLayer();
    UpdateLayerButtons();
    UpdateMasksPanel();
}

void cTSUICASComponentPetCoatColors::OnTextureChosen(uint32_t)
{
    const Key *const family = mTextures->GetChosenFamily();
    LayerEntry *const layer = GetSelectedLayer();
    if (!layer) return;
    const cRZString texture = FamilyText(*family);
    if (layer->GetTexture().mString == texture.mString) return;
    layer->SetTexture(texture.ToChar());
    if (mGrid) mGrid->UpdateLayout();
    mLayersChanged = true;
}

void cTSUICASComponentPetCoatColors::OnMaskChosen(uint32_t)
{
    const Key *const family = mMasks->GetChosenFamily();
    LayerEntry *const layer = GetSelectedLayer();
    if (!layer) return;
    const cRZString mask = FamilyText(*family);
    if (layer->GetMask().mString == mask.mString) return;
    layer->SetMask(mask.ToChar());
    if (mGrid) mGrid->UpdateLayout();
    mLayersChanged = true;
}

void cTSUICASComponentPetCoatColors::OnMaskAmountChanged(uint32_t)
{
    LayerEntry *const layer = GetSelectedLayer();
    if (GetSelectedIndex() == 0 || !layer) return;
    const auto amount = static_cast<uint32_t>(mMasks->GetStrength());
    if (amount == layer->GetMaskAmount()) return;
    layer->SetMaskAmount(amount);
    mLayersChanged = true;
}

void cTSUICASComponentPetCoatColors::UpdateLayerButtons()
{
    if (!GetWindow()) return;
    const uint32_t index = GetSelectedIndex();
    // The first layer stays where it is.
    SetWindowEnabled(GetWindow(), kMoveDownButton, index != 0 && index + 1 < mLayers.size());
    SetWindowEnabled(GetWindow(), kMoveUpButton, index > 1 && index < mLayers.size());
    SetWindowEnabled(GetWindow(), kRemoveButton, index != 0 && index < mLayers.size());
}

void cTSUICASComponentPetCoatColors::UpdateMasksPanel()
{
    if (!GetWindow()) return;
    const bool isFirst = GetSelectedIndex() == 0;
    ShowChild(*this, kMasksPanel, !isFirst);
    ShowChild(*this, kFirstLayerWindow, isFirst);
}

void cTSUICASComponentPetCoatColors::OnAdd(uint32_t)
{
    cRZAutoRefCount<LayerEntry> layer(new LayerEntry(this));
    layer->SetTexture(mSimEditor->GetSpecies() == kEditorCat ? kNewCatLayerTexture : kNewDogLayerTexture);
    mLayers.push_back(layer);
    if (mGrid) mGrid->SelectLayer(static_cast<uint32_t>(mLayers.size()) - 1, false);
    mLayersChanged = true;
    OnLayerSelected();
}

void cTSUICASComponentPetCoatColors::OnRemove(uint32_t)
{
    const uint32_t index = GetSelectedIndex();
    if (index == 0 || index >= mLayers.size()) return;
    mLayers.erase(mLayers.begin() + static_cast<ptrdiff_t>(index));
    const bool wasLast = index >= mLayers.size();
    if (mGrid) mGrid->SelectLayer(wasLast ? static_cast<uint32_t>(mLayers.size()) - 1 : index, true);
    // ORIGINAL-BUG: the two panels go on showing the removed layer's texture and mask when another takes its place.
    if (wasLast) ShowLayer();
    UpdateLayerButtons();
    UpdateMasksPanel();
    mLayersChanged = true;
}

void cTSUICASComponentPetCoatColors::OnMoveUp(uint32_t)
{
    const uint32_t index = GetSelectedIndex();
    if (index != 0 && index < mLayers.size()) SwapLayers(index, index - 1, true);
}

void cTSUICASComponentPetCoatColors::OnMoveDown(uint32_t)
{
    const uint32_t index = GetSelectedIndex();
    if (index != 0 && index + 1 < mLayers.size()) SwapLayers(index, index + 1, false);
}

void cTSUICASComponentPetCoatColors::SwapLayers(uint32_t from, uint32_t to, bool atPageStart)
{
    std::swap(mLayers[from], mLayers[to]);
    if (mGrid) mGrid->SelectLayer(to, atPageStart);
    UpdateLayerButtons();
    mLayersChanged = true;
}

// ---- the other buttons -----------------------------------------------------------------------------------------------

void cTSUICASComponentPetCoatColors::OnClose(uint32_t)
{
    if (IsActive() && GetParent()) {
        if (cIGZUnknown *const handler = As<cITSUIHandledWindow>(GetParent())->GetHandler())
            PostWindowMessage(As<ifaces::cIGZWin>(handler), WindowMessage::kCommand, kCloseRequested, GetID(), 0);
    }
    FindChildAndSetEnabled(GetWindow(), kCloseButton, false);
}

void cTSUICASComponentPetCoatColors::OnCoatFlag(uint32_t buttonId)
{
    if (!mSimEditor) return;
    const auto isClicked = [&](const CoatFlagButton &button) { return button.mId == buttonId; };
    const CoatFlagButton *const clicked = std::find_if(std::begin(kCoatFlagButtons), std::end(kCoatFlagButtons), isClicked);
    if (clicked == std::end(kCoatFlagButtons)) return;
    if (mSimEditor->GetCoatFlags() != clicked->mFlag) {
        mSimEditor->SetCoatFlags(clicked->mFlag, false);
        RefreshBody();
        mSimEditor->RecordUndoStep(kChangedLook);
    }
    UpdateFlagButtons();
}

void cTSUICASComponentPetCoatColors::UpdateFlagButtons()
{
    if (!mSimEditor || !GetWindow()) return;
    const bool isCat = mSimEditor->GetSpecies() == kEditorCat;
    ShowChild(*this, kDogFlagsWindow, !isCat);
    ShowChild(*this, kCatFlagsWindow, isCat);
    const clothing::WindowRef window(GetChildWindowFromIDRecursive(isCat ? kCatFlagsWindow : kDogFlagsWindow));
    if (!window) return;
    const uint32_t flags = mSimEditor->GetCoatFlags();
    const size_t count = isCat ? kCatCoatFlagCount : std::size(kCoatFlagButtons);
    for (size_t i = 0; i < count; ++i)
        FindChildAndSetEnabled(window.Get(), kCoatFlagButtons[i].mId, (flags & kCoatFlagButtons[i].mFlag) != 0);
}

// ---- the families' names ---------------------------------------------------------------------------------------------

void cTSUICASComponentPetCoatColors::GetFamilyName(const cRZString &family, cRZString *out)
{
    const Key key = ParseFamily(family);
    out->mString.clear();
    if (clothing::IsZeroKey(key)) return;
    if (mFamilyNames.empty()) ReadFamilyNames();
    out->mString = mFamilyNames[key].mString;
}

void cTSUICASComponentPetCoatColors::ReadFamilyNames()
{
    auto *const catalog = CachedService<cITSBinCatalog, ts2_rva_10faf78, cTSBinCatalog::kServiceId, cTSBinCatalog::kIid>();
    cTSBinTypeFilter bins(kBinCosmetics);
    cTSFragsOfTypeFilter coats(kCoatMask, kCoatTexture);
    BinList fragments;
    catalog->GetAllFragments(&fragments, &bins, &coats);
    for (const BinRef &found : fragments) {
        auto *const fragment = As<cITSSimFragment>(found.Get());
        cRZAutoRefCount<cITSTextureOverlayEntry> overlay;
        if (!FindOverlay(fragment, overlay) || mFamilyNames.count(*overlay->GetFamily()) != 0) continue;
        cRZString name;
        GetFragmentTooltip(fragment, &name, false);
        mFamilyNames[*overlay->GetFamily()].mString = name.mString;
    }
}

bool __fastcall cTSUICASComponentPetCoatColorsAdapters::QueryInterface(cTSUICASComponentPetCoatColors *self, void *, uint32_t riid,
                                                                       void **ppv)
{
    return self->cTSUICASComponentPetCoatColors::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
