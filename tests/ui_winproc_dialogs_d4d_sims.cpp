// Differential tests for the two dialogs in which the player picks Sims: cTSWinProcPhoneGroupDialog (0x124 bytes, vtables
// 0xdeee80, +8 0xdeef10, +0xc 0xdeef24, +0x11c 0xdeef5c), which is the Manage Groups dialog on the phone, and
// cTSWinProcFindRoommateDialog (0xb4 bytes, 0xdf31f8, +8 0xdf3268, +0xc 0xdf32a0). The world is
// tests/ui_winproc_dialogs_d4d_fx.h's. What the first takes over from cTSWinProcManageGroups has its tests in
// tests/ui_winproc_manage_groups.cpp.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. Their
//     answers show in what the code does.
//   - 0x71ed81 (SetUpList) reads the child with the properties a second time for the text colours (0x71f087); not compared.
//   - 0x71f4f6 (Select) without a neighbour manager keeps the Sim it has (0x71f520); ours has none then. No lot is without
//     one, so that is run only with nothing selected.
// Preconditions (the original reads through these unchecked):
//   - 0x6eac1e (AcceptGroups): the game's globals (0x6eac7e) and its neighbour manager (0x6eac97) when there is a group.
//   - 0x71fb15 (OnGenMessage5): a bar for every skill whose place the window has (0x7c363c, in cTSUISkillsCtrl::Attach).
//   - 0x71fc19 (OnCommand): a list when a row of it is selected (0x71fc58).
//   - 0x71f441 (AcceptRoommate): a target when a Sim is selected (0x71f469).
//   - 0x71f8ab (UpdatePersonality): the five meters when a Sim is selected (0x71f8d2).
#include "ui_winproc_dialogs_d4d_fx.h"

#include "ui/cTSWinProcFindRoommateDialog.h"
#include "ui/cTSWinProcPhoneGroupDialog.h"

using namespace vacdlg;
using Phone = cTSWinProcPhoneGroupDialog;
using Roommate = cTSWinProcFindRoommateDialog;

namespace vacdlg {
inline const ClassFacts kPhone{Phone::kSize, 0x6ea878, 0x6ea8c4, {}};
inline const ClassFacts kRoommate{Roommate::kSize, 0x71e9e9, 0x71eab6, {}};
template <> inline const ClassFacts &FactsOf<Phone>() { return kPhone; }
template <> inline const ClassFacts &FactsOf<Roommate>() { return kRoommate; }
} // namespace vacdlg

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPhoneGroupDialog+0", Phone::kOriginalVTable, &Phone::OwnVTable},
    {"cTSWinProcPhoneGroupDialog+8", Phone::kOriginalFaceVTable, &Phone::OwnFaceVTable},
    {"cTSWinProcPhoneGroupDialog+0xc", Phone::kOriginalObjectVTable, &Phone::OwnObjectVTable},
    {"cTSWinProcPhoneGroupDialog+0x11c", Phone::kOriginalPhoneVTable, &Phone::OwnPhoneVTable},
    {"cTSWinProcFindRoommateDialog+0", Roommate::kOriginalVTable, &Roommate::OwnVTable},
    {"cTSWinProcFindRoommateDialog+8", Roommate::kOriginalObjectVTable, &Roommate::OwnObjectVTable},
    {"cTSWinProcFindRoommateDialog+0xc", Roommate::kOriginalFaceVTable, &Roommate::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- cTSWinProcPhoneGroupDialog --------------------------------------------------------------------------------------

struct PhoneWorld : DialogWorld {
    // The list of the members, whose cells carry the dialog's address.
    struct MemberList : KeyedListBox {
        const void *dialog = nullptr;
        std::string Data(uint32_t data) const { return data == U(dialog) ? "dialog" : X(data); }
        MemberList() : KeyedListBox("members", Phone::kMemberList)
        {
            On<20, 4>([this](const uint32_t *a) {
                Log(name + ".AddImageRow(" + NameOf(a[0]) + "," + Data(a[1]) + "," + X(a[2]) + "," + N(a[3] & 0xff) + ")");
                return Add(a[2]);
            });
            On<22, 4>([this](const uint32_t *a) {
                Log(name + ".AddTextRow('" + Text(a[0]) + "'," + NameOf(a[1]) + "," + Data(a[2]) + "," + X(a[3]) + ")");
                return Add(a[3]);
            });
            On<23, 4>([this](const uint32_t *a) {
                Log(name + ".AddImageCell(" + N(a[0]) + "," + NameOf(a[1]) + "," + Data(a[2]) + "," + N(a[3] & 0xff) + ")");
                return true;
            });
            On<24, 5>([this](const uint32_t *a) {
                const auto *colors = reinterpret_cast<const uint32_t *>(a[2]);
                Log(name + ".AddTextCell(" + N(a[0]) + ",'" + Text(a[1]) + "'," + X(colors[0]) + "," + X(colors[1]) + "," +
                    X(colors[2]) + "," + X(colors[3]) + "," + NameOf(a[3]) + "," + Data(a[4]) + ")");
                return true;
            });
            On<25, 4>([this](const uint32_t *a) {
                Log(name + ".AddTextCell(" + N(a[0]) + ",'" + Text(a[1]) + "'," + NameOf(a[2]) + "," + Data(a[3]) + ")");
                return true;
            });
            On<62, 3>([this](const uint32_t *a) {
                const bool byName = a[2] == U(GameAddress<void>(0x6e7f85)) ||
                                    a[2] == U(reinterpret_cast<const void *>(&cTSWinProcManageGroups::CompareNeighbors));
                Log(name + ".AddSortCriterion(" + N(a[0]) + "," + N(a[1] & 0xff) + (byName ? ",by name)" : ",?)"));
                return 0u;
            });
        }
        bool Add(uint32_t key)
        {
            difftest::NotCounted quiet;
            rows.push_back({key, 0});
            return true;
        }
    } members;
    DialogWin dialog{"dialog", 1};
    TextControl capacity{"capacity", Phone::kCapacityText};
    Buffer icon{"icon", 16, 16};
    uint8_t operand[16] = {};

    explicit PhoneWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        portraitWidth = 40;
        members.window.width = 211;
        members.window.height = 175;
        WatchWindow(dialog);
        WatchControl(members);
        WatchControl(capacity);
        watched.push_back(&icon);
        AddSim(11, "Al", "Dee");
        AddSim(-13, "Cy", "Cox");
        AddSim(14, "Di", "Ash");
        neighbors.On<17, 1>([this](const uint32_t *a) {
            for (std::optional<Sim> &sim : sims)
                if (sim && sim->neighbor.personDataId == a[0]) return U(&sim->neighbor);
            return 0u;
        });
        stackObject.SetIds({1, 2, 3, 4});
        Text_(kSourceGroup, 0x12d, 0, "text 0");
    }
    uint32_t IdOf(int index) const { return sims[index]->neighbor.personDataId; }
};
using PhoneSubject = Subject<Phone>;

