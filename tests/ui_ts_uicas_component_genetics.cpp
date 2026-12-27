// Differential tests for Create-a-Sim's panel of the head (src/ui/cTSUICASComponentGenetics.h, 0x328 bytes): the tabs of
// the hair and of the parts of the face, and the panels in them. The scenarios and their three routes:
// tests/ui_ts_uicas_panels_c6b_fx.h.
//
// The panels in the tabs are fakes that log what they are told. 0x7569dd, the base class's function that takes a panel in,
// is the original's on every route.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x5ef3a0 (Open) and the folded 0x5ef3e1 (Close) read through a null editor (0x5ef3d4, 0x5ef3f4); not run without one.
//   - 0x5ef431 (DoMessage, folded) reads through a null message in a message (0x5ef441); not run.
#include "ui_ts_uicas_panels_c6b_fx.h"

#include "ui/cTSUICASComponentGenetics.h"

#include <array>

using namespace c6bfx;
using Genetics = nTSUICAS::cTSUICASComponentGenetics;
using GeneticsSubject = TestSubject<Genetics>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentGenetics+0", Genetics::kOriginalVTable, &Genetics::OwnVTable},
    {"cTSUICASComponentGenetics+248", Genetics::kOriginalHandlerVTable, &Genetics::OwnHandlerVTable},
    {"cTSUICASComponentGenetics+360", Genetics::kOriginalComponentVTable, &Genetics::OwnComponentVTable},
    {"cTSUICASComponentGenetics+364", Genetics::kOriginalFilterVTable, &Genetics::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kActivated = 0x4000; // the window's flag
constexpr uint32_t kWrappedMessage = 0x1a;
constexpr uint32_t kFaceTabs = Genetics::kTabCount - 1;

// A panel in a tab's window.
struct PartPanel : InnerPanel {
    PartPanel(const std::string &label, uint32_t id) : InnerPanel(label)
    {
        window.id = id;
        win = &window;
        faces[nTSUICAS::cITSUICASComponent::kIid] = this;
        // What the panel around it holds by then.
        On<6, 0>([this](const uint32_t *) {
            return Tell("Open, items changed " + N(reinterpret_cast<const Genetics *>(ThisPanel())->mItemsChanged));
        });
    }
};

struct Scene : PanelScene {
    static constexpr uint32_t kWindowIds[] = {0x6cb8a784, 0x8cb8a7a5, 0xacb8a7bb, 0x2cb8a844, 0x4cb8a856, 0x4cb8a868, 0xed2a53c1};
    static constexpr uint32_t kPanelIds[] = {0x4ca50588, 0xacb8a9ae, 0xacb8a9af};

    std::vector<TabButton *> tabs;
    std::vector<Window *> windows;
    PartPanel *hair;
    std::array<std::array<PartPanel *, Genetics::kPanelsPerFaceTab>, kFaceTabs> face{};
    Obj bodyParts{"bodyParts"};

    explicit Scene(PanelWorld &itsWorld) : PanelScene(itsWorld)
    {
        for (uint32_t i = 0; i < Genetics::kTabCount; ++i) {
            tabs.push_back(&AddChild<TabButton>(nullptr, "tab" + N(i), Genetics::kHairTab + i));
            windows.push_back(&AddChild<Window>(nullptr, "window" + N(i), kWindowIds[i]));
        }
        hair = &AddChild<PartPanel>(windows[0], "hair", Genetics::kHairPanel);
        for (uint32_t tab = 0; tab < kFaceTabs; ++tab)
            for (uint32_t i = 0; i < Genetics::kPanelsPerFaceTab; ++i)
                face[tab][i] = &AddChild<PartPanel>(windows[tab + 1], "face" + N(tab) + "." + N(i), kPanelIds[i]);
        bodyParts.On<47, 1>([](const uint32_t *a) {
            return Log(std::string("bodyParts.PushKind0('") + reinterpret_cast<const char *>(a[0]) + "')"), 0u;
        });
        world.cells.Set(0x10faf70, &bodyParts);
    }
    static std::vector<cTSUITabGroup *> TabGroups(Genetics &panel) { return {&panel.mTabs, &panel.mPartTabs}; }
};

void LogGenetics(Genetics &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    std::map<uint32_t, std::string> tabs;
    for (const auto &tab : panel.mFacePanels)
        for (const nTSUICAS::cITSUICASComponent *inner : tab.second.mPanels) tabs[tab.first] += " " + NameOf(U(inner));
    for (const auto &tab : tabs) Log("  tab " + X(tab.first) + tab.second);
    Log("  part tab " + X(panel.mPartTabs.mSelected));
    for (const auto &inner : panel.mPanels) Log("  has " + NameOf(U(inner.Get())));
}
void Init(GeneticsSubject &panel, Scene &scene)
{
    panel->mCASSystem = scene.world.casSystem.As<nTSCASCore::cITSCASSystem>();
    Log("init " + N(panel.CallFace<bool>(kFace, 3, &scene.world.editor)));
    LogGenetics(*panel.get());
}
void Open(GeneticsSubject &panel)
{
    Log("opened " + N(panel.CallFace<bool>(kFace, 6)));
    LogGenetics(*panel.get());
}
void Press(GeneticsSubject &panel, uint32_t button)
{
    Log("button " + X(button) + ": " + N(panel.Fn<bool>(0x755c58, button)));
    LogGenetics(*panel.get());
}

using Change = std::function<void(Scene &)>;
struct Variant {
    const char *name;
    Change change;
};
// What a script may leave out.
const Variant kScripts[] = {
    {"as it is", [](Scene &) {}},
    {"without a hair window", [](Scene &s) { s.Remove(s.world.root, *s.windows[0]); }},
    {"without a hair panel", [](Scene &s) { s.Remove(*s.windows[0], *s.hair); }},
    {"without a face window", [](Scene &s) { s.Remove(s.world.root, *s.windows[3]); }},
    {"without the first of a tab's panels", [](Scene &s) { s.Remove(*s.windows[1], *s.face[0][0]); }},
    {"without the last ones", [](Scene &s) { s.Remove(*s.windows[2], *s.face[1][1]), s.Remove(*s.windows[2], *s.face[1][2]); }},
    {"without a tab's panels", [](Scene &s) { s.windows[6]->children.clear(); }},
    {"without a tab", [](Scene &s) { s.Remove(s.world.root, *s.tabs[2]); }},
    {"without anything", [](Scene &s) { s.world.root.children.clear(); }},
};

} // namespace

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Genetics>()
{
    static const PanelClass facts = FactsOf<Genetics>(0x5ef2a2, 0x5ef32e);
    return facts;
}
} // namespace uipanelfx

