// Differential tests for Create-a-Sim's panel of skin tones (src/ui/cTSUICASComponentSkinTone.h, 0x2bc bytes). The
// scenarios and their three routes: tests/ui_ts_uicas_panels_c6b_fx.h.
//
// The skin tones, their fragments, the grid and the thumbnails (AddThumbnail, slot 182) are fakes; the tooltip's text is a
// stand-in's (GetFragmentTooltip has its own test in tests/ui_ts_uicas_bin.cpp). 0x75888d, which reads a thumbnail's
// picture, is the original's on every route, over a fake resource manager.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x5fea37 (constructor) leaves mHasPicked (+0x2b8) as the memory had it; ours clears it. Init (0x5ff41d) and Open
//     clear it before anything reads it; not compared for a new panel.
//   - 0x5feb6c (Open) reads through a null grid (0x5fedca) and a null editor (0x5fedd5), and through a null window when
//     AddThumbnail makes none (0x5fefd7); not run.
//   - 0x5ff120 (GetSelectedKey) reads through a null skin tone (0x5ff184); Open lists no item without one (0x5fec53). Not run.
//   - 0x5ff292 (OnItemButton), 0x5ff22e (Accept) and 0x5ff1e5 (Cancel) read the panel's editor unchecked (0x5ff2ff,
//     0x5ff239, 0x5ff218); not run without one.
#include "ui_ts_uicas_panels_c6b_fx.h"

#include "ui/cTSUICASComponentBin.h" // GetFragmentTooltip
#include "ui/cTSUICASComponentSkinTone.h"

#include <iterator>
#include <random>

using namespace c6bfx;
using nTSCASCore::CASItem;
using SkinTone = nTSUICAS::cTSUICASComponentSkinTone;
using SkinToneSubject = TestSubject<SkinTone>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentSkinTone+0", SkinTone::kOriginalVTable, &SkinTone::OwnVTable},
    {"cTSUICASComponentSkinTone+248", SkinTone::kOriginalHandlerVTable, &SkinTone::OwnHandlerVTable},
    {"cTSUICASComponentSkinTone+360", SkinTone::kOriginalComponentVTable, &SkinTone::OwnComponentVTable},
    {"cTSUICASComponentSkinTone+364", SkinTone::kOriginalFilterVTable, &SkinTone::OwnFilterVTable},
    {"cTSUICASComponentSkinTone+656", SkinTone::kOriginalSkinToneVTable, &SkinTone::OwnSkinToneVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kSkinToneFace = 0x290;

// A skin tone with what the panel asks its entry.
struct PanelTone : Tone {
    Key key, creator{};
    uint32_t product = 0, flags = 0;

    PanelTone(const std::string &itsLabel, uint32_t number)
        : Tone(itsLabel, MakeKey(0x51, 0x52, 0x53, 0x540 + number)), key(MakeKey(0x61, 0x62, 0x63, 0x640 + number))
    {
        base.On<3, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, sizeof key);
            return a[0];
        });
        base.On<15, 0>([this](const uint32_t *) { return 0x5a5a0000u | product; }); // only ax is the answer
        base.On<16, 0>([this](const uint32_t *) { return U(&creator); });
        base.Get<25>(flags);
    }
};
struct ToneFragment : Obj {
    Key icon;
    ToneFragment(const std::string &label, uint32_t number) : Obj(label), icon(MakeKey(0x71, 0x72, 0x73, 0x740 + number))
    {
        On<13, 0>([this](const uint32_t *) { return U(&icon); });
    }
};