void LogState(PhoneSubject &phone)
{
    Log("state " + N(static_cast<int32_t>(phone->mState)) + ", window " + NameOf(U(phone->mWindow.Get())) + ", target " +
        NameOf(U(phone->mTarget)) + ", stack " + NameOf(U(phone->mStackObject)) + ", script " + X(phone->mScriptInstance) +
        ", selects " + N(phone->mCanSelect) + ", text '" + phone->mCapacityFormat.mString + "', group " +
        (phone->mGroup ? phone->mGroup->mName.mString : "null") + ", groups " + N(static_cast<int32_t>(phone->mGroups.size())));
}

template <class Scenario>
void ComparePhone(difftest::Context &ctx, const std::string &what, const std::string &expected,
                  const std::function<void(PhoneWorld &)> &tweak, Scenario scenario)
{
    CompareDialog<Phone, PhoneWorld>(ctx, "PhoneGroup: " + what, expected, tweak, scenario);
}
const std::function<void(PhoneWorld &)> kPhoneAsItIs = [](PhoneWorld &) {};

void SetGroup(PhoneSubject &phone, PhoneWorld &world, std::initializer_list<uint32_t> members)
{
    phone->mGroup = new cTSUIGroupInfo;
    phone->mGroup->SetName(cRZString("walkers"));
    phone->mGroup->SetId(77);
    for (const uint32_t member : members) phone->mGroup->AddMember(static_cast<int32_t>(member));
    phone->mWindow = world.dialog.As<ifaces::cIGZWin>();
    phone->mTarget = world.target.As<cTSObject>();
    phone->mStackObject = world.stackObject.As<cTSObject>();
}
void AddInfo(PhoneSubject &phone, uint32_t key, uint32_t personDataId, const char *name, bool unplayable)
{
    const cTSWinProcManageGroups::NeighborRef info(new cTSUIGroupNeighborInfo);
    info->SetPersonDataId(personDataId);
    info->SetUnplayable(unplayable);
    info->SetFullName(cRZString(name));
    phone->mNeighbors[key] = info;
}

// ---- cTSWinProcFindRoommateDialog ------------------------------------------------------------------------------------

constexpr uint32_t kCareer = 0x12340077;

