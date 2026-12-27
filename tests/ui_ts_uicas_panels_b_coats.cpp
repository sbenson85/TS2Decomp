// Differential tests for Create-a-Sim's panel of a pet's coat (src/ui/cTSUICASComponentPetCoatColors.h) and the list of
// layers in it (src/ui/cTSUICASComponentPetCoatLayers.h).
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them (tests/ui_ts_uicas_component_fx.h). The panel has no rows of its own but the factory's and
// QueryInterface's: its third route runs the original's slots over ours, which no object in the game does; it holds the
// layout together. The grid of layers is the real one, in a fake window that makes its cells (the grid itself reads through
// the cells of a script that does not load, 0x74744c).
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x603904 (GetFamilyName) keeps the names in the order of the families' bytes (it looks them up at 0x603a40 and adds them
//     at 0x603a81); ours in that of clothing::KeyLess. Nothing
//     goes through the map in order, and the test sorts it.
//   - 0x602a84 (Init) shows the buttons of the coat's flags in an order of its own (from 0x602da1); ours in that of its table. The
//     order among them is not compared.
#include "ui_ts_uicas_panels_b_fx.h"
#include "vt_pairs.h"

#include "cas/cTSBinCatalog.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "ui/cTSUICASComponentPetCoatColors.h"
#include "ui/cTSUICASComponentPetCoatLayers.h"

#include <algorithm>
#include <set>

