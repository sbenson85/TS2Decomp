// Differential tests for the neighbourhood view's catalog of families without a home (docs/subsystems/ui-game.md, "The
// family catalog"):
//   - cTSWinProcFamilyCatalog (0x1a8 bytes, vtables 0xddae7c, +8 0xddaf38, +0xc 0xddaf4c, +0x160 0xddaf60, +0x164 0xddaf7c,
//     +0x168 0xddafa0)
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it, in the world of tests/ui_winproc_family_catalog_fx.h. The cells and the description are the
// original's on the original's side and ours on ours; tests/ui_winproc_family_description.cpp tests them.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked. All functions here.
//   - 0x5d6d22 leaves +0x184 (mSelected) unset (0x5d6db2 stores +0x180, 0x5d6db9 goes on at +0x188), ours starts with no
//     family: every scenario sets it first. 0x5d6e70 leaves a new cell's family and selection (+0xc, +0x10) unset (its
//     stores start at +0x14, 0x5d6e9c), ours clears them: Open sets them on both sides.
//   - 0x5d88c5 (OnGridCommand) does not end for a family with a member who is no neighbour (0x5d8a24 to 0x5d8a5d): each
//     member here is one.
//   - The grid's 0x747151, 0x7479f0, 0x74892f, 0x748c31, 0x748b8a and 0x748af4 and the popup's 0x748f02, 0x748f39,
//     0x748fa8, 0x7495da, 0x748ffe, 0x74955a, 0x7495a7 and 0x74965d, which have tests of their own, are stood in on both
//     sides.
#include "ui_winproc_family_catalog_fx.h"
#include "vt_pairs.h"

#include "rz/cRZMessage2Standard.h"

