// Differential tests for the grid of the build and buy catalogue (docs/subsystems/ui-game/inventory-and-catalogs.md, "The
// build and buy catalogue"):
//   - cTSWinProcCatalog           (0x19c bytes, vtable 0xdf7438, +8 0xdf74f4, +0xc 0xdf7508, +0x160 0xdf751c, +0x164 0xdf7580)
//   - cTSWinProcCatalogThumbnail  (0x44 bytes, 0xe023d0)
// tests/ui_winproc_catalog_fill.cpp has which products the grid shows, and what the catalogue asks of its products.
//
// The world is the inventory panel's (tests/ui_inventory_fx.h) with a catalogue (tests/ui_winproc_catalog_fx.h). The larger
// bodies of cTSWinProcGrid are stood in for on both sides. The logs hold the calls with an effect, not how often or in which
// order a getter is asked.
//
// Narrowings:
//   - 0x7ce1f2: whether a new thumbnail's product is available (+0x30) is not compared: the original leaves it unset, and
//     0x7ce733 sets it before a cell is shown.
//   - 0x751ee8: never with the index -1 while something is selected: 0x7522c6 would read before the list (0x752450). Only a cell
//     without a product has that index, and those aren't shown.
//   - 0x7522c6: never when the grid has no cells, which nobody can click: 0x746fdf would divide by their number (0x746ff0).
//   - 0x7517eb: never run without the custom content service or, with a product selected, without a toolbar: it reads both
//     through null (0x751980, 0x751969).
#include "ui_winproc_catalog_fx.h"
#include "vt_pairs.h"

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcCatalog+0", Catalog::kOriginalVTable, &Catalog::OwnVTable},
    {"cTSWinProcCatalog+8", Catalog::kOriginalGridVTable, &Catalog::OwnGridVTable},
    {"cTSWinProcCatalog+12", Catalog::kOriginalMsgTargetVTable, &Catalog::OwnMsgTargetVTable},
    {"cTSWinProcCatalog+352", Catalog::kOriginalFaceVTable, &Catalog::OwnFaceVTable},
    {"cTSWinProcCatalog+356", Catalog::kOriginalMsgTarget2VTable, &Catalog::OwnMsgTarget2VTable},
    {"cTSWinProcCatalogThumbnail+0", CatalogThumbnail::kOriginalVTable, &CatalogThumbnail::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kButtonClicked = 0x287259f6, kButtonNews = 0x287259f0, kControlKey = 0x11, kShiftKey = 0x10;
constexpr uint32_t kMouseEntered = 0x1000, kMouseLeft = 0x2000;
constexpr uint32_t kButtonId = 3;

// ---- the thumbnail ---------------------------------------------------------------------------------------------------

std::string State(const CatalogThumbnail &thumbnail)
{
    return "affordable " + N(thumbnail.mIsAffordable) + ", selected " + N(thumbnail.mIsSelected) + ", business price " +
           N(thumbnail.mUsesBusinessPrice) + ", not for sale " + N(thumbnail.mIsNotForSale) + ", cell " +
           X(thumbnail.mCellIndex) + ", item " + X(thumbnail.mItemIndex) + ", " + X(thumbnail.mUnidentified40);
}
std::string Controls(const CatalogThumbnail &thumbnail)
{
    return Names({thumbnail.mWindow.Get(), thumbnail.mButton.Get(), thumbnail.mPicture.Get(), thumbnail.mThumbnails.Get(),
                  thumbnail.mFrame.Get(), thumbnail.mBusinessFrame.Get(), thumbnail.mNotForSaleFrame.Get(),
                  thumbnail.mUnavailableMask.Get(), thumbnail.mSortsFirstMark.Get()}) +
           ", shows " + NameOfProduct(thumbnail.mProduct.Get());
}
void SetProduct(Tested<CatalogThumbnail> &thumbnail, Article *article, uint32_t index, bool available)
{
    Log("-- " + (article ? article->name : std::string("nothing")) + ", available " + N(available));
    cITSProduct *const product = article ? article->AsProduct() : nullptr;
    const bool shown = thumbnail.Member(0x7ce733, &CatalogThumbnail::SetProduct,
                                        &cTSWinProcCatalogThumbnailAdapters::SetProduct, product, index, available);
    Log("shown " + N(shown) + ", available " + N(shown && thumbnail->mIsAvailable) + ", " + State(*thumbnail.get()));
}
void Command(Tested<CatalogThumbnail> &thumbnail, uint32_t command, uint32_t control)
{
    Log("-- command " + X(command) + " " + X(control));
    WindowMessage message = Message(WindowMessage::kCommand, command, control);
    Log("answer " + N(thumbnail.Call<bool>(13, static_cast<void *>(nullptr), &message)) + ", " + State(*thumbnail.get()));
}
void ThumbnailLife(Tested<CatalogThumbnail> &thumbnail, CatalogParts &parts)
{
    CatalogCell &cell = parts.AddCell();
    SetProduct(thumbnail, parts.objects[0], 5, true); // no window
    for (uint32_t command : {kMouseEntered, kMouseLeft, kButtonNews, kButtonClicked}) Command(thumbnail, command, kButtonId);
    Log("attached to nothing " + N(thumbnail.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
    Log("attached " + N(thumbnail.Call<bool>(6, &cell.window, static_cast<void *>(nullptr))) + ", " +
        Controls(*thumbnail.get()));
    SetProduct(thumbnail, nullptr, 6, true);
    uint32_t index = 0;
    for (Article *article : parts.objects) {
        for (bool available : {true, false}) {
            SetProduct(thumbnail, article, index++, available);
            Log("item " + X(thumbnail.Call<uint32_t>(25)) + " " + X(thumbnail.Call<uint32_t>(26)));
            for (bool selected : {true, false, true}) {
                thumbnail.Call<void>(27, Low8(selected));
                Log(State(*thumbnail.get()));
                for (uint32_t command : {kMouseEntered, kMouseLeft}) {
                    Command(thumbnail, command, kButtonId);
                    Command(thumbnail, command, kButtonId + 1);
                }
            }
            for (int32_t funds : {0, 1000}) { // the family pays for something, and is paid
                parts.funds = funds;
                thumbnail.Member(0x7ce98f, &CatalogThumbnail::UpdateAffordable);
                Log("with " + N(funds) + ", " + State(*thumbnail.get()));
                thumbnail.Call<void>(27, Low8(false));
            }
        }
        Log(Controls(*thumbnail.get()));
        for (const std::set<uint32_t> &keys : {std::set<uint32_t>{}, {kControlKey}, {kShiftKey}}) {
            gKeysDown = keys;
            Command(thumbnail, kButtonNews, kButtonId);
            Command(thumbnail, kButtonNews, kButtonId + 1);
            Command(thumbnail, kButtonClicked, kButtonId);
            Command(thumbnail, 0, kButtonId);
        }
        gKeysDown.clear();
    }
    gKeysDown = {kControlKey};
    thumbnail.Member(0x7ce303, &CatalogThumbnail::Clear);
    Log(State(*thumbnail.get()) + ", " + Controls(*thumbnail.get()));
    Command(thumbnail, kButtonNews, kButtonId); // shows nothing now
    SetProduct(thumbnail, parts.objects[0], 9, true);
    gLogReleases = true;
    Log("detached " + N(thumbnail.Call<bool>(7, &cell.window, static_cast<void *>(nullptr))));
    gLogReleases = false;
    Log(Controls(*thumbnail.get()));
    Command(thumbnail, kButtonNews, kButtonId);
    gKeysDown.clear();
}

void AddSomeObjects(CatalogParts &parts)
{
    using namespace catalog_field;
    parts.AddObject("lamp", {{kRoomSort, 1}, {kFunctionSort, 1}}).price = 70;
    Article &statue = parts.AddObject("statue", {{kCommunitySort, 4}, {kRoomSort, 1}, {kFunctionSort, 1}, {kBusinessFlags, 1}});
    statue.price = 2000, statue.sortsFirst = true;
    parts.AddObject("gift", {{kRoomSort, 1}, {kFunctionSort, 3}, {kBusinessFlags, 0xfffe}}).price = 0;
    parts.AddObject("door", {{kBuildSort, 8}}).price = 0xfffffff0; // no price
    parts.AddObject("sofa", {{kFunctionSort, 1}, {kRoomSort, 2}, {kCommunitySort, 1}}).price = 334;
}

Article &NewArticle(World &world, const std::string &label)
{
    difftest::NotCounted quiet;
    auto *const article = new Article(label, -1, 0);
    static_cast<InventoryWorld &>(world).products.emplace_back(article);
    world.watched.push_back(&article->unknown);
    return *article;
}
void FillThumbnail(CatalogThumbnail &thumbnail, World &world)
{
    Fill(world, thumbnail.mWindow, "window");
    Fill(world, thumbnail.mButton, "button");
    Fill(world, thumbnail.mPicture, "picture");
    Fill(world, thumbnail.mThumbnails, "pictures");
    Fill(world, thumbnail.mFrame, "itsFrame");
    Fill(world, thumbnail.mBusinessFrame, "businessFrame");
    Fill(world, thumbnail.mNotForSaleFrame, "notForSaleFrame");
    Fill(world, thumbnail.mUnavailableMask, "mask");
    Fill(world, thumbnail.mSortsFirstMark, "mark");
    thumbnail.mProduct = NewArticle(world, "article").AsProduct();
}

// ---- the catalog -----------------------------------------------------------------------------------------------------

void LogCatalog(Tested<Catalog> &catalog)
{
    std::string line = Products(*catalog.get()) + "; page " + N(static_cast<int32_t>(catalog->mCurrentPage)) + ", selected";
    for (uint32_t id : catalog->mSelectedIds) line += " " + X(id);
    Log(line + "; collection " + NameOf(U(catalog->mCollection.Get())) + ", description " +
        N(static_cast<bool>(catalog->mDescription)) + ", flags " + X(catalog->mFlags) + ", expanded " +
        N(static_cast<int32_t>(catalog->mExpanded)));
}
void Attach(Tested<Catalog> &catalog, CatalogParts &parts)
{
    catalog.Call<uint32_t>(1); // this scenario's reference: the message server and the cells take some as well
    WindowMessage message{};
    gLogReleases = true;
    Log("attached " + N(catalog.Call<bool>(6, &parts.world.grid, &message)));
    gLogReleases = false;
    for (int i = 0; i < 2; ++i) {
        Log("layout " + N(i) + ": " + N(static_cast<int32_t>(catalog->mRows[i])) + " rows, " +
            N(static_cast<int32_t>(catalog->mMaxCells[i])) + " cells, margins " + N(catalog->mThumbMarginX[i]) + "," +
            N(catalog->mThumbMarginY[i]));
        catalog->mCornerWin[i] = parts.corner[i].As<ifaces::cIGZWin>();
        catalog->mContainerWin[i] = parts.container[i].As<ifaces::cIGZWin>();
    }
    catalog->mOverlayWin = parts.overlay.As<ifaces::cIGZWin>();
    Log("custom content " + N(catalog->mAllowsCustomContent) + ", inventories " +
        N(static_cast<bool>(catalog->mLotInventory)) + N(static_cast<bool>(catalog->mNeighborhoodInventory)));
}
void Detach(Tested<Catalog> &catalog, CatalogParts &parts)
{
    gLogReleases = true;
    WindowMessage message{};
    Log("detached " + N(catalog.Call<bool>(7, &parts.world.grid, &message)));
    gLogReleases = false;
    for (int i = 0; i < 2; ++i) catalog->mCornerWin[i] = nullptr, catalog->mContainerWin[i] = nullptr;
    catalog->mOverlayWin = nullptr;
    LogCatalog(catalog);
    Log("inventories " + N(static_cast<bool>(catalog->mLotInventory)) + N(static_cast<bool>(catalog->mNeighborhoodInventory)));
}
void ShowObjects(Tested<Catalog> &catalog)
{
    Log("-- show objects");
    catalog.CallFace<void>(kCatalogFace, 4, 1u, 0u);
    LogCatalog(catalog);
}
// The player clicks a cell: the grid is told which item is meant, and which keys are held.
void Pick(Tested<Catalog> &catalog, uint32_t index, int32_t keys = 0)
{
    Log("-- pick " + X(index) + " " + N(keys));
    if (catalog->mWindow && catalog->mVisibleCellCount == 0) return Log("no cell to click");
    WindowMessage message = Message(Catalog::kMsgItemSelected, index, 0);
    message.param3 = keys;
    Log("answer " + N(catalog.Call<bool>(40, static_cast<void *>(nullptr), &message)));
    LogCatalog(catalog);
}
void Press(Tested<Catalog> &catalog, uint32_t button)
{
    Log("-- press " + X(button));
    WindowMessage message = Message(WindowMessage::kCommand, 0, button);
    Log("answer " + N(catalog.Call<bool>(39, static_cast<void *>(nullptr), &message)));
    LogCatalog(catalog);
}
void Select(Tested<Catalog> &catalog, Article *article)
{
    Log("-- select " + (article ? article->name : std::string("nothing")));
    catalog.CallFace<void>(kCatalogFace, 21, article ? article->AsProduct() : nullptr);
    LogCatalog(catalog);
}
// A message of the framework.
void Hear(Tested<Catalog> &catalog, CatalogParts &parts, uint32_t type, uint32_t data1, bool hasData2 = false,
          uint32_t data2 = 0)
{
    Log("-- hear " + X(type) + " " + X(data1));
    Obj &message = parts.world.Make<Obj>("message");
    {
        difftest::NotCounted quiet;
        message.faces[cIGZMessage2Standard::kIid] = &message;
        message.On<4, 0>([=](const uint32_t *) { return type; });
        message.On<9, 0>([=](const uint32_t *) { return data1; });
        message.On<13, 0>([=](const uint32_t *) { return Low8(hasData2); });
        message.On<14, 0>([=](const uint32_t *) { return data2; });
        message.On<15, 0>([=](const uint32_t *) { return data2; });
    }
    Log("heard " + N(catalog.CallFace<bool>(kMsgTarget2Face, 3, &message)) + ", custom content " +
        N(catalog->mAllowsCustomContent) + ", lot inventory " + N(static_cast<bool>(catalog->mLotInventory)));
    LogCatalog(catalog);
}
void HearFunds(Tested<Catalog> &catalog, uint32_t id = Catalog::kMsgFundsChanged)
{
    cGZMessage message{};
    message.mId = id;
    Log("funds message " + X(id) + ": " + N(catalog.CallFace<bool>(kMsgTargetFace, 3, &message)));
}
void LogVisible(Tested<Catalog> &catalog)
{
    Log("visible " + N(catalog.CallFace<bool>(kCatalogFace, 16)) + " in " +
        NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 17)));
}

// What the player does with the grid.
void UseGrid(Tested<Catalog> &catalog, CatalogParts &parts)
{
    ShowObjects(catalog);
    const auto count = catalog.CallFace<uint32_t>(kCatalogFace, 19);
    Log("count " + Count(count) + " " + Count(catalog.Call<uint32_t>(25)));
    for (uint32_t index : {0u, count - 1, count, 0xffffffffu})
        Log("product " + X(index) + ": " + NameOfProduct(catalog.CallFace<void *>(kCatalogFace, 18, index)));

    Pick(catalog, 0xffffffff);
    for (Article *article : parts.objects) Select(catalog, article);
    Select(catalog, nullptr);
    for (uint32_t index : {0u, 0u, 1u, 2u, count - 1, count}) Pick(catalog, index);
    Pick(catalog, 0, 1);
    Pick(catalog, 1, 0x100);

    for (cTSWinProcGrid::GridCell &cell : catalog->mCells) { // the player clicks each
        WindowMessage click = Message(WindowMessage::kCommand, kButtonClicked, kButtonId);
        if (cell.mWinProc) CallSlot<bool>(cell.mWinProc.Get(), 13, cell.mWindow.Get(), &click);
    }
    for (uint32_t button : {Catalog::kSortCollectionButton + 1u, 0x1002u, 0x1003u, 0u}) Press(catalog, button);

    // The size, with the callout shown and not.
    for (bool shown : {false, true}) {
        gDescriptionIsShown = shown;
        for (uint32_t expanded : {1u, 0u}) {
            catalog->mExpanded = expanded;
            Log("-- size changed");
            catalog.Call<void>(41);
        }
    }
    gDescriptionIsShown = false;
    for (bool expandable : {false, true}) {
        catalog->mExpanded = 1;
        Log("-- expandable " + N(expandable));
        catalog.CallFace<void>(kCatalogFace, 23, Low8(expandable));
        LogCatalog(catalog);
    }
    catalog->mExpanded = 0;
}
// What the grid is told.
void HearNews(Tested<Catalog> &catalog, CatalogParts &parts)
{
    InventoryWorld &world = parts.world;
    const int32_t panelMode = parts.panelMode;
    for (int32_t mode : {3, 4, 2, 5}) {
        parts.panelMode = mode;
        parts.funds = mode == 4 ? 1000 : 0;
        for (uint32_t flags : {0u, 1u}) {
            world.grid.flags = flags;
            Log("-- mode " + N(mode) + ", visible " + N(static_cast<int32_t>(flags)));
            HearFunds(catalog);
        }
    }
    HearFunds(catalog, Catalog::kMsgFundsChanged + 1);
    parts.funds = 1000;
    parts.panelMode = panelMode;

    catalog->mCurrentPage = 1;
    for (uint32_t data : {0xffffffffu, 0u, 1u, 0xfffffffeu}) Hear(catalog, parts, Catalog::kMsgTurnPage, data);
    world.root.flags = 0;
    Hear(catalog, parts, Catalog::kMsgTurnPage, 1);
    world.root.flags = 1;
    gz::AnyBoolean no(false), yes(true);
    Hear(catalog, parts, Catalog::kMsgAllowCustomContent, 0, true, U(&no));
    ShowObjects(catalog);
    Hear(catalog, parts, Catalog::kMsgAllowCustomContent, 0, true, 0);
    Hear(catalog, parts, Catalog::kMsgAllowCustomContent, 0, false, U(&yes));
    Hear(catalog, parts, Catalog::kMsgAllowCustomContent, 0, true, U(&yes));
    Hear(catalog, parts, Catalog::kMsgLotLoaded, 7);
    Hear(catalog, parts, Catalog::kMsgLotLoaded + 1, 7);
    Obj other("other message"); // no message of the framework
    Log("heard " + N(catalog.CallFace<bool>(kMsgTarget2Face, 3, &other)));
}
void CatalogLife(Tested<Catalog> &catalog, CatalogParts &parts)
{
    InventoryWorld &world = parts.world;
    for (int i = 0; i < 2; ++i) catalog->mRows[i] = 7, catalog->mMaxCells[i] = 7, catalog->mThumbMarginX[i] = 7,
                                catalog->mThumbMarginY[i] = 7;
    // Before there is a window.
    for (unsigned slot : {14u, 15u}) catalog.CallFace<void>(kCatalogFace, slot);
    LogVisible(catalog);
    HearFunds(catalog);
    catalog.Call<void>(41); // the size changed
    ShowObjects(catalog);
    Pick(catalog, 0);
    catalog.CallFace<void>(kCatalogFace, 20);
    LogCatalog(catalog);

    Attach(catalog, parts);
    for (unsigned slot : {14u, 15u, 14u}) {
        catalog.CallFace<void>(kCatalogFace, slot);
        world.grid.flags = slot == 14 ? 1 : 0;
        LogVisible(catalog);
    }
    for (uint32_t id : {catalog.Call<uint32_t>(42), catalog.Call<uint32_t>(43)}) Log("image " + X(id));
    UseGrid(catalog, parts);
    for (int i = 0; i < 2; ++i) { // hidden with its callout, and when that is gone
        catalog.CallFace<void>(kCatalogFace, 15);
        catalog.CallFace<void>(kCatalogFace, 14);
    }
    HearNews(catalog, parts);

    for (bool isForCommunityLot : {true, false}) {
        catalog.CallFace<void>(kCatalogFace, 22, Low8(isForCommunityLot));
        ShowObjects(catalog);
        Pick(catalog, 0);
    }
    Detach(catalog, parts);
    Pick(catalog, 0);
}

// Cells that aren't the catalog's own, and indices past the end.
void ForeignCells(Tested<Catalog> &catalog, CatalogParts &parts)
{
    InventoryWorld &world = parts.world;
    cTSWinProcGrid::GridCell cell, empty, foreign, windowOnly;
    Log("made " + N(catalog.Call<bool>(28, &world.grid, &cell)) + " " + NameOf(U(cell.mWindow.Get())) +
        N(static_cast<bool>(cell.mWinProc)));
    if (cell.mWindow) catalog.Call<void>(30, &cell, 9u); // the grid has no window yet
    Attach(catalog, parts);
    if (!cell.mWinProc) return Detach(catalog, parts);
    ShowObjects(catalog);
    foreign.mWindow = cell.mWindow;
    foreign.mWinProc = static_cast<cIGZWinProc *>(catalog.get());
    windowOnly.mWindow = cell.mWindow;
    int place = 0;
    Pick(catalog, 1);
    const auto *const thumbnail = reinterpret_cast<const CatalogThumbnail *>(cell.mWinProc.Get());
    for (cTSWinProcGrid::GridCell *each : {&cell, &empty, &foreign, &windowOnly}) {
        Log("-- cell " + N(place++));
        for (uint32_t index : {0u, 1u, catalog.Call<uint32_t>(25) - 1, catalog.Call<uint32_t>(25), 0xffffffffu})
            Log("filled " + N(catalog.Call<bool>(27, each, index)) + ", " + State(*thumbnail));
        for (uint32_t index : {0u, 0x31u}) {
            catalog.Call<void>(30, each, index);
            Log(State(*thumbnail));
        }
        catalog.Call<void>(35, each);
        Log(State(*thumbnail) + ", " + Controls(*thumbnail));
    }
    {
        difftest::NotCounted quiet;
        catalog->mCells.clear();
        for (const auto &each : {empty, foreign, cell}) catalog->mCells.push_back(each);
    }
    catalog->mVisibleCellCount = 3;
    catalog.Call<bool>(27, &cell, 0u);
    world.grid.flags = 1;
    parts.funds = 0;
    HearFunds(catalog);
    Log(State(*thumbnail));
    catalog->mVisibleCellCount = 2; // the third is out of sight
    parts.funds = 100000;
    HearFunds(catalog);
    Log(State(*thumbnail));
    {
        difftest::NotCounted quiet;
        catalog->mCells.clear();
    }
    CallSlot<bool>(cell.mWinProc.Get(), 7, cell.mWindow.Get(), static_cast<void *>(nullptr));
    Detach(catalog, parts);
}

void FillCatalog(Catalog &catalog, World &world)
{
    Fill(world, catalog.mDescription, "description");
    Fill(world, catalog.mCollection, "itsCollection");
    Fill(world, catalog.mLotInventory, "lotInventory");
    Fill(world, catalog.mNeighborhoodInventory, "neighborhoodInventory");
    Fill(world, catalog.mWindow, "window");
    for (const char *label : {"first", "second"}) catalog.mProducts.emplace_back(NewArticle(world, label).AsProduct());
}

// Shows a collection, or none.
void ShowCollection(Tested<Catalog> &catalog, Obj *collection)
{
    Log("-- show " + (collection ? collection->name : std::string("none")));
    catalog.CallFace<void>(kCatalogFace, 8, collection);
    LogCatalog(catalog);
}
void CollectionLife(Tested<Catalog> &catalog, CatalogParts &parts)
{
    Attach(catalog, parts);
    Press(catalog, Catalog::kRemoveFromCollectionButton); // no collection
    ShowCollection(catalog, &parts.collection);
    for (uint32_t button : {Catalog::kRemoveFromCollectionButton, Catalog::kSortCollectionButton}) Press(catalog, button);
    for (uint32_t index : {1u, 0u}) {
        Pick(catalog, index);
        Press(catalog, Catalog::kRemoveFromCollectionButton);
    }
    Pick(catalog, 0);
    Press(catalog, Catalog::kSortCollectionButton);
    nTSCASCore::BinList taken;
    parts.items.swap(taken); // someone took all of them out
    ShowCollection(catalog, &parts.collection);
    catalog->mOverlayWin = nullptr;
    ShowCollection(catalog, &parts.collection);
    catalog->mOverlayWin = parts.overlay.As<ifaces::cIGZWin>();
    ShowCollection(catalog, nullptr);
    Press(catalog, Catalog::kSortCollectionButton);
    ShowObjects(catalog);
    Pick(catalog, 1);
    Press(catalog, Catalog::kRemoveFromCollectionButton);
    ShowCollection(catalog, &parts.collection);
    catalog.CallFace<void>(kCatalogFace, 20);
    LogCatalog(catalog);
    parts.items.swap(taken);
    ShowCollection(catalog, &parts.collection);
    Detach(catalog, parts);
    parts.items.swap(taken);
}
void FillCollection(CatalogParts &parts)
{
    AddSomeObjects(parts);
    parts.world.dialogAnswer = kAnswerYes;
    parts.Collect(parts.objects[4], 0x11);
    parts.Collect(nullptr, 0x12); // its product is gone
    parts.Collect(parts.objects[1], 0x13);
    {
        difftest::NotCounted quiet;
        parts.items.emplace_back(); // a place without an item
    }
    parts.Collect(parts.objects[0], 0x14);
}

// The button that uninstalls, over the objects (0) or the products of a kind.
void UninstallLife(Tested<Catalog> &catalog, CatalogParts &parts, uint32_t kind)
{
    const auto show = [&] {
        if (kind == 0) return ShowObjects(catalog);
        catalog.CallFace<void>(kCatalogFace, 3, kind);
        LogCatalog(catalog);
    };
    Attach(catalog, parts);
    Press(catalog, Catalog::kRemoveCustomContentButton); // nothing is there
    show();
    Press(catalog, Catalog::kRemoveCustomContentButton); // nothing is selected
    for (uint32_t index : {1u, 0u}) {
        Pick(catalog, index);
        Press(catalog, Catalog::kRemoveCustomContentButton);
        show();
    }
    Detach(catalog, parts);
}

} // namespace

