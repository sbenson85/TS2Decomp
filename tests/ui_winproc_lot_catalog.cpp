// Differential tests for the neighbourhood view's catalog of lots (docs/subsystems/ui-game/neighbourhood-dialogs.md, "The
// lot catalog"):
//   - cTSWinProcLotCatalog (0x18c bytes, vtables 0xddb290, +8 0xddb34c, +0xc 0xddb360, +0x160 0xddb374, +0x164 0xddb39c)
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it, in the world of tests/ui_winproc_lot_catalog_fx.h. The cells and the description are the
// original's on the original's side and ours on ours; tests/ui_winproc_lot_catalog_thumbnail.cpp and
// tests/ui_winproc_lot_catalog_description.cpp test them.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked. All functions here.
//   - 0x5d90ca leaves +0x168, +0x178 and +0x17c (mSelectionChanged, mSelected, mList) unset (0x5d911e stores +0x169, 0x5d9127
//     +0x16c to +0x174, and it goes on at +0x180), ours clears them: every scenario runs from zeroed memory.
//   - 0x5d91b1 leaves a new cell's selection and index unset (its stores start at +0x14, 0x5d91dd): Open sets them on both
//     sides.
//   - The grid's 0x747151, 0x74892f, 0x748c31, 0x748b8a and 0x748af4 and the popup's 0x748f02, 0x748f39, 0x748fa8,
//     0x7495da, 0x748ffe, 0x74955a, 0x7495a7 and 0x74965d, which have tests of their own, are stood in on both sides.
#include "ui_winproc_lot_catalog_fx.h"
#include "vt_pairs.h"

using namespace lotfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcLotCatalog+0", Catalog::kOriginalVTable, &Catalog::OwnVTable},
    {"cTSWinProcLotCatalog+8", Catalog::kOriginalGridVTable, &Catalog::OwnGridVTable},
    {"cTSWinProcLotCatalog+12", Catalog::kOriginalMsgTargetVTable, &Catalog::OwnMsgTargetVTable},
    {"cTSWinProcLotCatalog+352", Catalog::kOriginalFaceVTable, &Catalog::OwnFaceVTable},
    {"cTSWinProcLotCatalog+356", Catalog::kOriginalMsgTarget2VTable, &Catalog::OwnMsgTarget2VTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using List = cITSWinProcLotCatalog::List;
constexpr uint32_t kFace = 0x160, kTarget = 0x164;
constexpr uint32_t kShowDescription = 0x5db0b9, kSelectLot = 0x5daf4d, kShowSelection = 0x5da942;

// ---- the base grid -----------------------------------------------------------------------------------------------------

bool gGridHandles = false;

void __fastcall StandUpdateLayout(cITSWinProcGrid *face, void *)
{
    auto *const catalog = reinterpret_cast<Catalog *>(U(face) - 8);
    std::string line = "grid.UpdateLayout for " + N(I(CallSlot<uint32_t>(catalog, 25))) + ":";
    for (const auto &lot : catalog->mLots) line += " " + NameOf(U(lot.Get()));
    Log(line);
}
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
    Log("popup." + what + " with " + NameOf(U(description.mLot.Get())) + ", over " +
        NameOf(U(description.mParentWindow.mObject)) + ", hides itself " + N(description.mAutoHide));
}
bool __fastcall StandLoad(cITSWinProcPopup *face, void *) { return LogPopup(face, "LoadWindow"), catfx::gCat->popupLoads; }
bool __fastcall StandDestroy(cITSWinProcPopup *face, void *) { return LogPopup(face, "DestroyWindow"), true; }
void __fastcall StandHide(cITSWinProcPopup *face, void *) { LogPopup(face, "Hide"), catfx::gCat->popupShown = false; }
void __fastcall StandShow(cITSWinProcPopup *face, void *) { LogPopup(face, "Show"), catfx::gCat->popupShown = true; }
bool __fastcall StandIsShown(cITSWinProcPopup *, void *) { return catfx::gCat->popupShown; }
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

struct CatalogWorld : LotWorld {
    Win owner{"owner", 0x54}, window{"window", 0x55};
    Win corner[2] = {Win("corner0", 1), Win("corner1", 1)}, header[2] = {Win("header0", 2), Win("header1", 2)},
        area[2] = {Win("area0", 3), Win("area1", 3)}, remove[2] = {Win("remove0", 0xc), Win("remove1", 0xc)};
    int cellsMade = 0;