using namespace catfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcFamilyCatalog+0", Catalog::kOriginalVTable, &Catalog::OwnVTable},
    {"cTSWinProcFamilyCatalog+8", Catalog::kOriginalGridVTable, &Catalog::OwnGridVTable},
    {"cTSWinProcFamilyCatalog+12", Catalog::kOriginalMsgTargetVTable, &Catalog::OwnMsgTargetVTable},
    {"cTSWinProcFamilyCatalog+352", Catalog::kOriginalFaceVTable, &Catalog::OwnFaceVTable},
    {"cTSWinProcFamilyCatalog+356", Catalog::kOriginalPanelVTable, &Catalog::OwnPanelVTable},
    {"cTSWinProcFamilyCatalog+360", Catalog::kOriginalMsgTarget2VTable, &Catalog::OwnMsgTarget2VTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kFace = 0x160, kPanel = 0x164, kTarget = 0x168;
constexpr uint32_t kSelectFamily = 0x5d7e6a, kShowDescription = 0x5d8395;

// ---- the base grid -----------------------------------------------------------------------------------------------------

bool gGridHandles = false;

void __fastcall StandUpdateLayout(cITSWinProcGrid *face, void *)
{
    auto *const catalog = reinterpret_cast<Catalog *>(U(face) - 8);
    std::string line = "grid.UpdateLayout for " + N(I(CallSlot<uint32_t>(catalog, 25))) + ":";
    for (int16_t id : catalog->mFamilyIds) line += " " + N(id);
    Log(line);
}
void __fastcall StandSetPage(cTSWinProcGrid *, void *, uint32_t page) { Log("grid.SetPage(" + N(I(page)) + ")"); }
bool __fastcall StandAttached(cTSWinProcGrid *grid, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    std::string line = "grid attached to " + NameOf(U(window)) + " by " + X(message->id) + ", layouts";
    for (int i = 0; i < 2; ++i)
        line += " " + N(I(grid->mRows[i])) + "/" + N(I(grid->mMaxCells[i])) + "/" + N(grid->mThumbMarginX[i]) + "/" +
                N(grid->mThumbMarginY[i]);
    Log(line);
    return gGridHandles;
}
bool GridAnswer(const char *what, ifaces::cIGZWin *window, const WindowMessage *message)
{
    Log(std::string("grid.") + what + "(" + NameOf(U(window)) + "," + X(message->id) + "," +
        X(static_cast<uint32_t>(message->param1)) + "," + X(static_cast<uint32_t>(message->param2)) + ")");
    return gGridHandles;
}
bool __fastcall StandDetached(cTSWinProcGrid *, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return GridAnswer("detached", window, message);
}
bool __fastcall StandCommand(cTSWinProcGrid *, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return GridAnswer("OnCommand", window, message);
}
bool __fastcall StandGridCommand(cTSWinProcGrid *, void *, ifaces::cIGZWin *window, const WindowMessage *message)
{
    return GridAnswer("OnGridCommand", window, message);
}

// ---- the popup of the description --------------------------------------------------------------------------------------

Description *DescriptionOf(cITSWinProcPopup *face) { return static_cast<Description *>(static_cast<cTSWinProcPopup *>(face)); }
void LogPopup(cITSWinProcPopup *face, const std::string &what)
{
    const Description &description = *DescriptionOf(face);
    Log("popup." + what + " with " + NameOf(U(description.mFamily.Get())) + ", over " +
        NameOf(U(description.mParentWindow.mObject)) + ", hides itself " + N(description.mAutoHide));
}
bool __fastcall StandLoad(cITSWinProcPopup *face, void *) { return LogPopup(face, "LoadWindow"), gCat->popupLoads; }
bool __fastcall StandDestroy(cITSWinProcPopup *face, void *) { return LogPopup(face, "DestroyWindow"), true; }
void __fastcall StandHide(cITSWinProcPopup *face, void *) { LogPopup(face, "Hide"), gCat->popupShown = false; }
void __fastcall StandShow(cITSWinProcPopup *face, void *) { LogPopup(face, "Show"), gCat->popupShown = true; }
bool __fastcall StandIsShown(cITSWinProcPopup *, void *) { return gCat->popupShown; }
void __fastcall StandAnchor(cITSWinProcPopup *face, void *, int32_t x, int32_t y, uint32_t width)
{
    LogPopup(face, "SetAnchorPosition(" + N(x) + "," + N(y) + "," + N(I(width)) + ")");
}
void __fastcall StandAvoid(cITSWinProcPopup *face, void *, const int32_t *rect)
{
    LogPopup(face, "SetAvoidRect(" + N(rect[0]) + "," + N(rect[1]) + "," + N(rect[2]) + "," + N(rect[3]) + ")");
}
void __fastcall StandRequest(cITSWinProcPopup *face, void *, ifaces::cIGZWin *trigger, uint32_t delay)
{
    LogPopup(face, "RequestShow(" + NameOf(U(trigger)) + "," + N(I(delay)) + ")");
}

template <class M> void *Slot(M member, const void *table)
{
    return shape::VirtualMemberCode(member, static_cast<void *const *>(const_cast<void *>(table)));
}
struct CatalogStands : CatStands {
    const void *const grid = cTSWinProcGrid::OwnVTable(), *const popup = cTSWinProcPopup::OwnFaceVTable();
    shape::StandIn layoutOfGrid{0x747151, Slot(&cTSWinProcGrid::UpdateLayout, cTSWinProcGrid::OwnGridVTable()),
                                &StandUpdateLayout};
    shape::StandIn page{0x7479f0, Slot(&cTSWinProcGrid::SetPage, grid), &StandSetPage};
    shape::StandIn attached{0x74892f, Slot(&cTSWinProcGrid::OnGenMessage5, grid), &StandAttached};
    shape::StandIn detached{0x748c31, Slot(&cTSWinProcGrid::OnGenMessage6, grid), &StandDetached};
    shape::StandIn command{0x748b8a, Slot(&cTSWinProcGrid::OnCommand, grid), &StandCommand};
    shape::StandIn gridCommand{0x748af4, Slot(&cTSWinProcGrid::OnGridCommand, grid), &StandGridCommand};
    shape::StandIn load{0x748f02, Slot(&cTSWinProcPopup::LoadWindow, popup), &StandLoad};
    shape::StandIn destroy{0x748f39, Slot(&cTSWinProcPopup::DestroyWindow, popup), &StandDestroy};
    shape::StandIn hide{0x748fa8, Slot(&cTSWinProcPopup::Hide, popup), &StandHide};
    shape::StandIn show{0x7495da, Slot(&cTSWinProcPopup::Show, popup), &StandShow};
    shape::StandIn shown{0x748ffe, Slot(&cTSWinProcPopup::IsShown, popup), &StandIsShown};
    shape::StandIn anchor{0x74955a, Slot(&cTSWinProcPopup::SetAnchorPosition, popup), &StandAnchor};
    shape::StandIn avoid{0x7495a7, Slot(&cTSWinProcPopup::SetAvoidRect, popup), &StandAvoid};
    shape::StandIn request{0x74965d, Slot(&cTSWinProcPopup::RequestShow, popup), &StandRequest};
};

// ---- the catalog's window ----------------------------------------------------------------------------------------------

struct CatalogWorld : CatWorld {
    Win owner{"owner", 0x54}, window{"window", 0x55};
    Win corner[2] = {Win("corner0", 1), Win("corner1", 1)}, header[2] = {Win("header0", 2), Win("header1", 2)},
        area[2] = {Win("area0", 3), Win("area1", 3)}, remove[2] = {Win("remove0", 0xc), Win("remove1", 0xc)};
    int cellsMade = 0;
    bool haveCells = true;

    explicit CatalogWorld(difftest::Context &ctx) : CatWorld(ctx)
    {
        for (Win *part : {&owner, &window, &corner[0], &corner[1], &header[0], &header[1], &area[0], &area[1], &remove[0],
                          &remove[1]}) {
            AddWindow(*part);
        }
        int32_t place = 30;
        for (int i = 0; i < 2; ++i) {
            corner[i].children.push_back(&remove[i]);
            for (Win *part : {&header[i], &area[i]}) {
                for (int32_t &edge : part->screen) edge = place += 7;
                part->width = place + 100;
            }
        }
        userData[&window] = U(&owner);
        makePanel = [this] {
            difftest::NotCounted quiet;
            Win &cell = Make<Win>("cell" + N(cellsMade), 0x90u + static_cast<uint32_t>(cellsMade));
            ++cellsMade;
            AddWindow(cell);
            Button &button = Make<Button>(cell.name + ".button", FamilyCell::kButton);
            cell.children.push_back(&button);
            return &cell;
        };
        properties = {{"kPostCASDescriptionTimeout", "2500"}};
        AddFamily(5, 1, 2), AddFamily(9, 2, 1), AddFamily(-3, 1), AddFamily(12, 1, 3), AddFamily(14, 2, 2);
        homeless.push_back(77); // gone meanwhile
        gLog.clear();
    }
};
using CatalogVariants = std::vector<Variant<CatalogWorld>>;
using CatalogScenario = std::function<void(Subject<Catalog> &, CatalogWorld &)>;

void AsItIs(CatalogWorld &) {}
void CompareCatalog(difftest::Context &ctx, const std::string &what, const std::string &expected,
                    const std::function<void(CatalogWorld &)> &tweak, const CatalogScenario &scenario)
{
    Compare<Catalog, CatalogWorld>(ctx, what, expected, tweak, [&](Subject<Catalog> &catalog, CatalogWorld &world) {
        gGridHandles = true;
        HoodWorld::listener = U(catalog.get()) + kTarget;
        catalog->mSelected = Catalog::kNoFamily;
        scenario(catalog, world);
    });
}

void LogCatalog(Catalog *catalog)
{
    std::string line = "families";
    for (int16_t id : catalog->mFamilyIds) line += " " + N(id);
    line += ", to select " + N(static_cast<int32_t>(catalog->mFamilyToSelect)) + ", selected " +
            N(static_cast<int32_t>(catalog->mSelected)) + ", cells";
    for (const Catalog::GridCell &cell : catalog->mCells) {
        const auto *const thumbnail = static_cast<FamilyCell *>(cell.mWinProc.Get());
        line += " " + (thumbnail ? N(static_cast<int32_t>(thumbnail->mFamilyId)) + (thumbnail->mSelected ? "*" : "") : "none");
    }
    line += ", clock " + N(catalog->mPinnedTime.IsRunning()) + "/" + N(I(catalog->mPinnedMs));
    Log(line + (catalog->mDescription ? ", with description" : ""));
}

// Gives the catalog its windows and cells, as the grid's own functions would.
void Open(Subject<Catalog> &catalog, CatalogWorld &world, int cells)
{
    WindowMessage message = Message(1);
    Log("attached " + N(catalog.Call<bool>(6, &world.window, &message)));
    catalog.CallFace<void>(kPanel, 4, &world.window);
    for (int i = 0; i < 2; ++i) {
        catalog->mCornerWin[i] = world.corner[i].As<ifaces::cIGZWin>();
        catalog->mHeaderWin[i] = world.header[i].As<ifaces::cIGZWin>();
        catalog->mThumbArea[i] = world.area[i].As<ifaces::cIGZWin>();
    }
    catalog->mCells.resize(static_cast<size_t>(cells));
    for (Catalog::GridCell &cell : catalog->mCells) {
        Log("cell made " + N(catalog.Call<bool>(28, &world.window, &cell)));
        if (auto *const thumbnail = static_cast<FamilyCell *>(cell.mWinProc.Get()))
            thumbnail->mFamilyId = 0, thumbnail->mSelected = false; // the original's constructor leaves them unset
    }
    catalog->mVisibleCellCount = static_cast<uint32_t>(cells);
    catalog.CallFace<void>(kPanel, 3);
    for (int i = 0; i < cells; ++i)
        Log("filled " + N(catalog.Call<bool>(27, &catalog->mCells[static_cast<size_t>(i)], static_cast<uint32_t>(i))));
    LogCatalog(catalog.get());
}
void Close(Subject<Catalog> &catalog, CatalogWorld &world)
{
    WindowMessage message = Message(2);
    Log("detached " + N(catalog.Call<bool>(7, &world.window, &message)));
    LogCatalog(catalog.get());
}
void Send(Subject<Catalog> &catalog, uint32_t type, const uint32_t *data1, const uint32_t *data2)
{
    const auto message = nhood_ui::NewMessage(type);
    if (data1) message->SetData1(*data1);
    if (data2) message->SetData2(*data2);
    Log("message " + X(type) + ": " + N(catalog.CallFace<bool>(kTarget, 3, static_cast<cIGZMessage2Standard *>(message.Get()))));
}

const std::function<void(Catalog &, World &)> kFillCatalog = [](Catalog &catalog, World &world) {
    Fill(world, catalog.mDescription, "description"), Fill(world, catalog.mWindow, "window");
    catalog.mFamilyIds.assign(9, 4);
    catalog.mMessageIds.insert({1, 2});
};

} // namespace

