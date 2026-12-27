#pragma once
// What the tests of Create-a-Sim's panels of the skin tone, the personality, the head and a pet's traits
// (tests/ui_ts_uicas_component_{skintone,personality,genetics,traits}.cpp) have in common: the facts of a panel class whose
// functions have no hook rows, the edited Sim, and a scenario in a scene of the panel's own windows. The world and the
// subject are those of tests/ui_ts_uicas_component_fx.h.
//
// These panels are only made by their factories, so only those (and QueryInterface) have hook rows: the third route runs the
// original's slots over an object ours built, which no object in the game does; it holds the layout together.
#include "ui_ts_uicas_component_panel_fx.h"
#include "vt_pairs.h"

#include "ts/ZodiacNames.h"
#include "ui/cITSUISimEditor.h"

#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace c6bfx {

using namespace uipanelfx;

constexpr uint32_t Low16(int32_t value) { return 0x5a5a0000u | static_cast<uint16_t>(value); } // only ax is the answer

// ---- the class under test --------------------------------------------------------------------------------------------

template <class T> void *__fastcall MakePanel(void *memory, void *) { return ::new (memory) T; }
template <class T> void __fastcall EndPanel(T *panel, void *) { panel->T::~T(); }

template <class T> PanelClass FactsOf(uint32_t constructor, uint32_t destructor)
{
    return {constructor,
            destructor,
            {{0, T::kOriginalVTable, &T::OwnVTable, 183},
             {0xf8, T::kOriginalHandlerVTable, &T::OwnHandlerVTable, 5},
             {0x168, T::kOriginalComponentVTable, &T::OwnComponentVTable, 22},
             {0x16c, T::kOriginalFilterVTable, &T::OwnFilterVTable, 4}}};
}
// Before each run: another class's facts may have put its own functions in the place of these.
template <class T> void UseOwnBodies()
{
    difftest::NotCounted quiet;
    const PanelClass &facts = PanelFacts<T>();
    gOwnBodies[facts.constructor] = reinterpret_cast<const void *>(&MakePanel<T>);
    gOwnBodies[facts.destructor] = reinterpret_cast<const void *>(&EndPanel<T>);
}

// ---- the edited Sim --------------------------------------------------------------------------------------------------

struct EditedSim {
    std::map<uint32_t, int16_t> personality, data;
    int16_t aspiration = 0, sign = 1;
    int32_t changes = 0;

    explicit EditedSim(PanelWorld &world)
    {
        Obj &editor = world.editor;
        editor.On<8, 2>([](const uint32_t *a) { return Log("editor.Slot8(" + N(a[0]) + "," + N(a[1]) + ")"), 0u; });
        editor.Get<9>(changes);
        editor.On<10, 1>([this](const uint32_t *a) {
            changes |= static_cast<int32_t>(a[0]);
            return Log("editor.MarkChanged(" + X(a[0]) + ")"), 0u;
        });
        editor.On<11, 0>([this](const uint32_t *) { return changes = 0, Log("editor.ClearChanged"), 0u; });
        editor.On<14, 2>([](const uint32_t *a) { return Log("editor.QueueEvent(" + X(a[0]) + "," + N(a[1]) + ")"), true; });
        editor.On<15, 1>([](const uint32_t *a) { return Log("editor.RecordUndoStep(" + X(a[0]) + ")"), true; });
        editor.On<16, 3>([](const uint32_t *a) {
            return Log("editor.Undo(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + "," + X(a[2]) + ")"), true;
        });
        editor.On<68, 2>([this](const uint32_t *a) { return Set("personality", personality, a); });
        editor.On<69, 1>([this](const uint32_t *a) { return Low16(Find(personality, a[0] & 0xffff)); });
        editor.On<70, 2>([this](const uint32_t *a) { return Set("data", data, a); });
        editor.On<71, 1>([this](const uint32_t *a) { return Low16(Find(data, a[0] & 0xffff)); });
        editor.On<72, 1>([this](const uint32_t *a) { return Set("aspiration", aspiration, a[0]); });
        editor.On<73, 0>([this](const uint32_t *) { return Low16(aspiration); });
        editor.On<74, 1>([this](const uint32_t *a) { return Set("sign", sign, a[0]); });
        editor.On<75, 0>([this](const uint32_t *) { return Low16(sign); });
    }
    static uint32_t Set(const char *what, std::map<uint32_t, int16_t> &values, const uint32_t *a)
    {
        difftest::NotCounted quiet;
        Log(std::string("editor.") + what + " " + X(a[0] & 0xffff) + " = " + N(static_cast<int16_t>(a[1])));
        values[a[0] & 0xffff] = static_cast<int16_t>(a[1]);
        return 0;
    }
    static uint32_t Set(const char *what, int16_t &value, uint32_t to)
    {
        value = static_cast<int16_t>(to);
        Log(std::string("editor.") + what + " = " + N(value));
        return 0;
    }
};

