// Differential tests for the window about a business and all that is in it (docs/subsystems/ui-game/object-and-lot-dialogs.md):
//   - cTSWinProcManageBusiness      (0x180 bytes, vtables 0xdef468, +4 0xdef488, +8 0xdef49c)
//   - cTSWinProcNeighborGrid        (0x190 bytes, 0xdef504, +8 0xdef5d4, +0xc 0xdef5e8, +0x160 0xdef5fc), and its two kinds:
//     cTSWinProcCustomerGrid (0x198 bytes, 0xdef610...) and cTSWinProcEmployeeGrid (0x198 bytes, 0xdef71c...)
//   - cTSWinProcSimThumbnail and its two kinds, the cells of these grids (0xdefaec, 0xdefa7c)
//   - cTSWinProcEmployeePanel       (0xc8 bytes, 0xdef828) and cTSWinProcBuildBusinessPanel (0x60 bytes, 0xdef890, +8 0xdef8fc)
// The world is tests/ui_business_manage_fx.h's. Everything in the window is made by the window, so that every scenario
// starts from one. cTSWinProcGrid runs on both sides.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all of the classes'
//     functions. Their answers show in what the code does.
//   - 0x6f0ec7 (the neighbours' grid's constructor) leaves the lot's number (+0x164) as it was; ours starts it at 0. AttachGrid
//     (0x6f2b7c) sets it before anything reads it, so its value in a new grid is not compared.
//   - 0x6f200a (LoadThumbnail) without the UI script leaves the grid a cell short; with people to show, cTSWinProcGrid then
//     reads past its cells (0x747569, not this lane's). The script is missing only while the grid measures a cell.
//   - 0x6f1f97 (the employees' CreateCell) drops the thumbnail's pointer after LoadThumbnail (0x6f1ff5), so that one whose
//     script does not load stays behind; ours lets it go. The blocks left are checked for ours only.
//   - 0x6f35d4 (Load) without the line's window crashes at 0x935148 (GetChildCaption); the line is taken away later.
#include "ui_business_manage_fx.h"
#include "vt_pairs.h"

using namespace vacdlg;
using Manage = cTSWinProcManageBusiness;
using NeighborGrid = cTSWinProcNeighborGrid;
using CustomerGrid = cTSWinProcCustomerGrid;
using EmployeeGrid = cTSWinProcEmployeeGrid;
using SimThumbnail = cTSWinProcSimThumbnail;
using EmployeeThumbnail = cTSWinProcEmployeeThumbnail;
using CustomerThumbnail = cTSWinProcCustomerThumbnail;
using EmployeePanel = cTSWinProcEmployeePanel;
using PricesPanel = cTSWinProcBuildBusinessPanel;

namespace vacdlg {
inline const ClassFacts kManage{0x180, 0x6f0d4b, 0x6f1126, {}};
inline const ClassFacts kNeighborGrid{0x190, 0x6f0ec7, 0x6f1265, {}};
inline const ClassFacts kEmployeeGrid{0x198, 0x6f0c8b, 0x6f0fce, {}};
inline const ClassFacts kCustomerThumbnail{0x20, 0x6f0c4c, 0x6f1031, {}};
inline const ClassFacts kEmployeePanel{0xc8, 0x6f0cd5, 0x6f1075, {}};
inline const ClassFacts kPricesPanel{0x60, 0x6f0b96, 0x6f0f65, {}};
template <> inline const ClassFacts &FactsOf<Manage>() { return kManage; }
template <> inline const ClassFacts &FactsOf<NeighborGrid>() { return kNeighborGrid; }
template <> inline const ClassFacts &FactsOf<EmployeeGrid>() { return kEmployeeGrid; }
template <> inline const ClassFacts &FactsOf<CustomerThumbnail>() { return kCustomerThumbnail; }
template <> inline const ClassFacts &FactsOf<EmployeePanel>() { return kEmployeePanel; }
template <> inline const ClassFacts &FactsOf<PricesPanel>() { return kPricesPanel; }
} // namespace vacdlg

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcManageBusiness+0", Manage::kOriginalVTable, &Manage::OwnVTable},
    {"cTSWinProcManageBusiness+4", Manage::kOriginalTargetVTable, &Manage::OwnTargetVTable},
    {"cTSWinProcManageBusiness+8", Manage::kOriginalWinProcVTable, &Manage::OwnWinProcVTable},
    {"cTSWinProcNeighborGrid+0", NeighborGrid::kOriginalVTable, &NeighborGrid::OwnVTable},
    {"cTSWinProcNeighborGrid+8", NeighborGrid::kOriginalGridVTable, &NeighborGrid::OwnGridVTable},
    {"cTSWinProcNeighborGrid+12", NeighborGrid::kOriginalMsgTargetVTable, &NeighborGrid::OwnMsgTargetVTable},
    {"cTSWinProcNeighborGrid+352", NeighborGrid::kOriginalFilterVTable, &NeighborGrid::OwnFilterVTable},
    {"cTSWinProcCustomerGrid+0", CustomerGrid::kOriginalVTable, &CustomerGrid::OwnVTable},
    {"cTSWinProcCustomerGrid+8", CustomerGrid::kOriginalGridVTable, &CustomerGrid::OwnGridVTable},
    {"cTSWinProcCustomerGrid+12", CustomerGrid::kOriginalMsgTargetVTable, &CustomerGrid::OwnMsgTargetVTable},
    {"cTSWinProcCustomerGrid+352", CustomerGrid::kOriginalFilterVTable, &CustomerGrid::OwnFilterVTable},
    {"cTSWinProcEmployeeGrid+0", EmployeeGrid::kOriginalVTable, &EmployeeGrid::OwnVTable},
    {"cTSWinProcEmployeeGrid+8", EmployeeGrid::kOriginalGridVTable, &EmployeeGrid::OwnGridVTable},
    {"cTSWinProcEmployeeGrid+12", EmployeeGrid::kOriginalMsgTargetVTable, &EmployeeGrid::OwnMsgTargetVTable},
    {"cTSWinProcEmployeeGrid+352", EmployeeGrid::kOriginalFilterVTable, &EmployeeGrid::OwnFilterVTable},
    {"cTSWinProcSimThumbnail+0", SimThumbnail::kOriginalVTable, &SimThumbnail::OwnVTable},
    {"cTSWinProcEmployeeThumbnail+0", EmployeeThumbnail::kOriginalVTable, &EmployeeThumbnail::OwnVTable},
    {"cTSWinProcCustomerThumbnail+0", CustomerThumbnail::kOriginalVTable, &CustomerThumbnail::OwnVTable},
    {"cTSWinProcEmployeePanel+0", EmployeePanel::kOriginalVTable, &EmployeePanel::OwnVTable},
    {"cTSWinProcBuildBusinessPanel+0", PricesPanel::kOriginalVTable, &PricesPanel::OwnVTable},
    {"cTSWinProcBuildBusinessPanel+8", PricesPanel::kOriginalTargetVTable, &PricesPanel::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using Tweak = std::function<void(ManageWorld &)>;
using ManageSubject = Subject<Manage>;
using Step = std::function<void(ManageSubject &, ManageWorld &)>;

constexpr int32_t kLot = 7;

void LogManage(const Manage *manage)
{
    std::string bars;
    for (const auto &bar : manage->mProfitBars) bars += bar ? "1" : "0";
    Log("page " + X(manage->mPage) + ", lot " + N(manage->mLotNumber) + ", docked " + N(manage->mDocked) + ", highest rank " +
        N(manage->mHighestRank) + ", business " + N(static_cast<bool>(manage->mBusiness)) + ", window " +
        N(static_cast<bool>(manage->mWindow)) + ", range " + N(manage->mUseGlobalProfitRange) + N(manage->mUnidentified169) + " " +
        N(static_cast<int32_t>(manage->mProfitRangeStep)) + ", bars " + bars + ", parts " +
        N(static_cast<bool>(manage->mMoneyAnimation)) + N(static_cast<bool>(manage->mRewards)) +
        N(static_cast<bool>(manage->mEmployees)) + N(static_cast<bool>(manage->mCustomers)) +
        N(static_cast<bool>(manage->mPrices)) + ", shown for " + N(manage->mSinceShown.mStart != 0) + " mode " +
        N(manage->mSinceShown.mMode));
    Log("formats '" + manage->mSummaryRankFormat.mString + "' '" + manage->mSummaryValueFormat.mString + "' '" +
        manage->mSummaryProfitFormat.mString + "' '" + manage->mRankFormat.mString + "' '" + manage->mValueFormat.mString +
        "' '" + manage->mStarsFormat.mString + "' '" + manage->mNextRankFormat.mString + "' '" +
        manage->mRankNameFormat.mString + "'");
}

void Attach(ManageSubject &manage, ManageWorld &world, bool docked = true)
{
    Log("attached " + N(manage.Call<bool>(3, &world.window, kLot, Junk(docked))));
    LogManage(manage.get());
}
bool Click(ManageSubject &manage, ManageWorld &world, uint32_t button)
{
    WindowMessage click = Message(WindowMessage::kCommand, kCommandButtonClick, button);
    const bool taken = manage.CallFace<bool>(8, 13, &world.window, &click);
    Log("clicked " + X(button) + ": " + N(taken));
    return taken;
}
void Detach(ManageSubject &manage, ManageWorld &world)
{
    WindowMessage message{};
    gLogReleases = true; // what goes first
    const bool taken = manage.CallFace<bool>(8, 7, &world.window, &message);
    gLogReleases = false;
    Log("detached " + N(taken));
    LogManage(manage.get());
}
void OpenPage(ManageSubject &manage, ManageWorld &world, uint32_t page)
{
    world.pageButtons[page - 1]->isOn = true; // the button has turned itself on by the time of its command
    Click(manage, world, 0xab00 | page);
}

// `tweak`, then the window attached, then `step`; at the end the window is detached.
void CompareManage(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                   const Step &step, bool docked = true)
{
    CompareBoth<Manage, ManageWorld>(ctx, what, expected, tweak, [&](ManageSubject &manage, ManageWorld &world) {
        manage.Call<uint32_t>(1); // the caller's reference
        Attach(manage, world, docked);
        step(manage, world);
        Detach(manage, world);
    });
}
const Tweak kPlain = [](ManageWorld &) {};
const Step kNothing = [](ManageSubject &, ManageWorld &) {};

// Takes the child with this id away from its window.
void Remove(Win &window, uint32_t id)
{
    difftest::NotCounted quiet;
    for (size_t i = 0; i < window.children.size(); ++i) {
        if (window.children[i]->win->id != id) continue;
        window.children.erase(window.children.begin() + static_cast<ptrdiff_t>(i));
        return;
    }
    std::abort(); // no such child: the test is wrong
}

// The people of the pages: two of them are on the lot.
void People(ManageWorld &world)
{
    world.AddEmployee(21, "Ann", 2, 90, false);
    world.AddEmployee(22, "Bob", -3, 45, true);
    world.AddEmployee(23, "Cleo", 0, 60, true).neighbor.isWoman = true;
    world.AddCustomer(31, "Dan", -2, false);
    world.AddCustomer(32, "Eve", 4, true);
    world.AddCustomer(33, "Fay", 0, false);
}

// The windows' messages that were posted, given to the window they were for (a grid's or a panel's).
void Deliver(ManageWorld &world, void *procedure, Win &window)
{
    std::vector<WindowMessage> messages;
    {
        difftest::NotCounted quiet;
        messages.swap(world.posted);
    }
    for (WindowMessage &message : messages) Log("told: " + N(CallSlot<bool>(procedure, 3, &window, &message)));
    difftest::NotCounted quiet;
    std::vector<WindowMessage>().swap(messages);
}
void ClickThumbnail(ManageWorld &world, size_t cell, uint32_t button, int32_t command, void *grid, Win &gridWindow)
{
    Cell &thumbnail = *world.gridCells[cell];
    WindowMessage click = Message(WindowMessage::kCommand, static_cast<uint32_t>(command), button);
    Log(thumbnail.window.name + " clicked " + X(button) + ": " +
        N(CallSlot<bool>(thumbnail.window.proc, 3, &thumbnail.window, &click)));
    if (grid) Deliver(world, grid, gridWindow);
}
void TickAll(ManageWorld &world)
{
    for (const auto &cell : world.gridCells) {
        if (cell->window.proc) Log("ticked " + N(CallSlot<bool>(cell->window.proc, 24, &cell->window)));
    }
}

} // namespace

