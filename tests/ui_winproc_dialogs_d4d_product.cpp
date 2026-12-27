// Differential tests for the dialog that gives an object a name, a description and other materials,
// cTSWinProcProductCustomizationDialog (0x48 bytes, vtables 0xdeefcc, +8 0xdef038). The world is
// tests/ui_winproc_dialogs_d4d_fx.h's; the material catalogues it makes have tests of their own and are fakes here.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. Their
//     answers show in what the code does.
//   - 0x6eb2b3 (LoadWindow) says true when the script had no control set, no window or no host for a window procedure (the
//     jump at 0x6eb348); ours says false then, as its siblings do. Only Show (0x6eb641) calls it, and does not look at the
//     answer: what LoadWindow says is compared where it finds a window.
//   - The constructor (0x6eadc7) leaves +0x0e, +0x10 and +0x14 as the memory was; ours clears them. Nothing reads them before
//     they are set: 0x6eb783 sets the first, and the other two count only in a drag.
// Preconditions (the original reads through these unchecked):
//   - 0x6eaf6a (DoWinProcMessage): a window manager when the Tab key is pressed (0x6eb03d).
#include "ui_winproc_dialogs_d4d_fx.h"

#include "sg/DesignMode.h"
#include "ts/DataTableValue.h"
#include "ui/cTSWinProcMaterialCatalog.h"
#include "ui/cTSWinProcProductCustomizationDialog.h"

using namespace vacdlg;
using Dialog = cTSWinProcProductCustomizationDialog;

namespace vacdlg {
inline const ClassFacts kProduct{Dialog::kSize, 0x6eadc7, 0x6eae2a, {}};
template <> inline const ClassFacts &FactsOf<Dialog>() { return kProduct; }
} // namespace vacdlg

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcProductCustomizationDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcProductCustomizationDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kIidTextEdit = 0x231a1c57, kIidMaterial = 0x4c697e55, kIidProcedure = 0x22e85d8e, kIidGrid = 0x2c69749d;
constexpr uint32_t kMessageKey = 0x1a;

// A field the player types in. Its own face and its window count together in the game; here each counts for itself, alike on
// both sides.
struct Edit : Control {
    std::string text;
    Edit(const std::string &label, uint32_t id, const std::string &itsText) : Control(label, id, kIidTextEdit), text(itsText)
    {
        window.flags = kFlagShown | kFlagEnabled;
        window.On<37, 3>([](const uint32_t *) { return true; }); // nothing below it
        On<5, 0>([this](const uint32_t *) { return U(&window); });
        On<47, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(text));
            return 0u;
        });
        On<49, 0>([this](const uint32_t *) { return static_cast<uint32_t>(text.size()); });
        On<50, 2>([this](const uint32_t *a) {
            Log(name + ".SetText('" + Text(a[0]) + "'," + N(a[1] & 0xff) + ")");
            return true;
        });
        On<81, 2>([this](const uint32_t *a) {
            Log(name + ".SetSelection(" + N(a[0]) + "," + N(a[1]) + ")");
            return true;
        });
    }
};

struct Material : Obj {
    int32_t kind;
    Material(const std::string &label, int32_t itsKind) : Obj(label), kind(itsKind)
    {
        faces[kIidMaterial] = this;
        On<11, 1>([this](const uint32_t *a) { return reinterpret_cast<const Material *>(a[0])->kind == kind; });
    }
};

// The object: it has more slots than the other fakes.
struct ProductObject : Obj {
    static constexpr int kManySlots = 320;
    void *many[kManySlots]{};
    explicit ProductObject(const std::string &label) : Obj(label)
    {
        std::memcpy(many, table, sizeof table);
        vt = many;
    }
    template <int S, int Arity, class Fn> void OnFar(Fn handler)
    {
        many[S] = reinterpret_cast<void *>(&Entry<S, std::make_index_sequence<Arity>>::F);
        on[S] = [handler = std::move(handler)](const uint32_t *a) mutable { return static_cast<uint32_t>(handler(a)); };
    }
};

std::string ShowValue(uint32_t address)
{
    const auto &value = *reinterpret_cast<const DataTableValue *>(address);
    if (value.GetKind() == DataTableValue::kString) return std::string("'") + value.GetString() + "'";
    return N(static_cast<int32_t>(value.GetKind())) + ":" + N(value.AsInt());
}

