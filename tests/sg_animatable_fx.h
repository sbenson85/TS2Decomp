#pragma once
// Shared fixture for nTSSG::cAnimatable's bodies (lane 261126y, cluster AN-AFACE; reused by AN-A33, AN-A30, AN-A34,
// AN-A29): a cAnimatable-shaped block whose faces answer through embedded drawfx fakes, the request list behind its
// cIAnimatable face, and the services the bodies reach. Lay a seed's world out with BuildWorld, then draw what the test
// varies; call a body through one of its classes' vtordisp thunks with Call().
//
// The block (0x400 bytes, registered as a range) is laid out as cAnimatable, cLocomotable or cPerson lays it out, per the
// thunk the seed calls through (layout from the bodies and thunks of 0x26d630 and its kin, sg/cAnimatableFaces.h):
//   +0        the primary vfptr (fake 300, cAnimatable's own slots 13-43: sg/cIAnimatable.h cAnimatableOwnVirtuals)
//   +4        the vbptr: {-4, aggregate, cIObject, cIAnimatable}, each relative to +4
//   +0x178    mAnimSystem (sentinel kAnimSystemFill until a body writes it)
//   +0x1a8 + N  the aggregate face (fake 301), +0x1b0 + N the cIObject face (fake 302), +0x1bc + N the cIAnimatable
//             face (fake 303), N the class's shift (0, 0x1ac cLocomotable, 0x1e0 cPerson). The face the thunk is
//             called on is moved by the vtordisp `disp` (0, 4 or 8, drawn per seed) and the word before it holds disp,
//             so the thunk (`sub ecx,[ecx-4]; sub ecx,N; jmp body`) brings `this` to the block + the face's cAnimatable
//             offset, as the game's thunks do.
// Every other face is reached through the vbtable, as the bodies do.
//
// Each fake's slots come from a real producer or consumer of that interface (named per table below). Objects with a
// vbptr (requests, queues, handlers) are VbObj / VbFirst records in one registered range, so pointers to them log as
// their offset there.
#include "code_patch.h"
#include "sgfx.h"

#include "rz/StaticGetters.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <random>

