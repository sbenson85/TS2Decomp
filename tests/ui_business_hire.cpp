// Differential tests for the dialog that hires employees for a business, cTSWinProcHireEmployeesDialog (0x110 bytes,
// vtables 0xdef140, +8 0xdef1b0, +0xc 0xdef1e8), and its helpers. The world is tests/ui_business_fx.h's.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all of the class's
//     functions. Their answers show in what the code does.
//   - 0x6ec849 (SetUpList) reads the child with the properties a second time for the text colours (0x6ecb4f); not compared.
//   - 0x6ed21d (Bind) throws when the frame has no such local (0x6ed2a5); the harness cannot catch the game's exceptions, so
//     that is not run.
//   - 0x6ed18c (Select) without a neighbour manager keeps the Sim it has (0x6ed1b6); ours has none then. No lot is without
//     one, so that is not run.
//   - 0x54d310 and 0x54d400 (the fair wage) set only the first of the tree's arguments (0x54d33f, 0x54d3a8, 0x54d421); the
//     other three are not compared.
#include "ui_business_fx.h"
#include "vt_pairs.h"

#include "ui/cGZWinMsgBox.h"
#include "ui/cTSWinProcHireEmployeesDialog.h"

using namespace vacdlg;
using Dialog = cTSWinProcHireEmployeesDialog;

