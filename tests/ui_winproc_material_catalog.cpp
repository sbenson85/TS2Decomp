// Differential tests for the grid of an object's materials (docs/subsystems/ui-game.md, "The material catalog"):
//   - cTSWinProcMaterialCatalog    (0x188 bytes, vtable 0xe00e20, +8 0xe00edc, +0xc 0xe00ef0, +0x160 0xe00f04)
//   - cTSWinProcMaterialThumbnail  (0x20 bytes, 0xe00f64, +8 0xe00fcc)
//   - AcquireCustomContentSupport  (0x74f804)
// tests/ui_winproc_product_description_popup.cpp has the callout that shows two of these grids.
//
// The world is the inventory panel's (tests/ui_inventory_fx.h) with materials (tests/ui_material_catalog_fx.h). The larger
// bodies of cTSWinProcGrid are stood in for on both sides. The logs hold the calls with an effect, not how often or in which
// order a getter is asked.
//
// Narrowings:
//   - 0x7c21b3: a new thumbnail's index (+0x1c) is not compared: the original leaves it unset (its last store is at
//     0x7c21f1), and 0x7c2f45 sets it before a cell is shown.
//   - 0x7c2132: a new catalog's selection (+0x16c) and whether that material is in use (+0x170) are not compared: the
//     original leaves them unset. 0x7c255b sets the first before there is a material, 0x7c299b the second before it shows
//     the button that reads it.
#include "ui_material_catalog_fx.h"
#include "vt_pairs.h"

