// Differential tests for nTSSG::cAnimatable's stop slots (src/sg/AnimatableStop.cpp): slot 36 StopTrack (0x26be70) and
// slot 32 StopAnimations (0x278b30). Hook shape: the original runs on the same fakes as ours.
//
// The object is a wide fake (tests/sg_tssg_wide.h): the bodies read only its vtable (slots 23, 36, 40, 41, 42, logging
// fakes here) and its virtual-base table (word 2 the owner). Everything they meet is a wide fake: the owner, its sim
// object and stack, the app singleton (cell 0x10cc288: the string tables and the object list), the target, its model,
// the model's node and animated faces, the clock, the sim, the sim objects, the target's definition and the catalogue
// entry, the tracks and their controllers. Stood in on both sides (ours): 0x1d0df0 (cTSString's loading constructor,
// texts of at most 15 characters so the image's string code never allocates) and 0xae5140 (StartControllerBlend);
// each logs its arguments.
//
// Compared after each run: the event log (calls with their arguments, the references counted on every fake), the
// result, the frees (count and sorted sizes), the fakes and the cell.
//
// Narrowings (written down, docs/lane/test.md): the throws (int16 0x17, 0x1c, 0x41, 8, 0x4a) are not run, the harness
// cannot catch them; the cases stay off them (the target, the model and its animated face, the second sim object and its
// holder exist, a list index is inside the sim's list, a list name comes with a sim object). 0x1d0df0's table and entry
// are compared in their low 16 bits and its flags in the low byte: the constructor takes them as uint16 / uint8.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/cRZString.h"
#include "sg/AnimatablePlayback.h"
#include "sg/SGUtilities.h"
#include "ts/cTSString.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>

namespace {

using namespace svcfx;
using nTSSG::cAnimatablePlaybackBodies;
using sgwide::W;

constexpr uint32_t kCells[] = {kAppCell};
constexpr char kCellKinds[] = "p";

enum : uint32_t { evStand = 0x81 };

uint32_t Al(uint32_t v) { return 0xabcd0000u | v; }
uint32_t Junk16(uint32_t v) { return 0x5a5a0000u | (v & 0xffffu); }
uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
uint32_t Pick(std::mt19937 &gen, std::initializer_list<uint32_t> values) { return values.begin()[gen() % values.size()]; }

// ---- StartControllerBlend (both sides) ----
bool __cdecl StandBlend(uint32_t tick, void *controller, int32_t mode, float blend, uint32_t a5, float a6)
{
    Ev(evStand), Ev(0xae5140), Ev(tick), Ev(Norm(P(controller))), Ev(uint32_t(mode)), Ev(Bits(blend)), Ev(a5),
        Ev(Bits(a6));
    return true;
}

// =====================================================================================================================
// Slot 36 StopTrack
// =====================================================================================================================
enum : unsigned { sThis = 0, sTrack, sController, sEnd };

struct StopDraw {
    uint32_t kinds[2];
    uint32_t stopping;
    uint32_t tick, blend;
};
StopDraw gS;
unsigned gKindCalls;

uint32_t TrackKind(sgwide::Wide *, uint32_t *) { return gS.kinds[gKindCalls++ & 1]; }

void WireStop()
{
    gKindCalls = 0;
    W(sTrack).Set(31, 0, 0u, &TrackKind);
    W(sTrack).Set(33, 0, &W(sController));
    W(sController).Set(60, 0, gS.stopping);
    W(sController).Set(7, "ddd");
}

void DrawStop(std::mt19937 &gen)
{
    const uint32_t kindPicks[] = {7, 9, 8, 6, 0, 0x107, 0x109, 0xffffffffu};
    for (uint32_t &k : gS.kinds) k = kindPicks[gen() % 8];
    if (gen() % 2) gS.kinds[1] = gS.kinds[0];
    gS.stopping = Pick(gen, {Al(0), Al(0), Al(1), 0x100, 0x1ff00, 0x2});
    gS.tick = gen();
    const uint32_t blends[] = {0x00000000u, 0x80000000u, 0x7fc00000u, 0xffc00000u, 0x00000001u, 0x80000001u,
                               0x3f800000u, 0x428c0000u, 0x43695555u, 0xbf800000u, 0x7f800000u, 0xff800000u};
    gS.blend = blends[gen() % 12];
    if (gen() % 4 == 0) gS.blend = gen();
}

} // namespace

