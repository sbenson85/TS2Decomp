// Differential tests for the motives panel (docs/subsystems/ui-game.md, "Motives, wants and rewards panels"):
//   - cTSWinProcPanelMotives (0x30 bytes, vtables 0xde21f4, +8 0xde225c, +0x14 0xde22a0)
//   - IsServo (0x54b290) and IsFamiliar (0x54b3e0)
//
// A scenario runs on an object the original's constructor made, on ours, and on ours with the image's tables and the hook
// rows in them (tests/ui_vacation_dialogs_fx.h); functions that are no slots are the original's code or what their hook row
// installs. Only calls with an effect are logged: a getter's answer shows in what is done with it.
//
// Slots: 0 0x622dfd, 3 0x622b6e, 5 0x62289c, 6 0x623aea, 7 0x623f0b; at +8 slot 4 0x62308e (a jump to 0x622e65), 10 0x623223.
//
// Narrowings:
//   - 0x622706: the head of the message set (+0x28, made at 0x622753) is a node of its own on each side; the ids in it are
//     compared instead.
//   - 0x623223: slot 10 is asked with 0 or 1 in its low byte only; the original flips bit 0 alone (0x62324c).
#include "ui_winproc_panels_fx.h"

#include "ui/MotiveSimKinds.h"
#include "ui/cTSWinProcPanelMotives.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace ucpfx;
using Panel = cTSWinProcPanelMotives;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPanelMotives+0", Panel::kOriginalVTable, &Panel::OwnVTable},
    {"cTSWinProcPanelMotives+8", Panel::kOriginalFaceVTable, &Panel::OwnFaceVTable},
    {"cTSWinProcPanelMotives+20", Panel::kOriginalMotivesVTable, &Panel::OwnMotivesVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const ClassFacts kPanel{0x30, 0x622706, 0x62284a, {{0, 0xde21f4, 25}, {8, 0xde225c, 16}, {0x14, 0xde22a0, 3}}};

} // namespace

namespace vacdlg {
template <> const ClassFacts &FactsOf<Panel>() { return kPanel; }
} // namespace vacdlg

namespace {

constexpr uint32_t kBarClass = 0xcb983199, kBarIid = 0xcb98319f, kWinProcIid = 0x22e85d8e;
constexpr uint32_t kViews[] = {0xa003, 0xa004, 0xa005, 0xa006, 0xa007, 0xa008, 0xa009, 0xa00a};

struct FakeBar : Obj {
    Obj proc;
    explicit FakeBar(const std::string &label) : Obj(label), proc(label + ".proc")
    {
        faces[kBarIid] = this;
        faces[kWinProcIid] = &proc;
        proc.On<6, 2>([](const uint32_t *) { return 1u; });
        On<3, 2>([this](const uint32_t *a) { return Log(name + ".SetMotive(" + N(a[0]) + "," + N(a[1] & 0xff) + ")"), 0u; });
        On<4, 1>([this](const uint32_t *a) { return Log(name + ".SetPersonData(" + N(a[0]) + ")"), 0u; });
        On<5, 0>([this](const uint32_t *) { return Log(name + ".Refresh"), 0u; });
    }
};

struct MotivesWorld : PanelsWorld {
    Obj com{"com"};
    std::vector<std::unique_ptr<Win>> views, bars;
    std::vector<FakeBar *> made;
    bool classFound = true, barIsProc = true, windowTakesProc = true;

    explicit MotivesWorld(difftest::Context &ctx) : PanelsWorld(ctx)
    {
        for (uint32_t id : {0xa001u, 0xa002u, 0xa003u, 0xa004u, 0xa005u, 0xa006u, 0xa007u, 0xa008u, 0xa009u, 0xa00au}) {
            views.push_back(std::make_unique<Win>("view" + X(id), id));
            Win &view = *views.back();
            Shown(view);
            window.children.push_back(&view);
            if (id < 0xa003) continue;
            for (uint32_t bar = 0xa1; bar <= 0xa9; ++bar) {
                bars.push_back(std::make_unique<Win>(view.name + ".bar" + X(bar), bar));
                Win &place = *bars.back();
                place.gen.On<7, 1>([this, &place](const uint32_t *a) {
                    Log(place.name + ".SetWinProc(" + NameOf(a[0]) + ")");
                    return windowTakesProc ? 1u : 0xabcdef00u;
                });
                view.children.push_back(&place);
                watched.push_back(&place), watched.push_back(&place.gen);
            }
        }
        com.On<3, 3>([this](const uint32_t *a) {
            Log("make " + X(a[0]));
            if (!classFound) return Put(a[2], nullptr), false;
            FakeBar &bar = Make<FakeBar>("bar" + N(static_cast<int32_t>(made.size())));
            difftest::NotCounted quiet;
            made.push_back(&bar);
            if (!barIsProc) bar.faces.erase(kWinProcIid);
            return bar.Query(a[1], a[2]);
        });
        SetOptions(0xffffffff);
        sWorld = this;
    }
    ~MotivesWorld() { sWorld = nullptr; }
    Win &View(uint32_t id) { return *views[id - 0xa001]; }
    static inline MotivesWorld *sWorld = nullptr;
};

inline cIGZCOM *__cdecl StandCOM() { return MotivesWorld::sWorld->com.As<cIGZCOM>(); }

struct MotivesStands {
    Stands stands;
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCOM};
};

