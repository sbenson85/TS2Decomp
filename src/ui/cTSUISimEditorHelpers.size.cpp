// cTSUISimEditor (ui/cTSUISimEditor.h): the Sim being edited, the family and the undo steps. The window's side is in
// cTSUISimEditorWindow.size.cpp. Built /O1 as the game's.
#include "ui/cTSUISimEditor.h"

#include "cas/AgeBits.h"
#include "cas/OutfitHelpers.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSCASSystem.h"
#include "cas/cTSSimOutfitData.h"
#include "game/vtable.h"
#include "gz/cGZDrawContextRenderToHardware.h" // ts2_rva_105f808
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/SimTuning.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSFamilyRelationship.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h" // TrimBoth
#include "rz/cRZMessage2Standard.h"
#include "simantics/TreeSim.h"
#include "misc/UtilitiesC.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalogResource.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSFamilyRelationship.h"
#include "ts/cTSFamilyRelationshipArray.h"
#include "ts/cTSGeneticsManager.h"
#include "ts/cTSLotInfo.h" // LookupObjectBconValue
#include "ts/cTSSimDNA.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ui/UINameText.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUISimEditorParts.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidLotName
#include "ui/cTSWinProcVanityDialogHelpers.h"

#include <bit>
#include <iterator>
#include <new>
#include <utility>

using namespace nTSCASCore;
using namespace sim_editor;

namespace {

// Person data fields (a neighbour's attributes).
constexpr int32_t kAspiration = 0x2e;
constexpr int32_t kFitnessBand = 0x51; // 1 from kFitThreshold on
constexpr int32_t kFitness = 0x52;
// bit 0: selectable, bit 1: not selectable after all, bit 2: hidden from the relationships
constexpr int32_t kSelectionFlags = 0x9e;
constexpr int16_t kFatThreshold = 0x1f5;
constexpr uint16_t kGrowUpAspiration = 0x40;
constexpr int32_t kTraitWords[] = {0xb6, 0xb7, 0xc9, 0xb8, 0xb9, 0xca}; // turn-ons and turn-offs
// What SaveFamily (0x5e6746 to 0x5e67e0) takes from the person on the lot: the preferences for either gender, the
// aspiration score and its unscaled value.
constexpr int32_t kFieldsOfPerson[] = {0x16, 0x17, 0xa0, 0xa2};

// Which skins are drawn at random: the ones to wear by default, or any that is not one Sim's own.
constexpr uint32_t kNotAtRandom = kOneSimsOwn | kHidden;

// What of the outfits for other ages stays when their clothes are cleared, and the parts of the whole look.
constexpr uint32_t kDressAspects = kAspectHair | kAspectAccessories | kAspectClothes | kAspectNakedOverlays;
constexpr uint32_t kEveryAspect = ~0u;

constexpr size_t kMostUndoSteps = 100;
constexpr uint32_t kLookChanges = kChangedLook | kChangedAge | kChangedGender | kChangedHairTone | kChangedSkinTone |
                                  kChangedEyeColor; // what only the body part system's snapshot brings back

// The object the lot's Create-a-Sim is run by has the prices of a family's Sims in its constants.
constexpr uint32_t kSimPriceObject = 0x8c9bef69, kSimPriceTable = 0x1009;
enum SimPrice : int32_t { kAdultPrice = 0, kTeenPrice = 1, kChildPrice = 2, kToddlerPrice = 3, kPetPrice = 4 };

// The tuning values a family's funds start from.
constexpr uint32_t kFamilyFunds = 0, kYoungAdultFunds = 1;
// CountMembers' flags.
constexpr uint32_t kCountPlayable = 1, kCountEveryone = 3;

// The game leaves for the neighbourhood: a global of the simulation, and a message with what to do.
constexpr int16_t kLeaveGlobal = 9;
constexpr uint32_t kLeaveMessage = 0xcbea26d7, kLeaveSaved = 0x3000;

constexpr uint32_t kPersonModelClass = 0xfa1c39f7;
constexpr uint32_t kTreeSimIid = 0x3ac12b12; // cITSTreeSim

constexpr const char *kMainTreeProperty = "CASTreeId_Main";
constexpr const char *kObjectProperty = "CASRunObjGUID";
constexpr const char *kYoungAdultObjectProperty = "YACASRunObjGUID";

// The property that says how the main tree is told of an event, or null.
const char *EventProperty(uint32_t event)
{
    using Editor = cTSUISimEditor;
    switch (event) {
    case Editor::kTopClothingChanged: return "CASParamConstant_TopClothingChanged";
    case Editor::kBottomClothingChanged: return "CASParamConstant_BottomClothingChanged";
    case Editor::kBodyClothingChanged: return "CASParamConstant_BodyClothingChanged";
    case Editor::kHairStyleChanged: return "CASParamConstant_HairStyleChanged";
    case Editor::kAgeChanged: return "CASParamConstant_AgeChanged";
    case Editor::kGenderChanged: return "CASParamConstant_GenderChanged";
    case Editor::kEditSim: return "CASParamConstant_EditSim";
    case Editor::kDoneEditSim: return "CASParamConstant_DoneEditSim";
    case Editor::kEditSimFace: return "CASParamConstant_EditSimFace";
    case Editor::kDoneEditSimFace: return "CASParamConstant_DoneEditSimFace";
    case Editor::kSaveFamily: return "CASParamConstant_SaveFamily";
    case Editor::kFamilyRelationshipsChanged: return "CASParamConstant_FamilyRelationshipsChanged";
    case Editor::kRotateSimClockwise: return "CASParamConstant_RotateSimClockwise";
    case Editor::kRotateSimCounterClockwise: return "CASParamConstant_RotateSimCounterClockwise";
    case Editor::kRotateSimStop: return "CASParamConstant_RotateSimStop";
    case Editor::kSimRotated: return "CASParamConstant_SimRotated";
    case Editor::kPersonalityChanged: return "CASParamConstant_PersonalityChanged";
    case Editor::kCreateBaby: return "CASParamConstant_CreateBaby";
    case Editor::kDoneCreateBaby: return "CASParamConstant_DoneCreateBaby";
    case Editor::kUsedHeadBin: return "CASParamConstant_UsedHeadBin";
    case Editor::kUsedSimBin: return "CASParamConstant_UsedSimBin";
    case Editor::kSimDeleted: return "CASParamConstant_SimDeleted";
    case Editor::kZodiacChanged: return "CASParamConstant_ZodiacChanged";
    case Editor::kCAPChangeCameraRequest: return "CASParamConstant_CAPChangeCameraRequest";
    case Editor::kJewelryChangeCameraRequest: return "CASParamConstant_JewelryChangeCameraRequest";
    default: return nullptr;
    }
}
// Whether an event is about the edited Sim, so that it has to be on the lot.
bool NeedsSim(uint32_t event)
{
    return EventProperty(event) && (event < cTSUISimEditor::kSaveFamily || event > cTSUISimEditor::kSimRotated);
}
} // namespace

