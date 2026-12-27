#pragma once
// What the tests of the rewards panel's newer grids add to the inventory's world (tests/ui_inventory_fx.h): an inventory
// whose tokens can be asked for by index, the lot's inventory with the shopping carts in it, the records objects are kept
// in, the pick lists' pictures, and the callout for several items of a kind. Every scenario starts with Extend(world).
//
// tests/ui_inventory_new_shopping_cart_{items,grid,panel,cart}.cpp use it with tests/ui_inventory_routes.h.
#include "ui_inventory_routes.h"

#include "ts/cTSInventoryManager.h"
#include "ui/InventoryGroups.h"
#include "ui/ThumbnailImages.h"
#include "ui/cTSWinProcInventoryGrid.h"
#include "ui/cTSWinProcInventoryNew.h"
#include "ui/cTSWinProcInventoryThumbnailNew.h"
#include "ui/cTSWinProcObjectThumbnail2.h"
#include "ui/cTSWinProcShoppingCart.h"
#include "ui/cTSWinProcStackableInventoryPopup.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace invfx {

using Manager = cTSInventoryManager;
using ObjectThumbnail = cTSWinProcObjectThumbnail2;
using StackThumbnail = cTSWinProcInventoryThumbnailNew;
using InventoryGrid = cTSWinProcInventoryGrid;
using StackPopup = cTSWinProcStackableInventoryPopup;
using NewPanel = cTSWinProcInventoryNew;
using Cart = cTSWinProcShoppingCart;

// ---- the classes -----------------------------------------------------------------------------------------------------

template <> inline const Facts &FactsFor<Manager>()
{
    static const Facts facts{Manager::kSize, 0x5b3970, 0x5b3a00, true, &cTSInventoryManager_Constructor,
                             {{0, Manager::kOriginalVTable, 6}}};
    return facts;
}
template <> inline const Facts &FactsFor<InventoryGroup>()
{
    static const Facts facts{sizeof(InventoryGroup), 0xc25420, 0x667cb6, false, nullptr, {}};
    return facts;
}
template <> inline const Facts &FactsFor<InventoryGroups>()
{
    static const Facts facts{sizeof(InventoryGroups), 0, 0x667cfa, false, nullptr, {}};
    return facts;
}
template <> inline const Facts &FactsFor<ObjectThumbnail>()
{
    static const Facts facts{ObjectThumbnail::kSize, 0x781214, 0x78123a, false, &cTSWinProcObjectThumbnail2_Constructor,
                             {{0, ObjectThumbnail::kOriginalVTable, 30}}};
    return facts;
}
template <> inline const Facts &FactsFor<StackThumbnail>()
{
    static const Facts facts{
        StackThumbnail::kSize, 0x667b1b, 0x668166, false, nullptr, {{0, StackThumbnail::kOriginalVTable, 30}}};
    return facts;
}
template <> inline const Facts &FactsFor<InventoryGrid>()
{
    static const Facts facts{InventoryGrid::kSize, 0x7c7fe6, 0x7c8082, true, &cTSWinProcInventoryGrid_Constructor,
                             {{0, InventoryGrid::kOriginalVTable, 47},
                              {8, InventoryGrid::kOriginalGridVTable, 4},
                              {0xc, InventoryGrid::kOriginalMsgTargetVTable, 4}}};
    return facts;
}
template <> inline const Facts &FactsFor<StackPopup>()
{
    static const Facts facts{StackPopup::kSize, 0x784d55, 0x784df2, true, nullptr,
                             {{0, StackPopup::kOriginalVTable, 33}, {8, StackPopup::kOriginalPopupVTable, 21}}};
    return facts;
}
template <> inline const Facts &FactsFor<NewPanel>()
{
    static const Facts facts{NewPanel::kSize, 0x66799a, 0x668074, true, &cTSWinProcInventoryNew_Constructor,
                             {{0, NewPanel::kOriginalVTable, 59},
                              {8, NewPanel::kOriginalGridVTable, 4},
                              {0xc, NewPanel::kOriginalMsgTargetVTable, 4},
                              {0x160, NewPanel::kOriginalCatalogVTable, 9}}};
    return facts;
}
template <> inline const Facts &FactsFor<Cart>()
{
    static const Facts facts{Cart::kSize, 0x667c4e, 0x668279, true, &cTSWinProcShoppingCart_Constructor,
                             {{0, Cart::kOriginalVTable, 74},
                              {8, Cart::kOriginalGridVTable, 4},
                              {0xc, Cart::kOriginalMsgTargetVTable, 4},
                              {0x160, Cart::kOriginalCatalogVTable, 9}}};
    return facts;
}

