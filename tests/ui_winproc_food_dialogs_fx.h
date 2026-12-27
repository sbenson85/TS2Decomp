#pragma once
// The food dialogs' world, on top of the stacked inventory's (tests/ui_inventory_new_shopping_cart_fx.h): the food a Sim
// carries, with its objects, a fridge, a juicer and plates; the lot's inventory; and the dialogs' window.
//
// tests/ui_winproc_food_dialogs.cpp and tests/ui_winproc_food_dialogs_food.cpp use it. Every scenario starts with
// Kitchen(world).
#include "ui_inventory_new_shopping_cart_fx.h"

#include "ts/FoodStorage.h"
#include "ui/FoodTokenFilters.h"
#include "ui/cTSWinProcFoodJudgingTableDialog.h"
#include "ui/cTSWinProcFridgeStorageDialog.h"
#include "ui/cTSWinProcGrabLeftoverDialog.h"
#include "ui/cTSWinProcJuicerDialog.h"
#include "ui/cTSWinProcObjectGrid.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

// The constructors of the abstract base, as the derived dialogs call it.
extern "C" const uint8_t cTSWinProcTwoGridsDialogBase_TestConstructor;
#pragma comment(linker, "/alternatename:_cTSWinProcTwoGridsDialogBase_TestConstructor=??0cTSWinProcTwoGridsDialogBase@@QAE@XZ")

namespace invfx {

using TwoGrids = cTSWinProcTwoGridsDialogBase;
using Fridge = cTSWinProcFridgeStorageDialog;
using Juicer = cTSWinProcJuicerDialog;
using Leftover = cTSWinProcGrabLeftoverDialog;
using Judging = cTSWinProcFoodJudgingTableDialog;
using ObjectGrid = cTSWinProcObjectGrid;

constexpr uint32_t kDialogFace = 0xc; // cITSObjectDialog

template <> inline const Facts &FactsFor<TwoGrids>()
{
    static const Facts facts{TwoGrids::kSize, 0x7c7dc9, 0x7c7e07, false, &cTSWinProcTwoGridsDialogBase_TestConstructor,
                             {{0, 0xe019f8, 34}, {kDialogFace, 0xe01a84, 13}}};
    return facts;
}
template <> inline const Facts &FactsFor<Fridge>()
{
    static const Facts facts{Fridge::kSize, 0x6fd6cf, 0x6fd72b, false, nullptr,
                             {{0, Fridge::kOriginalVTable, 34},
                              {kDialogFace, Fridge::kOriginalObjectDialogVTable, 13},
                              {0x2c, Fridge::kOriginalFaceVTable, 3}}};
    return facts;
}
template <> inline const Facts &FactsFor<Juicer>()
{
    static const Facts facts{Juicer::kSize, 0x700613, 0x700652, false, nullptr,
                             {{0, Juicer::kOriginalVTable, 34},
                              {kDialogFace, Juicer::kOriginalObjectDialogVTable, 13},
                              {0x2c, Juicer::kOriginalFaceVTable, 3}}};
    return facts;
}
template <> inline const Facts &FactsFor<Leftover>()
{
    static const Facts facts{Leftover::kSize, 0x700ba9, 0x700bed, false, nullptr,
                             {{0, Leftover::kOriginalVTable, 31},
                              {kDialogFace, Leftover::kOriginalObjectDialogVTable, 13},
                              {0x20, Leftover::kOriginalFaceVTable, 3}}};
    return facts;
}
template <> inline const Facts &FactsFor<Judging>()
{
    static const Facts facts{Judging::kSize, 0x714fbe, 0x715058, false, nullptr,
                             {{0, Judging::kOriginalVTable, 31},
                              {kDialogFace, Judging::kOriginalObjectDialogVTable, 13},
                              {0x20, Judging::kOriginalFaceVTable, 3}}};
    return facts;
}
template <> inline const Facts &FactsFor<ObjectGrid>()
{
    static const Facts facts{ObjectGrid::kSize, 0x7c854f, 0x7c8590, false, nullptr,
                             {{0, ObjectGrid::kOriginalVTable, 47},
                              {8, ObjectGrid::kOriginalGridVTable, 4},
                              {0xc, ObjectGrid::kOriginalMsgTargetVTable, 4}}};
    return facts;
}

// ---- the food --------------------------------------------------------------------------------------------------------

constexpr uint32_t kFruitGuid = 0x301, kFishGuid = 0x302, kEssenceGuid = 0x303, kToyGuid = 0x304, kSoupGuid = 0x305,
                   kPieGuid = 0x306, kDishGuid = 0xc1ea2d1, kOtherDishGuid = 0x4c32dfe0, kNotJudgedGuid = 0xafd872a2,
                   kSimGuid = 0x4321;

// An object with the words, trees and contents the food code asks for.
struct FoodObject : Item {
    std::map<uint32_t, uint16_t> ownerWords, foodWords, arguments;
    Obj *onPlate = nullptr;
    bool hasPointsTree = true;
    uint16_t points = 0;
    std::unique_ptr<ObjectIds> contents;

