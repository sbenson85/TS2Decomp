// Differential tests for the phone's dialogs (docs/subsystems/ui-game.md, "Phone book dialogs"), here:
//   - cTSWinProcPhoneBookParty     (0x14c bytes, vtables 0xdee748, +8 0xdee7e4, +0xc 0xdee7f8, +0x124 0xdee830)
//   - cTSWinProcPhoneBookServices  (0x13c bytes, 0xdee328, +8 0xdee3c8, +0xc 0xdee3dc, +0x124 0xdee414)
//   - cTSWinProcPhoneServices      (0x140 bytes, 0xdee870, +8 0xdee910, +0xc 0xdee924, +0x124 0xdee95c, +0x13c 0xdee970)
//   - ui_text::ElideText (0x74190e)
// tests/ui_phonebook_dialogs.cpp has the base class and the neighbours' dialog, and says how the scenarios run.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all of the classes'
//     slots and helpers. Their answers show in what the code does.
//   - 0x6e1619 (the party's constructor) leaves +0x148, the most guests, unset; ours clears it. Compared once set.
//   - 0x7076a7 (InitListBox, folded with the vacation dialog's) divides the list's height by the row height, which stays
//     unset when the window has no kListBoxRowHeight: that property is there in every scenario with a list.
//   - 0x6df6a7 (the service dialogs' OnBeforeModal) sorts the list unchecked; ours checks it like every other user of the
//     list. Not run without a list.
//   - 0x74190e (ElideText) checks the control manager for the ellipsis and then asks it for the font unchecked
//     (ORIGINAL-BUG in the source, ours does the same); not run without one.
//   - 0x6df90a, the service dialogs' slot 25, is a five-byte jump to the base class's 0x70f928, too short for a hook. The
//     scenarios reach it through the original's table and ours through our own.
//   - Bodies stood in on both sides: 0x74190e in the dialogs' scenarios and what tests/ui_vacation_dialogs_fx.h stands in.
#include "ui_phonebook_dialogs_fx.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using namespace phonedlg;
using BookServices = cTSWinProcPhoneBookServices;
using PhoneServices = cTSWinProcPhoneServices;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPhoneBookParty+0", Party::kOriginalVTable, &Party::OwnVTable},
    {"cTSWinProcPhoneBookParty+8", Party::kOriginalFaceVTable, &Party::OwnFaceVTable},
    {"cTSWinProcPhoneBookParty+12", Party::kOriginalObjectDialogVTable, &Party::OwnObjectDialogVTable},
    {"cTSWinProcPhoneBookParty+292", Party::kOriginalPartyVTable, &Party::OwnPartyVTable},
    {"cTSWinProcPhoneBookServices+0", BookServices::kOriginalVTable, &BookServices::OwnVTable},
    {"cTSWinProcPhoneBookServices+8", BookServices::kOriginalFaceVTable, &BookServices::OwnFaceVTable},
    {"cTSWinProcPhoneBookServices+12", BookServices::kOriginalObjectDialogVTable, &BookServices::OwnObjectDialogVTable},
    {"cTSWinProcPhoneBookServices+292", BookServices::kOriginalServicesVTable, &BookServices::OwnServicesVTable},
    {"cTSWinProcPhoneServices+0", PhoneServices::kOriginalVTable, &PhoneServices::OwnVTable},
    {"cTSWinProcPhoneServices+8", PhoneServices::kOriginalFaceVTable, &PhoneServices::OwnFaceVTable},
    {"cTSWinProcPhoneServices+12", PhoneServices::kOriginalObjectDialogVTable, &PhoneServices::OwnObjectDialogVTable},
    {"cTSWinProcPhoneServices+292", PhoneServices::kOriginalServicesVTable, &PhoneServices::OwnServicesVTable},
    {"cTSWinProcPhoneServices+316", PhoneServices::kOriginalPhoneServicesVTable, &PhoneServices::OwnPhoneServicesVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

} // namespace

// ---- cTSWinProcPhoneBookParty ----------------------------------------------------------------------------------------

