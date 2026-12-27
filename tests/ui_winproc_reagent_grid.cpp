// Differential tests for the witch spellbook's grid of reagents (src/ui/cTSWinProcReagentGrid.h) and its cells
// (src/ui/cTSWitchReagentThumbnail.h), in the world of tests/ui_winproc_witch_spellbook_fx.h. The grid's base class,
// cTSWinProcGrid, has tests of its own and is a stand-in here.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. Their
//     answers show in what the code does.
//   - 0x71b8c8 leaves the index of a new cell unset (0x71b8fb is the last it sets), and 0x71b6a7 leaves +0x174 of a new grid
//     unset (0x71b704 sets what is after it); nothing reads them before they are set.
//   - 0x71c19d leaks a block of eight bytes with each picture (0x71c292).
//   - 0x71c19d without a reagent in a cell with a window: the grid never does it, and 0x71c473 follows the null at +0x14.
//   - 0x71cf69: a cell's script without the frame, whose null 0x71d023 follows.
#include "ui_winproc_witch_spellbook_fx.h"

using namespace spellfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcReagentGrid+0", Grid::kOriginalVTable, &Grid::OwnVTable},
    {"cTSWinProcReagentGrid+8", Grid::kOriginalGridVTable, &Grid::OwnGridVTable},
    {"cTSWinProcReagentGrid+12", Grid::kOriginalMsgTargetVTable, &Grid::OwnMsgTargetVTable},
    {"cTSWinProcReagentGrid+352", Grid::kOriginalFaceVTable, &Grid::OwnFaceVTable},
    {"cTSWitchReagentThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using Tweak = std::function<void(SpellWorld &)>;

// ---- a cell ----------------------------------------------------------------------------------------------------------

void LogState(Subject<Thumbnail> &cell)
{
    Log("window " + NameOf(U(cell->mWindow.Get())) + ", base " + NameOf(U(cell->mPicture.Get())) + " " +
        NameOf(U(cell->mButton.Get())) + ", own " + NameOf(U(cell->mReagentPicture.Get())) + " " + NameOf(U(cell->mFrame.Get())) +
        " " + NameOf(U(cell->mMask.Get())) + " " + NameOf(U(cell->mReagentButton.Get())) + ", item " +
        N(static_cast<int32_t>(cell.Call<uint32_t>(25))) + ", reagent " + N(cell->mReagent != nullptr));
}

template <class Scenario>
void CompareCell(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                 Scenario scenario)
{
    CompareBoth<Thumbnail, SpellWorld>(ctx, what, expected, tweak, scenario);
}

const Variant<SpellWorld> kCells[] = {
    {"as it is", kAsItIs<SpellWorld>},
    {"without a count", [](SpellWorld &w) { w.tweakCell = [](ReagentCell &cell) { DialogWorld::Remove(cell.window, cell.count); }; }},
    {"without a button", [](SpellWorld &w) { w.tweakCell = [](ReagentCell &cell) { DialogWorld::Remove(cell.window, cell.button); }; }},
    {"without a mask", [](SpellWorld &w) { w.tweakCell = [](ReagentCell &cell) { cell.frame.image = nullptr; }; }},
    {"without pictures", [](SpellWorld &w) { w.pictures = false; }},
    {"without the service manager", [](SpellWorld &w) { w.cells.Set(0x10cc2a0, nullptr); }},
    {"without the picture service", [](SpellWorld &w) { w.uiServices.On<4, 0>([](const uint32_t *) { return 0u; }); }},
};

// ---- the grid --------------------------------------------------------------------------------------------------------

void LogState(Subject<Grid> &grid)
{
    Log("window " + NameOf(U(grid->mWindow.Get())) + ", flags " + X(grid->mFlags) + ", script " + X(grid->mThumbnailScriptId) + "/" +
        X(grid->mReagentScript) + ", rows " + N(static_cast<int32_t>(grid->mRows[0])) + " of " +
        N(static_cast<int32_t>(grid->mMaxCells[0])) + ", margins " + N(static_cast<int32_t>(grid->mThumbMarginX[0])) + " " +
        N(static_cast<int32_t>(grid->mThumbMarginY[0])) + ", page " + N(static_cast<int32_t>(grid->mCurrentPage)) + ", cells " +
        Count(grid->mCells.size()) + ", items " + N(static_cast<int32_t>(grid.Call<uint32_t>(25))) + ", dialog " +
        NameOf(U(grid->mDialog.Get())) + ", others " + Count(grid->mUnidentified17c.size()));
}

template <class Scenario>
void CompareGrid(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                 Scenario scenario)
{
    CompareBoth<Grid, SpellWorld>(ctx, what, expected, tweak, scenario);
}

} // namespace

