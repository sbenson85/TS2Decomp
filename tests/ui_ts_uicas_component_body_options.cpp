// Differential tests for Create-a-Sim's panel of pets' ears and tails (src/ui/cTSUICASComponentBodyOptions.h) and for the
// pictures on its buttons.
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them, as in tests/ui_ts_uicas_component_hair.cpp. The private members run as the game runs them: from
// the slots and the buttons' handlers.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x605559 leaves mIsClicked, mClickedItem and mHasChosen as the memory had them (its last store, 0x6055d2, is
//     none of theirs); ours clears them. The subjects are built in cleared memory.
//   - 0x6056ab (Open) reads through a null editor (0x60570c) and a null grid (0x6056d5); not run without them. With the setting
//     of the thumbnails' descriptions it reads through the description of an option no resource has (0x605af7); those are
//     only listed without the setting.
//   - 0x605e5f (ChooseItem) reads through the entry of an item without one (0x605f0f). The list has none like that; the test
//     takes the last item out of it, and never one that the panel then puts back empty.
//
// The bodies without a test of their own: the deleting destructor 0x605689 (Lifetime), ChooseItem 0x605e5f and UpdateToggles
// 0x6061ce (InUse), and OnItemButton, folded with cTSUICASComponentOverlays' (0x5fa99a).
#include "ui_ts_uicas_panels_c6a_fx.h"
#include "vt_pairs.h"

#include "ui/cTSUICASComponentBodyOptions.h"

using namespace panelsc6afx;
using BodyOptions = nTSUICAS::cTSUICASComponentBodyOptions;
using OptionsSubject = TestSubject<BodyOptions>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentBodyOptions+0", BodyOptions::kOriginalVTable, &BodyOptions::OwnVTable},
    {"cTSUICASComponentBodyOptions+248", BodyOptions::kOriginalHandlerVTable, &BodyOptions::OwnHandlerVTable},
    {"cTSUICASComponentBodyOptions+360", BodyOptions::kOriginalComponentVTable, &BodyOptions::OwnComponentVTable},
    {"cTSUICASComponentBodyOptions+364", BodyOptions::kOriginalFilterVTable, &BodyOptions::OwnFilterVTable},
    {"cTSUICASComponentBodyOptions+656", BodyOptions::kOriginalOptionsVTable, &BodyOptions::OwnOptionsVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kOwnFace = 0x290;

void *__fastcall Make(void *memory, void *) { return ::new (memory) BodyOptions; }
void __fastcall End(BodyOptions *panel, void *) { panel->BodyOptions::~BodyOptions(); }

// Families whose order by their bytes is not the one by their numbers.
Key OptionFamily(uint32_t index)
{
    constexpr uint32_t kTypes[] = {0x100, 0x2, 0x80000000, 0x1ff, 0x1ff};
    return MakeKey(kTypes[index % 5], 7, index, 0x99);
}

} // namespace

template <> void panelsc6afx::LogState(BodyOptions &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    Log("  grid " + NameOf(U(panel.mGrid.Get())) + ", clicked " + N(panel.mIsClicked) + " " + X(panel.mClickedItem) +
        ", subtype " + N(static_cast<int32_t>(panel.mSubtype)) + ", chosen " + N(panel.mHasChosen) + " " + KeyText(panel.mChosen));
    LogItems(panel.mItems, CASItem::kRefBodyOptions);
}
template <> std::vector<cTSUITabGroup *> panelsc6afx::TabsOf(BodyOptions &panel) { return {&panel.mTabs}; }

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<BodyOptions>()
{
    static const PanelClass facts{0x605559,
                                  0x6055fe,
                                  {{0, BodyOptions::kOriginalVTable, &BodyOptions::OwnVTable, 183},
                                   {0xf8, BodyOptions::kOriginalHandlerVTable, &BodyOptions::OwnHandlerVTable, 5},
                                   {0x168, BodyOptions::kOriginalComponentVTable, &BodyOptions::OwnComponentVTable, 22},
                                   {0x16c, BodyOptions::kOriginalFilterVTable, &BodyOptions::OwnFilterVTable, 4},
                                   {0x290, BodyOptions::kOriginalOptionsVTable, &BodyOptions::OwnOptionsVTable, 7}}};
    gOwnBodies.insert({{0x605559, &Make}, {0x6055fe, &End}});
    return facts;
}
} // namespace uipanelfx

namespace {

template <class Scenario>
void CompareOptions(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    ComparePanel<BodyOptions>(ctx, what, expected, BodyOptions::kGridWindow, BodyOptions::kPageScrollbar, scenario);
}
void AddScript(DressWorld &dress)
{
    dress.AddButton("nextPage", BodyOptions::kNextPageButton);
    dress.AddButton("previousPage", BodyOptions::kPreviousPageButton);
}

} // namespace

