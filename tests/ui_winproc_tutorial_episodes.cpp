// Differential tests for the tutorial dialog's catalog of episodes
// (docs/subsystems/ui-game/neighbourhood-dialogs.md):
//   - cTSWinProcTutorialEpisodeCatalog (0x17c bytes, vtables 0xe03388, +8 0xe03444, +0xc 0xe03458, +0x160 0xe0346c)
//   - cTSWinProcTutorialEpisodeThumbnail, its cells (0x28 bytes, vtables 0xe034c4, +8 0xe0352c)
//   - cTSWinProcTutorialDialog's ShowEpisode (0x7ca2b3) and deleting destructor (0x7ca17b); the dialog's other bodies are
//     tested in tests/ui_win_proc_leaf_dialogs_a.cpp.
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it, in the world of tests/ui_winproc_tutorial_episodes_fx.h. The cells and the catalog that the
// objects make are the original's on the original's side and ours on ours.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked. All functions here.
//   - 0x7dacab leaves +0x16c (mChosen) unset (its stores go from +0x168 to +0x170), 0x7dad06 +0xc and +0x10 (mSelected and
//     mIndex; its stores start at +0x14); ours start with none. The tests set them on both sides.
//   - The grid's 0x747151, 0x74892f, 0x748c31 and 0x748b8a, which have tests of their own, are stood in on both sides.
#include "ui_winproc_tutorial_episodes_fx.h"
#include "vt_pairs.h"

using namespace episodefx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcTutorialEpisodeCatalog+0", Episodes::kOriginalVTable, &Episodes::OwnVTable},
    {"cTSWinProcTutorialEpisodeCatalog+8", Episodes::kOriginalGridVTable, &Episodes::OwnGridVTable},
    {"cTSWinProcTutorialEpisodeCatalog+12", Episodes::kOriginalMsgTargetVTable, &Episodes::OwnMsgTargetVTable},
    {"cTSWinProcTutorialEpisodeCatalog+352", Episodes::kOriginalFaceVTable, &Episodes::OwnFaceVTable},
    {"cTSWinProcTutorialEpisodeThumbnail+0", Cell::kOriginalVTable, &Cell::OwnVTable},
    {"cTSWinProcTutorialEpisodeThumbnail+8", Cell::kOriginalFaceVTable, &Cell::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kCatalogFace = 0x160, kCellFace = 8, kDialogFace = 8;

void AsItIs(EpisodeWorld &) {}

const std::function<void(Episodes &, World &)> kFillCatalog = [](Episodes &catalog, World &world) {
    Fill(world, catalog.mWindow, "window");
    for (const char *name : {"first", "second"})
        catalog.mEpisodes.emplace_back(world.Make<Obj>(name).As<cITSTutorialEpisodeInfo>());
};
const std::function<void(Cell &, World &)> kFillCell = [](Cell &cell, World &world) {
    Fill(world, cell.mWindow, "window"), Fill(world, cell.mPicture, "picture"), Fill(world, cell.mMask, "mask");
    Fill(world, cell.mButton, "button"), Fill(world, cell.mEpisode, "episode");
};
const std::function<void(Tutorial &, World &)> kFillDialog = [](Tutorial &dialog, World &world) {
    Fill(world, dialog.mWindow, "window"), Fill(world, dialog.mEpisode, "episode"), Fill(world, dialog.mCatalog, "catalog");
};

// QueryInterface through the table: CheckInterfaces doesn't take the route through the hook rows.
template <class T> void AskInterface(Subject<T> &subject, uint32_t iid)
{
    subject.template Call<uint32_t>(1); // the test's own reference: the object is on the stack
    void *out = nullptr;
    const bool known = subject.template Call<bool>(0, iid, &out);
    Log("interface " + X(iid) + " known " + N(known) + " at +" + N(out ? I(U(out) - U(subject.get())) : -1));
    if (known) subject.template Call<uint32_t>(2);
}

// Attaches the catalog and gives it cells, as the grid's own functions would.
void Open(Subject<Episodes> &catalog, EpisodeWorld &world, int cells)
{
    gGridHandles = true;
    WindowMessage message = Message(1);
    catalog.CallFace<void>(kCatalogFace, 8, 2u, 3u);
    Log("attached " + N(catalog.Call<bool>(6, &world.window, &message)));
    catalog->mCells.resize(static_cast<size_t>(cells));
    for (Episodes::GridCell &cell : catalog->mCells) {
        Log("cell made " + N(catalog.Call<bool>(28, &world.window, &cell)));
        Log("cell in " + NameOf(U(cell.mWindow.Get())));
        if (auto *const thumbnail = static_cast<Cell *>(cell.mWinProc.Get()))
            thumbnail->mIndex = 0, thumbnail->mSelected = false; // the original's constructor leaves them unset
    }
    catalog->mVisibleCellCount = static_cast<uint32_t>(cells);
}

} // namespace

