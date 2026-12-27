// cTSUISimEditor (ui/cTSUISimEditor.h): the window: the family's view, the panels and their tabs, and what the family's
// buttons do. The Sim and the undo steps are in cTSUISimEditorHelpers.size.cpp. Built /O1 as the game's.
#include "ui/cTSUISimEditor.h"

#include "cas/AgeBits.h"
#include "cas/OutfitHelpers.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSCASSystem.h"
#include "cas/cTSSkinToneEntry.h"
#include "compgeom/Matrix4.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSFamilyRelationship.h"
#include "ifaces/cITSPerson.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "sg/SGNodeInterfaces.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamilyRelationship.h"
#include "ts/cTSGeneticsManager.h" // Species
#include "ui/GZWinHelpers.h"
#include "ui/UINameText.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSUISimEditorParts.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidLotName
#include "ui/cTSWinProcVanityDialogHelpers.h"

#include <iterator>

using namespace nTSCASCore;
using namespace sim_editor;
using nTSUICAS::cITSUICASComponent;
using nTSUICAS::cITSUICASComponentBin;

namespace {

constexpr uint32_t kLastNameLabel = 0x2e9702f2;
constexpr uint32_t kFamilyModeLabels[] = {0xac6b1bc5, 0xec6b1c03};
struct PetControl {
    uint32_t mWindow;
    bool mForDogs; // or for cats
};
constexpr PetControl kPetControls[] = {{kSmallDogTab, true},  {kLargeDogTab, true},  {kCatTab, false},     {kAdultDogTab, true},
                                       {kElderDogTab, true}, {kAdultCatTab, false}, {kElderCatTab, false}};

// The pets' panels, by their tabs' place. The panel of the heads has no tab: it lies over the others.
constexpr uint32_t kHumanBinPanel = 1; // its index among the humans'
constexpr uint32_t kPetPanelCount = 7;
struct PetPanel {
    uint32_t mTab, mWindow;
};
constexpr PetPanel kPetPanelIds[] = {{0, kPetNamePanel}, {1, kPetBreedPanel},   {3, 0xfeedca04},
                                     {4, kPetFeaturePanel}, {5, 0xfeedca06}, {6, 0xfeedca07}};

// The entries of the dialogs' texts.
constexpr uint32_t kFamilyTexts = 0x7f3a262a;
constexpr uint16_t kPetFamilyTable = 0xd7;
constexpr uint16_t kFamilyTitle = 4, kNoFamilyName = 7, kNoParent = 9, kNoAdult = 0xa, kNoFamily = 0x19;
constexpr uint16_t kYoungAdultTitle = 0xb, kNoYoungAdultName = 0xc, kNoYoungAdults = 0x11;
constexpr uint16_t kBadName = 0xd; // in both
constexpr uint16_t kPetFamilyName = 0xb;

} // namespace

uint32_t cTSUISimEditor::MainTabId() const { return mMode == kYoungAdultMode ? kYoungAdultMainTab : kFamilyMainTab; }

// ---- the family's view ----

void cTSUISimEditor::ShowFamilyView()
{
    mShowsFamily = true;
    mEditsMadeSim = false;
    mSavedLook.mValid = false;
    if (mChooser) mChooser->Show();

    const auto open = mPanels.find(mPanelTabs.GetSelected());
    if (open != mPanels.end())
        if (const auto component = Query<cITSUICASComponent>(open->second.Get())) component->Close();
    mPanelTabs.Reset();
    for (const auto &[tabId, window] : mPanels) {
        const WindowRef panel(window);
        if (panel) panel->Hide();
    }

    ShowOnly(kFamilyPanel);
    EnableSimControls(false);
    mMainTabs.Select(MainTabId(), true, true);
    FocusOn(this);
    QueueEvent(kDoneEditSim, 0);
}

void cTSUISimEditor::EnterSimView()
{
    SetUpSimPanels();
    QueueEvent(kEditSim, 0);
}

