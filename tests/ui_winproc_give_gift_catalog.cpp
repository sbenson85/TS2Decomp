// Differential tests for the gift dialog's grids (src/ui/cTSWinProcGiveGiftCatalog.h) and their cells
// (src/ui/cTSWinProcGiveGiftThumbnail.h), in the world of tests/ui_winproc_give_gift_fx.h. The grids' base class,
// cTSWinProcGrid, has tests of its own and is a stand-in here.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. Their
//     answers show in what the code does.
//   - 0x6fde80 leaves the item and the place of a new cell unset (0x6fdec3 is the last it sets); the grid sets them before the
//     cell shows.
// testselect: src/ui/InventoryItemParts.size.cpp
#include "ui_winproc_give_gift_fx.h"

using namespace alonefx;
using namespace giftfx;
using vacdlg::Fill;
using vacdlg::Variant;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcGiveGiftCatalog+0", Catalog::kOriginalVTable, &Catalog::OwnVTable},
    {"cTSWinProcGiveGiftCatalog+8", Catalog::kOriginalGridVTable, &Catalog::OwnGridVTable},
    {"cTSWinProcGiveGiftCatalog+12", Catalog::kOriginalMsgTargetVTable, &Catalog::OwnMsgTargetVTable},
    {"cTSWinProcGiveGiftCatalog+352", Catalog::kOriginalCatalogVTable, &Catalog::OwnCatalogVTable},
    {"cTSWinProcGiveGiftThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcGiveGiftThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- a cell ----------------------------------------------------------------------------------------------------------

void LogState(Subject<Thumbnail> &cell)
{
    Log("window " + NameOf(U(cell->mWindow.Get())) + ", button " + NameOf(U(cell->mButton.Get())) + ", picture " +
        NameOf(U(cell->mPicture.Get())) + ", masks " + NameOf(U(cell->mEnabledMask.Get())) + " " +
        NameOf(U(cell->mDisabledMask.Get())) + ", shows " + N(cell->mShownObjectId) + "/" + N(cell->mShownGuid) +
        ", selected " + N(cell.CallFace<bool>(8, 3)) + ", index " + N(static_cast<int32_t>(cell.CallFace<uint32_t>(8, 8))) +
        ", place " + N(static_cast<int32_t>(cell->mCellIndex)));
}

struct CellWorld : GiftWorld {
    CellPanel *panel;
    explicit CellWorld(difftest::Context &ctx) : GiftWorld(ctx) { panel = &AddPanel(); }
};

template <class Scenario>
void CompareCell(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(CellWorld &)> &tweak, Scenario scenario)
{
    CompareBoth<Thumbnail, CellWorld>(ctx, what, expected, tweak, scenario);
}

} // namespace

DIFF_TEST(TSWinProcGiveGiftThumbnail_Lifetime, 0x6fde80) // and 0x6fdfce, 0x6fe0ac, 0x6ff4cd
{
    {
        BusinessStands stands;
        CheckDeleting<Thumbnail>(ctx, "GiveGiftThumbnail");
        CheckLifetime<Thumbnail>(
            ctx, "GiveGiftThumbnail",
            [](Thumbnail &cell, BusinessWorld &world) {
                Fill(world, cell.mWindow, "window");
                Fill(world, cell.mButton, "button");
                Fill(world, cell.mPicture, "picture");
                Fill(world, cell.mEnabledMask, "enabled mask");
                Fill(world, cell.mDisabledMask, "disabled mask");
            },
            [](const Thumbnail &cell) { Log("shows " + N(cell.mShownObjectId) + "/" + N(cell.mShownGuid)); });
    }
    GiftStands stands;
    CompareCell(ctx, "interfaces", "at +8", kAsItIs<CellWorld>, [](Subject<Thumbnail> &cell, CellWorld &) {
        cell.Call<uint32_t>(1);
        Ask(cell, {cITSWinProcGiveGiftThumbnail::kIID, cIGZWinProc::kIid, 1u, 0x999u});
    });
}