DIFF_TEST(TSWinProcCatalogThumbnail_Lifetime, 0x7ce1f2) // and 0x7ce241, 0x7ce2e4, 0x7ce31f
{
    CatalogStands stands;
    CheckInterfaces<CatalogThumbnail>(ctx, "CatalogThumbnail", {CatalogThumbnail::kIID, cTSWinProcGridThumbnail::kIID});
    CheckDeleting<CatalogThumbnail>(ctx, "CatalogThumbnail", &FillThumbnail);
    CheckLifetime<CatalogThumbnail>(ctx, "CatalogThumbnail", &FillThumbnail, [](const CatalogThumbnail &thumbnail) {
        Log(State(thumbnail));
        Log(Controls(thumbnail));
    });
}

// and 0x7ce9c3, 0x7cec18, 0x7ceb83, 0x7ce316, 0x7ce56d, 0x7ce34d, 0x7ce5a7, 0x7ce98f, 0x7ceb47, 0x7ceb65, 0x7ce718, 0x7ce303
DIFF_TEST(TSWinProcCatalogThumbnail_WholeLife, 0x7ce733)
{
    CatalogStands stands;
    using Pictures = InventoryWorld::Pictures;
    const auto without = [](uint32_t id) {
        return [id](CatalogParts &parts) { parts.tweakCell = [id](CatalogCell &cell) { cell.Remove(id); }; };
    };
    const auto business = [](CatalogParts &parts) { parts.seasonView = kBusinessView; };
    const auto businessWithout = [=](uint32_t id) {
        return [=](CatalogParts &parts) {
            business(parts);
            without(id)(parts);
        };
    };
    const auto setting = [](bool value) { return [value](CatalogParts &parts) { parts.flags["showCatalogID"] = value; }; };
    const CatalogVariant variants[] = {
        {"as it is", kNoChange},
        {"without a button", without(kButtonId)},
        {"without a picture", without(2)},
        {"without a frame", without(CatalogThumbnail::kFrame)},
        {"without a business frame", without(CatalogThumbnail::kBusinessFrame)},
        {"without a frame for what isn't for sale", without(CatalogThumbnail::kNotForSaleFrame)},
        {"without a mark", without(CatalogThumbnail::kSortsFirstMark)},
        {"without a mask", without(CatalogThumbnail::kUnavailableMask)},
        {"without the mask's image", [](CatalogParts &parts) {
             parts.tweakCell = [](CatalogCell &cell) { cell.mask.image = nullptr; };
         }},
        {"without the frames' image", [](CatalogParts &parts) {
             parts.tweakCell = [](CatalogCell &cell) { cell.frame.image = nullptr; };
         }},
        {"without pictures", [](CatalogParts &parts) { parts.world.pictures = Pictures::kNone; }},
        {"without stored pictures", [](CatalogParts &parts) { parts.world.pictures = Pictures::kScene; }},
        {"without the picture service", [](CatalogParts &parts) { parts.world.havePictureService = false; }},
        {"in a business", business},
        {"in a business without a button", businessWithout(kButtonId)},
        {"in a business without its frame", businessWithout(CatalogThumbnail::kBusinessFrame)},
        {"in a business without a frame for what isn't for sale", businessWithout(CatalogThumbnail::kNotForSaleFrame)},
        {"in a view of business without one", [=](CatalogParts &parts) {
             business(parts);
             gBusiness = nullptr;
         }},
        {"in the neighbourhood", [=](CatalogParts &parts) {
             business(parts);
             parts.mode = kModeNeighborhood;
         }},
        {"without a family", [](CatalogParts &parts) { parts.familyObj = nullptr; }},
        {"with the products' keys", setting(true)},
        {"with the products' keys off", setting(false)},
        {"without settings", [](CatalogParts &parts) { parts.world.services.erase({0x0ac1887e, 0x4bb0d269}); }},
    };
    for (const CatalogVariant &variant : variants) {
        const auto tweak = [&](CatalogParts &parts) {
            AddSomeObjects(parts);
            variant.tweak(parts);
        };
        CompareCatalogs<CatalogThumbnail>(ctx, "catalog thumbnail " + variant.name, "attached 1", tweak, &ThumbnailLife);
    }
}