#include "ui/CustomContentService.h"

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcMaterialCatalog+0", MaterialCatalog::kOriginalVTable, &MaterialCatalog::OwnVTable},
    {"cTSWinProcMaterialCatalog+8", MaterialCatalog::kOriginalGridVTable, &MaterialCatalog::OwnGridVTable},
    {"cTSWinProcMaterialCatalog+12", MaterialCatalog::kOriginalMsgTargetVTable, &MaterialCatalog::OwnMsgTargetVTable},
    {"cTSWinProcMaterialCatalog+352", MaterialCatalog::kOriginalCatalogVTable, &MaterialCatalog::OwnCatalogVTable},
    {"cTSWinProcMaterialThumbnail+0", MaterialThumbnail::kOriginalVTable, &MaterialThumbnail::OwnVTable},
    {"cTSWinProcMaterialThumbnail+8", MaterialThumbnail::kOriginalFaceVTable, &MaterialThumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kButtonClicked = 0x287259f6, kButtonNews = 0x287259f0, kControlKey = 0x11, kShiftKey = 0x10;
constexpr uint32_t kThumbnailClicked = 0x0c58bb8c, kPictureRemoved = 0x0fb2d407;

// ---- the thumbnail ---------------------------------------------------------------------------------------------------

std::string Contents(const MaterialThumbnail &thumbnail)
{
    return Names({thumbnail.mSelector.Get(), thumbnail.mMaterial.Get(), thumbnail.mWindow.Get(), thumbnail.mMask.Get()});
}
void SetMaterial(Tested<MaterialThumbnail> &thumbnail, Selector *selector, Material *material)
{
    Log("-- material " + (material ? material->name : std::string("none")) + " of " + (selector ? selector->name : "none"));
    thumbnail.CallFace<void>(kThumbnailFace, 5, selector, material);
    Log(Contents(*thumbnail.get()));
}
void ThumbnailLife(Tested<MaterialThumbnail> &thumbnail, MaterialParts &parts)
{
    Selector &sofa = parts.world.Kind(kSofaGuid);
    MaterialCell &cell = parts.AddCell();
    SetMaterial(thumbnail, &sofa, &parts.Named("oak")); // no window
    Log("attached " + N(thumbnail.Call<bool>(6, &cell.window, static_cast<void *>(nullptr))) + ", " + Contents(*thumbnail.get()));
    Log("window " + NameOf(thumbnail.CallFace<uint32_t>(kThumbnailFace, 3)));
    SetMaterial(thumbnail, nullptr, &parts.Named("oak"));
    SetMaterial(thumbnail, &sofa, nullptr);
    for (uint32_t index : {0x71u, 0u, 0xfffffff0u}) {
        thumbnail.CallFace<void>(kThumbnailFace, 6, index);
        Log("index " + X(thumbnail.CallFace<uint32_t>(kThumbnailFace, 7)));
    }
    for (const char *name : {"oak", "neon", "lace", "oak"}) SetMaterial(thumbnail, &sofa, &parts.Named(name));
    for (bool selected : {true, false}) thumbnail.CallFace<void>(kThumbnailFace, 4, Low8(selected));

    const uint32_t commands[][2] = {{kButtonClicked, 1}, {kButtonClicked, 2}, {kButtonNews, 1}, {kButtonNews, 2},
                                    {kButtonClicked + 1, 1}, {0, 1}};
    for (const std::set<uint32_t> &keys : {std::set<uint32_t>{}, {kControlKey}, {kShiftKey}}) {
        gKeysDown = keys;
        for (const auto &command : commands) {
            Log("-- command " + X(command[0]) + " " + X(command[1]) + " with " + Count(keys.size() + keys.count(kControlKey)));
            WindowMessage message = Message(WindowMessage::kCommand, command[0], command[1]);
            Log("answer " + N(thumbnail.Call<bool>(3, &cell.window, &message)));
        }
    }
    gLogReleases = true;
    Log("detached " + N(thumbnail.Call<bool>(7, &cell.window, static_cast<void *>(nullptr))) + ", " +
        Contents(*thumbnail.get()));
    gLogReleases = false;
    gKeysDown.clear();
    WindowMessage click = Message(WindowMessage::kCommand, kButtonClicked, 2); // no window any more
    Log("answer " + N(thumbnail.Call<bool>(3, &cell.window, &click)));
}

// ---- the catalog -----------------------------------------------------------------------------------------------------

void LogCatalog(Tested<MaterialCatalog> &catalog)
{
    std::string line = Count(catalog.Call<uint32_t>(25)) + " materials:";
    for (const auto &material : catalog->mMaterials) line += " " + NameOf(U(material.Get()));
    Log(line + "; page " + Count(catalog->mCurrentPage) + ", selected " + N(static_cast<int32_t>(catalog->mSelectedIndex)) +
        "; " + Names({catalog->mSelector.Get(), catalog->mObject.Get(), catalog->mWindow.Get()}));
}
void SetMaterials(Tested<MaterialCatalog> &catalog, Selector *selector, const std::string &model, const std::string &subset)
{
    Log("-- the " + subset + " of " + model + ", " + (selector ? selector->name : "none"));
    const cRZString modelName(model), subsetName(subset);
    Log("found " + N(catalog.CallFace<bool>(kCatalogFace, 10, selector, &modelName, &subsetName)));
    LogCatalog(catalog);
}
void Send(Tested<MaterialCatalog> &catalog, MaterialParts &parts, uint32_t param1, uint32_t param2)
{
    Log("-- command " + X(param1) + " " + X(param2));
    WindowMessage message = Message(WindowMessage::kCommand, param1, param2);
    Log("answer " + N(catalog.Call<bool>(3, &parts.world.grid, &message)));
    LogCatalog(catalog);
}
void SelectMaterial(Tested<MaterialCatalog> &catalog, Material *material)
{
    Log("-- select " + (material ? material->name : std::string("none")));
    Log("selected " + N(catalog.CallFace<bool>(kCatalogFace, 8, material)) + ": " +
        NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 7)));
    LogCatalog(catalog);
}
void Attach(Tested<MaterialCatalog> &catalog, MaterialParts &parts)
{
    WindowMessage message{};
    Log("attached " + N(catalog.Call<bool>(6, &parts.world.grid, &message)));
    for (int i = 0; i < 2; ++i)
        Log("layout " + N(i) + ": " + N(static_cast<int32_t>(catalog->mRows[i])) + " rows, " +
            N(static_cast<int32_t>(catalog->mMaxCells[i])) + " cells, margins " + N(catalog->mThumbMarginX[i]) + "," +
            N(catalog->mThumbMarginY[i]));
}
void LogVisible(Tested<MaterialCatalog> &catalog)
{
    Log("visible " + N(catalog.CallFace<bool>(kCatalogFace, 5)) + " in " + NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 6)));
}

