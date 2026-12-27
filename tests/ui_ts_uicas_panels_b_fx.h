#pragma once
// The world of the panels of pets and of the baby maker (tests/ui_ts_uicas_panels_b_*.cpp): the pet in the editor, the body
// part system, the overlays panels inside a panel, and a random session of a player. On top of the panels' world
// (tests/ui_ts_uicas_component_fx.h).
//
// fakes: cITSUISimEditor (a pet's coat, eyes and ears), cITSCASBodyPartSystem, cITSUICASComponentOverlays, cITSStringSet,
// cITSSimFragment, cIGZWinSlider
#include "ui_ts_uicas_component_panel_fx.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSSimOutfitData.h"
#include "misc/HexParse.h"
#include "ts/cTSStringSet.h"
#include "ui/cIGZWinSlider.h"
#include "ui/cITSUICASComponentOverlays.h"
#include "ui/cITSUISimEditor.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace panelsbfx {

using namespace uipanelfx;
using Overlays = nTSUICAS::cITSUICASComponentOverlays;

inline std::string F(float value)
{
    char text[40];
    std::snprintf(text, sizeof text, "%.9g", static_cast<double>(value));
    return text;
}
inline float Float(uint32_t word) { return std::bit_cast<float>(word); }
inline std::string Chars(uint32_t text) { return text ? reinterpret_cast<const char *>(text) : "(null)"; }
inline Key ReadKey(uint32_t key) { return *reinterpret_cast<const Key *>(key); }
inline uint32_t gPanelFace = 0; // the +0x168 face of the panel under test
inline std::string WindowName(uint32_t window) { return window && window + 0x168 == gPanelFace ? "the panel" : NameOf(window); }
inline bool IsZero(const Key &key) { return !(key.type | key.group | key.instance | key.resource); }
inline Key GuidKey(const char *text)
{
    Key key{};
    hexparse::ParseGuidText(&key, text);
    return key;
}

// An object that says what is done to it.
struct Teller : Obj {
    using Obj::Obj;
    template <int S, int Arity, class Fn> void Tell(const char *what, Fn describe)
    {
        On<S, Arity>([this, what, describe](const uint32_t *a) {
            Log(name + "." + what + "(" + describe(a) + ")");
            return 0u;
        });
    }
};
inline std::string Numbers(const uint32_t *a, int count)
{
    std::string text;
    for (int i = 0; i < count; ++i) text += (i ? "," : "") + N(static_cast<int32_t>(a[i]));
    return text;
}

// ---- windows and panels ----------------------------------------------------------------------------------------------

struct Plain : Win {
    Plain(const std::string &label, uint32_t windowId) : Win(label, windowId) { Extend(*this); }
};

struct Slider : Control {
    int32_t value = 0, minimum = 0, maximum = 100;
    Slider(const std::string &label, uint32_t id) : Control(label, id, cIGZWinSlider::kIID)
    {
        Extend(window);
        Get<4>(value);
        On<5, 1>([this](const uint32_t *a) {
            value = static_cast<int32_t>(a[0]);
            Log(name + ".SetValue(" + N(value) + ")");
            return true;
        });
        Get<7>(minimum);
        Get<9>(maximum);
    }
};

