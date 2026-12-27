// Differential tests for Create-a-Sim's panel of changes to a face or a body (src/ui/cTSUICASComponentModifiers.h).
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them, as in tests/ui_ts_uicas_panels_a_archetypes.cpp.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x5f7147 leaves the words Init and Open set as the memory had them (its last store is 0x5f7208); ours clears them.
//     The subjects are built in cleared memory.
//   - 0x5f88e7 (OnSliderMoved) goes through the end of the map for a slider without an item (0x5f8956), and 0x5f8be3
//     (Update) reads it for a visible one (0x5f8c4e); not run.
//   - 0x5f85c8 (OnStepButton) is only given to buttons that step one way or the other; with another id it
//     takes the id for the step (0x5f861d); not run.
//   - 0x5f805f (MakeThumbnail) reads through a null window when the script has none (0x5f80e9), and through
//     a null slider and null buttons (0x5f82b6 and after); not run.
//   - 0x5f7314 (Open) reads through a null grid (0x5f7794) and a null editor (0x5f77a1); not run without them.
//
// The bodies without a test of their own: the deleting destructor 0x5f72f2 (Lifetime) and ItemWindows::Add 0x5f7fd2 (every
// Open).
#include "ui_ts_uicas_panels_a_fx.h"
#include "vt_pairs.h"

#include "ui/cTSUICASComponentModifiers.h"

using namespace panelsafx;
using Modifiers = nTSUICAS::cTSUICASComponentModifiers;
using ModifiersSubject = TestSubject<Modifiers>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentModifiers+0", Modifiers::kOriginalVTable, &Modifiers::OwnVTable},
    {"cTSUICASComponentModifiers+248", Modifiers::kOriginalHandlerVTable, &Modifiers::OwnHandlerVTable},
    {"cTSUICASComponentModifiers+360", Modifiers::kOriginalComponentVTable, &Modifiers::OwnComponentVTable},
    {"cTSUICASComponentModifiers+364", Modifiers::kOriginalFilterVTable, &Modifiers::OwnFilterVTable},
    {"cTSUICASComponentModifiers+656", Modifiers::kOriginalModifiersVTable, &Modifiers::OwnModifiersVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kOwnFace = 0x290;
constexpr uint32_t kSliderChanged = static_cast<uint32_t>(cTSUIWinHandler::kSliderChanged),
                   kSliderReleased = static_cast<uint32_t>(cTSUIWinHandler::kSliderReleased);

void *__fastcall Make(void *memory, void *) { return ::new (memory) Modifiers; }
void __fastcall End(Modifiers *panel, void *) { panel->Modifiers::~Modifiers(); }

void LogSide(const char *what, const Modifiers::SideItems &side)
{
    std::map<uint32_t, std::string> lines;
    for (const auto &[index, items] : side)
        for (const CASItem &item : items) lines[index] += " " + NameOf(U(item.refs[CASItem::kRefModifier].Get()));
    for (const auto &line : lines) Log(std::string("  ") + what + " " + N(static_cast<int32_t>(line.first)) + line.second);
}
void LogModifiers(Modifiers &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    std::string groups;
    for (uint32_t group : panel.mGroups) groups += " " + X(group);
    Log("  selected " + X(panel.mSelectedItem) + ", weights " + F(panel.mMinimumWeight) + " " + F(panel.mMaximumWeight) + ", slider " +
        Position(panel.mSliderPosition) + ", applying " + N(panel.mIsApplying) + ", moved " + N(panel.mHasMoved) + ", let go " +
        N(panel.mIsLetGo) + ", reversed " + N(panel.mIsReversed) + ", grid " + NameOf(U(panel.mGrid.Get())) + ", slider " +
        NameOf(U(panel.mSlider.Get())) + ", bin " + NameOf(U(panel.mBin.Get())) + ", groups" + groups);
    LogSide("positive", panel.mPositiveItems);
    LogSide("negative", panel.mNegativeItems);
    LogWindows(panel.mItemWindows);
}

} // namespace

