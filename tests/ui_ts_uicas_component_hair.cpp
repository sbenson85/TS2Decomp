// Differential tests for Create-a-Sim's panel of hair (src/ui/cTSUICASComponentHair.h), the filters of what the panels list
// (src/ui/CASPartFilters.h) and what the panels of clothes share (src/ui/CASClothesPanelParts.h).
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them (tests/ui_ts_uicas_component_fx.h). The panel has no rows of its own but the factory's and
// QueryInterface's: its third route runs the original's slots over ours, which no object in the game does; it holds the
// layout together. The private members run as the game runs them: from the slots, the messages and the buttons' handlers.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x5fd001 leaves mAllCategories and the two categories as the memory had them (its last store, 0x5fd080, is none of theirs);
//     ours clears them. The subjects are built in cleared memory.
//   - 0x5fd173 (Open) reads through the skin of an item that has none (0x5fd336): the CAS system finds none like that, and
//     only the filter's test has one. It walks the window of a thumbnail whose script did not load (0x74480e, from
//     0x5fd5d0); the scripts of this test load. And with the setting of the thumbnails' descriptions it reads through the
//     description of a skin no resource has (0x5fd502); those are only listed without the setting.
//   - 0x5fd173 (Open) reads through a null editor (0x5fd195) and a null grid (0x5fd1fb); not run without them.
//
// The bodies without a test of their own: the deleting destructor 0x5fd151 (Lifetime), UpdateFilter 0x5fe5db (every Open),
// UpdateCategoryButtons 0x5fe312 and UpdateToggles 0x5fe69f (InUse).
#include "ui_ts_uicas_panels_c6a_fx.h"
#include "vt_pairs.h"

#include "ui/CASPartFilters.h"
#include "ui/cTSUICASComponentHair.h"

using namespace panelsc6afx;
using Hair = nTSUICAS::cTSUICASComponentHair;
using HairSubject = TestSubject<Hair>;
using nTSUICAS::cTSClothingFilter;
using nTSUICAS::cTSHairFilter;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentHair+0", Hair::kOriginalVTable, &Hair::OwnVTable},
    {"cTSUICASComponentHair+248", Hair::kOriginalHandlerVTable, &Hair::OwnHandlerVTable},
    {"cTSUICASComponentHair+360", Hair::kOriginalComponentVTable, &Hair::OwnComponentVTable},
    {"cTSUICASComponentHair+364", Hair::kOriginalFilterVTable, &Hair::OwnFilterVTable},
    {"cTSUICASComponentHair+656", Hair::kOriginalHairVTable, &Hair::OwnHairVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void *__fastcall Make(void *memory, void *) { return ::new (memory) Hair; }
void __fastcall End(Hair *panel, void *) { panel->Hair::~Hair(); }

constexpr uint32_t kGrayTone = 5, kDyedTone = 6;
Key ToneKey(uint32_t number) { return MakeKey(number, 0, 0, 0); }

} // namespace

template <> void panelsc6afx::LogState(Hair &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    Log("  grid " + NameOf(U(panel.mGrid.Get())) + ", custom " + N(panel.mShowsCustomColors) + ", dyed " + N(panel.mShowsDyed) +
        ", all " + N(panel.mAllCategories) + ", category " + N(panel.mCategory) + " " + N(panel.mShownCategory) + ", color " +
        X(panel.mColorTabs.mSelected) + " of " + N(static_cast<int32_t>(panel.mColorTabs.mTabs.size())));
    LogItems(panel.mItems, CASItem::kRefBinSkin);
}
template <> std::vector<cTSUITabGroup *> panelsc6afx::TabsOf(Hair &panel) { return {&panel.mTabs, &panel.mColorTabs}; }

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Hair>()
{
    static const PanelClass facts{0x5fd001,
                                  0x5fd09c,
                                  {{0, Hair::kOriginalVTable, &Hair::OwnVTable, 183},
                                   {0xf8, Hair::kOriginalHandlerVTable, &Hair::OwnHandlerVTable, 5},
                                   {0x168, Hair::kOriginalComponentVTable, &Hair::OwnComponentVTable, 22},
                                   {0x16c, Hair::kOriginalFilterVTable, &Hair::OwnFilterVTable, 4},
                                   {0x290, Hair::kOriginalHairVTable, &Hair::OwnHairVTable, 1}}};
    gOwnBodies.insert({{0x5fd001, &Make}, {0x5fd09c, &End}});
    return facts;
}
} // namespace uipanelfx