// ---- lifetimes -------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcManageBusiness_Lifetime, 0x6f2701) // and 0x6f0d4b, 0x6f1126, 0x6f147f, 0x6f2e28
{
    ManageStands stands;
    CheckCreate<Manage>(ctx, 0x6f2701, &Manage::Create, 0,
                        {cITSWinProcManageBusiness::kIid, 1u, 0x452294aau, 0x5386d516u, 0x26ce5d28u, 0x2ed8bb20u, 0x1234u});
    CheckDeleting<Manage>(ctx, "ManageBusiness", 5, 8);
    CheckLifetime<Manage>(
        ctx, "ManageBusiness",
        [](Manage &manage, BusinessWorld &world) {
            for (cRZString *text : {&manage.mSummaryRankFormat, &manage.mSummaryValueFormat, &manage.mSummaryProfitFormat,
                                    &manage.mRankFormat, &manage.mValueFormat, &manage.mStarsFormat, &manage.mNextRankFormat,
                                    &manage.mRankNameFormat})
                text->mString = kLongText;
            Fill(world, manage.mBusiness, "business");
            Fill(world, manage.mWindow, "window");
            Fill(world, manage.mMoneyAnimation, "moneyAnimation");
            Fill(world, manage.mRewards, "rewards");
            for (int day = 0; day < Manage::kProfitDays; ++day)
                Fill(world, manage.mProfitBars[day], ("bar of day " + N(day)).c_str());
            Fill(world, manage.mEmployees, "employees");
            Fill(world, manage.mCustomers, "customers");
            Fill(world, manage.mPrices, "prices");
        },
        [](const Manage &manage) {
            LogManage(&manage);
            std::string ids;
            for (uint32_t id : manage.mMessageIds) ids += " " + X(id);
            Log("messages" + ids);
            Log("clock " + N(static_cast<int32_t>(manage.mSinceShown.mStart)) + " " +
                N(static_cast<int32_t>(manage.mSinceShown.mAccumulated)));
        });
}