DIFF_TEST(TSWinProcGiveGiftThumbnail_Window, 0x700139) // and 0x7005a2, 0x7004ed, 0x6fef0e
{
    GiftStands stands;
    const auto use = [](Subject<Thumbnail> &cell, CellWorld &world) {
        cell.CallFace<void>(8, 6, 7u);
        cell.CallFace<void>(8, 7, 2u);
        LogState(cell);
        cell.CallFace<void>(8, 5, 1u); // without a window
        cell->mShownObjectId = 9, cell->mShownGuid = 9;
        Log("attached " + N(cell.Call<bool>(6, &world.panel->window, nullptr)));
        Log("window " + NameOf(cell.CallFace<uint32_t>(8, 9)));
        LogState(cell);
        for (bool selected : {true, false}) {
            cell.CallFace<void>(8, 5, Junk(selected));
            LogState(cell);
        }
        const struct {
            uint32_t command, id;
        } commands[] = {{kCommandButtonClick, 0xa003}, {kCommandButtonClick, 0xa002}, {0x5555, 0xa003}};
        for (const auto &each : commands) {
            WindowMessage message = Message(WindowMessage::kCommand, each.command, each.id);
            Log("command " + X(each.command) + " " + X(each.id) + ": " + N(cell.Call<bool>(13, &world.panel->window, &message)));
            LogState(cell);
        }
        cell->mShownObjectId = 9, cell->mShownGuid = 9;
        cell.CallFace<void>(8, 10);
        LogState(cell);
        cell->mShownObjectId = 9, cell->mShownGuid = 9;
        gLogReleases = true;
        Log("detached " + N(cell.Call<bool>(7, &world.panel->window, nullptr)));
        gLogReleases = false;
        LogState(cell);
    };
    CompareCell(ctx, "attached", "post to grid", kAsItIs<CellWorld>, use);
    CompareCell(ctx, "attached without its controls", "attached 1",
                [](CellWorld &w) {
                    for (const Obj *control : std::initializer_list<const Obj *>{&w.panel->picture, &w.panel->button,
                                                                                &w.panel->enabledMask, &w.panel->disabledMask})
                        w.panel->Remove(*control);
                },
                use);
    CompareCell(ctx, "attached without images", "attached 1",
                [](CellWorld &w) { w.panel->enabledMask.image = w.panel->disabledMask.image = nullptr; }, use);
    CompareCell(ctx, "attached to nothing", "attached 0", kAsItIs<CellWorld>, [](Subject<Thumbnail> &cell, CellWorld &) {
        cell->mShownObjectId = 9, cell->mShownGuid = 9;
        Log("attached " + N(cell.Call<bool>(6, nullptr, nullptr)));
        LogState(cell);
    });
}

DIFF_TEST(TSWinProcGiveGiftThumbnail_SetItem, 0x6ff59f)
{
    GiftStands stands;
    const auto show = [](Subject<Thumbnail> &cell, CellWorld &world) {
        const auto set = [&](Obj *object, bool refresh, const char *name) {
            const cRZString tooltip(name);
            Log(std::string("set ") + name);
            cell.CallFace<void>(8, 4, object, nullptr, Junk(refresh), &tooltip);
            LogState(cell);
        };
        Obj *const lamp = world.byId.at(101), *const spare = world.byId.at(102);
        set(lamp, true, "a lamp, no window");
        Log("attached " + N(cell.Call<bool>(6, &world.panel->window, nullptr)));
        set(lamp, true, "a lamp");
        set(lamp, false, "the same");
        set(lamp, true, "the same anew");
        set(spare, false, "another lamp");
        cell->mShownGuid = 1;
        set(spare, false, "another guid");
        set(nullptr, false, "nothing");
        set(nullptr, true, "nothing anew");
    };
    const Variant<CellWorld> variants[] = {
        {"with the package's picture", kAsItIs<CellWorld>},
        {"with a picture of the scene", [](CellWorld &w) { w.pictures = CellWorld::Pictures::kScene; }},
        {"without a picture", [](CellWorld &w) { w.pictures = CellWorld::Pictures::kNone; }},
        {"without the picture service", [](CellWorld &w) { w.havePictureService = false; }},
        {"with an image shown before", [](CellWorld &w) { w.panel->picture.image = &w.panel->disabledImage; }},
        {"without a package", [](CellWorld &w) { w.Kind(kLampGuid).file = nullptr; }},
        {"without a button", [](CellWorld &w) { w.panel->Remove(w.panel->button); }},
        {"without a picture control", [](CellWorld &w) { w.panel->Remove(w.panel->picture); }},
    };
    for (const Variant<CellWorld> &variant : variants)
        CompareCell(ctx, std::string("set ") + variant.name, "set another lamp", variant.tweak, show);
}

