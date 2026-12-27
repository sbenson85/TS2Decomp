// Differential tests for the dialog that adopts a pet (lane 261226o; src/ui/cTSWinProcAdoptPetDialog.h). The world, how the
// sides are run and what is compared: tests/ui_clothing_dialogs_fx.h, tests/ui_pet_dialog_scene_fx.h. Its grids, its list
// and its traits run for real, each side's own (their tests: tests/ui_winproc_pet_widgets.cpp, tests/ui_winproc_pet_grids.cpp,
// tests/ui_winproc_pet_learned_grid.cpp); what a pet is worth is stood in for (0x54a1c0, tested with the widgets).
//
// Narrowings (what the original does that is not compared):
//  - Getters, calls without an effect, are not compared: neither their number nor their order.
// Preconditions (what the original reads through unchecked; the last addresses are the instructions):
//  - 0x6fb8a1 (OnGenMessage5): the class of the name field's procedure can be made, 0x6fb9cd.
//  - 0x6fb439 (OnPetSelected): the grid, 0x6fb446.
//
// Bool arguments are 0 or 1, as the callers pass them.

#include "ui_pet_dialog_scene_fx.h"

#include "ui/NeighborCatalog.h"
#include "ui/cITSWinProcRequiredText.h"
#include "ui/cTSWinProcAdoptPetDialog.h"
#include "ui/cTSWinProcRequiredText.h"

