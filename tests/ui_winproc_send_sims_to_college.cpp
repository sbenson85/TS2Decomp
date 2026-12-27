// Differential tests for cTSWinProcSendSimsToCollege (lane 261225zz; src/ui/cTSWinProcSendSimsToCollege.h), the dialog that
// sends Sims to college, and for the rows of its lists (src/ui/cTSUIStudentInfo.h).
// tests/ui_winproc_send_sims_to_college_fx.h has the scene.
//
// Getters without an effect are not compared, neither how often nor in which order they are asked.
//
// Narrowings:
// - 0x7bdd34 leaves +0x4c, +0x9c and +0xa0 as its memory was; 0x7bf846, 0x7bea29 and 0x7bf616 set them before anything
//   reads them: they are set to the same on both sides before a case.
//
// Preconditions, all of them the original's:
// - 0x7be131 has the second list: 0x7be161 reads through it unchecked.
// - 0x7be9ce has the second list (0x7bea24), and its rows are students of families that exist: 0x7beb12 and 0x7bebb7 read
//   through both unchecked.
// - 0x7bfd67 has the second list when a row of the first is selected: 0x7bfdd1 reads through it unchecked.
// - 0x7bf43f's rows in the second list are students: 0x7bf581 reads through each unchecked.
// - 0x7bede6 has a control set when its script loads: 0x7bee27 reads through it unchecked.

#include "ui_winproc_send_sims_to_college_fx.h"

