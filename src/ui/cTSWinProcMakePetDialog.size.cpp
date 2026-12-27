// The dialog that makes a pet (src/ui/cTSWinProcMakePetDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcMakePetDialog.h"

#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cIGZMessageTarget.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters.h"
#include "rz/cRZIniFile.h" // rzini::TrimBoth
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ui/cTSKissingPointsParts.h" // ShowMessage
#include "ui/cTSUIWinHandler.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidLotName

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMakePetDialog_vftable=??_7cTSWinProcMakePetDialog@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMakePetDialog_editor_vftable=??_7cTSWinProcMakePetDialog@@6BcTSUISimEditorBase@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMakePetDialog_dialog_vftable=??_7cTSWinProcMakePetDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMakePetDialog_objectdialog_vftable=??_7cTSWinProcMakePetDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMakePetDialog_face_vftable=??_7cTSWinProcMakePetDialog@@6B@")

using nTSUICAS::cITSUICASComponent;
using namespace pet_editor;

namespace {

constexpr uint32_t kRequiredTextClass = 0xecc9de13; // cTSWinProcRequiredText's

constexpr uint32_t kFemale = 0, kMale = 1; // the editor's gender codes

constexpr uint32_t kPetArgument = 0;         // of the target
constexpr uint32_t kEverythingChanged = ~0u; // what a panel is told

// The messages about the name.
constexpr uint32_t kTextGroup = 0x7f549c7f;
constexpr uint32_t kTextTable = 0x96;
constexpr uint32_t kNameTitle = 0x16;
constexpr uint32_t kNoNameText = 0x17;
constexpr uint32_t kBadNameText = 0x18;

} // namespace

cITSWinProcMakePetDialog *__cdecl cTSWinProcMakePetDialog::Create() { return new cTSWinProcMakePetDialog; }

cTSWinProcMakePetDialog::cTSWinProcMakePetDialog() : cTSWinProcSimEditorDialog(kFeatureBodyParts) {}
cTSWinProcMakePetDialog::~cTSWinProcMakePetDialog() noexcept = default;

bool cTSWinProcMakePetDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcMakePetDialog::kIid) return cTSWinProcSimEditorDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcMakePetDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcMakePetDialog::LoadOutfit()
{
    if (const int32_t id = GetNeighborId()) {
        CopySim(id);
    } else {
        SetSpecies(kEditorLargeDog);
        CreateSim(kEditorAdult, kMale);
    }
    return true;
}

// ---- the window ----

bool cTSWinProcMakePetDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcSimEditorDialog::OnGenMessage5(window, message)) return false;
    cRZAutoRefCount<cIGZWinProcHost> nameWindow;
    if (DialogWindow()->GetChildInterfaceRecursive(kNameWindow, cIGZWinProcHost::kIID, nameWindow.AsPPVoid())) {
        GZCOM()->GetClassObject(kRequiredTextClass, cITSWinProcRequiredText::kIid, mName.AsPPVoid());
        // A window is a message target too (slot 3); the interfaces we have for the two are not related.
        if (mName && nameWindow->SetWinProc(mName->AsWinProc()))
            mName->SetTarget(reinterpret_cast<cIGZMessageTarget *>(DialogWindow()));
    }
    OpenPanel(kBreedPanel);
    UpdateAllButtons();
    return true;
}

bool cTSWinProcMakePetDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mName = nullptr;
    return cTSWinProcSimEditorDialog::OnGenMessage6(window, message);
}

void cTSWinProcMakePetDialog::UpdateButtons(uint32_t which)
{
    using pet_dialogs::SetChildButtonOn;
    if (which & kSpeciesButtons) {
        const uint32_t species = GetSpecies();
        SetChildButtonOn(this, kSmallDogButton, species == kEditorSmallDog);
        SetChildButtonOn(this, kLargeDogButton, species == kEditorLargeDog);
        SetChildButtonOn(this, kCatButton, species == kEditorCat);
    }
    if (which & kAgeButtons) {
        const uint32_t age = GetAgeCode();
        SetChildButtonOn(this, kAdultButton, age == kEditorAdult);
        SetChildButtonOn(this, kElderButton, age == kEditorElder);
    }
    if (which & kGenderButtons) {
        const uint32_t gender = GetGenderCode();
        SetChildButtonOn(this, kFemaleButton, gender == kFemale);
        SetChildButtonOn(this, kMaleButton, gender == kMale);
    }
    if (which & kPanelButtons) ShowOpenPanel(this, kBreedPanel, kLastPanel, GetOpenPanelId());
}