struct ProductWorld : DialogWorld {
    Win host{"host", 2};
    DialogWin dialog{"dialog", 1}, one{"one", Dialog::kPanelForOne}, two{"two", Dialog::kPanelForTwo};
    Win oneFirst{"one.first", Dialog::kFirstMaterials}, oneSecond{"one.second", Dialog::kSecondMaterials},
        twoFirst{"two.first", Dialog::kFirstMaterials}, twoSecond{"two.second", Dialog::kSecondMaterials},
        noMaterials{"noMaterials", Dialog::kNoMaterialsText};
    DialogWin oneAccept{"one.accept", Dialog::kAcceptButton}, twoAccept{"two.accept", Dialog::kAcceptButton};
    Edit name{"name", Dialog::kNameEdit, "a chair"}, description{"description", Dialog::kDescriptionEdit, "to sit on"};
    ProductObject product{"product"};
    Obj definition{"definition"}, master{"master"}, tables{"tables"}, pool{"pool"}, common{"common"};
    Obj *definitionObj = &definition, *masterObj = &master;
    Material red{"red", 1}, blue{"blue", 2}, otherRed{"otherRed", 1}, green{"green", 3};
    std::vector<Obj *> overrides{&red, nullptr, &blue};
    std::string designNames[4] = {"seat", "seat_cres", "legs", "legs_cres"};
    bool hasTable = false;
    std::set<std::string> texts;
    int32_t held = 0; // of the pooled texts

    // The two catalogues, in the order in which the dialog makes them.
    struct Catalog {
        Obj procedure, grid;
        DialogWin window;
        bool isVisible = true;
        Obj *selected = nullptr;
        std::set<Obj *> lists;
        explicit Catalog(const std::string &label)
            : procedure(label + ".proc"), grid(label + ".grid"), window(label + ".window", 0x55)
        {
            procedure.On<6, 2>([](const uint32_t *) { return true; });
            procedure.On<7, 2>([](const uint32_t *) { return true; });
            grid.On<3, 0>([this](const uint32_t *) { return Log(grid.name + ".UpdateLayout"), 0u; });
        }
        Obj *windowObj = &window;
    } catalogs[2] = {Catalog("catalog0"), Catalog("catalog1")};
    std::set<std::string> subsetsWithMaterials{"seat", "legs"};
    bool procedureFace = true, gridFace = true;
    int catalogCount = 0;

    explicit ProductWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        dialog.parent = &host;
        dialog.width = 401;
        dialog.height = 300;
        dialog.flags = kFlagShown | kFlagEnabled;
        one.width = 320, one.height = 240;
        two.width = 520, two.height = 260;
        one.children = {&oneFirst, &oneSecond, &oneAccept};
        two.children = {&twoFirst, &twoSecond, &twoAccept};
        dialog.children = {&one, &two, &noMaterials, &name, &description};
        for (Win *window : {&oneFirst, &oneSecond, &twoFirst, &twoSecond, &noMaterials})
            window->On<37, 3>([](const uint32_t *) { return true; });
        scripts[Dialog::kScriptId] = &dialog;
        for (const Win *window : std::initializer_list<const Win *>{&host, &dialog, &one, &two, &oneFirst, &oneSecond, &twoFirst,
                                                                    &twoSecond, &noMaterials, &oneAccept, &twoAccept})
            WatchWindow(*window);
        for (const Control *control : {&name, &description}) WatchControl(*control);
        for (const Obj *object : std::initializer_list<const Obj *>{&product, &definition, &master, &tables, &red, &blue,
                                                                    &otherRed, &green})
            watched.push_back(object);
        for (const Catalog &catalog : catalogs)
            for (const Obj *object : {&catalog.procedure, &catalog.grid}) watched.push_back(object);

