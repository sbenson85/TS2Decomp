// Differential tests for cTSWinProcInventoryNew (0x198 bytes, vtable 0xde73bc, +8 0xde74ac, +0xc 0xde74c0, +0x160
// 0xde74d4), the rewards panel's grid of what a sim carries, in stacks (docs/subsystems/ui-game.md, "The stacked inventory
// and the shopping cart"). tests/ui_inventory_panel.cpp says how the logs compare and what stands in for the grid's larger
// bodies.
//
// Narrowings:
//   - 0x670201: an item is never selected when a callout it needs doesn't load: 0x670349 (a stack's), 0x67035b and
//     0x67036e (both for a single item) use the callouts through null.
//   - 0x670201: nor in a grid without visible cells: 0x67042c divides by their number.
//   - 0x66ab33: an item is only taken out once one was selected, as the player does it: 0x66ad50 and 0x66ae0c use the
//     callouts, made with the first selection, through null.
//   - 0x66ab33: nor is the last item taken out of a grid without a window: 0x66abff reads the window through null.
//   - 0x6688b7: nothing is returned while the person has no inventory: 0x6688fc asks it for the token through null.
#include "ui_inventory_new_shopping_cart_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcInventoryNew+0", NewPanel::kOriginalVTable, &NewPanel::OwnVTable},
    {"cTSWinProcInventoryNew+8", NewPanel::kOriginalGridVTable, &NewPanel::OwnGridVTable},
    {"cTSWinProcInventoryNew+12", NewPanel::kOriginalMsgTargetVTable, &NewPanel::OwnMsgTargetVTable},
    {"cTSWinProcInventoryNew+352", NewPanel::kOriginalCatalogVTable, &NewPanel::OwnCatalogVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kCatalogFace = 0x160, kPopupFace = 8;
constexpr int16_t kSimId = InventoryWorld::kSimId;

const auto kNothing = [](InventoryWorld &, Extras &) {};

// Two stacks of several items among single ones.
Tweak Furnished(const NewVariant &variant)
{
    return [variant](InventoryWorld &world) {
        world.Furnish();
        Extend(world).records[0x2001] = 101;
        variant.tweak(world, *gExtras);
    };
}

// ---- what the panel shows --------------------------------------------------------------------------------------------

std::string Placed(const cTSWinProcPopup &popup)
{
    return " in " + NameOf(U(popup.mParentWindow.mObject)) + " at " + N(popup.mAnchorX) + "," + N(popup.mAnchorY) + "," +
           N(static_cast<int32_t>(popup.mAnchorWidth));
}
// The place beside which a callout is shown is unset until it is asked for.
void LogRequest(const cTSWinProcPopup &popup)
{
    if (!popup.mTriggerWindow.mObject) return;
    const cTSWinProcPopup::Rect &avoid = popup.mAvoidRect;
    Log("beside " + N(avoid.left) + "," + N(avoid.top) + "," + N(avoid.right) + "," + N(avoid.bottom) + ", asked for by " +
        NameOf(U(popup.mTriggerWindow.mObject)) + " in " + N(static_cast<int32_t>(popup.mShowDelayMs)));
}
void LogPanel(Tested<NewPanel> &panel)
{
    std::string line = "open " + N(panel->mOpen) + ", person " + N(panel.Call<int16_t>(49)) + ", " +
                       Count(panel.Call<uint32_t>(25)) + " items, empty " + N(panel.Call<bool>(48)) + ", selected";
    for (uint32_t id : panel->mSelectedIds) line += " " + Count(id);
    Log(line + ", page " + Count(panel->mCurrentPage));
    LogStacks(panel->mGroups);
    LogManager(panel->mManager.Get());
    if (panel->mPopup) {
        const auto &popup = static_cast<const Popup &>(*panel->mPopup.Get());
        Log("callout of " + Names({popup.mObject.Get()}) + " '" + popup.mName.ToChar() + "' '" + popup.mDescription.ToChar() +
            "'" + Placed(popup));
        LogRequest(popup);
    }
    if (panel->mStackPopup) {
        const StackPopup &popup = *panel->mStackPopup.Get();
        Log("callout of " + TextOf(popup.mStack) + ", " + Names({popup.mObject.Get()}) + ", its manager is the panel's: " +
            N(popup.mManager.Get() == panel->mManager.Get()) + Placed(popup));
        LogRequest(popup);
    }
}
void AttachGrid(Tested<NewPanel> &panel, InventoryWorld &world)
{
    WindowMessage message{};
    Log("attached " + N(panel.Call<bool>(6, &world.grid, &message)));
}
void DetachGrid(Tested<NewPanel> &panel, InventoryWorld &world)
{
    WindowMessage message{};
    Log("detached " + N(panel.Call<bool>(7, &world.grid, &message)) + ", panel " + NameOf(U(panel->mPanel)));
    LogPanel(panel);
}
void SetOpen(Tested<NewPanel> &panel, bool open, int16_t person)
{
    Log(open ? "-- open" : "-- close");
    panel.Member(0x66d76a, &NewPanel::SetOpen, open, person);
    LogPanel(panel);
}
void SelectCell(Tested<NewPanel> &panel, InventoryWorld &world, uint32_t item, uint32_t keys = 0)
{
    Log("-- select " + N(static_cast<int32_t>(item)));
    const WindowMessage message = Message(cTSWinProcGrid::kMsgItemSelected, item, keys);
    Log("selected " + N(panel.Call<bool>(40, &world.grid, &message)));
    LogPanel(panel);
}
void GridCommand(Tested<NewPanel> &panel, InventoryWorld &world, uint32_t button)
{
    const WindowMessage message = Message(WindowMessage::kCommand, cTSWinProcGrid::kCommandGrid, button);
    Log("command " + X(button) + ": " + N(panel.Call<bool>(39, &world.grid, &message)));
}
void SetTaken(Tested<NewPanel> &panel, uint16_t id, bool taken)
{
    Log("-- " + std::string(taken ? "take " : "keep ") + N(id));
    panel.Call<void>(58, Low16(id), Low8(taken));
    LogPanel(panel);
    LogTokens(gExtras->items);
}
void Return(Tested<NewPanel> &panel, uint16_t id)
{
    Log("-- return " + N(id));
    panel.Member(0x6688b7, &NewPanel::PutObject, static_cast<int16_t>(id));
    LogPanel(panel);
    LogTokens(gExtras->items);
}

// The panel from its window's start to its end: every item seen, selected, used, taken out and put back.
void WholeLife(Tested<NewPanel> &panel, InventoryWorld &world)
{
    AttachGrid(panel, world);
    LogPanel(panel);
    SetOpen(panel, true, kSimId);
    SetOpen(panel, true, 3); // it is open already
    GridCommand(panel, world, NewPanel::kUseButton);
    panel.Call<void>(26, 1u);
    LogPanel(panel);
    const uint32_t count = panel.Call<uint32_t>(25);
    for (uint32_t item = 0; item < count + 1; ++item) SelectCell(panel, world, item);
    for (uint32_t button : {NewPanel::kUseButton, NewPanel::kUseButtonExpanded, 0x1004u, 0x1234u})
        GridCommand(panel, world, button);
    if (count) {
        SelectCell(panel, world, 0);
        GridCommand(panel, world, NewPanel::kUseButtonExpanded); // the first item can be used as well
        SetTaken(panel, 101, true);
        SetTaken(panel, 999, true);
        SetTaken(panel, 101, false);
        SetTaken(panel, 200, true);
        Return(panel, 200);
        Return(panel, 101); // it was there
    }
    SetOpen(panel, false, 5);
    SetOpen(panel, false, 5);
    SetOpen(panel, true, kSimId);
    DetachGrid(panel, world);
}

} // namespace