namespace clothing_test {
namespace {

using Adopt = cTSWinProcAdoptPetDialog;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcAdoptPetDialog+0", Adopt::kOriginalVTable, &Adopt::OwnVTable},
    {"cTSWinProcAdoptPetDialog+c", Adopt::kOriginalObjectDialogVTable, &Adopt::OwnObjectDialogVTable},
    {"cTSWinProcAdoptPetDialog+20", Adopt::kOriginalFaceVTable, &Adopt::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using A = cTSWinProcAdoptPetDialogAdapters;
const Entry kConstructor{0x6fb070, 0, -1, &cTSWinProcAdoptPetDialog_Constructor},
    kQuery{0x6fb4bb, 0, 0, Code(&A::QueryInterface)}, kDelete{0x6fb1e6, 0, 5, Code(&A::DeletingDestructor)},
    kMessage{0x6fb208, 0, 3, Code(&A::DoWinProcMessage)}, kComes{0x6fb8a1, 0, 6, Code(&A::OnGenMessage5)},
    kCommand{0x6fba9b, 0, 13, Code(&A::OnCommand)}, kScript{0x6fb290, 0, 25, Code(&A::GetScriptInstance)},
    kCommandId{0x6fb3c1, 0, 26, Code(&A::OnCommandId)}, kAccept{0x6fb405, 0, 27, Code(&A::OnCommandA)},
    kFill{0x6fb462, 0, 30, Code(&A::FillDialog)}, kButtonOf{0x6fb270, 0, -1, Code(&A::ButtonOfSpecies)},
    kSelectedPet{0x6fb27c, 0, -1, Code(&A::GetSelectedPet)}, kReadPets{0x6fb296, 0, -1, Code(&A::ReadPets)},
    kFirstSpecies{0x6fb398, 0, -1, Code(&A::ChooseFirstSpecies)}, kPetSelected{0x6fb439, 0, -1, Code(&A::OnPetSelected)},
    kRename{0x6fb508, 0, -1, Code(&A::RenameSelectedPet)}, kShowSpecies{0x6fb5b3, 0, -1, Code(&A::ShowSpecies)},
    kShowPage{0x6fb5df, 0, -1, Code(&A::ShowPage)}, kButtons{0x6fb659, 0, -1, Code(&A::UpdateButtons)},
    kRefreshGrid{0x6fb6e3, 0, -1, Code(&A::RefreshGrid)}, kAcceptButton{0x6fb71c, 0, -1, Code(&A::UpdateAcceptButton)},
    kShowPet{0x6fb7a9, 0, -1, Code(&A::ShowSelectedPet)};

int32_t __cdecl StandPetValue(cITSNeighbor *pet)
{
    Log("GetPetValue(" + Tag(pet) + ")");
    return pet != nullptr ? 340 : 0;
}
struct AdoptStands : PetStands {
    shape::StandIn value{0x54a1c0, &GetPetValue, &StandPetValue};
};

// fakes: cITSWinProcRequiredText
struct NameEditThing : Thing {
    std::string text;
    bool isHint = false;
    NameEditThing() : Thing("nameEdit")
    {
        using R = cITSWinProcRequiredText;
        faces[R::kIid] = this;
        Do(SlotOf(&R::GetText), 1, [this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar(text.c_str());
            return 1u;
        });
        Do(SlotOf(&R::SetText), 1, [this](const uint32_t *a) {
            text = reinterpret_cast<const cIGZString *>(a[0])->ToChar();
            Log("nameEdit.SetText(" + text + ")");
            return 1u;
        });
        Get(&R::HasText, [this] { return uint32_t(!text.empty() && !isHint); });
        Spy(&R::SetTarget, "SetTarget");
        Get(&R::AsWinProc, [this] { return U(get()); });
    }
};

struct AdoptScene : DialogScene<Adopt> {
    NameEditThing *nameEdit;
    GenThing *petWindow, *behaviorWindow, *nameWindow;
    std::vector<NeighborThing *> animals; // 7 to 12
    AdoptScene(difftest::Context &context, int whichSide, bool directRoute)
        : DialogScene(context, whichSide, directRoute, kConstructor, kDelete)
    {
        BindTo(&boundObject, &target);
        array = {11, 7, 20, 9, 8, 12, 10}; // 20 is nobody
        const InFake inFake;
        nameEdit = &New<NameEditThing>();
        products[cTSWinProcRequiredText::kClassId] = {nameEdit};
        petWindow = &NewGen("petWindow", Adopt::kPetGrid);
        behaviorWindow = &NewGen("behaviorWindow", Adopt::kBehaviorsPageWindow);
        nameWindow = &NewGen("nameWindow", Adopt::kNameEdit);
        NewWindow("price", Adopt::kPriceText, window).caption.FromChar("[%s]");
        for (uint32_t i = 0; i < 6; ++i) NewWindow("trait" + N(i), Adopt::kFirstTrait + i, window);
        NewWindow("nothing", Adopt::kBehaviorsList + 1, window).caption.FromChar("<%s>");
        pets.NewListBox("list", Adopt::kBehaviorsList + 2, window);
        for (uint32_t id = Adopt::kLargeDogsButton; id <= Adopt::kCommandsPageButton; ++id) {
            ButtonThing &button = NewButton("button" + Hex(id), id, window);
            window.parts[{id, cIGZWinBtn::kIID}] = &button;
        }
        const uint16_t species[] = {3, 3, 0, 1, 1, 4}; // a human, and none of the three
        for (uint16_t i = 0; i < 6; ++i) {
            animals.push_back(&pets.New(uint16_t(7 + i), "pet" + N(7 + i)));
            animals[i]->attributes[cTSNeighbor::kSpeciesAttribute] = species[i];
            animals[i]->attributes[cTSUITraitsCtrl::kTraitsAttribute] = uint16_t(0x155 << (i & 1));
            animals[i]->learned.behaviors.push_back(&pets.NewBehavior("trick" + N(i), 0x50u + i));
        }
        target.Spy(&cITSObject::SetArgument, "SetArgument");
    }
    GenThing &NewGen(const std::string &name, uint32_t id)
    {
        GenThing &made = New<GenThing>(name, id);
        Know(made.window);
        window.parts[{id, cIGZWinGen::kIID}] = &made;
        return made;
    }
    std::string Fields() override
    {
        std::string text = DialogText() + " price " + RefText(d->mPriceText) + " format " + d->mPriceFormat.ToChar() +
                           " name " + RefText(d->mNameEdit) + " grids " + N(static_cast<bool>(d->mPetGrid)) +
                           N(static_cast<bool>(d->mBehaviorGrid)) + " page " + N(d->mPage) + " species " + N(d->mSpecies);
        if (d->mPetGrid)
            for (const uint32_t id : d->mPetGrid->mSelectedIds) text += " selects " + N(id);
        if (d->mBehaviorGrid) text += " of " + Tag(d->mBehaviorGrid->mSim.mObject);
        for (uint32_t i = 0; i < Adopt::kSpeciesCount; ++i) {
            text += " kind " + N(d->mSelected[i]) + ":";
            for (const int32_t id : d->mPets[i]) text += " " + N(id);
        }
        return text;
    }
    void Press(uint32_t id) { Send("button", kCommand, 0, cTSWinProcBaseDialog::kCommandPickWindow, id); }
    void SelectInGrid(uint32_t id)
    {
        Counted([&] {
            d->mPetGrid->mSelectedIds.clear();
            d->mPetGrid->mSelectedIds.insert(id);
        });
    }
};

DIFF_TEST(PetDialogs_AdoptWindow, 0x6fb8a1)
{
    AdoptStands stands;
    Creates<Adopt>(ctx, 0x6fb22a, &Adopt::Create, 0x20);
    Both<AdoptScene>(ctx, "constructed", [](AdoptScene &s) {
        AskDialog(s, kQuery, kScript, cITSWinProcAdoptPetDialog::kIid, 0x20);
        for (const uint32_t species : {0u, 1u, 2u}) Log("button " + Hex(s.Call<uint32_t>(kButtonOf, species)));
        s.CallVoid("RefreshGrid", kRefreshGrid);
        s.CallVoid("UpdateAcceptButton", kAcceptButton);
        s.CallVoid("ShowSelectedPet", kShowPet);
        s.CallBool("RenameSelectedPet", kRename);
        WindowMessage message = Message(0);
        s.CallBool("no window", kComes, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 7; ++variant) {
        Both<AdoptScene>(ctx, "variant " + N(variant), [variant](AdoptScene &s) {
            if (variant == 1) s.window.parts.erase({Adopt::kPetGrid, cIGZWinGen::kIID});
            if (variant == 2) s.window.parts.erase({Adopt::kPriceText, ::cIGZWin::kIid});
            if (variant == 3) s.window.parts.erase({Adopt::kNameEdit, cIGZWinGen::kIID});
            if (variant == 4) s.window.parts.erase({Adopt::kBehaviorsPageWindow, cIGZWinGen::kIID});
            if (variant == 5) s.nameWindow->Spy(&cIGZWinGen::SetWinProc, "SetWinProc", 0u);
            if (variant == 6) s.window.parts.erase({Adopt::kBehaviorsList + 2, cITSWinListBox::kIid});
            s.Comes(kComes);
            s.Dump("came");
            if (variant == 0) Expect(s, Logged("nameEdit.SetTarget("), "the field tells the dialog");
            s.CallVoid("fill", kFill);
            s.Dump("filled");
        });
    }
    DestroyedByEither<AdoptScene, Adopt>(ctx, 0x6fb11b, &cTSWinProcAdoptPetDialog_Destructor, kDelete, [](AdoptScene &s) {
        s.Comes(kComes);
        s.CallVoid("fill", kFill);
    });
}

DIFF_TEST(PetDialogs_AdoptPets, 0x6fb296)
{
    AdoptStands stands;
    for (int variant = 0; variant < 7; ++variant) {
        Both<AdoptScene>(ctx, "variant " + N(variant), [variant](AdoptScene &s) {
            if (variant == 1) s.array = {8, 7};  // cats only
            if (variant == 2) s.array = {9, 12}; // none that is a pet
            if (variant == 3) s.hasArray = false;
            if (variant == 4) s.BindTo(nullptr, nullptr);
            if (variant == 5) s.pets.hasManager = false;
            if (variant == 6) s.animals[3]->attributes[cTSNeighbor::kSpeciesAttribute] = 2; // each of a kind
            s.Comes(kComes);
            s.CallVoid("fill", kFill);
            s.Dump("filled");
            Log("pet " + Tag(s.Call<void *>(kSelectedPet)));
            if (variant == 0) {
                Expect(s, s.d->mPets[Adopt::kCats].size() == 2, "there are two cats");
                Expect(s, Logged("price.SetCaption([$340])"), "the price shows in its format");
                Expect(s, Logged("nameEdit.SetText(pet11)"), "the name shows");
            }
            for (const uint32_t button : {Adopt::kCatsButton, Adopt::kSmallDogsButton, Adopt::kLargeDogsButton,
                                          Adopt::kLargeDogsButton, Adopt::kCommandsPageButton,
                                          Adopt::kCommandsPageButton,
                                          Adopt::kBehaviorsPageButton})
                s.Press(button);
            s.Dump("pressed");
            s.CallVoid("ShowSpecies", kShowSpecies, uint32_t(Adopt::kCats));
            s.CallVoid("ShowPage", kShowPage, uint32_t(Adopt::kCommandsPage));
            s.CallVoid("UpdateButtons", kButtons);
            // Another of them, clicked in the grid.
            s.SelectInGrid(8);
            s.Send("selected", kMessage, cTSWinProcGrid::kMsgSelectionChanged);
            s.Dump("another");
            s.Send("another message", kMessage, 0x1234);
            s.SelectInGrid(7);
            s.CallVoid("OnPetSelected", kPetSelected);
            s.CallVoid("ChooseFirstSpecies", kFirstSpecies);
            s.Dump("the first species");
            s.CallVoid("ReadPets", kReadPets); // clears what there was
            s.Dump("read again");
        });
    }
}

DIFF_TEST(PetDialogs_AdoptName, 0x6fb508)
{
    AdoptStands stands;
    struct Typed {
        const char *text;
        bool isHint;
    };
    for (const Typed &typed : {Typed{"pet11", false}, {" Rex ", false}, {"", false}, {"   ", false}, {"a name", true}}) {
        for (const bool taken : {true, false}) {
            Both<AdoptScene>(ctx, std::string("typed '") + typed.text + "' taken " + N(taken), [&](AdoptScene &s) {
                s.animals[4]->namesAreTaken = taken;
                s.Comes(kComes);
                s.CallVoid("fill", kFill);
                {
                    const InFake inFake;
                    s.nameEdit->text = typed.text;
                    s.nameEdit->isHint = typed.isHint;
                }
                s.Send("typed", kCommand, 0, cITSWinProcRequiredText::kCommandTextChanged);
                s.CallBool("RenameSelectedPet", kRename);
                s.CallBool("accept", kAccept);
                if (typed.text[0] == ' ' && typed.text[1] == 'R')
                    Expect(s, Logged("texts11.SetName(") && Logged("Rex"), "the pet gets the name");
                s.Dump("accepted");
                s.CallBool("accept, by its button", kCommandId, uint32_t(cTSWinProcBaseDialog::kCommandShown));
                s.CallBool("another button", kCommandId, 0x77u);
                s.BindTo(&s.boundObject, nullptr);
                s.CallBool("accept for nobody", kAccept);
                // No pet.
                s.d->mSelected[s.d->mSpecies] = 0;
                s.CallVoid("UpdateAcceptButton", kAcceptButton);
                s.CallBool("rename nobody", kRename);
            });
        }
    }
}

} // namespace
} // namespace clothing_test