namespace {

struct PartyWorld : PhoneWorld {
    Button add{"add", 0x2000}, remove{"remove", 0x1000}, availableByName{"availableByName", 0x3000},
        availableByRelationship{"availableByRelationship", 0x4000}, availableBySortValue{"availableBySortValue", 0xe000},
        invitedByName{"invitedByName", 0x7000}, invitedByRelationship{"invitedByRelationship", 0x8000},
        invitedBySortValue{"invitedBySortValue", 0xf000};
    PhoneList available{"available", 0x5000}, invited{"invited", 0x6000};
    FontText availableTitle{"availableTitle", 0xa000}, invitedTitle{"invitedTitle", 0xb000},
        maxGuestsText{"maxGuests", 0xc000}, instruction{"instruction", 0xd000};
    PhonePortrait portrait{0x9000};

    explicit PartyWorld(difftest::Context &ctx) : PhoneWorld(ctx)
    {
        scripts[Party::kDialogScript] = &dialog;
        for (Control *control : std::initializer_list<Control *>{
                 &add, &remove, &availableByName, &availableByRelationship, &availableBySortValue, &invitedByName,
                 &invitedByRelationship, &invitedBySortValue, &available, &invited, &availableTitle, &invitedTitle,
                 &maxGuestsText, &instruction})
            Place(*control);
        portrait.AddTo(*this);
        available.dialog = invited.dialog = &dialog;
    }
};

const std::function<void(PartyWorld &)> kPartyAsItIs = [](PartyWorld &) {};

void LogParty(Party *dialog, PartyWorld &world)
{
    Log("at most " + N(dialog->mMaxGuests) + ", " +
        Names({dialog->mAddBtn.Get(), dialog->mRemoveBtn.Get(), dialog->mAvailableList.Get(), dialog->mInvitedList.Get(),
               dialog->mAvailableTitle.Get(), dialog->mInvitedTitle.Get(), dialog->mMaxGuestsLabel.Get(),
               dialog->mInstruction.Get()}));
    LogDialog(dialog);
    world.available.LogRows();
    world.invited.LogRows();
}

template <class Scenario>
void CompareParty(difftest::Context &ctx, const std::string &what, const std::string &expected,
                  const std::function<void(PartyWorld &)> &tweak, Scenario scenario)
{
    Compare<Party, PartyWorld>(ctx, what, expected, tweak, scenario);
}

const Variant<PartyWorld> kPartyVariants[] = {
    {"as it is", kPartyAsItIs},
    {"no limit", [](PartyWorld &w) { w.maxGuests = 0; }},
    {"one guest", [](PartyWorld &w) { w.maxGuests = 1; }},
    {"a negative limit", [](PartyWorld &w) { w.maxGuests = -1; }},
    {"no properties but the row height", [](PartyWorld &w) { w.KeepOnlyRowHeight(); }},
    {"no love icon", [](PartyWorld &w) { w.missingImages = {0x106}, w.known[2]->crush = true; }},
    {"no friend icon", [](PartyWorld &w) { w.missingImages = {0x105}, w.known[0]->enemy = true; }},
    {"no pet friend icon", [](PartyWorld &w) { w.missingImages = {0x108}; }},
    {"no icons", [](PartyWorld &w) { w.missingImages = {0x104, 0x105, 0x106, 0x107, 0x108}; }},
    {"nobody", [](PartyWorld &w) { w.stackObject.SetIds({}); }},
    {"a single Sim", [](PartyWorld &w) { w.stackObject.SetIds({12}); }},
    {"no available list", [](PartyWorld &w) { w.Remove(w.available); }},
    {"no invited list", [](PartyWorld &w) { w.Remove(w.invited); }},
    {"no buttons", [](PartyWorld &w) { w.Remove(w.add), w.Remove(w.remove); }},
    {"no texts", [](PartyWorld &w) {
         w.Remove(w.availableTitle);
         w.Remove(w.invitedTitle);
         w.Remove(w.maxGuestsText);
         w.Remove(w.instruction);
     }},
    {"no portrait frame", [](PartyWorld &w) { w.Remove(w.portrait.frame); }},
    {"no portraits", [](PartyWorld &w) { w.portraitWidth = 0; }},
};

// Selects these rows of `list` one after the other (a row that is not there: whatever is selected) and clicks `button`.
void Move(Subject<Party> &dialog, PartyWorld &world, PhoneList &list, uint32_t button, std::initializer_list<int32_t> rows)
{
    for (int32_t row : rows) {
        if (row < static_cast<int32_t>(list.rows.size())) Select(dialog, world, list, row);
        Click(dialog, world, button);
        LogParty(dialog.get(), world);
    }
}

// Every order of both lists, seen in what the lists make of it.
void SortBoth(Subject<Party> &dialog, PartyWorld &world)
{
    for (uint32_t id : {0x4000u, 0xe000u, 0x3000u, 0x8000u, 0xf000u, 0x7000u}) {
        Click(dialog, world, id);
        world.available.Sort();
        world.invited.Sort();
        world.available.LogRows();
        world.invited.LogRows();
    }
}

} // namespace

