// Differential tests for Create-a-Sim's panel of a pet's shape (src/ui/cTSUICASComponentPetGenetics.h).
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them (tests/ui_ts_uicas_component_fx.h). The tabs' windows, the panels in them, the buttons and the
// slider are fakes; the two tab groups are the real ones.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x5ff7e6 (the constructor) leaves mShapeAmount (+0x3d8) as the memory had it: it sets the members on both sides, from
//     0x5ff881 to 0x5ff8ab, but not this one. Ours starts at 1. A scenario sets it to 1.
#include "ui_ts_uicas_panels_b_fx.h"
#include "vt_pairs.h"

#include "ui/cTSUICASComponentPetGenetics.h"

using namespace panelsbfx;
using Genetics = nTSUICAS::cTSUICASComponentPetGenetics;
using GeneticsSubject = TestSubject<Genetics>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentPetGenetics+0", Genetics::kOriginalVTable, &Genetics::OwnVTable},
    {"cTSUICASComponentPetGenetics+248", Genetics::kOriginalHandlerVTable, &Genetics::OwnHandlerVTable},
    {"cTSUICASComponentPetGenetics+360", Genetics::kOriginalComponentVTable, &Genetics::OwnComponentVTable},
    {"cTSUICASComponentPetGenetics+364", Genetics::kOriginalFilterVTable, &Genetics::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void *__fastcall Make(void *memory, void *) { return ::new (memory) Genetics; }
void __fastcall End(Genetics *panel, void *) { panel->Genetics::~Genetics(); }

constexpr uint32_t kTabWindows[] = {0xed2a0001, 0xed2a0002, 0xed2a0003, 0xed2a0004, 0xed2a0005,
                                    0xed2a0006, 0xed2a000a, 0xed2a0008, 0xed2a0009};
constexpr uint32_t kPanelWindows[] = {0xf139172c, 0x713916a3, 0x31391665, 0x519d219a};
constexpr uint32_t kEyeButtons[] = {Genetics::kBothEyesButton, Genetics::kAltEyeButton, Genetics::kMainEyeButton};
constexpr const char *kShapes[] = {
    "647dfc52-aee4-4a52-abc5-291285e5e9bf", "8d617f79-aeee-4797-8d27-1eb3c35b20b9", "e2cacf57-5999-41fd-9527-b7119c006b50",
    "db34d739-31e1-4038-ba31-124c63eee884", "70c712cd-712b-4da6-9d0f-fa02b286fab9", "39b7f14a-34de-4fbc-857f-cc3cd7cc81c4",
    "80221b4c-744c-414f-bc42-5cf658c38e30",
};
constexpr uint32_t kCat = 3;

struct GeneticsWorld {
    // A tab's window with the panels in it.
    struct TabWindow : Plain {
        std::vector<std::unique_ptr<OverlaysPanel>> panels;
        explicit TabWindow(uint32_t windowId) : Plain("tab window " + X(windowId), windowId)
        {
            for (uint32_t id : kPanelWindows) {
                panels.push_back(std::make_unique<OverlaysPanel>("panel " + X(id) + " of " + X(windowId), id));
                children.push_back(&panels.back()->window);
            }
        }
    };

    PetWorld pets;
    PanelWorld &world;
    std::vector<std::unique_ptr<TabWindow>> tabs;
    Plain dogTabs{"dogTabs", Genetics::kDogTabsWindow}, catTabs{"catTabs", Genetics::kCatTabsWindow};
    std::vector<std::unique_ptr<TabButton>> buttons;
    Slider slider{"slider", Genetics::kShapeSlider};

    explicit GeneticsWorld(PanelWorld &itsWorld) : pets(itsWorld), world(itsWorld)
    {
        // The length of the shapes' names, which the original's static init has: src/app/StaticInitValues.cpp.
        world.cells.Set(0x10dc334, reinterpret_cast<void *>(uintptr_t{36}));
        auto &children = world.root.children;
        children = {&dogTabs, &catTabs, &slider};
        dogTabs.flags = 1;
        catTabs.flags = 0;
        for (uint32_t i = 0; i < Genetics::kTabCount; ++i) {
            if (i == 8) continue;
            dogTabs.children.push_back(&AddButton(Genetics::kFirstDogTab + i));
            if (i != Genetics::kEarShapeTab) catTabs.children.push_back(&AddButton(Genetics::kFirstCatTab + i));
        }
        for (uint32_t id : kEyeButtons) children.push_back(&AddButton(id));
        for (uint32_t i = 0; i <= Genetics::kShapeCount; ++i) children.push_back(&AddButton(Genetics::kNoShapeButton + i));
        for (uint32_t id : {Genetics::kWeakerButton, Genetics::kStrongerButton}) children.push_back(&AddButton(id));
        for (uint32_t id : kTabWindows) {
            tabs.push_back(std::make_unique<TabWindow>(id));
            children.push_back(tabs.back().get());
            world.watched.push_back(tabs.back().get());
            for (const auto &panel : tabs.back()->panels)
                for (const Obj *object : {static_cast<const Obj *>(panel.get()), static_cast<const Obj *>(&panel->window),
                                          static_cast<const Obj *>(&panel->face)})
                    world.watched.push_back(object);
        }
        for (const Obj *object : {static_cast<const Obj *>(&dogTabs), static_cast<const Obj *>(&catTabs),
                                  static_cast<const Obj *>(&slider), static_cast<const Obj *>(&slider.window)})
            world.watched.push_back(object);
    }
    TabButton &AddButton(uint32_t id)
    {
        buttons.push_back(std::make_unique<TabButton>("button " + X(id), id));
        world.watched.push_back(buttons.back().get());
        world.watched.push_back(&buttons.back()->window);
        return *buttons.back();
    }
    TabButton *FindButton(uint32_t id)
    {
        for (const auto &button : buttons)
            if (button->window.id == id) return button.get();
        return nullptr;
    }
    OverlaysPanel &Eyes() { return *tabs[1]->panels[2]; }
    void SetShape(const char *name, float amount)
    {
        difftest::NotCounted quiet;
        pets.pet.shape.mName.mString = name;
        pets.pet.shape.mAmount = amount;
    }
};

std::string TabText(const cTSUITabGroup &tabs)
{
    return X(tabs.mSelected) + " of " + N(static_cast<int32_t>(tabs.mTabs.size())) + ", " +
           N(static_cast<int32_t>(tabs.mEnterHandlers.size())) + "/" + N(static_cast<int32_t>(tabs.mLeaveHandlers.size())) + " handlers";
}
void LogGenetics(Genetics &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    Log("  dogs' tab " + TabText(panel.mDogTabs) + ", cats' " + TabText(panel.mCatTabs));
    Log("  eye " + N(static_cast<int32_t>(panel.mEyeChoice)) + " " + KeyText(panel.mEyeColor) + ", overlays " +
        NameOf(U(panel.mEyeOverlays.Get())) + ", records " + N(panel.mRecordsUndo) + ", moved " + N(panel.mSliderMoved) + ", updating " +
        N(panel.mIsUpdating) + ", amount " + F(panel.mShapeAmount) + ", sliders " + N(static_cast<int32_t>(panel.mSliderHandlers.size())));
    for (const auto *panels : {&panel.mDogPanels, &panel.mCatPanels}) {
        std::map<uint32_t, std::string> tabs; // sorted here
        for (const auto &tab : *panels)
            for (auto *const inner : tab.second) tabs[tab.first] += " " + NameOf(U(inner));
        for (const auto &tab : tabs) Log("  tab " + X(tab.first) + ":" + tab.second);
    }
}

template <class Scenario>
void CompareGenetics(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    ComparePanel<Genetics, GeneticsWorld>(ctx, what, expected, [&](GeneticsSubject &panel, GeneticsWorld &genetics) {
        panel->mShapeAmount = 1.0f;
        // As a panel in use has them; Init sets them all.
        panel->mIsUpdating = panel->mSliderMoved = true;
        panel->mRecordsUndo = false;
        panel->mEyeChoice = Genetics::kAltEye;
        // The groups hold the window and the buttons until they are shut down.
        genetics.pets.end = [&panel] {
            for (cTSUITabGroup *tabs : {&panel->mDogTabs, &panel->mCatTabs}) panel.Run<void>(0x745f39, tabs);
            LogGenetics(*panel.get());
        };
        scenario(panel, genetics);
    });
}

} // namespace

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Genetics>()
{
    static const PanelClass facts{0x5ff7e6,
                                  0x5ff8d8,
                                  {{0, Genetics::kOriginalVTable, &Genetics::OwnVTable, 183},
                                   {0xf8, Genetics::kOriginalHandlerVTable, &Genetics::OwnHandlerVTable, 5},
                                   {0x168, Genetics::kOriginalComponentVTable, &Genetics::OwnComponentVTable, 22},
                                   {0x16c, Genetics::kOriginalFilterVTable, &Genetics::OwnFilterVTable, 4}}};
    gOwnBodies.insert({{0x5ff7e6, &Make}, {0x5ff8d8, &End}});
    return facts;
}
} // namespace uipanelfx

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentPetGenetics_Create, 0x5ffc27)
{
    CheckFactory<Genetics>(ctx, 0x5ffc27, &LogGenetics, [](Genetics &panel) { panel.mShapeAmount = 1.0f; });
}
DIFF_TEST(cTSUICASComponentPetGenetics_Lifetime, 0x5ff7e6)
{
    // The deleting destructor is 0x5ff985.
    CheckLifetime<Genetics>(ctx, nTSUICAS::cITSUICASComponentPetGenetics::kIid, {0u, 0xf8u, kFace, 0x16cu});
}

