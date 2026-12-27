// Differential tests for Create-a-Sim's panel of ready-made faces (src/ui/cTSUICASComponentArchetypes.h) and for what the
// panels that change faces and bodies share (src/ui/CASPanelParts.h).
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them (tests/ui_ts_uicas_component_fx.h). The panel has no rows of its own but the factory's and
// QueryInterface's: its third route runs the original's slots over ours, which no object in the game does; it holds the
// layout together. The private members run as the game runs them: from the slots, the messages and the buttons' handlers.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x5f42ef leaves the words Init sets as the memory had them (its last store, 0x5f43cf, is past them); ours clears
//     them. The subjects are built in cleared memory.
//   - 0x5f604e (OnSliderMoved) reads the window of the map's end for a slider without an item (0x5f60c3); not run.
//   - 0x5f465a (Open) reads through a null grid (0x5f4a67) and a null editor (0x5f4b96); not run without them.
//
// The bodies without a test of their own: the deleting destructor 0x5f4638 (Lifetime) and ItemWindows::Add 0x5f4f9a (every
// Open).
#include "ui_ts_uicas_panels_a_fx.h"
#include "vt_pairs.h"

#include "ui/cTSUICASComponentArchetypes.h"

using namespace panelsafx;
using Archetypes = nTSUICAS::cTSUICASComponentArchetypes;
using ArchetypesSubject = TestSubject<Archetypes>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentArchetypes+0", Archetypes::kOriginalVTable, &Archetypes::OwnVTable},
    {"cTSUICASComponentArchetypes+248", Archetypes::kOriginalHandlerVTable, &Archetypes::OwnHandlerVTable},
    {"cTSUICASComponentArchetypes+360", Archetypes::kOriginalComponentVTable, &Archetypes::OwnComponentVTable},
    {"cTSUICASComponentArchetypes+364", Archetypes::kOriginalFilterVTable, &Archetypes::OwnFilterVTable},
    {"cTSUICASComponentArchetypes+656", Archetypes::kOriginalArchetypesVTable, &Archetypes::OwnArchetypesVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kOwnFace = 0x290;

void *__fastcall Make(void *memory, void *) { return ::new (memory) Archetypes; }
void __fastcall End(Archetypes *panel, void *) { panel->Archetypes::~Archetypes(); }

void LogArchetypes(Archetypes &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    for (const auto &pending : panel.mPendingThumbnails) LogPending(pending);
    Log("  stage " + N(panel.mStage) + ", stepping " + N(panel.mIsStepping) + ", selected " + X(panel.mSelectedItem) + ", weights " +
        F(panel.mMinimumWeight) + " " + F(panel.mMaximumWeight) + ", slider " + Position(panel.mSliderPosition) + ", spring " +
        F(panel.mSpringOffset) + " " + N(static_cast<int32_t>(panel.mSpringTime)) + ", times " + N(static_cast<int32_t>(panel.mLastTime)) +
        " " + N(static_cast<int32_t>(panel.mElapsedTime)));
    Log("  grid " + NameOf(U(panel.mGrid.Get())) + ", slider " + NameOf(U(panel.mSlider.Get())) + ", bins " + NameOf(U(panel.mBin.Get())) +
        " " + NameOf(U(panel.mPackBin.Get())) + ", regions '" + panel.mRegionMask.ToChar() + "' '" + panel.mCameraRegion.ToChar() +
        "', shapes " + NameOf(U(panel.mOldShape.Get())) + " " + NameOf(U(panel.mNewShape.Get())) + " " +
        NameOf(U(panel.mSpringShape.Get())) + ", found " + N(static_cast<int32_t>(panel.mFound.size())));
    std::map<uint32_t, std::string> items;
    for (const auto &item : panel.mItems) items[item.first] = NameOf(U(item.second.refs[CASItem::kRefArchetype].Get()));
    for (const auto &item : items) Log("  item " + X(item.first) + " " + item.second);
    LogWindows(panel.mItemWindows);
}

} // namespace

