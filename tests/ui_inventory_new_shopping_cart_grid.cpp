// Differential tests for the cells and the callout of the rewards panel's stacked inventory (docs/subsystems/ui-game.md,
// "The stacked inventory and the shopping cart"):
//   - GetObjectImage (0x7d6200) and GetSelectorImage (0x7d6319)
//   - cTSWinProcObjectThumbnail2         (0x20 bytes, vtable 0xdfce6c), an object or a person
//   - cTSWinProcInventoryThumbnailNew    (0x28 bytes, 0xde74fc), a stack
//   - cTSWinProcInventoryGrid            (0x174 bytes, 0xe01acc, +8 0xe01b8c, +0xc 0xe01ba0)
//   - cTSWinProcStackableInventoryPopup  (0x110 bytes, 0xdfd1a4, +8 0xdfd22c)
// tests/ui_inventory_panel.cpp says how the logs compare and what stands in for the grids' larger bodies.
//
// Narrowings:
//   - 0x7d6200: an object always has a kind: 0x7d6254 uses it through null.
//   - 0x66d649: an item is only shown by a cell with a picture control: 0x66d695 uses the control through null.
//   - 0x784d55: two of the new popup's fields (+0x94 and +0x98) are not compared: the original leaves them unset between
//     0x784d7d and 0x784d83; ours start as 0.
//   - 0x785f22: a popup is told of its window (generic message 5) only once it has one: 0x785f46 uses it through null.
//   - 0x784f75: a popup is only filled with a window, a grid and a manager: 0x784fac, 0x784fc5 and 0x784ffb use them
//     through null.
//   - 0x784f75, 0x785351: a popup never describes a product: nothing in the image sets the one (+0xb0) that 0x7850b4,
//     0x7858ed and 0x785d43 use, and ours has no branch for it. Hiding still lets go of one (0x784f49).
//   - 0x7852ab: no item just past the stack's last one is selected (the grid has no such cell): 0x7852cf lets it through and
//     0x7852f4 reads behind the tokens.
//
// The texts and the picture are inline in 0x785351, so their files are declared as reached:
// testselect: src/ui/ObjectCallout.size.cpp src/ui/ObjectPicture.size.cpp
#include "ui_inventory_new_shopping_cart_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <functional>
#include <new>
#include <string>
#include <vector>

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcObjectThumbnail2+0", ObjectThumbnail::kOriginalVTable, &ObjectThumbnail::OwnVTable},
    {"cTSWinProcInventoryThumbnailNew+0", StackThumbnail::kOriginalVTable, &StackThumbnail::OwnVTable},
    {"cTSWinProcInventoryGrid+0", InventoryGrid::kOriginalVTable, &InventoryGrid::OwnVTable},
    {"cTSWinProcInventoryGrid+8", InventoryGrid::kOriginalGridVTable, &InventoryGrid::OwnGridVTable},
    {"cTSWinProcInventoryGrid+12", InventoryGrid::kOriginalMsgTargetVTable, &InventoryGrid::OwnMsgTargetVTable},
    {"cTSWinProcStackableInventoryPopup+0", StackPopup::kOriginalVTable, &StackPopup::OwnVTable},
    {"cTSWinProcStackableInventoryPopup+8", StackPopup::kOriginalPopupVTable, &StackPopup::OwnPopupVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using Pictures = InventoryWorld::Pictures;

constexpr uint32_t kPopupFace = 8;
constexpr uint32_t kStackScript = 0xdafe6500;
constexpr uint32_t kPersonDataId = 0x4321;
void *const kNoWindow = nullptr;

const auto kNothing = [](InventoryWorld &, Extras &) {};

// The lamp's records, and somebody's person data.
Tweak Furnished(const NewVariant &variant)
{
    return [variant](InventoryWorld &world) {
        world.Furnish();
        Extras &extras = Extend(world);
        extras.records[0x2001] = 101;
        Selector &person = world.AddKind(kPersonDataId, "ann", 0x60);
        person.On<49, 1>([](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("Ann Cox"));
            return Low8(true);
        });
        variant.tweak(world, extras);
    };
}
std::function<void(InventoryWorld &, Extras &)> Panels(std::function<void(CellPanel &)> tweak)
{
    return [tweak](InventoryWorld &world, Extras &) { world.tweakPanel = tweak; };
}

// A manager as the side's panel makes it.
cRZAutoRefCount<Manager> NewManager(difftest::Context &ctx, Route route)
{
    void *const memory = ::operator new(Manager::kSize);
    Make<Manager>(ctx, route == Route::kOriginal, memory, 1);
    return cRZAutoRefCount<Manager>(static_cast<Manager *>(memory));
}

