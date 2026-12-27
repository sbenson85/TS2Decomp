// Differential test for nTSSG::cAnimatable's reach primitive (primary slot 34, 0x27aae0; src/sg/AnimatableReach.cpp).
// Hook shape: the original runs on the same fakes as ours.
//
// The object is a wide fake (tests/sg_tssg_wide.h): its vtable (own slots 23, 26, 35, 40 and 42, logging fakes here),
// its virtual-base table (word 2 the owner, word 3 the track list) and the members at +0x144..+0x15c, which fall in the
// fake's ret[65..77] words (slots the object never answers): two ticks, two event words and a cRZString constructed
// there for each run. Everything else is a wide fake: the owner, its sim object (also a container: slot 69's held
// object, its slots, slot 234 past the wide table), its stack, the app singleton (cell 0x10cc288) and its object list,
// the target, the container, its slot entry, slot object, scene node and named node, the definitions and their group
// sources, the sim's model and its scene node, the animated face and its clock chain, the state service (cell
// 0x10cc458) handing out the animations, the animations, their events and timing chain, the director framework's curve,
// blender and track, the attached animation, the lot and the object pool (cell 0x10f9070), the held items' controllers.
// The track list's slot 1 takes 30 arguments (ret 0x78) and the curve's slot 2 takes 13: hand-made fakes log each argument.
// Stood in on both sides (ours): 0x1d0df0 (the loading cTSString constructor: the text from a list), 0xae7900 (node
// tag), 0xae1f50 (AttachAnimation: the attached animation or none), 0xae5140 (StartControllerBlend), 0x7dd690
// (PositionToTileCentre) and 0x7dddc0 (WithGroundHeight), each logging its arguments; the game's new and delete
// (0x824632, 0x824624, 0x82540f) to ours, so that the strings each side grows are one heap's.
//
// Compared after each run: the event log (calls with their arguments, the references counted on every fake), the
// result, the frees (count and sorted sizes), the operand bytes, the members (and the member string's text), the fakes
// and the cells (the three objects and the id counter 0x10cca48).
//
// Narrowings (written down, docs/lane/test.md): the throws (int16 0x69, 0x42 and 0x41 for a missing interface, 0x41
// for a kept track in state -0x95, 0x1b for a slot index outside the container's slots, 0x73 for a refused name, 0x71
// for an approach without an animation, 0x6e for an approach without an event) are not run, the harness cannot catch
// them: the interfaces always answer, a slot index is in [0, count), every chosen-name answer is non-zero, the approach
// stage always finds an animation with events, an event index and a non-negative event time. The original does not
// check for null the container's scene node, the framework's curve, blender and track, a slot entry or its slot
// object, or the timing value's object when its query answers: the game always hands them out, so the cases always do
// too. Arguments the original pushes as words it only partly wrote are compared at their written width (stack contents
// the original does not determine): own slot 35's direction (arg 3), the track list's slot 16 side (arg 2) and the
// report's byte arguments 15..22 by their low byte; the 0x1d0df0 stand-in's table and entry (int16) and load flags
// (byte) at the callee's parameter width. Slot 53's 7-word out block is not compared on entry (the caller's stale stack).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/cRZString.h"
#include "sg/AnimatableReach.h"
#include "sg/SGUtilities.h"
#include "ts/cTSString.h"
#include "world/WorldTileMath.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <utility>