        objects.On<29, 1>([this](const uint32_t *a) { return a[0] == 0xfffffffbu ? U(&product) : 0u; });
        product.OnFar<61, 0>([this](const uint32_t *) { return U(definitionObj); });
        definition.GetObj<27>(masterObj);
        product.OnFar<290, 1>([](const uint32_t *a) {
            return Log("product.ApplyMaterialOverride(" + NameOf(a[0]) + ")"), 1u;
        });
        product.OnFar<291, 0>([this](const uint32_t *) { return overrides.size(); });
        product.OnFar<293, 1>([this](const uint32_t *a) { return U(overrides.at(a[0])); });
        product.OnFar<296, 1>([](const uint32_t *a) { return Log("product.SetPhaseState(" + N(a[0]) + ")"), 0u; });
        product.OnFar<299, 2>([](const uint32_t *a) { return Give(a, "a chair of the player's, of some length"); });
        product.OnFar<300, 2>([](const uint32_t *a) { return Give(a, "its description"); });
        product.OnFar<307, 0>([this](const uint32_t *) { return U(&tables); });
        tables.On<18, 2>([](const uint32_t *a) {
            return Log("tables.AddTable(" + N(a[0]) + ",'" + Text(a[1]) + "')"), false;
        });
        tables.On<21, 1>([this](const uint32_t *a) { return Log("tables.HasTable(" + N(a[0]) + ")"), hasTable; });
        tables.On<27, 3>([](const uint32_t *a) {
            return Log("tables.SetValue(" + N(a[0]) + "," + ShowValue(a[1]) + "," + ShowValue(a[2]) + ")"), true;
        });
        common.On<20, 0>([this](const uint32_t *) { return U(&pool); });
        pool.On<6, 1>([this](const uint32_t *a) {
            difftest::NotCounted quiet;
            ++held;
            return U(texts.insert(reinterpret_cast<const char *>(a[0])).first->c_str());
        });
        pool.On<7, 1>([this](const uint32_t *) { return static_cast<uint32_t>(--held); });
        cells.Set(0x10faf64, &common);
        cells.Set(0x10fc59c, &pool); // the original's own pointer to the pool, with its guard
        cells.Set(0x10fc5a0, 0x80000000u);
        cells.Set(0x10faf7c, &materialService);
        for (Catalog &catalog : catalogs) catalog.lists = {&red, &blue};
        gProduct = this;
    }
    ~ProductWorld() { gProduct = nullptr; }
    static uint32_t Give(const uint32_t *a, const char *text)
    {
        Log(std::string("product gives '") + text + "'," + N(a[1] & 0xff));
        reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(text));
        return 0;
    }
    Obj materialService{"materialService"};
    static inline ProductWorld *gProduct = nullptr;
};

// The +0x160 face of cTSWinProcMaterialCatalog.
struct FakeCatalog : FakePart<cTSWinProcMaterialCatalog::kSize, 0x160, 14> {
    static ProductWorld::Catalog &State(void *self) { return ProductWorld::gProduct->catalogs[Of(self).mark]; }
    static std::string Name(void *self) { return "catalog" + N(static_cast<int32_t>(Of(self).mark)); }
    static bool __fastcall QueryInterface(void *self, void *, uint32_t iid, uint32_t out)
    {
        const ProductWorld &world = *ProductWorld::gProduct;
        Obj *face = nullptr;
        if (iid == kIidProcedure && world.procedureFace) face = &State(self).procedure;
        if (iid == kIidGrid && world.gridFace) face = &State(self).grid;
        if (face) ++face->refs;
        Put(out, face);
        return face != nullptr;
    }
    static bool __fastcall IsVisible(void *self) { return State(self).isVisible; }
    static uint32_t __fastcall GetWindow(void *self) { return U(State(self).windowObj); }
    static uint32_t __fastcall GetSelected(void *self) { return U(State(self).selected); }
    static bool __fastcall Select(void *self, void *, Obj *material)
    {
        ProductWorld::Catalog &state = State(self);
        const bool listed = state.lists.count(material) != 0;
        if (listed) state.selected = material;
        Log(Name(self) + ".SelectMaterial(" + material->name + ")->" + N(listed));
        return listed;
    }
    static bool __fastcall SetObject(void *self, void *, uint32_t object, uint32_t model, uint32_t subset)
    {
        const bool found = ProductWorld::gProduct->subsetsWithMaterials.count(Text(subset)) != 0;
        Log(Name(self) + ".SetObject(" + NameOf(object) + "," + Text(model) + "," + Text(subset) + ")->" + N(found));
        return found;
    }
    static void *__fastcall Construct(void *memory)
    {
        static void *table[14] = {reinterpret_cast<void *>(&QueryInterface), nullptr, nullptr, nullptr, nullptr,
                                  reinterpret_cast<void *>(&IsVisible), reinterpret_cast<void *>(&GetWindow),
                                  reinterpret_cast<void *>(&GetSelected), reinterpret_cast<void *>(&Select),
                                  reinterpret_cast<void *>(&SetObject)};
        ProductWorld &world = *ProductWorld::gProduct;
        if (world.catalogCount == 2) std::abort();
        return Make(memory, table, static_cast<uint32_t>(world.catalogCount++));
    }
};
static_assert(sizeof(FakeCatalog) == cTSWinProcMaterialCatalog::kSize, "size");