void FillThumbnail(GridThumbnail &thumbnail, World &world)
{
    Fill(world, thumbnail.mWindow, "window");
    Fill(world, thumbnail.mPicture, "picture");
    Fill(world, thumbnail.mButton, "button");
}
template <class T> void LogControls(Tested<T> &thumbnail)
{
    Log(Names({thumbnail->mWindow.Get(), thumbnail->mPicture.Get(), thumbnail->mButton.Get()}));
}
template <class T> void Attach(Tested<T> &thumbnail, CellPanel &panel)
{
    Log("attached " + N(thumbnail.template Call<bool>(6, &panel.window, kNoWindow)));
    LogControls(thumbnail);
}
template <class T> void Detach(Tested<T> &thumbnail, CellPanel &panel)
{
    gLogReleases = true;
    Log("detached " + N(thumbnail.template Call<bool>(7, &panel.window, kNoWindow)));
    gLogReleases = false;
    LogControls(thumbnail);
}

} // namespace

// ---- the images ------------------------------------------------------------------------------------------------------

DIFF_TEST(ThumbnailImages, 0x7d6200) // and 0x7d6319
{
    InventoryStands stands;
    const auto objectImage = ctx.Original<decltype(&GetObjectImage)>(0x7d6200);
    const auto selectorImage = ctx.Original<decltype(&GetSelectorImage)>(0x7d6319);
    const ThumbnailSize sizes[] = {{40, 30}, {0, 30}, {40, 0}, {0, 0}, {-1, 5}, {5, -1}, {1, 1}};
    const NewVariant variants[] = {
        {"as it is", kNothing},
        {"a scene", [](InventoryWorld &w, Extras &) { w.pictures = Pictures::kScene; }},
        {"no pictures", [](InventoryWorld &w, Extras &) { w.pictures = Pictures::kNone; }},
        {"no package", [](InventoryWorld &w, Extras &) { w.Kind(kLampGuid).file = nullptr; }},
        {"no picture service", [](InventoryWorld &w, Extras &) { w.havePictureService = false; }},
        {"no UI services", [](InventoryWorld &w, Extras &) { w.cells.Set(0x10cc2a0, nullptr); }},
    };
    for (const NewVariant &variant : variants) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            const auto ofObject = side == 0 ? objectImage : &GetObjectImage;
            const auto ofSelector = side == 0 ? selectorImage : &GetSelectorImage;
            InventoryWorld world(ctx);
            Furnished(variant)(world);
            gLog.clear();
            auto *const lamp = world.ObjectWithId(101).As<cITSObject>();
            auto *const kind = world.Kind(kLampGuid).As<cITSObjectSelector>();
            const auto result = [](bool done, void *image) {
                Log("done " + N(done) + ": " + NameOf(U(image)));
                if (image) static_cast<cIGZUnknown *>(image)->Release();
            };
            for (const ThumbnailSize &size : sizes) {
                for (bool drawnAnew : {true, false}) {
                    void *image = nullptr;
                    const bool done = ofObject(lamp, &image, &size, drawnAnew);
                    result(done, image);
                }
                void *image = nullptr;
                const bool done = ofSelector(kind, &image, &size);
                result(done, image);
            }
            void *image = nullptr;
            Log("nothing " + N(ofObject(nullptr, &image, &sizes[0], true)) + N(ofSelector(nullptr, &image, &sizes[0])));
            Log("nowhere " + N(ofObject(lamp, nullptr, &sizes[0], true)) + N(ofSelector(kind, nullptr, &sizes[0])));
            world.LogReferences();
            logs[side] = gLog;
        }
        SameLogs(ctx, "images, " + variant.name, logs[0], logs[1]);
        Expect(ctx, 1, logs[0].size() > 20, "the images' log is filled");
    }
}

// ---- cTSWinProcObjectThumbnail2 --------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcObjectThumbnail2_Lifetime, 0x781214) // and 0x78123a, 0x781245, 0x7812b8
{
    InventoryStands stands;
    CheckInterfaces<ObjectThumbnail>(ctx, "ObjectThumbnail2", {ObjectThumbnail::kIID, GridThumbnail::kIID});
    CheckDeleting<ObjectThumbnail>(ctx, "ObjectThumbnail2", FillThumbnail);
    CheckLifetime<ObjectThumbnail>(ctx, "ObjectThumbnail2", FillThumbnail, [](const ObjectThumbnail &thumbnail) {
        Log("shows " + N(thumbnail.mId) + ", item " + X(thumbnail.mItemIndex) + ", " + N(thumbnail.mIsObject) +
            N(thumbnail.mDrawnAnew));
    });
}