    explicit CatalogWorld(difftest::Context &ctx) : LotWorld(ctx)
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
            Button &button = Make<Button>(cell.name + ".button", LotCell::kButton);
            cell.children.push_back(&button);
            return &cell;
        };
        CatFamily &smiths = AddFamily(5, 1, 2), &students = AddFamily(9, 2, 1);
        AddLot(0, nhood_ui::kHomeLot), AddLot(0, nhood_ui::kHomeLot, &smiths), AddLot(0, nhood_ui::kCommunityLot);
        AddLot(0, nhood_ui::kDormitory, &students);
        AddLot(1, nhood_ui::kHomeLot), AddLot(1, nhood_ui::kSecretSociety);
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
        scenario(catalog, world);
    });
}

void LogCatalog(Catalog *catalog)
{
    std::string line = "lots";
    for (const auto &lot : catalog->mLots) line += " " + NameOf(U(lot.Get()));
    line += ", selected " + N(catalog->mSelected) + (catalog->mSelectionChanged ? " (new)" : "") + ", list " +
            N(static_cast<int32_t>(catalog->mList)) + (catalog->mListsPermanentLots ? " (permanent)" : "") + ", cells";
    for (const Catalog::GridCell &cell : catalog->mCells) {
        const auto *const thumbnail = static_cast<LotCell *>(cell.mWinProc.Get());
        line += " " + (thumbnail ? N(thumbnail->mIndex) + ":" + NameOf(U(thumbnail->mLot.Get())) + (thumbnail->mSelected ? "*" : "")
                                 : "none");
    }
    Log(line + (catalog->mDescription ? ", with description" : ""));
}

void Show(difftest::Context &ctx, Subject<Catalog> &catalog, uint32_t index, uint32_t cell)
{
    famtree::Member<void>(ctx, catalog.route, kShowDescription, catalog.get(), index, cell);
}
void Select(difftest::Context &ctx, Subject<Catalog> &catalog, int32_t index)
{
    famtree::Member<void>(ctx, catalog.route, kSelectLot, catalog.get(), index);
}

// Gives the catalog its windows and cells, as the grid's own functions would.
void Open(Subject<Catalog> &catalog, CatalogWorld &world, int cells, List list = cITSWinProcLotCatalog::kAllLots)
{
    WindowMessage message = Message(1);
    Log("attached " + N(catalog.Call<bool>(6, &world.window, &message)));
    catalog->mWindow = world.window.As<ifaces::cIGZWin>();
    for (int i = 0; i < 2; ++i) {
        catalog->mCornerWin[i] = world.corner[i].As<ifaces::cIGZWin>();
        catalog->mHeaderWin[i] = world.header[i].As<ifaces::cIGZWin>();
        catalog->mThumbArea[i] = world.area[i].As<ifaces::cIGZWin>();
    }
    catalog->mCells.resize(static_cast<size_t>(cells));
    for (Catalog::GridCell &cell : catalog->mCells) {
        Log("cell made " + N(catalog.Call<bool>(28, &world.window, &cell)));
        if (auto *const thumbnail = static_cast<LotCell *>(cell.mWinProc.Get()))
            thumbnail->mIndex = 0, thumbnail->mSelected = false; // the original's constructor leaves them unset
    }
    catalog->mVisibleCellCount = static_cast<uint32_t>(cells);
    catalog.CallFace<void>(kFace, 3, list);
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
void Send(Subject<Catalog> &catalog, uint32_t type, const uint32_t *data1 = nullptr)
{
    const auto message = nhood_ui::NewMessage(type);
    if (data1) message->SetData1(*data1);
    Log("message " + X(type) + ": " + N(catalog.CallFace<bool>(kTarget, 3, static_cast<cIGZMessage2Standard *>(message.Get()))));
}

const std::function<void(Catalog &, World &)> kFillCatalog = [](Catalog &catalog, World &world) {
    Fill(world, catalog.mDescription, "description"), Fill(world, catalog.mWindow, "window");
    catalog.mLots.resize(3);
    Fill(world, catalog.mLots[0], "first lot"), Fill(world, catalog.mLots[2], "last lot");
    catalog.mMessageIds.insert({1, 2});
};

} // namespace

