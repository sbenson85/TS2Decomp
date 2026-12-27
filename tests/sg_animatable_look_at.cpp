// Differential test for nTSSG::cAnimatable's look-at primitive (primary slot 33, 0x279630; src/sg/AnimatableLookAt.cpp).
// Hook shape: the original runs on the same object image as ours.
//
// The object is a byte block whose vbptr (+4) reaches two wide fakes (tests/sg_tssg_wide.h): word 2 the owner side
// (slot 120 its sim object, 24 the animated face, 127 busy, 34 the route), word 3 the track list (slot 1 the 30-word
// report, 2 add, 14 / 23 the channels, 17 find). Everything else is a wide fake: the owner's sim object (its stack,
// level, routed object, slot 234 past the wide table), the object list (the app cell's slot 26), the target (names,
// multi-tile host, model, points, slots 250-254 past the wide table), the models, the state service (cell 0x10cc458:
// clock, camera, mode), the routes (cell 0x10f9070), the sim, the tracks, the controller, the channels and their
// controls. The director framework (svcfx) hands out the track parameters and the new track. Stood in on both sides
// (ours): 0xae7900 (node tag), 0xae7d00 (shape bounds), 0xae42c0 (channel owner), 0xae4490 (can look at), 0xae2b50
// (controller instance); each logs its arguments.
//
// Compared after each run: the event log, the result's low byte (the function returns a bool in al), the object's
// bytes, the fakes, the cells and the frees (count and sorted sizes).
//
// Narrowings (written down, docs/lane/test.md): the throws (int16 0x17, 0x1b, 0x41, 0x42, 0x4b, 0x51, 0x95) are not
// run, the harness cannot catch them; the cases stay off them (both interface queries answer, the target and the host
// model exist, the angles are not zero, the point index is in range, at most 25 starts a tick). The original does not
// check for null the multi-tile reference, the target model for point kinds 1-3, a channel's control, the new track or
// the framework: the game always hands them out, so the cases always do too. Three flags the original pushes as a
// byte written over a dword local (the controller's a9 and a13, the new track's slot 22) are compared by their low
// byte: their receivers take a byte (cChoreoRequestLookAt::SetFlag118 / SetFlag124, cIAnimRequest::SetSameFamilyOnly).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/cRZString.h"
#include "sg/AnimatableLookAt.h"
#include "sg/SGUtilities.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <utility>

