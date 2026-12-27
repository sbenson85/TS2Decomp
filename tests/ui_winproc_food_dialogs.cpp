// Differential tests for the dialogs that move and pick food (docs/subsystems/ui-game/object-and-lot-dialogs.md):
//   - cTSWinProcObjectGrid              (0x170 bytes, vtable 0xe01bb8, +8 0xe01c78, +0xc 0xe01c8c)
//   - cTSWinProcTwoGridsDialogBase      (0x2c bytes, 0xe019f8, +0xc 0xe01a84), abstract
//   - cTSWinProcFridgeStorageDialog     (0x38 bytes, 0xdf0f24, +0xc 0xdf0fb0, +0x2c 0xdf0fe8; factory 0x6fd7e2)
//   - cTSWinProcJuicerDialog            (0x44 bytes, 0xdf1384, +0xc 0xdf1410, +0x2c 0xdf1448; factory 0x70070c)
//   - cTSWinProcGrabLeftoverDialog      (0x28 bytes, 0xdf1494, +0xc 0xdf1514, +0x20 0xdf154c; factory 0x700cfe)
//   - cTSWinProcFoodJudgingTableDialog  (0x2c bytes, 0xdf289c, +0xc 0xdf291c, +0x20 0xdf2954; factory 0x7150fc)
//
// A scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// (tests/ui_inventory_routes.h), in a world of its own each time; what the three do to the world must be the same, and
// every reference must be given back. The third shows that the layouts are the same: none of the slots is hooked. The
// grids in the dialogs are each side's own, on the stand-ins of tests/ui_inventory_fx.h for the base grid's layout.
// Showing the dialog and closing it are cTSWinProcBaseObjectDialog's (tests/ui_game_hub_bases.cpp).
//
// The bodies that several of the classes share are tested through each of them: 0x6fdbfa (attached, the fridge's and the
// juicer's), 0x700cdc, 0x700e89, 0x700d41, 0x700d47 and 0x6f529b (the leftovers' and the judging table's).
//
// Narrowings:
//   - 0x6fd916, 0x6fda91, 0x700755, 0x7008af: the buttons between the grids are only pressed with both grids there:
//     0x6fd931, 0x6fdaae, 0x70076d and 0x7008ca use them through null. A dialog without them is only filled and closed.
//   - 0x6fd990, 0x7007db: accepting needs a Sim: 0x54b4f6 and 0x549c50 use it through null.
//   - 0x71520a, 0x71513f: the judging table's dialog is bound to a target with an object's kind (0x715223 uses it through
//     null), and filled for a Sim (0x71516f reads it through null).
//   - 0x714fbe: the judging dialog's Sim (+0x28) is not compared before it is bound: the original leaves it unset
//     (0x714ff4 is its last store); ours starts as null.
//
// Bodies inline in ours, so their files are declared as reached:
// testselect: src/ui/FoodDialogShared.size.cpp src/ui/cTSWinProcObjectGrid.size.cpp src/ui/cTSWinProcTwoGridsDialogBase.size.cpp
#include "ui_winproc_food_dialogs_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcObjectGrid+0", ObjectGrid::kOriginalVTable, &ObjectGrid::OwnVTable},
    {"cTSWinProcObjectGrid+8", ObjectGrid::kOriginalGridVTable, &ObjectGrid::OwnGridVTable},
    {"cTSWinProcObjectGrid+12", ObjectGrid::kOriginalMsgTargetVTable, &ObjectGrid::OwnMsgTargetVTable},
    {"cTSWinProcFridgeStorageDialog+0", Fridge::kOriginalVTable, &Fridge::OwnVTable},
    {"cTSWinProcFridgeStorageDialog+12", Fridge::kOriginalObjectDialogVTable, &Fridge::OwnObjectDialogVTable},
    {"cTSWinProcFridgeStorageDialog+44", Fridge::kOriginalFaceVTable, &Fridge::OwnFaceVTable},
    {"cTSWinProcJuicerDialog+0", Juicer::kOriginalVTable, &Juicer::OwnVTable},
    {"cTSWinProcJuicerDialog+12", Juicer::kOriginalObjectDialogVTable, &Juicer::OwnObjectDialogVTable},
    {"cTSWinProcJuicerDialog+44", Juicer::kOriginalFaceVTable, &Juicer::OwnFaceVTable},
    {"cTSWinProcGrabLeftoverDialog+0", Leftover::kOriginalVTable, &Leftover::OwnVTable},
    {"cTSWinProcGrabLeftoverDialog+12", Leftover::kOriginalObjectDialogVTable, &Leftover::OwnObjectDialogVTable},
    {"cTSWinProcGrabLeftoverDialog+32", Leftover::kOriginalFaceVTable, &Leftover::OwnFaceVTable},
    {"cTSWinProcFoodJudgingTableDialog+0", Judging::kOriginalVTable, &Judging::OwnVTable},
    {"cTSWinProcFoodJudgingTableDialog+12", Judging::kOriginalObjectDialogVTable, &Judging::OwnObjectDialogVTable},
    {"cTSWinProcFoodJudgingTableDialog+32", Judging::kOriginalFaceVTable, &Judging::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void *const kNoWindow = nullptr;
constexpr uint32_t kAccept = cTSWinProcBaseDialog::kCommandShown, kCancel = cTSWinProcBaseDialog::kCommandHidden,
                   kOtherCommand = 0x3000;
constexpr uint32_t kSelection = cTSWinProcGrid::kMsgSelectionChanged;

using KitchenTweak = std::function<void(InventoryWorld &, KitchenFixture &)>;
struct KitchenVariant {
    std::string name;
    KitchenTweak tweak;
};
const KitchenTweak kNothing = [](InventoryWorld &, KitchenFixture &) {};
Tweak Furnished(const KitchenTweak &tweak)
{
    return [tweak](InventoryWorld &world) {
        KitchenFixture &kitchen = Kitchen(world);
        CarryFood(kitchen);
        tweak(world, kitchen);
        gLog.clear();
    };
}

// ---- cTSWinProcObjectGrid --------------------------------------------------------------------------------------------

void AddObject(Tested<ObjectGrid> &grid, int32_t id, bool update)
{
    grid.Member(0x7c85dc, &ObjectGrid::AddObject, id, update);
    LogObjects(grid.get());
}
void RemoveSelected(Tested<ObjectGrid> &grid)
{
    Log("removed " + N(grid.Member(0x7c8657, &ObjectGrid::RemoveSelected, true)));
    LogObjects(grid.get());
}
void Select(Tested<ObjectGrid> &grid, uint32_t item)
{
    Log("selected " + N(grid->SetItemSelected(item, true, false, false)));
}

} // namespace