namespace send_sims_to_college_test {

using namespace sendsims;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSendSimsToCollege+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcSendSimsToCollege+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcSendSimsToCollege+c", Dialog::kOriginalTargetVTable, &Dialog::OwnTargetVTable},
    {"cTSUIStudentInfo+0", cTSUIStudentInfo::kOriginalVTable, &cTSUIStudentInfo::OwnVTable},
    {"cTSUIStudentInfo+8", cTSUIStudentInfo::kOriginalFaceVTable, &cTSUIStudentInfo::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x7bed89, 0, 0, Code(&A::QueryInterface)};
const Entry kDoWinProcMessage{0x7be838, 0, 3, Code(&A::DoWinProcMessage)};
const Entry kOnButtonClick{0x7bfbfb, 0, 25, Code(&A::OnButtonClick)};
const Entry kShowModal{0x7bede6, 8, 3, Code(&A::ShowModal)};
const Entry kDoMessage{0x7be802, 0xc, 3, Code(&A::DoMessage)};
const Entry kAccept{0x7bed1c, 0, -1, MemberAddress<&Dialog::Accept>()};
const Entry kCancel{0x7bed04, 0, -1, MemberAddress<&Dialog::Cancel>()};
const Entry kCanSend{0x7be131, 0, -1, MemberAddress<&Dialog::CanSend>()};
const Entry kSendStudents{0x7be9ce, 0, -1, MemberAddress<&Dialog::SendStudents>()};
const Entry kListStudents{0x7be39a, 0, -1, MemberAddress<&Dialog::ListStudents>()};
const Entry kFindStudent{0x7be970, 0, -1, MemberAddress<&Dialog::FindStudent>()};
const Entry kSetUpListBox{0x7be864, 0, -1, MemberAddress<&Dialog::SetUpListBox>()};
const Entry kAddToAvailable{0x7bdf7b, 0, -1, MemberAddress<&Dialog::AddToAvailable>()};
const Entry kAddToChosen{0x7be056, 0, -1, MemberAddress<&Dialog::AddToChosen>()};
const Entry kShowStudent{0x7bf0da, 0, -1, MemberAddress<&Dialog::ShowStudent>()};
const Entry kShowScholarships{0x7bf43f, 0, -1, MemberAddress<&Dialog::ShowScholarships>()};

ifaces::cIGZWin *WindowOf(CollegeScene &s) { return s.window.As<ifaces::cIGZWin>(); }

// ---- cTSUIStudentInfo -----------------------------------------------------------------------------------------------

using Row = cTSUIStudentInfo;
using RowA = cTSUIStudentInfoAdapters;
const Entry kRowQueryInterface{0x7bed44, 0, 0, Code(&RowA::QueryInterface)};
const Entry kRowDeletingDestructor{0x7bdf3a, 0, 3, Code(&RowA::DeletingDestructor)};

struct RowScene : Scene {
    Row *row = nullptr;
    Thing other{"other"}; // fakes: cITSUIStudentInfo
    cRZString otherFirst, otherLast;
    RowScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        Know(other);
        other.Answer(5, [this] { return U(static_cast<cIGZString *>(&otherFirst)); });
        other.Answer(6, [this] { return U(static_cast<cIGZString *>(&otherLast)); });
    }
    void Make()
    {
        Build(Row::kSize, 0x7bdc5d, cTSUIStudentInfo_Constructor, "row", {8});
        row = static_cast<Row *>(static_cast<rz::cRZUnknown *>(object));
    }
    // The game folds these bodies with other classes', so there is no function of ours to call: through the vtable only.
    template <class R, class... Args> R Folded(int slot, Args... args)
    {
        difftest::AllocationCounter counter;
        R answer = cc_test::CallSlot<R>(Face(8), slot, args...);
        blocks += long(counter.Blocks());
        return answer;
    }
    void Fill(const char *first, const char *last, const char *full)
    {
        const cRZString names[] = {cRZString(first), cRZString(last), cRZString(full)};
        for (int i = 0; i < 3; ++i) {
            const void *const set = Folded<const void *>(12 + i, static_cast<const cIGZString *>(&names[i]));
            Log("answers the text at +" + Hex(U(set) - U(object)));
        }
        cc_test::CallSlot<void>(Face(8), 10, 0x12345678u);
        cc_test::CallSlot<void>(Face(8), 11, -7);
        cc_test::CallSlot<void>(Face(8), 15, true);
        cc_test::CallSlot<void>(Face(8), 16, -2500);
    }
    void DumpFields(const std::string &at) override
    {
        Log(at + Hex(row->mPersonDataId) + " " + N(row->mNeighborId) + " " + N(row->mScholarship) + " " + N(row->mIsTownie) + " '" +
            row->mFirstName.ToChar() + "' '" + row->mLastName.ToChar() + "' '" + row->mFullName.ToChar() + "'");
    }
    static const Entry &DeletingEntry() { return kRowDeletingDestructor; }
};

DIFF_TEST(StudentInfo_Constructor, 0x7bdc5d)
{
    Stands stands;
    Both<RowScene>(ctx, "made", [](RowScene &s) { s.Make(); });
}

// Covers 0x7bdde2
// Covers 0x7bdf3a
DIFF_TEST(StudentInfo_Destructors, 0x7bdde2)
{
    Stands stands;
    DestroyedEitherWay<RowScene>(ctx, 0x7bdde2, cTSUIStudentInfo_Destructor, kRowDeletingDestructor, [](RowScene &s) {
        s.Make();
        s.Fill("a first name of some length", "a last name of some length", "a full name of some length");
    });
}

DIFF_TEST(StudentInfo_QueryInterface, 0x7bed44)
{
    Stands stands;
    Both<RowScene>(ctx, "interfaces", [](RowScene &s) {
        s.Make();
        for (const uint32_t iid : {0xaeb96203u, 1u, 0u, 0xffffffffu, 0xaeb96204u}) {
            void *found = nullptr;
            s.CallBool("query", kRowQueryInterface, iid, &found);
            Log(Hex(iid) + ": " + Tag(found));
        }
        s.CallBool("nowhere", kRowQueryInterface, 0xaeb96203u, static_cast<void **>(nullptr));
    });
}

