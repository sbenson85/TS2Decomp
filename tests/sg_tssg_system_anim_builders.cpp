// Differential tests for the procedural animation builders (src/sg/cTSSGSystemInit.cpp): 0x3a27f0 BuildClockAnimation and
// 0x3a25e0 BuildPlatformAnimation, which AddProceduralAnimations (0x248f90) adds to the animation system.
//
// The director's framework is an svcfx fake (slot 3: the object of a class id written through the out pointer, or nothing;
// its answer drawn, the builders ignore it); every fetch of the framework logs a marker, so each fetch is ordered against
// the releases around it. The animation, its track, the channels and their virtual bases are wide fakes
// (tests/sg_tssg_wide.h: a channel's virtual-base table at +4, entry 1 its base); the driver is a block whose
// virtual-base table pointer is at +0 (entry 1 the base it is released through, entry 2 the one the channel is driven by).
// Names and bones are logged by their text. Drawn: the animation written by the framework or left in *out as it was, a
// second channel (the clock) that is another object or the same one, the driver present or null, the framework's answer
// and the platform flag (one, zero, other low bytes). Compared: the event log, every fake's count, *out and the result.
// Not drawn: a null animation, track or channel (both sides call through null; the original tests none of them).
#include "difftest.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "sg/cTSSGSystem.h"

#include <cstdint>
#include <random>

namespace {

using namespace svcfx;
using sgwide::W;

constexpr uint32_t kAnimationClass = 0xfb00791d, kTrackClass = 0xa9de45ba, kChannelClass = 0xcc3504e1,
                   kDriverClass = 0x1b115b24;
constexpr uint32_t kDriverTag = 0x6d000000, kOutTag = 0x6e000000;
enum : uint32_t { evFramework = 0x91, evUnknownClass = 0x92 };

enum : unsigned { fFramework = 0 };
enum : unsigned { wAnimation = 0, wOldAnimation, wTrack, wChannel1, wChannel2, wChannelBase1, wChannelBase2, wDriverBase,
                  wDriverDrive };

// The driver: its virtual-base table pointer at +0.
struct DriverBlock {
    int32_t *vbt;
    int32_t table[3];
};
DriverBlock gDriver;
void *gOut; // the builders' out pointer (registered: logged as kOutTag)

struct Draw {
    bool writeAnimation; // else *out stays (the old animation)
    bool sameChannel;    // the clock's second channel is the first one again
    bool driver;
    uint32_t answer;
};
Draw gD;
int gChannelCalls;

uint32_t Make(Obj *, uint32_t *args) // framework slot 3 (class, iid, &out)
{
    const uint32_t clsid = args[0];
    if (clsid == kAnimationClass) {
        if (gD.writeAnimation) sgwide::Out(args, 2, P(&W(wAnimation)));
    } else if (clsid == kTrackClass) {
        sgwide::Out(args, 2, P(&W(wTrack)));
    } else if (clsid == kChannelClass) {
        sgwide::Out(args, 2, P(&W(gChannelCalls++ && !gD.sameChannel ? wChannel2 : wChannel1)));
    } else if (clsid == kDriverClass) {
        sgwide::Out(args, 2, gD.driver ? P(&gDriver) : 0u);
    } else {
        Ev(evUnknownClass);
    }
    return gD.answer;
}
void OnFramework() { Ev(evFramework); }

void Wire()
{
    F(fFramework).Set(3, "ddp", 0u, &Make);
    for (unsigned w : {wAnimation, wOldAnimation}) {
        W(w).Set(0, "p"), W(w).text[0] = 1; // the name
        W(w).Set(3, "d");                   // a float by value: its bits
        W(w).Set(14, "d");
        W(w).Set(18, "p");
    }
    W(wTrack).Set(8, "p"), W(wTrack).text[8] = 1;
    W(wTrack).Set(9, "d");
    W(wTrack).Set(10, "p");
    for (unsigned w : {wChannel1, wChannel2}) W(w).Set(0, "d");
    W(wChannel1).Base(1, &W(wChannelBase1));
    W(wChannel2).Base(1, &W(wChannelBase2));
    for (unsigned w : {wChannelBase1, wChannelBase2}) {
        W(w).Set(7, "pd");
        W(w).Set(9, "p"), W(w).text[9] = 1; // the bone
    }
    gDriver.vbt = gDriver.table;
    gDriver.table[0] = 0;
    gDriver.table[1] = int32_t(P(&W(wDriverBase)) - P(&gDriver));
    gDriver.table[2] = int32_t(P(&W(wDriverDrive)) - P(&gDriver));
}

void DrawCase(std::mt19937 &gen)
{
    gD.writeAnimation = gen() % 4 != 0;
    gD.sameChannel = gen() % 3 == 0;
    gD.driver = gen() % 4 != 0;
    const uint32_t answers[] = {0, 1, 0x100};
    gD.answer = answers[gen() % 3];
}

template <class Run> void Compare(difftest::Context &ctx, const char *what, uint32_t seed, Run run)
{
    Blob outcome[2];
    for (int side = 0; side < 2; ++side) {
        ResetAll();
        sgwide::ResetWide();
        Wire();
        AddRange(&gDriver, sizeof(gDriver), kDriverTag);
        AddRange(&gOut, sizeof(gOut), kOutTag);
        gOut = &W(wOldAnimation);
        gChannelCalls = 0;
        ctx.Mark(side ? "ours" : "original");
        const uint8_t result = run(side == 0);
        Blob b = gEv;
        b.push_back(0xeeee);
        b.push_back(result);
        b.push_back(Norm(P(gOut)));
        CaptureFakes(b);
        sgwide::CaptureWide(b);
        outcome[side] = b;
    }
    Same(ctx, outcome[0], outcome[1], what, seed);
}

struct FrameworkMarker {
    void (*saved)() = gOnDirectorFramework;
    FrameworkMarker() { gOnDirectorFramework = &OnFramework; }
    ~FrameworkMarker() { gOnDirectorFramework = saved; }
};

} // namespace