DIFF_TEST(TSWinProcLotCatalog_Lifetime, 0x5d90ca) // and 0x5d926b, 0x5d9482, 0x5da542; folded: 0x5da144, 0x5d77aa, 0x5d77b0
{
    CatalogStands stands;
    CheckInterfaces<Catalog>(ctx, "catalog", {cITSWinProcLotCatalog::kIid, 0x452294aau, 0x52b7d6c4u});
    CheckDeleting<Catalog>(ctx, "catalog", kFillCatalog);
    CheckDeletingBody<Catalog>(ctx, 0x5d9482, kFillCatalog);
    CheckLifetime<Catalog>(ctx, "catalog", kFillCatalog, [](const Catalog &catalog) {
        Log("messages " + N(I(catalog.mMessageIds.size())) + ", lots " + N(I(catalog.mLots.size())) + ", permanent " + N(catalog.mListsPermanentLots) +
            (catalog.mDescription ? ", with description" : ""));
    });
    CompareCatalog(ctx, "catalog: getters", "track 0xa9600365", AsItIs, [](Subject<Catalog> &catalog, CatalogWorld &world) {
        void *out = nullptr;
        for (uint32_t iid : {cITSWinProcLotCatalog::kIid, 0x999u}) {
            const bool known = catalog.Call<bool>(0, iid, &out);
            Log("interface " + N(known) + (known ? " at " + N(static_cast<int32_t>(U(out) - U(catalog.get()))) : ""));
        }
        Log("track " + X(catalog.Call<uint32_t>(42)) + ", thumb " + X(catalog.Call<uint32_t>(43)));
        catalog->mLots.resize(3);
        Log("items " + N(I(catalog.Call<uint32_t>(25))));
        for (int with : {0, 1}) {
            if (with) catalog->mWindow = world.window.As<ifaces::cIGZWin>();
            catalog.CallFace<void>(kFace, 5);
            if (with) Log("shown " + N(catalog.CallFace<bool>(kFace, 7)));
            catalog.CallFace<void>(kFace, 6);
            if (with) Log("shown " + N(catalog.CallFace<bool>(kFace, 7)));
            Log("window " + NameOf(catalog.CallFace<uint32_t>(kFace, 8)));
        }
        Log("the other message target answers " + N(catalog.CallFace<bool>(0xc, 3, static_cast<void *>(nullptr))));
        for (uint32_t face : {kFace, kTarget})
            Log("references " + N(static_cast<int32_t>(catalog.CallFace<uint32_t>(face, 1))));
        for (uint32_t face : {kFace, kTarget}) {
            catalog.CallFace<uint32_t>(0, 1); // the last one would delete it
            Log("references " + N(static_cast<int32_t>(catalog.CallFace<uint32_t>(face, 2))));
        }
    });
}

DIFF_TEST(TSWinProcLotCatalog_Attach, 0x5db3a2) // and 0x5dbcbc
{
    CatalogStands stands;
    for (bool handles : {true, false}) {
        CompareCatalog(ctx, "attach " + N(handles), "attached", AsItIs, [&](Subject<Catalog> &catalog, CatalogWorld &world) {
            gGridHandles = handles;
            catalog->mSelectionChanged = true;
            for (int i = 0; i < 2; ++i) {
                catalog->mRows[i] = catalog->mMaxCells[i] = 90;
                catalog->mThumbMarginX[i] = catalog->mThumbMarginY[i] = 90;
            }
            Open(catalog, world, 1);
            Show(ctx, catalog, 0, 0);
            Close(catalog, world);
            Close(catalog, world); // nothing left to take down
        });
    }
}

DIFF_TEST(TSWinProcLotCatalog_Cells, 0x5d9d5c) // and 0x5dafd9, 0x5da18b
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
                           for (int32_t selected : {2, 0, Catalog::kNoLot}) {
                               catalog->mSelected = selected;
                               for (Catalog::GridCell &cell : catalog->mCells) {
                                   for (uint32_t index : {0u, 1u, 2u, 3u, 0xffffffffu}) {
                                       Log("filled " + N(catalog.Call<bool>(27, &cell, index)));
                                       LogCatalog(catalog.get());
                                   }
                               }
                               for (Catalog::GridCell &cell : catalog->mCells) catalog.Call<void>(35, &cell);
                               LogCatalog(catalog.get());
                           }
                           Catalog::GridCell empty;
                           Log("filled " + N(catalog.Call<bool>(27, &empty, 0u)));
                           catalog.Call<void>(35, &empty);
                           cRZAutoRefCount<cIGZWinProc> other(world.Make<Obj>("another procedure").As<cIGZWinProc>());
                           empty.mWinProc = other;
                           Log("filled " + N(catalog.Call<bool>(27, &empty, 0u)));
                           catalog.Call<void>(35, &empty);
                       });
    }
}