DIFF_TEST(TSWinProcManageBusiness_PartsLifetime, 0x6f0cd5) // and 0x6f0ec7, 0x6f1265, 0x6f14a1, 0x6f0c8b, 0x6f0fce, 0x6f13db,
                                                           // 0x6f0c4c, 0x6f1031, 0x6f141f, 0x6f12a4, 0x6f1460, 0x6f1075, 0x6f143e, 0x6f0b96,
                                                           // 0x6f0f65, 0x6f13bc
{
    ManageStands stands;
    CheckDeleting<NeighborGrid>(ctx, "NeighborGrid");
    CheckDeleting<EmployeeGrid>(ctx, "EmployeeGrid");
    CheckDeleting<CustomerThumbnail>(ctx, "CustomerThumbnail");
    CheckDeleting<EmployeePanel>(ctx, "EmployeePanel");
    CheckDeleting<PricesPanel>(ctx, "PricesPanel");

    const auto fillGrid = [](NeighborGrid &grid, BusinessWorld &world) {
        Fill(world, grid.mWindow, "window");
        for (int16_t id = 0; id < 20; ++id) grid.mNeighborIds.push_back(id);
    };
    const auto logGrid = [](const NeighborGrid &grid) {
        Log("script " + X(grid.mThumbnailScript) + ", people " +
            N(static_cast<int32_t>(grid.mNeighborIds.size())) + ", clock " + N(grid.mSinceClick.mMode) + " " +
            N(static_cast<int32_t>(grid.mSinceClick.mStart)) + " " + N(static_cast<int32_t>(grid.mSinceClick.mAccumulated)) +
            ", flags " + X(grid.mFlags));
    };
    CheckLifetime<NeighborGrid>(ctx, "NeighborGrid", fillGrid, logGrid);
    CheckLifetime<EmployeeGrid>(
        ctx, "EmployeeGrid",
        [&](EmployeeGrid &grid, BusinessWorld &world) {
            fillGrid(grid, world);
            Fill(world, grid.mSelected, "selected");
        },
        [&](const EmployeeGrid &grid) {
            logGrid(grid);
            Log("selected " + N(static_cast<bool>(grid.mSelected)));
        });
    CheckLifetime<CustomerThumbnail>(
        ctx, "CustomerThumbnail",
        [](CustomerThumbnail &thumbnail, BusinessWorld &world) {
            Fill(world, thumbnail.mWindow, "window");
            Fill(world, thumbnail.mMask, "mask");
            Fill(world, thumbnail.mBusiness, "business");
        },
        [](const CustomerThumbnail &thumbnail) {
            Log("neighbour " + N(thumbnail.mNeighborId) + " " + X(thumbnail.mPersonDataId) + ", lot " + N(thumbnail.mLotNumber) +
                N(static_cast<bool>(thumbnail.mWindow)) + N(static_cast<bool>(thumbnail.mMask)) +
                N(static_cast<bool>(thumbnail.mBusiness)));
        });
    CheckLifetime<EmployeePanel>(
        ctx, "EmployeePanel",
        [](EmployeePanel &panel, BusinessWorld &world) {
            for (cRZString *text : {&panel.mNoNameText, &panel.mWageFormat, &panel.mStatusFormat, &panel.mNoBadgesFormat})
                text->mString = kLongText;
            Fill(world, panel.mWindow, "window");
            Fill(world, panel.mGrid, "grid");
            Fill(world, panel.mSkills.mBars[0], "bar 0");
            Fill(world, panel.mSkills.mBars[9], "bar 9");
            Fill(world, panel.mBadges, "badges");
        },
        [](const EmployeePanel &panel) {
            Log("tab " + N(panel.mTab) + " " + N(static_cast<bool>(panel.mWindow)) + N(static_cast<bool>(panel.mGrid)) +
                N(static_cast<bool>(panel.mBadges)) + N(panel.mBusiness != nullptr) + " '" + panel.mNoNameText.mString +
                panel.mWageFormat.mString + panel.mStatusFormat.mString + panel.mNoBadgesFormat.mString + "'");
        });
    CheckLifetime<PricesPanel>(
        ctx, "PricesPanel",
        [](PricesPanel &panel, BusinessWorld &world) {
            for (cRZString *text : {&panel.mProfitFormat, &panel.mLossFormat}) text->mString = kLongText;
            Fill(world, panel.mWindow, "window");
        },
        [](const PricesPanel &panel) {
            Log("lot " + N(panel.mLotNumber) + ", mode " + N(panel.mModeBefore) + ", window " +
                N(static_cast<bool>(panel.mWindow)) + ", messages " + N(static_cast<int32_t>(panel.mMessageIds.size())) + " '" +
                panel.mProfitFormat.mString + panel.mLossFormat.mString + "'");
        });
}

// ---- the window ------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcManageBusiness_Attach, 0x6f2af0) // and 0x6f35d4, 0x6f1e15, 0x6f4888, 0x6f4e03, 0x6f3811, 0x6f3a22, 0x6f3a43,
                                                    // 0x6f3975, 0x6f3897, 0x6f3778, 0x6f200a, 0x6f2b7c, 0x6f2931, 0x6f291b, 0x6f47f2, 0x6f4d45
{
    ManageStands stands;
    CompareBoth<Manage, ManageWorld>(ctx, "no window", "attached 0", kPlain, [](ManageSubject &manage, ManageWorld &world) {
        manage.Call<uint32_t>(1);
        Log("attached " + N(manage.Call<bool>(3, static_cast<void *>(nullptr), 9, Junk(false))));
        LogManage(manage.get());
        // What is no window, and a window that does not take a procedure.
        Log("attached " + N(manage.Call<bool>(3, &world.lots, 10, Junk(true))));
        LogManage(manage.get());
        world.window.gen.On<7, 1>([](const uint32_t *) { return false; });
        Log("attached " + N(manage.Call<bool>(3, &world.window, 11, Junk(false))));
        LogManage(manage.get());
        // A window that says it took the procedure and did not.
        world.window.gen.On<7, 1>([](const uint32_t *) { return true; });
        Log("attached " + N(manage.Call<bool>(3, &world.window, 12, Junk(false))));
        LogManage(manage.get());
        manage.Call<void>(5, Junk(true)); // nothing to show
        Log("visible " + N(manage.Call<bool>(4)) + ", window " + NameOf(manage.Call<uint32_t>(6)));
        WindowMessage message{};
        Log("detached " + N(manage.CallFace<bool>(8, 7, &world.window, &message)));
    });

    const Variant<ManageWorld> variants[] = {
        {"plain", kPlain},
        {"people", &People},
        {"no business", [](ManageWorld &w) { w.business.loaded = false; }},
        {"no info", [](ManageWorld &w) { w.business.info = nullptr; }},
        {"no properties", [](ManageWorld &w) { w.haveProperties = false; }},
        {"other properties", [](ManageWorld &w) { w.properties = {{"kSomething", "1"}}; }},
        {"own range", [](ManageWorld &w) { w.properties = {{"kUseGlobalProfitRange", "false"}, {"kProfitRangeStep", "500"}}; }},
        {"no step", [](ManageWorld &w) { w.properties = {{"kUseGlobalProfitRange", "true"}, {"kProfitRangeStep", "0"}}; }},
        {"no constants", [](ManageWorld &w) { w.constants.faces.clear(); }},
        {"community lot", [](ManageWorld &w) { w.lotType = 1; }},
        {"community lot, moving", [](ManageWorld &w) { w.lotType = 1, w.transition.mUnidentified01 = true; }},
        {"community lot, other transition", [](ManageWorld &w) { w.lotType = 1, w.transition.mActive = true; }},
        {"community lot, cheats", [](ManageWorld &w) { w.lotType = 1, w.cheats = true; }},
        {"community lot, slot 37", [](ManageWorld &w) { w.lotType = 1, w.slot37 = true; }},
        {"community lot, both", [](ManageWorld &w) { w.lotType = 1, w.cheats = w.slot37 = true; }},
        {"no animation", [](ManageWorld &w) { Remove(w.window, Manage::kMoneyAnimation); }},
        {"no rank page", [](ManageWorld &w) { Remove(w.pagesHost, Manage::kRankPage); }},
        {"no finances page", [](ManageWorld &w) { Remove(w.pagesHost, Manage::kFinancesPage); }},
        {"no employees page", [](ManageWorld &w) { Remove(w.pagesHost, Manage::kEmployeesPage); }},
        {"no customers page", [](ManageWorld &w) { Remove(w.pagesHost, Manage::kCustomersPage); }},
        {"no prices page", [](ManageWorld &w) { Remove(w.pagesHost, Manage::kPricesPage); }},
        {"no third day", [](ManageWorld &w) { Remove(w.finances.page, Manage::kProfitBars | 2); }},
        {"no bars", [](ManageWorld &w) { w.classes.erase(cITSWinProcFillBar::kClassId); }},
        {"no grid place", [](ManageWorld &w) { Remove(w.employees.page, EmployeePanel::kGridHost); }},
        {"no badges place", [](ManageWorld &w) { Remove(w.employees.page, EmployeePanel::kBadgesPage); }},
        {"no thumbnails", [](ManageWorld &w) { People(w), w.scriptsLoad = false; }},
        {"loaded, not reported", [](ManageWorld &w) { People(w), w.scriptsReport = false; }},
        {"pages folded away", [](ManageWorld &w) { w.pagesHost.flags = 2; }},
    };
    for (bool docked : {true, false}) {
        for (const auto &variant : variants) {
            CompareManage(ctx, std::string(variant.name) + (docked ? ", docked" : ", in a dialog"), "attached 1", variant.tweak,
                          [](ManageSubject &manage, ManageWorld &) {
                              Log("visible " + N(manage.Call<bool>(4)) + ", window " + NameOf(manage.Call<uint32_t>(6)));
                          },
                          docked);
        }
    }
    // Once more: the formats stay, the parts are new.
    CompareManage(ctx, "attached twice", "attached 1", &People, [](ManageSubject &manage, ManageWorld &world) {
        {
            difftest::NotCounted quiet;
            world.summaryRank.caption.mString = world.rank.rank.caption.mString = "another format %s";
        }
        Attach(manage, world, false);
        Attach(manage, world, true);
    });
}

