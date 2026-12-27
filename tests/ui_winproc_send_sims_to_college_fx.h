#pragma once
// The scene of the tests of cTSWinProcSendSimsToCollege (lane 261225zz; tests/ui_winproc_send_sims_to_college.cpp): a
// neighbourhood of families and neighbours with their attributes and inventories, and the dialog's window with its two lists.
// tests/ui_sim_dialog_fx.h says how a case runs, tests/ui_dialog_previews_fx.h what the lists do.

#include "ui_winproc_lot_info_dialog_fx.h"

#include "ui_dialog_previews_fx.h"

#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObjectSelector.h"
#include "ui/UINameText.h"
#include "ui/cTSWinProcRequiredText.h"
#include "ui/cTSWinProcSendSimsToCollege.h"

#include <map>
#include <random>
#include <string>
#include <vector>

namespace sendsims {

using lotinfo::EditControl;
using lotinfo::GenControl;
using lotinfo::LotThing;
using lotinfo::OneIn;
using lotinfo::StandMoney;
using lotinfo::Wanted;
using nhoodlot::FullWindow;
using nhoodlot::MessageText;
using nhoodlot::OnOffButton;
using namespace simdlg;
using Dialog = cTSWinProcSendSimsToCollege;
using A = cTSWinProcSendSimsToCollegeAdapters;

inline const Entry kDeletingDestructor{0x7bdf59, 0, 5, Code(&A::DeletingDestructor)};
inline const Entry kOnGenMessage5{0x7bf5eb, 0, 6, Code(&A::OnGenMessage5)};
inline const Entry kOnGenMessage6{0x7bfe72, 0, 7, Code(&A::OnGenMessage6)};
inline const Entry kOnCommand{0x7bfd67, 0, 13, Code(&A::OnCommand)};

constexpr uint32_t kCellSimulator = 0x10cc290, kCellStateController = 0x10cc2a8;

// ---- the neighbourhood ----

// fakes: cITSFamily
struct Household : Thing {
    int32_t id, home, business;
    uint32_t kind = 1; // of neighbourhood
    uint32_t sims = 0;
    Household(const std::string &label, int32_t familyId, int32_t lot) : Thing(label), id(familyId), home(lot), business(lot)
    {
        Say(9, "ImportLotIntoGroup1", "x");
        Do(24, 1, [this](const uint32_t *a) { return a[0] == 3 ? sims : 0x99u; });
        Say(38, "SetName", "s");
        Answer(41, [this] { return uint32_t(id); });
        Answer(42, [this] { return uint32_t(home); });
        Answer(44, [this] { return uint32_t(business); });
        Say(54, "SetFunds", "d");
        Say(56, "SetField70", "d");
        Answer(57, [this] { return kind; });
        Say(58, "SetField0C", "x");
    }
};

// fakes: cITSInventoryToken
struct Token : Thing {
    std::vector<int16_t> properties;
    uint32_t guid;
    Token(const std::string &label, uint32_t kind, std::vector<int16_t> with) : Thing(label), properties(std::move(with)), guid(kind)
    {
        Answer(18, [this] { return uint32_t(properties.size()); });
        Do(25, 1, [this](const uint32_t *a) { return Point(a[0], properties.data()); });
        Do(26, 1, [this](const uint32_t *a) { return Point(a[0], properties.data() + properties.size()); });
    }
    // An iterator is a pointer, answered in the caller's memory.
    static uint32_t Point(uint32_t answer, const void *at)
    {
        Out(answer, at);
        return answer;
    }
};

// fakes: cITSInventory
struct Inventory : Thing {
    std::vector<Token *> tokens;
    std::vector<void *> list; // what the iterators run over
    explicit Inventory(const std::string &label) : Thing(label)
    {
        DoWide<25, 7>([this](const uint32_t *a) {
            Log(obj.label + ".FindToken(" + Hex(a[1]) + "," + N(int16_t(a[2])) + "," + Hex(a[3] & 0xffff) + "," + Hex(a[4] & 0xffff) +
                "," + N((a[5] & 0xff) != 0) + "," + N(int16_t(a[6])) + ")");
            size_t i = size_t(int16_t(a[2]));
            while (i < tokens.size() && tokens[i]->guid != a[1]) ++i;
            return Token::Point(a[0], list.data() + i);
        });
        Do(28, 1, [this](const uint32_t *a) { return Token::Point(a[0], list.data()); });
        Do(29, 1, [this](const uint32_t *a) { return Token::Point(a[0], list.data() + list.size()); });
    }
    void Add(Token &token)
    {
        tokens.push_back(&token);
        list.push_back(token.get());
    }
};

// fakes: cITSNeighbor, and its person data (cITSObjectSelector)
struct Sim : Thing {
    int16_t id;
    std::map<int32_t, int16_t> attributes;
    Thing person;
    bool hasPerson = true, isClosedPortal = false;
    std::string first, last;
    Sim(const std::string &label, int16_t neighborId) : Thing(label), id(neighborId), person(label + ".person")
    {
        // Of an id and of an attribute only the low half is one.
        for (const int slot : {8, 9}) Answer(slot, [this] { return 0xcd0000u | uint16_t(id); });
        Answer(10, [this] { return hasPerson ? U(person.get()) : 0u; });
        Answer(15, [this] { return PersonDataId(); });
        Do(16, 1, [this](const uint32_t *a) { return 0xab0000u | uint16_t(attributes[int32_t(a[0])]); });
        person.Answer(39, [this] { return Al(isClosedPortal); });
        // Counted: the copies are the dialog's.
        person.On(49, 1, [this](void *, const uint32_t *a) { return Give(a[0], first); });
        person.On(51, 1, [this](void *, const uint32_t *a) { return Give(a[0], last); });
    }
    uint32_t PersonDataId() const { return 0x5000u - uint32_t(id); }
    static uint32_t Give(uint32_t out, const std::string &text)
    {
        reinterpret_cast<cIGZString *>(out)->FromChar(text.c_str());
        return Al(true);
    }
};

// A list box whose rows can be taken away.
struct StudentList : ListThing {
    StudentList(const std::string &name, uint32_t id) : ListThing(name, id)
    {
        Do(27, 1, [this](const uint32_t *a) {
            Log(obj.label + ".RemoveRow(" + N(int32_t(a[0])) + ")");
            if (a[0] >= rows.size()) return Al(false);
            rows.erase(rows.begin() + int32_t(a[0]));
            selected = -1;
            return Al(true);
        });
    }
};

// ---- the scene ----

struct CollegeScene : ListScene {
    Dialog *d = nullptr;
    // fakes: cIGZCursorManager, cITSNeighborhood, cITSNeighborhoodInfo, cITSNeighborhoodManager, cITSGameStateController,
    // cITSFamilyManager, cITSNeighborManager, cITSNeighborhoodGroupData, cITSSimulator, cITSConstants, cITSWinProcRequiredText
    Thing cursors{"cursors"}, neighborhood{"neighborhood"}, here{"here"}, mainInfo{"mainInfo"}, neighborhoods{"neighborhoods"},
        controller{"controller"}, families{"families"}, neighbors{"neighbors"}, groups{"groups"}, simulator{"simulator"},
        tuning{"tuning"}, field{"field"};
    Household newFamily{"newFamily", 77, 0};
    Thing plumbob{"plumbob"}, mask{"mask"}; // fakes: cIGZBuffer
    OnOffButton add{"add", Dialog::kAddButton}, takeBack{"takeBack", Dialog::kTakeBackButton};
    StudentList available{"available", Dialog::kAvailableList}, chosen{"chosen", Dialog::kChosenList};
    EditControl prompt{"prompt", Dialog::kPrompt};
    GenControl fieldHost{"fieldHost", Dialog::kFamilyNameField};
    FullWindow frame{"frame", Dialog::kPortraitFrame}, studentName{"studentName", Dialog::kStudentName},
        studentMoney{"studentMoney", Dialog::kStudentScholarship}, totalMoney{"totalMoney", Dialog::kTotalScholarship};
    lotinfo::BitmapControl maskPicture{"maskPicture", 0x9001}, portrait{"portraitPicture", 0x9002};
    std::map<int16_t, Sim *> sims;
    std::map<int32_t, Household *> households;
    std::map<int32_t, LotThing *> lots;
    std::map<int32_t, Inventory *> inventories;
    bool hasNeighborhoods = true, hasHere = true, hasMain = true, hasCaption = true, hasFieldClass = true, hasFieldProc = true,
         hasNeighbors = true, hasFamilies = true, hasTuning = true, createsFamily = true, hasMask = true, hasPlumbob = true;
    uint32_t hereKind = 2, minimumGrades = 3, baseScholarship = 1000;
    std::string typedName = "  The Smiths ";
    std::function<void()> whileModal;
    uint32_t modalAnswer = 1;
    cRZString gameTitle, hereName, prefix, mainName;

