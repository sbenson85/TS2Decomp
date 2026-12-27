// Differential tests for cTSWinProcShoppingCart (0x1c0 bytes, vtable 0xde7240, +8 0xde736c, +0xc 0xde7380, +0x160
// 0xde7394), the rewards panel's grid of what a sim has put into the shopping cart (docs/subsystems/ui-game.md, "The
// stacked inventory and the shopping cart"). tests/ui_inventory_panel.cpp says how the logs compare and what stands in for
// the grid's larger bodies.
//
// Narrowings:
//   - 0x66a2a6, 0x66a259: undo and redo are never asked for in a grid without a window (the panel's buttons ask for them):
//     putting an item back or taking the last one out, both reach 0x66a81e, where 0x66a996 reads the window through null.
#include "ui_inventory_new_shopping_cart_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcShoppingCart+0", Cart::kOriginalVTable, &Cart::OwnVTable},
    {"cTSWinProcShoppingCart+8", Cart::kOriginalGridVTable, &Cart::OwnGridVTable},
    {"cTSWinProcShoppingCart+12", Cart::kOriginalMsgTargetVTable, &Cart::OwnMsgTargetVTable},
    {"cTSWinProcShoppingCart+352", Cart::kOriginalCatalogVTable, &Cart::OwnCatalogVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kCatalogFace = 0x160;
constexpr int16_t kSimId = InventoryWorld::kSimId;
constexpr uint16_t kShown = Cart::kTokenShown | Cart::kTokenInCart;

const auto kNothing = [](InventoryWorld &, Extras &) {};

// Three things of the sim in the lot's inventory, among tokens that are somebody else's, hidden, out, or no cart's.
Tweak Furnished(const NewVariant &variant)
{
    return [variant](InventoryWorld &world) {
        Extras &extras = Extend(world);
        world.AddKind(kLampGuid, "lampKind", 0x51);
        world.AddKind(kChairGuid, "chairKind", 0x52);
        Item &lamp = world.AddObject("lamp", 101, &world.Kind(kLampGuid));
        world.AddObject("table", 102, &world.Kind(kChairGuid));
        lamp.price = 70;
        world.sim.records[0x3001] = 101;
        world.sim.records[0x3002] = 102;
        const std::vector<int16_t> ofSim = {7, 11, 12, 13, 14, 15, 16, 17};
        extras.AddToCart(kLampGuid, kShown, 0x3001, ofSim);
        extras.AddToCart(kLampGuid, kShown, 0x3009, {8, 1}); // another sim's
        extras.AddToCart(kLampGuid, Cart::kTokenShown, 0x3009, ofSim);
        extras.AddToCart(kLampGuid, Cart::kTokenInCart, 0x3009, ofSim);
        extras.AddToCart(kLampGuid, kShown | Cart::kTokenHidden, 0x3009, ofSim);
        extras.AddToCart(kLampGuid, kShown | Cart::kTokenTaken, 0x3009, ofSim);
        extras.AddToCart(kLampGuid, kShown, 0x3009, {}); // nobody's
        {
            difftest::NotCounted quiet;
            extras.lotTokens.list.emplace_back(nullptr);
        }
        extras.AddToCart(kChairGuid, kShown, 0x3002, {7});
        extras.AddToCart(kChairGuid, kShown | 0x10, 0, {7, 5}); // without records
        variant.tweak(world, extras);
    };
}

// ---- what the cart shows ---------------------------------------------------------------------------------------------

void LogItems(const char *name, const Cart::TokenList &tokens, const Cart::ObjectList &objects)
{
    std::string line = name;
    for (size_t i = 0; i < tokens.size() || i < objects.size(); ++i)
        line += " " + (i < tokens.size() ? TokenText(tokens[i].Get()) : "end") + "=" +
                (i < objects.size() ? NameOf(U(objects[i].Get())) : "end");
    Log(line);
}
void LogCart(Tested<Cart> &cart)
{
    std::string line = "open " + N(cart->mOpen) + ", person " + N(cart.Call<int16_t>(49)) + ", " +
                       Count(cart.Call<uint32_t>(25)) + " items, selected";
    for (uint32_t id : cart->mSelectedIds) line += " " + Count(id);
    line += ", history";
    for (int32_t id : cart->mHistory) line += " " + N(id);
    Log(line + " at " + N(cart->mHistoryPosition) + ", undo " + N(cart.Call<bool>(71)) + ", redo " + N(cart.Call<bool>(72)));
    LogItems("items", cart->mTokens, cart->mObjects);
    LogItems("taken", cart->mTakenTokens, cart->mTakenObjects);
}
void AttachGrid(Tested<Cart> &cart, InventoryWorld &world)
{
    WindowMessage message{};
    Log("attached " + N(cart.Call<bool>(6, &world.grid, &message)));
}
void DetachGrid(Tested<Cart> &cart, InventoryWorld &world)
{
    WindowMessage message{};
    Log("detached " + N(cart.Call<bool>(7, &world.grid, &message)));
    LogCart(cart);
}
void SetOpen(Tested<Cart> &cart, bool open, int16_t person)
{
    Log(open ? "-- open" : "-- close");
    cart.Call<void>(58, Low8(open), Low16(static_cast<uint16_t>(person)));
    LogCart(cart);
}
void SelectCell(Tested<Cart> &cart, InventoryWorld &world, uint32_t item)
{
    Log("-- select " + Count(item));
    const WindowMessage message = Message(cTSWinProcGrid::kMsgItemSelected, item);
    Log("selected " + N(cart.Call<bool>(40, &world.grid, &message)));
    LogCart(cart);
}
void GridCommand(Tested<Cart> &cart, InventoryWorld &world, uint32_t button)
{
    Log("-- command " + X(button));
    const WindowMessage message = Message(WindowMessage::kCommand, cTSWinProcGrid::kCommandGrid, button);
    Log("done " + N(cart.Call<bool>(39, &world.grid, &message)));
    LogCart(cart);
}
void TakeOut(Tested<Cart> &cart, InventoryWorld &world, uint32_t item)
{
    SelectCell(cart, world, item);
    GridCommand(cart, world, Cart::kUseButton);
}
void Undo(Tested<Cart> &cart)
{
    Log("-- undo");
    cart.Call<void>(69);
    LogCart(cart);
}
void Redo(Tested<Cart> &cart)
{
    Log("-- redo");
    cart.Call<void>(70);
    LogCart(cart);
}

// The cart from its window's start to its end: items taken out, put back and taken out again.
void WholeLife(Tested<Cart> &cart, InventoryWorld &world)
{
    AttachGrid(cart, world);
    LogCart(cart);
    SetOpen(cart, true, kSimId);
    Undo(cart);
    Redo(cart);
    GridCommand(cart, world, Cart::kUseButton); // nothing is selected
    GridCommand(cart, world, 0x1004);
    TakeOut(cart, world, 1);
    TakeOut(cart, world, 0);
    Undo(cart);
    Undo(cart);
    Undo(cart); // there are no more
    Redo(cart);
    TakeOut(cart, world, 0); // what was undone can't be done again
    Redo(cart);
    Undo(cart);
    Redo(cart);
    Redo(cart); // nor more than was undone
    TakeOut(cart, world, 0);
    LogTokens(gExtras->lotItems);
    SetOpen(cart, false, 5);
    LogTokens(gExtras->lotItems);
    SetOpen(cart, true, kSimId);
    TakeOut(cart, world, 0);
    cart.Call<void>(61); // listed anew
    LogCart(cart);
    TakeOut(cart, world, 0);
    cart.Call<void>(63); // reset
    LogCart(cart);
    DetachGrid(cart, world);
    LogTokens(gExtras->lotItems);
}

} // namespace