DIFF_TEST(TSWinProcInventoryNew_Lifetime, 0x66799a) // and 0x668074, 0x668370, 0x66b686
{
    InventoryStands stands;
    CheckInterfaces<NewPanel>(ctx, "InventoryNew",
                              {NewPanel::kIID, cITSWinProcRewardsCatalog::kIID, PanelBase::kUnidentifiedCatalogIID,
                               cITSWinProcGrid::kIID, Panel::kIID});
    const auto fill = [](NewPanel &panel, World &world) {
        Fill(world, panel.mWindow, "window");
        Fill(world, panel.mPopup, "popup");
        Fill(world, panel.mStackPopup, "stackPopup");
        Fill(world, panel.mGroups.mInventory, "inventory");
        panel.mGroups.mGroups.resize(2);
        for (InventoryGroup &stack : panel.mGroups.mGroups) {
            Fill(world, stack.mInventory, "stackInventory");
            stack.mTokens.assign(3, 7);
        }
    };
    CheckDeleting<NewPanel>(ctx, "InventoryNew", fill);
    CheckLifetime<NewPanel>(ctx, "InventoryNew", fill, [](const NewPanel &panel) {
        Log("flags " + X(panel.mFlags) + ", panel " + X(U(panel.mPanel)) + ", " + Count(panel.mGroups.GetCount()) + " items" +
            Names({panel.mPopup.Get(), panel.mStackPopup.Get()}) + ", manager resets " + N(panel.mManager->mPurgesTokens));
    }, 0x5678);
}

