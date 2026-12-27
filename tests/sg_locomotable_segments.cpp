// Differential tests of nTSSG::cLocomotable's walk segments, placement and cILocomotable face bodies (lane 261127j;
// src/sg/LocomotableSegments.h) on tests/sg_locomotable_follow_fx.h (the stepfx world), widened here (segfx) with the
// slots these bodies call. Each body is called on the block (or its face: cILocomotable at +0x374, cIObject at +0x35c),
// the original at its RVA against ours (cLocomotableSegmentsBodies) directly:
//
//   face 1 0x284550 FaceFollowOneStep   face 2 0x2829f0 FaceAdvance        face 3 0x280db0 CheckCollisions
//   face 4 0x285c30 FaceIsWalking       face 5 0x285ce0 FaceIsFollowing    face 6 0x285430 FacePositionAt
//   face 7 0x2855c0 FaceSavedPositionAt face 8 0x2853b0 FaceDirectionAt    face 9 0x2853f0 FaceSavedDirectionAt
//   face 10 0x284f80 PathPointAt        face 19 0x284ef0 WalkPhase
//   primary 48 0x2869a0 CanPlace, 55 0x286e10 FinishWalk, 58 0x280c30 / 59 0x27f600 / 60 0x27f4d0 TakeSegmentFrom*
//   cIObject 77 0x285940 ResetOptions, 0x287b10 TellBlocker (cdecl)
//
// Stood in on both sides: ObjectPlacement::ValidatePosition (0x7e8c10, answering a drawn sequence), SurfaceHeightAt
// (0x7e4c00), cAnimatableAdapters::ResetOptions (0x270ca0) and GZCOM (0x1ae18d); the snap state's
// constructor and destructor (0x7f02f0, 0x7f04e0: stood in on both sides) are stood in by a
// constructor that hands out a drawn report tree (MSVC's map layout: the head nil node at word 0) and a destructor that
// notes. The pure helpers (FloatsToFixed16, AngleToNotch, FacingToNotchOffset, QuaternionToEulerAngles,
// RigidTransform3::TransformPoint), AnimatedFaceOf, cRZString and TellBlocker run on both sides.
//
// Test limits (demands beyond what the game ensures are not made): CanPlace and FinishWalk run on a walk with a request
// (both read it unchecked); the segment slots' queued path is a path object (the original prepares the new current path
// unchecked); the object's queue is always found for ResetOptions and CheckCollisions (both use it unchecked); the
// object always has an owner; CheckCollisions' name is a string. int16 arguments are compared by their low 16 bits (the
// callee reads that much), bool arguments by their low byte.
#include "sg_locomotable_follow_fx.h"

#include "code_patch.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters.h"
#include "sg/LocomotableSegments.h"
#include "sg/SGUtilities.h"
#include "sg/cAnimatableFaces.h"
#include "world/ObjectPlacement.h"
#include "world/SnapState.h"
#include "world/WorldHeights.h"

#include <cmath>
#include <limits>