// ---- a tab group's handlers ----

void cTSUITabGroup::SetHandlers(uint32_t id, cTSUIButtonHandler enter, cTSUIButtonHandler leave)
{
    mEnterHandlers[id] = enter;
    mLeaveHandlers[id] = leave;
}

// ---- a saved look ----

cTSUISimEditor::SavedLook::SavedLook() {}
cTSUISimEditor::SavedLook::~SavedLook() {}

void cTSUISimEditor::SavedLook::Capture(cTSUISimEditor *editor, uint32_t editNumber)
{
    mValid = false;
    if (!editor) return;
    const SimEditorData *const sim = editor->GetEditedSim();
    if (!sim) return;

    mSpecies = editor->GetSpecies();
    if (editor->mBody) {
        editor->mBody->CollectNamesValue0B(&mPbdNames);
        editor->mBody->CollectNamesValue5(&mPaccNames);
        editor->mBody->ExportModifierTexts(&mPsdNames);
    } else {
        mPsdNames = Names(*editor->GetPsdNames());
        mPbdNames = Names(*editor->GetPbdNames());
        mPaccNames = Names(*editor->GetPaccNames());
    }
    mFirstName.mString = sim->mFirstName.mString;
    mDescription.mString = sim->mDescription.mString;
    mAge = editor->GetAgeCode();
    mGender = editor->GetGenderCode();
    mEyeColor = *editor->GetEyeColor();
    mAltEyeColor = *editor->GetAltEyeColor();
    mCoatLayers = CoatLayerVector(*editor->GetCoatLayers());
    const CoatShapeMod *const shape = editor->GetCoatShapeMod();
    mCoatShape.mName.mString = shape->mName.mString;
    mCoatShape.mAmount = shape->mAmount;
    mCoatFlags = editor->GetCoatFlags();
    for (uint32_t i = 0; i < std::size(mPetBodyOptions); ++i) mPetBodyOptions[i] = *editor->GetPetBodyOption(i);
    mEditNumber = editNumber;
    mValid = true;
}