DIFF_TEST(TSWinProcManageBusiness_Show, 0x6f34f7) // and 0x6f2bc8, 0x6f41da, 0x6f321f, 0x6f2185, 0x6f273c
{
    ManageStands stands;
    const auto show = [](bool on) {
        return [on](ManageSubject &manage, ManageWorld &world) {
            world.ticks += 5;
            Log(on ? "-- show" : "-- hide");
            manage.Call<void>(5, Junk(on));
            Log("visible " + N(manage.Call<bool>(4)));
            LogManage(manage.get());
        };
    };
    CompareManage(ctx, "shown and hidden", "manage.SetVisible(1)", kPlain, [&](ManageSubject &manage, ManageWorld &world) {
        world.finances.page.flags = 3; // a page that shows without being the open one
        for (bool on : {false, true, true, false}) show(on)(manage, world);
        OpenPage(manage, world, 1);
        for (bool on : {true, false, true}) show(on)(manage, world);
        OpenPage(manage, world, 5);
        for (bool on : {false, true}) show(on)(manage, world);
        world.pagesHost.flags = 0;
        for (bool on : {false, true}) show(on)(manage, world);
    });
    CompareManage(
        ctx, "in a dialog", "manage.SetVisible(1)", kPlain,
        [&](ManageSubject &manage, ManageWorld &world) {
            for (bool on : {false, true}) show(on)(manage, world);
        },
        false);
    CompareManage(ctx, "without a business", "manage.Hide", [](ManageWorld &w) { w.business.loaded = false; },
                  [&](ManageSubject &manage, ManageWorld &world) {
                      for (bool on : {false, true}) show(on)(manage, world);
                  });
    // The line: each click shows the next text.
    const Variant<ManageWorld> variants[] = {
        {"plain", kPlain},
        {"employees", &People},
        {"no info", [](ManageWorld &w) { w.business.info = nullptr; }},
        {"nothing shown", [](ManageWorld &w) { w.summaryRank.flags = 0; }},
        {"all shown", [](ManageWorld &w) { w.summaryValue.flags = w.summaryProfit.flags = 1; }},
        {"no value", [](ManageWorld &w) { Remove(w.summary, Manage::kSummaryValue); }},
        {"worth nothing", [](ManageWorld &w) { w.info.summary.mRank = -9; }},
        {"no tuning", [](ManageWorld &w) { People(w), w.tuningFloats.clear(); }},
        {"an employee without terms", [](ManageWorld &w) { People(w), w.info.employees.erase(22); }},
    };
    for (const auto &variant : variants) {
        CompareManage(ctx, std::string("the line, ") + variant.name, "clicked", variant.tweak,
                      [](ManageSubject &manage, ManageWorld &world) {
                          for (uint32_t text : {0xa002u, 0xa003u, 0xa004u, 0xa002u}) Click(manage, world, text);
                          Remove(world.window, Manage::kSummary);
                          Click(manage, world, 0xa002);
                          manage.Call<void>(5, Junk(true));
                      });
    }
}

// Each part's window goes while the part is still held: what it lets go of then, and what it does without its window.
DIFF_TEST(TSWinProcManageBusiness_DetachedParts, 0x6f4eb0) // and 0x6f4d7b, 0x6f4dd4, 0x6f4df7, 0x6f4d45, 0x6f4ed1, 0x6f4db4,
                                                           // 0x6f3b3f
{
    ManageStands stands;
    const auto detach = [](const char *what, void *part, Win &window) {
        WindowMessage message{};
        gLogReleases = true;
        const bool taken = CallSlot<bool>(part, 7, &window, &message);
        gLogReleases = false;
        Log(std::string(what) + " detached: " + N(taken));
    };
    const auto logClock = [](const NeighborGrid *grid) {
        Log("clock " + N(grid->mSinceClick.mMode) + " " + N(static_cast<int32_t>(grid->mSinceClick.mStart)) + " " +
            N(static_cast<int32_t>(grid->mSinceClick.mAccumulated)) + ", window " + N(static_cast<bool>(grid->mWindow)));
    };
    CompareManage(ctx, "employees, detached", "grid detached", &People, [&](ManageSubject &manage, ManageWorld &world) {
        OpenPage(manage, world, 3);
        EmployeePanel *const panel = manage->mEmployees.Get();
        EmployeeGrid *const grid = panel->mGrid.Get();
        ClickThumbnail(world, world.gridCells.size() - 1, SimThumbnail::kOnLotButton, static_cast<int32_t>(SimThumbnail::kCommandButtonClick), grid,
                       world.employees.gridHost);
        world.ticks += 40;
        detach("grid", grid, world.employees.gridHost);
        logClock(grid);
        Log("selected " + N(static_cast<bool>(grid->mSelected)));
        detach("panel", panel, world.employees.page);
        Log("business " + N(panel->mBusiness != nullptr) + ", window " + N(static_cast<bool>(panel->mWindow)));
    });
    CompareManage(ctx, "customers, detached", "grid detached", &People, [&](ManageSubject &manage, ManageWorld &world) {
        OpenPage(manage, world, 4);
        CustomerGrid *const grid = manage->mCustomers.Get();
        NeighborGrid *const people = grid; // by its own slots
        Log("attached to nothing: " + N(people->AttachGrid(nullptr, 9, 0x1234)) + ", lot " + N(grid->mLotNumber) + ", script " +
            X(grid->mThumbnailScript));
        cTSWinProcGrid::GridCell empty{};
        Log("filled " + N(people->PopulateCell(&empty, 0)) + N(people->PopulateCell(&grid->mCells.front(), 99)) +
            N(people->PopulateCell(&grid->mCells.front(), static_cast<uint32_t>(grid->mNeighborIds.size()))));
        WindowMessage enter = Message(WindowMessage::kMouseEnter);
        Cell &cell = *world.gridCells.back();
        void *const filter = cell.filter;
        Log("filtered " + N(CallSlot<bool>(filter, 3, &cell.popupArea, &enter)) + ", popup " + N(static_cast<bool>(grid->mPopup)));
        for (const auto &each : world.gridCells) {
            if (!each->window.proc) continue; // the one the grid measured
            auto *const thumbnail = static_cast<CustomerThumbnail *>(static_cast<cIGZWinProc *>(each->window.proc));
            detach(each->window.name.c_str(), thumbnail, each->window);
            Log("window " + N(static_cast<bool>(thumbnail->mWindow)) + ", mask " + N(static_cast<bool>(thumbnail->mMask)) +
                ", business " + N(static_cast<bool>(thumbnail->mBusiness)));
        }
        detach("grid", grid, world.customers.page);
        logClock(grid);
        Log("popup " + N(static_cast<bool>(grid->mPopup)));
        Log("filtered " + N(CallSlot<bool>(filter, 3, &cell.popupArea, &enter)) + ", popup " + N(static_cast<bool>(grid->mPopup)));
    });
    CompareManage(ctx, "the popup, next to nothing", "popup.", &People, [&](ManageSubject &manage, ManageWorld &world) {
        OpenPage(manage, world, 4);
        CustomerGrid *const grid = manage->mCustomers.Get();
        if (manage.route == Route::kOriginal) {
            ctx.Original<void(__thiscall *)(void *, ifaces::cIGZWin *)>(0x6f3b3f)(grid, nullptr);
        } else {
            grid->ShowPopup(nullptr);
        }
        Log("popup " + N(static_cast<bool>(grid->mPopup)));
    });
    CompareManage(ctx, "prices, detached", "panel detached", kPlain, [&](ManageSubject &manage, ManageWorld &world) {
        OpenPage(manage, world, 5);
        PricesPanel *const panel = manage->mPrices.Get();
        detach("panel", panel, world.prices.page);
        Log("window " + N(static_cast<bool>(panel->mWindow)));
    });
}