void CatalogLife(Tested<MaterialCatalog> &catalog, MaterialParts &parts)
{
    InventoryWorld &world = parts.world;
    Selector &sofa = world.Kind(kSofaGuid);
    for (int i = 0; i < 2; ++i) catalog->mRows[i] = 7, catalog->mMaxCells[i] = 7, catalog->mThumbMarginX[i] = 7,
                                catalog->mThumbMarginY[i] = 7;
    // Before there is a window.
    Log("shown " + N(catalog.CallFace<bool>(kCatalogFace, 3)) + N(catalog.CallFace<bool>(kCatalogFace, 4)));
    LogVisible(catalog);
    catalog.CallFace<void>(kCatalogFace, 11, 3u, 4u);
    Attach(catalog, parts);

    for (int i = 0; i < 2; ++i) {
        Log("shown " + N(catalog.CallFace<bool>(kCatalogFace, 3)));
        LogVisible(catalog);
        Log("hidden " + N(catalog.CallFace<bool>(kCatalogFace, 4)));
        LogVisible(catalog);
    }
    SetMaterials(catalog, &sofa, "sofaModel", "frame");
    for (uint32_t index : {0u, 1u, 4u, 5u, 0xffffffffu})
        Log("material " + X(index) + ": " + NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 13, index)));
    Log("count " + Count(catalog.CallFace<uint32_t>(kCatalogFace, 12)) + ", " +
        NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 7)));
    for (const char *name : {"steel", "oak", "wool", "lace", "lace"}) SelectMaterial(catalog, &parts.Named(name));
    SelectMaterial(catalog, nullptr);
    for (uint32_t index : {0u, 0u, 1u, 3u, 2u, 9u, 0u, 0xffffffffu}) Send(catalog, parts, kThumbnailClicked, index);
    Send(catalog, parts, kPictureRemoved, 0);
    Send(catalog, parts, kThumbnailClicked + 1, 0);
    for (cTSWinProcGrid::GridCell &cell : catalog->mCells) { // the player clicks each
        WindowMessage click = Message(WindowMessage::kCommand, kButtonClicked, 1);
        if (cell.mWinProc) CallSlot<bool>(cell.mWinProc.Get(), 3, cell.mWindow.Get(), &click);
    }

    SetMaterials(catalog, &sofa, "sofaModel", "cushion");
    SelectMaterial(catalog, &parts.Named("wool"));
    SetMaterials(catalog, &sofa, "", "frame");
    SetMaterials(catalog, &sofa, "bedModel", "frame");
    SelectMaterial(catalog, &parts.Named("linen"));
    SetMaterials(catalog, &sofa, "chairModel", "frame");
    SetMaterials(catalog, &sofa, "sofaModel", "legs");
    SetMaterials(catalog, nullptr, "sofaModel", "frame");
    SetMaterials(catalog, &sofa, "sofaModel", "frame");
    SetMaterials(catalog, nullptr, "sofaModel", ""); // keeps the kind of object

    SetMaterials(catalog, &sofa, "sofaModel", "frame");
    parts.owner.name = "owner'";
    gLogReleases = true;
    WindowMessage message{};
    Log("detached " + N(catalog.Call<bool>(7, &world.grid, &message)));
    gLogReleases = false;
    LogCatalog(catalog);
    SetMaterials(catalog, &sofa, "sofaModel", "frame"); // there is nowhere to show them
    SelectMaterial(catalog, &parts.Named("neon"));
}

// The materials by an object of the game.
void SetObjects(Tested<MaterialCatalog> &catalog, MaterialParts &parts)
{
    InventoryWorld &world = parts.world;
    Attach(catalog, parts);
    Selector &sofa = world.Kind(kSofaGuid);
    Selector &part = world.Make<Selector>("sofaPart", 0x301u);
    MaterialParts::SetUpSelector(part);
    part.master = &sofa;
    Selector &loose = world.Make<Selector>("loose", 0x302u);
    loose.master = nullptr;
    const cRZString model("sofaModel"), frame("frame"), none("");
    const auto set = [&](Item *object, const cRZString &modelName, const cRZString &subset) {
        Log("-- the object " + (object ? object->name : std::string("none")));
        Log("found " + N(catalog.CallFace<bool>(kCatalogFace, 9, object, &modelName, &subset)));
        LogCatalog(catalog);
    };
    Item &first = world.AddObject("first", 301, &part);
    set(&first, model, frame);
    set(nullptr, model, frame);
    set(&world.AddObject("second", 302, &sofa), none, frame);
    set(&world.AddObject("third", 303, &loose), model, frame);
    set(&world.AddObject("fourth", 304, nullptr), model, frame);
    set(&first, model, none);
    gLogReleases = true;
    WindowMessage message{};
    Log("detached " + N(catalog.Call<bool>(7, &world.grid, &message)));
    gLogReleases = false;
    LogCatalog(catalog);
}

