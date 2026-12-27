// Differential tests for Create-a-Sim's panel of clothes (src/ui/cTSUICASComponentClothing.h).
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them, as in tests/ui_ts_uicas_component_hair.cpp. The private members run as the game runs them: from
// the slots and the buttons' handlers.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x5ebdb0 leaves mPart as the memory had it (0x5ebdd3 sets the word after it); ours clears it. The subjects are built in
//     cleared memory.
//   - 0x5ebf93 (Open) reads through a null editor (0x5ec31b) and a null grid (0x5ec189); not run without them. With the setting
//     of the thumbnails' descriptions it reads through the description of a skin no resource has (0x5ec541); those are only
//     listed without the setting.
//
// The bodies without a test of their own: the deleting destructor 0x5ebf71 (Lifetime), UpdateToggles 0x5ecfef and HasParts
// 0x7584fb (InUse), and the constructor of the panel's filter, 0x5ebd91 (Init).
#include "ui_ts_uicas_panels_c6a_fx.h"
#include "vt_pairs.h"

#include "ui/cTSUICASComponentClothing.h"

using namespace panelsc6afx;
using Clothing = nTSUICAS::cTSUICASComponentClothing;
using ClothingSubject = TestSubject<Clothing>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentClothing+0", Clothing::kOriginalVTable, &Clothing::OwnVTable},
    {"cTSUICASComponentClothing+248", Clothing::kOriginalHandlerVTable, &Clothing::OwnHandlerVTable},
    {"cTSUICASComponentClothing+360", Clothing::kOriginalComponentVTable, &Clothing::OwnComponentVTable},
    {"cTSUICASComponentClothing+364", Clothing::kOriginalFilterVTable, &Clothing::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void *__fastcall Make(void *memory, void *) { return ::new (memory) Clothing; }
void __fastcall End(Clothing *panel, void *) { panel->Clothing::~Clothing(); }

// The catalog of collections is the base's (SetUpCatalog 0x75855e, tests/ui_ts_uicas_component.cpp): here the world's, when
// the script has one.
bool gHasCatalog = false;
bool __fastcall StandSetUpCatalog(Component *panel, void *)
{
    Log("SetUpCatalog");
    if (gHasCatalog) panel->mCatalog.Assign(gPanelWorld->catalog.As<cITSWinProcCollectionsCatalog>());
    return gHasCatalog;
}

} // namespace

template <> void panelsc6afx::LogState(Clothing &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    Log("  grid " + NameOf(U(panel.mGrid.Get())) + ", part " + X(panel.mPart) + ", category " + X(panel.mCategory) + ", tabs " +
        X(panel.mCategoryTabs.mSelected) + " " + X(panel.mPartTabs.mSelected) + ", separates " + N(panel.mHasSeparates) +
        ", collection " + NameOf(U(panel.mCollection.Get())));
    LogItems(panel.mItems, CASItem::kRefBinSkin);
}
template <> std::vector<cTSUITabGroup *> panelsc6afx::TabsOf(Clothing &panel)
{
    return {&panel.mTabs, &panel.mCategoryTabs, &panel.mPartTabs};
}

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Clothing>()
{
    static const PanelClass facts{0x5ebdb0,
                                  0x5ebea5,
                                  {{0, Clothing::kOriginalVTable, &Clothing::OwnVTable, 183},
                                   {0xf8, Clothing::kOriginalHandlerVTable, &Clothing::OwnHandlerVTable, 5},
                                   {0x168, Clothing::kOriginalComponentVTable, &Clothing::OwnComponentVTable, 22},
                                   {0x16c, Clothing::kOriginalFilterVTable, &Clothing::OwnFilterVTable, 4}}};
    gOwnBodies.insert({{0x5ebdb0, &Make}, {0x5ebea5, &End}});
    return facts;
}
} // namespace uipanelfx