using namespace panelsbfx;
using Coats = nTSUICAS::cTSUICASComponentPetCoatColors;
using CoatsSubject = TestSubject<Coats>;
using LayerEntry = nTSUICAS::cTSUICASComponentPetCoatLayerEntry;
using LayerThumbnail = nTSUICAS::cTSUICASComponentPetCoatLayerThumbnail;
using LayersGrid = nTSUICAS::cTSUICASComponentPetCoatLayersGrid;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentPetCoatColors+0", Coats::kOriginalVTable, &Coats::OwnVTable},
    {"cTSUICASComponentPetCoatColors+248", Coats::kOriginalHandlerVTable, &Coats::OwnHandlerVTable},
    {"cTSUICASComponentPetCoatColors+360", Coats::kOriginalComponentVTable, &Coats::OwnComponentVTable},
    {"cTSUICASComponentPetCoatColors+364", Coats::kOriginalFilterVTable, &Coats::OwnFilterVTable},
    {"cTSUICASComponentPetCoatColors+656", Coats::kOriginalCoatColorsVTable, &Coats::OwnCoatColorsVTable},
    {"cTSUICASComponentPetCoatLayerEntry+0", LayerEntry::kOriginalVTable, &LayerEntry::OwnVTable},
    {"cTSUICASComponentPetCoatLayerThumbnail+0", LayerThumbnail::kOriginalVTable, &LayerThumbnail::OwnVTable},
    {"cTSUICASComponentPetCoatLayersGrid+0", LayersGrid::kOriginalVTable, &LayersGrid::OwnVTable},
    {"cTSUICASComponentPetCoatLayersGrid+8", LayersGrid::kOriginalGridVTable, &LayersGrid::OwnGridVTable},
    {"cTSUICASComponentPetCoatLayersGrid+12", LayersGrid::kOriginalMsgTargetVTable, &LayersGrid::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void *__fastcall Make(void *memory, void *) { return ::new (memory) Coats; }
void __fastcall End(Coats *panel, void *) { panel->Coats::~Coats(); }

constexpr uint32_t kCellScript = 0xabc123;
constexpr uint32_t kFlagButtons[] = {0x91882dbf, 0x51883085, 0x7188309a, 0xb1882de1, 0x718830ac};

// The families of the coats' overlays; the editor can hold others, and texts that are none.
constexpr const char *kFamilies[] = {
    "11111111-2222-3333-4444-555555555501", "11111111-2222-3333-4444-555555555502", "abcdefab-cdef-abcd-efab-cdefabcdef03",
    "11111111-2222-3333-4444-555555555504", "815e9f4a-2c5f-42eb-950d-5060cbd2567d",
};
constexpr const char *kOtherTexts[] = {"", "99999999-2222-3333-4444-555555555599", "ABCDEFAB-CDEF-ABCD-EFAB-CDEFABCDEF03", "coat"};

// ---- the windows of the list -----------------------------------------------------------------------------------------

// A window with a procedure, which it holds.
struct ProcedureWindow : Plain {
    Obj &winMgr;
    ProcedureWindow(const std::string &label, uint32_t windowId, Obj &itsWinMgr) : Plain(label, windowId), winMgr(itsWinMgr)
    {
        gen.On<7, 1>([this](const uint32_t *a) {
            Log(name + ".SetWinProc");
            Attach(reinterpret_cast<void *>(a[0]));
            return true;
        });
        On<6, 0>([this](const uint32_t *) { return U(&winMgr); });
        On<60, 1>([this](const uint32_t *a) {
            width = static_cast<int32_t>(a[0]);
            return Log(name + ".SetWidth(" + N(width) + ")"), 0u;
        });
        On<21, 1>([this](const uint32_t *a) {
            Log(name + ".DestroyWindow(" + NameOf(a[0]) + ")");
            static_cast<ProcedureWindow *>(reinterpret_cast<Win *>(a[0]))->Detach();
            return true;
        });
    }
    void Attach(void *procedure)
    {
        proc = procedure;
        CallSlot<uint32_t>(proc, 1);
        CallSlot<bool>(proc, 6, static_cast<Win *>(this), nullptr);
    }
    void Detach()
    {
        void *const procedure = std::exchange(proc, nullptr);
        if (!procedure) return;
        CallSlot<bool>(procedure, 7, static_cast<Win *>(this), nullptr);
        CallSlot<uint32_t>(procedure, 2);
    }
};

struct CaptionButton : TabButton {
    CaptionButton(const std::string &label, uint32_t id) : TabButton(label, id)
    {
        On<49, 1>([this](const uint32_t *a) { return Log(name + ".SetCaption(" + Text(a[0]) + ")"), true; });
    }
};

struct Cell : ProcedureWindow {
    CaptionButton button, selection;
    Cell(const std::string &label, Obj &winMgr, bool hasButton, bool hasSelection)
        : ProcedureWindow(label, 0x55, winMgr), button(label + ".button", 0xcc), selection(label + ".selection", 0xaa)
    {
        width = 90;
        height = 24;
        if (hasButton) children.push_back(&button);
        if (hasSelection) children.push_back(&selection);
    }
};

// The grid's settings, as its script has them: a child of a window for each, with "name=value" for a caption.
struct GridSettings : Plain {
    struct Setting : Plain {
        cRZString caption;
        explicit Setting(const std::string &text) : Plain("setting", 0x3001), caption(text)
        {
            On<89, 0>([this](const uint32_t *) { return U(&caption); });
        }
    };
    std::map<std::string, std::string> values{{"kCollapsedRows", "3"}, {"kThumbnailScriptID", X(kCellScript)}};
    std::vector<std::unique_ptr<Setting>> settings;
    GridSettings() : Plain("settings", 0x3000)
    {
        On<37, 3>([this](const uint32_t *a) {
            using Visitor = bool(__cdecl *)(void *, uint32_t, void *, uint32_t);
            {
                difftest::NotCounted quiet;
                settings.clear();
                for (const auto &value : values) settings.push_back(std::make_unique<Setting>(value.first + "=" + value.second));
            }
            for (const auto &setting : settings) reinterpret_cast<Visitor>(a[1])(this, setting->id, setting.get(), a[2]);
            return true;
        });
    }
};

struct CoatsWorld;
CoatsWorld *gCoats = nullptr;

struct Overlay : Obj {
    uint32_t subtype;
    Key family;
    Overlay(const std::string &label, uint32_t itsSubtype, const char *itsFamily)
        : Obj(label), subtype(itsSubtype), family(GuidKey(itsFamily))
    {
        faces[nTSCASCore::cITSTextureOverlayEntry::kInterfaceId] = this;
        Get<4>(subtype);
        On<5, 0>([this](const uint32_t *) { return U(&family); });
    }
};

struct CoatsWorld {
    PetWorld pets;
    PanelWorld &world;
    OverlaysPanel textures{"textures", Coats::kTexturesPanel}, masks{"masks", Coats::kMasksPanel};
    ProcedureWindow layers;
    GridSettings settings;
    Plain firstLayer{"firstLayer", Coats::kFirstLayerWindow}, dogFlags{"dogFlags", Coats::kDogFlagsWindow},
        catFlags{"catFlags", Coats::kCatFlagsWindow};
    std::vector<std::unique_ptr<TabButton>> buttons;
    Obj bins{"bins"};
    std::vector<std::unique_ptr<Fragment>> fragments;
    std::vector<std::unique_ptr<Overlay>> overlays; // of the fragments; null for one without
    int32_t cells = 0;
    bool cellsHaveButtons = true, cellsHaveSelections = true;

    explicit CoatsWorld(PanelWorld &itsWorld) : pets(itsWorld), world(itsWorld), layers("layers", Coats::kLayersWindow, itsWorld.winMgr)
    {
        gCoats = this;
        layers.width = 100;
        layers.height = 100;
        for (uint32_t id : {Coats::kMoveDownButton, Coats::kMoveUpButton, Coats::kAddButton, Coats::kRemoveButton, Coats::kCloseButton})
            AddButton("button", id);
        world.root.children = {&textures.window, &masks.window, &layers, &firstLayer, &dogFlags, &catFlags};
        for (const auto &button : buttons) world.root.children.push_back(button.get());
        for (size_t i = 0; i < std::size(kFlagButtons); ++i) {
            dogFlags.children.push_back(&AddButton("dog", kFlagButtons[i]));
            if (i < 3) catFlags.children.push_back(&AddButton("cat", kFlagButtons[i]));
        }
        layers.children = {&settings};
        bins.On<30, 3>([this](const uint32_t *a) {
            Log("GetAllFragments");
            for (uint32_t type : {1u, 2u, 4u, 8u, 0x10u, 0x20u, 0x40u, 0x80u, 0x100u, 0x200u, 0x400u, 0x800u, 0x1000u, 0x2000u}) {
                Obj bin("bin");
                bin.Get<12>(type);
                if (CallSlot<bool>(reinterpret_cast<void *>(a[1]), 3, &bin)) Log("  from bins of type " + X(type));
            }
            for (const auto &fragment : fragments)
                if (CallSlot<bool>(reinterpret_cast<void *>(a[2]), 3, fragment.get()))
                    reinterpret_cast<nTSCASCore::BinList *>(a[0])->push_back(nTSCASCore::BinRef(fragment->As<cIGZUnknown>()));
            return 0u;
        });
        world.cells.Set(0x10faf78, &bins);
        world.skins.On<37, 3>([this](const uint32_t *a) {
            const Key key = ReadKey(a[0]);
            Overlay *const overlay = key.instance < overlays.size() ? overlays[key.instance].get() : nullptr;
            if (overlay) return overlay->Query(a[1], a[2]);
            Put(a[2], nullptr);
            return false;
        });
        pets.end = [this] {
            layers.Detach();
            for (const Obj *cell : madeCells)
                if (cell->win->proc) Log(cell->name + " is left");
        };
        for (const Obj *object : {static_cast<const Obj *>(&textures), static_cast<const Obj *>(&textures.window),
                                  static_cast<const Obj *>(&textures.face), static_cast<const Obj *>(&masks),
                                  static_cast<const Obj *>(&masks.window), static_cast<const Obj *>(&masks.face),
                                  static_cast<const Obj *>(&layers), static_cast<const Obj *>(&layers.gen),
                                  static_cast<const Obj *>(&dogFlags), static_cast<const Obj *>(&catFlags),
                                  static_cast<const Obj *>(&bins)})
            world.watched.push_back(object);
    }
    ~CoatsWorld() { gCoats = nullptr; }
    TabButton &AddButton(const char *label, uint32_t id)
    {
        buttons.push_back(std::make_unique<TabButton>(std::string(label) + " " + X(id), id));
        world.watched.push_back(buttons.back().get());
        world.watched.push_back(&buttons.back()->window);
        return *buttons.back();
    }
    void AddCoat(uint32_t subtype, const char *family)
    {
        difftest::NotCounted quiet;
        const auto index = static_cast<uint32_t>(fragments.size());
        overlays.push_back(family ? std::make_unique<Overlay>("overlay" + N(static_cast<int32_t>(index)), subtype, family) : nullptr);
        fragments.push_back(std::make_unique<Fragment>("fragment" + N(static_cast<int32_t>(index)), index, MakeKey(1, 2, index, 4)));
        world.watched.push_back(fragments.back().get());
        if (family) world.watched.push_back(overlays.back().get());
    }
    void AddLayer(const char *texture, const char *mask, uint32_t amount)
    {
        difftest::NotCounted quiet;
        nTSCASCore::CoatLayer &layer = pets.pet.layers.emplace_back();
        layer.mTexture.mString = texture;
        layer.mMask.mString = mask;
        layer.mMaskAmount = amount;
    }
    Cell &AddCell()
    {
        Cell &cell = world.Make<Cell>("cell" + N(cells++), world.winMgr, cellsHaveButtons, cellsHaveSelections);
        difftest::NotCounted quiet;
        cell.parent = static_cast<Win *>(&layers);
        madeCells.push_back(&cell);
        for (const Obj *object : {&cell.button, &cell.selection}) world.watched.push_back(object);
        return cell;
    }
    std::vector<Obj *> madeCells;
};

bool __cdecl StandCellScript(uint32_t instance, cIGZUnknown *parent, cIGZWinProc *procedure, cIGZScriptableControlSet **out, bool scaled)
{
    Log("LoadUIScript(" + X(instance) + "," + NameOf(U(parent)) + "," + (out ? "out" : "null") + "," + N(scaled) + ")");
    gCoats->AddCell().Attach(procedure);
    return true;
}

// The original grid calls the property table for its settings; ours reads them from the windows itself.
bool __fastcall StandLoadProperties(cTSUIPropertyTable *table, void *, cIGZWin *window, uint32_t id)
{
    if (U(window) != U(static_cast<Win *>(&gCoats->layers))) return StandLoadCaptions(table, nullptr, window, id);
    for (const auto &value : gCoats->settings.values) CallSlot<void>(table, 1, value.first.c_str(), value.second.c_str());
    return true;
}

void LogCoats(Coats &panel);

// Init, with the flags' buttons it shows in the order of their ids.
void InitCoats(CoatsSubject &panel, CoatsWorld &coats, void *editor)
{
    PlacePanel(panel, coats.world);
    {
        difftest::NotCounted quiet;
        coats.pets.end = [&panel, windowsGo = coats.pets.end] { windowsGo(), LogCoats(*panel.get()); };
    }
    Log("init " + N(panel.CallFace<bool>(kFace, 3, editor)));
    difftest::NotCounted quiet;
    const auto isFlagButton = [](const std::string &line) { return line.rfind("dog 0x", 0) == 0; };
    const auto first = std::find_if(gLog.begin(), gLog.end(), isFlagButton);
    std::sort(first, std::find_if_not(first, gLog.end(), isFlagButton));
}

template <class Scenario>
void CompareCoats(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    ComparePanel<Coats, CoatsWorld>(ctx, what, expected, [&](CoatsSubject &panel, CoatsWorld &coats) {
        const shape::StandIn script(0xb41b50, &LoadUIScript, &StandCellScript);
        const shape::StandIn properties(0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadProperties);
        scenario(panel, coats);
    });
}

void LogLayer(LayerEntry &layer)
{
    Log(std::string("  layer '") + layer.mTexture.ToChar() + "' " + N(layer.mHasTextureName) + " '" + layer.mTextureName.ToChar() +
        "', mask '" + layer.mMask.ToChar() + "' " + N(layer.mHasMaskName) + " '" + layer.mMaskName.ToChar() + "', " +
        N(layer.mMaskAmount) + ", panel " + N(layer.mPanel != nullptr) + ", references " + N(static_cast<int32_t>(layer.mRefCount)));
}
void LogCoats(Coats &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    Log("  textures " + NameOf(U(panel.mTextures.Get())) + ", masks " + NameOf(U(panel.mMasks.Get())) + ", grid " +
        N(panel.mGrid.Get() != nullptr) + ", changed " + N(panel.mLayersChanged));
    if (panel.mGrid) {
        std::string selected;
        for (uint32_t id : panel.mGrid->mSelectedIds) selected += " " + N(static_cast<int32_t>(id));
        Log("  selected" + selected + ", page " + N(static_cast<int32_t>(panel.mGrid->mCurrentPage)) + ", " +
            N(static_cast<int32_t>(panel.mGrid->mVisibleCellCount)) + " cells, flags " + X(panel.mGrid->mFlags) + ", step " +
            N(panel.mGrid->mScrollStep));
    }
    for (const auto &layer : panel.mLayers) LogLayer(*layer.Get());
    std::set<std::string> names; // sorted here: the two maps order the families differently
    for (const auto &name : panel.mFamilyNames) names.insert("  family " + KeyText(name.first) + " '" + name.second.ToChar() + "'");
    for (const std::string &name : names) Log(name);
}

} // namespace

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Coats>()
{
    static const PanelClass facts{0x601a1c,
                                  0x601c29,
                                  {{0, Coats::kOriginalVTable, &Coats::OwnVTable, 183},
                                   {0xf8, Coats::kOriginalHandlerVTable, &Coats::OwnHandlerVTable, 5},
                                   {0x168, Coats::kOriginalComponentVTable, &Coats::OwnComponentVTable, 22},
                                   {0x16c, Coats::kOriginalFilterVTable, &Coats::OwnFilterVTable, 4},
                                   {0x290, Coats::kOriginalCoatColorsVTable, &Coats::OwnCoatColorsVTable, 4}}};
    gOwnBodies.insert({{0x601a1c, &Make}, {0x601c29, &End}});
    return facts;
}
} // namespace uipanelfx

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentPetCoatColors_Create, 0x60219e)
{
    CheckFactory<Coats>(ctx, 0x60219e, &LogCoats, [](Coats &) {});
}
DIFF_TEST(cTSUICASComponentPetCoatColors_Lifetime, 0x601a1c)
{
    // The deleting destructor is 0x601e52.
    CheckLifetime<Coats>(ctx, nTSUICAS::cITSUICASComponentPetCoatColors::kIid, {0u, 0xf8u, kFace, 0x16cu, 0x290u});
    Compare<Coats>(ctx, "component", "component +0x168", [](CoatsSubject &panel, PanelWorld &) {
        Log("component +" + X(U(panel.CallFace<void *>(0x290, 3)) - U(panel.get())));
    });
}