DIFF_TEST(TSWinProcObjectGrid_Lifetime, 0x7c854f) // and 0x7c8590, 0x7c85ba, 0x7c8619
{
    KitchenStands stands;
    const auto fill = [](ObjectGrid &grid, World &world) {
        Fill(world, grid.mWindow, "window");
        grid.mItems.assign(3, 5);
    };
    // QueryInterface from each face: the adjustor thunks 0x7c8647 (+8) and 0x7c864f (+0xc).
    CheckInterfaces<ObjectGrid>(ctx, "ObjectGrid", {ObjectGrid::kIID, cITSWinProcGrid::kIID, cIGZMessageTarget::kIid});
    CheckLifetime<ObjectGrid>(ctx, "ObjectGrid", fill, [](const ObjectGrid &grid) {
        Log("flags " + X(grid.mFlags) + ", shows objects " + N(grid.mShowsObjects) + ", " + Count(grid.mItems.size()) +
            " items");
    });
    CheckDeleting<ObjectGrid>(ctx, "ObjectGrid", fill);
}

DIFF_TEST(TSWinProcObjectGrid_Items, 0x7c85dc) // and 0x7c8657, 0x7c86c7, 0x7c8609, 0x7c875a, 0x7c818e
{
    KitchenStands stands;
    CompareRoutes<ObjectGrid>(ctx, "objects", "removed 302", Furnished(kNothing),
                              [](Tested<ObjectGrid> &grid, InventoryWorld &world) {
        RemoveSelected(grid);
        grid->mShowsObjects = false;
        AddObject(grid, 301, false);
        Log("attached " + N(grid.Call<bool>(6, &world.grid, kNoWindow)));
        AddObject(grid, 302, true);
        AddObject(grid, -0x7ffd, true);
        for (int32_t id : {303, 999, 304}) AddObject(grid, id, id != 999);
        RemoveSelected(grid); // none
        Log("-- the last one");
        Select(grid, 5);
        RemoveSelected(grid);
        Log("-- in the middle");
        Select(grid, 1);
        for (int i = 0; i < 2; ++i) RemoveSelected(grid);
        Log("-- the rest");
        while (!grid->mItems.empty()) RemoveSelected(grid);
        RemoveSelected(grid);
        AddObject(grid, 305, true);
        Log("detached " + N(grid.Call<bool>(7, &world.grid, kNoWindow)));
        LogObjects(grid.get());
    });
    // Persons, cells of other kinds, and items that aren't there.
    CompareRoutes<ObjectGrid>(ctx, "cells", "filled 1", Furnished(kNothing), [](Tested<ObjectGrid> &grid, InventoryWorld &world) {
        grid.Call<bool>(6, &world.grid, kNoWindow);
        AddObject(grid, 301, true);
        AddObject(grid, static_cast<int32_t>(kSimGuid), false);
        Obj procedure("procedure");
        ObjectGrid::GridCell empty, other, first = grid->mCells[0];
        other.mWinProc = procedure.As<cIGZWinProc>();
        for (bool objects : {true, false}) {
            grid->mShowsObjects = objects;
            for (ObjectGrid::GridCell *cell : {&empty, &other, &first}) {
                for (uint32_t item : {0u, 1u, 2u, 0xffffffffu}) Log("filled " + N(grid.Call<bool>(27, cell, item)));
            }
        }
        grid.Call<bool>(7, &world.grid, kNoWindow);
    });
}