using Calls = PanelCalls<Panel, MotivesWorld>;
using Tweak = std::function<void(MotivesWorld &)>;
const Tweak kAsItIs = [](MotivesWorld &) {};

template <class Scenario>
void CompareMotives(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                    Scenario scenario)
{
    ComparePanel<Panel, MotivesWorld>(ctx, what, expected, tweak, scenario);
}

void LogState(Calls &call)
{
    std::string line = "window " + NameOf(U(call.subject->mSecond.mObject)) + ", bars";
    for (const auto &bar : call.subject->mBars) line += " " + NameOf(U(bar.Get()));
    Log(line);
}

} // namespace

DIFF_TEST(TSPanelMotives_Construct, 0x622706)
{
    MotivesStands stands;
    CheckConstructor<Panel>(ctx, 0x622706, 0x62284a, {0x28}); // the head of the set
    CheckDeleting<Panel>(ctx, 5, [](Panel &panel) { panel.mBars.resize(3); });
    CompareMotives(ctx, "message ids", "id 0x4c4f2887", kAsItIs, [](Calls &call) {
        for (uint32_t id : call.subject->mMessages.mIds) Log("id " + X(id));
    });
    CompareMotives(ctx, "the destructor lets go", "released", kAsItIs, [](Calls &call) {
        call.Attach(&call.world.window);
        call.Rva<bool>(0x6228bb, 0xa004u, 0xa1u, 7u, 1u);
        gLogReleases = true;
    });
}

DIFF_TEST(TSPanelMotives_Create, 0x622bee)
{
    MotivesStands stands;
    MotivesWorld world(ctx);
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        shape::DeleteRecorder deletes;
        auto *const face = static_cast<uint8_t *>(CallFree<void *>(ctx, route, 0x622bee));
        ++ctx.cases;
        const vtpair::Side side = route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
        if (!face || !vtpair::IsTableOf(vtpair::WordAt(face, 0), side, 0xde22a0) ||
            !vtpair::IsTableOf(vtpair::WordAt(face - 0x14, 0), side, 0xde21f4)) {
            ctx.Fail("Create (%s): not a panel's face", RouteName(route));
            continue;
        }
        const uint32_t added = CallSlot<uint32_t>(face, 1);
        deletes.Begin();
        const uint32_t left = CallSlot<uint32_t>(face, 2);
        deletes.End();
        ++ctx.cases;
        if (added != 1 || left != 0 || deletes.Count() == 0 || !deletes.Is(deletes.Count() - 1, face - 0x14, 0x30))
            ctx.Fail("Create (%s): %u references, then %u, %zu blocks deleted", RouteName(route), added, left,
                     static_cast<size_t>(deletes.Count()));
        deletes.Release();
    }
}

DIFF_TEST(TSPanelMotives_QueryInterface, 0x622dfd)
{
    MotivesStands stands;
    CompareMotives(ctx, "interfaces", "+0x14", kAsItIs, [](Calls &call) {
        call.Interfaces({0u, 8u, 0x14u}, {0x37e17d16u, 0xcbb39432u, 1u, 0x22e85d8eu, 0x8810u, 0u});
    });
}

DIFF_TEST(TSPanelMotives_Attach, 0x623aea)
{
    MotivesStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"without a view", [](MotivesWorld &w) { w.window.children.erase(w.window.children.begin() + 4); }},
        {"without a bar", [](MotivesWorld &w) { w.View(0xa005).children.pop_back(), w.View(0xa004).children.clear(); }},
        {"no class", [](MotivesWorld &w) { w.classFound = false; }},
        {"no procedures", [](MotivesWorld &w) { w.barIsProc = false; }},
        {"the windows take none", [](MotivesWorld &w) { w.windowTakesProc = false; }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareMotives(ctx, what, "attached 1", tweak, [](Calls &call) {
            Log("attached " + N(call.Attach(&call.world.window)));
            LogState(call);
            Log("one more bar " + N(call.Rva<bool>(0x6228bb, 0xa005u, 0xa1u, 7u, 1u)));
            gLogReleases = true;
            Log("detached " + N(call.Detach(&call.world.window)));
            LogState(call);
        });
    }
    CompareMotives(ctx, "no window", "attached 0", kAsItIs, [](Calls &call) {
        Log("attached " + N(call.Attach(nullptr)));
        LogState(call);
        Log("bar " + N(call.Rva<bool>(0x6228bb, 0xa004u, 0xa1u, 7u, 1u)));
    });
}