// ---- setting up ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentPetCoatColors_Init, 0x602a84)
{
    // Windows that the script lacks: each alone, all, none.
    for (uint32_t missing = 0; missing < 9; ++missing)
        for (bool withEditor : {true, false})
            CompareCoats(ctx, "init " + N(static_cast<int32_t>(missing)) + N(withEditor), "init 1", [&](CoatsSubject &panel, CoatsWorld &coats) {
                {
                    difftest::NotCounted quiet;
                    auto &children = coats.world.root.children;
                    if (missing < 6) children.erase(children.begin() + missing);
                    if (missing == 6) children.clear();
                    if (missing == 7) coats.textures.window.faces.erase(Overlays::kIid);
                    if (missing == 8) coats.layers.faces.erase(kIidWinGen);
                    coats.AddLayer(kFamilies[0], "", 7);
                }
                InitCoats(panel, coats, withEditor ? &coats.world.editor : nullptr);
                LogCoats(*panel.get());
                if (withEditor) {
                    for (uint32_t button : {Coats::kAddButton, Coats::kMoveUpButton, Coats::kMoveDownButton, Coats::kRemoveButton,
                                            Coats::kCloseButton, 0x1234u})
                        Press(panel, button);
                    for (uint32_t button : kFlagButtons) Press(panel, button);
                    LogCoats(*panel.get());
                    Log("open " + N(panel.CallFace<bool>(kFace, 6)));
                    LogCoats(*panel.get());
                }
            });
}