// ---- all the dialogs -------------------------------------------------------------------------------------------------

namespace {

template <class T> void LogDialog(Tested<T> &dialog)
{
    Log("window " + NameOf(U(dialog->mWindow.mObject)) + ", target " + NameOf(U(dialog->mTarget)) + ", object " +
        NameOf(U(dialog->mObject)) + ", state " + N(static_cast<int32_t>(dialog->mState)));
}
template <class T> void Comes(Tested<T> &dialog)
{
    Log("-- attached " + N(dialog.template Call<bool>(6, &gKitchen->window, kNoWindow)));
}
template <class T> void Goes(Tested<T> &dialog)
{
    gLogReleases = true;
    Log("-- detached " + N(dialog.template Call<bool>(7, &gKitchen->window, kNoWindow)));
    gLogReleases = false;
}
template <class T> void Command(Tested<T> &dialog, uint32_t id)
{
    Log("-- command " + X(id));
    Log("done " + N(dialog.template Call<bool>(26, id)));
}
template <class T> void Send(Tested<T> &dialog, WindowMessage message)
{
    Log("-- message " + X(message.id));
    Log("done " + N(dialog.template Call<bool>(3, &gKitchen->window, &message)));
}
WindowMessage SelectionIn(uint32_t gridWindow)
{
    WindowMessage message = Message(kSelection, 0x5555, 0x6666);
    message.param3 = gridWindow;
    return message;
}
template <class T> void SetTarget(Tested<T> &dialog, Obj *target)
{
    dialog.template CallFace<void>(kDialogFace, 5, target);
}
template <class T> void Bind(Tested<T> &dialog, Obj *object)
{
    dialog.template CallFace<void>(kDialogFace, 6, object, kNoWindow);
}

template <class T, class Face> void CheckFactory(difftest::Context &ctx, uint32_t rva, Face *(__cdecl *create)())
{
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        InventoryWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        const std::vector<FaceTable> &faces = FactsFor<T>().faces;
        auto *const made = reinterpret_cast<uint8_t *>(side == 0 ? ctx.Original<Face *(__cdecl *)()>(rva)() : create()) -
                           faces.back().offset;
        for (const FaceTable &face : faces) {
            const auto which = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
            Log("table " + X(face.rva) + " " +
                N(vtpair::IsTableOf(*reinterpret_cast<uint32_t *>(made + face.offset), which, face.rva)));
        }
        auto *const dialog = reinterpret_cast<cTSWinProcBaseObjectDialog *>(made);
        Log("references " + Count(dialog->mRefCount) + ", script " + X(CallSlot<uint32_t>(made, 25)));
        CallSlot<uint32_t>(made, 1);
        CallSlot<uint32_t>(made + faces.back().offset, 1);
        Log("references " + Count(CallSlot<uint32_t>(made + kDialogFace, 2)));
        CallSlot<uint32_t>(made + faces.back().offset, 2); // the last one gives it back
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), "a made dialog: blocks left");
        world.LogReferences();
        logs[side] = gLog;
        for (size_t i = 0; i < faces.size(); ++i) Expect(ctx, 1, logs[side][i].back() == '1', "the made dialog's table");
    }
    SameLogs(ctx, "a made dialog", logs[0], logs[1]);
}

// ---- the dialogs with two grids --------------------------------------------------------------------------------------

InventoryGrid *CarriedIn(TwoGrids &dialog) { return static_cast<InventoryGrid *>(dialog.mCarried.Get()); }
ObjectGrid *PutInIn(TwoGrids &dialog) { return static_cast<ObjectGrid *>(dialog.mPutIn.Get()); }

void LogItems(Tested<Fridge> &dialog)
{
    std::string line = "items";
    for (const TwoGrids::Item &item : dialog->mItems) line += " " + N(item.mObjectId) + ":" + N(item.mToken);
    Log(line);
}
void LogItems(Tested<Juicer> &dialog)
{
    std::string line = "items";
    for (const TwoGrids::Item &item : dialog->mItems) line += " " + N(item.mObjectId) + ":" + N(item.mToken);
    Log(line + ", filling " + N(dialog->mIsFilling) + ", " + N(dialog->mCount) + " of " + N(dialog->mCapacity));
}
template <class T> void LogTwoGrids(Tested<T> &dialog)
{
    LogDialog(dialog);
    Log("the carried is active " + N(dialog->mCarriedIsActive));
    LogCarried(CarriedIn(*dialog.get()));
    LogObjects(PutInIn(*dialog.get()));
    LogItems(dialog);
}