// 0x26be70 StopTrack: the controller already stopping or not (al, junk above); the kind 7, 9 or another, answered
// differently on its two calls; the fade above 0 (blend), 0, -0, NaN, denormals, negative, infinite.
DIFF_TEST(sg_animatable_stop_track, 0x26be70)
{
    Globals globals;
    shape::StandIn blend{0xae5140, &nGZSceneGraph::StartControllerBlend, &StandBlend};
    using Fn = void(__thiscall *)(void *, void *, uint32_t, float);
    auto original = ctx.Original<Fn>(0x26be70);
    gEv.reserve(1 << 14);
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x26be70u);
        DrawStop(gen);
        float blendValue;
        std::memcpy(&blendValue, &gS.blend, 4);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            sgwide::ResetWide();
            WireStop();
            ctx.Mark(side ? "ours" : "original");
            if (side == 0)
                original(&W(sThis), &W(sTrack), gS.tick, blendValue);
            else
                cAnimatablePlaybackBodies::StopTrack(&W(sThis), nullptr, &W(sTrack), gS.tick, blendValue);
            Blob b = gEv;
            b.push_back(0xeeee);
            b.push_back(gKindCalls);
            CaptureFakes(b);
            sgwide::CaptureWide(b);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], "stop_track", seed);
    }
}

namespace {

// =====================================================================================================================
// Slot 32 StopAnimations
// =====================================================================================================================
constexpr unsigned kTracks = 16;
enum : unsigned {
    wThis = 0,
    wOwner,
    wOwnerSim,
    wStack,
    wMgr,
    wObjects,
    wTables,
    wTarget,
    wModel,
    wModelUnk,
    wModelNode,
    wAnimated,
    wAnimatedUnk,
    wClockOwner,
    wClock,
    wSim,
    wSimSub,
    wSimObject,
    wHolder,
    wSimObject2,
    wDef,
    wGroup,
    wDef70,
    wCatalogue,
    wCat70,
    wTrack,                           // kTracks
    wController = wTrack + kTracks,   // kTracks
    wEnd = wController + kTracks,
};
static_assert(wEnd <= sgwide::kWide);

const char *const kNames[] = {"", "walk", "WALK", "Walk2", "run", "a_idle_loop", "wAlK"}; // test text (short: in place)
constexpr unsigned kNameCount = sizeof(kNames) / sizeof(kNames[0]);

struct Draw {
    uint8_t op[0x10];
    uint32_t id, stack3, stack5;
    uint32_t simObject, holder, simObject2;
    uint32_t tick, table, simSub, listCount, listValue;
    uint32_t count;
    uint32_t group[kTracks], name[kTracks], kind[kTracks], sub[kTracks];
    uint32_t mayRemove[kTracks], channel[kTracks], side[kTracks], stopping[kTracks];
    uint32_t auxName, auxValue[4], listName, lookWrite, lookName[4], lookOk;
    uint32_t loadText[8];
    uint32_t s, x, def70, g1, g2, g3;
};
Draw gD;
unsigned gLoads, gTries, gLooks;

// ---- customs ----
void Write(uint32_t string, unsigned which) { reinterpret_cast<cRZString *>(uintptr_t(string))->mString.assign(kNames[which]); }
uint32_t StackShort(sgwide::Wide *, uint32_t *args)
{
    return args[0] == 3 ? Junk16(gD.stack3) : args[0] == 5 ? Junk16(gD.stack5) : 0x77u;
}
uint32_t ObjectAt(sgwide::Wide *, uint32_t *args)
{
    if ((args[0] & 0xffff) == (gD.id & 0xffff)) return P(&W(wTarget));
    return gD.holder ? P(&W(wHolder)) : 0u;
}
uint32_t ModelQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 2, P(&W(wModel))), Al(1); }
uint32_t AnimatedQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 1, P(&W(wAnimated))), Al(1); }
uint32_t SimObjectQuery(sgwide::Wide *, uint32_t *args)
{
    return sgwide::Out(args, 1, gD.simObject ? P(&W(wSimObject)) : 0u), 0x4321u;
}
uint32_t SecondSimObjectQuery(sgwide::Wide *, uint32_t *args)
{
    return sgwide::Out(args, 1, gD.simObject2 ? P(&W(wSimObject2)) : 0u), 0x1234u;
}
uint32_t TrackAt(sgwide::Wide *, uint32_t *args) { return args[0] < kTracks ? P(&W(wTrack + args[0])) : 0u; }
uint32_t SimObjectName(sgwide::Wide *, uint32_t *args) // (sim object, kind, &aux, a, b)
{
    if (gD.auxName) Write(args[2], gD.auxName);
    return gD.auxValue[gTries++ & 3];
}
uint32_t ListName(sgwide::Wide *, uint32_t *args) { return Write(args[0], gD.listName), 0u; } // (&name, index)
uint32_t LookUpName(sgwide::Wide *, uint32_t *args) // (index, &name, &aux, value, table)
{
    const unsigned t = gLooks++ & 3;
    if (gD.lookWrite >> t & 1) Write(args[1], gD.lookName[t]);
    return Al(gD.lookOk >> t & 1);
}