const std::string kThird = "the third";

// The button that removes a custom material.
void RemoveMaterials(Tested<MaterialCatalog> &catalog, MaterialParts &parts, const std::vector<std::string> &names)
{
    InventoryWorld &world = parts.world;
    Attach(catalog, parts);
    SetMaterials(catalog, &world.Kind(kSofaGuid), "sofaModel", "frame");
    Send(catalog, parts, cTSWinProcGrid::kCommandGrid, 10); // none is selected
    for (const std::string &name : names) {
        // By its place it can be the same material as an earlier one.
        if (name == kThird) Send(catalog, parts, kThumbnailClicked, 2);
        else SelectMaterial(catalog, &parts.Named(name));
        Send(catalog, parts, cTSWinProcGrid::kCommandGrid, 10);
        Send(catalog, parts, cTSWinProcGrid::kCommandGrid, 10); // the next one
    }
    Send(catalog, parts, cTSWinProcGrid::kCommandGrid, 11);
    Send(catalog, parts, cTSWinProcGrid::kCommandGrid, 0x1002); // the grid's own
}

// Puts the button in the grid's window, a level down.
void AddRemoveButton(MaterialParts &parts)
{
    Button &button = parts.world.Make<Button>("removeButton", 10u);
    parts.world.AddControl(button);
    KeepState(button.window);
    parts.world.collapsed.children.push_back(&button);
}

// Cells that aren't the catalog's own, and indices past the end.
void ForeignCells(Tested<MaterialCatalog> &catalog, MaterialParts &parts)
{
    InventoryWorld &world = parts.world;
    catalog.Call<uint32_t>(1); // this scenario's reference: a cell takes one as well
    Attach(catalog, parts);
    cTSWinProcGrid::GridCell cell, empty, foreign, windowOnly;
    Log("made " + N(catalog.Call<bool>(28, &world.grid, &cell)) + " " + NameOf(U(cell.mWindow.Get())) +
        N(static_cast<bool>(cell.mWinProc)));
    if (!cell.mWinProc) return;
    SetMaterials(catalog, &world.Kind(kSofaGuid), "sofaModel", "frame");
    foreign.mWindow = cell.mWindow;
    foreign.mWinProc = static_cast<cIGZWinProc *>(catalog.get());
    windowOnly.mWindow = cell.mWindow;
    int place = 0;
    catalog->mSelectedIndex = 1;
    Log("selected " + NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 7)));
    {
        difftest::NotCounted quiet;
        catalog->mMaterials.push_back(catalog->mMaterials[0]); // leaves something behind the end
        catalog->mMaterials.pop_back();
    }
    catalog->mSelectedIndex = catalog.Call<uint32_t>(25);
    Log("selected past the end " + NameOf(catalog.CallFace<uint32_t>(kCatalogFace, 7)));
    catalog->mSelectedIndex = 1;
    for (cTSWinProcGrid::GridCell *each : {&cell, &empty, &foreign, &windowOnly}) {
        Log("-- cell " + N(place++));
        for (uint32_t index : {0u, 1u, 4u, 5u, 0xffffffffu})
            Log("filled " + N(catalog.Call<bool>(27, each, index)));
        Log("filled past the end " + N(catalog.Call<bool>(27, each, catalog.Call<uint32_t>(25))));
        catalog.Call<void>(35, each);
    }
    CallSlot<void>(static_cast<cTSWinProcMaterialThumbnail *>(cell.mWinProc.Get())->GetWindow(), 1); // still its window's
    CallSlot<void>(cell.mWindow.Get(), 2);
    {
        difftest::NotCounted quiet;
        catalog->mCells.clear();
        for (const auto &each : {empty, foreign, windowOnly, cell}) catalog->mCells.push_back(each);
    }
    catalog->mVisibleCellCount = 4;
    for (uint32_t index : {0u, 1u, 0u}) Send(catalog, parts, kThumbnailClicked, index);
    catalog->mVisibleCellCount = 0;
    Send(catalog, parts, kThumbnailClicked, 3);
    SelectMaterial(catalog, &parts.Named("steel"));
    catalog->mCurrentPage = 1;
    Send(catalog, parts, kThumbnailClicked, 3);
    {
        difftest::NotCounted quiet;
        catalog->mCells.clear();
    }
    WindowMessage message{};
    catalog.Call<bool>(7, &world.grid, &message);
    catalog->mVisibleCellCount = 0;
    catalog->mCurrentPage = 0;
    for (uint32_t command : {kThumbnailClicked, kPictureRemoved}) Send(catalog, parts, command, 0); // nobody to tell
}