// ---- the family's Sims ----

SimEditorData *cTSUISimEditor::GetEditedSim()
{
    const auto selected = mSims.find(mSelectedSim);
    return selected == mSims.end() ? nullptr : &selected->second;
}

// At the University there are only young adults, and pets of any age.
uint32_t cTSUISimEditor::GetAgeCount()
{
    return mMode == kYoungAdultMode && GetSpecies() == kEditorHuman ? 1 : cTSUISimEditorBase::GetAgeCount();
}
uint32_t cTSUISimEditor::GetAgeAt(uint32_t index)
{
    return mMode == kYoungAdultMode && GetSpecies() == kEditorHuman ? kEditorYoungAdult : cTSUISimEditorBase::GetAgeAt(index);
}

// The new Sim's data is made empty and then given its neighbour; the game has a constructor for that, 0x752d44.
int32_t cTSUISimEditor::CreateSim(uint32_t age, uint32_t gender)
{
    const int32_t neighborId = cTSUISimEditorBase::CreateSim(age, gender);
    cITSGlobals *const globals = TSGlobals();
    const cRZAutoRefCount<cITSNeighbor> neighbor(
        reinterpret_cast<cITSNeighbor *>(globals->GetNeighborManager()->GetNeighbor(neighborId, true)));
    neighbor->SetAttribute(kAspiration, 0);
    As<cITSFamilyManager>(globals->GetFamilyManager())->AddNeighborToFamily(neighbor.Get(), mFamily.Get(), nullptr);
    auto *const character = static_cast<ifaces::cITSObjectSelector *>(neighbor->GetPersonData());
    mSelectedSim = character->GetGUID();

    SimEditorData made; // DEVIATION(init): the game's constructor leaves the category unset
    made.SetNeighbor(neighbor.Get());
    SimEditorData &sim = mSims[mSelectedSim];
    sim = std::move(made);
    MarkChanged(kChangedEverything);
    NotifyChanges(false);

    // The Sim comes onto the lot.
    ifaces::GscObjectTable *const objects = globals->GetObjectTable();
    objects->CreateObject(character, 0, 0, 0);
    sim.mPerson = static_cast<ifaces::cITSPerson *>(objects->FindObjectByHandle(sim.mSimId));
    if (sim.mPerson) {
        sim.mPerson->SetPersonData(kSelectionFlags, 1, kPersonDataFlag);
        sim.mNeighbor->SetAttribute(kSelectionFlags, 1);
        sim.mPerson->GetSimObject()->FindModelInterface(kPersonModelClass, nTSSG::cIPerson::kIid, sim.mModel.AsPPVoid());
    }
    SelectSim(mSelectedSim);
    MarkChanged(kChangedEverything);
    PushUndoStep(GetEditedSim(), kChangedEverything);
    return neighborId;
}

void cTSUISimEditor::RemoveSim(int32_t id)
{
    cITSGlobals *const globals = TSGlobals();
    const auto found = mSims.find(id);
    if (found == mSims.end()) return;
    ForgetHistory(&found->second);

    const cRZAutoRefCount<cITSNeighbor> neighbor(found->second.mNeighbor);
    const cRZAutoRefCount<ifaces::cITSPerson> person(found->second.mPerson); // until the Sim is gone
    const uint16_t neighborId = neighbor->GetId();
    mBody->ClearStacks();
    As<cITSFamilyManager>(globals->GetFamilyManager())->RemoveNeighborFromFamily(neighbor.Get(), mFamily.Get());
    if (const cRZAutoRefCount<cITSFamilyRelationshipArray> relationships(Relationships()); relationships) {
        for (const auto &[otherId, other] : mSims)
            if (static_cast<int32_t>(other.mSimId) != id) relationships->Unrelate(neighborId, other.mNeighbor->GetId());
        relationships->RemoveRelationship(neighborId);
    }
    GeneticsManager()->RemoveDNA(neighborId);
    ForgetRelationships(id);
    mSims.erase(found);
    mRemovedNeighbors.push_back(neighbor);
}

void cTSUISimEditor::SaveEditedSim()
{
    cTSUISimEditorBase::SaveEditedSim();
    const auto history = mHistories.find(mSelectedSim);
    if (history == mHistories.end() || !mEditsMadeSim || history->second.mUndo.empty()) return;
    // A Sim that has grown up, or is another kind of adult now, has no longer the family it had.
    const SimEditorData &before = history->second.mUndo.back();
    if (before.mSimId != mSelectedSim) return;
    const uint32_t age = GetAgeCode();
    if (before.mAge == age) return;
    const bool wasMinor = before.mAge <= kEditorTeen;
    const bool wasAdult = before.mAge == kEditorAdult || before.mAge == kEditorYoungAdult || before.mAge == kEditorElder;
    if (wasAdult || (wasMinor && age > kEditorTeen)) ForgetRelationships(mSelectedSim);
}