DIFF_TEST(TSWinProcObjectThumbnail2_Show, 0x78140c) // and 0x781402, 0x78142d, 0x7812e6, 0x78127d (with 0x78129f and
                                                     // 0x781264 inline)
{
    InventoryStands stands;
    const NewVariant variants[] = {
        {"as it is", kNothing},
        {"a scene", [](InventoryWorld &w, Extras &) { w.pictures = Pictures::kScene; }},
        {"no pictures", [](InventoryWorld &w, Extras &) { w.pictures = Pictures::kNone; }},
        {"no picture service", [](InventoryWorld &w, Extras &) { w.havePictureService = false; }},
        {"no picture", Panels([](CellPanel &p) { p.Remove(p.plainPicture); })},
        {"no button", Panels([](CellPanel &p) { p.Remove(p.plainButton); })},
        {"a picture without a size", Panels([](CellPanel &p) { p.plainPicture.window.width = 0; })},
    };
    for (const NewVariant &variant : variants) {
        CompareRoutes<ObjectThumbnail>(ctx, "ObjectThumbnail2, " + variant.name, "attached 1", Furnished(variant),
                                       [&ctx](Tested<ObjectThumbnail> &thumbnail, InventoryWorld &world) {
            const auto state = [&] {
                ThumbnailSize size{-1, -1};
                if (thumbnail.route == Route::kOriginal) {
                    ctx.Original<void *(__thiscall *)(void *, ThumbnailSize *)>(0x78127d)(thumbnail.get(), &size);
                } else {
                    size = thumbnail->GetPictureSize();
                }
                Log("shows " + N(thumbnail->mId) + ", item " + X(thumbnail.Call<uint32_t>(25)) + ", object " +
                    N(thumbnail->mIsObject) + ", " + N(size.width) + "x" + N(size.height));
            };
            const auto object = [&](int32_t id, uint32_t index, bool refresh) {
                Log("-- object " + N(id));
                thumbnail.Member(0x78140c, &ObjectThumbnail::SetObject, id, index, refresh);
                state();
            };
            const auto person = [&](int32_t id, uint32_t index, bool refresh) {
                Log("-- person " + N(id));
                thumbnail.Member(0x78142d, &ObjectThumbnail::SetPerson, id, index, refresh);
                state();
            };
            object(101, 3, true); // no window yet
            CellPanel &panel = world.AddPanel();
            Attach(thumbnail, panel);
            state();
            object(101, 0, true);
            thumbnail.Member(0x781402, &ObjectThumbnail::SetDrawnAnew, false);
            object(101, 1, true);
            object(999, 2, true);
            object(-5, 0xffffffff, false);
            person(kPersonDataId, 4, true);
            person(999, 5, true);
            person(kPersonDataId, 6, false);
            thumbnail.Member(0x781402, &ObjectThumbnail::SetDrawnAnew, true);
            object(101, 7, true);
            Detach(thumbnail, panel);
            person(kPersonDataId, 8, true);
        });
    }
}

// ---- cTSWinProcInventoryThumbnailNew ---------------------------------------------------------------------------------

DIFF_TEST(TSWinProcInventoryThumbnailNew_Lifetime, 0x667b1b) // and 0x668166, 0x6683d3, 0x66b762
{
    InventoryStands stands;
    const auto fill = [](StackThumbnail &thumbnail, World &world) {
        FillThumbnail(thumbnail, world);
        Fill(world, thumbnail.mEnabledMask, "enabledMask");
        Fill(world, thumbnail.mDisabledMask, "disabledMask");
    };
    CheckInterfaces<StackThumbnail>(ctx, "InventoryThumbnailNew",
                                    {StackThumbnail::kIID, ObjectThumbnail::kIID, GridThumbnail::kIID});
    CheckDeleting<StackThumbnail>(ctx, "InventoryThumbnailNew", fill);
    CheckLifetime<StackThumbnail>(ctx, "InventoryThumbnailNew", fill, [](const StackThumbnail &thumbnail) {
        Log("shows " + N(thumbnail.mId) + ", item " + X(thumbnail.mItemIndex) + ", " + N(thumbnail.mIsObject) +
            N(thumbnail.mDrawnAnew) + Names({thumbnail.mEnabledMask.Get(), thumbnail.mDisabledMask.Get()}));
    });
}

