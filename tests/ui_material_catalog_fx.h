#pragma once
// What the inventory's world (tests/ui_inventory_fx.h) lacks for an object's materials: materials, the catalogue that lists
// them, the custom content they may have come as, the developers' settings and cheats, and the cells of a grid of materials.
// tests/ui_winproc_material_catalog.cpp and tests/ui_winproc_product_description_popup.cpp share it.
#include "ui_inventory_routes.h"

#include "cas/cTSMaterialCatalog.h"
#include "cas/cTSModelMaterialEntry.h"
#include "gz/cRZKeyboard.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSCustomContentSupport.h"
#include "ui/cTSWinProcMaterialCatalog.h"
#include "ui/cTSWinProcMaterialThumbnail.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace invfx {

using MaterialCatalog = cTSWinProcMaterialCatalog;
using MaterialThumbnail = cTSWinProcMaterialThumbnail;

template <> inline const Facts &FactsFor<MaterialCatalog>()
{
    static const Facts facts{MaterialCatalog::kSize, 0x7c2132, 0x7c21fa, false, &cTSWinProcMaterialCatalog_Constructor,
                             {{0, MaterialCatalog::kOriginalVTable, 46},
                              {8, MaterialCatalog::kOriginalGridVTable, 4},
                              {0xc, MaterialCatalog::kOriginalMsgTargetVTable, 4},
                              {0x160, MaterialCatalog::kOriginalCatalogVTable, 14}}};
    return facts;
}
template <> inline const Facts &FactsFor<MaterialThumbnail>()
{
    static const Facts facts{MaterialThumbnail::kSize, 0x7c21b3, 0x7c2280, false, &cTSWinProcMaterialThumbnail_Constructor,
                             {{0, MaterialThumbnail::kOriginalVTable, 25}, {8, MaterialThumbnail::kOriginalFaceVTable, 8}}};
    return facts;
}

constexpr uint32_t kCatalogFace = 0x160, kThumbnailFace = 8;

// ---- windows that keep what is done to them --------------------------------------------------------------------------