// ---- the cell ------------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcTutorialEpisodeThumbnail_Lifetime, 0x7dad06) // and 0x7dad84, 0x7dae43
{
    EpisodeStands stands;
    CheckInterfaces<Cell>(ctx, "cell", {cITSWinProcTutorialEpisodeThumbnail::kIID, cITSWinProcTutorialEpisodeCatalog::kIID});
    CheckDeleting<Cell>(ctx, "cell", kFillCell);
    CheckDeletingBody<Cell>(ctx, 0x7dae43, kFillCell);
    CheckLifetime<Cell>(ctx, "cell", kFillCell, [](const Cell &cell) {
        Log(Names({cell.mWindow.Get(), cell.mPicture.Get(), cell.mMask.Get(), cell.mButton.Get(), cell.mEpisode.Get()}));
    });
}

DIFF_TEST(TSWinProcTutorialEpisodeThumbnail_Slots, 0x7db1a4) // and 0x7db381, 0x7db389, 0x7db4be, 0x7db691, 0x7db6e7
{
    EpisodeStands stands;
    const EpisodeVariants variants = {
        {"as it is", AsItIs},
        {"no frame", [](EpisodeWorld &w) { w.haveFrame = false; }},
        {"no mask", [](EpisodeWorld &w) { w.haveMask = false; }},
        {"no picture control", [](EpisodeWorld &w) { w.havePicture = false; }},
        {"no button", [](EpisodeWorld &w) { w.haveButton = false; }},
        {"no owner", [](EpisodeWorld &w) { w.haveOwner = false; }},
        {"no pictures", [](EpisodeWorld &w) { for (EpisodeFake *episode : w.episodes) episode->pictureObj = nullptr; }},
        {"no scaling", [](EpisodeWorld &w) { for (EpisodeFake *episode : w.episodes) episode->picture.name = "unscalable"; }},
    };
    for (const auto &variant : variants) {
        Compare<Cell, EpisodeWorld>(
            ctx, "cell: " + variant.name, "attached 1", variant.tweak, [](Subject<Cell> &cell, EpisodeWorld &world) {
                Win &window = world.AddCell();
                WindowMessage message = Message(1);
                const auto refresh = [&] {
                    cell.CallFace<void>(kCellFace, 8);
                    LogCell(*cell.get());
                };
                refresh();                                     // neither window nor episode
                cell.CallFace<void>(kCellFace, 4, Junk(true)); // no window to show it in
                Log("attached to none " + N(cell.Call<bool>(6, static_cast<Win *>(nullptr), &message)));
                Log("attached " + N(cell.Call<bool>(6, &window, &message)));
                refresh(); // no episode
                for (EpisodeFake *episode : world.episodes) {
                    cell.CallFace<void>(kCellFace, 3, episode);
                    LogCell(*cell.get());
                    refresh();
                    refresh(); // the marks are as they should be
                }
                for (bool selected : {true, false, true}) {
                    cell.CallFace<void>(kCellFace, 4, Junk(selected));
                    Log("selected " + N(cell.CallFace<bool>(kCellFace, 5)));
                }
                cell.CallFace<void>(kCellFace, 6, 0x1234u);
                Log("index " + X(cell.CallFace<uint32_t>(kCellFace, 7)) + " of " + NameOf(cell.CallFace<uint32_t>(kCellFace, 9)));
                for (uint32_t command : {Cell::kCommandButtonClick, Cell::kCommandButtonClick + 1}) {
                    for (uint32_t control : {uint32_t{Cell::kButton}, uint32_t{Cell::kPicture}}) {
                        message = Message(WindowMessage::kCommand, command, control, 5);
                        Log("command " + N(cell.Call<bool>(13, &window, &message)));
                    }
                }
                message = Message(2);
                Log("detached " + N(cell.Call<bool>(7, &window, &message)));
                LogCell(*cell.get());
                message = Message(WindowMessage::kCommand, Cell::kCommandButtonClick, Cell::kButton);
                Log("command without a window " + N(cell.Call<bool>(13, &window, &message)));
            });
    }
}