// The slots that the game folds with other classes'.
// Covers 0x7bedde
// Covers 0x7bedd6
// Covers 0x6f741a
// Covers 0x209e20
// Covers 0x435260
// Covers 0x474200
DIFF_TEST(StudentInfo_Slots, 0x7be33f)
{
    Stands stands;
    uint64_t orders[3] = {};
    for (const char *const first : kFirstNames) {
        for (const char *const last : kLastNames) {
            Both<RowScene>(ctx, std::string("row ") + first + " " + last, [&](RowScene &s) {
                s.Make();
                s.Fill(first, last, "a full name of some length");
                Log("ids " + Hex(s.Folded<uint32_t>(3)) + " " + N(s.Folded<int32_t>(4)) + " townie " + N(s.Folded<bool>(8)) + " " +
                    N(s.Folded<int32_t>(9)));
                for (const int slot : {5, 6, 7}) Log(s.Folded<const cIGZString *>(slot)->ToChar());
                for (const char *const otherFirst : kFirstNames) {
                    for (const char *const otherLast : kLastNames) {
                        s.otherFirst.FromChar(otherFirst);
                        s.otherLast.FromChar(otherLast);
                        const int8_t order = s.Folded<int8_t>(17, s.other.get());
                        ++orders[order < 0 ? 0 : order > 0 ? 2 : 1];
                        Log(std::string("to ") + otherFirst + " " + otherLast + ": " + N(order));
                    }
                }
                Log("to nobody: " + N(s.Folded<int8_t>(17, static_cast<void *>(nullptr))));
            });
        }
    }
    for (const uint64_t order : orders) fuzz::RequireOccurred(ctx, "each order of two rows", order);
}

// ---- cTSWinProcSendSimsToCollege ------------------------------------------------------------------------------------

DIFF_TEST(SendSims_Constructor, 0x7bdd34)
{
    CollegeStands stands;
    Both<CollegeScene>(ctx, "made", [](CollegeScene &s) { s.Make(); });
}

// Covers 0x7bde22
// Covers 0x7bdf59
DIFF_TEST(SendSims_Destructors, 0x7bde22)
{
    CollegeStands stands;
    DestroyedEitherWay<CollegeScene>(ctx, 0x7bde22, cTSWinProcSendSimsToCollege_Destructor, kDeletingDestructor,
                                     [](CollegeScene &s) { s.Make(); });
    DestroyedEitherWay<CollegeScene>(ctx, 0x7bde22, cTSWinProcSendSimsToCollege_Destructor, kDeletingDestructor, [](CollegeScene &s) {
        s.AddHousehold(1, 10);
        for (const int16_t id : {int16_t(1), int16_t(2), int16_t(3)}) s.AddSim(id, 1, "Christopher-Alexander", "A-very-long-family-name");
        s.MakeLoaded();
        s.AddProperties(s.d->mProperties);
        s.d->mFamilyName.FromChar("a family name of some length");
        gLog.clear();
    });
}

DIFF_TEST(SendSims_QueryInterface, 0x7bed89)
{
    CollegeStands stands;
    Both<CollegeScene>(ctx, "interfaces", [](CollegeScene &s) {
        s.Make();
        for (const uint32_t iid : {0xcea64459u, 0x22e85d8eu, 1u, 0u, 0xffffffffu, 0xcea6445au, 0x65297976u, 0x452294aau}) {
            void *found = nullptr;
            s.CallBool("query", kQueryInterface, iid, &found);
            Log(Hex(iid) + ": " + Tag(found));
        }
        s.CallBool("nowhere", kQueryInterface, 0xcea64459u, static_cast<void **>(nullptr));
    });
}

