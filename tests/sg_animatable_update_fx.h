// The shared fixture of nTSSG::cAnimatable's request-update tests (lane 261127q; src/sg/AnimatableUpdate.cpp): the
// object image with its faces, the owner (the person face), the choreography queue with its manager and timer, the
// requests with their choreography requests (the controller face) and animations, the look-at animation and its
// current request, the object table. Each fake is the named interface a real producer hands the body:
//   the object block: cAnimatableMembers (sg/cAnimatableFaces.h), its vbptr (+4) word 2 the cIObject (120 GetOwner,
//     24 FindExtension, 127 GetFlagBit0) and word 3 the cIAnimatable (23 Count, 14 RequestAt, 3 Remove);
//   the owner: ifaces::cTSObject (0 QueryInterface, 13 GetAttribute, 131 GetOwnerId, 234 SetWalkPending past the wide
//     table), and the person it answers to kIidSimObject: ifaces::cITSPerson (11 SetPersonData);
//   the queue: nGZSceneDBAnim::cIChoreoQueue as FindExtension(kIid 0x1aff3bd4) writes it (1 Update, 13 CancelDone,
//     54 GetManager, 58 RequestCount; references through its vbptr word 1), its cIAnimManager (14 Timer) and
//     cIAnimTimer (11 GetTicks);
//   a request: cIAnimRequest (31 GetRequestKind, 33 GetChoreoRequest, 34 GetAnimation, 40 IsFlagKind, 42 / 13 the float 68,
//     44 / 15 the float 70, 47 / 18 the int 78, 48 GetTargetId, 50 GetTargetSlot, 51 GetSameFamilyOnly): the getters answer what the
//     setters last wrote, as cAnimRequest's fields do;
//   its controller: nGZSceneDBAnim::cIChoreoRequest (36 EndTickEstimate, 46 IsMirrored, 49 Rate, 57 IsSynced, 58 SyncTick,
//     59 SyncedStartTime, 60 IsDone, 62 AnimTime); its animation: cIAnimResource (40 PhaseFraction);
//   the look-at animation: cIActiveAnimLookAt, what SGUtilities' ChannelOwnerOf answers (2 SetState, 8 Target), its
//     current request the cIChoreoRequestLookAt face (1 / 10 the float 10C, 2 / 11 the float 110, 6 / 15 the word 120,
//     14 LookState; vbptr word 1 its references, word 2 its cIChoreoRequest face);
//   the object table: ifaces::GscObjectTable (29 FindObject), the app singleton's slot 26 (cell 0x10cc288); the object it
//     finds: cTSObject (131 GetOwnerId, 188 IsAvailable).
// SGUtilities' ChannelOwnerOf (0xae42c0), ChannelSourceOf (0xae43a0) and RetimeControllerBlends (0xae5470) are stood in
// on both sides (ours, verified on their own), each logging its arguments.
#pragma once

#include "code_patch.h"
#include "difftest.h"
#include "sg_tssg_wide.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "sg/SGUtilities.h"
#include "sg/cAnimatableFaces.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <random>