DIFF_TEST(TSWinProcPhoneBookParty_Lifetime, 0x6e1619) // and 0x6e169f, 0x6e1790, 0x6e19f9, 0x6e1f61
{
    PhoneStands stands;
    CheckInterfaces<Party>(ctx, "PhoneBookParty",
                           {cITSObjectDialog::kIID, cITSWinProcPhoneBookDialog::kIID, cITSWinProcPhoneBookParty::kIID});
    CheckCreate(ctx, 0x6e19f9, &Party::Create, 0x124, sizeof(Party));
    CheckDeleting<Party>(ctx, "PhoneBookParty");
    CheckLifetime<Party>(
        ctx, "PhoneBookParty",
        [](Party &dialog, World &world) {
            FillDialog(dialog, world);
            Fill(world, dialog.mAddBtn, "add");
            Fill(world, dialog.mRemoveBtn, "remove");
            Fill(world, dialog.mAvailableList, "available");
            Fill(world, dialog.mInvitedList, "invited");
            Fill(world, dialog.mAvailableTitle, "availableTitle");
            Fill(world, dialog.mInvitedTitle, "invitedTitle");
            Fill(world, dialog.mMaxGuestsLabel, "maxGuests");
            Fill(world, dialog.mInstruction, "instruction");
        },
        [](const Party &dialog) {
            LogNewDialog(dialog, true);
            Log(Names({dialog.mAddBtn.Get(), dialog.mRemoveBtn.Get(), dialog.mAvailableList.Get(), dialog.mInvitedList.Get(),
                       dialog.mAvailableTitle.Get(), dialog.mInvitedTitle.Get(), dialog.mMaxGuestsLabel.Get(),
                       dialog.mInstruction.Get()}));
        });
}