DIFF_TEST(TSWinProcFamilyCatalog_Lifetime, 0x5d6d22) // and 0x5d6f24, 0x5d716e, 0x5d7ace, 0x5d722c; folded: 0x5d7794, 0x5d77aa, 0x5d77b0
{
    CatalogStands stands;
    CheckInterfaces<Catalog>(ctx, "catalog", {cITSWinProcFamilyCatalog::kIid, cITSWinProcNeighborhoodSubPanel::kIid});
    CheckDeleting<Catalog>(ctx, "catalog", kFillCatalog);
    CheckDeletingBody<Catalog>(ctx, 0x5d716e, kFillCatalog);
    CheckLifetime<Catalog>(ctx, "catalog", kFillCatalog, [](const Catalog &catalog) {
        std::string line = "messages";
        for (uint32_t id : catalog.mMessageIds) line += " " + X(id);
        Log(line + ", families " + N(I(catalog.mFamilyIds.size())) + ", to select " +
            N(static_cast<int32_t>(catalog.mFamilyToSelect)) + ", clock " + N(catalog.mPinnedTime.IsRunning()) + "/" +
            N(I(catalog.mPinnedMs)) + (catalog.mDescription ? ", with description" : ""));
    });
    CompareCatalog(ctx, "catalog: getters", "track 0xa9600365", AsItIs, [](Subject<Catalog> &catalog, CatalogWorld &world) {
        void *out = nullptr;
        for (uint32_t iid : {cITSWinProcFamilyCatalog::kIid, 0x999u}) {
            const bool known = catalog.Call<bool>(0, iid, &out);
            Log("interface " + N(known) + (known ? " at " + N(static_cast<int32_t>(U(out) - U(catalog.get()))) : ""));
        }
        Log("track " + X(catalog.Call<uint32_t>(42)) + ", thumb " + X(catalog.Call<uint32_t>(43)));
        catalog->mFamilyIds.assign(3, 5);
        Log("items " + N(I(catalog.Call<uint32_t>(25))));
        Log("panel at " + N(static_cast<int32_t>(catalog.CallFace<uint32_t>(kFace, 3) - U(catalog.get()))));
        for (Win *window : {&world.window, static_cast<Win *>(nullptr), &world.window}) {
            catalog.CallFace<void>(kPanel, 4, window);
            Log("window " + NameOf(catalog.CallFace<uint32_t>(kPanel, 5)));
        }
        catalog.CallFace<void>(kFace, 4, 0x1234u);
        LogCatalog(catalog.get());
        Log("the other message target answers " + N(catalog.CallFace<bool>(0xc, 3, static_cast<void *>(nullptr))));
        for (uint32_t face : {kFace, kPanel, kTarget}) {
            Log("references " + N(static_cast<int32_t>(catalog.CallFace<uint32_t>(face, 1))));
        }
        for (uint32_t face : {kFace, kPanel, kTarget}) {
            catalog.CallFace<uint32_t>(0, 1); // the last one would delete it
            Log("references " + N(static_cast<int32_t>(catalog.CallFace<uint32_t>(face, 2))));
        }
    });
}