// ---- the catalog ---------------------------------------------------------------------------------------------------------

// and 0x7dad50, 0x7dae21, 0x7db149; folded: 0x6e0088, 0x6e067c, 0x5da154, 0x5db0a4, 0x5da161, 0x5da1f2
DIFF_TEST(TSWinProcTutorialEpisodeCatalog_Lifetime, 0x7dacab) // and 0x7dad50, 0x7dae21, 0x7db149, 0x5da1f2
{
    EpisodeStands stands;
    CheckInterfaces<Episodes>(ctx, "catalog", {cITSWinProcTutorialEpisodeCatalog::kIID, cITSWinProcTutorialEpisodeThumbnail::kIID});
    CheckDeleting<Episodes>(ctx, "catalog", kFillCatalog);
    CheckDeletingBody<Episodes>(ctx, 0x7dae21, kFillCatalog);
    CheckLifetime<Episodes>(ctx, "catalog", kFillCatalog, [](const Episodes &catalog) {
        Log("size " + N(I(catalog.mRowCount)) + "x" + N(I(catalog.mColumnCount)) + ", " + N(I(catalog.mEpisodes.size())) +
            " episodes");
    });
    Compare<Episodes, EpisodeWorld>(ctx, "catalog: getters", "items 2", AsItIs, [](Subject<Episodes> &catalog, EpisodeWorld &world) {
        for (uint32_t iid : {uint32_t{cITSWinProcTutorialEpisodeCatalog::kIID}, 0x999u}) AskInterface(catalog, iid);
        Log("items " + N(I(catalog.Call<uint32_t>(25))));
        kFillCatalog(*catalog.get(), world);
        Log("items " + N(I(catalog.Call<uint32_t>(25))));
        catalog.CallFace<void>(kCatalogFace, 8, 3u, 7u);
        Log("size " + N(I(catalog->mRowCount)) + "x" + N(I(catalog->mColumnCount)));
        for (uint32_t chosen : {0u, 1u, 2u, 0xffffffffu, 1u}) {
            catalog->mChosen = chosen;
            Log("chosen " + NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 9)));
        }
        catalog->mWindow = nullptr;
        catalog.CallFace<void>(kCatalogFace, 4);
        catalog.CallFace<void>(kCatalogFace, 5);
        Log("window " + NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 7)));
        catalog->mWindow = world.window.As<ifaces::cIGZWin>();
        for (unsigned slot : {4u, 5u, 4u}) {
            catalog.CallFace<void>(kCatalogFace, slot);
            Log("shown " + N(catalog.CallFace<bool>(kCatalogFace, 6)));
        }
        Log("window " + NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 7)));
    });
}

DIFF_TEST(TSWinProcTutorialEpisodeCatalog_Attach, 0x7db475) // folded: 0x6e158e
{
    EpisodeStands stands;
    for (bool handles : {true, false}) {
        for (const auto &size : {std::pair{1u, 6u}, std::pair{3u, 4u}, std::pair{0u, 9u}}) {
            Compare<Episodes, EpisodeWorld>(ctx, "attach", "attached " + N(handles), AsItIs,
                                            [&](Subject<Episodes> &catalog, EpisodeWorld &world) {
                                                gGridHandles = handles;
                                                catalog->mChosen = 0;
                                                catalog.CallFace<void>(kCatalogFace, 8, size.first, size.second);
                                                WindowMessage message = Message(1);
                                                Log("attached " + N(catalog.Call<bool>(6, &world.window, &message)));
                                                kFillCatalog(*catalog.get(), world);
                                                message = Message(2);
                                                Log("detached " + N(catalog.Call<bool>(7, &world.window, &message)));
                                            });
        }
    }
}