// ---- undo steps ----

void cTSUISimEditor::ForgetUndoSteps() { ForgetHistory(GetEditedSim()); }

bool cTSUISimEditor::RecordUndoStep(uint32_t changes)
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim) return false;
    PushUndoStep(sim, changes);
    const auto history = mHistories.find(sim->mSimId);
    if (history != mHistories.end()) history->second.mRedo.clear();
    return true;
}

bool cTSUISimEditor::Undo(uint32_t keepForRedo, uint32_t apply, uint32_t changes)
{
    SimEditorData *const sim = GetEditedSim();
    if (CountUndoSteps(sim) == 0) return false;
    if (static_cast<uint8_t>(keepForRedo)) {
        History &history = mHistories.find(sim->mSimId)->second;
        history.mRedo.push_front(history.mUndo.front());
    }
    PopUndoStep(sim, static_cast<uint8_t>(apply) != 0, changes);
    return true;
}

bool cTSUISimEditor::Redo()
{
    SimEditorData *const sim = GetEditedSim();
    if (CountRedoSteps(sim) == 0) return false;
    History &history = mHistories.find(sim->mSimId)->second;
    history.mUndo.splice(history.mUndo.begin(), history.mRedo, history.mRedo.begin());
    const SimEditorData step(history.mUndo.front());
    MarkChanged(step.mChanges);
    if (GetChanges() & kChangedCategory) MarkChanged(kChangedShownOutfit);
    CopySimState(&step, sim);
    ShowStep(step);
    return true;
}

uint32_t cTSUISimEditor::NextEditNumber() { return 0x10000 + static_cast<uint16_t>(mEditCount++); }

uint32_t cTSUISimEditor::CountUndoSteps(const SimEditorData *sim)
{
    if (!sim) return 0;
    const auto history = mHistories.find(sim->mSimId);
    return history == mHistories.end() ? 0 : history->second.mUndo.size();
}

uint32_t cTSUISimEditor::CountRedoSteps(const SimEditorData *sim)
{
    if (!sim) return 0;
    const auto history = mHistories.find(sim->mSimId);
    return history == mHistories.end() ? 0 : history->second.mRedo.size();
}

void cTSUISimEditor::ForgetHistory(const SimEditorData *sim)
{
    if (!sim) return;
    const auto history = mHistories.find(sim->mSimId);
    if (history == mHistories.end()) return;
    history->second.mUndo.clear();
    history->second.mRedo.clear();
}

void cTSUISimEditor::CopySimState(const SimEditorData *source, SimEditorData *target)
{
    if (source && target) target->CopyStateFrom(*source, target == GetEditedSim());
}

void cTSUISimEditor::PushUndoStep(SimEditorData *sim, int32_t changes)
{
    if (!sim) return;
    std::list<SimEditorData> &undo = mHistories[sim->mSimId].mUndo;
    if (undo.size() > kMostUndoSteps) {
        // The oldest goes, but for a Sim that was in the family before: that one is what cancelling the edit goes back to.
        undo.erase(std::prev(undo.end(), mEditsMadeSim ? 2 : 1));
    }

    SimEditorData now(*sim);
    SimEditorData step;
    step.mChanges = changes;
    for (int32_t field = 0; field < static_cast<int32_t>(cTSNeighbor::kAttributeCount); ++field)
        now.mPersonData[field] = step.mPersonData[field] = sim->mNeighbor->GetAttribute(field);
    CopySimState(&now, &step);
    step.mPersonDataId = NextEditNumber();
    mBody->SaveSnapshot(step.mPersonDataId);
    undo.push_front(step);
}

void cTSUISimEditor::PopUndoStep(SimEditorData *sim, bool apply, int32_t changes)
{
    if (!sim) return;
    const auto history = mHistories.find(sim->mSimId);
    if (history == mHistories.end()) return;
    std::list<SimEditorData> &undo = history->second.mUndo;
    if (undo.empty()) return;

    MarkChanged(undo.front().mChanges);
    undo.pop_front();
    if (undo.empty()) return;

    const SimEditorData step(undo.front());
    CopySimState(&step, sim);
    if (!apply) return;
    MarkChanged(changes);
    if (GetChanges() & kChangedCategory) MarkChanged(kChangedShownOutfit);
    ShowStep(step);
}

