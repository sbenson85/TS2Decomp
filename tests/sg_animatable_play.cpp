// Differential test for nTSSG::cAnimatable's play slot (src/sg/AnimatablePlay.cpp): slot 30 PlayAnimation (0x277cf0).
// Hook shape: the original runs on the same fakes as ours.
//
// The object is a wide fake (tests/sg_tssg_wide.h): its vtable (slots 23, 36, 40..43, logging fakes here), its
// virtual-base table (word 2 the owner, word 3 the track list) and the members at +0x144..+0x15c, which fall in the fake's
// ret[65..77] words (slots the object never answers): two ticks, two event words and a cRZString constructed there for
// each run. Everything else is a wide fake: the owner, its sim object and stack, the app singleton (cell 0x10cc288: the
// string tables and the object list), the state service (cell 0x10cc458), its clock, the sim, the sim objects, the track
// list, the started node and its animated face, the framework, the new or kept track and its controller, the lot and the
// object pool (cell 0x10f9070). The track list's slot 0 takes 26 arguments, beyond the wide fakes' 7: it is a hand-made
// fake (StartTrack below) logging each argument by kind, the values behind its in-pointers (the target, the chosen
// value) and writing its out-arguments (the started value, the settings text). Stood in on both sides (ours): 0x1ae18d
// (the framework getter), logging.
//
// Compared after each run: the event log (calls with their arguments, the references counted on every fake), the
// result, the frees (count and sorted sizes), the operand bytes, the members (and the member string's text), the fakes,
// the cells (the three objects and the id counter 0x10cca44).
//
// Narrowings (written down, docs/lane/test.md): the throws (int16 0x41, 0x42, 8, 0x73, 0x43, 0x17 and the state
// service's code) are not run, the harness cannot catch them; the cases stay off them (the animated face and the sim
// object exist, a list index is inside the sim's list, the chosen value is not 0, every name written is not empty, a
// kept track's object exists, the state service's code is negative). The bools the original pushes in words it only
// partly writes (the start's side, speed match and flag 3) are compared in their low byte. Texts are at most 15
// characters (the image's string code never allocates). The state service's slot 28 is not shown its code word's value
// on entry: the original leaves a reused stack word there (the sim, or the pool's vtable entry address), and the game's
// slot 28 (cTSSGSystem::PlayCinematic, 0x250530) writes the word before it reads it.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/AnimatablePlayback.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <utility>