// ---- setting up ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentPetGenetics_Init, 0x6004b2)
{
    // Every button with a handler is pressed, on a panel whose window lacks: nothing, one of the tabs' windows, all but the
    // rows of tabs; the panel of the eyes' colours; its overlays face; the slider; everything. Init takes the panels of each tab
    // with 0x600a71.
    for (int32_t missing = 0; missing < 14; ++missing)
        for (uint32_t species : {1u, kCat})
            CompareGenetics(ctx, "init " + N(missing) + " " + N(species), "init 1", [&](GeneticsSubject &panel, GeneticsWorld &genetics) {
                {
                    difftest::NotCounted quiet;
                    auto &children = genetics.world.root.children;
                    if (missing >= 1 && missing <= 9) std::erase(children, genetics.tabs[missing - 1].get());
                    if (missing == 10) genetics.tabs[1]->children.erase(genetics.tabs[1]->children.begin() + 2);
                    if (missing == 11) genetics.Eyes().window.faces.erase(Overlays::kIid), genetics.Eyes().faces.erase(Overlays::kIid);
                    if (missing == 12) std::erase(children, static_cast<Obj *>(&genetics.slider));
                    if (missing == 13) children.clear();
                }
                genetics.world.ageIndex = species;
                genetics.SetShape(kShapes[2], 0.25f);
                InitPanel(panel, genetics.world);
                LogGenetics(*panel.get());
                Log("open " + N(panel.CallFace<bool>(kFace, 6)));
                LogGenetics(*panel.get());
                for (uint32_t first : {Genetics::kFirstDogTab, Genetics::kFirstCatTab})
                    for (uint32_t i = 0; i < Genetics::kTabCount; ++i) {
                        if (TabButton *const button = genetics.FindButton(first + i)) button->isOn = true;
                        Send(panel, WindowMessage::kCommand, static_cast<uint32_t>(cTSUIWinHandler::kButtonClicked), first + i);
                    }
                for (uint32_t i = 0; i <= Genetics::kShapeCount + 1; ++i) Press(panel, Genetics::kNoShapeButton + i);
                for (uint32_t button : {Genetics::kWeakerButton, Genetics::kStrongerButton, 0x51e500f4u}) Press(panel, button);
                LogGenetics(*panel.get());
            });
}

