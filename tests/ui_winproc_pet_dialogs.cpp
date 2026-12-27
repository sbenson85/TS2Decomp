// Differential tests for three of the pet dialogs (lane 261226o; src/ui/): giving pets up for adoption
// (cTSWinProcGiveUpPetForAdoptionDialog and its base cTSWinProcTwoListsBaseDialog), registering a breed
// (cTSWinProcRegisterPetDialog) and buying a contained pet (cTSWinProcPurchaseContainedPetDialog). The world, how the sides
// are run and what is compared: tests/ui_clothing_dialogs_fx.h, tests/ui_pet_dialog_scene_fx.h. The lists and the grid of
// the dialogs run for real, each side's own (their tests: tests/ui_winproc_pet_widgets.cpp, tests/ui_winproc_pet_grids.cpp).
//
// Stand-ins (both sides): what a cTSWinProcThumbnail does with its window (0x75e901, 0x75ef1e), the outfit of a neighbour
// (0x54a990), and the two functions of the original that have no replacement yet: 0xb5fb10 (SavePetBreed) and 0x7b255d (the
// message box).
//
// Narrowings (what the original does that is not compared):
//  - Getters, calls without an effect, are not compared: neither their number nor their order.
// Preconditions (what the original reads through unchecked; the last addresses are the instructions):
//  - 0x7c662b (FillDialog of the two lists): a target, 0x7c6657.
//  - 0x7c6552 (OnRowSelected): both lists are attached when the selection goes to the other, 0x7c658e.
//  - 0x7c674c (RefreshLists): the list with the selection is attached when somebody is in it, 0x7c6792.
//  - 0x6fd283 (OnCommandA, buying a contained pet): a grid when there is a name, 0x6fd2fb, and the object's data tables,
//    0x6fd33b.
//
// Bool arguments are 0 or 1, as the callers pass them.

#include "ui_pet_dialog_scene_fx.h"
#include "ui_pet_grids_fx.h"
#include "ui_pet_looks_fx.h"

#include "ui/PetBinOutfits.h"
#include "ui/cTSKissingPointsParts.h"

#include "cas/cTSBinInfo.h"
#include "cas/cTSSimOutfitData.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSStringPool.h"
#include "ts/cTSCommonSystem.h"
#include "ui/NeighborOutfit.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcGiveUpPetForAdoptionDialog.h"
#include "ui/cTSWinProcPurchaseContainedPetDialog.h"
#include "ui/cTSWinProcRegisterPetDialog.h"