// ---- the panel at work -----------------------------------------------------------------------------------------------

namespace {

struct Session : Random {
    using Random::Random;

    const char *Family() { return Below(4) ? kFamilies[Below(std::size(kFamilies))] : kOtherTexts[Below(std::size(kOtherTexts))]; }
    void AddLayers(CoatsWorld &coats)
    {
        const uint32_t count = Below(6);
        for (uint32_t i = 0; i < count; ++i) coats.AddLayer(Family(), i && Below(4) ? Family() : "", Below(256));
    }
    void SetUp(CoatsSubject &panel, CoatsWorld &coats)
    {
        difftest::NotCounted quiet;
        const uint32_t count = Below(8);
        for (uint32_t i = 0; i < count; ++i)
            coats.AddCoat(OneOf({10u, 12u, 12u, 9u, 11u}), Below(6) ? kFamilies[Below(std::size(kFamilies))] : nullptr);
        for (uint32_t i = 0; i < count; ++i)
            if (Below(5) == 0) coats.fragments[i]->strings = Key{};
        AddLayers(coats);
        coats.world.partKind = OneOf({3u, 3u, 1u, 4u}); // the age
        coats.world.partSubKind = Below(2);
        coats.world.ageIndex = OneOf({1u, 2u, 3u}); // the species
        coats.pets.pet.flags = Below(32);
        coats.pets.layersTaken = Below(3) != 0;
        coats.settings.values["kCollapsedRows"] = N(static_cast<int32_t>(1 + Below(4)));
        if (Below(4)) coats.settings.values["kAllowHorizontalResizing"] = "false"; // one column: the list has pages
        coats.cellsHaveButtons = Below(8) != 0;
        coats.cellsHaveSelections = Below(8) != 0;
        coats.textures.active = Coin();
        coats.masks.active = Coin();
        auto &children = coats.world.root.children;
        if (Below(12) == 0) children.erase(children.begin() + Below(6));
    }
    void ClickLayer(CoatsSubject &panel, CoatsWorld &coats)
    {
        if (!coats.layers.proc) return;
        const uint32_t layer = Below(static_cast<uint32_t>(panel->mLayers.size()) + 1);
        WindowMessage click = Message(nTSUICAS::cTSUICASComponentPetCoatLayersGrid::kMsgItemSelected, layer);
        Log("click on layer " + N(static_cast<int32_t>(layer)) + ": " +
            N(CallSlot<bool>(coats.layers.proc, 3, static_cast<Win *>(&coats.layers), &click)));
        Send(panel, LayersGrid::kMsgSelectionChanged, layer, 1, coats.layers.id);
    }
    void Choose(CoatsSubject &panel, CoatsWorld &coats)
    {
        OverlaysPanel &chooser = Coin() ? coats.textures : coats.masks;
        if (Below(4)) chooser.chosen = Below(4) ? GuidKey(kFamilies[Below(std::size(kFamilies))]) : Key{};
        Send(panel, WindowMessage::kCommand, static_cast<uint32_t>(Overlays::kFamilyChosen), Below(8) ? chooser.window.id : 0x99u);
    }
    void SetStrength(CoatsSubject &panel, CoatsWorld &coats)
    {
        if (Below(4)) coats.masks.strength = static_cast<int32_t>(Below(256));
        const uint32_t from = OneOf({coats.masks.window.id, coats.masks.window.id, coats.masks.window.id, coats.textures.window.id});
        Send(panel, WindowMessage::kCommand, static_cast<uint32_t>(Overlays::kStrengthChanged), from, 5);
    }
    void Step(CoatsSubject &panel, CoatsWorld &coats)
    {
        const uint32_t action = Below(22);
        if (action < 2) {
            if (Below(3) == 0) {
                difftest::NotCounted quiet;
                coats.pets.pet.layers.clear();
                AddLayers(coats);
            }
            if (action == 0) {
                Log("open " + N(panel.CallFace<bool>(kFace, 6)));
            } else {
                const uint32_t event = OneOf({1u, 0x801u, 0x800u, 2u, 0u});
                Log("notify " + X(event));
                panel.CallFace<void>(kFace, 8, event);
            }
        } else if (action < 7) {
            ClickLayer(panel, coats);
        } else if (action < 10) {
            Press(panel, Below(3) ? Coats::kAddButton : Coats::kRemoveButton);
        } else if (action < 13) {
            Press(panel, Coin() ? Coats::kMoveUpButton : Coats::kMoveDownButton);
        } else if (action < 16) {
            Choose(panel, coats);
        } else if (action == 16) {
            SetStrength(panel, coats);
        } else if (action == 17) {
            if (Below(6) == 0) coats.world.parentHandler = nullptr;
            Press(panel, Coats::kCloseButton);
        } else if (action == 18) {
            Press(panel, kFlagButtons[Below(5)]);
        } else if (action == 19) {
            Send(panel, Coin() ? uint32_t{WindowMessage::kCommand} : 0x99u, 0x1234, 0x5678);
        } else if (action == 20 && Below(4) == 0) {
            Log("close " + N(panel.CallFace<bool>(kFace, 7)));
        } else {
            Log("update " + N(panel.CallFace<bool>(kFace, 5, 77u)));
        }
        LogCoats(*panel.get());
    }
};

} // namespace