// ---- messages --------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcManageBusiness_Messages, 0x6f2347) // and 0x6f1d8e, 0x6f3ca3
{
    ManageStands stands;
    struct Data {
        std::optional<uint32_t> one;
        bool two = false, three = false;
    };
    static const auto tell = [](ManageSubject &manage, ManageWorld &world, uint32_t type, Data data = {}) {
        world.ticks += 5;
        difftest::NotCounted quiet;
        Obj message("message");
        message.faces[cIGZMessage2Standard::kIid] = &message;
        message.On<4, 0>([type](const uint32_t *) { return type; });
        message.On<8, 0>([&](const uint32_t *) { return data.one.has_value(); });
        message.On<9, 0>([&](const uint32_t *) { return data.one.value_or(0xdddd); });
        message.On<13, 0>([&](const uint32_t *) { return bool(data.two); });
        message.On<18, 0>([&](const uint32_t *) { return bool(data.three); });
        Log("-- " + X(type) + " " + (data.one ? X(*data.one) : "-"));
        Log("taken " + N(manage.CallFace<bool>(4, 3, &message)) + ", " + N(message.refs));
        LogManage(manage.get());
    };
    constexpr uint32_t kModeChanged = 0x4c3220e7, kLotModified = 0x88, kUnidentified8b = 0x8b, kOpened = 0xf0597bec,
                       kClosed = 0xf0597bf3, kChanged = 0xb089e740, kEarned = 0x50c9188a, kPageKey = 0x3099b5f2,
                       kPagesKey = 0x3099b7db;

    CompareManage(ctx, "no message", "taken 0", kPlain, [](ManageSubject &manage, ManageWorld &world) {
        Log("taken " + N(manage.CallFace<bool>(4, 3, static_cast<void *>(nullptr))));
        Log("taken " + N(manage.CallFace<bool>(4, 3, &world.lots))); // another interface
        tell(manage, world, 0x12345);
    });
    CompareManage(ctx, "modes", "manage.SetVisible(1)", kPlain, [](ManageSubject &manage, ManageWorld &world) {
        for (uint32_t mode = 0; mode < 13; ++mode) {
            tell(manage, world, kModeChanged, {0u}); // hidden before each
            tell(manage, world, kModeChanged, {mode});
            tell(manage, world, kModeChanged, {mode});
        }
    });
    for (uint32_t page : {0u, 1u, 2u}) {
        CompareManage(ctx, "changes, page " + N(page), "taken 1", kPlain, [page](ManageSubject &manage, ManageWorld &world) {
            if (page) OpenPage(manage, world, page);
            for (uint32_t type : {kLotModified, kChanged}) {
                tell(manage, world, type);
                tell(manage, world, type, {7u});
                tell(manage, world, type, {8u});
                if (page) world.pagesHost.children[page - 1]->win->flags = 0; // the page's window is hidden
                tell(manage, world, type, {7u});
                if (page) world.pagesHost.children[page - 1]->win->flags = 1;
                world.pagesHost.flags = 0;
                tell(manage, world, type, {7u});
                world.pagesHost.flags = 1;
            }
            world.window.flags = 0;
            for (uint32_t type : {kLotModified, kChanged}) tell(manage, world, type, {7u});
        });
    }
    CompareManage(ctx, "opened and closed", "manage.Invalidate", kPlain, [](ManageSubject &manage, ManageWorld &world) {
        for (uint32_t type : {kOpened, kClosed, kClosed, kOpened}) {
            tell(manage, world, type);
            tell(manage, world, type, {6u});
            tell(manage, world, type, {7u});
        }
    });
    CompareManage(ctx, "money", "animation.Start", kPlain, [](ManageSubject &manage, ManageWorld &world) {
        tell(manage, world, kEarned, {11u, true, true});
        world.animationRuns = true;
        tell(manage, world, kEarned, {11u, true, true});
        world.animationRuns = false;
        tell(manage, world, kEarned, {12u, true, true});
        tell(manage, world, kEarned, {11u, false, true});
        tell(manage, world, kEarned, {11u, true, false});
        tell(manage, world, kEarned, {std::nullopt, true, true});
        tell(manage, world, kClosed, {7u});
        tell(manage, world, kEarned, {11u, true, true}); // no business any more
    });
    CompareManage(ctx, "money without an animation", "taken 0",
                  [](ManageWorld &w) { Remove(w.window, Manage::kMoneyAnimation); },
                  [](ManageSubject &manage, ManageWorld &world) { tell(manage, world, kEarned, {11u, true, true}); });
    CompareManage(ctx, "8b", "toolbar.ShowPrices(0)", kPlain, [](ManageSubject &manage, ManageWorld &world) {
        OpenPage(manage, world, 2);
        tell(manage, world, kUnidentified8b);
        OpenPage(manage, world, 5);
        tell(manage, world, kUnidentified8b);
        tell(manage, world, kUnidentified8b);
    });
    CompareManage(ctx, "the pages' keys", "pageButton2.SetStyle", kPlain, [](ManageSubject &manage, ManageWorld &world) {
        tell(manage, world, kPageKey);
        for (uint32_t page : {2u, 2u, 3u, 1u, 5u, 5u, 6u}) tell(manage, world, kPageKey, {page});
        world.pageButtons[3]->window.flags = 1; // not enabled
        tell(manage, world, kPageKey, {4u});
        tell(manage, world, kPagesKey);
        tell(manage, world, kPageKey, {2u}); // folded away
        tell(manage, world, kPagesKey);
        tell(manage, world, kPageKey, {2u});
        tell(manage, world, kPagesKey);
        tell(manage, world, kPagesKey);
        Remove(world.window, Manage::kPagesHost);
        tell(manage, world, kPageKey, {2u});
        tell(manage, world, kPagesKey);
    });
}