namespace {

using namespace svcfx;
using nTSSG::cAnimatableLookAtBodies;
using sgwide::W;

constexpr uint32_t kObjectSize = 0x1a0;
constexpr uint32_t kObjectTag = 0x5e000000;
constexpr uint32_t kVbTag = 0x5f000000;
constexpr uint32_t kStateCell = 0x10cc458;
constexpr uint32_t kRoutesCell = 0x10f9070;
constexpr uint32_t kCells[] = {kAppCell, kStateCell, kRoutesCell};
constexpr char kCellKinds[] = "ppp";

enum : uint32_t { evStand = 0x81, evBig = 0x82, evWords = 0x83, evReport = 0x84 };

constexpr unsigned kChannels = 3;
enum : unsigned {
    wOwner = 0,
    wTracks,
    wOwnerSim,
    wStack,
    wMgr,
    wObjects,
    wTarget,
    wMulti,
    wHost,
    wModelOwner,
    wModel,
    wModelUnk,
    wTargetModel,
    wTargetModelUnk,
    wEntry,
    wFrame,
    wState,
    wClock,
    wClockFace,
    wCamera,
    wAnimated,
    wAnimatedUnk,
    wUnknown,
    wTagged,
    wSim,
    wSimSub,
    wRouted,
    wRoute,
    wRoutes,
    wRouteEntry,
    wFound,
    wFoundUnk,
    wTrack,
    wTrackUnk,
    wParams,
    wParamsUnk,
    wController,
    wControllerUnk,
    wControllerFace,
    wSimObject,
    wChannelOwner,
    wChannel,                       // kChannels
    wInner = wChannel + kChannels,  // kChannels
    wInnerUnk = wInner + kChannels, // kChannels
    wControl = wInnerUnk + kChannels,
    wControlUnk = wControl + kChannels,
    wControlFace = wControlUnk + kChannels,
    wEnd = wControlFace + kChannels,
};
static_assert(wEnd <= sgwide::kWide);

enum : unsigned { fFramework = 0 };

struct Draw {
    uint8_t op[0x14];
    uint8_t tagQi, tagWritten;
    int tagKind;
    uint32_t tick, sameTick, starts;
    uint32_t busy, multi, ownerLevel, targetLevel;
    int16_t stack[3];
    uint32_t id, number, nameKind;
    bool modelOwnerIsTarget, cameraFrame, targetModel;
    uint32_t points, key, named, pointNameKind, frame, posStatic;
    uint32_t pos[3], box[6];
    uint32_t mode, params, canLook, found;
    uint32_t simA, simB, simWord, simTwelve, simSub;
    uint32_t routed, routeId, route, routeKey, routeEntry;
    uint32_t channelOwner, channels, channelKind[kChannels], inner[kChannels], controlKind[kChannels],
        controlTime[kChannels];
    uint32_t controller;
};
Draw gD;

const char *const kTags[] = {nullptr, "", "tag", "a_tag_past_sixteen_characters"};     // test text
const char *const kTargetNames[] = {"", "obj", "an_object_name_past_sixteen"};         // test text
const char *const kPointNames[] = {"", "p", "head_joint_x"};                             // test text (short: in place)
float gPosStatic[3];

uint32_t Al(uint32_t v) { return 0xabcd0000u | v; }
uint32_t Junk16(uint32_t v) { return 0x5a5a0000u | (v & 0xffffu); }
void LogWords(const void *p, unsigned count)
{
    Ev(evWords);
    if (!p) return Ev(0xdead);
    for (unsigned i = 0; i < count; ++i) Ev(static_cast<const uint32_t *>(p)[i]);
}
void LogText(const char *text)
{
    if (!text) return Ev(0xdead);
    for (const char *c = text; *c; ++c) Ev(uint8_t(*c));
    Ev(0x7e57);
}
void *Ptr(uint32_t v) { return reinterpret_cast<void *>(uintptr_t(v)); }

// ---- wide customs ----
uint32_t AnimatedQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 1, P(&W(wAnimated))), Al(1); }
uint32_t SimObjectQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 1, P(&W(wSimObject))), Al(1); }
uint32_t TagQuery(sgwide::Wide *, uint32_t *args)
{
    if (gD.tagWritten) sgwide::Out(args, 1, P(&W(wTagged)));
    return Al(gD.tagQi);
}
uint32_t StackShort(sgwide::Wide *, uint32_t *args) { return args[0] < 3 ? Junk16(uint16_t(gD.stack[args[0]])) : 0x77u; }
uint32_t MultiQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 1, P(&W(wMulti))), 0x1234u; }
uint32_t ModelQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 2, P(&W(wModel))), Al(1); }
uint32_t TargetModelQuery(sgwide::Wide *, uint32_t *args)
{
    sgwide::Out(args, 2, gD.targetModel ? P(&W(wTargetModel)) : 0u);
    return 0x4321u;
}
uint32_t PointName(sgwide::Wide *, uint32_t *args)
{
    if (gD.named & 2) reinterpret_cast<cRZString *>(Ptr(args[2]))->mString.assign(kPointNames[gD.pointNameKind]);
    return Al(gD.named & 1);
}
uint32_t Position(sgwide::Wide *, uint32_t *args)
{
    if (gD.posStatic) return std::memcpy(gPosStatic, gD.pos, 12), P(gPosStatic);
    std::memcpy(Ptr(args[0]), gD.pos, 12);
    return args[0];
}
uint32_t ChannelAt(sgwide::Wide *, uint32_t *args) { return args[0] < kChannels ? P(&W(wChannel + args[0])) : 0u; }
uint32_t LogPlacement(sgwide::Wide *, uint32_t *args) { return LogWords(Ptr(args[0]), 7), 0u; }
template <unsigned K> uint32_t ControlQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 1, P(&W(wControl + K))), 0u; }

// ---- svcfx customs ----
uint32_t FrameworkGet(Obj *, uint32_t *args) // (class, iid, out)
{
    uint32_t object = 0;
    if (args[0] == 0x29d10617) object = gD.params ? P(&W(wParams)) : 0u;
    else if (args[0] == 0x09d0ce69) object = P(&W(wTrack));
    *reinterpret_cast<uint32_t *>(uintptr_t(args[2])) = object;
    return object != 0;
}