// A panel of overlays inside the panel under test: its window answers for it.
struct OverlaysPanel : InnerPanel {
    Obj face;
    Key chosen{};
    int32_t strength = 200;
    OverlaysPanel(const std::string &label, uint32_t id) : InnerPanel(label), face(label + ".overlays")
    {
        window.id = id;
        window.children = {};
        for (Obj *part : {static_cast<Obj *>(&window), static_cast<Obj *>(this)}) {
            part->faces[Overlays::kIid] = &face;
            part->faces[nTSUICAS::cITSUICASComponent::kIid] = this;
        }
        On<6, 0>([this](const uint32_t *) { return active = true, Tell("Open"); });
        On<7, 0>([this](const uint32_t *) { return active = false, Tell("Close"); });
        face.On<5, 2>([this](const uint32_t *a) {
            strength = static_cast<int32_t>(a[0]);
            Tell("SetStrength(" + N(strength) + "," + B(a[1]) + ")");
            return true;
        });
        face.Get<6>(strength);
        face.On<7, 1>([this](const uint32_t *a) {
            return Tell(std::string("SetTarget(") + (!a[0] ? "null" : a[0] == gPanelFace ? "the panel" : "another") + ")");
        });
        face.On<8, 1>([this](const uint32_t *a) {
            chosen = ReadKey(a[0]);
            return Tell("SetChosenFamily(" + KeyText(chosen) + ")");
        });
        face.On<9, 0>([this](const uint32_t *) { return U(&chosen); });
        face.On<11, 0>([this](const uint32_t *) { return U(this); });
    }
};

// ---- what the panels' services find ----------------------------------------------------------------------------------

struct StringSet : Obj {
    StringSet() : Obj("strings")
    {
        faces[cITSStringSet::kIid] = this;
        On<7, 3>([](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("text " + N(static_cast<int32_t>(a[1]))));
            return true;
        });
    }
};

struct Fragment : Obj {
    Key strings = MakeKey(0x53545223, 0xe2, 0xe3, 0xe4), object;
    uint32_t index;
    Fragment(const std::string &label, uint32_t itsIndex, const Key &itsObject) : Obj(label), object(itsObject), index(itsIndex)
    {
        On<15, 0>([this](const uint32_t *) { return U(&strings); });
        On<17, 0>([this](const uint32_t *) { return 0x5a5a0000u | index; }); // only ax is the answer
        On<21, 0>([this](const uint32_t *) { return U(&object); });
    }
};

struct BodyParts : Teller {
    BodyParts() : Teller("body")
    {
        Tell<16, 0>("ClearStacks", [](const uint32_t *) { return ""; });
        Tell<21, 2>("VisitIds", [](const uint32_t *a) { return Numbers(a, 2); });
        Tell<22, 6>("ApplyAll", [](const uint32_t *a) { return Numbers(a, 6); });
        Tell<23, 4>("ApplyAllPasses", [](const uint32_t *a) { return Numbers(a, 4); });
        Tell<35, 1>("PushKind6", [](const uint32_t *a) {
            const auto &weight = *reinterpret_cast<const nTSCASCore::NamedWeight *>(a[0]);
            return std::string(weight.mName.ToChar()) + "," + F(weight.mWeight);
        });
        Tell<47, 1>("PushKind0", [](const uint32_t *a) { return Chars(a[0]); });
        Tell<48, 3>("AddMorph", [](const uint32_t *a) { return Chars(a[0]) + "," + F(Float(a[1])) + "," + N(a[2]); });
        Tell<71, 1>("SetAge", [](const uint32_t *a) { return N(a[0]); });
    }
};

// The pet in the editor.
struct Pet {
    nTSCASCore::CoatLayerVector layers;
    uint32_t flags = 1;
    Key eyeColor = MakeKey(0x21, 0x22, 0x23, 0x24), altEyeColor{};
    nTSCASCore::CoatShapeMod shape;
};

struct PetWorld {
    PanelWorld &world;
    BodyParts body;
    StringSet strings;
    Pet pet;
    bool layersTaken = true; // SetCoatLayers finds a difference
    std::function<void()> end = [] {}; // the windows go, after the panel is shut down