namespace {

using namespace svcfx;
using nTSSG::cAnimatablePlaybackBodies;
using sgwide::W;
using Op = nTSSG::PlayAnimationOperands;
using Members = nTSSG::AnimatablePlaybackMembers;

constexpr uint32_t kStateCell = 0x10cc458, kPoolCell = 0x10f9070, kCounterCell = 0x10cca44;
constexpr uint32_t kCells[] = {kAppCell, kStateCell, kPoolCell, kCounterCell};
constexpr char kCellKinds[] = "pppd";

enum : uint32_t { evStand = 0x81, evStart = 0x82, evMember = 0x83 };

uint32_t Al(uint32_t v) { return 0xabcd0000u | v; }
uint32_t Junk16(uint32_t v) { return 0x5a5a0000u | (v & 0xffffu); }
uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
float Float(uint32_t v)
{
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t Pick(std::mt19937 &gen, std::initializer_list<uint32_t> values) { return values.begin()[gen() % values.size()]; }

enum : unsigned {
    wThis = 0,
    wOwner,
    wOwnerSim,
    wStack,
    wMgr,
    wObjects,
    wObject,
    wTables,
    wState,
    wStateClock,
    wClock,
    wSim,
    wSimSub,
    wSimObject,
    wOther,
    wList,
    wNode,
    wFace,
    wFramework,
    wTrack,
    wTrackUnk,
    wController,
    wAnimated,
    wAnimatedUnk,
    wMatch,
    wP,
    wLot,
    wPool,
    wQ,
    wEnd,
};
static_assert(wEnd <= sgwide::kWide);

const char *const kNames[] = {"walk", "WALK", "Walk2", "run", "a_idle_loop", "wAlK", "sit_2", "a"}; // short: in place
constexpr unsigned kNameCount = sizeof(kNames) / sizeof(kNames[0]);

struct Draw {
    uint8_t op[0x14];
    uint32_t id, keptTrack, counter;
    uint32_t stack[6];
    uint32_t target;
    uint32_t simObject139, other, otherTable;
    uint32_t tick, table, simSub, listCount, listValue;
    uint32_t auxName, auxValue[4], listName, lookWrite, lookName[4], lookOk, defaultName;
    uint32_t chosen;
    uint32_t trackAsks, stopped, stopping, owner, ended;
    uint32_t m144, m148, m150, m154;
    uint32_t node, started, settings;
    uint32_t sim12, sim5, sim9, sim14;
    uint32_t rate, key, match, matchAt;
    uint32_t p, s, lot, lotKey, q;
    uint32_t event[2], event2[2], trackName;
    uint32_t logs, stateLogs, code;
};
Draw gD;
unsigned gTries, gLooks;

void Write(uint32_t string, unsigned which) { reinterpret_cast<cRZString *>(uintptr_t(string))->mString.assign(kNames[which]); }
void Text(uint32_t p)
{
    for (const char *c = reinterpret_cast<const char *>(uintptr_t(p)); c && *c; ++c) Ev(uint8_t(*c));
    Ev(0x7e57);
}
void StringText(uint32_t string) { Text(P(reinterpret_cast<cRZString *>(uintptr_t(string))->ToChar())); }

// ---- customs ----
uint32_t StackShort(sgwide::Wide *, uint32_t *args) { return args[0] < 6 ? Junk16(gD.stack[args[0]]) : 0x77u; }
uint32_t AnimatedQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 1, P(&W(wAnimated))), Al(1); }
uint32_t SimObjectQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 1, P(&W(wSimObject))), 0x4301u; }
uint32_t SimObjectName(sgwide::Wide *, uint32_t *args) // (sim object, kind, &aux, a, b)
{
    Write(args[2], gD.auxName);
    return gD.auxValue[gTries++ & 3];
}
uint32_t ListName(sgwide::Wide *, uint32_t *args) { return Write(args[0], gD.listName), 0u; } // (&name, index)
uint32_t LookUpName(sgwide::Wide *, uint32_t *args) // (index, &name, &aux, value, table)
{
    const unsigned t = gLooks++ & 3;
    StringText(args[2]);
    const uint32_t ok = gD.lookOk >> t & 1;
    if (ok || (gD.lookWrite >> t & 1)) Write(args[1], gD.lookName[t]);
    return Al(ok);
}
uint32_t DefaultName(sgwide::Wide *, uint32_t *args) // (kind, &aux, sim object, index, &name, table)
{
    StringText(args[1]);
    return Write(args[4], gD.defaultName), 0u;
}
uint32_t MakeTrack(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 2, P(&W(wTrack))), 0u; }
uint32_t KeptTrack(sgwide::Wide *, uint32_t *) { return gD.keptTrack ? P(&W(wTrack)) : 0u; }
uint32_t NextEvent(sgwide::Wide *, uint32_t *args) // (&event, track)
{
    sgwide::Out(args, 0, gD.event[0]);
    *reinterpret_cast<uint32_t *>(uintptr_t(args[0]) + 4) = gD.event[1];
    return 0;
}
uint32_t TakeEvent(sgwide::Wide *, uint32_t *args) // (&event)
{
    Ev(*reinterpret_cast<uint32_t *>(uintptr_t(args[0]))), Ev(*reinterpret_cast<uint32_t *>(uintptr_t(args[0]) + 4));
    sgwide::Out(args, 0, gD.event2[0]);
    *reinterpret_cast<uint32_t *>(uintptr_t(args[0]) + 4) = gD.event2[1];
    return 0;
}
uint32_t StateCode(sgwide::Wide *, uint32_t *args) // (offset, &code)
{
    // The code's value on entry is not compared: the game's slot 28 (cTSSGSystem::PlayCinematic) writes it first.
    sgwide::Out(args, 1, gD.code);
    return 0;
}