struct Grid : Control {
    wingrid::CellStyle style;
    Grid(const std::string &label, uint32_t id) : Control(label, id, kIidGrid)
    {
        Extend(window);
        style.mTextColor = 0x11223344;
        style.mBackColor = 0x55667788;
        style.mSelectedBackColor = 0x99aabbcc;
        On<5, 0>([this](const uint32_t *) { return U(&window); });
        On<71, 3>([this](const uint32_t *a) { return Note("SetColumnWidth", a, 3); });
        On<73, 3>([this](const uint32_t *a) { return Note("SetRowHeight", a, 3); });
        On<90, 3>([this](const uint32_t *a) { return std::memcpy(reinterpret_cast<void *>(a[2]), &style, sizeof style), true; });
        On<91, 3>([this](const uint32_t *a) {
            const auto &given = *reinterpret_cast<const wingrid::CellStyle *>(a[2]);
            Log("  colours " + X(given.mTextColor) + " " + X(given.mBackColor) + " " + X(given.mSelectedBackColor));
            return Note("SetCellStyle", a, 2);
        });
        On<104, 0>([this](const uint32_t *) { return Log(name + ".ClearAllCells"), true; });
        On<122, 6>([this](const uint32_t *a) {
            Log(name + ".SetCellWindow(" + N(a[0]) + "," + N(a[1]) + "," + NameOf(a[2]) + "," + B(a[3]) + "," + B(a[4]) + "," +
                N(a[5]) + ")");
            return true;
        });
    }
    bool Note(const char *what, const uint32_t *a, int count)
    {
        std::string line = name + "." + what + "(";
        for (int i = 0; i < count; ++i) line += (i ? "," : "") + N(static_cast<int32_t>(a[i]));
        return Log(line + ")"), true;
    }
};

// A window of a new thumbnail: SetUserDataOfTree goes through it and its children.
struct ThumbnailWindow : Win {
    ThumbnailWindow(const std::string &label, uint32_t windowId) : Win(label, windowId)
    {
        On<37, 3>([this](const uint32_t *a) {
            using Visitor = bool(__cdecl *)(void *, uint32_t, void *, uint32_t);
            Log(name + ".VisitChildren(" + X(a[0]) + ")");
            for (Obj *child : children) reinterpret_cast<Visitor>(a[1])(this, child->win->id, child->win, a[2]);
            return true;
        });
        On<99, 1>([this](const uint32_t *a) {
            return Log(name + ".SetUserData(" + (a[0] == ThisPanel() ? "the panel" : X(a[0])) + ")"), 0u;
        });
    }
};

void __cdecl StandTooltip(nTSCASCore::cITSSimFragment *fragment, cIGZString *out, bool details)
{
    Log("GetFragmentTooltip(" + NameOf(U(fragment)) + "," + N(details) + ")");
    out->Copy(cRZString("tooltip of " + NameOf(U(fragment))));
}

const SkinTone &ThisSkinTone() { return *reinterpret_cast<const SkinTone *>(ThisPanel()); }

struct Scene : PanelScene {
    Grid *grid;
    ThumbnailWindow thumbnailChild{"thumbnailChild", 0x31};
    Scrollbar *scrollbar;
    std::vector<PanelTone *> tones;
    std::vector<ToneFragment *> fragments;
    std::vector<bool> withoutTone, withoutFragment;
    size_t listed = 100; // at most
    std::map<uint32_t, TabButton *> buttons, thumbnails;
    Obj resources{"icons"}, icon{"icon"};
    Buffer image{"image", 64, 64};
    bool iconFound = true, iconIsImage = true;
    Key edited = MakeKey(0x51, 0x52, 0x53, 0x540);
    int thumbnailCount = 0;
    shape::StandIn tooltip{0x74e83d, &nTSUICAS::GetFragmentTooltip, &StandTooltip};