    CollegeScene(difftest::Context &context, int whichSide, bool directRoute) : ListScene(context, whichSide, directRoute)
    {
        for (Thing *t : {&cursors, &neighborhood, &here, &mainInfo, &neighborhoods, &controller, &families, &neighbors, &groups,
                         &simulator, &tuning, &field, static_cast<Thing *>(&newFamily), &plumbob, &mask, static_cast<Thing *>(&add),
                         static_cast<Thing *>(&add.window), static_cast<Thing *>(&takeBack), static_cast<Thing *>(&takeBack.window),
                         static_cast<Thing *>(&available), static_cast<Thing *>(&available.window), static_cast<Thing *>(&chosen),
                         static_cast<Thing *>(&chosen.window), static_cast<Thing *>(&prompt), static_cast<Thing *>(&fieldHost),
                         static_cast<Thing *>(&frame), static_cast<Thing *>(&studentName), static_cast<Thing *>(&studentMoney),
                         static_cast<Thing *>(&totalMoney), static_cast<Thing *>(&maskPicture), static_cast<Thing *>(&portrait)})
            Know(*t);
        style["kListBoxIconPlumbob"] = "14";
        gameTitle.FromChar("game title");
        hereName.FromChar("the university, with a long name");
        prefix.FromChar("N001");
        mainName.FromChar("the main neighbourhood");
        cells.Set(kCellSimulator, simulator.get());
        cells.Set(kCellStateController, controller.get());
        SetUpServices();
        SetUpNeighborhood();
        SetUpWindow();
    }
    Thing *Image(uint32_t instance) override
    {
        if (instance == 0x14) return hasPlumbob ? &plumbob : nullptr;
        return ListScene::Image(instance);
    }
    // With a place for a name, for those that are formats.
    std::string TableText(uint32_t table, uint32_t entry) override { return "%s in text " + Hex(table) + "/" + Hex(entry); }