// Every kind of lot, with and without a family, in every kind of neighbourhood.
DIFF_TEST(TSWinProcLotCatalog_ListLots, 0x5da200) // and 0x5d9504
{
    CatalogStands stands;
    const auto every = [](CatalogWorld &w) {
        for (uint32_t type = 0; type <= 11; ++type) {
            for (int list : {0, 1}) {
                w.AddLot(list, type);
                w.AddLot(list, type, w.familyById[5]);
                w.AddLot(list, type, w.familyById[9]);
            }
        }
    };
    for (uint32_t kind = 0; kind <= 9; ++kind) {
        for (int society : {0, 1, 2}) {
            CompareCatalog(
                ctx, "list: neighbourhood " + N(I(kind)) + ", society " + N(society), "grid.UpdateLayout",
                [&](CatalogWorld &w) {
                    every(w);
                    w.current->kind = kind;
                    if (society) w.AddStanding(nhood_ui::kHomeLot);
                    if (society == 2) w.AddStanding(nhood_ui::kSecretSociety);
                },
                [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                    Open(catalog, world, 2);
                    for (uint32_t list : {0u, 1u, 2u, 3u, 4u, 0u}) {
                        Select(ctx, catalog, 1);
                        catalog.CallFace<void>(kFace, 3, list);
                        LogCatalog(catalog.get());
                        Log("has some: " + N(catalog.CallFace<bool>(kFace, 4, list)));
                    }
                });
        }
    }
    const CatalogVariants variants = {
        {"no catalogue", [](CatalogWorld &w) { w.lotCatalogObj = nullptr; }},
        {"no neighbourhood", [](CatalogWorld &w) { w.current->kind = 2, w.neighborhoodObj = nullptr; }},
        {"no lots", [](CatalogWorld &w) { w.lots[0].clear(), w.lots[1].clear(); }},
        {"holes", [](CatalogWorld &w) { w.lots[0].insert(w.lots[0].begin(), nullptr), w.lots[1].assign(2, nullptr); }},
        {"only occupied", [](CatalogWorld &w) { w.lots[0].erase(w.lots[0].begin(), w.lots[0].begin() + 1), w.lots[0].resize(1); }},
        {"only empty", [](CatalogWorld &w) { w.lots[0].resize(1); }},
        {"only another kind's", [](CatalogWorld &w) { w.lots[0].erase(w.lots[0].begin(), w.lots[0].begin() + 3); }},
    };
    for (const auto &variant : variants) {
        CompareCatalog(ctx, "list: " + variant.name, "grid.UpdateLayout", variant.tweak,
                       [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                           Open(catalog, world, 2);
                           for (uint32_t list : {0u, 1u, 2u, 3u, 4u}) {
                               catalog.CallFace<void>(kFace, 3, list);
                               LogCatalog(catalog.get());
                               Log("has some: " + N(catalog.CallFace<bool>(kFace, 4, list)));
                           }
                       });
    }
    CompareCatalog(ctx, "list: no globals", "grid.UpdateLayout", AsItIs, [&](Subject<Catalog> &catalog, CatalogWorld &world) {
        Open(catalog, world, 1);
        Show(ctx, catalog, 0, 0);
        world.cells.Set(0x10cc288, nullptr);
        for (uint32_t list : {0u, 3u}) {
            catalog.CallFace<void>(kFace, 3, list);
            LogCatalog(catalog.get());
            Log("has some: " + N(catalog.CallFace<bool>(kFace, 4, list)));
        }
    });
}

