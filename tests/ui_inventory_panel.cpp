// Differential tests for the grid of a sim's inventory (docs/subsystems/ui-game.md, "The inventory panel"):
//   - cTSWinProcGridThumbnail       (0x14 bytes, vtable 0xddfc1c), the thumbnails' abstract base
//   - cTSWinProcGrid2               (0x160 bytes, 0xddfb34, +8 0xddfbf4, +0xc 0xddfc08), abstract
//   - cTSWinProcInventoryPanelBase  (0x17c bytes, 0xde6b28, +8 0xde6c14, +0xc 0xde6c28, +0x160 0xde6c3c), abstract
//   - cTSWinProcInventory           (0x1b0 bytes, 0xde6fec, +8 0xde7100, +0xc 0xde7114, +0x160 0xde7128)
//   - cTSWinProcInventoryThumbnail  (0x28 bytes, 0xde7150)
// tests/ui_inventory_popup.cpp has the callout and the helpers.
//
// The larger bodies of cTSWinProcGrid under these classes, which have tests of their own, are stood in for on both sides
// (InventoryStands in tests/ui_inventory_fx.h), and the logs hold the calls with an effect: a getter's calls are not in
// them, neither how many nor in which order.
//
// Narrowings:
//   - 0x667adf: a new thumbnail's item (+0x1c) is not compared: the original leaves it unset between the fields that
//     0x667b00 and 0x667b05 set. Ours says "no item"; the stood-in grid gives every new cell that before it is filled.
//   - 0x66d299: never shown an object without a kind: 0x66d303 reads its record through null.
//   - 0x66ff41: an item is never selected in a grid without visible cells: 0x6700b5 divides by their number.
//   - 0x66a81e: the last item is never taken out of a grid without a window: 0x66a996 reads the window through null.
//   - 0x668ed5: the panel is never opened or closed without the game's globals: 0x668fd4 reads them through null.
//   - 0x6695c3: a person is never asked for without the game's globals: 0x6695d8 reads them through null.
//   - 0x669113: an item without an object is never loaded without the table of definitions: 0x6691f5 reads it through null.
//
// MakeObjectPicture is no function of the game (inline in 0x66d299, SetObject), so it is declared as reached:
// testselect: src/ui/ObjectPicture.size.cpp
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcGridThumbnail+0", GridThumbnail::kOriginalVTable, &GridThumbnail::OwnVTable},
    {"cTSWinProcGrid2+0", Grid2::kOriginalVTable, &Grid2::OwnVTable},
    {"cTSWinProcGrid2+8", Grid2::kOriginalGridVTable, &Grid2::OwnGridVTable},
    {"cTSWinProcGrid2+12", Grid2::kOriginalMsgTargetVTable, &Grid2::OwnMsgTargetVTable},
    {"cTSWinProcInventoryPanelBase+0", PanelBase::kOriginalVTable, &PanelBase::OwnVTable},
    {"cTSWinProcInventoryPanelBase+8", PanelBase::kOriginalGridVTable, &PanelBase::OwnGridVTable},
    {"cTSWinProcInventoryPanelBase+12", PanelBase::kOriginalMsgTargetVTable, &PanelBase::OwnMsgTargetVTable},
    {"cTSWinProcInventoryPanelBase+352", PanelBase::kOriginalCatalogVTable, &PanelBase::OwnCatalogVTable},
    {"cTSWinProcInventory+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcInventory+8", Panel::kOriginalGridVTable, &Panel::OwnGridVTable},
    {"cTSWinProcInventory+12", Panel::kOriginalMsgTargetVTable, &Panel::OwnMsgTargetVTable},
    {"cTSWinProcInventory+352", Panel::kOriginalCatalogVTable, &Panel::OwnCatalogVTable},
    {"cTSWinProcInventoryThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kCatalogFace = 0x160, kGridFace = 8;
constexpr int16_t kSimId = InventoryWorld::kSimId;

// ---- what the thumbnails do ------------------------------------------------------------------------------------------

void FillThumbnail(GridThumbnail &thumbnail, World &world)
{
    Fill(world, thumbnail.mWindow, "window");
    Fill(world, thumbnail.mPicture, "picture");
    Fill(world, thumbnail.mButton, "button");
}
std::string Controls(const GridThumbnail &thumbnail)
{
    return Names({thumbnail.mWindow.Get(), thumbnail.mPicture.Get(), thumbnail.mButton.Get()});
}
template <class T> void Attach(Tested<T> &thumbnail, CellPanel &panel)
{
    Log("attached " + N(thumbnail.template Call<bool>(6, &panel.window, static_cast<void *>(nullptr))) + ", " +
        Controls(*thumbnail.get()));
}
template <class T> void Detach(Tested<T> &thumbnail, CellPanel &panel)
{
    gLogReleases = true;
    Log("detached " + N(thumbnail.template Call<bool>(7, &panel.window, static_cast<void *>(nullptr))));
    gLogReleases = false;
    Log(Controls(*thumbnail.get()));
}

void LogShown(const Thumbnail &thumbnail)
{
    Log("shows " + N(thumbnail.mShownObjectId) + "/" + X(static_cast<uint32_t>(thumbnail.mShownGuid)) + ", " +
        Names({thumbnail.mEnabledMask.Get(), thumbnail.mDisabledMask.Get()}));
}

// ---- what the panel does ---------------------------------------------------------------------------------------------

std::string TokenText(cITSInventoryToken *token)
{
    return token ? X(token->GetGuid()) + "/" + X(token->GetFlags()) + "/" + X(token->GetObjectId()) : "no token";
}
void LogItems(const char *name, const Panel::TokenList &tokens, const Panel::ObjectList &objects)
{
    for (size_t i = 0; i < tokens.size() || i < objects.size(); ++i)
        Log(std::string(name) + " " + Count(i) + ": " + (i < tokens.size() ? TokenText(tokens[i].Get()) : "end") + " " +
            (i < objects.size() ? NameOf(U(objects[i].Get())) : "end"));
}
void LogPanel(Tested<Panel> &panel)
{
    std::string line = "open " + N(panel->mOpen) + ", person " + N(panel.Call<int16_t>(49)) + ", " +
                       Count(panel.Call<uint32_t>(25)) + " items, empty " + N(panel.Call<bool>(48)) + ", popup " +
                       N(static_cast<bool>(panel->mPopup)) + ", selected";
    for (uint32_t id : panel->mSelectedIds) line += " " + Count(id);
    Log(line);
    LogItems("item", panel->mTokens, panel->mObjects);
    LogItems("taken", panel->mTakenTokens, panel->mTakenObjects);
}
// The callout as the panel left it. Its place and its delay are unset until it is given them.
void LogCallout(Tested<Panel> &panel)
{
    if (!panel->mPopup) return;
    const auto &popup = static_cast<const Popup &>(*panel->mPopup.Get());
    Log("callout of " + Names({popup.mObject.Get()}) + " '" + popup.mName.ToChar() + "' '" + popup.mDescription.ToChar() +
        "' in " + NameOf(U(popup.mParentWindow.mObject)) + " at " + N(popup.mAnchorX) + "," + N(popup.mAnchorY) + "," +
        N(static_cast<int32_t>(popup.mAnchorWidth)));
    if (!popup.mTriggerWindow.mObject) return;
    const Popup::Rect &avoid = popup.mAvoidRect;
    Log("beside " + N(avoid.left) + "," + N(avoid.top) + "," + N(avoid.right) + "," + N(avoid.bottom) + ", asked for by " +
        NameOf(U(popup.mTriggerWindow.mObject)) + " in " + N(static_cast<int32_t>(popup.mShowDelayMs)));
}
template <class T> void AttachGrid(Tested<T> &panel, InventoryWorld &world)
{
    WindowMessage message{};
    Log("attached " + N(panel.template Call<bool>(6, &world.grid, &message)));
}
template <class T> void DetachGrid(Tested<T> &panel, InventoryWorld &world)
{
    WindowMessage message{};
    Log("detached " + N(panel.template Call<bool>(7, &world.grid, &message)));
    Log("panel " + NameOf(U(panel->mPanel)));
}
void SetOpen(Tested<Panel> &panel, bool open, int16_t person)
{
    Log(open ? "-- open" : "-- close");
    panel.Call<void>(58, Low8(open), Low16(static_cast<uint16_t>(person)));
    LogPanel(panel);
}
void SelectCell(Tested<Panel> &panel, InventoryWorld &world, uint32_t item)
{
    Log("-- select " + N(static_cast<int32_t>(item)));
    const WindowMessage message = Message(cTSWinProcGrid::kMsgItemSelected, item);
    Log("selected " + N(panel.Call<bool>(40, &world.grid, &message)));
    LogPanel(panel);
    LogCallout(panel);
}
void GridCommand(Tested<Panel> &panel, InventoryWorld &world, uint32_t button)
{
    const WindowMessage message = Message(WindowMessage::kCommand, cTSWinProcGrid::kCommandGrid, button);
    Log("command " + X(button) + ": " + N(panel.Call<bool>(39, &world.grid, &message)));
}
void SetTaken(Tested<Panel> &panel, uint16_t id, bool taken)
{
    Log("-- " + std::string(taken ? "take " : "keep ") + N(id));
    panel.Call<void>(60, Low16(id), Low8(taken));
    LogPanel(panel);
}
void Return(Tested<Panel> &panel, uint16_t id)
{
    Log("-- return " + N(id));
    panel.Call<void>(59, Low16(id));
    LogPanel(panel);
}

// The panel from its window's start to its end: every item seen, selected, used, taken out and put back.
void WholeLife(Tested<Panel> &panel, InventoryWorld &world)
{
    AttachGrid(panel, world);
    LogPanel(panel);
    SetOpen(panel, true, kSimId);
    SetOpen(panel, true, 3); // it is open already
    GridCommand(panel, world, PanelBase::kUseButton);
    panel.Call<void>(26, 1u);
    LogPanel(panel);
    const uint32_t count = panel.Call<uint32_t>(25);
    for (uint32_t item = 0; item < count + 1; ++item) SelectCell(panel, world, item);
    GridCommand(panel, world, PanelBase::kUseButton);
    GridCommand(panel, world, 0x1004);
    GridCommand(panel, world, 0x1234);
    if (count) {
        for (const auto &object : panel->mObjects)
            if (object) Log("object " + N(static_cast<int16_t>(object->GetObjectId())));
        SetTaken(panel, 200, true);
        SetTaken(panel, 200, false);
        SetTaken(panel, 101, true);
        SetTaken(panel, 999, true);
        Return(panel, 101);
        SetTaken(panel, 101, false);
        SetTaken(panel, 201, true);
    }
    SetOpen(panel, false, 5);
    SetOpen(panel, false, 5);
    SetOpen(panel, true, kSimId);
    DetachGrid(panel, world);
    LogPanel(panel);
}

// What a class derived from the inventory, such as the game's cTSWinProcShoppingCart, may put in its table.
class DerivedTable {
public:
    explicit DerivedTable(Tested<Panel> &panel) : mTable(TableOf(panel.get())), mOwn(mTable)
    {
        std::memcpy(mSlots, mOwn, sizeof mSlots);
        mTable = mSlots;
    }
    DerivedTable(const DerivedTable &) = delete;
    DerivedTable &operator=(const DerivedTable &) = delete;
    ~DerivedTable() { mTable = mOwn; }
    template <class F> void Set(size_t slot, F *body) { mSlots[slot] = reinterpret_cast<void *>(body); }

private:
    static void **&TableOf(void *object) { return *static_cast<void ***>(object); }

    static constexpr size_t kSlots = 68;
    void **&mTable;
    void **const mOwn;
    void *mSlots[kSlots];
};
void __fastcall ResetNothing(Panel *panel) { Log("derived ResetItems, " + Count(panel->mTokens.size()) + " tokens"); }
template <bool kAnswer> bool __fastcall AnswerForItem(void *, void *, uint32_t) { return kAnswer; }

const Tweak kFurnished = [](InventoryWorld &w) { w.Furnish(); };
Variant Furnished(const std::string &name, const Tweak &tweak)
{
    return {name, [tweak](InventoryWorld &world) {
                world.Furnish();
                tweak(world);
            }};
}

} // namespace