DIFF_TEST(TSWinProcInventoryThumbnailNew_SetItem, 0x66d649) // and 0x66f19f, 0x66fe8d
{
    InventoryStands stands;
    const NewVariant variants[] = {
        {"as it is", kNothing},
        {"an image", Panels([](CellPanel &p) { p.picture.image = &p.enabledImage; })},
        {"no button", Panels([](CellPanel &p) { p.Remove(p.button), p.picture.image = &p.enabledImage; })},
        {"no frame", Panels([](CellPanel &p) { p.Remove(p.frame); })},
        {"an enabled frame", Panels([](CellPanel &p) { p.frame.flags = 2; })},
        {"no enabled mask", Panels([](CellPanel &p) { p.Remove(p.enabledMask); })},
        {"no disabled mask", Panels([](CellPanel &p) { p.Remove(p.disabledMask); })},
        {"empty masks", Panels([](CellPanel &p) { p.enabledMask.image = p.disabledMask.image = nullptr; })},
    };
    for (const NewVariant &variant : variants) {
        CompareRoutes<StackThumbnail>(ctx, "SetItem, " + variant.name, "ApplyAlphaMask", Furnished(variant),
                                      [](Tested<StackThumbnail> &thumbnail, InventoryWorld &world) {
            const auto masks = [&] {
                Log("masks " + Names({thumbnail->mEnabledMask.Get(), thumbnail->mDisabledMask.Get()}) + ", ids " +
                    X(thumbnail.Call<uint32_t>(28)) + " " + X(thumbnail.Call<uint32_t>(29)));
            };
            CellPanel &panel = world.AddPanel();
            Log("attached " + N(thumbnail.Call<bool>(6, kNoWindow, kNoWindow)));
            Attach(thumbnail, panel);
            masks();
            const cRZString text("a tooltip");
            for (bool enabled : {true, false}) {
                for (Item *item : {&world.ObjectWithId(101), static_cast<Item *>(nullptr)}) {
                    Log("-- " + NameOf(U(item)));
                    thumbnail.Member(0x66d649, &StackThumbnail::SetItem, item ? item->As<cITSObject>() : nullptr,
                                     enabled ? 2u : 6u, &text, enabled);
                    Log("shows " + N(thumbnail->mId) + ", item " + X(thumbnail->mItemIndex));
                }
            }
            Detach(thumbnail, panel);
            masks();
        });
    }
}

// ---- cTSWinProcInventoryGrid -----------------------------------------------------------------------------------------