namespace {

template <class Scenario>
void CompareClothing(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    const shape::StandIn catalog{0x75855e, &Component::SetUpCatalog, &StandSetUpCatalog};
    ComparePanel<Clothing>(ctx, what, expected, Clothing::kGridWindow, Clothing::kPageScrollbar,
                           [&](ClothingSubject &panel, DressWorld &dress) {
                               Quietly([&] {
                                   dress.world.catalog.On<6, 1>([](const uint32_t *a) {
                                       return Log("catalog.SetTypeMask(" + X(a[0]) + ")"), 0u;
                                   });
                                   dress.world.Text_(0x7f3a262a, 0xdd, 0x19, "no outerwear");
                               });
                               scenario(panel, dress);
                           });
}

// The panel's script; a bit of `missing` for each tab, those of the parts after those of the categories.
void AddScript(DressWorld &dress, uint32_t missing = 0)
{
    dress.AddButton("nextPage", Clothing::kNextPageButton);
    dress.AddButton("previousPage", Clothing::kPreviousPageButton);
    for (uint32_t i = 0; i < Clothing::kCategoryTabCount; ++i) {
        const std::string number = N(static_cast<int32_t>(i));
        if (!(missing >> i & 1)) dress.AddButton("category" + number, Clothing::kFirstCategoryTab | i).window.flags = i % 2 ? 1 : 3;
        if (i % 4 != 3) dress.AddWindow("window" + number, Clothing::kFirstCategoryWindow | i).flags = i % 2;
    }
    const char *const parts[] = {"tops", "bottoms", "bodies"};
    for (uint32_t i = 0; i < Clothing::kPartTabCount; ++i)
        if (!(missing >> (Clothing::kCategoryTabCount + i) & 1)) dress.AddButton(parts[i], Clothing::kTopTab | i);
}

} // namespace

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentClothing_Create, 0x5ec872)
{
    CheckFactory<Clothing>(ctx, 0x5ec872, [](Clothing &panel) { panel.mPart = 0; }); // 0x5ebdb0 leaves it
}
DIFF_TEST(cTSUICASComponentClothing_Lifetime, 0x5ebdb0)
{
    // The destructor 0x5ebea5.
    CheckLifetime<Clothing>(ctx, nTSUICAS::cITSUICASComponentClothing::kIid);
}

// ---- setting up ------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentClothing_Init, 0x5eccfe)
{
    for (uint32_t i = 0; i < 16; ++i)
        CompareClothing(ctx, "init " + N(static_cast<int32_t>(i)), "init 1", [i](ClothingSubject &panel, DressWorld &dress) {
            gHasCatalog = i % 3 == 1;
            AddScript(dress, i % 2 ? i * 0x5b3 : 0);
            if (i == 5) dress.world.root.children = {&dress.pager};
            if (i == 6) Quietly([&] { dress.grid.window.faces.erase(kIidGrid); });
            panel->mPanelFlags = i % 8;
            panel->mPart = 1; // what was left from before
            panel->mCategory = 0x20;
            InitPanel(panel, dress);
            LogState(*panel.get());
        });
}

// ---- what the panels share -------------------------------------------------------------------------------------------

namespace {

namespace parts = nTSUICAS::clothespanel;

bool __fastcall OurHasParts(Component *panel, void *, uint32_t kinds, uint32_t categories)
{
    return parts::HasParts(*panel, kinds, categories);
}
const Key *__fastcall OurGetHairTone(Component *panel, void *) { return parts::GetHairTone(*panel); }
int32_t __fastcall OurQueryFragments(Component *panel, void *, nTSCASCore::cITSBinInfo *bin, CASItemVector *out, uint32_t ages,
                                     uint32_t genders, const Key *skinTone, const Key *hairTone, uint32_t ageBit, uint32_t kinds,
                                     uint32_t categories, uint32_t flags, uint32_t unused)
{
    return parts::QueryFragments(*panel, bin, out, ages, genders, skinTone, hairTone, ageBit, kinds, categories, flags, unused);
}
bool __fastcall OurIsEmpty(cTSUITabGroup *tabs, void *) { return parts::IsEmpty(*tabs); }
void __fastcall OurDeselect(cTSUITabGroup *tabs, void *) { parts::Deselect(*tabs); }
void __fastcall OurSetEnabled(cTSUITabGroup *tabs, void *, bool enabled) { parts::SetEnabled(*tabs, enabled); }

} // namespace