DIFF_TEST(TSWitchReagentThumbnail_Lifetime, 0x71b8c8) // and 0x71bcdf, 0x71bdd6, 0x71c111
{
    SpellStands stands;
    CheckDeleting<Thumbnail>(ctx, "WitchReagentThumbnail");
    CheckLifetime<Thumbnail>(
        ctx, "WitchReagentThumbnail",
        [](Thumbnail &cell, BusinessWorld &world) {
            Fill(world, cell.mWindow, "window");
            Fill(world, cell.mButton, "button");
            Fill(world, cell.mPicture, "picture");
            Fill(world, cell.mUnidentified14, "unidentified");
            Fill(world, cell.mReagentPicture, "own picture");
            Fill(world, cell.mFrame, "frame");
            Fill(world, cell.mMask, "mask");
            Fill(world, cell.mReagentButton, "own button");
        },
        [](const Thumbnail &cell) { Log("reagent " + N(cell.mReagent != nullptr) + N(cell.mUnidentified2c != nullptr)); });
    CompareCell(ctx, "interfaces", "at +0", kAsItIs<SpellWorld>, [](Subject<Thumbnail> &cell, SpellWorld &) {
        cell.Call<uint32_t>(1);
        Ask(cell, {Thumbnail::kIID, cTSWinProcGridThumbnail::kIID, cIGZWinProc::kIid, 1u, 0x999u});
    });
}

DIFF_TEST(TSWitchReagentThumbnail_Window, 0x71cf69) // and 0x71d325
{
    SpellStands stands;
    for (const Variant<SpellWorld> &variant : kCells)
        CompareCell(ctx, std::string("attached ") + variant.name, "attached 1", variant.tweak,
                    [](Subject<Thumbnail> &cell, SpellWorld &world) {
                        Win *const window = world.MakeCell();
                        LogState(cell);
                        Log("attached " + N(cell.Call<bool>(6, window, nullptr)));
                        LogState(cell);
                        gLogReleases = true;
                        Log("detached " + N(cell.Call<bool>(7, window, nullptr)));
                        gLogReleases = false;
                        LogState(cell);
                    });
    CompareCell(ctx, "attached to nothing", "attached 0", kAsItIs<SpellWorld>, [](Subject<Thumbnail> &cell, SpellWorld &) {
        Log("attached " + N(cell.Call<bool>(6, nullptr, nullptr)));
        LogState(cell);
    });
}

DIFF_TEST(TSWitchReagentThumbnail_SetReagent, 0x71c60c) // and 0x71c19d
{
    SpellStands stands;
    const auto show = [](Subject<Thumbnail> &cell, SpellWorld &world) {
        const WitchReagentCount first{kReagentGuids + 2, 3}, second{kReagentGuids + 22, 0x7fff}, few{kReagentGuids + 22, -2},
            unknown{0x4444, 1};
        cell.Call<bool>(6, world.MakeCell(), nullptr);
        uint32_t index = 0;
        for (const WitchReagentCount *reagent : {&first, &second, &few, &unknown, &first}) {
            cell.Call<void>(30, reagent, index += 7);
            LogState(cell);
        }
        cell->mReagentButton = nullptr;
        cell.Call<void>(30, &first, 1u);
    };
    for (const Variant<SpellWorld> &variant : kCells)
        CompareCell(ctx, std::string("set ") + variant.name, "item 35", variant.tweak, show);
    CompareCell(ctx, "set without a window", "window null", kAsItIs<SpellWorld>, [](Subject<Thumbnail> &cell, SpellWorld &world) {
        const WitchReagentCount reagent{kReagentGuids + 2, 3};
        cell.Call<bool>(6, world.MakeCell(), nullptr);
        cell->mWindow = nullptr;
        for (const WitchReagentCount *each : {&reagent, static_cast<const WitchReagentCount *>(nullptr)}) {
            cell.Call<void>(30, each, 1u);
            LogState(cell);
        }
    });
}

DIFF_TEST(TSWinProcReagentGrid_Lifetime, 0x71b6a7) // and 0x71b9a7, 0x71bd92, 0x71c053, 0x71bede
{
    SpellStands stands;
    CheckDeleting<Grid>(ctx, "ReagentGrid");
    CheckLifetime<Grid>(
        ctx, "ReagentGrid",
        [](Grid &grid, BusinessWorld &world) {
            Fill(world, grid.mWindow, "window");
            Fill(world, grid.mDialog, "dialog");
            for (cRZAutoRefCount<ifaces::cIGZWin> &area : grid.mThumbArea) Fill(world, area, "area");
            grid.mReagents.push_back(nullptr);
            grid.mUnidentified17c[3] = {};
        },
        [](const Grid &grid) {
            Log("script " + X(grid.mReagentScript) + ", flags " + X(grid.mFlags) + ", items " +
                Count(grid.mReagents.size() + grid.mUnidentified17c.size()));
        });
    CompareGrid(ctx, "interfaces", "at +352", kAsItIs<SpellWorld>, [](Subject<Grid> &grid, SpellWorld &) {
        grid.Call<uint32_t>(1);
        Ask(grid, {cITSWinProcReagentGrid::kIID, cTSWinProcGrid::kIID, cIGZMessageTarget::kIid, cIGZWinProc::kIid, 1u, 0x999u});
        Log("procedure at +" + N(static_cast<int32_t>(grid.CallFace<uint32_t>(kGridFace, 10) - U(grid.get()))));
        Log("default script " + X(grid.Call<uint32_t>(47)));
    });
}