// Selects an item of a grid, as a click on its cell does, and tells the dialog.
template <class T> void Select(Tested<T> &dialog, bool carried, uint32_t item)
{
    cTSWinProcGrid *const grid = carried ? dialog->mCarried.Get() : dialog->mPutIn.Get();
    Log("-- select " + N(static_cast<int32_t>(item)) + (carried ? " of the carried" : " of the objects"));
    Log("selected " + N(grid->SetItemSelected(item, true, false, false)));
    Send(dialog, SelectionIn(carried ? 0xa001 : 0xb001));
    LogTwoGrids(dialog);
}
template <class T> void Press(Tested<T> &dialog, uint32_t button)
{
    Command(dialog, button);
    LogTwoGrids(dialog);
}
// An object the dialog knows nothing of, straight into its grid of objects.
template <class T> void SlipIn(difftest::Context &ctx, Tested<T> &dialog, int32_t id)
{
    ObjectGrid *const grid = PutInIn(*dialog.get());
    if (dialog.route == Route::kOurs) {
        grid->AddObject(id, true);
    } else {
        ctx.Original<void(__thiscall *)(void *, int32_t, bool)>(0x7c85dc)(grid, id, true);
    }
}

template <class T> void Open(Tested<T> &dialog, Obj *target)
{
    LogTwoGrids(dialog);
    SetTarget(dialog, target);
    Bind(dialog, &gKitchen->handle);
    LogTwoGrids(dialog);
    Comes(dialog);
    LogTwoGrids(dialog);
    Log("-- filled");
    dialog.template Call<void>(30);
    LogTwoGrids(dialog);
}

const std::vector<KitchenVariant> kWindowVariants = {
    {"no window of the carried", [](InventoryWorld &, KitchenFixture &k) { k.Remove(k.carriedWindow); }},
    {"no window of the objects", [](InventoryWorld &, KitchenFixture &k) { k.Remove(k.putInWindow); }},
    {"no windows", [](InventoryWorld &, KitchenFixture &k) { k.window.children.clear(); }},
};

// Opens the dialog, moves some food there and back, and closes it.
template <class T> void UseTwoGrids(difftest::Context &ctx, Tested<T> &dialog, InventoryWorld &world)
{
    Open(dialog, &world.sim);
    Press(dialog, TwoGrids::kPutInButton); // nothing is selected
    Press(dialog, TwoGrids::kTakeBackButton);
    Select(dialog, true, 0); // put in and taken back: there is nothing to accept again
    Press(dialog, TwoGrids::kPutInButton);
    Select(dialog, false, 0);
    Press(dialog, TwoGrids::kTakeBackButton);
    Select(dialog, true, 1);
    Select(dialog, true, 1);
    Select(dialog, true, 50);
    Press(dialog, TwoGrids::kPutInButton);
    Select(dialog, true, 0);
    Press(dialog, TwoGrids::kPutInButton);
    Press(dialog, TwoGrids::kPutInButton);
    Select(dialog, false, 1);
    Select(dialog, true, 0);
    Select(dialog, false, 0);
    Press(dialog, TwoGrids::kTakeBackButton);
    SlipIn(ctx, dialog, 306); // it never was put in
    Select(dialog, false, PutInIn(*dialog.get())->GetItemCount() - 1);
    Press(dialog, TwoGrids::kTakeBackButton);
    Press(dialog, kOtherCommand);
    WindowMessage command = Message(WindowMessage::kCommand, cTSWinProcBaseDialog::kCommandPickWindow, TwoGrids::kPutInButton);
    Send(dialog, command);
    LogTwoGrids(dialog);
    Press(dialog, kCancel);
    Press(dialog, kAccept);
    Goes(dialog);
    LogTwoGrids(dialog);
    Send(dialog, SelectionIn(0xa001)); // without grids
    dialog.template Call<void>(33);
}

// The same with clicks and presses drawn from `seed`.
template <class T> void PlayTwoGrids(Tested<T> &dialog, InventoryWorld &world, uint32_t seed, int &moved)
{
    std::mt19937 rng(seed);
    Open(dialog, &world.sim);
    for (int step = 0; step < 24; ++step) {
        const uint32_t carried = CarriedIn(*dialog.get())->GetItemCount(), objects = PutInIn(*dialog.get())->GetItemCount();
        switch (rng() % 5) {
        case 0:
        case 1: Select(dialog, true, rng() % (carried + 1)); break;
        case 2: Select(dialog, false, rng() % (objects + 1)); break;
        case 3: Press(dialog, TwoGrids::kPutInButton); break;
        default: Press(dialog, TwoGrids::kTakeBackButton); break;
        }
        if (objects != PutInIn(*dialog.get())->GetItemCount()) ++moved;
    }
    Press(dialog, kAccept);
    Goes(dialog);
}