DIFF_TEST(CASClothesPanelParts_Members, 0x757705)
{
    // The base panel's and the tab group's members the panels call, by themselves: HasParts 0x7584fb, GetHairTone 0x757412,
    // IsEmpty 0x745df6, Deselect 0x745fa0 and SetEnabled 0x745e48. Without a CAS system or a place for the items too.
    gOwnBodies.insert({{0x7584fb, &OurHasParts},
                       {0x757412, &OurGetHairTone},
                       {0x757705, &OurQueryFragments},
                       {0x745df6, &OurIsEmpty},
                       {0x745fa0, &OurDeselect},
                       {0x745e48, &OurSetEnabled}});
    for (uint32_t i = 0; i < 24; ++i)
        CompareClothing(ctx, "members " + N(static_cast<int32_t>(i)), "query", [i](ClothingSubject &panel, DressWorld &dress) {
            Dice dice(i);
            gHasCatalog = false;
            AddScript(dress);
            InitPanel(panel, dress);
            for (int j = 0; j < 4; ++j) {
                Skin &skin = dress.Add<Skin>(0x30, FamilyKey(j));
                skin.isMissing = j == 2 && dice.Coin();
                skin.base.parts = 1u << dice.Below(3);
                skin.category = dice.Coin() ? 1 : 0x80;
            }
            if (i % 3 == 1) panel->mCASSystem = nullptr;
            if (i % 4 == 2) panel->mHeldObject = nullptr;
            const uint32_t kinds = dice.Below(8);
            Log("has parts " + N(panel.Run<bool>(0x7584fb, panel.get(), kinds, 1u)));
            Log("hair tone " + KeyText(U(panel.Run<const Key *>(0x757412, panel.get()))));
            {
                CASItemVector found;
                const Key skinTone = MakeKey(1, 2, 3, 4), hairTone{};
                for (CASItemVector *out : {&found, static_cast<CASItemVector *>(nullptr), &found})
                    Log("query " + N(panel.Run<int32_t>(0x757705, panel.get(), static_cast<void *>(nullptr), out, 8u, 2u, &skinTone,
                                                        &hairTone, 4u, kinds, 0x81u, 0xfffffffeu, 0u)) +
                        ", " + N(static_cast<int32_t>(found.size())));
            }
            cTSUITabGroup &tabs = panel->mCategoryTabs;
            Log("empty " + N(panel.Run<bool>(0x745df6, &tabs)) + N(panel.Run<bool>(0x745df6, &panel->mTabs)));
            for (bool enabled : {false, true}) panel.Run<void>(0x745e48, &tabs, enabled);
            // A tab whose id is the one that stands for no tab is left alone when none is selected.
            const auto first = tabs.mTabs.find(Clothing::kFirstCategoryTab);
            if (first != tabs.mTabs.end()) {
                tabs.mTabs[0] = first->second;
                Quietly([&] { static_cast<Button *>(dress.controls[2].get())->isOn = true; });
            }
            for (uint32_t selected : {0u, Clothing::kFirstCategoryTab + 0u, 0x77u}) {
                tabs.mSelected = selected;
                panel.Run<void>(0x745fa0, &tabs);
                Log("selected " + X(tabs.mSelected));
            }
            tabs.mTabs.erase(0);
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
        world.partKind = OneOf({1u, 2u, 3u, 4u, 7u}), world.partSubKind = Below(2);
        world.ageIndex = Below(6);
        world.showsHidden = Below(3) == 0;
        const uint32_t count = Below(8) == 0 ? 0 : 3 + Below(12);
        for (uint32_t i = 0; i < count; ++i) {
            Skin &skin = dress.Add<Skin>(0x30, FamilyKey(Below(5)));
            skin.base.parts = OneOf({4u, 4u, 8u, 8u, 0x10u, 0x10u, 1u});
            skin.category = Below(3) ? 1 : OneOf({2u, 4u, 8u, 0x10u, 0x20u, 0x40u, 0x80u, 0x200u, 0x1000u, 0x81u, 0x1f7fu});
            skin.hairTone = Below(4) ? Key{} : dress.hairTone;
            skin.isMissing = Below(15) == 0;
            skin.isUnreadable = !hasKeepsBody && Below(15) == 0;
            skin.base.product = Coin() ? 0 : 1 + Below(9);
            if (Below(3) == 0) dress.worn[{skin.category, skin.base.parts}] = skin.base.key;
        }
        world.collectionCount = Below(3);
        if (Below(3) == 0) world.selectedCollection = nullptr;
        if (Coin()) world.keysDown.insert(0x11);
        dress.SetOptions(Coin() ? 0x80 : 0);
        dress.thumbnailsLoad = Below(12) != 0;
        gHasCatalog = Below(3) == 0;
    }
    void SetUp(ClothingSubject &panel, DressWorld &dress)
    {
        SetUpWorld(dress);
        AddScript(dress, Below(4) ? 0 : Below(0x2000));
        for (const char *part : {"Top", "Body", "Bottom"}) {
            const std::string name = std::string("kClothingBinNum") + part;
            SetProperty(panel, (name + "PerPage").c_str(), N(static_cast<int32_t>(1 + Below(5))));
            SetProperty(panel, (name + "Columns").c_str(), N(static_cast<int32_t>(1 + Below(3))));
        }
        SetProperty(panel, "kClothingBinTopsThumbnail", "0xabc1");
        SetProperty(panel, "kClothingBinBodyThumbnail", "0xabc2");
        SetProperty(panel, "kClothingBinBottomsThumbnail", "0xabc3");
        if (hasKeepsBody) SetProperty(panel, "kCASThumbnailSaveAndRestoreBPS", Coin() ? "true" : "false");
        const uint32_t flags = Below(3) ? 0x5 : Below(8);
        panel.CallFace<void>(kFace, 11, 7u, 0u);
        panel.CallFace<void>(kFace, 11, flags, 1u);
        InitPanel(panel, dress);
        if (Below(6) == 0) panel->mHeldObject = nullptr; // no filter: parts without a skin are found too
        if (Coin()) dress.tell = [&panel](uint32_t change) { Notify(panel, change); };
    }
    void Step(ClothingSubject &panel, DressWorld &dress)
    {
        const uint32_t action = Below(18);
        if (action < 2) {
            if (Coin()) panel->mItemsChanged = true;
            if (panel->mCatalog) panel->mTabs.mSelected = Coin() ? Component::kAllItemsTab : Component::kCollectionTab;
            OpenPanel(panel);
        } else if (action == 2) {
            if (Coin()) ClosePanel(panel);
        } else if (action == 3) {
            if (Coin()) dress.world.partSubKind = Below(2);
            Notify(panel, OneOf({2u, 4u, 0x200u, 0x200u, 1u, 0x20u, 0x206u}));
        } else if (action == 4 || action == 5) {
            Press(panel, Coin() ? Clothing::kNextPageButton : Clothing::kPreviousPageButton);
        } else if (action < 10) {
            Press(panel, Clothing::kFirstItemButton | Below(static_cast<uint32_t>(panel->mItems.size()) + 1));
        } else if (action < 13) {
            const uint32_t tab = Clothing::kFirstCategoryTab | Below(Clothing::kCategoryTabCount);
            if (panel->mCategoryTabs.mTabs.count(tab)) ClickTab(panel, panel->mCategoryTabs, tab);
        } else if (action < 15) {
            const uint32_t tab = Clothing::kTopTab | Below(Clothing::kPartTabCount);
            if (panel->mPartTabs.mTabs.count(tab)) ClickTab(panel, panel->mPartTabs, tab);
        } else if (action == 15) {
            AskSelected(panel);
        } else if (action == 16) {
            UpdatePanel(panel, dress);
        } else {
            panel.Call<void>(175); // RefreshItems
        }
        LogState(*panel.get());
    }
};

} // namespace