// ---- cTSWinProcGridThumbnail -----------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcGridThumbnail_Lifetime, 0x601bcb) // and 0x601da0, 0x601ef9
{
    InventoryStands stands;
    CheckInterfaces<GridThumbnail>(ctx, "GridThumbnail", {GridThumbnail::kIID});
    CheckDeleting<GridThumbnail>(ctx, "GridThumbnail", FillThumbnail);
    CheckLifetime<GridThumbnail>(ctx, "GridThumbnail", FillThumbnail,
                                 [](const GridThumbnail &thumbnail) { Log(Controls(thumbnail)); });
}

DIFF_TEST(TSWinProcGridThumbnail_Controls, 0x75dd0a) // and 0x75de32, 0x75dcbd, 0x75dcea
{
    InventoryStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"no button", [](InventoryWorld &w) { w.tweakPanel = [](CellPanel &p) { p.Remove(p.plainButton); }; }},
        {"no picture", [](InventoryWorld &w) { w.tweakPanel = [](CellPanel &p) { p.Remove(p.plainPicture); }; }},
    };
    for (const Variant &variant : variants) {
        CompareRoutes<GridThumbnail>(ctx, "GridThumbnail, " + variant.name, "attached 1", variant.tweak,
                               [](Tested<GridThumbnail> &thumbnail, InventoryWorld &world) {
            CellPanel &panel = world.AddPanel();
            const cRZString text("a tooltip");
            Log("attached " + N(thumbnail.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
            Log("tooltip " + N(thumbnail.Member(0x75dcea, &GridThumbnail::SetTooltip, &cTSWinProcGridThumbnailAdapters::SetTooltip, &text)));
            Attach(thumbnail, panel);
            Attach(thumbnail, panel); // again
            Log("ids " + X(thumbnail.Call<uint32_t>(28)) + " " + X(thumbnail.Call<uint32_t>(29)) + ", data " +
                X(thumbnail.Call<uint32_t>(26)));
            thumbnail.Call<void>(27, Low8(true));
            thumbnail.Call<void>(27, Low8(false));
            Log("tooltip " + N(thumbnail.Member(0x75dcea, &GridThumbnail::SetTooltip, &cTSWinProcGridThumbnailAdapters::SetTooltip, &text)));
            Detach(thumbnail, panel);
        });
    }
}

DIFF_TEST(TSWinProcGridThumbnail_OnCommand, 0x75dd91)
{
    InventoryStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"no keys", [](InventoryWorld &w) { w.modifiers = 0; }},
        {"no keyboard", [](InventoryWorld &w) { w.keyboardObj = nullptr; }},
        {"no window manager", [](InventoryWorld &w) {
             w.cells.Set(0x10cc2e4, nullptr);
             w.services.clear();
         }},
        {"no button", [](InventoryWorld &w) { w.tweakPanel = [](CellPanel &p) { p.Remove(p.button); }; }},
        {"the button has no parent", [](InventoryWorld &w) {
             w.tweakPanel = [](CellPanel &p) { p.button.window.parent = nullptr; };
         }},
        {"the cell has no parent", [](InventoryWorld &w) {
             w.tweakPanel = [](CellPanel &p) { p.window.parent = nullptr; };
         }},
    };
    for (const Variant &variant : variants) {
        CompareRoutes<Thumbnail>(ctx, "click, " + variant.name, "attached 1", variant.tweak,
                           [](Tested<Thumbnail> &thumbnail, InventoryWorld &world) {
            CellPanel &panel = world.AddPanel();
            Attach(thumbnail, panel);
            thumbnail->SetItemIndex(0x71);
            Log("item " + X(thumbnail.Call<uint32_t>(25)));
            const uint32_t clicks[][2] = {{GridThumbnail::kCommandButtonClick, 0xa003},
                                          {GridThumbnail::kCommandButtonClick, 3},
                                          {GridThumbnail::kCommandButtonClick + 1, 0xa003}};
            for (const auto &click : clicks) {
                WindowMessage message = Message(WindowMessage::kCommand, click[0], click[1]);
                Log("click " + X(click[1]) + ": " + N(thumbnail.Call<bool>(13, &panel.window, &message)));
            }
        });
    }
}