DIFF_TEST(SendSims_OnGenMessage5, 0x7bf5eb)
{
    CollegeStands stands;
    const Wanted wanted(ctx, {"available.AddImageRow(plumbob", "available.AddTextRow(", "available.Sort", " is -", "prompt.SetText('choose who",
                              "fieldHost.SetWinProc(field)", "field.SetTarget(dialog+12)", "chosen.AddSortCriterion(0,1)",
                              "add.win.SetFlag(0x2,false)", "takeBack.win.SetFlag(0x2,false)", "totalMoney.SetCaption("});
    for (const uint32_t seed : fuzz::Seeds(120)) {
        Both<CollegeScene>(ctx, "window comes, seed " + N(int32_t(seed)), [seed](CollegeScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            Settle(s, rng, int(rng() % 12));
            const bool hasLists = !OneIn(rng, 12);
            if (!hasLists) s.window.parts.erase({Dialog::kChosenList, cITSWinListBox::kIid});
            if (!hasLists || OneIn(rng, 12)) s.window.parts.erase({Dialog::kAvailableList, cITSWinListBox::kIid});
            if (OneIn(rng, 20)) {
                s.Make();
                WindowMessage created{};
                s.CallBool("no window comes", kOnGenMessage5, static_cast<ifaces::cIGZWin *>(nullptr), &created);
                return;
            }
            s.MakeLoaded();
        });
    }
}

DIFF_TEST(SendSims_OnGenMessage6, 0x7bfe72)
{
    CollegeStands stands;
    const Wanted wanted(ctx, {"add.Release", "font.Release"});
    for (const uint32_t seed : fuzz::Seeds(20)) {
        Both<CollegeScene>(ctx, "window goes, seed " + N(int32_t(seed)), [seed](CollegeScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            Settle(s, rng, int(rng() % 12));
            s.MakeLoaded();
            WindowMessage gone{};
            gLogRefs = true;
            s.CallBool("goes", kOnGenMessage6, WindowOf(s), &gone);
            gLogRefs = false;
        });
    }
}

// Covers 0x7bed04
DIFF_TEST(SendSims_DoWinProcMessage, 0x7be838)
{
    CollegeStands stands;
    Both<CollegeScene>(ctx, "messages", [](CollegeScene &s) {
        s.Make();
        s.CallBool("cancels without a window", kCancel);
        s.CallBool("accepts without a window", kAccept);
        for (const bool loaded : {false, true}) {
            if (loaded) {
                WindowMessage created{};
                s.CallBool("comes", kOnGenMessage5, WindowOf(s), &created);
            }
            for (const uint32_t id : {5u, 4u, 0x11u, 0x10u, 3u, 0x1cu, 0x6u}) {
                for (const uint32_t key : {0x1bu, 0xdu, 0x41u}) {
                    WindowMessage message = Message(id, key, 7, 1);
                    s.CallBool("told", kDoWinProcMessage, WindowOf(s), &message);
                }
            }
        }
        s.CallBool("cancels", kCancel);
    });
}

DIFF_TEST(SendSims_DoMessage, 0x7be802)
{
    CollegeStands stands;
    const Wanted wanted(ctx, {"name 'The Smiths'"});
    for (const char *const name : {"", "   ", "  The Smiths ", "Smith", "a family name of some length"}) {
        Both<CollegeScene>(ctx, std::string("typed ") + name, [name](CollegeScene &s) {
            s.Make();
            s.typedName = name;
            for (const uint32_t id : {3u, 5u}) {
                for (const uint32_t command : {0xccc9df07u, 0xad2c777au}) {
                    for (const bool hasField : {false, true}) {
                        cGZMessage message{};
                        message.mId = id;
                        message.mData1 = command;
                        message.mData3 = hasField ? U(s.field.get()) : 0;
                        s.CallBool("told", kDoMessage, &message);
                    }
                }
            }
        });
    }
}