namespace vacdlg {
inline const ClassFacts kHire{0x110, 0x6ec2e1, 0x6ec40d, {}};
template <> inline const ClassFacts &FactsOf<Dialog>() { return kHire; }
} // namespace vacdlg

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcHireEmployeesDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcHireEmployeesDialog+8", Dialog::kOriginalObjectDialogVTable, &Dialog::OwnObjectDialogVTable},
    {"cTSWinProcHireEmployeesDialog+12", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kCareer = 0x12340077;

// The dialog's window, five Sims, and the script's two objects.
struct HireWorld : BusinessWorld {
    Win host{"host", 2}, dialog{"dialog", 1}, badgesHost{"badgesHost", Dialog::kBadgesHost},
        cooking{"cooking", Dialog::kSkillBars + 9}, cleaning{"cleaning", Dialog::kSkillBars + 18};
    CaptionWin name{"name", Dialog::kNameText}, wage{"wage", Dialog::kWageText, "pay %s"},
        job{"job", Dialog::kJobText, "job %s"}, noBadges{"noBadges", Dialog::kNoBadgesText, "%s has none"},
        jobsLeft{"jobsLeft", Dialog::kJobsLeftText, "%s left"};
    Button hire{"hire", Dialog::kHireButton}, dismiss{"dismiss", Dialog::kDismissButton},
        accept{"accept", Dialog::kAcceptButton}, cancel{"cancel", Dialog::kCancelButton};
    KeyedListBox list{"list", Dialog::kSimList};
    PortraitFrame portrait;
    Obj definitionOfCareer{"careerDefinition"}, careerTrees{"careerTrees"};
    SimObject career{"career"};
    Obj *careerTreesObj = &careerTrees;
    int32_t arguments = 2; // how many can be hired
    Sim *al, *bo, *cy, *di, *ed;

    explicit HireWorld(difftest::Context &ctx) : BusinessWorld(ctx)
    {
        dialog.parent = &host;
        dialog.width = 401;
        dialog.height = 300;
        portraitWidth = 64;
        badgeCount = 2;
        propertyHost = Dialog::kPropertyHost;
        scripts[Dialog::kScriptInstance] = &dialog;
        for (Obj *child : std::initializer_list<Obj *>{&badgesHost, &cooking, &cleaning, &name, &wage, &job, &noBadges,
                                                       &jobsLeft, &hire, &dismiss, &accept, &cancel, &list,
                                                       &portrait.frame})
            dialog.children.push_back(child);
        for (const Win *window : std::initializer_list<const Win *>{&host, &dialog, &badgesHost, &cooking, &cleaning, &name,
                                                                    &wage, &job, &noBadges, &jobsLeft, &portrait.frame})
            WatchWindow(*window);
        for (const Control *control : std::initializer_list<const Control *>{&hire, &dismiss, &accept, &cancel, &list,
                                                                             &portrait.mask, &portrait.picture})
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
        Text_(kTextGroup, 0xd8, 0x2c, "several have a job");
        Text_(kTextGroup, 0xd8, 0x2d, "%s has a job");
        Text_(kSourceGroup, 0x93, 6, "Career level three");

        al = &AddSim(11, "Al", "Dee"); // at home, without a job
        bo = &AddSim(12, "Bo", "Dee"); // on the lot, with a career
        cy = &AddSim(-13, "Cy", "Cox"); // at home, with a career
        di = &AddSim(14, "Di", "Ash"); // on the lot, without a job
        ed = &AddSim(15, "Ed", "Ash"); // at home, works for a business
        bo->onLot = di->onLot = true;
        bo->title = "Chef";
        bo->treeAnswer = 41;
        di->treeAnswer = 14;
        for (Sim *sim : {bo, di}) sim->object.script = [](const std::string &, int16_t) { return true; };
        bo->SetCareer(kCareer, 3);
        cy->SetCareer(kCareer, 3);
        ed->Set(0xc3, 9);
        for (int i = 0; i < 10; ++i)
            for (Sim *sim : {al, bo, cy}) sim->neighbor.attributes[9u + i] = static_cast<uint16_t>(sim->neighbor.id * 7 + i);
        controller.script = [](const std::string &, int16_t) { return true; };
        LogFirstArgumentOnly(controller);
        controller.On<19, 1>([](const uint32_t *) { return 0x7e570037u; });
        controller.On<47, 0>([](const uint32_t *) { return 0x7e570123u; });
        controller.On<89, 0>([this](const uint32_t *) { return U(&careerTrees); });
        objectsByGuid[kCareer] = &career;
        career.On<61, 0>([this](const uint32_t *) { return U(&definitionOfCareer); });
        definitionOfCareer.On<66, 0>([](const uint32_t *) { return kSourceGroup; });
        stackObject.SetIds({11, 12, -13, 99, 14, 15});
        target.On<19, 1>([this](const uint32_t *a) { return a[0] == 0 ? static_cast<uint32_t>(arguments) : 0x4444u; });
        list.window.height = 95;
        business.lotNumber = 7;
        // The frame the primitive runs in: three locals, and the stack object -5.
        frame.On<27, 0>([this](const uint32_t *) { return 0x7e570000u | localCount; });
        frame.On<31, 1>([](const uint32_t *a) { return 0x7e570000u | (a[0] == 2 ? 21u : 0x99u); });
    }
    uint32_t localCount = 3;
};

using Hire = Subject<Dialog>;

void LogState(Hire &hire)
{
    std::string line = "state " + N(static_cast<int32_t>(hire->mState)) + (hire->mShowing ? ", showing" : "") + ", jobs " +
                       N(hire->mJobCount) + ", selected " + NameOf(U(hire->mSelected.Get())) + ", hired";
    for (const auto &neighbor : hire->mHired) line += " " + NameOf(U(neighbor.Get()));
    Log(line + ", candidates " + N(static_cast<int32_t>(hire->mCandidateIds.size())));
}

void LogColors(Hire &hire)
{
    std::string line = "colours";
    for (uint32_t color : hire->mTextColors) line += " " + X(color);
    Log(line + " " + X(hire->mHiredTextColor));
}

bool Command(Hire &hire, HireWorld &world, uint32_t command, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, command, id);
    const bool handled = hire.Call<bool>(13, &world.dialog, &message);
    Log("command " + X(command) + " " + X(id) + ": " + N(handled));
    LogState(hire);
    return handled;
}
void Click(Hire &hire, HireWorld &world, uint32_t id) { Command(hire, world, kCommandButtonClick, id); }
void SelectRow(Hire &hire, HireWorld &world, int32_t row)
{
    world.list.selected = row;
    Command(hire, world, kCommandListSelection, Dialog::kSimList);
}