DIFF_TEST(TSWinProcShoppingCart_Lifetime, 0x667c4e) // and 0x668279, 0x668411, 0x66b7e5
{
    InventoryStands stands;
    CheckInterfaces<Cart>(ctx, "ShoppingCart",
                          {Cart::kIID, Panel::kIID, cITSWinProcRewardsCatalog::kIID, cITSWinProcGrid::kIID, NewPanel::kIID});
    const auto fill = [](Cart &cart, World &world) {
        Fill(world, cart.mWindow, "window");
        Fill(world, cart.mPopup, "popup");
        cart.mObjects.emplace_back();
        Fill(world, cart.mObjects.back(), "object");
        cart.mHistory.assign(3, 7);
    };
    CheckDeleting<Cart>(ctx, "ShoppingCart", fill);
    CheckLifetime<Cart>(ctx, "ShoppingCart", fill, [](const Cart &cart) {
        Log("flags " + X(cart.mFlags) + ", panel " + X(U(cart.mPanel)) + ", " + Count(cart.mObjects.size()) + " items, history " +
            Count(cart.mHistory.size()) + " at " + N(cart.mHistoryPosition));
    }, 0x5678);
}

// Every slot of the class, called directly or by the others: OnGridCommand 0x66f911, GetInventory 0x669dfb,
// LoadItemObject 0x669325, UpdateButtons 0x66eb27, LoadItems 0x66a5e7, DeleteItemObject 0x668c84, ResetItems 0x6690f3, Open
// 0x66af97, Close 0x66ae93, ClearTakenItems 0x668db0, Undo 0x66a2a6, Redo 0x66a259, CanUndo 0x668aa7, CanRedo 0x668a84,
// LoadPersonItems 0x66c4ad, and GetSelectedObject 0x66a23b inside the first.
DIFF_TEST(TSWinProcShoppingCart_WholeLife, 0x66f911)
{
    InventoryStands stands;
    const NewVariant variants[] = {
        {"as it is", kNothing},
        {"nothing in it", [](InventoryWorld &, Extras &e) { e.lotTokens.list.clear(); }},
        {"one cell", [](InventoryWorld &w, Extras &) { w.cellCount = 1; }},
        {"trees of both kinds", [](InventoryWorld &w, Extras &) { Extras::GiveTrees(w.ObjectWithId(101), kRemovedTree, kDeleteTree); }},
        {"only the tree for removal", [](InventoryWorld &w, Extras &) {
             for (int32_t id : {101, 102}) Extras::GiveTrees(w.ObjectWithId(id), kRemovedTree, 0);
         }},
        {"in the world", [](InventoryWorld &w, Extras &) {
             Extras::GiveTrees(w.ObjectWithId(102), kRemovedTree, kDeleteTree);
             w.ObjectWithId(102).available = true;
         }},
        {"no simulation", [](InventoryWorld &w, Extras &) { w.cells.Set(0x10cc290, nullptr); }},
        {"a negative id", [](InventoryWorld &w, Extras &) {
             w.ObjectWithId(102).id = 0xff00;
             w.sim.records[0x3002] = 0xff00;
             w.byId[-0x100] = w.byId[102];
         }},
        {"the button in both halves", [](InventoryWorld &w, Extras &) { w.expandedButton.window.id = 0x100a; }},
        {"enabled buttons", [](InventoryWorld &w, Extras &) { w.useButton.window.flags = w.expandedButton.window.flags = 2; }},
        {"no collapsed controls", [](InventoryWorld &w, Extras &) { w.grid.children = {&w.expanded}; }},
        {"no expanded controls", [](InventoryWorld &w, Extras &) { w.grid.children = {&w.collapsed}; }},
        {"nobody there", [](InventoryWorld &w, Extras &) { w.byId.erase(kSimId); }},
        {"another lot", [](InventoryWorld &, Extras &e) { e.lotNumber = 0x32; }},
        {"no bridge", [](InventoryWorld &w, Extras &) { w.bridgeObj = nullptr; }},
    };
    for (const NewVariant &variant : variants)
        CompareRoutes<Cart>(ctx, "cart, " + variant.name, "detached 1", Furnished(variant), WholeLife);
    CompareRoutes<Cart>(ctx, "a cart without a window", "open 1", Furnished({"", kNothing}),
                        [](Tested<Cart> &cart, InventoryWorld &world) {
        cart.Call<void>(57);
        SetOpen(cart, true, kSimId);
        cart.Call<void>(61);
        LogCart(cart);
        cart.CallFace<void>(kCatalogFace, 6, 0);
        GridCommand(cart, world, Cart::kUseButton);
        SetOpen(cart, false, kSimId);
    });
}