namespace segfx {

using animfx::NoneSlots;
using animfx::VbObj;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using locofx::gw;
using stepfx::gf;
using walkfx::gx;

#define SEGFX_IFACE(var, name, n, slots)                                                                                \
    inline constexpr auto var##Slots = slots;                                                                           \
    inline constexpr drawfx::Iface var{name, n, var##Slots.data(), false, drawfx::kTestTable}

// cLocomotable's primary table as these bodies call it: 44 FollowOneStep(walk, step, flag), 45 Advance(walk, command,
// text, step), 46 IsWalking, 47 IsFollowing, 53 StopWalk(mode), 63 DirectionAt(out, walk, time), 64 DistanceAt(time)
// (x87), 66 FirstCollision(from, to, int16 *id, int32 *tick, int16 ignore), 67 DistanceToObject(tick, int16 id,
// float *out), 69 MakeStepEvents (sg/LocomotableFollow.h's cLocomotableOwnVirtuals).
SEGFX_IFACE(kPrimary, "cLocomotable", 70, ([] {
                auto r = NoneSlots<70>();
                r[44] = {3, Ret::Int, true, "FollowOneStep", "auu"};
                r[45] = {4, Ret::Int, true, "Advance", "ausu"};
                r[46] = {1, Ret::Int, true, "IsWalking", "a"};
                r[47] = {1, Ret::Int, true, "IsFollowing", "a"};
                r[53] = {1, Ret::Int, true, "StopWalk", "u"};
                r[63] = {3, Ret::Int, true, "DirectionAt", "aau"};
                r[64] = {1, Ret::Float, true, "DistanceAt", "u"};
                r[66] = {5, Ret::Int, true, "FirstCollision", "uuaab"};
                r[67] = {3, Ret::Int, true, "DistanceToObject", "uba"};
                r[69] = {0, Ret::Int, true, "MakeStepEvents", ""};
                return r;
            }()));
// cIObject (sg/cObject.h): 24 FindExtension, 33 GetParentConst, 54 GetWorldTransform (hidden out), 86 OnEvent(kind,
// text), 87 OnPostEvent(text), 120 GetOwner.
SEGFX_IFACE(kObject, "cIObject", 122, ([] {
                auto r = NoneSlots<122>();
                r[1] = {0, Ret::Int, true, "AddRef", ""};
                r[2] = {0, Ret::Int, true, "Release", ""};
                r[24] = {3, Ret::Int, true, "FindExtension", "uaa"};
                r[33] = {0, Ret::Int, true, "GetParentConst", ""};
                r[54] = {1, Ret::Int, true, "GetWorldTransform", "a"};
                r[86] = {2, Ret::Int, true, "OnEvent", "us"};
                r[87] = {1, Ret::Int, true, "OnPostEvent", "s"};
                r[120] = {0, Ret::Int, true, "GetOwner", ""};
                return r;
            }()));
// The object's parent (GetParentConst's answer, a cIObject): 54 GetWorldTransform.
SEGFX_IFACE(kParent, "cIObjectParent", 55, ([] {
                auto r = NoneSlots<55>();
                r[54] = {1, Ret::Int, true, "GetWorldTransform", "a"};
                return r;
            }()));
// cTSObject (ifaces/cTSObject.h, the owner): 9 FindModelInterface(class, iid, out), 33 GetFixedPosition, 42
// GetDefinitionKey(out), 47 GetObjectId, 170 SetFacing(int32 *, flags), 171 SetPosition(position, word, flags), 188
// IsAvailable; 215 / 216 Begin/EndPlacementChange in the private table (endfx's).
SEGFX_IFACE(kOwner, "cTSObject", 189, ([] {
                auto r = NoneSlots<189>();
                r[9] = {3, Ret::Int, true, "FindModelInterface", "uua"};
                r[33] = {0, Ret::Int, true, "GetFixedPosition", ""};
                r[42] = {1, Ret::Int, true, "GetDefinitionKey", "a"};
                r[47] = {0, Ret::Int, true, "GetObjectId", ""};
                r[170] = {2, Ret::Int, true, "SetFacing", "W1u"};
                r[171] = {3, Ret::Int, true, "SetPosition", "W3uu"};
                r[188] = {0, Ret::Int, true, "IsAvailable", ""};
                return r;
            }()));
// cIPath (ifaces/cIPath.h; the walk's +0x04): 6 Prepare, 16 WayPointCount, 18 StrategyPosition(out, time), 22 Length;
// locofx's 8 and 11.
SEGFX_IFACE(kSteps, "cIPath", 23, ([] {
                auto r = NoneSlots<23>();
                r[6] = {0, Ret::Int, true, "Prepare", ""};
                r[8] = {1, Ret::Int, true, "StepAt", "u"};
                r[11] = {1, Ret::Float, true, "DistanceAt", "u"};
                r[16] = {0, Ret::Int, true, "WayPointCount", ""};
                r[18] = {2, Ret::Int, true, "StrategyPosition", "af"};
                r[22] = {0, Ret::Float, true, "Length", ""};
                return r;
            }()));
// cIChoreoRequest (sg/cIChoreoRequest.h): 35 StartTick, 36 EndTickEstimate, 38 DurationTicks, 39 CurrentTick, 40
// Progress, 41 ProgressEnd, 60 IsDone.
SEGFX_IFACE(kChoreo, "cIChoreoRequest", 61, ([] {
                auto r = NoneSlots<61>();
                r[35] = {0, Ret::Int, true, "StartTick", ""};
                r[36] = {1, Ret::Int, true, "EndTickEstimate", "b"};
                r[38] = {1, Ret::Int, true, "DurationTicks", "b"};
                r[39] = {0, Ret::Int, true, "CurrentTick", ""};
                r[40] = {0, Ret::Float, true, "Progress", ""};
                r[41] = {0, Ret::Float, true, "ProgressEnd", ""};
                r[60] = {0, Ret::Int, true, "IsDone", ""};
                return r;
            }()));
// cIChoreoRequestLoco (sg/cIChoreoRequestLoco.h): 22 LocoState, 23 DurationMs (a double in ST0: drawn as a float), 25
// SpeedBlend, 26 StartKey.
SEGFX_IFACE(kLoco, "cIChoreoRequestLoco", 27, ([] {
                auto r = NoneSlots<27>();
                r[22] = {0, Ret::Int, true, "LocoState", ""};
                r[23] = {0, Ret::Float, true, "DurationMs", ""};
                r[25] = {0, Ret::Int, true, "SpeedBlend", ""};
                r[26] = {0, Ret::Float, true, "StartKey", ""};
                return r;
            }()));
// cIChoreoQueue (sg/cIChoreoQueue.h): 17 AddHandler, 54 GetManager, 59 FindHandler.
SEGFX_IFACE(kQueue, "cIChoreoQueue", 84, ([] {
                auto r = NoneSlots<84>();
                r[17] = {1, Ret::Int, true, "AddHandler", "a"};
                r[54] = {0, Ret::Int, true, "GetManager", ""};
                r[59] = {3, Ret::Int, true, "FindHandler", "uF1u"};
                return r;
            }()));
// nGZSceneDBAnim::cIBlendFunction2 (sg/cBlendFunction2.h): walkfx's 14 and 24, and 22 LastEnd.
SEGFX_IFACE(kBlend, "cIBlendFunction2", 25, ([] {
                auto r = NoneSlots<25>();
                r[14] = {0, Ret::Float, true, "Length", ""};
                r[22] = {0, Ret::Float, true, "LastEnd", ""};
                r[24] = {2, Ret::Float, true, "Integral", "ff"};
                return r;
            }()));
// The owner's model interface 0xbc66baec / 0x3c66baf1 (the routing aggregate's): 6 its current route (uncounted).
SEGFX_IFACE(kModel, "SceneNodeModel", 7, ([] {
                auto r = NoneSlots<7>();
                r[6] = {0, Ret::Int, true, "SceneNode", ""};
                return r;
            }()));
// The current route: counted around 105 (the object in the way's id).
SEGFX_IFACE(kNode, "SceneNode", 106, ([] {
                auto r = NoneSlots<106>();
                r[1] = {0, Ret::Int, true, "AddRef", ""};
                r[2] = {0, Ret::Int, true, "Release", ""};
                r[105] = {1, Ret::Int, true, "SetBlocker", "u"};
                return r;
            }()));
// A snap report's object (a cTSObject, counted while held): 47 GetObjectId.
SEGFX_IFACE(kBlocker, "cTSObjectBlocker", 48, ([] {
                auto r = NoneSlots<48>();
                r[1] = {0, Ret::Int, true, "AddRef", ""};
                r[2] = {0, Ret::Int, true, "Release", ""};
                r[47] = {0, Ret::Int, true, "GetObjectId", ""};
                return r;
            }()));
#undef SEGFX_IFACE

constexpr uint32_t kObjectsTag = 0x7d100000, kNodesTag = 0x7d110000, kBufferTag = 0x7d120000;
constexpr uint32_t kSceneNodeClass = 0xbc66baec, kSceneNodeIid = 0x3c66baf1;
constexpr uint32_t kLocoHandlerClass = 0x7c152dc7, kLocoHandlerIid = 0xdc152dbf;
constexpr unsigned kSequence = 8, kMaxNodes = 4;

// A snap state's report node (MSVC's map node: left, parent, right, colour, nil flag; the SnapErrorReport at +0x10).
struct ReportNode {
    ReportNode *left, *parent, *right;
    uint8_t color, isNil, pad[2];
    uint32_t code;
    uint32_t detail[3];
    void *object;
    uint32_t kind;
};
static_assert(sizeof(ReportNode) == 0x28);

struct Objects {
    VbObj model; // the owner's model interface (own kModel, word 1 counted)
};
struct Hit {
    uint32_t ret, mode; // mode bit 0: the id written; bits 1-2: the tick 0 the interval's start, 1 drawn, 2 not written
    int16_t id;
    int32_t tick;
};
struct Distance {
    uint32_t ret;
    bool write;
    float value;
};
struct World {
    Objects objs;
    Fake parent, model, modelBase, node, blocker[2];
    ReportNode head, nodes[kMaxNodes];
    float parentTransform[7]; // the parent's world transform
    float key[3];             // GetDefinitionKey's answer
    float fixed[3];           // GetFixedPosition's answer
    float out[4];             // the face bodies' out buffer (a marker word past it)
    float height;             // SurfaceHeightAt's answer
    void *state;              // the snap state the constructor stand-in was handed
    unsigned modelMode;       // FindModelInterface: 0 true with the model, 1 false, 2 false with it written
    uint32_t modelRet;        // its answer when true
    unsigned handlerMode;     // the loco handler's class: 0 true with it, 1 false, 2 false with it written
    uint32_t valid[kSequence];
    unsigned validCalls;
    Hit hits[kSequence];
    unsigned hitCalls;
    Distance distances[kSequence];
    unsigned distanceCalls;
    int32_t lastTick;   // the tick FirstCollision last wrote (CheckCollisions' blocked tick)
    int32_t start, step; // CheckCollisions' start tick and step, as the test computed them (for planting)
    int32_t duration, leftDelta;
    bool leftFromStart;
    unsigned durationCalls;
};
inline World gs;

// ---- handlers ----
inline uint32_t ParentTransform(Fake &, const uint32_t *a) { return endfx::CopyOut(a, gs.parentTransform, 7); }
inline uint32_t DefinitionKey(Fake &, const uint32_t *a) { return endfx::CopyOut(a, gs.key, 3); }
// cTSObject::FindModelInterface(class, iid, out): the model (counted) per modelMode.
inline uint32_t FindModel(Fake &, const uint32_t *a)
{
    if (a[0] != kSceneNodeClass || a[1] != kSceneNodeIid || gs.modelMode == 1) return 0;
    ++gs.modelBase.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &gs.objs.model;
    return gs.modelMode == 0 ? gs.modelRet : 0x100;
}
// cIGZCOM::GetClassObject: the loco handler (counted) per handlerMode, else walkfx's classes.
inline uint32_t GetClassObject(Fake &self, const uint32_t *a)
{
    if (a[0] != kLocoHandlerClass || a[1] != kLocoHandlerIid) return walkfx::GetClassObject(self, a);
    if (gs.handlerMode == 1) return 0;
    ++gw.handlerBase.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &gw.objs.handler;
    return gs.handlerMode == 0;
}
// FirstCollision(from, to, int16 *id, int32 *tick, int16 ignore): the drawn hits in call order, then none.
inline uint32_t FirstCollision(Fake &, const uint32_t *a)
{
    drawfx::Note("first collision ignore", {a[4] & 0xffff});
    if (gs.hitCalls >= kSequence) return 0;
    const Hit &h = gs.hits[gs.hitCalls++];
    if (h.mode & 1) *reinterpret_cast<int16_t *>(uintptr_t(a[2])) = h.id;
    switch ((h.mode >> 1) % 3) {
    case 0: gs.lastTick = int32_t(a[0]); break;
    case 1: gs.lastTick = h.tick; break;
    default: return h.ret;
    }
    *reinterpret_cast<int32_t *>(uintptr_t(a[3])) = gs.lastTick;
    return h.ret;
}
// DistanceToObject(tick, int16 id, float *out): the drawn distances in call order (written whenever true).
inline uint32_t DistanceToObject(Fake &, const uint32_t *a)
{
    drawfx::Note("distance id", {a[1] & 0xffff});
    if (gs.distanceCalls >= kSequence) return 0;
    const Distance &d = gs.distances[gs.distanceCalls++];
    if (d.write || (d.ret & 0xff)) *reinterpret_cast<float *>(uintptr_t(a[2])) = d.value;
    return d.ret;
}
// DurationTicks: the look's limit first, then the remaining ticks planted around `blocked - start - 2 step`.
inline uint32_t DurationTicks(Fake &, const uint32_t *)
{
    if (gs.durationCalls++ == 0) return uint32_t(gs.duration);
    const int32_t blocked = gs.leftFromStart ? gs.start : gs.lastTick;
    return uint32_t(blocked - gs.start - 2 * gs.step + gs.leftDelta);
}

// ---- stand-ins (both sides) ----
inline bool __cdecl StandValidate(ifaces::cTSObject *owner, const float *position, float size, float size2,
                                  uint32_t word, uint32_t state)
{
    uint32_t words[3];
    std::memcpy(words, position, sizeof words);
    drawfx::Note("validate", {drawfx::Ptr(owner), words[0], words[1], words[2], std::bit_cast<uint32_t>(size),
                              std::bit_cast<uint32_t>(size2), word,
                              state == 0 ? 0u : state == P(gs.state) ? 1u : 2u});
    return gs.validCalls < kSequence ? (gs.valid[gs.validCalls++] & 0xff) != 0 : false;
}
inline float __cdecl StandHeight(const float *point)
{
    uint32_t words[3];
    std::memcpy(words, point, sizeof words);
    drawfx::Note("surface height", {words[0], words[1], words[2]});
    return gs.height;
}
inline void __fastcall StandResetOptions(void *face, void *) { drawfx::Note("animatable ResetOptions", {drawfx::Ptr(face)}); }
// The snap state (0x7f02f0 / 0x7f04e0): the drawn report tree's head at word 0.
inline void *__fastcall StandSnapState(void *state, void *)
{
    gs.state = state;
    *static_cast<ReportNode **>(state) = &gs.head;
    drawfx::Note("snap state", 0u);
    return state;
}
inline void __fastcall StandSnapStateEnd(void *state, void *)
{
    drawfx::Note("snap state end", {uint32_t(state == gs.state)});
}

// A report tree of `count` nodes: a chain to the right (every node the next's parent), to the left (every node the
// next's left child) or, for four nodes, balanced, so each of the successor's branches and loops runs.
inline void BuildTree(unsigned count, unsigned shape)
{
    const bool right = shape == 0;
    ReportNode *const h = &gs.head;
    h->isNil = 1;
    h->left = h->parent = h->right = h;
    for (unsigned i = 0; i < kMaxNodes; ++i) {
        ReportNode &n = gs.nodes[i];
        n.left = n.parent = n.right = h;
        n.isNil = 0;
    }
    if (!count) return;
    ReportNode *const n = gs.nodes;
    if (count == kMaxNodes && shape == 2) {
        // Balanced: n1 the root, n0 its left, n3 its right with n2 n3's left (so the successor descends left once).
        n[1].parent = h, n[1].left = &n[0], n[1].right = &n[3];
        n[0].parent = &n[1];
        n[3].parent = &n[1], n[3].left = &n[2];
        n[2].parent = &n[3];
        h->parent = &n[1];
    } else if (right) {
        for (unsigned i = 0; i + 1 < count; ++i) n[i].right = &n[i + 1], n[i + 1].parent = &n[i];
        h->parent = &n[0];
    } else {
        for (unsigned i = 0; i + 1 < count; ++i) n[i + 1].left = &n[i], n[i].parent = &n[i + 1];
        h->parent = &n[count - 1];
    }
    h->left = &n[0];
    h->right = &n[count - 1];
}

inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    stepfx::Build(seed, cells);
    using animfx::InitVb;
    // The fakes these bodies reach, with their slots added (their handlers and answers set again).
    gw.primary.Reset<kPrimary>(400);
    gw.primary.Embed(gw.block);
    gw.primary.On(66, &FirstCollision);
    gw.primary.On(67, &DistanceToObject);
    gw.object.Reset<kObject>(402);
    gw.object.Embed(gw.block + locofx::kFaces[1]);
    gw.object.On(24, &locofx::FindExtension);
    gw.object.On(54, &endfx::WorldTransform);
    gw.object.Returns(120, &gw.owner);
    gw.owner.Reset<kOwner>(404);
    gw.owner.On(9, &FindModel);
    gw.owner.On(42, &DefinitionKey);
    gw.owner.Returns(33, gs.fixed);
    for (unsigned i = 0; i < 256; ++i) gx.ownerTable[i] = i < drawfx::kMaxSlots ? gw.owner.table[i] : nullptr;
    gx.ownerTable[215] = reinterpret_cast<void *>(&endfx::OwnerBeginPlacement);
    gx.ownerTable[216] = reinterpret_cast<void *>(&endfx::OwnerEndPlacement);
    gx.ownerTable[234] = reinterpret_cast<void *>(&walkfx::OwnerSetWalkPending);
    gw.owner.vt = gx.ownerTable;
    for (unsigned i = 0; i < 2; ++i) {
        gw.steps[i].Reset<kSteps>(410 + i);
        gw.steps[i].Embed(&gw.objs.steps[i]);
        gw.steps[i].On(8, &locofx::StepAt);
        gw.steps[i].On(11, &locofx::DistanceAt);
        gw.steps[i].On(16, &locofx::StepCount);
        gw.steps[i].On(18, &endfx::StepPoint);
        gw.choreo[i].Reset<kChoreo>(418 + i);
        gw.choreo[i].On(60, &stepfx::IsDone);
        gw.choreo[i].On(38, &DurationTicks);
        gw.loco[i].Reset<kLoco>(414 + i);
        gw.loco[i].Embed(&gw.objs.requests[i]);
    }
    gw.queue.Reset<kQueue>(450);
    gw.queue.Embed(&gw.objs.queue);
    gw.queue.On(59, &locofx::FindHandler);
    gw.queue.Returns(54, &gw.manager);
    gx.blend.Reset<kBlend>(503);
    gx.blend.Embed(&gx.objs.blend);
    gw.com.On(3, &GetClassObject);

    gs.parent.Reset<kParent>(700);
    gs.parent.On(54, &ParentTransform);
    gs.model.Reset<kModel>(701);
    gs.modelBase.Reset<animfx::kUnknown>(702);
    gs.node.Reset<kNode>(703);
    for (unsigned i = 0; i < 2; ++i) gs.blocker[i].Reset<kBlocker>(704 + i);
    std::memset(&gs.objs, 0, sizeof gs.objs);
    InitVb(gs.objs.model, &gs.model, &gs.modelBase, nullptr);
    drawfx::AddRange(&gs.objs, sizeof gs.objs, kObjectsTag);
    std::memset(gs.nodes, 0, sizeof gs.nodes);
    std::memset(&gs.head, 0, sizeof gs.head);
    drawfx::AddRange(&gs.head, sizeof gs.head, kNodesTag);
    drawfx::AddRange(gs.nodes, sizeof gs.nodes, kNodesTag + 0x1000);
    std::memset(gs.out, 0, sizeof gs.out);
    drawfx::AddRange(gs.out, sizeof gs.out, kBufferTag);
    BuildTree(0, 0);

    std::memset(gs.parentTransform, 0, sizeof gs.parentTransform);
    std::memset(gs.key, 0, sizeof gs.key);
    std::memset(gs.fixed, 0, sizeof gs.fixed);
    gs.height = 0.0f;
    gs.state = nullptr;
    gs.modelMode = gs.handlerMode = 0;
    gs.modelRet = 1;
    for (unsigned i = 0; i < kSequence; ++i) {
        gs.valid[i] = 0;
        gs.hits[i] = {};
        gs.distances[i] = {};
    }
    gs.validCalls = gs.hitCalls = gs.distanceCalls = gs.durationCalls = 0;
    gs.lastTick = gs.start = gs.step = gs.duration = gs.leftDelta = 0;
    gs.leftFromStart = false;
}

} // namespace segfx

