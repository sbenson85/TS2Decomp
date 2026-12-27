// Differential tests for what stands behind the rewards panel's newer grids (docs/subsystems/ui-game.md, "The stacked
// inventory and the shopping cart"):
//   - cTSInventoryManager (0x18 bytes, vtable 0xdd878c): the objects of an inventory's tokens
//   - InventoryGroup and InventoryGroups (0x10 bytes each): the tokens of one kind on one stack
//   - ObjectOf (0x54aab0)
// tests/ui_inventory_new_shopping_cart_grid.cpp has the thumbnails, the small grid and the callout,
// tests/ui_inventory_new_shopping_cart_panel.cpp and _cart.cpp the panel's two grids.
//
// Narrowings:
//   - 0x5b4100: a manager never loses its inventory while it holds objects that have a delete tree: 0x5b429b asks the
//     inventory for its owner through null.
//   - 0x5b3f50: an object without a kind is never put into an inventory: 0x5b401a uses the kind through null.
#include "ui_inventory_new_shopping_cart_fx.h"
#include "vt_pairs.h"

#include "ts/ObjectQueries.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSInventoryManager+0", Manager::kOriginalVTable, &Manager::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kResetAtEnd = 1, kKeepAtEnd = 0x100; // the constructor's bool is its argument's low byte

// ---- what the managers do --------------------------------------------------------------------------------------------

void SetInventory(Tested<Manager> &manager, cITSInventory *inventory)
{
    manager.Member(0x4043a0, &Manager::SetInventory, inventory);
}
void Load(Tested<Manager> &manager, int token)
{
    Log("-- load " + N(token));
    Log("object " + NameOf(U(manager.Member(0x5b3d40, &Manager::LoadObject, static_cast<int16_t>(token)))));
    LogManager(manager.get());
}
void Store(Tested<Manager> &manager, int16_t objectId)
{
    Log("-- store " + N(objectId));
    Log("token " + N(manager.Member(0x5b3b10, &Manager::ReturnObject, objectId)));
    LogManager(manager.get());
    LogTokens(gExtras->items);
}
void Find(Tested<Manager> &manager, int objectId)
{
    Log("token of " + N(objectId) + ": " + N(manager.Member(0x5b4370, &Manager::FindToken, static_cast<int16_t>(objectId))));
}
void Reset(Tested<Manager> &manager)
{
    Log("-- reset");
    manager.Member(0x5b3cb0, &Manager::Reset);
    LogManager(manager.get());
}

} // namespace

// ---- cTSInventoryManager ---------------------------------------------------------------------------------------------

DIFF_TEST(TSInventoryManager_Lifetime, 0x5b3970) // and 0x5b3a00
{
    InventoryStands stands;
    const auto objectWithoutKind = [](World &world, const char *name) -> Obj & { return world.Make<Item>(name, 9, nullptr); };
    for (uint32_t resets : {kResetAtEnd, kKeepAtEnd}) {
        const std::string name = resets == kResetAtEnd ? "a manager that resets" : "a manager that keeps";
        const auto fill = [&](Manager &manager, World &world) {
            auto &inventoryWorld = static_cast<InventoryWorld &>(world);
            Extras &extras = Extend(inventoryWorld);
            manager.mInventory = &extras.items;
            difftest::NotCounted quiet;
            for (int token : {4, -2, 1})
                manager.mObjects[static_cast<int16_t>(token)] = objectWithoutKind(world, ("object" + N(token)).c_str()).As<cITSObject>();
            manager.mObjects[7] = nullptr;
        };
        CompareRoutes<Manager>(ctx, name, "manager without inventory", kAsItIs, [&](Tested<Manager> &manager, InventoryWorld &world) {
            LogManager(manager.get());
            Log("references " + Count(manager.Call<uint32_t>(1)) + ", resets " + N(manager->mPurgesTokens));
            void *out = nullptr;
            for (uint32_t iid : {1u, 0x999u}) Log("known " + N(manager.Call<bool>(0, iid, &out)) + N(out == manager.get()));
            Extras &extras = Extend(world);
            SetInventory(manager, &extras.items);
            LogTokens(extras.items);
            SetInventory(manager, nullptr);
            LogTokens(extras.items);
            SetInventory(manager, &extras.items);
        }, resets);
        // Slot 3 deletes: it frees the block for an odd flag only.
        for (uint32_t flags : {0u, 1u, 2u, 3u}) {
            std::vector<std::string> original;
            for (Route route : kRoutes) {
                InventoryWorld world(ctx);
                gLog.clear();
                HookedTables tables;
                void *const memory = ::operator new(Manager::kSize);
                std::memset(memory, 0, Manager::kSize);
                Make<Manager>(ctx, route == Route::kOriginal, memory, resets);
                if (route == Route::kHooked) tables.PutInto(FactsFor<Manager>(), static_cast<uint8_t *>(memory));
                fill(*static_cast<Manager *>(memory), world);
                bool freed;
                void *result;
                {
                    difftest::FreeRecorder frees;
                    gLogReleases = true;
                    result = CallSlot<void *>(memory, 3, flags);
                    gLogReleases = false;
                    frees.Stop();
                    freed = frees.Freed(memory);
                }
                Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
                if (!freed) ::operator delete(memory);
                LogTokens(gExtras->items);
                world.LogReferences();
                if (route == Route::kOriginal) {
                    original = gLog;
                } else {
                    SameLogs(ctx, name + ", deleted (" + RouteName(route) + ")", original, gLog);
                }
            }
        }
    }
}