// ---- the track list's slot 0 (26 arguments) ----
constexpr char kStartKinds[] = "dpppptddddddlddpddddllppdd";
static_assert(sizeof(kStartKinds) == 27);

uint32_t StartBody(sgwide::Wide *self, uint32_t *args)
{
    Ev(evStart), Ev(self->id);
    for (unsigned i = 0; i < 26; ++i) {
        const uint32_t v = args[i];
        switch (kStartKinds[i]) {
        case 'p': Ev(Norm(v)); break;
        case 't': Text(v); break;
        case 'l': Ev(v & 0xff); break;
        default: Ev(v); break;
        }
    }
    Ev(*reinterpret_cast<uint32_t *>(uintptr_t(args[4])));  // the target
    Ev(*reinterpret_cast<uint32_t *>(uintptr_t(args[15]))); // the chosen value
    sgwide::Out(args, 22, gD.started);
    Write(args[23], gD.settings);
    return gD.node ? P(&W(wNode)) : 0u;
}
template <class Seq> struct StartGen;
template <size_t... I> struct StartGen<std::index_sequence<I...>> {
    static uint32_t __fastcall Fn(sgwide::Wide *self, void *, sgwide::detail::Word<I>... a)
    {
        uint32_t args[] = {a...};
        return StartBody(self, args);
    }
};

// ---- the framework getter (both sides) ----
void *__cdecl StandFramework()
{
    Ev(evStand), Ev(0x1ae18d);
    return &W(wFramework);
}

struct Fixture {
    Globals globals;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    Fixture()
    {
        for (uint32_t cell : kCells) globals.SetWord(cell, 0);
    }
};

cRZString &MemberName() { return *reinterpret_cast<cRZString *>(reinterpret_cast<uint8_t *>(&W(wThis)) + Members::kLastTrackName); }
uint32_t &Member(int offset) { return *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(&W(wThis)) + offset); }
static_assert(offsetof(sgwide::Wide, ret) <= Members::kLastStartTick);
static_assert(Members::kLastTrackName + sizeof(cRZString) <= offsetof(sgwide::Wide, ret) + 4 * sgwide::kSlots);

// The owner's sim object's slot 239 (a warning: text, word), logged like a wide fake's slot.
void *gOwnerSimTable[240];
uint32_t __fastcall Warn(sgwide::Wide *self, void *, const char *text, uint32_t word)
{
    Ev(evCall), Ev(self->id), Ev(239), Ev(2);
    for (const char *c = text; c && *c; ++c) Ev(uint8_t(*c));
    Ev(0x7e57), Ev(word);
    return 0;
}