// Of the family's panel, the humans' and the pets', one is there.
void cTSUISimEditor::ShowOnly(uint32_t panelId)
{
    for (const uint32_t id : {kHumanPanels, kPetPanels, kFamilyPanel}) SetChildFlagNotify(Self(), id, id == panelId, false);
}

// The main tabs are the family's, the view's buttons the Sim's.
void cTSUISimEditor::EnableSimControls(bool on)
{
    for (const uint32_t id : {MainTabId(), kRelationshipsTab, kOptionsTab}) SetWindowEnabled(Self(), id, !on);
    for (const uint32_t id : kViewButtons) SetWindowEnabled(Self(), id, on);
}

// ---- a Sim's panels ----

void cTSUISimEditor::SetUpSimPanels()
{
    mRotatesSim = false;
    mShowsFamily = false;
    if (mChooser) mChooser->Hide();
    mPanels.clear();
    mPanelTabs.Reset();
    if (GetSpecies() == kEditorHuman) SetUpHumanPanels();
    else SetUpPetPanels();
}

void cTSUISimEditor::SetUpPanelTabs(uint32_t count)
{
    GZWinEnableOnlyInRange(mPanelTabWindow.Get(), kFirstPanelTab, count, kFirstPanelTab);
    mPanelTabs.Init(mPanelTabWindow.Get(), this, kFirstPanelTab, count, kFirstPanelTab);
    const auto onTab = static_cast<cTSUIButtonHandler>(&cTSUISimEditor::OnPanelTab);
    for (uint32_t i = 0; i < count; ++i) mPanelTabs.SetHandlers(kFirstPanelTab | i, onTab, onTab);
    mPanelTabs.Select(kFirstPanelTab, true, true);
}

void cTSUISimEditor::SetUpHumanPanels()
{
    const WindowRef panels(ChildOf(mMainWindow.Get(), kHumanPanels));
    mPanelTabWindow = ChildOf(panels.Get(), kPanelTabWindow);
    for (uint32_t i = 0; i < std::size(kHumanPanelIds); ++i)
        mPanels[kFirstPanelTab | i] = ChildOf(panels.Get(), kHumanPanelIds[i]);
    if (const auto bin = Query<cITSUICASComponentBin>(mPanels[kFirstPanelTab | kHumanBinPanel].Get()))
        bin->SetShowsWholeSims(false);

    ShowOnly(kHumanPanels);
    SetChildFlagNotify(panels.Get(), kPanelTabWindow, true, false);
    SetChildFlagNotify(panels.Get(), kPanelFrame, true, false);
    ifaces::cIGZWin *const first = mPanels[kFirstPanelTab].Get();
    SetChildFlagNotify(first, kRandomizeButton, !mEditsMadeSim, false);
    SetChildFlagNotify(first, kSimBinButton, !mEditsMadeSim, false);

    SetUpPanelTabs(std::size(kHumanPanelIds));
    EnableSimControls(true);
    if (ifaces::cIGZWin *const names = ChildOf(panels.Get(), kHumanPanelIds[0])) {
        const bool hasLastName = mMode == kYoungAdultMode;
        for (const uint32_t id : kFamilyModeLabels) SetChildFlagNotify(names, id, !hasLastName, false);
        SetChildFlagNotify(names, kLastNameLabel, hasLastName, false);
        SetChildFlagNotify(names, kLastNameField, hasLastName, false);
        SetWindowEnabled(names, kLastNameField, hasLastName);
    }
}