// ---- cTSWinProcInventoryThumbnail ------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcInventoryThumbnail_Lifetime, 0x667adf) // and 0x668109, 0x6683b4, 0x66b734
{
    InventoryStands stands;
    const auto fill = [](Thumbnail &thumbnail, World &world) {
        FillThumbnail(thumbnail, world);
        Fill(world, thumbnail.mEnabledMask, "enabledMask");
        Fill(world, thumbnail.mDisabledMask, "disabledMask");
    };
    CheckInterfaces<Thumbnail>(ctx, "InventoryThumbnail", {Thumbnail::kIID, GridThumbnail::kIID});
    CheckDeleting<Thumbnail>(ctx, "InventoryThumbnail", fill);
    CheckLifetime<Thumbnail>(ctx, "InventoryThumbnail", fill, [](const Thumbnail &thumbnail) {
        Log(Controls(thumbnail));
        LogShown(thumbnail);
    });
    const cRZAutoRefCount<Thumbnail> created(new Thumbnail);
    Expect(ctx, kNoItem, created->GetItemId(), "a new thumbnail's item");
}

DIFF_TEST(TSWinProcInventoryThumbnail_SetObject, 0x66d299) // and 0x66f0b8, 0x66fe5b
{
    InventoryStands stands;
    using Pictures = InventoryWorld::Pictures;
    const auto panels = [](std::function<void(CellPanel &)> tweak) {
        return [tweak](InventoryWorld &w) { w.tweakPanel = tweak; };
    };
    const Variant variants[] = {
        Furnished("as it is", kAsItIs),
        Furnished("a scene", [](InventoryWorld &w) { w.pictures = Pictures::kScene; }),
        Furnished("no pictures", [](InventoryWorld &w) { w.pictures = Pictures::kNone; }),
        Furnished("no package", [](InventoryWorld &w) { w.Kind(kLampGuid).file = nullptr; }),
        Furnished("no picture service", [](InventoryWorld &w) { w.havePictureService = false; }),
        Furnished("no UI services", [](InventoryWorld &w) { w.cells.Set(0x10cc2a0, nullptr); }),
        Furnished("an image already", panels([](CellPanel &p) { p.picture.image = &p.enabledImage; })),
        Furnished("no picture", panels([](CellPanel &p) { p.Remove(p.picture); })),
        Furnished("no button", panels([](CellPanel &p) { p.Remove(p.button); })),
        Furnished("no frame", panels([](CellPanel &p) { p.Remove(p.frame); })),
        Furnished("no masks", panels([](CellPanel &p) { p.Remove(p.enabledMask), p.Remove(p.disabledMask); })),
        Furnished("empty masks", panels([](CellPanel &p) { p.enabledMask.image = p.disabledMask.image = nullptr; })),
    };
    for (const Variant &variant : variants) {
        CompareRoutes<Thumbnail>(ctx, "SetObject, " + variant.name, "attached 1", variant.tweak,
                           [](Tested<Thumbnail> &thumbnail, InventoryWorld &world) {
            const cRZString text("a tooltip");
            const auto show = [&](const char *what, Item *item, bool enabled, bool refresh) {
                Log(std::string("-- ") + what);
                thumbnail.Member(0x66d299, &Thumbnail::SetObject, item ? item->As<cITSObject>() : nullptr, enabled, refresh, &text);
                LogShown(*thumbnail.get());
            };
            Item &lamp = world.ObjectWithId(101);
            Item &secondLamp = world.AddObject("secondLamp", 102, &world.Kind(kLampGuid));
            Item &chair = world.AddObject("chair", 101, &world.Kind(kChairGuid)); // the lamp's id
            show("before the window", &lamp, true, false);
            CellPanel &panel = world.AddPanel();
            Log("attached " + N(thumbnail.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
            Attach(thumbnail, panel);
            LogShown(*thumbnail.get());
            show("a lamp", &lamp, true, false);
            show("the same", &lamp, false, false);
            show("the same anew", &lamp, false, true);
            show("another of the kind", &secondLamp, false, false);
            show("the first", &lamp, true, false);
            show("another kind with the id", &chair, true, false);
            show("nothing", nullptr, true, false);
            show("nothing anew", nullptr, true, true);
            show("the chair again", &chair, false, false);
            Detach(thumbnail, panel);
            LogShown(*thumbnail.get());
        });
    }
}

// ---- cTSWinProcGrid2 -------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcGrid2_Lifetime, 0x601ba5) // the destructors are cTSWinProcGrid's
{
    InventoryStands stands;
    CheckInterfaces<Grid2>(ctx, "Grid2", {cITSWinProcGrid::kIID, cIGZMessageTarget::kIid});
    CheckDeleting<Grid2>(ctx, "Grid2", [](Grid2 &grid, World &world) { Fill(world, grid.mWindow, "window"); });
    CheckLifetime<Grid2>(
        ctx, "Grid2", [](Grid2 &grid, World &world) { Fill(world, grid.mWindow, "window"); },
        [](const Grid2 &grid) { Log("flags " + X(grid.mFlags) + ", " + Count(grid.mCells.size()) + " cells"); });
}

namespace {

// What CreateThumbnail may answer: only its interfaces and its window are looked at.
struct FakeThumbnail : Obj {
    void *slots[kSlots];
    explicit FakeThumbnail(Obj *window) : Obj("fakeThumbnail")
    {
        std::copy(table, table + kSlots, slots);
        vt = slots;
        table[1] = window; // +8 of a thumbnail
    }
};
FakeThumbnail *gFakeThumbnail = nullptr;
void *__fastcall MakeFakeThumbnail(void *) { return gFakeThumbnail; }

} // namespace

DIFF_TEST(TSWinProcGrid2_CreateCell, 0x746c48)
{
    InventoryStands stands;
    for (int answers = 0; answers < 8; ++answers) {
        for (bool loads : {true, false}) {
            const std::string what = "CreateCell " + N(answers) + N(loads);
            CompareRoutes<Panel>(ctx, what, "cell", kAsItIs, [&](Tested<Panel> &panel, InventoryWorld &world) {
                DerivedTable derived(panel);
                derived.Set(46, &MakeFakeThumbnail);
                FakeThumbnail thumbnail((answers & 1) ? &world.header0 : nullptr);
                Obj procedure("procedure");
                procedure.On<6, 2>([](const uint32_t *) { return 1u; });
                if (answers & 2) thumbnail.faces[cIGZWinProc::kIid] = &procedure;
                if (answers & 4) thumbnail.faces[1] = &thumbnail;
                gFakeThumbnail = &thumbnail;
                world.scriptsLoad = loads;
                panel->mThumbnailScriptId = 0x1234;
                {
                    Obj before("before");
                    Grid2::GridCell cell;
                    cell.mWindow = before.As<ifaces::cIGZWin>();
                    cell.mWinProc = before.As<cIGZWinProc>();
                    const bool made = panel.Call<bool>(28, &world.grid, &cell);
                    Log("cell " + N(made) + ", " + Names({cell.mWindow.Get(), cell.mWinProc.Get()}) + ", " + N(before.refs));
                }
                Log("references " + N(thumbnail.refs) + N(procedure.refs));
            });
        }
    }
}

// ---- cTSWinProcInventoryPanelBase ------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcInventoryPanelBase_Lifetime, 0x667a38) // and 0x6680f2, 0x668392, 0x66b6cf
{
    InventoryStands stands;
    CheckInterfaces<PanelBase>(ctx, "InventoryPanelBase",
                               {cITSWinProcRewardsCatalog::kIID, PanelBase::kUnidentifiedCatalogIID, cITSWinProcGrid::kIID,
                                Panel::kIID});
    const auto fill = [](PanelBase &panel, World &world) { Fill(world, panel.mWindow, "window"); };
    CheckDeleting<PanelBase>(ctx, "InventoryPanelBase", fill);
    CheckLifetime<PanelBase>(ctx, "InventoryPanelBase", fill, [](const PanelBase &panel) {
        Log("flags " + X(panel.mFlags) + ", enabled " + N(panel.mItemsEnabled) + ", panel " + X(U(panel.mPanel)) + ", open " +
            N(panel.mOpen) + ", person " + N(panel.mPersonId));
        for (uint32_t id : panel.mNotifications.mIds) Log("told of " + X(id));
    }, 0x5678);
}

DIFF_TEST(TSWinProcInventoryPanelBase_Window, 0x66f08e) // and 0x669a0c, 0x66fe34, 0x66ff36, 0x66bbbb, 0x66e3d8, 0x66a380
{
    InventoryStands stands;
    CompareRoutes<PanelBase>(ctx, "PanelBase window", "attached 1", kAsItIs, [](Tested<PanelBase> &panel, InventoryWorld &world) {
        world.cellCount = 0;
        const auto send = [&](uint32_t id) {
            WindowMessage message = Message(id);
            Log("message " + X(id) + ": " + N(panel.Call<bool>(3, &world.grid, &message)));
        };
        const auto catalog = [&] {
            panel.CallFace<void>(kGridFace, 3);
            panel.CallFace<void>(kCatalogFace, 3);
            panel.CallFace<void>(kCatalogFace, 4, 5u);
            panel.CallFace<void>(kCatalogFace, 5, Low8(true));
            panel.CallFace<void>(kCatalogFace, 5, Low8(false));
            Log("available " + N(panel.CallFace<bool>(kCatalogFace, 7)));
            for (uint32_t expanded : {0u, 1u, 2u}) {
                panel->mExpanded = expanded;
                Log("expanded " + N(panel.CallFace<bool>(kCatalogFace, 8)));
            }
            panel->mExpanded = 0;
        };
        Log("attached " + N(panel.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
        catalog();
        AttachGrid(panel, world);
        catalog();
        world.grid.flags = 1; // visible again
        send(PanelBase::kMsgLayoutChanged);
        send(cTSWinProcGrid::kMsgScrollbarChanged);
        send(0x1234);
        world.root.flags = 0; // not visible any more
        send(PanelBase::kMsgLayoutChanged);
        world.root.flags = 1, world.grid.flags = 0;
        send(PanelBase::kMsgLayoutChanged);
        panel.Call<void>(41);
        DetachGrid(panel, world);
    });
}

DIFF_TEST(TSWinProcInventoryPanelBase_Person, 0x6695c3) // and 0x669d9f, 0x66b82e, 0x669307, 0x66a36c, 0x669646, 0x66d714
{
    InventoryStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"nobody there", [](InventoryWorld &w) { w.byId.clear(); }},
        {"no person", [](InventoryWorld &w) { w.sim.faces.clear(); }},
        {"no inventory", [](InventoryWorld &w) { w.sim.inventory = nullptr; }},
        {"no wants", [](InventoryWorld &w) { w.wantsObj = nullptr; }},
        {"no objects", [](InventoryWorld &w) { w.persons.clear(); }},
    };
    for (const Variant &variant : variants) {
        CompareRoutes<PanelBase>(ctx, "person, " + variant.name, "person 40", variant.tweak,
                           [](Tested<PanelBase> &panel, InventoryWorld &world) {
            Log("empty " + N(panel.Call<bool>(48)));
            world.byId[-3] = &world.otherSim;
            for (int16_t id : {kSimId, int16_t{41}, int16_t{-3}, int16_t{0}}) {
                panel.Call<void>(50, Low16(static_cast<uint16_t>(id)));
                Log("person " + N(panel.Call<int16_t>(49)) + ": " + NameOf(U(panel.Call<cITSPerson *>(51))));
                Log("inventory " + N(panel.Call<cITSInventory *>(52) != nullptr));
            }
            panel.Call<void>(55);
            world.sim.records[0x2001] = 0xfff0;
            Log("object " + X(panel.Call<uint32_t>(56, &world.sim.person, 0x2001u)));
            Log("object " + X(panel.Call<uint32_t>(56, static_cast<void *>(nullptr), 0x2001u)));
        });
    }
    // Without the services RecheckWants does nothing.
    for (bool globals : {true, false}) {
        CompareRoutes<PanelBase>(ctx, "wants without services", "after", kAsItIs,
                           [globals](Tested<PanelBase> &panel, InventoryWorld &world) {
            if (globals) {
                world.objectsObj = nullptr;
            } else {
                world.cells.Set(0x10cc288, nullptr);
            }
            panel.Call<void>(55);
            Log("after");
        });
    }
}

DIFF_TEST(TSWinProcInventoryPanelBase_Buttons, 0x66e941) // and 0x66d090, 0x66a38b, 0x66a398
{
    InventoryStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"enabled", [](InventoryWorld &w) { w.useButton.window.flags = 2; }},
        {"in both halves", [](InventoryWorld &w) { w.expandedButton.window.id = 0x100a; }},
        {"no collapsed controls", [](InventoryWorld &w) { w.grid.children = {&w.expanded}; }},
        {"no expanded controls", [](InventoryWorld &w) { w.grid.children = {&w.collapsed}; }},
        {"no button", [](InventoryWorld &w) { w.collapsed.children.clear(); }},
    };
    for (const Variant &variant : variants) {
        CompareRoutes<PanelBase>(ctx, "buttons, " + variant.name, "attached 1", variant.tweak,
                           [](Tested<PanelBase> &panel, InventoryWorld &world) {
            panel.Call<void>(57); // no window yet
            AttachGrid(panel, world);
            for (int state = 0; state < 4; ++state) {
                panel.Call<void>(47, Low8((state & 1) != 0));
                if (state == 2) panel->mSelectedIds.insert(3);
                Log("locked " + N(panel.Call<bool>(53, 1u)) + ", usable " + N(panel.Call<bool>(54, 1u)));
                panel.Call<void>(57);
            }
            DetachGrid(panel, world);
        });
    }
}