DIFF_TEST(cTSUICASComponentGenetics_Create, 0x5ef45e)
{
    CheckFactory<Genetics>(ctx, 0x5ef45e, [](const Genetics &panel) { LogGenetics(const_cast<Genetics &>(panel)); });
}
// The constructor, the destructor (0x5ef32e), the deleting one (0x5ef37e) and QueryInterface (0x5efa4c).
DIFF_TEST(cTSUICASComponentGenetics_Lifetime, 0x5ef2a2)
{
    CheckInterfacesAndDeleting<Genetics, Scene>(ctx, nTSUICAS::cITSUICASComponentGenetics::kIid, 0x290, true);
    // An end without Shutdown lets go of the panels.
    ComparePanel<Genetics, Scene>(ctx, "destructor", "ended", [](GeneticsSubject &panel, Scene &scene) {
        Init(panel, scene);
        for (cTSUITabGroup *group : scene.TabGroups(*panel.get())) panel.Run<void>(0x745f39, group);
        panel.Fn<void>(0x5ef32e);
        Log("ended");
        scene.CheckReferences();
        panel.Rebuild();
        PlacePanel(panel, scene.world);
    });
}

// Init (0x5ef64f, 0x5ef8c4), Open (0x5ef3a0), the tabs' handlers (0x5ef5b8, 0x5ef4a7 and 0x5ef4ac), RefreshItems (0x5ef415)
// and Shutdown (0x5efaa5).
DIFF_TEST(cTSUICASComponentGenetics_InitAndTabs, 0x5ef64f)
{
    for (const Variant &script : kScripts)
        ComparePanel<Genetics, Scene>(ctx, std::string("init ") + script.name, "opened 1", [&](GeneticsSubject &panel, Scene &scene) {
            script.change(scene);
            Init(panel, scene);
            Open(panel);
            for (uint32_t tab : {0u, 1u, 3u, 3u, 6u, 0u, 2u, 5u, 4u}) Press(panel, Genetics::kHairTab + tab);
            panel.Call<void>(175);
            // Open once more: it stays on its tab while it is open, and is on the hair's when it was closed.
            Open(panel);
            Log("closed " + N(panel.CallFace<bool>(kFace, 7)));
            LogGenetics(*panel.get());
            Open(panel);
            Log("shut down " + N(panel.CallFace<bool>(kFace, 4)));
            LogGenetics(*panel.get());
        });
}
// The body part system is asked for when nobody has yet.
DIFF_TEST(cTSUICASComponentGenetics_BodyPartSystem, 0x5ef3e1)
{
    ComparePanel<Genetics, Scene>(ctx, "body part system", "bodyParts.PushKind0('')", [](GeneticsSubject &panel, Scene &scene) {
        Init(panel, scene);
        Open(panel);
        const Handler findService = scene.world.framework.on[5];
        scene.world.framework.On<5, 3>([&scene, findService](const uint32_t *a) {
            if (a[0] != 0xeb7d6513) return findService(a);
            Log("body part system " + X(a[1]));
            return ++scene.bodyParts.refs, Put(a[2], &scene.bodyParts), uint32_t(true);
        });
        scene.world.cells.Set(0x10faf70, nullptr);
        Log("closed " + N(panel.CallFace<bool>(kFace, 7)));
        Log("body parts counted " + N(scene.bodyParts.refs));
        scene.bodyParts.refs = 0;
        scene.world.framework.on[5] = findService;
    });
}
// Panels that were taken in before, and panels without an editor.
DIFF_TEST(cTSUICASComponentGenetics_TwoInits, 0x5ef8c4)
{
    for (bool hasEditor : {true, false})
        ComparePanel<Genetics, Scene>(ctx, "two inits " + N(hasEditor), "init 1", [&](GeneticsSubject &panel, Scene &scene) {
            Init(panel, scene);
            for (cTSUITabGroup *group : scene.TabGroups(*panel.get())) panel.Run<void>(0x745f39, group);
            // The first time there was another panel in its place.
            PartPanel &other = scene.AddChild<PartPanel>(nullptr, "other", Scene::kPanelIds[1]);
            scene.Remove(scene.world.root, other);
            {
                difftest::NotCounted quiet;
                scene.windows[4]->children[1] = &other;
            }
            Log("init " + N(panel.CallFace<bool>(kFace, 3, hasEditor ? &scene.world.editor : nullptr)));
            LogGenetics(*panel.get());
        });
}
// The handlers for a tab that is not selected, and for one that is none.
DIFF_TEST(cTSUICASComponentGenetics_Handlers, 0x5ef5b8)
{
    ComparePanel<Genetics, Scene>(ctx, "handlers", "hair.Close", [&](GeneticsSubject &panel, Scene &scene) {
        Init(panel, scene);
        Open(panel);
        const auto handle = [&](uint32_t rva, auto ours, uint32_t tab) {
            Log("handler " + X(rva) + " of " + X(tab));
            if (panel.route == Route::kOriginal) ctx.Original<void(__thiscall *)(void *, uint32_t)>(rva)(panel.get(), tab);
            else (panel.get()->*ours)(tab);
        };
        for (uint32_t selected : {0u, 4u, 6u}) {
            Press(panel, Genetics::kHairTab + selected);
            for (uint32_t tab = 0; tab <= Genetics::kTabCount; ++tab) {
                handle(0x5ef5b8, &Genetics::OnHairTab, Genetics::kHairTab + tab);
                handle(0x5ef4a7, &Genetics::OnFaceTab, Genetics::kHairTab + tab);
                handle(0x5ef4ac, &Genetics::OnFaceTab, Genetics::kHairTab + tab);
            }
        }
    });
}