void cTSUISimEditor::SetUpPetPanels()
{
    const WindowRef panels(ChildOf(mMainWindow.Get(), kPetPanels));
    for (const PetPanel &panel : kPetPanelIds) mPanels[kFirstPanelTab | panel.mTab] = ChildOf(panels.Get(), panel.mWindow);
    if (const auto bin = Query<cITSUICASPetBin>(ChildOf(panels.Get(), kPetBreedPanel))) bin->SetBinKind(cITSUICASPetBin::kBreeds);

    ShowOnly(kPetPanels);
    SetChildFlagNotify(panels.Get(), kPanelTabWindow, true, false);
    SetChildFlagNotify(panels.Get(), kPanelFrame, true, false);
    mPanelTabWindow = ChildOf(panels.Get(), kPanelTabWindow);
    if (mPanelTabWindow) SetUpPanelTabs(kPetPanelCount);
    EnableSimControls(true);
    if (ifaces::cIGZWin *const names = ChildOf(panels.Get(), kPetNamePanel)) {
        SetChildFlagNotify(names, kRandomizeButton, !mEditsMadeSim, false);
        const bool dog = GetSpecies() == kEditorLargeDog || GetSpecies() == kEditorSmallDog;
        for (const PetControl &control : kPetControls)
            SetChildFlagNotify(names, control.mWindow, dog == control.mForDogs, false);
    }
}

void cTSUISimEditor::OnPanelTab(uint32_t tabId)
{
    const auto found = mPanels.find(tabId);
    if (found == mPanels.end() || !found->second) return;
    ifaces::cIGZWin *const panel = found->second.Get();
    const auto component = Query<cITSUICASComponent>(panel);
    if (mPanelTabs.GetSelected() == tabId) {
        panel->SetVisible(true);
        if (component && !component->IsActive()) component->Open();
        FillNamePanel(panel, *GetEditedSim(), tabId == kFirstPanelTab);
    } else {
        panel->Hide();
        if (component) component->Close();
    }
}

void cTSUISimEditor::ShowDescription(ifaces::cIGZWin *panel, const SimEditorData &sim)
{
    const auto field = RequiredText(panel, kDescriptionField);
    if (!field) return;
    cRZString description;
    CatalogOf(sim)->CopyDescription(&description);
    ShowText(field.Get(), description);
}

// What the panel says of the Sim's names and description; `hasNames`: it is the one with the names. Any panel may have the
// description.
void cTSUISimEditor::FillNamePanel(ifaces::cIGZWin *panel, const SimEditorData &sim, bool hasNames)
{
    if (hasNames) {
        if (mMode == kYoungAdultMode)
            if (const auto lastName = RequiredText(panel, kLastNameField)) ShowText(lastName.Get(), sim.mLastName);
        if (const auto firstName = RequiredText(panel, kFirstNameField)) {
            ShowText(firstName.Get(), sim.mFirstName);
            if (sim.mFirstName.IsEmpty()) firstName->TakeFocus();
        }
    } else {
        FocusOn(this);
    }

    ShowDescription(panel, sim);
    // The description is folded up at first.
    cRZAutoRefCount<cIGZWinBtn> button;
    if (panel->GetChildInterfaceRecursive(kDescriptionButton, cIGZWinBtn::kIID, button.AsPPVoid())) {
        if (button->IsOn()) button->SetOff();
        if (ifaces::cIGZWin *const field = ChildOf(panel, kDescriptionField)) field->SetFlag(cGZWin::kFlagVisible, button->IsOn());
        if (ifaces::cIGZWin *const closed = ChildOf(panel, kDescriptionClosed)) closed->SetFlag(cGZWin::kFlagVisible, !button->IsOn());
    }
}

// ---- what a Sim is, in the panels ----

void cTSUISimEditor::NotifyComponentChange(uint32_t what)
{
    const SimEditorData *const sim = GetEditedSim();
    if (!sim) return;
    if (GetSpecies() == kEditorHuman) {
        SelectHumanTabs(*sim);
        NotifyComponent(kSimBinPanel, what);
        NotifyComponent(kSkinTonePanel, what);
    } else {
        SelectPetTabs(*sim);
        NotifyComponent(kPetHeadPanel, what);
    }

    ifaces::cIGZWin *const panel = OpenPanel();
    if (!panel) return;
    if (const auto component = Query<cITSUICASComponent>(panel)) {
        component->NotifyPanels(what);
        return;
    }
    if (const auto firstName = RequiredText(panel, kFirstNameField)) ShowText(firstName.Get(), sim->mFirstName);
    if (mMode == kYoungAdultMode)
        if (const auto lastName = RequiredText(panel, kLastNameField)) ShowText(lastName.Get(), sim->mLastName);
    ShowDescription(panel, *sim);
}