// ---- the panel at work -----------------------------------------------------------------------------------------------

namespace {

struct Session : Random {
    using Random::Random;

    void SetLook(GeneticsWorld &genetics)
    {
        genetics.pets.pet.altEyeColor = Coin() ? MakeKey(0x31, 0x32, 0x33, Below(3)) : Key{};
        genetics.pets.pet.eyeColor = MakeKey(0x21, 0x22, 0x23, Below(3));
        const uint32_t shape = Below(10);
        const float amount = static_cast<float>(static_cast<int32_t>(Below(41)) - 20) / 20.0f;
        genetics.SetShape(shape < 7 ? kShapes[shape] : shape == 7 ? "80221B4C-744C-414F-BC42-5CF658C38E30" : "", amount);
    }
    void SetSpecies(GeneticsWorld &genetics) { genetics.world.ageIndex = OneOf({1u, 2u, kCat, kCat}); }
    void SetUp(GeneticsWorld &genetics)
    {
        difftest::NotCounted quiet;
        SetLook(genetics);
        SetSpecies(genetics);
        genetics.world.partKind = OneOf({3u, 1u, 4u});
        genetics.world.partSubKind = Below(2);
        if (Coin()) genetics.dogTabs.flags = 0, genetics.catTabs.flags = 1;
        genetics.slider.minimum = static_cast<int32_t>(Below(3)) * 10 - 10;
        genetics.slider.maximum = genetics.slider.minimum + 1 + static_cast<int32_t>(Below(300));
        auto &children = genetics.world.root.children;
        if (Below(8) == 0) children.erase(children.begin() + Below(static_cast<uint32_t>(children.size())));
        if (Below(8) == 0) genetics.dogTabs.children.erase(genetics.dogTabs.children.begin() + Below(9));
        if (Below(8) == 0) genetics.catTabs.children.erase(genetics.catTabs.children.begin() + Below(8));
    }
    void ClickTab(GeneticsSubject &panel, GeneticsWorld &genetics)
    {
        const uint32_t index = OneOf({0u, 1u, 1u, 2u, 3u, 4u, 5u, 6u, 6u, 6u, 7u, 9u});
        const uint32_t id = (Below(4) ? genetics.world.ageIndex == kCat : Coin()) ? Genetics::kFirstCatTab + index : Genetics::kFirstDogTab + index;
        if (TabButton *const button = genetics.FindButton(id)) button->isOn = true; // as the button does by itself
        Send(panel, WindowMessage::kCommand, static_cast<uint32_t>(cTSUIWinHandler::kButtonClicked), id);
    }
    void ClickEye(GeneticsSubject &panel, GeneticsWorld &genetics)
    {
        const uint32_t button = Below(12) ? kEyeButtons[Below(3)] : 0x1234u;
        WindowMessage message = Message(Below(12) ? uint32_t{WindowMessage::kCommand} : 0x99u,
                                        Below(12) ? static_cast<uint32_t>(cTSUIWinHandler::kButtonClicked) : 0x77u, button);
        Log("filter " + X(button) + ": " +
            N(panel.CallFace<bool>(0x16c, 3, static_cast<Win *>(&genetics.Eyes().window), &message)));
    }
    void ChooseColor(GeneticsSubject &panel, GeneticsWorld &genetics)
    {
        if (Below(6)) genetics.Eyes().chosen = Below(6) ? MakeKey(OneOf({0x21u, 0x31u}), 0x22, 0x23, Below(3)) : Key{};
        WindowMessage message = Message(WindowMessage::kCommand, static_cast<uint32_t>(Overlays::kFamilyChosen),
                                        Below(8) ? genetics.Eyes().window.id : 0x99u);
        if (Coin()) {
            Log("chosen: " + N(panel.Call<bool>(3, &message)));
        } else {
            WindowMessage forwarded = Message(0x1a, 0, 0, U(&message));
            Log("chosen, forwarded: " + N(panel.Call<bool>(3, &forwarded)));
        }
    }
    void MoveSlider(GeneticsSubject &panel, GeneticsWorld &genetics)
    {
        const Slider &slider = genetics.slider;
        genetics.slider.value = slider.minimum + static_cast<int32_t>(Below(static_cast<uint32_t>(slider.maximum - slider.minimum) + 1));
        if (Below(3) == 0) genetics.slider.value = Coin() ? slider.minimum : slider.maximum;
        Send(panel, WindowMessage::kCommand, static_cast<uint32_t>(Coin() ? cTSUIWinHandler::kSliderReleased : cTSUIWinHandler::kSliderChanged),
             Genetics::kShapeSlider);
    }
    void Step(GeneticsSubject &panel, GeneticsWorld &genetics)
    {
        const uint32_t action = Below(20);
        if (action < 4) {
            ClickTab(panel, genetics);
        } else if (action < 6) {
            ClickEye(panel, genetics);
        } else if (action < 8) {
            ChooseColor(panel, genetics);
        } else if (action < 11) {
            Press(panel, Coin() ? OneOf({Genetics::kWeakerButton, Genetics::kStrongerButton}) : Genetics::kNoShapeButton + Below(8));
        } else if (action < 13) {
            MoveSlider(panel, genetics);
        } else if (action < 16) {
            panel->mIsUpdating = Below(10) == 0;
            Log("update " + N(panel.CallFace<bool>(kFace, 5, 77u)));
        } else if (action == 16) {
            if (Coin()) SetLook(genetics);
            else SetSpecies(genetics);
            const uint32_t event = OneOf({1u, 0x800u, 0x1000u, 0x1000u, 0x1801u, 2u});
            Log("notify " + X(event));
            panel.CallFace<void>(kFace, 8, event);
        } else if (action == 17) {
            Log("open " + N(panel.CallFace<bool>(kFace, 6)));
        } else if (action == 18) {
            if (Below(3) == 0) Log("close " + N(panel.CallFace<bool>(kFace, 7)));
            else Log("refresh"), panel.Call<void>(175);
        } else {
            // Not shown or not activated: it takes no messages.
            const uint32_t flags = std::exchange(panel->mFlags, Coin() ? panel->mFlags & ~0x4000u : panel->mFlags);
            if (Coin()) ChooseColor(panel, genetics);
            else Send(panel, Coin() ? uint32_t{WindowMessage::kCommand} : 0x99u, 0x1234, 0x5678);
            panel->mFlags = flags;
        }
        LogGenetics(*panel.get());
    }
};

} // namespace