// ---- the grid --------------------------------------------------------------------------------------------------------

namespace {

void LogState(Subject<Catalog> &grid)
{
    std::string line = "open " + N(grid->mOpen) + " for " + N(grid->mPersonId) + ", selected " + N(grid->mSelected) +
                       ", enabled " + N(grid->mItemsEnabled) + ", empty " + N(grid.Call<bool>(47)) + ", count " +
                       N(grid.CallFace<int32_t>(kCatalogFace, 15)) + "/" + N(static_cast<int32_t>(grid.Call<uint32_t>(25))) +
                       ", items";
    for (size_t i = 0; i < grid->mTokens.size(); ++i)
        line += " " + X(grid->mTokens[i]->GetGuid()) + "/" + X(grid->mTokens[i]->GetObjectId()) + "/" +
                NameOf(U(grid->mObjects[i].Get()));
    Log(line);
    cITSInventoryToken *const token = grid.CallFace<cITSInventoryToken *>(kCatalogFace, 11);
    Log("selected " + (token ? X(token->GetGuid()) : "nothing") + " " + NameOf(grid.CallFace<uint32_t>(kCatalogFace, 12)));
    for (const cTSWinProcGrid::GridCell &cell : grid->mCells) {
        const auto *const thumbnail = reinterpret_cast<const Thumbnail *>(cell.mWinProc.Get());
        Log(NameOf(U(cell.mWindow.Get())) + " shows item " + N(static_cast<int32_t>(thumbnail->mItemIndex)) + " in " +
            N(static_cast<int32_t>(thumbnail->mCellIndex)) + ": " + N(thumbnail->mShownObjectId));
    }
}
void SetOpen(Subject<Catalog> &grid, bool open, int16_t person, bool load)
{
    Log("set open " + N(open) + "," + N(person) + "," + N(load));
    grid.CallFace<void>(kCatalogFace, 9, Junk(open), 0x5a5a0000u | static_cast<uint16_t>(person), Junk(load));
    LogState(grid);
}

template <class Scenario>
void CompareGrid(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(GiftWorld &)> &tweak, Scenario scenario)
{
    CompareBoth<Catalog, GiftWorld>(ctx, what, expected, tweak, scenario);
}

} // namespace