    FoodObject(const std::string &label, uint16_t objectId, Selector *kind) : Item(label, objectId, kind)
    {
        On<15, 1>([this](const uint32_t *a) { return Low16(Find(ownerWords, a[0])); });
        On<16, 2>([this](const uint32_t *a) {
            // The word is 16 bits (0x53d6b0); 0x54b61e leaves what it likes above them.
            Log(name + ".SetOwnerWord(" + N(a[0]) + "," + N(static_cast<int16_t>(a[1])) + ")");
            difftest::NotCounted quiet;
            ownerWords[a[0]] = static_cast<uint16_t>(a[1]);
            return 0u;
        });
        On<17, 1>([this](const uint32_t *a) { return Low16(Find(foodWords, a[0])); });
        On<19, 1>([this](const uint32_t *a) { return Low16(Find(arguments, a[0])); });
        On<69, 1>([this](const uint32_t *a) { return a[0] == 0 ? U(onPlate) : 0u; });
        On<241, 7>([this](const uint32_t *a) {
            Log(name + ".Run(" + NameOf(a[0]) + "," + N(a[1] & 0xffff) + "," + reinterpret_cast<const char *>(a[2]) + "," +
                (a[3] ? "arguments" : "none") + "," + N(a[4]) + "," + N(a[5]) + "," + N(a[6] & 0xff) + ")");
            difftest::NotCounted quiet;
            arguments[0] = points;
            return Low8(hasPointsTree);
        });
        On<265, 1>([this](const uint32_t *a) { return (a[0] & 0xffff) == 0 ? U(contents.get()) : 0u; });
        On<268, 2>([this](const uint32_t *a) {
            const auto element = static_cast<uint16_t>(a[1]);
            if ((a[0] & 0xffff) != 0 || !contents || element >= contents->size()) std::abort();
            return Low16(static_cast<uint16_t>((*contents)[element]));
        });
        std::copy(table, table + kSlots, wide);
        // The juicer's trees are given one word (0x549d4c, 0x549e47).
        treeSim.On<15, 8>([this](const uint32_t *a) {
            uint16_t itemId;
            std::memcpy(&itemId, reinterpret_cast<const void *>(a[5]), sizeof itemId);
            Log(treeSim.name + ".CallTree(" + NameOf(a[0]) + "," + X(a[1] & 0xffff) + "," + X(a[2] & 0xffff) + "," +
                X(a[3] & 0xffff) + "," + N(a[4]) + ",[" + N(itemId) + "]," + N(a[6]) + "," + N(a[7]) + ")");
            return 1u;
        });
    }
};

// The lot's inventory: it only notes what is added to its stacks.
struct LotInventory : IndexedInventory {
    using IndexedInventory::IndexedInventory;
    bool AddEntryCount(uint32_t guid, uint16_t key, uint16_t flags, int16_t count) override
    {
        Log("lot.AddEntryCount(" + X(guid) + "," + N(key) + "," + X(flags) + "," + N(count) + ")");
        return true;
    }
};

struct KitchenFixture : Obj {
    InventoryWorld &world;
    Extras &extras;
    LotInventory lotInventory;
    Obj handle{"handle"};
    uint32_t playedLot = 0x31;
    uint16_t handleId = 400;
    Win window{"dialog", 0x700}, accept{"accept", 0x11111111}, takeBack{"takeBack", 0x1000}, putIn{"putIn", 0x2000},
        carriedWindow{"carriedWindow", 0xa001}, putInWindow{"putInWindow", 0xb001}, plateWindow{"plateWindow", 0xa000};
    std::map<uint32_t, uint16_t> simArguments;
    Obj *simOfPerson, *simInfo;
    std::map<uint32_t, Obj *> personOfGuid;