// ---- slots past the wide table (and the track list's 30-word report) ----
template <size_t> using Word = uint32_t;
uint32_t BigSlot(sgwide::Wide *self, unsigned slot, const uint32_t *args, unsigned count)
{
    Ev(evBig), Ev(self->id), Ev(slot), Ev(count);
    for (unsigned i = 0; i < count; ++i) Ev(args[i]);
    if (self == &W(wTarget)) {
        if (slot == 250 || slot == 253) return gD.points;
        if (slot == 251 || slot == 254) return P(&W(wEntry));
    }
    return 0x6b6b6b6bu;
}
template <unsigned Slot, class Seq> struct Big;
template <unsigned Slot, size_t... I> struct Big<Slot, std::index_sequence<I...>> {
    static uint32_t __fastcall Fn(sgwide::Wide *self, void *, Word<I>... a)
    {
        const uint32_t args[] = {a..., 0u};
        return BigSlot(self, Slot, args, unsigned(sizeof...(I)));
    }
};
template <unsigned Slot, size_t N> void *BigFn() { return reinterpret_cast<void *>(&Big<Slot, std::make_index_sequence<N>>::Fn); }

template <class Seq> struct Report;
template <size_t... I> struct Report<std::index_sequence<I...>> {
    static uint32_t __fastcall Fn(sgwide::Wide *self, void *, Word<I>... a)
    {
        const uint32_t args[] = {a...};
        Ev(evReport), Ev(self->id);
        for (unsigned i = 0; i < sizeof...(I); ++i) {
            if (i == 0 || i == 1 || i == 9) LogText(static_cast<const char *>(Ptr(args[i])));
            else if (i == 2 || i == 3) Ev(Norm(args[i]));
            else Ev(args[i]);
        }
        return 0x99u;
    }
};

void *gTracksVt[256], *gOwnerSimVt[256], *gTargetVt[256];
void Extend(sgwide::Wide &w, void **vt)
{
    for (unsigned i = 0; i < 256; ++i) vt[i] = i < sgwide::kSlots ? w.table[i] : nullptr;
    w.vt = vt;
}

// ---- stand-ins ----
const char *__cdecl StandNodeTag(void *node)
{
    Ev(evStand), Ev(0xae7900), Ev(Norm(P(node)));
    return kTags[gD.tagKind];
}
void __cdecl StandBounds(float *box, int32_t skip, void *frame, void *node)
{
    Ev(evStand), Ev(0xae7d00), Ev(Norm(P(box))), Ev(uint32_t(skip)), Ev(Norm(P(frame))), Ev(Norm(P(node)));
    LogWords(box, 6);
    std::memcpy(box, gD.box, 24);
}
void *__cdecl StandChannelOwner(void *animated)
{
    Ev(evStand), Ev(0xae42c0), Ev(Norm(P(animated)));
    return gD.channelOwner ? &W(wChannelOwner) : nullptr;
}
uint32_t __cdecl StandCanLookAt(void *subject, void *frame, const float *point)
{
    Ev(evStand), Ev(0xae4490), Ev(Norm(P(subject))), Ev(Norm(P(frame))), Ev(Norm(P(point)));
    LogWords(point, 3);
    return Al(gD.canLook);
}
template <class Seq> struct Stand;
template <size_t... I> struct Stand<std::index_sequence<I...>> {
    // 0xae2b50: (out, animated, name, frame, point, angle 1, angle 2, hold, a9, tick, 3, params, a13, mode, 1)
    static uint32_t __cdecl Controller(Word<I>... a)
    {
        const uint32_t args[] = {a...};
        Ev(evStand), Ev(0xae2b50);
        Ev(Norm(args[0])), Ev(Norm(args[1]));
        LogText(static_cast<const char *>(Ptr(args[2])));
        Ev(Norm(args[3])), Ev(Norm(args[4]));
        LogWords(Ptr(args[4]), 3);
        // a9 (arg 8) and a13 (arg 12) are flags: the original stores each as a byte into a dword local (0x27a2b5 over
        // the framework pointer the local held, 0x279d87 over whatever was there) and pushes the dword. 0xae2b50
        // hands them to slots 4 and 7 of the request it makes (always class 0x2a6f2e97, cChoreoRequestLookAt), the
        // byte setters SetFlag118 / SetFlag124, so only their low byte reaches the game: compared as such.
        for (unsigned i = 5; i < 11; ++i) Ev(i == 8 ? args[i] & 0xffu : args[i]);
        Ev(Norm(args[11]));
        Ev(args[12] & 0xffu);
        for (unsigned i = 13; i < sizeof...(I); ++i) Ev(args[i]);
        *static_cast<uint32_t *>(Ptr(args[0])) = gD.controller ? P(&W(wController)) : 0u;
        return Al(1);
    }
};
using Stand15 = Stand<std::make_index_sequence<15>>;