namespace {

struct GuidFilter : cITSInventoryTokenFilter {
    uint32_t guid;
    explicit GuidFilter(uint32_t wanted) : guid(wanted) {}
    bool Accept(cITSInventoryToken *token) override { return token->GetGuid() == guid; }
};

void LogGrid(Tested<InventoryGrid> &grid)
{
    std::string line = "grid of " + Count(grid.Call<uint32_t>(25)) + ":";
    for (int16_t token : grid->mTokens) line += " " + N(token);
    line += ", selected";
    for (uint32_t id : grid->mSelectedIds) line += " " + Count(id);
    Log(line + ", page " + Count(grid->mCurrentPage) + ", token " + N(grid.Member(0x7c8207, &InventoryGrid::GetSelectedToken)) + ", object " +
        N(grid.Member(0x7c81cf, &InventoryGrid::GetSelectedObjectId)));
    LogManager(grid->mManager.Get());
}
void Select(Tested<InventoryGrid> &grid, uint32_t item)
{
    Log("selected " + N(grid->SetItemSelected(item, true, false, false)));
    LogGrid(grid);
}
void RemoveSelected(difftest::Context &ctx, Tested<InventoryGrid> &grid)
{
    Log("-- remove");
    if (grid.route == Route::kOriginal) {
        ctx.Original<void(__thiscall *)(void *, bool)>(0x7c8262)(grid.get(), true);
    } else if (grid.route == Route::kHooked) {
        cTSWinProcInventoryGridAdapters::RemoveSelected(grid.get(), nullptr, true);
    } else {
        grid->RemoveSelected(true);
    }
    LogGrid(grid);
}
void LoadInventory(Tested<InventoryGrid> &grid, cITSInventory *inventory, cITSInventoryTokenFilter *filter, bool update)
{
    grid.Member(0x7c82da, &InventoryGrid::LoadInventory, inventory, filter, update);
    LogGrid(grid);
}
void LoadPerson(Tested<InventoryGrid> &grid, cITSPerson *person, cITSInventoryTokenFilter *filter, bool update)
{
    grid.Member(0x7c8380, &InventoryGrid::LoadPerson, person, filter, update);
    LogGrid(grid);
}
void AddToken(Tested<InventoryGrid> &grid, int token, bool update)
{
    grid.Member(0x7c812f, &InventoryGrid::AddToken, static_cast<int16_t>(token), update);
    LogGrid(grid);
}

// Lists items, selects, removes and adds some, with managers coming and going.
void UseGrid(difftest::Context &ctx, Tested<InventoryGrid> &grid, InventoryWorld &world)
{
    GuidFilter lamps(kLampGuid), chairs(kChairGuid), nothing(0x999);
    IndexedInventory &items = gExtras->items;
    auto *const person = world.sim.person.As<cITSPerson>();
    LogGrid(grid);
    RemoveSelected(ctx, grid); // nothing is selected
    Log("attached " + N(grid.Call<bool>(6, kNoWindow, kNoWindow)));
    Log("attached " + N(grid.Call<bool>(6, &world.grid, kNoWindow)));
    Log("-- of the person");
    LoadPerson(grid, person, &chairs, true);
    Select(grid, 1);
    LoadPerson(grid, nullptr, &chairs, true);
    LoadPerson(grid, person, nullptr, false);
    LogTokens(items);
    Log("-- of the inventory");
    LoadInventory(grid, &items, &nothing, true);
    LoadInventory(grid, nullptr, &lamps, false);
    LoadInventory(grid, &items, &lamps, true);
    for (uint32_t item : {0u, 2u, 4u}) Select(grid, item);
    grid->mPicturesDrawnAnew = false;
    grid.Call<void>(26, 1u);   // the second page
    RemoveSelected(ctx, grid); // the last one
    Select(grid, 1);
    RemoveSelected(ctx, grid); // one in the middle
    Log("-- add");
    for (int token : {9, 5, 5}) AddToken(grid, token, token == 9);
    grid.Member(0x7c810a, &InventoryGrid::AddObject, static_cast<int16_t>(world.ObjectWithId(101).id), true);
    LogGrid(grid);
    Log("-- one item");
    for (bool rebuild : {true, false}) {
        grid.Call<void>(38, Low8(rebuild));
        LogGrid(grid);
        AddToken(grid, 0, false);
        Select(grid, 0);
        RemoveSelected(ctx, grid);
    }
    {
        const cRZAutoRefCount<Manager> other = NewManager(ctx, grid.route);
        const cRZAutoRefCount<Manager> own = grid->mManager;
        for (Manager *manager : {other.Get(), own.Get()}) {
            grid.Member(0x7c83ab, &InventoryGrid::SetManager, manager);
            LogManager(grid->mManager.Get());
        }
        AddToken(grid, 0, true);
        Log("detached " + N(grid.Call<bool>(7, &world.grid, kNoWindow)));
        LogManager(own.Get());
    }
    Log(Count(grid->mTokens.size()) + " tokens, manager " + N(static_cast<bool>(grid->mManager)));
    Log("detached " + N(grid.Call<bool>(7, &world.grid, kNoWindow))); // without a manager
    Log("attached " + N(grid.Call<bool>(6, &world.grid, kNoWindow)));
    LogGrid(grid); // with a new manager
    LogTokens(items);
}

} // namespace

DIFF_TEST(TSWinProcInventoryGrid_Lifetime, 0x7c7fe6) // and 0x7c8082, 0x7c80e8, 0x7c8224
{
    InventoryStands stands;
    const auto fill = [](InventoryGrid &grid, World &world) {
        Fill(world, grid.mWindow, "window");
        grid.mTokens.assign(3, 5);
    };
    for (uint32_t resets : {1u, 0x100u}) {
        CheckInterfaces<InventoryGrid>(ctx, "InventoryGrid",
                                       {InventoryGrid::kIID, cITSWinProcGrid::kIID, cIGZMessageTarget::kIid}, resets);
        CheckLifetime<InventoryGrid>(ctx, "InventoryGrid", fill, [](const InventoryGrid &grid) {
            Log("flags " + X(grid.mFlags) + ", resets " + N(grid.mResetAtDetach) + ", drawn anew " +
                N(grid.mPicturesDrawnAnew) + ", " + Count(grid.mTokens.size()) + " tokens, manager resets " +
                N(grid.mManager->mPurgesTokens));
        }, resets);
    }
    CheckDeleting<InventoryGrid>(ctx, "InventoryGrid", fill);
}