void __cdecl StandDesignNames(cIGZUnknown *object, cRZString *primary, cRZString *primaryMesh, cRZString *secondary,
                              cRZString *secondaryMesh)
{
    Log("design names of " + NameOf(U(object)));
    const std::string *const names = ProductWorld::gProduct->designNames;
    primary->FromChar(names[0].c_str());
    primaryMesh->FromChar(names[1].c_str());
    secondary->FromChar(names[2].c_str());
    secondaryMesh->FromChar(names[3].c_str());
}

struct ProductStands : DialogStands {
    shape::StandIn catalog{0x7c2132, const_cast<uint8_t *>(&cTSWinProcMaterialCatalog_Constructor), &FakeCatalog::Construct};
    shape::StandIn designNames{0x3aaec0, &DesignMode::GetPortalDesignModeNames, &StandDesignNames};
};

using Product = Subject<Dialog>;

void LogState(Product &product)
{
    std::string materials;
    for (const auto &material : product->mOriginalMaterials) materials += " " + NameOf(U(material.Get()));
    Log("state " + N(static_cast<int32_t>(product->mState)) + (product->mShowing ? ", showing" : "") +
        (product->mDragging ? ", dragging" : "") + (product->mComplete ? ", complete" : "") + ", window " +
        NameOf(U(product->mWindow.Get())) + ", panel " + NameOf(U(product->mPanel.Get())) + ", edits " +
        NameOf(U(product->mNameEdit.Get())) + " " + NameOf(U(product->mDescriptionEdit.Get())) + ", catalogues " +
        N(static_cast<bool>(product->mFirstCatalog)) + N(static_cast<bool>(product->mSecondCatalog)) + ", target " +
        NameOf(U(product->mTarget.Get())) + ", object " + NameOf(U(product->mObject.Get())) + ", materials" + materials);
}

template <class Scenario>
void CompareProduct(difftest::Context &ctx, const std::string &what, const std::string &expected,
                    const std::function<void(ProductWorld &)> &tweak, Scenario scenario)
{
    CompareDialog<Dialog, ProductWorld>(ctx, "Product: " + what, expected, tweak, scenario);
}
const std::function<void(ProductWorld &)> kAsItIs = [](ProductWorld &) {};

void Bind(Product &product, ProductWorld &world)
{
    product.CallFace<void>(8, 5, &world.target);
    product.CallFace<void>(8, 6, &world.frame, static_cast<const void *>(nullptr));
}
void Attach(Product &product, ProductWorld &world)
{
    Bind(product, world);
    Log("attached " + N(product.Call<bool>(6, &world.dialog, nullptr)));
    LogState(product);
}
bool Send(Product &product, Win *window, WindowMessage message, unsigned slot = 13)
{
    const bool handled = product.Call<bool>(slot, window, &message);
    Log("message " + X(message.id) + " " + N(slot) + ": " + N(handled));
    LogState(product);
    return handled;
}
void Click(Product &product, ProductWorld &world, uint32_t id)
{
    Send(product, &world.dialog, Message(WindowMessage::kCommand, kCommandButtonClick, id));
}

} // namespace