struct RoommateWorld : DialogWorld {
    Win host{"host", 2};
    DialogWin dialog{"dialog", 1};
    Win cooking{"cooking", Roommate::kSkillBars + 9}, playful{"playful", Roommate::kPlayfulMeter},
        nice{"nice", Roommate::kNiceMeter}, active{"active", Roommate::kActiveMeter},
        outgoing{"outgoing", Roommate::kOutgoingMeter}, neat{"neat", Roommate::kNeatMeter};
    CaptionWin name{"name", Roommate::kNameText}, job{"job", Roommate::kJobText, "works as %s"};
    StyledButton refresh{"refresh", Roommate::kRefreshButton}, accept{"accept", Roommate::kAcceptButton},
        cancel{"cancel", Roommate::kCancelButton};
    KeyedListBox list{"list", Roommate::kSimList};
    PortraitFrame portrait;
    Obj definitionOfCareer{"careerDefinition"}, careerTrees{"careerTrees"};
    SimObject career{"career"};
    int32_t argument = -3;
    Sim *al, *bo, *cy;

    explicit RoommateWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        dialog.parent = &host;
        dialog.width = 401;
        dialog.height = 300;
        portraitWidth = 64;
        propertyHost = Roommate::kPropertyHost;
        scripts[Roommate::kScriptId] = &dialog;
        dialog.children = {&cooking, &playful, &nice, &active, &outgoing, &neat, &name, &job,
                           &refresh, &accept,  &cancel, &list, &portrait.frame};
        for (const Win *window : std::initializer_list<const Win *>{&host, &dialog, &cooking, &playful, &nice, &active, &outgoing,
                                                                    &neat, &name, &job, &portrait.frame})
            WatchWindow(*window);
        for (const Control *control : std::initializer_list<const Control *>{&refresh, &accept, &cancel, &list, &portrait.mask,
                                                                             &portrait.picture})
            WatchControl(*control);
        watched.push_back(&portrait.maskImage);
        properties = {{"kListBoxIconHired", "0x110"},          {"kListBoxIconGutter", "5"},
                      {"kListBoxScrollbarThumb", "0x101"},     {"kListBoxScrollbarArrows", "0x102"},
                      {"kListBoxScrollbarContainer", "0x103"}, {"kListBoxTextColorNormal", "(1,2,3)"},
                      {"kListBoxTextColorSelected", "(4,5,6)"}, {"kListBoxTextColorHighlited", "(7,8,9)"},
                      {"kListBoxTextColorDisabled", "(10,11,12)"}, {"kListBoxTextColorMarked", "(20,21,22)"},
                      {"kListBoxSelectedRowColor", "(13,14,15)"}, {"kListBoxBgColorNormal", "(30,31,32)"},
                      {"kListBoxBgColorHighlited", "(33,34,35)"}, {"kListBoxBgColorDisabled", "(36,37,38)"},
                      {"kListBoxFont", "0x5005"},              {"kListBoxRowHeight", "20"}};
        Text_(kTextGroup, 0x88, 8, "unemployed");
        Text_(kSourceGroup, 0x93, 6, "Career level three");
        al = &AddSim(11, "Al", "Dee"); // at home, without a job
        bo = &AddSim(12, "Bo", "Dee"); // on the lot, with a career
        cy = &AddSim(-13, "Cy", "Cox"); // at home, with a career
        bo->onLot = true;
        bo->title = "Chef";
        bo->SetCareer(kCareer, 3);
        cy->SetCareer(kCareer, 3);
        for (Sim *sim : {al, bo, cy}) {
            for (uint32_t trait = 0; trait < 20; ++trait) sim->Set(trait, static_cast<uint16_t>(sim->neighbor.id * 100 + trait));
        }
        objectsByGuid[kCareer] = &career;
        career.On<61, 0>([this](const uint32_t *) { return U(&definitionOfCareer); });
        definitionOfCareer.On<66, 0>([](const uint32_t *) { return kSourceGroup; });
        controller.On<89, 0>([this](const uint32_t *) { return U(&careerTrees); });
        stackObject.SetIds({11, 12, -13, 99});
        target.On<19, 1>([this](const uint32_t *a) { return a[0] == 0 ? static_cast<uint32_t>(argument) : 0x4444u; });
        list.window.height = 95;
    }
};
using RoommateSubject = Subject<Roommate>;

