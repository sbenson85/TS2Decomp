// Differential tests for Create-a-Sim's panel of what is laid over a Sim's skin (src/ui/cTSUICASComponentOverlays.h).
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them, as in tests/ui_ts_uicas_panels_a_archetypes.cpp.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x5f94f3 leaves the categories, the jewelry's layer and two words no method uses as the memory had them (its last
//     store is 0x5f961f); ours clears them. The subjects are built in cleared memory.
//   - 0x5fbb53 (UpdateJewelryToggles) compares what follows the map's head node when nothing is worn in a layer (0x5fbc29);
//     ours takes that for "not worn". The node of the test's maps has zeros there.
//   - 0x5fb81e (SetCategory) leaves a zero family in mJewelryChosen for each layer of jewelry with nothing chosen
//     (operator[] at 0x5fb91e and 0x5fb9ad); ours leaves none, and the test does not look at zero families.
//   - 0x5fa9e4 (ClickItem) marks no change when the button that takes everything off is itself off (0x5fae24); a click turns
//     it on, so the test's is on.
//   - 0x5f982c (Open) reads through a null editor (0x5f98a2); not run without one.
//
// The bodies without a test of their own: the deleting destructor 0x5f980a (Lifetime), ItemWindows::Add 0x5fa63b (every
// Open) and SetJewelryBin 0x5fb706 (Init).
#include "ui_ts_uicas_panels_a_fx.h"
#include "vt_pairs.h"

#include "ui/cTSUICASComponentOverlays.h"