// Shows the edited Sim, which has become what the step says, with the changes that are marked.
void cTSUISimEditor::ShowStep(const SimEditorData &step)
{
    SetSimFirstName(step.mFirstName.ToChar());
    SetSimLastName(step.mLastName.ToChar());
    SetSimDescription(step.mDescription.ToChar());

    const int32_t shown = GetChanges();
    if (GetChanges() & kLookChanges) {
        mBody->RestoreSnapshot(step.mPersonDataId);
        Refresh(true, true);
    } else {
        DressModel();
    }
    ClearChanged();
    MarkChanged(shown);
    NotifyChanges(true);
    ClearChanged();
}

bool cTSUISimEditor::RecordNameChanges()
{
    const SimEditorData *const sim = GetEditedSim();
    if (mShowsFamily || !sim) return false;
    const auto history = mHistories.find(sim->mSimId);
    if (history == mHistories.end() || history->second.mUndo.empty()) return false;

    const SimEditorData &step = history->second.mUndo.front();
    const bool same = sim->mFirstName.IsEqual(step.mFirstName, true) &&
                      (mMode != kYoungAdultMode || sim->mLastName.IsEqual(step.mLastName, true)) &&
                      sim->mDescription.IsEqual(step.mDescription, true);
    return !same && RecordUndoStep(kChangedPersonData);
}

// ---- the edited Sim ----

uint16_t cTSUISimEditor::GetShownFitness() { return GetShownSim()->mNeighbor->GetAttribute(kFitness); }

uint32_t cTSUISimEditor::GetHumanGenderCode() { return GetSpecies() == kEditorHuman ? GetGenderCode() : 0; }

int32_t __cdecl cTSUISimEditor::CategoryIndex(int32_t category)
{
    switch (category) {
    case 0x1: return 0;
    case 0x2: return 9;
    case 0x4: return 10;
    case kCategorySwimwear: return 2;
    case kCategorySleepwear: return 5;
    case kCategoryFormal: return 4;
    case kCategoryUnderwear: return 11;
    case kCategorySkinTone: return 1;
    case kCategoryMaternity: return 8;
    case kCategoryAthletic: return 3;
    case kCategoryTryOn: return 6;
    case kCategoryOuterwear: return 13;
    default: return -1;
    }
}

const cRZString &cTSUISimEditor::LastNameOf(const SimEditorData &sim) const
{
    return mMode == kYoungAdultMode ? sim.mLastName : mFamilyName;
}

void cTSUISimEditor::SetSimDescription(const char *text)
{
    SimEditorData *const sim = GetEditedSim();
    if (!sim || !text) return;
    sim->mDescription.mString = text;
    const cRZString description(text);
    CatalogOf(*sim)->SetDescription(&description);
}

void cTSUISimEditor::SetSimFirstName(const char *name)
{
    if (!name) return;
    SimEditorData *const sim = GetEditedSim();
    if (!sim) return;
    sim->SetFirstName(name);
    const cRZString lastName(LastNameOf(*sim));
    CatalogOf(*sim)->SetFamilyName(&lastName);
    ShowSimName(*sim, lastName, GetSpecies() != kEditorHuman);
}

void cTSUISimEditor::SetSimLastName(const char *name)
{
    if (mMode != kYoungAdultMode || !name) return;
    SimEditorData *const sim = GetEditedSim();
    if (!sim) return;
    sim->SetLastName(name);
    cITSCatalogResource *const catalog = CatalogOf(*sim);
    catalog->SetName(&sim->mFirstName);
    catalog->SetFamilyName(&sim->mLastName);
    ShowSimName(*sim, sim->mLastName, GetSpecies() != kEditorHuman);
}

void cTSUISimEditor::SetFitness(int16_t fitness)
{
    SimEditorData *const sim = GetEditedSim();
    if (static_cast<int16_t>(sim->mNeighbor->GetAttribute(kFitness)) == fitness) return;
    const bool fat = fitness > kFatThreshold;
    sim->mNeighbor->SetAttribute(kFitness, fitness);
    sim->mNeighbor->SetAttribute(kFitnessBand, fat);
    for (uint32_t age = 0; age < GetAgeCount(); ++age)
        for (uint32_t gender = 0; gender < GetGenderCount(); ++gender)
            sim->OutfitFor(GetAgeAt(age), GetGenderAt(gender), true)->SetFitness(fat ? kFitnessFat : 0);
    sim->mOutfit->SetFitness(fat ? kFitnessFat : 0);
    MarkChanged(kChangedPersonData | kChangedSkinTone);
}