struct Fixture {
    Globals globals;
    shape::StandIn nodeTag{0xae7900, &nGZSceneGraph::GetNodeTag, &StandNodeTag};
    shape::StandIn bounds{0xae7d00, &nGZSceneGraph::GrowByShapeBounds, &StandBounds};
    shape::StandIn channelOwner{0xae42c0, &nGZSceneGraph::ChannelOwnerOf, &StandChannelOwner};
    shape::StandIn canLookAt{0xae4490, &nGZSceneGraph::CanLookAt, &StandCanLookAt};
    shape::StandIn controller{0xae2b50, &nGZSceneGraph::MakeControllerInstance, &Stand15::Controller};
    Fixture()
    {
        for (uint32_t cell : kCells) globals.SetWord(cell, 0);
        gFrameworkIndex = fFramework;
    }
};

void Wire()
{
    F(fFramework).Set(3, "ddp", 0u, &FrameworkGet);

    W(wOwner).Set(120, 0, &W(wOwnerSim));
    W(wOwner).Set(24, "dpd", 0u, &AnimatedQuery);
    W(wOwner).Set(127, 0, Al(gD.busy));
    W(wOwner).Set(34, 0, gD.route ? P(&W(wRoute)) : 0u);

    W(wTracks).Set(2, "p");
    W(wTracks).Set(14, "d", 0u, &ChannelAt);
    W(wTracks).Set(17, "pdddd", gD.found ? P(&W(wFound)) : 0u);
    W(wTracks).text[17] = 1;
    W(wTracks).Set(23, 0, gD.channels);

    W(wOwnerSim).Set(0, "dp", 0u, &SimObjectQuery);
    W(wOwnerSim).Set(6, 0, &W(wStack));
    W(wOwnerSim).Set(19, "d", 0u, &StackShort);
    W(wOwnerSim).Set(131, 0, Junk16(gD.ownerLevel));
    W(wOwnerSim).Set(71, 0, gD.routed ? P(&W(wRouted)) : 0u);

    W(wStack).Set(7, "ddddddd", Junk16(gD.id));
    W(wMgr).Set(26, 0, &W(wObjects));
    W(wObjects).Set(29, "d", &W(wTarget));

    sgwide::Wide &t = W(wTarget);
    t.Set(47, 0, Junk16(gD.number));
    t.Set(92, 0, P(kTargetNames[gD.nameKind]));
    t.Set(104, 0, Al(gD.multi));
    t.Set(0, "dp", 0u, &MultiQuery);
    t.Set(9, "ddp", 0u, &ModelQuery);
    t.Set(131, 0, Junk16(gD.targetLevel));
    t.Set(12, "ddp", 0u, &TargetModelQuery);
    t.Set(66, 0, gD.points);
    t.Set(68, "d", &W(wEntry));
    t.Set(78, "pd", 0u, &Position);
    t.Set(79, "pdd", 0u, &Position);
    t.Set(80, "pd", 0u, &Position);
    t.Set(82, "ddpd", 0u, &PointName);
    W(wMulti).Set(6, 0, &W(wHost));
    W(wHost).Set(11, 0, gD.modelOwnerIsTarget ? P(&W(wTarget)) : P(&W(wModelOwner)));
    W(wModelOwner).Set(9, "ddp", 0u, &ModelQuery);
    W(wModel).Base(1, &W(wModelUnk));
    W(wTargetModel).Base(1, &W(wTargetModelUnk));
    W(wTargetModel).Set(91, "p", gD.frame ? P(&W(wFrame)) : 0u);
    W(wTargetModel).text[91] = 1;
    W(wEntry).Set(3, 0, gD.key);

    W(wState).Set(52, 0, &W(wClock));
    W(wState).Set(33, 0, &W(wCamera));
    W(wState).Set(69, 0, gD.mode);
    W(wClock).Base(2, &W(wClockFace));
    W(wClockFace).Set(11, 0, gD.tick);
    W(wCamera).Set(18, 0, gD.cameraFrame ? P(&W(wFrame)) : 0u);

    W(wAnimated).Base(1, &W(wAnimatedUnk));
    W(wAnimatedUnk).Set(18, 0, &W(wUnknown));
    W(wUnknown).Set(0, "dp", 0u, &TagQuery);

    // The sim is the tree's stack frame: GetWord1a, GetTreeId and GetNodeIndex take no argument (0x44c6c0, 0x577400,
    // 0x433660 end in a plain ret); their results are the track's triple (slot 57) and the report's last three words.
    W(wSim).Set(5, 0, Junk16(gD.simA));
    W(wSim).Set(9, 0, Junk16(gD.simB));
    W(wSim).Set(14, 0, Junk16(gD.simWord));
    W(wSim).Set(12, 0, Junk16(gD.simTwelve));
    W(wSim).Set(20, 0, &W(wSimSub));
    W(wSimSub).Set(38, 0, gD.simSub);

    W(wRouted).Set(47, 0, Junk16(gD.routeId));
    W(wRoute).Set(27, 0, gD.routeKey);
    W(wRoutes).Set(11, "d", gD.routeEntry ? P(&W(wRouteEntry)) : 0u);

    W(wFound).Base(1, &W(wFoundUnk));
    W(wParams).Base(1, &W(wParamsUnk));
    W(wController).Base(1, &W(wControllerUnk));
    W(wController).Base(2, &W(wControllerFace));

    sgwide::Wide &k = W(wTrack);
    k.Base(1, &W(wTrackUnk));
    k.Set(2, "d");
    k.Set(3, "p");
    k.text[3] = 1;
    k.Set(4, "p");
    k.text[4] = 1;
    for (unsigned s : {5u, 6u, 8u, 9u, 10u, 12u, 13u, 16u, 17u, 19u, 21u, 22u}) k.Set(s, "d");
    k.Set(57, "ddd"); // cIAnimRequest::SetTreeFrame (0x2b6d4f, ret 0xc)
    // Slot 22 (cIAnimRequest::SetSameFamilyOnly, the request class 0x09d0ce69 the framework makes): the original writes the
    // flag as a byte into a dword local (0x27a2b8) and pushes the dword; the setter takes a bool, so only the low
    // byte reaches the game.
    k.low[22] = 1;
    k.Set(7, "p");
    k.Set(20, "p", 0u, &LogPlacement);
    k.Set(26, "dp");

    W(wSimObject).Set(11, "ddd");
    W(wChannelOwner).Set(2, "pdddd");
    using Q = uint32_t (*)(sgwide::Wide *, uint32_t *);
    const Q queries[kChannels] = {&ControlQuery<0>, &ControlQuery<1>, &ControlQuery<2>};
    for (unsigned i = 0; i < kChannels; ++i) {
        W(wChannel + i).Set(31, 0, gD.channelKind[i]);
        W(wChannel + i).Set(33, 0, gD.inner[i] ? P(&W(wInner + i)) : 0u);
        W(wInner + i).Base(1, &W(wInnerUnk + i));
        W(wInnerUnk + i).Set(0, "dp", 0u, queries[i]);
        W(wControl + i).Base(1, &W(wControlUnk + i));
        W(wControl + i).Base(2, &W(wControlFace + i));
        W(wControl + i).Set(14, 0, gD.controlKind[i]);
        W(wControl + i).Set(2, "d");
        W(wControlFace + i).Set(35, 0, gD.controlTime[i]);
    }

    Extend(W(wTracks), gTracksVt);
    gTracksVt[1] = reinterpret_cast<void *>(&Report<std::make_index_sequence<30>>::Fn); // 0x26cae0, ret 0x78
    Extend(W(wOwnerSim), gOwnerSimVt);
    gOwnerSimVt[234] = BigFn<234, 1>();
    Extend(W(wTarget), gTargetVt);
    gTargetVt[250] = BigFn<250, 0>();
    gTargetVt[251] = BigFn<251, 1>();
    gTargetVt[253] = BigFn<253, 0>();
    gTargetVt[254] = BigFn<254, 1>();
}