namespace {

template <class Scenario>
void CompareHair(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    ComparePanel<Hair>(ctx, what, expected, Hair::kGridWindow, Hair::kPageScrollbar, scenario);
}

// The panel's script. `missingTabs`: a bit for each colour's tab; `missingImages`: likewise, for one of the two pictures.
struct Script {
    uint32_t missingTabs = 0, missingImages = 0;
    std::set<uint32_t> missingButtons;
};
void AddScript(DressWorld &dress, const Script &script)
{
    dress.AddButton("nextPage", Hair::kNextPageButton);
    dress.AddButton("previousPage", Hair::kPreviousPageButton);
    dress.AddCategoryButtons(script.missingButtons);
    constexpr uint32_t kTones[Hair::kColorTabCount] = {1, 2, 3, 4, 0, kGrayTone};
    for (uint32_t i = 0; i < Hair::kColorTabCount; ++i) {
        if (script.missingTabs >> i & 1) continue;
        difftest::NotCounted quiet;
        const std::string label = "color" + N(static_cast<int32_t>(i));
        Plain &frame = dress.AddWindow(label + "Frame", 0x9900 | i);
        const uint32_t images = script.missingImages >> (2 * i) & 3;
        for (uint32_t id : {0u, 1u}) {
            if (images == 1 + id) continue;
            auto &picture = dress.Keep(std::make_unique<Bitmap>(label + (id ? "Picture" : "Mask"), id));
            if (images != 3 || id) picture.image = &dress.world.Make<Buffer>(label + (id ? "Image" : "Shape"), 16, 16);
            frame.children.push_back(&picture);
        }
        CaptionButton &tab = dress.AddButton(label, Hair::kFirstColorTab | i, &frame);
        tab.caption.mString = "0000000" + N(static_cast<int32_t>(kTones[i])) + "-0000-0000-0000-000000000000";
    }
}

} // namespace

// ---- the filters -----------------------------------------------------------------------------------------------------