template <class T> void CheckTwoGrids(difftest::Context &ctx, const std::string &name, const std::vector<KitchenVariant> &variants)
{
    for (const KitchenVariant &variant : variants) {
        CompareRoutes<T>(ctx, name + ", " + variant.name, "-- detached 1", Furnished(variant.tweak),
                         [&ctx](Tested<T> &dialog, InventoryWorld &world) { UseTwoGrids(ctx, dialog, world); });
        int moved = 0;
        for (uint32_t seed : fuzz::Seeds(4)) {
            CompareRoutes<T>(ctx, name + ", " + variant.name + ", seed " + Count(seed), "-- detached 1", Furnished(variant.tweak),
                             [&](Tested<T> &dialog, InventoryWorld &world) { PlayTwoGrids(dialog, world, seed, moved); });
        }
        // Filled again for nobody while something is selected: the layout drops the selection before the buttons are set.
        CompareRoutes<T>(ctx, name + ", " + variant.name + ", filled again", "-- detached 1", Furnished(variant.tweak),
                         [](Tested<T> &dialog, InventoryWorld &world) {
            Open(dialog, &world.sim);
            Select(dialog, true, 2);
            SetTarget(dialog, nullptr);
            Log("-- filled again");
            dialog.template Call<void>(30);
            LogTwoGrids(dialog);
            Goes(dialog);
        });
        fuzz::RequireOccurred(ctx, "food was moved", static_cast<uint64_t>(moved), 12);
    }
    for (const KitchenVariant &variant : kWindowVariants) {
        CompareRoutes<T>(ctx, name + ", " + variant.name, "-- detached 1", Furnished(variant.tweak),
                         [](Tested<T> &dialog, InventoryWorld &world) {
            Open(dialog, &world.sim);
            for (uint32_t window : {0xa001u, 0xb001u}) Send(dialog, SelectionIn(window));
            Goes(dialog);
        });
    }
    // Nobody to list the food of, and no window.
    CompareRoutes<T>(ctx, name + ", nobody", "-- filled", Furnished(kNothing), [](Tested<T> &dialog, InventoryWorld &) {
        Log("attached " + N(dialog.template Call<bool>(6, kNoWindow, kNoWindow)));
        LogTwoGrids(dialog);
        Open(dialog, &gKitchen->Object(306)); // no person
        SetTarget(dialog, nullptr);
        dialog.template Call<void>(30);
        LogTwoGrids(dialog);
    });
}

void FillTwoGrids(TwoGrids &dialog, World &world)
{
    dialog.mWindow.Assign(&world.Make<Obj>("window"));
    Fill(world, dialog.mCarried, "carried");
    Fill(world, dialog.mPutIn, "putIn");
}
std::string StateOf(const TwoGrids &dialog)
{
    return "grids " + N(static_cast<bool>(dialog.mCarried)) + N(static_cast<bool>(dialog.mPutIn)) + ", the carried is active " +
           N(dialog.mCarriedIsActive) + ", references " + Count(dialog.mRefCount);
}

// What a derived class may put in the abstract base's pure slots.
void __fastcall PutsIn(void *, void *) { Log("PutInSelected"); }
void __fastcall TakesBack(void *, void *) { Log("TakeBackSelected"); }
void __fastcall UpdatesButtons(void *, void *) { Log("UpdateButtons"); }

} // namespace

DIFF_TEST(TSWinProcTwoGridsDialogBase_Lifetime, 0x7c7dc9) // and 0x7c7e07, 0x7c7e6b, 0x7c39f8
{
    KitchenStands stands;
    FactsFor<TwoGrids>(); // made here, so that no way pays for it
    CheckLifetime<TwoGrids>(ctx, "TwoGridsDialogBase", FillTwoGrids, [](const TwoGrids &dialog) { Log(StateOf(dialog)); });
    CheckDeleting<TwoGrids>(ctx, "TwoGridsDialogBase", FillTwoGrids);
    // QueryInterface from each face: the thunk 0x7c39f8 (+0xc).
    CheckInterfaces<TwoGrids>(ctx, "TwoGridsDialogBase", {cITSObjectDialog::kIID});
}

DIFF_TEST(TSWinProcTwoGridsDialogBase_Slots, 0x7c7e8a) // and 0x7c7eaf, 0x7c7edb, 0x7c7f50, 0x7c7fbc
{
    KitchenStands stands;
    for (int grids = 0; grids < 4; ++grids) {
        for (bool ownButtons : {false, true}) {
            CompareRoutes<TwoGrids>(ctx, "the base with grids " + N(grids), "TakeBackSelected", Furnished(kNothing),
                                    [&](Tested<TwoGrids> &dialog, InventoryWorld &world) {
                PatchedTable<34> table(dialog.get());
                table.Set(31, &PutsIn);
                table.Set(32, &TakesBack);
                if (!ownButtons) table.Set(33, &UpdatesButtons);
                dialog.Call<bool>(6, &gKitchen->window, kNoWindow);
                const auto grid = [&](ifaces::cIGZWin *window) {
                    auto *const made = new ObjectGrid;
                    made->mWindow = window;
                    made->mItems.assign(4, 301);
                    return made;
                };
                if (grids & 1) dialog->mCarried = grid(gKitchen->carriedWindow.As<ifaces::cIGZWin>());
                if (grids & 2) dialog->mPutIn = grid(gKitchen->putInWindow.As<ifaces::cIGZWin>());
                const auto state = [&] {
                    std::string line = StateOf(*dialog.get());
                    for (cTSWinProcGrid *each : {dialog->mCarried.Get(), dialog->mPutIn.Get()})
                        line += each ? ", " + Count(each->mSelectedIds.size()) + " selected" : ", none";
                    Log(line);
                };
                for (uint32_t window : {0xa001u, 0xb001u, 0xb001u, 0xa001u, 0u}) {
                    if (dialog->mCarried) dialog->mCarried->SetItemSelected(2, true, false, false);
                    if (dialog->mPutIn) dialog->mPutIn->SetItemSelected(3, true, false, false);
                    Send(dialog, SelectionIn(window));
                    state();
                }
                Send(dialog, Message(0x12345678));
                for (uint32_t id : {0x1000u, 0x2000u, 0x1001u, kAccept, kOtherCommand}) Command(dialog, id);
                Goes(dialog);
                state();
                (void)world;
            });
        }
    }
}