void cTSUISimEditor::NotifyChanges(bool keepLook)
{
    if (!keepLook) RandomizeSim(kRandomEverything & ~kRandomFace);
    NotifyComponentChange(GetChanges());
}

void cTSUISimEditor::RandomizeSim(uint32_t parts)
{
    const uint32_t age = GetAgeCode();
    SimEditorData *const sim = GetEditedSim();
    Outfit *const outfit = sim->mOutfit.Get();

    if (parts == kRandomEverything) {
        if (nTSGenetics::cITSGeneticsManager *const genetics = GeneticsManager()) {
            genetics->RandomizePersonality(sim->mNeighbor->GetId());
            sim->mNeighbor->SetAttribute(kAspiration, 0);
        }
    }
    if (parts & kRandomSkinTone) RandomizeSkinTone(sim);
    if (parts & kRandomHairTone) RandomizeHairTone(sim, age);
    if (parts & (kRandomHair | kRandomClothes)) MatchAgeOutfits(true, parts);
    if (parts & kRandomFace) {
        outfit->SetValidParts(~kAspectFace);
        outfit->RandomizeMissing(kAnySkinFlags, kNotAtRandom);
    }
    if (parts & kRandomEyeColor) SetEyeColor(outfit->GetEyeColor());
    QueueEvent(kAgeChanged, 0);
    ClearChanged();
}

void cTSUISimEditor::RandomizeSkinTone(SimEditorData *sim)
{
    Outfit *const outfit = sim->mOutfit.Get();
    outfit->SetValidParts(~kAspectSkinTone);
    outfit->RandomizeMissing(kAnySkinFlags, kNotAtRandom);
    outfit->SetValidParts(kEveryAspect);

    SetSkinToneGenes(*sim, *outfit->GetSkinTone());
    SetFitness(kThinFitness);
}

void cTSUISimEditor::RandomizeHairTone(SimEditorData *sim, uint32_t age)
{
    // As an adult's, so that an elder is not grey in its genes.
    Outfit *const outfit = sim->mOutfit.Get();
    outfit->SetValidParts(~kAspectHairTone);
    outfit->SetAges(kAgeAdult);
    outfit->RandomizeMissing(kAnySkinFlags, kNotAtRandom);
    outfit->SetAges(PartKindBit(age));
    outfit->SetValidParts(kEveryAspect);

    const Key tone = *outfit->GetHairTone();
    SetGene(*sim, nTSGenetics::kHairToneGene, tone);
    outfit->SetHairTone(HairToneAt(GetAgeCode(), GetGenderCode(), tone));
}

void cTSUISimEditor::MatchAgeOutfits(bool onlySome, uint32_t parts)
{
    SimEditorData *const sim = GetEditedSim();
    uint32_t kept = ~kAspectNakedOverlays;
    if (onlySome) {
        if (parts & kRandomHair) kept &= ~kAspectHair;
        if (parts & kRandomClothes) kept &= ~kAspectClothes;
    }

    for (uint32_t i = 0; i < GetAgeCount(); ++i) {
        const uint32_t age = GetAgeAt(i);
        for (uint32_t j = 0; j < GetGenderCount(); ++j) {
            const uint32_t gender = GetGenderAt(j);
            Outfit *const outfit = sim->OutfitFor(age, gender, true);
            const cGZPersistResourceKey hairTone = HairToneAt(age, gender, *sim->mOutfit->GetHairTone());
            outfit->SetSpecies(AgeIndexBit(GetSpecies()));
            outfit->SetAges(PartKindBit(age));
            outfit->SetGenders(gender == 1 ? 1 : 2);
            outfit->SetHairTone(hairTone);
            outfit->SetEyeColor(*GetEyeColor());
            outfit->SetSkinTone(*GetSkinTone());

            outfit->SetValidParts(kept);
            outfit->RandomizeMissing(kUseByDefault, 0);
            outfit->SetValidParts(kept);
            outfit->RandomizeMissing(kAnySkinFlags, kNotAtRandom);
            outfit->SetValidParts(kDressAspects);
            outfit->ClearCategory(kBareCategories);
        }
    }

    if (GetSpecies() != kEditorHuman || (onlySome && !(parts & kRandomHair))) return;
    // The hair of the everyday outfits is worn in every category, for either gender.
    const uint32_t gender = GetGenderCode();
    const uint32_t otherGender = gender == 0;
    const ResourceKeyVector *hair =
        sim->OutfitFor(GetAgeCode(), gender, true)->FindPartKeys(kPartHair, kCategoryCasual1);
    if (hair && !hair->empty()) SetHairKey(&hair->front(), kEveryCategoryIndex);
    hair = sim->OutfitFor(GetAgeCode(), otherGender, true)->FindPartKeys(kPartHair, kCategoryCasual1);
    if (hair && !hair->empty()) sim->SetHairKey(kEveryCategoryIndex, &hair->front(), PartSubKindCode(otherGender));
}