// ---- the panel in a scene of its own ---------------------------------------------------------------------------------

// What the scenes keep: the windows and controls below the panel, and the count of who still holds them.
struct PanelScene {
    PanelWorld &world;
    EditedSim sim;
    // Obj has no virtual destructor: the deleter knows the class.
    std::vector<std::shared_ptr<Obj>> objects;

    explicit PanelScene(PanelWorld &itsWorld) : world(itsWorld), sim(itsWorld)
    {
        world.root.children.clear();
        for (Win *window : {&world.parent, &world.owner}) window->On<6, 0>([this](const uint32_t *) { return U(&world.winMgr); });
        LoadSignNames();
    }
    // The game reads the names of the signs once and keeps them: they are there before any route runs.
    void LoadSignNames()
    {
        if (ts2_rva_10fd6d8) return;
        constexpr uint32_t kGroup = 0x7fa7dc7c;
        for (uint16_t sign = 1; sign <= kZodiacSignCount; ++sign) world.Text_(kGroup, 0xa4, sign, "sign " + N(sign));
        for (uint16_t other : {7, 8}) world.Text_(kGroup, 0x9a, other, "other");
        LoadZodiacSignNames();
        gLog.clear();
    }

    template <class T, class... A> T &Add(A &&...a)
    {
        difftest::NotCounted quiet;
        const std::shared_ptr<T> object = std::make_shared<T>(std::forward<A>(a)...);
        objects.push_back(object);
        return *object;
    }
    // A window or control below `parent`, the panel's own window without one.
    template <class T> T &AddChild(Win *parent, const std::string &label, uint32_t id)
    {
        T &child = Add<T>(label, id);
        difftest::NotCounted quiet;
        (parent ? parent : &world.root)->children.push_back(&child);
        child.win->parent = parent;
        return child;
    }
    static void Remove(Win &parent, const Obj &child)
    {
        difftest::NotCounted quiet;
        std::erase(parent.children, &child);
    }
    void CheckReferences() const
    {
        for (const auto &object : objects) {
            if (object->refs != 0) Log(object->name + " still has " + N(object->refs));
            if (object->win && object->win != object.get() && object->win->refs != 0)
                Log(object->win->name + " still has " + N(object->win->refs));
            if (object->win && object->win->gen.refs != 0) Log(object->win->gen.name + " still has " + N(object->win->gen.refs));
        }
    }
};

// Windows as the panels' controls find them: with Extend's slots.
struct Window : Win {
    Window(const std::string &label, uint32_t itsId) : Win(label, itsId)
    {
        Extend(*this);
        On<6, 0>([](const uint32_t *) { return U(&gPanelWorld->winMgr); });
    }
};

struct TextWindow : Window { // its caption is logged by Win
    using Window::Window;
};

// The panel on the route that runs, for windows that are given it.
inline uint32_t &ThisPanel()
{
    static uint32_t panel;
    return panel;
}
// The panel's own window is a real cGZWin without children; it finds the scene's.
template <class T> void PlacePanel(TestSubject<T> &panel, PanelWorld &world)
{
    panel->mID = 0x4242;
    panel->mFlags |= 1;
    ThisPanel() = U(panel.get());
    panel.template On<0, 38, 1>([&world](const uint32_t *a) { return U(Win::WindowOf(world.root.Find(a[0], false))); });
    panel.template On<0, 39, 1>([&world](const uint32_t *a) { return U(Win::WindowOf(world.root.Find(a[0], true))); });
    panel.template On<0, 43, 3>([&world](const uint32_t *a) { return Al(Win::ChildFace(world.root.Find(a[0], false), a[1], a[2])); });
    panel.template On<0, 45, 3>([&world](const uint32_t *a) { return Al(Win::ChildFace(world.root.Find(a[0], true), a[1], a[2])); });
}

template <class T> void SetProperty(T &panel, const char *name, const std::string &value)
{
    CallSlot<void>(&panel->mProperties, 1, name, value.c_str());
}