// Tells a component that lies over the panels, while it is open.
void cTSUISimEditor::NotifyComponent(uint32_t panelId, uint32_t what)
{
    const auto component = QueryChild<cITSUICASComponent>(mMainWindow.Get(), panelId);
    if (component && component->IsActive()) component->NotifyPanels(what);
}

// The tabs show what the Sim is without their handlers being told.
void cTSUISimEditor::SelectHumanTabs(const SimEditorData &sim)
{
    switch (sim.mAge) {
    case kEditorToddler: mAgeTabs.Select(kToddlerTab, true, false); break;
    case kEditorChild: mAgeTabs.Select(kChildTab, true, false); break;
    case kEditorTeen: mAgeTabs.Select(kTeenTab, true, false); break;
    case kEditorAdult: mAgeTabs.Select(kAdultTab, true, false); break;
    case kEditorElder: mAgeTabs.Select(kElderTab, true, false); break;
    case kEditorYoungAdult: mAgeTabs.Select(kYoungAdultTab, true, false); break;
    default: break;
    }
    const bool female = sim.mGender == 1, youngAdults = mMode == kYoungAdultMode;
    mGenderTabs.Select(youngAdults ? (female ? kYoungWomanTab : kYoungManTab) : (female ? kFemaleTab : kMaleTab), true, false);

    mSkinToneTabs.Select(SkinToneTabId(), true, false);
    const bool hasCustomTones = HasCustomSkinTones();
    SetWindowEnabled(Self(), kCustomSkinToneTab, hasCustomTones);
    SetWindowEnabled(Self(), kSkinTonesButton, hasCustomTones);

    const bool fat = static_cast<int16_t>(GetShownFitness()) > kThinFitness;
    mFitnessTabs.Select(fat ? kFatTab : kThinTab, true, false);
    for (const uint32_t id : {kFatTab, kThinTab}) SetWindowEnabled(Self(), id, GetAgeCode() != kEditorToddler);
}

void cTSUISimEditor::SelectPetTabs(const SimEditorData &sim)
{
    const uint32_t species = GetSpecies();
    if (sim.mAge == kEditorAdult) mPetAgeTabs.Select(species == kEditorCat ? kAdultCatTab : kAdultDogTab, true, false);
    else if (sim.mAge == kEditorElder) mPetAgeTabs.Select(species == kEditorCat ? kElderCatTab : kElderDogTab, true, false);
    mPetGenderTabs.Select(sim.mGender == 1 ? kPetFemaleTab : kPetMaleTab, true, false);
    switch (species) {
    case kEditorSmallDog: mPetSpeciesTabs.Select(kSmallDogTab, true, false); break;
    case kEditorLargeDog: mPetSpeciesTabs.Select(kLargeDogTab, true, false); break;
    case kEditorCat: mPetSpeciesTabs.Select(kCatTab, true, false); break;
    default: break;
    }
}

// The tab of the Sim's skin tone, which is its button's caption; the last one is for the tones without a button.
uint32_t cTSUISimEditor::SkinToneTabId()
{
    for (uint32_t i = 0; i < kSkinToneTabCount; ++i) {
        ifaces::cIGZWin *const button = ChildOf(mMainWindow.Get(), kFirstSkinToneTab | i);
        if (!button) continue;
        const auto *const tone = static_cast<const cIGZString *>(button->GetCaption());
        if (tone->Strlen() != 0 && IsSameId(nTSGenetics::ParseKey(tone->ToChar()), *GetSkinTone())) return kFirstSkinToneTab | i;
    }
    return kCustomSkinToneTab;
}