using namespace panelsafx;
using Overlays = nTSUICAS::cTSUICASComponentOverlays;
using OverlaysSubject = TestSubject<Overlays>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentOverlays+0", Overlays::kOriginalVTable, &Overlays::OwnVTable},
    {"cTSUICASComponentOverlays+248", Overlays::kOriginalHandlerVTable, &Overlays::OwnHandlerVTable},
    {"cTSUICASComponentOverlays+360", Overlays::kOriginalComponentVTable, &Overlays::OwnComponentVTable},
    {"cTSUICASComponentOverlays+364", Overlays::kOriginalFilterVTable, &Overlays::OwnFilterVTable},
    {"cTSUICASComponentOverlays+656", Overlays::kOriginalOverlaysVTable, &Overlays::OwnOverlaysVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kOwnFace = 0x290;

void *__fastcall Make(void *memory, void *) { return ::new (memory) Overlays; }
void __fastcall End(Overlays *panel, void *) { panel->Overlays::~Overlays(); }

void LogOverlays(Overlays &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    std::string sets;
    for (uint32_t subtype : panel.mSubtypes) sets += " " + X(subtype);
    sets += " |";
    for (uint32_t layer : panel.mLayers) sets += " " + X(layer);
    Log("  clicked " + N(panel.mIsClicked) + " " + X(panel.mClickedItem) + ", remove " + N(panel.mHasRemoveButton) + ", disables " +
        N(panel.mDisablesItems) + ", has " + N(panel.mHasOverlay) + ", chosen " + KeyText(panel.mChosenFamily) + ", category " +
        N(static_cast<int32_t>(panel.mCategory)) + " " + N(static_cast<int32_t>(panel.mPreviousCategory)) + ", layer " +
        X(panel.mJewelryLayer) + ", sets" + sets);
    Log("  grid " + NameOf(U(panel.mGrid.Get())) + ", target " + NameOf(U(panel.mTarget.Get())) + ", household " +
        NameOf(U(panel.mHousehold.Get())) + ", bin " + NameOf(U(panel.mJewelryBin.Get())));
    std::map<uint32_t, std::string> lines;
    for (const auto &[id, items] : panel.mItems)
        for (const CASItem &item : items) lines[id] += " " + NameOf(U(item.refs[CASItem::kRefOverlay].Get()));
    for (const auto &line : lines) Log("  item " + X(line.first) + line.second);
    for (const auto &[category, layers] : panel.mJewelryChosen)
        for (const auto &[layer, family] : layers)
            if (family.type | family.group | family.instance | family.resource) Log("  jewelry " + N(static_cast<int32_t>(category)) + " " + X(layer) + " " + KeyText(family));
    LogWindows(panel.mItemWindows);
}

// The slider for the strength, and the windows Open shows and hides.
struct OverlaysWorld {
    CasWorld &cas;
    struct Strength : Scrollbar {
        int32_t value = 77, shown = 30;
        bool answers = true;
        Strength() : Scrollbar("strength", Overlays::kStrengthSlider)
        {
            On<6, 2>([this](const uint32_t *a) {
                value = static_cast<int32_t>(a[0]);
                return Note("SetValue", a);
            });
            Get<8>(value);
            On<14, 1>([this](const uint32_t *a) {
                if (answers) std::memcpy(reinterpret_cast<void *>(a[0]), &shown, sizeof shown);
                return answers;
            });
        }
    } strength;
    Plain noneFound{"noneFound", 0xaa}, noItems{"noItems", 0xada5fb35}, items{"items", 0xada5fb3d};
    Win targetWindow{"targetWindow", 0x5005};
    Obj target{"target"}, household{"household"};
    std::set<uint32_t> refused; // the families' last words the household has not bought
    int32_t thumbnails = 0;

    explicit OverlaysWorld(CasWorld &world) : cas(world)
    {
        targetWindow.On<3, 1>([](const uint32_t *a) {
            const auto &message = *reinterpret_cast<const WindowMessage *>(a[0]);
            Log("target told " + X(message.id) + "," + X(static_cast<uint32_t>(message.param1)) + "," +
                X(static_cast<uint32_t>(message.param2)) + "," + X(message.param3));
            return true;
        });
        target.On<10, 0>([this](const uint32_t *) { return U(&targetWindow); });
        household.On<12, 1>([this](const uint32_t *a) {
            Log("household asked for " + KeyText(a[0]));
            return refused.count(reinterpret_cast<const Key *>(a[0])->instance) == 0;
        });
        for (const Obj *object : {static_cast<const Obj *>(&strength), static_cast<const Obj *>(&strength.window),
                                  static_cast<const Obj *>(&noneFound), static_cast<const Obj *>(&noItems),
                                  static_cast<const Obj *>(&items), static_cast<const Obj *>(&targetWindow),
                                  static_cast<const Obj *>(&target), static_cast<const Obj *>(&household)})
            cas.world.watched.push_back(object);
    }
};

// AddThumbnail is the panels' (tests/ui_ts_uicas_component_items.cpp): here what it is asked for, and a window.
void StandInThumbnails(OverlaysSubject &panel, OverlaysWorld &own)
{
    panel.On<0, 182, 11>([&own](const uint32_t *a) {
        Log(std::string("AddThumbnail(") + Text(a[0]) + "," + X(a[1]) + "," + B(a[2]) + "," + B(a[3]) + "," + X(a[4]) + "," +
            NameOf(a[6]) + ",'" + Text(a[7]) + "'," + X(a[8] & 0xffff) + "," + NameOf(a[9]) + "," + B(a[10]) + ")");
        if (!own.cas.scriptsLoad) return Put(a[5], nullptr), 0u;
        const int32_t index = own.thumbnails++;
        auto &made = own.cas.world.Make<MadeThumbnail>("thumbnail" + N(index), a[1], Text(a[0]), index);
        made.button.isOn = (a[3] & 0xff) != 0;
        ++made.frame.window.refs;
        Put(a[5], &made.frame.window);
        return 0u;
    });
}

template <class Scenario> void CompareOverlays(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    const svcfx::AllocatorScope allocator; // what the world holds of it goes last
    std::unique_ptr<OverlaysWorld> own;
    ComparePanel<Overlays>(ctx, what, expected, [&](OverlaysSubject &panel, CasWorld &cas) {
        {
            difftest::NotCounted quiet;
            own = std::make_unique<OverlaysWorld>(cas);
            cas.world.root.children.insert(cas.world.root.children.end(), {&own->strength, &own->noneFound, &own->noItems, &own->items});
        }
        StandInThumbnails(panel, *own);
        scenario(panel, cas, *own);
    });
}

} // namespace