DIFF_TEST(TSPanelMotives_AddBar, 0x6228bb)
{
    MotivesStands stands;
    CompareMotives(ctx, "bars", "SetPersonData(104)", kAsItIs, [](Calls &call) {
        call.subject->mSecond.Assign(&call.world.window);
        for (uint32_t view : {0xa001u, 0xa003u, 0xa004u, 0xa005u, 0xa006u, 0xa007u, 0xa008u, 0xa009u, 0xa00au, 0xa00bu}) {
            for (uint32_t isMotive : {1u, 0u, 0x100u})
                Log(X(view) + " " + N(call.Rva<bool>(0x6228bb, view, 0xa3u, 104u, isMotive)));
        }
        LogState(call);
    });
}

DIFF_TEST(TSPanelMotives_Refresh, 0x622e65)
{
    MotivesStands stands;
    const std::pair<const char *, Tweak> kinds[] = {
        {"nobody's kind", kAsItIs},
        {"toddler", [](MotivesWorld &w) { w.sim.is[38] = w.sim.is[40] = true; }},
        {"child", [](MotivesWorld &w) { w.sim.is[38] = w.sim.is[41] = true; }},
        {"adult", [](MotivesWorld &w) { w.sim.is[38] = w.sim.is[44] = true; }},
        {"pet", [](MotivesWorld &w) { w.sim.is[46] = true, w.sim.bodyKind = 8; }},
        {"young pet", [](MotivesWorld &w) { w.sim.is[46] = w.sim.is[47] = true, w.sim.bodyKind = 2; }},
    };
    const std::pair<const char *, Tweak> others[] = {
        {"", kAsItIs},
        {", Servo", [](MotivesWorld &w) { w.sim.marker = 0xd07b9ce9; }},
        {", PlantSim", [](MotivesWorld &w) { w.sim.data[0x54] = 0x100; }},
        {", familiar", [](MotivesWorld &w) { w.sim.bodyKind = 8, w.sim.data[0x9b] = 0x42; }},
        {", Servo without the expansion", [](MotivesWorld &w) { w.sim.marker = 0xd07b9ce9, w.SetOptions(0xfffffff7); }},
    };
    for (bool shown : {true, false}) {
        for (const auto &[kind, tweak] : kinds) {
            for (const auto &[other, more] : others) {
                CompareMotives(ctx, std::string(kind) + other, "answer", [&](MotivesWorld &w) {
                    tweak(w), more(w);
                    for (const auto &view : w.views) view->flags = shown ? 1 : 0;
                }, [&](Calls &call) {
                    call.Attach(&call.world.window);
                    call.Face<void>(8, 4);
                    for (const auto &view : call.world.views) Log(view->name + " " + N(view->flags & 1));
                    Log("answer");
                });
            }
        }
    }
    const std::pair<const char *, Tweak> without[] = {
        {"no globals", [](MotivesWorld &w) { w.cells.Set(0x10cc288, nullptr); }},
        {"no bridge", [](MotivesWorld &w) { w.bridgeObj = nullptr; }},
        {"nobody selected", [](MotivesWorld &w) { w.selected = nullptr; }},
        {"a missing view", [](MotivesWorld &w) { w.window.children.erase(w.window.children.begin() + 3); }},
    };
    for (const auto &[what, tweak] : without) {
        CompareMotives(ctx, what, "answer", [&](MotivesWorld &w) { w.sim.is[38] = true, tweak(w); }, [](Calls &call) {
            call.Attach(&call.world.window);
            call.Rva<void>(0x622e65);
            Log("answer");
        });
    }
    CompareMotives(ctx, "no window", "answer", kAsItIs, [](Calls &call) {
        call.Rva<void>(0x622e65);
        Log("answer");
    });
}