DIFF_TEST(TSWinProcFamilyCatalog_Attach, 0x5d8588) // and 0x5d8e76
{
    CatalogStands stands;
    const CatalogVariants variants = {
        {"as it is", AsItIs},
        {"no properties", [](CatalogWorld &w) { w.haveProperties = false; }},
        {"another property", [](CatalogWorld &w) { w.properties = {{"kOther", "3"}}; }},
    };
    for (const auto &variant : variants) {
        for (bool handles : {true, false}) {
            CompareCatalog(ctx, "attach: " + variant.name + N(handles), "attached", variant.tweak,
                           [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                               gGridHandles = handles;
                               catalog->mPinnedMs = 17;
                               for (int i = 0; i < 2; ++i) {
                                   catalog->mRows[i] = catalog->mMaxCells[i] = 90;
                                   catalog->mThumbMarginX[i] = catalog->mThumbMarginY[i] = 90;
                               }
                               Open(catalog, world, 1);
                               famtree::Member<void>(ctx, catalog.route, kShowDescription, catalog.get(), 5u, 0u, Junk(false));
                               Close(catalog, world);
                               Close(catalog, world); // nothing left to take down
                           });
        }
    }
}

DIFF_TEST(TSWinProcFamilyCatalog_Cells, 0x5d724d) // and 0x5d8172
{
    CatalogStands stands;
    const CatalogVariants variants = {
        {"as it is", AsItIs},
        {"no script", [](CatalogWorld &w) { w.scriptsLoad = false; }},
        {"the script says it failed", [](CatalogWorld &w) { w.scriptsReport = false; }},
        {"no window", [](CatalogWorld &w) { w.makePanel = nullptr; }},
    };
    for (const auto &variant : variants) {
        CompareCatalog(ctx, "cells: " + variant.name, "cell made", variant.tweak,
                       [](Subject<Catalog> &catalog, CatalogWorld &world) {
                           Open(catalog, world, 3);
                           for (uint32_t selected : {12u, 0xfffffffdu, 5u}) {
                               catalog->mSelected = selected;
                               for (Catalog::GridCell &cell : catalog->mCells) {
                                   for (uint32_t index : {0u, 1u, 2u, 3u, 0xffffffffu}) {
                                       Log("filled " + N(catalog.Call<bool>(27, &cell, index)));
                                       LogCatalog(catalog.get());
                                   }
                               }
                           }
                           Catalog::GridCell empty;
                           Log("filled " + N(catalog.Call<bool>(27, &empty, 0u)));
                           cRZAutoRefCount<cIGZWinProc> other(world.Make<Obj>("another procedure").As<cIGZWinProc>());
                           empty.mWinProc = other;
                           Log("filled " + N(catalog.Call<bool>(27, &empty, 0u)));
                       });
    }
}