// ---- cTSWinProcInventory ---------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcInventory_Lifetime, 0x667902) // and 0x667fe3, 0x66834e, 0x66b63d
{
    InventoryStands stands;
    CheckInterfaces<Panel>(ctx, "Inventory",
                           {Panel::kIID, cITSWinProcRewardsCatalog::kIID, PanelBase::kUnidentifiedCatalogIID,
                            cITSWinProcGrid::kIID});
    const auto fill = [](Panel &panel, World &world) {
        Fill(world, panel.mWindow, "window");
        Fill(world, panel.mPopup, "popup");
        const auto addTo = [&world](auto &list, const char *name) {
            list.emplace_back();
            Fill(world, list.back(), name);
        };
        for (const char *name : {"objectA", "objectB"}) addTo(panel.mObjects, name);
        addTo(panel.mTakenObjects, "takenObject");
        addTo(panel.mTakenTokens, "takenToken");
        addTo(panel.mTokens, "token");
    };
    CheckDeleting<Panel>(ctx, "Inventory", fill);
    CheckLifetime<Panel>(ctx, "Inventory", fill, [](const Panel &panel) {
        Log("flags " + X(panel.mFlags) + ", panel " + X(U(panel.mPanel)) + ", " +
            Count(panel.mTakenObjects.size() + panel.mTakenTokens.size() + panel.mTokens.size() + panel.mObjects.size()) +
            " items, popup " + NameOf(U(panel.mPopup.Get())));
    }, 0x5678);
}