    explicit Scene(PanelWorld &itsWorld) : PanelScene(itsWorld)
    {
        world.properties = {{"kGridNumPerPage", "4"}, {"kGridNumColumns", "2"}};
        grid = &AddChild<Grid>(nullptr, "grid", SkinTone::kGridWindow);
        scrollbar = &AddChild<Scrollbar>(nullptr, "scrollbar", SkinTone::kPageScrollbar);
        for (uint32_t id : {SkinTone::kNextPageButton, SkinTone::kPreviousPageButton, SkinTone::kCancelButton, SkinTone::kAcceptButton})
            buttons[id] = &AddChild<TabButton>(nullptr, "button" + X(id), id);
        // With each call, what the panel holds by then.
        world.editor.On<15, 1>([](const uint32_t *a) {
            return Log("editor.RecordUndoStep(" + X(a[0]) + "), picked " + N(ThisSkinTone().mHasPicked)), true;
        });
        world.editor.On<8, 2>([](const uint32_t *a) {
            return Log("editor.Slot8(" + N(a[0]) + "," + N(a[1]) + "), visible " + N(ThisSkinTone().mFlags & 1)), 0u;
        });
        world.editor.On<35, 1>([this](const uint32_t *a) {
            std::memcpy(&edited, reinterpret_cast<const void *>(a[0]), sizeof edited);
            return Log("editor.SetSkinTone(" + KeyText(edited) + "), picked " + N(ThisSkinTone().mHasPicked)), 0u;
        });
        world.editor.On<36, 0>([this](const uint32_t *) { return U(&edited); });
        world.casSystem.On<29, 6>([this](const uint32_t *a) {
            Log("GetSkinTones(" + NameOf(a[0]) + "," + X(a[2]) + "," + X(a[3]) + "," + X(a[4]) + "," + X(a[5]) + "), visible " +
                N(ThisSkinTone().mFlags & 1) + ", items " + N(static_cast<int32_t>(ThisSkinTone().mItems.size())));
            for (size_t i = 0; i < tones.size() && i < listed; ++i) {
                CASItem item;
                if (!withoutTone[i]) item.refs[CASItem::kRefSkinTone].Assign(tones[i]->As<cIGZUnknown>());
                if (!withoutFragment[i]) item.refs[CASItem::kRefFragment].Assign(fragments[i]->As<cIGZUnknown>());
                item.flag = i % 2 != 0;
                reinterpret_cast<nTSCASCore::CASItemVector *>(a[1])->push_back(item);
            }
            return true;
        });
        resources.On<3, 5>([this](const uint32_t *a) {
            Log("icons.Get(" + KeyText(a[0]) + "," + X(a[1]) + "," + N(a[3]) + "," + N(a[4]) + ")");
            if (iconFound) ++icon.refs, Put(a[2], &icon);
            return bool(iconFound);
        });
        icon.On<4, 2>([this](const uint32_t *a) { return iconIsImage && image.Query(a[0], a[1]); });
        world.cells.Set(0x10cc2d8, &resources);
    }
    void CheckReferences() const
    {
        PanelScene::CheckReferences();
        for (const Obj *object : {&icon, static_cast<const Obj *>(&image)})
            if (object->refs != 0) Log(object->name + " still has " + N(object->refs));
    }
    static std::vector<cTSUITabGroup *> TabGroups(SkinTone &panel) { return {&panel.mTabs}; }

    // A skin tone somebody made: one that is listed.
    PanelTone &AddTone()
    {
        const uint32_t number = static_cast<uint32_t>(tones.size());
        PanelTone &tone = Add<PanelTone>(N(number), number);
        ToneFragment &fragment = Add<ToneFragment>("fragment" + N(number), number);
        difftest::NotCounted quiet;
        tone.creator = MakeKey(0, 0, 0, number + 1);
        tones.push_back(&tone);
        fragments.push_back(&fragment);
        withoutTone.push_back(false);
        withoutFragment.push_back(false);
        return tone;
    }
    // The thumbnail in the grid for the item `number`: a button in a frame, both with the item's id.
    TabButton &AddButton(uint32_t number, bool isOn)
    {
        const uint32_t id = SkinTone::kFirstItemId | number;
        Frame &frame = AddChild<Frame>(&grid->window, "frame" + N(number), id);
        TabButton &button = AddChild<TabButton>(&frame.window, "thumbnail" + N(number), id);
        button.isOn = isOn;
        difftest::NotCounted quiet;
        return *(thumbnails[id] = &button);
    }
};

