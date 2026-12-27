// cTSUISimEditor (ui/cTSUISimEditor.h): what the buttons and the tabs do. Built /O1 as the game's.
#include "ui/cTSUISimEditor.h"

#include "cas/AgeBits.h"
#include "cas/PetLooks.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinProc.h"
#include "gz/cRZCursor.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "ts/cTSCommonSystem.h"
#include "ui/NeighborhoodPreviewParts.h" // WindowManagerRef
#include "ui/cTSUICASComponent.h"
#include "ui/cTSUICASComponentPersonality.h"
#include "ui/cTSUICASComponentSkinTone.h"
#include "ui/cTSUISimEditorParts.h"
#include "ui/cTSWinProcFamilyTree.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidLotName
#include "ui/cTSWinProcUCPSubPanel.h"
#include "ui/cTSWinProcVanityDialogHelpers.h"

#include <bit>

using namespace nTSCASCore;
using namespace sim_editor;
using nTSUICAS::cITSUICASComponent;
using nTSUICAS::cITSUICASComponentBin;
using nTSUICAS::cITSUICASComponentSkinTone;

namespace {

constexpr uint32_t kFamilyDescriptionPanel = 0x6cb7da9a;
constexpr uint32_t kFamilyTreeClass = 0xcc337864;
constexpr uint32_t kFamilyTreeScript = 0x2c054ef0, kFamilyTreeWindow = 0x2000;

// What a pet gets of a breed.
constexpr uint32_t kBreedLook = kAspectCoatShape | kAspectCoatLayers | kAspectCoatFlags | kAspectEyeColor;

// A person's fields that have to be filled in: the personality's traits, the aspiration, and what turns the Sim on and off.
constexpr int32_t kTraits[] = {6, 2, 5, 7, 3};
constexpr int32_t kAspiration = 0x2e;
constexpr int32_t kTurnOnsLow = 0xb6, kTurnOnsHigh = 0xb7, kMoreTurnOns = 0xc9;
constexpr int32_t kTurnOffs[] = {0xb8, 0xb9, 0xca};
constexpr int32_t kTurnOnsToChoose = 2;
constexpr int16_t kDefaultTraitsSum = 0x974;

// What a dialog says of the clothes of a category that were shown last (kFamilyTable), or 0.
uint16_t CategoryText(uint32_t category)
{
    switch (category) {
    case kCategorySwimwear: return 0x1f;
    case kCategorySleepwear: return 0x1e;
    case kCategoryFormal: return 0x1c;
    case kCategoryUnderwear: return 0x1d;
    case kCategoryAthletic: return 0x20;
    default: return 0;
    }
}

} // namespace

// ---- the family's buttons ----

void cTSUISimEditor::OnCancelFamily(uint32_t)
{
    const bool youngAdults = mMode == kYoungAdultMode;
    const uint16_t table = youngAdults ? kYoungAdultTable : kFamilyTable;
    const uint32_t group = youngAdults ? kYoungAdultTexts : kDialogTexts;
    const TableText body(table, youngAdults ? 9 : 0x13, group);
    const TableText title(table, youngAdults ? 8 : 0x14, group);
    if (ShowDialog(body.mString, title.mString, kOkCancelDialog) == kAnsweredOk) LeaveFamily(false);
}

void cTSUISimEditor::OnFamilyDone(uint32_t)
{
    if (!CheckFamily(true)) return;
    FocusOn(this);
    QueueEvent(kSaveFamily, 0);
    cRZAutoRefCount<cITSCommonSystem> common;
    QueryServiceInto<0x8af76dc8, cITSCommonSystem::kIid>(common.AsPPVoid());
    if (common && static_cast<cITSEffectsManager *>(common->GetEffectsManager())
                      ->CreateVisualEffect("flashCam", mCameraFlash.AsPPVoid()))
        mSaveState = kDropThumbnail; // TickEditor goes on
    else
        LeaveFamily(true);
}