DIFF_TEST(TSWinProcFamilyCatalog_Refresh, 0x5d7c5a) // and 0x5d8229, 0x5d77d0, 0x5d77a3
{
    CatalogStands stands;
    const CatalogVariants variants = {
        {"as it is", AsItIs},
        {"in a university", [](CatalogWorld &w) { w.current->kind = 2; }},
        {"in a downtown", [](CatalogWorld &w) { w.current->kind = 3; }},
        {"nowhere", [](CatalogWorld &w) { w.current = nullptr; }},
        {"no family manager", [](CatalogWorld &w) { w.familiesObj = nullptr; }},
        {"no families", [](CatalogWorld &w) { w.homeless.clear(); }},
        {"no toolbar", [](CatalogWorld &w) { w.toolbarObj = nullptr, w.cells.Set(0x10cc28c, nullptr); }},
        {"no remove buttons", [](CatalogWorld &w) { w.corner[0].children.clear(), w.corner[1].children.clear(); }},
        {"many", [](CatalogWorld &w) { for (int16_t id = 100; id < 160; ++id) w.AddFamily(id, 1 + id % 3 % 2); }},
    };
    for (const auto &variant : variants) {
        CompareCatalog(ctx, "refresh: " + variant.name, "grid.UpdateLayout", variant.tweak,
                       [](Subject<Catalog> &catalog, CatalogWorld &world) {
                           Open(catalog, world, 2);
                           for (uint32_t family : {12u, 0u, 9u, 0xfffffffdu, Catalog::kNoFamily}) {
                               catalog.CallFace<void>(kFace, 4, family);
                               catalog.CallFace<void>(kPanel, 3);
                               LogCatalog(catalog.get());
                           }
                           for (bool shown : {true, false, true}) {
                               catalog.CallFace<void>(kPanel, 6, Junk(shown));
                               Log("shown " + N(catalog.CallFace<bool>(kPanel, 7)));
                           }
                       });
    }
    CompareCatalog(ctx, "refresh: bare", "grid.UpdateLayout for 3", AsItIs, [](Subject<Catalog> &catalog, CatalogWorld &) {
        for (bool shown : {true, false}) catalog.CallFace<void>(kPanel, 6, Junk(shown)); // without a window
        catalog.CallFace<void>(kPanel, 3);
        catalog.CallFace<void>(kFace, 4, 5u);
        catalog.CallFace<void>(kPanel, 3);
        LogCatalog(catalog.get());
    });
}