void LogState(RoommateSubject &dialog)
{
    std::string line = "state " + N(static_cast<int32_t>(dialog->mState)) + (dialog->mShowing ? ", showing" : "") + ", window " +
                       NameOf(U(dialog->mWindow.Get())) + ", list " + NameOf(U(dialog->mList.Get())) + ", target " +
                       NameOf(U(dialog->mTarget)) + ", stack " + NameOf(U(dialog->mStackObject)) + ", count " +
                       N(dialog->mUnidentifiedCount) + ", selected " + NameOf(U(dialog->mSelected.Get())) + ", format '" +
                       dialog->mJobFormat.mString + "', candidates";
    for (const int32_t id : dialog->mCandidateIds) line += " " + N(id);
    Log(line);
}
void LogColors(RoommateSubject &dialog)
{
    std::string line = "colours";
    for (const uint32_t color : dialog->mTextColors) line += " " + X(color);
    std::string meters;
    for (const auto &meter : dialog->mMeters) meters += " " + NameOf(U(meter.Get()));
    Log(line + " " + X(dialog->mMarkedTextColor) + ", meters" + meters + ", icon " + N(static_cast<bool>(dialog->mMarkedIcon)));
}

template <class Scenario>
void CompareRoommate(difftest::Context &ctx, const std::string &what, const std::string &expected,
                     const std::function<void(RoommateWorld &)> &tweak, Scenario scenario)
{
    CompareDialog<Roommate, RoommateWorld>(ctx, "FindRoommate: " + what, expected, tweak, scenario);
}
const std::function<void(RoommateWorld &)> kRoommateAsItIs = [](RoommateWorld &) {};

bool Command(RoommateSubject &dialog, RoommateWorld &world, uint32_t command, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, command, id);
    const bool handled = dialog.Call<bool>(13, &world.dialog, &message);
    Log("command " + X(command) + " " + X(id) + ": " + N(handled));
    LogState(dialog);
    return handled;
}
void Click(RoommateSubject &dialog, RoommateWorld &world, uint32_t id) { Command(dialog, world, kCommandButtonClick, id); }
void SelectRow(RoommateSubject &dialog, RoommateWorld &world, int32_t row)
{
    world.list.selected = row;
    Command(dialog, world, kCommandListSelection, Roommate::kSimList);
}
void ListenToList(RoommateSubject &dialog, RoommateWorld &world)
{
    world.list.selectionChanged = [&dialog, &world] { Command(dialog, world, kCommandListSelection, Roommate::kSimList); };
}
bool Open(RoommateSubject &dialog, RoommateWorld &world)
{
    ListenToList(dialog, world);
    dialog->mTarget = world.target.As<cTSObject>();
    dialog->mStackObject = world.stackObject.As<cTSObject>();
    const bool attached = dialog.Call<bool>(6, &world.dialog, nullptr);
    Log("attached " + N(attached));
    LogState(dialog);
    LogColors(dialog);
    return attached;
}
void Close(RoommateSubject &dialog, RoommateWorld &world)
{
    gLogReleases = true; // what goes first
    const bool taken = dialog.Call<bool>(7, &world.dialog, nullptr);
    gLogReleases = false;
    std::string bars;
    for (const auto &bar : dialog->mSkills.mBars) bars += N(static_cast<bool>(bar));
    Log("detached " + N(taken) + ", bars " + bars);
    LogState(dialog);
    LogColors(dialog);
}

} // namespace

// ---- cTSWinProcPhoneGroupDialog --------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcPhoneGroupDialog_Lifetime, 0x6eaae5) // and 0x6ea878, 0x6ea8c4, 0x6ea8e7, 0x6eacf8
{
    DialogStands stands;
    CheckCreate(ctx, 0x6eaae5, &Phone::Create, 0x11c,
                {cITSObjectDialog::kIID, cITSWinProcManageGroups::kIID, cITSWinProcPhoneGroupDialog::kIid, cIGZWinProc::kIid, 1u,
                 0x999u});
    CheckDeleting<Phone>(ctx, "PhoneGroup");
    CheckLifetime<Phone>(
        ctx, "PhoneGroup",
        [](Phone &dialog, BusinessWorld &world) {
            Fill(world, dialog.mMemberList, "memberList");
            Fill(world, dialog.mPlayableIcon, "playableIcon");
            Fill(world, dialog.mWindow, "window");
        },
        [](const Phone &d) {
            Log("state " + N(static_cast<int32_t>(d.mState)) + " script " + X(d.mScriptInstance) + " selects " +
                N(d.mCanSelect) + " objects " + X(U(d.mTarget)) + " " + X(U(d.mStackObject)) + " members " + N(d.mMaxMembers));
        });
}

