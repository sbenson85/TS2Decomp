#pragma once
// Fixture for nTSSG::cLocomotable's path-following bodies (lane 261127b, cluster AN-LOCO-4; src/sg/LocomotableFollow.h):
// a cLocomotable-shaped block (0x400 bytes, registered) used as `this`, its faces answering through embedded drawfx
// fakes, its two walk records (+0x1a4 live, +0x278 saved) drawn per seed with every pointer word null or one of the
// objects below, and the services the bodies reach.
//
//   +0      the primary vfptr (fake 400: the own slots the bodies call, kPrimary below)
//   +4      the vbptr: {-4, aggregate +0x354, cIObject +0x35c, cIAnimatable +0x368}, each relative to +4
//   +0x1a4  the live walk, +0x278 the saved walk, +0x34c the saved kind
//
// Objects with a vbptr (step lists, counted references, choreography requests, the queue, the handler, the resource,
// MakeRequest's answer, IK targets, the state clock) are animfx::VbObj records in one registered range. Each fake's
// slots come from a real producer or consumer (named per table); slots whose interface is not established yet are
// named for what the bodies do with them (see the report's unestablished receivers).
#include "sg_animatable_fx.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>

namespace locofx {

using animfx::kNone;
using animfx::NoneSlots;
using animfx::VbObj;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

#define LOCOFX_IFACE(var, name, n, slots)                                                                               \
    inline constexpr auto var##Slots = slots;                                                                           \
    inline constexpr drawfx::Iface var{name, n, var##Slots.data(), false, drawfx::kTestTable}

// cLocomotable's primary table: the own slots the bodies call (0x2811a0 46; 0x285c90 46; 0x285a60 47; 0x282730 44, 46,
// 49, 50, 53; 0x284590 20). 49's third argument is the caller's out word (a one-word pointee, 'F1': logged by the word
// it holds); 50's targets are the object 49 wrote or null.
LOCOFX_IFACE(kPrimary, "cLocomotable", 70, ([] {
                 auto r = NoneSlots<70>();
                 r[20] = {1, Ret::Int, true, "BindRequest", "a"};
                 r[44] = {3, Ret::Int, true, "FollowStep", "auu"};
                 r[46] = {1, Ret::Int, true, "IsWalking", "a"};
                 r[47] = {1, Ret::Int, true, "IsFollowing", "a"};
                 r[49] = {3, Ret::Int, true, "EndStep", "auF1"};
                 r[50] = {5, Ret::Int, true, "EndPose", "ufuua"};
                 r[53] = {1, Ret::Int, true, "StopWalk", "u"};
                 return r;
             }()));
// cIAnimatable as the walk uses it (cAnimatable's slots 4/5 set +0x144/+0x148, 24-26 read +0x144..+0x14c; MakeRequest
// 0x26bfc0 as 0x284590 calls it: a1 queue, a5 name, a6 the IK targets or resource, a15 &layer).
LOCOFX_IFACE(kAnimatable, "cIAnimatable", 31, ([] {
                 auto r = NoneSlots<31>();
                 r[0] = {26, Ret::Int, true, "MakeRequest", "uauausauuuufuufF1uuuuuuuuuu"};
                 r[4] = {1, Ret::Int, true, "SetAnimStart", "u"};
                 r[5] = {1, Ret::Int, true, "SetAnimEnd", "u"};
                 r[24] = {0, Ret::Int, true, "AnimStart", ""};
                 r[25] = {0, Ret::Int, true, "AnimEnd", ""};
                 r[26] = {0, Ret::Float, true, "AnimSpeed", ""};
                 return r;
             }()));
// cIChoreoRequest (sg/cIChoreoRequest.h): SetState, Node, EndTickEstimate, CurrentTick (consumers 0x285a60, 0x2811a0).
LOCOFX_IFACE(kChoreo, "cIChoreoRequest", 61, ([] {
                 auto r = NoneSlots<61>();
                 r[7] = {3, Ret::Int, true, "SetState", "uub"};
                 r[28] = {0, Ret::Int, true, "Node", ""};
                 r[36] = {1, Ret::Int, true, "EndTickEstimate", "b"};
                 r[39] = {0, Ret::Int, true, "CurrentTick", ""};
                 return r;
             }()));
// cIChoreoRequestLoco (sg/cIChoreoRequestLoco.h): EndWalk, DurationMs (0x285a60).
LOCOFX_IFACE(kLoco, "cIChoreoRequestLoco", 24, ([] {
                 auto r = NoneSlots<24>();
                 r[17] = {3, Ret::Int, true, "EndWalk", "ubb"};
                 r[23] = {0, Ret::Float, true, "DurationMs", ""}; // a double in ST0: drawn as a float
                 return r;
             }()));
// cIChoreoQueue (sg/cIChoreoQueue.h): Update, GetManager, FindHandler (0x285a60, 0x284590).
LOCOFX_IFACE(kQueue, "cIChoreoQueue", 84, ([] {
                 auto r = NoneSlots<84>();
                 r[1] = {5, Ret::Int, true, "Update", "uuuuu"};
                 r[54] = {0, Ret::Int, true, "GetManager", ""};
                 r[59] = {3, Ret::Int, true, "FindHandler", "uF1u"};
                 return r;
             }()));
// cIChoreoHandlerLoco (sg/cChoreoHandlerLoco.h): EntryAt, EntryCount (0x284590).
LOCOFX_IFACE(kHandler, "cIChoreoHandlerLoco", 8, ([] {
                 auto r = NoneSlots<8>();
                 r[4] = {1, Ret::Int, true, "EntryAt", "u"};
                 r[7] = {0, Ret::Int, true, "EntryCount", ""};
                 return r;
             }()));
// A handler entry (EntryAt's answer, not yet a named interface): 7 (1, -1) an index, 5 (index) the resource.
LOCOFX_IFACE(kEntry, "LocoEntry", 8, ([] {
                 auto r = NoneSlots<8>();
                 r[5] = {1, Ret::Int, true, "ResourceAt", "u"};
                 r[7] = {2, Ret::Int, true, "FindIndex", "uu"};
                 return r;
             }()));
// The resource's word-1 base (cIGZUnknown counting, slot 17 the animation name; 0x284590).
LOCOFX_IFACE(kResourceBase, "ResourceBase", 18, ([] {
                 auto r = NoneSlots<18>();
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[17] = {0, Ret::Int, true, "Name", ""};
                 return r;
             }()));
// The path's step list (the walk's +0x04; 0x281870: 16 count, 8 step at, 11 distance at, 22 width).
LOCOFX_IFACE(kSteps, "LocoSteps", 23, ([] {
                 auto r = NoneSlots<23>();
                 r[8] = {1, Ret::Int, true, "StepAt", "u"};
                 r[11] = {1, Ret::Float, true, "DistanceAt", "u"};
                 r[16] = {0, Ret::Int, true, "Count", ""};
                 r[22] = {0, Ret::Float, true, "Width", ""};
                 return r;
             }()));
// A step (StepAt's answer; 0x281870: 11 its node index, -1 none).
LOCOFX_IFACE(kStep, "LocoStep", 12, ([] {
                 auto r = NoneSlots<12>();
                 r[11] = {0, Ret::Int, true, "Node", ""};
                 return r;
             }()));
// The step events list (the walk's +0x20; 0x2814e0, 0x281870): 7 at, 8 push, 11 clear, 13 count.
LOCOFX_IFACE(kEvents, "LocoEvents", 14, ([] {
                 auto r = NoneSlots<14>();
                 r[7] = {1, Ret::Int, true, "At", "u"};
                 r[8] = {1, Ret::Int, true, "Push", "a"};
                 r[11] = {0, Ret::Int, true, "Clear", ""};
                 r[13] = {0, Ret::Int, true, "Count", ""};
                 return r;
             }()));
// A step event key (framework class 0x3b427765, 0x281870): 2 release, 7 value, 8 kind, 10 (key, text).
LOCOFX_IFACE(kKey, "LocoEventKey", 11, ([] {
                 auto r = NoneSlots<11>();
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[7] = {1, Ret::Int, true, "SetValue", "f"};
                 r[8] = {1, Ret::Int, true, "SetKind", "u"};
                 r[10] = {2, Ret::Int, true, "SetText", "ss"};
                 return r;
             }()));
// The scene graph system service (cell 0x10cc458): slot 52 the clock object (word 2 its timer; AnimatablePlay.cpp).
LOCOFX_IFACE(kState, "SgSystem", 53, ([] {
                 auto r = NoneSlots<53>();
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[52] = {0, Ret::Int, true, "Clock", ""};
                 return r;
             }()));
#undef LOCOFX_IFACE

constexpr unsigned kBlockSize = 0x400, kMaxSteps = 8, kMaxKeys = 8, kMaxEntries = 4;
constexpr uint32_t kBlockTag = 0x7b100000, kObjectsTag = 0x7c100000;
constexpr uint32_t kStateCell = 0x10cc458, kIkNameCell = 0xff9074;
constexpr uint32_t kQueueIid = 0x1aff3bd4, kHandlerIid = 0xdc152dbf, kKeyClass = 0x3b427765;
constexpr uint32_t kLive = 0x1a4, kSaved = 0x278, kSavedKind = 0x34c;
constexpr uint32_t kFaces[3] = {0x354, 0x35c, 0x368};
constexpr int32_t kNoTick = int32_t(0x80000100u), kNoAnimTick = 0x7fffff00;

struct Objects {
    VbObj steps[2];    // step lists (own kSteps, word 1 counted)
    VbObj refs[4];     // counted references (word 1)
    VbObj requests[2]; // cIChoreoRequestLoco faces (own kLoco, word 1 counted, word 2 cIChoreoRequest)
    VbObj queue;       // the choreography queue (own kQueue, word 1 counted)
    VbObj handler;     // the loco handler (own kHandler, word 1 counted)
    VbObj resource;    // the end pose's resource (word 1 kResourceBase)
    VbObj made;        // MakeRequest's answer (word 2 its face)
    VbObj targets[2];  // IK targets: [0] EndStep's, [1] MakeIKTargetsFromNames' (word 1 counted)
    VbObj clock;       // the state service's clock (word 2 its timer)
};

struct World {
    alignas(8) uint8_t block[kBlockSize];
    int32_t vbtable[4];
    Objects objs;
    Fake primary, aggregate, object, animatable, owner;
    Fake steps[2], stepsBase[2], step[kMaxSteps], refBase[4];
    Fake loco[2], requestBase[2], choreo[2];
    Fake queue, queueBase, manager, timer, handler, handlerBase, entry[kMaxEntries], resourceBase;
    Fake made, madeFace, targetsBase[2], clockTimer;
    Fake events[2], key[kMaxKeys], com, state;
    // modes, drawn by the test
    unsigned findMode;    // FindExtension: 0 true, 1 false (nothing written), 2 false with the queue written (counted)
    unsigned handlerMode; // FindHandler: likewise
    bool clockNull;       // the state service's clock is null
    unsigned endStepMode; // EndStep: 0 leaves the out word, 1 writes EndStep's targets (counted)
    unsigned ikMode;      // MakeIKTargetsFromNames: 0 nothing, 1 writes its targets (counted) and answers true
    bool makeNull;        // MakeRequest answers null
    unsigned eventCount;  // the events lists' Count
    unsigned stepCount;   // the step lists' Count
    unsigned keys;        // keys handed out so far
    float distance[kMaxSteps];
};
inline World gw;

inline const char *const kResourceNames[] = {"a2o-walk-stop", "", "c2o-stand"};
inline const char kIkName[] = "ik-current-pose";

// ---- handlers ----
// cIObject::FindExtension(iid, out, start): the queue (counted through word 1) per findMode.
inline uint32_t FindExtension(Fake &, const uint32_t *a)
{
    if (a[0] != kQueueIid || gw.findMode == 1) return 0;
    ++gw.queueBase.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &gw.objs.queue;
    return gw.findMode == 0;
}
// cIChoreoQueue::FindHandler(iid, out, 0): the loco handler (counted) per handlerMode.
inline uint32_t FindHandler(Fake &, const uint32_t *a)
{
    if (a[0] != kHandlerIid || gw.handlerMode == 1) return 0;
    ++gw.handlerBase.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &gw.objs.handler;
    return gw.handlerMode == 0;
}
inline uint32_t EntryAt(Fake &, const uint32_t *a)
{
    return a[0] < kMaxEntries && gw.entry[a[0]].value[0] ? P(&gw.entry[a[0]]) : 0;
}
// An entry's ResourceAt: the resource when its value word 1 says so.
inline uint32_t ResourceAt(Fake &self, const uint32_t *) { return self.value[1] ? P(&gw.objs.resource) : 0; }
inline uint32_t StepAt(Fake &, const uint32_t *a) { return P(&gw.step[a[0] % kMaxSteps]); }
inline uint32_t DistanceAt(Fake &, const uint32_t *a) { return std::bit_cast<uint32_t>(gw.distance[a[0] % kMaxSteps]); }
inline uint32_t StepCount(Fake &, const uint32_t *) { return gw.stepCount; }
inline uint32_t EventAt(Fake &, const uint32_t *a) { return P(&gw.key[a[0] % kMaxKeys]); }
inline uint32_t EventCount(Fake &, const uint32_t *) { return gw.eventCount; }
// cIGZCOM::GetClassObject(class, iid, out): a new key for the step event class, counted.
inline uint32_t GetClassObject(Fake &, const uint32_t *a)
{
    if (a[0] != kKeyClass) return 0;
    Fake &k = gw.key[gw.keys++ % kMaxKeys];
    ++k.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &k;
    return 1;
}
// EndStep(walk, flag, out): EndStep's targets into *out (counted) per endStepMode.
inline uint32_t EndStep(Fake &, const uint32_t *a)
{
    if (gw.endStepMode == 1 && a[2]) {
        ++gw.targetsBase[0].refs;
        *reinterpret_cast<void **>(uintptr_t(a[2])) = &gw.objs.targets[0];
    }
    return 0;
}
inline uint32_t MakeRequest(Fake &, const uint32_t *) { return gw.makeNull ? 0 : P(&gw.objs.made); }

// Stand-ins on both sides: GZCOM (0x1ae18d) and MakeIKTargetsFromNames (0xae6290, verified; its
// own test is tests/sg_utilities_ik.cpp).
inline void *StandFramework()
{
    drawfx::Note("director framework", 0u);
    return &gw.com;
}
inline bool StandIkTargets(void *subject, void **out)
{
    drawfx::Note("ik targets", {drawfx::Ptr(subject), uint32_t(*out != nullptr)});
    if (gw.ikMode == 0) return false;
    ++gw.targetsBase[1].refs;
    *out = &gw.objs.targets[1];
    return true;
}

// ---- the world ----
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    std::mt19937 rng(seed * 2654435761u + 17u);
    using animfx::InitVb;
    gw.primary.Reset<kPrimary>(400);
    gw.aggregate.Reset<animfx::kAggregate>(401);
    gw.object.Reset<animfx::kObject>(402);
    gw.animatable.Reset<kAnimatable>(403);
    gw.owner.Reset<animfx::kOwner>(404);
    for (unsigned i = 0; i < 2; ++i) {
        gw.steps[i].Reset<kSteps>(410 + i);
        gw.stepsBase[i].Reset<animfx::kUnknown>(412 + i);
        gw.loco[i].Reset<kLoco>(414 + i);
        gw.requestBase[i].Reset<animfx::kUnknown>(416 + i);
        gw.choreo[i].Reset<kChoreo>(418 + i);
        gw.targetsBase[i].Reset<animfx::kUnknown>(420 + i);
        gw.events[i].Reset<kEvents>(422 + i);
    }
    for (unsigned i = 0; i < kMaxSteps; ++i) gw.step[i].Reset<kStep>(430 + i);
    for (unsigned i = 0; i < 4; ++i) gw.refBase[i].Reset<animfx::kUnknown>(440 + i);
    gw.queue.Reset<kQueue>(450);
    gw.queueBase.Reset<animfx::kUnknown>(451);
    gw.manager.Reset<animfx::kManager>(452);
    gw.timer.Reset<animfx::kTimer>(453);
    gw.handler.Reset<kHandler>(454);
    gw.handlerBase.Reset<animfx::kUnknown>(455);
    for (unsigned i = 0; i < kMaxEntries; ++i) gw.entry[i].Reset<kEntry>(456 + i);
    gw.resourceBase.Reset<kResourceBase>(460);
    gw.made.Reset<animfx::kOpaque>(461);
    gw.madeFace.Reset<animfx::kOpaque>(462);
    gw.clockTimer.Reset<animfx::kTimer>(463);
    for (unsigned i = 0; i < kMaxKeys; ++i) gw.key[i].Reset<kKey>(470 + i);
    gw.com.Reset<animfx::kCom>(480);
    gw.state.Reset<kState>(481);

    gw.object.On(24, &FindExtension);
    gw.object.Returns(120, &gw.owner);
    gw.queue.On(59, &FindHandler);
    gw.queue.Returns(54, &gw.manager);
    gw.manager.Returns(14, &gw.timer);
    gw.handler.On(4, &EntryAt);
    for (Fake &e : gw.entry) e.On(5, &ResourceAt);
    for (Fake &s : gw.steps) {
        s.On(8, &StepAt);
        s.On(11, &DistanceAt);
        s.On(16, &StepCount);
    }
    for (Fake &e : gw.events) {
        e.On(7, &EventAt);
        e.On(13, &EventCount);
    }
    gw.com.On(3, &GetClassObject);
    gw.primary.On(49, &EndStep);
    gw.animatable.On(0, &MakeRequest);
    gw.state.Returns(52, &gw.objs.clock);

    // The block: random words (so the two walk records differ everywhere), the vbptr and faces, the primary.
    uint8_t *const base = gw.block;
    for (uint32_t off = 0; off + 4 <= kBlockSize; off += 4) {
        const uint32_t w = rng();
        std::memcpy(base + off, &w, 4);
    }
    *reinterpret_cast<int32_t **>(base + 4) = gw.vbtable;
    gw.vbtable[0] = -4;
    Fake *const faces[3] = {&gw.aggregate, &gw.object, &gw.animatable};
    for (unsigned k = 0; k < 3; ++k) {
        gw.vbtable[k + 1] = int32_t(kFaces[k] - 4);
        faces[k]->Embed(base + kFaces[k]);
    }
    gw.primary.Embed(base);
    drawfx::AddRange(base, kBlockSize, kBlockTag);

    std::memset(&gw.objs, 0, sizeof gw.objs);
    for (unsigned i = 0; i < 2; ++i) {
        InitVb(gw.objs.steps[i], &gw.steps[i], &gw.stepsBase[i], nullptr);
        InitVb(gw.objs.requests[i], &gw.loco[i], &gw.requestBase[i], &gw.choreo[i]);
        InitVb(gw.objs.targets[i], nullptr, &gw.targetsBase[i], nullptr);
    }
    for (unsigned i = 0; i < 4; ++i) InitVb(gw.objs.refs[i], nullptr, &gw.refBase[i], nullptr);
    InitVb(gw.objs.queue, &gw.queue, &gw.queueBase, nullptr);
    InitVb(gw.objs.handler, &gw.handler, &gw.handlerBase, nullptr);
    InitVb(gw.objs.resource, nullptr, &gw.resourceBase, nullptr);
    InitVb(gw.objs.made, &gw.made, nullptr, &gw.madeFace);
    InitVb(gw.objs.clock, nullptr, nullptr, &gw.clockTimer);
    drawfx::AddRange(&gw.objs, sizeof gw.objs, kObjectsTag);

    gw.findMode = gw.handlerMode = gw.endStepMode = gw.ikMode = 0;
    gw.clockNull = gw.makeNull = false;
    gw.eventCount = gw.stepCount = gw.keys = 0;
    for (float &d : gw.distance) d = 0.0f;

    cells.Set(kStateCell, &gw.state);
    cells.Set(kIkNameCell, kIkName);
}

inline uint32_t *Word(uint32_t offset) { return reinterpret_cast<uint32_t *>(gw.block + offset); }
inline float *Float(uint32_t offset) { return reinterpret_cast<float *>(gw.block + offset); }

// A walk record's pointer words drawn: each null or one of its kind's objects.
inline void DrawRecord(uint32_t at, std::mt19937 &rng)
{
    auto pick = [&](void *a, void *b) -> uint32_t { const unsigned k = rng() % 3; return k == 0 ? 0 : P(k == 1 ? a : b); };
    *Word(at + 0x04) = pick(&gw.objs.steps[0], &gw.objs.steps[1]);
    for (unsigned w = 0; w < 5; ++w) *Word(at + 0x08 + 4 * w) = pick(&gw.objs.refs[rng() % 4], &gw.objs.refs[rng() % 4]);
    *Word(at + 0x1c) = pick(&gw.objs.requests[0], &gw.objs.requests[1]);
    *Word(at + 0x20) = pick(&gw.events[0], &gw.events[1]);
}

// The walk records' words (pointers strict), the saved kind and every fake's count.
inline void NoteState()
{
    std::string kinds;
    for (unsigned r = 0; r < 2; ++r) kinds += "uaaaaaaaa" + std::string(0xd4 / 4 - 9, 'u');
    kinds += "u";
    std::vector<uint32_t> words;
    drawfx::Words(words, gw.block + kLive, (kSavedKind + 4 - kLive) / 4, kinds.c_str());
    for (size_t i = 0; i < words.size(); i += 16) {
        std::vector<uint32_t> part(words.begin() + i, words.begin() + (std::min)(words.size(), i + 16));
        drawfx::Note("walk words", {uint32_t(i)});
        for (uint32_t w : part) drawfx::Note("w", w);
    }
    for (Fake *f : drawfx::gFakes) drawfx::Note("refs", {f->id, uint32_t(f->refs)});
}

} // namespace locofx