// And 0x6e2338, 0x6e1c4a, 0x6e2546, 0x6e199d, 0x6e19cb, 0x6e17b2, 0x6e1fbc, 0x6e2069, 0x6e2116.
DIFF_TEST(TSWinProcPhoneBookParty_InviteAndSort, 0x6e2748)
{
    PhoneStands stands;
    for (const auto &variant : kPartyVariants) {
        CompareParty(ctx, "party: " + variant.name, "before modal 1", variant.tweak,
                     [](Subject<Party> &dialog, PartyWorld &world) {
                         OpenBeforeModal(dialog, world);
                         LogParty(dialog.get(), world);
                         SortBoth(dialog, world);
                         Move(dialog, world, world.available, 0x2000, {1, 0, 3, 3, 0, 0, 0, 0, -1});
                         SortBoth(dialog, world);
                         Move(dialog, world, world.invited, 0x1000, {1, 4, 0, 0, 0, 0, 0, 0, -1});
                         Click(dialog, world, 0x1234);
                         Click(dialog, world, 0xbbbb);
                         Command(dialog, world, Dialog::kCommandListSelection, 0x1000);
                         Command(dialog, world, 5, 0x5000);
                         Command(dialog, world, 5, 0x6000);
                         ClickWithoutWindow(dialog, 0x2000);
                         Close(dialog, world);
                         LogParty(dialog.get(), world);
                         // The lists stay until the dialog goes, but there is no window any more.
                         Command(dialog, world, Dialog::kCommandListSelection, 0x5000);
                         Command(dialog, world, Dialog::kCommandListSelection, 0x6000);
                         Click(dialog, world, 0x3000);
                         Click(dialog, world, 0x7000);
                     });
    }
    CompareParty(ctx, "party: null window", "attached 0", kPartyAsItIs, [](Subject<Party> &dialog, PartyWorld &world) {
        AttachToNoWindow(dialog, world);
        for (uint32_t id : {0x1000u, 0x2000u, 0x3000u, 0x7000u}) Click(dialog, world, id);
        Command(dialog, world, Dialog::kCommandListSelection, 0x5000);
        Command(dialog, world, Dialog::kCommandListSelection, 0x6000);
    });
    CompareParty(ctx, "party: the script's texts", "maxGuests.SetCaption(up to 4)", kPartyAsItIs,
                 [](Subject<Party> &dialog, PartyWorld &world) {
                     const char *const texts[] = {"who could come", "who comes", "up to %d", "invite"};
                     for (size_t i = 0; i < 4; ++i) dialog->mTexts[i].mString = texts[i];
                     OpenBeforeModal(dialog, world);
                 });
    for (size_t given = 0; given < 4; ++given) { // only one of them
        CompareParty(ctx, "party: the script's text " + N(static_cast<int32_t>(given)), "SetCaption(for 4", kPartyAsItIs,
                     [given](Subject<Party> &dialog, PartyWorld &world) {
                         dialog->mTexts[given].mString = given == 2 ? "for %d" : "for 4";
                         OpenBeforeModal(dialog, world);
                     });
    }
    CompareParty(ctx, "party: no target", "at most 9", kPartyAsItIs, [](Subject<Party> &dialog, PartyWorld &world) {
        Open(dialog, world);
        dialog->mTarget = nullptr;
        dialog->mMaxGuests = 9;
        Log("before modal " + N(dialog.Call<bool>(28)));
        LogParty(dialog.get(), world);
    });
    // Rows whose Sims the dialog does not know.
    CompareParty(ctx, "party: rows without a key or a Sim", "available rows", kPartyAsItIs,
                 [](Subject<Party> &dialog, PartyWorld &world) {
                     OpenBeforeModal(dialog, world);
                     world.available.keysKnown = false;
                     Move(dialog, world, world.available, 0x2000, {1});
                     world.available.keysKnown = true;
                     world.available.rows[1].key = 5;
                     Move(dialog, world, world.available, 0x2000, {1});
                 });
}

// And 0x6e17b2, 0x6e199d, 0x6e19cb, 0x6e1fbc, 0x6e2069, 0x6e2116.
DIFF_TEST(TSWinProcPhoneBookParty_Helpers, 0x6e1a42)
{
    PhoneStands stands;
    CompareParty(ctx, "helpers", "guests 1:", kPartyAsItIs, [&ctx](Subject<Party> &dialog, PartyWorld &world) {
        const auto guests = [&] {
            Dialog::ObjectIds ids{7, 8};
            const bool any = Member(ctx, dialog, 0x6e1a42, &Party::GetGuestIds, &ids);
            std::string line = "guests " + N(any) + ":";
            for (int16_t id : ids) line += " " + N(id);
            Log(line);
        };
        const auto addBoth = [&](uint32_t id) {
            const bool invited = Member(ctx, dialog, 0x6e199d, &Party::AddToInvited, id);
            Log("added " + N(invited) + N(Member(ctx, dialog, 0x6e19cb, &Party::AddToAvailable, id)));
        };
        const auto addRow = [&](cITSUIPhoneBookEntryNeighbor *entry, cITSWinListBox *list) {
            Log("row " + N(Member(ctx, dialog, 0x6e17b2, &Party::AddEntryRow, entry, list)));
        };
        const auto showPortrait = [&](int32_t available, int32_t invited) {
            world.available.selected = available;
            world.invited.selected = invited;
            Member(ctx, dialog, 0x6e2116, &Party::UpdatePortrait);
        };
        // Without a window and its lists.
        guests();
        addBoth(111);
        Member(ctx, dialog, 0x6e2116, &Party::UpdatePortrait);
        Member(ctx, dialog, 0x6e1fbc, &Party::SortInvited, 1);
        Member(ctx, dialog, 0x6e2069, &Party::SortAvailable, 1);

        OpenBeforeModal(dialog, world);
        guests();
        for (uint32_t id : {113u, 116u, 5u, 112u}) addBoth(id);
        guests();
        world.invited.rows[1].key = 5; // no Sim's
        guests();
        world.invited.keysKnown = false;
        guests();
        world.invited.keysKnown = true;
        for (int32_t mode : {3, 2, 1, 0, 4, -1}) {
            Member(ctx, dialog, 0x6e1fbc, &Party::SortInvited, mode);
            Member(ctx, dialog, 0x6e2069, &Party::SortAvailable, mode);
        }
        // The available list's selection comes before the other's.
        showPortrait(2, 0);
        showPortrait(-1, 0);
        showPortrait(-1, 1);
        showPortrait(-1, -1);

        cITSUIPhoneBookEntryNeighbor *const entry = dialog->mEntries[0].Get();
        cITSWinListBox *const list = dialog->mAvailableList.Get();
        addRow(entry, nullptr);
        addRow(nullptr, list);
        addRow(entry, list);
        {
            difftest::NotCounted quiet;
            world.neighborById.clear();
        }
        addRow(entry, list);
    });
}