namespace animupd {

using namespace svcfx;
using sgwide::W;

constexpr uint32_t kObjectSize = nTSSG::cAnimatableMembers::kSize;
constexpr uint32_t kObjectTag = 0x5e000000;
constexpr uint32_t kVbTag = 0x5f000000;
constexpr uint32_t kCells[] = {kAppCell};
constexpr char kCellKinds[] = "p";
constexpr uint32_t kNoEnd = 0x7fffff00;

enum : uint32_t { evStand = 0x81, evBig = 0x82 };

constexpr unsigned kRequests = 4;
enum : unsigned {
    wObj = 0,     // cIObject
    wAnim,        // cIAnimatable
    wOwner,       // cTSObject
    wPerson,      // cITSPerson
    wApp,         // cITSGlobals
    wObjects,     // GscObjectTable
    wFound,       // the object FindObject answers
    wQueue,       // cIChoreoQueue
    wQueueUnk,    // its references
    wManager,     // cIAnimManager
    wTimer,       // cIAnimTimer
    wLookAt,      // cIActiveAnimLookAt
    wTarget,      // cIChoreoRequestLookAt
    wTargetUnk,   // its references
    wSource,      // ChannelSourceOf's answer
    wStranger,    // a cIChoreoRequest face no request has
    wRequest,     // kRequests: cIAnimRequest
    wChoreo = wRequest + kRequests,    // kRequests: cIChoreoRequest
    wResource = wChoreo + kRequests,   // kRequests: cIAnimResource
    wEnd = wResource + kRequests,
};
static_assert(wEnd <= sgwide::kWide);

inline uint32_t Al(uint32_t v) { return 0xabcd0000u | v; }
inline uint32_t Junk16(uint32_t v) { return 0x5a5a0000u | (v & 0xffffu); }
inline uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
inline uint32_t Pick(std::mt19937 &gen, std::initializer_list<uint32_t> values) { return values.begin()[gen() % values.size()]; }
// Float bits: zeros, ones, halves, the -1.0 marker, large, tiny, NaN, and a random mantissa on some.
inline uint32_t FloatBits(std::mt19937 &gen)
{
    const uint32_t picks[] = {0x00000000u, 0x80000000u, 0x3f800000u, 0xbf800000u, 0x3f000000u, 0x42c80000u,
                              0x7f7fffffu, 0x00000003u, 0x7fc00000u, 0x3fc00000u, 0xc1234567u};
    return picks[gen() % 11] ^ (gen() % 2 ? gen() & 0x007fffffu : 0u);
}

// What one request and its controller answer.
struct RequestDraw {
    uint32_t int78, float68, float70, kind, int7C, int9C, boolA0, flagKind, animation;
    uint32_t done, rate, synced, syncTick, syncedStart, endEstimate, mirrored, animTime, phase;
};

// The fixture's draw: what every fake answers.
struct Draw {
    uint32_t found, foundWritten, ticks, requestCount;
    uint32_t flagBit0, percent, count;
    RequestDraw r[kRequests];
    uint32_t personQi, channelOwner, target, targetFor; // target: 0 none, 1 a request's (targetFor), 2 a stranger's
    uint32_t float10C, float110, word120, lookState;
    uint32_t object, ownerId, foundOwnerId, available;
    uint32_t source, sourceFor; // source: 0 none, 1 a request's (sourceFor), 2 a stranger's
};
inline Draw gD;

// ---- customs ----
inline uint32_t FindExtension(sgwide::Wide *, uint32_t *args) // (iid, &queue, extension)
{
    if (gD.foundWritten) sgwide::Out(args, 1, P(&W(wQueue)));
    return Al(gD.found);
}
inline uint32_t PersonQuery(sgwide::Wide *, uint32_t *args) // (iid, &person)
{
    // Narrowing: a true answer always writes the person (the game's QueryInterface does; true with nothing written would
    // read a null person on both sides).
    if (gD.personQi & 0xff) sgwide::Out(args, 1, P(&W(wPerson)));
    return Al(gD.personQi);
}
inline uint32_t RequestAt(sgwide::Wide *, uint32_t *args) { return args[0] < kRequests ? P(&W(wRequest + args[0])) : 0u; }
// The request's fields, as cAnimRequest keeps them: value[0] the int 78, [1] the float 68, [2] the float 70.
inline uint32_t GetField0(sgwide::Wide *self, uint32_t *) { return self->value[0]; }
inline uint32_t GetField1(sgwide::Wide *self, uint32_t *) { return self->value[1]; }
inline uint32_t GetField2(sgwide::Wide *self, uint32_t *) { return self->value[2]; }
inline uint32_t SetField0(sgwide::Wide *self, uint32_t *args) { return self->value[0] = args[0], 0u; }
inline uint32_t SetField1(sgwide::Wide *self, uint32_t *args) { return self->value[1] = args[0], 0u; }
inline uint32_t SetField2(sgwide::Wide *self, uint32_t *args) { return self->value[2] = args[0], 0u; }

// The owner's slot 234 (SetWalkPending), past the wide table.
inline uint32_t __fastcall WalkPending(sgwide::Wide *self, void *, uint32_t flag)
{
    Ev(evBig), Ev(self->id), Ev(234), Ev(flag);
    return 0x6b6b6b6bu;
}
inline void *gOwnerVt[256];

// ---- stand-ins (both sides) ----
inline void *__cdecl StandChannelOwner(void *animated)
{
    Ev(evStand), Ev(0xae42c0), Ev(Norm(P(animated)));
    return gD.channelOwner ? &W(wLookAt) : nullptr;
}
inline void *__cdecl StandChannelSource(void *animated)
{
    Ev(evStand), Ev(0xae43a0), Ev(Norm(P(animated)));
    return gD.source ? &W(wSource) : nullptr;
}
inline bool __cdecl StandRetime(void *controller, float rate)
{
    Ev(evStand), Ev(0xae5470), Ev(Norm(P(controller))), Ev(Bits(rate));
    return true;
}

struct Fixture {
    Globals globals;
    shape::StandIn channelOwner{0xae42c0, &nGZSceneGraph::ChannelOwnerOf, &StandChannelOwner};
    shape::StandIn channelSource{0xae43a0, &nGZSceneGraph::ChannelSourceOf, &StandChannelSource};
    shape::StandIn retime{0xae5470, &nGZSceneGraph::RetimeControllerBlends, &StandRetime};
    Fixture()
    {
        for (uint32_t cell : kCells) globals.SetWord(cell, 0);
    }
};

inline void WireRequest(unsigned i)
{
    const RequestDraw &d = gD.r[i];
    sgwide::Wide &r = W(wRequest + i);
    r.value[0] = d.int78, r.value[1] = d.float68, r.value[2] = d.float70;
    r.Values("ddd");
    r.Set(47, 0, 0u, &GetField0);
    r.Set(18, "d", 0u, &SetField0);
    r.SetFloat(42, 0, 0.0f, &GetField1);
    r.Set(13, "d", 0u, &SetField1);
    r.SetFloat(44, 0, 0.0f, &GetField2);
    r.Set(15, "d", 0u, &SetField2);
    r.Set(31, 0, d.kind);
    r.Set(33, 0, &W(wChoreo + i));
    r.Set(34, 0, d.animation ? P(&W(wResource + i)) : 0u);
    r.Set(40, 0, Al(d.flagKind));
    r.Set(48, 0, d.int7C);
    r.Set(50, 0, d.int9C);
    r.Set(51, 0, Al(d.boolA0));

    sgwide::Wide &c = W(wChoreo + i);
    c.Set(60, 0, Al(d.done));
    c.SetFloat(49, 0, 0.0f);
    c.ret[49] = d.rate;
    c.Set(57, 0, Al(d.synced));
    c.Set(58, 0, d.syncTick);
    c.SetFloat(59, 0, 0.0f);
    c.ret[59] = d.syncedStart;
    c.Set(36, "d", d.endEstimate);
    c.Set(46, 0, Al(d.mirrored));
    c.SetFloat(62, 0, 0.0f);
    c.ret[62] = d.animTime;

    W(wResource + i).SetFloat(40, 0, 0.0f);
    W(wResource + i).ret[40] = d.phase;
}

inline void Wire()
{
    W(wObj).Set(120, 0, &W(wOwner));
    W(wObj).Set(24, "dpp", 0u, &FindExtension);
    W(wObj).Set(127, 0, Al(gD.flagBit0));

    W(wAnim).Set(23, 0, gD.count);
    W(wAnim).Set(14, "d", 0u, &RequestAt);
    W(wAnim).Set(3, "p");

    sgwide::Wide &owner = W(wOwner);
    owner.Set(0, "dp", 0u, &PersonQuery);
    owner.Set(13, "d", Junk16(gD.percent));
    owner.Set(131, 0, Junk16(gD.ownerId));
    W(wPerson).Set(11, "ddd");

    W(wApp).Set(26, 0, &W(wObjects));
    W(wObjects).Set(29, "d", gD.object ? P(&W(wFound)) : 0u);
    W(wFound).Set(131, 0, Junk16(gD.foundOwnerId));
    W(wFound).Set(188, 0, Al(gD.available));

    sgwide::Wide &queue = W(wQueue);
    queue.Base(1, &W(wQueueUnk));
    queue.Set(1, "ddddd");
    queue.Set(13, 0);
    queue.Set(54, 0, &W(wManager));
    queue.Set(58, 0, gD.requestCount);
    W(wManager).Set(14, 0, &W(wTimer));
    W(wTimer).Set(11, 0, gD.ticks);

    W(wLookAt).Set(2, "pdddd");
    const auto faceOf = [](uint32_t kind, uint32_t index) -> const void * {
        return kind == 1 ? &W(wChoreo + index) : &W(wStranger);
    };
    W(wLookAt).Set(8, 0, gD.target ? P(&W(wTarget)) : 0u);
    sgwide::Wide &target = W(wTarget);
    target.Base(1, &W(wTargetUnk));
    target.Base(2, faceOf(gD.target, gD.targetFor));
    target.SetFloat(10, 0, 0.0f);
    target.ret[10] = gD.float10C;
    target.Set(1, "d");
    target.SetFloat(11, 0, 0.0f);
    target.ret[11] = gD.float110;
    target.Set(2, "d");
    target.Set(15, 0, gD.word120);
    target.Set(6, "d");
    target.Set(14, 0, gD.lookState);
    W(wSource).Base(2, faceOf(gD.source, gD.sourceFor));

    for (unsigned i = 0; i < kRequests; ++i) WireRequest(i);

    for (unsigned i = 0; i < 256; ++i) gOwnerVt[i] = i < sgwide::kSlots ? owner.table[i] : nullptr;
    gOwnerVt[234] = reinterpret_cast<void *>(&WalkPending);
    owner.vt = gOwnerVt;
}

alignas(16) inline uint8_t gObject[kObjectSize];
inline int32_t gVb[4];

// The object image: `start` bytes, the vbptr at +4 reaching the cIObject (word 2) and cIAnimatable (word 3) fakes.
inline void Build(const uint8_t *start)
{
    std::memcpy(gObject, start, kObjectSize);
    const int32_t *vb = gVb;
    std::memcpy(gObject + 4, &vb, 4);
    const uint32_t base = P(gObject + 4);
    gVb[0] = -4;
    gVb[1] = 0x10;
    gVb[2] = int32_t(P(&W(wObj)) - base);
    gVb[3] = int32_t(P(&W(wAnim)) - base);
    AddRange(gObject, kObjectSize, kObjectTag);
    AddRange(gVb, sizeof(gVb), kVbTag);
}

// One side's start: every fake reset and wired, the cell set, the object built.
inline void Start(const uint8_t *start)
{
    ResetAll();
    sgwide::ResetWide();
    Wire();
    *GameAddress<void *>(kAppCell) = &W(wApp);
    Build(start);
}

// One side's outcome after the event log's marker: the object's words, the fakes, the references and the cell.
inline void Capture(Blob &b)
{
    b.push_back(0xeeee);
    static char kinds[kObjectSize / 4 + 1];
    for (unsigned i = 0; i < kObjectSize / 4; ++i) kinds[i] = i == 1 ? 'p' : 'd';
    svcfx::DumpWords(b, gObject, kObjectSize, kinds);
    CaptureFakes(b);
    sgwide::CaptureWide(b);
    svcfx::DumpCells(b, kCells, kCellKinds);
}

// ---- the rebinding (primary 19, 0x270fb0; sg/AnimatableRebind.cpp) ----
// Beyond the fakes above (the object block, the owner, the object table, the queue, the requests and controllers, the
// look-at animation ChannelOwnerOf answers, the look-at request wTarget with its references and its cIChoreoRequest face
// wStranger), each fake the body reaches is the named interface its producer hands out:
//   the object's cIObject (32 GetFromParent32, the tree's node for the object itself; 34 GetParent) and the owner's 92;
//   a request's choreography request answers kIid 0xc9de69ad through its references (vbptr word 1): a
//     cIChoreoRequestAnim (0 AddTarget; word 1 its references, 0 QueryInterface for the look-at kIid 0x0a6f2e8d; word 2
//     its cIChoreoRequest face: 21 SetAttachment, 51 AttachTransform, 28 Node); the queue's 10 AddRequest;
//   the request's 55 GetAnchor, 49 GetTransform, 48 GetTargetId, 31 GetRequestKind, 50 GetTargetSlot;
//   the objects (two found by id, and the owner): ifaces::cTSObject (0 QueryInterface for the multi-tile kIid, 9
//     FindModelInterface, 12 QueryModelInterface, 104 IsMultiTile, the model points: 66 / 68 / 78 joints, 250 / 251 / 79
//     bones, 253 / 254 / 80 slots past the wide table, 82 the point's name), the multi-tile reference (6 its host chain,
//     whose 11 is the host object), the models (91 the node by name; references through word 1), the point entries (3
//     their key);
//   the state service (cell 0x10cc458, sg/SgSystemService.h): 33 the camera, whose 18 is its node.
// SGUtilities' FindNodeByTagCrc (0xae76f0) and GrowByShapeBounds (0xae7d00) are stood in on both sides (ours).
namespace rebind {

constexpr uint32_t kStateCell = 0x10cc458;
constexpr uint32_t kCells[] = {kAppCell, kStateCell};
constexpr char kCellKinds[] = "pp";
constexpr unsigned kRequests = 3;
constexpr unsigned kObjects = 3; // two found by id, the owner

enum : unsigned {
    rChoreoUnk = wEnd,              // kRequests: the choreography requests' references
    rAnim = rChoreoUnk + kRequests, // kRequests: cIChoreoRequestAnim
    rAnimUnk = rAnim + kRequests,   // kRequests: their references
    rAnimFace = rAnimUnk + kRequests, // kRequests: their cIChoreoRequest faces
    rObjA = rAnimFace + kRequests,
    rObjB,
    rMulti,      // the multi-tile reference
    rMultiInner, // its host chain
    rModelA,     // QueryModelInterface's model (and its references)
    rModelAUnk,
    rModelB,     // FindModelInterface's model (and its references)
    rModelBUnk,
    rEntry,      // a model point's entry
    rTagged,     // FindNodeByTagCrc's node
    rPointNode,  // the model's node by name
    rState,      // the state service
    rCamera,
    rCameraNode,
    rSelfNode,   // GetFromParent32's node
    rParent,     // GetParent's node
    rEnd,
};
static_assert(rEnd <= sgwide::kWide);

// What one request answers.
struct RequestDraw {
    uint32_t choreo, animQi, animWritten, pairId, tag, transform54, lookAtWritten, lookAtQi;
    uint32_t transform[7], int7C, int50, int9C, node;
};
// What one object answers.
struct ObjectDraw {
    uint32_t multi, host, queryModel, queryWritten, findModel, findWritten;
    uint32_t joints, bones, slots, key, named, pointName, posStatic;
    uint32_t pos[3];
};
struct Draw {
    uint32_t count, queueAnswer, owner92;
    RequestDraw r[kRequests];
    ObjectDraw o[kObjects];
    uint32_t find[4]; // FindObject(id)'s answer by id & 3: 0 none, 1 / 2 the found objects, 3 the owner
    uint32_t box[6], tagged, pointNode, cameraNode, parent, tick;
};
inline Draw gR;

constexpr unsigned kObjectFake[kObjects] = {rObjA, rObjB, wOwner};
inline unsigned ObjectIndex(const sgwide::Wide *self)
{
    for (unsigned i = 0; i < kObjects; ++i)
        if (self == &W(kObjectFake[i])) return i;
    return 0;
}
inline uint32_t FakeOr(uint32_t which) // 0 none, 1 / 2 the found objects, 3 the owner
{
    return which ? P(&W(kObjectFake[(which - 1) % kObjects])) : 0u;
}
const char *const kPointNames[] = {"", "p", "head_joint_x"}; // test text (short: in place)
inline float gPosStatic[3];

inline void LogWords(const void *p, unsigned count)
{
    if (!p) return Ev(0xdead);
    for (unsigned i = 0; i < count; ++i) Ev(static_cast<const uint32_t *>(p)[i]);
}

// ---- customs ----
inline uint32_t FindExtensionR(sgwide::Wide *, uint32_t *args) // (iid, &queue, extension)
{
    sgwide::Out(args, 1, P(&W(wQueue)));
    return gR.queueAnswer;
}
inline uint32_t RequestAtR(sgwide::Wide *, uint32_t *args) { return args[0] < kRequests ? P(&W(wRequest + args[0])) : 0u; }
inline unsigned RequestIndex(const sgwide::Wide *self, unsigned base)
{
    return unsigned((self - &W(base))) % kRequests;
}
inline uint32_t AnimQuery(sgwide::Wide *self, uint32_t *args) // the choreography request's (iid, &anim)
{
    const RequestDraw &d = gR.r[RequestIndex(self, rChoreoUnk)];
    if (d.animWritten) sgwide::Out(args, 1, P(&W(rAnim + RequestIndex(self, rChoreoUnk))));
    return Al(d.animQi);
}
inline uint32_t LookAtQuery(sgwide::Wide *self, uint32_t *args) // the animation's (iid, &lookAt)
{
    const RequestDraw &d = gR.r[RequestIndex(self, rAnimUnk)];
    if (d.lookAtWritten) sgwide::Out(args, 1, P(&W(wTarget)));
    return Al(d.lookAtQi);
}
inline uint32_t PairD4(sgwide::Wide *self, uint32_t *args) // (&tag)
{
    const RequestDraw &d = gR.r[RequestIndex(self, wRequest)];
    sgwide::Out(args, 0, d.tag);
    return d.pairId;
}
inline uint32_t AddTarget(sgwide::Wide *, uint32_t *args) // (node, &transform)
{
    LogWords(reinterpret_cast<const void *>(uintptr_t(args[1])), 7);
    return 0x5151u;
}
inline uint32_t FindObjectR(sgwide::Wide *, uint32_t *args) { return FakeOr(gR.find[args[0] & 3]); }
inline uint32_t MultiQuery(sgwide::Wide *, uint32_t *args) // (iid, &multi)
{
    // Narrowing: the multi-tile query always writes the reference (the original uses it unchecked; a multi-tile
    // object always has its host chain).
    sgwide::Out(args, 1, P(&W(rMulti)));
    return 0x1234u;
}
inline uint32_t QueryModel(sgwide::Wide *self, uint32_t *args) // (classId, iid, &model)
{
    const ObjectDraw &d = gR.o[ObjectIndex(self)];
    if (d.queryWritten) sgwide::Out(args, 2, P(&W(rModelA)));
    return Al(d.queryModel);
}
inline uint32_t FindModel(sgwide::Wide *self, uint32_t *args) // (classId, iid, &model)
{
    const ObjectDraw &d = gR.o[ObjectIndex(self)];
    if (d.findWritten) sgwide::Out(args, 2, P(&W(rModelB)));
    return Al(d.findModel);
}
inline uint32_t PointName(sgwide::Wide *self, uint32_t *args) // (key, 0, &name, 0)
{
    const ObjectDraw &d = gR.o[ObjectIndex(self)];
    if (d.named & 2) reinterpret_cast<cRZString *>(uintptr_t(args[2]))->mString.assign(kPointNames[d.pointName]);
    return Al(d.named & 1);
}
inline uint32_t NodeByName(sgwide::Wide *, uint32_t *args) // the model's (name)
{
    Ev(args[0] ? 0x4e4eu : 0u);
    return gR.pointNode ? P(&W(rPointNode)) : 0u;
}
inline uint32_t Position(sgwide::Wide *self, uint32_t *args) // (scratch, index[, 0])
{
    const ObjectDraw &d = gR.o[ObjectIndex(self)];
    if (d.posStatic) return std::memcpy(gPosStatic, d.pos, 12), P(gPosStatic);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), d.pos, 12);
    return args[0];
}