DIFF_TEST(TSWinProcPhoneGroupDialog_Bind, 0x6ead5e) // and 0x6eadb0
{
    DialogStands stands;
    const auto bind = [](bool withTarget, bool withFrame) {
        return [=](PhoneSubject &phone, PhoneWorld &world) {
            phone->mState = 9;
            if (withTarget) phone->mTarget = world.target.As<cTSObject>();
            phone.CallFace<void>(0xc, 6, withFrame ? &world.frame : nullptr, static_cast<const void *>(world.operand));
            LogState(phone);
            Log("faces " + N(phone.CallFace<uint32_t>(0x11c, 3) - U(phone.get())) + " " + N(phone.Call<uint32_t>(27) - U(phone.get())));
            phone.Call<void>(31); // nothing to save
        };
    };
    for (const bool withTarget : {true, false})
        for (const bool withFrame : {true, false})
            ComparePhone(ctx, "bound", withTarget && withFrame ? "stack stackObject" : "stack null", kPhoneAsItIs,
                         bind(withTarget, withFrame));
    ComparePhone(ctx, "bound without objects", "stack null", [](PhoneWorld &w) { w.objectsObj = nullptr; }, bind(true, true));
    ComparePhone(ctx, "bound without globals", "stack null", [](PhoneWorld &w) { w.cells.Set(0x10cc288, nullptr); },
                 bind(true, true));
    ComparePhone(ctx, "the capacity text", "capacity.win.Hide", kPhoneAsItIs, [](PhoneSubject &phone, PhoneWorld &world) {
        phone.Call<void>(34);
        phone->mCapacityText = world.capacity.As<cIGZWinText>();
        phone.Call<void>(34);
    });
}

DIFF_TEST(TSWinProcPhoneGroupDialog_Members, 0x6ea909) // and 0x6eab2e
{
    DialogStands stands;
    const auto rows = [](bool withIcon) {
        return [withIcon](PhoneSubject &phone, PhoneWorld &world) {
            AddInfo(phone, 5, 5, "Early Bird", false);
            for (const uint32_t id : {5u, 6u}) Log("added " + N(phone.Call<bool>(33, id))); // there is no list yet
            phone.Call<void>(32);
            world.members.dialog = phone.get();
            phone->mMemberList = world.members.As<cITSWinListBox>();
            for (uint32_t i = 0; i < 4; ++i) phone->mTextColors[i] = 0xff112200 + i;
            phone.Call<void>(32);
            if (withIcon) phone->mPlayableIcon = world.icon.As<cIGZBuffer>();
            AddInfo(phone, 6, 6, "Ann Zed", false);
            AddInfo(phone, 7, 0x20007, "Bob Young", true);
            AddInfo(phone, 8, 0, "a nameless one with a long name", false);
            for (const uint32_t id : {6u, 7u, 8u, 9u}) Log("added " + N(phone.Call<bool>(33, id)));
        };
    };
    ComparePhone(ctx, "rows", "members.AddImageRow(portrait0x6,dialog,0x6,0)", kPhoneAsItIs, rows(true));
    ComparePhone(ctx, "rows without an icon", "members.AddTextCell(1,'',null,dialog)", kPhoneAsItIs, rows(false));
    ComparePhone(ctx, "rows without portraits", "members.AddTextRow('',null,dialog,0x6)", [](PhoneWorld &w) { w.portraitWidth = 0; },
                 rows(true));
    ComparePhone(ctx, "rows without a thumbnail service", "members.AddTextRow('',null,dialog,0x6)",
                 [](PhoneWorld &w) { w.uiServices.On<4, 0>([](const uint32_t *) { return 0u; }); }, rows(true));
    ComparePhone(ctx, "rows without the UI's services", "members.AddTextRow('',null,dialog,0x6)",
                 [](PhoneWorld &w) { w.framework.On<5, 3>([](const uint32_t *a) { return Put(a[2], nullptr), false; }); }, rows(true));
}

DIFF_TEST(TSWinProcPhoneGroupDialog_Accept, 0x6eac1e)
{
    DialogStands stands;
    const auto accept = [](const std::function<void(PhoneSubject &, PhoneWorld &)> &tweak) {
        return [tweak](PhoneSubject &phone, PhoneWorld &world) {
            {
                difftest::NotCounted quiet;
                world.stackObject.ids->reserve(16); // the game's own block grows with the game's allocator
            }
            SetGroup(phone, world, {world.IdOf(0), 0x4444, world.IdOf(1), world.IdOf(2)});
            tweak(phone, world);
            Log("accepted " + N(phone.Call<bool>(29)));
            Log(world.stackObject.IdsText());
            LogState(phone);
        };
    };
    ComparePhone(ctx, "accepted", "target.SetArgument(0,77)", kPhoneAsItIs, accept([](PhoneSubject &, PhoneWorld &) {}));
    ComparePhone(ctx, "accepted without a group", "target.SetArgument(0,0)", kPhoneAsItIs,
                 accept([](PhoneSubject &phone, PhoneWorld &) { phone->mGroup = nullptr; }));
    ComparePhone(ctx, "accepted without a target", "ids: 11 14 -13", kPhoneAsItIs,
                 accept([](PhoneSubject &phone, PhoneWorld &) { phone->mTarget = nullptr; }));
    ComparePhone(ctx, "accepted without a stack object", "ids: 1 2 3 4", kPhoneAsItIs,
                 accept([](PhoneSubject &phone, PhoneWorld &) { phone->mStackObject = nullptr; }));
    ComparePhone(ctx, "accepted without an array", "ids:", kPhoneAsItIs, accept([](PhoneSubject &, PhoneWorld &world) {
                     difftest::NotCounted quiet;
                     world.stackObject.ids.reset();
                 }));
    ComparePhone(ctx, "accepted without a window", "accepted 0", kPhoneAsItIs,
                 accept([](PhoneSubject &phone, PhoneWorld &) { phone->mWindow = nullptr; }));
}