void Wire()
{
    gTries = gLooks = 0;
    sgwide::Wide &self = W(wThis);
    self.Base(2, &W(wOwner));
    self.Base(3, &W(wList));
    self.Set(23, "pp", gD.chosen);
    self.text[23] = 1;
    self.Set(36, "pdd");
    self.Set(40, "pdpdd", 0u, &SimObjectName);
    self.Set(41, "pd", 0u, &ListName);
    self.Set(42, "dppdd", 0u, &LookUpName);
    self.Set(43, "dppdpd", 0u, &DefaultName);
    Member(Members::kLastStartTick) = gD.m144;
    Member(Members::kLastEventTick) = gD.m148;
    Member(Members::kLastEvent - 4) = 0x5e5e5e5e;
    Member(Members::kLastEvent) = gD.m150;
    Member(Members::kLastEvent2) = gD.m154;
    MemberName().Construct();
    MemberName().mString.assign(kNames[gD.trackName]);

    W(wOwner).Set(120, 0, &W(wOwnerSim));
    W(wOwner).Set(24, "dpd", 0u, &AnimatedQuery);
    W(wOwner).Set(127, 0, gD.logs);
    W(wOwner).Set(34, 0, gD.lot ? P(&W(wLot)) : 0u);
    W(wOwnerSim).Set(0, "dp", 0u, &SimObjectQuery);
    W(wOwnerSim).Set(6, 0, &W(wStack));
    W(wOwnerSim).Set(19, "d", 0u, &StackShort);
    W(wOwnerSim).Set(71, 0, gD.p ? P(&W(wP)) : 0u);
    // Slot 239 is beyond the wide fakes' 192 slots: a private vtable, the fake's own slots then Warn.
    for (unsigned i = 0; i < sgwide::kSlots; ++i) gOwnerSimTable[i] = W(wOwnerSim).table[i];
    gOwnerSimTable[239] = reinterpret_cast<void *>(&Warn);
    W(wOwnerSim).vt = gOwnerSimTable;
    W(wStack).Set(7, "ddddddd", Junk16(gD.target));
    W(wP).Set(47, 0, Junk16(gD.s));
    W(wLot).Set(27, 0, gD.lotKey);
    W(wPool).Set(11, "d", gD.q ? P(&W(wQ)) : 0u);

    W(wMgr).Set(24, 0, &W(wTables));
    W(wMgr).Set(26, 0, &W(wObjects));
    W(wObjects).Set(29, "d", &W(wObject));
    W(wTables).Set(14, "d", gD.table);

    W(wState).Set(52, 0, &W(wStateClock));
    W(wState).Set(55, 0, gD.stateLogs);
    W(wState).Set(29, "d");
    W(wState).Set(28, "dp", 0u, &StateCode);
    W(wStateClock).Base(2, &W(wClock));
    W(wClock).Set(11, 0, gD.tick);

    W(wAnimated).Base(1, &W(wAnimatedUnk));

    W(wSim).Set(18, 0, gD.id);
    W(wSim).Set(19, "d");
    W(wSim).Set(26, 0, 0x5a5a5a00u | gD.listCount);
    W(wSim).Set(30, "d", Junk16(gD.listValue));
    W(wSim).Set(20, 0, &W(wSimSub));
    W(wSim).Set(12, 0, Junk16(gD.sim12));
    // The frame's GetWord1a, GetTreeId and GetNodeIndex take no argument (0x577400 is a plain ret); their results are
    // the track's triple (slot 57).
    W(wSim).Set(5, 0, Junk16(gD.sim5));
    W(wSim).Set(9, 0, Junk16(gD.sim9));
    W(wSim).Set(14, 0, Junk16(gD.sim14));
    W(wSimSub).Set(38, 0, gD.simSub);

    W(wSimObject).Set(121, "d");
    W(wSimObject).Set(139, 0, gD.simObject139);
    W(wSimObject).Set(142, 0, gD.other ? P(&W(wOther)) : 0u);
    W(wOther).Set(61, 0, gD.otherTable);

    sgwide::Wide &list = W(wList);
    list.table[0] = reinterpret_cast<void *>(&StartGen<std::make_index_sequence<26>>::Fn);
    list.Set(15, "d", 0u, &KeptTrack);
    // Slot 29 (0x26fdd0, ret 0x10): the animation, the face's position, the speed and 0.
    list.Set(29, "dddd", gD.match ? P(&W(wMatch)) : 0u);
    list.Set(2, "p");
    list.Set(12, "pp", 0u, &NextEvent);
    list.Set(13, "p", 0u, &TakeEvent);
    W(wMatch).SetFloat(11, 0, Float(gD.matchAt));

    W(wNode).Base(2, &W(wFace));
    W(wFace).SetFloat(40, 0, Float(gD.rate));
    W(wFramework).Set(3, "ddp", 0u, &MakeTrack);

    sgwide::Wide &t = W(wTrack);
    t.Base(1, &W(wTrackUnk));
    for (unsigned slot : {2u, 5u, 6u, 8u, 9u, 10u, 12u, 13u, 15u, 16u, 17u, 19u}) t.Set(slot, "d");
    t.Set(57, "ddd"); // SetTreeFrame (0x2b6d4f, ret 0xc)
    t.Set(3, "d"), t.text[3] = 1;
    t.Set(4, "d"), t.text[4] = 1;
    t.low[12] = 1; // SetInterruptible: bool in a partly written word
    t.low[16] = 1; // SetBlendIn: bool in a partly written word
    t.low[17] = 1; // the speed match: a bool in a partly written word
    t.Set(7, "p");
    t.Set(26, "dp");
    t.Set(29, 0, P(kNames[gD.trackName ^ 1]));
    t.Set(34, 0, gD.key); // GetAnimation (shared 0x2b62ff, plain ret)
    t.Set(41, 0, gD.trackAsks);
    t.Set(33, 0, &W(wController));
    t.Set(47, 0, gD.ended);
    t.Set(48, 0, gD.owner);
    W(wController).Set(32, 0, gD.stopped);
    W(wController).Set(60, 0, gD.stopping);
}