DIFF_TEST(TSWinProcFamilyCatalog_SelectFamily, 0x5d7e6a)
{
    CatalogStands stands;
    for (int cells : {0, 1, 2, 3}) {
        CompareCatalog(ctx, "select, cells " + N(cells), "selected 1", AsItIs,
                       [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                           Open(catalog, world, cells);
                           for (uint32_t family : {5u, 12u, 0u, 0xfffffffdu, 9u, 0x10005u, Catalog::kNoFamily}) {
                               for (bool scrollTo : {false, true}) {
                                   Log("selected " + N(famtree::Member<bool>(ctx, catalog.route, kSelectFamily, catalog.get(),
                                                                             family, Junk(scrollTo))));
                                   LogCatalog(catalog.get());
                               }
                           }
                           if (cells > 1) {
                               catalog->mCells[0].mWinProc = nullptr; // a cell without a thumbnail
                               famtree::Member<bool>(ctx, catalog.route, kSelectFamily, catalog.get(), 5u, Junk(false));
                               LogCatalog(catalog.get());
                           }
                       });
    }
}

DIFF_TEST(TSWinProcFamilyCatalog_ShowDescription, 0x5d8395) // and 0x5d77bc, 0x5d8f96, 0x5d9067
{
    CatalogStands stands;
    const CatalogVariants variants = {
        {"as it is", AsItIs},
        {"expanded", AsItIs},
        {"no header", AsItIs},
        {"no area", AsItIs},
        {"the popup does not load", [](CatalogWorld &w) { w.popupLoads = false; }},
        {"no families", [](CatalogWorld &w) { w.familiesObj = nullptr; }},
        {"nobody to tell", [](CatalogWorld &w) { w.userData.clear(); }},
    };
    for (const auto &variant : variants) {
        CompareCatalog(
            ctx, "describe: " + variant.name, "popup.", variant.tweak, [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                Open(catalog, world, 2);
                if (variant.name == "expanded") catalog->mExpanded = 1;
                if (variant.name == "no header") catalog->mHeaderWin[0] = nullptr;
                if (variant.name == "no area") catalog->mThumbArea[0] = nullptr;
                catalog.CallFace<void>(kFace, 5); // no description yet
                for (uint32_t family : {5u, 0xfffffffdu, 6u, 12u}) {
                    for (uint32_t cell : {0u, 1u, 2u, 0xffffffffu}) {
                        for (bool pinned : {false, true}) {
                            famtree::Member<void>(ctx, catalog.route, kShowDescription, catalog.get(), family, cell, Junk(pinned));
                            LogCatalog(catalog.get());
                            catalog.Call<void>(41);
                        }
                    }
                }
                catalog.CallFace<void>(kFace, 5);
                catalog.Call<void>(41);
                Close(catalog, world);
            });
    }
    CompareCatalog(ctx, "describe: no window", "no window", AsItIs, [&](Subject<Catalog> &catalog, CatalogWorld &) {
        Log("no window");
        famtree::Member<void>(ctx, catalog.route, kShowDescription, catalog.get(), 5u, 0u, Junk(true));
        catalog.Call<void>(41);
        LogCatalog(catalog.get());
    });
    CompareCatalog(ctx, "describe: no globals", "popup.Hide", AsItIs, [&](Subject<Catalog> &catalog, CatalogWorld &world) {
        Open(catalog, world, 1);
        world.cells.Set(0x10cc288, nullptr);
        famtree::Member<void>(ctx, catalog.route, kShowDescription, catalog.get(), 5u, 0u, Junk(true));
    });
    // The clock of a pinned description, tick by tick.
    for (uint32_t limit : {0u, 1u, 40u, 0xffffffffu}) {
        for (bool withPopup : {true, false}) {
            CompareCatalog(ctx, "tick: " + X(limit) + N(withPopup), "tick 1", AsItIs,
                           [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                               Open(catalog, world, 2);
                               catalog->mPinnedMs = limit;
                               for (int round = 0; round < 2; ++round) {
                                   Log("tick " + N(catalog.Call<bool>(24, &world.window)));
                                   famtree::Member<void>(ctx, catalog.route, kShowDescription, catalog.get(), 5u, 0u, Junk(true));
                                   if (!withPopup) catalog->mDescription = nullptr;
                                   for (int step : {0, 1, 39, 1, 1, 400, 1}) {
                                       world.counter += static_cast<uint64_t>(step);
                                       Log("tick " + N(catalog.Call<bool>(24, &world.window)));
                                       LogCatalog(catalog.get());
                                       Log("accumulated " + N(I(static_cast<size_t>(catalog->mPinnedTime.mAccumulated))) +
                                           (catalog->mDescription
                                                ? ", hides itself " +
                                                      N(DescriptionOf(catalog->mDescription->AsPopup())->mAutoHide)
                                                : ""));
                                   }
                               }
                           });
        }
    }
}