// ---- cTSWinProcFindRoommateDialog ------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcFindRoommateDialog_Lifetime, 0x71ecbe) // and 0x71e9e9, 0x71eab6, 0x71eb74, 0x71f49a
{
    DialogStands stands;
    CheckCreate(ctx, 0x71ecbe, &Roommate::Create, 0xc,
                {cITSObjectDialog::kIID, cITSWinProcFindRoommateDialog::kIid, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Roommate>(ctx, "FindRoommate");
    CheckLifetime<Roommate>(
        ctx, "FindRoommate",
        [](Roommate &dialog, BusinessWorld &world) {
            Fill(world, dialog.mWindow, "window");
            Fill(world, dialog.mList, "list");
            Fill(world, dialog.mSkills.mBars[0], "firstBar");
            Fill(world, dialog.mSkills.mBars[9], "lastBar");
            Fill(world, dialog.mMeters[0], "firstMeter");
            Fill(world, dialog.mMeters[4], "lastMeter");
            Fill(world, dialog.mMarkedIcon, "icon");
            Fill(world, dialog.mSelected, "selected");
            dialog.mJobFormat.mString = kLongText;
            dialog.mCandidateIds = {1, 2, 3};
        },
        [](const Roommate &d) {
            std::string colors;
            for (const uint32_t color : d.mTextColors) colors += " " + X(color);
            Log("state " + N(static_cast<int32_t>(d.mState)) + N(d.mShowing) + " objects " + X(U(d.mTarget)) + " " +
                X(U(d.mStackObject)) + " count " + N(d.mUnidentifiedCount) + " ids " +
                N(static_cast<int32_t>(d.mCandidateIds.size())) + " format '" + d.mJobFormat.mString + "' colours" + colors +
                " " + X(d.mMarkedTextColor) + " parts " +
                N(d.mWindow || d.mList || d.mMeters[0] || d.mMeters[4] || d.mMarkedIcon || d.mSelected));
        });
}

DIFF_TEST(TSWinProcFindRoommateDialog_ObjectDialog, 0x71f580) // and 0x71f56c, 0x71ed04, 0x71eb96, 0x71f407, 0x6e90f5
{
    DialogStands stands;
    const auto bind = [](bool withTarget, bool withFrame) {
        return [=](RoommateSubject &dialog, RoommateWorld &world) {
            dialog->mState = 9;
            dialog.CallFace<void>(8, 3, 5u);
            dialog.CallFace<void>(8, 4, 5u);
            if (withTarget) dialog.CallFace<void>(8, 5, &world.target);
            LogState(dialog);
            dialog->mState = 9;
            dialog.CallFace<void>(8, 6, withFrame ? &world.frame : nullptr, static_cast<const void *>(nullptr));
            LogState(dialog);
            Log("target " + NameOf(dialog.CallFace<uint32_t>(8, 12)) + ", name '" + Text(dialog.CallFace<uint32_t>(8, 11)) +
                "', face " + N(dialog.CallFace<uint32_t>(0xc, 3) - U(dialog.get())) + ", unused slot " +
                N(dialog.Call<bool>(26, nullptr, nullptr)));
            dialog.CallFace<void>(8, 10);
            Log("state " + N(dialog.CallFace<uint32_t>(8, 7)));
        };
    };
    for (const bool withTarget : {true, false})
        for (const bool withFrame : {true, false})
            CompareRoommate(ctx, "bound", withTarget && withFrame ? "count -3" : "count -1", kRoommateAsItIs,
                            bind(withTarget, withFrame));
    CompareRoommate(ctx, "bound without objects", "stack null", [](RoommateWorld &w) { w.objectsObj = nullptr; }, bind(true, true));
    CompareRoommate(ctx, "bound without globals", "stack null", [](RoommateWorld &w) { w.cells.Set(0x10cc288, nullptr); },
                    bind(true, true));
    CompareRoommate(ctx, "closed by the script", "winMgr.SendInputEvent(0xf,dialog,0)", kRoommateAsItIs,
                    [](RoommateSubject &dialog, RoommateWorld &world) {
                        dialog.CallFace<void>(8, 9);
                        LogState(dialog);
                        dialog->mWindow = world.dialog.As<ifaces::cIGZWin>();
                        dialog.CallFace<void>(8, 9);
                        LogState(dialog);
                    });
}

DIFF_TEST(TSWinProcFindRoommateDialog_Show, 0x71f5ee) // and 0x71f33a
{
    DialogStands stands;
    const auto show = [](RoommateSubject &dialog, RoommateWorld &world) {
        ListenToList(dialog, world);
        world.modal = [&] {
            LogState(dialog);
            SelectRow(dialog, world, 1);
            Click(dialog, world, Roommate::kAcceptButton);
        };
        dialog.CallFace<void>(8, 5, &world.target);
        dialog.CallFace<void>(8, 6, &world.frame, static_cast<const void *>(nullptr));
        for (int round = 0; round < 2; ++round) {
            Log("shown " + N(dialog.CallFace<bool>(8, 8)));
            LogState(dialog);
        }
    };
    for (const Variant<RoommateWorld> &variant : MissingParts<RoommateWorld>())
        CompareRoommate(ctx, std::string("shown ") + variant.name, "LoadUIScript(0xc11f0006", variant.tweak, show);
    CompareRoommate(ctx, "shown without a window manager", "shown 0", [](RoommateWorld &w) { w.winMgrService = nullptr; },
                    [](RoommateSubject &dialog, RoommateWorld &world) {
                        dialog->mStackObject = world.stackObject.As<cTSObject>();
                        Log("shown " + N(dialog.CallFace<bool>(8, 8)));
                        LogState(dialog);
                    });
    CompareRoommate(ctx, "shown with the window it has", "shown 1", kRoommateAsItIs, [](RoommateSubject &dialog, RoommateWorld &world) {
        Open(dialog, world);
        Log("shown " + N(dialog.CallFace<bool>(8, 8)));
        LogState(dialog);
        Close(dialog, world);
    });
    CompareRoommate(ctx, "shown while it shows", "shown 0", kRoommateAsItIs, [](RoommateSubject &dialog, RoommateWorld &) {
        dialog->mShowing = true;
        Log("shown " + N(dialog.CallFace<bool>(8, 8)));
        LogState(dialog);
    });
}

DIFF_TEST(TSWinProcFindRoommateDialog_Attach, 0x71fb15) // and 0x71fc85, 0x71f1de, 0x71ed81, 0x71f737, 0x71ebad, 0x71f724, 0x6ecca6
{
    DialogStands stands;
    const auto open = [](RoommateSubject &dialog, RoommateWorld &world) {
        Open(dialog, world);
        Close(dialog, world);
    };
    const auto drop = [](RoommateWorld &world, Obj *child) { std::erase(world.dialog.children, child); };
    CompareRoommate(ctx, "attached", "list.AddSortCriterion(1,1,by name)", kRoommateAsItIs, open);
    const Variant<RoommateWorld> variants[] = {
        {"without a list", [&](RoommateWorld &w) { drop(w, &w.list); }},
        {"without properties", [](RoommateWorld &w) { w.haveProperties = false; }},
        {"with none of the properties set", [](RoommateWorld &w) { w.properties.clear(); }},
        {"without the icon", [](RoommateWorld &w) { w.missingImages = {0x110}; }},
        {"without a gutter", [](RoommateWorld &w) { w.properties.erase("kListBoxIconGutter"); }},
        {"without scrollbar images", [](RoommateWorld &w) { w.missingImages = {0x101, 0x103}; }},
        {"without a font", [](RoommateWorld &w) { w.missingFonts[0x5005] = true; }},
        {"with rows of 30", [](RoommateWorld &w) { w.properties["kListBoxRowHeight"] = "30"; }},
        {"without an array", [](RoommateWorld &w) { w.stackObject.ids.reset(); }},
        {"with no candidates", [](RoommateWorld &w) { w.stackObject.SetIds({}); }},
        {"with candidates who are gone", [](RoommateWorld &w) { w.stackObject.SetIds({98, 99}); }},
        {"without a neighbourhood", [](RoommateWorld &w) { w.neighborsObj = nullptr; }},
        {"without bars or a place for one", [&](RoommateWorld &w) { drop(w, &w.cooking); }},
        {"without the texts", [&](RoommateWorld &w) { drop(w, &w.name), drop(w, &w.job); }},
        {"without the buttons", [&](RoommateWorld &w) { drop(w, &w.refresh), drop(w, &w.accept); }},
    };
    for (const Variant<RoommateWorld> &variant : variants)
        CompareRoommate(ctx, std::string("attached ") + variant.name, "attached", variant.tweak, open);
    // Without a meter no Sim can be selected, so there are no candidates here.
    const Variant<RoommateWorld> meters[] = {
        {"a place for a meter", [&](RoommateWorld &w) { drop(w, &w.active); }},
        {"a host for a meter", [](RoommateWorld &w) { w.neat.faces.erase(kIidWinGen); }},
        {"meters", [&](RoommateWorld &w) { // nor a place for a skill's bar, which is taken as made
             drop(w, &w.cooking);
             w.classes.erase(cITSWinProcStepFillBar::kClassId);
         }},
        {"a host that takes its meter", [](RoommateWorld &w) { w.nice.gen.On<7, 1>([](const uint32_t *) { return false; }); }},
    };
    for (const Variant<RoommateWorld> &variant : meters)
        CompareRoommate(ctx, std::string("attached without ") + variant.name, "attached 1", [&](RoommateWorld &world) {
            world.stackObject.SetIds({});
            variant.tweak(world);
        }, open);
    CompareRoommate(ctx, "attached to nothing, without a stack object, and twice", "attached 1", kRoommateAsItIs,
                    [](RoommateSubject &dialog, RoommateWorld &world) {
                        Log("attached " + N(dialog.Call<bool>(6, nullptr, nullptr)));
                        LogState(dialog);
                        Log("attached " + N(dialog.Call<bool>(6, &world.dialog, nullptr)));
                        LogState(dialog);
                        Open(dialog, world);
                        Open(dialog, world);
                        Close(dialog, world);
                    });
}

DIFF_TEST(TSWinProcFindRoommateDialog_Commands, 0x71fc19) // and 0x71fbd9, 0x71f4f6, 0x71f42e, 0x71f441, 0x71f407, 0x71ed5e,
                                                          // 0x71f854, 0x71f779, 0x71f966, 0x71f8ab, 0x71f94d
{
    DialogStands stands;
    const auto walk = [](RoommateSubject &dialog, RoommateWorld &world) {
        Open(dialog, world);
        for (const int32_t row : {0, 1, 1, 2, -1, -1, 0}) SelectRow(dialog, world, row);
        Command(dialog, world, kCommandListSelection, 0x7001); // another list: no one
        Click(dialog, world, Roommate::kAcceptButton);
        SelectRow(dialog, world, 2);
        world.cy->SetCareer(0, 0);
        world.accept.window.flags &= ~kFlagEnabled;
        for (const uint32_t id : {0x1234u, uint32_t{Roommate::kRefreshButton}, uint32_t{Roommate::kCancelButton},
                                  uint32_t{Roommate::kAcceptButton}})
            Click(dialog, world, id);
        Command(dialog, world, 0x5555, Roommate::kAcceptButton);
        WindowMessage message = Message(WindowMessage::kCommand, kCommandButtonClick, Roommate::kAcceptButton);
        Log("without a window: " + N(dialog.Call<bool>(25, nullptr, &message)));
        Close(dialog, world);
        Click(dialog, world, Roommate::kCancelButton); // closed already
    };
    const Variant<RoommateWorld> variants[] = {
        {"as it is", [](RoommateWorld &) {}},
        {"without a portrait frame", [](RoommateWorld &w) { std::erase(w.dialog.children, &w.portrait.frame); }},
        {"without portraits", [](RoommateWorld &w) { w.portraitWidth = 0; }},
        {"without a career's text", [](RoommateWorld &w) { w.strings.clear(); }},
        {"without a title", [](RoommateWorld &w) { w.bo->title = ""; }},
        {"without texts", [](RoommateWorld &w) { std::erase(w.dialog.children, &w.name), std::erase(w.dialog.children, &w.job); }},
        {"without an accept button", [](RoommateWorld &w) { std::erase(w.dialog.children, &w.accept); }},
        {"with traits below 0",
         [](RoommateWorld &w) {
             for (const uint32_t trait : {2u, 3u, 5u, 6u, 7u}) w.bo->Set(trait, static_cast<uint16_t>(0xff00 + trait));
         }},
    };
    for (const Variant<RoommateWorld> &variant : variants)
        CompareRoommate(ctx, std::string("a walk ") + variant.name, "target.SetArgument(0,", variant.tweak, walk);
    CompareRoommate(ctx, "a selection without a window", "selected neighbor12", [](RoommateWorld &w) { w.list.rows = {{11, 0}, {12, 0}, {98, 0}}; },
                    [](RoommateSubject &dialog, RoommateWorld &world) {
                        dialog->mList = world.list.As<cITSWinListBox>();
                        for (const int32_t row : {1, 0, 2}) SelectRow(dialog, world, row);
                    });
}