DIFF_TEST(TSWinProcInventoryGrid_Items, 0x7c82da) // and 0x7c8380, 0x7c810a, 0x7c812f, 0x7c8175, 0x7c81c0, 0x7c81cf,
                                                  // 0x7c8207, 0x7c8262, 0x7c83ab, 0x7c83b6, 0x7c849c, 0x7c8500, 0x7c818e
{
    InventoryStands stands;
    const NewVariant variants[] = {
        {"as it is", kNothing},
        {"no records", [](InventoryWorld &, Extras &e) { e.records.clear(); }},
        {"no inventory", [](InventoryWorld &w, Extras &) { w.sim.inventory = nullptr; }},
        {"a scene", [](InventoryWorld &w, Extras &) { w.pictures = Pictures::kScene; }},
        {"a negative id", [](InventoryWorld &w, Extras &e) {
             w.ObjectWithId(101).id = 0xff00;
             e.records[0x2001] = 0xff00;
             w.byId[-0x100] = w.byId[101];
         }},
        {"many cells", [](InventoryWorld &w, Extras &) { w.cellCount = 12; }},
    };
    for (uint32_t resets : {1u, 0x100u}) {
        for (const NewVariant &variant : variants) {
            CompareRoutes<InventoryGrid>(ctx, "a grid, " + variant.name + (resets == 1 ? "" : ", kept"), "detached 1",
                                         Furnished(variant),
                                         [&ctx](Tested<InventoryGrid> &grid, InventoryWorld &world) { UseGrid(ctx, grid, world); },
                                         resets);
        }
    }
    // Cells of other kinds, and items that aren't there.
    CompareRoutes<InventoryGrid>(ctx, "cells", "filled 1", Furnished({"", kNothing}),
                                 [](Tested<InventoryGrid> &grid, InventoryWorld &world) {
        grid.Call<bool>(6, &world.grid, kNoWindow);
        LoadInventory(grid, &gExtras->items, nullptr, true);
        Obj procedure("procedure");
        InventoryGrid::GridCell empty, other, first = grid->mCells[0];
        other.mWinProc = procedure.As<cIGZWinProc>();
        world.records.erase(kClothesGuid);
        for (InventoryGrid::GridCell *cell : {&empty, &other, &first}) {
            for (uint32_t item : {0u, 5u, 8u, 9u, 0xffffffffu}) Log("filled " + N(grid.Call<bool>(27, cell, item)));
        }
        grid.Call<bool>(7, &world.grid, kNoWindow);
    }, 1);
}

// ---- cTSWinProcStackableInventoryPopup -------------------------------------------------------------------------------

namespace {

void LogPopup(Tested<StackPopup> &popup)
{
    Log("popup: " + Names({popup->mWindow.mObject, popup->mObjectInfo.Get(), popup->mObject.Get()}) + ", name '" +
        popup->mName.ToChar() + "', description '" + popup->mDescription.ToChar() + "', height " + N(popup->mMinHeight) +
        ", stack " + TextOf(popup->mStack));
    LogManager(popup->mManager.Get());
    if (!popup->mGrid) return Log("no grid");
    std::string line = "grid";
    for (int16_t token : popup->mGrid->mTokens) line += " " + N(token);
    line += ", selected";
    for (uint32_t id : popup->mGrid->mSelectedIds) line += " " + Count(id);
    Log("the grid's page " + Count(popup->mGrid->mCurrentPage) + ", script " + X(popup->mGrid->mThumbnailScriptId) +
        ", resets " + N(popup->mGrid->mResetAtDetach));
    Log(line + ", its manager is the popup's: " + N(popup->mGrid->mManager.Get() == popup->mManager.Get()));
}

InventoryGroup StackOf(std::vector<int32_t> tokens)
{
    InventoryGroup stack;
    stack.Reset(&gExtras->items);
    stack.mTokens = std::move(tokens);
    return stack;
}

void ShowStack(Tested<StackPopup> &popup, Manager *manager, std::vector<int32_t> tokens)
{
    InventoryGroup stack = StackOf(std::move(tokens));
    popup.Call<void>(31, manager, &stack);
    Log("-- show " + TextOf(stack));
    popup.CallFace<void>(kPopupFace, 6);
    LogPopup(popup);
    const StackPopup::Rect &avoid = popup->mAvoidRect;
    Log("avoid " + N(avoid.left) + "," + N(avoid.top) + "," + N(avoid.right) + "," + N(avoid.bottom));
}
void Send(Tested<StackPopup> &popup, uint32_t id, uint32_t item)
{
    WindowMessage message = Message(id, item, 1);
    Log("-- message " + X(id) + " " + X(item));
    Log("done " + N(popup.Call<bool>(3, &gExtras->callout.window, &message)));
    LogPopup(popup);
}

// Loads the callout, shows some stacks in it, selects their items, and lets it go.
void UsePopup(difftest::Context &ctx, Tested<StackPopup> &popup, InventoryWorld &world)
{
    const cRZAutoRefCount<Manager> manager = NewManager(ctx, popup.route);
    manager->SetInventory(&gExtras->items);
    Log("loaded " + N(popup.CallFace<bool>(kPopupFace, 3)));
    LogPopup(popup);
    popup.CallFace<void *>(kPopupFace, 9, &world.grid);
    ShowStack(popup, manager.Get(), {1, 9, 0});
    for (uint32_t item : {1u, 2u, 7u, 0xffffffffu, 0u}) Send(popup, cTSWinProcGrid::kMsgSelectionChanged, item);
    Send(popup, cTSWinProcGrid::kMsgScrollbarChanged, 1);
    popup->mProduct.Assign(&world.AddProduct("product").own);
    popup.CallFace<void>(kPopupFace, 5); // hidden
    LogPopup(popup);
    Log("product " + N(popup->mProduct.Get() != nullptr));
    ShowStack(popup, manager.Get(), {5});
    ShowStack(popup, manager.Get(), {100, 101}); // no tokens of the inventory
    Send(popup, cTSWinProcGrid::kMsgSelectionChanged, 0);
    ShowStack(popup, manager.Get(), {0});
    Log("gone " + N(popup.CallFace<bool>(kPopupFace, 4)));
    LogPopup(popup);
    LogTokens(gExtras->items);
}

} // namespace