DIFF_TEST(TSWinProcFridgeStorageDialog_Lifetime, 0x6fd6cf) // and 0x6fd72b, 0x6fd772, 0x6fdb7a, 0x6fd7e2, 0x6fd910
{
    KitchenStands stands;
    const auto fill = [](Fridge &dialog, World &world) {
        FillTwoGrids(dialog, world);
        for (int16_t id : {3, 1, 2}) dialog.mItems.insert({id, id});
    };
    // QueryInterface from each face: the thunks 0x6fdbbf (+0xc) and 0x6fdbb7 (+0x2c).
    CheckInterfaces<Fridge>(ctx, "FridgeStorageDialog", {cITSWinProcFridgeStorageDialog::kIid, cITSObjectDialog::kIID});
    CheckLifetime<Fridge>(ctx, "FridgeStorageDialog", fill,
                          [](const Fridge &dialog) { Log(StateOf(dialog) + ", " + Count(dialog.mItems.size()) + " items"); });
    CheckDeleting<Fridge>(ctx, "FridgeStorageDialog", fill);
    CheckFactory<Fridge>(ctx, 0x6fd7e2, &Fridge::Create);
}

// Slot 6 (0x6fdbfa), 27 (0x6fd990), 30 (0x6fdb26), 31 (0x6fd916), 32 (0x6fda91) and 33 (0x6fdbc7), with 0x6fd825, 0x6fd871,
// 0x6fd8bd, 0x7c7f31, 0x7c7f99, 0x6fd753 and 0x54b490.
DIFF_TEST(TSWinProcFridgeStorageDialog_Use, 0x6fd990)
{
    KitchenStands stands;
    CheckTwoGrids<Fridge>(ctx, "the fridge's dialog", {{"as it is", kNothing}});
}

DIFF_TEST(TSWinProcJuicerDialog_Lifetime, 0x700613) // and 0x700652, 0x700679, 0x700a1a, 0x70070c, 0x70074f
{
    KitchenStands stands;
    const auto fill = [](Juicer &dialog, World &world) {
        FillTwoGrids(dialog, world);
        dialog.mItems.assign(3, {4, 5});
    };
    // QueryInterface from each face: the thunks 0x700a5f (+0xc) and 0x700a57 (+0x2c).
    CheckInterfaces<Juicer>(ctx, "JuicerDialog", {cITSWinProcJuicerDialog::kIid, cITSObjectDialog::kIID});
    CheckLifetime<Juicer>(ctx, "JuicerDialog", fill, [](const Juicer &dialog) {
        Log(StateOf(dialog) + ", " + Count(dialog.mItems.size()) + " items, filling " + N(dialog.mIsFilling) + ", " +
            N(dialog.mCount) + " of " + N(dialog.mCapacity));
    });
    CheckDeleting<Juicer>(ctx, "JuicerDialog", fill);
    CheckFactory<Juicer>(ctx, 0x70070c, &Juicer::Create);
}