// The dialog bound to its objects and attached to its window, as Show does it.
bool Open(Hire &hire, HireWorld &world)
{
    world.list.selectionChanged = [&hire, &world] { Command(hire, world, kCommandListSelection, Dialog::kSimList); };
    hire->mTarget = world.target.As<ifaces::cTSObject>();
    hire->mStackObject = world.stackObject.As<ifaces::cTSObject>();
    hire->mJobCount = static_cast<int16_t>(world.arguments);
    const bool attached = hire.Call<bool>(6, &world.dialog, nullptr);
    Log("attached " + N(attached));
    LogState(hire);
    LogColors(hire);
    return attached;
}
void Close(Hire &hire, HireWorld &world)
{
    gLogReleases = true; // what goes first
    const bool taken = hire.Call<bool>(7, &world.dialog, nullptr);
    gLogReleases = false;
    std::string bars;
    for (const auto &bar : hire->mSkills.mBars) bars += N(static_cast<bool>(bar));
    Log("detached " + N(taken) + ", bars " + bars);
    LogState(hire);
}

template <class Scenario>
void CompareHire(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(HireWorld &)> &tweak, Scenario scenario)
{
    CompareBoth<Dialog, HireWorld>(ctx, "Hire: " + what, expected, tweak, scenario);
}
const std::function<void(HireWorld &)> kAsItIs = [](HireWorld &) {};

} // namespace