template <class T> void FillThumbnail(T &thumbnail, World &world)
{
    Fill(world, thumbnail.mSelector, "selector");
    Fill(world, thumbnail.mMaterial, "material");
    Fill(world, thumbnail.mWindow, "window");
    Fill(world, thumbnail.mMask, "mask");
}
void FillCatalog(MaterialCatalog &catalog, World &world)
{
    for (const char *name : {"material1", "material2"})
        catalog.mMaterials.emplace_back(world.Make<Obj>(name).As<cITSModelMaterialEntry>());
    Fill(world, catalog.mSelector, "selector");
    Fill(world, catalog.mObject, "object");
    Fill(world, catalog.mWindow, "window");
}

} // namespace

DIFF_TEST(TSWinProcMaterialThumbnail_Lifetime, 0x7c21b3) // and 0x7c2280, 0x7c231e, 0x7c2a9d
{
    MaterialStands stands;
    CheckInterfaces<MaterialThumbnail>(ctx, "MaterialThumbnail", {cITSWinProcMaterialThumbnail::kIID});
    CheckDeleting<MaterialThumbnail>(ctx, "MaterialThumbnail", &FillThumbnail<MaterialThumbnail>);
    CheckLifetime<MaterialThumbnail>(ctx, "MaterialThumbnail", &FillThumbnail<MaterialThumbnail>,
                                     [](const MaterialThumbnail &thumbnail) { Log(Contents(thumbnail)); });
}

DIFF_TEST(TSWinProcMaterialThumbnail_WholeLife, 0x7c2ae2) // and 0x7c301b, 0x7c34b9, 0x7c33eb, 0x7c333a, 0x7c2d9c
{
    MaterialStands stands;
    using Pictures = InventoryWorld::Pictures;
    const auto without = [](uint32_t id) {
        return [id](MaterialParts &parts) { parts.tweakCell = [id](MaterialCell &cell) { cell.Remove(id); }; };
    };
    const MaterialVariant variants[] = {
        {"as it is", kNoChange},
        {"without a button", without(MaterialThumbnail::kButton)},
        {"without a picture", without(MaterialThumbnail::kPicture)},
        {"without a mark", without(MaterialThumbnail::kCustomContentMark)},
        {"with the mark shown", [](MaterialParts &parts) {
             parts.tweakCell = [](MaterialCell &cell) { cell.mark.flags = 1; };
         }},
        {"without a shape", [](MaterialParts &parts) {
             parts.tweakCell = [](MaterialCell &cell) { cell.picture.image = nullptr; };
         }},
        {"without a parent", [](MaterialParts &parts) {
             parts.tweakCell = [](MaterialCell &cell) { cell.window.parent = nullptr; };
         }},
        {"without pictures", [](MaterialParts &parts) { parts.world.pictures = Pictures::kNone; }},
        {"without stored pictures", [](MaterialParts &parts) { parts.haveStoredPicture = false; }},
        {"without the picture service", [](MaterialParts &parts) { parts.world.havePictureService = false; }},
        {"without custom content", [](MaterialParts &parts) {
             parts.world.services.erase({cTSCustomContentSupport::kServiceId, cTSCustomContentSupport::kIid});
         }},
        {"with the cheats", [](MaterialParts &parts) { parts.cheats = true; }},
    };
    for (const MaterialVariant &variant : variants)
        CompareMaterials<MaterialThumbnail>(ctx, "material thumbnail " + variant.name, "attached 1", variant.tweak, &ThumbnailLife);
}