DIFF_TEST(CASPartFilters_Hair, 0x5fe19d)
{
    // The constructor 0x5fcfc4 (and its base's, 0x75641e), SetAge 0x5fe2ea and SetGender 0x5fe2fe.
    const PanelStands stands;
    using Construct = void *(__thiscall *)(void *, void *);
    using Set = void(__thiscall *)(void *, uint32_t);
    uint64_t accepted = 0, refused = 0;
    for (uint32_t seed : fuzz::Seeds(300)) {
        std::vector<std::string> original;
        for (Route route : {Route::kOriginal, Route::kOurs}) {
            PanelWorld world(ctx);
            DressWorld dress(world, 1, 2);
            gLog.clear();
            Dice dice(seed);
            if (dice.Coin()) dress.AddTone(ToneKey(1), ToneKey(1));
            dress.AddTone(ToneKey(7), ToneKey(2));
            alignas(8) uint8_t memory[sizeof(cTSHairFilter)] = {};
            auto *const filter = reinterpret_cast<cTSHairFilter *>(memory);
            if (route == Route::kOriginal) ctx.Original<Construct>(0x5fcfc4)(memory, &world.casSystem);
            else ::new (memory) cTSHairFilter(world.casSystem.As<nTSCASCore::cITSCASSystem>());
            const auto log = [&] {
                Log("ages " + X(filter->mAges) + ", genders " + X(filter->mGenders) + ", " + N(filter->mOnlyCustom) +
                    N(filter->mShowsDyed) + " " + NameOf(U(filter->mCASSystem)) + ", enabled " +
                    N(CallSlot<bool>(memory + 8, 4)));
            };
            log();
            for (uint32_t i = 0; i < 6; ++i) {
                const uint32_t age = dice.Below(9), gender = dice.Below(3);
                if (route == Route::kOriginal) {
                    ctx.Original<Set>(0x5fe2ea)(memory, age);
                    ctx.Original<Set>(0x5fe2fe)(memory, gender);
                } else {
                    filter->SetAge(age);
                    filter->SetGender(gender);
                }
                filter->mOnlyCustom = dice.Below(4) != 0;
                filter->mShowsDyed = dice.Coin();
                log();
                Skin &skin = dress.Add<Skin>(0x30, FamilyKey(i));
                skin.isMissing = dice.Below(8) == 0;
                skin.hairTone = dice.OneOf({Key{}, ToneKey(1), ToneKey(kGrayTone), ToneKey(kDyedTone), ToneKey(7), MakeKey(6, 1, 0, 0)});
                const CASItem item = skin.Item();
                const bool accepts = CallSlot<bool>(memory + 8, 3, &item);
                Log("accepts " + N(accepts));
                ++(accepts ? accepted : refused);
            }
            ++ctx.cases;
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, "hair filter", original, gLog);
        }
    }
    fuzz::RequireOccurred(ctx, "accepted", accepted, 100);
    fuzz::RequireOccurred(ctx, "refused", refused, 100);
}
DIFF_TEST(CASPartFilters_Clothing, 0x5ecf1b)
{
    // The constructor is 0x5ebd91.
    const PanelStands stands;
    using Construct = void *(__thiscall *)(void *);
    for (uint32_t bits = 0; bits < 0x4000; bits = bits * 2 + 1)
        for (uint32_t category : {bits, bits + 1, 0x1fffu, 0x1f7fu}) {
            bool answers[4] = {};
            for (Route route : {Route::kOriginal, Route::kOurs}) {
                PanelWorld world(ctx);
                DressWorld dress(world, 1, 2);
                alignas(8) uint8_t memory[sizeof(cTSClothingFilter)] = {};
                if (route == Route::kOriginal) ctx.Original<Construct>(0x5ebd91)(memory);
                else ::new (memory) cTSClothingFilter;
                Skin &skin = dress.Add<Skin>(0x30, FamilyKey(0));
                skin.category = category;
                for (bool isMissing : {false, true}) {
                    skin.isMissing = isMissing;
                    const CASItem item = skin.Item();
                    answers[(route == Route::kOriginal ? 0 : 2) + isMissing] = CallSlot<bool>(memory + 8, 3, &item);
                }
                if (!CallSlot<bool>(memory + 8, 4)) ctx.Fail("%s: not enabled", RouteName(route));
            }
            ++ctx.cases;
            if (answers[0] != answers[2] || answers[1] != answers[3]) ctx.Fail("category 0x%x", category);
            if (answers[0] != ((category & 0x80) == 0) || answers[1]) ctx.Fail("category 0x%x: another answer", category);
        }
}

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentHair_Create, 0x5fd75b)
{
    CheckFactory<Hair>(ctx, 0x5fd75b, [](Hair &panel) {
        panel.mAllCategories = false; // 0x5fd001 leaves these
        panel.mCategory = panel.mShownCategory = 0;
    });
}
DIFF_TEST(cTSUICASComponentHair_Lifetime, 0x5fd001)
{
    // The destructor 0x5fd09c.
    CheckLifetime<Hair>(ctx, nTSUICAS::cITSUICASComponentHair::kIid);
    Compare<Hair>(ctx, "own face", "component at 0x168", [](HairSubject &panel, PanelWorld &) {
        Log("component at " + X(U(panel.CallFace<void *>(0x290, 0)) - U(panel.get())));
    });
}

// ---- setting up ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentHair_Init, 0x5fdd02)
{
    for (uint32_t i = 0; i < 24; ++i)
        CompareHair(ctx, "init " + N(static_cast<int32_t>(i)), "init 1", [i](HairSubject &panel, DressWorld &dress) {
            // Every other one lacks some of the script; one has no script at all.
            Script script;
            if (i % 2) script.missingTabs = i * 5 & 0x3f;
            script.missingImages = i * 0x2b5;
            if (i == 7) script.missingTabs = 0x3f;
            AddScript(dress, script);
            if (i == 5) dress.world.root.children = {&dress.pager};
            if (i == 6) Quietly([&] { dress.grid.window.faces.erase(kIidGrid); });
            if (i % 3) SetProperty(panel, "kShowDyedHairStyles", i % 3 == 1 ? "true" : "false");
            // What was left from before.
            panel->mShowsCustomColors = true;
            panel->mCategory = panel->mShownCategory = 5;
            InitPanel(panel, dress);
            LogState(*panel.get());
            auto *const filter = static_cast<cTSHairFilter *>(static_cast<nTSUICAS::cTSFragmentFilterBase *>(
                static_cast<nTSUICAS::cITSFragmentFilter *>(panel->mHeldObject.Get())));
            Log("filter " + X(filter->mAges) + " " + X(filter->mGenders) + " " + N(filter->mOnlyCustom) + N(filter->mShowsDyed) +
                " " + NameOf(U(filter->mCASSystem)));
        });
}

// ---- the panel at work -----------------------------------------------------------------------------------------------

namespace {

struct Session : Dice {
    using Dice::Dice;
    const bool hasKeepsBody = Coin(); // the setting of the thumbnails' descriptions