DIFF_TEST(TSWinProcLotCatalog_Selection, 0x5daf4d) // and 0x5da942, 0x5dbead
{
    CatalogStands stands;
    const CatalogVariants variants = {
        {"as it is", AsItIs},
        {"no toolbar", [](CatalogWorld &w) { w.toolbarObj = nullptr, w.cells.Set(0x10cc28c, nullptr); }},
        {"no remove buttons", [](CatalogWorld &w) { w.corner[0].children.clear(), w.corner[1].children.clear(); }},
    };
    for (const auto &variant : variants) {
        for (List list : {cITSWinProcLotCatalog::kAllLots, cITSWinProcLotCatalog::kPermanentLots}) {
            for (int cells : {0, 3}) {
                CompareCatalog(ctx, "select: " + variant.name + N(static_cast<int32_t>(list)) + N(cells), "tick 1", variant.tweak,
                               [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                                   Open(catalog, world, cells, list);
                                   for (int32_t index : {0, 2, 1, 7, -1, 0, -5}) {
                                       for (int again = 0; again < 2; ++again) Select(ctx, catalog, index);
                                       LogCatalog(catalog.get());
                                       for (int again = 0; again < 2; ++again) {
                                           Log("tick " + N(catalog.Call<bool>(24, &world.window)));
                                           LogCatalog(catalog.get());
                                       }
                                       catalog->mSelected = index / 2;
                                       famtree::Member<void>(ctx, catalog.route, kShowSelection, catalog.get());
                                       LogCatalog(catalog.get());
                                   }
                                   if (cells > 0) {
                                       catalog->mCells[0].mWinProc = nullptr; // a cell without a thumbnail
                                       Select(ctx, catalog, 1);
                                   }
                                   catalog->mCornerWin[0] = nullptr;
                                   Select(ctx, catalog, 0);
                                   catalog->mCornerWin[1] = nullptr;
                                   Select(ctx, catalog, 0);
                                   catalog->mLots[0] = nullptr; // a hole
                                   Log("tick " + N(catalog.Call<bool>(24, &world.window)));
                                   LogCatalog(catalog.get());
                               });
            }
        }
    }
}

DIFF_TEST(TSWinProcLotCatalog_ShowDescription, 0x5db0b9) // and 0x5dbddc
{
    CatalogStands stands;
    const CatalogVariants variants = {
        {"as it is", AsItIs},
        {"expanded", AsItIs},
        {"no header", AsItIs},
        {"no area", AsItIs},
        {"the popup does not load", [](CatalogWorld &w) { w.popupLoads = false; }},
        {"nobody to tell", [](CatalogWorld &w) { w.userData.clear(); }},
    };
    for (const auto &variant : variants) {
        CompareCatalog(
            ctx, "describe: " + variant.name, "popup.", variant.tweak, [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                Open(catalog, world, 2);
                if (variant.name == "expanded") catalog->mExpanded = 1;
                if (variant.name == "no header") catalog->mHeaderWin[0] = nullptr;
                if (variant.name == "no area") catalog->mThumbArea[0] = nullptr;
                for (uint32_t index : {0u, 9u, 1u, 0xffffffffu, 2u}) {
                    for (uint32_t cell : {0u, 1u, 2u, 0xffffffffu}) {
                        Show(ctx, catalog, index, cell);
                        LogCatalog(catalog.get());
                        catalog.Call<void>(41);
                    }
                }
                Close(catalog, world);
            });
    }
    CompareCatalog(ctx, "describe: no window", "no window", AsItIs, [&](Subject<Catalog> &catalog, CatalogWorld &) {
        Log("no window");
        Show(ctx, catalog, 0, 0);
        catalog.Call<void>(41);
        LogCatalog(catalog.get());
    });
}

DIFF_TEST(TSWinProcLotCatalog_Commands, 0x5db836) // and 0x5dbbe0
{
    CatalogStands stands;
    const CatalogVariants variants = {
        {"as it is", AsItIs},
        {"no", [](CatalogWorld &w) { w.dialogAnswer = cGZWinMsgBox::kButtonNo; }},
    };
    for (const auto &variant : variants) {
        for (List list : {cITSWinProcLotCatalog::kAllLots, cITSWinProcLotCatalog::kEmptyLots}) {
            CompareCatalog(ctx, "remove: " + variant.name + N(static_cast<int32_t>(list)), "lots", variant.tweak,
                           [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                               Open(catalog, world, 2, list);
                               for (int32_t selected : {-1, 1, 0, 1, 9}) {
                                   catalog->mSelected = selected;
                                   for (uint32_t button : {0xbu, 0xcu}) {
                                       WindowMessage message = Clicked(0x287259f6, button);
                                       Log("command " + N(catalog.Call<bool>(39, &world.window, &message)));
                                       LogCatalog(catalog.get());
                                   }
                               }
                           });
        }
    }
    for (bool handles : {true, false}) {
        CompareCatalog(ctx, "click " + N(handles), "command", AsItIs, [&](Subject<Catalog> &catalog, CatalogWorld &world) {
            Open(catalog, world, 2);
            gGridHandles = handles;
            for (WindowMessage message :
                 {Clicked(LotCell::kLotClicked, 1, 0), Clicked(LotCell::kLotClicked, 1, 1), Clicked(LotCell::kLotClicked, 2, 0x90),
                  Clicked(LotCell::kLotClicked, 0xffffffffu, 0), Clicked(0x287259f6, 1, 12)}) {
                catalog->mSelectionChanged = false;
                Log("command " + N(catalog.Call<bool>(13, &world.window, &message)));
                LogCatalog(catalog.get());
            }
        });
    }
}