// Slot 6 (0x6fdbfa), 27 (0x7007db), 30 (0x70092b), 31 (0x700755), 32 (0x7008af), 33 (0x700b15) and the +0xc face's slot 6
// (0x700aa8), with 0x700a67, 0x549c30 and 0x549dc0.
DIFF_TEST(TSWinProcJuicerDialog_Use, 0x7007db)
{
    KitchenStands stands;
    const auto holds = [](uint16_t mode, uint16_t count, uint16_t capacity) -> KitchenTweak {
        return [=](InventoryWorld &, KitchenFixture &k) {
            k.handleId = 401;
            k.simArguments = {{0, mode}, {1, count}, {2, capacity}};
            k.Object(401).contents = std::make_unique<ObjectIds>(ObjectIds{302, 308, -0x7ffd, 304});
        };
    };
    CheckTwoGrids<Juicer>(ctx, "the juicer's dialog", {
        {"filling", holds(0, 2, 20)},
        {"filling, nearly full", holds(2, 3, 5)},
        {"filling, full", holds(0xffff, 9, 9)},
        {"filling, a large count", holds(0, 0x7fff, 0x8001)},
        {"emptying", holds(1, 2, 20)},
    });
    // What the juicer or its Sim lacks.
    const KitchenVariant variants[] = {
        {"no contents", [&](InventoryWorld &w, KitchenFixture &k) { holds(1, 0, 0)(w, k), k.Object(401).contents.reset(); }},
        {"empty", [&](InventoryWorld &w, KitchenFixture &k) { holds(1, 0, 0)(w, k), k.Object(401).contents->clear(); }},
        {"no juicer", [&](InventoryWorld &w, KitchenFixture &k) { holds(1, 1, 1)(w, k), k.handleId = 999; }},
        {"no juicer to fill", [&](InventoryWorld &w, KitchenFixture &k) { holds(0, 1, 9)(w, k), k.handleId = 999; }},
        {"no object of the person", [&](InventoryWorld &w, KitchenFixture &k) { holds(1, 1, 1)(w, k), k.simOfPerson = nullptr; }},
        {"nothing carried", [&](InventoryWorld &w, KitchenFixture &k) {
             holds(1, 1, 1)(w, k);
             w.TakeEverythingOut();
         }},
        {"no window of the objects", [&](InventoryWorld &w, KitchenFixture &k) {
             holds(0, 1, 9)(w, k);
             k.Remove(k.putInWindow);
         }},
    };
    for (const KitchenVariant &variant : variants) {
        CompareRoutes<Juicer>(ctx, "the juicer's dialog, " + variant.name, "-- detached 1", Furnished(variant.tweak),
                              [](Tested<Juicer> &dialog, InventoryWorld &world) {
            Open(dialog, &world.sim);
            if (dialog->mPutIn) {
                Select(dialog, true, 0);
                Press(dialog, TwoGrids::kPutInButton);
                Select(dialog, false, 0);
                Press(dialog, TwoGrids::kTakeBackButton);
                Select(dialog, true, 0);
                Press(dialog, TwoGrids::kPutInButton);
            }
            Press(dialog, kAccept);
            Goes(dialog);
        });
    }
    // Told to empty the juicer, then bound for a Sim that fills it, and to nobody.
    CompareRoutes<Juicer>(ctx, "bound again", "filling 0", Furnished(holds(1, 7, 8)), [](Tested<Juicer> &dialog, InventoryWorld &world) {
        SetTarget(dialog, &world.sim);
        Bind(dialog, &gKitchen->handle);
        LogTwoGrids(dialog);
        gKitchen->simArguments = {{0, 0}, {1, 0xfff0}, {2, 0xfff1}};
        Bind(dialog, nullptr);
        LogTwoGrids(dialog);
        gKitchen->simArguments = {{0, 1}, {1, 1}, {2, 2}};
        SetTarget(dialog, &gKitchen->Object(306));
        Bind(dialog, &gKitchen->handle);
        LogTwoGrids(dialog);
    });
}

// ---- the dialogs with a plate to pick --------------------------------------------------------------------------------

namespace {

template <class T> void LogPlates(Tested<T> &dialog)
{
    LogDialog(dialog);
    LogCarried(dialog->mGrid.Get());
}
template <class T> void FillPlates(T &dialog, World &world)
{
    dialog.mWindow.Assign(&world.Make<Obj>("window"));
    Fill(world, dialog.mGrid, "grid");
}
template <class T> void UsePlates(Tested<T> &dialog, Obj *target)
{
    LogPlates(dialog);
    SetTarget(dialog, target);
    Bind(dialog, &gKitchen->handle);
    LogPlates(dialog);
    Log("attached " + N(dialog.template Call<bool>(6, kNoWindow, kNoWindow)));
    LogPlates(dialog);
    Comes(dialog);
    LogPlates(dialog);
    Log("-- filled");
    dialog.template Call<void>(30);
    LogPlates(dialog);
    Command(dialog, kAccept); // the only one, or none
    if (dialog->mGrid) {
        for (uint32_t item : {1u, 0u, 9u}) {
            Log("selected " + N(dialog->mGrid->SetItemSelected(item, true, false, false)));
            Send(dialog, SelectionIn(0xa000));
            LogPlates(dialog);
            Command(dialog, kAccept);
        }
    }
    Send(dialog, Message(0x12345678));
    Send(dialog, Message(WindowMessage::kCommand, cTSWinProcBaseDialog::kCommandPickWindow, kAccept));
    SetTarget(dialog, nullptr);
    Command(dialog, kAccept);
    Command(dialog, kCancel);
    Goes(dialog);
    LogPlates(dialog);
    Send(dialog, SelectionIn(0xa000));
}

} // namespace

DIFF_TEST(TSWinProcGrabLeftoverDialog_Lifetime, 0x700ba9) // and 0x700bed, 0x700c45, 0x700e1a, 0x700cfe, 0x700d41
{
    KitchenStands stands;
    // QueryInterface from each face: the thunks 0x700e5f (+0xc) and 0x700e57 (+0x20).
    CheckInterfaces<Leftover>(ctx, "GrabLeftoverDialog", {cITSWinProcGrabLeftoverDialog::kIid, cITSObjectDialog::kIID});
    CheckLifetime<Leftover>(ctx, "GrabLeftoverDialog", FillPlates<Leftover>,
                            [](const Leftover &dialog) { Log("grid " + N(static_cast<bool>(dialog.mGrid))); });
    CheckDeleting<Leftover>(ctx, "GrabLeftoverDialog", FillPlates<Leftover>);
    CheckFactory<Leftover>(ctx, 0x700cfe, &Leftover::Create);
}