// ---- the pictures ----------------------------------------------------------------------------------------------------

DIFF_TEST(CASClothesPanelParts_BodyOptionPicture, 0x74dac8)
{
    using Create = bool(__cdecl *)(const Key *, uint32_t, void **);
    const PanelStands stands;
    const ComStand stand;
    const svcfx::AllocatorScope allocator;
    for (uint32_t seed : fuzz::Seeds(200)) {
        std::vector<std::string> original;
        for (Route route : {Route::kOriginal, Route::kOurs}) {
            PanelWorld world(ctx);
            DressWorld dress(world, 1, 2);
            Dice dice(seed);
            auto &option = dress.Add<PetOption>(0x30, OptionFamily(dice.Below(5)));
            option.subtype = dice.Below(4);
            option.base.species = dice.OneOf({1u, 1u, 2u, 4u, 8u, 6u});
            option.base.ages = dice.OneOf({1u, 2u, 4u, 8u, 0x10u, 0x20u, 0x40u, 0x18u, 0u});
            option.base.genders = dice.Below(4);
            option.isUnreadable = dice.Below(10) == 0;
            gLog.clear();
            difftest::AllocationCounter counter;
            for (uint32_t iid : {LoggedContext::Context::kIid, 0x1234u}) {
                void *out = nullptr;
                const Create create = route == Route::kOriginal ? ctx.Original<Create>(0x74dac8)
                                                                : &nTSUICAS::clothespanel::CreateBodyOptionThumbnailContext;
                const bool made = create(&option.base.key, iid, &out);
                Log("made " + N(made) + " " + NameOf(U(out)));
                if (out) CallSlot<uint32_t>(out, 2);
            }
            if (counter.Blocks() != 0) ctx.Fail("%s: %d blocks left", RouteName(route), static_cast<int>(counter.Blocks()));
            world.LogReferences();
            ++ctx.cases;
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, "picture " + N(static_cast<int32_t>(seed)), original, gLog);
        }
    }
}

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentBodyOptions_Create, 0x605d63)
{
    CheckFactory<BodyOptions>(ctx, 0x605d63, [](BodyOptions &panel) {
        panel.mIsClicked = panel.mHasChosen = false; // 0x605559 leaves these
        panel.mClickedItem = 0;
    });
}
DIFF_TEST(cTSUICASComponentBodyOptions_Lifetime, 0x605559)
{
    // The destructor 0x6055fe.
    CheckLifetime<BodyOptions>(ctx, nTSUICAS::cITSUICASComponentBodyOptions::kIid);
}

// ---- setting up ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentBodyOptions_Init, 0x605fb0)
{
    // And SetSubtype (0x606190).
    for (uint32_t i = 0; i < 8; ++i)
        CompareOptions(ctx, "init " + N(static_cast<int32_t>(i)), "init 1", [i](OptionsSubject &panel, DressWorld &dress) {
            AddScript(dress);
            if (i == 5) dress.world.root.children = {&dress.pager};
            if (i == 6) Quietly([&] { dress.grid.window.faces.erase(kIidGrid); });
            if (i % 3) SetProperty(panel, "kCAFBodyOptionSubType", i % 3 == 1 ? "1" : "0");
            panel->mIsClicked = panel->mHasChosen = true; // what was left from before
            panel->mClickedItem = panel->mSubtype = 5;
            panel->mItemsChanged = false;
            InitPanel(panel, dress);
            LogState(*panel.get());
            panel->mItemsChanged = false;
            panel.CallFace<void>(kOwnFace, 3, i);
            LogState(*panel.get());
            Log("component at " + X(U(panel.CallFace<void *>(kOwnFace, 6)) - U(panel.get())) + ", chosen at " +
                X(U(panel.CallFace<void *>(kOwnFace, 5)) - U(panel.get())));
        });
}

// ---- the panel at work -----------------------------------------------------------------------------------------------

namespace {

struct Session : Dice {
    using Dice::Dice;
    const bool hasKeepsBody = Coin(); // the setting of the thumbnails' descriptions