    explicit PetWorld(PanelWorld &itsWorld) : world(itsWorld)
    {
        Obj &editor = world.editor;
        editor.On<14, 2>([](const uint32_t *a) { return Log("editor.QueueEvent(" + X(a[0]) + "," + X(a[1]) + ")"), true; });
        editor.On<15, 1>([](const uint32_t *a) { return Log("editor.RecordUndoStep(" + X(a[0]) + ")"), true; });
        editor.On<18, 1>([](const uint32_t *a) { return Log("editor.NotifyComponentChange(" + X(a[0]) + ")"), 0u; });
        editor.On<19, 0>([](const uint32_t *) { return Log("editor.ApplyBodyToModel"), 0u; });
        SetUpEyes(editor);
        SetUpCoat(editor);
        world.winMgr.On<38, 1>([](const uint32_t *a) { return Log("winMgr.SetFocus(" + WindowName(a[0]) + ")"), 0u; });
        static int32_t panelMode = 0;
        world.toolbar.Get<23>(panelMode);
        world.toolbar.Get<64>(panelMode);
        world.findResource = [this](const Key &key) -> Obj * { return key.type == 0x53545223 ? &strings : nullptr; };
        world.cells.Set(0x10faf70, &body);
        for (const Obj *object : {static_cast<const Obj *>(&body), static_cast<const Obj *>(&strings)}) world.watched.push_back(object);
    }

    void SetUpEyes(Obj &editor)
    {
        editor.On<37, 1>([this](const uint32_t *a) {
            pet.eyeColor = ReadKey(a[0]);
            return Log("editor.SetEyeColor(" + KeyText(pet.eyeColor) + ")"), 0u;
        });
        editor.On<38, 0>([this](const uint32_t *) { return U(&pet.eyeColor); });
        editor.On<39, 1>([this](const uint32_t *a) {
            pet.altEyeColor = ReadKey(a[0]);
            return Log("editor.SetAltEyeColor(" + KeyText(pet.altEyeColor) + ")"), 0u;
        });
        editor.On<40, 0>([this](const uint32_t *) { return U(&pet.altEyeColor); });
    }
    void SetUpCoat(Obj &editor)
    {
        editor.On<41, 2>([this](const uint32_t *a) {
            pet.flags = a[0];
            return Log("editor.SetCoatFlags(" + X(a[0]) + "," + B(a[1]) + ")"), 0u;
        });
        editor.Get<42>(pet.flags);
        editor.On<43, 2>([this](const uint32_t *a) {
            const auto &layers = *reinterpret_cast<const nTSCASCore::CoatLayerVector *>(a[0]);
            Log("editor.SetCoatLayers(" + B(a[1]) + ")");
            for (const nTSCASCore::CoatLayer &layer : layers)
                Log(std::string("  layer '") + layer.mTexture.ToChar() + "' '" + layer.mMask.ToChar() + "' " + N(layer.mMaskAmount));
            difftest::NotCounted quiet;
            nTSCASCore::CoatLayerVector(layers.begin(), layers.end()).swap(pet.layers);
            return layersTaken;
        });
        editor.On<44, 0>([this](const uint32_t *) { return U(&pet.layers); });
        editor.On<53, 2>([this](const uint32_t *a) {
            const auto &shape = *reinterpret_cast<const nTSCASCore::CoatShapeMod *>(a[0]);
            Log(std::string("editor.SetCoatShapeMod('") + shape.mName.ToChar() + "' " + F(shape.mAmount) + "," + B(a[1]) + ")");
            difftest::NotCounted quiet;
            pet.shape.mName.mString = shape.mName.mString;
            pet.shape.mAmount = shape.mAmount;
            return 0u;
        });
        editor.On<54, 0>([this](const uint32_t *) { return U(&pet.shape); });
    }
    template <class T, class... A> T &Make(A &&...a) { return world.Make<T>(std::forward<A>(a)...); }
};

// ---- the subject in the world ----------------------------------------------------------------------------------------