// ---- the buttons ----

bool cTSWinProcMakePetDialog::OnCommandId(uint32_t id)
{
    switch (id) {
    case kFemaleButton: ChooseGender(kFemale); return true;
    case kMaleButton: ChooseGender(kMale); return true;
    case kAdultButton: ChooseAge(kEditorAdult); return true;
    case kElderButton: ChooseAge(kEditorElder); return true;
    case kSmallDogButton: ChooseSpecies(kEditorSmallDog); return true;
    case kLargeDogButton: ChooseSpecies(kEditorLargeDog); return true;
    case kCatButton: ChooseSpecies(kEditorCat); return true;
    }
    if (id < ButtonOfPanel(kBreedPanel) || id > ButtonOfPanel(kLastPanel))
        return cTSWinProcSimEditorDialog::OnCommandId(id);
    ChoosePanel(PanelOfButton(id));
    return true;
}

void cTSWinProcMakePetDialog::ChooseSpecies(uint32_t species)
{
    if (GetSpecies() == species) {
        UpdateButtons(kSpeciesButtons);
        return;
    }
    const cTSUIWaitCursor wait;
    const uint32_t age = GetAgeCode();
    const uint32_t gender = GetGenderCode();
    RemoveEditedSim();
    SetSpecies(species);
    CreateSim(age, gender);
    Refresh(true, true);
    if (cITSUICASComponent *const panel = mPanels.GetActive()) panel->NotifyPanels(kEverythingChanged);
    UpdateAllButtons();
}

void cTSWinProcMakePetDialog::ChooseAge(uint32_t age)
{
    if (GetAgeCode() == age) {
        UpdateButtons(kAgeButtons);
        return;
    }
    const cTSUIWaitCursor wait;
    SetAgeCode(age);
    Refresh(true, true);
    UpdateAllButtons();
}

void cTSWinProcMakePetDialog::ChooseGender(uint32_t gender)
{
    if (GetGenderCode() == gender) {
        UpdateButtons(kGenderButtons);
        return;
    }
    const cTSUIWaitCursor wait;
    SetGenderCode(gender);
    Refresh(true, true);
    UpdateAllButtons();
}

void cTSWinProcMakePetDialog::ChoosePanel(uint32_t id)
{
    if (GetOpenPanelId() == id) {
        UpdateButtons(kPanelButtons);
        return;
    }
    OpenPanel(id);
    UpdateAllButtons();
}

// ---- accepting and cancelling ----

bool cTSWinProcMakePetDialog::CheckName()
{
    if (!GetEditedSim() || !mName) return false;
    cRZString name;
    if (mName->HasText()) {
        mName->GetText(&name);
        rzini::TrimBoth(name);
    }
    if (!name.IsEmpty() && IsValidLotName(&name)) return true;
    const uint32_t text = name.IsEmpty() ? kNoNameText : kBadNameText;
    kissing_points::ShowMessage(kTextTable, text, kTextGroup, kTextTable, kNameTitle, kTextGroup);
    return false;
}

bool cTSWinProcMakePetDialog::OnCommandA()
{
    if (!CheckName()) return false;
    cTSObject *const target = GetTarget();
    SimEditorData *const pet = GetEditedSim();
    if (mName && target && pet && pet->mNeighbor) {
        const cTSUIWaitCursor wait;
        cRZString name;
        mName->GetText(&name);
        pet->SetFirstName(name.ToChar());
        SaveEditedSim();
        target->SetArgument(kPetArgument, pet->mNeighbor->GetId());
    }
    return cTSWinProcSimEditorDialog::OnCommandA();
}

bool cTSWinProcMakePetDialog::OnCommandB()
{
    const cTSUIWaitCursor wait;
    RemoveEditedSim();
    return cTSWinProcSimEditorDialog::OnCommandB();
}
