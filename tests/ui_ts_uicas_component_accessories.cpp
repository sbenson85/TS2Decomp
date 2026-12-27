// Differential tests for Create-a-Sim's panel of what is worn on the face and of jewelry
// (src/ui/cTSUICASComponentAccessories.h).
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them, as in tests/ui_ts_uicas_component_hair.cpp. The private members run as the game runs them: from
// the slots and the buttons' handlers. The panels of overlays inside it are stand-ins (cITSUICASComponentOverlays) that log
// what they are told.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x5efdc3 leaves mCategory, mPreviousCategory and mAllCategories as the memory had them (its last store, 0x5efe2e,
//     is none of theirs); ours clears them. The subjects are built in cleared memory.
//
// The bodies without a test of their own: the deleting destructor 0x5efeec (Lifetime), and of InUse SetUpJewelry 0x5f11b2,
// HasOverlays 0x5f0d97, UpdateCategoryButtons 0x5f14ca, ShowSingle 0x5f1790 and ShowPair 0x5f1956.
#include "ui_ts_uicas_panels_c6a_fx.h"
#include "vt_pairs.h"

#include "rz/cRZStd.h"
#include "ui/cITSUICASComponentOverlays.h"
#include "ui/cTSUICASComponentAccessories.h"

#include <windows.h>

using namespace panelsc6afx;
using Accessories = nTSUICAS::cTSUICASComponentAccessories;
using AccessoriesSubject = TestSubject<Accessories>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentAccessories+0", Accessories::kOriginalVTable, &Accessories::OwnVTable},
    {"cTSUICASComponentAccessories+248", Accessories::kOriginalHandlerVTable, &Accessories::OwnHandlerVTable},
    {"cTSUICASComponentAccessories+360", Accessories::kOriginalComponentVTable, &Accessories::OwnComponentVTable},
    {"cTSUICASComponentAccessories+364", Accessories::kOriginalFilterVTable, &Accessories::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void *__fastcall Make(void *memory, void *) { return ::new (memory) Accessories; }
void __fastcall End(Accessories *panel, void *) { panel->Accessories::~Accessories(); }

// The report the panel writes when it looks for worn overlays by their bins, in the log.
void __cdecl LogReport(cRZStd *report, const char *group, int32_t level, const char *format, ...)
{
    const std::string file = report->mFile;
    Log("report " + std::string(group) + "," + N(level) + ": " + std::string(format, strcspn(format, "\n")) + " (" +
        file.substr(file.rfind('\\') + 1) + ":" + N(static_cast<int32_t>(report->mLine)) + ", mode " + N(report->Mode()) + ")");
}
struct ReportStand {
    void **const slot = GameAddress<void *>(cRZStd::kVTable + 2 * sizeof(void *));
    void *const saved = *slot;
    std::unique_ptr<vtpair::MirrorSlots> ours;
    ReportStand()
    {
        DWORD old = 0;
        VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old);
        *slot = reinterpret_cast<void *>(&LogReport);
        ours = std::make_unique<vtpair::MirrorSlots>(cRZStd::kVTable, GameAddress<void *>(cRZStd::kVTable),
                                                     std::initializer_list<unsigned>{2});
    }
    ~ReportStand()
    {
        ours.reset();
        *slot = saved;
    }
};

// A panel of overlays: the window that has its id answers for it.
struct OverlaysPanel : Control {
    InnerPanel component;
    explicit OverlaysPanel(const std::string &label, uint32_t id)
        : Control(label, id, nTSUICAS::cITSUICASComponentOverlays::kIid), component(label + ".component")
    {
        On<3, 1>([this](const uint32_t *a) { return Tell("SetSubtypes", a[0]); });
        On<4, 1>([this](const uint32_t *a) { return Tell("SetLayers", a[0]); });
        On<11, 0>([this](const uint32_t *) { return U(component.get()); });
        On<12, 1>([this](const uint32_t *a) { return Log(name + ".SetCategory(" + N(a[0]) + ")"), 0u; });
    }
    uint32_t Tell(const char *what, uint32_t numbers)
    {
        std::string line = name + "." + what + "(";
        for (uint32_t number : *reinterpret_cast<const std::list<uint32_t> *>(numbers)) line += " " + X(number);
        Log(line + " )");
        return 0;
    }
};

} // namespace