    Key SomeFamily() { return Below(4) ? OptionFamily(Below(6)) : Key{}; }
    void SetUp(OptionsSubject &panel, DressWorld &dress)
    {
        Quietly([&] {
            PanelWorld &world = dress.world;
            world.partKind = OneOf({2u, 3u, 7u}), world.partSubKind = Below(2);
            world.ageIndex = 1 + Below(3);
            world.showsHidden = Below(3) == 0;
            const uint32_t count = Below(8) == 0 ? 0 : 1 + Below(14);
            for (uint32_t i = 0; i < count; ++i) {
                auto &option = dress.Add<PetOption>(0x30, OptionFamily(Below(6)));
                option.subtype = Below(5) ? 0 : 1;
                option.isMissing = Below(15) == 0;
                option.isUnreadable = !hasKeepsBody && Below(15) == 0;
                option.fragment.product = Coin() ? 0 : 1 + Below(9);
                option.base.species = 4;
                if (Coin()) dress.imaged.insert(i);
            }
            for (uint32_t subtype : {0u, 1u}) dress.petOptions[subtype] = SomeFamily();
        });
        dress.thumbnailsLoad = Below(12) != 0;
        dress.thumbnailsAreButtons = Below(8) != 0;
        AddScript(dress);
        if (Below(4) == 0) SetProperty(panel, "kCAFBodyOptionSubType", N(static_cast<int32_t>(Below(2))));
        SetProperty(panel, "kCAFBodyOptionGridNumPerPage", N(static_cast<int32_t>(1 + Below(6))));
        if (Below(6)) SetProperty(panel, "kCAFBodyOptionGridNumColumns", N(static_cast<int32_t>(1 + Below(3))));
        if (Coin()) SetProperty(panel, "kCAFBodyOptionThumbnailScriptId", "0xabc123");
        if (hasKeepsBody) SetProperty(panel, "kCASThumbnailSaveAndRestoreBPS", Coin() ? "true" : "false");
        InitPanel(panel, dress);
        if (Coin()) dress.tell = [&panel](uint32_t change) { Notify(panel, change); };
    }
    void Step(OptionsSubject &panel, DressWorld &dress)
    {
        const uint32_t action = Below(16);
        if (action < 2) {
            if (Coin()) panel->mItemsChanged = true;
            OpenPanel(panel);
        } else if (action == 2) {
            if (Below(3) == 0) ClosePanel(panel);
        } else if (action == 3) {
            Notify(panel, OneOf({1u, 2u, 4u, 0x1000u, 8u, 0x20u, 0x200u}));
        } else if (action == 4 || action == 5) {
            Press(panel, Coin() ? BodyOptions::kNextPageButton : BodyOptions::kPreviousPageButton);
        } else if (action < 11) {
            const auto count = static_cast<uint32_t>(panel->mItems.size());
            const uint32_t index = Below(count + 1), button = BodyOptions::kFirstItemButton | index;
            Press(panel, button);
            LogState(*panel.get());
            if (index + 1 == count && Coin()) panel->mItems.erase(button); // no longer listed when Update comes
            UpdatePanel(panel, dress);
        } else if (action == 11) {
            const uint32_t subtype = Below(2);
            Log("subtype " + N(static_cast<int32_t>(subtype)));
            panel.CallFace<void>(kOwnFace, 3, subtype);
        } else if (action == 12 || action == 13) {
            const Key family = SomeFamily();
            Log("choose " + KeyText(family));
            panel.CallFace<void>(kOwnFace, 4, &family);
            Log("chosen " + KeyText(U(panel.CallFace<const Key *>(kOwnFace, 5))));
        } else if (action == 14) {
            AskSelected(panel);
        } else {
            panel.Call<void>(175); // RefreshItems
        }
        LogState(*panel.get());
    }
};

} // namespace

DIFF_TEST(cTSUICASComponentBodyOptions_InUse, 0x6056ab)
{
    // Open, Update (0x6060dc), NotifyPanels (0x606305), GetSelectedKey (0x605dac), SetChosen (0x606173), Shutdown (0x6061ab)
    // and the handler 0x605e29.
    SeenLines seen({"GetBodyOptions(null", "0xffffffff)", "0xfffffffe)", "AddThumbnail(entry", ",0xcb980e53,", ",0xabc123,",
                    "SetKeepBody", ",picture ", "'text", "SetPetBodyOption(0,0x100", "SetPetBodyOption(1,", "(0,0x0/0x0/0x0/0x0",
                    "editor.Refresh(true,true)", "RecordUndoStep(0x1)", "NotifyComponentChange(0x1)", "selected 1", "selected 0",
                    ".button.SetOff", ".button.SetOn", "SetUserData(the panel)", "grid.SetCellWindow(0,1", "chosen 1", "chosen 0",
                    "clicked 1"});
    for (uint32_t seed : fuzz::Seeds(400)) {
        CompareOptions(ctx, "in use " + N(static_cast<int32_t>(seed)), "open 1", [&](OptionsSubject &panel, DressWorld &dress) {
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