DIFF_TEST(TSPanelMotives_Messages, 0x622b6e)
{
    MotivesStands stands;
    const std::pair<const char *, Tweak> variants[] = {
        {"as it is", kAsItIs},
        {"hidden", [](MotivesWorld &w) { w.window.flags = 0; }},
        {"in a hidden window", [](MotivesWorld &w) { w.window.parent = w.views[0].get(), w.views[0]->flags = 0; }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareMotives(ctx, what, "answer ", [&](MotivesWorld &w) { w.sim.is[38] = true, tweak(w); }, [](Calls &call) {
            call.subject->mSecond.Assign(&call.world.window);
            for (uint32_t id : {0x4c4f2887u, 0x326eea86u, 0x4c4f2888u, 0x12345u}) {
                for (const auto &view : call.world.views) view->flags ^= call.world.window.flags & 1;
                Log(X(id));
                Log("answer " + N(call.Message(&call.world.window, id)));
                Log("answer without a window " + N(call.Message(nullptr, id)));
            }
        });
    }
}

DIFF_TEST(TSPanelMotives_Slot10, 0x623223)
{
    MotivesStands stands;
    for (bool shown : {true, false}) {
        CompareMotives(ctx, "one of the two", "view0xa001.", [&](MotivesWorld &w) {
            for (const auto &view : w.views) view->flags = shown ? 1 : 0;
        }, [](Calls &call) {
            call.Face<void>(8, 10, 1u); // no window yet
            call.subject->mSecond.Assign(&call.world.window);
            for (uint32_t first : {1u, 1u, 0u, 0xabcdef01u, 0xabcdef00u}) {
                Log("first " + X(first));
                call.Face<void>(8, 10, first);
            }
        });
    }
}

DIFF_TEST(TSMotiveSimKinds, 0x54b290)
{
    MotivesStands stands;
    MotivesWorld world(ctx);
    const auto compare = [&](uint32_t rva, const char *what, void *person) {
        const bool original = CallFree<bool>(ctx, Route::kOriginal, rva, person);
        const bool ours = CallFree<bool>(ctx, Route::kOurs, rva, person);
        ++ctx.cases;
        if (original != ours) ctx.Fail("0x%x, %s: %d, ours %d", rva, what, original, ours);
        return original;
    };
    int servos = 0, familiars = 0;
    for (uint32_t options : {0xffffffffu, 0x00010008u, 0x00010000u, 0x8u, ~0x00010008u}) {
        world.SetOptions(options);
        for (uint32_t marker : {0xd07b9ce9u, 0xd07b9ce8u, 0u}) {
            world.sim.marker = marker;
            servos += compare(0x54b290, "a Sim", &world.sim);
        }
        for (uint32_t kind : {1u, 2u, 4u, 8u, 15u}) {
            for (uint32_t breed : {0x42u, 0x41u, 0u, 0x142u}) {
                world.sim.bodyKind = kind;
                world.sim.data[0x9b] = breed;
                familiars += compare(0x54b3e0, "a Sim", &world.sim);
            }
        }
        compare(0x54b290, "nobody", nullptr);
        compare(0x54b3e0, "nobody", nullptr);
    }
    ++ctx.cases;
    if (servos != 3 || familiars != 6) ctx.Fail("%d Servos and %d familiars in the original", servos, familiars);
}

// A neighbour is a familiar as its person is, when it is on the lot, and else by its own attributes.
DIFF_TEST(TSMotiveSimKinds_FamiliarNeighbor, 0x54b330)
{
    MotivesStands stands;
    MotivesWorld world(ctx);
    Obj people{"people"}, neighbor{"neighbor"};
    bool isOnLot = false;
    uint32_t species = 0, breed = 0;
    world.globals.On<26, 0>([&](const uint32_t *) { return U(&people); });
    people.On<43, 1>([&](const uint32_t *a) { return isOnLot && a[0] == 0x7654321 ? U(&world.sim) : 0u; });
    neighbor.On<15, 0>([](const uint32_t *) { return 0x7654321u; });
    neighbor.On<16, 1>([&](const uint32_t *a) { return 0xabcd0000u | (a[0] == 0x9b ? breed : 0u); });
    neighbor.On<19, 0>([&](const uint32_t *) { return species; });
    uint32_t familiars[2] = {};
    const auto compare = [&](void *asked) {
        const bool original = CallFree<bool>(ctx, Route::kOriginal, 0x54b330, asked);
        const bool ours = CallFree<bool>(ctx, Route::kOurs, 0x54b330, asked);
        ++ctx.cases;
        if (original != ours) ctx.Fail("species %u breed 0x%x: %d, ours %d", species, breed, original, ours);
        return original;
    };
    for (uint32_t options : {0xffffffffu, 0x00010008u, 0x00010000u, 0x8u, ~0x00010000u}) {
        world.SetOptions(options);
        for (uint32_t kind : {1u, 2u, 4u, 8u, 15u}) {
            for (uint32_t each : {0x42u, 0x41u, 0u, 0x142u}) {
                for (bool onLot : {false, true}) {
                    // What the other of the two says must not count.
                    isOnLot = onLot;
                    species = onLot ? 15 - kind : kind;
                    breed = onLot ? 0x42 - each : each;
                    world.sim.bodyKind = onLot ? kind : 15 - kind;
                    world.sim.data[0x9b] = uint16_t(onLot ? each : 0x42 - each);
                    familiars[onLot] += compare(&neighbor);
                }
            }
        }
        compare(nullptr);
    }
    ++ctx.cases;
    if (familiars[0] != 6 || familiars[1] != 6) ctx.Fail("%u and %u familiars in the original", familiars[0], familiars[1]);
}