    void SetUpWorld(DressWorld &dress)
    {
        difftest::NotCounted quiet;
        PanelWorld &world = dress.world;
        world.partKind = OneOf({2u, 3u, 4u, 4u, 7u}), world.partSubKind = Below(2);
        world.ageIndex = Below(6);
        world.showsHidden = Below(3) == 0;
        for (uint32_t tone = 1; tone < 5; ++tone)
            if (Below(6)) dress.AddTone(ToneKey(tone), ToneKey(tone));
        dress.AddTone(ToneKey(8), ToneKey(2)); // stands for another colour
        const uint32_t count = Below(4) == 0 ? 0 : 1 + Below(10);
        for (uint32_t i = 0; i < count; ++i) {
            Skin &skin = dress.Add<Skin>(0x30, FamilyKey(Below(5)));
            skin.base.parts = Below(8) ? 1 : OneOf({4u, 8u, 0x10u, 5u});
            skin.category = Below(3) ? 0x1fff : OneOf({1u, 0x20u, 0x40u, 0x1008u, 0x210u});
            skin.hairTone = Below(5) ? ToneKey(OneOf({0u, 1u, 1u, 2u, 3u, 5u, 6u, 8u})) : MakeKey(0x77, 1, 2, Below(3));
            skin.isUnreadable = !hasKeepsBody && Below(15) == 0;
            skin.base.product = Coin() ? 0 : 1 + Below(9);
        }
        dress.hairTone = ToneKey(1 + Below(5));
        dress.shownHairTone = Below(4) ? dress.hairTone : MakeKey(0x77, 1, 2, 0);
        for (uint32_t category = 0; category < 13; ++category) dress.hair[category] = SomeHair(dress);
    }
    Key SomeHair(const DressWorld &dress)
    {
        if (dress.entries.empty() || Below(6) == 0) return Key{};
        return dress.entries[Below(static_cast<uint32_t>(dress.entries.size()))]->base.key;
    }
    void SetUp(HairSubject &panel, DressWorld &dress)
    {
        SetUpWorld(dress);
        Script script;
        if (Below(4) == 0) script.missingTabs = Below(8) == 0 ? 0x3f : Below(64);
        if (Below(4) == 0) script.missingButtons = {OneOf({Vanity::kButtonSwimwear, Vanity::kButtonEveryday, Vanity::kButtonOneCategory})};
        AddScript(dress, script);
        SetProperty(panel, "kHairGridNumPerPage", N(static_cast<int32_t>(1 + Below(5))));
        SetProperty(panel, "kHairGridNumColumns", N(static_cast<int32_t>(1 + Below(3))));
        SetProperty(panel, "kHairTemplateScript", "0xabc" + N(static_cast<int32_t>(Below(9))));
        if (Coin()) SetProperty(panel, "kShowDyedHairStyles", Below(4) ? "true" : "false");
        if (Coin()) SetProperty(panel, "kShowGrayHairTab", Below(4) ? "true" : "false");
        if (hasKeepsBody) SetProperty(panel, "kCASThumbnailSaveAndRestoreBPS", Coin() ? "true" : "false");
        InitPanel(panel, dress);
        panel->mFlags |= 0x4000; // activated: it takes messages
        if (Coin()) dress.tell = [&panel](uint32_t change) { Notify(panel, change); };
    }
    uint32_t Item(HairSubject &panel)
    {
        const auto count = static_cast<uint32_t>(panel->mItems.size());
        return Hair::kFirstItemButton | Below(count + 1);
    }
    // A button whose item is gone from the list does nothing.
    void PressUnlisted(HairSubject &panel, nTSUICAS::clothespanel::ItemMap::iterator item)
    {
        const uint32_t button = item->first;
        const CASItem kept = item->second;
        panel->mItems.erase(item);
        Press(panel, button);
        panel->mItems[button] = kept;
    }
    void Step(HairSubject &panel, DressWorld &dress)
    {
        const uint32_t action = Below(20);
        if (action < 2) {
            if (Below(4) == 0) panel->mItemsChanged = true;
            OpenPanel(panel);
        } else if (action == 2) {
            if (Below(3) == 0) ClosePanel(panel);
        } else if (action == 3) {
            if (Below(3) == 0) dress.world.partKind = OneOf({2u, 3u, 4u});
            if (Below(3) == 0) dress.world.partSubKind = Below(2);
            Notify(panel, OneOf({2u, 4u, 8u, 0x20u, 0x20u, 1u, 0x10u, 0x28u, 0x200u}));
        } else if (action == 4 || action == 5) {
            Press(panel, Coin() ? Hair::kNextPageButton : Hair::kPreviousPageButton);
        } else if (action < 10) {
            const uint32_t button = Item(panel);
            const auto item = panel->mItems.find(button);
            if (item != panel->mItems.end() && Below(8) == 0) PressUnlisted(panel, item);
            else Press(panel, button);
        } else if (action < 13) {
            const uint32_t tab = Hair::kFirstColorTab | Below(Hair::kColorTabCount);
            if (panel->mColorTabs.mTabs.count(tab)) ClickTab(panel, panel->mColorTabs, tab);
        } else if (action < 15) {
            constexpr uint32_t kButtons[] = {Vanity::kButtonEveryday, Vanity::kButtonFormal,   Vanity::kButtonUnderwear,
                                             Vanity::kButtonSleepwear, Vanity::kButtonSwimwear, Vanity::kButtonAthletic,
                                             Vanity::kButtonOuterwear};
            Press(panel, kButtons[Below(7)]);
        } else if (action == 15) {
            Press(panel, Coin() ? Vanity::kButtonAllCategories : Vanity::kButtonOneCategory);
        } else if (action == 16) {
            AskSelected(panel);
        } else if (action == 17) {
            UpdatePanel(panel, dress);
        } else if (action == 18) {
            Quietly([&] { dress.hair[panel->mCategory] = SomeHair(dress); });
            if (Below(3) == 0) dress.shownHairTone = ToneKey(1 + Below(8));
            Notify(panel, 0x20);
        } else {
            panel.Call<void>(175); // RefreshItems
        }
        LogState(*panel.get());
    }
};

} // namespace

