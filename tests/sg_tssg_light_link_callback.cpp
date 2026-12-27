// Differential test for nTSSG::cTSSGSystem::LightLinkCallback 0x255780 (src/sg/cTSSGSystemShaders.cpp): mAnimTimer's
// callback, given the ticks the timer advanced (hook shape: the image's body and ours run against the same fakes).
//
// The world (tests/sg_tssg_wide.h fakes): the simulator face GetCachedSimulator 0x20df9a answers (null or a fake whose
// slot 52 takes the ticks), the scene graph system's cell 0x10cc458 (set, or null and filled by the framework 0x10c9378's
// slot 5 GetSystemService, which answers the system or nothing; the held reference is released), the system's slot 16
// (the ticks; it may clear the cell, so the second lookup goes back to the framework) and slot 32 (its helper word, zero
// or not), and the state service GetCachedStateService 0x211da3 answers (a second system fake whose slot 32 is a helper
// whose slot 7 takes the ticks). GetCachedSimulator and GetCachedStateService are stood in on both sides.
//
// Compared after each run: the event log (every fake call with its arguments), the cell and every fake's reference
// count.
// Narrowed: when the system's helper word is non-zero the state service's helper is used unchecked; the fixture always
// gives one (in the game both getters reach the same system, whose word was just tested). When the system's slot 16
// clears the cell the framework always answers again (the original calls slot 32 of the result unchecked).
#include "code_patch.h"
#include "difftest.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "rz/StaticGetters2.h"
#include "sg/SgSystemService.h"
#include "sg/cTSSGSystem.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace {

using namespace svcfx;
using nTSSG::cTSSGSystem;
using sgwide::W;
using sgwide::Wide;

constexpr uint32_t kSystemCell = 0x10cc458;
constexpr uint32_t kFrameworkCell = 0x10c9378;
enum : unsigned { wSim = 0, wSystem, wFramework, wState, wHelper, wSystem2 };

struct World {
    bool simNull;
    bool cellSet;        // the cell starts holding wSystem
    bool serviceNull;    // the framework answers nothing (first lookup only)
    bool clearCell;      // the system's slot 16 clears the cell
    uint32_t helperWord; // the system's slot 32 answer
    int32_t delta;
} gWorld;
unsigned gServiceCalls;

void *__cdecl StandSimulator() { return gWorld.simNull ? nullptr : &W(wSim); }
void *__cdecl StandState() { return &W(wState); }

// The framework's GetSystemService(first, second, out): the system (wSystem first, wSystem2 after the cell was cleared),
// counted, or nothing on the first call when the seed says so.
uint32_t GetService(Wide *, uint32_t *args)
{
    void *const out = reinterpret_cast<void *>(uintptr_t(args[2]));
    const unsigned call = gServiceCalls++;
    if (call == 0 && gWorld.serviceNull) return 0;
    Wide &system = call == 0 ? W(wSystem) : W(wSystem2);
    ++system.refs;
    const void *const found = &system;
    std::memcpy(out, &found, sizeof found);
    return 1;
}
uint32_t Advance(Wide *, uint32_t *)
{
    if (gWorld.clearCell) ts2_rva_10cc458 = nullptr;
    return 0;
}

void Wire()
{
    gServiceCalls = 0;
    W(wSim).Set(52, "d");
    W(wFramework).Set(5, "ddp", 0u, &GetService);
    for (unsigned s : {unsigned(wSystem), unsigned(wSystem2)}) {
        W(s).Set(16, "d", 0u, &Advance);
        W(s).Set(32, 0, gWorld.helperWord);
    }
    W(wState).Set(32, 0, &W(wHelper));
    W(wHelper).Set(7, "d");
}

void DrawWorld(std::mt19937 &gen)
{
    World &w = gWorld;
    w.simNull = gen() % 4 == 0;
    w.cellSet = gen() % 2 == 0;
    w.serviceNull = !w.cellSet && gen() % 3 == 0;
    w.clearCell = gen() % 4 == 0;
    w.helperWord = gen() % 2 ? 0u : gen() % 2 ? 1u : uint32_t(gen());
    const unsigned d = gen() % 4;
    w.delta = d == 0 ? 0 : d == 1 ? 1 : d == 2 ? -int32_t(gen() % 100) : int32_t(gen());
}

struct Fixture {
    AllocatorScope allocator;
    Globals globals;
    shape::StandIn simulator{0x20df9au, &GetCachedSimulator, &StandSimulator};
    shape::StandIn state{0x211da3u, &nTSSG::GetCachedStateService, &StandState};
    Fixture()
    {
        globals.Set(kFrameworkCell, &W(wFramework));
        globals.SetWord(kSystemCell, 0);
    }
};

} // namespace

DIFF_TEST(sg_tssg_light_link_callback, 0x255780)
{
    Fixture fixture;
    auto original = ctx.Original<void(__cdecl *)(int32_t)>(0x255780);
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x255780u);
        DrawWorld(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            sgwide::ResetWide();
            Wire();
            ts2_rva_10cc458 = gWorld.cellSet ? &W(wSystem) : nullptr;
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) original(gWorld.delta);
            else cTSSGSystem::LightLinkCallback(gWorld.delta);
            Blob &b = outcome[side];
            b = gEv;
            b.push_back(0xeeee);
            b.push_back(Norm(uint32_t(reinterpret_cast<uintptr_t>(ts2_rva_10cc458))));
            b.push_back(gServiceCalls);
            sgwide::CaptureWide(b);
        }
        Same(ctx, outcome[0], outcome[1], "light_link_callback", seed);
    }
}