uint32_t Bool(std::mt19937 &gen, unsigned oneIn)
{
    const uint32_t v = gen() % oneIn == 0;
    return Pick(gen, {0xabcd0000u, 0x100u, 0u, 0xffffff00u}) | v;
}

uint32_t Tick(std::mt19937 &gen, uint32_t now)
{
    switch (gen() % 5) {
    case 0: return Members::kNoTick;
    case 1: return now + 0x8c - gen() % 3;   // at and around the limits
    case 2: return now - 0x8c + gen() % 3 - 1;
    case 3: return now + uint32_t(int32_t(gen() % 0x121) - 0x90);
    default: return gen();
    }
}

void DrawCase(std::mt19937 &gen)
{
    for (uint8_t &b : gD.op) b = uint8_t(gen());
    uint8_t *op = gD.op;
    op[Op::kTrackKind] = uint8_t(Pick(gen, {0x80, 0x80, 0x86, 0x81, 0, gen()}));
    op[Op::kChannel] = uint8_t(Pick(gen, {0, 1, 2, 3, 4, 0xff, 0x80, 0x7f, gen()}));
    op[Op::kWeight] = uint8_t(Pick(gen, {0, 1, 50, 99, 100, 101, 0x7f, 0x80, 0xff, gen()}));
    op[Op::kSpeed] = uint8_t(Pick(gen, {0, 1, 32, 0x7f, 0x80, 0xff, gen()}));
    if (gen() % 3 == 0) op[Op::kTargetScope] = 0, op[Op::kTargetId] = op[Op::kTargetId + 1] = 0;
    gD.id = gen() % 2 ? 0 : Pick(gen, {1, 0x40200001u, gen()});
    gD.keptTrack = gen() % 3 != 0;
    gD.counter = Pick(gen, {0, 0xff, 0x1ff, 0xffffffffu, gen()});
    for (uint32_t &s : gD.stack) s = Pick(gen, {0, 0, 1, 0x10000, 0xffff, 0x8000, gen()});
    gD.target = gen();
    gD.simObject139 = Bool(gen, 2);
    gD.other = gen() % 2;
    gD.otherTable = gen();
    gD.tick = gen();
    gD.table = gen();
    gD.simSub = gen();
    gD.listCount = 1 + gen() % 255;
    if (op[Op::kFlags] & 4) {
        const uint16_t index = uint16_t(gen() % 2 ? gD.listCount - 1 : gen() % gD.listCount);
        std::memcpy(op + Op::kNameIndex, &index, 2);
    }
    gD.listValue = gen();
    const uint32_t nameIndex = gen() % kNameCount;
    gD.auxName = gen() % kNameCount;
    for (uint32_t &v : gD.auxValue) v = gen();
    gD.listName = gen() % 3 ? nameIndex : gen() % kNameCount;
    gD.lookWrite = gen() & 15;
    for (uint32_t &n : gD.lookName) n = gen() % 3 ? nameIndex : gen() % kNameCount;
    gD.lookOk = gen() % 3 == 0 ? 0 : gen() & 15;
    gD.defaultName = gen() % kNameCount;
    gD.chosen = Pick(gen, {1, 0x100, 0x80000000u, gen() | 1});
    gD.trackAsks = Bool(gen, 2);
    gD.stopped = Bool(gen, 3);
    gD.stopping = Bool(gen, 3);
    gD.owner = Pick(gen, {0, 0, 1, 0xffffffffu, 0x80000000u, gen() & 0x7fffffff});
    gD.ended = Pick(gen, {Members::kNoTick, Members::kNoTick, 0, gen()});
    gD.m144 = Tick(gen, gD.tick);
    gD.m148 = Tick(gen, gD.tick);
    gD.m150 = gen(), gD.m154 = gen();
    gD.node = gen() % 6 != 0;
    gD.started = gen();
    gD.settings = gen() % kNameCount;
    gD.sim12 = gen(), gD.sim5 = gen(), gD.sim9 = gen(), gD.sim14 = gen();
    gD.rate = Pick(gen, {0x3f800000u, 0, 0x40000000u, 0xbf800000u, gen()});
    gD.key = gen();
    gD.match = gen() % 2;
    gD.matchAt = Pick(gen, {0x3f000000u, 0, 0x42c80000u, gen()});
    gD.p = gen() % 4 != 0;
    gD.s = Pick(gen, {0, 0, 1, 0x8000, 0xffff, 0x10000, gen()});
    gD.lot = gen() % 4 != 0;
    gD.lotKey = gen();
    gD.q = gen() % 3 != 0;
    gD.event[0] = gen() % 3 == 0 ? 0 : gen();
    gD.event[1] = gen();
    gD.event2[0] = gen(), gD.event2[1] = gen();
    gD.trackName = gen() % (kNameCount - 1);
    gD.logs = Bool(gen, 2);
    gD.stateLogs = Bool(gen, 2);
    gD.code = 0x80000000u | gen();
}

} // namespace