// ---- the family ----

void cTSUISimEditor::OnRelationshipsChanged(uint32_t) { QueueEvent(kFamilyRelationshipsChanged, 0); }

void cTSUISimEditor::ForgetRelationships(int32_t simId)
{
    cITSFamilyRelationshipArray *const relationships = Relationships();
    const auto found = mSims.find(simId);
    if (!relationships || found == mSims.end()) return;

    const uint16_t id = found->second.mNeighbor->GetId();
    if (ifaces::cITSFamilyRelationship *const own = relationships->GetRelationship(id)) {
        for (const auto &[otherId, sim] : mSims) {
            const uint16_t other = sim.mNeighbor->GetId();
            if (ifaces::cITSFamilyRelationship *const theirs = relationships->GetRelationship(other)) {
                own->RemoveSim(other);
                theirs->RemoveSim(id);
            }
        }
    }
    QueueEvent(kFamilyRelationshipsChanged, 0);
}

int32_t cTSUISimEditor::LeaveFamily(bool save)
{
    ServiceQueryHolder windows;
    windows.QueryWithIdsA();
    static_cast<ifaces::cIGZWinMgr *>(windows.mObject)->SetDesignHeight(ts2_rva_105f808);
    windows.ReleaseObject();

    cITSGlobals *const globals = TSGlobals();
    if (!globals || !mFamily || !globals->GetFamilyManager() || !globals->GetSimulator() || !globals->GetObjectTable())
        return -1;

    int32_t familyId = -1;
    mFamily->SetHomeLot(0);
    if (save) {
        familyId = static_cast<int32_t>(mFamily->GetFamilyId());
        SaveFamily();
    } else {
        std::list<int32_t> simIds; // RemoveSim changes the family's list
        for (const auto &[id, sim] : mSims) simIds.push_back(sim.mSimId);
        for (const int32_t id : simIds) RemoveSim(id);
        As<cITSFamilyManager>(globals->GetFamilyManager())->RemoveFamily(mFamily.Get());
    }
    static_cast<cITSSimulator *>(globals->GetSimulator())->SetGlobal(kLeaveGlobal, 0);

    cRZAutoRefCount<cIGZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kLeaveMessage);
    message->SetData1(save ? kLeaveSaved : 0);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
    mFamily = nullptr;
    return familyId;
}

void cTSUISimEditor::SaveFamily()
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetFamilyManager() || !mFamily) return;

    mFamily->SetName(&mFamilyName);
    if (auto *const field = static_cast<ifaces::cIGZWin *>(GetChildWindowFromIDRecursive(kFamilyDescriptionField))) {
        cRZString description(*static_cast<const cIGZString *>(field->GetCaption()));
        rzini::TrimBoth(description);
        mFamily->SetDescription(&description);
    }

    uint32_t funds = 0;
    auto *const sims = static_cast<ifaces::SimServiceC *>(GetCachedSingletonC());
    if (ifaces::SimTuning *const tuning = sims ? sims->GetTuning() : nullptr) {
        if (mMode == kYoungAdultMode) {
            tuning->GetValue(kYoungAdultFunds, &funds);
            funds *= mFamily->CountMembers(kCountEveryone);
        } else {
            tuning->GetValue(kFamilyFunds, &funds);
        }
    }
    if (mFamily->CountMembers(kCountPlayable) != 0) {
        SetFamilyFunds(funds);
    } else {
        mFamily->SetFunds(0);
        mFamily->SetField70(0);
    }

    for (const auto &[id, sim] : mSims) {
        for (const int32_t field : kFieldsOfPerson)
            sim.mNeighbor->SetAttribute(field, sim.mPerson->GetPersonData(field, kPersonDataFlag));
        if (sim.mAge == kEditorBaby || sim.mAge == kEditorToddler || sim.mAge == kEditorChild) {
            sim.mNeighbor->SetAttribute(kAspiration, kGrowUpAspiration);
            for (const int32_t field : kTraitWords) sim.mNeighbor->SetAttribute(field, 0);
        }
    }
    mCAS->SetEditedSim(mFamily.Get());
    mFamily = nullptr;
}