// The base world's windows only log being moved and shown; the layout code asks them afterwards.
inline void KeepState(Win &window)
{
    window.On<60, 1>([&window](const uint32_t *a) {
        window.width = static_cast<int32_t>(a[0]);
        return Log(window.name + ".SetWidth(" + N(window.width) + ")"), 0u;
    });
    window.On<67, 2>([&window](const uint32_t *a) {
        window.left += static_cast<int32_t>(a[0]);
        window.top += static_cast<int32_t>(a[1]);
        return Log(window.name + ".MoveBy(" + N(static_cast<int32_t>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + ")"), 0u;
    });
    window.On<84, 1>([&window](const uint32_t *a) {
        window.flags = (a[0] & 0xff) ? window.flags | 1 : window.flags & ~1u;
        return Log(window.name + ".SetVisible(" + N(a[0] & 0xff) + ")"), 0u;
    });
    window.On<85, 0>([&window](const uint32_t *) {
        window.flags &= ~1u;
        return Log(window.name + ".Hide"), 0u;
    });
    window.On<86, 0>([&window](const uint32_t *) { return Low8((window.flags & 1) != 0); });
}

// ---- materials -------------------------------------------------------------------------------------------------------

struct Material : Obj {
    std::string model, subset, baseName;
    uint32_t objectGuid, flags = 0;
    int kind; // two entries of a kind are the same material
    Obj base;
    Material(const std::string &label, std::string itsModel, std::string itsSubset, int itsKind)
        : Obj(label), model(std::move(itsModel)), subset(std::move(itsSubset)), baseName(label + "'s base"),
          objectGuid(0x5abc00u + static_cast<uint32_t>(itsKind)), kind(itsKind), base(label + ".base")
    {
        On<3, 0>([this](const uint32_t *) { return U(&base); });
        Get<4>(objectGuid);
        On<5, 1>([this](const uint32_t *a) { return U(::new (reinterpret_cast<void *>(a[0])) GZString(model.c_str())); });
        On<6, 1>([this](const uint32_t *a) { return U(::new (reinterpret_cast<void *>(a[0])) GZString(subset.c_str())); });
        Get<8>(flags);
        On<11, 1>([this](const uint32_t *a) {
            return Low8(a[0] && reinterpret_cast<const Material *>(a[0])->kind == kind);
        });
        base.On<13, 0>([this](const uint32_t *) { return U(baseName.c_str()); });
    }
    cITSModelMaterialEntry *Entry() { return As<cITSModelMaterialEntry>(); }
};

// The window of a cell, as the material thumbnail's script makes it.
struct MaterialCell {
    Win window, mark;
    Button button;
    Bitmap picture;
    Buffer shape;
    explicit MaterialCell(const std::string &label)
        : window(label, 0x500), mark(label + ".mark", MaterialThumbnail::kCustomContentMark),
          button(label + ".button", MaterialThumbnail::kButton), picture(label + ".picture", MaterialThumbnail::kPicture),
          shape(label + ".shape", 8, 8)
    {
        window.children = {&button, &picture, &mark};
        picture.window.width = 44, picture.window.height = 33;
        picture.image = &shape;
        picture.On<4, 1>([this](const uint32_t *a) { // what it shows is what it has from then on
            picture.image = reinterpret_cast<Obj *>(a[0]);
            return Log(picture.name + ".SetImage(" + NameOf(a[0]) + ")"), 0u;
        });
    }
    void Remove(uint32_t id)
    {
        window.children.erase(std::remove(window.children.begin(), window.children.end(), window.Find(id, false)),
                              window.children.end());
    }
};

inline std::set<uint32_t> gKeysDown;
inline bool __cdecl StandKeyDown(uint32_t key) { return gKeysDown.count(key) != 0; }

constexpr uint32_t kSofaGuid = 0x300;
constexpr uint32_t kTextGroup = 0x7fa7dc7c, kDialogTable = 0x16;
constexpr uint32_t kAnswerYes = 0x5301814c;

struct MaterialParts {
    InventoryWorld &world;
    Obj catalogue{"catalogue"}, customContent{"customContent"}, undo{"undo"};
    Obj *undoObj = &undo;
    bool cheats = false, isWorn = false, isInObjectsPackage = false, isRemoved = true, haveStoredPicture = true;
    std::map<std::string, bool> flags;                   // the developers' settings that are set
    std::map<std::string, std::vector<Material *>> byModel;
    std::vector<Material *> byGuid;                      // of kSofaGuid
    std::set<const Obj *> custom;                        // the materials that came as custom content
    Win owner{"owner", 0x600}, *ownerObj = &owner;
    std::vector<std::unique_ptr<MaterialCell>> cells;
    std::function<void(MaterialCell &)> tweakCell = [](MaterialCell &) {};

    explicit MaterialParts(InventoryWorld &itsWorld) : world(itsWorld)
    {
        world.services[{cTSMaterialCatalog::kServiceId, cTSMaterialCatalog::kIid}] = &catalogue;
        world.services[{cTSCustomContentSupport::kServiceId, cTSCustomContentSupport::kIid}] = &customContent;
        world.cells.Set(0x10faf7c, nullptr); // the catalogue's service, looked up once
        SetUpCatalogue();
        SetUpCustomContent();
        world.globals.On<31, 0>([this](const uint32_t *) { return Low8(cheats); });
        world.toolbar.GetObj<47>(undoObj);
        undo.On<7, 0>([](const uint32_t *) { return Log("undo.ClearAll"), 0u; });
        world.settings.On<9, 2>([this](const uint32_t *a) {
            const std::string name = reinterpret_cast<const GZServiceString *>(a[0])->c_str();
            const auto found = flags.find(name);
            if (found == flags.end()) return Low8(false);
            reinterpret_cast<gz::AnyBoolean *>(a[1])->mValue = found->second;
            return Low8(true);
        });
        world.thumbnails.On<27, 9>([this](const uint32_t *a) {
            Log("material picture(" + NameOf(a[0]) + "," + NameOf(a[1]) + "," + NameOf(a[2]) + "," + N(a[3]) + "," + N(a[4]) +
                "," + N(a[7] & 0xff) + "," + N(static_cast<int32_t>(a[8])) + ")");
            return world.Picture(world.pictures == InventoryWorld::Pictures::kPackage,
                                 NameOf(a[0]) + " in " + NameOf(a[1]) + " and " + NameOf(a[2]), a[3], a[4], a[5], a[6]);
        });
        world.thumbnails.On<39, 3>([this](const uint32_t *a) {
            Log("remove picture(" + NameOf(a[0]) + "," + NameOf(a[1]) + "," + NameOf(a[2]) + ")");
            return Low8(haveStoredPicture);
        });
        world.makePanel = [this] { return &AddCell().window; };
        for (const Obj *object : {&catalogue, &customContent, &undo}) world.watched.push_back(object);

        KeepState(world.grid);
        world.grid.On<100, 0>([this](const uint32_t *) { return U(ownerObj); });
        world.AddWindow(owner);
        ListenAs(owner);
        Selector &sofa = world.AddKind(kSofaGuid, "sofa", 0x61);
        SetUpSelector(sofa);
        FillCatalogue();
        for (uint16_t entry : {uint16_t{0xf}, uint16_t{0x10}, uint16_t{0x11}})
            world.Text_(kTextGroup, kDialogTable, entry, "question " + N(entry));
    }

    // A window that logs the messages sent to it.
    static void ListenAs(Win &window)
    {
        window.On<3, 1>([&window](const uint32_t *a) {
            const auto *message = reinterpret_cast<const WindowMessage *>(a[0]);
            const std::string first = message->id == MaterialCatalog::kMsgMaterialRemoved
                                          ? NameOf(static_cast<uint32_t>(message->param1))
                                          : X(static_cast<uint32_t>(message->param1));
            Log(window.name + " told " + X(message->id) + " " + first + " " + X(static_cast<uint32_t>(message->param2)) + " " +
                X(static_cast<uint32_t>(message->param3)));
            return 1u;
        });
    }
    // The fields of a kind of object that only the materials' code and the callout ask for.
    static void SetUpSelector(Selector &selector)
    {
        Definition &definition = selector.definition;
        definition.On<5, 1>([&definition](const uint32_t *a) { return static_cast<uint32_t>(Find(definition.fields, a[0])); });
    }

    void SetUpCatalogue()
    {
        const auto fill = [](uint32_t out, const std::vector<Material *> &materials) {
            auto *const list = reinterpret_cast<ServiceRefVector *>(out);
            for (Material *material : materials) list->PushBack(material);
        };
        const auto text = [](uint32_t string) {
            return string ? "'" + *reinterpret_cast<const std::string *>(string) + "'" : std::string("none");
        };
        catalogue.On<8, 4>([=, this](const uint32_t *a) {
            Log("materials of the model " + text(a[1]) + ", " + text(a[2]) + "," + X(a[3]));
            const auto found = byModel.find(*reinterpret_cast<const std::string *>(a[1]));
            if (found != byModel.end()) fill(a[0], found->second);
            return 0u;
        });
        catalogue.On<9, 5>([=, this](const uint32_t *a) {
            Log("materials of the object " + X(a[1]) + ", " + text(a[2]) + "," + text(a[3]) + "," + X(a[4]));
            if (a[1] == kSofaGuid) fill(a[0], byGuid);
            return 0u;
        });
    }
    void SetUpCustomContent()
    {
        customContent.On<25, 1>([this](const uint32_t *a) {
            if (!a[0]) Log("is no material registered?");
            return Low8(custom.count(reinterpret_cast<const Obj *>(a[0])) != 0);
        });
        customContent.On<26, 4>([this](const uint32_t *a) {
            Log("is in use(" + NameOf(a[0]) + "," + NameOf(a[1]) + ")");
            *reinterpret_cast<uint8_t *>(a[2]) = isWorn;
            *reinterpret_cast<uint8_t *>(a[3]) = isInObjectsPackage;
            return 0u;
        });
        customContent.On<27, 1>([this](const uint32_t *a) {
            Log("RemoveMaterial(" + NameOf(a[0]) + ")");
            return Low8(isRemoved);
        });
    }

    Material &AddMaterial(const std::string &label, const std::string &model, const std::string &subset, uint32_t flagBits = 0)
    {
        Material &material = world.Make<Material>(label, model, subset, static_cast<int>(world.made.size()));
        world.watched.push_back(&material.base);
        material.flags = flagBits;
        if (byModel.find(model) == byModel.end()) byModel[model];
        byModel[model].push_back(&material);
        byGuid.push_back(&material);
        return material;
    }
    // The sofa has five materials for its frame, of which two are custom content and one is never offered, and three for its
    // cushions; and the bed's model has only one.
    void FillCatalogue()
    {
        AddMaterial("oak", "sofaModel", "frame");
        AddMaterial("felt", "sofaModel", "cushion", 4);
        byModel["sofaModel"].push_back(nullptr);
        byGuid.push_back(nullptr);
        custom.insert(&AddMaterial("neon", "sofaModel", "Frame", 1));
        AddMaterial("pine", "sofaModel", "FRAME");
        AddMaterial("ghost", "sofaModel", "frame", 2);
        AddMaterial("rust", "sofaModel", "frame", 3);
        custom.insert(&AddMaterial("lace", "sofaModel", "frame"));
        AddMaterial("silk", "sofaModel", "cushion", 1);
        AddMaterial("wool", "sofaModel", "cushion");
        AddMaterial("steel", "sofaModel", "frame", 0xfffffffd); // all but the one that is never offered
        AddMaterial("linen", "bedModel", "frame");
    }
    Material &Named(const std::string &name)
    {
        for (Material *material : byGuid)
            if (material && material->name == name) return *material;
        std::abort();
    }
    MaterialCell &AddCell()
    {
        difftest::NotCounted quiet;
        cells.push_back(std::make_unique<MaterialCell>("cell" + Count(cells.size())));
        MaterialCell &cell = *cells.back();
        world.AddWindow(cell.window);
        KeepState(cell.window);
        world.AddWindow(cell.mark);
        world.AddControl(cell.button);
        world.AddControl(cell.picture);
        world.watched.push_back(&cell.shape);
        cell.window.parent = &world.grid;
        tweakCell(cell);
        return cell;
    }
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

// The grid's stand-in, after which the cells that show nothing have an index. The original's constructor leaves a new
// thumbnail's unset (0x7c21b3 .. 0x7c21f9 write +0x0c to +0x18 only), and 0x7c2e2b asks every cell.
inline void __fastcall StandMaterialsLayout(cITSWinProcGrid *face, void *)
{
    StandUpdateLayout(face, nullptr);
    auto *const grid = static_cast<cTSWinProcGrid *>(face);
    uint32_t item = grid->mCurrentPage * grid->mVisibleCellCount;
    for (cTSWinProcGrid::GridCell &cell : grid->mCells) {
        cRZAutoRefCount<cITSWinProcMaterialThumbnail> thumbnail;
        if (item++ >= CallSlot<uint32_t>(grid, 25) && cell.mWinProc &&
            cell.mWinProc->QueryInterface(cITSWinProcMaterialThumbnail::kIID, thumbnail.AsPPVoid()))
            thumbnail->SetIndex(0x5a5a);
    }
}

struct MaterialStands : InventoryStands {
    shape::StandIn keyboard{0x9d0006, &cRZKeyboard::AsyncKeyDown, &StandKeyDown};
    shape::StandIn materialsLayout{
        0x747151,
        shape::VirtualMemberCode(&cTSWinProcGrid::UpdateLayout,
                                 static_cast<void *const *>(const_cast<void *>(cTSWinProcGrid::OwnGridVTable()))),
        &StandMaterialsLayout};
    MaterialStands() { gKeysDown.clear(); }
};

// ---- running ---------------------------------------------------------------------------------------------------------

using MaterialTweak = std::function<void(MaterialParts &)>;
struct MaterialVariant {
    std::string name;
    MaterialTweak tweak;
};
inline const MaterialTweak kNoChange = [](MaterialParts &) {};

// Runs `scenario(object, parts)` in a world with the materials, changed by `tweak`.
template <class T, class Scenario>
void CompareMaterials(difftest::Context &ctx, const std::string &what, const std::string &expected, const MaterialTweak &tweak,
                      Scenario scenario)
{
    std::unique_ptr<MaterialParts> parts;
    const Tweak build = [&](InventoryWorld &world) {
        parts = std::make_unique<MaterialParts>(world);
        tweak(*parts);
    };
    CompareRoutes<T>(ctx, what, expected, build, [&](Tested<T> &subject, InventoryWorld &) { scenario(subject, *parts); });
}

} // namespace invfx