template <> void panelsc6afx::LogState(Accessories &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    Log("  category " + N(static_cast<int32_t>(panel.mCategory)) + " " + N(static_cast<int32_t>(panel.mPreviousCategory)) +
        ", all " + N(panel.mAllCategories) + ", tabs " + X(panel.mFaceTabs.mSelected) + " " + X(panel.mJewelryTabs.mSelected));
}
template <> std::vector<cTSUITabGroup *> panelsc6afx::TabsOf(Accessories &panel)
{
    return {&panel.mTabs, &panel.mFaceTabs, &panel.mJewelryTabs};
}

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Accessories>()
{
    static const PanelClass facts{0x5efdc3,
                                  0x5efe3f,
                                  {{0, Accessories::kOriginalVTable, &Accessories::OwnVTable, 183},
                                   {0xf8, Accessories::kOriginalHandlerVTable, &Accessories::OwnHandlerVTable, 5},
                                   {0x168, Accessories::kOriginalComponentVTable, &Accessories::OwnComponentVTable, 22},
                                   {0x16c, Accessories::kOriginalFilterVTable, &Accessories::OwnFilterVTable, 4}}};
    gOwnBodies.insert({{0x5efdc3, &Make}, {0x5efe3f, &End}});
    return facts;
}
} // namespace uipanelfx

namespace {

template <class Scenario>
void CompareAccessories(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    const ReportStand report;
    ComparePanel<Accessories>(ctx, what, expected, 1, 2, scenario); // it has no grid and no pages
}

// What the script has: `Has(i)` for each of its parts.
template <class HasFn> void AddScript(DressWorld &dress, HasFn has, uint32_t activePanels = 0)
{
    const auto label = [](const char *what, uint32_t i) { return what + N(static_cast<int32_t>(i)); };
    for (uint32_t i = 0; i < Accessories::kTabCount; ++i) {
        const uint32_t tab = Accessories::kFirstTab | i;
        if (has()) dress.AddButton(label("tab", i), tab).window.flags = i % 2 ? 1 : 3;
        // The first tab's own window has the id of the one they share.
        if (i == 0 || i % 3 == 1) dress.AddWindow(label("window", i), tab | Accessories::kTabWindowBit).flags = i % 2;
        if (has()) dress.AddWindow(label("second window", i), Accessories::kFirstTabWindow | i).flags = i % 2;
    }
    for (uint32_t i = 0; i < Accessories::kJewelryTabCount; ++i)
        if (has()) dress.AddButton(label("jewelry tab", i), Accessories::kEarringsTab | i).window.flags = i % 2 ? 1 : 3;
    if (has()) dress.AddWindow("pair", Accessories::kPairWindow);
    if (has()) dress.AddWindow("single", Accessories::kSingleWindow).flags = 0;
    dress.AddCategoryButtons();
    Quietly([&] {
        const std::pair<const char *, uint32_t> panels[] = {
            {"overlays", Accessories::kOverlaysPanel}, {"overlays 1", 0x6ca52067}, {"overlays 2", 0x6ca52068},
            {"overlays 3", 0x6ca52069},                {"overlays 4", 0xad474c78}, {"left", Accessories::kLeftPanel},
            {"right", Accessories::kRightPanel},       {"one", Accessories::kSinglePanel}};
        for (const auto &[name, id] : panels) {
            if (!has()) continue;
            OverlaysPanel &panel = dress.Keep(std::make_unique<OverlaysPanel>(name, id));
            panel.component.active = activePanels >> id % 32 & 1;
            dress.world.watched.push_back(&panel.component);
            dress.world.watched.push_back(&panel.component.window);
            dress.world.root.children.push_back(&panel);
        }
    });
}

} // namespace

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentAccessories_Create, 0x5f0566)
{
    CheckFactory<Accessories>(ctx, 0x5f0566, [](Accessories &panel) { // 0x5efdc3 leaves these
        panel.mCategory = panel.mPreviousCategory = 0;
        panel.mAllCategories = false;
    });
}
DIFF_TEST(cTSUICASComponentAccessories_Lifetime, 0x5efdc3)
{
    // The destructor 0x5efe3f.
    CheckLifetime<Accessories>(ctx, nTSUICAS::cITSUICASComponentAccessories::kIid);
    CompareAccessories(ctx, "what it holds", "references", [](AccessoriesSubject &panel, DressWorld &dress) {
        for (auto &held : panel->mUnidentified38c) held.Assign(dress.images.As<cIGZUnknown>());
        Log("references " + N(dress.images.refs));
    });
}