namespace {

using namespace svcfx;
using nTSSG::cAnimatableReachBodies;
using sgwide::W;
using Op = nTSSG::ReachOperands;
using Members = nTSSG::AnimatableReachMembers;

constexpr uint32_t kStateCell = 0x10cc458, kPoolCell = 0x10f9070, kCounterCell = 0x10cca48;
constexpr uint32_t kCells[] = {kAppCell, kStateCell, kPoolCell, kCounterCell};
constexpr char kCellKinds[] = "pppd";

enum : uint32_t { evStand = 0x81, evWords = 0x82, evReport = 0x83, evCurve = 0x84, evMember = 0x85 };

enum : unsigned {
    wThis = 0,
    wOwner,
    wOwnerSim,
    wStack,
    wMgr,
    wObjects,
    wTarget,
    wContainer,
    wSimObject,
    wModel,
    wModelUnk,
    wModelNode,
    wAnimated,
    wAnimatedUnk,
    wClockA,
    wClockB,
    wList,
    wSim,
    wSimSub,
    wEntry,
    wSlotObj,
    wNode,
    wNodeUnk,
    wNamed,
    wDef,
    wSrc18,
    wSrc70,
    wCDef,
    wCSrc18,
    wCSrc70,
    wState,
    wAnim,
    wAnimUnk,
    wAnimB,
    wAnimBUnk,
    wEvents,
    wEv,
    wTimingParent,
    wTiming,
    wValue,
    wCurve,
    wCurveUnk,
    wBlender,
    wBlenderUnk,
    wAttached,
    wAttachedUnk,
    wAttachedCtl,
    wTrack,
    wTrackUnk,
    wP,
    wLot,
    wPool,
    wQ,
    wHeld0,
    wHeld1,
    wHeldCtl,
    wEnd,
};
static_assert(wEnd <= sgwide::kWide);

enum : unsigned { fFramework = 0 };

const char *const kLookNames[] = {"", "reach", "a2o-reach-high,a2o-reach-follow", "reachlow,", ",follow",
                                  "a2o-take,b,c", "a-b-c", "a_reach_name_past_sixteen,second_name_also_long"}; // test text
const char *const kAuxNames[] = {"", "aux", "an_aux_name_past_sixteen"};                                   // test text
const char *const kTsNames[] = {"", "", "o-pose", "a2o-reset-pose-long-name", "app"};                      // test text
const char *const kPrefixes[] = {"", "a2o-", "c2o-", "a_long_prefix_name-"};                               // test text
const char *const kTags[] = {nullptr, "", "tag", "a_tag_past_sixteen_characters"};                         // test text
const char *const kObjNames[] = {"", "obj", "an_object_name_past_sixteen"};                                // test text
const char *const kSlotNames[] = {"", "s", "slot_name_past_sixteen"};                                      // test text
const char *const kChosen[] = {"chosen", "c2o-chosen-name-long"};                                          // test text
const char *const kMemberNames[] = {"m", "a_member_name_past_sixteen"};                                    // test text

struct Draw {
    uint8_t op[0x14];
    uint32_t id, keptTrack, counter;
    uint32_t stack[4];
    uint32_t objAnswer[3];
    uint32_t held, targetContainer, target, slotIndex16;
    uint32_t number, containerNumber, targetName, containerName;
    uint32_t count, entryFlags, slotName, slotNameWrite, named, namedStatic;
    float actor[7], nodeFrame[7], namedFrame[7], offset[3], at[3], centre[3];
    uint32_t atStatic, height, facing, containerTurn, notch, step, level;
    uint32_t which, auxName, look[2];
    uint32_t chosen[10], chosenWrite;
    uint32_t def70, cdef70, tableOwnerTable, group18, group70, cgroup18, cgroup70;
    uint32_t ts[8];
    uint32_t approachEntry;
    uint32_t prefix[5], fallback[5], firstAnim[5], fallbackAnim[5];
    uint32_t tag, isRequest, bytes[8], animSub, events;
    float yaw, length, eventTime;
    uint32_t eventIndex;
    uint32_t timingParent, timing, valueOk, valueWrite, value52;
    float hold;
    uint32_t a17, a18, attachMask, tick;
    uint32_t sim12, sim5, sim9, sim14, simSub, simId;
    uint32_t p, s, lot, lotKey, q;
    uint32_t queued[2], trackName, memberName;
    uint32_t heldItems, heldIndex[3], heldCtl;
    uint32_t keptHeld, keptState, keptOther, ended;
    uint32_t m144, m148, m150, m154;
};
Draw gD;
unsigned gObjCalls, gChosenCalls, gLooks, gTsCalls, gStage, gStateTries, gAttachCalls, gHeldCalls;

uint32_t Al(uint32_t v) { return 0xabcd0000u | v; }
uint32_t Junk16(uint32_t v) { return 0x5a5a0000u | (v & 0xffffu); }
uint32_t Junk8(uint32_t v) { return 0x5a5a5a00u | (v & 0xffu); }
uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
void *Ptr(uint32_t v) { return reinterpret_cast<void *>(uintptr_t(v)); }
uint32_t Pick(std::mt19937 &gen, std::initializer_list<uint32_t> values) { return values.begin()[gen() % values.size()]; }
float Range(std::mt19937 &gen, float lo, float hi) { return lo + (hi - lo) * float(gen() % 100000) / 100000.0f; }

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
cRZString *Str(uint32_t p) { return reinterpret_cast<cRZString *>(uintptr_t(p)); }
void Write(uint32_t string, const char *text) { Str(string)->mString.assign(text); }
uint32_t ObjAnswer(uint32_t which)
{
    switch (which) {
    case 1: return P(&W(wTarget));
    case 2: return P(&W(wContainer));
    case 3: return P(&W(wOwnerSim));
    default: return 0;
    }
}

// ---- wide customs ----
uint32_t SimObjectQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 1, P(&W(wSimObject))), Al(1); }
uint32_t ModelQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 2, P(&W(wModel))), Al(1); }
uint32_t AnimatedQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 1, P(&W(wAnimated))), Al(1); }
uint32_t StackShort(sgwide::Wide *, uint32_t *args) { return args[0] < 4 ? Junk16(gD.stack[args[0]]) : 0x77u; }
uint32_t ObjectAt(sgwide::Wide *, uint32_t *) { return ObjAnswer(gD.objAnswer[gObjCalls++ % 3]); }
uint32_t NodeQuery(sgwide::Wide *, uint32_t *args) { return sgwide::Out(args, 2, P(&W(wNode))), Al(1); }
uint32_t SlotName(sgwide::Wide *, uint32_t *args) // (slot object, 0, &name, 1)
{
    if (gD.slotNameWrite) Write(args[2], kSlotNames[gD.slotName]);
    return Al(1);
}
uint32_t Transform(const float *frame, uint32_t *args)
{
    std::memcpy(Ptr(args[0]), frame, 28);
    return args[0];
}
uint32_t ActorFrame(sgwide::Wide *, uint32_t *args) { return Transform(gD.actor, args); }
uint32_t NodeFrame(sgwide::Wide *, uint32_t *args) { return Transform(gD.nodeFrame, args); }
float gNamedStatic[7];
uint32_t NamedFrame(sgwide::Wide *, uint32_t *args)
{
    // Real GetWorldTransform (cObjectTemplates.cpp:334) always writes *out and returns out.
    return Transform(gD.namedFrame, args);
}
uint32_t SlotOffset(sgwide::Wide *, uint32_t *args) { return std::memcpy(Ptr(args[0]), gD.offset, 12), 0x3333u; } // (out, i)
float gAtStatic[3];
uint32_t TargetAt(sgwide::Wide *, uint32_t *args)
{
    if (gD.atStatic) return std::memcpy(gAtStatic, gD.at, 12), P(gAtStatic);
    std::memcpy(Ptr(args[0]), gD.at, 12);
    return args[0];
}
uint32_t TargetTurn(sgwide::Wide *, uint32_t *args)
{
    if (args[0] == 1) return Junk16(gD.notch);
    if (args[0] == 0x17) return Junk16(gD.step);
    return 0x7777u;
}
uint32_t ChosenName(sgwide::Wide *, uint32_t *args) // (text, &string)
{
    const unsigned k = gChosenCalls++;
    if (gD.chosenWrite >> (k & 15) & 1) Write(args[1], kChosen[k & 1]);
    return gD.chosen[k % 10];
}
uint32_t SimObjectName(sgwide::Wide *, uint32_t *args) // (sim object, 0x81, &aux, 0, 0)
{
    Write(args[2], kAuxNames[gD.auxName]);
    return gD.which;
}
uint32_t LookUpName(sgwide::Wide *, uint32_t *args) // (index, &name, &aux, which, definition)
{
    LogText(Str(args[2])->ToChar());
    Write(args[1], kLookNames[gD.look[gLooks++ & 1]]);
    return 0x4444u;
}
uint32_t LookUpPrefix(sgwide::Wide *, uint32_t *args) // (0, &prefix, &fallback)
{
    const unsigned s = gStage++ % 5;
    Write(args[1], kPrefixes[gD.prefix[s]]);
    Write(args[2], kPrefixes[gD.fallback[s]]);
    gStateTries = 0;
    return 0x5555u;
}
uint32_t AnimOf(uint32_t which) { return which == 1 ? P(&W(wAnim)) : which == 2 ? P(&W(wAnimB)) : 0u; }
uint32_t StateAnim(sgwide::Wide *, uint32_t *args) // (name, &anim, 0)
{
    const unsigned s = (gStage + 4) % 5;
    sgwide::Out(args, 1, AnimOf(gStateTries++ == 0 ? gD.firstAnim[s] : gD.fallbackAnim[s]));
    return 0x6666u;
}
uint32_t AnimQuery(sgwide::Wide *, uint32_t *args) // (2, 0) the request bool, (3, 0) the timing parent
{
    if (args[0] == 2) return gD.isRequest;
    if (args[0] == 3) return gD.timingParent ? P(&W(wTimingParent)) : 0u;
    return 0x8888u;
}
uint32_t TimingValue(sgwide::Wide *, uint32_t *args) // (iid, &value)
{
    if (gD.valueWrite) sgwide::Out(args, 1, P(&W(wValue)));
    return gD.valueOk;
}
// (out): fills a 7-word block (what it held before is the caller's stale stack: not compared) and answers it or a17.
uint32_t OwnerComposed(sgwide::Wide *, uint32_t *args)
{
    // Real GetLocalTransform (cObjectTemplates.cpp:309) always writes *out and returns out.
    std::memcpy(Ptr(args[0]), gD.namedFrame, 28);
    return args[0];
}
uint32_t LogPlacement(sgwide::Wide *, uint32_t *args) { return LogWords(Ptr(args[0]), 7), 0u; }
uint32_t Queue(sgwide::Wide *, uint32_t *args) // (&queued, track)
{
    std::memcpy(Ptr(args[0]), gD.queued, 8);
    return 0;
}
uint32_t TakeEvent(sgwide::Wide *, uint32_t *args) { return LogWords(Ptr(args[0]), 2), 0u; } // (&event)
uint32_t KeptTrack(sgwide::Wide *, uint32_t *) { return gD.keptTrack ? P(&W(wTrack)) : 0u; }
uint32_t HeldItem(sgwide::Wide *, uint32_t *) // (3, side, i)
{
    const unsigned k = gHeldCalls++;
    return k < gD.heldItems ? P(&W(k % 2 ? wHeld1 : wHeld0)) : 0u;
}
uint32_t HeldIndex(sgwide::Wide *, uint32_t *) { return gD.heldIndex[(gHeldCalls + 2) % 3]; }