void cTSUISimEditor::OnFamilyDescription(uint32_t)
{
    if (ifaces::cIGZWin *const panel = ChildOf(mMainWindow.Get(), kFamilyDescriptionPanel))
        panel->SetFlag(kFlagVisible, !panel->IsVisible());
}

// ---- a Sim's buttons ----

void cTSUISimEditor::OnCancelSim(uint32_t)
{
    SimEditorData *sim = GetEditedSim();
    const bool pet = GetSpecies() != kEditorHuman;
    const uint16_t table = pet ? kPetTable : kSimTable;
    const TableText title(table, pet ? 0x16 : 2, kDialogTexts);
    const TableText body(table, pet ? 9 : 0xe, kDialogTexts);
    if (ShowDialog(body.mString, title.mString, kYesNoDialog) == kAnsweredNo) return;

    ShowUICursor(cRZCursorManager::kWait);
    if (!mEditsMadeSim) {
        ShowFamilyView();
        OnDeleteSim(0);
    } else {
        if (!mSavedLook.mValid || GetSpecies() == mSavedLook.mSpecies) {
            // Back to the first step: the Sim as it came into the editor.
            for (uint32_t steps; (steps = CountUndoSteps(sim)) >= 2;) PopUndoStep(sim, steps == 2, 0);
        } else {
            sim = ReplaceSim(mSavedLook.mSpecies, mSavedLook);
            RecordUndoStep(static_cast<uint32_t>(kChangedEverything));
            ShowReplacedSim();
            mSavedLook.mValid = false;
        }
        ForgetHistory(sim);
        SaveEditedSim();
        ShowFamilyView();
        if (mChooser) mChooser->Update();
    }
    ShowUICursor(cRZCursorManager::kArrow);
}

// A Sim cannot change its species: another one, of that species, takes its place with the look.
SimEditorData *cTSUISimEditor::ReplaceSim(uint32_t species, const SavedLook &look)
{
    const uint32_t replaced = mSelectedSim;
    QueueEvent(kSimDeleted, 1);
    RemoveSim(replaced);
    SetSpecies(species);
    CreateSim(look.mAge, look.mGender);
    SimEditorData *const sim = GetEditedSim();
    mBody->ClearStacks();
    look.Restore(this);
    ApplyBodyParts();
    return sim;
}

void cTSUISimEditor::ShowReplacedSim()
{
    SetUpSimPanels();
    MarkChanged(kChangedEverything);
    Refresh(true, true);
    NotifyChanges(true);
    QueueEvent(kAgeChanged, 0);
}

void cTSUISimEditor::OnSimDone(uint32_t)
{
    if (!ValidateSim(true)) return;
    FocusOn(this);
    mBody->SaveSnapshot(mSelectedSim);
    if (mSelectedSim != 1) { // UNKNOWN: whose GUID is 1 (0x5e0b68); nothing in the editor sets it
        mActiveCategory = kCategoryCasual1;
        MarkChanged(kChangedShownOutfit);
        ApplyCategoryOverlays(GetEditedSim());
    }
    SaveEditedSim();
    ForgetHistory(GetEditedSim());
    if (mChooser) mChooser->Update();
    ShowFamilyView();
}

void cTSUISimEditor::OnRandomize(uint32_t)
{
    int32_t changes = kChangedEverything;
    cRZAutoRefCount<Outfit> breed;
    if (GetSpecies() != kEditorHuman) {
        const uint32_t species = AgeIndexBit(GetSpecies());
        const uint32_t ages = PartKindBit(GetAgeCode());
        const uint32_t genders = PartSubKindCode(GetGenderCode());
        PickRandomBreed(ages, genders, species, breed.AsOut());
    }
    if (breed) {
        CopyLookFrom(breed.Get(), kBreedLook);
        changes = kChangedLook | kChangedEyeColor;
    } else {
        RandomizeSim(kRandomEverything);
    }
    RecordUndoStep(changes);
    MarkChanged(changes);
    Refresh(true, true);
    NotifyChanges(true);
}