DIFF_TEST(SendSims_ListStudents, 0x7be39a)
{
    CollegeStands stands;
    const Wanted wanted(ctx, {"townie 1", "townie 0", "FindToken(0x4ecdb7a1,0,", "FindToken(0x4ecdb7a1,1,"});
    for (const uint32_t seed : fuzz::Seeds(150)) {
        Both<CollegeScene>(ctx, "who may go, seed " + N(int32_t(seed)), [seed](CollegeScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            Settle(s, rng, int(rng() % 24));
            if (OneIn(rng, 10)) s.hasNeighbors = false;
            if (OneIn(rng, 10)) s.hasFamilies = false;
            s.minimumGrades = rng() % 7;
            s.Make();
            s.d->mBaseScholarship = s.baseScholarship;
            s.CallVoid("lists", kListStudents);
            s.Dump("listed");
            s.sims.erase(5);
            s.CallVoid("lists again", kListStudents);
        });
    }
}

// Covers 0x7be970
// Covers 0x7bdf7b
// Covers 0x7be056
DIFF_TEST(SendSims_Rows, 0x7be98f)
{
    using Compare = int8_t(__cdecl *)(uint32_t, uint32_t, uint32_t, uint32_t, bool);
    CollegeStands stands;
    const Wanted wanted(ctx, {"found one", "found nobody", "chosen.AddImageRow(", "chosen.AddTextRow("});
    for (const uint32_t seed : fuzz::Seeds(40)) {
        Both<CollegeScene>(ctx, "rows, seed " + N(int32_t(seed)), [&ctx, seed](CollegeScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            Settle(s, rng, 10);
            if (OneIn(rng, 5)) s.Make();
            else s.MakeLoaded();
            const Compare compare = s.side == 0 ? ctx.Original<Compare>(0x7be98f) : &Dialog::CompareRows;
            const uint32_t self = U(s.object);
            for (int i = 0; i < 12; ++i) {
                const uint32_t a = 0x5000 - rng() % 34, b = 0x5000 - rng() % 34;
                auto *const student = s.Call<cITSUIStudentInfo *>(kFindStudent, a);
                Log(student ? "found one " + Hex(student->GetPersonDataId()) : "found nobody");
                s.CallBool("to the one", kAddToAvailable, a);
                s.CallBool("to the other", kAddToChosen, b);
                Log("order " + N(compare(self, self, a, b, true)) + " " + N(compare(self, self, b, a, false)) + " " +
                    N(compare(0, self, a, b, true)) + " " + N(compare(self, 0, a, b, true)));
            }
        });
    }
}

DIFF_TEST(SendSims_SetUpListBox, 0x7be864)
{
    CollegeStands stands;
    for (const bool styled : {false, true}) {
        Both<CollegeScene>(ctx, "a list, styled " + N(styled), [styled](CollegeScene &s) {
            s.hasStyle = styled;
            s.Make();
            void *list = nullptr;
            s.CallBool("without a window", kSetUpListBox, uint32_t(Dialog::kChosenList), uint32_t(cITSWinListBox::kIid), &list);
            WindowMessage created{};
            s.CallBool("comes", kOnGenMessage5, WindowOf(s), &created);
            s.CallBool("sets up", kSetUpListBox, uint32_t(Dialog::kChosenList), uint32_t(cITSWinListBox::kIid), &list);
            Log(Tag(list));
            list = nullptr;
            s.CallBool("no such list", kSetUpListBox, 0x7000u, uint32_t(cITSWinListBox::kIid), &list);
            s.CallBool("no such interface", kSetUpListBox, uint32_t(Dialog::kChosenList), 0x1234u, &list);
            Log(Tag(list));
        });
    }
}