DIFF_TEST(TSWinProcManageBusiness_Commands, 0x6f49e0) // and 0x6f4c59, 0x6f193b
{
    ManageStands stands;
    for (bool docked : {true, false}) {
        CompareManage(
            ctx, docked ? "buttons, docked" : "buttons, in a dialog", "pageButton1.SetOn", kPlain,
            [](ManageSubject &manage, ManageWorld &world) {
                for (uint32_t page = 1; page <= 5; ++page) {
                    OpenPage(manage, world, page);
                    LogManage(manage.get());
                }
                {
                    // A button just before the pages' first, and one that is none of theirs.
                    difftest::NotCounted quiet;
                    for (const auto &[name, id] : {std::pair{"pageButton0", 0xab00u}, std::pair{"otherButton", 0xa801u}}) {
                        world.pageButtons.push_back(std::make_unique<Button>(name, id));
                        world.Watch(*world.pageButtons.back());
                        world.window.children.push_back(world.pageButtons.back().get());
                    }
                }
                Click(manage, world, 0xa801);
                LogManage(manage.get());
                for (uint32_t page : {5u, 1u}) { // the button of the open page lets go
                    world.pageButtons[page - 1]->isOn = false;
                    Click(manage, world, 0xab00 | page);
                    LogManage(manage.get());
                    OpenPage(manage, world, 1);
                }
                for (uint32_t id : {0xab00u, 0xab06u, 0xab07u, 0u, 0xa001u, 0xa007u, 0xffffffffu}) Click(manage, world, id);
                Remove(world.window, 0xab02);
                Click(manage, world, 0xab02);
                for (int i = 0; i < 3; ++i) Click(manage, world, Manage::kPagesHostButton);
                WindowMessage other = Message(WindowMessage::kCommand, 0x1234, 0xab01);
                Log("another command: " + N(manage.CallFace<bool>(8, 13, &world.window, &other)));
                world.window.flags = 0; // hidden: no clicks
                for (uint32_t id : {0xab01u, 0xa005u, 0xa006u, 0xa002u}) Click(manage, world, id);
                LogManage(manage.get());
            },
            docked);
    }
    const Variant<ManageWorld> variants[] = {
        {"plain", kPlain},
        {"no lot", [](ManageWorld &w) { w.ownLotObj = nullptr; }},
        {"no owner", [](ManageWorld &w) { w.ownerOfLot = 0; }},
    };
    for (const auto &variant : variants) {
        CompareManage(ctx, std::string("rewards, ") + variant.name, "lots.Find(7)", variant.tweak,
                      [](ManageSubject &manage, ManageWorld &world) {
                          for (int i = 0; i < 2; ++i) {
                              Click(manage, world, Manage::kRewardsButton);
                              LogManage(manage.get());
                          }
                          gLogReleases = true;
                          Attach(manage, world); // the rewards' dialog goes
                          gLogReleases = false;
                          Click(manage, world, Manage::kRewardsButton);
                      });
    }
}

DIFF_TEST(TSWinProcManageBusiness_Tick, 0x6f4f65) // and 0x6f4360
{
    ManageStands stands;
    CompareManage(ctx, "ticks", "pageButton5.win.SetFlag(0x2,0)", kPlain, [](ManageSubject &manage, ManageWorld &world) {
        const auto tick = [&](const char *what) {
            Log(std::string("-- ") + what);
            Log("ticked " + N(manage.CallFace<bool>(8, 24, &world.window)));
            LogManage(manage.get());
        };
        for (int32_t mode = 0; mode < 13; ++mode) {
            world.panelMode = mode;
            tick("a mode");
        }
        world.panelMode = 2;
        world.slot69 = true;
        tick("slot 69");
        world.slot69 = false;
        tick("live mode");
        OpenPage(manage, world, 5);
        tick("the prices' page");
        world.panelMode = 5;
        tick("its mode is over");
        OpenPage(manage, world, 1);
        tick("another page");
        world.panelMode = 2;
        world.pagesHost.flags = 0;
        tick("folded away");
        world.pagesHost.flags = 3, world.window.flags = 0;
        tick("hidden");
    });
}

// ---- the pages -------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcManageBusiness_RankPage, 0x6f151d) // and 0x54cb80
{
    ManageStands stands;
    const Variant<ManageWorld> variants[] = {
        {"plain", kPlain},
        {"employees", &People},
        {"no controller", [](ManageWorld &w) { w.lotObjects = {nullptr}; }},
        {"no info", [](ManageWorld &w) { w.business.info = nullptr; }},
        {"highest rank", [](ManageWorld &w) { w.info.summary.mRank = 7; }},
        {"below zero", [](ManageWorld &w) { w.info.summary.mRank = -5, w.controllerAnswers[0] = 0xfffe, w.controllerAnswers[1] = 0x8000; }},
        {"flags 0", [](ManageWorld &w) { w.info.summary.mFlags = 0; }},
        {"flags 4", [](ManageWorld &w) { w.info.summary.mFlags = 4; }},
        {"flags 6", [](ManageWorld &w) { w.info.summary.mFlags = 6; }},
        {"flags f9", [](ManageWorld &w) { w.info.summary.mFlags = 0xfffffff9u; }},
        {"no page", [](ManageWorld &w) { Remove(w.pagesHost, Manage::kRankPage); }},
        {"a missing text", [](ManageWorld &w) { Remove(w.rank.page, Manage::kValueText); }},
    };
    for (const auto &variant : variants) {
        CompareManage(ctx, std::string("rank, ") + variant.name, "clicked 0xab01: 1", variant.tweak,
                      [](ManageSubject &manage, ManageWorld &world) {
                          OpenPage(manage, world, 1);
                          world.info.summary.mRank = 7;
                          OpenPage(manage, world, 1);
                      });
    }
}

DIFF_TEST(TSWinProcManageBusiness_FinancesPage, 0x6f1a61) // and 0x6f1ddc
{
    ManageStands stands;
    const auto range = [](const char *global, const char *step, int32_t least, int32_t most) {
        return [=](ManageWorld &w) {
            w.properties = {{"kUseGlobalProfitRange", global}, {"kProfitRangeStep", step}};
            w.info.least = least, w.info.most = most;
        };
    };
    const Variant<ManageWorld> variants[] = {
        {"plain", kPlain},
        {"no info", [](ManageWorld &w) { w.business.info = nullptr; }},
        {"no days", [](ManageWorld &w) { w.info.days.clear(); }},
        {"eight days", [](ManageWorld &w) { for (int32_t i = 0; i < 4; ++i) w.AddDay(i, 2 * i, -i); }},
        {"no page", [](ManageWorld &w) { Remove(w.pagesHost, Manage::kFinancesPage); }},
        {"no bar and no button",
         [](ManageWorld &w) { Remove(w.finances.page, 0x1001), Remove(w.finances.page, 0x3002); }},
        {"loss", range("true", "1", -4321, 100)},
        {"steps", range("true", "500", -4321, 100)},
        {"just a step", range("true", "500", -500, 4500)},
        {"small", range("true", "300", -20, 40)},
        {"no records", range("true", "7", 0x7fffffff, -0x7fffffff - 1)},
        {"shown days", range("false", "500", -9000, 3000)},
        {"shown days, gain", range("false", "1", -9000, 30000)},
    };
    for (const auto &variant : variants) {
        CompareManage(ctx, std::string("finances, ") + variant.name, "clicked 0xab02: 1", variant.tweak,
                      [](ManageSubject &manage, ManageWorld &world) { OpenPage(manage, world, 2); });
    }
}