DIFF_TEST(TSWinProcGiveGiftCatalog_Lifetime, 0x6fddd3) // and 0x6fdf8f, 0x6fe08a, 0x6ff464, 0x6ff592
{
    GiftStands stands;
    for (uint32_t flags : {0u, 1u, 2u, 3u})
        CompareGrid(ctx, "ended with " + N(static_cast<int32_t>(flags)), (flags & 1) != 0 ? "itself, freed" : "itself, kept",
                    kAsItIs<GiftWorld>, [flags](Subject<Catalog> &grid, GiftWorld &world) {
                        Log("flags " + X(grid->mFlags) + ", dialog " + X(U(grid->mDialog)));
                        LogState(grid);
                        grid->mTokens.emplace_back(world.AddItem(1, 1, 1));
                        for (const char *name : {"object a", "object b"})
                            grid->mObjects.emplace_back(world.Make<Obj>(name).As<cITSObject>());
                        grid->mWindow = world.Make<Obj>("window").As<ifaces::cIGZWin>();
                        grid.End(flags);
                    });
    CompareGrid(ctx, "interfaces", "at +352", kAsItIs<GiftWorld>, [](Subject<Catalog> &grid, GiftWorld &) {
        grid.Call<uint32_t>(1);
        Ask(grid, {Catalog::kIID, cITSWinProcGiveGiftCatalog::kIID, cIGZMessageTarget::kIid, cIGZWinProc::kIid, 1u, 0x999u});
        grid.Call<void>(46, Junk(false));
        LogState(grid);
        grid.Call<void>(46, Junk(true));
        LogState(grid);
        grid.CallFace<void>(kCatalogFace, 4, 7u);
        Log("available " + N(grid.CallFace<bool>(kCatalogFace, 7)));
        for (uint32_t expanded : {0u, 1u, 2u}) {
            grid->mExpanded = expanded;
            Log("expanded " + N(grid.CallFace<bool>(kCatalogFace, 8)));
        }
    });
}

// 0x6ff946 and 0x6fef27, 0x6ff33c, 0x6ff0d1, 0x6fe375, 0x6fe1d7, 0x6fe8dd, 0x6fe817, 0x6feefe
DIFF_TEST(TSWinProcGiveGiftCatalog_Open, 0x6ff946)
{
    GiftStands stands;
    const auto open = [](Subject<Catalog> &grid, GiftWorld &world) {
        SetOpen(grid, true, GiftWorld::kSimId, true); // without a window
        SetOpen(grid, false, 0, false);
        Log("attached " + N(grid.Call<bool>(6, &world.grid, nullptr)));
        Log("flags " + X(grid->mFlags));
        SetOpen(grid, true, GiftWorld::kSimId, true);
        SetOpen(grid, true, 7, true); // open as it is
        if (grid->mTokens.size() > 1) grid.CallFace<void>(kCatalogFace, 6, 1);
        LogState(grid);
        SetOpen(grid, false, 9, true);
        SetOpen(grid, true, GiftWorld::kSimId, false);
        grid.Call<void>(48);
        LogState(grid);
        Log("inventory " + N(grid.Call<uint32_t>(50) == U(&world.items)));
        Log("detached " + N(grid.Call<bool>(7, &world.grid, nullptr)));
        Log("dialog " + X(U(grid->mDialog)));
        LogState(grid);
    };
    const Variant<GiftWorld> variants[] = {
        {"as it is", kAsItIs<GiftWorld>},
        {"with kinds that can't be given", [](GiftWorld &w) { w.prevented = {kChairGuid, kPricedGuid}; }},
        {"with an unknown kind", [](GiftWorld &w) { w.records.erase(kChairGuid); }},
        {"with a tree for the deletion", [](GiftWorld &w) { w.ObjectWithId(101).deleteTree = 0x1010; }},
        {"with an object in use", [](GiftWorld &w) { w.ObjectWithId(101).available = true; }},
        {"without cells, with an object of no kind",
         [](GiftWorld &w) {
             w.cellCount = 0; // a cell shows only objects of a kind
             w.ObjectWithId(101).info = nullptr;
         }},
        {"without records", [](GiftWorld &w) { w.sim.records.clear(); }},
        {"with more cells than items", [](GiftWorld &w) { w.cellCount = 9; }},
        {"with an empty inventory", [](GiftWorld &w) { w.TakeEverythingOut(); }},
        {"without the simulation", [](GiftWorld &w) { w.cells.Set(0x10cc290, nullptr); }},
        {"without the bridge", [](GiftWorld &w) { w.bridgeObj = nullptr; }},
    };
    for (const Variant<GiftWorld> &variant : variants)
        CompareGrid(ctx, std::string("opened ") + variant.name, "grid attached", variant.tweak, open);
    CompareGrid(ctx, "opened for nobody", "count 0/0", kAsItIs<GiftWorld>, [](Subject<Catalog> &grid, GiftWorld &world) {
        grid.Call<bool>(6, &world.grid, nullptr);
        SetOpen(grid, true, 99, true);
        SetOpen(grid, false, 0, false);
        world.sim.faces[cITSPerson::kIid] = nullptr; // an object that is no person
        SetOpen(grid, true, GiftWorld::kSimId, true);
        Log("inventory " + N(grid.Call<uint32_t>(50) != 0));
    });
    CompareGrid(ctx, "closed after the inventory lost its items", "CallTree(",
                [](GiftWorld &w) { w.ObjectWithId(101).deleteTree = 0x1010; },
                [](Subject<Catalog> &grid, GiftWorld &world) {
                    grid.Call<bool>(6, &world.grid, nullptr);
                    SetOpen(grid, true, GiftWorld::kSimId, true);
                    world.TakeEverythingOut();
                    SetOpen(grid, false, 0, false);
                });
    // A Sim is never made anew.
    for (int32_t type : {2, 4, 0x10, 0x11}) {
        for (bool haveMaster : {true, false})
            CompareGrid(ctx, "opened with type " + N(type) + (haveMaster ? "" : ", no master"), "grid attached",
                        [type, haveMaster](GiftWorld &w) {
                            w.Kind(kChairGuid).definition.fields[9] = type;
                            if (!haveMaster) w.Kind(kChairGuid).master = nullptr;
                        },
                        open);
    }
}