DIFF_TEST(TSWinProcPhoneBookParty_Comparators, 0x6e1b0f) // and 0x6e1b55, 0x6e1ac9
{
    PhoneStands stands;
    CompareParty(ctx, "comparators", "compared", kPartyAsItIs, [&ctx](Subject<Party> &dialog, PartyWorld &world) {
        OpenBeforeModal(dialog, world);
        const struct {
            uint32_t rva;
            cITSWinListBox::SortCompareFn ours;
        } comparators[] = {{0x6e1b0f, &Party::CompareByName},
                           {0x6e1b55, &Party::CompareByRelationship},
                           {0x6e1ac9, &Party::CompareBySortValue}};
        const uint32_t self = U(dialog.get());
        for (const auto &comparator : comparators) {
            const auto compare = dialog.route == Route::kOriginal
                                     ? ctx.Original<cITSWinListBox::SortCompareFn>(comparator.rva)
                                     : comparator.ours;
            for (uint32_t a : {111u, 112u, 113u, 114u, 5u})
                for (uint32_t b : {111u, 112u, 113u, 114u, 5u})
                    Log("compared " + N(compare(self, self, a, b, true)) + N(compare(self, self, a, b, false)));
            Log("compared " + N(compare(0, self, 111, 112, true)) + N(compare(self, 0, 111, 112, true)));
        }
    });
}

DIFF_TEST(TSWinProcPhoneBookParty_Accept, 0x6e1b9b)
{
    PhoneStands stands;
    CompareParty(ctx, "accept", "ids: 12 -16", [](PartyWorld &w) { w.stackObject.ids->reserve(20); },
                 [&ctx](Subject<Party> &dialog, PartyWorld &world) {
                     Log("unattached " + N(dialog.Call<bool>(26)));
                     OpenBeforeModal(dialog, world);
                     for (uint32_t id : {112u, 116u, 111u}) {
                         Click(dialog, world, 0xaaaa);
                         Log(world.stackObject.IdsText() + ", state " + N(static_cast<int32_t>(dialog->mState)));
                         Member(ctx, dialog, 0x6e199d, &Party::AddToInvited, id);
                     }
                     Click(dialog, world, 0xaaaa);
                     Log(world.stackObject.IdsText());
                     world.DropIds();
                     Log("without a list " + N(dialog.Call<bool>(26)));
                     dialog->mStackObject = nullptr;
                     Log("without an object " + N(dialog.Call<bool>(26)));
                     Log("phone book dialog at +" +
                         N(static_cast<int32_t>(U(dialog.CallFace<void *>(0x124, 3)) - U(dialog.get()))));
                 });
}

// ---- cTSWinProcPhoneBookServices and cTSWinProcPhoneServices ---------------------------------------------------------

namespace {

struct ServicesWorld : PhoneWorld {
    PhoneList list{"list", 0x4000};
    FontText instruction{"instruction", 0x1000}, name{"name", 0x2000};
    Bitmap picture{"picture", 0x3001};
    Buffer pictureMask{"pictureMask", 48, 50};
    Service *nameless;