void cTSUISimEditor::SetFamilyFunds(int32_t base)
{
    int16_t adult = 0, teen = 0, child = 0, toddler = 0, pet = 0;
    LookupObjectBconValue(kSimPriceObject, kSimPriceTable, kAdultPrice, &adult);
    LookupObjectBconValue(kSimPriceObject, kSimPriceTable, kTeenPrice, &teen);
    LookupObjectBconValue(kSimPriceObject, kSimPriceTable, kChildPrice, &child);
    LookupObjectBconValue(kSimPriceObject, kSimPriceTable, kToddlerPrice, &toddler);
    LookupObjectBconValue(kSimPriceObject, kSimPriceTable, kPetPrice, &pet);

    int32_t extra = 0;
    if (mMode != kYoungAdultMode) {
        extra = -adult; // the base is one adult's
        for (auto &[id, sim] : mSims) {
            uint32_t species = kEditorHuman;
            sim.GetSpecies(&species);
            if (species != kEditorHuman) {
                extra += pet;
                continue;
            }
            switch (sim.mAge) {
            case kEditorToddler: extra += toddler; break;
            case kEditorChild: extra += child; break;
            case kEditorTeen: extra += teen; break;
            case kEditorAdult:
            case kEditorElder: extra += adult; break;
            default: break;
            }
        }
    }
    mFamily->SetFunds(base + extra);
    mFamily->SetField70(base + extra);
}

// ---- the lot ----

// Of events that undo each other's effect the last one counts: the ones it makes needless leave the queue.
bool cTSUISimEditor::QueueEvent(uint32_t event, uint32_t value)
{
    const auto dropFirst = [this](uint32_t dropped) {
        for (auto queued = mEvents.begin(); queued != mEvents.end(); ++queued) {
            if (queued->mEvent != dropped) continue;
            mEvents.erase(queued);
            return;
        }
    };
    switch (event) {
    case kAgeChanged: dropFirst(kAgeChanged); break;
    case kEditSim: mEvents.clear(); break;
    case kEditSimFace: dropFirst(kDoneEditSimFace); break;
    case kUsedSimBin: dropFirst(kUsedSimBin); break;
    case kSimDeleted: dropFirst(kDoneEditSim); break;
    default: break;
    }

    const SimEditorData *const sim = GetEditedSim();
    int32_t objectId = 0;
    if (sim && sim->mPerson) objectId = static_cast<int16_t>(sim->mPerson->GetSimObject()->GetObjectId());
    mEvents.push_back({event, static_cast<uint32_t>(objectId), static_cast<uint16_t>(value)});
    return true;
}

bool cTSUISimEditor::RunNextEvent()
{
    if (mEvents.empty()) return true;
    const QueuedEvent next = mEvents.front();
    mEvents.pop_front();
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();

    const uint16_t tree = static_cast<uint16_t>(mProperties.GetInt(kMainTreeProperty));
    uint16_t constant = 0;
    if (const char *const property = EventProperty(next.mEvent))
        constant = static_cast<uint16_t>(mProperties.GetInt(property));
    if (NeedsSim(next.mEvent) && next.mObjectId == 0) return false;

    const char *const objectProperty = mMode == kYoungAdultMode ? kYoungAdultObjectProperty : kObjectProperty;
    const uint32_t guid = mProperties.GetNumber(objectProperty, true);
    if (tree == 0) return true;

    bool done = true;
    uint16_t args[4] = {constant, static_cast<uint16_t>(next.mObjectId), next.mValue, 0};
    if (ifaces::cTSObject *const object = guid != 0 ? objects->FindObjectWithGuid(guid) : nullptr) {
        cRZAutoRefCount<cITSTreeSim> trees;
        if (object->QueryInterface(kTreeSimIid, trees.AsPPVoid())) {
            const uint32_t objectId = object->GetObjectId();
            auto *const owner = As<ifaces::TreeOwner>(object->GetObjectInfo()->GetStringOwner());
            done = trees->CallTree(owner, objectId, tree, objectId, 0, args, 0, 0) != 0;
        }
    }
    if (next.mEvent == kSimDeleted) objects->DeleteObjectDeferred(next.mObjectId, true);
    return done;
}

void __fastcall cTSUITabGroupAdapters::SetHandlers(Self *self, void *, uint32_t id, cTSUIButtonHandler enter,
                                                   cTSUIButtonHandler leave)
{
    self->SetHandlers(id, enter, leave);
}