DIFF_TEST(TSWinProcMaterialCatalog_Lifetime, 0x7c2132) // and 0x7c21fa, 0x7c22fc, 0x7c2a42
{
    MaterialStands stands;
    CheckInterfaces<MaterialCatalog>(ctx, "MaterialCatalog", {cITSWinProcMaterialCatalog::kIID});
    CheckDeleting<MaterialCatalog>(ctx, "MaterialCatalog", &FillCatalog);
    CheckLifetime<MaterialCatalog>(ctx, "MaterialCatalog", &FillCatalog, [](const MaterialCatalog &catalog) {
        Log(N(static_cast<int32_t>(catalog.mRowCount)) + " rows, " + N(static_cast<int32_t>(catalog.mColumnCount)) +
            " columns, " + Count(catalog.mMaterials.size()) + " materials, " +
            Names({catalog.mSelector.Get(), catalog.mObject.Get()}));
    });
}

// 0x7c2132's own slots: 0x7c347e, 0x7c3378, 0x7c2f45, 0x7c233d, 0x7c24a9, 0x7c3001, 0x7c2491, 0x7c2473, 0x7c2db0, 0x7c244b,
// 0x7c2456, and the bodies it shares with other classes: 0x6e10d0, 0x77f9e3, 0x661f79, 0x5da154, 0x6e067c
DIFF_TEST(TSWinProcMaterialCatalog_WholeLife, 0x7c255b) // and 0x7c2e2b, 0x7c299b
{
    MaterialStands stands;
    const auto noService = [](uint32_t id, uint32_t iid) {
        return [=](MaterialParts &parts) { parts.world.services.erase({id, iid}); };
    };
    const auto prefers = [](int32_t field) {
        return [field](MaterialParts &parts) { parts.world.Kind(kSofaGuid).definition.fields[0x66] = field; };
    };
    const MaterialVariant variants[] = {
        {"as it is", kNoChange},
        {"with a button", &AddRemoveButton},
        {"without an owner", [](MaterialParts &parts) { parts.ownerObj = nullptr; }},
        {"without the materials' service", noService(cTSMaterialCatalog::kServiceId, cTSMaterialCatalog::kIid)},
        {"without custom content", [](MaterialParts &parts) {
             AddRemoveButton(parts);
             parts.flags["allowCustomContent"] = false;
             parts.world.services.erase({cTSCustomContentSupport::kServiceId, cTSCustomContentSupport::kIid});
         }},
        {"without custom materials", [](MaterialParts &parts) { parts.flags["allowCustomContent"] = false; }},
        {"with custom materials", [](MaterialParts &parts) { parts.flags["allowCustomContent"] = true; }},
        {"with the preferred materials", prefers(1)},
        {"with the preferred materials but no custom ones", [=](MaterialParts &parts) {
             prefers(3)(parts);
             parts.flags["allowCustomContent"] = false;
         }},
        {"with another flag", prefers(0xfffe)},
        {"with the preferred materials all custom", [=](MaterialParts &parts) {
             prefers(-1)(parts);
             parts.flags["allowCustomContent"] = false;
             for (Material *material : parts.byGuid)
                 if (material && (material->flags & 1)) parts.custom.insert(material);
         }},
        {"without cells", [](MaterialParts &parts) { parts.world.cellCount = 0; }},
        {"with one cell", [](MaterialParts &parts) { parts.world.cellCount = 1; }},
        {"with a cell for every material", [](MaterialParts &parts) { parts.world.cellCount = 6; }},
        {"without the thumbnail's script", [](MaterialParts &parts) { parts.world.scriptsLoad = false; }},
        {"with a thumbnail without a window", [](MaterialParts &parts) { parts.world.makePanel = nullptr; }},
    };
    for (const MaterialVariant &variant : variants)
        CompareMaterials<MaterialCatalog>(ctx, "material catalog " + variant.name, "attached 1", variant.tweak, &CatalogLife);
    CompareMaterials<MaterialCatalog>(ctx, "material catalog of an object", "found 1", kNoChange, &SetObjects); // 0x7c2511
    CompareMaterials<MaterialCatalog>(ctx, "material catalog with other cells", "filled 1", kNoChange, &ForeignCells);
    CompareMaterials<MaterialCatalog>(ctx, "material catalog that makes no cell", "made 0",
                                      [](MaterialParts &parts) { parts.world.scriptsLoad = false; }, &ForeignCells);
}