namespace {

using drawfx::Fake;
using locofx::gw;
using segfx::gs;
using stepfx::gf;
using walkfx::gx;
using B = nTSSG::cLocomotableSegmentsBodies;
using Self = nTSSG::cLocomotableMembers;
using Walk = nTSSG::LocoWalkState;

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();
constexpr float kInf = std::numeric_limits<float>::infinity();

Self *SelfOf() { return reinterpret_cast<Self *>(gw.block); }
void *Block() { return gw.block; }
void *LocoFace() { return gw.block + B::kLocomotableFace; }
void *ObjectFace() { return gw.block + B::kObjectFace; }
Walk *LiveWalk() { return reinterpret_cast<Walk *>(gw.block + locofx::kLive); }
Walk *SavedWalk() { return reinterpret_cast<Walk *>(gw.block + locofx::kSaved); }

template <class T, size_t N> T Pick(std::mt19937 &rng, const T (&from)[N]) { return from[rng() % N]; }

const uint32_t kBools[] = {0, 1, 0x100, 0x101, 0xffffff00, 2};
const float kSigned[] = {0.0f, -0.0f, kNaN, 1.0f, -1.0f, 1e-30f, -1e-30f};

float Draw(std::mt19937 &rng, float scale, const float *odd, size_t oddCount)
{
    if (rng() % 4) return float(int(rng() % 2001) - 1000) / 1000.0f * scale;
    return odd[rng() % oddCount];
}
template <size_t N> float Draw(std::mt19937 &rng, float scale, const float (&odd)[N]) { return Draw(rng, scale, odd, N); }

// The common draw: both walk records, the own slots' answers, the path's and the requests' answers, the transforms.
void DrawWorld(std::mt19937 &rng)
{
    using endfx::ge;
    locofx::DrawRecord(locofx::kLive, rng);
    locofx::DrawRecord(locofx::kSaved, rng);
    static const float kLengths[] = {0.0f, -0.0f, kNaN, 1.0f, 2.5f, kInf, -1.0f, 1e-30f};
    static const uint32_t kCounts[] = {0, 1, 2, 0xffffffffu, 0x80000000u};
    gw.primary.Returns(46, rng() % 4 ? 1u : Pick(rng, kBools));
    gw.primary.Returns(47, Pick(rng, kBools));
    gw.primary.Returns(44, rng());
    gw.primary.Returns(45, Pick(rng, kBools));
    gw.primary.ReturnsFloat(64, Draw(rng, 5.0f, kSigned));
    gw.primary.Returns(63, rng());
    for (Fake &s : gw.steps) s.ReturnsFloat(22, rng() % 2 ? Pick(rng, kLengths) : Draw(rng, 4.0f, kSigned));
    gw.stepCount = Pick(rng, kCounts);
    for (float &p : ge.point) p = Draw(rng, 20.0f, kSigned);
    for (float &p : ge.transform) p = Draw(rng, 20.0f, kSigned);
    for (float &p : gs.parentTransform) p = Draw(rng, 2.0f, kSigned);
    gw.object.Returns(33, rng() % 2 ? static_cast<const void *>(&gs.parent) : nullptr);
    for (unsigned i = 0; i < 2; ++i) {
        gw.choreo[i].ReturnsFloat(40, Draw(rng, 1.0f, kSigned));
        gw.choreo[i].ReturnsFloat(41, Draw(rng, 1.0f, kSigned));
        gw.choreo[i].Returns(36, rng());
        gw.loco[i].ReturnsFloat(23, Draw(rng, 3.0f, kSigned));
        gw.loco[i].ReturnsFloat(26, Draw(rng, 1.0f, kSigned));
    }
    for (unsigned i = 0; i < 4; ++i) gs.out[i] = float(int(rng() % 100)) + 0.5f; // the out buffer's stale words
}

void NoteOut(uint32_t result)
{
    drawfx::Note("result", {result});
    uint32_t words[4];
    std::memcpy(words, gs.out, sizeof words);
    drawfx::Note("out", {words[0], words[1], words[2], words[3]});
}

template <class Run> void Check(difftest::Context &ctx, const char *what, unsigned seeds, Run &&run)
{
    sgfx::CheckSides(ctx, what, seeds, &segfx::Build, [&](bool original, std::mt19937 &rng) {
        DrawWorld(rng);
        run(original, rng);
        locofx::NoteState();
    });
}

// ---- the face's forwarding bodies ----
DIFF_TEST(SG_LocomotableSegments_FaceFollowOneStep, 0x284550)
{
    using Fn = int32_t(__thiscall *)(void *, uint32_t, uint32_t);
    Check(ctx, "FaceFollowOneStep", 64, [&](bool original, std::mt19937 &rng) {
        const uint32_t step = rng(), flag = Pick(rng, kBools);
        const int32_t r = original ? ctx.Original<Fn>(0x284550)(LocoFace(), step, flag)
                                   : B::FaceFollowOneStep(LocoFace(), nullptr, step, flag);
        drawfx::Note("result", {uint32_t(r)});
    });
}

DIFF_TEST(SG_LocomotableSegments_FaceAdvance, 0x2829f0)
{
    using Fn = uint8_t(__thiscall *)(void *, int32_t, uint32_t, uint32_t);
    static const char *const kTexts[] = {"CollisionCheck-walk", "", "x"};
    Check(ctx, "FaceAdvance", 64, [&](bool original, std::mt19937 &rng) {
        const int32_t command = int32_t(rng() % 3 ? rng() % 4 : rng());
        const char *const text = Pick(rng, kTexts);
        const uint32_t step = rng();
        const uint8_t r = original ? ctx.Original<Fn>(0x2829f0)(LocoFace(), command, drawfx::P(text), step)
                                   : B::FaceAdvance(LocoFace(), nullptr, command, text, step);
        drawfx::Note("result", {uint32_t(r)});
    });
}

DIFF_TEST(SG_LocomotableSegments_FaceIsWalking, 0x285c30)
{
    using Fn = uint8_t(__thiscall *)(void *);
    Check(ctx, "FaceIsWalking", 32, [&](bool original, std::mt19937 &rng) {
        gw.primary.Returns(46, Pick(rng, kBools));
        const uint8_t r = original ? ctx.Original<Fn>(0x285c30)(LocoFace()) : B::FaceIsWalking(LocoFace(), nullptr);
        drawfx::Note("result", {uint32_t(r)});
    });
}

DIFF_TEST(SG_LocomotableSegments_FaceIsFollowing, 0x285ce0)
{
    using Fn = uint8_t(__thiscall *)(void *);
    Check(ctx, "FaceIsFollowing", 32, [&](bool original, std::mt19937 &rng) {
        gw.primary.Returns(47, Pick(rng, kBools));
        const uint8_t r = original ? ctx.Original<Fn>(0x285ce0)(LocoFace()) : B::FaceIsFollowing(LocoFace(), nullptr);
        drawfx::Note("result", {uint32_t(r)});
    });
}

DIFF_TEST(SG_LocomotableSegments_FaceDirectionAt, 0x2853b0)
{
    using Fn = float *(__thiscall *)(void *, float *, int32_t);
    Check(ctx, "FaceDirectionAt", 64, [&](bool original, std::mt19937 &rng) {
        const bool saved = rng() % 2;
        const int32_t time = int32_t(rng());
        float *r;
        if (original)
            r = ctx.Original<Fn>(saved ? 0x2853f0 : 0x2853b0)(LocoFace(), gs.out, time);
        else
            r = saved ? B::FaceSavedDirectionAt(LocoFace(), nullptr, gs.out, time)
                      : B::FaceDirectionAt(LocoFace(), nullptr, gs.out, time);
        drawfx::Note("which", {uint32_t(saved)});
        NoteOut(drawfx::Ptr(r));
    });
}

DIFF_TEST(SG_LocomotableSegments_FaceSavedDirectionAt, 0x2853f0)
{
    using Fn = float *(__thiscall *)(void *, float *, int32_t);
    Check(ctx, "FaceSavedDirectionAt", 32, [&](bool original, std::mt19937 &rng) {
        const int32_t time = int32_t(rng());
        float *const r = original ? ctx.Original<Fn>(0x2853f0)(LocoFace(), gs.out, time)
                                  : B::FaceSavedDirectionAt(LocoFace(), nullptr, gs.out, time);
        NoteOut(drawfx::Ptr(r));
    });
}

// PositionAt (face 6) and its saved walk's twin (face 7).
template <bool Saved> void CheckPosition(difftest::Context &ctx, const char *what, uint32_t rva)
{
    using Fn = float *(__thiscall *)(void *, float *, int32_t);
    Check(ctx, what, 400, [&](bool original, std::mt19937 &rng) {
        Walk *const walk = Saved ? SavedWalk() : LiveWalk();
        if (rng() % 4 && !walk->mSteps) walk->mSteps = &gw.objs.steps[rng() % 2];
        const int32_t time = int32_t(rng() % 2 ? rng() % 5000 : rng());
        float *r;
        if (original)
            r = ctx.Original<Fn>(rva)(LocoFace(), gs.out, time);
        else
            r = Saved ? B::FaceSavedPositionAt(LocoFace(), nullptr, gs.out, time)
                      : B::FacePositionAt(LocoFace(), nullptr, gs.out, time);
        NoteOut(drawfx::Ptr(r));
    });
}
DIFF_TEST(SG_LocomotableSegments_FacePositionAt, 0x285430) { CheckPosition<false>(ctx, "FacePositionAt", 0x285430); }
DIFF_TEST(SG_LocomotableSegments_FaceSavedPositionAt, 0x2855c0)
{
    CheckPosition<true>(ctx, "FaceSavedPositionAt", 0x2855c0);
}

DIFF_TEST(SG_LocomotableSegments_PathPointAt, 0x284f80)
{
    using Fn = uint8_t(__thiscall *)(void *, float *, float);
    Check(ctx, "PathPointAt", 640, [&](bool original, std::mt19937 &rng) {
        // Boundaries: the distance's sign (max with 0), the point ahead against the length (min), NaN.
        static const float kDistances[] = {0.0f, -0.0f, -1e-30f, 1e-30f, -1.0f, kNaN, 1.0f, 2.5f, kInf, -kInf};
        static const float kProgress[] = {0.0f, -0.0f, 1.0f, 0.5f, kNaN, -0.5f, 2.0f};
        Walk *const walk = LiveWalk();
        if (rng() % 4 && !walk->mSteps) walk->mSteps = &gw.objs.steps[rng() % 2];
        if (rng() % 3 == 0) gw.stepCount = 1 + rng() % 3;
        const float length = rng() % 2 ? 2.5f : Draw(rng, 4.0f, kSigned);
        for (Fake &s : gw.steps) s.ReturnsFloat(22, length);
        float progress = Pick(rng, kProgress);
        float distance = rng() % 2 ? Pick(rng, kDistances) : Draw(rng, 3.0f, kSigned);
        // The point ahead exactly at the length, either side of it.
        if (rng() % 4 == 0 && std::isfinite(length)) {
            progress = 0.0f;
            static const int kSide[] = {-1, 0, 1};
            const int side = Pick(rng, kSide);
            distance = side == 0 ? length : std::nextafter(length, side < 0 ? -kInf : kInf);
        }
        for (Fake &c : gw.choreo) c.ReturnsFloat(40, progress);
        uint8_t r;
        if (original)
            r = ctx.Original<Fn>(0x284f80)(LocoFace(), gs.out, distance);
        else
            r = B::PathPointAt(LocoFace(), nullptr, gs.out, distance);
        NoteOut(r);
    });
}

DIFF_TEST(SG_LocomotableSegments_WalkPhase, 0x284ef0)
{
    using Fn = int32_t(__thiscall *)(void *);
    Check(ctx, "WalkPhase", 64, [&](bool original, std::mt19937 &rng) {
        static const uint32_t kKinds[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 0x101, 0x80000002u, 0xffffffffu};
        *locofx::Word(locofx::kSavedKind) = Pick(rng, kKinds);
        const int32_t r = original ? ctx.Original<Fn>(0x284ef0)(LocoFace()) : B::WalkPhase(LocoFace(), nullptr);
        drawfx::Note("result", {uint32_t(r)});
    });
}

// ---- CheckCollisions ----
DIFF_TEST(SG_LocomotableSegments_CheckCollisions, 0x280db0)
{
    using Fn = void(__thiscall *)(void *, int32_t, const char *);
    static const char *const kNames[] = {"walk", "", "a2o-stand-to-walk"};
    Check(ctx, "CheckCollisions", 1200, [&](bool original, std::mt19937 &rng) {
        // Boundaries: speeds around 0.01 and 50 (the step's cut-offs), NaN and infinity.
        static const float kSpeeds[] = {0.01f, std::nextafter(0.01f, 0.0f), std::nextafter(0.01f, 1.0f), 50.0f,
                                        std::nextafter(50.0f, 0.0f), std::nextafter(50.0f, 100.0f), 60.0f, 0.0f,
                                        -0.0f, kNaN, kInf, -1.0f, 0.2f, 1.0f};
        static const uint32_t kLocoStates[] = {1, 0, 2, 0x101, 0, 0};
        static const int32_t kNear[] = {0, 1, -1, 5, -5, 40, -40, 150, -150};
        static const int16_t kIds[] = {0, 1, 7, -1, INT16_MIN, 0x1234};
        Walk *const walk = LiveWalk();
        if (rng() % 8 && !walk->mRequest) walk->mRequest = &gw.objs.requests[rng() % 2];
        if (rng() % 8 && !walk->mSteps) walk->mSteps = &gw.objs.steps[rng() % 2];
        if (rng() % 8) gw.stepCount = 1 + rng() % 3;
        gw.primary.Returns(46, rng() % 8 ? 1u : Pick(rng, kBools));
        gw.primary.Returns(45, Pick(rng, kBools));
        gw.findMode = 0; // a test limit: the queue is used unchecked
        for (unsigned i = 0; i < stepfx::kSequence; ++i) gf.done[i] = rng() % 3 ? 0u : Pick(rng, kBools);
        gf.doneCalls = 0;

        const int32_t now = int32_t(1000 + rng() % 100000);
        gw.timer.Returns(11, uint32_t(now));
        walk->mStride = rng() % 2 ? Pick(rng, kSpeeds) : Draw(rng, 2.0f, kSigned);
        Walk *const req = walk; // the request the body reads is the live walk's
        const unsigned which = req->mRequest == &gw.objs.requests[1] ? 1 : 0;
        const float perMs = rng() % 2 ? Pick(rng, kSpeeds) : Draw(rng, 1.0f, kSigned);
        const int32_t current = now + Pick(rng, kNear), startTick = now + Pick(rng, kNear);
        for (unsigned i = 0; i < 2; ++i) {
            gw.loco[i].Returns(22, Pick(rng, kLocoStates));
            gw.loco[i].ReturnsFloat(23, perMs);
            gw.choreo[i].Returns(39, uint32_t(current));
            gw.choreo[i].Returns(35, uint32_t(startTick));
        }
        // The test's own step, start and end (for planting the boundaries only).
        const float speed = walk->mStride > perMs ? walk->mStride : perMs;
        int32_t step = 200;
        if (speed > 0.01f) step = (std::max)(1, int32_t(50.0f / speed));
        const int32_t start = (std::max)(current, startTick);
        const int32_t end = int32_t(float(step) * 10.0199995f + float(now));
        gs.start = start;
        gs.step = step;
        static const int32_t kEdge[] = {-1, 0, 1};
        switch (rng() % 4) {
        case 0: gs.duration = 0x7fffff00; break;
        case 1: gs.duration = end - start + Pick(rng, kEdge); break;
        case 2: gs.duration = int32_t(rng() % 3000); break;
        default: gs.duration = Pick(rng, kEdge);
        }
        gs.leftFromStart = rng() % 2;
        gs.leftDelta = rng() % 3 ? Pick(rng, kEdge) : int32_t(rng() % 2000) - 1000;
        gs.lastTick = now;
        // The meetings: at the interval's start often (so the moving-away test runs), the distances growing or not.
        for (unsigned i = 0; i < segfx::kSequence; ++i) {
            segfx::Hit &h = gs.hits[i];
            h.ret = rng() % 3 ? 0u : Pick(rng, kBools);
            h.mode = rng() % 8;
            h.id = Pick(rng, kIds);
            h.tick = start + Pick(rng, kNear);
            segfx::Distance &d = gs.distances[i];
            d.ret = rng() % 4 ? 1u : Pick(rng, kBools);
            d.write = rng() % 2;
            d.value = rng() % 3 ? float(i) + float(rng() % 3) * 0.5f : Draw(rng, 2.0f, kSigned);
        }
        // The blocker the scene node is told of.
        gs.modelMode = rng() % 4 ? 0 : rng() % 3;
        gs.modelRet = Pick(rng, kBools) | 1;
        gs.model.Returns(6, rng() % 4 ? static_cast<const void *>(&gs.node) : nullptr);

        const int32_t tick = int32_t(rng());
        const char *const name = Pick(rng, kNames);
        if (original)
            ctx.Original<Fn>(0x280db0)(LocoFace(), tick, name);
        else
            B::CheckCollisions(LocoFace(), nullptr, tick, name);
        drawfx::Note("calls", {gs.hitCalls, gs.distanceCalls, gs.durationCalls, gf.doneCalls});
        (void)which;
    });
}

// ---- CanPlace ----
DIFF_TEST(SG_LocomotableSegments_CanPlace, 0x2869a0)
{
    using Fn = uint8_t(__thiscall *)(void *, const float *, int32_t, uint32_t, uint32_t);
    shape::StandIn validate{0x7e8c10, &ObjectPlacement::ValidatePosition, &segfx::StandValidate};
    shape::StandIn height{0x7e4c00, &worldheights::SurfaceHeightAt, &segfx::StandHeight};
    shape::StandIn snap{0x7f02f0, &ObjectPlacement::SnapStateAdapters::Construct, &segfx::StandSnapState};
    shape::StandIn snapEnd{0x7f04e0, &ObjectPlacement::SnapStateAdapters::Destruct, &segfx::StandSnapStateEnd};
    Check(ctx, "CanPlace", 1200, [&](bool original, std::mt19937 &rng) {
        static const uint32_t kLocoStates[] = {1, 0, 2, 0x101, 1};
        static const uint32_t kCodes[] = {0xc, 0xc, 0, 0xb, 0xd, 0x10c};
        static const int32_t kLevels[] = {0, 1, 2, -1, 0x7fffffff, 1, 1};
        // Headings about z: the notch boundaries (odd multiples of pi/8) and centres, a half turn, NaN.
        static const float kHalfAngles[] = {0.0f, 0.19634954f, -0.19634954f, 0.39269908f, 0.58904862f, 1.5707963f,
                                            -1.5707963f, 3.0f, kNaN};
        Walk *const walk = LiveWalk();
        if (!walk->mRequest) walk->mRequest = &gw.objs.requests[rng() % 2]; // a test limit
        for (Fake &l : gw.loco) l.Returns(22, Pick(rng, kLocoStates));
        gf.personMode = rng() % 4 ? 0 : 1 + rng() % 2;
        gf.person.Returns(48, Pick(rng, kBools));
        gf.person.Returns(49, Pick(rng, kBools));
        gw.owner.Returns(188, Pick(rng, kBools));
        for (uint32_t &v : gs.valid) v = rng() % 2 ? Pick(rng, kBools) : 0u;
        gs.height = Draw(rng, 3.0f, kSigned);
        for (float &k : gs.key) k = Draw(rng, 20.0f, kSigned);
        // The snap reports: 0-4, codes 0xc or others, objects null or a blocker.
        segfx::BuildTree(rng() % (segfx::kMaxNodes + 1), rng() % 3);
        for (segfx::ReportNode &n : gs.nodes) {
            n.code = Pick(rng, kCodes);
            for (uint32_t &w : n.detail) w = rng();
            n.object = rng() % 3 ? static_cast<void *>(&gs.blocker[rng() % 2]) : nullptr;
            n.kind = rng() % 3;
            n.color = uint8_t(rng() % 2);
        }
        for (Fake &b : gs.blocker) b.Returns(47, rng() % 2 ? rng() % 100 : rng());
        gs.modelMode = rng() % 4 ? 0 : rng() % 3;
        gs.modelRet = Pick(rng, kBools) | 1;
        gs.model.Returns(6, rng() % 4 ? static_cast<const void *>(&gs.node) : nullptr);

        float transform[7];
        for (unsigned i = 0; i < 3; ++i) transform[i] = Draw(rng, 30.0f, kSigned);
        if (rng() % 2) {
            const float half = Pick(rng, kHalfAngles);
            transform[3] = transform[4] = 0.0f;
            transform[5] = std::sin(half);
            transform[6] = std::cos(half);
        } else {
            for (unsigned i = 3; i < 7; ++i) transform[i] = Draw(rng, 1.0f, kSigned);
        }
        const int32_t level = rng() % 2 ? Pick(rng, kLevels) : int32_t(rng() % 7);
        const uint32_t unused = rng(), check = Pick(rng, kBools);
        uint8_t r;
        if (original)
            r = ctx.Original<Fn>(0x2869a0)(Block(), transform, level, unused, check);
        else
            r = B::CanPlace(SelfOf(), nullptr, reinterpret_cast<const nGZSceneGraph::cRigidTransform *>(transform), level,
                            unused, check);
        drawfx::Note("result", {uint32_t(r)});
        drawfx::Note("calls", {gs.validCalls});
    });
}

// ---- FinishWalk ----
DIFF_TEST(SG_LocomotableSegments_FinishWalk, 0x286e10)
{
    using Fn = void(__thiscall *)(void *);
    Check(ctx, "FinishWalk", 400, [&](bool original, std::mt19937 &rng) {
        Walk *const walk = LiveWalk();
        if (!walk->mRequest) walk->mRequest = &gw.objs.requests[rng() % 2]; // a test limit
        for (Fake &l : gw.loco) l.Returns(25, rng() % 2 ? static_cast<const void *>(&gx.objs.blend) : nullptr);
        gx.blend.ReturnsFloat(22, Draw(rng, 3.0f, kSigned));
        if (original)
            ctx.Original<Fn>(0x286e10)(Block());
        else
            B::FinishWalk(SelfOf(), nullptr);
    });
}

// ---- the segment slots ----
void CheckSegment(difftest::Context &ctx, const char *what, uint32_t rva, uint32_t queuedAt,
                  void(__fastcall *ours)(Self *, void *, int32_t))
{
    using Fn = void(__thiscall *)(void *, int32_t);
    Check(ctx, what, 300, [&](bool original, std::mt19937 &rng) {
        Walk *const walk = LiveWalk();
        void **const queued = reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(walk) + queuedAt);
        // The queued path is a path (a test limit), sometimes the current one.
        *queued = rng() % 4 == 0 && walk->mSteps ? walk->mSteps : &gw.objs.steps[rng() % 2];
        for (float &v : walk->mHeadingValues) v = Draw(rng, 4.0f, kSigned);
        const int32_t tick = int32_t(rng());
        if (original)
            ctx.Original<Fn>(rva)(Block(), tick);
        else
            ours(SelfOf(), nullptr, tick);
    });
}
DIFF_TEST(SG_LocomotableSegments_TakeSegmentFrom08, 0x280c30)
{
    CheckSegment(ctx, "TakeSegmentFrom08", 0x280c30, 0x08, &B::TakeSegmentFrom08);
}
DIFF_TEST(SG_LocomotableSegments_TakeSegmentFrom14, 0x27f600)
{
    CheckSegment(ctx, "TakeSegmentFrom14", 0x27f600, 0x14, &B::TakeSegmentFrom14);
}
DIFF_TEST(SG_LocomotableSegments_TakeSegmentFrom18, 0x27f4d0)
{
    CheckSegment(ctx, "TakeSegmentFrom18", 0x27f4d0, 0x18, &B::TakeSegmentFrom18);
}