// Every slot of the class, called directly or by the others on an object of each side: also OnGenMessage6 0x66fdae,
// GetItemCount 0x669e64, OnGridCommand 0x66f513, OnItemSelected 0x66ff41, CreateThumbnail 0x66955f, SetItemTaken
// 0x66a81e, LoadItems 0x66a3d7, ResetItems 0x66908f, Open 0x66aec2, Close 0x66ae33, ReleaseItems 0x668ed5,
// ClearTakenItems 0x668d96, and LoadItem 0x669113 inside LoadItems.
DIFF_TEST(TSWinProcInventory_WholeLife, 0x66d723)
{
    InventoryStands stands;
    using Pictures = InventoryWorld::Pictures;
    std::vector<Variant> variants = {
        Furnished("as it is", kAsItIs),
        {"nothing carried", kAsItIs},
        Furnished("one cell", [](InventoryWorld &w) { w.cellCount = 1; }),
        Furnished("many cells", [](InventoryWorld &w) { w.cellCount = 9; }),
        Furnished("no header", [](InventoryWorld &w) { w.headerOf[0] = nullptr; }),
        Furnished("no item area", [](InventoryWorld &w) { w.thumbsOf[0] = nullptr; }),
        Furnished("the callout's script has no window", [](InventoryWorld &w) {
            w.scripts.clear();
            w.makePanel = [&w] { return w.panels.size() < w.cellCount ? &w.AddPanel().window : nullptr; };
        }),
        Furnished("no scene", [](InventoryWorld &w) { w.pictures = Pictures::kNone; }),
        Furnished("nobody there", [](InventoryWorld &w) { w.byId.erase(kSimId); }),
        Furnished("no inventory", [](InventoryWorld &w) { w.sim.inventory = nullptr; }),
        Furnished("no bridge", [](InventoryWorld &w) { w.bridgeObj = nullptr; }),
        Furnished("no simulation", [](InventoryWorld &w) { w.cells.Set(0x10cc290, nullptr); }),
        Furnished("no texts", [](InventoryWorld &w) { w.textsObj = nullptr; }),
        Furnished("no kinds", [](InventoryWorld &w) { w.records.clear(); }),
        Furnished("no master", [](InventoryWorld &w) { w.Kind(kChairGuid).master = nullptr; }),
        Furnished("no definition", [](InventoryWorld &w) { w.Kind(kChairGuid).definitionObj = nullptr; }),
        Furnished("another master", [](InventoryWorld &w) { w.Kind(kChairGuid).master = &w.Kind(kLampGuid); }),
        Furnished("records of an object that is gone", [](InventoryWorld &w) { w.sim.records[0x2001] = 77; }),
        Furnished("in the world", [](InventoryWorld &w) { w.ObjectWithId(101).available = true; }),
        Furnished("a delete tree", [](InventoryWorld &w) { w.ObjectWithId(101).deleteTree = 0x1234; }),
    };
    for (int32_t type : {2, 0x10, 0x11, 1, 0xf, 0x12}) {
        variants.push_back(Furnished("type " + N(type), [type](InventoryWorld &w) {
            w.Kind(kChairGuid).definition.fields[9] = type;
        }));
    }
    for (const Variant &variant : variants) {
        CompareRoutes<Panel>(ctx, "inventory, " + variant.name, "detached 1", variant.tweak, WholeLife);
    }
    CompareRoutes<Panel>(ctx, "inventory, expanded", "detached 1", kFurnished, [](Tested<Panel> &panel, InventoryWorld &world) {
        panel->mExpanded = 1;
        WholeLife(panel, world);
    });
    CompareRoutes<Panel>(ctx, "inventory, locked", "detached 1", kFurnished, [](Tested<Panel> &panel, InventoryWorld &world) {
        panel.Call<void>(47, 0u);
        WholeLife(panel, world);
    });
    CompareRoutes<Panel>(ctx, "inventory without a window", "open 1", kFurnished, [](Tested<Panel> &panel, InventoryWorld &) {
        SetOpen(panel, true, kSimId);
        panel.CallFace<void>(kCatalogFace, 6, 0);
        SetOpen(panel, false, kSimId);
    });
}