void cTSUISimEditor::OnSimDescription(uint32_t buttonId)
{
    ifaces::cIGZWin *const panel = OpenPanel();
    if (!panel) return;
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!panel->GetChildInterfaceRecursive(buttonId, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    const bool open = button->IsOn();
    if (const auto field = GenericChild(panel, kDescriptionField)) {
        As<ifaces::cIGZWin>(field->GetWindow())->SetFlag(kFlagVisible, open);
        if (!open) {
            FocusOn(this);
        } else {
            cRZAutoRefCount<cITSWinProcRequiredText> text;
            field->GetWinProcInterface(cITSWinProcRequiredText::kIid, text.AsPPVoid());
            if (text && !text->HasText()) text->TakeFocus();
        }
    }
    if (ifaces::cIGZWin *const closed = ChildOf(panel, kDescriptionClosed)) closed->SetFlag(kFlagVisible, !open);
}

// Opens a component that lies over the humans' panels: the mouse goes through them while it is there.
template <class Component> void cTSUISimEditor::OpenOverHumanPanels(uint32_t panelId)
{
    const WindowRef panels(ChildOf(mMainWindow.Get(), kHumanPanels));
    if (!panels) return;
    const auto component = QueryChild<Component>(mMainWindow.Get(), panelId);
    if (!component) return;
    component->GetComponent()->Open();
    if (ifaces::cIGZWin *const under = ChildOf(Self(), kHumanPanels)) under->SetFlag(kFlagIgnoresMouse, true);
}

void cTSUISimEditor::OnOpenSimBin(uint32_t) { OpenOverHumanPanels<cITSUICASComponentBin>(kSimBinPanel); }
void cTSUISimEditor::OnOpenSkinTones(uint32_t) { OpenOverHumanPanels<cITSUICASComponentSkinTone>(kSkinTonePanel); }

// A panel over the humans' panels is done with, or the one that makes a child is cancelled: the child goes. Else the everyday
// clothes are shown again, after a dialog when others were.
void cTSUISimEditor::OnCoveringPanelClosed(uint32_t accepted, uint32_t cancelled)
{
    if (static_cast<uint8_t>(cancelled)) {
        ShowFamilyView();
        OnDeleteSim(0);
    } else {
        if (static_cast<uint8_t>(accepted)) {
            NotifyChanges(true);
            if (const uint16_t text = CategoryText(mActiveCategory))
                ShowDialog(TableText(kFamilyTable, text, kDialogTexts).mString, cRZString(), 0);
        }
        SetActiveCategory(kCategoryCasual1);
    }
    if (ifaces::cIGZWin *const panels = ChildOf(Self(), kHumanPanels)) panels->SetFlag(kFlagIgnoresMouse, false);
}

void cTSUISimEditor::OnUndo(uint32_t)
{
    if (!mShowsFamily && GetEditedSim()) Undo(1, 1, 0);
}
void cTSUISimEditor::OnRedo(uint32_t)
{
    if (!mShowsFamily && GetEditedSim()) Redo();
}

// ---- the main tabs ----

// The family tree is a dialog, over the family's Sims again when it is closed.
void cTSUISimEditor::OnRelationshipsTab(uint32_t tabId)
{
    if (mMainTabs.GetSelected() != tabId) return;
    cRZAutoRefCount<cITSWinProcFamilyTree> tree;
    GZCOM()->GetClassObject(kFamilyTreeClass, cITSWinProcFamilyTree::kIID, tree.AsPPVoid());
    if (!tree) return;
    cRZAutoRefCount<cIGZScriptableControlSet> script;
    if (!LoadUIScript(kFamilyTreeScript, nullptr, nullptr, script.AsOut(), true)) return;
    script->SetOwnsWindows(false);

    std::list<uint32_t> neighborIds;
    for (const auto &[id, sim] : mSims)
        neighborIds.push_back(static_cast<int16_t>(static_cast<uint16_t>(sim.mNeighbor->GetId())));
    auto *const treeWindow = As<ifaces::cIGZWin>(script->FindWindowById(kFamilyTreeWindow));
    tree->Init(static_cast<cITSUIWinHandler *>(this)->GetWindow(), treeWindow, neighborIds, true, true);

    auto *const dialog = As<ifaces::cIGZWin>(script->GetWindowAt(0));
    cRZAutoRefCount<cIGZWinGen> generic;
    if (!dialog->QueryInterface(cIGZWinGen::kIID, generic.AsPPVoid())) return;
    generic->SetWinProc(tree->AsWinProc());
    const nhood_preview::WindowManagerRef windows;
    windows->DoModal(dialog);
    dialog->Teardown();
    mMainTabs.Select(MainTabId(), true, true);
}

void cTSUISimEditor::OnOptionsTab(uint32_t)
{
    if (mMainTabs.GetSelected() != kOptionsTab) return;
    const auto window = GenericChild(Self(), kOptionsPanel);
    if (!window) return;
    cRZAutoRefCount<cITSWinProcUCPSubPanel> panel;
    window->GetWinProcInterface(cITSWinProcUCPSubPanel::kIID, panel.AsPPVoid());
    if (panel) panel->UnidentifiedPanel4();
}

// ---- the tabs of what a Sim is ----
// A tab's handler runs when the tab is left, too: only the tab that is selected then counts.

// A step to undo, and the Sim shown again, when something has changed.
void cTSUISimEditor::RecordChange(int32_t change)
{
    if (!(GetChanges() & change)) return;
    RecordUndoStep(change);
    Refresh(true, true);
}

void cTSUISimEditor::OnGenderTab(uint32_t tabId)
{
    if (mGenderTabs.GetSelected() != tabId) return;
    SetGenderCode(tabId == kFemaleTab || tabId == kYoungWomanTab);
    RecordChange(kChangedGender);
}

void cTSUISimEditor::OnPetGenderTab(uint32_t tabId)
{
    if (mPetGenderTabs.GetSelected() != tabId) return;
    SetGenderCode(tabId == kPetFemaleTab);
    RecordChange(kChangedGender);
}

void cTSUISimEditor::OnAgeTab(uint32_t tabId)
{
    if (mAgeTabs.GetSelected() != tabId) return;
    switch (tabId) {
    case kToddlerTab: SetAgeCode(kEditorToddler); break;
    case kChildTab: SetAgeCode(kEditorChild); break;
    case kTeenTab: SetAgeCode(kEditorTeen); break;
    case kAdultTab: SetAgeCode(kEditorAdult); break;
    case kElderTab: SetAgeCode(kEditorElder); break;
    case kYoungAdultTab: SetAgeCode(kEditorYoungAdult); break;
    default: break;
    }
    RecordChange(kChangedAge);
    for (const uint32_t fitness : {kFatTab, kThinTab}) SetWindowEnabled(Self(), fitness, GetAgeCode() != kEditorToddler);
}

void cTSUISimEditor::OnPetAgeTab(uint32_t tabId)
{
    if (mPetAgeTabs.GetSelected() != tabId) return;
    switch (tabId) {
    case kAdultDogTab:
    case kAdultCatTab: SetAgeCode(kEditorAdult); break;
    case kElderDogTab:
    case kElderCatTab: SetAgeCode(kEditorElder); break;
    default: break;
    }
    RecordChange(kChangedAge);
}

// The cats' tab is told of, too, but nothing comes of it: a dog does not become a cat.
void cTSUISimEditor::OnPetSpeciesTab(uint32_t tabId)
{
    if (mPetSpeciesTabs.GetSelected() != tabId) return;
    if (tabId != kSmallDogTab && tabId != kLargeDogTab) return;
    const uint32_t species = tabId == kSmallDogTab ? kEditorSmallDog : kEditorLargeDog;
    if (species == GetSpecies()) return;

    SavedLook look;
    look.Capture(this, NextEditNumber());
    if (SimEditorData *const sim = ReplaceSim(species, look)) {
        ForgetHistory(sim);
        PushUndoStep(sim, kChangedEverything);
    }
    ShowReplacedSim();
}

void cTSUISimEditor::OnFitnessTab(uint32_t tabId)
{
    if (mFitnessTabs.GetSelected() == tabId) {
        if (tabId == kThinTab) SetFitness(kThinFitness);
        else if (tabId == kFatTab) SetFitness(kFatFitness);
    }
    constexpr int32_t kFitnessChanges = kChangedPersonData | kChangedSkinTone;
    if (GetChanges() & kFitnessChanges) RecordUndoStep(kFitnessChanges);
}

// The caption of a skin tone's button is the tone.
void cTSUISimEditor::OnSkinToneTab(uint32_t tabId)
{
    if (mSkinToneTabs.GetSelected() != tabId) return;
    ifaces::cIGZWin *const button = ChildOf(mMainWindow.Get(), tabId);
    if (!button) return;
    const auto *const tone = static_cast<const cIGZString *>(button->GetCaption());
    if (tone->Strlen() == 0) return;
    const Key key = nTSGenetics::ParseKey(tone->ToChar());
    SetSkinTone(&key);
    if (GetChanges() & kChangedSkinTone) RecordUndoStep(kChangedSkinTone);
}

// ---- what a Sim has to have ----

bool cTSUISimEditor::HasPersonality(const SimEditorData &sim) const
{
    int16_t least = static_cast<int16_t>(mProperties.GetInt("kMinPersonalityTraitsValue"));
    if (least == 0) least = kDefaultTraitsSum;
    int16_t sum = 0;
    for (const int32_t trait : kTraits) sum += sim.mNeighbor->GetAttribute(trait);
    return sum >= least;
}

bool cTSUISimEditor::HasTurnOns(const SimEditorData &sim)
{
    const auto field = [&sim](int32_t index) { return static_cast<int16_t>(sim.mNeighbor->GetAttribute(index)); };
    bool hasTurnOff = false;
    for (const int32_t turnOff : kTurnOffs) hasTurnOff |= field(turnOff) != 0;
    const uint32_t turnOns = field(kTurnOnsLow) | static_cast<uint32_t>(field(kTurnOnsHigh)) << 16;
    const uint32_t more = field(kMoreTurnOns);
    return hasTurnOff && std::popcount(turnOns) + std::popcount(more) >= kTurnOnsToChoose;
}

bool cTSUISimEditor::ValidateSim(bool tellWhy)
{
    const SimEditorData *const sim = GetEditedSim();
    if (!sim) return false;

    const bool needsLastName = mMode == kYoungAdultMode;
    const bool hasFirstName = !sim->mFirstName.IsEmpty(), hasLastName = !needsLastName || !sim->mLastName.IsEmpty();
    const bool validFirstName = IsValidLotName(&sim->mFirstName);
    const bool validLastName = !needsLastName || IsValidLotName(&sim->mLastName);

    SimField missing = kNoField;
    cRZString body;
    const uint32_t species = GetSpecies();
    if (species == kEditorHuman) {
        const uint32_t age = GetAgeCode();
        const bool minor = age == kEditorBaby || age == kEditorToddler || age == kEditorChild;
        if (!minor && sim->mNeighbor->GetAttribute(kAspiration) == 0) {
            missing = kAspirationNeeded;
            SetTableText(body, kFamilyTable, 0x1b, kDialogTexts);
        } else if (!minor && !HasTurnOns(*sim)) {
            missing = kTurnOnsNeeded;
            SetTableText(body, kFamilyTable, 0x22, kDialogTexts);
        } else if (!HasPersonality(*sim)) {
            missing = kTraitsNeeded;
            SetTableText(body, kFamilyTable, 0xb, kDialogTexts);
        } else if (!hasFirstName) {
            missing = kFirstNameNeeded;
            SetTableText(body, kFamilyTable, 0x12, kDialogTexts);
        } else if (!hasLastName) {
            missing = kLastNameNeeded;
            SetTableText(body, kYoungAdultTable, 0xf, kYoungAdultTexts);
        } else if (!validFirstName) {
            missing = kFirstNameNeeded;
            SetTableText(body, kFamilyTable, 0xc, kDialogTexts);
        } else if (!validLastName) {
            missing = kLastNameNeeded;
            SetTableText(body, kYoungAdultTable, 0x10, kYoungAdultTexts);
        } else {
            return true;
        }
    } else {
        if (hasFirstName && validFirstName && hasLastName && validLastName) return true;
        // ORIGINAL-BUG: nothing is said of a last name, which the pet's panel has no field for: the dialog is empty
        // (0x5e9ef7).
        if (!hasFirstName) {
            missing = kFirstNameNeeded;
            SetTableText(body, kPetTable, species == kEditorCat ? 1 : 2, kDialogTexts);
        } else if (!validFirstName) {
            missing = kFirstNameNeeded;
            SetTableText(body, kPetTable, 0x18, kDialogTexts);
        }
    }
    if (!tellWhy) return false;

    const TableText title(species == kEditorHuman ? kFamilyTable : kPetTable, species == kEditorHuman ? 0x10 : 0x16, kDialogTexts);
    ShowDialog(body, title.mString, 0);
    if (missing != kNoField) PointAt(missing, hasFirstName && !hasLastName ? kLastNameField : kFirstNameField);
    return false;
}

// Opens the panel where the Sim lacks something and has it show the place.
void cTSUISimEditor::PointAt(SimField missing, uint32_t nameField)
{
    const bool name = missing == kFirstNameNeeded || missing == kLastNameNeeded;
    mPanelTabs.Select(name ? kFirstPanelTab : kPersonalityTab, true, true);
    ifaces::cIGZWin *const panel = OpenPanel();
    if (!panel) return;
    if (name)
        if (const auto text = RequiredText(panel, nameField)) text->TakeFocus();
    if (Query<cITSUICASComponent>(panel))
        SendWindowMessage(panel, WindowMessage::kCommand, nTSUICAS::cTSUICASComponentPersonality::kShowPage, missing, 0);
}

// The window of the panel whose tab is selected, or null.
ifaces::cIGZWin *cTSUISimEditor::OpenPanel()
{
    const auto open = mPanels.find(mPanelTabs.GetSelected());
    return open == mPanels.end() ? nullptr : open->second.Get();
}

// ---- a saved look ----

void cTSUISimEditor::SavedLook::Restore(cTSUISimEditor *editor) const
{
    if (!mValid || !editor || !editor->GetEditedSim()) return;
    for (uint32_t i = 0; i < std::size(mPetBodyOptions); ++i) editor->SetPetBodyOption(i, &mPetBodyOptions[i], false);
    const uint32_t species = editor->GetSpecies();
    editor->SetCoatFlags(mCoatFlags, true);
    editor->SetCoatShapeMod(mCoatShape, true);
    editor->SetCoatLayers(mCoatLayers, true);

    if ((mSpecies == kEditorLargeDog && species == kEditorSmallDog) ||
        (mSpecies == kEditorSmallDog && species == kEditorLargeDog)) {
        const DogSize size = mSpecies == kEditorLargeDog ? DogSize::kLarge : DogSize::kSmall;
        OutfitNameVector names;
        ModifiersForOtherDogSize(size, mPsdNames, &names);
        editor->SetPsdNames(names);
        CollarsForOtherDogSize(size, mPaccNames, &names);
        editor->SetPaccNames(names, true);
        FurPiecesForOtherDogSize(size, mPbdNames, &names);
        editor->SetPbdNames(names, true);
    } else {
        editor->SetPsdNames(mPsdNames);
        editor->SetPaccNames(mPaccNames, true);
        editor->SetPbdNames(mPbdNames, true);
    }
    editor->SetAltEyeColor(&mAltEyeColor);
    editor->SetEyeColor(&mEyeColor);
    editor->SetAgeCode(mAge);
    editor->SetGenderCode(mGender);
    editor->SetSimFirstName(mFirstName.ToChar());
    editor->SetSimDescription(mDescription.ToChar());
}