    void SetUpServices()
    {
        winMgr.Answer(33, [this] { return U(cursors.get()); });
        winMgr.On(42, 1, [this](void *, const uint32_t *a) {
            Log("winMgr.DoModal(" + Tag(a[0]) + ") " + Running());
            if (whileModal) whileModal();
            return modalAnswer;
        });
        cursors.Say(12, "PushAutoCursor", "x");
        cursors.Say(13, "PopAutoCursor");
        messages.Do(4, 2, [](const uint32_t *a) {
            Log(((a[1] & 0xff) != 0 ? "post at once " : "post ") + MessageText(a[0]));
            return Al(true);
        });
        toolbar.Say(82, "ShowDialog", "ssxxp");
        toolbar.Answer(45, [this] { return U(&gameTitle); });
        com.Do(3, 3, [this](const uint32_t *a) {
            Log("GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (!hasFieldClass) return Al(false);
            field.HandOut(a[2]);
            return Al(true);
        });
        field.On(5, 1, [this](void *, const uint32_t *a) { return Sim::Give(a[0], typedName); });
        field.Say(9, "SetTarget", "p");
        field.Say(10, "TakeFocus");
        field.Answer(11, [this] { return U(field.get()); });
        simulator.Answer(64, [this] { return hasTuning ? U(tuning.get()) : 0u; });
        tuning.Do(6, 2, [this](const uint32_t *a) {
            const uint32_t value = a[0] == 1 ? baseScholarship : a[0] == 2 ? minimumGrades : 0xbadu;
            std::memcpy(reinterpret_cast<void *>(a[1]), &value, 4);
            return Al(true);
        });
        ui.thumbnails.Say(8, "RemoveFamilyThumbnail", "x");
        // Taking the procedure away tells it that its window goes.
        host.On(7, 1, [this, take = host.obj.handlers[7]](void *self, const uint32_t *a) {
            if (a[0] != 0) return take(self, a);
            Log("host.SetWinProc(null)");
            void *const procedure = window.winProc;
            if (procedure == nullptr) return Al(true);
            WindowMessage message{};
            cc_test::CallSlot<bool>(procedure, 7, window.get(), &message);
            window.DropWinProc();
            return Al(true);
        });
    }

    void SetUpNeighborhood()
    {
        globals.Answer(6, [this] { return U(neighborhood.get()); });
        globals.Answer(7, [this] { return U(groups.get()); });
        globals.Answer(8, [this] { return hasNeighborhoods ? U(neighborhoods.get()) : 0u; });
        globals.Answer(9, [this] { return hasFamilies ? U(families.get()) : 0u; });
        globals.Answer(10, [this] { return hasNeighbors ? U(neighbors.get()) : 0u; });
        globals.Answer(23, [this] { return U(controller.get()); });
        controller.Answer(6, [this] { return hasHere ? U(here.get()) : 0u; });
        here.Answer(4, [this] { return U(&hereName); });
        here.Answer(8, [this] { return U(&prefix); });
        here.Answer(18, [this] { return hereKind; });
        mainInfo.Answer(4, [this] { return U(&mainName); });
        neighborhoods.Do(10, 1, [this](const uint32_t *a) {
            return hasMain && prefix.CompareTo(reinterpret_cast<const char *>(a[0]), true) == 0 ? U(mainInfo.get()) : 0u;
        });
        groups.Do(18, 1, [this](const uint32_t *a) { return Find(lots, int32_t(a[0])); });
        neighborhood.Do(57, 1, [this](const uint32_t *a) { return Find(lots, int32_t(a[0])); });
        neighborhood.Do(39, 1, [this](const uint32_t *a) { return Find(inventories, int32_t(int16_t(a[0]))); });
        neighbors.Do(15, 2, [this](const uint32_t *a) {
            const auto next = sims.upper_bound(int16_t(a[0]));
            return 0xcd0000u | uint16_t(next == sims.end() ? 0 : next->first);
        });
        neighbors.Do(16, 2, [this](const uint32_t *a) { return Find(sims, int16_t(a[0])); });
        families.Do(10, 1, [this](const uint32_t *a) {
            for (const auto &[id, household] : households)
                if (household->home == int32_t(a[0])) return U(household->get());
            return 0u;
        });
        families.Do(11, 1, [this](const uint32_t *a) { return Find(households, int32_t(a[0])); });
        families.Do(13, 2, [this](const uint32_t *a) {
            Log("families.CreateFamily(" + N(int32_t(a[1])) + ")");
            if (createsFamily) newFamily.HandOut(a[0]);
            return Al(createsFamily);
        });
        families.Say(15, "RemoveEmptyFamilies");
        families.Say(17, "AddNeighborToFamily", "ppp");
        families.Do(18, 2, [this](const uint32_t *a) {
            Log("families.RemoveNeighborFromFamily(" + Tag(a[0]) + "," + Tag(a[1]) + ")");
            for (const auto &[id, household] : households)
                if (U(household->get()) == a[1] && household->sims != 0) --household->sims;
            return 1u;
        });
    }
    template <class Map> static uint32_t Find(const Map &map, typename Map::key_type key)
    {
        const auto it = map.find(key);
        return it == map.end() ? 0u : U(it->second->get());
    }

    void SetUpWindow()
    {
        window.directParts[{Dialog::kAddButton, cIGZWinBtn::kIID}] = &add;
        window.directParts[{Dialog::kTakeBackButton, cIGZWinBtn::kIID}] = &takeBack;
        window.directParts[{Dialog::kPortraitFrame, ::cIGZWin::kIid}] = &frame;
        window.parts[{Dialog::kPrompt, cIGZWinTextEdit::kIID}] = &prompt;
        window.parts[{Dialog::kFamilyNameField, cIGZWinGen::kIID}] = &fieldHost;
        for (StudentList *const list : {&available, &chosen}) {
            window.parts[{list->window.id, cITSWinListBox::kIid}] = list;
            // The dialog hears of a selection once it is the window's.
            list->onSelect = [this, list] {
                if (window.winProc == nullptr) return;
                WindowMessage message = Message(WindowMessage::kCommand, nhood_preview::kCommandRowSelected, list->window.id);
                cc_test::CallSlot<bool>(object, kOnCommand.slot, window.get(), &message);
            };
        }
        for (FullWindow *const text : {&studentName, &studentMoney, &totalMoney}) window.children[text->id] = text;
        frame.directParts[{0x9001, cIGZWinBitmap::kIID}] = &maskPicture;
        frame.directParts[{0x9002, cIGZWinBitmap::kIID}] = &portrait;
        maskPicture.Do(5, 2, [this](const uint32_t *a) {
            if (!hasMask) return Al(false);
            mask.HandOut(a[1]);
            return Al(true);
        });
        mask.Answer(9, [] { return 64u; });
        mask.Answer(10, [] { return 48u; });
        fieldHost.Do(9, 2, [this](const uint32_t *a) {
            Log("fieldHost.GetWinProcInterface(" + Hex(a[0]) + ")");
            if (!hasFieldProc) return Al(false);
            field.HandOut(a[1]);
            return Al(true);
        });
    }

    // ---- who lives here ----

    Household &AddHousehold(int32_t id, int32_t lot)
    {
        Household &made = New<Household>("family" + N(id), id, lot);
        households[id] = &made;
        if (lots.find(lot) == lots.end()) lots[lot] = &New<LotThing>("lot" + N(lot), lot);
        return made;
    }
    // A teenager of the family who may go.
    Sim &AddSim(int16_t id, int16_t family, const std::string &first, const std::string &last)
    {
        Sim &made = New<Sim>("sim" + N(id), id);
        Know(made.person);
        made.first = first;
        made.last = last;
        made.attributes = {{0x38, 5}, {0x3a, 0x10}, {0x3d, family}, {0x44, 0}, {0xa5, 0}};
        sims[id] = &made;
        const auto household = households.find(family);
        if (household != households.end()) ++household->second->sims;
        return made;
    }
    void GiveToken(int16_t sim, uint32_t guid, std::vector<int16_t> properties)
    {
        Inventory *&inventory = inventories[sim];
        if (inventory == nullptr) inventory = &New<Inventory>("inventory" + N(sim));
        inventory->Add(New<Token>("token", guid, std::move(properties)));
    }

    // ---- the dialog ----

    void Make()
    {
        Build(Dialog::kSize, 0x7bdd34, cTSWinProcSendSimsToCollege_Constructor, "dialog", {8, 0xc});
        d = static_cast<Dialog *>(static_cast<cRZWinProc4 *>(object));
        d->mRowHeight = d->mNewFamilyId = d->mBaseScholarship = 0;
    }
    // With its window, whose selections it hears of.
    void MakeLoaded()
    {
        Make();
        window.winProc = object;
        WindowMessage created{};
        CallBool("comes", kOnGenMessage5, window.As<ifaces::cIGZWin>(), &created);
    }
    void Select(StudentList &list, int32_t row) { cc_test::CallSlot<bool>(list.get(), 41, row, true, true, false); }

    std::string Running() override { return "chosen " + N(int32_t(chosen.rows.size())); }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window " + Tag(d->mWindow.Get()) + " buttons " + Tag(d->mAddBtn.Get()) + " " + Tag(d->mTakeBackBtn.Get()) + " lists " +
            Tag(d->mAvailableList.Get()) + " " + Tag(d->mChosenList.Get()) + " looks " + Tag(d->mFont.Get()) + " " +
            Tag(d->mScrollbarContainer.Get()) + " " + Tag(d->mScrollbarArrows.Get()) + " " + Tag(d->mScrollbarThumb.Get()) + " " +
            Tag(d->mPlumbob.Get()) + " row " + N(int32_t(d->mRowHeight)) + " colors " + Hex(d->mColors.mSelectedRow) + " " +
            ListThing::Colors(U(d->mColors.mText)));
        Log(at + "name '" + d->mFamilyName.ToChar() + "' family " + Hex(d->mNewFamilyId) + " base " + N(int32_t(d->mBaseScholarship)));
        for (const auto &[id, info] : d->mStudents) {
            cITSUIStudentInfo *const student = info.Get();
            Log(at + "student " + Hex(id) + ": " + Hex(student->GetPersonDataId()) + " " + N(student->GetNeighborId()) + " townie " +
                N(student->IsTownie()) + " " + N(student->GetScholarship()) + " '" + student->GetFirstName()->ToChar() + "' '" +
                student->GetLastName()->ToChar() + "' '" + student->GetFullName()->ToChar() + "' refs " +
                N(int32_t(vtpair::WordAt(static_cast<cTSUIStudentInfo *>(student), 4))));
        }
        if (side == 0) Wanted::Look();
    }
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
};
inline CollegeScene &Now() { return static_cast<CollegeScene &>(*gScene); }