template <> void panelsafx::LogState(Modifiers &panel) { LogModifiers(panel); }

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Modifiers>()
{
    static const PanelClass facts{0x5f7147,
                                  0x5f721a,
                                  {{0, Modifiers::kOriginalVTable, &Modifiers::OwnVTable, 183},
                                   {0xf8, Modifiers::kOriginalHandlerVTable, &Modifiers::OwnHandlerVTable, 5},
                                   {0x168, Modifiers::kOriginalComponentVTable, &Modifiers::OwnComponentVTable, 22},
                                   {0x16c, Modifiers::kOriginalFilterVTable, &Modifiers::OwnFilterVTable, 4},
                                   {0x290, Modifiers::kOriginalModifiersVTable, &Modifiers::OwnModifiersVTable, 6}}};
    gOwnBodies.insert({{0x5f7147, &Make}, {0x5f721a, &End}});
    return facts;
}
} // namespace uipanelfx

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentModifiers_Create, 0x5f857f)
{
    CheckFactory<Modifiers>(ctx, 0x5f857f, &LogModifiers, [](Modifiers &panel) {
        panel.mSelectedItem = 0; // 0x5f7147 leaves these
        panel.mMinimumWeight = panel.mMaximumWeight = 0.0f;
        panel.mSliderPosition = {};
        panel.mIsApplying = panel.mHasMoved = panel.mIsLetGo = false;
    });
}
DIFF_TEST(cTSUICASComponentModifiers_Lifetime, 0x5f7147)
{
    CheckLifetime<Modifiers>(ctx, nTSUICAS::cITSUICASComponentModifiers::kIid, 5);
}

// ---- setting up ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentModifiers_SetGroupsAndBin, 0x5f8e4b)
{
    // SetBin is 0x5f8e0a.
    ComparePanel<Modifiers>(ctx, "groups and bin", "bin bin 'bin', groups 0x3 0x7", [](ModifiersSubject &panel, CasWorld &cas) {
        PlacePanel(panel, cas);
        panel->mCASSystem = cas.world.casSystem.As<nTSCASCore::cITSCASSystem>();
        for (const auto &groups : {std::initializer_list<uint32_t>{}, {7, 3, 7}, {0xffffffff}, {}}) {
            for (const char *bin : {"bin", static_cast<const char *>(nullptr), "nowhere", "bin", "pack"}) {
                const std::list<uint32_t> list(groups);
                panel->mItemsChanged = false;
                panel.CallFace<void>(kOwnFace, 3, &list);
                panel.CallFace<void>(kOwnFace, 4, bin);
                LogModifiers(*panel.get());
            }
        }
        // GetComponent (0x5f2c13, folded with the same slot of the other panels).
        Log("component at " + X(U(panel.CallFace<void *>(kOwnFace, 5)) - U(panel.get())));
    });
}
DIFF_TEST(cTSUICASComponentModifiers_Init, 0x5f8a19)
{
    for (int i = 0; i < 32; ++i)
        ComparePanel<Modifiers>(ctx, "init " + N(i), "init 1", [&](ModifiersSubject &panel, CasWorld &cas) {
            if (i & 1) SetProperty(panel, "kCAFModifiersValidGroup", "12");
            if (i & 2) SetProperty(panel, "kCAFModifierBinName", "bin");
            if (i & 12) SetProperty(panel, "kCAFModifiersReversed", (i & 12) == 4 ? "true" : (i & 12) == 8 ? "false" : "1");
            if (i & 16) cas.world.root.children = {&cas.pager};
            // What was left from before.
            panel->mSelectedItem = 5;
            panel->mMinimumWeight = panel->mMaximumWeight = 9.0f;
            panel->mSliderPosition.mMinimum = panel->mSliderPosition.mMaximum = 10;
            panel->mIsApplying = panel->mHasMoved = panel->mIsReversed = true;
            InitPanel(panel, cas);
            LogModifiers(*panel.get());
            // Each button runs its handler.
            panel.On<0, 175, 0>([](const uint32_t *) { return Log("RefreshItems"), 0u; });
            SetProperty(panel, "kCAFModifiersGridNumPerPage", "2");
            AddNames(panel->mItemNames, 9);
            panel->mItemCount = 9;
            panel->mItemsPerStep = 2;
            for (uint32_t button : {nTSUICAS::kNextItemsButton, nTSUICAS::kNextItemsButton, nTSUICAS::kPreviousItemsButton, 0x4010u}) {
                Press(panel, button);
                LogPanel(*panel.get());
            }
        });
}

// ---- the panel at work -----------------------------------------------------------------------------------------------

namespace {

// A panel in use, from a seed: the modifiers there are, its settings, and what is done to it.
struct Session {
    std::mt19937 rng;
    explicit Session(uint32_t seed) : rng(seed * 7919u + 31u) {}
    uint32_t Below(uint32_t limit) { return rng() % limit; }
    bool Coin() { return Below(2) != 0; }
    template <class T> T OneOf(std::initializer_list<T> values) { return values.begin()[Below(static_cast<uint32_t>(values.size()))]; }