// ---- setting up ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentAccessories_Init, 0x5f0fac)
{
    // And SetUpJewelry (0x5f11b2).
    for (uint32_t i = 0; i < 16; ++i)
        CompareAccessories(ctx, "init " + N(static_cast<int32_t>(i)), "init 1", [i](AccessoriesSubject &panel, DressWorld &dress) {
            Dice dice(i);
            AddScript(dress, [&] { return i % 2 == 0 || dice.Below(3) != 0; });
            panel->mCategory = panel->mPreviousCategory = 5; // what was left from before
            panel->mAllCategories = i % 4 == 2;
            InitPanel(panel, dress);
            LogState(*panel.get());
        });
}

// ---- the panel at work -----------------------------------------------------------------------------------------------

namespace {

struct Session : Dice {
    using Dice::Dice;

    // The subtypes and bins the tabs ask for, and others.
    void AddOverlays(DressWorld &dress)
    {
        const uint32_t count = Below(10);
        for (uint32_t i = 0; i < count; ++i) {
            const auto kind = OneOf({Overlay::kTexture, Overlay::kTexture, Overlay::kMesh, Overlay::kMesh, Overlay::kNeither,
                                     Overlay::kNoFace});
            auto &overlay = dress.Add<Overlay>(0x30, FamilyKey(i), kind);
            overlay.subtype = Coin() ? 8 : Below(9);
            overlay.bin = overlay.subtype == 8 ? 0x31 + Below(17) : Below(4);
        }
    }
    void SetUp(AccessoriesSubject &panel, DressWorld &dress)
    {
        Quietly([&] {
            PanelWorld &world = dress.world;
            world.partKind = OneOf({1u, 2u, 3u, 4u, 7u}), world.partSubKind = Below(2);
            world.ageIndex = Below(6);
            AddOverlays(dress);
            dress.hairTone = MakeKey(1 + Below(3), 0, 0, Below(2));
            if (Coin()) dress.AddTone(dress.hairTone, MakeKey(4, 0, 0, 0));
        });
        const uint32_t full = Below(3);
        AddScript(dress, [&] { return full || Below(6) != 0; }, rng());
        InitPanel(panel, dress);
        if (Coin()) dress.tell = [&panel](uint32_t change) { Notify(panel, change); };
    }
    void Step(AccessoriesSubject &panel, DressWorld &dress)
    {
        const uint32_t action = Below(16);
        if (action < 2) {
            OpenPanel(panel);
        } else if (action == 2) {
            ClosePanel(panel);
        } else if (action == 3) {
            Notify(panel, OneOf({1u, 2u, 4u, 0x20u, 0x200u}));
        } else if (action < 7) {
            const uint32_t tab = Accessories::kFirstTab | Below(Accessories::kTabCount);
            if (panel->mFaceTabs.mTabs.count(tab)) ClickTab(panel, panel->mFaceTabs, tab);
        } else if (action < 10) {
            const uint32_t tab = Accessories::kEarringsTab | Below(Accessories::kJewelryTabCount);
            if (panel->mJewelryTabs.mTabs.count(tab)) ClickTab(panel, panel->mJewelryTabs, tab);
        } else if (action < 13) {
            Press(panel, OneOf({Vanity::kButtonEveryday + 0u, Vanity::kButtonFormal + 0u, Vanity::kButtonUnderwear + 0u,
                                Vanity::kButtonSleepwear + 0u, Vanity::kButtonSwimwear + 0u, Vanity::kButtonAthletic + 0u,
                                Vanity::kButtonOuterwear + 0u}));
        } else if (action == 13) {
            Press(panel, Coin() ? Vanity::kButtonAllCategories : Vanity::kButtonOneCategory);
        } else if (action == 14) {
            UpdatePanel(panel, dress);
        } else {
            panel.Call<void>(175); // RefreshItems
        }
        LogState(*panel.get());
    }
};

} // namespace