DIFF_TEST(cTSUICASComponentPetCoatColors_InUse, 0x601f18)
{
    // Open, NotifyPanels (0x6038d9), Update (0x602ed3), DoMessage (0x6020c9), the buttons' handlers (0x60226b, 0x602358,
    // 0x602403, 0x602485, 0x602588, 0x602686) and what they run: 0x602234, 0x60270b, 0x602864, 0x60287b, 0x60292b, 0x602e37,
    // 0x6032c1, 0x60341f, 0x603486, 0x603599, 0x6037a3, 0x603904 with its filter (destroyed by 0x601e33); all of the grid, its
    // cells and the layers; and at the end of each scenario Shutdown (0x603270).
    Occurrences seen{{"SetCoatLayers", "RecordUndoStep(0x1)", "SetCoatFlags(0x10", "SetChosenFamily(0x0/", "SetStrength(255,false)", ",true)",
                      "GetAllFragments", "from bins of type 0x", "SetCaption(text ", "SetCaption(text 1, text ", "SetCaption()",
                      "selected 1,", "selected 4,", "page 1,", "post to owner: ", "selection.win.SetVisible(true)", "family 0x",
                      "' 1 ''", "dogFlags.SetFlag(0x1,1)", "catFlags.SetFlag(0x1,1)", "cat 0x7188309a.SetOn", "dog 0x718830ac.SetOn",
                      "ApplyAll(", "textures.Open", "masks.Open", "masks.window.SetFlag(0x1,1)", "firstLayer.SetFlag(0x1,1)",
                      "layer '815e9f4a", "layer '4d7b1f8e", "changed 1", "message 0xd1118d30"}};
    for (uint32_t seed : fuzz::Seeds(400)) {
        CompareCoats(ctx, "in use " + N(static_cast<int32_t>(seed)), "init 1", [&](CoatsSubject &panel, CoatsWorld &coats) {
            Session session(seed);
            session.SetUp(panel, coats);
            InitCoats(panel, coats, &coats.world.editor);
            Log("open " + N(panel.CallFace<bool>(kFace, 6)));
            LogCoats(*panel.get());
            for (int i = 0; i < 30; ++i) session.Step(panel, coats);
        });
        seen.Read();
        if (ctx.failures.size() >= 5) return; // enough to go by
    }
    seen.Require(ctx);
}