// ---- svcfx customs ----
uint32_t FrameworkGet(Obj *, uint32_t *args) // (class, iid, out)
{
    uint32_t object = 0;
    if (args[0] == 0x8b969d64) object = P(&W(wCurve));
    else if (args[0] == 0xeba2bdec || args[0] == 0x29d10617) object = P(&W(wBlender));
    else if (args[0] == 0x09d0ce69) object = P(&W(wTrack));
    *reinterpret_cast<uint32_t *>(uintptr_t(args[2])) = object;
    return object != 0;
}

// ---- many-argument slots ----
template <size_t> using Word = uint32_t;
template <class Seq> struct Report;
template <size_t... I> struct Report<std::index_sequence<I...>> {
    // The track list's slot 1: (report, tag, sim, owner sim, tick, ...).
    static uint32_t __fastcall Fn(sgwide::Wide *self, void *, Word<I>... a)
    {
        const uint32_t args[] = {a...};
        Ev(evReport), Ev(self->id);
        for (unsigned i = 0; i < sizeof...(I); ++i) {
            if (i == 0 || i == 1 || i == 9) LogText(static_cast<const char *>(Ptr(args[i])));
            else if (i == 2 || i == 3) Ev(Norm(args[i]));
            else if (i >= 15 && i <= 22) Ev(args[i] & 0xff); // bool/byte arguments: the original pushes stale high bits
            else Ev(args[i]);
        }
        return 0x99u;
    }
    // The curve's slot 2: 13 data words.
    static uint32_t __fastcall Curve(sgwide::Wide *self, void *, Word<I>... a)
    {
        const uint32_t args[] = {a...};
        Ev(evCurve), Ev(self->id);
        for (uint32_t v : args) Ev(v);
        return 0x98u;
    }
};