DIFF_TEST(cTSUICASComponentAccessories_InUse, 0x5eff0e)
{
    // Open, Close (0x5f04d3), RefreshItems (0x5f0524) and the handlers 0x5f0b9f, 0x5f079f, 0x5f0602 and 0x5f075d; at the end
    // Shutdown (0x5f1b6f).
    SeenLines seen({"GetCosmetics(null", "report CAS Cosmetics,7: BinIndices are NOT empty! (TSUICASComponentAccessories.cpp:574",
                    "overlays.SetSubtypes( 0x0 )", "overlays.SetSubtypes( 0x1 )", "overlays.SetSubtypes( 0x4 )",
                    "overlays.SetSubtypes( 0x5 )", "overlays.SetLayers( )", "overlays.SetLayers( 0x1 )",
                    "overlays.SetLayers( 0x2 )", "overlays.component.Open", "overlays.component.Close",
                    "overlays.component.window.Hide", "overlays.component.window.SetVisible(true)",
                    "left.SetSubtypes( 0x8 )", "left.SetLayers( 0x32 )", "right.SetLayers( 0x33 )", "one.SetLayers( 0x34 )",
                    "left.SetLayers( 0x35 )", "right.SetLayers( 0x36 )", "one.SetLayers( 0x37 0x38 0x39 )",
                    "left.SetLayers( 0x3a 0x3d 0x3f )", "right.SetLayers( 0x3b 0x3c 0x3e 0x40 )", "left.component.Open",
                    "right.component.Open", "one.component.Open", "left.SetCategory(3)", "right.SetCategory(3)",
                    "one.SetCategory(3)", "pair.Hide", "pair.SetVisible(true)", "single.Hide", "single.SetVisible(true)",
                    "SetAllCategories(true)", "SetAllCategories(false)", "SetActiveCategory(0x1)", "SetActiveCategory(0x1000)", "editor.SetCategory(5)",
                    "tab0.win.SetFlag(0x2,0)", "tab1.win.SetFlag(0x2,1)", "tab4.win.SetFlag(0x2,0)", "tab5.win.SetFlag(0x2,1)",
                    "tab6.win.SetFlag(0x2,0)", "jewelry tab0.win.SetFlag(0x2,0)", "jewelry tab1.win.SetFlag(0x2,1)",
                    "jewelry tab2.win.SetFlag(0x2,0)", "jewelry tab3.win.SetFlag(0x2,1)", "jewelry tab4.win.SetFlag(0x2,0)",
                    ", tabs 0x6c6e0006", "all 1", "all 0"});
    for (uint32_t seed : fuzz::Seeds(600)) {
        CompareAccessories(ctx, "in use " + N(static_cast<int32_t>(seed)), "open 1",
                           [&](AccessoriesSubject &panel, DressWorld &dress) {
                               Session session(seed);
                               session.SetUp(panel, dress);
                               OpenPanel(panel);
                               LogState(*panel.get());
                               for (int i = 0; i < 24; ++i) session.Step(panel, dress);
                           });
        seen.Count();
    }
    seen.Require(ctx, 5);
}