DIFF_TEST(cTSUICASComponentPetGenetics_InUse, 0x5ff9a7)
{
    // Every method but the constructor: Open, Close, Update (0x600cf6), NotifyPanels (0x6015c3), DoMessage (0x5ffb6d),
    // FilterMessage (0x5ffbdd), RefreshItems (0x5ffb38), Shutdown (0x60119f), the handlers of tabs (0x60002f, 0x60007a,
    // 0x6000ed, 0x6001fd, 0x600248, 0x60041c, 0x600467), buttons (0x5ffc95) and the slider (0x5fffdc), and what they run: the
    // panels of a tab (0x600293), the eyes (0x5ffe9d, 0x5ffed3, 0x600f8c), the ears' shape (0x5ffa3a, 0x5ffc70, 0x6011de) and
    // the species' tabs (0x600cdd, 0x601460, 0x745bf7).
    Occurrences seen{{"editor.QueueEvent(0x17,0x1)", "editor.QueueEvent(0x17,0x3)", "editor.QueueEvent(0x17,0x4)",
                      "editor.QueueEvent(0x17,0x5)", "editor.QueueEvent(0x17,0x6)", "editor.QueueEvent(0x17,0x7)",
                      "SetAltEyeColor(0x0/", "SetAltEyeColor(0x21/", "SetAltEyeColor(0x31/", "SetEyeColor(0x31/", "SetChosenFamily(0x31/",
                      "SetCoatShapeMod('' 0,", "SetCoatShapeMod('70c712cd", " -1,", " -0.5,", " 1,false", "slider.SetValue(",
                      "winMgr.SetFocus(", "RecordUndoStep(0x800)", "RecordUndoStep(0x1)", "ApplyAllPasses(", "PushKind6(", "PushKind0(",
                      "panel 0x31391665 of 0xed2a0002.Open", "panel 0x31391665 of 0xed2a0002.Close", "eye 1 ", "eye 2 ", "updating 1",
                      "moved 1", "dogTabs.SetFlag(0x1,0)", "catTabs.SetFlag(0x1,0)", "chosen, forwarded: 1", "chosen: 1"}};
    for (uint32_t seed : fuzz::Seeds(300)) {
        CompareGenetics(ctx, "in use " + N(static_cast<int32_t>(seed)), "init 1", [&](GeneticsSubject &panel, GeneticsWorld &genetics) {
            Session session(seed);
            session.SetUp(genetics);
            InitPanel(panel, genetics.world);
            Log("open " + N(panel.CallFace<bool>(kFace, 6)));
            LogGenetics(*panel.get());
            for (int i = 0; i < 30; ++i) session.Step(panel, genetics);
        });
        seen.Read();
        if (ctx.failures.size() >= 5) return; // enough to go by
    }
    seen.Require(ctx);
}