// What the panel asks its own window of its children, and the editor it is for.
template <class T> void PlacePanel(TestSubject<T> &panel, PanelWorld &world)
{
    panel->mID = 0x4242;
    panel->mFlags |= 0x4001; // shown, and activated: it takes messages
    gPanelFace = U(panel.get()) + kFace;
    panel.template On<0, 11, 0>([&world](const uint32_t *) { return U(&world.parent); });
    panel.template On<0, 38, 1>([&world](const uint32_t *a) { return U(Win::WindowOf(world.root.Find(a[0], false))); });
    panel.template On<0, 39, 1>([&world](const uint32_t *a) { return U(Win::WindowOf(world.root.Find(a[0], true))); });
    panel.template On<0, 45, 3>([&world](const uint32_t *a) {
        return static_cast<uint32_t>(Win::ChildFace(world.root.Find(a[0], true), a[1], a[2]));
    });
}
template <class T> void InitPanel(TestSubject<T> &panel, PanelWorld &world)
{
    PlacePanel(panel, world);
    Log("init " + N(panel.template CallFace<bool>(kFace, 3, &world.editor)));
}
template <class T> void Send(TestSubject<T> &panel, uint32_t id, uint32_t param1, uint32_t param2 = 0, uint32_t param3 = 0)
{
    WindowMessage message = Message(id, param1, param2, param3);
    Log("message " + X(id) + " " + X(param1) + "," + X(param2) + ": " + N(panel.template Call<bool>(3, &message)));
}
// A press of a button: its handler is asked for by the button's id.
template <class T> void Press(TestSubject<T> &panel, uint32_t button)
{
    Log("button " + X(button) + ": " + N(panel.template Run<bool>(0x755c58, panel.get(), button)));
}
inline Obj *FindControl(PanelWorld &world, uint32_t id) { return world.root.Find(id, true); }

// The player's random choices.
struct Random {
    std::mt19937 rng;
    explicit Random(uint32_t seed) : rng(seed * 7919u + 37u) {}
    uint32_t Below(uint32_t limit) { return rng() % limit; }
    bool Coin() { return Below(2) != 0; }
    template <class T> T OneOf(std::initializer_list<T> values)
    {
        return values.begin()[Below(static_cast<uint32_t>(values.size()))];
    }
};

// Compare for a panel in the world `W` (made from a PanelWorld): `scenario(panel, world)`, then the panel is shut down and
// its windows go. The world's objects outlive it.
template <class T, class W, class Scenario>
void ComparePanel(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    const svcfx::AllocatorScope allocator; // what the world holds of it goes last
    std::unique_ptr<W> own;
    Compare<T>(ctx, what, expected, [&](TestSubject<T> &panel, PanelWorld &world) {
        {
            difftest::NotCounted quiet;
            own.reset(); // the last route's
            own = std::make_unique<W>(world);
        }
        scenario(panel, *own);
        Log("shut down " + N(panel.template CallFace<bool>(kFace, 4)));
        // The tab groups hold the panel's window and its buttons until they are shut down.
        panel.template Run<void>(0x745f39, &panel->mTabs);
        own->pets.end();
    });
}

// Counts how often each event is in the logs of the scenarios, and demands that all have been.
struct Occurrences {
    std::vector<const char *> events;
    std::map<std::string, uint64_t> counts;
    void Read()
    {
        for (const char *event : events)
            for (const std::string &line : gLog) counts[event] += line.find(event) != std::string::npos;
    }
    void Require(difftest::Context &ctx, uint64_t least = 5)
    {
        for (const char *event : events) fuzz::RequireOccurred(ctx, event, counts[event], least);
    }
};

// ---- lifetime --------------------------------------------------------------------------------------------------------