DIFF_TEST(TSWinProcFamilyCatalog_Commands, 0x5d88c5) // and 0x5d8cb8
{
    CatalogStands stands;
    const CatalogVariants variants = {
        {"as it is", AsItIs},
        {"students", [](CatalogWorld &w) { w.current->kind = 2; }},
        {"no", [](CatalogWorld &w) { w.dialogAnswer = cGZWinMsgBox::kButtonNo; }},
        {"not removed", [](CatalogWorld &w) { w.removeAnswer = 5; }},
        {"no toolbar", [](CatalogWorld &w) { w.toolbarObj = nullptr, w.cells.Set(0x10cc28c, nullptr); }},
        {"no neighbours", [](CatalogWorld &w) { w.neighborsObj = nullptr; }},
        {"no neighbourhood", [](CatalogWorld &w) { w.neighborhoodObj = nullptr; }},
        {"no family manager", [](CatalogWorld &w) { w.familiesObj = nullptr; }},
    };
    for (const auto &variant : variants) {
        for (bool toSelect : {false, true}) {
            CompareCatalog(ctx, "remove: " + variant.name + N(toSelect), "command", variant.tweak,
                           [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                               Open(catalog, world, 2);
                               for (uint32_t family : {12u, 0u, 5u, 9u}) {
                                   catalog->mSelected = family;
                                   if (toSelect) catalog.CallFace<void>(kFace, 4, family);
                                   for (uint32_t button : {0xbu, 0xcu}) {
                                       WindowMessage message = Clicked(0x287259f6, button);
                                       Log("command " + N(catalog.Call<bool>(39, &world.window, &message)));
                                       LogCatalog(catalog.get());
                                   }
                               }
                           });
        }
    }
    CompareCatalog(ctx, "remove: no globals", "command 1", AsItIs, [](Subject<Catalog> &catalog, CatalogWorld &world) {
        world.cells.Set(0x10cc288, nullptr);
        WindowMessage message = Clicked(0x287259f6, 0xc);
        Log("command " + N(catalog.Call<bool>(39, &world.window, &message)));
    });
    for (bool handles : {true, false}) {
        CompareCatalog(ctx, "click" + N(handles), "command", AsItIs, [&](Subject<Catalog> &catalog, CatalogWorld &world) {
            Open(catalog, world, 2);
            gGridHandles = handles;
            for (WindowMessage message : {Clicked(FamilyCell::kFamilyClicked, 0, 5), Clicked(FamilyCell::kFamilyClicked, 1, 12),
                                          Clicked(FamilyCell::kFamilyClicked, 0x90, 12), Clicked(0x287259f6, 1, 12)}) {
                Log("command " + N(catalog.Call<bool>(13, &world.window, &message)));
                LogCatalog(catalog.get());
            }
        });
    }
}