// The player selects, adds and takes back.
// Covers 0x7bfbfb
// Covers 0x7bf43f
DIFF_TEST(SendSims_Commands, 0x7bfd67)
{
    CollegeStands stands;
    const Wanted wanted(ctx, {"available.RemoveRow(", "chosen.RemoveRow(", "add.win.SetFlag(0x2,true)", "takeBack.win.SetFlag(0x2,true)",
                              "ApplyAlphaMask(mask,picture)", "frame.Hide()", "studentName.SetCaption('')", "studentMoney.SetCaption(",
                              "toolbar.ShowDialog(", "EndModal(window,0x0)", "EndModal(window,0x1)", "chosen 8"});
    for (const uint32_t seed : fuzz::Seeds(250)) {
        Both<CollegeScene>(ctx, "commands, seed " + N(int32_t(seed)), [seed](CollegeScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            const bool many = OneIn(rng, 5);
            Settle(s, rng, many ? 40 : 8);
            s.hasStyle = true;
            if (OneIn(rng, 20)) s.window.parts.erase({Dialog::kAvailableList, cITSWinListBox::kIid});
            s.MakeLoaded();
            s.d->mFamilyName.FromChar(OneIn(rng, 4) ? "" : OneIn(rng, 4) ? "a/b" : "Smith");
            for (int i = 0; i < (many ? 24 : 8); ++i) {
                StudentList &list = OneIn(rng, many ? 9 : 3) ? s.chosen : s.available;
                if (!list.rows.empty() && !OneIn(rng, 6)) s.Select(list, int32_t(rng() % list.rows.size()));
                static const uint32_t kOthers[] = {Dialog::kAcceptButton, Dialog::kCancelButton, 0x3000, Dialog::kTakeBackButton};
                const uint32_t button = OneIn(rng, many ? 9 : 3) ? kOthers[rng() % std::size(kOthers)] : uint32_t(Dialog::kAddButton);
                WindowMessage message = nhood_preview::ButtonClick(button);
                if (OneIn(rng, 12)) message.param1 = OneIn(rng, 2) ? 5 : int32_t(nhood_preview::kCommandRowSelected);
                if (message.param1 == 5 && OneIn(rng, 2)) message.param2 = OneIn(rng, 2) ? Dialog::kAvailableList : Dialog::kChosenList;
                Log("command " + Hex(uint32_t(message.param1)) + " " + Hex(uint32_t(message.param2)));
                if (OneIn(rng, 2)) s.CallBool("command", kOnCommand, WindowOf(s), &message);
                else s.CallBool("click", kOnButtonClick, OneIn(rng, 10) ? nullptr : WindowOf(s), &message);
                Log(s.Running());
            }
        });
    }
}

DIFF_TEST(SendSims_ShowStudent, 0x7bf0da)
{
    CollegeStands stands;
    const Wanted wanted(ctx, {"GetSimPortrait(", "frame.SetVisible(true)", "studentName.SetCaption('Eve"});
    for (const uint32_t seed : fuzz::Seeds(60)) {
        Both<CollegeScene>(ctx, "shown, seed " + N(int32_t(seed)), [seed](CollegeScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            Settle(s, rng, 10);
            s.Make();
            s.CallVoid("student without a window", kShowStudent);
            s.CallVoid("money without a window", kShowScholarships);
            WindowMessage created{};
            s.CallBool("comes", kOnGenMessage5, WindowOf(s), &created);
            const auto rows = s.available.rows;
            s.available.selected = rows.empty() ? -1 : int32_t(rng() % rows.size());
            if (!rows.empty() && OneIn(rng, 2)) {
                s.chosen.rows = rows;
                if (OneIn(rng, 2)) {
                    s.available.selected = -1;
                    s.chosen.selected = int32_t(rng() % rows.size());
                }
            }
            s.CallVoid("student", kShowStudent);
            s.CallVoid("money", kShowScholarships);
        });
    }
}