    explicit ServicesWorld(difftest::Context &ctx) : PhoneWorld(ctx)
    {
        scripts[BookServices::kDialogScript] = &dialog;
        for (Control *control : std::initializer_list<Control *>{&list, &instruction, &name, &picture}) Place(*control);
        picture.image = &pictureMask;
        watched.push_back(&pictureMask);
        list.dialog = &dialog;
        AddServiceObject(21, "Plumber", false);
        AddServiceObject(22, "Gardener", true);
        nameless = &AddServiceObject(23, "", false);
        AddServiceObject(-24, "Baker", false);
        lotObjectById[25] = &Make<ServiceObject>("object25", nullptr);
        stackObject.SetIds({21, 22, 23, 99, -24, 25});
        // The phone's services, by definition.
        records[0x00150001] = &Make<Service>("plumbers", "Plumbers", false);
        records[0x8016fffe] = &Make<Service>("gardeners", "Gardeners", true);
        records[0x00000003] = &Make<Service>("bakers", "Bakers", false);
    }
    void UseDefinitions() { stackObject.SetIds({1, 0x15, -2, -0x7fea, 9, 9, 3, 0, 7}); }
};

const std::function<void(ServicesWorld &)> kServicesAsTheyAre = [](ServicesWorld &) {};

template <class T> void LogServices(Subject<T> &dialog, ServicesWorld &world)
{
    Log(Names({dialog->mList.Get(), dialog->mInstruction.Get(), dialog->mName.Get(), dialog->mPicture.Get(),
               dialog->mPictureMask.Get()}));
    LogDialog(dialog.get());
    world.list.LogRows();
}

const Variant<ServicesWorld> kServicesVariants[] = {
    {"as it is", kServicesAsTheyAre},
    {"no globals", [](ServicesWorld &w) { w.cells.Set(0x10cc288, nullptr); }},
    {"no objects", [](ServicesWorld &w) { w.objectsObj = nullptr; }},
    {"no definitions", [](ServicesWorld &w) { w.definitionsObj = nullptr; }},
    {"no properties but the row height", [](ServicesWorld &w) { w.KeepOnlyRowHeight(); }},
    {"no texts", [](ServicesWorld &w) { w.Remove(w.instruction), w.Remove(w.name); }},
    {"no picture", [](ServicesWorld &w) { w.Remove(w.picture); }},
    {"no picture mask", [](ServicesWorld &w) { w.picture.image = nullptr; }},
    {"no UI services", [](ServicesWorld &w) { w.cells.Set(0x10cc2a0, nullptr); }},
    {"no picture service", [](ServicesWorld &w) { w.havePictureService = false; }},
    {"no pictures", [](ServicesWorld &w) { w.portraitWidth = 0, w.catalogPicture = PhoneWorld::Picture::kNone; }},
    {"ready-made pictures", [](ServicesWorld &w) { w.catalogPicture = PhoneWorld::Picture::kPrebuilt; }},
    {"pictures that failed", [](ServicesWorld &w) { w.catalogPicture = PhoneWorld::Picture::kFailedWithOne; }},
    {"no accept button", [](ServicesWorld &w) { w.Remove(w.accept); }},
    {"no names in the list", [](ServicesWorld &w) { w.list.textsKnown = false; }},
};

// Every service picked in turn, and what the class does with parts of the dialog missing.
template <class T> void ChooseServices(difftest::Context &ctx, Subject<T> &dialog, ServicesWorld &world)
{
    const auto selected = [&] { Log("key " + X(Member(ctx, dialog, 0x6df60a, &BookServices::GetSelectedKey))); };
    const auto add = [&](Obj *service, uint32_t key) {
        Member(ctx, dialog, 0x6df451, &BookServices::AddService, reinterpret_cast<cITSObjectSelector *>(service), key);
    };
    selected();
    if (std::is_same_v<T, PhoneServices>) world.UseDefinitions();
    OpenBeforeModal(dialog, world);
    LogServices(dialog, world);
    selected();
    for (int32_t row = static_cast<int32_t>(world.list.rows.size()) - 1; row >= -1; --row) {
        Select(dialog, world, world.list, row);
        selected();
        Click(dialog, world, 0xaaaa);
        Log(world.stackObject.IdsText() + ", state " + N(static_cast<int32_t>(dialog->mState)));
    }
    Command(dialog, world, Dialog::kCommandListSelection, 0x4001);
    Command(dialog, world, 5, 0x4000);
    Click(dialog, world, 0xbbbb);
    Click(dialog, world, 0x1234);
    ClickWithoutWindow(dialog, 0xaaaa);

    dialog->mTexts[0].mString = "hire";
    dialog->mTexts[1].mString = "the %s";
    Log("before modal " + N(dialog.template Call<bool>(28)));
    for (uint32_t key : {5u, 0xfffffff0u})
        for (Obj *service : std::initializer_list<Obj *>{world.records[3], world.nameless, nullptr}) add(service, key);
    Select(dialog, world, world.list, 0);
    selected();
    world.list.keysKnown = false;
    selected();
    Member(ctx, dialog, 0x6df5aa, &BookServices::ClearServices);

    world.DropIds();
    dialog.template Call<void>(38);
    Log("without ids " + N(dialog.template Call<bool>(26)));
    dialog->mStackObject = nullptr;
    dialog.template Call<void>(38);
    Log("without an object " + N(dialog.template Call<bool>(26)));
    Close(dialog, world);
    LogServices(dialog, world);
    Log("without a window " + N(dialog.template Call<bool>(26)));
    dialog->mList = nullptr;
    selected();
    add(world.records[3], 5);
    Member(ctx, dialog, 0x6df5aa, &BookServices::ClearServices);
    Command(dialog, world, Dialog::kCommandListSelection, 0x4000);
    Log("phone book dialog at +" + N(static_cast<int32_t>(U(dialog.template CallFace<void *>(0x124, 3)) - U(dialog.get()))));
}

template <class T> void CompareServices(difftest::Context &ctx, const std::string &title)
{
    for (const auto &variant : kServicesVariants) {
        Compare<T, ServicesWorld>(ctx, title + ": " + variant.name, "before modal 1", variant.tweak,
                                  [&ctx](Subject<T> &dialog, ServicesWorld &world) { ChooseServices(ctx, dialog, world); });
    }
    Compare<T, ServicesWorld>(ctx, title + ": null window", "attached 0", kServicesAsTheyAre, AttachToNoWindow<T>);
    Compare<T, ServicesWorld>(ctx, title + ": no list", "loaded 1", [](ServicesWorld &w) { w.Remove(w.list); },
                              [](Subject<T> &dialog, ServicesWorld &world) {
                                  Open(dialog, world);
                                  LogServices(dialog, world);
                              });
}

template <class T> void CheckServicesLifetime(difftest::Context &ctx, const std::string &name)
{
    CheckInterfaces<T>(ctx, name, {cITSObjectDialog::kIID, cITSWinProcPhoneBookDialog::kIID,
                                   cITSWinProcPhoneBookServices::kIID, cITSWinProcPhoneServices::kIID});
    CheckDeleting<T>(ctx, name);
    CheckLifetime<T>(
        ctx, name,
        [](T &dialog, World &world) {
            FillDialog(dialog, world);
            Fill(world, dialog.mList, "list");
            Fill(world, dialog.mInstruction, "instruction");
            Fill(world, dialog.mName, "name");
            Fill(world, dialog.mPicture, "picture");
            Fill(world, dialog.mPictureMask, "pictureMask");
        },
        [](const T &dialog) {
            LogNewDialog(dialog, true);
            Log(Names({dialog.mList.Get(), dialog.mInstruction.Get(), dialog.mName.Get(), dialog.mPicture.Get(),
                       dialog.mPictureMask.Get()}));
        });
}

} // namespace