DIFF_TEST(TSWinProcShoppingCart_Items, 0x66c4ad) // and 0x669dfb, 0x669325, 0x66a2f7, 0x668c84, 0x668db0
{
    InventoryStands stands;
    const NewVariant variants[] = {
        {"as it is", kNothing},
        {"nothing in it", [](InventoryWorld &, Extras &e) { e.lotTokens.list.clear(); }},
        {"another sim", [](InventoryWorld &w, Extras &) { w.sim.row = 8; }},
        {"a sim of a high row", [](InventoryWorld &w, Extras &e) {
             w.sim.row = 0xfff0;
             e.AddToCart(kLampGuid, kShown, 0x3001, {-16});
         }},
        {"nobody there", [](InventoryWorld &w, Extras &) { w.byId.erase(kSimId); }},
        {"no person", [](InventoryWorld &w, Extras &) { w.sim.faces.clear(); }},
        {"no bridge", [](InventoryWorld &w, Extras &) { w.bridgeObj = nullptr; }},
        {"no game state", [](InventoryWorld &, Extras &e) { e.controllerObj = nullptr; }},
        {"no neighbourhood", [](InventoryWorld &w, Extras &) { w.neighborhoodObj = nullptr; }},
        {"another lot", [](InventoryWorld &, Extras &e) { e.lotNumber = 0x32; }},
    };
    for (const NewVariant &variant : variants) {
        CompareRoutes<Cart>(ctx, "the cart's items, " + variant.name, "cart of 40", Furnished(variant),
                            [](Tested<Cart> &cart, InventoryWorld &world) {
            const auto inventory = [&] {
                cITSInventory *const lot = cart.Call<cITSInventory *>(52);
                return std::string(!lot ? "none" : lot == &gExtras->lotItems ? "the lot's" : "another");
            };
            Log("inventory: " + inventory());
            world.byId[-3] = &world.otherSim;
            for (int16_t id : {kSimId, int16_t{41}, int16_t{-3}}) {
                Log("cart of " + N(id) + ": empty " + N(cart.Call<bool>(68, Low16(static_cast<uint16_t>(id)))));
                Log("any " + N(cart.Call<bool>(73, Low16(static_cast<uint16_t>(id)), Low8(true))));
                LogCart(cart);
                Log("listed " + N(cart.Call<bool>(73, Low16(static_cast<uint16_t>(id)), Low8(false))));
                LogCart(cart);
            }
            for (uint32_t item : {0u, 1u})
                Log("locked " + N(cart.Call<bool>(53, item)) + ", usable " + N(cart.Call<bool>(54, item)));
            cart.Call<void>(55);
            cart.Call<void>(59, 101u);
            Log("object " + X(cart.Call<uint32_t>(56, &world.sim.person, 0x3001u) & 0xffff));
            Log("object " + X(cart.Call<uint32_t>(56, static_cast<void *>(nullptr), 0x3001u) & 0xffff));
        });
    }
    CompareRoutes<Cart>(ctx, "no globals", "inventory 0", Furnished({"", kNothing}), [](Tested<Cart> &cart, InventoryWorld &world) {
        world.cells.Set(0x10cc288, nullptr);
        Log("inventory " + N(cart.Call<cITSInventory *>(52) != nullptr));
        Log("empty " + N(cart.Call<bool>(68, Low16(kSimId))));
        world.cells.Set(0x10cc288, &world.globals);
    });
    // An item's object is told of its removal only when its token says that it is out.
    CompareRoutes<Cart>(ctx, "DeleteItemObject", ".CallTree", Furnished({"", kNothing}), [](Tested<Cart> &cart, InventoryWorld &world) {
        cart.Call<void>(50, Low16(kSimId));
        for (uint16_t removed : {kRemovedTree, uint16_t{0}}) {
            for (uint16_t deleted : {kDeleteTree, uint16_t{0}}) {
                Item &lamp = world.ObjectWithId(101);
                Extras::GiveTrees(lamp, removed, deleted);
                for (size_t token : {size_t{0}, size_t{5}, size_t{8}}) {
                    Log("-- token " + Count(token));
                    cart.Call<void>(62, &lamp, gExtras->lotTokens.list[token].Get());
                }
                cart.Call<void>(62, &lamp, static_cast<void *>(nullptr));
                cart.Call<void>(62, static_cast<void *>(nullptr), gExtras->lotTokens.list[5].Get());
            }
        }
    });
    // Taken items without an object, with an object without a kind, and without a token are only forgotten.
    CompareRoutes<Cart>(ctx, "ClearTakenItems", "DeleteObjectDeferred(101", Furnished({"", kNothing}),
                        [](Tested<Cart> &cart, InventoryWorld &world) {
        Item &lamp = world.ObjectWithId(101), &table = world.ObjectWithId(102);
        table.info = nullptr;
        cITSInventoryToken *const token = gExtras->lotTokens.list[5].Get();
        cITSObject *const objects[] = {lamp.As<cITSObject>(), nullptr, table.As<cITSObject>(), lamp.As<cITSObject>()};
        cITSInventoryToken *const tokens[] = {token, token, token, nullptr};
        for (int i = 0; i < 4; ++i) {
            cart->mTakenObjects.emplace_back(objects[i]);
            cart->mTakenTokens.emplace_back(tokens[i]);
        }
        cart.Call<void>(67);
        LogCart(cart);
    });
}