DIFF_TEST(TSWinProcInventory_SelectItem, 0x66ddeb)
{
    InventoryStands stands;
    CompareRoutes<Panel>(ctx, "SelectItem", "selected 1", kFurnished, [](Tested<Panel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        for (int32_t item : {1, 0, 4, 99, -1, 2, -7}) {
            Log("-- item " + N(item));
            panel.CallFace<void>(kCatalogFace, 6, item);
            LogPanel(panel);
        }
        // The first item can be used as well.
        SelectCell(panel, world, 0);
        GridCommand(panel, world, PanelBase::kUseButton);
        // A click on a selected item with Ctrl held lets go of it.
        SelectCell(panel, world, 1);
        const WindowMessage message = Message(cTSWinProcGrid::kMsgItemSelected, 1, 2);
        Log("selected " + N(panel.Call<bool>(40, &world.grid, &message)));
        LogPanel(panel);
        DetachGrid(panel, world);
        Log("selected " + N(panel.Call<bool>(40, &world.grid, &message))); // no window
    });
    CompareRoutes<Panel>(ctx, "a callout that doesn't load at first", "selected 0", kFurnished,
                         [](Tested<Panel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        world.scriptsLoad = false;
        SelectCell(panel, world, 0);
        world.scriptsLoad = true;
        SelectCell(panel, world, 1);
        // The grid counts more visible cells than it has: the callout has nothing to stand beside.
        panel->mVisibleCellCount = 5;
        for (uint32_t item : {3u, 4u, 2u}) SelectCell(panel, world, item);
        DetachGrid(panel, world);
    });
    // A derived class may say of each item whether it is locked and whether it can be used.
    CompareRoutes<Panel>(ctx, "locked and usable items", "selected 0", kFurnished, [](Tested<Panel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        for (int state = 0; state < 4; ++state) {
            DerivedTable derived(panel);
            derived.Set(53, (state & 1) ? &AnswerForItem<true> : &AnswerForItem<false>);
            derived.Set(54, (state & 2) ? &AnswerForItem<true> : &AnswerForItem<false>);
            SelectCell(panel, world, 1);
        }
        DetachGrid(panel, world);
    });
    // SelectItem selects one item only, also where several can be.
    CompareRoutes<Panel>(ctx, "one of several", "selected 1", kFurnished, [](Tested<Panel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        panel->SetSelectionMode(3);
        SelectCell(panel, world, 0);
        SelectCell(panel, world, 2);
        panel.CallFace<void>(kCatalogFace, 6, 1);
        LogPanel(panel);
        DetachGrid(panel, world);
    });
    CompareRoutes<Panel>(ctx, "items of somebody who is gone", "selected 0", kFurnished,
                         [](Tested<Panel> &panel, InventoryWorld &world) {
        world.cellCount = 1;
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        world.byId.erase(kSimId);
        for (uint32_t item : {0u, 1u}) SelectCell(panel, world, item);
        DetachGrid(panel, world);
    });
}