// Whether a player's skin tones are installed that the Sim could have. With the hidden content shown, those of the game
// that no Sim gets at random count, too.
bool cTSUISimEditor::HasCustomSkinTones()
{
    CASItemVector items;
    const uint32_t ages = PartKindBit(GetAgeCode());
    const uint32_t genders = PartSubKindCode(GetGenderCode());
    const uint32_t species = AgeIndexBit(GetSpecies());
    mCAS->GetSkinTones(nullptr, &items, ages, genders, species, ShowsHiddenContent() ? 0 : ~kOneSimsOwn);
    for (const CASItem &item : items) {
        auto *const tone = static_cast<cITSSkinToneEntry *>(item.refs[CASItem::kRefSkinTone].Get());
        if (!tone) continue;
        cITSSkinEntryBase *const entry = tone->GetSkinEntryBase();
        if (!IsZero(*entry->GetCreator()) || (ShowsHiddenContent() && (entry->GetFlags() & kOneSimsOwn))) return true;
    }
    return false;
}

void cTSUISimEditor::OpenPetFeaturePanel()
{
    const WindowRef panels(ChildOf(mMainWindow.Get(), kPetPanels));
    if (const auto component = Query<cITSUICASComponent>(ChildOf(panels.Get(), kPetFeaturePanel))) component->Open();
}

void cTSUISimEditor::ShowPetHeadBin(bool show)
{
    if (!mMainWindow) return;
    const auto bin = QueryChild<cITSUICASComponentBin>(mMainWindow.Get(), kPetHeadPanel);
    if (!bin) return;
    if (show) {
        bin->GetComponent()->GetWindow()->SetVisible(true);
        bin->GetComponent()->Open();
        if (ts2_rva_10dc1f4) bin->GetComponent()->GetWindow()->BringToFront();
    } else {
        bin->GetComponent()->GetWindow()->Hide();
    }
    // The bin lies under the pet's panels: the mouse goes through them while it is there.
    if (ifaces::cIGZWin *const panels = ChildOf(Self(), kPetPanels)) panels->SetFlag(cGZWin::kFlagIgnoresMouse, show);
}

ifaces::cIGZWin *cTSUISimEditor::FindPanelChild(uint32_t id, bool pet)
{
    const WindowRef panels(ChildOf(mMainWindow.Get(), pet ? kPetPanels : kHumanPanels));
    return ChildOf(panels.Get(), id);
}

void cTSUISimEditor::ShowSimName(const SimEditorData &sim, const cRZString &lastName, bool pet)
{
    if (ifaces::cIGZWin *const text = FindPanelChild(kSimNameText, pet)) {
        cRZString name(*ui_text::JoinFullName(&sim.mFirstName, &lastName));
        text->SetCaption(&name);
    }
}

void cTSUISimEditor::RotateSim(float angle)
{
    SimEditorData *const sim = GetEditedSim();
    if (mShowsFamily || !sim) return;
    nGZSceneGraph::cICompositionTreeNode *const holder = sim->mModel->Node()->GetParent();
    nGZSceneGraph::cICompositionTreeNode *const turned = holder ? holder->GetParent() : nullptr;
    if (!turned) return;
    cRZAutoRefCount<nGZSceneGraph::cITransformNode> node;
    if (!turned->QueryInterface(nGZSceneGraph::cITransformNode::kIid, node.AsPPVoid())) return;

    const auto transform = node->GetLocalTransform();
    float angles[3], rotation[4];
    nGZCompGeom::QuaternionToEulerAngles(angles, transform.Rotation());
    angles[2] += angle;
    node->SetRotation(nGZCompGeom::EulerAnglesToQuaternion(rotation, angles));
    QueueEvent(kSimRotated, 0);
}

// ---- the family's Sims ----

void cTSUISimEditor::SelectSim(uint32_t simId)
{
    mSelectedSim = simId;
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetUIBridge()) return;
    static_cast<cITSUIBridge *>(globals->GetUIBridge())->SelectPerson(simId);
    const uint32_t species = SpeciesFlagsToCode(globals->GetObjectTable()->GetSelectedPerson()->BodyKind());
    if (!FindPanelChild(kSimNameText, species != kEditorHuman) || mSelectedSim == 0) return;
    const SimEditorData &sim = *GetEditedSim();
    ShowSimName(sim, LastNameOf(sim), species != kEditorHuman);
}