DIFF_TEST(TSWinProcGiveGiftCatalog_Items, 0x6fe0df) // and 0x6ff512, 0x6fe990, 0x6fedc1, 0x6fedb8, 0x6feda7, 0x6ff9fe
{
    GiftStands stands;
    const auto logValue = [](Subject<Catalog> &grid) { Log("value " + N(grid.CallFace<int32_t>(kCatalogFace, 16))); };
    const auto use = [logValue](Subject<Catalog> &grid, GiftWorld &world) {
        grid.Call<bool>(6, &world.grid, nullptr);
        SetOpen(grid, true, GiftWorld::kSimId, false);
        cITSInventoryToken *const lamp = world.AddItem(kLampGuid, 1, 0x2001), *const chair = world.AddItem(kChairGuid, 1, 0),
                           *const other = world.AddItem(kChairGuid, 1, 0);
        Obj *const spare = world.byId.at(102);
        grid.CallFace<void>(kCatalogFace, 13, nullptr, spare);
        grid.CallFace<void>(kCatalogFace, 13, lamp, spare);
        logValue(grid);
        grid.CallFace<void>(kCatalogFace, 13, lamp, nullptr); // a second time: found by its token
        logValue(grid);
        grid.CallFace<void>(kCatalogFace, 13, chair, nullptr);
        LogState(grid);
        for (int32_t index : {-1, 0, 1, 2}) {
            cITSInventoryToken *const token = grid.CallFace<cITSInventoryToken *>(kCatalogFace, 10, index);
            Log("token " + N(index) + ": " + (token == lamp ? "lamp" : token == chair ? "chair" : token ? "another" : "none"));
        }
        grid.CallFace<void>(kCatalogFace, 3);
        for (int32_t index : {1, 0, -1, 2}) {
            grid.CallFace<void>(kCatalogFace, 6, index);
            LogState(grid);
        }
        grid.CallFace<void>(kCatalogFace, 14, other); // not in it
        LogState(grid);
        grid.CallFace<void>(kCatalogFace, 14, chair);
        LogState(grid);
        logValue(grid);
        grid.CallFace<void>(kCatalogFace, 14, lamp); // the item that moves to its place is passed over
        LogState(grid);
    };
    CompareGrid(ctx, "used", "token 2: chair", kAsItIs<GiftWorld>, use);
    CompareGrid(ctx, "used for nobody", "used", kAsItIs<GiftWorld>, [](Subject<Catalog> &grid, GiftWorld &world) {
        world.sim.faces[cITSPerson::kIid] = nullptr;
        grid.Call<bool>(6, &world.grid, nullptr);
        SetOpen(grid, true, GiftWorld::kSimId, false);
        grid.CallFace<void>(kCatalogFace, 13, world.AddItem(kLampGuid, 1, 0x2001), nullptr);
        Log("used, value " + N(grid.CallFace<int32_t>(kCatalogFace, 16)));
        LogState(grid);
    });
}