DIFF_TEST(TSWinProcInventory_Return, 0x668502)
{
    InventoryStands stands;
    const Variant variants[] = {
        Furnished("as it is", kAsItIs),
        Furnished("no records", [](InventoryWorld &w) { w.sim.newRecord = 0; }),
        Furnished("a full inventory", [](InventoryWorld &w) { w.items.isFull = true; }),
        Furnished("an empty inventory", [](InventoryWorld &w) { w.TakeEverythingOut(); }),
        Furnished("no bridge", [](InventoryWorld &w) { w.bridgeObj = nullptr; }),
        Furnished("another master", [](InventoryWorld &w) { w.Kind(kLampGuid).master = &w.Kind(kChairGuid); }),
        Furnished("a negative id", [](InventoryWorld &w) {
            w.ObjectWithId(101).id = 0xff00;
            w.sim.records[0x2001] = 0xff00;
            w.byId[-0x100] = w.byId[101];
        }),
    };
    for (const Variant &variant : variants) {
        CompareRoutes<Panel>(ctx, "return, " + variant.name, "-- return", variant.tweak,
                       [](Tested<Panel> &panel, InventoryWorld &world) {
            Item &visitor = world.AddObject("visitor", 0x8001, &world.Kind(kLampGuid));
            AttachGrid(panel, world);
            SetOpen(panel, true, kSimId);
            const uint16_t lamp = world.sim.records[0x2001];
            for (uint16_t id : {visitor.id, lamp, uint16_t{999}}) Return(panel, id);
            SetTaken(panel, lamp, true);
            SetTaken(panel, visitor.id, true);
            Return(panel, lamp);
            Return(panel, visitor.id);
            panel.Call<void>(50, 0u); // nobody's
            Return(panel, visitor.id);
            DetachGrid(panel, world);
        });
    }
    CompareRoutes<Panel>(ctx, "return without globals", "-- return", kFurnished, [](Tested<Panel> &panel, InventoryWorld &world) {
        world.cells.Set(0x10cc288, nullptr);
        Return(panel, 101);
    });
    // The game changed the flags of a token that is out.
    CompareRoutes<Panel>(ctx, "a hidden token comes back", "-- return", kFurnished, [](Tested<Panel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        SetTaken(panel, 101, true);
        panel->mTakenTokens.at(0)->SetFlags(Panel::kTokenTaken);
        Return(panel, 101);
        SetTaken(panel, 101, true);
        panel->mTakenTokens.at(0)->SetFlags(Panel::kTokenTaken);
        SetTaken(panel, 101, false);
        DetachGrid(panel, world);
    });
    // Taken items are forgotten when the items are listed anew, and with the window, whatever a derived class's ResetItems
    // (slot 63) does.
    CompareRoutes<Panel>(ctx, "forget what is taken", "taken 0", kFurnished, [](Tested<Panel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        SetTaken(panel, 101, true);
        panel.Call<void>(61);
        LogPanel(panel);
        panel.CallFace<void>(kGridFace, 3); // their objects
        SetTaken(panel, static_cast<uint16_t>(panel->mObjects.at(0)->GetObjectId()), true);
        DerivedTable derived(panel);
        derived.Set(63, &ResetNothing);
        DetachGrid(panel, world);
        LogPanel(panel);
    });
    // Whatever is taken last tells the panel that nothing is left.
    CompareRoutes<Panel>(ctx, "take the last", "post to root", [](InventoryWorld &w) {
        w.AddKind(kLampGuid, "lampKind", 0x51);
        w.AddObject("lamp", 101, &w.Kind(kLampGuid));
        w.sim.records[0x2001] = 101;
        w.AddItem(kLampGuid, 1, 0x2001);
    }, [](Tested<Panel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        SetTaken(panel, 101, true);
        SetTaken(panel, 101, false);
        world.grid.parent = nullptr;
        SetTaken(panel, 101, false);
        DetachGrid(panel, world);
        SetTaken(panel, 101, false);
    });
}