DIFF_TEST(TSWinProcTutorialEpisodeCatalog_Cells, 0x7dae62) // and 0x7db3aa, 0x7daf89, 0x7db5ad
{
    EpisodeStands stands;
    const EpisodeVariants variants = {
        {"as it is", AsItIs},
        {"no script", [](EpisodeWorld &w) { w.scriptsLoad = false; }},
        {"the script says it failed", [](EpisodeWorld &w) { w.scriptsReport = false; }},
        {"no window", [](EpisodeWorld &w) { w.makePanel = nullptr; }},
        {"no owner", [](EpisodeWorld &w) { w.haveOwner = false; }},
    };
    for (const auto &variant : variants) {
        Compare<Episodes, EpisodeWorld>(
            ctx, "cells: " + variant.name, "attached 1", variant.tweak, [](Subject<Episodes> &catalog, EpisodeWorld &world) {
                Open(catalog, world, 3);
                catalog.CallFace<void>(kCatalogFace, 3, 2u);
                LogCatalog(*catalog.get());
                for (uint32_t index : {0u, 1u, 2u, 3u, 4u, 0xffffffffu}) {
                    Log("filled " + N(catalog.Call<bool>(27, &catalog->mCells[index % 3], index)));
                    LogCatalog(*catalog.get());
                }
                for (uint32_t chosen : {1u, 2u, 3u, 0xffffffffu}) {
                    for (uint32_t command : {Episodes::kCommandCellClicked, Episodes::kCommandCellClicked + 1}) {
                        for (bool handles : {true, false}) {
                            gGridHandles = handles;
                            WindowMessage message = Message(WindowMessage::kCommand, command, chosen, 9);
                            Log("command " + N(catalog.Call<bool>(13, &world.window, &message)));
                            LogCatalog(*catalog.get());
                        }
                    }
                }
                catalog->mVisibleCellCount = 1; // only the visible ones are told
                WindowMessage message = Message(WindowMessage::kCommand, Episodes::kCommandCellClicked, 0);
                Log("command " + N(catalog.Call<bool>(13, &world.window, &message)));
                LogCatalog(*catalog.get());
                for (int again = 0; again < 2; ++again) {
                    catalog.Call<void>(35, &catalog->mCells[1]);
                    LogCatalog(*catalog.get());
                }
                Episodes::GridCell empty, other;
                other.mWinProc = world.Make<Obj>("not a cell").As<cIGZWinProc>();
                for (Episodes::GridCell *cell : {&empty, &other}) {
                    catalog.Call<void>(35, cell);
                    Log("filled " + N(catalog.Call<bool>(27, cell, 0u)));
                }
            });
    }
}

DIFF_TEST(TSWinProcTutorialEpisodeCatalog_ShowEpisodes, 0x7daff0) // and 0x7daf70
{
    EpisodeStands stands;
    const EpisodeVariants variants = {
        {"as it is", AsItIs},
        {"no episodes", [](EpisodeWorld &w) { w.episodes.clear(); }},
        {"holes among the episodes", [](EpisodeWorld &w) { w.episodes[1] = w.episodes[4] = nullptr; }},
        {"nothing to play", [](EpisodeWorld &w) { for (EpisodeFake *episode : w.episodes) episode->state = 4; }},
        {"no tutorials", [](EpisodeWorld &w) { w.tutorialsObj = nullptr; }},
        {"no UI services", [](EpisodeWorld &w) { w.haveServices = false; }},
        {"no owner", [](EpisodeWorld &w) { w.haveOwner = false; }},
    };
    for (const auto &variant : variants) {
        Compare<Episodes, EpisodeWorld>(ctx, "episodes: " + variant.name, "attached 1", variant.tweak,
                                        [](Subject<Episodes> &catalog, EpisodeWorld &world) {
                                            catalog->mChosen = 7;
                                            catalog.CallFace<void>(kCatalogFace, 3, 1u); // without a window
                                            Open(catalog, world, 1);
                                            for (uint32_t group : {1u, 2u, 3u, 2u, 0u}) {
                                                catalog.CallFace<void>(kCatalogFace, 3, group);
                                                LogCatalog(*catalog.get());
                                                Log("chosen " + NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 9)));
                                            }
                                        });
    }
    // Any episodes at all.
    for (uint32_t seed : fuzz::Seeds(200)) {
        Compare<Episodes, EpisodeWorld>(
            ctx, "episodes, seed " + N(I(seed)), "chosen null",
            [seed](EpisodeWorld &world) {
                std::mt19937 rng(seed);
                {
                    difftest::NotCounted quiet;
                    world.episodes.clear();
                }
                for (uint32_t n = rng() % 9; n > 0; --n) world.AddEpisode(rng() % 3, rng() % 6);
            },
            [](Subject<Episodes> &catalog, EpisodeWorld &) {
                for (uint32_t group : {0u, 1u, 2u, 9u}) { // no episode is of the last one
                    catalog.CallFace<void>(kCatalogFace, 3, group);
                    Log("chosen " + NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 9)));
                }
            });
    }
}