// ---- ResetOptions ----
DIFF_TEST(SG_LocomotableSegments_ResetOptions, 0x285940)
{
    using Fn = void(__thiscall *)(void *);
    shape::StandIn reset{0x270ca0, &nTSSG::animatable_faces::cAnimatableAdapters::ResetOptions, &segfx::StandResetOptions};
    shape::StandIn framework{0x1ae18d, &GZCOM, &locofx::StandFramework};
    Check(ctx, "ResetOptions", 64, [&](bool original, std::mt19937 &rng) {
        gw.findMode = 0; // a test limit: the queue is used unchecked
        gs.handlerMode = rng() % 3;
        if (original)
            ctx.Original<Fn>(0x285940)(ObjectFace());
        else
            B::ResetOptions(ObjectFace(), nullptr);
    });
}

// ---- TellBlocker ----
DIFF_TEST(SG_LocomotableSegments_TellBlocker, 0x287b10)
{
    using Fn = void(__cdecl *)(void *, uint32_t);
    Check(ctx, "TellBlocker", 64, [&](bool original, std::mt19937 &rng) {
        gs.modelMode = rng() % 3;
        gs.modelRet = Pick(rng, kBools) | 1;
        gs.model.Returns(6, rng() % 4 ? static_cast<const void *>(&gs.node) : nullptr);
        const uint32_t id = rng() % 2 ? rng() % 100 : rng();
        if (original)
            ctx.Original<Fn>(0x287b10)(Block(), id);
        else
            B::TellBlocker(SelfOf(), id);
    });
}

} // namespace