DIFF_TEST(TSWinProcStackableInventoryPopup_Lifetime, 0x784d55) // and 0x784df2, 0x784f02, 0x785232, 0x785268
{
    InventoryStands stands;
    CheckInterfaces<StackPopup>(ctx, "StackPopup", {StackPopup::kIID, cITSWinProcPopup::kIID}, kStackScript);
    const auto fill = [](StackPopup &popup, World &world) {
        Fill(world, popup.mObjectInfo, "objectInfo");
        Fill(world, popup.mObject, "object");
        Fill(world, popup.mManager, "manager");
        Fill(world, popup.mGrid, "grid");
        Fill(world, popup.mStack.mInventory, "inventory");
        popup.mStack.mTokens.assign(3, 7);
        popup.mProduct.Assign(&static_cast<InventoryWorld &>(world).AddProduct("product").own);
        popup.mName = "a text too long for the string's own buffer";
        popup.mDescription = "another text too long for the string's own buffer";
    };
    CheckDeleting<StackPopup>(ctx, "StackPopup", fill);
    CheckLifetime<StackPopup>(ctx, "StackPopup", fill, [](const StackPopup &popup) {
        Log("script " + X(popup.mScriptInstance) + ", " +
            Names({popup.mObjectInfo.Get(), popup.mObject.Get(), popup.mManager.Get(), popup.mGrid.Get(),
                   popup.mStack.mInventory.Get()}) +
            ", product " + N(popup.mProduct.Get() != nullptr) + ", name '" + popup.mName.ToChar() + "', description '" +
            popup.mDescription.ToChar() + "', " + Count(popup.mStack.mTokens.size()) + " tokens");
        for (uint32_t word : popup.mUnidentified9c) Log("word " + X(word));
    }, 0x2468);
    CompareRoutes<StackPopup>(ctx, "StackPopup's own face", "the popup", kAsItIs, [](Tested<StackPopup> &popup, InventoryWorld &) {
        auto *const face = popup.Call<uint8_t *>(30);
        Log(face == reinterpret_cast<uint8_t *>(popup.get()) + kPopupFace ? "the popup" : "another");
        for (bool value : {true, false}) {
            popup.Call<void>(32, Low8(value));
            Log("flag " + N(popup->mUnidentified98));
        }
        Log("script " + X(popup.Call<uint32_t>(25)));
    }, kStackScript);
}