DIFF_TEST(TSWinProcCatalog_Lifetime, 0x74f829) // and 0x74f936, 0x74f9fb, 0x75204e
{
    CatalogStands stands;
    CheckInterfaces<Catalog>(ctx, "Catalog", {cITSWinProcCatalog::kIID, cITSWinProcGrid::kIID, cIGZMessageTarget::kIid,
                                              cIGZMessageTarget2::kMessageTarget2Iid});
    CheckDeleting<Catalog>(ctx, "Catalog", &FillCatalog);
    CheckLifetime<Catalog>(ctx, "Catalog", &FillCatalog, [](const Catalog &catalog) {
        std::string line = N(catalog.mIsForCommunityLot) + N(catalog.mIsFilling) + N(catalog.mAllowsCustomContent) + ", flags " +
                           X(catalog.mFlags) + ", old messages";
        for (uint32_t id : catalog.mNotificationHelp.mIds) line += " " + X(id);
        line += ", messages";
        for (uint32_t id : catalog.mMessageIds) line += " " + X(id);
        Log(line + ", " + Products(catalog) + ", " +
            Names({catalog.mDescription.Get(), catalog.mLotInventory.Get(), catalog.mNeighborhoodInventory.Get(),
                   catalog.mCollection.Get()}));
    });
}