// ---- the dialog ----------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcTutorialDialog_ShowEpisode, 0x7ca2b3) // and 0x7ca17b, 0x7ca8d4, 0x7caa01, 0x7ca2a1, 0x7ca112
{
    EpisodeStands stands;
    CheckDeleting<Tutorial>(ctx, "dialog", kFillDialog);
    CheckDeletingBody<Tutorial>(ctx, 0x7ca17b, kFillDialog);
    CheckLifetime<Tutorial>(ctx, "dialog", kFillDialog, [](const Tutorial &dialog) {
        Log(Names({dialog.mWindow.Get(), dialog.mEpisode.Get(), dialog.mCatalog.Get()}) + ", busy " + N(dialog.mBusy));
    });
    const std::vector<Variant<DialogWorld>> variants = {
        {"as it is", [](DialogWorld &) {}},
        {"no list", [](DialogWorld &w) { w.Drop(w.list); }},
        {"no title", [](DialogWorld &w) { w.Drop(w.title); }},
        {"no description", [](DialogWorld &w) { w.Drop(w.description); }},
        {"no picture", [](DialogWorld &w) { w.Drop(w.picture); }},
        {"no frame", [](DialogWorld &w) { w.Drop(w.frame); }},
        {"no mask", [](DialogWorld &w) { w.frame.image = nullptr; }},
        {"no reward", [](DialogWorld &w) { w.Drop(w.reward); }},
        {"no reward button", [](DialogWorld &w) { w.Drop(w.rewardButton); }},
        {"no start button", [](DialogWorld &w) { w.Drop(w.start); }},
        {"no pictures", [](DialogWorld &w) { for (EpisodeFake *episode : w.episodes) episode->pictureObj = nullptr; }},
        {"no scaling", [](DialogWorld &w) { for (EpisodeFake *episode : w.episodes) episode->picture.name = "unscalable"; }},
        {"nothing rendered", [](DialogWorld &w) { w.rendered = DialogWorld::kNothing; }},
        {"rendered, but it says it failed", [](DialogWorld &w) { w.rendered = DialogWorld::kPictureOnly; }},
        {"no definitions", [](DialogWorld &w) { w.definitionsObj = nullptr; }},
        {"no globals", [](DialogWorld &w) { w.cells.Set(0x10cc288, 0u); }},
        {"no thumbnails", [](DialogWorld &w) { w.thumbnailsObj = nullptr; }},
        {"nothing at all", [](DialogWorld &w) { w.window.children.clear(); }},
    };
    for (const auto &variant : variants) {
        Compare<Tutorial, DialogWorld>(
            ctx, "dialog: " + variant.name, "changed 1", variant.tweak, [&](Subject<Tutorial> &dialog, DialogWorld &world) {
                gGridHandles = true;
                const auto show = [&](EpisodeFake *episode) {
                    Log("show " + NameOf(U(episode)));
                    famtree::Member<void>(ctx, dialog.route, 0x7ca2b3, dialog.get(), episode);
                    Log(Names({dialog->mWindow.Get(), dialog->mEpisode.Get()}));
                };
                for (uint32_t iid : {uint32_t{cITSWinProcTutorialDialog::kIID}, 0x999u}) AskInterface(dialog, iid);
                show(world.episodes[0]); // without a window
                WindowMessage message = Message(1);
                Log("attached " + N(dialog.Call<bool>(6, &world.window, &message)));
                for (EpisodeFake *episode : world.episodes) show(episode);
                show(nullptr);
                // Through the list: a group is asked for, and its choice is shown.
                for (uint32_t group : {2u, 1u, 3u}) {
                    dialog.CallFace<void>(kDialogFace, 5, group);
                    famtree::Member<void>(ctx, dialog.route, 0x7ca2a1, dialog.get());
                    message = Message(WindowMessage::kCommand, Episodes::kCommandEpisodeChosen);
                    Log("changed " + N(dialog.Call<bool>(13, &world.window, &message)));
                    if (dialog->mCatalog) LogCatalog(*static_cast<Episodes *>(dialog->mCatalog.Get()));
                }
                message = Message(2);
                Log("detached " + N(dialog.Call<bool>(7, &world.window, &message)));
            });
    }
}