// Every token's object made once, found by its id, put back and forgotten.
DIFF_TEST(TSInventoryManager_Objects, 0x5b3d40) // and 0x5b3cb0, 0x5b3b10, 0x5b3f50, 0x5b4100, 0x5b4370
{
    InventoryStands stands;
    using Tweaked = std::function<void(InventoryWorld &, Extras &)>;
    const auto ofLamp = [](std::function<void(Item &)> tweak) -> Tweaked {
        return [tweak](InventoryWorld &w, Extras &) { tweak(w.ObjectWithId(101)); };
    };
    const auto ofChair = [](std::function<void(Selector &)> tweak) -> Tweaked {
        return [tweak](InventoryWorld &w, Extras &) { tweak(w.Kind(kChairGuid)); };
    };
    std::vector<NewVariant> variants = {
        {"as it is", [](InventoryWorld &, Extras &) {}},
        {"no records", [](InventoryWorld &, Extras &e) { e.records.clear(); }},
        {"no objects", [](InventoryWorld &w, Extras &) { w.byId.clear(); }},
        {"a negative id", [](InventoryWorld &w, Extras &e) {
             w.ObjectWithId(101).id = 0xff00;
             e.records[0x2001] = 0xff00;
             w.byId[-0x100] = w.byId[101];
         }},
        {"no kinds", [](InventoryWorld &w, Extras &) { w.records.clear(); }},
        {"no master", ofChair([](Selector &kind) { kind.master = nullptr; })},
        {"no definition", ofChair([](Selector &kind) { kind.definitionObj = nullptr; })},
        {"another master", [](InventoryWorld &w, Extras &) { w.Kind(kChairGuid).master = &w.Kind(kLampGuid); }},
        {"in the world", ofLamp([](Item &lamp) { lamp.available = true; })},
        {"a delete tree", ofLamp([](Item &lamp) { Extras::GiveTrees(lamp, 0, kDeleteTree); })},
        {"a family's inventory", [](InventoryWorld &w, Extras &e) {
             e.items.SetOwner(2, 0x55);
             Extras::GiveTrees(w.ObjectWithId(101), 0, kDeleteTree);
         }},
        {"another sim", [](InventoryWorld &w, Extras &e) {
             e.items.SetOwner(3, 0xfff1);
             e.items.SetOwnerGroup(0x1234);
             Extras::GiveTrees(w.ObjectWithId(101), 0, kDeleteTree);
         }},
        {"no simulation", [](InventoryWorld &w, Extras &) { w.cells.Set(0x10cc290, nullptr); }},
        {"nothing can be stored", [](InventoryWorld &, Extras &e) { e.newRecord = 0; }},
        {"a full inventory", [](InventoryWorld &w, Extras &) { w.items.isFull = true; }},
    };
    for (int32_t type : {2, 0x10, 0x11, 1, 0xf, 0x12})
        variants.push_back({"type " + N(type), ofChair([type](Selector &kind) { kind.definition.fields[9] = type; })});
    for (const NewVariant &variant : variants) {
        const Tweak build = [&variant](InventoryWorld &world) {
            world.Furnish();
            Extras &extras = Extend(world);
            extras.records[0x2001] = 101;
            world.AddObject("first", 1, &world.Kind(kLampGuid)); // never an answer for "none"
            world.AddObject("visitor", 0x8001, &world.Kind(kLampGuid));
            world.byId[-0x7fff] = world.byId[static_cast<int16_t>(0x8001)];
            variant.tweak(world, extras);
        };
        CompareRoutes<Manager>(ctx, "a manager, " + variant.name, "-- load 0", build,
                               [](Tested<Manager> &manager, InventoryWorld &) {
            IndexedInventory &items = gExtras->items;
            Load(manager, 0); // no inventory
            Store(manager, 101);
            Reset(manager);
            SetInventory(manager, &items);
            for (int token : {0, 0, 5, 5, 4, 100, -1, 8}) Load(manager, token);
            for (int id : {101, 200, 999, 0}) Find(manager, id);
            // The lamp went out into the world, and comes back.
            if (cITSInventoryToken *const lamp = items.GetTokenAt(0)) lamp->SetFlags(0xf0f4);
            Store(manager, 101);
            Store(manager, -0x7fff); // a stranger
            Store(manager, -0x7fff);
            Store(manager, 999); // nobody
            Find(manager, -0x7fff);
            Load(manager, items.TokenCount() - 1);
            if (cITSInventoryToken *const chair = items.GetTokenAt(5)) chair->AddFlags(4);
            Reset(manager);
            Find(manager, 101);
            Load(manager, 0);
            Load(manager, 9);
        }, kResetAtEnd);
    }
}