// 0x277cf0 PlayAnimation: a kept id (its track found or not; the sim object asking to stop and the track answering, its
// controller done or stopping; the track's object and its end) or a new start: names from the sim's list (index through
// it up to its last entry) or the sim object (the look-ups answering or not, the default last, the table from the
// sim object's slot 142 or the string tables); the side from the operand or the owner's stack; the id counter wrapping;
// targets resolved or none; channels, weights and speeds in and out of range; the facing, the priority; start offsets
// from either member at and around the limits; the list starting no node (the missing tree, the state service logging
// or not); the speed match found or not; the lot's object for the track; an event handed out or not.
DIFF_TEST(sg_animatable_play_animation, 0x277cf0)
{
    Fixture fixture;
    using Fn = uint32_t(__thiscall *)(void *, void *, const uint8_t *);
    auto original = ctx.Original<Fn>(0x277cf0);
    gEv.reserve(1 << 16);
    for (uint32_t seed = 0; seed < 5000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x277cf0u);
        DrawCase(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            sgwide::ResetWide();
            Wire();
            *GameAddress<void *>(kAppCell) = &W(wMgr);
            *GameAddress<void *>(kStateCell) = &W(wState);
            *GameAddress<void *>(kPoolCell) = &W(wPool);
            *GameAddress<uint32_t>(kCounterCell) = gD.counter;
            uint8_t op[sizeof(gD.op)];
            std::memcpy(op, gD.op, sizeof(op));
            ctx.Mark(side ? "ours" : "original");
            difftest::FreeRecorder frees;
            const uint32_t result = side == 0 ? original(&W(wThis), &W(wSim), op)
                                              : cAnimatablePlaybackBodies::PlayAnimation(&W(wThis), nullptr, &W(wSim), op);
            frees.Stop();
            Blob b = gEv;
            b.push_back(0xeeee);
            b.push_back(result);
            b.push_back(uint32_t(frees.Count()));
            size_t sizes[256];
            const size_t n = frees.SortedSizes(sizes, 256);
            for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
            b.push_back(frees.Overflowed());
            b.push_back(gTries), b.push_back(gLooks);
            for (unsigned i = 0; i < sizeof(op); ++i) b.push_back(op[i]);
            b.push_back(evMember);
            for (int offset = Members::kLastStartTick; offset < Members::kLastTrackName; offset += 4)
                b.push_back(Member(offset));
            for (const char *c = MemberName().ToChar(); *c; ++c) b.push_back(uint8_t(*c));
            MemberName().Destruct();
            CaptureFakes(b);
            sgwide::CaptureWide(b);
            svcfx::DumpCells(b, kCells, kCellKinds);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], "play_animation", seed);
    }
}