void *gOwnerSimVt[256];
template <size_t... I> uint32_t __fastcall Big234(sgwide::Wide *self, void *, uint32_t a)
{
    Ev(evCall), Ev(self->id), Ev(234), Ev(1), Ev(a);
    return 0x6b6b6b6bu;
}

// ---- stand-ins ----
cTSString *__fastcall StandConstruct(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group,
                                     uint32_t loadFlags, uint32_t resourceType)
{
    Ev(evStand), Ev(0x1d0df0), Ev(table & 0xffff), Ev(entry & 0xffff), Ev(group), Ev(loadFlags & 0xff), Ev(resourceType);
    self->ConstructEmpty();
    self->mString.mString.assign(kTsNames[gD.ts[gTsCalls++ % 8]]);
    return self;
}
const char *__cdecl StandNodeTag(void *node)
{
    Ev(evStand), Ev(0xae7900), Ev(Norm(P(node)));
    return kTags[gD.tag];
}
constexpr char kAttachKinds[] = "pppppdddddddpddddpdpdd"; // a17 (slot 53's answer) may be the stack block
static_assert(sizeof(kAttachKinds) == 23);
template <class Seq> struct Stand;
template <size_t... I> struct Stand<std::index_sequence<I...>> {
    static uint32_t __cdecl Attach(Word<I>... a)
    {
        const uint32_t args[] = {a...};
        Ev(evStand), Ev(0xae1f50);
        svcfx::DumpWords(svcfx::gEv, args, sizeof(args), kAttachKinds);
        LogWords(Ptr(args[3]), 7);
        const bool give = gD.attachMask >> (gAttachCalls++ & 7) & 1;
        *static_cast<uint32_t *>(Ptr(args[0])) = give ? P(&W(wAttached)) : 0u;
        return Al(1);
    }
};
using Stand22 = Stand<std::make_index_sequence<22>>;
uint32_t __cdecl StandBlend(uint32_t a1, void *controller, int32_t mode, float a4, uint32_t a5, float a6)
{
    Ev(evStand), Ev(0xae5140), Ev(a1), Ev(Norm(P(controller))), Ev(uint32_t(mode)), Ev(Bits(a4)), Ev(a5), Ev(Bits(a6));
    return Al(1);
}
float *__cdecl StandTileCentre(float *out, const float *position)
{
    Ev(evStand), Ev(0x7dd690), Ev(Norm(P(out)));
    LogWords(position, 3);
    std::memcpy(out, gD.centre, 12);
    return out;
}
float *__cdecl StandGround(float *out, const float *in)
{
    Ev(evStand), Ev(0x7dddc0), Ev(Norm(P(out)));
    LogWords(in, 3);
    const float v[3] = {in[0], in[1], float(gD.height)};
    std::memcpy(out, v, 12);
    return out;
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

using Construct5 = cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t);
struct Fixture {
    Globals globals;
    shape::StandIn construct{0x1d0df0u, static_cast<Construct5>(&cTSString::Construct), &StandConstruct};
    shape::StandIn nodeTag{0xae7900, &nGZSceneGraph::GetNodeTag, &StandNodeTag};
    shape::StandIn attach{0xae1f50, &nGZSceneGraph::AttachAnimation, &Stand22::Attach};
    shape::StandIn blend{0xae5140, &nGZSceneGraph::StartControllerBlend, &StandBlend};
    shape::StandIn tileCentre{0x7dd690, &worldmath::PositionToTileCentre, &StandTileCentre};
    shape::StandIn ground{0x7dddc0, &worldmath::WithGroundHeight, &StandGround};
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{GameAddress<void>(0x824624), shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{GameAddress<void>(0x82540f), shape::CodeOf(&GameDelete)};
    Fixture()
    {
        for (uint32_t cell : kCells) globals.SetWord(cell, 0);
        gFrameworkIndex = fFramework;
    }
};

cRZString &MemberName() { return *reinterpret_cast<cRZString *>(reinterpret_cast<uint8_t *>(&W(wThis)) + Members::kLastTrackName); }
uint32_t &Member(int offset) { return *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(&W(wThis)) + offset); }
static_assert(offsetof(sgwide::Wide, ret) <= Members::kLastStartTick);
static_assert(Members::kLastTrackName + sizeof(cRZString) <= offsetof(sgwide::Wide, ret) + 4 * sgwide::kSlots);

// The container slots (the container, or the owner's sim object when the target lies in its hand).
void SetContainer(sgwide::Wide &c, uint32_t number, uint32_t name)
{
    c.Set(47, 0, Junk16(number));
    c.Set(12, "ddp", 0u, &NodeQuery);
    c.Set(66, 0, gD.count);
    c.Set(68, "d", &W(wEntry));
    c.Set(82, "pdpd", 0u, &SlotName);
    c.Set(92, 0, P(kObjNames[name]));
    c.Set(75, "pd", 0u, &SlotOffset);
    c.Set(84, "pd", gD.facing);
    c.Set(13, "d", Junk16(gD.containerTurn));
    c.Set(61, 0, &W(wCDef));
}