DIFF_TEST(TSInventoryManager_ReturnObject, 0x5b3b10)
{
    InventoryStands stands;
    const Tweak build = [](InventoryWorld &world) {
        world.Furnish();
        Extend(world).records[0x2001] = 101;
    };
    // The game took the token out of the inventory, or the object lost its kind.
    CompareRoutes<Manager>(ctx, "store without the token", "StoreObjectRecords", build,
                           [](Tested<Manager> &manager, InventoryWorld &world) {
        SetInventory(manager, &gExtras->items);
        Load(manager, 9);
        world.TakeEverythingOut();
        Store(manager, 101);
        Store(manager, 101); // now it has a token
        gLogReleases = true;
        manager.Member(0x5b3f50, &Manager::StoreObject, nullptr);
        SetInventory(manager, nullptr);
        manager.Member(0x5b3f50, &Manager::StoreObject, world.ObjectWithId(101).As<cITSObject>());
        gLogReleases = false;
        SetInventory(manager, &gExtras->items);
    }, kKeepAtEnd);
    CompareRoutes<Manager>(ctx, "objects of one id", "token 5", build, [](Tested<Manager> &manager, InventoryWorld &world) {
        SetInventory(manager, &gExtras->items);
        Load(manager, 0);
        Load(manager, 5); // a new chair, 200
        world.ObjectWithId(200).id = 101;
        world.ObjectWithId(101).info = nullptr; // so the lamp isn't looked at
        Store(manager, 101);
        Reset(manager); // nor deleted
    }, kKeepAtEnd);
    CompareRoutes<Manager>(ctx, "what isn't there", "token -1", build, [](Tested<Manager> &manager, InventoryWorld &world) {
        SetInventory(manager, &gExtras->items);
        Load(manager, 0);
        Obj *const lamp = world.byId[101];
        world.byId.erase(101);
        Store(manager, 101); // the object made is gone
        world.byId[101] = lamp;
        SetInventory(manager, nullptr);
        Store(manager, 101);
        SetInventory(manager, &gExtras->items);
        Obj *const objects = world.objectsObj;
        world.objectsObj = nullptr;
        Load(manager, 5);
        world.objectsObj = objects;
        world.byId[0] = lamp; // no object's id
        world.records.clear();
        Load(manager, 5);
    }, kKeepAtEnd);
}

DIFF_TEST(ObjectOf, 0x54aab0)
{
    InventoryStands stands;
    InventoryWorld world(ctx);
    world.Furnish();
    world.byId[-7] = &world.otherSim;
    const auto original = ctx.Original<cITSObject *(__cdecl *)(int32_t)>(0x54aab0);
    uint32_t found = 0;
    for (int32_t id : {101, 40, -7, 0xfff9, 0, 999}) {
        const uint32_t expected = U(original(id));
        found += expected != 0;
        Expect(ctx, expected, U(ObjectOf(id)), "object " + N(id));
    }
    Expect(ctx, 3, found, "the objects found");
}

// ---- InventoryGroup --------------------------------------------------------------------------------------------------