alignas(16) uint8_t gObject[kObjectSize];
int32_t gVb[4];

void Build(const uint8_t *start)
{
    std::memcpy(gObject, start, kObjectSize);
    const int32_t *vb = gVb;
    std::memcpy(gObject + 4, &vb, 4);
    const uint32_t base = P(gObject + 4);
    gVb[0] = -4;
    gVb[1] = 0x10;
    gVb[2] = int32_t(P(&W(wOwner)) - base);
    gVb[3] = int32_t(P(&W(wTracks)) - base);
    uint32_t last = gD.sameTick ? gD.tick : gD.tick ^ (1u + (gD.starts << 8));
    std::memcpy(gObject + 0x198, &last, 4);
    std::memcpy(gObject + 0x19c, &gD.starts, 4);
}

uint32_t Pick(std::mt19937 &gen, std::initializer_list<uint32_t> values) { return values.begin()[gen() % values.size()]; }
uint32_t FloatBits(std::mt19937 &gen)
{
    const uint32_t picks[] = {0x00000000u, 0x80000000u, 0x3f800000u, 0xbf000000u, 0x42c80000u, 0x7f7fffffu,
                              0x3eaaaaabu, 0xc1234567u, 0x00000003u};
    return picks[gen() % 9] ^ (gen() % 2 ? gen() & 0x007fffffu : 0u);
}
int16_t NonZeroShort(std::mt19937 &gen)
{
    const uint32_t v = Pick(gen, {1, 2, 90, 180, 359, 0xffff, 0x8000, 0x7fff, 0xff00, uint32_t(gen())});
    return int16_t(v & 0xffff ? v : 7);
}