// ---- stand-ins: functions of other classes, ours and tested elsewhere ----

inline bool __cdecl StandGetCaption(ifaces::cIGZWin *window, uint32_t id, cIGZString *caption)
{
    Log("GetChildCaption(" + Tag(window) + "," + Hex(id) + ")");
    if (Now().hasCaption) caption->FromChar("choose who leaves %s for the university");
    return Now().hasCaption;
}
inline const cRZString *__cdecl StandJoinFullName(const cRZString *first, const cRZString *last)
{
    difftest::NotCounted notCounted;
    static cRZString joined;
    joined.FromChar((std::string(first->ToChar()) + " of the " + last->ToChar() + "s").c_str());
    return &joined;
}
inline void __cdecl StandMask(cIGZBuffer *mask, cIGZBuffer *target) { Log("ApplyAlphaMask(" + Tag(mask) + "," + Tag(target) + ")"); }

struct CollegeStands : ListStands {
    shape::StandIn getCaption{0x935140, &nhood_preview::GetChildCaption, &StandGetCaption};
    shape::StandIn joinName{0x743aef, &ui_text::JoinFullName, &StandJoinFullName};
    shape::StandIn applyMask{0x741d03, &ui_image::ApplyAlphaMask, &StandMask};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
};

// ---- random cases ----