void cTSUISimEditor::EditSelectedSim()
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim) return;
    SetSpecies(SpeciesFlagsToCode(sim->mNeighbor->GetSpeciesMask()));
    mBody->RestoreSnapshot(mSelectedSim);
    if (Outfit *const outfit = sim->OutfitFor(GetAgeCode(), GetHumanGenderCode(), true))
        outfit->ApplyMeshOverlays(mActiveCategory);
    if (GetSpecies() == kEditorHuman) {
        SkinKey hairColor;
        mBody->StoreBlockC8(HairColorKey(&hairColor, PartKindBit(GetAgeCode()), PartSubKindCode(GetGenderCode()),
                                         vanity::AsSkinKey(GetHairTone())));
    } else {
        mSavedLook.Capture(this, NextEditNumber());
    }
    mBody->StoreBlockB8(GetSkinTone());

    mEditsMadeSim = true;
    PushUndoStep(sim, kChangedEverything);
    EnterSimView();
    MarkChanged(kChangedEverything);
    NotifyChanges(true);
    Refresh(true, true);
}

void cTSUISimEditor::OnCreateSim(uint32_t buttonId, uint32_t species)
{
    if (!mShowsFamily) return;
    const cTSUIWaitCursor wait;
    const bool asBaby = buttonId == kMakeBabyChoice;
    const uint32_t age = mMode == kYoungAdultMode ? kEditorYoungAdult : asBaby ? kEditorChild : kEditorAdult;
    SetSpecies(species);
    const uint32_t gender = Random(100) >= 50;
    CreateSim(age, gender);
    EnterSimView();
    if (asBaby) StartBaby(0);
    else Refresh(false, false);
}

void cTSUISimEditor::OnDeleteSim(uint32_t buttonId)
{
    if (buttonId == kDeleteButton) {
        uint32_t species = GetSpecies();
        if (SimEditorData *const sim = GetEditedSim()) sim->GetSpecies(&species);
        const bool pet = species != kEditorHuman;
        const uint16_t table = pet ? kPetTable : kSimTable;
        const TableText title(table, pet ? 0x16 : 0xd, kDialogTexts);
        const TableText body(table, pet ? 0xa : 0xf, kDialogTexts);
        if (ShowDialog(body.mString, title.mString, kYesNoDialog) == kAnsweredNo) return;
    }

    const uint32_t deleted = mSelectedSim;
    uint32_t next = 0;
    for (const auto &[id, sim] : mSims) {
        if (static_cast<uint32_t>(id) == deleted) continue;
        next = id;
        break;
    }
    QueueEvent(kSimDeleted, 0);
    SelectSim(next);
    RemoveSim(deleted);
    if (!mShowsFamily) ShowFamilyView();
    if (mChooser) mChooser->Update();
}

void cTSUISimEditor::StartBaby(uint32_t)
{
    if (mSims.size() < 3) return;
    // The first two other adults, one of each gender.
    uint32_t parents[SimEditorData::kGenderCount] = {};
    for (const auto &[id, sim] : mSims) {
        if (sim.mAge != kEditorAdult || !sim.mOutfit || sim.mOutfit->GetSpecies() != AgeIndexBit(kEditorHuman) ||
            sim.mSimId == mSelectedSim || sim.mGender >= std::size(parents))
            continue;
        if (parents[sim.mGender] == 0) parents[sim.mGender] = sim.mSimId;
    }
    const auto [firstParent, secondParent] = parents;
    if (!firstParent || !secondParent) return;

    QueueEvent(kCreateBaby, 0);
    if (!ChildOf(mMainWindow.Get(), kHumanPanels)) return;
    const auto maker = QueryChild<cITSUICASBabyMaker>(mMainWindow.Get(), kBabyPanel);
    if (!maker) return;
    maker->SetFirstParent(firstParent);
    maker->SetSecondParent(secondParent);
    const SimEditorData &baby = *GetEditedSim();
    maker->SetChild(baby.mSimId, baby.mDNA.Get());
    maker->GetComponent()->Open();
    Refresh(false, false);
    maker->ShowFirstParent(firstParent);
    maker->ShowSecondParent(secondParent);
    if (ifaces::cIGZWin *const panels = ChildOf(Self(), kHumanPanels)) panels->SetFlag(cGZWin::kFlagIgnoresMouse, true);
}