void Wire()
{
    gObjCalls = gChosenCalls = gLooks = gTsCalls = gStage = gStateTries = gAttachCalls = gHeldCalls = 0;
    F(fFramework).Set(3, "ddp", 0u, &FrameworkGet);

    sgwide::Wide &self = W(wThis);
    self.Base(2, &W(wOwner));
    self.Base(3, &W(wList));
    self.Set(23, "pp", 0u, &ChosenName);
    self.text[23] = 1;
    self.Set(26, "dpp", 0u, &LookUpPrefix);
    self.Set(35, "ddd", Junk16(gD.approachEntry));
    // Its third argument (from or to) is a byte local the original pushes as a whole word: the upper three bytes are
    // whatever the stack held there, never written by the function, so only the low byte is compared.
    self.low[35] = 1u << 2;
    self.Set(40, "pdpdd", 0u, &SimObjectName);
    self.Set(42, "dppdp", 0u, &LookUpName);
    Member(Members::kLastStartTick) = gD.m144;
    Member(Members::kLastEventTick) = gD.m148;
    Member(Members::kLastEvent - 4) = 0x5e5e5e5e;
    Member(Members::kLastEvent) = gD.m150;
    Member(Members::kLastEvent2) = gD.m154;
    MemberName().Construct();
    MemberName().mString.assign(kMemberNames[gD.memberName]);

    W(wMgr).Set(24, 0, 0x2424u);
    W(wMgr).Set(26, 0, &W(wObjects));
    W(wObjects).Set(29, "d", 0u, &ObjectAt);

    W(wOwner).Set(120, 0, &W(wOwnerSim));
    W(wOwner).Set(34, 0, gD.a18);
    W(wOwner).Set(53, "p", 0u, &OwnerComposed);

    sgwide::Wide &os = W(wOwnerSim);
    os.Set(0, "dp", 0u, &SimObjectQuery);
    os.Set(9, "ddp", 0u, &ModelQuery);
    os.Set(6, 0, &W(wStack));
    os.Set(19, "d", 0u, &StackShort);
    os.Set(69, "d", gD.held ? P(&W(wTarget)) : 0u);
    os.Set(71, 0, gD.p ? P(&W(wP)) : 0u);
    os.Set(36, 0, Junk16(gD.level));
    SetContainer(os, gD.containerNumber ^ 0x1111, gD.containerName);
    W(wStack).Set(7, "ddddddd", Junk16(gD.target));

    W(wSimObject).Set(119, "d");
    W(wSimObject).Set(120, "d");

    W(wModel).Base(1, &W(wModelUnk));
    W(wModel).Base(2, &W(wModelNode));
    W(wModelNode).Set(24, "dpd", 0u, &AnimatedQuery);
    W(wModelNode).Set(54, "p", 0u, &ActorFrame);
    W(wModelNode).Set(34, 0, gD.lot ? P(&W(wLot)) : 0u);
    W(wAnimated).Base(1, &W(wAnimatedUnk));
    W(wAnimated).Set(54, 0, &W(wClockA));
    W(wClockA).Set(14, 0, &W(wClockB));
    W(wClockB).Set(11, 0, gD.tick);

    sgwide::Wide &t = W(wTarget);
    t.Set(71, 0, ObjAnswer(gD.targetContainer));
    t.Set(74, 0, Junk16(gD.slotIndex16));
    t.Set(47, 0, Junk16(gD.number));
    t.Set(61, 0, &W(wDef));
    t.Set(42, "p", 0u, &TargetAt);
    t.Set(13, "d", 0u, &TargetTurn);
    t.Set(92, 0, P(kObjNames[gD.targetName]));
    SetContainer(W(wContainer), gD.containerNumber, gD.containerName);
    W(wEntry).Set(3, 0, &W(wSlotObj));
    W(wSlotObj).Set(8, 0, gD.entryFlags);
    W(wNode).Base(1, &W(wNodeUnk));
    W(wNode).Set(91, "p", gD.named ? P(&W(wNamed)) : 0u);
    W(wNode).text[91] = 1;
    W(wNode).Set(54, "p", 0u, &NodeFrame);
    W(wNamed).Set(54, "p", 0u, &NamedFrame);

    W(wDef).Set(18, 0, &W(wSrc18));
    W(wDef).Set(70, 0, gD.def70 ? P(&W(wSrc70)) : 0u);
    W(wDef).Set(15, "p", gD.tableOwnerTable);
    W(wSrc18).Set(11, 0, gD.group18);
    W(wSrc70).Set(11, 0, gD.group70);
    W(wCDef).Set(18, 0, &W(wCSrc18));
    W(wCDef).Set(70, 0, gD.cdef70 ? P(&W(wCSrc70)) : 0u);
    W(wCSrc18).Set(11, 0, gD.cgroup18);
    W(wCSrc70).Set(11, 0, gD.cgroup70);

    W(wState).Set(26, "dpd", 0u, &StateAnim);
    W(wState).text[26] = 1;
    for (unsigned a : {unsigned(wAnim), unsigned(wAnimB)}) {
        sgwide::Wide &n = W(a);
        n.Base(1, &W(a + 1));
        n.Set(23, "dd", 0u, &AnimQuery);
        n.Set(52, 0, Junk8(gD.bytes[0]));
        n.Set(50, "d", Junk8(gD.bytes[1]));
        n.Set(55, "d", Junk8(gD.bytes[2]));
        n.Set(53, 0, Junk8(gD.bytes[3]));
        n.Set(17, 0, a == wAnim || gD.events ? P(&W(wEvents)) : 0u);
        n.SetFloat(45, 0, gD.yaw + (a == wAnim ? 0.0f : 0.5f));
        n.SetFloat(36, 0, gD.length);
    }
    W(wEvents).Set(13, 0, gD.animSub);
    W(wEvents).Set(22, "dpddd", gD.eventIndex);
    W(wEvents).text[22] = 2;
    W(wEvents).Set(7, "d", &W(wEv));
    W(wEv).SetFloat(11, 0, gD.eventTime);
    W(wTimingParent).Set(17, "dd", gD.timing ? P(&W(wTiming)) : 0u);
    W(wTiming).Set(0, "dp", 0u, &TimingValue);
    W(wValue).Set(52, "d", gD.value52);
    W(wValue).SetFloat(47, "dd", gD.hold);

    W(wCurve).Base(1, &W(wCurveUnk));
    W(wCurve).table[2] = reinterpret_cast<void *>(&Report<std::make_index_sequence<13>>::Curve);
    W(wBlender).Base(1, &W(wBlenderUnk));
    W(wAttached).Base(1, &W(wAttachedUnk));
    W(wAttached).Base(2, &W(wAttachedCtl));

    W(wSim).Set(18, 0, gD.id);
    W(wSim).Set(19, "d");
    W(wSim).Set(5, 0, Junk16(gD.sim5));
    // cITSTreeStackElem slots 5 (GetWord1a), 9 (GetTreeId) and 14 (GetNodeIndex) take no argument (ret 0).
    W(wSim).Set(9, 0, Junk16(gD.sim9));
    W(wSim).Set(14, 0, Junk16(gD.sim14));
    W(wSim).Set(12, 0, Junk16(gD.sim12));
    W(wSim).Set(20, 0, &W(wSimSub));
    W(wSimSub).Set(38, 0, gD.simSub);

    sgwide::Wide &list = W(wList);
    list.table[1] = reinterpret_cast<void *>(&Report<std::make_index_sequence<30>>::Fn); // ret 0x78: 30 arguments
    list.Set(15, "d", 0u, &KeptTrack);
    list.Set(2, "p");
    list.Set(12, "pp", 0u, &Queue);
    list.Set(13, "p", 0u, &TakeEvent);
    list.Set(16, "ddd", 0u, &HeldItem);
    list.low[16] = 2; // the side, a byte the original pushes from a partly written word
    list.Set(22, "p", 0u, &HeldIndex);
    W(wHeld0).Set(33, 0, gD.heldCtl & 1 ? P(&W(wHeldCtl)) : 0u);
    W(wHeld1).Set(33, 0, gD.heldCtl & 2 ? P(&W(wHeldCtl)) : 0u);

    sgwide::Wide &k = W(wTrack);
    k.Base(1, &W(wTrackUnk));
    for (unsigned s : {2u, 5u, 6u, 8u, 9u, 10u, 12u, 13u, 16u, 17u, 19u, 21u, 23u, 24u, 27u}) k.Set(s, "d");
    k.Set(57, "ddd"); // cIAnimRequest::SetTreeFrame (node index, tree id, word 1a)
    k.Set(3, "p"), k.text[3] = 1;
    k.Set(4, "p"), k.text[4] = 1;
    k.Set(25, "p"), k.text[25] = 1;
    k.Set(7, "p");
    k.Set(20, "p", 0u, &LogPlacement);
    k.Set(26, "dp");
    k.Set(29, 0, P(kChosen[gD.trackName]));
    k.Set(47, 0, gD.ended);
    k.Set(53, 0, gD.keptHeld);
    k.Set(52, 0, gD.keptState);
    k.Set(48, 0, gD.keptOther);

    W(wP).Set(47, 0, Junk16(gD.s));
    W(wLot).Set(27, 0, gD.lotKey);
    W(wPool).Set(11, "d", gD.q ? P(&W(wQ)) : 0u);

    // Slot 234 is beyond the wide fakes' 192 slots: a private vtable, the fake's own slots then Big234.
    for (unsigned i = 0; i < 256; ++i) gOwnerSimVt[i] = i < sgwide::kSlots ? os.table[i] : nullptr;
    gOwnerSimVt[234] = reinterpret_cast<void *>(&Big234<>);
    os.vt = gOwnerSimVt;
}