inline const char *const kFirstNames[] = {"Ann", "ann", "Bob", "Christopher-Alexander", "Dora", "Eve"};
inline const char *const kLastNames[] = {"Smith", "smith", "Jones", "A-very-long-family-name", "Zed"};

// Some of the window's parts and of the world are missing.
inline void MixWorld(CollegeScene &s, std::mt19937 &rng)
{
    const auto rarely = [&rng] { return OneIn(rng, 12); };
    if (rarely()) s.window.directParts.erase({Dialog::kAddButton, cIGZWinBtn::kIID});
    if (rarely()) s.window.directParts.erase({Dialog::kTakeBackButton, cIGZWinBtn::kIID});
    if (rarely()) s.window.directParts.erase({Dialog::kPortraitFrame, ::cIGZWin::kIid});
    if (rarely()) s.window.parts.erase({Dialog::kPrompt, cIGZWinTextEdit::kIID});
    if (rarely()) s.window.parts.erase({Dialog::kFamilyNameField, cIGZWinGen::kIID});
    if (rarely()) s.frame.directParts.erase({0x9001, cIGZWinBitmap::kIID});
    if (rarely()) s.frame.directParts.erase({0x9002, cIGZWinBitmap::kIID});
    for (const uint32_t id : {Dialog::kStudentName, Dialog::kStudentScholarship, Dialog::kTotalScholarship})
        if (rarely()) s.window.children.erase(id);
    s.hasStyle = !rarely();
    s.hasPlumbob = !OneIn(rng, 4);
    s.fontFound = !rarely();
    s.hasHere = !rarely();
    s.hasMain = !rarely();
    s.hasNeighborhoods = !rarely();
    s.hasCaption = !rarely();
    s.hasFieldClass = !rarely();
    s.hasFieldProc = !rarely();
    s.hasTuning = !rarely();
    s.hasMask = !rarely();
    s.ui.found = !rarely();
    if (rarely()) s.cells.Set(kCellSimulator, nullptr);
    s.hereKind = rng() % 3 + 1;
    s.baseScholarship = rng() % 1000;
}