// and 0x7526d5, 0x752890, 0x752852, 0x752966, 0x7502ae, 0x7502b4, 0x75002e, 0x7500e5, 0x751f6c, 0x7524c4, 0x750204, 0x7520c6,
// 0x751ee8, 0x7522c6, 0x7502dc, 0x7502ba, 0x752031, 0x74ff0b, 0x75211d, 0x7520ef, 0x7521ed, 0x74ff2c, 0x752161, 0x7502f3
DIFF_TEST(TSWinProcCatalog_WholeLife, 0x752a37)
{
    CatalogStands stands;
    const auto mode = [](uint32_t id) { return [id](CatalogParts &parts) { parts.mode = id; }; };
    const auto cells = [](size_t count) { return [count](CatalogParts &parts) { parts.world.cellCount = count; }; };
    const auto setting = [](bool value) { return [value](CatalogParts &parts) { parts.flags["allowCustomContent"] = value; }; };
    const CatalogVariant variants[] = {
        {"as it is", kNoChange},
        {"in a business", [](CatalogParts &parts) { parts.seasonView = kBusinessView; }},
        {"in the neighbourhood", mode(kModeNeighborhood)},
        {"when the neighbourhood opens", mode(cTSGameStateController::kModeEnteringNeighborhood)},
        {"when the neighbourhood closes", mode(cTSGameStateController::kModeLeavingNeighborhood)},
        {"when the game starts", mode(cTSGameStateController::kModeStartup)},
        {"without a callout", [](CatalogParts &) { gDescriptionLoads = false; }},
        {"without an owner", [](CatalogParts &parts) { parts.ownerObj = nullptr; }},
        {"without a header", [](CatalogParts &parts) { parts.world.headerOf[0] = nullptr; }},
        {"without a place for the cells", [](CatalogParts &parts) { parts.world.thumbsOf[1] = nullptr; }},
        {"with one cell", cells(1)},
        {"with a cell for every product", cells(7)},
        {"without the thumbnail's script", [](CatalogParts &parts) { parts.world.scriptsLoad = false; }},
        {"with a thumbnail without a window", [](CatalogParts &parts) { parts.world.makePanel = nullptr; }},
        {"without a neighbourhood", [](CatalogParts &parts) { parts.world.neighborhoodObj = nullptr; }},
        {"without the lot's inventory", [](CatalogParts &parts) { parts.lotInventoryObj = nullptr; }},
        {"without custom content", setting(false)},
        {"with custom content", setting(true)},
        {"without the property manager", [](CatalogParts &parts) {
             parts.world.services.erase({cGZPropertyManagerString::kServiceId, cIGZPropertyManagerString::kIid});
         }},
        {"without buttons", [](CatalogParts &parts) {
             for (int i = 0; i < 2; ++i) parts.corner[i].children.clear(), parts.container[i].children.clear();
         }},
        {"in another mode", [](CatalogParts &parts) { parts.panelMode = 2; }},
    };
    for (const CatalogVariant &variant : variants) {
        gDescriptionLoads = true;
        const auto tweak = [&](CatalogParts &parts) {
            AddSomeObjects(parts);
            variant.tweak(parts);
        };
        CompareCatalogs<Catalog>(ctx, "catalog " + variant.name, "attached 1", tweak, &CatalogLife);
    }
    gDescriptionLoads = true;
    CompareCatalogs<Catalog>(ctx, "catalog with other cells", "filled 1", &AddSomeObjects, &ForeignCells);
    CompareCatalogs<Catalog>(ctx, "catalog that makes no cell", "made 0",
                             [](CatalogParts &parts) { parts.world.scriptsLoad = false; }, &ForeignCells);
    CompareCatalogs<Catalog>(ctx, "catalog without globals", "attached 1", &AddSomeObjects,
                             [](Tested<Catalog> &catalog, CatalogParts &parts) {
                                 parts.world.cells.Set(0x10cc288, nullptr);
                                 Attach(catalog, parts);
                                 Hear(catalog, parts, Catalog::kMsgLotLoaded, 7);
                                 Detach(catalog, parts);
                             });
}