void Quaternion(std::mt19937 &gen, float *q)
{
    float n = 0.0f;
    for (int i = 0; i < 4; ++i) q[i] = Range(gen, -1.0f, 1.0f), n += q[i] * q[i];
    n = std::sqrt(n);
    if (n < 0.01f) q[0] = q[1] = q[2] = 0.0f, q[3] = 1.0f, n = 1.0f;
    for (int i = 0; i < 4; ++i) q[i] /= n;
    if (gen() % 4 == 0) q[0] = q[1] = 0.0f, q[2] = gen() % 2 ? 0.70710677f : 0.0f, q[3] = q[2] ? 0.70710677f : 1.0f;
}
void Frame(std::mt19937 &gen, float *f)
{
    for (int i = 0; i < 3; ++i) f[i] = Range(gen, -60.0f, 60.0f);
    if (gen() % 4 == 0) f[2] = 0.0f;
    Quaternion(gen, f + 3);
}

float Hold(std::mt19937 &gen)
{
    switch (gen() % 9) {
    case 0: return -1.0f;
    case 1: return 0.0f;
    case 2: return 0.2f;
    case 3: return std::nextafter(0.2f, 1.0f);
    case 4: return 0.325f; // 0.2 after the approach's 0.125
    case 5: return 0.125f; // 0 after it
    case 6: return 1.0f;
    default: return Range(gen, -0.5f, 0.6f);
    }
}