DIFF_TEST(TSWinProcInventory_DeleteItemObject, 0x668ae3)
{
    InventoryStands stands;
    const Variant variants[] = {
        Furnished("as it is", kAsItIs),
        Furnished("no tree", [](InventoryWorld &w) { w.ObjectWithId(101).deleteTree = 0; }),
        Furnished("in the world", [](InventoryWorld &w) { w.ObjectWithId(101).available = true; }),
        Furnished("nobody there", [](InventoryWorld &w) { w.byId.erase(kSimId); }),
        Furnished("no inventory", [](InventoryWorld &w) { w.sim.inventory = nullptr; }),
    };
    for (const Variant &variant : variants) {
        const Tweak build = [&variant](InventoryWorld &w) {
            variant.tweak(w);
            if (variant.name != "no tree") w.ObjectWithId(101).deleteTree = 0x1234;
        };
        CompareRoutes<Panel>(ctx, "DeleteItemObject, " + variant.name, "-- token 3", build,
                       [](Tested<Panel> &panel, InventoryWorld &world) {
            panel.Call<void>(50, Low16(kSimId));
            Item &lamp = world.ObjectWithId(101);
            for (uint32_t i : {0u, 5u, 9u, 3u}) {
                Log("-- token " + Count(i));
                panel.Call<void>(62, &lamp, world.items.list[i].Get());
            }
            cITSInventoryToken *const stranger = cTSInventoryToken::Create();
            stranger->AddRef();
            panel.Call<void>(62, &lamp, stranger);
            stranger->Release();
            panel.Call<void>(62, static_cast<void *>(nullptr), world.items.list[0].Get());
        });
    }
}

DIFF_TEST(TSWinProcInventory_Cells, 0x66e0a3) // and 0x66a30e, 0x668ffa, 0x668433
{
    InventoryStands stands;
    CompareRoutes<Panel>(ctx, "cells of other kinds", "filled 0", kFurnished, [](Tested<Panel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        SetOpen(panel, true, kSimId);
        Obj procedure("procedure");
        Panel::GridCell empty, other, first = panel->mCells[0];
        other.mWindow = world.header0.As<ifaces::cIGZWin>();
        other.mWinProc = procedure.As<cIGZWinProc>();
        for (Panel::GridCell *cell : {&empty, &other, &first}) {
            for (uint32_t item : {0u, 5u, 6u, 0xffffffffu}) Log("filled " + N(panel.Call<bool>(27, cell, item)));
            panel.Call<void>(35, cell);
            Log("filled " + N(panel.Call<bool>(27, cell, 0u)));
        }
        panel->mCells.push_back(other);
        panel->mCells.push_back(empty);
        panel->mVisibleCellCount = 5;
        SetOpen(panel, false, 0);
        panel->mCells.resize(3);
        DetachGrid(panel, world);
    });
    CompareRoutes<Panel>(ctx, "AppendItem", "appended 0", kFurnished, [](Tested<Panel> &panel, InventoryWorld &world) {
        cITSObject *const lamp = world.ObjectWithId(101).As<cITSObject>();
        cITSInventoryToken *const token = world.items.list[0].Get();
        cITSInventoryToken *const tokens[] = {token, nullptr, token, nullptr};
        cITSObject *const objects[] = {lamp, lamp, nullptr, nullptr};
        for (int i = 0; i < 4; ++i)
            Log("appended " + N(panel.Member(0x668433, &Panel::AppendItem, &cTSWinProcInventoryAdapters::AppendItem, tokens[i],
                                             objects[i])));
        LogPanel(panel);
    });
}

DIFF_TEST(TSWinProcInventory_ItemText, 0x669e7f)
{
    InventoryStands stands;
    // The clothes' categories, their number and their price; and the priced thing's.
    for (int16_t category : {0, 1, 2, 3, 4, 5, 6, 7, 10, 11, 12, -1}) {
        const Tweak build = [category](InventoryWorld &w) {
            w.AddKind(kClothesGuid, "clothesKind", 0x53);
            w.AddKind(kPricedGuid, "pricedKind", 0x54);
            std::vector<int16_t> clothes(static_cast<size_t>(13 + 8 * 3 + (category & 7)), 0);
            clothes[1] = static_cast<int16_t>(category - 2), clothes[2] = static_cast<int16_t>(category * 1000);
            clothes[10] = category;
            w.AddItem(kClothesGuid, 1, 0, clothes);
            w.AddItem(kPricedGuid, 1, 0, {0, category, static_cast<int16_t>(-category)});
            w.AddItem(kClothesGuid, 1, 0, {0, 1});
        };
        CompareRoutes<Panel>(ctx, "clothes of category " + N(category), "text", build,
                       [](Tested<Panel> &panel, InventoryWorld &world) {
            AttachGrid(panel, world);
            SetOpen(panel, true, kSimId);
            SelectCell(panel, world, 0);
            for (uint32_t id : {0u, 1u}) SelectCell(panel, world, id);
            LogPanel(panel);
            if (panel->mPopup) CallSlot<void>(panel->mPopup->GetPopup(), 6); // its texts
            DetachGrid(panel, world);
        });
    }
    // No definitions: the objects are there already.
    CompareRoutes<Panel>(ctx, "clothes without definitions", "lamp.name", [](InventoryWorld &w) {
        w.Furnish();
        w.TakeEverythingOut();
        w.AddItem(kClothesGuid, 1, 0x2001);
    }, [](Tested<Panel> &panel, InventoryWorld &world) {
        AttachGrid(panel, world);
        world.definitionsObj = nullptr;
        SetOpen(panel, true, kSimId);
        SetOpen(panel, false, 0);
        DetachGrid(panel, world);
    });
}