// 0x6ffafb and 0x6fe52e, 0x6fe709, 0x6ffa8f, 0x6fedd6, 0x7004c4, 0x6ff367, 0x6fe49a, 0x700115, 0x700572
DIFF_TEST(TSWinProcGiveGiftCatalog_Cells, 0x6ffafb)
{
    GiftStands stands;
    const auto use = [](Subject<Catalog> &grid, GiftWorld &world) {
        grid.Call<bool>(6, &world.grid, nullptr);
        SetOpen(grid, true, GiftWorld::kSimId, true);
        for (bool shown : {true, false}) grid.CallFace<void>(kCatalogFace, 5, Junk(shown));
        if (grid->mCells.empty()) return;
        cTSWinProcGrid::GridCell &cell = grid->mCells[0];
        for (uint32_t item : {1u, 2u, 0u, 50u}) {
            Log("item " + N(static_cast<int32_t>(item)) + ": " + N(grid.Call<bool>(27, &cell, item)));
            LogState(grid);
        }
        grid.Call<void>(30, &cell, 77u);
        for (int time = 0; time < 2; ++time) { // a hidden cell shows its item anew
            grid.Call<bool>(27, &cell, 0u);
            grid.Call<void>(35, &cell);
            Log("hidden");
        }
        LogState(grid);
        cTSWinProcGrid::GridCell empty;
        Log("an empty cell: " + N(grid.Call<bool>(27, &empty, 0u)));
        grid.Call<void>(30, &empty, 5u);
        const struct {
            uint32_t command, item;
        } commands[] = {{Thumbnail::kCommandItemClicked, 1}, {Thumbnail::kCommandItemClicked, 50}, {0x5555, 0}};
        for (const auto &each : commands) {
            WindowMessage message = Message(WindowMessage::kCommand, each.command, each.item);
            Log("command " + X(each.command) + ": " + N(grid.Call<bool>(13, &world.grid, &message)));
            LogState(grid);
        }
        grid.CallFace<void>(8, 3); // through the grid's own face
        Log("detached " + N(grid.Call<bool>(7, &world.grid, nullptr)));
        grid->mTokens.emplace_back(world.items.list.empty() ? nullptr : world.items.list[0].Get());
        WindowMessage message = Message(WindowMessage::kCommand, Thumbnail::kCommandItemClicked, 0);
        Log("clicked without a window: " + N(grid.Call<bool>(13, &world.grid, &message)));
        Log("selected " + N(grid->mSelected));
        grid.CallFace<void>(kCatalogFace, 5, 1u);
        grid.CallFace<void>(8, 3);
    };
    CompareGrid(ctx, "cells", "an empty cell: 0", kAsItIs<GiftWorld>, use);
    CompareGrid(ctx, "cells without texts", "an empty cell: 0", [](GiftWorld &w) { w.textsObj = nullptr; }, use);
    CompareGrid(ctx, "cells without a script", "new cell 0: 0", [](GiftWorld &w) { w.scriptsLoad = false; }, use);
    // Every category of clothes has a text of its own.
    for (int16_t category : {0, 2, 3, 4, 5, 6, 11})
        CompareGrid(ctx, "clothes of category " + N(category), "SetTooltip(text",
                    [category](GiftWorld &w) {
                        w.TakeEverythingOut();
                        std::vector<int16_t> properties(13 + 24, 1);
                        properties[1] = 3, properties[2] = 21, properties[10] = category;
                        w.AddItem(kClothesGuid, 1, 0, properties);
                    },
                    use);
}