void DrawCase(std::mt19937 &gen)
{
    for (uint8_t &b : gD.op) b = uint8_t(gen());
    uint8_t *op = gD.op;
    op[Op::kMode] = uint8_t(Pick(gen, {0, 0, 0, 1, 1, 2, 0xff}));
    const uint8_t mode = op[Op::kMode];
    gD.id = gen() % 4 ? 0 : Pick(gen, {1, 0xa0200000u, 0xa0000001u, gen()});
    gD.keptTrack = gD.id ? gen() % 3 != 0 : gen() % 8 == 0;
    gD.counter = Pick(gen, {0, 0xff, 0x7ff, 0xffffffffu, gen()});
    for (uint32_t &s : gD.stack) s = Pick(gen, {0, 0, 1, 0x10000, 0xffff, 0x8000, gen()});
    // The side of a new reach (the start path runs only for id 0).
    const uint32_t side = (op[Op::kFlags] & 2) && uint16_t(gD.stack[3]) != 0 ? 1 : 0;

    gD.count = Pick(gen, {1, 2, 5, 0x100, 0x7fff});
    const uint32_t slot = Pick(gen, {0, gD.count - 1, gen() % gD.count, side});
    const bool slotValid = slot < gD.count;
    gD.target = gen();
    gD.held = gen() % 8 != 0;
    if (mode == 0) {
        gD.objAnswer[0] = gen() % 8 ? 1 : 0;
        gD.targetContainer = Pick(gen, {0, 2, 2, 3});
        gD.slotIndex16 = slotValid ? slot : 0;
        if (gD.targetContainer == 3 && gen() % 2) gD.slotIndex16 = side; // in hand
        if (gD.targetContainer == 3 && gD.slotIndex16 >= gD.count) gD.slotIndex16 = side;
        if (gen() % 6 == 0 && gD.targetContainer == 0) gD.slotIndex16 = gen(); // ignored on the floor
    } else {
        gD.objAnswer[0] = mode == 1 ? Pick(gen, {0, 2, 2, 3}) : 1;
        gD.targetContainer = Pick(gen, {0, 2, 3});
        gD.slotIndex16 = gen();
        const uint32_t s = slotValid ? slot : 0;
        if (op[Op::kFlags] & 1) gD.stack[0] = s;
        else if (s < 256) op[Op::kSlotIndex] = uint8_t(s);
        else op[Op::kFlags] |= 1, gD.stack[0] = s;
        if (!(op[Op::kFlags] & 1) && gen() % 2) op[Op::kSlotIndex] = uint8_t(gD.count > 255 ? gen() : gen() % gD.count);
    }
    gD.objAnswer[1] = Pick(gen, {0, 1});
    gD.objAnswer[2] = Pick(gen, {0, 1});
    gD.number = Pick(gen, {0, 1, 0xffff, 0x8000, gen()});
    gD.containerNumber = Pick(gen, {0, 2, 0xfffe, gen()});
    gD.targetName = gen() % 3;
    gD.containerName = gen() % 3;
    gD.entryFlags = Pick(gen, {0, 0x20000, 0xfffdffffu, 0xffffffffu, gen()});
    gD.slotName = gen() % 3;
    gD.slotNameWrite = gen() % 4 != 0;
    gD.named = gen() % 3 != 0;
    gD.namedStatic = gen() % 2;
    Frame(gen, gD.actor);
    Frame(gen, gD.nodeFrame);
    Frame(gen, gD.namedFrame);
    for (float &f : gD.offset) f = Range(gen, -2.0f, 2.0f);
    for (float &f : gD.at) f = Range(gen, -60.0f, 60.0f);
    for (float &f : gD.centre) f = Range(gen, -60.0f, 60.0f);
    gD.atStatic = gen() % 2;
    gD.height = gen() % 3 ? uint32_t(gen() % 40) : 0;
    gD.facing = Pick(gen, {0, 1, 2, 7, 8, 9, 0xffffffffu, 0x80000000u, gen()});
    gD.containerTurn = Pick(gen, {0, 1, 4, 7, 0xffff, 0x8000, gen()});
    gD.notch = Pick(gen, {0, 1, 3, 7, 8, 0xffff, gen()});
    gD.step = Pick(gen, {0, 0, 1, 2, 3, 4, 8, 0xffff, 0x8000, gen()});
    gD.level = Pick(gen, {0, 1, 2, 0xffff, 0x8000, gen()});

    gD.which = Pick(gen, {0, 1, 0x81, gen()});
    gD.auxName = gen() % 3;
    for (uint32_t &l : gD.look) l = gen() % 8;
    if (gen() % 4 == 0) gD.look[0] = 0;
    for (uint32_t &c : gD.chosen) c = Pick(gen, {1, 1, 1, 2, 3, 7, 0x10001u, 0xffffffffu});
    gD.chosenWrite = gen() % 3 ? 0 : gen();

    gD.def70 = gen() % 3 != 0;
    gD.cdef70 = gen() % 3 != 0;
    gD.tableOwnerTable = gen();
    gD.group18 = gen(), gD.group70 = gen(), gD.cgroup18 = gen(), gD.cgroup70 = gen();
    for (uint32_t &s : gD.ts) s = gen() % 5;
    gD.approachEntry = Pick(gen, {0, 1, 5, 0xffff, gen()});

    for (unsigned s = 0; s < 5; ++s) {
        gD.prefix[s] = gen() % 4;
        gD.fallback[s] = gen() % 3 ? 0 : gen() % 4;
        gD.firstAnim[s] = Pick(gen, {0, 1, 1, 2});
        gD.fallbackAnim[s] = Pick(gen, {0, 1, 2});
    }
    // The approach (stage 1) always finds an animation with events (wAnim).
    if (gD.firstAnim[1] != 1) {
        if (gD.fallback[1] != 0 && gen() % 2) gD.firstAnim[1] = 0, gD.fallbackAnim[1] = 1;
        else gD.firstAnim[1] = 1;
    }
    gD.tag = gen() % 4;
    gD.isRequest = Pick(gen, {0, 1, 0x100, 0xabcd0001u, 0xffffff00u});
    for (uint32_t &b : gD.bytes) b = gen();
    gD.animSub = gen();
    gD.events = gen() % 2;
    gD.yaw = Range(gen, -7.0f, 7.0f);
    switch (gen() % 6) {
    case 0: gD.length = 466.66666f; break;
    case 1: gD.length = std::nextafter(466.66666f, 0.0f); break;
    case 2: gD.length = 0.0f; break;
    default: gD.length = Range(gen, 0.0f, 3000.0f); break;
    }
    switch (gen() % 8) {
    case 0: gD.eventTime = 0.0f; break;
    case 1: gD.eventTime = -0.0f; break;
    case 2: gD.eventTime = 233.33333f; break;
    case 3: gD.eventTime = std::nextafter(233.33333f, 0.0f); break;
    case 4: gD.eventTime = gD.length; break;
    default: gD.eventTime = Range(gen, 0.0f, 2000.0f); break;
    }
    gD.eventIndex = Pick(gen, {0, 1, 5, 0x7fffffffu, 0xfffffffeu});
    gD.timingParent = gen() % 4 != 0;
    gD.timing = gen() % 4 != 0;
    gD.valueOk = Pick(gen, {0, 1, 1, 0x100, 0xabcd0001u});
    gD.valueWrite = (gD.valueOk & 0xff) ? 1u : gen() % 2;
    gD.value52 = Pick(gen, {0, 1, 0x100, gen()});
    gD.hold = Hold(gen);
    gD.a17 = gen(), gD.a18 = gen();
    gD.attachMask = gen() % 4 ? gen() : 0xff;
    gD.tick = Pick(gen, {0, 0x7fffff00u, gen()});
    gD.sim12 = gen(), gD.sim5 = gen(), gD.sim9 = gen(), gD.sim14 = gen(), gD.simSub = gen();
    gD.p = gen() % 4 != 0;
    gD.s = Pick(gen, {0, 0, 1, 0x10000, 0xffff, gen()});
    gD.lot = gen() % 4 != 0;
    gD.lotKey = gen();
    gD.q = gen() % 3 != 0;
    gD.queued[0] = gen() % 3 == 0 ? 0 : gen();
    gD.queued[1] = gen();
    gD.trackName = gen() % 2;
    gD.memberName = gen() % 2;
    gD.heldItems = gen() % 4;
    for (uint32_t &i : gD.heldIndex) i = Pick(gen, {0, 1, 2, 0xffffffffu, gen() % 100});
    gD.heldCtl = gen() % 4;
    gD.keptHeld = Pick(gen, {0, 1, 0xffffffffu, 0x80000000u, gen() & 0x7fffffff});
    gD.keptState = Pick(gen, {0x65, 0x66, 0x64, 0x67, 0, 1, 0xffffffffu, 0xffffff9du, 0x80000000u, gen() & 0x7fffffff});
    gD.keptOther = Pick(gen, {0, 1, 0xffffffffu, gen() & 0x7fffffff});
    gD.ended = Pick(gen, {Members::kNoEnd, Members::kNoEnd, 0, Members::kNoEnd + 1, gen()});
    gD.m144 = gen(), gD.m148 = gen(), gD.m150 = gen(), gD.m154 = gen();
}

} // namespace