void DrawCase(std::mt19937 &gen)
{
    for (uint8_t &b : gD.op) b = uint8_t(gen());
    uint8_t *op = gD.op;
    using Op = nTSSG::LookAtOperands;
    op[Op::kFlags] = uint8_t(gen() % 4 == 0 ? gen() : gen() & Pick(gen, {0x7e, 0x7e, 0xfe, 0x7f, 0x3e}));
    op[Op::kFlags2] = uint8_t(gen());
    op[Op::kAngle1] = uint8_t(1 + gen() % 255);
    op[Op::kAngle2] = uint8_t(1 + gen() % 255);
    const uint16_t hold = uint16_t(Pick(gen, {0xffff, 0, 5, 0x7fff, 0xfffb, 0x8000, uint32_t(gen())}));
    std::memcpy(op + Op::kHoldTime, &hold, 2);
    gD.points = 1 + gen() % 5;
    op[Op::kPointIndex] = uint8_t(gen() % gD.points);
    gD.points += gen() % 3 == 0 ? 0x100 : 0;
    op[Op::kPointKind] = uint8_t(Pick(gen, {0, 0, 1, 2, 3, 1, 2, 3, 4, 0x80}));
    for (int16_t &s : gD.stack) s = NonZeroShort(gen);
    gD.stack[0] = int16_t(Pick(gen, {0xffff, 0xffff, 3, 0x7fff, 0x8000, uint32_t(gen())}));
    if (gD.stack[1] == 0) gD.stack[1] = 1;
    if (gD.stack[2] == 0) gD.stack[2] = 2;

    gD.tagQi = uint8_t(Pick(gen, {1, 1, 0, 0x80}));
    gD.tagWritten = gen() % 4 != 0;
    gD.tagKind = int(gen() % 4);
    gD.tick = gen();
    gD.sameTick = gen() % 2;
    gD.starts = gD.sameTick ? Pick(gen, {0, 1, 5, 24}) : gen();
    gD.busy = gen() % 6 == 0;
    gD.multi = Pick(gen, {0, 0, 1, 0x100});
    gD.ownerLevel = gen();
    gD.targetLevel = gen() % 2 ? gD.ownerLevel ^ (gen() % 2 ? 0x10000u : 0u) : gen();
    gD.id = Pick(gen, {0xffff, 3, 0x8001, 0x7fff, uint32_t(gen())});
    gD.number = gen();
    gD.nameKind = gen() % 3;
    gD.modelOwnerIsTarget = gen() % 2;
    gD.cameraFrame = gen() % 4 != 0;
    gD.targetModel = op[Op::kPointKind] >= 1 && op[Op::kPointKind] <= 3 ? true : gen() % 2 != 0;
    gD.key = gen();
    gD.named = gen() % 4;
    gD.pointNameKind = gen() % 3;
    gD.frame = gen() % 5 != 0;
    gD.posStatic = gen() % 2;
    for (uint32_t &p : gD.pos) p = FloatBits(gen);
    for (uint32_t &b : gD.box) b = FloatBits(gen);
    gD.mode = gen();
    gD.params = gen() % 4 != 0;
    gD.canLook = Pick(gen, {1, 1, 1, 0, 0x100});
    gD.found = gen() % 2;
    gD.simA = gen(), gD.simB = gen(), gD.simWord = gen(), gD.simTwelve = gen(), gD.simSub = gen();
    gD.routed = gen() % 3 != 0;
    gD.routeId = Pick(gen, {0, 0x10000, 5, 0xffff, uint32_t(gen())});
    gD.route = gen() % 3 != 0;
    gD.routeKey = gen();
    gD.routeEntry = gen() % 3 != 0;
    gD.channelOwner = gen() % 4 != 0;
    gD.channels = Pick(gen, {0, 1, 2, 3, 3});
    for (unsigned i = 0; i < kChannels; ++i) {
        gD.channelKind[i] = Pick(gen, {7, 7, 7, 6, 0x107});
        gD.inner[i] = gen() % 4 != 0;
        gD.controlKind[i] = Pick(gen, {0x26ac, 0x26ac, 0x26ab, 0x26af, 0x26b0, 0x26ad, 0xffffffffu, 0x80000000u});
        gD.controlTime[i] = gen();
    }
    gD.controller = gen() % 4 != 0;
}

} // namespace