DIFF_TEST(TSWinProcPhoneBookServices_Lifetime, 0x6df30c) // and 0x6df380, 0x6df42f, 0x6df5c1, 0x6df771
{
    PhoneStands stands;
    CheckCreate(ctx, 0x6df5c1, &BookServices::Create, 0x124, sizeof(BookServices));
    CheckServicesLifetime<BookServices>(ctx, "PhoneBookServices");
}

DIFF_TEST(TSWinProcPhoneServices_Lifetime, 0x6e2882) // and 0x6e28c6, 0x6e28f3, 0x6e29c1, 0x6e2a76
{
    PhoneStands stands;
    CheckCreate(ctx, 0x6e29c1, &PhoneServices::Create, 0x13c, sizeof(PhoneServices));
    CheckServicesLifetime<PhoneServices>(ctx, "PhoneServices");
}

// And 0x6df7d7, 0x6df90a, 0x6df64b, 0x6df6a7, 0x6df512, 0x6df451, 0x6df5aa, 0x6df60a.
DIFF_TEST(TSWinProcPhoneBookServices_Choose, 0x6df90f)
{
    PhoneStands stands;
    CompareServices<BookServices>(ctx, "services");
}

DIFF_TEST(TSWinProcPhoneServices_Choose, 0x6e2915) // and 0x6e2a0a
{
    PhoneStands stands;
    CompareServices<PhoneServices>(ctx, "phone services");
    Compare<PhoneServices, ServicesWorld>(ctx, "the phone services' face", "phone book dialog at +8", kServicesAsTheyAre,
                                          [](Subject<PhoneServices> &dialog, ServicesWorld &) {
                                              Log("phone book dialog at +" +
                                                  N(static_cast<int32_t>(U(dialog.CallFace<void *>(0x13c, 3)) - U(dialog.get()))));
                                          });
    for (size_t count = 0; count <= 4; ++count) { // an odd word at the end counts for nothing, whatever is behind it
        const auto words = [count](ServicesWorld &w) {
            w.stackObject.SetIds({1, 0x15, 3, 0});
            w.stackObject.ids->resize(count);
        };
        Compare<PhoneServices, ServicesWorld>(ctx, "phone services: " + N(static_cast<int32_t>(count)) + " words", "before modal",
                                              words, [](Subject<PhoneServices> &dialog, ServicesWorld &world) {
                                                  OpenBeforeModal(dialog, world);
                                                  LogServices(dialog, world);
                                              });
    }
}