DIFF_TEST(cTSUICASComponentClothing_InUse, 0x5ebf93)
{
    // Open, Close (0x5ec830), NotifyPanels (0x5ed12b), GetSelectedKey (0x5ec8c0), Shutdown (0x5ecfbf), the handlers
    // 0x5ec98f, 0x5eca86, 0x5ecae1 and 0x5ecc81, and of the tab groups 0x745fa0 (no tab) and 0x745e48 (every button).
    // The panel has the last reference to its filter, which goes through its deleting destructor 0x5ebf52.
    SeenLines seen({"HasFragments(", "QueryFragments(null", "QueryFragments(collection", "AddThumbnail(skin_0x10_0x", "0xabc1",
                    "0xabc2", "0xabc3", "SetKeepBody", "WearPart(0xc93e3de", ",0x800,", "RecordUndoStep(0x200)",
                    "SetActiveCategory(0x1)", "SetActiveCategory(0x1000)", "SetActiveCategory(0x2)", "category0.SetOff",
                    "category0.SetOn", "category9.SetTooltip(no outerwear)", "category9.win.SetFlag(0x2,0)",
                    "category5.win.SetFlag(0x2,1)", "tops.win.SetFlag(0x1,0)", "tops.win.SetFlag(0x1,1)", "bodies.SetOn",
                    "window4.SetVisible(true)", "window0.Hide", "selected 1", "selected 0", ".button.SetOff", ".button.SetOn",
                    "SetUserData(the panel)", "grid.SetCellWindow(0,1", "separates 1", "separates 0"});
    for (uint32_t seed : fuzz::Seeds(400)) {
        CompareClothing(ctx, "in use " + N(static_cast<int32_t>(seed)), "open 1",
                        [&](ClothingSubject &panel, DressWorld &dress) {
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