// A collection: what it shows, and its two buttons.
DIFF_TEST(TSWinProcCatalog_Collection, 0x751c3b) // and 0x751e43, 0x750e83, 0x7524c4, 0x751f6c
{
    CatalogStands stands;
    const CatalogVariant variants[] = {
        {"as it is", kNoChange, "sort collection"},
        {"not agreed to", [](CatalogParts &parts) { parts.world.dialogAnswer = kAnswerYes + 1; }},
        {"that keeps its items", [](CatalogParts &parts) { parts.isRemovedFromCollection = false; }},
        {"with a product without an id", [](CatalogParts &parts) { parts.hasItemId = false; }},
        {"without items", [](CatalogParts &parts) { parts.hasItems = false; }},
        {"without the collections' service", [](CatalogParts &parts) { parts.collectionsObj = nullptr; }},
        {"without the UI services", [](CatalogParts &parts) { parts.world.services.erase({0x0bd09b0b, 0xebd09b07}); }},
        {"without the dialogs' service", [](CatalogParts &parts) { parts.dialogsObj = nullptr; }},
        {"without the sort dialog", [](CatalogParts &parts) { parts.sortDialogObj = nullptr; }},
        {"without custom content", [](CatalogParts &parts) { parts.flags["allowCustomContent"] = false; }},
    };
    for (const CatalogVariant &variant : variants) {
        const auto tweak = [&](CatalogParts &parts) {
            FillCollection(parts);
            variant.tweak(parts);
        };
        CompareCatalogs<Catalog>(ctx, "collection " + variant.name, variant.expected, tweak, &CollectionLife);
    }
}