// 0x27aae0 Reach: a kept id (its track found or not; the track's held and other objects gone or not, its state taking,
// putting, other, negative; ended or not) or a new reach (the side from the stack, the id counter wrapping); taking
// (the target found or not, in a container, in the sim's own hand or on the floor), putting into a container (or none)
// or on the floor (the held object or none); slot indexes from the target, the operand or the stack, at the ends of the
// container's slots; named slots (the name written or not, the named node found or not, its frame static or in place),
// the slot's offset and facing, the target's position (static or in place) and turn, the floor tile ahead (the level,
// the notch step dividing it or not); the names (looked up once or twice, split at a comma or not, prefixed with a
// dash at 3 or not, rewritten by the chosen-name slot), the reset pose (generic or through the string tables, their
// groups and fallback definitions), the approach entry from slot 35 or the operand, the stages' animations (found by
// prefix, by fallback or not at all), their request flag, the hold time (clamped at 0 and 0.2), event times and lengths
// at the fade limits, the attached animation given or not, the lot's object, the queued event kept or not; putting's
// follow-through blending the held items' controllers.
DIFF_TEST(sg_animatable_reach, 0x27aae0)
{
    Fixture fixture;
    using Fn = uint32_t(__thiscall *)(void *, void *, const uint8_t *);
    auto original = ctx.Original<Fn>(0x27aae0);
    gEv.reserve(1 << 18);
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x27aae0u);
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
            const uint32_t result =
                side == 0 ? original(&W(wThis), &W(wSim), op) : cAnimatableReachBodies::Reach(&W(wThis), nullptr, &W(wSim), op);
            frees.Stop();
            Blob b = gEv;
            b.push_back(0xeeee);
            b.push_back(result);
            b.push_back(uint32_t(frees.Count()));
            size_t sizes[256];
            const size_t n = frees.SortedSizes(sizes, 256);
            for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
            b.push_back(frees.Overflowed());
            b.push_back(gObjCalls), b.push_back(gChosenCalls), b.push_back(gLooks), b.push_back(gTsCalls);
            b.push_back(gStage), b.push_back(gAttachCalls), b.push_back(gHeldCalls);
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
        Same(ctx, outcome[0], outcome[1], "reach", seed);
    }
}