// ==== MakeWalkRequest (primary 52, 0x281aa0; lane 261127e) ====
// The world above plus what the walk request reaches: the queue (word 1 its cIExtension, whose owner answers a tagged
// node), the speed-change blend and source blend (stood in: MakeTransitionBlend 0xae4900, MakeBlendForSource 0xae4d10,
// both writing a counted object or nothing), the request MakeLocomotionRequest (0xae2280, stood in) writes into the
// walk, the framework's classes (the event handler 0x29d10617, the phase message 0x9d0ce69, the phase event key), the
// animation request the object answers for the walk request, the state service's show-paths flag and the owner's
// slot 234 (past drawfx's 192: a private table). Some of the base world's fakes are reset here with wider tables that
// add the slots this body calls.
namespace walkfx {

using animfx::NoneSlots;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using locofx::gw;
using locofx::VbObj;

#define WALKFX_IFACE(var, name, n, slots)                                                                               \
    inline constexpr auto var##Slots = slots;                                                                           \
    inline constexpr drawfx::Iface var{name, n, var##Slots.data(), false, drawfx::kTestTable}

// cIObject (sg/cObject.h): the base world's slots (0x285a60 FindExtension) and 120 GetOwner, 121 GetWorldHeading.
WALKFX_IFACE(kObject, "cIObject", 122, ([] {
                 auto r = NoneSlots<122>();
                 r[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[24] = {3, Ret::Int, true, "FindExtension", "uaa"};
                 r[120] = {0, Ret::Int, true, "GetOwner", ""};
                 r[121] = {0, Ret::Float, true, "GetWorldHeading", ""};
                 return r;
             }()));
// cIAnimatable (sg/cIAnimatable.h; producers 0x26e6a0 QueueEvent, 0x26bf00 PushBack, 0x26d550 AnimRequestFor): the
// event's 30 words (animation and tag text, sim and owner pointers, the type text at 9) and the base world's slots.
WALKFX_IFACE(kAnimatable, "cIAnimatable", 31, ([] {
                 auto r = NoneSlots<31>();
                 r[0] = {26, Ret::Int, true, "MakeRequest", "uauausauuuufuufF1uuuuuuuuuu"};
                 r[1] = {30, Ret::Int, true, "QueueEvent", "ssaauuuuusuuuuuuuuuuuuuuuuuuuu"};
                 r[2] = {1, Ret::Int, true, "PushBack", "a"};
                 r[4] = {1, Ret::Int, true, "SetAnimStart", "u"};
                 r[5] = {1, Ret::Int, true, "SetAnimEnd", "u"};
                 r[18] = {1, Ret::Int, true, "AnimRequestFor", "a"};
                 r[24] = {0, Ret::Int, true, "AnimStart", ""};
                 r[25] = {0, Ret::Int, true, "AnimEnd", ""};
                 r[26] = {0, Ret::Float, true, "AnimSpeed", ""};
                 return r;
             }()));
// cIChoreoRequestLoco (sg/cIChoreoRequestLoco.h): the base world's 17, 23 and 18 Path, 24 Speed, 31 EndPhase.
WALKFX_IFACE(kLoco, "cIChoreoRequestLoco", 32, ([] {
                 auto r = NoneSlots<32>();
                 r[17] = {3, Ret::Int, true, "EndWalk", "ubb"};
                 r[18] = {0, Ret::Int, true, "Path", ""};
                 r[23] = {0, Ret::Float, true, "DurationMs", ""};
                 r[24] = {0, Ret::Float, true, "Speed", ""};
                 r[31] = {0, Ret::Float, true, "EndPhase", ""};
                 return r;
             }()));
// The scene graph system service (cTSSGSystem; sg/SgSystemService.h): 52 the clock, 68 the show-paths flag (+0x18a).
WALKFX_IFACE(kState, "SgSystem", 69, ([] {
                 auto r = NoneSlots<69>();
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[52] = {0, Ret::Int, true, "Clock", ""};
                 r[68] = {0, Ret::Int, true, "ShowLocoPaths", ""};
                 return r;
             }()));
// The queue's cIExtension face (its vbptr word 1): 18 GetOwner (sg/cIExtension, the queue's node).
WALKFX_IFACE(kExtension, "cIExtension", 19, ([] {
                 auto r = NoneSlots<19>();
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[18] = {0, Ret::Int, true, "GetOwner", ""};
                 return r;
             }()));
// The extension's owner, asked for its tagged node (QueryInterface, iid 0xe51c10f5), and the node: 26 GetTag
// (GetNodeTag 0xae7900 runs on both sides).
WALKFX_IFACE(kNode, "cICompositionTreeNode", 27, ([] {
                 auto r = NoneSlots<27>();
                 r[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[26] = {0, Ret::Int, true, "GetTag", ""};
                 return r;
             }()));
// nGZSceneDBAnim::cIBlendFunction2 (sg/cBlendFunction2.h): 14 Length, 24 Integral(from, to).
WALKFX_IFACE(kBlend, "cIBlendFunction2", 25, ([] {
                 auto r = NoneSlots<25>();
                 r[14] = {0, Ret::Float, true, "Length", ""};
                 r[24] = {2, Ret::Float, true, "Integral", "ff"};
                 return r;
             }()));
// nTSSG::cIAnimRequest (sg/cIAnimRequest.h): the setters the phase message gets, 58 GetTreeFrame. The int16 setters
// are logged by their low byte here and their low half by the handler (the upper half is not defined by the ABI).
WALKFX_IFACE(kAnimRequest, "cIAnimRequest", 59, ([] {
                 auto r = NoneSlots<59>();
                 r[5] = {1, Ret::Int, true, "SetRequestKind", "u"};
                 r[7] = {1, Ret::Int, true, "SetChoreoRequest", "a"};
                 r[8] = {1, Ret::Int, true, "SetStackObjectId", "b"};
                 r[9] = {1, Ret::Int, true, "SetBehaviorGuid", "u"};
                 r[10] = {1, Ret::Int, true, "SetEventTree", "b"};
                 r[58] = {3, Ret::Int, true, "GetTreeFrame", "aaa"};
                 return r;
             }()));
#undef WALKFX_IFACE

constexpr uint32_t kObjectsTag = 0x7d200000;
constexpr uint32_t kTaggedNodeIid = 0xe51c10f5, kHandlerClass = 0x29d10617, kHandlerIid = 0x3b4265f2;
constexpr uint32_t kMessageClass = 0x9d0ce69, kMessageIid = 0x9d0ce60;

struct Objects {
    VbObj queue;   // the queue (no own slots here; word 1 its extension)
    VbObj blend;   // MakeTransitionBlend's blend (own kBlend, word 1 counted)
    VbObj source;  // MakeBlendForSource's blend (word 1 counted)
    VbObj handler; // the event handler (word 1 counted)
    VbObj message; // the phase message (own kAnimRequest, word 1 counted)
};
struct World {
    Objects objs;
    Fake extension, queueOwner, node, blend, blendBase, sourceBase, handlerBase, message, messageBase, animRequest;
    void *ownerTable[256];
    // modes, drawn by the test
    unsigned blendMode;   // MakeTransitionBlend: 0 nothing, 1 the blend
    unsigned sourceMode;  // MakeBlendForSource: likewise
    unsigned requestMode; // MakeLocomotionRequest: 0 nothing, 1 / 2 request 0 / 1 (counted)
    unsigned nodeMode;    // the owner's QueryInterface: 0 true with the node, 1 false, 2 false with the node written
    bool handlerGiven;    // the framework hands out the event handler
    bool animRequestGiven; // AnimRequestFor answers the animation request
    int32_t triple[3];
};
inline World gx;

inline const char *const kTags[] = {"walker", "", "a2o-sit", nullptr};

// ---- handlers ----
inline uint32_t NodeQuery(Fake &, const uint32_t *a)
{
    if (a[0] != kTaggedNodeIid || gx.nodeMode == 1) return 0;
    ++gx.node.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &gx.node;
    return gx.nodeMode == 0;
}
// cIGZCOM::GetClassObject(class, iid, out): the event handler (when given), the phase message, else the base world's
// key. Each new object counted.
inline uint32_t GetClassObject(Fake &self, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    if (a[0] == kHandlerClass && a[1] == kHandlerIid) {
        if (!gx.handlerGiven) return 0;
        ++gx.handlerBase.refs;
        *out = &gx.objs.handler;
        return 1;
    }
    if (a[0] == kMessageClass && a[1] == kMessageIid) {
        ++gx.messageBase.refs;
        *out = &gx.objs.message;
        return 1;
    }
    return locofx::GetClassObject(self, a);
}
inline uint32_t AnimRequestFor(Fake &, const uint32_t *) { return gx.animRequestGiven ? P(&gx.animRequest) : 0; }
inline uint32_t GetTriple(Fake &, const uint32_t *a)
{
    for (unsigned i = 0; i < 3; ++i) *reinterpret_cast<int32_t *>(uintptr_t(a[i])) = gx.triple[i];
    return 0;
}
inline uint32_t NoteShort(Fake &self, const uint32_t *a)
{
    drawfx::Note("short", {self.id, a[0] & 0xffff});
    return 0;
}
// The owner's slot 234 (SetWalkPending, cTSObject 0x53da20): the byte argument.
inline void __fastcall OwnerSetWalkPending(Fake *self, void *, uint32_t pending)
{
    drawfx::Note("owner SetWalkPending", {self->id, pending & 0xff});
}

// ---- stand-ins (both sides) ----
inline void NoteFloats(const char *label, std::initializer_list<float> values)
{
    for (float v : values) drawfx::NoteFloat(label, v);
}
inline bool StandTransitionBlend(void **out, float rate, int32_t loops, float start, float end, float a6, float a7,
                                 float a8, float a9, float a10, float a11, uint32_t a12, float a13, float a14,
                                 float a15, float a16)
{
    drawfx::Note("transition blend", {drawfx::Ptr(out), uint32_t(*out != nullptr), uint32_t(loops), a12});
    NoteFloats("transition blend f", {rate, start, end, a6, a7, a8, a9, a10, a11, a13, a14, a15, a16});
    if (!gx.blendMode) return false;
    ++gx.blendBase.refs;
    *out = &gx.objs.blend;
    return true;
}
inline bool StandBlendForSource(void **out, float rate, void *source, float a4, float a5, int32_t loops, float start,
                                float end, int32_t mode, float blendIn, float blendOut, float a12, float a13, float a14)
{
    drawfx::Note("source blend", {drawfx::Ptr(out), uint32_t(*out != nullptr), drawfx::Ptr(source), uint32_t(loops),
                                  uint32_t(mode)});
    NoteFloats("source blend f", {rate, a4, a5, start, end, blendIn, blendOut, a12, a13, a14});
    if (!gx.sourceMode) return false;
    ++gx.sourceBase.refs;
    *out = &gx.objs.source;
    return true;
}
inline bool StandLocomotionRequest(void **out, void *node, float a3, void *path, float a5, float a6, float a7, void *a8,
                                   int32_t a9, int32_t a10, float a11, float a12, float a13, float a14, float a15,
                                   float a16, uint32_t a17, uint32_t a18, float a19, void *a20, const float *a21,
                                   uint32_t a22, uint32_t a23, float a24, void *a25, uint32_t a26, uint32_t a27,
                                   uint32_t a28, uint32_t display, uint32_t a30, void *refPath1, void *refPath2)
{
    drawfx::Note("loco request", {drawfx::Ptr(out), uint32_t(*out != nullptr), drawfx::Ptr(node), drawfx::Ptr(path),
                                  drawfx::Ptr(a8), uint32_t(a9), uint32_t(a10), a17, a18, drawfx::Ptr(a20),
                                  drawfx::Ptr(a21), a22, a23, drawfx::Ptr(a25), a26, drawfx::Ptr(a27),
                                  drawfx::Ptr(a28), display & 0xff, a30, drawfx::Ptr(refPath1),
                                  drawfx::Ptr(refPath2)});
    NoteFloats("loco request f", {a3, a5, a6, a7, a11, a12, a13, a14, a15, a16, a19, a24});
    if (!gx.requestMode) return false;
    VbObj &request = gw.objs.requests[gx.requestMode - 1];
    ++gw.requestBase[gx.requestMode - 1].refs;
    *out = &request;
    return true;
}

// ---- the world ----
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    locofx::Build(seed, cells);
    using animfx::InitVb;
    // The base world's fakes with this body's slots added (their handlers and answers set again).
    gw.object.Reset<kObject>(402);
    gw.object.Embed(gw.block + locofx::kFaces[1]);
    gw.object.On(24, &locofx::FindExtension);
    gw.object.Returns(120, &gw.owner);
    gw.animatable.Reset<kAnimatable>(403);
    gw.animatable.Embed(gw.block + locofx::kFaces[2]);
    gw.animatable.On(0, &locofx::MakeRequest);
    for (unsigned i = 0; i < 2; ++i) {
        gw.loco[i].Reset<kLoco>(414 + i);
        gw.loco[i].Embed(&gw.objs.requests[i]);
    }
    gw.state.Reset<kState>(481);
    gw.state.Returns(52, &gw.objs.clock);
    gw.com.On(3, &GetClassObject);
    // The owner's private table: its own slots, then 234.
    for (unsigned i = 0; i < 256; ++i) gx.ownerTable[i] = i < drawfx::kMaxSlots ? gw.owner.table[i] : nullptr;
    gx.ownerTable[234] = reinterpret_cast<void *>(&OwnerSetWalkPending);
    gw.owner.vt = gx.ownerTable;

    gx.extension.Reset<kExtension>(500);
    gx.queueOwner.Reset<kNode>(501);
    gx.node.Reset<kNode>(502);
    gx.blend.Reset<kBlend>(503);
    gx.blendBase.Reset<animfx::kUnknown>(504);
    gx.sourceBase.Reset<animfx::kUnknown>(505);
    gx.handlerBase.Reset<animfx::kUnknown>(506);
    gx.message.Reset<kAnimRequest>(507);
    gx.messageBase.Reset<animfx::kUnknown>(508);
    gx.animRequest.Reset<kAnimRequest>(509);
    gx.extension.Returns(18, &gx.queueOwner);
    gx.queueOwner.On(0, &NodeQuery);
    gx.animRequest.On(58, &GetTriple);
    gx.message.On(8, &NoteShort);
    gx.message.On(10, &NoteShort);
    gw.animatable.On(18, &AnimRequestFor);

    std::memset(&gx.objs, 0, sizeof gx.objs);
    InitVb(gx.objs.queue, nullptr, &gx.extension, nullptr);
    InitVb(gx.objs.blend, &gx.blend, &gx.blendBase, nullptr);
    InitVb(gx.objs.source, nullptr, &gx.sourceBase, nullptr);
    InitVb(gx.objs.handler, nullptr, &gx.handlerBase, nullptr);
    InitVb(gx.objs.message, &gx.message, &gx.messageBase, nullptr);
    drawfx::AddRange(&gx.objs, sizeof gx.objs, kObjectsTag);

    gx.blendMode = gx.sourceMode = gx.requestMode = gx.nodeMode = 0;
    gx.handlerGiven = gx.animRequestGiven = false;
    for (int32_t &t : gx.triple) t = 0;
}

} // namespace walkfx

// ==== EndStep (primary 49, 0x285d60; lane 261127e) ====
// The walkfx world plus what the walk's end reaches: the own slots 38 (the animated root's position, cAnimatable
// 0x270b60: writes 3 floats to its out buffer and returns it), 39 (the root's heading, 0x2709e0), 48 (the placement
// check, 0x2869a0: the transform, the owner's category, 0, 0; a bool), 20 (BindRequest); the object's 26 GetTag,
// 54 GetWorldTransform (a cRigidTransform through the out buffer), 86 OnEvent and 87 OnPostEvent; the request's
// UpdateEvents, HasStarted, IsDone and AnimTime; the queue's word 0xd0 (slot 77); the path's point (steps slot 18);
// the owner's GetCategory, SetFacing and, past drawfx's 192 slots in walkfx's private table, Begin/EndPlacementChange.
namespace endfx {

using animfx::NoneSlots;
using drawfx::Fake;
using drawfx::Ret;
using locofx::gw;
using walkfx::gx;

#define ENDFX_IFACE(var, name, n, slots)                                                                                \
    inline constexpr auto var##Slots = slots;                                                                           \
    inline constexpr drawfx::Iface var{name, n, var##Slots.data(), false, drawfx::kTestTable}

// cLocomotable's primary table (the locofx slots and 38, 39, 48). The out buffers are stack words ('a').
ENDFX_IFACE(kPrimary, "cLocomotable", 70, ([] {
                auto r = NoneSlots<70>();
                r[20] = {1, Ret::Int, true, "BindRequest", "a"};
                r[38] = {1, Ret::Int, true, "RootPosition", "a"};
                r[39] = {0, Ret::Float, true, "RootHeading", ""};
                r[44] = {3, Ret::Int, true, "FollowStep", "auu"};
                r[46] = {1, Ret::Int, true, "IsWalking", "a"};
                r[47] = {1, Ret::Int, true, "IsFollowing", "a"};
                r[48] = {4, Ret::Int, true, "CanPlace", "F7uuu"};
                r[49] = {3, Ret::Int, true, "EndStep", "auF1"};
                r[50] = {5, Ret::Int, true, "EndPose", "ufuua"};
                r[53] = {1, Ret::Int, true, "StopWalk", "u"};
                return r;
            }()));
// cIObject (sg/cObject.h, a cICompositionTreeNode): walkfx's slots and 26 GetTag, 54 GetWorldTransform (out buffer),
// 86 OnEvent(kind, text), 87 OnPostEvent(text).
ENDFX_IFACE(kObject, "cIObject", 122, ([] {
                auto r = NoneSlots<122>();
                r[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
                r[1] = {0, Ret::Int, true, "AddRef", ""};
                r[2] = {0, Ret::Int, true, "Release", ""};
                r[24] = {3, Ret::Int, true, "FindExtension", "uaa"};
                r[26] = {0, Ret::Int, true, "GetTag", ""};
                r[54] = {1, Ret::Int, true, "GetWorldTransform", "a"};
                r[86] = {2, Ret::Int, true, "OnEvent", "us"};
                r[87] = {1, Ret::Int, true, "OnPostEvent", "s"};
                r[120] = {0, Ret::Int, true, "GetOwner", ""};
                r[121] = {0, Ret::Float, true, "GetWorldHeading", ""};
                return r;
            }()));
// cIAnimatable as walkfx has it, QueueEvent's word 25 (the stopped flag) by its low byte: the original sets only that
// byte (a setcc into the stack word; the test's narrowing, shown by rerunning the original with different fills).
ENDFX_IFACE(kAnimatable, "cIAnimatable", 31, ([] {
                auto r = NoneSlots<31>();
                r[0] = {26, Ret::Int, true, "MakeRequest", "uauausauuuufuufF1uuuuuuuuuu"};
                r[1] = {30, Ret::Int, true, "QueueEvent", "ssaauuuuusuuuuuuuuuuuuuuubuuuu"};
                r[2] = {1, Ret::Int, true, "PushBack", "a"};
                r[4] = {1, Ret::Int, true, "SetAnimStart", "u"};
                r[5] = {1, Ret::Int, true, "SetAnimEnd", "u"};
                r[18] = {1, Ret::Int, true, "AnimRequestFor", "a"};
                r[24] = {0, Ret::Int, true, "AnimStart", ""};
                r[25] = {0, Ret::Int, true, "AnimEnd", ""};
                r[26] = {0, Ret::Float, true, "AnimSpeed", ""};
                return r;
            }()));
// cIChoreoRequest (sg/cIChoreoRequest.h): locofx's slots and 3 UpdateEvents, 56 HasStarted, 60 IsDone, 62 AnimTime.
// SetState's third word is passed whole by both sides here (EndStep's flag), so it is compared whole.
ENDFX_IFACE(kChoreo, "cIChoreoRequest", 63, ([] {
                auto r = NoneSlots<63>();
                r[3] = {1, Ret::Int, true, "UpdateEvents", "u"};
                r[7] = {3, Ret::Int, true, "SetState", "uuu"};
                r[28] = {0, Ret::Int, true, "Node", ""};
                r[36] = {1, Ret::Int, true, "EndTickEstimate", "b"};
                r[39] = {0, Ret::Int, true, "CurrentTick", ""};
                r[56] = {0, Ret::Int, true, "HasStarted", ""};
                r[60] = {0, Ret::Int, true, "IsDone", ""};
                r[62] = {0, Ret::Float, true, "AnimTime", ""};
                return r;
            }()));
// cIChoreoQueue (sg/cIChoreoQueue.h): locofx's slots and 77 LookAtClassId.
ENDFX_IFACE(kQueue, "cIChoreoQueue", 84, ([] {
                auto r = NoneSlots<84>();
                r[1] = {5, Ret::Int, true, "Update", "uuuuu"};
                r[54] = {0, Ret::Int, true, "GetManager", ""};
                r[59] = {3, Ret::Int, true, "FindHandler", "uF1u"};
                r[77] = {0, Ret::Int, true, "WordD0", ""};
                return r;
            }()));
// The path's step list: locofx's slots and 18 Point(out, index) (3 floats through the out buffer).
ENDFX_IFACE(kSteps, "LocoSteps", 23, ([] {
                auto r = NoneSlots<23>();
                r[8] = {1, Ret::Int, true, "StepAt", "u"};
                r[11] = {1, Ret::Float, true, "DistanceAt", "u"};
                r[16] = {0, Ret::Int, true, "Count", ""};
                r[18] = {2, Ret::Int, true, "Point", "au"};
                r[22] = {0, Ret::Float, true, "Width", ""};
                return r;
            }()));
// cTSObject (the owner): locofx's slots and 36 GetCategory (an int16 in ax), 170 SetFacing(int32 *, flags).
ENDFX_IFACE(kOwner, "cTSObject", 171, ([] {
                auto r = NoneSlots<171>();
                r[36] = {0, Ret::Int, true, "GetCategory", ""};
                r[47] = {0, Ret::Int, true, "GetObjectId", ""};
                r[71] = {0, Ret::Int, true, "OtherObject", ""};
                r[92] = {0, Ret::Int, true, "GetName", ""};
                r[170] = {2, Ret::Int, true, "SetFacing", "W1u"};
                return r;
            }()));
#undef ENDFX_IFACE

struct World {
    float root[3];      // slot 38's answer
    float transform[7]; // the object's world transform (translation, quaternion)
    float point[3];     // the path's point
    void *targets;      // EndStep's out word for the IK targets
};
inline World ge;

inline uint32_t CopyOut(const uint32_t *a, const float *from, unsigned n)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), from, n * sizeof(float));
    return a[0];
}
inline uint32_t RootPosition(Fake &, const uint32_t *a) { return CopyOut(a, ge.root, 3); }
inline uint32_t WorldTransform(Fake &, const uint32_t *a) { return CopyOut(a, ge.transform, 7); }
inline uint32_t StepPoint(Fake &, const uint32_t *a) { return CopyOut(a, ge.point, 3); }
// The owner's slots 215 / 216 (cTSObject Begin/EndPlacementChange).
inline void __fastcall OwnerBeginPlacement(Fake *self, void *) { drawfx::Note("owner BeginPlacementChange", {self->id}); }
inline void __fastcall OwnerEndPlacement(Fake *self, void *) { drawfx::Note("owner EndPlacementChange", {self->id}); }

inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    walkfx::Build(seed, cells);
    // The fakes this body reaches, with its slots added (their handlers and answers set again).
    gw.primary.Reset<kPrimary>(400);
    gw.primary.Embed(gw.block);
    gw.primary.On(49, &locofx::EndStep);
    gw.primary.On(38, &RootPosition);
    gw.object.Reset<kObject>(402);
    gw.object.Embed(gw.block + locofx::kFaces[1]);
    gw.object.On(24, &locofx::FindExtension);
    gw.object.On(54, &WorldTransform);
    gw.object.Returns(120, &gw.owner);
    gw.animatable.Reset<kAnimatable>(403);
    gw.animatable.Embed(gw.block + locofx::kFaces[2]);
    gw.animatable.On(0, &locofx::MakeRequest);
    gw.animatable.On(18, &walkfx::AnimRequestFor);
    for (unsigned i = 0; i < 2; ++i) {
        gw.choreo[i].Reset<kChoreo>(418 + i);
        gw.steps[i].Reset<kSteps>(410 + i);
        gw.steps[i].Embed(&gw.objs.steps[i]);
        gw.steps[i].On(8, &locofx::StepAt);
        gw.steps[i].On(11, &locofx::DistanceAt);
        gw.steps[i].On(16, &locofx::StepCount);
        gw.steps[i].On(18, &StepPoint);
    }
    gw.queue.Reset<kQueue>(450);
    gw.queue.Embed(&gw.objs.queue);
    gw.queue.On(59, &locofx::FindHandler);
    gw.queue.Returns(54, &gw.manager);
    gw.owner.Reset<kOwner>(404);
    for (unsigned i = 0; i < 256; ++i) gx.ownerTable[i] = i < drawfx::kMaxSlots ? gw.owner.table[i] : nullptr;
    gx.ownerTable[215] = reinterpret_cast<void *>(&OwnerBeginPlacement);
    gx.ownerTable[216] = reinterpret_cast<void *>(&OwnerEndPlacement);
    gx.ownerTable[234] = reinterpret_cast<void *>(&walkfx::OwnerSetWalkPending);
    gw.owner.vt = gx.ownerTable;
    std::memset(&ge, 0, sizeof ge);
}

} // namespace endfx