// The button that uninstalls custom content.
DIFF_TEST(TSWinProcCatalog_RemoveCustomContent, 0x7517eb)
{
    CatalogStands stands;
    const auto removes = [](std::vector<size_t> places) {
        return [=](CatalogParts &parts) {
            parts.removed.clear();
            for (size_t place : places) parts.removed.push_back(parts.objects.at(place));
        };
    };
    const CatalogVariant variants[] = {
        {"when agreed", kNoChange},
        {"in the build mode", [](CatalogParts &parts) { parts.panelMode = 4; }},
        {"in another mode", [](CatalogParts &parts) { parts.panelMode = 2; }},
        {"when not agreed", [](CatalogParts &parts) { parts.world.dialogAnswer = kAnswerYes + 1; }},
        {"when it is in use", [](CatalogParts &parts) { parts.canRemove = false; }},
        {"when it fails", [](CatalogParts &parts) { parts.isRemoved = false; }},
        {"without undo", [](CatalogParts &parts) { parts.undoObj = nullptr; }},
        {"of several", removes({0, 1, 4})},
        {"of nothing", removes({})},
        {"of one that isn't shown", removes({3, 2})},
    };
    for (const CatalogVariant &variant : variants) {
        const auto tweak = [&](CatalogParts &parts) {
            AddSomeObjects(parts);
            parts.removed = {parts.objects[1]};
            parts.world.dialogAnswer = kAnswerYes;
            variant.tweak(parts);
        };
        CompareCatalogs<Catalog>(ctx, "custom content " + variant.name, "attached 1", tweak,
                                 [](Tested<Catalog> &catalog, CatalogParts &parts) { UninstallLife(catalog, parts, 0); });
    }
    // Roof patterns, of which one must be left.
    for (size_t count : {size_t{1}, size_t{2}, size_t{4}}) {
        const auto tweak = [count](CatalogParts &parts) {
            for (size_t i = 0; i < count; ++i) {
                Article &tiles = parts.Add(parts.roofPatterns, "tiles" + Count(i));
                tiles.sortsFirst = i != 2;
                tiles.interfaces[kRoofPatternProductIid] = reinterpret_cast<Product::Face *>(&tiles.kind);
            }
            parts.removed = {parts.roofPatterns[0]};
            parts.world.dialogAnswer = kAnswerYes;
        };
        CompareCatalogs<Catalog>(ctx, "custom roofs of " + Count(count), "attached 1", tweak,
                                 [](Tested<Catalog> &catalog, CatalogParts &parts) {
                                     UninstallLife(catalog, parts, static_cast<uint32_t>(CatalogKind::RoofPatterns));
                                 });
    }
    // Products that are neither.
    CompareCatalogs<Catalog>(
        ctx, "custom fence arches", "attached 1",
        [](CatalogParts &parts) {
            for (int i = 0; i < 3; ++i) parts.Add(parts.arches, "arch" + N(i));
            parts.removed = parts.arches;
            parts.world.dialogAnswer = kAnswerYes;
        },
        [](Tested<Catalog> &catalog, CatalogParts &parts) {
            UninstallLife(catalog, parts, static_cast<uint32_t>(CatalogKind::FencesAndArches));
        });
}