// 0x279630 StartLookAt: the camera, an operand target or channel mode; the tagged node's query (al, written or not)
// and tag (null, empty, short, long); the same tick or a new one (0..24 starts before); the target's id (-1 skips the
// point), number and name; a multi-tile target (host the target or another); point kinds 0 (the box) to 3 and beyond,
// counts, the point's name (given, written or not), the frame (null reports), static or scratch positions; angles and
// the hold time from the operands or the stack (-1 for ever, negative shorts); the busy owner; the level check (equal,
// equal in 16 bits only, different) and its skip flag; the can-look answer (al) and its skip flag; the parameters, the
// controller and the found track present or not; the routed object, route id (0 in 16 bits), route and route entry;
// channel mode: the channel owner, 0..3 channels, their kinds (7 in 32 bits only), inner objects, control kinds
// (0x26ac retimes, below 0x26b0 restarts, others left).
DIFF_TEST(sg_animatable_look_at, 0x279630)
{
    Fixture fixture;
    using Fn = uint32_t(__thiscall *)(void *, void *, const uint8_t *);
    auto original = ctx.Original<Fn>(0x279630);
    gEv.reserve(1 << 18);
    std::string kinds = "dp";
    kinds.append(kObjectSize / 4 - 2, 'd');
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x279630u);
        DrawCase(gen);
        uint8_t start[kObjectSize];
        for (uint8_t &byte : start) byte = uint8_t(gen());
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            sgwide::ResetWide();
            Wire();
            *GameAddress<void *>(kAppCell) = &W(wMgr);
            *GameAddress<void *>(kStateCell) = &W(wState);
            *GameAddress<void *>(kRoutesCell) = &W(wRoutes);
            Build(start);
            AddRange(gObject, kObjectSize, kObjectTag);
            AddRange(gVb, sizeof(gVb), kVbTag);
            uint8_t op[sizeof(gD.op)];
            std::memcpy(op, gD.op, sizeof(op));
            ctx.Mark(side ? "ours" : "original");
            difftest::FreeRecorder frees;
            const uint32_t result = side == 0 ? original(gObject, &W(wSim), op)
                                              : cAnimatableLookAtBodies::StartLookAt(gObject, nullptr, &W(wSim), op);
            frees.Stop();
            Blob b = gEv;
            b.push_back(0xeeee);
            b.push_back(result & 0xff);
            b.push_back(uint32_t(frees.Count()));
            size_t sizes[256];
            const size_t n = frees.SortedSizes(sizes, 256);
            for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
            b.push_back(frees.Overflowed());
            svcfx::DumpWords(b, gObject, sizeof(gObject), kinds.c_str());
            for (unsigned i = 0; i < sizeof(op); ++i) b.push_back(op[i]);
            CaptureFakes(b);
            sgwide::CaptureWide(b);
            svcfx::DumpCells(b, kCells, kCellKinds);
            outcome[side] = b;
        }
        Same(ctx, outcome[0], outcome[1], "look_at", seed);
    }
}