// Families, and Sims of whom most may go.
inline void Settle(CollegeScene &s, std::mt19937 &rng, int count)
{
    for (const int32_t family : {1, 2, 3, 0x7cff, 0x7d00, 0x7fff}) {
        Household &made = s.AddHousehold(family, family * 10);
        if (OneIn(rng, 8)) made.kind = 2;
        if (OneIn(rng, 8)) made.business += 1;
    }
    if (OneIn(rng, 6)) s.lots.erase(20);
    static const int16_t kFamilies[] = {1, 1, 2, 2, 3, 0x7cff, 0x7d00, 0x7fff, 0, 9, -1};
    static const int16_t kAges[] = {0x10, 0x11, 0x12, 0x10, 0x12, 0x10, 0x0f, 0x13};
    for (int i = 0; i < count; ++i) {
        const auto id = int16_t(i * 3 + 2);
        Sim &sim = s.AddSim(id, kFamilies[rng() % std::size(kFamilies)], kFirstNames[rng() % std::size(kFirstNames)],
                            kLastNames[rng() % std::size(kLastNames)]);
        sim.attributes[0x3a] = kAges[rng() % std::size(kAges)];
        sim.attributes[0x38] = OneIn(rng, 20) ? int16_t(-1) : int16_t(rng() % 8);
        if (OneIn(rng, 10)) sim.attributes[0x44] = int16_t(rng() % 4);
        if (OneIn(rng, 10)) sim.attributes[0xa5] = 1;
        sim.hasPerson = !OneIn(rng, 12);
        sim.isClosedPortal = OneIn(rng, 12);
        const auto lot = s.lots.find(sim.attributes[0x3d] * 10);
        if (lot != s.lots.end() && OneIn(rng, 8)) lot->second->owner = id;
        for (uint32_t token = rng() % 4; token > 0; --token) {
            std::vector<int16_t> properties(rng() % 6);
            for (int16_t &property : properties) property = int16_t(int32_t(rng() % 2000) - 300);
            s.GiveToken(id, OneIn(rng, 4) ? 0x4ecdb7a2 : 0x4ecdb7a1, properties);
        }
    }
}

} // namespace sendsims