template <> void panelsafx::LogState(Overlays &panel) { LogOverlays(panel); }

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Overlays>()
{
    static const PanelClass facts{0x5f94f3,
                                  0x5f9678,
                                  {{0, Overlays::kOriginalVTable, &Overlays::OwnVTable, 183},
                                   {0xf8, Overlays::kOriginalHandlerVTable, &Overlays::OwnHandlerVTable, 5},
                                   {0x168, Overlays::kOriginalComponentVTable, &Overlays::OwnComponentVTable, 22},
                                   {0x16c, Overlays::kOriginalFilterVTable, &Overlays::OwnFilterVTable, 4},
                                   {0x290, Overlays::kOriginalOverlaysVTable, &Overlays::OwnOverlaysVTable, 13}}};
    gOwnBodies.insert({{0x5f94f3, &Make}, {0x5f9678, &End}});
    return facts;
}
} // namespace uipanelfx

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentOverlays_Create, 0x5fa752)
{
    CheckFactory<Overlays>(ctx, 0x5fa752, &LogOverlays, [](Overlays &panel) {
        panel.mCategory = panel.mPreviousCategory = panel.mJewelryLayer = 0; // 0x5f94f3 leaves these
    });
}
DIFF_TEST(cTSUICASComponentOverlays_Lifetime, 0x5f94f3)
{
    CheckLifetime<Overlays>(ctx, nTSUICAS::cITSUICASComponentOverlays::kIid, 11);
}

// ---- setting up ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentOverlays_Settings, 0x5fbabd)
{
    // SetLayers is 0x5fba6f; SetTarget (0x5fb74f), GetChosenFamily and SetHousehold (0x5fb7f9) are its neighbours.
    CompareOverlays(ctx, "settings", "sets 0x3 0x7 | 0x3 0x7", [](OverlaysSubject &panel, CasWorld &, OverlaysWorld &own) {
        for (const auto &numbers : {std::initializer_list<uint32_t>{}, {7, 3, 7}, {0xffffffff}, {}})
            for (int slot : {3, 4}) {
                const std::list<uint32_t> list(numbers);
                panel->mItemsChanged = false;
                panel.CallFace<void>(kOwnFace, static_cast<unsigned>(slot), &list);
                LogOverlays(*panel.get());
            }
        for (Obj *target : {&own.target, static_cast<Obj *>(nullptr), &own.target}) {
            panel.CallFace<void>(kOwnFace, 7, target);
            panel.CallFace<void>(kOwnFace, 10, target ? &own.household : nullptr);
            LogOverlays(*panel.get());
        }
        for (uint32_t i = 0; i < 2; ++i) {
            const Key family = i == 0 ? FamilyKey(3) : Key{};
            panel.CallFace<void>(kOwnFace, 8, &family);
            LogOverlays(*panel.get());
            Log("chosen " + KeyText(U(panel.CallFace<const Key *>(kOwnFace, 9))));
        }
        panel.CallFace<void>(kOwnFace, 10, static_cast<void *>(nullptr));
        // GetComponent (0x5f2c13, folded with the same slot of the other panels).
        Log("component at " + X(U(panel.CallFace<void *>(kOwnFace, 11)) - U(panel.get())));
    });
}
DIFF_TEST(cTSUICASComponentOverlays_Init, 0x5fafbb)
{
    constexpr const char *kNumbers[] = {nullptr, "3", "1;8", " 2 ; 5;;9", ";4", "", "7;6;", "0x10;12abc", "5; ;6"};
    int i = 0;
    for (const char *subtypes : kNumbers)
        for (const char *layers : {kNumbers[i % 9], kNumbers[(i + 4) % 9]}) {
            ++i;
            CompareOverlays(ctx, "init " + N(i), "init 1", [&](OverlaysSubject &panel, CasWorld &cas, OverlaysWorld &own) {
                if (subtypes) SetProperty(panel, "kOverlaySubType", subtypes);
                if (layers) SetProperty(panel, "kOverlayBinIndex", layers);
                if (i % 3) SetProperty(panel, "kJewelryBinFilePrimary", i % 3 == 1 ? "jewels" : "nowhere");
                if (i % 4) SetProperty(panel, "kUseRemoveOverlaysButton", i % 4 == 1 ? "false" : "true");
                if (i % 5) SetProperty(panel, "kOverlayHasDisabledStates", i % 5 == 1 ? "false" : "true");
                own.strength.answers = i % 7 != 3;
                own.strength.shown = i;
                if (i % 6 == 0) cas.world.root.children = {&cas.pager};
                // What was left from before.
                panel->mIsClicked = panel->mHasOverlay = panel->mHasRemoveButton = panel->mDisablesItems = true;
                panel->mClickedItem = 5;
                panel->mJewelryBin.Assign(cas.bins["bin"]->As<nTSCASCore::cITSBinInfo>());
                panel->mTarget.Assign(own.target.As<nTSUICAS::cITSUICASComponent>());
                InitPanel(panel, cas);
                LogOverlays(*panel.get());
                // Each button runs its handler.
                panel.On<0, 175, 0>([](const uint32_t *) { return Log("RefreshItems"), 0u; });
                SetProperty(panel, "kOverlayGridNumPerPage", "2");
                AddNames(panel->mItemNames, 9);
                panel->mItemCount = 9;
                panel->mItemsPerStep = 2;
                for (uint32_t button : {nTSUICAS::kNextItemsButton, nTSUICAS::kNextItemsButton, nTSUICAS::kPreviousItemsButton, 0x4010u}) {
                    Press(panel, button);
                    LogPanel(*panel.get());
                }
            });
        }
}
DIFF_TEST(cTSUICASComponentOverlays_Strength, 0x5fb757)
{
    // GetStrength is 0x5fa79b; the slider's message goes through DoMessage, 0x5fa6e6.
    for (int i = 0; i < 4; ++i)
        CompareOverlays(ctx, "strength " + N(i), i == 3 ? "strength.SetValue(100,false)" : "set 0", [&](OverlaysSubject &panel, CasWorld &cas, OverlaysWorld &own) {
            PlacePanel(panel, cas);
            panel->mFlags |= 0x4000;
            if (i & 1) panel.CallFace<void>(kOwnFace, 7, &own.target);
            if (!(i & 2)) cas.world.root.children = {&cas.grid};
            for (int32_t value : {100, -5, 0, 255, 256, 1000}) {
                for (uint32_t shown : {0u, 1u}) Log("set " + N(panel.CallFace<bool>(kOwnFace, 5, value, shown)));
                Log("strength " + N(panel.CallFace<int32_t>(kOwnFace, 6)));
                Send(panel, Component::kScrollbarMoved, 0, Overlays::kStrengthSlider, static_cast<uint32_t>(value));
            }
            Send(panel, WindowMessage::kCommand, 0, Overlays::kStrengthSlider, 3);
            Send(panel, WindowMessage::kCommand, 0x99, 0x1234, 3);
        });
}