// The factory: the object is on its component face, of the game's size, and ends through its deleting destructor.
// `log(panel)`: its state; `clear(panel)`: what the original's constructor leaves as the memory had it.
template <class T, class LogFn, class ClearFn>
void CheckFactory(difftest::Context &ctx, uint32_t factory, LogFn log, ClearFn clear)
{
    const PanelStands stands;
    const PanelClass &facts = PanelFacts<T>();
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
        clear(*panel);
        log(*panel);
        Log("references " + N(static_cast<int32_t>(panel->mRefCount)));
        for (const PanelFace &part : facts.faces) {
            uint32_t table;
            std::memcpy(&table, face - kFace + part.offset, sizeof table);
            const void *const expected = route == Route::kOriginal ? GameAddress<void>(part.rva) : part.ours();
            if (table != U(expected)) Log("another table at " + X(part.offset));
        }
        CallSlot<uint32_t>(face, 1);
        CallSlot<uint32_t>(face, 2); // the last reference: Teardown and the deleting destructor
        world.LogReferences();
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("%s: %d blocks left", RouteName(route), static_cast<int>(counter.Blocks()));
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "factory", original, gLog);
    }
}
// QueryInterface from every face, and the deleting destructor. `faces`: the offsets of the faces with a table.
template <class T>
void CheckLifetime(difftest::Context &ctx, uint32_t ownIid, std::initializer_list<uint32_t> faces)
{
    Compare<T>(ctx, "lifetime", X(ownIid) + " from +0x0: 1", [&](TestSubject<T> &panel, PanelWorld &) {
        const auto *const start = reinterpret_cast<const uint8_t *>(panel.get());
        for (uint32_t riid : {ownIid, nTSUICAS::cITSUICASComponent::kIid, 0x1234u})
            for (uint32_t face : faces) {
                uint8_t *out = nullptr;
                const uint32_t before = panel->mRefCount;
                const bool found = panel.template CallFace<bool>(face, 0, riid, &out);
                Log(X(riid) + " from +" + X(face) + ": " + N(found) + ", +" + X(found ? static_cast<uint32_t>(out - start) : 0) +
                    ", " + N(static_cast<int32_t>(panel->mRefCount - before)));
                if (found) panel.template CallFace<uint32_t>(face, 2);
                Log("no place: " + N(riid == ownIid && panel.template CallFace<bool>(face, 0, riid, nullptr)));
            }
        for (uint32_t flags : {0u, 1u, 2u, 3u}) {
            bool freed = false;
            // The heads of an empty object's lists and maps go with the copy; the subject gets new ones.
            Log("returns it " + N(hookedtable::DeleteHeapCopy(panel.get(), sizeof(T), 170, flags, freed)));
            Log("freed " + N(freed));
            panel.Rebuild();
        }
    });
}

// ---- the parts of a panel that are no windows -------------------------------------------------------------------------

// Runs `scenario(part, world, make)` on an object the original built and on ours, where `T` is not a window; `make` builds it
// again once the scenario has ended it.
template <class T, class... A, class Scenario>
void ComparePart(difftest::Context &ctx, const std::string &what, uint32_t constructor, uint32_t destructor, Scenario scenario, A... arguments)
{
    const PanelStands stands;
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        PanelWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        alignas(8) uint8_t memory[sizeof(T)] = {};
        auto *const part = reinterpret_cast<T *>(memory);
        const auto make = [&] {
            if (route == Route::kOriginal) ctx.Original<void *(__thiscall *)(void *, A...)>(constructor)(memory, arguments...);
            else ::new (static_cast<void *>(memory)) T(arguments...);
        };
        make();
        scenario(*part, world, make);
        if (route == Route::kOriginal) ctx.Original<void(__thiscall *)(void *)>(destructor)(memory);
        else part->T::~T();
        world.LogReferences();
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("%s (%s): %d blocks left", what.c_str(), RouteName(route), static_cast<int>(counter.Blocks()));
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, what, original, gLog);
    }
    ctx.cases += original.size() > 1;
    if (original.size() < 2) ctx.Fail("%s: nothing was logged", what.c_str());
}
template <class T, class MakeFn> void LogDeletes(T &part, int slot, MakeFn make)
{
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        bool freed = false;
        Log("returns it " + N(hookedtable::DeleteHeapCopy(&part, sizeof(T), slot, flags, freed)) + ", freed " + N(freed));
        make();
    }
}

} // namespace panelsbfx