template <> void panelsafx::LogState(Archetypes &panel) { LogArchetypes(panel); }

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Archetypes>()
{
    static const PanelClass facts{0x5f42ef,
                                  0x5f448e,
                                  {{0, Archetypes::kOriginalVTable, &Archetypes::OwnVTable, 183},
                                   {0xf8, Archetypes::kOriginalHandlerVTable, &Archetypes::OwnHandlerVTable, 5},
                                   {0x168, Archetypes::kOriginalComponentVTable, &Archetypes::OwnComponentVTable, 22},
                                   {0x16c, Archetypes::kOriginalFilterVTable, &Archetypes::OwnFilterVTable, 4},
                                   {0x290, Archetypes::kOriginalArchetypesVTable, &Archetypes::OwnArchetypesVTable, 7}}};
    gOwnBodies.insert({{0x5f42ef, &Make}, {0x5f448e, &End}});
    return facts;
}
} // namespace uipanelfx

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentArchetypes_Create, 0x5f561b)
{
    CheckFactory<Archetypes>(ctx, 0x5f561b, &LogArchetypes, [](Archetypes &panel) {
        panel.mStage = Archetypes::kIdle; // 0x5f42ef leaves these
        panel.mIsStepping = false;
        panel.mSelectedItem = panel.mSpringTime = panel.mLastTime = panel.mElapsedTime = 0;
        panel.mMinimumWeight = panel.mMaximumWeight = panel.mSpringOffset = 0.0f;
        panel.mSliderPosition = {};
    });
}
DIFF_TEST(cTSUICASComponentArchetypes_Lifetime, 0x5f42ef)
{
    CheckLifetime<Archetypes>(ctx, nTSUICAS::cITSUICASComponentArchetypes::kIid, 6);
}
DIFF_TEST(cTSUICASComponentArchetypes_Destructor, 0x5f448e)
{
    // The panel goes with everything it holds.
    const svcfx::AllocatorScope allocator; // what the world holds of it goes last
    const ComStand stand;
    std::unique_ptr<CasWorld> cas;
    Compare<Archetypes>(ctx, "destructor", "'brow'", [&](ArchetypesSubject &panel, PanelWorld &world) {
        {
            difftest::NotCounted quiet;
            cas = std::make_unique<CasWorld>(world);
        }
        gCasWorld = cas.get();
        cas->Add<Archetype>(FamilyKey(0));
        PlacePanel(panel, *cas);
        SetProperty(panel, "kCAFArchetypeRegionMask", "brow");
        SetProperty(panel, "kCAFArchetypeBinName", "bin");
        SetProperty(panel, "kCAFArchetypeBinNameEP6", "pack");
        SetProperty(panel, "kCAFArchetypesGridNumPerPage", "3");
        SetProperty(panel, "kCAFArchetypesGridNumColumns", "2");
        cas->SetOptions(0x400);
        panel.CallFace<bool>(kFace, 3, &world.editor);
        panel.CallFace<bool>(kFace, 6);
        LogArchetypes(*panel.get());
        panel.Run<void>(0x745f39, &panel->mTabs);
    });
}