    explicit KitchenFixture(InventoryWorld &itsWorld)
        : Obj("kitchen"), world(itsWorld), extras(Extend(itsWorld)), lotInventory(extras.lotTokens, 1, 0x31, 0x7200)
    {
        AddFood();
        SetUpPeople();
        SetUpWindow();
        world.objects.On<16, 4>([this](const uint32_t *a) {
            Log("CreateObject(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[3]) + ")");
            difftest::NotCounted quiet;
            return Low16(AddObject("new " + NameOf(a[0]), world.nextId++, reinterpret_cast<Selector *>(a[0])).id);
        });
        world.objects.On<17, 1>([](const uint32_t *a) {
            return Log("DeleteObject(" + N(static_cast<int16_t>(a[0])) + ")"), 0u;
        });
        world.objects.On<43, 1>([this](const uint32_t *a) { return U(Find(personOfGuid, a[0])); });
        world.globals.On<3, 0>([this](const uint32_t *) { return U(&world.simulator); });
        // All of eax is used (0x54b4e9): 0x480b30 leaves the sign of the index above ax.
        world.simulator.On<15, 1>([](const uint32_t *a) { return a[0] == 10 ? 0x32u : 0x55u; });
        world.neighborhood.On<37, 1>([this](const uint32_t *a) {
            // The lot of the simulator's global 10, the one being played, and lot 0, told apart by their logs.
            Log("lot inventory " + X(a[0]));
            return a[0] < 0x40 ? U(static_cast<cITSInventory *>(&lotInventory)) : 0u;
        });
        world.cells.Set(0x10cc2a8, nullptr);
        extras.controller.Get<12>(playedLot);
        handle.On<12, 0>([this](const uint32_t *) { return Low16(handleId); });
    }

    FoodObject &AddObject(const std::string &label, uint16_t id, Selector *kind)
    {
        FoodObject &object = world.Make<FoodObject>(label, id, kind);
        world.watched.push_back(&object.behavior);
        world.watched.push_back(&object.treeSim);
        world.byId[static_cast<int16_t>(id)] = &object;
        return object;
    }
    FoodObject &Object(int32_t id) { return *static_cast<FoodObject *>(world.byId.at(id)); }

    // A thing the Sim carries, with the object its records make.
    cITSInventoryToken *Carry(uint32_t guid, uint16_t flags, uint16_t objectId)
    {
        const uint32_t record = 0x3000u + objectId;
        difftest::NotCounted quiet;
        extras.records[record] = world.sim.records[record] = objectId;
        if (objectId) AddObject("object" + N(objectId), objectId, &world.Kind(guid));
        return world.AddItem(guid, flags, record, {11, static_cast<int16_t>(objectId + 1), 13});
    }
    cITSInventoryToken *CarryPlate(uint32_t guid, uint16_t flags, uint16_t objectId, uint32_t food, int16_t quality,
                                   uint16_t word13, uint16_t spoiled)
    {
        cITSInventoryToken *const token = Carry(guid, flags, objectId);
        FoodObject &dish = AddObject("dish" + N(objectId), static_cast<uint16_t>(objectId + 1000), &world.Kind(food));
        dish.foodWords = {{2, static_cast<uint16_t>(quality)}, {0xd, word13}, {0x11, spoiled}};
        Object(static_cast<int16_t>(objectId)).onPlate = &dish;
        return token;
    }
    void PutOnLot(cITSInventoryToken *token, int16_t category)
    {
        difftest::NotCounted quiet;
        token->SetCategory(category);
        extras.lotTokens.list.push_back(std::move(world.items.list.back()));
        world.items.list.pop_back();
    }

    void AddFood()
    {
        const auto kind = [this](uint32_t guid, const char *label, int32_t foodKind, int32_t counted) {
            Selector &selector = world.AddKind(guid, label, 0x60 + (guid & 0xf));
            selector.definition.fields[0x4b] = foodKind;
            selector.definition.fields[0x4c] = counted;
        };
        kind(kFruitGuid, "fruit", 0x7c, 0);
        kind(kFishGuid, "fish", 0x7c, 2);
        kind(kEssenceGuid, "essence", 0xaa, 1);
        kind(kToyGuid, "toy", 0x25, 0);
        kind(kSoupGuid, "soup", 0x30, 0);
        kind(kPieGuid, "pie", 0x30, 0);
        kind(kNotJudgedGuid, "notJudged", 0x30, 0);
        kind(kDishGuid, "plate", 0x30, 0);
        kind(kOtherDishGuid, "otherPlate", 0x30, 0);
        AddObject("fridge", 400, &world.Kind(kToyGuid)).ownerWords = {{2, 77}, {3, 120}, {4, 88}};
        AddObject("juicer", 401, &world.Kind(kToyGuid));
    }
    void SetUpPeople()
    {
        Selector &person = world.AddKind(kSimGuid, "ann", 0x60);
        person.On<49, 1>([](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("Ann Cox"));
            return Low8(true);
        });
        simOfPerson = &world.sim;
        simInfo = &person;
        personOfGuid[kSimGuid] = &world.sim.person;
        world.sim.On<19, 1>([this](const uint32_t *a) { return Low16(Find(simArguments, a[0])); });
        world.sim.On<20, 2>([](const uint32_t *a) {
            return Log("sim.SetArgument(" + N(a[0]) + "," + N(a[1] & 0xffff) + ")"), 0u;
        });
        world.sim.GetObj<61>(simInfo);
        world.sim.person.GetObj<8>(simOfPerson);
    }
    void SetUpWindow()
    {
        world.AddWindow(window);
        window.parent = &world.main;
        for (Win *child : {&accept, &takeBack, &putIn, &carriedWindow, &putInWindow, &plateWindow}) {
            world.AddWindow(*child);
            window.children.push_back(child);
            child->parent = &window;
        }
        // Enabled at first, so that a dialog that does not see to them shows.
        for (Win *button : {&accept, &takeBack, &putIn}) button->flags |= 2;
        for (Win *cells : {&carriedWindow, &putInWindow, &plateWindow}) {
            world.watched.push_back(&cells->gen);
            cells->gen.On<3, 0>([cells](const uint32_t *) { return U(cells); });
        }
    }
    void Remove(const Win &child)
    {
        window.children.erase(std::remove(window.children.begin(), window.children.end(), &child), window.children.end());
    }
};