DIFF_TEST(TSWinProcManageBusiness_EmployeesPage, 0x6f18b5) // and 0x6f3e2f, 0x6f3f9f, 0x6f3fbd, 0x6f41a5, 0x6f3e63, 0x6f43e9, 0x6f2c0a, 0x6f2bdd,
                                                           // 0x6f2bb8,
                                                           // 0x6f289f, 0x6f27c0, 0x6f4c17, 0x6f4862, 0x6f4df7, 0x6f1323, 0x54d470, 0x6f27b2, 0x6f32d6, 0x6f3423
{
    ManageStands stands;
    const auto tabs = [](ManageSubject &manage, ManageWorld &world) {
        OpenPage(manage, world, 3);
        if (!manage->mEmployees) return;
        for (uint32_t button : {EmployeePanel::kSkillsButton, EmployeePanel::kBadgesButton, EmployeePanel::kBadgesButton,
                                EmployeePanel::kInfoButton, EmployeePanel::kInfoPage}) {
            WindowMessage click = Message(WindowMessage::kCommand, kCommandButtonClick, button);
            Log(X(button) + ": " + N(CallSlot<bool>(manage->mEmployees.Get(), 13, &world.employees.page, &click)));
            Log("tab " + N(manage->mEmployees->mTab));
        }
        WindowMessage other = Message(WindowMessage::kCommand, 0x1234, EmployeePanel::kSkillsButton);
        Log("another command: " + N(CallSlot<bool>(manage->mEmployees.Get(), 13, &world.employees.page, &other)));
        OpenPage(manage, world, 1);
        OpenPage(manage, world, 3); // the same people
    };
    const Variant<ManageWorld> variants[] = {
        {"nobody", kPlain},
        {"people", &People},
        {"badges", [](ManageWorld &w) { People(w), w.badgeCount = 2; }},
        {"no info", [](ManageWorld &w) { People(w), w.business.info = nullptr; }},
        {"no page", [](ManageWorld &w) { People(w), Remove(w.pagesHost, Manage::kEmployeesPage); }},
        {"no grid", [](ManageWorld &w) { People(w), Remove(w.employees.page, EmployeePanel::kGridHost); }},
        {"no badge grid", [](ManageWorld &w) { People(w), Remove(w.employees.page, EmployeePanel::kBadgesPage); }},
        {"thumbnails without parts", [](ManageWorld &w) { People(w), w.tweakCell = [](Cell &c) { c.window.children.clear(); }; }},
        {"no pictures", [](ManageWorld &w) { People(w), w.portraitWidth = 0; }},
        {"no masks", [](ManageWorld &w) { People(w), w.tweakCell = [](Cell &c) { c.picture.image = nullptr; }; }},
        {"one is not on the lot any more", [](ManageWorld &w) { People(w), w.sims[1]->available = false; }},
        {"a first employee at home", [](ManageWorld &w) { w.AddEmployee(21, "Ann", 2, 90, false); }},
        {"a woman at home",
         [](ManageWorld &w) { w.AddEmployee(21, "Ann", 9, 0xfff0, false).neighbor.isWoman = true; }},
        {"no terms and no opinion",
         [](ManageWorld &w) { w.AddEmployee(21, "Ann", 9, 9, false).Set(0xc6, 0), w.info.employees.clear(); }},
        {"an unknown neighbour", [](ManageWorld &w) { People(w), w.info.employeeIds.insert(w.info.employeeIds.begin(), 99); }},
        {"another lot", [](ManageWorld &w) { People(w), w.currentLot = 8; }},
    };
    for (const auto &variant : variants) {
        CompareManage(ctx, std::string("employees, ") + variant.name, "clicked 0xab03: 1", variant.tweak, tabs);
    }
}

DIFF_TEST(TSWinProcManageBusiness_SelectEmployee, 0x6f2c23) // and 0x6f3dac, 0x6f3df1, 0x6f3d8e, 0x6f4cb3, 0x6f32aa, 0x6f4c7d,
                                                            // 0x6f2d1f, 0x6f2d6f, 0x6f1db2, 0x6f3c42, 0x6f1f97, 0x6f3496, 0x6f4dd4
{
    ManageStands stands;
    static const auto prepare = [](ManageWorld &w) {
        People(w);
        w.employees.gridHost.width = 160; // three thumbnails side by side
        w.main.width = 170;
    };
    const auto clicks = [](ManageSubject &manage, ManageWorld &world) {
        OpenPage(manage, world, 3);
        EmployeePanel *const panel = manage->mEmployees.Get();
        EmployeeGrid *const grid = panel->mGrid.Get();
        const auto state = [&] {
            Log("selected " + NameOf(U(grid->mSelected.Get())) + ", clock " +
                N(static_cast<int32_t>(grid->mSinceClick.mStart)) + ", cells " + N(static_cast<int32_t>(grid->mCells.size())) +
                " of " + N(static_cast<int32_t>(grid->mVisibleCellCount)));
        };
        state();
        const size_t first = world.gridCells.size() - grid->mCells.size();
        const auto click = [&](size_t cell, uint32_t button, bool right, uint32_t pause) {
            world.ticks += pause;
            Log("-- click");
            ClickThumbnail(world, first + cell, button,
                           static_cast<int32_t>(right ? SimThumbnail::kCommandButtonClickR : SimThumbnail::kCommandButtonClick), grid,
                           world.employees.gridHost);
            Deliver(world, panel, world.employees.page);
            state();
        };
        const size_t last = grid->mCells.size() - 1;
        click(last, SimThumbnail::kAwayButton, false, 1000);
        click(last, SimThumbnail::kOnLotButton, false, 249); // a double click
        click(last, SimThumbnail::kOnLotButton, false, 1);
        click(0, SimThumbnail::kOnLotButton, false, 250); // too late for one
        click(0, SimThumbnail::kOnLotButton, true, 1);
        world.followedObject = world.sims[1]->guid;
        for (size_t cell = 0; cell <= last; ++cell) click(cell, SimThumbnail::kAwayButton, true, 1);
        click(0, SimThumbnail::kPicture, false, 1000); // not a button
        click(0, SimThumbnail::kPicture, true, 1000);
        // From a place that is none of the grid's, and from one that is and shows the same one.
        for (uint32_t place : {0xffffffffu, 0u, static_cast<uint32_t>(last + 1), 55u}) {
            WindowMessage told = Message(WindowMessage::kCommand, SimThumbnail::kCommandNeighbor, 22);
            told.param3 = place;
            Log("told " + N(CallSlot<bool>(grid, 13, &world.employees.gridHost, &told)));
            Deliver(world, panel, world.employees.page);
            state();
        }
        WindowMessage other = Message(WindowMessage::kCommand, 0x4444, 22);
        Log("another command: " + N(CallSlot<bool>(grid, 13, &world.employees.gridHost, &other)));
        // One leaves the business, then the selected one.
        for (int16_t leaves : {static_cast<int16_t>(21), static_cast<int16_t>(22), static_cast<int16_t>(23)}) {
            std::erase(world.info.employeeIds, leaves);
            Log("-- without " + N(leaves));
            OpenPage(manage, world, 3);
            state();
        }
    };
    CompareManage(ctx, "clicks", "toolbar.FollowPerson", prepare, clicks);
    CompareManage(ctx, "clicks on another lot", "selected neighbor22",
                  [](ManageWorld &w) { prepare(w), w.currentLot = 8; }, clicks);
    CompareManage(ctx, "clicks, one thumbnail at a time", "of 1", [](ManageWorld &w) { prepare(w), w.main.width = 100; }, clicks);
}