void LogSkinTone(SkinTone &panel, bool made = false)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    std::map<uint32_t, std::string> items;
    for (const auto &item : panel.mItems) {
        std::string refs;
        for (const auto &ref : item.second.refs) refs += " " + NameOf(U(ref.Get()));
        items[item.first] = refs + (item.second.flag ? " flag" : "");
    }
    for (const auto &item : items) Log("  item " + X(item.first) + item.second);
    Log("  grid " + NameOf(U(panel.mGrid.Get())) + (made ? "" : ", picked " + N(panel.mHasPicked)));
}
void Init(SkinToneSubject &panel, Scene &scene)
{
    panel->mCASSystem = scene.world.casSystem.As<nTSCASCore::cITSCASSystem>();
    panel->mHasPicked = true;
    Log("init " + N(panel.CallFace<bool>(kFace, 3, &scene.world.editor)));
    LogSkinTone(*panel.get());
    panel.On<0, 182, 11>([&scene](const uint32_t *a) {
        Log(std::string("AddThumbnail(") + Text(a[0]) + "," + X(a[1]) + "," + B(a[2]) + "," + B(a[3]) + "," + X(a[4]) + "," +
            NameOf(a[6]) + ",'" + Text(a[7]) + "'," + X(a[8] & 0xffff) + "," + NameOf(a[9]) + "," + B(a[10]) + ")");
        auto &window = scene.world.Make<ThumbnailWindow>("new" + N(scene.thumbnailCount), a[1]);
        window.width = 40 + scene.thumbnailCount;
        window.height = 60 + scene.thumbnailCount++;
        difftest::NotCounted quiet;
        window.children = {&scene.thumbnailChild};
        ++window.refs;
        Put(a[5], &window);
        return 0u;
    });
}
void Open(SkinToneSubject &panel)
{
    Log("opened " + N(panel.CallFace<bool>(kFace, 6)));
    LogSkinTone(*panel.get());
}
void Press(SkinToneSubject &panel, uint32_t button)
{
    Log("button " + X(button) + ": " + N(panel.Fn<bool>(0x755c58, button)));
    LogSkinTone(*panel.get());
}
void LogSelected(SkinToneSubject &panel)
{
    Key key = MakeKey(9, 9, 9, 9);
    const bool found = panel.CallFace<bool>(kFace, 13, &key);
    Log("selected " + N(found) + " " + KeyText(key));
}

} // namespace

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<SkinTone>()
{
    static const PanelClass facts = [] {
        PanelClass its = FactsOf<SkinTone>(0x5fea37, 0x5feabf);
        its.faces.push_back({kSkinToneFace, SkinTone::kOriginalSkinToneVTable, &SkinTone::OwnSkinToneVTable, 4});
        return its;
    }();
    return facts;
}
} // namespace uipanelfx

DIFF_TEST(cTSUICASComponentSkinTone_Create, 0x5ff0d7)
{
    CheckFactory<SkinTone>(ctx, 0x5ff0d7, [](const SkinTone &panel) { LogSkinTone(const_cast<SkinTone &>(panel), true); });
}
// The constructor, the destructor (0x5feabf), the deleting one (0x5feb4a) and QueryInterface (0x5ff548).
DIFF_TEST(cTSUICASComponentSkinTone_Lifetime, 0x5fea37)
{
    CheckInterfacesAndDeleting<SkinTone, Scene>(ctx, nTSUICAS::cITSUICASComponentSkinTone::kIid, kSkinToneFace, true);
    ComparePanel<SkinTone, Scene>(ctx, "component", "component +0x168", [](SkinToneSubject &panel, Scene &) {
        Log("component +" + X(panel.CallFace<uint32_t>(kSkinToneFace, 3) - U(panel.get())));
        for (uint32_t slot : {1u, 1u, 2u, 2u}) Log("counted " + N(static_cast<int32_t>(panel.CallFace<uint32_t>(kSkinToneFace, slot))));
    });
    // An end without Shutdown lets go of the items and the grid.
    ComparePanel<SkinTone, Scene>(ctx, "destructor", "ended", [](SkinToneSubject &panel, Scene &scene) {
        scene.AddTone(), scene.AddTone();
        Init(panel, scene);
        Open(panel);
        for (cTSUITabGroup *group : scene.TabGroups(*panel.get())) panel.Run<void>(0x745f39, group);
        panel.Fn<void>(0x5feabf);
        Log("ended");
        scene.CheckReferences();
        panel.Rebuild();
        PlacePanel(panel, scene.world);
    });
}

DIFF_TEST(cTSUICASComponentSkinTone_InitAndShutdown, 0x5ff41d) // and Shutdown (0x5ff5ac)
{
    for (int i = 0; i < 4; ++i)
        ComparePanel<SkinTone, Scene>(ctx, "init " + N(i), i == 0 ? "grid.SetCellStyle(-1,-1)" : "init 1", [&](SkinToneSubject &panel, Scene &scene) {
            scene.AddTone();
            if (i == 1) scene.Remove(scene.world.root, *scene.grid);
            if (i == 2) scene.Remove(scene.world.root, *scene.grid), scene.AddChild<Window>(nullptr, "no grid", SkinTone::kGridWindow);
            Init(panel, scene);
            if (i == 3) Open(panel);
            Log("shut down " + N(panel.CallFace<bool>(kFace, 4)));
            LogSkinTone(*panel.get());
        });
}