    void SetUpWorld(CasWorld &cas)
    {
        difftest::NotCounted quiet;
        PanelWorld &world = cas.world;
        world.partKind = OneOf({2u, 3u, 7u, 4u}), world.partSubKind = Below(2);
        world.ageIndex = Below(3) ? 0 : 1 + Below(3);
        world.showsHidden = Coin();
        const uint32_t count = Below(10);
        for (uint32_t i = 0; i < count; ++i) {
            auto &entry = cas.Add<Modifier>(FamilyKey(Below(5)));
            entry.group = 1 + Below(3);
            entry.range = OneOf({0u, 1u, 1u, 2u, 2u, 3u, 7u, 4u});
            entry.positiveLimit = OneOf({1.0f, 1.5f, 0.75f, 2.0f});
            entry.negativeLimit = OneOf({-1.0f, -1.5f, -0.25f, -3.0f});
            entry.images[0] = Coin() ? 0x700 + i : 0, entry.images[1] = Coin() ? 0x800 + i : 0;
            entry.base.parts = OneOf({0u, 1u, 2u, 4u, 8u});
            entry.isMissing = Below(10) == 0;
            entry.hasFragment = Below(6) != 0;
        }
        cas.allowedParts = Below(8);
        cas.scriptsLoad = Below(12) != 0;
        for (uint32_t i = 0; i < 5; ++i)
            if (Coin()) cas.body.weights[FamilyName(i)] = OneOf({1.0f, -1.0f, 0.5f, -0.33f, 0.01f, 5.0f, -5.0f});
    }
    void SetUp(ModifiersSubject &panel, CasWorld &cas)
    {
        SetUpWorld(cas);
        if (Below(3) == 0) SetProperty(panel, "kCAFModifiersValidGroup", N(static_cast<int32_t>(1 + Below(3))));
        if (Coin()) SetProperty(panel, "kCAFModifiersReversed", Coin() ? "true" : "false");
        if (Coin()) SetProperty(panel, "kCAFModifierBinName", "bin");
        if (Coin()) SetProperty(panel, "kModifierThumbnailScript", "0xabc123");
        SetProperty(panel, "kCAFModifiersGridNumPerPage", N(static_cast<int32_t>(1 + Below(4))));
        SetProperty(panel, "kCAFModifiersGridNumColumns", N(static_cast<int32_t>(1 + Below(3))));
        InitPanel(panel, cas);
        panel->mFlags |= 0x4000; // activated: it takes messages
        if (Below(3) == 0) {
            const std::list<uint32_t> groups = {1, 1 + Below(3)};
            panel.CallFace<void>(kOwnFace, 3, &groups);
        }
        if (Below(4))
            cas.tell = [&panel](uint32_t event) {
                panel.CallFace<void>(kFace, 8, event);
                Update(panel); // while a change is made
            };
    }
    uint32_t Item(ModifiersSubject &panel) // on the page, or none
    {
        difftest::NotCounted quiet;
        std::set<uint32_t> ids;
        for (const auto &item : panel->mItemWindows) ids.insert(item.first);
        return ids.empty() ? 0 : *std::next(ids.begin(), Below(static_cast<uint32_t>(ids.size())));
    }
    static void Update(ModifiersSubject &panel) { Log("update " + N(panel.CallFace<bool>(kFace, 5, 77u))); }
    void Step(ModifiersSubject &panel, CasWorld &cas)
    {
        const uint32_t action = Below(12);
        const uint32_t item = Item(panel);
        if (action < 4 && panel->mSlider) {
            panel->mFlags |= 1;
            Update(panel); // the slider's item is still there
        }
        if (action == 0) {
            Log("open " + N(panel.CallFace<bool>(kFace, 6)));
        } else if (action == 1 && Below(3) == 0) {
            Log("close " + N(panel.CallFace<bool>(kFace, 7)));
        } else if (action == 2) {
            const uint32_t event = OneOf({1u, 1u, 2u, 4u, 8u, 0x801u});
            Log("notify " + X(event));
            cas.world.partSubKind = Below(2);
            panel.CallFace<void>(kFace, 8, event);
        } else if (action == 3) {
            Press(panel, Coin() ? nTSUICAS::kNextItemsButton : nTSUICAS::kPreviousItemsButton);
        } else if (action == 4 || action == 5) {
            // Also a button of a page before, whose item is gone.
            const uint32_t pressed = Below(3) ? item : Modifiers::kFirstItemWindow | Below(6);
            if (pressed != item && panel->mSlider) {
                panel->mFlags |= 1;
                Update(panel); // the original reads through the map's end for a visible slider without an item
            }
            Press(panel, pressed | (Coin() ? Modifiers::kLessButton : Modifiers::kMoreButton));
            if (item != 0 && Coin()) Send(panel, WindowMessage::kCommand, kSliderChanged, item | Modifiers::kItemSlider);
        } else if ((action == 6 || action == 7) && item != 0) {
            const uint32_t id = item | Modifiers::kItemSlider;
            if (Obj *const found = cas.world.root.Find(id, true)) {
                auto &slider = *static_cast<Slider *>(found);
                slider.value = Coin() ? static_cast<int32_t>(Below(201)) - 100 : static_cast<int32_t>(Below(23)) - 11;
                slider.window.flags = Below(5) ? 1 : 0; // a hidden one is not put on zero
            }
            Send(panel, WindowMessage::kCommand, kSliderChanged, id);
        } else if (action == 8) {
            Send(panel, WindowMessage::kCommand, kSliderReleased, item | Modifiers::kItemSlider);
        } else if (action == 9) {
            // Nothing of the panel's: a slider it does not have, another command, another message.
            Send(panel, WindowMessage::kCommand, kSliderChanged, 0x12345);
            Send(panel, WindowMessage::kCommand, 0x99, item);
            Send(panel, 0x77, kSliderReleased, item | Modifiers::kItemSlider);
        } else if (action == 10 && Below(4) == 0) {
            panel->mFlags ^= Coin() ? 1 : 0x4000;
        } else {
            Update(panel);
        }
        LogModifiers(*panel.get());
    }
};

const char *const kSessionEvents[] = {
    "GetModifiers(bin 'bin'", "GetModifiers(null", "AddNamedWeight", "RecordUndoStep", "winMgr.SetFocus", "SetImageResource(", "slider.SetValue(0)",
    "Reversed in UI", "Positive Entry Missing", "Negative Entry Missing", "---Whole Range", "---Positive Range", "---Negative Range",
    ".SetFlag(0x2,0)", "LoadUIScript(0xabc123", "positive ", "negative ",
};

} // namespace