cTSUISimEditor::FamilyState cTSUISimEditor::ExamineFamily() const
{
    cITSFamilyRelationshipArray *const relationships = Relationships();
    FamilyState family;
    uint32_t pets = 0;
    for (const auto &[id, sim] : mSims) {
        const uint32_t species = sim.mNeighbor->GetSpeciesMask();
        if (species == nTSGenetics::kLargeDog || species == nTSGenetics::kSmallDog || species == nTSGenetics::kCat) ++pets;
        if (sim.mAge == kEditorAdult || sim.mAge == kEditorYoungAdult) family.mHasAdult = true;
        if (sim.mAge == kEditorAdult || sim.mAge == kEditorYoungAdult || sim.mAge == kEditorElder) continue;

        family.mHasMinor = true;
        uint16_t parent;
        ifaces::cITSFamilyRelationship *const ties = relationships->GetRelationship(sim.mNeighbor->GetId());
        if (!ties || !(ties->GetTie(kFamilyTieMother, &parent) || ties->GetTie(kFamilyTieFather, &parent)))
            family.mRelated = false;
    }
    family.mOnlyPets = pets > 0 && pets == mSims.size();
    return family;
}

bool cTSUISimEditor::CheckFamily(bool tellWhy)
{
    const bool validName = IsValidLotName(&mFamilyName);
    const FamilyState family = ExamineFamily();

    SetWindowEnabled(static_cast<cITSUIWinHandler *>(this)->GetWindow(), kDoneButton, mShowsFamily);
    if (mShowsFamily) SetWindowEnabled(Self(), kRelationshipsTab, mSims.size() > 1);
    if (mChooser) {
        if (mShowsFamily && mMainTabs.GetSelected() == MainTabId()) mChooser->Show();
        else mChooser->Hide();
    }

    bool hasName = !mFamilyName.IsEmpty();
    if (tellWhy && !hasName && family.mOnlyPets) {
        SetTableText(mFamilyName, kPetFamilyTable, kPetFamilyName, kFamilyTexts);
        hasName = true;
    }
    const bool complete = family.mRelated && hasName && validName && !mSims.empty();
    if (tellWhy && !complete) TellWhatIsMissing(family, hasName);
    return complete;
}

// A dialog with the first thing the family still needs, and the tab where that is done.
void cTSUISimEditor::TellWhatIsMissing(const FamilyState &family, bool hasName)
{
    const bool youngAdults = mMode == kYoungAdultMode;
    const uint16_t table = youngAdults ? kYoungAdultTable : kFamilyTable;
    const uint32_t group = youngAdults ? kYoungAdultTexts : kDialogTexts;

    uint32_t tab = MainTabId();
    cRZString body;
    if (mSims.empty()) {
        SetTableText(body, table, youngAdults ? kNoYoungAdults : kNoFamily, group);
    } else if (!family.mHasAdult && family.mHasMinor) {
        SetTableText(body, kFamilyTable, kNoAdult, kDialogTexts);
    } else if (!family.mRelated) {
        SetTableText(body, kFamilyTable, kNoParent, kDialogTexts);
        tab = kRelationshipsTab;
    } else if (!hasName) {
        SetTableText(body, table, youngAdults ? kNoYoungAdultName : kNoFamilyName, group);
    } else {
        SetTableText(body, table, kBadName, group);
    }
    const TableText title(table, youngAdults ? kYoungAdultTitle : kFamilyTitle, group);
    ShowDialog(body, title.mString, 0);

    mMainTabs.Select(tab, true, true);
    if (tab == MainTabId())
        if (const auto field = RequiredText(Self(), kFamilyNameField)) field->TakeFocus();
}