// ---- the list and the page -------------------------------------------------------------------------------------------

// Open (0x5feb6c) with every kind of skin tone, from a seed; and which one is selected (0x5ff120).
DIFF_TEST(cTSUICASComponentSkinTone_Open, 0x5feb6c)
{
    static constexpr const char *kEvents[] = {"GetSkinTones(", ",image,", ",null,false)", "GetFragmentTooltip(fragment",
                                              "GetFragmentTooltip(null", ",true,0xabc123,", ",true,0xcb980e53,", "selected 1", "selected 0"};
    uint64_t counts[std::size(kEvents)] = {};
    for (uint32_t seed : fuzz::Seeds(200)) {
        ComparePanel<SkinTone, Scene>(ctx, "open " + N(seed), "grid.ClearAllCells", [&](SkinToneSubject &panel, Scene &scene) {
            std::mt19937 rng(seed * 7919u + 17u);
            const auto coin = [&rng] { return rng() % 2 != 0; };
            const uint32_t count = rng() % 9;
            for (uint32_t i = 0; i < count; ++i) {
                PanelTone &tone = scene.AddTone();
                if (rng() % 3 == 0) tone.creator = Key{};
                tone.flags = rng() % 4;
                tone.product = coin() ? 0 : rng() & 0xffff;
                scene.withoutTone[i] = rng() % 6 == 0;
                scene.withoutFragment[i] = rng() % 5 == 0;
            }
            scene.edited.resource = 0x540 + rng() % 9;
            if (rng() % 8 == 0) scene.edited.instance = 1;
            scene.iconFound = rng() % 5 != 0;
            scene.iconIsImage = rng() % 5 != 0;
            scene.world.showsHidden = coin();
            scene.world.partKind = rng() % 6, scene.world.partSubKind = rng() % 2, scene.world.ageIndex = rng() % 7;
            {
                difftest::NotCounted quiet;
                scene.world.properties["kGridNumPerPage"] = N(1 + rng() % 5);
                scene.world.properties["kGridNumColumns"] = N(rng() % 4);
                if (coin()) scene.world.properties["kThumbnailScriptId"] = "0xabc123";
            }
            Init(panel, scene);
            for (int i = 0; i < 3; ++i) {
                panel->mIsActive = i != 0 && coin();
                panel->mItemsChanged = coin();
                panel->mHasPicked = true;
                if (coin()) panel->mFlags &= ~1u;
                Open(panel);
                LogSelected(panel);
                Log("visible " + N(panel->mFlags & 1));
                const uint32_t button = coin() ? SkinTone::kNextPageButton : SkinTone::kPreviousPageButton;
                Press(panel, button);
                LogSelected(panel);
                panel.Call<void>(175);
            }
        });
        for (size_t i = 0; i < std::size(kEvents); ++i)
            for (const std::string &line : gLog) counts[i] += line.find(kEvents[i]) != std::string::npos;
    }
    for (size_t i = 0; i < std::size(kEvents); ++i) fuzz::RequireOccurred(ctx, kEvents[i], counts[i], 5);
}
// A list that has become shorter.
DIFF_TEST(cTSUICASComponentSkinTone_FewerItems, 0x5feb6c)
{
    ComparePanel<SkinTone, Scene>(ctx, "fewer", "AddThumbnail(", [](SkinToneSubject &panel, Scene &scene) {
        for (int i = 0; i < 6; ++i) scene.AddTone();
        Init(panel, scene);
        for (size_t listed : {6u, 3u, 0u}) {
            scene.listed = listed;
            panel->mItemsChanged = true;
            Open(panel);
        }
    });
}
// The pages (0x5ff25c), through every one of them and back.
DIFF_TEST(cTSUICASComponentSkinTone_OnPageButton, 0x5ff25c)
{
    ComparePanel<SkinTone, Scene>(ctx, "pages", "AddThumbnail(", [](SkinToneSubject &panel, Scene &scene) {
        for (int i = 0; i < 11; ++i) scene.AddTone();
        Init(panel, scene);
        Open(panel);
        for (uint32_t button : {SkinTone::kNextPageButton, SkinTone::kNextPageButton, SkinTone::kNextPageButton,
                                SkinTone::kPreviousPageButton, SkinTone::kPreviousPageButton, SkinTone::kPreviousPageButton})
            Press(panel, button);
    });
}
DIFF_TEST(cTSUICASComponentSkinTone_CloseAndNotify, 0x5ff5cf) // Close (0x5ff0be), and the folded Update
{
    for (uint32_t event : {0u, 0x10u, 0xffffffefu, 0xffffffffu})
        for (bool active : {false, true})
            ComparePanel<SkinTone, Scene>(ctx, "notify " + X(event) + N(active), "closed 1", [&](SkinToneSubject &panel, Scene &scene) {
                scene.AddTone();
                Init(panel, scene);
                panel->mIsActive = active;
                panel->mItemsChanged = false;
                panel->mFlags |= 1;
                panel.CallFace<void>(kFace, 8, event);
                LogSkinTone(*panel.get());
                auto inner = Quiet<InnerPanel>("inner");
                panel->mPanels.emplace_back(inner->get());
                Log("update " + N(panel.CallFace<bool>(kFace, 5, 77u)));
                Log("closed " + N(panel.CallFace<bool>(kFace, 7)));
                Log("visible " + N(panel->mFlags & 1));
                LogSkinTone(*panel.get());
                panel->mPanels.clear();
                QuietReset(inner);
            });
}