// ---- a layer and its row by themselves -------------------------------------------------------------------------------

namespace {

template <class T> void LogInterfaces(T &part, uint32_t ownIid)
{
    for (uint32_t riid : {ownIid, 1u, 0x1234u}) {
        void *out = &part;
        const bool found = CallSlot<bool>(&part, 0, riid, &out);
        Log(X(riid) + ": " + N(found) + ", " + (out == &part ? "itself" : out ? "another" : "null") + ", " + N(static_cast<int32_t>(part.mRefCount)));
        Log("no place " + N(CallSlot<bool>(&part, 0, riid, nullptr)));
    }
    part.mRefCount = 0;
}

} // namespace

DIFF_TEST(cTSUICASComponentPetCoatLayerEntry_Alone, 0x601ac8)
{
    // The destructors 0x601ce1 and 0x601e74 and every slot, the texts' setters 0x603088, 0x60305a, 0x6031ad and 0x60317f among
    // them; without a panel there are no names (0x602245, 0x60220e). Its panel's names: PetCoatColors_InUse.
    ComparePart<LayerEntry, Coats *>(
        ctx, "layer", 0x601ac8, 0x601ce1,
        [](LayerEntry &layer, PanelWorld &, auto make) {
            LogLayer(layer);
            LogInterfaces(layer, LayerEntry::kIid);
            const cRZString text("a texture"), other("a mask");
            for (int pass = 0; pass < 3; ++pass) {
                layer.mHasTextureName = layer.mHasMaskName = true;
                CallSlot<void>(&layer, 10, &text);
                CallSlot<void>(&layer, 13, &other);
                LogLayer(layer);
                layer.mHasTextureName = layer.mHasMaskName = true;
                CallSlot<void>(&layer, 9, pass ? "a texture" : "another");
                CallSlot<void>(&layer, 12, pass ? "" : "a mask");
                CallSlot<void>(&layer, 15, 100u + pass);
                LogLayer(layer);
                Log("amount " + N(CallSlot<uint32_t>(&layer, 14)));
                for (unsigned slot : {8u, 11u}) Log(std::string("text ") + CallSlot<const cRZString *>(&layer, slot)->ToChar());
                layer.mHasTextureName = layer.mHasMaskName = pass == 1;
                for (unsigned slot : {6u, 7u}) Log(std::string("name '") + CallSlot<const cRZString *>(&layer, slot)->ToChar() + "'");
                LogLayer(layer);
            }
            layer.LayerEntry::~LayerEntry();
            make();
            LogDeletes(layer, 3, make);
        },
        nullptr);
}