DIFF_TEST(InventoryGroup, 0xc25450) // and 0xc25420, 0xc25500, 0xc25520, 0xc25560, 0x667cb6, 0x6676a6, 0x784edc
{
    InventoryStands stands;
    const Tweak build = [](InventoryWorld &world) {
        world.Furnish();
        Extend(world);
    };
    CompareRoutes<InventoryGroup>(ctx, "a stack", "added 9: 1", build, [&ctx](Tested<InventoryGroup> &stack, InventoryWorld &world) {
        const auto add = [&](int32_t token) {
            Log("added " + N(token) + ": " + N(stack.Member(0xc25450, &InventoryGroup::TryAdd, token)) + " " + TextOf(*stack.get()) +
                ", last " + N(stack.route == Route::kOriginal ? ctx.Original<int32_t(__thiscall *)(void *)>(0xc25500)(stack.get())
                                                             : stack->GetLast()));
        };
        const auto remove = [&](int32_t token) {
            Log("removed " + N(token) + ": " + N(stack.Member(0xc25520, &InventoryGroup::Remove, token)) + " " +
                TextOf(*stack.get()));
        };
        IndexedInventory &items = gExtras->items;
        add(0); // no inventory
        remove(0);
        stack.Member(0xc25560, &InventoryGroup::Reset, &items);
        LogTokens(items);
        for (int32_t token : {0, 1, 0, 5, 4, 100, 9, 3, 1}) add(token);
        // A stack is copied as a new one is added to the others, and assigned to the callout.
        {
            alignas(4) uint8_t memory[2][sizeof(InventoryGroup)] = {};
            auto *const copies = reinterpret_cast<InventoryGroup *>(memory);
            if (stack.route == Route::kOriginal) {
                using Copy = void *(__thiscall *)(void *, const InventoryGroup *);
                ctx.Original<Copy>(0x6676a6)(&copies[0], stack.get());
                ctx.Original<Copy>(0x784edc)(&copies[1], stack.get());
            } else {
                ::new (&copies[0]) InventoryGroup(*stack.get());
                ::new (&copies[1]) InventoryGroup;
                copies[1] = *stack.get();
            }
            Log(TextOf(copies[0]) + TextOf(copies[1]));
            LogTokens(items);
            for (InventoryGroup &copy : {std::ref(copies[0]), std::ref(copies[1])}) End<InventoryGroup>(ctx, stack.route == Route::kOriginal, &copy);
        }
        for (int32_t token : {1, 1, 9, 100}) remove(token);
        world.TakeEverythingOut(); // the game emptied the inventory
        add(0);
        stack.Member(0xc25560, &InventoryGroup::Reset, &items);
        Log("anew " + TextOf(*stack.get()));
        for (int32_t token : {77, 78}) add(token); // the first one is not looked up
        LogTokens(items);
    });
}

DIFF_TEST(InventoryGroups, 0xc25880) // and 0xc25990, 0xc259c0, 0xc259d0, 0xc25af0, 0x667cfa
{
    InventoryStands stands;
    const Tweak build = [](InventoryWorld &world) {
        world.Furnish();
        Extend(world);
    };
    CompareRoutes<InventoryGroups>(ctx, "stacks", "added 9 to 1", build,
                                   [&ctx](Tested<InventoryGroups> &stacks, InventoryWorld &world) {
        const auto add = [&](int32_t token) {
            Log("added " + N(token) + " to " + N(stacks.Member(0xc25880, &InventoryGroups::Add, token)));
            LogStacks(*stacks.get());
        };
        const auto remove = [&](int32_t token) {
            Log("removed " + N(token) + ": " + N(stacks.Member(0xc259d0, &InventoryGroups::Remove, token)));
            LogStacks(*stacks.get());
        };
        const auto clear = [&] {
            if (stacks.route == Route::kOriginal) {
                ctx.Original<void(__thiscall *)(void *)>(0xc25990)(stacks.get());
            } else {
                stacks->Clear();
            }
            LogStacks(*stacks.get());
        };
        IndexedInventory &items = gExtras->items;
        add(0); // no inventory
        remove(0);
        stacks.Member(0xc25af0, &InventoryGroups::Reset, &items);
        LogTokens(items);
        for (int32_t token : {5, 0, 6, 1, 7, 8, 4, 9, 0, 100, -1}) add(token);
        LogTokens(items);
        for (uint32_t i = 0; i < stacks->GetCount(); ++i) {
            const InventoryGroup *const at = stacks.route == Route::kOriginal
                                                 ? ctx.Original<InventoryGroup *(__thiscall *)(void *, uint32_t)>(0xc259c0)(stacks.get(), i)
                                                 : &stacks->At(i);
            Log("stack " + Count(i) + " " + TextOf(*at) + N(at == &stacks->mGroups[i]));
        }
        for (int32_t token : {9, 6, 6, 5, 100, 4, 8, 0}) remove(token);
        LogTokens(items);
        clear();
        add(0);
        stacks.Member(0xc25af0, &InventoryGroups::Reset, nullptr);
        LogStacks(*stacks.get());
        clear();
        stacks.Member(0xc25af0, &InventoryGroups::Reset, &items);
        for (int32_t token : {0, 5}) add(token);
        world.TakeEverythingOut();
        remove(0);
        LogTokens(items);
    });
}