// ---- slots past the wide table: 250 / 253 the bone / slot counts, 251 / 254 their entries ----
template <size_t> using Word = uint32_t;
inline uint32_t BigSlot(sgwide::Wide *self, unsigned slot, const uint32_t *args, unsigned count)
{
    Ev(evBig), Ev(self->id), Ev(slot), Ev(count);
    for (unsigned i = 0; i < count; ++i) Ev(args[i]);
    const ObjectDraw &d = gR.o[ObjectIndex(self)];
    if (slot == 250) return d.bones;
    if (slot == 253) return d.slots;
    if (slot == 251 || slot == 254) return P(&W(rEntry));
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
inline void *gObjectVt[kObjects][256];

// ---- stand-ins (both sides) ----
inline void *__cdecl StandTagged(uint32_t crc, void *node, int32_t skip)
{
    Ev(evStand), Ev(0xae76f0), Ev(crc), Ev(Norm(P(node))), Ev(uint32_t(skip));
    return gR.tagged ? &W(rTagged) : nullptr;
}
inline void __cdecl StandBounds(float *box, int32_t skip, void *frame, void *node)
{
    Ev(evStand), Ev(0xae7d00), Ev(Norm(P(box))), Ev(uint32_t(skip)), Ev(Norm(P(frame))), Ev(Norm(P(node)));
    LogWords(box, 6);
    std::memcpy(box, gR.box, 24);
}

struct Fixture : animupd::Fixture {
    shape::StandIn tagged{0xae76f0, &nGZSceneGraph::FindNodeByTagCrc, &StandTagged};
    shape::StandIn bounds{0xae7d00, &nGZSceneGraph::GrowByShapeBounds, &StandBounds};
    Fixture() { globals.SetWord(kStateCell, 0); }
};

inline void WireObject(unsigned i)
{
    const ObjectDraw &d = gR.o[i];
    sgwide::Wide &t = W(kObjectFake[i]);
    t.Set(0, "dp", 0u, &MultiQuery);
    t.Set(9, "ddp", 0u, &FindModel);
    t.Set(12, "ddp", 0u, &QueryModel);
    t.Set(104, 0, Al(d.multi));
    t.Set(66, 0, d.joints);
    t.Set(68, "d", &W(rEntry));
    t.Set(78, "pd", 0u, &Position);
    t.Set(79, "pdd", 0u, &Position);
    t.Set(80, "pd", 0u, &Position);
    t.Set(82, "ddpd", 0u, &PointName);
    void **vt = gObjectVt[i];
    for (unsigned s = 0; s < 256; ++s) vt[s] = s < sgwide::kSlots ? t.table[s] : nullptr;
    vt[250] = BigFn<250, 0>();
    vt[251] = BigFn<251, 1>();
    vt[253] = BigFn<253, 0>();
    vt[254] = BigFn<254, 1>();
    t.vt = vt;
}

inline void Wire()
{
    W(wObj).Set(120, 0, &W(wOwner));
    W(wObj).Set(24, "dpp", 0u, &FindExtensionR);
    W(wObj).Set(32, 0, &W(rSelfNode));
    W(wObj).Set(34, 0, gR.parent ? P(&W(rParent)) : 0u);
    W(wAnim).Set(23, 0, gR.count);
    W(wAnim).Set(14, "d", 0u, &RequestAtR);

    W(wOwner).Set(92, 0, gR.owner92);
    W(wApp).Set(26, 0, &W(wObjects));
    W(wObjects).Set(29, "d", 0u, &FindObjectR);

    W(wQueue).Base(1, &W(wQueueUnk));
    W(wQueue).Set(10, "p");
    W(wLookAt).Set(2, "pdddd");
    W(wTarget).Base(1, &W(wTargetUnk));
    W(wTarget).Base(2, &W(wStranger));
    W(wStranger).Set(39, 0, gR.tick);

    for (unsigned i = 0; i < kRequests; ++i) {
        const RequestDraw &d = gR.r[i];
        sgwide::Wide &r = W(wRequest + i);
        for (unsigned k = 0; k < 7; ++k) r.value[k] = d.transform[k];
        r.Values("ddddddd");
        r.Set(33, 0, d.choreo ? P(&W(wChoreo + i)) : 0u);
        r.Set(55, "p", 0u, &PairD4);
        r.Set(49, 0, &r.value[0]);
        r.Set(48, 0, d.int7C);
        r.Set(31, 0, d.int50);
        r.Set(50, 0, d.int9C);
        W(wChoreo + i).Base(1, &W(rChoreoUnk + i));
        W(rChoreoUnk + i).Set(0, "dp", 0u, &AnimQuery);
        sgwide::Wide &a = W(rAnim + i);
        a.Base(1, &W(rAnimUnk + i));
        a.Base(2, &W(rAnimFace + i));
        a.Set(0, "pp", 0u, &AddTarget);
        W(rAnimUnk + i).Set(0, "dp", 0u, &LookAtQuery);
        W(rAnimFace + i).Set(21, "dp");
        W(rAnimFace + i).Set(51, 0, d.transform54);
        W(rAnimFace + i).Set(28, 0, d.node);
    }

    W(rMulti).Set(6, 0, &W(rMultiInner));
    W(rMultiInner).Set(11, 0, FakeOr(gR.o[0].host));
    W(rModelA).Base(1, &W(rModelAUnk));
    W(rModelB).Base(1, &W(rModelBUnk));
    for (unsigned m : {rModelA, rModelB}) {
        W(m).Set(91, "-", 0u, &NodeByName);
        W(m).text[91] = 1; // the name's text; NodeByName tells a null name from an empty one
    }
    W(rEntry).Set(3, 0, gR.o[0].key);

    W(rState).Set(33, 0, &W(rCamera));
    W(rCamera).Set(18, 0, gR.cameraNode ? P(&W(rCameraNode)) : 0u);

    for (unsigned i = 0; i < kObjects; ++i) WireObject(i);
}

// One side's start: every fake reset and wired, the cells set, the object built.
inline void Start(const uint8_t *start)
{
    ResetAll();
    sgwide::ResetWide();
    Wire();
    *GameAddress<void *>(kAppCell) = &W(wApp);
    *GameAddress<void *>(kStateCell) = &W(rState);
    Build(start);
}

inline void Capture(Blob &b)
{
    b.push_back(0xeeee);
    static char kinds[kObjectSize / 4 + 1];
    for (unsigned i = 0; i < kObjectSize / 4; ++i) kinds[i] = i == 1 ? 'p' : 'd';
    svcfx::DumpWords(b, gObject, kObjectSize, kinds);
    CaptureFakes(b);
    sgwide::CaptureWide(b);
    svcfx::DumpCells(b, kCells, kCellKinds);
}

} // namespace rebind

} // namespace animupd