inline KitchenFixture *gKitchen = nullptr;
inline KitchenFixture &Kitchen(InventoryWorld &world)
{
    gKitchen = &world.Make<KitchenFixture>(world);
    return *gKitchen;
}

// What there is to carry: two of what becomes food points, two of what the lot counts, some of what only the juicer
// takes, a toy, and tokens that are not the Sim's to use.
inline void CarryFood(KitchenFixture &kitchen)
{
    kitchen.Carry(kFruitGuid, 1, 301);
    kitchen.Carry(kFishGuid, 1, 302);
    kitchen.Carry(kFruitGuid, 3, 303);
    kitchen.Carry(kEssenceGuid, 9, 304);
    kitchen.Carry(kFishGuid, 5, 305);
    kitchen.Carry(kFruitGuid, 0x11, 0x8003); // a negative id
    kitchen.Carry(kToyGuid, 1, 306);
    kitchen.Carry(kFruitGuid, 0, 307);
    kitchen.Carry(kFishGuid, 1, 308);
    kitchen.Carry(kFruitGuid, 1, 309);
    kitchen.Object(301).points = 40;
    kitchen.Object(-0x7ffd).points = 25;
    kitchen.Object(309).points = 0xfff0; // -16
}

// The stand-in for the grids' layout does what the dialogs rely on as well: like the original (0x747151) it first drops the
// selection of items that are not there any more.
inline void __fastcall StandLayoutOfSelection(cITSWinProcGrid *face, void *)
{
    auto *const grid = static_cast<cTSWinProcGrid *>(face);
    const uint32_t count = CallSlot<uint32_t>(grid, 25);
    std::erase_if(grid->mSelectedIds, [count](uint32_t id) { return id >= count; });
    StandUpdateLayout(face, nullptr);
}
struct KitchenStands : InventoryStands {
    shape::StandIn layoutOfSelection{0x747151,
                                     shape::VirtualMemberCode(&cTSWinProcGrid::UpdateLayout, static_cast<void *const *>(const_cast<void *>(
                                                                                                 cTSWinProcGrid::OwnGridVTable()))),
                                     &StandLayoutOfSelection};
};

// ---- what the dialogs show -------------------------------------------------------------------------------------------

inline void LogCarried(InventoryGrid *grid)
{
    if (!grid) return Log("no grid of what is carried");
    std::string line = "carried";
    for (int16_t token : grid->mTokens) line += " " + N(token);
    line += ", selected";
    for (uint32_t id : grid->mSelectedIds) line += " " + Count(id);
    Log(line + ", flags " + X(grid->mFlags) +
        ", resets " + N(grid->mResetAtDetach) + ", references " + N(static_cast<int32_t>(grid->mRefCount)));
}
inline void LogObjects(ObjectGrid *grid)
{
    if (!grid) return Log("no grid of objects");
    std::string line = "objects";
    for (int32_t id : grid->mItems) line += " " + N(id);
    line += ", selected";
    for (uint32_t id : grid->mSelectedIds) line += " " + Count(id);
    Log(line + ", flags " + X(grid->mFlags) +
        ", shows objects " + N(grid->mShowsObjects) + ", references " + N(static_cast<int32_t>(grid->mRefCount)));
}

} // namespace invfx