DIFF_TEST(TSWinProcFamilyCatalog_DoMessage, 0x5d735b)
{
    CatalogStands stands;
    const CatalogVariants variants = {
        {"as it is", AsItIs},
        {"no family manager", [](CatalogWorld &w) { w.familiesObj = nullptr; }},
        // A family's own id may differ from the one it is listed by.
        {"other ids", [](CatalogWorld &w) { static_cast<CatFamily *>(w.familyById[5])->id = 12; }},
    };
    const uint32_t none = Catalog::kNoFamily;
    for (const auto &variant : variants) {
        CompareCatalog(ctx, "message: " + variant.name, "message", variant.tweak,
                       [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                           Open(catalog, world, 2);
                           const uint32_t values[] = {5, 12, 0xfffffffd, 9, 88, none, 1};
                           for (uint32_t type : {0xa5u, 0xa7u, 0x8dc1ba3eu, 0xa6u}) {
                               for (const uint32_t &value : values) {
                                   catalog.CallFace<void>(kFace, 4, 12u);
                                   Send(catalog, type, &value, &values[0]);
                                   Send(catalog, type, &values[6], &value);
                                   LogCatalog(catalog.get());
                               }
                               if (type != 0xa5) {
                                   Send(catalog, type, &values[0], nullptr);
                                   Send(catalog, type, nullptr, &values[0]);
                               }
                           }
                           Log("no message: " + N(catalog.CallFace<bool>(kTarget, 3, static_cast<void *>(nullptr))));
                           Log("another: " + N(catalog.CallFace<bool>(kTarget, 3, &world.Make<Obj>("something"))));
                       });
    }
    CompareCatalog(ctx, "message: no globals", "message", AsItIs, [&](Subject<Catalog> &catalog, CatalogWorld &world) {
        world.cells.Set(0x10cc288, nullptr);
        const uint32_t family = 5;
        Send(catalog, 0xa5, &family, nullptr);
    });
}

// Whatever the player and the game do, in any order.
DIFF_TEST(TSWinProcFamilyCatalog_Play, 0x5d8cb8)
{
    CatalogStands stands;
    int removed = 0, unpinned = 0, pages = 0;
    for (uint32_t seed : fuzz::Seeds(150)) {
        CompareCatalog(
            ctx, "play " + N(static_cast<int32_t>(seed)), "attached 1",
            [&](CatalogWorld &world) {
                std::mt19937 random(seed);
                for (uint32_t i = random() % 12; i > 0; --i) {
                    const auto id = static_cast<int16_t>(random() % 60 + 20);
                    if (!world.familyById.count(id)) world.AddFamily(id, 1 + random() % 2, static_cast<int>(random() % 3));
                }
                world.current->kind = 1 + random() % 3;
            },
            [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                std::mt19937 random(seed + 7);
                Open(catalog, world, static_cast<int>(random() % 5));
                catalog->mPinnedMs = random() % 50;
                for (int step = 0; step < 25; ++step) {
                    const auto &ids = catalog->mFamilyIds;
                    const uint32_t family =
                        ids.empty() || random() % 6 == 0 ? random() % 40 : static_cast<uint32_t>(ids[random() % ids.size()]);
                    const uint32_t cell = random() % 4;
                    switch (random() % 9) {
                    case 0: {
                        WindowMessage message = Clicked(FamilyCell::kFamilyClicked, cell, family);
                        Log("command " + N(catalog.Call<bool>(13, &world.window, &message)));
                        break;
                    }
                    case 1: {
                        world.removeAnswer = static_cast<int32_t>(random() % 2);
                        WindowMessage message = Clicked(0x287259f6, 0xc);
                        Log("command " + N(catalog.Call<bool>(39, &world.window, &message)));
                        break;
                    }
                    case 2: Send(catalog, 0xa5, &family, nullptr); break;
                    case 3: Send(catalog, 0x8dc1ba3e, &cell, &family); break;
                    case 4: Send(catalog, 0xa7, nullptr, nullptr); break;
                    case 5:
                        catalog.CallFace<void>(kFace, 4, family);
                        catalog.CallFace<void>(kPanel, 6, Junk(cell != 0));
                        break;
                    case 6: catalog.Call<void>(41); break;
                    case 7:
                        world.counter += random() % 40;
                        Log("tick " + N(catalog.Call<bool>(24, &world.window)));
                        break;
                    default: catalog.CallFace<void>(kFace, 5);
                    }
                    LogCatalog(catalog.get());
                }
                Close(catalog, world);
                if (catalog.route != Route::kOriginal) return;
                for (const std::string &line : gLog) {
                    if (line.find("families.RemoveFamily") != std::string::npos) ++removed;
                    if (line == "window.SetFlag(0x2000,0)") ++unpinned;
                    if (line.find("grid.SetPage(") != std::string::npos && line != "grid.SetPage(0)") ++pages;
                }
            });
    }
    fuzz::RequireOccurred(ctx, "a family removed", removed, 10);
    fuzz::RequireOccurred(ctx, "a description no longer pinned", unpinned, 10);
    fuzz::RequireOccurred(ctx, "a later page", pages, 10);
}