DIFF_TEST(TSWinProcStackableInventoryPopup_Items, 0x784f75) // and 0x784f24, 0x784f49, 0x7851bd, 0x785275, 0x7852ab,
                                                            // 0x785351, 0x785f22, 0x785fdf
{
    InventoryStands stands;
    using Tweaked = std::function<void(InventoryWorld &, Extras &)>;
    const auto lamp = [](InventoryWorld &w) -> Item & { return w.ObjectWithId(101); };
    const auto pathOf = [](const char *path) -> Tweaked {
        return [path](InventoryWorld &w, Extras &) {
            w.isPathShown = true;
            static_cast<FileRef *>(w.Kind(kLampGuid).file)->path = path;
        };
    };
    const auto without = [](std::function<const Obj &(StackCallout &)> part) -> Tweaked {
        return [part](InventoryWorld &, Extras &e) { e.callout.Remove(part(e.callout)); };
    };
    std::vector<NewVariant> variants = {
        {"as it is", kNothing},
        {"crafted", [=](InventoryWorld &w, Extras &) {
             lamp(w).attributes[99] = 12;
             w.AddNeighbor(12, 112, "Ann", "Cox");
         }},
        {"crafted by nobody", [=](InventoryWorld &w, Extras &) { lamp(w).attributes[99] = 0xfff0; }},
        {"no path is set", [](InventoryWorld &w, Extras &) { w.isPathShown = true, w.isPathSet = false; }},
        {"no settings", [](InventoryWorld &w, Extras &) {
             w.isPathShown = true;
             w.services.erase({0x0ac1887e, 0x4bb0d269});
         }},
        {"no package", [](InventoryWorld &w, Extras &) {
             w.isPathShown = true;
             w.Kind(kLampGuid).file = nullptr;
         }},
        {"a scene", [](InventoryWorld &w, Extras &) { w.pictures = Pictures::kScene; }},
        {"no pictures", [](InventoryWorld &w, Extras &) { w.pictures = Pictures::kNone; }},
        {"no picture service", [](InventoryWorld &w, Extras &) { w.havePictureService = false; }},
        {"an image already", [](InventoryWorld &, Extras &e) { e.callout.picture.image = &e.callout.image; }},
        {"no picture", [](InventoryWorld &, Extras &e) { e.callout.frame.children.clear(); }},
        {"no frame", without([](StackCallout &c) -> const Obj & { return c.frame; })},
        {"no pointer", without([](StackCallout &c) -> const Obj & { return c.pointer; })},
        {"no pointer and an odd frame", [](InventoryWorld &, Extras &e) {
             e.callout.Remove(e.callout.pointer);
             e.callout.frame.height = 22;
         }},
        {"no first unused window", without([](StackCallout &c) -> const Obj & { return c.unused1; })},
        {"no second unused window", without([](StackCallout &c) -> const Obj & { return c.unused2; })},
        {"no name", without([](StackCallout &c) -> const Obj & { return c.name; })},
        {"no description", without([](StackCallout &c) -> const Obj & { return c.description; })},
        {"no maker", without([](StackCallout &c) -> const Obj & { return c.maker; })},
        {"no path", without([](StackCallout &c) -> const Obj & { return c.path; })},
        {"a low window", [](InventoryWorld &, Extras &e) { e.callout.window.height = 1; }},
        {"one cell", [](InventoryWorld &w, Extras &) { w.cellCount = 1; }},
        {"visible already", [](InventoryWorld &, Extras &e) { e.callout.window.flags = 1; }},
        {"no records", [](InventoryWorld &, Extras &e) { e.records.clear(); }},
        {"no lamps", [](InventoryWorld &w, Extras &e) { e.records.clear(), w.records.erase(kLampGuid); }},
    };
    for (const char *path : {"", "one", "one+", "+", "one+two", "one+two+three", "one+two+", "one++", "one++two", "+one+two+three",
                             "one+two++three+four", "+++", "a very long folder name+another very long folder name+file.package"})
        variants.push_back({"path '" + std::string(path) + "'", pathOf(path)});
    for (const NewVariant &variant : variants) {
        CompareRoutes<StackPopup>(ctx, "callout of a stack, " + variant.name, "loaded 1", Furnished(variant),
                                  [&ctx](Tested<StackPopup> &popup, InventoryWorld &world) { UsePopup(ctx, popup, world); },
                                  kStackScript);
    }
    CompareRoutes<StackPopup>(ctx, "a stack callout without a grid", "loaded 1", Furnished({"", [](InventoryWorld &, Extras &e) {
        e.callout.Remove(e.callout.grid);
    }}), [](Tested<StackPopup> &popup, InventoryWorld &) {
        Log("attached " + N(popup.Call<bool>(6, kNoWindow, kNoWindow)));
        Log("attached " + N(popup.Call<bool>(6, &gExtras->callout.window, kNoWindow)));
        Log("detached " + N(popup.Call<bool>(7, &gExtras->callout.window, kNoWindow)));
        Log("loaded " + N(popup.CallFace<bool>(kPopupFace, 3)));
        LogPopup(popup);
        Log("gone " + N(popup.CallFace<bool>(kPopupFace, 4)));
    }, kStackScript);
}