// The game makes the stacks inside 0x66799a: all of it is 0, as the memory is already.
template <> inline void Make<InventoryGroups>(difftest::Context &, bool isOriginal, void *memory, uint32_t)
{
    if (!isOriginal) ::new (memory) InventoryGroups;
}
template <> inline void Make<StackPopup>(difftest::Context &ctx, bool isOriginal, void *memory, uint32_t argument)
{
    if (isOriginal) {
        CallConstructor(ctx.image.At<void>(FactsFor<StackPopup>().constructor), FactsFor<StackPopup>(), memory, argument);
    } else {
        ::new (memory) StackPopup(argument);
    }
}
// The manager's destructor is in the deleting one only.
template <> inline void End<Manager>(difftest::Context &ctx, bool isOriginal, void *memory)
{
    if (isOriginal) {
        ctx.Original<void *(__thiscall *)(void *, uint32_t)>(FactsFor<Manager>().destructor)(memory, 0);
    } else {
        static_cast<Manager *>(memory)->Manager::~Manager();
    }
}

// ---- the inventories -------------------------------------------------------------------------------------------------

// One with the tokens of `source`, which can be asked for by index too. Its users' references are counted.
struct IndexedInventory : Inventory {
    IndexedInventory(Inventory &itsSource, uint16_t ownerKind, uint16_t ownerId, uint32_t group) : source(itsSource)
    {
        SetOwner(ownerKind, ownerId);
        SetOwnerGroup(group);
    }
    uint32_t AddRef() override { return static_cast<uint32_t>(++held); }
    uint32_t Release() override { return static_cast<uint32_t>(--held); }
    Iterator TokensBegin() override { return source.list.begin(); }
    Iterator TokensEnd() override { return source.list.end(); }
    int32_t TokenCount() override { return static_cast<int32_t>(source.list.size()); }
    cITSInventoryToken *GetTokenAt(int16_t index) override
    {
        return index >= 0 && index < TokenCount() ? source.list[static_cast<size_t>(index)].Get() : nullptr;
    }
    int16_t AddToken(cITSInventoryToken *token) override { return source.AddToken(token); }
    bool PurgeMarkedTokens() override { return source.PurgeMarkedTokens(); }

    Inventory &source;
    int held = 0;
};

// ---- the callout for several items -----------------------------------------------------------------------------------

// A text, as high as it is long.
struct TextLine : TextControl {
    int32_t length = 1;
    TextLine(const std::string &label, uint32_t id) : TextControl(label, id)
    {
        On<4, 1>([this](const uint32_t *a) {
            Log(name + ".SetCaption(" + Text(a[0]) + ")");
            length = static_cast<int32_t>(std::strlen(Text(a[0])));
            return 1u;
        });
        On<5, 2>([this](const uint32_t *a) {
            Log(name + ".SizeToText(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")");
            window.height = length;
            return 1u;
        });
    }
};

struct StackCallout {
    Win window{"stackPopup", 0x601};
    Win unused1{"unused1", 0x1000}, unused2{"unused2", 0x2000}, body{"body", 1}, pointer{"pointer", 2},
        frame{"frame", 0x8000}, grid{"stackGrid", 0xa000};
    TextLine name{"name", 0x3000}, description{"description", 0x4000}, maker{"maker", 0x5000}, path{"path", 0x6000};
    Bitmap picture{"picture", 0x8001};
    Buffer image{"image", 5, 5};

    explicit StackCallout(InventoryWorld &world)
    {
        world.AddWindow(window);
        window.parent = &world.main;
        window.height = 77;
        for (Win *child : {&unused1, &unused2, &body, &pointer, &frame, &grid}) {
            world.AddWindow(*child);
            window.children.push_back(child);
            child->parent = &window;
            world.watched.push_back(&child->gen);
        }
        for (TextLine *line : {&name, &description, &maker, &path}) {
            world.AddControl(*line);
            window.children.push_back(line);
        }
        world.AddControl(picture);
        frame.children = {&picture};
        world.watched.push_back(&image);
        name.window.top = 6;
        pointer.height = 12;
        frame.height = 21, frame.left = 9;
        picture.window.width = 64, picture.window.height = 48;
        grid.screen[0] = 5, grid.screen[1] = 25, grid.screen[2] = 90, grid.screen[3] = 95;
        grid.gen.On<3, 0>([this](const uint32_t *) { return U(&grid); });
        grid.gen.On<7, 1>([this](const uint32_t *a) {
            auto *const cells = static_cast<InventoryGrid *>(reinterpret_cast<cIGZWinProc *>(a[0]));
            Log("stackGrid.SetWinProc, the cells' script is " + X(cells->mThumbnailScriptId));
            grid.proc = cells;
            return CallSlot<bool>(grid.proc, 6, &grid, nullptr) ? 1u : 0u;
        });
        world.scripts[0xdafe6500] = &window;
    }
    void Remove(const Obj &child)
    {
        window.children.erase(std::remove(window.children.begin(), window.children.end(), &child), window.children.end());
    }
};