// ==== FollowOneStep (primary 44, 0x2839f0; lane 261127e) ====
// The endfx world plus what one step of a walk reaches: the block's fourth face (cILocomotable, vbptr word 4 at +0x374,
// slot 3 told of a segment's start), the aggregate face's slot 4 (the person face, iid 0x5a69d3d5, written counted per
// mode) and the person's slots 48 / 49; the own slots 45 Advance, 52 MakeWalkRequest, 54 SaveWalk, 55, 58-60 and 66
// FirstCollision; the handler's cIChoreoHandler face (word 2, slot 0 Update); the requests' cIChoreoRequest slots 2
// Update, 40 Progress, 57 IsSynced, 58 SyncTick and their cIChoreoRequestLoco slots 22 LocoState, 26 StartKey, 27
// StartPhase, 35 Position, 36 Heading, 37 FinalHeading; cIAnimatable slot 6 (the end phase).
//
// The loop runs until the walk's kind settles, so the fakes that move it are sequences: IsDone and the placement check
// (slot 48) answer from a drawn list, then false; MakeWalkRequest writes a request (counted) per a drawn list, then
// always (the game's segment slots 58-60 move the walk on; these fakes only log).
namespace stepfx {

using animfx::NoneSlots;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using locofx::gw;
using walkfx::gx;

#define STEPFX_IFACE(var, name, n, slots)                                                                               \
    inline constexpr auto var##Slots = slots;                                                                           \
    inline constexpr drawfx::Iface var{name, n, var##Slots.data(), false, drawfx::kTestTable}

// cLocomotable's primary table as FollowOneStep calls it (0x2839f0): 45 Advance(walk, command, name, stepArg), 46
// IsWalking, 48 the placement check (the transform as 7 floats, category, stepArg, flag), 52 MakeWalkRequest(walk,
// queue), 54 SaveWalk, 55 FinishWalk, 58-60 TakeSegmentFrom08/14/18 (a tick), 66 FirstCollision(from, to, &id, &tick, ignore).
STEPFX_IFACE(kPrimary, "cLocomotable", 70, ([] {
                 auto r = NoneSlots<70>();
                 r[45] = {4, Ret::Int, true, "Advance", "ausu"};
                 r[46] = {1, Ret::Int, true, "IsWalking", "a"};
                 r[48] = {4, Ret::Int, true, "CanPlace", "F7uuu"};
                 r[52] = {2, Ret::Int, true, "MakeWalkRequest", "aa"};
                 r[54] = {0, Ret::Int, true, "SaveWalk", ""};
                 r[55] = {0, Ret::Int, true, "FinishWalk", ""};
                 r[58] = {1, Ret::Int, true, "SegmentFrom08", "u"};
                 r[59] = {1, Ret::Int, true, "SegmentFrom14", "u"};
                 r[60] = {1, Ret::Int, true, "SegmentFrom18", "u"};
                 r[66] = {5, Ret::Int, true, "FirstCollision", "uuaau"};
                 return r;
             }()));
// The aggregate face (vbptr word 1): slot 4 asked for the person face (iid, out).
STEPFX_IFACE(kAggregate, "cAnimatableAggregate", 16, ([] {
                 auto r = NoneSlots<16>();
                 r[4] = {2, Ret::Int, true, "QueryFace", "ua"};
                 return r;
             }()));
// The person face (slot 4's answer; released through its own slot 2): 48 and 49 (unnamed bools).
STEPFX_IFACE(kPerson, "SimPerson", 50, ([] {
                 auto r = NoneSlots<50>();
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[48] = {0, Ret::Int, true, "Person48", ""};
                 r[49] = {0, Ret::Int, true, "Person49", ""};
                 return r;
             }()));
// cILocomotable (vbptr word 4, sg/cILocomotable.h): slot 3 (0x280db0) told of a segment's start (tick, name).
STEPFX_IFACE(kLocomotable, "cILocomotable", 4, ([] {
                 auto r = NoneSlots<4>();
                 r[3] = {2, Ret::Int, true, "SegmentStarted", "us"};
                 return r;
             }()));
// cIChoreoHandler (the loco handler's vbptr word 2, sg/cChoreoHandler.h): 0 Update(now).
STEPFX_IFACE(kHandlerFace, "cIChoreoHandler", 1, ([] {
                 auto r = NoneSlots<1>();
                 r[0] = {1, Ret::Int, true, "Update", "u"};
                 return r;
             }()));
// cIAnimatable: the animation window's setters (4, 5, 6) and 24 AnimStart.
STEPFX_IFACE(kAnimatable, "cIAnimatable", 31, ([] {
                 auto r = NoneSlots<31>();
                 r[4] = {1, Ret::Int, true, "SetAnimStart", "u"};
                 r[5] = {1, Ret::Int, true, "SetAnimEnd", "u"};
                 r[6] = {1, Ret::Int, true, "SetAnimEndPhase", "f"};
                 r[24] = {0, Ret::Int, true, "AnimStart", ""};
                 return r;
             }()));
// cIChoreoRequest (sg/cIChoreoRequest.h): 2 Update, 36 EndTickEstimate, 39 CurrentTick, 40 Progress, 56 HasStarted,
// 57 IsSynced, 58 SyncTick, 60 IsDone.
STEPFX_IFACE(kChoreo, "cIChoreoRequest", 61, ([] {
                 auto r = NoneSlots<61>();
                 r[2] = {1, Ret::Int, true, "Update", "u"};
                 r[36] = {1, Ret::Int, true, "EndTickEstimate", "b"};
                 r[39] = {0, Ret::Int, true, "CurrentTick", ""};
                 r[40] = {0, Ret::Float, true, "Progress", ""};
                 r[56] = {0, Ret::Int, true, "HasStarted", ""};
                 r[57] = {0, Ret::Int, true, "IsSynced", ""};
                 r[58] = {0, Ret::Int, true, "SyncTick", ""};
                 r[60] = {0, Ret::Int, true, "IsDone", ""};
                 return r;
             }()));
// cIChoreoRequestLoco (sg/cIChoreoRequestLoco.h): 22 LocoState, 23 DurationMs (a double in ST0: drawn as a float), 26
// StartKey, 27 StartPhase, 31 EndPhase, 35 Position (3 floats), 36 Heading, 37 FinalHeading.
STEPFX_IFACE(kLoco, "cIChoreoRequestLoco", 38, ([] {
                 auto r = NoneSlots<38>();
                 r[22] = {0, Ret::Int, true, "LocoState", ""};
                 r[23] = {0, Ret::Float, true, "DurationMs", ""};
                 r[26] = {0, Ret::Float, true, "StartKey", ""};
                 r[27] = {0, Ret::Float, true, "StartPhase", ""};
                 r[31] = {0, Ret::Float, true, "EndPhase", ""};
                 r[35] = {0, Ret::Int, true, "Position", ""};
                 r[36] = {0, Ret::Float, true, "Heading", ""};
                 r[37] = {0, Ret::Float, true, "FinalHeading", ""};
                 return r;
             }()));
#undef STEPFX_IFACE

constexpr uint32_t kLocoFace = 0x374;
constexpr uint32_t kPersonIid = 0x5a69d3d5;
constexpr unsigned kSequence = 8;

struct World {
    int32_t vbtable[5];
    Fake person, locomotable, handlerFace;
    float position[2][3]; // the requests' Position answers
    void *walk;           // the walk being stepped (slot 3's kind mode)
    // modes, drawn by the test
    unsigned personMode;      // the aggregate's slot 4: 0 true with the person, 1 false, 2 false with it written
    bool startEndsWalk;       // slot 3 sets the stepped walk's kind to 0
    uint32_t done[kSequence]; // IsDone's answers, in call order (then 0)
    uint32_t place[kSequence]; // the placement check's answers (then 0)
    uint32_t make[kSequence]; // MakeWalkRequest: 0 nothing, 1 / 2 request 0 / 1 (then 1 + call % 2)
    unsigned doneCalls, placeCalls, makeCalls;
};
inline World gf;

// ---- handlers ----
inline uint32_t QueryFace(Fake &, const uint32_t *a)
{
    if (a[0] != kPersonIid || gf.personMode == 1) return 0;
    ++gf.person.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &gf.person;
    return gf.personMode == 0;
}
inline uint32_t SegmentStarted(Fake &, const uint32_t *)
{
    if (gf.startEndsWalk) *static_cast<uint32_t *>(gf.walk) = 0;
    return 0;
}
// The walk state the object's own slots see when called: both records' kinds and the saved kind (+0x34c), so the
// order of a kind store against a slot call is compared.
inline void NoteKinds(unsigned slot)
{
    const auto word = [](uint32_t offset) { return *reinterpret_cast<const uint32_t *>(gw.block + offset); };
    drawfx::Note("kinds", {slot, word(locofx::kLive), word(locofx::kSaved), word(0x34c)});
}
template <unsigned Slot> uint32_t NoteKindsSlot(Fake &f, const uint32_t *)
{
    NoteKinds(Slot);
    return f.ret[Slot];
}
inline uint32_t IsDone(Fake &, const uint32_t *) { return gf.doneCalls < kSequence ? gf.done[gf.doneCalls++] : 0; }
inline uint32_t CanPlace(Fake &, const uint32_t *)
{
    NoteKinds(48);
    return gf.placeCalls < kSequence ? gf.place[gf.placeCalls++] : 0;
}
// MakeWalkRequest(walk, queue): a request into the walk's +0x1c (counted) or nothing.
inline uint32_t MakeWalkRequest(Fake &, const uint32_t *a)
{
    NoteKinds(52);
    const unsigned call = gf.makeCalls++;
    const uint32_t mode = call < kSequence ? gf.make[call] : 1 + call % 2;
    if (!mode) return 0;
    ++gw.requestBase[mode - 1].refs;
    *reinterpret_cast<void **>(uintptr_t(a[0]) + 0x1c) = &gw.objs.requests[mode - 1];
    return 0;
}

inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    endfx::Build(seed, cells);
    using animfx::InitVb;
    // The block's vbptr: the base world's four words and the cILocomotable face.
    std::memcpy(gf.vbtable, gw.vbtable, sizeof gw.vbtable);
    gf.vbtable[4] = int32_t(kLocoFace - 4);
    *reinterpret_cast<int32_t **>(gw.block + 4) = gf.vbtable;
    gf.locomotable.Reset<kLocomotable>(600);
    gf.locomotable.Embed(gw.block + kLocoFace);
    gf.locomotable.On(3, &SegmentStarted);
    gf.person.Reset<kPerson>(601);
    gf.handlerFace.Reset<kHandlerFace>(602);

    gw.primary.Reset<kPrimary>(400);
    gw.primary.Embed(gw.block);
    gw.primary.On(48, &CanPlace);
    gw.primary.On(52, &MakeWalkRequest);
    gw.primary.On(45, &NoteKindsSlot<45>);
    gw.primary.On(54, &NoteKindsSlot<54>);
    gw.primary.On(55, &NoteKindsSlot<55>);
    gw.primary.On(58, &NoteKindsSlot<58>);
    gw.primary.On(59, &NoteKindsSlot<59>);
    gw.primary.On(60, &NoteKindsSlot<60>);
    gw.primary.On(66, &NoteKindsSlot<66>);
    gw.aggregate.Reset<kAggregate>(401);
    gw.aggregate.Embed(gw.block + locofx::kFaces[0]);
    gw.aggregate.On(4, &QueryFace);
    gw.animatable.Reset<kAnimatable>(403);
    gw.animatable.Embed(gw.block + locofx::kFaces[2]);
    for (unsigned i = 0; i < 2; ++i) {
        gw.choreo[i].Reset<kChoreo>(418 + i);
        gw.choreo[i].On(60, &IsDone);
        gw.loco[i].Reset<kLoco>(414 + i);
        gw.loco[i].Embed(&gw.objs.requests[i]);
        gw.loco[i].Returns(35, gf.position[i]);
    }
    InitVb(gw.objs.handler, &gw.handler, &gw.handlerBase, &gf.handlerFace);

    gf.walk = nullptr;
    gf.personMode = 0;
    gf.startEndsWalk = false;
    for (unsigned i = 0; i < kSequence; ++i) gf.done[i] = gf.place[i] = gf.make[i] = 0;
    gf.doneCalls = gf.placeCalls = gf.makeCalls = 0;
    std::memset(gf.position, 0, sizeof gf.position);
}

} // namespace stepfx