DIFF_TEST(cTSUICASComponentPetCoatLayerThumbnail_Alone, 0x601b17)
{
    // The destructors 0x601d25 and 0x601e96, 0x603b5a, 0x603b9f, 0x603041, 0x6021f1, 0x6021e7 and 0x6030b3 (by the grid).
    for (int windows = 0; windows < 4; ++windows)
        ComparePart<LayerThumbnail>(ctx, "thumbnail " + N(windows), 0x601b17, 0x601d25,
                                    [windows](LayerThumbnail &thumbnail, PanelWorld &world, auto make) {
            LogInterfaces(thumbnail, LayerThumbnail::kIid);
            LogDeletes(thumbnail, 5, make);
            thumbnail.mRefCount = 100;
            auto cell = Quiet<Cell>("cell", world.winMgr, (windows & 1) != 0, (windows & 2) != 0);
            Log("attached to none " + N(CallSlot<bool>(&thumbnail, 6, nullptr, nullptr)));
            for (int pass = 0; pass < 2; ++pass) {
                CallSlot<void>(&thumbnail, 27, 1u); // no window yet
                Log("attached " + N(CallSlot<bool>(&thumbnail, 6, static_cast<Win *>(cell.get()), nullptr)));
                Log("frame " + NameOf(U(thumbnail.mSelectionFrame.Get())) + ", button " + NameOf(U(thumbnail.mButton.Get())));
                for (uint32_t selected : {Junk(true), Junk(false)}) CallSlot<void>(&thumbnail, 27, selected);
                thumbnail.mIndex = 5 + pass;
                for (unsigned slot : {25u, 26u, 28u, 29u}) Log("slot " + N(static_cast<int32_t>(slot)) + ": " + X(CallSlot<uint32_t>(&thumbnail, slot)));
                Log("detached " + N(CallSlot<bool>(&thumbnail, 7, nullptr, nullptr)));
                Log("frame " + NameOf(U(thumbnail.mSelectionFrame.Get())) + ", window " + NameOf(U(thumbnail.mWindow.Get())) + ", refs " +
                    N(cell->refs) + N(cell->button.refs) + N(cell->selection.refs));
            }
            QuietReset(cell);
        });
}