DIFF_TEST(TSWinProcProductCustomizationDialog_Lifetime, 0x6eb1aa) // and 0x6eadc7, 0x6eae2a, 0x6eaefa, 0x6eb553
{
    ProductStands stands;
    CheckCreate(ctx, 0x6eb1aa, &Dialog::Create, 8,
                {cITSObjectDialog::kIID, cITSWinProcProductCustomizationDialog::kIid, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Dialog>(ctx, "Product");
    CheckLifetime<Dialog>(
        ctx, "Product",
        [](Dialog &dialog, BusinessWorld &world) {
            Fill(world, dialog.mWindow, "window");
            Fill(world, dialog.mPanel, "panel");
            Fill(world, dialog.mNameEdit, "nameEdit");
            Fill(world, dialog.mDescriptionEdit, "descriptionEdit");
            Fill(world, dialog.mFirstCatalog, "firstCatalog");
            Fill(world, dialog.mSecondCatalog, "secondCatalog");
            Fill(world, dialog.mTarget, "itsTarget");
            Fill(world, dialog.mObject, "itsObject");
            for (const char *name : {"material1", "material2"}) {
                cRZAutoRefCount<cITSModelMaterialEntry> material;
                Fill(world, material, name);
                dialog.mOriginalMaterials.push_back(material);
            }
        },
        [](const Dialog &d) {
            Log("state " + N(static_cast<int32_t>(d.mState)) + N(d.mShowing) + N(d.mDragging) + " parts " +
                N(d.mWindow || d.mPanel || d.mNameEdit || d.mDescriptionEdit || d.mFirstCatalog || d.mSecondCatalog ||
                  d.mTarget || d.mObject) +
                " materials " + N(static_cast<int32_t>(d.mOriginalMaterials.size())));
        });
}

DIFF_TEST(TSWinProcProductCustomizationDialog_ObjectDialog, 0x6eb5f6) // and 0x6eb5ea, 0x6eaf19, 0x6eb1ed
{
    ProductStands stands;
    const auto bind = [](bool withTarget, bool withFrame) {
        return [=](Product &product, ProductWorld &world) {
            product->mState = 9;
            product.CallFace<void>(8, 3, 5u);
            product.CallFace<void>(8, 4, 5u);
            if (withTarget) product.CallFace<void>(8, 5, &world.target);
            LogState(product);
            product->mState = 9;
            product.CallFace<void>(8, 6, withFrame ? &world.frame : nullptr, static_cast<const void *>(nullptr));
            LogState(product);
            Log("target " + NameOf(product.CallFace<uint32_t>(8, 12)) + ", name '" + Text(product.CallFace<uint32_t>(8, 11)) + "'");
            for (const unsigned slot : {9u, 10u}) {
                product->mState = 2;
                product.CallFace<void>(8, slot);
                Log("state " + N(product.CallFace<uint32_t>(8, 7)));
            }
        };
    };
    for (const bool withTarget : {true, false})
        for (const bool withFrame : {true, false})
            CompareProduct(ctx, "bound", withTarget && withFrame ? "object product" : "object null", kAsItIs,
                           bind(withTarget, withFrame));
    CompareProduct(ctx, "bound without objects", "object null", [](ProductWorld &w) { w.objectsObj = nullptr; }, bind(true, true));
    CompareProduct(ctx, "bound without globals", "object null", [](ProductWorld &w) { w.cells.Set(0x10cc288, nullptr); },
                   bind(true, true));
}

DIFF_TEST(TSWinProcProductCustomizationDialog_Show, 0x6eb641) // and 0x6eb2b3
{
    ProductStands stands;
    const auto show = [](Product &product, ProductWorld &world) {
        world.modal = [&] {
            LogState(product);
            Click(product, world, Dialog::kAcceptButton);
        };
        Bind(product, world);
        Watch<66, 2>(world.dialog, [&product] { LogState(product); });
        for (int round = 0; round < 2; ++round) {
            Log("shown " + N(product.CallFace<bool>(8, 8)));
            LogState(product);
            world.catalogCount = 0;
        }
    };
    for (const Variant<ProductWorld> &variant : MissingParts<ProductWorld>())
        CompareProduct(ctx, std::string("shown ") + variant.name, "LoadUIScript(0xabba2000", variant.tweak, show);
    CompareProduct(ctx, "shown without a window manager", "shown 0", [](ProductWorld &w) { w.winMgrService = nullptr; }, show);
    CompareProduct(ctx, "shown while it shows", "shown 0", kAsItIs, [](Product &product, ProductWorld &) {
        product->mShowing = true;
        Log("shown " + N(product.CallFace<bool>(8, 8)));
        LogState(product);
    });
    CompareProduct(ctx, "loaded twice", "loaded 1", kAsItIs, [](Product &product, ProductWorld &world) {
        Bind(product, world);
        for (int round = 0; round < 2; ++round) {
            Log("loaded " + N(product.Call<bool>(25)));
            LogState(product);
        }
    });
}

DIFF_TEST(TSWinProcProductCustomizationDialog_Attach, 0x6eb783) // and 0x6ebe9f
{
    ProductStands stands;
    const auto attach = [](Product &product, ProductWorld &world) {
        Attach(product, world);
        Log("detached " + N(product.Call<bool>(7, &world.dialog, nullptr)));
        LogState(product);
    };
    const auto drop = [](Win &window, Obj *child) { std::erase(window.children, child); };
    const Variant<ProductWorld> variants[] = {
        {"as it is", [](ProductWorld &) {}},
        {"with materials for the first part", [](ProductWorld &w) { w.subsetsWithMaterials = {"seat"}; }},
        {"with materials for the second part", [](ProductWorld &w) { w.subsetsWithMaterials = {"legs"}; }},
        {"with materials for neither", [](ProductWorld &w) { w.subsetsWithMaterials.clear(); }},
        {"without a definition", [](ProductWorld &w) { w.definitionObj = nullptr; }},
        {"without a master", [](ProductWorld &w) { w.masterObj = nullptr; }},
        {"without the material service", [](ProductWorld &w) { w.cells.Set(0x10faf7c, nullptr); }},
        {"without edits", [&](ProductWorld &w) { drop(w.dialog, &w.name), drop(w.dialog, &w.description); }},
        {"without a name", [&](ProductWorld &w) { drop(w.dialog, &w.name); }},
        {"without panels", [&](ProductWorld &w) { drop(w.dialog, &w.one), drop(w.dialog, &w.two); }},
        {"without the panel for one", [&](ProductWorld &w) { drop(w.dialog, &w.one); }},
        {"without the panel for two", [&](ProductWorld &w) { drop(w.dialog, &w.two); }},
        {"without the panel for one that it needs",
         [&](ProductWorld &w) {
             drop(w.dialog, &w.one);
             w.subsetsWithMaterials = {"legs"};
         }},
        {"without places for the materials",
         [&](ProductWorld &w) { drop(w.two, &w.twoFirst), drop(w.two, &w.twoSecond); }},
        {"without a place for the second materials", [&](ProductWorld &w) { drop(w.two, &w.twoSecond); }},
        {"without a place for the first materials", [&](ProductWorld &w) { drop(w.two, &w.twoFirst); }},
        {"with catalogues that are no window procedures", [](ProductWorld &w) { w.procedureFace = false; }},
        {"with catalogues that are no grids", [](ProductWorld &w) { w.gridFace = false; }},
        {"without a text for no materials", [&](ProductWorld &w) { drop(w.dialog, &w.noMaterials); }},
        {"with hidden catalogues", [](ProductWorld &w) { w.catalogs[0].isVisible = w.catalogs[1].isVisible = false; }},
        {"with one hidden catalogue", [](ProductWorld &w) { w.catalogs[0].isVisible = false; }},
        {"with the materials apart",
         [](ProductWorld &w) {
             w.catalogs[0].lists = {&w.blue};
             w.catalogs[1].lists = {&w.red};
         }},
        {"with other materials", [](ProductWorld &w) { w.catalogs[0].lists = w.catalogs[1].lists = {&w.green}; }},
        {"with a selection", [](ProductWorld &w) { w.catalogs[0].selected = &w.green; }},
        {"without overrides", [](ProductWorld &w) { w.overrides.clear(); }},
        {"with accept buttons that are enabled already",
         [](ProductWorld &w) { w.dialog.children.push_back(&w.oneAccept); }},
    };
    for (const Variant<ProductWorld> &variant : variants)
        CompareProduct(ctx, std::string("attached ") + variant.name, "attached 1", variant.tweak, attach);
    CompareProduct(ctx, "attached to nothing or for nothing", "attached to nothing 0", kAsItIs,
                   [](Product &product, ProductWorld &world) {
                       Log("attached for nothing " + N(product.Call<bool>(6, &world.dialog, nullptr)));
                       LogState(product);
                       Bind(product, world);
                       Log("attached to nothing " + N(product.Call<bool>(6, nullptr, nullptr)));
                       LogState(product);
                   });
}

DIFF_TEST(TSWinProcProductCustomizationDialog_Commands, 0x6ebe56) // and 0x6ebe00, 0x6eaf21, 0x6eb5a2, 0x6eb3a8, 0x6eb247, 0x6eb27d
{
    ProductStands stands;
    const auto walk = [](Product &product, ProductWorld &world) {
        Attach(product, world);
        Watch<7, 3>(world.winMgr, [&product] { LogState(product); }); // the answer is there when the window closes
        const auto change = [&](Obj *first, Obj *second) {
            world.catalogs[0].selected = first;
            world.catalogs[1].selected = second;
            Log("materials " + NameOf(product.CallFace<uint32_t>(8, 13)) + " " + NameOf(product.CallFace<uint32_t>(8, 14)));
            Send(product, world.two.flags & kFlagShown ? &world.two : &world.one,
                 Message(WindowMessage::kCommand, 0xec58ba86, 5));
        };
        change(&world.green, nullptr);
        world.twoAccept.flags &= ~kFlagEnabled;
        change(&world.blue, &world.otherRed);
        Send(product, &world.dialog, Message(WindowMessage::kCommand, 0x5555, Dialog::kAcceptButton));
        Send(product, nullptr, Message(WindowMessage::kCommand, kCommandButtonClick, Dialog::kAcceptButton));
        for (const uint32_t button : {0x1234u, uint32_t{Dialog::kCancelButton}, uint32_t{Dialog::kAcceptButton}})
            Click(product, world, button);
        product->mComplete = false;
        Click(product, world, Dialog::kAcceptButton);
        Log("texts held " + N(world.held));
    };
    const Variant<ProductWorld> variants[] = {
        {"as it is", [](ProductWorld &) {}},
        {"with a table", [](ProductWorld &w) { w.hasTable = true; }},
        {"without a name", [](ProductWorld &w) { std::erase(w.dialog.children, &w.name); }},
        {"without a description", [](ProductWorld &w) { std::erase(w.dialog.children, &w.description); }},
        {"without a window for the first materials", [](ProductWorld &w) { w.catalogs[0].windowObj = nullptr; }},
        {"without a window for the second materials", [](ProductWorld &w) { w.catalogs[1].windowObj = nullptr; }},
        {"with the first materials hidden", [](ProductWorld &w) { w.catalogs[0].window.flags = kFlagEnabled; }},
        {"with the second materials hidden", [](ProductWorld &w) { w.catalogs[1].window.flags = kFlagEnabled; }},
        {"with long texts", [](ProductWorld &w) { w.name.text = w.description.text = kLongText; }},
        {"without overrides", [](ProductWorld &w) { w.overrides.clear(); }},
    };
    for (const Variant<ProductWorld> &variant : variants)
        CompareProduct(ctx, std::string("a walk ") + variant.name, "winMgr.SendInputEvent(0xf,dialog,1)", variant.tweak, walk);
    CompareProduct(ctx, "without catalogues", "materials null null", kAsItIs, [](Product &product, ProductWorld &) {
        Log("materials " + NameOf(product.CallFace<uint32_t>(8, 13)) + " " + NameOf(product.CallFace<uint32_t>(8, 14)));
    });
    // Without an object there is nothing to change.
    CompareProduct(ctx, "without an object", "winMgr.SendInputEvent(0xf,dialog,0)", kAsItIs, [](Product &product, ProductWorld &world) {
        product->mWindow = world.dialog.As<ifaces::cIGZWin>();
        for (const uint32_t button : {uint32_t{Dialog::kCancelButton}, uint32_t{Dialog::kAcceptButton}}) Click(product, world, button);
        Send(product, &world.two, Message(WindowMessage::kCommand, 0xec58ba86, 5));
    });
}

DIFF_TEST(TSWinProcProductCustomizationDialog_Messages, 0x6eaf6a)
{
    ProductStands stands;
    const auto removed = [](std::initializer_list<int> order) {
        return [removals = std::vector<int>(order)](Product &product, ProductWorld &world) {
            Attach(product, world);
            Obj *const materials[] = {&world.red, &world.otherRed, &world.blue, &world.green, &world.other, nullptr};
            for (const int which : removals) {
                product->mComplete = true;
                Log("removed " + NameOf(U(materials[which])));
                Send(product, &world.dialog, Message(cTSWinProcMaterialCatalog::kMsgMaterialRemoved, U(materials[which])), 3);
            }
        };
    };
    for (const std::initializer_list<int> order : {std::initializer_list<int>{0, 2}, {1, 1, 2}, {3, 4, 5, 2, 0}})
        CompareProduct(ctx, "materials removed", "removed blue", [](ProductWorld &w) { w.overrides = {&w.red, &w.blue, &w.red, &w.otherRed}; },
                       removed(order));

    const auto focus = [](Product &product, ProductWorld &world) {
        Attach(product, world);
        Win other("other", 9);
        for (Win *window : {&static_cast<Win &>(world.dialog), &other}) {
            Send(product, window, Message(WindowMessage::kFocusGained, 0), 3);
            Send(product, window, Message(WindowMessage::kFocusGained, U(&other)), 3);
        }
        Send(product, &world.dialog, Message(WindowMessage::kCommand, kCommandButtonClick, Dialog::kCancelButton), 3); // by the base
        Send(product, &world.dialog, Message(0x12345), 3);
    };
    CompareProduct(ctx, "the focus", "name.SetSelection(0,7)", kAsItIs, focus);
    CompareProduct(ctx, "the focus without a name", "winMgr.SendInputEvent(0xf,dialog,0)",
                   [](ProductWorld &w) { std::erase(w.dialog.children, &w.name); }, focus);

    const auto keys = [](Product &product, ProductWorld &world) {
        Attach(product, world);
        const auto press = [&](std::initializer_list<uint32_t> words) {
            const std::vector<uint32_t> key(words);
            WindowMessage message = Message(kMessageKey);
            message.param3 = static_cast<int32_t>(U(key.data()));
            Log("key");
            Send(product, &world.dialog, message, 3);
        };
        for (Obj *focused : std::initializer_list<Obj *>{&world.name.window, &world.description.window, &world.two, nullptr}) {
            world.focus = focused;
            for (int round = 0; round < 3; ++round) press({5, 9, 0});
        }
        world.focus = &world.name.window;
        press({4, 9, 0});
        press({5, 8, 0});
        press({5, 9, 1});
        Send(product, &world.dialog, Message(kMessageKey), 3);
    };
    CompareProduct(ctx, "the Tab key", "description.SetSelection(0,9)", kAsItIs, keys);
    CompareProduct(ctx, "the Tab key with one edit", "name.SetSelection(0,7)",
                   [](ProductWorld &w) { std::erase(w.dialog.children, &w.description); }, keys);
    CompareProduct(ctx, "the Tab key with three edits", "extra.SetSelection(0,5)",
                   [](ProductWorld &w) { w.one.children.push_back(&w.Make<Edit>("extra", 0x77, "extra")); w.subsetsWithMaterials.clear(); }, keys);
    CompareProduct(ctx, "the Tab key without edits", "key",
                   [](ProductWorld &w) { w.dialog.children = {&w.one, &w.two}; }, keys);
    CompareProduct(ctx, "the Tab key without a window", "key", kAsItIs, [](Product &product, ProductWorld &) {
        const uint32_t key[3] = {5, 9, 0};
        WindowMessage message = Message(kMessageKey);
        message.param3 = static_cast<int32_t>(U(key));
        Log("key");
        Send(product, nullptr, message, 3);
    });
}

DIFF_TEST(TSWinProcProductCustomizationDialog_Drag, 0x6ebed0)
{
    ProductStands stands;
    CompareProduct(ctx, "dragged", "dialog.MoveTo(", kAsItIs, [](Product &product, ProductWorld &world) {
        const auto tick = [&] { Log("ticked " + N(product.Call<bool>(24, &world.dialog))); };
        world.main.left = 3;
        world.main.top = 4;
        world.dialog.left = 50;
        world.dialog.top = 60;
        tick();
        product->mWindow = world.dialog.As<ifaces::cIGZWin>();
        tick();
        product->mDragging = true;
        product->mDragOffsetX = 11;
        product->mDragOffsetY = 12;
        const int32_t places[][2] = {{61, 72}, {61, 90}, {90, 90}, {10, 90}, {11, 12}, {90, 11}, {10, 11}, {637, 482}, {638, 90},
                                     {90, 483}, {637, 90}, {2000, 2000}, {-900, 2000}};
        for (const auto &place : places) {
            world.cursorX = place[0];
            world.cursorY = place[1];
            tick();
            Log("at " + N(world.dialog.left) + "," + N(world.dialog.top));
        }
        world.dialog.flags = kFlagEnabled;
        world.cursorX = 200;
        tick();
        world.dialog.flags = kFlagShown;
        world.mainWindow = nullptr;
        world.cursorX = -200;
        tick();
        world.cells.Set(0x10f51ac, nullptr);
        world.winMgrService = nullptr;
        world.cursorX = 200;
        tick();
    });
}