// ---- cTSString's loading constructor (both sides) ----
cTSString *__fastcall StandLoadText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                    uint32_t flags, uint32_t type)
{
    Ev(evStand), Ev(0x1d0df0), Ev(table & 0xffff), Ev(entry & 0xffff), Ev(group), Ev(flags & 0xff), Ev(type);
    self->ConstructEmpty();
    self->mString.FromChar(kNames[gD.loadText[gLoads++ & 7]]);
    return self;
}

struct Fixture {
    Globals globals;
    shape::StandIn loadText{0x1d0df0,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(
                                &cTSString::Construct),
                            &StandLoadText};
    shape::StandIn blend{0xae5140, &nGZSceneGraph::StartControllerBlend, &StandBlend};
    Fixture() { globals.SetWord(kAppCell, 0); }
};

void Wire()
{
    gLoads = gTries = gLooks = 0;
    sgwide::Wide &self = W(wThis);
    self.Base(2, &W(wOwner));
    self.Set(23, "pp");
    self.text[23] = 1;
    self.Set(36, "pdd");
    self.Set(40, "pdpdd", 0u, &SimObjectName);
    self.Set(41, "pd", 0u, &ListName);
    self.Set(42, "dppdd", 0u, &LookUpName);

    W(wOwner).Set(120, 0, &W(wOwnerSim));
    W(wOwnerSim).Set(6, 0, &W(wStack));
    W(wOwnerSim).Set(19, "d", 0u, &StackShort);
    W(wStack).Set(7, "ddddddd", Junk16(gD.id));
    W(wMgr).Set(24, 0, &W(wTables));
    W(wMgr).Set(26, 0, &W(wObjects));
    W(wObjects).Set(29, "d", 0u, &ObjectAt);
    W(wTables).Set(14, "d", gD.table);
    W(wTables).Set(19, "d", &W(wCatalogue));

    W(wTarget).Set(9, "ddp", 0u, &ModelQuery);
    W(wTarget).Set(0, "dp", 0u, &SimObjectQuery);
    W(wTarget).Set(61, 0, &W(wDef));

    W(wModel).Base(1, &W(wModelUnk));
    W(wModel).Base(2, &W(wModelNode));
    W(wModel).Set(23, 0, gD.count);
    W(wModel).Set(14, "d", 0u, &TrackAt);
    W(wModel).Set(3, "p");
    W(wModelNode).Set(24, "dpd", 0u, &AnimatedQuery);

    W(wAnimated).Base(1, &W(wAnimatedUnk));
    W(wAnimated).Set(1, "ddddd");
    W(wAnimated).Set(13, 0);
    W(wAnimated).Set(54, 0, &W(wClockOwner));
    W(wClockOwner).Set(14, 0, &W(wClock));
    W(wClock).Set(11, 0, gD.tick);

    W(wSim).Set(26, 0, 0x5a5a5a00u | gD.listCount);
    W(wSim).Set(30, "d", Junk16(gD.listValue));
    W(wSim).Set(20, 0, &W(wSimSub));
    W(wSimSub).Set(38, 0, gD.simSub);
    W(wHolder).Set(0, "dp", 0u, &SecondSimObjectQuery);

    W(wDef).Set(18, 0, &W(wGroup));
    W(wDef).Set(15, "p", gD.s);
    W(wDef).Set(73, 0, gD.x);
    W(wDef).Set(70, 0, gD.def70 ? P(&W(wDef70)) : 0u);
    W(wGroup).Set(11, 0, gD.g1);
    W(wDef70).Set(11, 0, gD.g2);
    W(wCatalogue).Set(70, 0, &W(wCat70));
    W(wCat70).Set(11, 0, gD.g3);

    for (unsigned i = 0; i < kTracks; ++i) {
        sgwide::Wide &t = W(wTrack + i);
        t.Base(1, &t);
        t.Set(28, 0, gD.group[i]);
        t.Set(29, 0, P(kNames[gD.name[i]]));
        t.Set(31, 0, gD.kind[i]);
        t.Set(32, 0, gD.sub[i]);
        t.Set(33, 0, &W(wController + i));
        sgwide::Wide &c = W(wController + i);
        c.Set(7, "ddd");
        c.Set(31, 0, gD.mayRemove[i]);
        c.Set(43, 0, gD.channel[i]);
        c.Set(46, 0, gD.side[i]);
        c.Set(60, 0, gD.stopping[i]);
    }
}