DIFF_TEST(TSWinProcManageBusiness_CustomersPage, 0x6f17ff) // and 0x6f1ef2, 0x6f2272, 0x6f230f, 0x6f3b3f, 0x6f2904, 0x6f4d7b, 0x6f306d, 0x6f33d7,
                                                           // 0x6f4db4, 0x6f2e89, 0x6f3103, 0x6f340e, 0x6f1d5c, 0x6f31ed, 0x6f4924, 0x6f4ed1, 0x6f4fa7, 0x6f4eb0
{
    ManageStands stands;
    const auto pages = [](ManageSubject &manage, ManageWorld &world) {
        OpenPage(manage, world, 4);
        CustomerGrid *const grid = manage->mCustomers.Get();
        if (!grid) return;
        Log("-- ticks");
        TickAll(world);
        world.followedObject = world.simCount > 4 ? world.sims[4]->neighbor.personDataId : 0;
        TickAll(world);
        world.followedObject = 0;
        for (const auto &cell : world.gridCells) cell->window.flags = 0; // hidden
        TickAll(world);
        for (const auto &cell : world.gridCells) cell->window.flags = 1;
        Log("-- the pointer");
        WindowMessage enter = Message(WindowMessage::kMouseEnter), exit = Message(WindowMessage::kMouseExit),
                      move = Message(WindowMessage::kMouseExit + 0x100);
        for (const auto &cell : world.gridCells) {
            if (!cell->filter) continue;
            for (WindowMessage *message : {&exit, &enter, &move, &exit, &enter})
                Log("filtered " + N(CallSlot<bool>(cell->filter, 3, &cell->popupArea, message)));
            Log("filtered " + N(CallSlot<bool>(cell->filter, 3, static_cast<void *>(nullptr), &enter)));
        }
        Log("popup " + N(static_cast<bool>(grid->mPopup)));
        Log("-- changes");
        if (world.simCount > 4) {
            world.sims[4]->onLot = false; // Eve leaves
            world.followedObject = world.sims[4]->neighbor.personDataId;
            world.info.customers[31].mLoyaltyStars = 5;
            difftest::NotCounted quiet;
            world.info.customers.erase(33);
        }
        OpenPage(manage, world, 4);
        world.info.customerIds.clear();
        OpenPage(manage, world, 4);
    };
    const Variant<ManageWorld> variants[] = {
        {"nobody", kPlain},
        {"people", &People},
        {"no info", [](ManageWorld &w) { People(w), w.business.info = nullptr; }},
        {"no info of the lot", [](ManageWorld &w) { People(w), w.hasInfo = false; }},
        {"no page", [](ManageWorld &w) { People(w), Remove(w.pagesHost, Manage::kCustomersPage); }},
        {"no popup", [](ManageWorld &w) { People(w), w.popupLoads = false; }},
        {"thumbnails without an area",
         [](ManageWorld &w) { People(w), w.tweakCell = [](Cell &c) { Remove(c.window, SimThumbnail::kPopupArea); }; }},
        {"thumbnails with one button",
         [](ManageWorld &w) { People(w), w.tweakCell = [](Cell &c) { Remove(c.window, SimThumbnail::kOnLotButton); }; }},
        {"no pictures", [](ManageWorld &w) { People(w), w.portraitWidth = 0; }},
        {"an unknown neighbour", [](ManageWorld &w) { People(w), w.info.customerIds.push_back(99); }},
        {"another lot", [](ManageWorld &w) { People(w), w.currentLot = 8; }},
        {"wide", [](ManageWorld &w) { People(w), w.customers.page.width = 300, w.main.width = 310; }},
    };
    for (const auto &variant : variants) {
        CompareManage(ctx, std::string("customers, ") + variant.name, "clicked 0xab04: 1", variant.tweak, pages);
    }
}

DIFF_TEST(TSWinProcManageBusiness_PricesPage, 0x6f4511) // and 0x6f150e, 0x6f2176, 0x6f14c3, 0x6f206c, 0x6f3312, 0x6f3d28, 0x6f495a, 0x6f4efb,
                                                        // 0x6f22a7, 0x6f2d90, 0x54d090, 0x54d1c0
{
    ManageStands stands;
    const auto page = [](ManageSubject &manage, ManageWorld &world) {
        OpenPage(manage, world, 5);
        PricesPanel *const panel = manage->mPrices.Get();
        if (!panel) return;
        Log("mode before " + N(panel->mModeBefore) + ", lot " + N(panel->mLotNumber));
        const auto click = [&](uint32_t id) {
            WindowMessage message = Message(WindowMessage::kCommand, kCommandButtonClick, id);
            Log(X(id) + ": " + N(CallSlot<bool>(panel, 13, &world.prices.page, &message)));
        };
        for (uint32_t level = 0; level <= 8; ++level) click(PricesPanel::kLevelButton + level);
        click(PricesPanel::kForSaleButton);
        for (bool tags : {true, false}) {
            for (bool forSale : {true, false}) {
                world.prices.priceTags.isOn = tags, world.prices.forSale.isOn = forSale;
                click(PricesPanel::kPriceTagsButton);
            }
        }
        const int32_t mode = world.panelMode;
        world.panelMode = 2; // neither buy nor build mode
        click(PricesPanel::kPriceTagsButton);
        click(PricesPanel::kForSaleButton);
        world.panelMode = mode;
        WindowMessage other = Message(WindowMessage::kCommand, 0x1234, PricesPanel::kForSaleButton);
        Log("another command: " + N(CallSlot<bool>(panel, 13, &world.prices.page, &other)));
        Log("message: " + N(CallSlot<bool>(static_cast<cIGZMessageTarget2 *>(panel), 3, &world.lots)));
        for (uint32_t iid : {0x452294aau, 1u, 0x9999u}) {
            void *out = nullptr;
            const bool known = CallSlot<bool>(panel, 0, iid, &out);
            Log("asked for " + X(iid) + ": " + N(known) + " " + (out ? N(static_cast<int32_t>(U(out) - U(panel))) : "-") + " " +
                N(CallSlot<bool>(panel, 0, iid, static_cast<void **>(nullptr))));
            if (known) CallSlot<uint32_t>(panel, 2);
        }

        const auto tick = [&] { Log("ticked " + N(CallSlot<bool>(panel, 24, &world.prices.page))); };
        tick();
        world.toolClass = 0xf07476b1;
        tick();
        world.toolObj = nullptr;
        tick();
        world.toolsObj = nullptr;
        tick();
        world.prices.page.flags = 0;
        tick();
        world.prices.page.flags = 1;
        OpenPage(manage, world, 1);
    };
    const Variant<ManageWorld> variants[] = {
        {"live mode", kPlain},
        {"buy mode", [](ManageWorld &w) { w.panelMode = 3; }},
        {"build mode", [](ManageWorld &w) { w.panelMode = 4; }},
        {"reward mode", [](ManageWorld &w) { w.panelMode = 11; }},
        {"no page", [](ManageWorld &w) { Remove(w.pagesHost, Manage::kPricesPage); }},
        {"no info of the lot", [](ManageWorld &w) { w.hasInfo = false; }},
        {"no constants", [](ManageWorld &w) { w.levelConstantsThere = false; }},
        {"dear stock", [](ManageWorld &w) { w.info.summary.mWholesaleMultiplier = 1.31f, w.wholesale = 0.77f; }},
        {"no such level", [](ManageWorld &w) { w.priceLevel = 0; }},
    };
    for (const auto &variant : variants) {
        CompareManage(ctx, std::string("prices, ") + variant.name, "clicked 0xab05: 1",
                      variant.tweak, page);
    }
}