// Compare in a scene made for each route: `scenario(panel, scene)`, then the panel is shut down while the scene is there.
template <class T, class Scene, class Scenario>
void ComparePanel(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    UseOwnBodies<T>();
    std::unique_ptr<Scene> scene;
    Compare<T>(ctx, what, expected, [&](TestSubject<T> &panel, PanelWorld &world) {
        {
            difftest::NotCounted quiet;
            scene = std::make_unique<Scene>(world);
        }
        PlacePanel(panel, world);
        scenario(panel, *scene);
        Log("shut down " + N(panel.template CallFace<bool>(kFace, 4)));
        // The tab groups hold the panel's window and their buttons until they are shut down.
        for (cTSUITabGroup *group : scene->TabGroups(*panel.get())) panel.template Run<void>(0x745f39, group);
        scene->CheckReferences();
        difftest::NotCounted quiet;
        world.root.children.clear();
        scene.reset();
    });
}

// ---- the lifetime ----------------------------------------------------------------------------------------------------

template <class T> void LogTables(T &panel, Route route)
{
    for (const PanelFace &part : PanelFacts<T>().faces) {
        uint32_t table;
        std::memcpy(&table, reinterpret_cast<const uint8_t *>(&panel) + part.offset, sizeof table);
        const void *const expected = route == Route::kOriginal ? GameAddress<void>(part.rva) : part.ours();
        if (table != U(expected)) Log("another table at " + X(part.offset));
    }
}

// The factory: the object is on its component face, of the game's size, and ends through its deleting destructor.
template <class T>
void CheckFactory(difftest::Context &ctx, uint32_t factory, const std::function<void(const T &)> &logState)
{
    UseOwnBodies<T>();
    const PanelStands stands;
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        PanelWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        using Fn = uint8_t *(__cdecl *)();
        const Fn create = route == Route::kOriginal ? ctx.Original<Fn>(factory)
                                                    : reinterpret_cast<Fn>(hookedtable::HookAt(factory)->replacement);
        uint8_t *const face = create();
        auto *const panel = reinterpret_cast<T *>(face - kFace);
        LogPanel(*panel);
        logState(*panel);
        Log("references " + N(static_cast<int32_t>(panel->mRefCount)));
        LogTables(*panel, route);
        CallSlot<uint32_t>(face, 1);
        CallSlot<uint32_t>(face, 2); // the last reference: Teardown and the deleting destructor
        world.LogReferences();
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("%s: %d blocks left", RouteName(route), static_cast<int>(counter.Blocks()));
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "factory", original, gLog);
    }
}

// The interfaces from every face, counted, and the deleting destructor: the block is freed for an odd flag only.
// `mayBeNull`: the class's own interface asked for without a place to put it.
template <class T, class Scene>
void CheckInterfacesAndDeleting(difftest::Context &ctx, uint32_t ownIid, uint32_t ownOffset, bool mayBeNull)
{
    ComparePanel<T, Scene>(ctx, "interfaces", X(ownIid) + " from +0x0: 1, +" + X(ownOffset), [&](TestSubject<T> &panel, Scene &) {
        const auto *const start = reinterpret_cast<const uint8_t *>(panel.get());
        for (const PanelFace &face : PanelFacts<T>().faces) {
            for (uint32_t riid : {ownIid, nTSUICAS::cITSUICASComponent::kIid, cITSUIWinHandler::kIid, 0x1234u}) {
                uint8_t *out = nullptr;
                const uint32_t before = panel->mRefCount;
                const bool found = panel.template CallFace<bool>(face.offset, 0, riid, &out);
                Log(X(riid) + " from +" + X(face.offset) + ": " + N(found) + ", +" + X(found ? static_cast<uint32_t>(out - start) : 0) +
                    ", counted " + N(static_cast<int32_t>(panel->mRefCount - before)));
                if (found) panel.template CallFace<uint32_t>(face.offset, 2);
            }
            if (mayBeNull) Log("to nowhere " + N(panel.template CallFace<bool>(face.offset, 0, ownIid, static_cast<void **>(nullptr))));
        }
        for (uint32_t flags : {0u, 1u, 2u, 3u}) {
            bool freed = false;
            Log("returns it " + N(hookedtable::DeleteHeapCopy(panel.get(), sizeof(T), 170, flags, freed)) + ", freed " + N(freed));
            panel.Rebuild();
        }
        PlacePanel(panel, *gPanelWorld);
    });
}

} // namespace c6bfx