// 0x3a27f0 BuildClockAnimation(out): the hour and minute channels driven by one driver.
DIFF_TEST(sg_tssg_system_build_clock_animation, 0x3a27f0)
{
    AllocatorScope allocator;
    Globals globals;
    gFrameworkIndex = fFramework;
    FrameworkMarker marker;
    auto original = ctx.Original<uint8_t(__cdecl *)(void **)>(0x3a27f0);
    for (uint32_t seed = 0; seed < 96; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x3a27f0u);
        DrawCase(gen);
        Compare(ctx, "build_clock_animation", seed, [&](bool useOriginal) {
            return useOriginal ? original(&gOut) : nTSSG::BuildClockAnimation(&gOut);
        });
    }
}

// 0x3a25e0 BuildPlatformAnimation(flag, out): the platform channel of kind 2 or 3 by the flag's low byte.
DIFF_TEST(sg_tssg_system_build_platform_animation, 0x3a25e0)
{
    AllocatorScope allocator;
    Globals globals;
    gFrameworkIndex = fFramework;
    FrameworkMarker marker;
    auto original = ctx.Original<uint8_t(__cdecl *)(uint32_t, void **)>(0x3a25e0);
    const uint32_t flags[] = {0, 1, 0x100, 0xff, 0x80000001u}; // the builder reads the low byte only
    for (uint32_t seed = 0; seed < 96; ++seed) {
        std::mt19937 gen(seed * 104729u + 0x3a25e0u);
        DrawCase(gen);
        const uint32_t flag = flags[seed % std::size(flags)];
        Compare(ctx, "build_platform_animation", seed, [&](bool useOriginal) {
            return useOriginal ? original(flag, &gOut) : nTSSG::BuildPlatformAnimation((flag & 0xff) != 0, &gOut);
        });
    }
}