DIFF_TEST(cTSUICASComponentGenetics_OpenAndClose, 0x5ef3a0) // and the folded Close (0x5ef3e1) and Update (0x5efa3e)
{
    for (bool active : {false, true})
        for (bool changed : {false, true})
            ComparePanel<Genetics, Scene>(ctx, "open " + N(active) + N(changed), "bodyParts.PushKind0('')", [&](GeneticsSubject &panel, Scene &scene) {
                Init(panel, scene);
                panel->mIsActive = active;
                panel->mItemsChanged = changed;
                Open(panel);
                Log("update " + N(panel.CallFace<bool>(kFace, 5, 1234u)));
                panel->mIsActive = active;
                Log("closed " + N(panel.CallFace<bool>(kFace, 7)));
                LogGenetics(*panel.get());
            });
}

// Messages, and messages in them: only while the window is activated (folded 0x5ef431).
DIFF_TEST(cTSUICASComponentGenetics_DoMessage, 0x5ef45e)
{
    for (bool activated : {false, true})
        ComparePanel<Genetics, Scene>(ctx, "messages " + N(activated), activated ? "OnCollectionSelected(5)" : "message 0x3: 0",
                                      [&](GeneticsSubject &panel, Scene &scene) {
            Init(panel, scene);
            panel->mFlags = activated ? panel->mFlags | kActivated : panel->mFlags & ~kActivated;
            panel->mCatalog.Assign(scene.world.catalog.As<cITSWinProcCollectionsCatalog>());
            panel.On<0, 178, 1>([](const uint32_t *a) { return Log("OnCollectionSelected(" + N(a[0]) + ")"), 0u; });
            WindowMessage selected = Message(WindowMessage::kCommand, Component::kCollectionSelected, 5);
            WindowMessage wrapped = Message(kWrappedMessage, 0, 0, U(&selected));
            WindowMessage twice = Message(kWrappedMessage, 1, 2, U(&wrapped));
            WindowMessage other = Message(0x7777);
            WindowMessage wrappedOther = Message(kWrappedMessage, 0, 0, U(&other));
            for (WindowMessage *message : {&selected, &wrapped, &twice, &other, &wrappedOther})
                Log("message " + X(message->id) + ": " + N(panel.Call<bool>(3, message)));
        });
}