// ---- the panel at work -----------------------------------------------------------------------------------------------

namespace {

// A panel in use, from a seed: the overlays there are, its settings, and what is done to it.
struct Session {
    std::mt19937 rng;
    explicit Session(uint32_t seed) : rng(seed * 7919u + 37u) {}
    uint32_t Below(uint32_t limit) { return rng() % limit; }
    bool Coin() { return Below(2) != 0; }
    template <class T> T OneOf(std::initializer_list<T> values) { return values.begin()[Below(static_cast<uint32_t>(values.size()))]; }

    bool isJewelry = false;

    void SetUpWorld(CasWorld &cas, OverlaysWorld &own)
    {
        difftest::NotCounted quiet;
        PanelWorld &world = cas.world;
        world.partKind = OneOf({2u, 3u, 7u, 4u}), world.partSubKind = Below(2);
        world.ageIndex = Below(3) ? 0 : 1 + Below(3);
        world.showsHidden = Coin();
        const uint32_t count = Below(9);
        for (uint32_t i = 0; i < count; ++i) {
            const bool ofJewelry = isJewelry && Below(5) != 0;
            const Overlay::Kind kind = Below(12) == 0 ? Overlay::kNeither : ofJewelry || Below(4) == 0 ? Overlay::kMesh : Overlay::kTexture;
            auto &entry = cas.Add<Overlay>(FamilyKey(Below(5)), kind);
            entry.subtype = ofJewelry ? 8 : OneOf({1u, 2u, 3u, 3u, 8u});
            entry.layer = isJewelry ? OneOf({0x31u, 0x32u, 0x33u, 0x40u, 0x41u}) : 1 + Below(3);
            entry.base.product = Coin() ? 0 : 1 + Below(9);
            entry.base.parts = OneOf({0u, 1u, 2u, 4u, 8u});
            entry.hasFragment = Below(6) != 0;
            if (Coin()) cas.rewarded.insert(i);
            if (Coin()) cas.imaged.insert(i);
            if (Below(4) == 0) own.refused.insert(i);
        }
        if (Below(5) == 0) cas.world.cells.Set(0x10faf90, nullptr);
        if (Coin()) cas.body.hairTone = Key{};
        cas.allowedParts = Below(8);
        cas.everyCategory = Below(3) == 0;
        cas.scriptsLoad = Below(12) != 0;
        for (uint32_t i = 0; i < 5; ++i)
            if (Below(3) == 0) cas.body.applied.insert(FamilyName(i));
        for (const auto &entry : cas.entries)
            if (Below(3) == 0) cas.worn[Below(3)][static_cast<Overlay &>(*entry).layer] = entry->base.key;
    }
    void SetUp(OverlaysSubject &panel, CasWorld &cas, OverlaysWorld &own)
    {
        isJewelry = Coin();
        SetUpWorld(cas, own);
        SetProperty(panel, "kOverlaySubType", isJewelry ? OneOf({"8", "8;1", "3;8"}) : OneOf({"1", "3", "1;2;3", "2;3"}));
        if (Below(3) == 0) SetProperty(panel, "kOverlayBinIndex", isJewelry ? "50;51;64;65" : "1;3");
        if (Coin()) SetProperty(panel, "kJewelryBinFilePrimary", "jewels");
        if (Below(3)) SetProperty(panel, "kUseRemoveOverlaysButton", "true");
        if (Coin()) SetProperty(panel, "kOverlayHasDisabledStates", "true");
        if (Coin()) SetProperty(panel, "kOverlayThumbnailScriptId", "0xabc123");
        if (Coin()) SetProperty(panel, "kCASThumbnailSaveAndRestoreBPS", Coin() ? "true" : "false");
        SetProperty(panel, "kOverlayGridNumPerPage", N(static_cast<int32_t>(1 + Below(5))));
        SetProperty(panel, "kOverlayGridNumColumns", N(static_cast<int32_t>(1 + Below(3))));
        InitPanel(panel, cas);
        panel->mFlags |= 0x4000; // activated: it takes messages
        if (Below(3) == 0) panel.CallFace<void>(kOwnFace, 7, &own.target);
        if (Below(4) == 0) panel.CallFace<void>(kOwnFace, 10, &own.household);
        panel->mCategory = Below(3);
    }
    uint32_t Item(OverlaysSubject &panel) // on the page, or none
    {
        difftest::NotCounted quiet;
        std::set<uint32_t> ids;
        for (const auto &item : panel->mItemWindows) ids.insert(item.first);
        return ids.empty() ? 0x20000009 : *std::next(ids.begin(), Below(static_cast<uint32_t>(ids.size())));
    }
    void Step(OverlaysSubject &panel, CasWorld &cas, OverlaysWorld &own)
    {
        const uint32_t action = Below(18);
        if (action == 0) {
            if (Below(3) == 0) {
                difftest::NotCounted quiet;
                panel->mItemsChanged = true;
                cas.world.partSubKind = Below(2);
                own.refused.clear();
                for (uint32_t i = 0; i < 9; ++i)
                    if (Coin()) own.refused.insert(i);
            }
            Log("open " + N(panel.CallFace<bool>(kFace, 6)));
        } else if (action == 1 && Below(3) == 0) {
            Log("close " + N(panel.CallFace<bool>(kFace, 7)));
        } else if (action == 2) {
            const uint32_t event = OneOf({1u, 1u, 0x800u, 2u, 4u, 8u, 0x10u, 0x809u});
            Log("notify " + X(event));
            panel.CallFace<void>(kFace, 8, event);
        } else if (action == 3) {
            Press(panel, Coin() ? nTSUICAS::kNextItemsButton : nTSUICAS::kPreviousItemsButton);
        } else if (action < 11) {
            // A click turns the button before the panel hears of it.
            // Also one of a page before, whose item is gone.
            const uint32_t item = Below(5) ? Item(panel) : Overlays::kFirstItemButton | Below(9);
            if (Obj *const frame = cas.grid.window.Find(item, false)) {
                auto &button = *static_cast<TabButton *>(frame->win->children[0]);
                const auto name = static_cast<const cRZString *>(reinterpret_cast<void *>(CallSlot<uint32_t>(frame->win, 89)));
                button.isOn = !*name->ToChar() ? true : Below(6) ? !button.isOn : button.isOn;
            }
            Send(panel, WindowMessage::kCommand, cTSUIWinHandler::kButtonClicked, item);
            LogOverlays(*panel.get());
            Log("update " + N(panel.CallFace<bool>(kFace, 5, 77u)));
        } else if (action == 11 || action == 12) {
            const uint32_t category = Below(3);
            Log("category " + N(static_cast<int32_t>(category)));
            if (panel->mGrid) panel.CallFace<void>(kOwnFace, 12, category);
        } else if (action == 13) {
            const Key family = Below(4) ? FamilyKey(Below(5)) : Key{};
            Log("choose " + KeyText(family));
            panel.CallFace<void>(kOwnFace, 8, &family);
        } else if (action == 14 || action == 15) {
            Key key = MakeKey(9, 9, 9, 9);
            const bool found = panel.CallFace<bool>(kFace, 13, &key);
            Log("selected " + N(found) + ": " + KeyText(key));
        } else if (action == 16) {
            panel.CallFace<void>(kOwnFace, 7, Below(3) ? nullptr : &own.target);
        } else {
            Log("update " + N(panel.CallFace<bool>(kFace, 5, 77u)));
        }
        LogOverlays(*panel.get());
    }
};

const char *const kSessionEvents[] = {
    "GetCosmetics(bin 'jewels'", "GetCosmetics(null", "household asked for", "take them off", "AddThumbnail(,", "ApplyGuidText(", ",0,0)",
    "ApplyPartGuid(", "SetEyeColor", "SetOverlayKey(0x0/0x0/0x0/0x0", "SetOverlayKey(0x8c93e35c", "find overlays:", "target told", "selected 1",
    "selected 0", "jewelry ", "button.SetOn", "button.SetOff", "disabledSign.SetFlag(0x1,1)", "removeSign.SetFlag(0x1,1)", "picture ",
    ",true)", "noneFound.SetFlag(0x1,1)", "noItems.SetFlag(0x1,1)", "items.SetFlag(0x2,1)", "context", "SetKeepBody",
};

} // namespace