// ---- the skin tone ---------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentSkinTone_OnItemButton, 0x5ff292)
{
    for (bool hasGrid : {true, false})
        ComparePanel<SkinTone, Scene>(ctx, "items " + N(hasGrid), hasGrid ? "editor.SetSkinTone(0x51/0x52/0x53/0x542)" : "picked 0",
                                      [&](SkinToneSubject &panel, Scene &scene) {
            for (int i = 0; i < 7; ++i) scene.AddTone();
            Init(panel, scene);
            // The third and the last thumbnail are not there; two are on at once, and one of the next page.
            for (uint32_t i : {0u, 1u, 3u, 4u, 5u}) scene.AddButton(i, i < 2 || i == 4);
            // A window without a button in it.
            scene.AddChild<Window>(&scene.grid->window, "no button", SkinTone::kFirstItemId | 2);
            Open(panel);
            panel->mHasPicked = false;
            if (!hasGrid) panel->mGrid = nullptr;
            const auto pick = [&](uint32_t id, bool asks = true) {
                Log("pick " + X(id));
                // Through the handler, which every shown item's button has.
                panel.Fn<bool>(0x755c58, id);
                LogSkinTone(*panel.get());
                if (asks) LogSelected(panel);
            };
            for (uint32_t number : {1u, 0u, 0u, 2u, 3u, 5u, 6u, 9u}) pick(SkinTone::kFirstItemId | number);
            if (!hasGrid) return;
            // An item without a skin tone, which Open would not have listed, and one that is gone from the page.
            {
                difftest::NotCounted quiet;
                panel->mItems[SkinTone::kFirstItemId | 1].refs[CASItem::kRefSkinTone] = nullptr;
            }
            pick(SkinTone::kFirstItemId | 1, false);
            panel->mItems.erase(SkinTone::kFirstItemId | 1);
            panel->mItems.erase(SkinTone::kFirstItemId | 0);
            pick(SkinTone::kFirstItemId | 0);
            scene.thumbnails[SkinTone::kFirstItemId | 0]->isOn = true;
            pick(SkinTone::kFirstItemId | 3);
            Press(panel, SkinTone::kNextPageButton);
            pick(SkinTone::kFirstItemId | 5);
            pick(SkinTone::kFirstItemId | 4);
        });
}
DIFF_TEST(cTSUICASComponentSkinTone_AcceptAndCancel, 0x5ff1e5) // and 0x5ff22e
{
    for (uint32_t button : {SkinTone::kAcceptButton, SkinTone::kCancelButton})
        for (bool picked : {false, true})
            ComparePanel<SkinTone, Scene>(ctx, "button " + X(button) + N(picked), "editor.Slot8(", [&](SkinToneSubject &panel, Scene &scene) {
                scene.AddTone(), scene.AddTone();
                Init(panel, scene);
                Open(panel);
                if (picked) panel.Fn<bool>(0x755c58, SkinTone::kFirstItemId | 1);
                Press(panel, button);
                Press(panel, button);
                Log("visible " + N(panel->mFlags & 1));
            });
}