DIFF_TEST(TSWinProcShoppingCart_History, 0x66a2a6) // and 0x66a259, 0x668aa7, 0x668a84
{
    InventoryStands stands;
    CompareRoutes<Cart>(ctx, "history", "history 101 102 200 at 1", Furnished({"", kNothing}),
                        [](Tested<Cart> &cart, InventoryWorld &world) {
        AttachGrid(cart, world);
        for (int32_t size : {0, 1, 3}) {
            for (int32_t position = -1; position <= size; ++position) {
                for (bool redo : {false, true}) {
                    const int32_t ids[] = {101, 102, 200};
                    cart->mHistory.assign(ids, ids + size);
                    cart->mHistoryPosition = position;
                    LogCart(cart);
                    redo ? Redo(cart) : Undo(cart);
                }
            }
        }
        DetachGrid(cart, world);
    });
    CompareRoutes<Cart>(ctx, "all undone, then another taken", "history 101 at -1", Furnished({"", kNothing}),
                        [](Tested<Cart> &cart, InventoryWorld &world) {
        for (int32_t id : {101, 102}) {
            Item &item = world.ObjectWithId(id);
            Extras::GiveTrees(item, kRemovedTree, 0);
            item.treeSim.On<15, 8>([&cart, &item](const uint32_t *) {
                Log(item.name + " is told, " + Count(cart->mTokens.size()) + " listed");
                return 1u;
            });
        }
        AttachGrid(cart, world);
        cart->mHistory.assign(2, 101); // opening the cart forgets it
        cart->mHistoryPosition = 1;
        SetOpen(cart, true, kSimId);
        TakeOut(cart, world, 1);
        Undo(cart);
        TakeOut(cart, world, 0);
        Undo(cart);
        TakeOut(cart, world, 1);
        cart.Call<void>(61); // the items' objects go before those of the items taken out
        LogCart(cart);
        DetachGrid(cart, world);
    });
}