namespace animfx {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;

constexpr Slot kNone{0, Ret::Int, false, "", ""};
template <unsigned N> constexpr std::array<Slot, N> NoneSlots()
{
    std::array<Slot, N> r{};
    for (Slot &s : r) s = kNone;
    return r;
}
#define ANIMFX_IFACE(var, name, n, slots)                                                                               \
    inline constexpr auto var##Slots = slots;                                                                           \
    inline constexpr drawfx::Iface var{name, n, var##Slots.data(), false, drawfx::kTestTable}

// cAnimatable's primary table (0xdb0d14): EndRequest (slot 36) as LoadModel 0x26dca0 calls it, ClearRequests (37,
// 0x271c00: no arguments, ret) as 0x272210 calls it, AnimNameParts (25, 0x26d150: three strings, ret 0xc) as 0x26d320
// calls it, SendEvent (28, 0x276060: one text, ret 4) as cIObject 84 0x270570 calls it. ParseAnimSpec (23, 0x26e2a0:
// the spec by content, the name string's text, ret 8) and AnimTableFor (40, 0x26e5d0: the person, the base table, the
// suffix string's text, the alternate flag's low byte, a word; ret 0x14) as primary 41 0x26fea0 and 42 0x2702f0 call
// them.
ANIMFX_IFACE(kPrimary, "cAnimatable", 44, ([] {
                 auto r = NoneSlots<44>();
                 r[23] = {2, Ret::Int, true, "ParseAnimSpec", "sS"};
                 r[40] = {5, Ret::Int, true, "AnimTableFor", "auSbu"};
                 // The table word is 16-bit (the callee reads its low half): compared by low byte here, the whole
                 // half noted by slot 43's handler (no 16-bit kind).
                 r[42] = {5, Ret::Int, true, "LookUpTableAnimation", "uSSba"};
                 r[28] = {1, Ret::Int, true, "SendEvent", "s"};
                 r[36] = {3, Ret::Int, true, "EndRequest", "auf"};
                 r[37] = {0, Ret::Int, true, "ClearRequests", ""};
                 r[25] = {3, Ret::Int, true, "AnimNameParts", "aaa"};
                 return r;
             }()));
// The aggregate face (0xdb0e4c): no slot called by the bodies written so far.
ANIMFX_IFACE(kAggregate, "cAnimatableAggregate", 16, NoneSlots<16>());
// cIObject (sg/cObject.h; consumers: 0x270ca0 AddExtension, 0x274250 FindExtension / GetParent / GetOwner, 0xae1ed0
// AnimatedFaceOf FindExtension, 0x2718e0 / 0x272210 GetOwner, 0x272210 GetFromParent32). Also the parent node's
// GetTagHandle (0x274250). GetWorldTransform (54, a cRigidTransform through its hidden out) and GetWorldHeading (121,
// a float in st0) as primary 38 0x270b60 and 39 0x2709e0 call them (sg/cObject.h's declarations).
ANIMFX_IFACE(kObject, "cIObject", 140, ([] {
                 auto r = NoneSlots<140>();
                 r[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[22] = {1, Ret::Int, true, "AddExtension", "a"};
                 r[24] = {3, Ret::Int, true, "FindExtension", "uaa"};
                 r[27] = {0, Ret::Int, true, "GetTagHandle", ""};
                 r[32] = {0, Ret::Int, true, "GetFromParent32", ""};
                 r[34] = {0, Ret::Int, true, "GetParent", ""};
                 r[54] = {1, Ret::Int, true, "GetWorldTransform", "a"};
                 r[120] = {0, Ret::Int, true, "GetOwner", ""};
                 r[121] = {0, Ret::Float, true, "GetWorldHeading", ""};
                 return r;
             }()));
// cIAnimatable (sg/cIAnimatable.h, table 0xdb10c0; producers: the list bodies 0x26bf00 PushBack, 0x271c80 Remove,
// 0x26d530 RequestAt, 0x270c40 IndexOf, 0x2721e0 Count; MakeRequest 0x26bfc0 as 0x274250 calls it; TopRequest 0x26d850,
// ret 4, as 0x26e100 calls it).
ANIMFX_IFACE(kAnimatable, "cIAnimatable", 31, ([] {
                 auto r = NoneSlots<31>();
                 // a0 queue a2 owner a4 animation a6-a10 a11(f) a12 a13 a14(f) outFlag a16-a25
                 r[0] = {26, Ret::Int, true, "MakeRequest", "uauausuuuuufuufauuuuuuuuuu"};
                 r[2] = {1, Ret::Int, true, "PushBack", "a"};
                 r[3] = {1, Ret::Int, true, "Remove", "a"};
                 r[14] = {1, Ret::Int, true, "RequestAt", "u"};
                 r[16] = {3, Ret::Int, true, "Find", "uuu"};
                 r[19] = {1, Ret::Int, true, "TopRequest", "u"};
                 r[20] = {1, Ret::Int, true, "BestRequest", "u"};
                 r[21] = {1, Ret::Int, true, "HasPendingRequestForBetty", "u"};
                 r[22] = {1, Ret::Int, true, "IndexOf", "a"};
                 r[23] = {0, Ret::Int, true, "Count", ""};
                 return r;
             }()));
// The owner, a cTSObject (ifaces/cTSObject.h; consumers: 0x2718e0 GetName, 0x274250 OtherObject / GetObjectId, 0x26d150
// QueryInterface for the person face).
ANIMFX_IFACE(kOwner, "cTSObject", 130, ([] {
                 auto r = NoneSlots<130>();
                 r[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
                 r[47] = {0, Ret::Int, true, "GetObjectId", ""};
                 r[71] = {0, Ret::Int, true, "OtherObject", ""};
                 r[92] = {0, Ret::Int, true, "GetName", ""};
                 return r;
             }()));
// cIAnimRequest's own table (sg/cIAnimRequest.h; producer: the request class 0x9d0ce69; consumers 0x26d630, 0x2718e0,
// 0x26dca0, 0x274250, 0x272210; 18, 28, 29, 32: the list searches 0x26d5c0, 0x26db00, 0x26d9a0 and cIObject 88 0x26dbc0;
// 46: 0x26e100).
// Its unknown is its virtual base (VbObj word 1).
ANIMFX_IFACE(kRequest, "cIAnimRequest", 59, ([] {
                 auto r = NoneSlots<59>();
                 r[2] = {1, Ret::Int, true, "SetFlags", "u"};
                 r[3] = {1, Ret::Int, true, "SetAnimName", "s"};
                 r[4] = {1, Ret::Int, true, "SetTag", "s"};
                 r[5] = {1, Ret::Int, true, "SetRequestKind", "u"};
                 r[6] = {1, Ret::Int, true, "SetAnimType", "u"};
                 r[7] = {1, Ret::Int, true, "SetChoreoRequest", "a"};
                 r[8] = {1, Ret::Int, true, "SetStackObjectId", "u"};
                 r[12] = {1, Ret::Int, true, "SetInterruptible", "b"};
                 r[13] = {1, Ret::Int, true, "SetSpeedFactor", "f"};
                 r[16] = {1, Ret::Int, true, "SetBlendIn", "b"};
                 r[17] = {1, Ret::Int, true, "SetBlendOut", "b"};
                 r[18] = {1, Ret::Int, true, "SetSyncTick", "u"};
                 r[23] = {1, Ret::Int, true, "SetStatus", "u"};
                 r[26] = {2, Ret::Int, true, "SetAnchor", "uu"};
                 r[27] = {1, Ret::Int, true, "SetContainerId", "u"};
                 r[28] = {0, Ret::Int, true, "GetFlags", ""};
                 r[29] = {0, Ret::Int, true, "GetAnimName", ""};
                 r[31] = {0, Ret::Int, true, "GetRequestKind", ""};
                 r[32] = {0, Ret::Int, true, "GetAnimType", ""};
                 r[33] = {0, Ret::Int, true, "GetChoreoRequest", ""};
                 r[36] = {0, Ret::Int, true, "GetStackObjectId", ""};
                 r[38] = {0, Ret::Int, true, "GetEventTree", ""};
                 r[46] = {0, Ret::Int, true, "GetBlendOut", ""};
                 r[47] = {0, Ret::Int, true, "GetSyncTick", ""};
                 r[48] = {0, Ret::Int, true, "GetTargetId", ""};
                 r[53] = {0, Ret::Int, true, "GetObjectId", ""};
                 r[55] = {1, Ret::Int, true, "GetAnchor", "a"}; // the second word written through the pointer
                 r[56] = {0, Ret::Int, true, "GetContainerId", ""};
                 return r;
             }()));
// cIChoreoRequest (sg/cIChoreoRequest.h; consumers 0x26d630, 0x2718e0, 0x26dca0, 0x272210; 36, 40, 41, 48: the list
// searches 0x26d850 TopRequest and 0x26d9a0 FindByName; 34, 38: 0x26e100).
ANIMFX_IFACE(kChoreo, "cIChoreoRequest", 61, ([] {
                 auto r = NoneSlots<61>();
                 r[21] = {2, Ret::Int, true, "SetTransform54", "F7a"};
                 r[32] = {0, Ret::Int, true, "IsRunning", ""};
                 r[34] = {0, Ret::Int, true, "Animation", ""};
                 r[36] = {1, Ret::Int, true, "EndTickEstimate", "b"};
                 r[38] = {1, Ret::Int, true, "DurationTicks", "b"};
                 r[40] = {0, Ret::Float, true, "Progress", ""};
                 r[41] = {0, Ret::Float, true, "ProgressEnd", ""};
                 r[43] = {0, Ret::Int, true, "Word38", ""};
                 r[44] = {0, Ret::Float, true, "Weight", ""};
                 r[48] = {0, Ret::Int, true, "Repeats", ""};
                 r[51] = {0, Ret::Int, true, "Transform54", ""};
                 r[52] = {0, Ret::Int, true, "Object70", ""};
                 r[60] = {0, Ret::Int, true, "IsDone", ""};
                 return r;
             }()));
// cIChoreoQueue (sg/cIChoreoQueue.h; consumers 0x270ca0, 0x26dca0, 0x272210, 0x270b60 Skeleton, 0x2709e0 RootRot;
// producer cChoreoQueue 0x9d5370 SetEnabled).
ANIMFX_IFACE(kQueue, "cIChoreoQueue", 84, ([] {
                 auto r = NoneSlots<84>();
                 r[6] = {1, Ret::Int, true, "Attach", "a"};
                 r[11] = {0, Ret::Int, true, "DeactivateAll", ""};
                 r[17] = {1, Ret::Int, true, "AddHandler", "a"};
                 r[27] = {1, Ret::Int, true, "ClearQueued", "b"};
                 r[30] = {1, Ret::Int, true, "SetSkipFlag", "u"};
                 r[35] = {0, Ret::Int, true, "RefreshNodes", ""};
                 r[39] = {1, Ret::Int, true, "SetEnabled", "b"};
                 r[40] = {1, Ret::Int, true, "CollectIKTargets", "b"};
                 r[41] = {0, Ret::Int, true, "ClearIKTargets", ""};
                 r[54] = {0, Ret::Int, true, "GetManager", ""};
                 r[74] = {0, Ret::Int, true, "Skeleton", ""};
                 r[75] = {0, Ret::Int, true, "RootRot", ""};
                 r[83] = {0, Ret::Int, true, "HasNoIKTargets", ""};
                 return r;
             }()));
// cIGZUnknown / cIExtension as virtual bases (Release through vbptr word 1: cRZAutoRefCount, AnimatedFaceOf).
ANIMFX_IFACE(kUnknown, "cIGZUnknown", 3, ([] {
                 auto r = NoneSlots<3>();
                 r[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 return r;
             }()));
// An own table no body calls (a custom queue's, a handler's, MakeRequest's result).
ANIMFX_IFACE(kOpaque, "Opaque", 8, NoneSlots<8>());
// cIAnimManager (sg/cIAnimManager.h; consumers 0x270ca0 AddQueue, 0x26dca0 Timer) and cIAnimTimer (GetTicks).
ANIMFX_IFACE(kManager, "cIAnimManager", 15, ([] {
                 auto r = NoneSlots<15>();
                 r[6] = {1, Ret::Int, true, "AddQueue", "a"};
                 r[14] = {0, Ret::Int, true, "Timer", ""};
                 return r;
             }()));
ANIMFX_IFACE(kTimer, "cIAnimTimer", 12, ([] {
                 auto r = NoneSlots<12>();
                 r[11] = {0, Ret::Int, true, "GetTicks", ""};
                 return r;
             }()));
// The COM director's cIGZCOM (gz/cIGZCOM.h; GZCOM's answer): GetClassObject.
ANIMFX_IFACE(kCom, "cIGZCOM", 4, ([] {
                 auto r = NoneSlots<4>();
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[3] = {3, Ret::Int, true, "GetClassObject", "uua"};
                 return r;
             }()));
// cIGZFrameWork (gz/cIGZFrameWork.h, cell 0x10c9378): GetSystemService.
ANIMFX_IFACE(kFramework, "cIGZFrameWork", 6, ([] {
                 auto r = NoneSlots<6>();
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[5] = {3, Ret::Int, true, "GetSystemService", "uua"};
                 return r;
             }()));
// The scene graph system service (cell 0x10cc458, sg/SgSystemService.h): slot 51 the animation manager, 52 the object
// whose virtual base (word 2) is the clock cIAnimatable 30 0x26faf0 reads (its slot 11). Slot 26 (cTSSGSystem 0x24a510,
// three words) the animation lookup as primary 41 and 42 call it: the name by content, the out reference (its word: the
// bodies release what it held first), 0.
ANIMFX_IFACE(kState, "SgSystem", 53, ([] {
                 auto r = NoneSlots<53>();
                 r[26] = {3, Ret::Int, true, "FindAnimation", "sF1u"};
                 r[1] = {0, Ret::Int, true, "AddRef", ""};
                 r[2] = {0, Ret::Int, true, "Release", ""};
                 r[51] = {0, Ret::Int, true, "AnimManager", ""};
                 r[52] = {0, Ret::Int, true, "Clock", ""};
                 return r;
             }()));
// The string pool (GetCachedObjectB, cell 0x10f9070, sg/cStringPool.h): GetCrc.
ANIMFX_IFACE(kPool, "cIStringPool", 12, ([] {
                 auto r = NoneSlots<12>();
                 r[11] = {1, Ret::Int, true, "GetCrc", "u"};
                 return r;
             }()));
#undef ANIMFX_IFACE

// ---- the world ----
constexpr unsigned kBlockSize = 0x400, kMaxRequests = 8, kMaxList = 16;
constexpr uint32_t kBlockTag = 0x7b000000, kObjectsTag = 0x7c000000;
constexpr uint32_t kAnimSystemFill = 0x5eed0178;
constexpr uint32_t kFrameworkCell = 0x10c9378, kStateCell = 0x10cc458, kPoolCell = 0x10f9070;
constexpr uint32_t kStateService = 0x9a353ce8, kStateIid = 0xfa353cdb;
constexpr uint32_t kAnimSystemService = 0xbafeed76, kAnimSystemIid = 0xfafeed6c;
constexpr uint32_t kAnimatedIid = 0x1aff3bd4; // cIChoreoQueue::kIid, FindExtension's iid
constexpr uint32_t kPairSecond = 1;           // Request fake value word: GetAnchor's second word

enum FaceId : unsigned { kAggFace, kObjFace, kAnimFace };
constexpr uint32_t kFaceOffset[3] = {0x1a8, 0x1b0, 0x1bc};
constexpr uint32_t kLocomotableShift = 0x1ac, kPersonShift = 0x1e0;
struct Thunk {
    uint32_t rva;
    uint32_t shift; // N: 0 cAnimatable, kLocomotableShift, kPersonShift
};

// An object with its own vfptr at +0 and a vbptr at +4 (vbtable relative to +4).
struct VbObj {
    void *vt;
    const int32_t *vbptr;
    int32_t vbt[3];
};
// An object whose vbptr is at +0 (cICustomEventHandler: no own slots).
struct VbFirst {
    const int32_t *vbptr;
    int32_t vbt[3];
};
struct Objects {
    VbObj requests[kMaxRequests];
    VbObj fresh;       // the request ResetRootTransform makes (class 0x9d0ce69)
    VbObj made;        // MakeRequest's answer (word 2: the choreography request)
    VbObj found;       // FindExtension's choreography queue (word 1: the extension)
    VbObj custom;      // the custom queue (class 0x1b87c2c0; words 1 extension, 2 queue)
    VbObj handlers[3]; // the choreography handlers
    VbFirst events;    // the custom event handler (class 0xbb7ef724; words 1 unknown, 2 cIEventHandler)
};

// Classes GetClassObject answers, in this order.
enum ClassIndex : unsigned { kCustomQueueClass, kHandler0, kHandler1, kHandler2, kEventsClass, kRequestClass, kClasses };
constexpr uint32_t kClassIds[kClasses] = {0x1b87c2c0, 0xa9de6c9c, 0x68ece76a, 0xc8ebf859, 0xbb7ef724, 0x9d0ce69};

struct World {
    alignas(8) uint8_t block[kBlockSize];
    int32_t vbtable[4];
    Objects objs;
    Fake primary, aggregate, object, animatable;
    Fake owner, other, parent, pool;
    Fake request[kMaxRequests], requestBase[kMaxRequests], choreo[kMaxRequests];
    Fake fresh, freshBase, made, madeChoreo;
    Fake foundQueue, foundBase;
    Fake custom, customBase, customQueue, handler[3], handlerBase[3], eventsBase, events;
    Fake manager, timer, com, framework, state, animSystem;
    Fake node[2];                         // sgfx nodes: what a choreography request is placed against (AttachNode)
    float placement[kMaxRequests][7];     // each choreography request's AttachTransform (a RigidTransform3), drawn by the test
    VbObj *list[kMaxList];
    unsigned listCount;
    // modes, drawn by the test
    unsigned findMode;    // FindExtension: 0 true, 1 false (nothing written), 2 false with the queue written (counted)
    int32_t makeFlag;     // MakeRequest writes it to its out flag
    bool makeNull;        // MakeRequest answers null
    unsigned serviceMode; // the animation system: 0 handed out, 1 declined
    bool classGiven[kClasses];
    // the call
    const Thunk *thunk;
    unsigned face;
    uint32_t disp;
};
inline World gw;

using drawfx::P;

inline void InitVb(VbObj &o, Fake *own, Fake *b1, Fake *b2)
{
    o.vbptr = o.vbt;
    o.vbt[0] = -4;
    o.vbt[1] = b1 ? int32_t(P(b1) - P(&o.vbptr)) : 0;
    o.vbt[2] = b2 ? int32_t(P(b2) - P(&o.vbptr)) : 0;
    if (own)
        own->Embed(&o);
    else
        o.vt = nullptr;
}

// The request fake behind a list entry (or null).
inline Fake *RequestFake(const void *entry)
{
    for (unsigned i = 0; i < kMaxRequests; ++i)
        if (entry == &gw.objs.requests[i]) return &gw.request[i];
    return entry == &gw.objs.fresh ? &gw.fresh : nullptr;
}

// ---- the list (cIAnimatable 2, 3, 14, 16, 22, 23: as the list bodies 0x26bf00 ... 0x2721e0 keep it) ----
inline uint32_t ListCount(Fake &, const uint32_t *) { return gw.listCount; }
inline uint32_t ListAt(Fake &, const uint32_t *a)
{
    const int32_t i = int32_t(a[0]);
    return i >= 0 && unsigned(i) < gw.listCount ? P(gw.list[i]) : 0;
}
inline uint32_t ListRemove(Fake &, const uint32_t *a)
{
    for (unsigned i = 0; i < gw.listCount; ++i)
        if (P(gw.list[i]) == a[0]) {
            for (unsigned k = i + 1; k < gw.listCount; ++k) gw.list[k - 1] = gw.list[k];
            --gw.listCount;
            break;
        }
    return 0;
}
inline uint32_t ListIndexOf(Fake &, const uint32_t *a)
{
    for (unsigned i = 0; i < gw.listCount; ++i)
        if (P(gw.list[i]) == a[0]) return i;
    return uint32_t(-1);
}
// Find(kind, flag, start), as the real Find 0x26db00 (sg/AnimatableRequestList.cpp): the first entry from `start`
// (compared unsigned, so a negative start finds nothing) whose GetAnimType is `kind` and whose GetFlags bit 0 is the low
// byte of `flag`.
inline uint32_t ListFind(Fake &, const uint32_t *a)
{
    for (uint32_t i = a[2]; i < gw.listCount; ++i) {
        Fake *const r = RequestFake(gw.list[i]);
        if (r && r->ret[32] == a[0] && uint8_t(r->ret[28] & 1) == uint8_t(a[1])) return P(gw.list[i]);
    }
    return 0;
}
inline uint32_t ListPushBack(Fake &, const uint32_t *a)
{
    if (gw.listCount < kMaxList) gw.list[gw.listCount++] = reinterpret_cast<VbObj *>(uintptr_t(a[0]));
    return 0;
}
// MakeRequest: the out flag written, the made request or null answered.
inline uint32_t MakeRequest(Fake &, const uint32_t *a)
{
    drawfx::Note("make flag in", uint32_t(*reinterpret_cast<int32_t *>(uintptr_t(a[15]))));
    *reinterpret_cast<int32_t *>(uintptr_t(a[15])) = gw.makeFlag;
    return gw.makeNull ? 0 : P(&gw.objs.made);
}

// cIAnimRequest::GetAnchor(&second): the first word answered, the second written (as the request class keeps the pair).
inline uint32_t RequestPair(Fake &self, const uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = self.value[kPairSecond];
    return self.ret[55];
}

// ---- services ----
// cIObject::FindExtension(iid, out, start): the choreography queue (counted through its extension) per findMode.
inline uint32_t FindExtension(Fake &, const uint32_t *a)
{
    if (a[0] != kAnimatedIid || gw.findMode == 1) return 0;
    ++gw.foundBase.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &gw.objs.found;
    return gw.findMode == 0;
}
// cIGZCOM::GetClassObject(class, iid, out): the class's object, counted, when the test gives it.
inline uint32_t GetClassObject(Fake &, const uint32_t *a)
{
    void *object = nullptr;
    Fake *counted = nullptr;
    for (unsigned c = 0; c < kClasses; ++c) {
        if (kClassIds[c] != a[0] || !gw.classGiven[c]) continue;
        switch (c) {
        case kCustomQueueClass: object = &gw.objs.custom, counted = &gw.customBase; break;
        case kHandler0:
        case kHandler1:
        case kHandler2: object = &gw.objs.handlers[c - kHandler0], counted = &gw.handlerBase[c - kHandler0]; break;
        case kEventsClass: object = &gw.objs.events, counted = &gw.eventsBase; break;
        default: object = &gw.objs.fresh, counted = &gw.freshBase; break;
        }
    }
    if (!object) return 0;
    ++counted->refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = object;
    return 1;
}
// cIGZFrameWork::GetSystemService(id, iid, out): the scene graph system, or the animation system per serviceMode.
inline uint32_t GetSystemService(Fake &, const uint32_t *a)
{
    Fake *answer = nullptr;
    if (a[0] == kStateService && a[1] == kStateIid) answer = &gw.state;
    if (a[0] == kAnimSystemService && a[1] == kAnimSystemIid && gw.serviceMode == 0) answer = &gw.animSystem;
    if (!answer) return 0;
    ++answer->refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = answer;
    return 1;
}
// GZCOM (0x1ae18d and ours), stood in on both sides: the COM fake.
inline void *StandFramework()
{
    drawfx::Note("director framework", 0u);
    return &gw.com;
}

// Lays the seed's world out: every fake reset, the block filled and its faces placed for `thunks[seed % count]` with
// disp (seed / count) % 3 * 4, the objects with vbptrs, the cells. Requests start empty, the list empty; the test
// draws the rest.
inline void BuildWorld(uint32_t seed, drawfx::Cells &cells, const Thunk *thunks, unsigned count, unsigned face)
{
    std::mt19937 rng(seed * 2654435761u + 7u);
    gw.thunk = &thunks[seed % count];
    gw.face = face;
    gw.disp = (seed / count) % 3 * 4;

    gw.primary.Reset<kPrimary>(300);
    gw.aggregate.Reset<kAggregate>(301);
    gw.object.Reset<kObject>(302);
    gw.animatable.Reset<kAnimatable>(303);
    gw.owner.Reset<kOwner>(310);
    gw.other.Reset<kOwner>(311);
    gw.parent.Reset<kObject>(312);
    gw.pool.Reset<kPool>(313);
    for (unsigned i = 0; i < kMaxRequests; ++i) {
        gw.request[i].Reset<kRequest>(320 + i);
        gw.requestBase[i].Reset<kUnknown>(330 + i);
        gw.choreo[i].Reset<kChoreo>(340 + i);
    }
    gw.fresh.Reset<kRequest>(350);
    gw.freshBase.Reset<kUnknown>(351);
    gw.made.Reset<kOpaque>(352);
    gw.madeChoreo.Reset<kChoreo>(353);
    gw.foundQueue.Reset<kQueue>(360);
    gw.foundBase.Reset<kUnknown>(361);
    gw.custom.Reset<kOpaque>(370);
    gw.customBase.Reset<kUnknown>(371);
    gw.customQueue.Reset<kQueue>(372);
    for (unsigned i = 0; i < 3; ++i) {
        gw.handler[i].Reset<kOpaque>(373 + i);
        gw.handlerBase[i].Reset<kUnknown>(376 + i);
    }
    gw.eventsBase.Reset<kUnknown>(379);
    gw.events.Reset<kOpaque>(380);
    gw.manager.Reset<kManager>(390);
    gw.timer.Reset<kTimer>(391);
    gw.com.Reset<kCom>(392);
    gw.framework.Reset<kFramework>(393);
    gw.state.Reset<kState>(394);
    gw.animSystem.Reset<kUnknown>(395);
    for (unsigned i = 0; i < 2; ++i) sgfx::MakeNode(gw.node[i], 396 + i);
    std::memset(gw.placement, 0, sizeof gw.placement);

    gw.animatable.On(0, &MakeRequest);
    gw.animatable.On(2, &ListPushBack);
    gw.animatable.On(3, &ListRemove);
    gw.animatable.On(14, &ListAt);
    gw.animatable.On(16, &ListFind);
    gw.animatable.On(22, &ListIndexOf);
    gw.animatable.On(23, &ListCount);
    gw.object.On(24, &FindExtension);
    gw.object.Returns(120, &gw.owner);
    gw.com.On(3, &GetClassObject);
    gw.framework.On(5, &GetSystemService);
    gw.state.Returns(51, &gw.manager);
    gw.foundQueue.Returns(54, &gw.manager);
    gw.manager.Returns(14, &gw.timer);

    // The block.
    uint8_t *const base = gw.block;
    std::memset(base, int(rng() & 0xff), kBlockSize);
    std::memcpy(base + 0x178, &kAnimSystemFill, 4);
    *reinterpret_cast<int32_t **>(base + 4) = gw.vbtable;
    gw.vbtable[0] = -4;
    Fake *const faces[3] = {&gw.aggregate, &gw.object, &gw.animatable};
    for (unsigned k = 0; k < 3; ++k) {
        const uint32_t at = kFaceOffset[k] + gw.thunk->shift + (k == face ? gw.disp : 0);
        gw.vbtable[k + 1] = int32_t(at - 4);
        faces[k]->Embed(base + at);
    }
    std::memcpy(base + kFaceOffset[face] + gw.thunk->shift + gw.disp - 4, &gw.disp, 4);
    gw.primary.Embed(base);
    drawfx::AddRange(base, kBlockSize, kBlockTag);

    // The objects with vbptrs.
    std::memset(&gw.objs, 0, sizeof gw.objs);
    for (unsigned i = 0; i < kMaxRequests; ++i) {
        InitVb(gw.objs.requests[i], &gw.request[i], &gw.requestBase[i], nullptr);
        gw.request[i].Returns(33, &gw.choreo[i]);
        gw.request[i].On(55, &RequestPair);
        gw.choreo[i].Returns(51, uint32_t(uintptr_t(gw.placement[i])));
    }
    InitVb(gw.objs.fresh, &gw.fresh, &gw.freshBase, nullptr);
    InitVb(gw.objs.made, &gw.made, nullptr, &gw.madeChoreo);
    InitVb(gw.objs.found, &gw.foundQueue, &gw.foundBase, nullptr);
    InitVb(gw.objs.custom, &gw.custom, &gw.customBase, &gw.customQueue);
    for (unsigned i = 0; i < 3; ++i) InitVb(gw.objs.handlers[i], &gw.handler[i], &gw.handlerBase[i], nullptr);
    gw.objs.events.vbptr = gw.objs.events.vbt;
    gw.objs.events.vbt[0] = 0;
    gw.objs.events.vbt[1] = int32_t(P(&gw.eventsBase) - P(&gw.objs.events));
    gw.objs.events.vbt[2] = int32_t(P(&gw.events) - P(&gw.objs.events));
    drawfx::AddRange(&gw.objs, sizeof gw.objs, kObjectsTag);

    gw.listCount = 0;
    std::memset(gw.list, 0, sizeof gw.list);
    gw.findMode = 0;
    gw.makeFlag = 0;
    gw.makeNull = false;
    gw.serviceMode = 0;
    for (bool &g : gw.classGiven) g = true;

    cells.Set(kFrameworkCell, &gw.framework);
    cells.Set(kStateCell, &gw.state);
    cells.Set(kPoolCell, &gw.pool);
}

// `this` for the thunk: the moved face.
inline void *ThunkFace() { return gw.block + kFaceOffset[gw.face] + gw.thunk->shift + gw.disp; }

// Calls the body through the seed's thunk on both sides; ours with the body's RVA patched to our adapter.
template <class Fn, class... Args>
auto Call(difftest::Context &ctx, bool original, uint32_t bodyRva, const void *adapter, Args... args)
{
    std::optional<shape::CodePatch> patch;
    if (!original) patch.emplace(bodyRva, adapter);
    return ctx.Original<Fn>(gw.thunk->rva)(ThunkFace(), args...);
}

// Notes every fake's count, the list, mAnimSystem and the scene graph system's cell.
inline void NoteState()
{
    for (Fake *f : drawfx::gFakes) drawfx::Note("refs", {f->id, uint32_t(f->refs)});
    drawfx::Note("list count", gw.listCount);
    for (unsigned i = 0; i < gw.listCount; ++i) drawfx::Note("list", drawfx::Ptr(gw.list[i]));
    uint32_t system;
    std::memcpy(&system, gw.block + 0x178, 4);
    drawfx::Note("anim system", system == kAnimSystemFill ? system : drawfx::Ptr(system));
    drawfx::Note("state cell", drawfx::Ptr(*GameAddress<uint32_t>(kStateCell)));
}

} // namespace animfx