DIFF_TEST(TSWinProcLotCatalog_DoMessage, 0x5d9e6a)
{
    CatalogStands stands;
    const CatalogVariants variants = {
        {"another tool", AsItIs},
        {"the placing tool", [](CatalogWorld &w) { w.toolClass = cTSUserToolPlaceLotFromInventory::kClassId; }},
        {"no tool", [](CatalogWorld &w) { w.toolObj = nullptr; }},
        {"no toolbar", [](CatalogWorld &w) { w.toolbarObj = nullptr, w.cells.Set(0x10cc28c, nullptr); }},
    };
    for (const auto &variant : variants) {
        for (List list : {cITSWinProcLotCatalog::kAllLots, cITSWinProcLotCatalog::kPermanentLots}) {
            CompareCatalog(ctx, "message: " + variant.name + N(static_cast<int32_t>(list)), "message", variant.tweak,
                           [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                               Open(catalog, world, 2, list);
                               const uint32_t values[] = {0, 1, 2, 0x101};
                               for (uint32_t type : {Catalog::kMsgAllowRemoving, Catalog::kMsgToolChanged, 0xa6u}) {
                                   for (const uint32_t &value : values) {
                                       Select(ctx, catalog, 1);
                                       Send(catalog, type, &value);
                                       LogCatalog(catalog.get());
                                   }
                                   Send(catalog, type);
                               }
                               Log("another: " + N(catalog.CallFace<bool>(kTarget, 3, &world.Make<Obj>("something"))));
                           });
        }
    }
}

// Whatever the player and the game do, in any order.
DIFF_TEST(TSWinProcLotCatalog_Play, 0x5dbbe0)
{
    CatalogStands stands;
    int removed = 0, placed = 0, described = 0;
    for (uint32_t seed : fuzz::Seeds(150)) {
        CompareCatalog(
            ctx, "play " + N(static_cast<int32_t>(seed)), "attached 1",
            [&](CatalogWorld &world) {
                std::mt19937 random(seed);
                for (uint32_t i = random() % 12; i > 0; --i) {
                    Obj *const family = random() % 2 ? nullptr : world.familyById[random() % 2 ? 5 : 9];
                    world.AddLot(static_cast<int>(random() % 3 / 2), random() % 11, family);
                }
                world.current->kind = 1 + random() % 7;
            },
            [&](Subject<Catalog> &catalog, CatalogWorld &world) {
                std::mt19937 random(seed + 7);
                Open(catalog, world, static_cast<int>(random() % 5));
                for (int step = 0; step < 25; ++step) {
                    const uint32_t index = random() % 8 == 0 ? 0xffffffffu : random() % 9;
                    const uint32_t cell = random() % 4;
                    switch (random() % 8) {
                    case 0:
                    case 1: {
                        WindowMessage message = Clicked(LotCell::kLotClicked, index, cell);
                        Log("command " + N(catalog.Call<bool>(13, &world.window, &message)));
                        break;
                    }
                    case 2: {
                        world.dialogAnswer = random() % 3 ? cGZWinMsgBox::kButtonYes : cGZWinMsgBox::kButtonNo;
                        WindowMessage message = Clicked(0x287259f6, 0xc);
                        Log("command " + N(catalog.Call<bool>(39, &world.window, &message)));
                        break;
                    }
                    case 3: Send(catalog, Catalog::kMsgAllowRemoving, &cell); break;
                    case 4: Send(catalog, Catalog::kMsgToolChanged); break;
                    case 5: catalog.CallFace<void>(kFace, 3, cell); break;
                    case 6: catalog.Call<void>(41); break;
                    default: Log("tick " + N(catalog.Call<bool>(24, &world.window)));
                    }
                    LogCatalog(catalog.get());
                }
                Close(catalog, world);
                if (catalog.route != Route::kOriginal) return;
                for (const std::string &line : gLog) {
                    if (line.find("lots.Remove(") != std::string::npos) ++removed;
                    if (line.find("toolbar.SelectTool(") != std::string::npos) ++placed;
                    if (line.find("RequestShow(") != std::string::npos) ++described;
                }
            });
    }
    fuzz::RequireOccurred(ctx, "a lot removed", removed, 10);
    fuzz::RequireOccurred(ctx, "a lot handed to the tool", placed, 10);
    fuzz::RequireOccurred(ctx, "a description asked for", described, 10);
}