DIFF_TEST(cTSUICASComponentHair_InUse, 0x5fd173)
{
    // Open, Close (0x5fd721), NotifyPanels (0x5fe9ed), GetSelectedKey (0x5fd7ab), Shutdown (0x5fe5c5), the handlers
    // 0x5fd888, 0x5fda1a, 0x5fda5f, 0x5fdb9b and 0x5fdbdd, and what they run, also of the panels' shared parts: 0x7584fb,
    // 0x757705, 0x757412 and 0x745df6. The panel has the last reference to its filter, which goes through its
    // deleting destructor 0x5fd132.
    SeenLines seen({"HasFragments(", "QueryFragments(", "AddThumbnail(hair_0x10_0x", "SetKeepBody", "SetHairTone(",
                    "SetHairKey(0xc93e3de", ",13)", ",8)", "RecordUndoStep(0x8)", "RecordUndoStep(0x20)", "RecordUndoStep(0x28)",
                    "SetActiveCategory(0x1)", "SetActiveCategory(0x1000)", "SetAllCategories(false)", "SetAllCategories(true)",
                    "everyday.SetOn", "outerwear.SetOn", "win.SetFlag(0x2,0)", "win.SetFlag(0x2,1)", "color4.SetOn", "color1.SetOn",
                    "Frame.Hide", "color5Frame.SetVisible(true)", "selected 1", "selected 0", ".button.SetOff",
                    "button.SetOn", "SetUserData(the panel)", "grid.SetCellWindow(0,1", "'text"});
    for (uint32_t seed : fuzz::Seeds(400)) {
        CompareHair(ctx, "in use " + N(static_cast<int32_t>(seed)), "open 1", [&](HairSubject &panel, DressWorld &dress) {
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

DIFF_TEST(cTSUICASComponentHair_DoMessage, 0x5fd173)
{
    // The folded 0x5ef431.
    CompareHair(ctx, "messages", "message 0x1a,0x0: 1", [](HairSubject &panel, DressWorld &dress) {
        AddScript(dress, {});
        SetProperty(panel, "kHairGridNumPerPage", "2");
        SetProperty(panel, "kHairGridNumColumns", "2");
        for (int i = 0; i < 5; ++i) dress.Add<Skin>(0x30, FamilyKey(0)).hairTone = ToneKey(1);
        InitPanel(panel, dress);
        OpenPanel(panel);
        WindowMessage command = Message(WindowMessage::kCommand, cTSUIWinHandler::kButtonClicked, Hair::kNextPageButton);
        const WindowMessage carrier = Message(0x1a, 0, 0, U(&command));
        for (uint32_t flags : {0u, 0x4000u}) {
            panel->mFlags = (panel->mFlags & ~0x4000u) | flags;
            for (const WindowMessage &message : {command, carrier, Message(0x1c), Message(Component::kScrollbarMoved, 0, Hair::kPageScrollbar, 0)}) {
                Send(panel, message);
                LogState(*panel.get());
            }
        }
    });
}