// ---- setting up ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentArchetypes_SetUpFaces, 0x5f68ed)
{
    // SetCameraRegion is 0x5f68cd.
    ComparePanel<Archetypes>(ctx, "regions", "regions 'nose;jaw' 'eyes'", [](ArchetypesSubject &panel, CasWorld &) {
        for (const char *regions : {"nose;jaw", static_cast<const char *>(nullptr), "", "brow"})
            for (const char *region : {"eyes", static_cast<const char *>(nullptr), "", "face"}) {
                panel.CallFace<void>(kOwnFace, 3, regions);
                panel.CallFace<void>(kOwnFace, 5, region);
                LogArchetypes(*panel.get());
            }
        // GetComponent (0x5f2c13, folded with the same slot of the other panels).
        Log("component at " + X(U(panel.CallFace<void *>(kOwnFace, 6)) - U(panel.get())));
    });
}
DIFF_TEST(cTSUICASComponentArchetypes_SetBin, 0x5f6820)
{
    for (uint32_t options : {0u, 0x400u, 0x800u})
        for (const char *pack : {static_cast<const char *>(nullptr), "pack", "nowhere"})
            ComparePanel<Archetypes>(ctx, "bin", options == 0x400 && pack && !std::strcmp(pack, "pack") ? "bins bin 'bin' bin 'pack'" : "bins bin 'bin' null",
                                     [&](ArchetypesSubject &panel, CasWorld &cas) {
                                         PlacePanel(panel, cas);
                                         panel->mCASSystem = cas.world.casSystem.As<nTSCASCore::cITSCASSystem>();
                                         cas.SetOptions(options);
                                         if (pack) SetProperty(panel, "kCAFArchetypeBinNameEP6", pack);
                                         for (const char *name : {"bin", static_cast<const char *>(nullptr), "bin", "nowhere", "jewels"}) {
                                             panel.CallFace<void>(kOwnFace, 4, name);
                                             LogArchetypes(*panel.get());
                                         }
                                         if (!pack) return;
                                         // The pack's bin goes with its setting.
                                         panel->mProperties.mProperties.clear();
                                         panel.CallFace<void>(kOwnFace, 4, "bin");
                                         LogArchetypes(*panel.get());
                                     });
}
DIFF_TEST(cTSUICASComponentArchetypes_Init, 0x5f6186)
{
    for (int i = 0; i < 16; ++i)
        ComparePanel<Archetypes>(ctx, "init " + N(i), "init 1", [&](ArchetypesSubject &panel, CasWorld &cas) {
            if (i & 1) SetProperty(panel, "kCAFArchetypeRegionMask", "nose");
            if (i & 2) SetProperty(panel, "kCAFArchetypeCameraRegion", "face");
            if (i & 4) SetProperty(panel, "kCAFArchetypeBinName", "bin");
            if (i & 8) cas.world.root.children = {&cas.pager};
            // What was left from before.
            panel->mStage = Archetypes::kSpringing;
            panel->mIsStepping = true;
            panel->mSelectedItem = 5, panel->mLastTime = 6, panel->mElapsedTime = 7, panel->mSpringTime = 8;
            panel->mMinimumWeight = panel->mMaximumWeight = 9.0f;
            panel->mSliderPosition.mMinimum = panel->mSliderPosition.mMaximum = 10;
            InitPanel(panel, cas);
            LogArchetypes(*panel.get());
            // Each button runs its handler.
            panel.On<0, 175, 0>([](const uint32_t *) { return Log("RefreshItems"), 0u; });
            SetProperty(panel, "kCAFArchetypesGridNumPerPage", "2");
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

// A panel in use, from a seed: the faces its bins have, its settings, and what is done to it.
struct Session {
    std::mt19937 rng;
    explicit Session(uint32_t seed) : rng(seed * 7919u + 29u) {}
    uint32_t Below(uint32_t limit) { return rng() % limit; }
    bool Coin() { return Below(2) != 0; }

    static constexpr const char *kRegions[] = {"", "brow", "Eyes2", "nose;jaw", "mouth", "jaw", "tail", "ears", "face", "snoutX", "cranium", "chin"};
    void SetUpWorld(CasWorld &cas, const std::string &regions)
    {
        difftest::NotCounted quiet;
        PanelWorld &world = cas.world;
        constexpr uint32_t kKinds[] = {2, 3, 7, 4};
        world.partKind = kKinds[Below(4)], world.partSubKind = Below(2);
        world.ageIndex = Below(3) ? 0 : 1 + Below(3);
        world.showsHidden = Below(3) == 0;
        const uint32_t count = Below(9);
        for (uint32_t i = 0; i < count; ++i) {
            auto &entry = cas.Add<Archetype>(FamilyKey(Below(5)));
            entry.base.ages = Below(4) ? 0xff : 1u << Below(7);
            entry.base.genders = Below(4) ? 3 : 1u << Below(2);
            entry.base.species = Below(4) ? 0xf : 1u << Below(4);
            entry.isMissing = Below(10) == 0;
        }
        cas.SetOptions(Coin() ? 0x400 : 0);
        for (const char *bin : {"bin", "pack"})
            for (uint32_t i = 0; i < count; ++i)
                if (Coin()) cas.inBin[bin].push_back(i);
        if (Below(4) == 0) cas.missingControls.insert(std::initializer_list<uint32_t>{0, 3, 4, 6}.begin()[Below(4)]);
        cas.scriptsLoad = Below(12) != 0;
        cas.shownEditorWindow = Below(3) ? &cas.editorWindow : nullptr;
        if (Coin()) world.editor.faces[kIidWin] = &cas.editorWindow;
        cas.body.irregular = Coin() ? rng() | 1 : 0;
        cas.body.hasAllLevels = Coin();
        cas.body.levels = Coin() ? std::vector<int32_t>{0, 1} : std::vector<int32_t>{2, 0};
        cas.body.hasText = Below(4) != 0;
        const uint32_t begun = Below(3);
        cas.body.text = begun == 0 ? regions : begun == 1 ? regions + ";" : "other";
        for (uint32_t i = 0; i < 5; ++i)
            if (Coin()) cas.body.weights[FamilyName(i)] = std::initializer_list<float>{1.0f, 0.99f, 0.5f, 0.995f, 0.123f}.begin()[Below(5)];
    }
    void SetUp(ArchetypesSubject &panel, CasWorld &cas)
    {
        const char *const regions = kRegions[Below(12)];
        SetUpWorld(cas, regions);
        if (Below(5)) SetProperty(panel, "kCAFArchetypeRegionMask", regions);
        if (Coin()) SetProperty(panel, "kCAFArchetypeCameraRegion", kRegions[Below(12)]);
        if (Below(4)) SetProperty(panel, "kCAFArchetypeBinName", "bin");
        if (Coin()) SetProperty(panel, "kCAFArchetypeBinNameEP6", "pack");
        if (Coin()) SetProperty(panel, "kArchetypeThumbnailScript", "0xabc123");
        if (Coin()) SetProperty(panel, "kCASThumbnailSaveAndRestoreBPS", Coin() ? "true" : "false");
        SetProperty(panel, "kCAFArchetypesGridNumPerPage", N(static_cast<int32_t>(1 + Below(4))));
        SetProperty(panel, "kCAFArchetypesGridNumColumns", N(static_cast<int32_t>(1 + Below(3))));
        InitPanel(panel, cas);
        panel->mFlags |= 0x4000; // activated: it takes messages
        if (Below(4))
            cas.tell = [&panel](uint32_t event) {
                LogArchetypes(*panel.get()); // as it is when the others hear of the change
                panel.CallFace<void>(kFace, 8, event);
            };
        if (Coin()) panel->mThumbnailsPerUpdate = 1;
    }
    static void HoldControl(CasWorld &cas, bool held)
    {
        difftest::NotCounted quiet;
        cas.world.keysDown.clear();
        if (held) cas.world.keysDown.insert(cRZKeyboard::kControl);
    }
    // An item on the page, or none.
    uint32_t Item(ArchetypesSubject &panel)
    {
        difftest::NotCounted quiet;
        std::set<uint32_t> ids;
        for (const auto &item : panel->mItemWindows) ids.insert(item.first);
        return ids.empty() ? 0 : *std::next(ids.begin(), Below(static_cast<uint32_t>(ids.size())));
    }
    void Step(ArchetypesSubject &panel, CasWorld &cas)
    {
        const uint32_t action = Below(16);
        const uint32_t item = Item(panel);
        if (Below(6) == 0) panel->mMinimumWeight = 0.25f, panel->mMaximumWeight = 0.75f; // of an item touched before
        if (action == 0) {
            Log("open " + N(panel.CallFace<bool>(kFace, 6)));
        } else if (action == 1 && Below(3) == 0) {
            Log("close " + N(panel.CallFace<bool>(kFace, 7)));
        } else if (action == 2) {
            const uint32_t event = std::initializer_list<uint32_t>{1, 1, 2, 4, 8, 0x803, 0xffffffff}.begin()[Below(7)];
            Log("notify " + X(event));
            cas.world.partSubKind = Below(2);
            panel.CallFace<void>(kFace, 8, event);
        } else if (action == 3) {
            Press(panel, Coin() ? nTSUICAS::kNextItemsButton : nTSUICAS::kPreviousItemsButton);
        } else if (action == 4 || action == 5) {
            Send(panel, WindowMessage::kCommand, cTSUIWinHandler::kButtonClicked, item | Archetypes::kItemButton);
        } else if (action == 6) {
            Press(panel, item | Archetypes::kItemButton);
        } else if (action == 7) {
            if (Below(4) == 0) HoldControl(cas, true);
            Send(panel, WindowMessage::kCommand, Component::kThumbnailClicked, item | Archetypes::kItemButton);
            HoldControl(cas, false);
        } else if (action == 8 && item != 0) {
            const uint32_t id = item | Archetypes::kItemSlider;
            if (Obj *const found = cas.world.root.Find(id, true)) {
                auto &slider = *static_cast<Slider *>(found);
                slider.value = static_cast<int32_t>(Below(101));
                if (Below(4) == 0) slider.minimum = -20, slider.maximum = 150;
            }
            Send(panel, WindowMessage::kCommand, static_cast<uint32_t>(cTSUIWinHandler::kSliderChanged), id);
        } else if (action == 9) {
            // Nothing of the panel's: a slider it does not have, another command, another message.
            Send(panel, WindowMessage::kCommand, static_cast<uint32_t>(cTSUIWinHandler::kSliderChanged), 0x12345);
            Send(panel, WindowMessage::kCommand, 0x99, item);
            Send(panel, 0x77, static_cast<uint32_t>(cTSUIWinHandler::kSliderChanged), item | Archetypes::kItemSlider);
        } else if (action == 10 && Below(4) == 0) {
            panel->mFlags ^= 1;
        } else if (action == 11) { // time goes by
            for (int i = 0; i < 26; ++i) {
                cas.now += 31;
                panel.CallFace<bool>(kFace, 5, cas.now);
                Log("stage " + N(panel->mStage));
            }
        } else {
            cas.now += std::initializer_list<uint32_t>{0, 5, 16, 32, 33, 200}.begin()[Below(6)];
            Log("update " + N(panel.CallFace<bool>(kFace, 5, cas.now)));
        }
        LogArchetypes(*panel.get());
    }
};

const char *const kSessionEvents[] = {
    "GetArchetypes(bin 'pack'", "GetArchetypes(null", "stage 1", "stage 2", "stage 3", "stage 4", "stage 5",
    "RecordUndoStep", "SetPoints", "PushKind0()", "PushKind0(brow;)", "masks of", ".outline0x7.SetFlag", ".SetOn",
    ".SetOff", "SetKeepBody(true)", "SetKeepBody(false)", "LoadUIScript(0xabc123", "LoadUIScript(0xcb980e51", "PopEntry(0)",
};

} // namespace

DIFF_TEST(cTSUICASComponentArchetypes_InUse, 0x5f465a)
{
    // Open, Close (0x5f5580), Update (0x5f6794), NotifyPanels (0x5f6bee), DoMessage (0x5f55b0), Shutdown (0x5f690a) and what
    // they run: Step 0x5f57a8, ChangeWeight 0x5f5d7f, RecordOldShape 0x5f65bd, RecordNewShape 0x5f663a, OffsetSpringShape
    // 0x5f63e1, ShowSpringShape 0x5f6689, UpdateToggles 0x5f698e, MakeThumbnail 0x5f50cc, the handlers 0x5f5765, 0x5f5664
    // and 0x5f604e.
    std::map<std::string, uint64_t> counts;
    for (uint32_t seed : fuzz::Seeds(260)) {
        ComparePanel<Archetypes>(ctx, "in use " + N(static_cast<int32_t>(seed)), "init 1", [&](ArchetypesSubject &panel, CasWorld &cas) {
            Session session(seed);
            session.SetUp(panel, cas);
            Log("open " + N(panel.CallFace<bool>(kFace, 6)));
            LogArchetypes(*panel.get());
            UpdateWithInnerPanel(panel, cas);
            for (int i = 0; i < 24; ++i) session.Step(panel, cas);
        });
        for (const char *event : kSessionEvents)
            for (const std::string &line : gLog) counts[event] += line.find(event) != std::string::npos;
    }
    for (const char *event : kSessionEvents) fuzz::RequireOccurred(ctx, event, counts[event], 5);
}

namespace {
// A panel with three faces open; the first is what a scenario changes.
void OpenThree(ArchetypesSubject &panel, CasWorld &cas)
{
    for (uint32_t i = 0; i < 3; ++i) cas.Add<Archetype>(FamilyKey(i));
    SetProperty(panel, "kCAFArchetypeRegionMask", "nose");
    SetProperty(panel, "kCAFArchetypesGridNumPerPage", "3");
    SetProperty(panel, "kCAFArchetypesGridNumColumns", "2");
    cas.body.text = "nose";
    cas.world.ageIndex = 0;
    InitPanel(panel, cas);
    panel->mFlags |= 0x4000;
    panel.CallFace<bool>(kFace, 6);
}
} // namespace
DIFF_TEST(cTSUICASComponentArchetypes_Spring, 0x5f57a8)
{
    // A face given whole, and its spring to the end: every picture of it.
    for (uint32_t step : {0u, 16u, 32u, 40u})
        for (uint32_t kind : {3u, 7u})
            ComparePanel<Archetypes>(ctx, "spring " + N(static_cast<int32_t>(step)), "RestoreSnapshot(-1)", [&](ArchetypesSubject &panel, CasWorld &cas) {
                cas.world.partKind = kind;
                OpenThree(panel, cas);
                cas.tell = [&panel](uint32_t event) {
                    Log("told " + X(event) + " while " + N(panel->mIsStepping) + " in " + N(panel->mStage));
                    panel.CallFace<void>(kFace, 8, event);
                };
                Press(panel, Archetypes::kFirstItemWindow | Archetypes::kItemButton);
                for (int i = 0; i < 60; ++i) {
                    cas.now += step;
                    panel.CallFace<bool>(kFace, 5, cas.now);
                    LogArchetypes(*panel.get());
                }
            });
}
DIFF_TEST(cTSUICASComponentArchetypes_ClickWhileStepping, 0x5f5664)
{
    // A click that comes while the face changes is lost.
    for (bool whole : {false, true})
        ComparePanel<Archetypes>(ctx, "click while stepping", "clicked", [&](ArchetypesSubject &panel, CasWorld &cas) {
            OpenThree(panel, cas);
            cas.body.duringMorph = [&panel] {
                Log("clicked");
                Press(panel, Archetypes::kFirstItemWindow | Archetypes::kItemButton | 1);
                panel.CallFace<bool>(kFace, 5, 7u);
                LogArchetypes(*panel.get());
            };
            if (whole) {
                Press(panel, Archetypes::kFirstItemWindow | Archetypes::kItemButton);
            } else {
                Send(panel, WindowMessage::kCommand, Component::kThumbnailClicked,
                     Archetypes::kFirstItemWindow | Archetypes::kItemButton);
            }
            for (int i = 0; i < 2; ++i) panel.CallFace<bool>(kFace, 5, 7u);
            LogArchetypes(*panel.get());
            cas.body.duringMorph = nullptr;
        });
}
DIFF_TEST(cTSUICASComponentArchetypes_WithoutParts, 0x5f50cc)
{
    // What the original looks out for: an archetype no resource has, which gets a thumbnail without a picture; and an item
    // that is gone when its slider is read or its button's click is done, or only its window (0x5f57a8, 0x5f5d7f).
    enum Missing { kItem, kWindow };
    for (const Missing missing : {kItem, kWindow})
        for (const bool isButton : {false, true})
            ComparePanel<Archetypes>(ctx, "without parts", missing == kItem ? "0x77000005" : "window 0x77000001", [&](ArchetypesSubject &panel, CasWorld &cas) {
                OpenThree(panel, cas);
                cas.entries[1]->isUnreadable = true;
                panel->mItemsChanged = true;
                panel.CallFace<bool>(kFace, 6);
                LogArchetypes(*panel.get());
                const uint32_t id = Archetypes::kFirstItemWindow | (isButton ? Archetypes::kItemButton : Archetypes::kItemSlider);
                if (isButton) {
                    Press(panel, id);
                } else {
                    static_cast<Slider *>(cas.world.root.Find(id, true))->value = 60;
                    Send(panel, WindowMessage::kCommand, static_cast<uint32_t>(cTSUIWinHandler::kSliderChanged), id);
                }
                if (missing == kWindow)
                    panel->mItemWindows.find(Archetypes::kFirstItemWindow)->second.mWindow = nullptr;
                else
                    panel->mSelectedItem = Archetypes::kFirstItemWindow | 5; // as a button of a page before leaves it
                panel.CallFace<bool>(kFace, 5, 77u);
                LogArchetypes(*panel.get());
            });
}

// ---- what the panels share -------------------------------------------------------------------------------------------

DIFF_TEST(CASPanel_ScaleAboutZero, 0x74c358)
{
    using Fn = float(__cdecl *)(float, float, float, float, float, bool);
    const auto original = ctx.Original<Fn>(0x74c358);
    std::mt19937 rng(11);
    std::uniform_real_distribution<float> part(-2.0f, 2.0f);
    uint64_t kept = 0;
    for (int i = 0; i < 4000; ++i) {
        const float ranges[] = {-1.0f - std::fabs(part(rng)), 1.0f + std::fabs(part(rng)), -100.0f * (1 + i % 3), 50.0f * (1 + i % 4)};
        const float value = i % 7 == 0 ? 0.0f : i % 7 == 1 ? ranges[i & 1] : part(rng) * 1.5f;
        for (bool swapped : {false, true})
            for (bool reversed : {false, true}) {
                const float *const r = ranges;
                const float expected = swapped ? original(value * 60, r[2], r[3], r[0], r[1], reversed) : original(value, r[0], r[1], r[2], r[3], reversed);
                const float actual = swapped ? nTSUICAS::ScaleAboutZero(value * 60, r[2], r[3], r[0], r[1], reversed)
                                             : nTSUICAS::ScaleAboutZero(value, r[0], r[1], r[2], r[3], reversed);
                ++ctx.cases;
                kept += expected == r[swapped ? 0 : 2] || expected == r[swapped ? 1 : 3];
                if (std::bit_cast<uint32_t>(expected) != std::bit_cast<uint32_t>(actual))
                    ctx.Fail("ScaleAboutZero(%.9g) reversed %d: %.9g, ours %.9g", value, reversed, expected, actual);
            }
    }
    fuzz::RequireOccurred(ctx, "kept in range", kept, 100);
}
DIFF_TEST(CASPanel_ExtendPoints, 0x5f5027)
{
    using Fn = void(__stdcall *)(const PartPointVector &, const PartPointVector &, PartPointVector &, float);
    const auto original = ctx.Original<Fn>(0x5f5027);
    const svcfx::AllocatorScope allocator;
    std::mt19937 rng(12);
    std::uniform_real_distribution<float> at(-3.0f, 3.0f);
    for (int i = 0; i < 300; ++i) {
        PartPointVector lists[3];
        const uint32_t size = rng() % 5;
        for (PartPointVector &list : lists) {
            const uint32_t count = rng() % 5 == 0 ? rng() % 5 : size;
            for (uint32_t j = 0; j < count; ++j) list.push_back({{at(rng), at(rng), at(rng)}});
        }
        PartPointVector ours = lists[2];
        const float amount = at(rng);
        original(lists[0], lists[1], lists[2], amount);
        nTSUICAS::ExtendPoints(lists[0], lists[1], ours, amount);
        ++ctx.cases;
        if (!ours.empty() && std::memcmp(lists[2].data(), ours.data(), ours.size() * sizeof(PartPoint)) != 0) ctx.Fail("points of run %d", i);
    }
}
DIFF_TEST(CASPanel_KeysDiffer, 0x5f97a7)
{
    using Fn = bool(__thiscall *)(const Key *, const Key *);
    const auto original = ctx.Original<Fn>(0x5f97a7);
    const auto ours = reinterpret_cast<Fn>(hookedtable::HookAt(0x5f97a7)->replacement);
    const Key key = MakeKey(1, 2, 3, 4);
    for (uint32_t Key::*word : {&Key::type, &Key::group, &Key::instance, &Key::resource})
        for (uint32_t change : {0u, 1u, 0x80000000u}) {
            Key other = key;
            other.*word ^= change;
            ++ctx.cases;
            if (original(&key, &other) != ours(&key, &other)) ctx.Fail("KeysDiffer, change %x", change);
        }
}
DIFF_TEST(CASPanel_LoadImageByKey, 0x75888d)
{
    for (int i = 0; i < 4; ++i)
        ComparePanel<Archetypes>(ctx, "image by key " + N(i), i == 0 ? "loaded 1: picture 5" : "loaded 0", [&](ArchetypesSubject &panel, CasWorld &cas) {
            const Key key = MakeKey(1, 2, i == 1 ? 6 : 5, 4);
            {
                difftest::NotCounted quiet;
                cas.imaged = {5};
            }
            if (i == 3) cas.world.cells.Set(0x10cc2d8, nullptr);
            Obj *out = nullptr;
            const bool loaded = panel.Run<bool>(0x75888d, panel.get(), &key, i == 2 ? 0x1234u : kIidBuffer, &out);
            Log("loaded " + N(loaded) + ": " + NameOf(U(out)));
            if (out) --out->refs;
        });
}
DIFF_TEST(CASPanel_CreateArchetypeThumbnailContext, 0x74d5b1)
{
    // Every region's name for every species, with something after it, in another case, and cut short.
    constexpr const char *kRegions[] = {"brow", "eyes", "nose", "mouth", "jaw", "face", "snout", "cranium", "ears", "tail", "", "browS;x", "EYES", "nos", "xface"};
    uint64_t made = 0;
    for (uint32_t species : {1u, 2u, 4u, 8u})
        for (const char *region : kRegions)
            ComparePanel<Archetypes>(ctx, std::string("context ") + region, region[0] ? "SetFraming" : "SetThumbnailId", [&](ArchetypesSubject &panel, CasWorld &cas) {
                auto &entry = cas.Add<Archetype>(FamilyKey(3));
                entry.base.species = species;
                entry.base.ages = std::initializer_list<uint32_t>{0x4, 0x8, 0x10, 0x20, 0x40}.begin()[std::strlen(region) % 5];
                entry.base.genders = 1 + std::strlen(region) % 2;
                using Fn = bool(__cdecl *)(const Key *, const cIGZString *, uint32_t, void **);
                const Fn create = panel.route == Route::kOriginal ? ctx.Original<Fn>(0x74d5b1) : &nTSUICAS::CreateArchetypeThumbnailContext;
                const cRZString text(region);
                void *out = nullptr;
                const bool found = create(&entry.base.key, &text, LoggedContext::kIid, &out);
                Log("made " + N(found) + ": " + NameOf(U(out)));
                if (out) --static_cast<Obj *>(out)->refs, ++made;
                const Key unknown = MakeKey(1, 1, 1, 1);
                out = nullptr;
                Log("none " + N(create(&unknown, &text, LoggedContext::kIid, &out)));
                Log("another " + N(create(&entry.base.key, &text, 0x1234u, &out)));
            });
    fuzz::RequireOccurred(ctx, "a context was made", made, 60);
}