// Every slot of the class, called directly or by the others: also OnGenMessage5 0x66f02a, OnGenMessage6 0x66fe0c,
// GetItemCount 0x669e74, PopulateCell 0x66e1d3, OnGridCommand 0x66f5ca, OnItemSelected 0x670201 with the inline 0x66a200,
// CreateThumbnail 0x669591, UpdateButtons 0x66ea35, SetItemTaken 0x66ab33, PutObject 0x6688b7, Open 0x66af2e, Close
// 0x66ae68, LoadItems 0x66a4d7, ResetItems 0x6690d5, AddToken 0x6684ee and LoadObject 0x6692f4.
DIFF_TEST(TSWinProcInventoryNew_WholeLife, 0x66d76a)
{
    InventoryStands stands;
    using Tweaked = std::function<void(InventoryWorld &, Extras &)>;
    const auto panels = [](std::function<void(CellPanel &)> tweak) -> Tweaked {
        return [tweak](InventoryWorld &world, Extras &) { world.tweakPanel = tweak; };
    };
    std::vector<NewVariant> variants = {
        {"as it is", kNothing},
        {"nothing carried", [](InventoryWorld &w, Extras &) { w.TakeEverythingOut(); }},
        {"one of each", [](InventoryWorld &w, Extras &) { // the lamp and the chair alone
             w.items.list.resize(6);
         }},
        {"one cell", [](InventoryWorld &w, Extras &) { w.cellCount = 1; }},
        {"many cells", [](InventoryWorld &w, Extras &) { w.cellCount = 9; }},
        {"no header", [](InventoryWorld &w, Extras &) { w.headerOf[0] = nullptr; }},
        {"no item area", [](InventoryWorld &w, Extras &) { w.thumbsOf[0] = nullptr; }},
        {"cells without a count", [](InventoryWorld &w, Extras &) { w.makePanel = [&w] { return &w.AddPanel().window; }; }},
        {"cells with images", panels([](CellPanel &p) { p.picture.image = &p.enabledImage; })},
        {"nobody there", [](InventoryWorld &w, Extras &) { w.byId.erase(kSimId); }},
        {"no bridge", [](InventoryWorld &w, Extras &) { w.bridgeObj = nullptr; }},
        {"no simulation", [](InventoryWorld &w, Extras &) { w.cells.Set(0x10cc290, nullptr); }},
        {"no kinds", [](InventoryWorld &w, Extras &) { w.records.clear(); }},
        {"in the world", [](InventoryWorld &w, Extras &) { w.ObjectWithId(101).available = true; }},
        {"a delete tree", [](InventoryWorld &w, Extras &) { Extras::GiveTrees(w.ObjectWithId(101), 0, kDeleteTree); }},
        {"visible callouts", [](InventoryWorld &w, Extras &e) { w.popup.flags = e.callout.window.flags = 1; }},
        {"the button in both halves", [](InventoryWorld &w, Extras &) { w.expandedButton.window.id = 0x100a; }},
        {"enabled buttons", [](InventoryWorld &w, Extras &) { w.useButton.window.flags = w.expandedButton.window.flags = 2; }},
        {"no collapsed controls", [](InventoryWorld &w, Extras &) { w.grid.children = {&w.expanded}; }},
        {"no expanded controls", [](InventoryWorld &w, Extras &) { w.grid.children = {&w.collapsed}; }},
    };
    for (const NewVariant &variant : variants)
        CompareRoutes<NewPanel>(ctx, "new inventory, " + variant.name, "detached 1", Furnished(variant), WholeLife);
    const NewVariant asItIs{"", kNothing};
    CompareRoutes<NewPanel>(ctx, "new inventory, expanded", "detached 1", Furnished(asItIs),
                            [](Tested<NewPanel> &panel, InventoryWorld &world) {
        panel->mExpanded = 1;
        WholeLife(panel, world);
    });
    CompareRoutes<NewPanel>(ctx, "new inventory, locked", "detached 1", Furnished(asItIs),
                            [](Tested<NewPanel> &panel, InventoryWorld &world) {
        panel.Call<void>(47, 0u);
        WholeLife(panel, world);
    });
    CompareRoutes<NewPanel>(ctx, "new inventory without a window", "open 1", Furnished(asItIs),
                            [](Tested<NewPanel> &panel, InventoryWorld &world) {
        panel.Call<void>(57);
        SetOpen(panel, true, kSimId);
        panel.CallFace<void>(kCatalogFace, 6, 0);
        SelectCell(panel, world, 0);
        SetOpen(panel, false, kSimId);
        Log("attached " + N(panel.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
    });
    CompareRoutes<NewPanel>(ctx, "new inventory attached again", "open 1", Furnished(asItIs),
                            [](Tested<NewPanel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        DetachGrid(panel, world);
        SetOpen(panel, false, 0); // no manager any more
        SetOpen(panel, true, kSimId);
        AttachGrid(panel, world);
        SetOpen(panel, false, 0);
        SetOpen(panel, true, kSimId);
        DetachGrid(panel, world);
    });
}

DIFF_TEST(TSWinProcInventoryNew_SelectItem, 0x670201)
{
    InventoryStands stands;
    const NewVariant asItIs{"", kNothing};
    CompareRoutes<NewPanel>(ctx, "SelectItem", "selected 1", Furnished(asItIs), [](Tested<NewPanel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        for (int32_t item : {1, 0, 4, 99, -1, 2, -7}) {
            Log("-- item " + N(item));
            panel.CallFace<void>(kCatalogFace, 6, item);
            LogPanel(panel);
        }
        SelectCell(panel, world, 1);
        SelectCell(panel, world, 1, 2); // with Ctrl held it lets go of the item
        // The grid counts more visible cells than it has: the callout has nothing to stand beside.
        panel->mVisibleCellCount = 5;
        for (uint32_t item : {3u, 2u}) SelectCell(panel, world, item);
        DetachGrid(panel, world);
        SelectCell(panel, world, 1); // no window
    });
    // A derived class may say of each item whether it is locked and whether it can be used.
    CompareRoutes<NewPanel>(ctx, "locked and usable items", "selected 0", Furnished(asItIs),
                            [](Tested<NewPanel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        for (int state = 0; state < 4; ++state) {
            PatchedTable<59> derived(panel.get());
            derived.Set(53, (state & 1) ? &AnswerForItem<true> : &AnswerForItem<false>);
            derived.Set(54, (state & 2) ? &AnswerForItem<true> : &AnswerForItem<false>);
            SelectCell(panel, world, 1);
            SetTaken(panel, 200, true);
            SetTaken(panel, 200, false);
        }
        DetachGrid(panel, world);
    });
    // SelectItem selects one item only, also where several can be.
    CompareRoutes<NewPanel>(ctx, "one of several", "selected 1", Furnished(asItIs), [](Tested<NewPanel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        panel->SetSelectionMode(3);
        SelectCell(panel, world, 0);
        SelectCell(panel, world, 2, 2);
        panel.CallFace<void>(kCatalogFace, 6, 1);
        LogPanel(panel);
        DetachGrid(panel, world);
    });
    // The callouts show and let the player pick from a stack.
    CompareRoutes<NewPanel>(ctx, "the callouts", "stackPopup.SetVisible", Furnished(asItIs),
                            [](Tested<NewPanel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        SelectCell(panel, world, 2);
        panel->mPopup->GetPopup()->Show();
        SelectCell(panel, world, 0);
        panel->mStackPopup->GetPopup()->Show();
        WindowMessage message = Message(cTSWinProcGrid::kMsgSelectionChanged, 0);
        panel->mStackPopup->DoWinProcMessage(gExtras->callout.window.As<ifaces::cIGZWin>(), &message);
        LogPanel(panel);
        // The object picked is used, and the item before it is shown.
        SetTaken(panel, 101, true);
        SetTaken(panel, 101, false);
        SetOpen(panel, false, 0);
        SetOpen(panel, true, kSimId);
        DetachGrid(panel, world);
    });
    // What is selected is scrolled to.
    const NewVariant oneCell{"", [](InventoryWorld &w, Extras &) { w.cellCount = 1; }};
    CompareRoutes<NewPanel>(ctx, "one cell", "page 2", Furnished(oneCell), [](Tested<NewPanel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        for (int32_t item : {2, 0, 1}) {
            panel.CallFace<void>(kCatalogFace, 6, item);
            LogPanel(panel);
        }
        SelectCell(panel, world, 2);
        panel->ScrollToIndex(0);
        SetTaken(panel, 200, true);
        DetachGrid(panel, world);
    });
    // A stack needs only its own callout.
    CompareRoutes<NewPanel>(ctx, "without the callout of single items", "callout 0", Furnished(asItIs),
                            [](Tested<NewPanel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        SelectCell(panel, world, 0);
        panel->mPopup = nullptr;
        world.scriptsReport = false; // it can't be loaded again
        SelectCell(panel, world, 0);
        Log("callout " + N(panel->mPopup.Get() != nullptr));
        world.scriptsReport = true;
        DetachGrid(panel, world);
    });
    // The object of the item is gone, or lost its kind.
    CompareRoutes<NewPanel>(ctx, "items without objects", "selected 0", Furnished(asItIs),
                            [](Tested<NewPanel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        world.ObjectWithId(101).info = nullptr;
        SelectCell(panel, world, 0);
        world.records.clear();
        panel->mManager->Reset();
        for (uint32_t item : {1u, 0u}) SelectCell(panel, world, item);
        DetachGrid(panel, world);
    });
}

DIFF_TEST(TSWinProcInventoryNew_Return, 0x6688b7) // and 0x66ab33
{
    InventoryStands stands;
    const NewVariant variants[] = {
        {"as it is", kNothing},
        {"no records", [](InventoryWorld &, Extras &e) { e.newRecord = 0; }},
        {"a full inventory", [](InventoryWorld &w, Extras &) { w.items.isFull = true; }},
        {"an empty inventory", [](InventoryWorld &w, Extras &) { w.TakeEverythingOut(); }},
        {"a negative id", [](InventoryWorld &w, Extras &e) {
             w.ObjectWithId(101).id = 0xff00;
             e.records[0x2001] = 0xff00;
             w.byId[-0x100] = w.byId[101];
         }},
    };
    for (const NewVariant &variant : variants) {
        CompareRoutes<NewPanel>(ctx, "return, " + variant.name, "-- return", Furnished(variant),
                                [](Tested<NewPanel> &panel, InventoryWorld &world) {
            Item &visitor = world.AddObject("visitor", 0x8001, &world.Kind(kLampGuid));
            AttachGrid(panel, world);
            SetOpen(panel, true, kSimId);
            const uint16_t lamp = gExtras->records.at(0x2001);
            for (uint16_t id : {visitor.id, lamp, uint16_t{999}}) Return(panel, id);
            SelectCell(panel, world, 0);
            if (panel->mPopup) {
                for (uint16_t id : {lamp, visitor.id}) SetTaken(panel, id, true);
                for (uint16_t id : {lamp, visitor.id}) Return(panel, id);
                world.TakeEverythingOut();
                SetTaken(panel, visitor.id, true); // its token is gone
            }
            DetachGrid(panel, world);
        });
    }
    // Whatever is taken last tells the panel that nothing is left, and the first one back that there is something again.
    const NewVariant alone{"", [](InventoryWorld &w, Extras &) { w.items.list.resize(1); }};
    CompareRoutes<NewPanel>(ctx, "take the last", "posted 0xac76f625 0", Furnished(alone),
                            [](Tested<NewPanel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        SelectCell(panel, world, 0);
        SetTaken(panel, 101, true);
        gExtras->items.GetTokenAt(0)->SetFlags(Cart::kTokenTaken); // it shows again whatever it did before
        SetTaken(panel, 101, false);
        world.grid.parent = nullptr;
        panel->mGroups.Clear(); // so that nobody is told of a selection
        world.byId[102] = nullptr;
        SetTaken(panel, 101, false);
        DetachGrid(panel, world);
    });
    CompareRoutes<NewPanel>(ctx, "take without a window", "tokens", Furnished({"", kNothing}),
                            [](Tested<NewPanel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        SelectCell(panel, world, 1);
        panel.CallFace<void>(kCatalogFace, 6, -1); // nothing is selected
        const cRZAutoRefCount<ifaces::cIGZWin> window(panel->mWindow.Get());
        panel->mWindow = nullptr;
        for (bool taken : {true, false}) SetTaken(panel, 200, taken);
        panel->mWindow = window.Get();
        DetachGrid(panel, world);
    });
}

DIFF_TEST(TSWinProcInventoryNew_Cells, 0x66e1d3)
{
    InventoryStands stands;
    CompareRoutes<NewPanel>(ctx, "cells of other kinds", "filled 1", Furnished({"", kNothing}),
                            [](Tested<NewPanel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        Obj procedure("procedure");
        NewPanel::GridCell empty, other, first = panel->mCells[0];
        other.mWinProc = procedure.As<cIGZWinProc>();
        for (NewPanel::GridCell *cell : {&empty, &other, &first}) {
            for (uint32_t item : {0u, 1u, 4u, 0xffffffffu}) Log("filled " + N(panel.Call<bool>(27, cell, item)));
        }
        panel->mGroups.At(1).mTokens.clear();
        Log("filled " + N(panel.Call<bool>(27, &first, 1u))); // an empty stack
        world.records.clear();
        panel->mManager->Reset();
        Log("filled " + N(panel.Call<bool>(27, &first, 2u))); // no object
        DetachGrid(panel, world);
    });
}