// Slots 3 (0x700cdc), 6 (0x700e89), 7 (0x6f529b), 27 (0x700d47) and 30 (0x700d7f), with 0x700e67 and 0x54a3c0.
DIFF_TEST(TSWinProcGrabLeftoverDialog_Use, 0x700d7f)
{
    KitchenStands stands;
    const auto leftovers = [](int count) -> KitchenTweak {
        return [count](InventoryWorld &, KitchenFixture &k) {
            k.PutOnLot(k.Carry(kFruitGuid, 1, 501), 0); // not a single object
            for (int i = 0; i < count; ++i) k.PutOnLot(k.Carry(i % 2 ? kSoupGuid : kToyGuid, 1, static_cast<uint16_t>(502 + i)), 1);
            k.PutOnLot(k.Carry(kSoupGuid, 5, 510), 1);
        };
    };
    const KitchenVariant variants[] = {
        {"none", leftovers(0)},
        {"one", leftovers(1)},
        {"two", leftovers(2)},
        {"five", leftovers(5)},
        {"no window for the grid", [&](InventoryWorld &w, KitchenFixture &k) { leftovers(1)(w, k), k.Remove(k.plateWindow); }},
        {"no game", [&](InventoryWorld &w, KitchenFixture &k) { leftovers(1)(w, k), k.extras.controllerObj = nullptr; }},
        {"a lot without an inventory", [&](InventoryWorld &w, KitchenFixture &k) { leftovers(1)(w, k), k.playedLot = 0x99; }},
        {"no neighbourhood", [&](InventoryWorld &w, KitchenFixture &k) { leftovers(1)(w, k), w.neighborhoodObj = nullptr; }},
    };
    for (const KitchenVariant &variant : variants) {
        CompareRoutes<Leftover>(ctx, "the leftovers' dialog, " + variant.name, "-- detached 1", Furnished(variant.tweak),
                                [](Tested<Leftover> &dialog, InventoryWorld &world) { UsePlates(dialog, &world.sim); });
    }
}

DIFF_TEST(TSWinProcFoodJudgingTableDialog_Lifetime, 0x714fbe) // and 0x715058, 0x7150b0, 0x7151bd, 0x7150fc, 0x700d41
{
    KitchenStands stands;
    // QueryInterface from each face: the thunks 0x715202 (+0xc) and 0x7151fa (+0x20).
    CheckInterfaces<Judging>(ctx, "FoodJudgingTableDialog", {cITSWinProcFoodJudgingTableDialog::kIid, cITSObjectDialog::kIID});
    CheckLifetime<Judging>(ctx, "FoodJudgingTableDialog", FillPlates<Judging>,
                           [](const Judging &dialog) { Log("grid " + N(static_cast<bool>(dialog.mGrid))); });
    CheckDeleting<Judging>(ctx, "FoodJudgingTableDialog", FillPlates<Judging>);
    CheckFactory<Judging>(ctx, 0x7150fc, &Judging::Create);
}

// Slots 3 (0x700cdc), 6 (0x700e89), 7 (0x6f529b), 27 (0x700d47) and 30 (0x71513f) and the +0xc face's slot 6 (0x71520a),
// with 0x700e67, 0x714d62, 0x7150cf and 0x715009.
DIFF_TEST(TSWinProcFoodJudgingTableDialog_Use, 0x71513f)
{
    KitchenStands stands;
    const auto plates = [](int count) -> KitchenTweak {
        return [count](InventoryWorld &, KitchenFixture &k) {
            for (int i = 0; i < count; ++i)
                k.CarryPlate(i % 2 ? kDishGuid : kOtherDishGuid, 1, static_cast<uint16_t>(601 + i), i % 3 ? kSoupGuid : kPieGuid,
                             static_cast<int16_t>(10 * i), 9, 0);
        };
    };
    const KitchenVariant variants[] = {
        {"no plates", plates(0)},
        {"one plate", plates(1)},
        {"two kinds", plates(2)},
        {"five plates", plates(5)},
        {"no window for the grid", [&](InventoryWorld &w, KitchenFixture &k) { plates(1)(w, k), k.Remove(k.plateWindow); }},
    };
    for (const KitchenVariant &variant : variants) {
        CompareRoutes<Judging>(ctx, "the judging table's dialog, " + variant.name, "-- detached 1", Furnished(variant.tweak),
                               [](Tested<Judging> &dialog, InventoryWorld &world) { UsePlates(dialog, &world.sim); });
    }
    CompareRoutes<Judging>(ctx, "the judging table's dialog, nobody of that kind", "bound", Furnished(kNothing),
                           [](Tested<Judging> &dialog, InventoryWorld &world) {
        for (Obj *target : {static_cast<Obj *>(&world.sim), static_cast<Obj *>(&gKitchen->Object(306))}) {
            SetTarget(dialog, target);
            Bind(dialog, &gKitchen->handle);
            Log("bound for " + NameOf(U(dialog->mPerson)));
            LogPlates(dialog);
        }
    });
}