DIFF_TEST(cTSUICASComponentModifiers_InUse, 0x5f7314)
{
    // Open, Close (0x5f84d4), Update (0x5f8be3), NotifyPanels (0x5f8ef7), DoMessage (0x5f84f5), Shutdown (0x5f8e99) and what
    // they run: ChangeWeight 0x5f87b1, MakeThumbnail 0x5f805f, the handlers 0x5f876e, 0x5f85c8 and 0x5f88e7.
    std::map<std::string, uint64_t> counts;
    for (uint32_t seed : fuzz::Seeds(260)) {
        ComparePanel<Modifiers>(ctx, "in use " + N(static_cast<int32_t>(seed)), "init 1", [&](ModifiersSubject &panel, CasWorld &cas) {
            Session session(seed);
            session.SetUp(panel, cas);
            Log("open " + N(panel.CallFace<bool>(kFace, 6)));
            LogModifiers(*panel.get());
            UpdateWithInnerPanel(panel, cas);
            for (int i = 0; i < 24; ++i) session.Step(panel, cas);
        });
        for (const char *event : kSessionEvents)
            for (const std::string &line : gLog) counts[event] += line.find(event) != std::string::npos;
    }
    for (const char *event : kSessionEvents) fuzz::RequireOccurred(ctx, event, counts[event], 5);
}
DIFF_TEST(cTSUICASComponentModifiers_WithoutParts, 0x5f8be3)
{
    // What the original looks out for: an item that is gone when its slider is read, or only its window (ChangeWeight,
    // 0x5f87b1), and one whose positive side has no modifier any more (MakeThumbnail, 0x5f805f), which gets the limits no
    // modifier gives.
    enum Missing { kItem, kWindow, kModifier };
    for (const Missing missing : {kItem, kWindow, kModifier})
        ComparePanel<Modifiers>(ctx, "without parts", missing == kItem ? "selected 0x88000005" : missing == kWindow ? "window 0x88000000 null" : "weights -1.5 1.5",
                                [&](ModifiersSubject &panel, CasWorld &cas) {
            cas.Add<Modifier>(FamilyKey(0)).range = 1;
            auto &negative = cas.Add<Modifier>(FamilyKey(0));
            negative.range = 2;
            negative.negativeLimit = -0.25f, negative.positiveLimit = 0.75f;
            SetProperty(panel, "kCAFModifiersGridNumPerPage", "3");
            SetProperty(panel, "kCAFModifiersGridNumColumns", "2");
            InitPanel(panel, cas);
            panel->mFlags |= 0x4000;
            panel.CallFace<bool>(kFace, 6);
            LogModifiers(*panel.get());
            if (missing != kModifier) {
                const uint32_t id = Modifiers::kFirstItemWindow | Modifiers::kItemSlider;
                static_cast<Slider *>(cas.world.root.Find(id, true))->value = 60;
                Send(panel, WindowMessage::kCommand, kSliderChanged, id);
                if (missing == kWindow)
                    panel->mItemWindows.begin()->second.mWindow = nullptr;
                else
                    panel->mSelectedItem = Modifiers::kFirstItemWindow | 5; // as a button of a page before leaves it
                panel.CallFace<bool>(kFace, 5, 77u);
            } else {
                panel->mPositiveItems.begin()->second.front().refs[CASItem::kRefModifier].Assign(nullptr);
                panel.CallFace<bool>(kFace, 6);
            }
            LogModifiers(*panel.get());
        });
}
DIFF_TEST(cTSUICASComponentModifiers_StepButtonFindsOwnSlider, 0x5f85c8)
{
    // The button moves the slider that is a child of the item's window itself (slot 38, 0x5f8664), not one with the same id
    // further down, whether the item has a slider of its own or not.
    for (const bool hasOwn : {true, false})
        for (const uint32_t button : {Modifiers::kLessButton, Modifiers::kMoreButton})
            ComparePanel<Modifiers>(ctx, "own slider", hasOwn ? "slider.SetValue(" : "selected 0x88000000", [&](ModifiersSubject &panel, CasWorld &cas) {
                cas.Add<Modifier>(FamilyKey(0));
                SetProperty(panel, "kCAFModifiersGridNumPerPage", "1");
                SetProperty(panel, "kCAFModifiersGridNumColumns", "1");
                InitPanel(panel, cas);
                panel.CallFace<bool>(kFace, 6);
                const uint32_t id = Modifiers::kFirstItemWindow | Modifiers::kItemSlider;
                std::unique_ptr<Plain> below;
                std::unique_ptr<Slider> other;
                {
                    difftest::NotCounted quiet;
                    below = std::make_unique<Plain>("below", 0x7e58);
                    other = std::make_unique<Slider>("otherSlider", id);
                    below->children = {other.get()};
                    auto &children = cas.world.root.Find(Modifiers::kFirstItemWindow, true)->win->children;
                    if (!hasOwn) std::erase_if(children, [&](const Obj *child) { return child->win->id == id; });
                    children.insert(children.begin(), below.get());
                }
                Press(panel, Modifiers::kFirstItemWindow | button);
                LogModifiers(*panel.get());
                {
                    difftest::NotCounted quiet;
                    std::erase(cas.world.root.Find(Modifiers::kFirstItemWindow, true)->win->children, below.get());
                    other.reset();
                    below.reset();
                }
            });
}
DIFF_TEST(cTSUICASComponentModifiers_Destructor, 0x5f721a)
{
    // The panel goes with everything it holds.
    const svcfx::AllocatorScope allocator; // what the world holds of it goes last
    const ComStand stand;
    std::unique_ptr<CasWorld> cas;
    Compare<Modifiers>(ctx, "destructor", "positive 0 entry0", [&](ModifiersSubject &panel, PanelWorld &world) {
        {
            difftest::NotCounted quiet;
            cas = std::make_unique<CasWorld>(world);
        }
        gCasWorld = cas.get();
        cas->Add<Modifier>(FamilyKey(0));
        cas->Add<Modifier>(FamilyKey(1)).range = 2;
        PlacePanel(panel, *cas);
        SetProperty(panel, "kCAFModifierBinName", "bin");
        SetProperty(panel, "kCAFModifiersGridNumPerPage", "3");
        SetProperty(panel, "kCAFModifiersGridNumColumns", "2");
        panel.CallFace<bool>(kFace, 3, &world.editor);
        panel.CallFace<bool>(kFace, 6);
        const std::list<uint32_t> groups = {1, 2};
        panel.CallFace<void>(kOwnFace, 3, &groups);
        LogModifiers(*panel.get());
        panel.Run<void>(0x745f39, &panel->mTabs);
    });
}