// ---- the rest of the world -------------------------------------------------------------------------------------------

constexpr uint16_t kRemovedTree = 0x77, kDeleteTree = 0x1234;

struct Extras : Obj {
    InventoryWorld &world;
    IndexedInventory items; // the sim's
    Inventory lotTokens;
    IndexedInventory lotItems;
    std::map<uint32_t, uint16_t> records; // the object a record of an inventory loads
    int32_t newRecord = 0x23456;
    Obj controller{"controller"}, lotInfo{"lotInfo"};
    Obj *controllerObj = &controller;
    uint32_t lotNumber = 0x31;
    StackCallout callout;
    std::vector<std::unique_ptr<TextLine>> counts; // of the cells

    explicit Extras(InventoryWorld &itsWorld) : Obj("extras"), world(itsWorld), items(itsWorld.items, 3, 7, 0x7100),
                                               lotItems(lotTokens, 1, 0x31, 0x7200), callout(itsWorld)
    {
        world.sim.inventory = &items;
        for (Obj *object : {&controller, &lotInfo}) world.watched.push_back(object);
        world.objects.On<87, 4>([this](const uint32_t *a) {
            Log("StoreObjectRecords(" + N(static_cast<int16_t>(a[0])) + "," + X(a[1]) + "," + X(a[2]) + "," + N(a[3]) + ")");
            return static_cast<uint32_t>(newRecord);
        });
        world.objects.On<88, 4>([this](const uint32_t *a) {
            uint16_t placement[4];
            std::memcpy(placement, reinterpret_cast<const void *>(a[3]), sizeof placement);
            Log("LoadObjectFromRecords(" + X(a[0]) + "," + X(a[1]) + "," + X(a[2]) + ",[" + N(placement[0]) + "," +
                N(placement[1]) + "," + N(placement[2]) + "," + N(placement[3]) + "])");
            return Low16(Find(records, a[0]));
        });
        world.objects.On<90, 3>([](const uint32_t *a) {
            Log("DeleteObjectRecords(" + X(a[0]) + "," + X(a[1]) + "," + X(a[2]) + ")");
            return Low8(true);
        });
        world.globals.GetObj<23>(controllerObj);
        controller.On<9, 0>([this](const uint32_t *) { return U(&lotInfo); });
        lotInfo.Get<18>(lotNumber);
        world.neighborhood.On<37, 1>([this](const uint32_t *a) {
            return a[0] == 0x31 ? U(static_cast<cITSInventory *>(&lotItems)) : 0u;
        });
        world.sim.person.On<156, 1>([this](const uint32_t *a) {
            Log("person.LoadFromLotInventory(" + X(a[0]) + ")");
            return Low16(Find(world.sim.records, a[0]));
        });
        SetUpPictures();
        // A cell's text for the number of items.
        world.makePanel = [this] {
            CellPanel &panel = world.AddPanel();
            difftest::NotCounted quiet;
            counts.push_back(std::make_unique<TextLine>(panel.window.name + ".count", 0x2000));
            world.AddControl(*counts.back());
            panel.window.children.push_back(counts.back().get());
            return &panel.window;
        };
    }

    void SetUpPictures()
    {
        using Pictures = InventoryWorld::Pictures;
        Obj &service = world.thumbnails;
        service.On<29, 8>([this](const uint32_t *a) {
            Log("scaled kind(" + N(*reinterpret_cast<const uint8_t *>(a[0]) != 0) + "," + NameOf(a[1]) + "," + N(a[2]) + "," + N(a[3]) +
                "," + N(a[6] & 0xff) + "," + N(static_cast<int32_t>(a[7])) + ")");
            return world.Picture(world.pictures != Pictures::kNone, "scaled " + NameOf(a[1]), a[2], a[3], a[4], a[5]);
        });
        service.On<31, 5>([this](const uint32_t *a) {
            Log("kind(" + N(*reinterpret_cast<const uint8_t *>(a[0]) != 0) + "," + NameOf(a[1]) + "," +
                N(static_cast<int32_t>(a[4])) + ")");
            return world.Picture(world.pictures != Pictures::kNone, "plain " + NameOf(a[1]), 8, 8, a[2], a[3]);
        });
        service.On<34, 7>([this](const uint32_t *a) {
            Log("cached picture(" + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," +
                N(static_cast<int32_t>(a[6])) + ")");
            return world.Picture(world.pictures != Pictures::kNone, "cached " + NameOf(a[0]), a[1], a[2], a[3], a[4]);
        });
        service.On<36, 3>([this](const uint32_t *a) {
            Log("plain picture(" + NameOf(a[0]) + ")");
            return world.Picture(world.pictures != Pictures::kNone, "drawn " + NameOf(a[0]), 8, 8, a[1], a[2]);
        });
        service.On<60, 3>([this](const uint32_t *a) {
            const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
            Log("plain package picture(" + X(key[0]) + "," + X(key[1]) + "," + X(key[2]) + "," + X(key[3]) + ")");
            return world.Picture(world.pictures == Pictures::kPackage, "plain in " + X(key[1]), 8, 8, a[1], a[2]);
        });
    }