DIFF_TEST(cTSUICASComponentOverlays_InUse, 0x5f982c)
{
    // Open, Close (0x5fa6d0), Update (0x5fb453), NotifyPanels (0x5fbfc0), GetSelectedKey (0x5fa828), Shutdown (0x5fbb0b),
    // SetChosenFamily (0x5fb801), SetCategory (0x5fb81e) and what they run: ClickItem 0x5fa9e4, UpdateToggles 0x5fbd04,
    // UpdateJewelryToggles 0x5fbb53, ForgetJewelry 0x5fb4fa, HasSubtype 0x5fb41b, the handlers 0x5fa9ae and 0x5fa99a.
    std::map<std::string, uint64_t> counts;
    for (uint32_t seed : fuzz::Seeds(400)) {
        CompareOverlays(ctx, "in use " + N(static_cast<int32_t>(seed)), "init 1", [&](OverlaysSubject &panel, CasWorld &cas, OverlaysWorld &own) {
            Session session(seed);
            session.SetUp(panel, cas, own);
            Log("open " + N(panel.CallFace<bool>(kFace, 6)));
            LogOverlays(*panel.get());
            UpdateWithInnerPanel(panel, cas);
            for (int i = 0; i < 24; ++i) session.Step(panel, cas, own);
        });
        for (const char *event : kSessionEvents)
            for (const std::string &line : gLog) counts[event] += line.find(event) != std::string::npos;
    }
    for (const char *event : kSessionEvents) fuzz::RequireOccurred(ctx, event, counts[event], 5);
}
DIFF_TEST(cTSUICASComponentOverlays_OpenWithoutGrid, 0x5f982c)
{
    CompareOverlays(ctx, "without a grid", "open 0", [](OverlaysSubject &panel, CasWorld &cas, OverlaysWorld &) {
        PlacePanel(panel, cas);
        panel->mSimEditor = cas.world.editor.As<cITSUISimEditor>();
        panel->mIsClicked = true;
        panel->mClickedItem = 5;
        Log("open " + N(panel.CallFace<bool>(kFace, 6)));
        LogOverlays(*panel.get());
    });
}