DIFF_TEST(TSWinProcMaterialCatalog_Remove, 0x7c302c) // and 0x7c299b, 0x7c2e2b
{
    MaterialStands stands;
    const MaterialVariant variants[] = {
        {"when agreed", kNoChange},
        {"when not agreed", [](MaterialParts &parts) { parts.world.dialogAnswer = kAnswerYes + 1; }},
        {"without an answer", [](MaterialParts &parts) { parts.world.dialogAnswer = 0; }},
        {"of a material in use", [](MaterialParts &parts) { parts.isWorn = true; }},
        {"of a material in the object's package", [](MaterialParts &parts) { parts.isInObjectsPackage = true; }},
        {"of a used material in the object's package", [](MaterialParts &parts) {
             parts.isInObjectsPackage = parts.isWorn = true;
         }},
        {"when it fails", [](MaterialParts &parts) { parts.isRemoved = false; }},
        {"without undo", [](MaterialParts &parts) { parts.undoObj = nullptr; }},
        {"without an owner", [](MaterialParts &parts) { parts.ownerObj = nullptr; }},
        {"without custom content", [](MaterialParts &parts) {
             parts.world.services.erase({cTSCustomContentSupport::kServiceId, cTSCustomContentSupport::kIid});
         }},
        {"with one cell", [](MaterialParts &parts) { parts.world.cellCount = 1; }},
        {"with a cell for every material", [](MaterialParts &parts) { parts.world.cellCount = 6; }},
        {"of the only one", [](MaterialParts &parts) { parts.byModel["sofaModel"] = {&parts.Named("lace")}; }},
        {"of the same material twice", [](MaterialParts &parts) { parts.Named("lace").kind = parts.Named("oak").kind; }},
    };
    const std::vector<std::string> orders[] = {{"lace"}, {"steel"}, {"oak"}, {kThird}};
    for (const MaterialVariant &variant : variants) {
        for (const auto &names : orders) {
            const auto tweak = [&](MaterialParts &parts) {
                AddRemoveButton(parts);
                parts.world.dialogAnswer = kAnswerYes;
                variant.tweak(parts);
            };
            CompareMaterials<MaterialCatalog>(ctx, "removal " + variant.name + ", " + names[0], "attached 1", tweak,
                                              [&](Tested<MaterialCatalog> &catalog, MaterialParts &parts) {
                                                  RemoveMaterials(catalog, parts, names);
                                              });
        }
    }
}

DIFF_TEST(AcquireCustomContentSupport, 0x74f804)
{
    MaterialStands stands;
    const auto original = ctx.Original<ScopedRef *(__thiscall *)(ScopedRef *)>(0x74f804);
    InventoryWorld world(ctx);
    MaterialParts parts(world);
    const auto check = [&](const std::string &what, uint32_t expected) {
        for (const bool isOriginal : {true, false}) {
            ScopedRef ref;
            ref.mObject = reinterpret_cast<decltype(ref.mObject)>(0x5a5a5a5a);
            ScopedRef *const answer = isOriginal ? original(&ref) : AcquireCustomContentSupport(&ref);
            Expect(ctx, U(&ref), U(answer), what + ": the answer");
            Expect(ctx, expected, U(ref.mObject), what + ": the service");
            Expect(ctx, expected ? 1 : 0, static_cast<uint32_t>(parts.customContent.refs), what + ": its count");
            if (ref.mObject) --parts.customContent.refs;
        }
    };
    check("with the service", U(&parts.customContent));
    world.services.erase({cTSCustomContentSupport::kServiceId, cTSCustomContentSupport::kIid});
    check("without the service", 0);
    world.cells.Set(0x10c9378, nullptr);
    check("without the framework", 0);
}