DIFF_TEST(TSWinProcReagentGrid_Window, 0x71d1b6)
{
    SpellStands stands;
    CompareGrid(ctx, "attached", "grid attached to reagentArea in reagentArea", kAsItIs<SpellWorld>,
                [](Subject<Grid> &grid, SpellWorld &world) {
                    Obj &dialog = world.Make<Obj>("dialog");
                    grid.CallFace<void>(kGridFace, 7, &dialog);
                    grid.CallFace<void>(kGridFace, 6, Junk(true));
                    Log("+0x174 " + N(grid->mUnidentified174));
                    grid.CallFace<void>(kGridFace, 6, Junk(false));
                    Log("+0x174 " + N(grid->mUnidentified174));
                    grid.CallFace<void>(kGridFace, 4, 0x1234u);
                    grid.CallFace<void>(kGridFace, 5, 4u, 5u);
                    LogState(grid);
                    WindowMessage message{};
                    grid->mFlags = 0xffffffff;
                    Log("attached " + N(grid.Call<bool>(6, &world.reagentArea, &message)));
                    LogState(grid);
                    gLogReleases = true;
                    Log("detached " + N(grid.Call<bool>(7, &world.reagentArea, &message)));
                    gLogReleases = false;
                    LogState(grid);
                });
    CompareGrid(ctx, "attached to nothing", "attached 0", kAsItIs<SpellWorld>, [](Subject<Grid> &grid, SpellWorld &) {
        Log("attached " + N(grid.Call<bool>(6, nullptr, nullptr)));
        LogState(grid);
    });
}

DIFF_TEST(TSWinProcReagentGrid_Reagents, 0x71c622) // and 0x71c642, 0x71be0c, 0x71c13f, 0x71c6c9
{
    SpellStands stands;
    const auto use = [](Subject<Grid> &grid, SpellWorld &world) {
        const WitchReagentCount kinds[] = {{kReagentGuids + 2, 3}, {kReagentGuids, 1}, {kReagentGuids + 16, 9}, {kReagentGuids + 22, 2}};
        cITSWinProcReagentGrid::ReagentList none, all;
        for (const WitchReagentCount &kind : kinds) all.push_back(const_cast<WitchReagentCount *>(&kind));
        grid.CallFace<void>(kGridFace, 4, Grid::kThumbnailScript);
        grid.CallFace<void>(kGridFace, 3, &all); // without cells
        grid.Call<bool>(6, &world.reagentArea, nullptr);
        grid.CallFace<void>(kGridFace, 8);
        LogState(grid);
        for (cTSWinProcGrid::GridCell &cell : grid->mCells) // a cell's window with a parent is destroyed by it
            reinterpret_cast<Win *>(cell.mWindow.Get())->parent = &world.reagentArea;
        Log("cells of the base: " + N(grid.Call<bool>(27, &grid->mCells[0], 3u)) + N(grid.Call<bool>(27, &grid->mCells[0], 4u)));
        grid->mCurrentPage = 1;
        grid.CallFace<void>(kGridFace, 9);
        grid.CallFace<void>(8, 3); // through the grid's own face
        grid.CallFace<void>(kGridFace, 3, &none);
        LogState(grid);
        grid.CallFace<void>(kGridFace, 3, &all);
        grid->mCurrentPage = 1;
        grid->mUnidentified17c[7] = {{1, 2, 3, 4}};
        grid.CallFace<void>(kGridFace, 8);
        LogState(grid);
        // A cell of another kind.
        cTSWinProcGrid::GridCell strange;
        Obj &procedure = world.Make<Obj>("procedure");
        strange.mWinProc = procedure.As<cIGZWinProc>();
        Log("a strange cell: " + N(grid.Call<bool>(27, &strange, 0u)));
        grid.Call<bool>(7, &world.reagentArea, nullptr);
    };
    const Tweak destroys = [](SpellWorld &w) {
        w.reagentArea.On<21, 1>([](const uint32_t *a) { return Log("destroys " + NameOf(a[0])), true; });
    };
    CompareGrid(ctx, "used", "a strange cell: 0", destroys, use);
}