// ---- the helper that cuts a caption ----------------------------------------------------------------------------------

DIFF_TEST(UIText_ElideText, 0x74190e)
{
    svcfx::AllocatorScope allocator;
    const auto original = ctx.Original<void(__cdecl *)(cRZString *, uint32_t, int32_t, int32_t, uint32_t)>(0x74190e);
    const auto run = [&](int side, bool fits, bool haveFont, bool wrap) {
        World world(ctx);
        cRZString ellipsis("<cut>");
        Obj font("font");
        world.controls.On<35, 1>([&](const uint32_t *a) {
            Log("controls.GetString(" + X(a[0]) + ")");
            return U(static_cast<const cIGZString *>(&ellipsis));
        });
        world.controls.On<5, 1>([&](const uint32_t *a) {
            Log("controls.GetFont(" + X(a[0]) + ")");
            return haveFont ? U(&font) : 0u;
        });
        font.On<46, 6>([&](const uint32_t *a) {
            Log("font.FitRect(" + std::string(reinterpret_cast<const char *>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + "," +
                (a[2] ? "box" : "null") + "," + N(static_cast<int32_t>(a[3])) + "," + N(static_cast<int32_t>(a[4])) + "," +
                N(static_cast<int32_t>(a[5])) + ")");
            return Junk(fits);
        });
        font.On<51, 4>([&](const uint32_t *a) {
            const auto *const box = reinterpret_cast<const int32_t *>(a[2]);
            Log("font.ClipText(" + std::string(Text(a[0])) + "," + Text(a[1]) + ",{" + N(box[0]) + "," + N(box[1]) + "," +
                N(box[2]) + "," + N(box[3]) + "}," + N(a[3] & 0xff) + ")");
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("cut"));
            return 3u;
        });
        world.cells.Set(0x10f51b0, &world.controls);
        gLog.clear();
        cRZString text("a name too long");
        if (side == 0) {
            original(&text, 0x5005, 120, 24, Junk(wrap));
        } else {
            ui_text::ElideText(&text, 0x5005, 120, 24, wrap);
        }
        Log("text " + text.mString + ", font still has " + N(font.refs));
        return gLog;
    };
    for (bool fits : {false, true})
        for (bool haveFont : {true, false})
            for (bool wrap : {false, true})
                SameLogs(ctx, std::string("ElideText") + (fits ? ", fits" : "") + (haveFont ? "" : ", no font") + N(wrap),
                         run(0, fits, haveFont, wrap), run(1, fits, haveFont, wrap));
}