uint32_t Bool(std::mt19937 &gen, unsigned oneIn)
{
    const uint32_t v = gen() % oneIn == 0;
    return Pick(gen, {0xabcd0000u, 0x100u, 0u, 0xffffff00u}) | v;
}

void DrawCase(std::mt19937 &gen)
{
    for (uint8_t &b : gD.op) b = uint8_t(gen());
    uint8_t *op = gD.op;
    using Op = nTSSG::StopAnimationsOperands;
    op[Op::kStopKind] = gen() % 2 ? 0 : uint8_t(Pick(gen, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0xff, 0x80, gen()}));
    op[Op::kChannel] = uint8_t(Pick(gen, {0, 0, 0xff, 0x80, 1, 2, 3, 0x7f, gen()}));
    op[Op::kTrackKind] = uint8_t(Pick(gen, {0x80, 0x86, 0x86, 0x81, 0, 0x85, 0x87, gen()}));
    gD.id = gen();
    gD.stack3 = Pick(gen, {0, 0, 1, 0x10000, 0xffff, gen()});
    gD.stack5 = gen();
    if ((gD.stack5 & 0xffff) == (gD.id & 0xffff)) gD.stack5 ^= 1;
    gD.simObject = op[Op::kTrackKind] == 0x80 || gen() % 2;
    gD.holder = 1;
    gD.simObject2 = 1;
    if (!(op[Op::kFlags] & 0x10)) gD.holder = gen() % 2, gD.simObject2 = gen() % 2;
    gD.tick = gen();
    gD.table = gen();
    gD.simSub = gen();
    gD.listCount = 1 + gen() % 255;
    if (op[Op::kFlags] & 4) {
        const uint16_t index = uint16_t(gen() % 2 ? gD.listCount - 1 : gen() % gD.listCount);
        std::memcpy(op + Op::kNameIndex, &index, 2);
    }
    gD.listValue = gen();
    gD.count = Pick(gen, {0, 1, 2, 3, 5, 8, 9, 13, 16, 16});
    const uint32_t nameIndex = gen() % kNameCount;
    for (unsigned i = 0; i < kTracks; ++i) {
        gD.group[i] = Pick(gen, {0, 1, 0, 1, 0x20000000u, 0xe0000001u, 2, 0x10000001u, 0x10000000u, gen()});
        gD.name[i] = gen() % 3 ? nameIndex : gen() % kNameCount;
        gD.kind[i] = Pick(gen, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 3, 4, 5, 6, 0x107});
        gD.sub[i] = Pick(gen, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, gen()});
        gD.mayRemove[i] = Bool(gen, 2);
        gD.channel[i] = Pick(gen, {0, 1, 2, 3, 4, 5, 0xffffffffu, gen()});
        gD.side[i] = Bool(gen, 2);
        gD.stopping[i] = Bool(gen, 4);
    }
    gD.auxName = gen() % kNameCount;
    for (uint32_t &v : gD.auxValue) v = gen();
    gD.listName = gen() % 3 ? nameIndex : gen() % kNameCount;
    gD.lookWrite = gen() & 15;
    for (uint32_t &n : gD.lookName) n = gen() % 3 ? nameIndex : gen() % kNameCount;
    gD.lookOk = gen() % 3 == 0 ? 0 : gen() & 15;
    for (uint32_t &t : gD.loadText) t = gen() % 2 ? 0 : gen() % 3 ? nameIndex : gen() % kNameCount;
    gD.s = gen(), gD.x = gen(), gD.def70 = gen() % 3 != 0, gD.g1 = gen(), gD.g2 = gen(), gD.g3 = gen();
}

} // namespace