namespace clothing_test {
namespace {

using GiveUp = cTSWinProcGiveUpPetForAdoptionDialog;
using Register = cTSWinProcRegisterPetDialog;
using Purchase = cTSWinProcPurchaseContainedPetDialog;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcGiveUpPetForAdoptionDialog+0", GiveUp::kOriginalVTable, &GiveUp::OwnVTable},
    {"cTSWinProcGiveUpPetForAdoptionDialog+c", GiveUp::kOriginalObjectDialogVTable, &GiveUp::OwnObjectDialogVTable},
    {"cTSWinProcGiveUpPetForAdoptionDialog+b8", GiveUp::kOriginalFaceVTable, &GiveUp::OwnFaceVTable},
    {"cTSWinProcRegisterPetDialog+0", Register::kOriginalVTable, &Register::OwnVTable},
    {"cTSWinProcRegisterPetDialog+c", Register::kOriginalObjectDialogVTable, &Register::OwnObjectDialogVTable},
    {"cTSWinProcRegisterPetDialog+20", Register::kOriginalFaceVTable, &Register::OwnFaceVTable},
    {"cTSWinProcPurchaseContainedPetDialog+0", Purchase::kOriginalVTable, &Purchase::OwnVTable},
    {"cTSWinProcPurchaseContainedPetDialog+c", Purchase::kOriginalObjectDialogVTable, &Purchase::OwnObjectDialogVTable},
    {"cTSWinProcPurchaseContainedPetDialog+20", Purchase::kOriginalFaceVTable, &Purchase::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kAcceptButton = cTSWinProcBaseDialog::kCommandShown, kPickWindow = cTSWinProcBaseDialog::kCommandPickWindow;

// ---- Giving pets up for adoption -------------------------------------------------------------------------------------

using Lists = cTSWinProcTwoListsBaseDialogAdapters;
using GA = cTSWinProcGiveUpPetForAdoptionDialogAdapters;
const Entry kGiveUpConstructor{0x6faf47, 0, -1, &cTSWinProcGiveUpPetForAdoptionDialog_Constructor},
    kGiveUpQuery{0x6fb012, 0, 0, Code(&GA::QueryInterface)}, kGiveUpDelete{0x6faf96, 0, 5, Code(&GA::DeletingDestructor)},
    kGiveUpScript{0x6fb00c, 0, 25, Code(&GA::GetScriptInstance)}, kListsComes{0x7c687a, 0, 6, Code(&Lists::OnGenMessage5)},
    kListsGoes{0x7c69e8, 0, 7, Code(&Lists::OnGenMessage6)}, kListsCommand{0x7c69b7, 0, 13, Code(&Lists::OnCommand)},
    kListsCommandId{0x7c6526, 0, 26, Code(&Lists::OnCommandId)}, kListsAccept{0x7c65b0, 0, 27, Code(&Lists::OnCommandA)},
    kListsFill{0x7c662b, 0, 30, Code(&Lists::FillDialog)},
    kListsRead{0x7c6455, 0, -1, Code(&Lists::ReadPeople)}, kListsMove{0x7c64a2, 0, -1, Code(&Lists::Move)},
    kListsSelected{0x7c6552, 0, -1, Code(&Lists::OnRowSelected)},
    kListsButtons{0x7c66e1, 0, -1, Code(&Lists::UpdateButtons)}, kListsRefresh{0x7c674c, 0, -1, Code(&Lists::RefreshLists)},
    kListsShow{0x7c67aa, 0, -1, Code(&Lists::ShowSelected)},
    kListsConstructor{0x7c6333, 0, -1, &cTSWinProcTwoListsBaseDialog_Constructor},
    kListsDelete{0x7c6433, 0, 5, Code(&Lists::DeletingDestructor)};

bool __fastcall StandAttachThumbnail(cITSWinProcThumbnail *, void *, cIGZWin *parent, uint32_t id)
{
    Log("thumbnail.AttachToChild(" + Tag(parent) + "," + Hex(id) + ")");
    return true;
}
bool __fastcall StandSetObjectInfo(cITSWinProcThumbnail *, void *, cITSObjectSelector *info)
{
    Log("thumbnail.SetObjectInfo(" + Tag(info) + ")");
    return true;
}
struct ThumbnailStands : PetStands {
    template <class M> static const void *OnThumbnail(M member)
    {
        return shape::VirtualMemberCode(member, static_cast<void *const *>(cTSWinProcThumbnail::OwnThumbVTable()));
    }
    shape::StandIn attach{0x75e901, OnThumbnail(&cITSWinProcThumbnail::AttachToChild), &StandAttachThumbnail};
    shape::StandIn setInfo{0x75ef1e, OnThumbnail(&cITSWinProcThumbnail::SetObjectInfo), &StandSetObjectInfo};
};

struct GiveUpScene : DialogScene<GiveUp> {
    ListBoxThing *offered, *chosen;
    GiveUpScene(difftest::Context &context, int whichSide, bool directRoute)
        : DialogScene(context, whichSide, directRoute, kGiveUpConstructor, kGiveUpDelete)
    {
        BindTo(&boundObject, &target);
        array = {7, 9, 8};
        const InFake inFake;
        for (const uint16_t id : {7, 8, 9}) pets.New(id, "pet" + N(id));
        offered = &pets.NewListBox("offered", GiveUp::kOfferedList, window);
        chosen = &pets.NewListBox("chosen", GiveUp::kChosenList, window);
    }
    std::string Fields() override
    {
        std::string text = DialogText() + " active " + N(d->mActiveList) + " thumbnail " +
                           N(static_cast<bool>(d->mThumbnail)) + " lists";
        for (const auto &list : d->mLists) text += " " + Tag(list.mListBox);
        for (const auto &people : d->mPeople) {
            text += " people";
            for (const int32_t id : people) text += " " + N(id);
        }
        return text;
    }
    static void SelectRow(ListBoxThing &list, uint32_t row) // as a click does
    {
        for (auto &one : list.rows) one.selected = false;
        if (row < list.rows.size()) list.rows[row].selected = true;
    }
    void Press(uint32_t id) { Send("button", kListsCommand, 0, kPickWindow, id); }
};

// The base by itself, as it is before and after the dialog made of it.
struct ListsScene : PetScene<cTSWinProcTwoListsBaseDialog> {
    ListsScene(difftest::Context &context, int whichSide, bool directRoute)
        : PetScene(context, whichSide, directRoute, kListsDelete)
    {
        Make(kListsConstructor);
    }
    std::string Fields() override
    {
        std::string text = "active " + N(d->mActiveList) + " thumbnail " + N(static_cast<bool>(d->mThumbnail));
        for (const auto &list : d->mLists) text += " list " + Tag(list.mListBox) + " " + N(list.mOwnIds != nullptr);
        for (const auto &people : d->mPeople) text += " people " + N(people.size());
        return text;
    }
    void Fill()
    {
        Counted([this] { d->mPeople[0].insert({7, 8}), d->mPeople[1].insert(9); });
    }
};

DIFF_TEST(PetDialogs_TwoLists, 0x7c6333)
{
    ThumbnailStands stands;
    Both<ListsScene>(ctx, "constructed", [](ListsScene &s) { s.Dump("made"); });
    DestroyedByEither<ListsScene, cTSWinProcTwoListsBaseDialog>(
        ctx, 0x7c63ac, &cTSWinProcTwoListsBaseDialog_Destructor, kListsDelete, [](ListsScene &s) { s.Fill(); });
}

DIFF_TEST(PetDialogs_GiveUp, 0x7c662b)
{
    ThumbnailStands stands;
    Creates<GiveUp>(ctx, 0x6fafc3, &GiveUp::Create, 0xb8);
    Both<GiveUpScene>(ctx, "constructed", [](GiveUpScene &s) {
        AskDialog(s, kGiveUpQuery, kGiveUpScript, cITSWinProcGiveUpPetForAdoptionDialog::kIid, 0xb8);
        s.CallVoid("ShowSelected", kListsShow);
        s.CallVoid("UpdateButtons", kListsButtons);
        WindowMessage message = Message(0);
        s.CallBool("no window", kListsComes, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 7; ++variant) {
        Both<GiveUpScene>(ctx, "variant " + N(variant), [variant](GiveUpScene &s) {
            if (variant == 1) s.window.parts.erase({GiveUp::kOfferedList, cITSWinListBox::kIid});
            if (variant == 2) s.window.parts.erase({GiveUp::kChosenList, cITSWinListBox::kIid});
            if (variant == 3) s.hasArray = false;
            if (variant == 4) s.array.clear();
            if (variant == 5) s.BindTo(nullptr, &s.target);
            if (variant == 6) gPropertiesLoad = false;
            s.Comes(kListsComes);
            gPropertiesLoad = true;
            s.Dump("came");
            if (variant == 1 || variant == 2 || variant == 6) return;
            s.CallVoid("fill", kListsFill);
            s.Dump("filled");
            if (variant == 0) {
                Expect(s, s.offered->rows.size() == 3 && s.offered->rows[0].selected, "all are offered, the first selected");
                Expect(s, Logged("thumbnail.SetObjectInfo(definition7)"), "the thumbnail shows it");
            }
            GiveUpScene::SelectRow(*s.offered, 1);
            s.Send("another row", kListsCommand, 0, cTSWinListBox::kNotifySelectionChanged, GiveUp::kOfferedList, 1);
            s.Send("no row", kListsCommand, 0, cTSWinListBox::kNotifySelectionChanged, GiveUp::kOfferedList, uint32_t(-1));
            s.Press(GiveUp::kChooseButton);
            s.Dump("one chosen");
            if (variant == 0) Expect(s, s.d->mPeople[1].size() == 1, "one is chosen");
            GiveUpScene::SelectRow(*s.chosen, 0);
            s.Send("its row", kListsCommand, 0, cTSWinListBox::kNotifySelectionChanged, GiveUp::kChosenList, 0);
            s.Dump("the other list");
            s.Press(GiveUp::kTakeBackButton);
            s.Dump("taken back");
            for (int i = 0; i < 4; ++i) {
                GiveUpScene::SelectRow(*s.offered, 0);
                s.CallVoid("Move", kListsMove, 0u, 1u);
            }
            s.Dump("all chosen");
            s.CallVoid("ShowSelected", kListsShow);
            s.CallBool("accept", kListsAccept);
            if (variant == 0) Expect(s, s.array.size() == 3, "the object has the chosen");
            s.CallVoid("ReadPeople", kListsRead);
            s.CallVoid("RefreshLists", kListsRefresh);
            s.CallBool("accept, by its button", kListsCommandId, kAcceptButton);
            s.CallBool("cancel", kListsCommandId, uint32_t(cTSWinProcBaseDialog::kCommandHidden));
            s.CallBool("another button", kListsCommandId, 0x77u);
            s.Send("another command", kListsCommand, 0, 0x1234, 1, 2);
            s.CallVoid("OnRowSelected", kListsSelected, uint32_t(GiveUp::kChosenList), 1u);
            s.CallVoid("OnRowSelected, again", kListsSelected, uint32_t(GiveUp::kChosenList), 1u);
            WindowMessage message = Message(0);
            s.CallBool("goes", kListsGoes, s.window.get(), &message);
            s.Dump("gone");
        });
    }
    // A target that is no Sim, whose friends and pets the lists would mark.
    Both<GiveUpScene>(ctx, "for no person", [](GiveUpScene &s) {
        s.target.faces.erase(cITSPerson::kIid);
        s.Comes(kListsComes);
        s.array.clear();
        s.CallVoid("fill", kListsFill);
        Log("persons " + Tag(s.d->mLists[0].mPerson.Get()) + " " + Tag(s.d->mLists[1].mPerson.Get()));
    });
    DestroyedByEither<GiveUpScene, GiveUp>(ctx, 0x6faf7a, &cTSWinProcGiveUpPetForAdoptionDialog_Destructor, kGiveUpDelete,
                                           [](GiveUpScene &s) {
                                               s.Comes(kListsComes);
                                               s.CallVoid("fill", kListsFill);
                                           });
}

// ---- Registering a breed ---------------------------------------------------------------------------------------------

// What the two functions without a replacement are asked.
struct Unreplaced {
    bool saves = true, hasOutfit = true;
    Thing *outfit = nullptr;
};
Unreplaced gUnreplaced;

bool __cdecl StandSaveBreed(nTSCASCore::cITSSimOutfitData *pet, bool asEdited, const Key *binKey,
                            cRZAutoRefCount<nTSCASCore::cITSBinInfo> *entry, const char *name, uint32_t unread,
                            bool asReward, Key *savedKey)
{
    const InFake inFake;
    Log("SavePetBreed(" + Tag(pet) + "," + N(asEdited) + "," + KeyText(binKey) + "," + Tag(entry->Get()) + "," + name + "," +
        N(unread) + "," + N(asReward) + "," + N(savedKey != nullptr) + ")");
    gUnreplaced.outfit->HandOut(U(entry)); // the entry the dialog has to give back
    return gUnreplaced.saves;
}
bool __stdcall StandShowMessage(uint32_t table, uint32_t entry, uint32_t group, uint32_t titleTable, uint32_t titleEntry,
                                uint32_t titleGroup)
{
    Log("ShowMessage(" + Hex(table) + "," + Hex(entry) + "," + Hex(group) + "," + Hex(titleTable) + "," + Hex(titleEntry) +
        "," + Hex(titleGroup) + ")");
    return true;
}
bool __cdecl StandOutfitOf(cITSNeighbor *neighbor, void **out)
{
    const InFake inFake;
    Log("OutfitOfNeighbor(" + Tag(neighbor) + ")");
    if (gUnreplaced.hasOutfit) gUnreplaced.outfit->HandOut(U(out));
    return gUnreplaced.hasOutfit;
}
struct DialogStands : LooksStands {
    shape::StandIn saveBreed{0xb5fb10u, &pet_bin::SavePetBreed, &StandSaveBreed};
    shape::StandIn message{0x7b255du, &kissing_points::ShowMessage, &StandShowMessage};
    shape::StandIn outfitOf{0x54a990, &OutfitOfNeighbor, &StandOutfitOf};
};

using RA = cTSWinProcRegisterPetDialogAdapters;
const Entry kRegisterConstructor{0x6fcc51, 0, -1, &cTSWinProcRegisterPetDialog_Constructor},
    kRegisterQuery{0x6fcf34, 0, 0, Code(&RA::QueryInterface)},
    kRegisterDelete{0x6fcd23, 0, 5, Code(&RA::DeletingDestructor)},
    kRegisterMessage{0x6fcd42, 0, 3, Code(&RA::DoWinProcMessage)}, kRegisterComes{0x6fd09f, 0, 6, Code(&RA::OnGenMessage5)},
    kRegisterScript{0x6fce05, 0, 25, Code(&RA::GetScriptInstance)}, kRegisterAccept{0x6fce0b, 0, 27, Code(&RA::OnCommandA)},
    kRegisterFill{0x6fceb9, 0, 30, Code(&RA::FillDialog)}, kRegisterBind{0x6fd060, 0xc, 6, Code(&RA::Bind)},
    kRegisterSave{0x6fcf81, 0, -1, Code(&RA::SaveBreed)};

struct RegisterScene : DialogScene<Register> {
    WindowThing *name, *price;
    NeighborThing *rex;
    int16_t petArgument = 7, priceArgument = 125;
    RegisterScene(difftest::Context &context, int whichSide, bool directRoute)
        : DialogScene(context, whichSide, directRoute, kRegisterConstructor, kRegisterDelete)
    {
        const InFake inFake;
        gUnreplaced = Unreplaced{};
        gUnreplaced.outfit = &New<Thing>("petOutfit");
        rex = &pets.New(7, "Rex");
        name = &NewWindow("name", Register::kNameEdit, window);
        price = &NewWindow("price", Register::kPriceText, window);
        price->caption.FromChar("[%s]");
        name->caption.FromChar(" collie ");
        target.Get(&cITSObject::GetArgument, [this](const uint32_t *a) {
            return uint32_t(uint16_t(a[0] == 0 ? petArgument : a[0] == 1 ? priceArgument : -99));
        });
        d->mTarget = reinterpret_cast<cTSObject *>(target.get());
    }
    std::string Fields() override
    {
        return DialogText() + " price " + RefText(d->mPriceText) + " name " + RefText(d->mNameEdit) + " format " +
               d->mPriceFormat.ToChar() + " pet " + N(d->mPet) + " costs " + N(d->mPrice);
    }
    void Bind() { CallVoid("Bind", kRegisterBind, handle.get(), static_cast<void *>(nullptr)); }
};

DIFF_TEST(PetDialogs_Register, 0x6fcf81)
{
    DialogStands stands;
    Creates<Register>(ctx, 0x6fcdc2, &Register::Create, 0x20);
    Both<RegisterScene>(ctx, "constructed", [](RegisterScene &s) {
        AskDialog(s, kRegisterQuery, kRegisterScript, cITSWinProcRegisterPetDialog::kIid, 0x20);
        s.CallBool("accept without a window", kRegisterAccept);
        s.CallVoid("fill without a window", kRegisterFill);
        WindowMessage message = Message(0);
        s.CallBool("no window", kRegisterComes, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 13; ++variant) {
        Both<RegisterScene>(ctx, "variant " + N(variant), [variant](RegisterScene &s) {
            if (variant == 1) s.window.children.erase(Register::kPriceText);
            if (variant == 2) s.window.children.erase(Register::kNameEdit);
            if (variant == 3) s.petArgument = 0;
            if (variant == 4) s.petArgument = 12; // nobody
            if (variant == 5) s.rex->isPet = false;
            if (variant == 6) gUnreplaced.hasOutfit = false;
            if (variant == 7) gUnreplaced.saves = false;
            if (variant == 8) s.priceArgument = -3;
            {
                const InFake inFake;
                if (variant == 9) s.name->caption.FromChar("a/b");
                if (variant == 10) s.name->caption.FromChar("   ");
            }
            if (variant == 11) s.petArgument = -7;
            if (variant == 12) { // a pet with the id that stands for none
                const InFake inFake;
                s.petArgument = 0;
                s.pets.New(0, "Zero");
            }
            s.Bind();
            s.Dump("bound");
            s.Comes(kRegisterComes);
            s.Dump("came");
            if (variant == 1 || variant == 2) return;
            s.CallVoid("fill", kRegisterFill);
            if (variant == 0) Expect(s, Logged("price.SetCaption([$125])"), "the price shows in its format");
            s.Send("typed", kRegisterMessage, cGZWinTextEdit::kNotifyTextChanged);
            s.Send("another message", kRegisterMessage, 0x1234);
            s.CallBool("accept", kRegisterAccept);
            if (variant == 0) Expect(s, Logged(",collie,"), "the breed is saved under the name");
            if (variant == 9) Expect(s, Logged("ShowMessage(0x8c,0x24"), "the player is told");
            s.Dump("accepted");
            const cRZString other("spaniel");
            s.CallBool("SaveBreed", kRegisterSave, static_cast<const cIGZString *>(&other));
        });
    }
    DestroyedByEither<RegisterScene, Register>(ctx, 0x6fcca9, &cTSWinProcRegisterPetDialog_Destructor, kRegisterDelete,
                                               [](RegisterScene &s) { s.Comes(kRegisterComes); });
}

// ---- Buying a contained pet ------------------------------------------------------------------------------------------

using CA = cTSWinProcPurchaseContainedPetDialogAdapters;
const Entry kPurchaseConstructor{0x6fd122, 0, -1, &cTSWinProcPurchaseContainedPetDialog_Constructor},
    kPurchaseQuery{0x6fd413, 0, 0, Code(&CA::QueryInterface)},
    kPurchaseDelete{0x6fd1d5, 0, 5, Code(&CA::DeletingDestructor)},
    kPurchaseMessage{0x6fd1f4, 0, 3, Code(&CA::DoWinProcMessage)}, kPurchaseComes{0x6fd460, 0, 6, Code(&CA::OnGenMessage5)},
    kPurchaseScript{0x6fd27d, 0, 25, Code(&CA::GetScriptInstance)}, kPurchaseAccept{0x6fd283, 0, 27, Code(&CA::OnCommandA)};

// fakes: cIGZWinTextEdit
struct TextEditThing : Thing {
    std::string text;
    explicit TextEditThing(const std::string &name) : Thing(name)
    {
        faces[cIGZWinTextEdit::kIID] = this;
        Do(SlotOf(&cIGZWinTextEdit::GetText), 1, [this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar(text.c_str());
            return 1u;
        });
        Get(&cIGZWinTextEdit::GetTextLength, [this] { return uint32_t(text.size()); });
    }
};

std::string ValueText(const uint32_t word)
{
    const auto &value = *reinterpret_cast<const DataTableValue *>(word);
    return value.GetKind() == DataTableValue::kString ? std::string("text ") + value.GetString() : "int " + N(value.AsInt());
}
// The object's tables, and the pool of the strings in them.
// fakes: cITSDataTables, cITSStringPool, cITSCommonSystem
struct TablesThing : Thing {
    Thing pool{"pool"}, common{"common"};
    std::set<std::string> texts;
    int32_t held = 0;
    bool hasTable = false;
    TablesThing() : Thing("tables")
    {
        Spy(&cITSDataTables::HasTable, "HasTable", [this](const uint32_t *) { return uint32_t(hasTable); });
        Do(SlotOf(&cITSDataTables::AddTable), 2, [](const uint32_t *a) {
            Log("AddTable(" + N(a[0]) + "," + reinterpret_cast<const cIGZString *>(a[1])->ToChar() + ")");
            return Answered<bool>(1);
        });
        Do(SlotOf(&cITSDataTables::SetValue), 3, [](const uint32_t *a) {
            Log("SetValue(" + N(a[0]) + "," + ValueText(a[1]) + "," + ValueText(a[2]) + ")");
            return Answered<bool>(1);
        });
        pool.Do(SlotOf(&cITSStringPool::Intern), 1, [this](const uint32_t *a) {
            ++held;
            return U(texts.insert(reinterpret_cast<const char *>(a[0])).first->c_str());
        });
        pool.Do(SlotOf(&cITSStringPool::ReleaseString), 1, [this](const uint32_t *) { return uint32_t(--held); });
        common.Get(&cITSCommonSystem::GetStringPool, [this] { return U(pool.get()); });
    }
};

struct PurchaseScene : DialogScene<Purchase> {
    std::unique_ptr<Contained> contained;
    GridWindowThing *gridWindow;
    TextEditThing *name, *otherText;
    TablesThing *tables;
    static inline PurchaseScene *sScene = nullptr;
    PurchaseScene(difftest::Context &context, int whichSide, bool directRoute)
        : DialogScene(context, whichSide, directRoute, kPurchaseConstructor, kPurchaseDelete)
    {
        sScene = this;
        const InFake inFake;
        contained = std::make_unique<Contained>(*this);
        gridWindow = &New<GridWindowThing>(*this, "gridWindow", uint32_t(Purchase::kGridWindow));
        window.parts[{Purchase::kGridWindow, cIGZWinGen::kIID}] = gridWindow;
        name = &New<TextEditThing>("name");
        name->text = " Tweety ";
        otherText = &New<TextEditThing>("otherText");
        window.parts[{Purchase::kNameEdit, cIGZWinTextEdit::kIID}] = name;
        tables = &New<TablesThing>();
        Know(tables->pool);
        Know(tables->common);
        cells.Set(0x10faf64, tables->common.get());
        cells.Set(0x10fc59c, tables->pool.get()); // the original's cached pool, with its guard
        cells.Set(0x10fc5a0, 0x80000000u);
        using Apply = uint32_t(__fastcall *)(void *, void *, void *);
        using Phase = void(__fastcall *)(void *, void *, uint32_t);
        using Tables = void *(__fastcall *)(void *, void *);
        const Apply apply = [](void *, void *, void *look) { return Log("pet.ApplyMaterialOverride(" + Tag(look) + ")"), 1u; };
        const Phase phase = [](void *, void *, uint32_t state) { Log("pet.SetPhaseState(" + N(state) + ")"); };
        const Tables getTables = [](void *, void *) { return sScene->tables->get(); };
        auto &slots = contained->petTable->slots;
        slots[size_t(SlotOf(&cITSObject::ApplyMaterialOverride))] = reinterpret_cast<void *>(apply);
        slots[size_t(SlotOf(&cITSObject::SetPhaseState))] = reinterpret_cast<void *>(phase);
        slots[size_t(SlotOf(&cITSObject::GetDataTables))] = reinterpret_cast<void *>(getTables);
        BindTo(&contained->pet, &contained->buyer);
    }
    std::string Fields() override
    {
        std::string text = DialogText() + " name " + RefText(d->mNameEdit) + " strings " + N(tables->held);
        if (d->mGrid) text += " grid of " + RefText(d->mGrid->mBuyer) + " " + RefText(d->mGrid->mPet);
        return text;
    }
    void Select(std::set<uint32_t> ids)
    {
        if (d->mGrid) Counted([&] { d->mGrid->mSelectedIds.clear(); for (const uint32_t id : ids) d->mGrid->mSelectedIds.insert(id); });
    }
};

DIFF_TEST(PetDialogs_PurchaseContained, 0x6fd283)
{
    DialogStands stands;
    Creates<Purchase>(ctx, 0x6fd23a, &Purchase::Create, 0x20);
    Both<PurchaseScene>(ctx, "constructed", [](PurchaseScene &s) {
        AskDialog(s, kPurchaseQuery, kPurchaseScript, cITSWinProcPurchaseContainedPetDialog::kIid, 0x20);
        s.CallBool("accept without a window", kPurchaseAccept);
        WindowMessage message = Message(0);
        s.CallBool("no window", kPurchaseComes, static_cast<void *>(nullptr), &message);
    });
    for (int variant = 0; variant < 8; ++variant) {
        Both<PurchaseScene>(ctx, "variant " + N(variant), [variant](PurchaseScene &s) {
            if (variant == 1) s.window.parts.erase({Purchase::kGridWindow, cIGZWinGen::kIID});
            if (variant == 2) s.window.parts.erase({Purchase::kNameEdit, cIGZWinTextEdit::kIID});
            if (variant == 3) s.name->text = "a:b";
            if (variant == 4) s.name->text = "";
            if (variant == 5) s.tables->hasTable = true;
            s.Comes(kPurchaseComes);
            s.Dump("came");
            s.Send("typed", kPurchaseMessage, cGZWinTextEdit::kNotifyTextChanged, U(s.name->get()));
            s.Send("typed elsewhere", kPurchaseMessage, cGZWinTextEdit::kNotifyTextChanged, U(s.otherText->get()));
            s.Send("another message", kPurchaseMessage, 0x1234);
            if (variant == 1) return;
            if (variant == 6) s.d->mObject = nullptr;
            s.Select({});
            if (variant != 6) s.CallBool("accept without a look", kPurchaseAccept);
            s.Select({variant == 7 ? 0u : 2u});
            s.CallBool("accept", kPurchaseAccept);
            if (variant == 0) {
                Expect(s, Logged("SetValue(1,int 3,text Tweety)"), "the name is the object's");
                Expect(s, Logged("pet.ApplyMaterialOverride(material3)"), "the look is the object's");
            }
            s.Dump("accepted");
        });
    }
    DestroyedByEither<PurchaseScene, Purchase>(ctx, 0x6fd16a, &cTSWinProcPurchaseContainedPetDialog_Destructor,
                                               kPurchaseDelete, [](PurchaseScene &s) { s.Comes(kPurchaseComes); });
}

} // namespace
} // namespace clothing_test