DIFF_TEST(TSWinProcHireEmployees_Lifetime, 0x6ec66a) // and 0x6ec2e1, 0x6ec40d, 0x6ec520, 0x6ed125, 0x1490a0
{
    BusinessStands stands;
    CheckCreate(ctx, 0x6ec66a, &Dialog::Create, 0xc,
                {cITSObjectDialog::kIID, cITSWinProcHireEmployeesDialog::kIid, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Dialog>(ctx, "HireEmployees");
    CheckLifetime<Dialog>(
        ctx, "HireEmployees",
        [](Dialog &dialog, BusinessWorld &world) {
            Fill(world, dialog.mWindow, "window");
            Fill(world, dialog.mList, "list");
            Fill(world, dialog.mSkills.mBars[0], "firstBar");
            Fill(world, dialog.mSkills.mBars[9], "lastBar");
            Fill(world, dialog.mBadges, "badges");
            Fill(world, dialog.mHiredIcon, "icon");
            Fill(world, dialog.mSelected, "selected");
            Fill(world, dialog.mBusiness, "business");
            for (cRZString *text : {&dialog.mWageFormat, &dialog.mJobFormat, &dialog.mNoBadgesFormat, &dialog.mJobsLeftFormat})
                text->mString = kLongText;
            dialog.mCandidateIds = {1, 2, 3};
            for (const char *name : {"hired", "hired"}) {
                cRZAutoRefCount<cITSNeighbor> neighbor;
                Fill(world, neighbor, name);
                dialog.mHired.insert(neighbor);
            }
        },
        [](const Dialog &dialog) {
            Log("state " + N(static_cast<int32_t>(dialog.mState)) + N(dialog.mShowing) + " window " +
                N(static_cast<bool>(dialog.mWindow)) + " list " + N(static_cast<bool>(dialog.mList)) + " target " +
                X(U(dialog.mTarget)) + " stack " + X(U(dialog.mStackObject)) + " jobs " + N(dialog.mJobCount) + " ids " +
                N(static_cast<int32_t>(dialog.mCandidateIds.size() + dialog.mHired.size())) + " texts '" +
                dialog.mWageFormat.mString + dialog.mJobFormat.mString + dialog.mNoBadgesFormat.mString +
                dialog.mJobsLeftFormat.mString + "' " + X(dialog.mHiredTextColor));
            for (uint32_t color : dialog.mTextColors) Log(X(color));
        });
}

DIFF_TEST(TSWinProcHireEmployees_ObjectDialog, 0x6ed21d) // and 0x6ec542, 0x6ec6b0, 0x6ed181, 0x6ed209, 0x6ec70a
{
    BusinessStands stands;
    uint8_t parameters[16] = {9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 2};
    const auto bind = [&parameters](const char *what, bool withTarget, bool withFrame) {
        return [&parameters, withTarget, withFrame, what](Hire &hire, HireWorld &world) {
            Log(what);
            hire->mState = 9;
            hire.CallFace<void>(8, 3, 5u);
            hire.CallFace<void>(8, 4, 5u);
            if (withTarget) hire.CallFace<void>(8, 5, &world.target);
            LogState(hire);
            hire->mState = 9;
            hire.CallFace<void>(8, 6, withFrame ? &world.frame : nullptr, static_cast<const void *>(parameters));
            LogState(hire);
            Log("target " + NameOf(hire.CallFace<uint32_t>(8, 12)) + ", stack " + NameOf(U(hire->mStackObject)) +
                ", business " + NameOf(U(hire->mBusiness.Get())));
            hire.CallFace<void>(8, 10);
            Log("state " + N(hire.CallFace<uint32_t>(8, 7)) + ", name '" + Text(hire.CallFace<uint32_t>(8, 11)) + "', face " +
                N(hire.CallFace<uint32_t>(0xc, 3) - U(hire.get())) + ", unused slot " +
                N(hire.Call<bool>(26, nullptr, nullptr)));
        };
    };
    for (const bool withTarget : {true, false})
        for (const bool withFrame : {true, false})
            CompareHire(ctx, "bound", withTarget && withFrame ? "business.Load(21)" : "state", kAsItIs,
                        bind("bind", withTarget, withFrame));
    CompareHire(ctx, "bound without a lot's objects", "stack null", [](HireWorld &world) { world.objectsObj = nullptr; },
                bind("bind", true, true));
    CompareHire(ctx, "bound without a business class", "business null",
                [](HireWorld &world) { world.classes.erase(cITSBusinessObject::kClassId); }, bind("bind", true, true));
    CompareHire(ctx, "bound with a negative count", "jobs -1", [](HireWorld &world) { world.arguments = 0x7e57ffff; },
                bind("bind", true, true));
    // Accept closes the window, if there is one.
    CompareHire(ctx, "accept", "SendInputEvent", kAsItIs, [](Hire &hire, HireWorld &world) {
        hire.CallFace<void>(8, 9);
        LogState(hire);
        hire->mWindow = world.dialog.As<ifaces::cIGZWin>();
        hire.CallFace<void>(8, 9);
        LogState(hire);
    });
}

DIFF_TEST(TSWinProcHireEmployees_Show, 0x6ed324) // and 0x6eccc4, 0x6edbd6, 0x6edd4a, 0x6ec849, 0x6ec799, 0x6ecca6, 0x6ec559, 0x6ed4de
{
    BusinessStands stands;
    const auto show = [](Hire &hire, HireWorld &world) {
        uint8_t parameters[16] = {};
        parameters[15] = 2;
        world.list.selectionChanged = [&hire, &world] { Command(hire, world, kCommandListSelection, Dialog::kSimList); };
        world.modal = [&hire, &world] {
            LogState(hire);
            SelectRow(hire, world, 2);
            Click(hire, world, Dialog::kHireButton);
            Click(hire, world, Dialog::kCancelButton);
        };
        hire.CallFace<void>(8, 5, &world.target);
        hire.CallFace<void>(8, 6, &world.frame, static_cast<const void *>(parameters));
        for (int i = 0; i < 2; ++i) {
            Log("shown " + N(hire.CallFace<bool>(8, 8)));
            LogState(hire);
        }
    };
    CompareHire(ctx, "shown", "winMgr.DoModal(dialog)", kAsItIs, show);
    const Variant<HireWorld> variants[] = {
        {"without a parent", [](HireWorld &w) { w.dialog.parent = nullptr; }},
        {"without its script", [](HireWorld &w) { w.scriptsLoad = false; }},
        {"with a script that says no", [](HireWorld &w) { w.scriptsReport = false; }},
        {"without a window in the script", [](HireWorld &w) { w.scripts.clear(); }},
        {"without a window procedure host", [](HireWorld &w) { w.dialog.faces.erase(kIidWinGen); }},
        {"without a toolbar", [](HireWorld &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"without a window manager", [](HireWorld &w) { w.winMgrService = nullptr; }},
        {"without a main window", [](HireWorld &w) { w.mainWindow = nullptr; }},
    };
    for (const Variant<HireWorld> &variant : variants) {
        if (std::string(variant.name) == "without a window manager") continue; // nothing to close the window with
        CompareHire(ctx, std::string("shown ") + variant.name, "shown", variant.tweak, show);
    }
    CompareHire(ctx, "shown without a window manager", "shown 0", [](HireWorld &w) { w.winMgrService = nullptr; },
                [](Hire &hire, HireWorld &world) {
                    hire->mStackObject = world.stackObject.As<ifaces::cTSObject>();
                    Log("shown " + N(hire.CallFace<bool>(8, 8)));
                    LogState(hire);
                });
    CompareHire(ctx, "shown while it shows", "shown 0", kAsItIs, [](Hire &hire, HireWorld &) {
        hire->mShowing = true;
        Log("shown " + N(hire.CallFace<bool>(8, 8)));
        LogState(hire);
    });
}

DIFF_TEST(TSWinProcHireEmployees_Attach, 0x6edbd6) // the window it is given
{
    BusinessStands stands;
    const auto open = [](Hire &hire, HireWorld &world) {
        Open(hire, world);
        Close(hire, world);
    };
    const auto drop = [](HireWorld &world, Obj *child) { std::erase(world.dialog.children, child); };
    CompareHire(ctx, "attached", "list.AddSortCriterion(1,1,by name)", kAsItIs, open);
    const Variant<HireWorld> variants[] = {
        {"without a place for the badges", [&](HireWorld &w) { drop(w, &w.badgesHost); }},
        {"without a list", [&](HireWorld &w) { drop(w, &w.list); }},
        {"without properties", [](HireWorld &w) { w.haveProperties = false; }},
        {"with none of the properties set", [](HireWorld &w) { w.properties.clear(); }},
        {"without the hired icon", [](HireWorld &w) { w.missingImages = {0x110}; }},
        {"without a gutter", [](HireWorld &w) { w.properties.erase("kListBoxIconGutter"); }},
        {"without scrollbar images", [](HireWorld &w) { w.missingImages = {0x101, 0x103}; }},
        {"without a font", [](HireWorld &w) { w.missingFonts[0x5005] = true; }},
        {"with rows of 30", [](HireWorld &w) { w.properties["kListBoxRowHeight"] = "30"; }},
        {"without a stack object", [](HireWorld &w) { w.stackObject.ids.reset(); }},
        {"with no candidates", [](HireWorld &w) { w.stackObject.SetIds({}); }},
        {"with candidates who are gone", [](HireWorld &w) { w.stackObject.SetIds({98, 99}); }},
        {"without a neighbourhood", [](HireWorld &w) { w.neighborsObj = nullptr; }},
        {"without skill bars", [&](HireWorld &w) { drop(w, &w.cooking), drop(w, &w.cleaning); }},
        {"without the texts", [&](HireWorld &w) { drop(w, &w.wage), drop(w, &w.job), drop(w, &w.noBadges), drop(w, &w.jobsLeft); }},
        {"without the buttons", [&](HireWorld &w) { drop(w, &w.hire), drop(w, &w.dismiss), drop(w, &w.accept); }},
        {"for no jobs", [](HireWorld &w) { w.arguments = 0; }},
        {"for any number of jobs", [](HireWorld &w) { w.arguments = -1; }},
    };
    for (const Variant<HireWorld> &variant : variants)
        CompareHire(ctx, std::string("attached ") + variant.name, "attached", variant.tweak, open);
    CompareHire(ctx, "attached to nothing, and without a script object", "attached 1", kAsItIs,
                [](Hire &hire, HireWorld &world) {
                    Log("attached " + N(hire.Call<bool>(6, nullptr, nullptr)));
                    Log("attached " + N(hire.Call<bool>(6, &world.dialog, nullptr)));
                    LogState(hire);
                    hire->mBusiness = world.business.As<cITSBusinessObject>();
                    Close(hire, world);
                });
}

DIFF_TEST(TSWinProcHireEmployees_AttachTwice, 0x6eccc4) // and 0x6ed4de: a window that is there already
{
    BusinessStands stands;
    CompareHire(ctx, "shown with a window there", "winMgr.DoModal(dialog)", kAsItIs, [](Hire &hire, HireWorld &world) {
        Open(hire, world);
        world.modal = [&hire] { LogState(hire); };
        Log("shown " + N(hire.CallFace<bool>(8, 8)));
        LogState(hire);
    });
    CompareHire(ctx, "attached again, without candidates", "candidates 0", kAsItIs, [](Hire &hire, HireWorld &world) {
        Open(hire, world);
        {
            difftest::NotCounted quiet;
            world.stackObject.ids.reset();
        }
        Open(hire, world);
        Close(hire, world);
    });
}

DIFF_TEST(TSWinProcHireEmployees_Select, 0x6ed18c) // and 0x6ecd91, 0x6ec761, 0x6ec784, 0x6ed82a, 0x6ed881, 0x6ed74b,
                                                       // 0x6ed60f, 0x6ed8f8, 0x6ed911
{
    BusinessStands stands;
    const auto walk = [](Hire &hire, HireWorld &world) {
        Open(hire, world);
        for (int32_t row : {0, 1, 1, 2, 3, 4, -1, 0}) SelectRow(hire, world, row);
        Command(hire, world, kCommandListSelection, 0x7001); // another list: no one
        Close(hire, world);
    };
    CompareHire(ctx, "a walk through the list", "job.SetCaption(job Chef)", kAsItIs, walk);
    const Variant<HireWorld> variants[] = {
        {"without badges", [](HireWorld &w) { w.badgeCount = 0; }},
        {"without a portrait frame", [](HireWorld &w) { std::erase(w.dialog.children, &w.portrait.frame); }},
        {"without portraits", [](HireWorld &w) { w.portraitWidth = 0; }},
        {"without a career's text", [](HireWorld &w) { w.strings.clear(); }},
    };
    for (const Variant<HireWorld> &variant : variants) CompareHire(ctx, std::string("a walk ") + variant.name, "wage.SetCaption(pay $41)", variant.tweak, walk);
    CompareHire(ctx, "a selection without a window", "selected neighbor12", [](HireWorld &w) { w.list.rows = {{11, 0}, {12, 0}, {98, 0}}; }, [](Hire &hire, HireWorld &world) {
        hire->mList = world.list.As<cITSWinListBox>();
        SelectRow(hire, world, 1);
        SelectRow(hire, world, 0);
        SelectRow(hire, world, 2);
    });
    CompareHire(ctx, "a selection without the badge grid", "noBadges.SetCaption(Al-Dee has none)", kAsItIs, [](Hire &hire, HireWorld &world) {
        Open(hire, world);
        hire->mBadges = nullptr;
        SelectRow(hire, world, 0);
        SelectRow(hire, world, 1);
    });
}

DIFF_TEST(TSWinProcHireEmployees_Hire, 0x6ece9d) // and 0x6ed0d2, 0x6ecee0, 0x6ece76, 0x6ec71c, 0x6ed5a1, 0x6ed45a, 0x6ed520, 0x6edc95, 0x6edcde
{
    BusinessStands stands;
    const auto hireRows = [](std::initializer_list<int32_t> rows, bool withBusiness) {
        return [hired = std::vector<int32_t>(rows), withBusiness](Hire &hire, HireWorld &world) {
            Open(hire, world);
            if (withBusiness) hire->mBusiness = world.business.As<cITSBusinessObject>();
            for (int32_t row : hired) {
                SelectRow(hire, world, row);
                Click(hire, world, Dialog::kHireButton);
                Click(hire, world, Dialog::kHireButton);
            }
            Click(hire, world, Dialog::kAcceptButton);
            Log(world.stackObject.IdsText());
        };
    };
    CompareHire(ctx, "two without jobs", "ids: 11 14", kAsItIs, hireRows({0, 3}, true));
    CompareHire(ctx, "in another order", "ids: 11 14", kAsItIs, hireRows({3, 0}, true));
    for (uint32_t answer : {static_cast<uint32_t>(cGZWinMsgBox::kButtonYes), 0u, 0x99u}) {
        const auto answers = [answer](HireWorld &world) { world.dialogAnswer = answer; };
        CompareHire(ctx, "one with a job", "toolbar.ShowDialog(Bo-Dee has a job,The Game", answers, hireRows({0, 1}, true));
        CompareHire(ctx, "one with a business", "toolbar.ShowDialog(Ed-Ash has a job", answers, hireRows({4}, true));
        CompareHire(ctx, "three with jobs", "toolbar.ShowDialog(several have a job", answers, hireRows({1, 2, 4, 3}, true));
    }
    CompareHire(ctx, "without a toolbar to ask", "command", [](HireWorld &w) { w.cells.Set(0x10cc28c, nullptr); }, hireRows({1}, true));
    CompareHire(ctx, "without a business", "ids: 11 12", kAsItIs, hireRows({0}, false));
    CompareHire(ctx, "without the business's lot", "ids: 11 12", [](HireWorld &w) { w.business.lotNumber = 0; }, hireRows({0}, true));
    CompareHire(ctx, "without the script's array", "ids:", kAsItIs, [](Hire &hire, HireWorld &world) {
        Open(hire, world);
        hire->mBusiness = world.business.As<cITSBusinessObject>();
        SelectRow(hire, world, 0);
        Click(hire, world, Dialog::kHireButton);
        {
            difftest::NotCounted quiet;
            world.stackObject.ids.reset();
        }
        Click(hire, world, Dialog::kAcceptButton);
        hire->mStackObject = nullptr;
        Click(hire, world, Dialog::kAcceptButton);
        Log(world.stackObject.IdsText());
    });
    CompareHire(ctx, "dismissed again", "list.SetCellImage(1,0,null)", kAsItIs, [](Hire &hire, HireWorld &world) {
        Open(hire, world);
        SelectRow(hire, world, 1);
        Click(hire, world, Dialog::kDismissButton); // who is not hired
        Click(hire, world, Dialog::kHireButton);
        SelectRow(hire, world, 2);
        Click(hire, world, Dialog::kHireButton); // the last job
        SelectRow(hire, world, 1);
        Click(hire, world, Dialog::kDismissButton);
        Click(hire, world, Dialog::kDismissButton);
        SelectRow(hire, world, -1);
        Click(hire, world, Dialog::kHireButton); // no one
        Click(hire, world, Dialog::kDismissButton);
        Click(hire, world, Dialog::kCancelButton);
        Click(hire, world, 0x1234);
        Command(hire, world, 0x5555, Dialog::kHireButton);
        WindowMessage message = Message(WindowMessage::kCommand, kCommandButtonClick, Dialog::kHireButton);
        Log("without a window: " + N(hire.Call<bool>(25, nullptr, &message)));
        Close(hire, world);
        Click(hire, world, Dialog::kCancelButton); // closed already
    });
    CompareHire(ctx, "any number", "jobsLeft.SetCaption(#-2 left)", [](HireWorld &w) { w.arguments = -1; }, hireRows({0}, true));
}