    cITSInventoryToken *AddToCart(uint32_t guid, uint16_t flags, uint32_t record, const std::vector<int16_t> &properties)
    {
        cITSInventoryToken *const token = world.AddItem(guid, flags, record, properties);
        difftest::NotCounted quiet;
        lotTokens.list.push_back(std::move(world.items.list.back()));
        world.items.list.pop_back();
        return token;
    }
    // Which of the two trees an object has. Each is told of its own number of values.
    static void GiveTrees(Item &item, uint16_t removed, uint16_t deleted)
    {
        item.behavior.On<31, 3>([&item, removed, deleted](const uint32_t *a) {
            Log(item.behavior.name + ".FindTree(" + Text(a[0]) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + ")");
            return Low16(std::strstr(Text(a[0]), "Removed") ? removed : deleted);
        });
        item.treeSim.On<15, 8>([&item](const uint32_t *a) {
            std::string line = item.treeSim.name + ".CallTree(" + NameOf(a[0]) + "," + X(a[1]) + "," + X(a[2]) + "," + X(a[3]) +
                               "," + N(a[4]) + ",[";
            const auto *params = reinterpret_cast<const uint16_t *>(a[5]);
            for (int i = 0; i < (a[2] == kRemovedTree ? 8 : 4); ++i) line += " " + N(params[i]);
            Log(line + " ]," + N(a[6]) + "," + N(a[7]) + ")");
            return 1u;
        });
    }
};

inline Extras *gExtras = nullptr;
inline Extras &Extend(InventoryWorld &world)
{
    FactsFor<Manager>(); // made here, so that no route pays for it
    gExtras = &world.Make<Extras>(world);
    return *gExtras;
}

struct NewVariant {
    std::string name;
    std::function<void(InventoryWorld &, Extras &)> tweak;
};

// What a derived class may put in an object's primary table while this lives.
template <size_t kTableSlots> class PatchedTable {
public:
    explicit PatchedTable(void *object) : mTable(*static_cast<void ***>(object)), mOwn(mTable)
    {
        std::memcpy(mSlots, mOwn, sizeof mSlots);
        mTable = mSlots;
    }
    PatchedTable(const PatchedTable &) = delete;
    PatchedTable &operator=(const PatchedTable &) = delete;
    ~PatchedTable() { mTable = mOwn; }
    template <class F> void Set(size_t slot, F *body) { mSlots[slot] = reinterpret_cast<void *>(body); }

private:
    void **&mTable;
    void **const mOwn;
    void *mSlots[kTableSlots];
};
template <bool kAnswer> bool __fastcall AnswerForItem(void *, void *, uint32_t) { return kAnswer; }

// ---- what they show --------------------------------------------------------------------------------------------------

inline std::string TokenText(cITSInventoryToken *token)
{
    return token ? X(token->GetGuid()) + "/" + X(token->GetFlags()) + "/" + X(token->GetObjectId()) : "no token";
}
inline std::string TextOf(const InventoryGroup &stack)
{
    std::string line = "[";
    for (int32_t token : stack.mTokens) line += " " + N(token);
    return line + " ]";
}
inline void LogStacks(const InventoryGroups &stacks)
{
    std::string line = "stacks";
    for (const InventoryGroup &stack : stacks.mGroups) line += " " + TextOf(stack);
    Log(line);
}
inline void LogManager(const Manager *manager)
{
    if (!manager) return Log("no manager");
    std::string line = "manager" + std::string(manager->mInventory ? "" : " without inventory");
    for (const auto &[token, object] : manager->mObjects) line += " " + N(token) + ":" + NameOf(U(object.Get()));
    Log(line + (manager->mPurgesTokens ? ", purges" : ", keeps"));
}
inline void LogTokens(const IndexedInventory &inventory)
{
    std::string line = "tokens";
    for (const auto &token : inventory.source.list) line += " " + TokenText(token.Get());
    Log(line + ", held " + N(inventory.held));
}

} // namespace invfx