// Covers 0x7bed1c
DIFF_TEST(SendSims_CanSend, 0x7be131)
{
    CollegeStands stands;
    const Wanted wanted(ctx, {"toolbar.ShowDialog('%s in text 0xca/0x9'", "toolbar.ShowDialog('%s in text 0xc8/0xc'",
                              "toolbar.ShowDialog('%s in text 0xc8/0xd'", "field.TakeFocus()", "can = true", "accepts = true"});
    for (const char *const name : {"", "a/b", "Smith"}) {
        for (int kind = 0; kind < 4; ++kind) {
            Both<CollegeScene>(ctx, "may go " + std::string(name) + N(kind), [name, kind](CollegeScene &s) {
                if (kind == 1) s.window.parts.erase({Dialog::kFamilyNameField, cIGZWinGen::kIID});
                if (kind == 2) s.hasFieldProc = false;
                if (kind == 3) s.cells.Set(kCellToolbar, nullptr);
                s.MakeLoaded();
                s.d->mFamilyName.FromChar(name);
                for (const bool anyChosen : {false, true}) {
                    if (anyChosen) s.chosen.SetKeys({1, 2});
                    s.CallBool("can", kCanSend, true);
                    s.CallBool("can, quietly", kCanSend, false);
                    s.CallBool("accepts", kAccept);
                }
            });
        }
    }
}

// Rows for some of the Sims who may go.
void ChooseSome(CollegeScene &s, std::mt19937 &rng)
{
    for (const auto &[id, student] : s.d->mStudents)
        if (!OneIn(rng, 3)) s.chosen.rows.push_back({id, U(s.object)});
}

DIFF_TEST(SendSims_SendStudents, 0x7be9ce)
{
    CollegeStands stands;
    const Wanted wanted(ctx, {"families.AddNeighborToFamily(", "post 0xec1aac03 1:0x8 'short name of lot", "thumbnails.RemoveFamilyThumbnail(",
                              "newFamily.SetFunds(", "sends = false", "cursors.PopAutoCursor()"});
    for (const uint32_t seed : fuzz::Seeds(120)) {
        Both<CollegeScene>(ctx, "sent, seed " + N(int32_t(seed)), [seed](CollegeScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            Settle(s, rng, int(rng() % 24));
            s.createsFamily = !OneIn(rng, 8);
            s.hasStyle = true;
            s.MakeLoaded();
            s.d->mFamilyName.FromChar("Smith");
            s.d->mNewFamilyId = 5;
            ChooseSome(s, rng);
            s.CallBool("sends", kSendStudents);
        });
    }
}

DIFF_TEST(SendSims_ShowModal, 0x7bede6)
{
    CollegeStands stands;
    const Wanted wanted(ctx, {"winMgr.DoModal(window)", "host.SetWinProc(null)", "post 0xa5 1:0x4d",
                              "toolbar.ShowDialog('the university, with a long name in text 0xca/0x8','game title'",
                              "toolbar.ShowDialog('the university, with a long name in text 0xca/0x6'", "shows = true", "shows = false",
                              "window.MoveTo("});
    for (const uint32_t seed : fuzz::Seeds(150)) {
        Both<CollegeScene>(ctx, "shown, seed " + N(int32_t(seed)), [seed](CollegeScene &s) {
            std::mt19937 rng(seed);
            MixWorld(s, rng);
            Settle(s, rng, int(rng() % 16));
            const uint32_t kind = rng() % 24;
            s.scriptLoads = kind != 1 && kind != 2;
            s.scriptHasSet = kind != 2; // a script that loads has a set (0x7bee27)
            s.scriptHasWindow = kind != 3;
            if (kind == 4) s.window.faces.clear();
            s.hostAnswer = kind != 5;
            if (kind == 6) s.services.erase({0xa417445e, 0x5a4});
            if (kind == 7) s.cells.Set(kCellToolbar, nullptr);
            s.hasMainWindow = kind != 8;
            s.createsFamily = kind != 9;
            s.hasStyle = true;
            s.modalAnswer = OneIn(rng, 4) ? 0 : 1 + rng() % 2;
            if (OneIn(rng, 2)) s.window.parent = &s.oldParent;
            const uint32_t choice = rng();
            s.whileModal = [&s, choice] {
                difftest::NotCounted notCounted;
                std::mt19937 choices(choice);
                ChooseSome(s, choices);
            };
            s.Make();
            s.CallBool("shows", kShowModal);
        });
    }
}

} // namespace send_sims_to_college_test