// 0x278b30 StopAnimations: stop kinds 0 (by name) and 1..12 beyond (by kind: kinds 3..6, sub-kinds against the wanted
// one), 0x80, 0xff; channels none, 1..3, negative, with odd and even controller channels; the side from the operand or
// the owner's stack (0 in 16 bits only), both sides; fades none, short, long; the second sim object; names from the
// sim's list (index through it up to its last entry), from the sim object (the four look-ups answering or not), or the
// string tables (0x86 and others, empty answers falling back to the catalogue, the definition's slot 70 null or not);
// names matched case-blind; 0..16 tracks (the list reallocating), held kinds, stopping and removable controllers.
DIFF_TEST(sg_animatable_stop_animations, 0x278b30)
{
    Fixture fixture;
    using Fn = uint32_t(__thiscall *)(void *, void *, const uint8_t *);
    auto original = ctx.Original<Fn>(0x278b30);
    gEv.reserve(1 << 18);
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x278b30u);
        DrawCase(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            sgwide::ResetWide();
            Wire();
            *GameAddress<void *>(kAppCell) = &W(wMgr);
            uint8_t op[sizeof(gD.op)];
            std::memcpy(op, gD.op, sizeof(op));
            ctx.Mark(side ? "ours" : "original");
            difftest::FreeRecorder frees;
            const uint32_t result = side == 0 ? original(&W(wThis), &W(wSim), op)
                                              : cAnimatablePlaybackBodies::StopAnimations(&W(wThis), nullptr, &W(wSim), op);
            frees.Stop();
            Blob b = gEv;
            b.push_back(0xeeee);
            b.push_back(result);
            b.push_back(uint32_t(frees.Count()));
            size_t sizes[256];
            const size_t n = frees.SortedSizes(sizes, 256);
            for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
            b.push_back(frees.Overflowed());
            b.push_back(gLoads), b.push_back(gTries), b.push_back(gLooks);
            for (unsigned i = 0; i < sizeof(op); ++i) b.push_back(op[i]);
            CaptureFakes(b);
            sgwide::CaptureWide(b);
            svcfx::DumpCells(b, kCells, kCellKinds);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], "stop_animations", seed);
    }
}