DIFF_TEST(cTSUICASComponentPetCoatLayersGrid_Alone, 0x601b4d)
{
    // The destructors 0x601d82 and 0x601eb5, and 0x6031d8 where it does nothing. The rest of the grid (0x602092, 0x6021fb,
    // 0x602fd0): PetCoatColors_InUse.
    nTSUICAS::PetCoatLayerVector none;
    ComparePart<LayersGrid, const nTSUICAS::PetCoatLayerVector *>(
        ctx, "grid", 0x601b4d, 0x601d82,
        [&none](LayersGrid &grid, PanelWorld &, auto make) {
            Log("flags " + X(grid.mFlags) + ", step " + N(grid.mScrollStep) + ", layers " + N(grid.mLayers == &none) + ", items " +
                N(CallSlot<uint32_t>(&grid, 25)));
            // A cell without a row, and one past the last layer.
            LayersGrid::GridCell cell;
            Log("no row " + N(CallSlot<bool>(&grid, 27, &cell, 0u)));
            auto row = Quiet<Obj>("row");
            {
                difftest::NotCounted quiet;
                row->faces[LayerThumbnail::kIid] = row.get();
            }
            cell.mWinProc.Assign(row->As<cIGZWinProc>());
            Log("no layer " + N(CallSlot<bool>(&grid, 27, &cell, 0u)));
            cell.mWinProc.Assign(nullptr);
            QuietReset(row);
            LogDeletes(grid, 5, make);
        },
        &none);
}
