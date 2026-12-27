// Differential tests of nTSSG::cAnimatable's stream writer and its request readers and writers (lane 261127n;
// src/sg/AnimatableRequestStream.cpp): primary 4 WriteToStream 0x274520 and primary 13-18 (ReadRequest 0x275640,
// WriteRequest 0x275df0, ReadLookAtRequest 0x275890, WriteLookAtRequest 0x275f80, ReadListedRequest 0x2753d0,
// WriteListedRequest 0x275a80). Each body is called at its RVA with `this` the shared fixture's block
// (tests/sg_animatable_fx.h); on ours' side our adapter is patched over it.
//
// The objects the bodies reach through a vbptr (a framework-made face, a choreography request, an event handler, an
// animation resource, a listed request, the custom queue extension) are VbObj records in one registered range here, each
// with a fake on its own vtable and fakes as its virtual bases; a query's answer (cIGZUnknown::QueryInterface into a
// holder released through its vbptr at +0) is a VbFirst. Slots, from the callers named: the framework faces'
// cIChoreoRequest (sg/cIChoreoRequest.h; 0x275640 / 0x275890 Read and SetEventHandler / SetAnimation, 0x275df0 /
// 0x275a80 Write, Animation, EventHandler, IsCancelled, AttachNode, AttachTransform, SetAttachment, Node), the look-at's
// own table (sg/cIChoreoRequestLookAt.h; 0x275890 / 0x2753d0 / 0x275a80), cIAnimRequest (sg/cIAnimRequest.h; 0x2753d0
// Read and SetChoreoRequest, 0x275a80 GetChoreoRequest, Write, GetTargetId, the D4 pair), the look-at channel's owner
// (sg/cActiveAnimLookAt.h cIActiveAnimLookAt; 0x2753d0 SetTarget, 0x275a80 LookTime, Target, Weight, Angles), the
// queue (sg/cIChoreoQueue.h; 0x275890 AddRequest, 0x274520 Scale, LocalTransform, WorldTransform), the scene graph
// system (cell 0x10cc458; 26 its animation by name, 69 a flag), the app singleton (cell 0x10cc288; 26 its object table,
// whose 29 FindObject) and the streams (build/generated/ifaces/cIGZIStream.h, cIGZOStream.h).
//
// Stood in on both sides, logging: GZCOM 0x1ae18d (the COM fake, whose GetClassObject answers the
// classes these bodies make), nGZSceneGraph::ChannelOwnerOf 0xae42c0 (ours, verified; a drawn owner or null),
// ScaleSkeleton 0xae3cd0 (ours, verified) and cObject's WriteToStream 0x264930 (a drawn answer). ReadVec3, WriteVec3,
// WriteRotation, AnimatedFaceOf and RigidTransform3::Compose run as they are, each side its own (all verified).
//
// ReadListedRequest's test runs, in a drawn half of its calls, the real ReadRequest and ReadLookAtRequest under it
// (primary 13 and 15 answered by the bodies at their RVAs, ours patched on ours' side).
//
// Narrowings (written down for the report): answers that are bools in al are compared by their low byte, and the
// fakes' bool answers carry junk above it (0x100 is false); a word read past the tape's end is written 0 (a real stream
// leaves it, and the original then reads an uninitialised local: undetermined). Beyond what the game reaches: the
// framework always makes the classes asked for (a null answer crashes both sides); ReadLookAtRequest's custom queue is
// always found (the original does not test it), also when ReadListedRequest runs it; WriteRequest's request always has
// an animation (not tested either); the fake look-at reader under ReadListedRequest never answers null (the real one
// cannot: it reads through its answer before returning).
#include "sg_animatable_fx.h"

#include "sg/SGUtilities.h"
#include "sg/cAnimatableFaces.h"
#include "sg/cObjectStream.h"

#include <cstring>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace {

using animfx::gw;
using animfx::NoneSlots;
using animfx::VbFirst;
using animfx::VbObj;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using A = nTSSG::animatable_faces::cAnimatableAdapters;

constexpr unsigned kSeeds = 400;
constexpr uint32_t kAppCell = 0x10cc288;
constexpr uint32_t kTrackCounter = 0x10cca44, kReachCounter = 0x10cca48;
// The classes and interfaces the readers ask the framework for (sg/AnimatableRequestStream.cpp).
constexpr uint32_t kChoreoAnimClass = 0xc9de69b6, kChoreoLookAtClass = 0x2a6f2e97, kAnimRequestClass = 0x9d0ce69;
constexpr uint32_t kHandlerClass = 0x29d10617, kCustomHandlerClass = 0xeba2bdec;
constexpr uint32_t kIidChoreoAnim = 0xc9de69ad, kIidChoreoLookAt = 0x0a6f2e8d;
constexpr uint32_t kIidPlainHandler = 0x9d1060f, kIidCustomHandler = 0xeba2bde5, kIidCustomQueue = 0xfb87c2b9;
constexpr uint32_t kAnimatedIid = 0x1aff3bd4;
constexpr uint32_t kRangeTag = 0x7d000000;

uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
const float kNaN = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();
float AnyFloat(std::mt19937 &rng)
{
    static const float kFloats[] = {0.0f, -0.0f, 1.0f, 1.0f, 0.5f, 2.0f, -1.0f, 100.0f, 1e-30f, kNaN, kInf, -kInf};
    return rng() % 6 ? kFloats[rng() % std::size(kFloats)] : float(int32_t(rng() % 2001) - 1000) / 64.0f;
}
uint32_t AnyWord(std::mt19937 &rng)
{
    static const uint32_t kWords[] = {0, 1, 2, 3, 7, 0x7fffffffu, 0x80000000u, 0xffffffffu};
    return rng() % 3 ? kWords[rng() % std::size(kWords)] : uint32_t(rng());
}
// A bool answer: true, false, or false in al with junk above it.
uint32_t AnyBool(std::mt19937 &rng)
{
    static const uint32_t kBools[] = {0, 1, 0x100, 0xffffff01u, 0xabcd0000u};
    return kBools[rng() % std::size(kBools)];
}

// ---- the tables ----
#define RS_IFACE(var, name, n, slots)                                                                                   \
    inline constexpr auto var##Slots = slots;                                                                           \
    inline constexpr drawfx::Iface var{name, n, var##Slots.data(), false, drawfx::kTestTable}

// cAnimatable's primary (sg/cIAnimatable.h cAnimatableOwnVirtuals): 13-18 as 0x2753d0, 0x275a80 and 0x274520 call them.
RS_IFACE(kPrimary, "cAnimatable", 44, ([] {
             auto r = NoneSlots<44>();
             r[13] = {3, Ret::Int, true, "ReadRequest", "aua"};
             r[14] = {2, Ret::Int, true, "WriteRequest", "aa"};
             r[15] = {3, Ret::Int, true, "ReadLookAtRequest", "aua"};
             r[16] = {2, Ret::Int, true, "WriteLookAtRequest", "aa"};
             r[17] = {2, Ret::Int, true, "ReadListedRequest", "au"};
             r[18] = {2, Ret::Int, true, "WriteListedRequest", "aa"};
             return r;
         }()));
// cIGZIStream (8 GetSint32, 9 GetUint32, 12 GetFloat32, 15 GetGZStr) and cIGZOStream (8 SetSint32, 9 SetUint32,
// 12 SetFloat32, 14 SetRZCharStr, 15 SetGZStr).
RS_IFACE(kIn, "cIGZIStream", 16, ([] {
             auto r = NoneSlots<16>();
             r[8] = {1, Ret::Int, true, "GetSint32", "a"};
             r[9] = {1, Ret::Int, true, "GetUint32", "a"};
             r[12] = {1, Ret::Int, true, "GetFloat32", "a"};
             r[15] = {1, Ret::Int, true, "GetGZStr", "a"};
             return r;
         }()));
RS_IFACE(kOut, "cIGZOStream", 16, ([] {
             auto r = NoneSlots<16>();
             r[8] = {1, Ret::Int, true, "SetSint32", "u"};
             r[9] = {1, Ret::Int, true, "SetUint32", "u"};
             r[12] = {1, Ret::Int, true, "SetFloat32", "f"};
             r[14] = {1, Ret::Int, true, "SetRZCharStr", "s"};
             r[15] = {1, Ret::Int, true, "SetGZStr", "S"};
             return r;
         }()));
RS_IFACE(kChoreo, "cIChoreoRequest", 64, ([] {
             auto r = NoneSlots<64>();
             r[0] = {1, Ret::Int, true, "Read", "a"};
             r[1] = {1, Ret::Int, true, "Write", "a"};
             r[9] = {1, Ret::Int, true, "SetAnimation", "a"};
             r[21] = {2, Ret::Int, true, "SetTransform54", "F7a"};
             r[24] = {1, Ret::Int, true, "SetEventHandler", "a"};
             r[28] = {0, Ret::Int, true, "Node", ""};
             r[29] = {0, Ret::Int, true, "IsCancelled", ""};
             r[34] = {0, Ret::Int, true, "Animation", ""};
             r[51] = {0, Ret::Int, true, "Transform54", ""};
             r[52] = {0, Ret::Int, true, "Object70", ""};
             r[55] = {0, Ret::Int, true, "EventHandler", ""};
             return r;
         }()));
RS_IFACE(kLookAt, "cIChoreoRequestLookAt", 18, ([] {
             auto r = NoneSlots<18>();
             r[5] = {1, Ret::Int, true, "SetLookState", "u"};
             r[6] = {1, Ret::Int, true, "SetWord120", "u"};
             r[8] = {1, Ret::Int, true, "SetFlag125", "b"};
             r[14] = {0, Ret::Int, true, "LookState", ""};
             r[15] = {0, Ret::Int, true, "Word120", ""};
             return r;
         }()));
RS_IFACE(kRequest, "cIAnimRequest", 59, ([] {
             auto r = NoneSlots<59>();
             r[0] = {1, Ret::Int, true, "Read", "a"};
             r[1] = {1, Ret::Int, true, "Write", "a"};
             r[7] = {1, Ret::Int, true, "SetChoreoRequest", "a"};
             r[26] = {2, Ret::Int, true, "SetAnchor", "uu"};
             r[33] = {0, Ret::Int, true, "GetChoreoRequest", ""};
             r[48] = {0, Ret::Int, true, "GetTargetId", ""};
             r[55] = {1, Ret::Int, true, "GetAnchor", "a"};
             return r;
         }()));
RS_IFACE(kOwnerLook, "cIActiveAnimLookAt", 12, ([] {
             auto r = NoneSlots<12>();
             r[3] = {5, Ret::Int, true, "SetTarget", "aF3uuf"};
             r[7] = {0, Ret::Int, true, "LookTime", ""};
             r[8] = {0, Ret::Int, true, "Target", ""};
             r[9] = {0, Ret::Float, true, "Weight", ""};
             r[11] = {0, Ret::Int, true, "Angles", ""};
             return r;
         }()));
RS_IFACE(kQueue, "cIChoreoQueue", 84, ([] {
             auto r = NoneSlots<84>();
             r[10] = {1, Ret::Int, true, "AddRequest", "a"};
             r[67] = {0, Ret::Float, true, "Scale", ""};
             r[71] = {0, Ret::Int, true, "LocalTransform", ""};
             r[72] = {0, Ret::Int, true, "WorldTransform", ""};
             return r;
         }()));
// The animation resource's cIGZUnknown face (cIAnimResource: 17 its name, as 0x275df0 calls it).
RS_IFACE(kResource, "cIAnimResource", 18, ([] {
             auto r = NoneSlots<18>();
             r[0] = {2, Ret::Int, true, "QueryInterface", "ua"};
             r[1] = {0, Ret::Int, true, "AddRef", ""};
             r[2] = {0, Ret::Int, true, "Release", ""};
             r[17] = {0, Ret::Int, true, "Name", ""};
             return r;
         }()));
// The scene graph system (cell 0x10cc458): 26 the animation by name (0x275640), 69 a flag (0x275890).
RS_IFACE(kState, "SgSystem", 70, ([] {
             auto r = NoneSlots<70>();
             r[26] = {3, Ret::Int, true, "FindAnimation", "sau"};
             r[69] = {0, Ret::Int, true, "Flag69", ""};
             return r;
         }()));
// cITSGlobals (26 GetObjectTable) and GscObjectTable (29 FindObject), as 0x275a80 calls them.
RS_IFACE(kApp, "cITSGlobals", 27, ([] {
             auto r = NoneSlots<27>();
             r[26] = {0, Ret::Int, true, "GetObjectTable", ""};
             return r;
         }()));
RS_IFACE(kTable, "GscObjectTable", 30, ([] {
             auto r = NoneSlots<30>();
             r[29] = {1, Ret::Int, true, "FindObject", "u"};
             return r;
         }()));
// The object a request is placed on (cIObject: AddRef, Release, 54 GetWorldTransform through its hidden out).
RS_IFACE(kPlaced, "cIObject", 55, ([] {
             auto r = NoneSlots<55>();
             r[1] = {0, Ret::Int, true, "AddRef", ""};
             r[2] = {0, Ret::Int, true, "Release", ""};
             r[54] = {1, Ret::Int, true, "GetWorldTransform", "a"};
             return r;
         }()));
#undef RS_IFACE

// ---- the world ----
struct Objects {
    VbObj animFace[2];   // cIChoreoRequestAnim faces (words 1 unknown, 2 the choreography request)
    VbObj lookFace[2];   // cIChoreoRequestLookAt faces (the same)
    VbObj choreo[4];     // the choreography requests (word 1 their unknown: QueryInterface)
    VbObj handlers[2];   // event handlers (word 1 their unknown: QueryInterface)
    VbFirst answers[2];  // the queries' answers
    VbObj resources[2];  // animation resources (word 1 their cIAnimResource)
    VbObj entries[2];    // listed requests (cIAnimRequest; word 1 their unknown)
    VbObj queue;         // the custom queue extension (words 1 unknown, 2 queue)
    float placement[4][7], world[7], local[7], worldT[7], angles[3];
};
Objects gO;

struct Fakes {
    Fake in, out, state, app, table, placed, owner, queueOwn, queueBase, queue;
    Fake animOwn[2], animBase[2], lookOwn[2], lookBase[2];
    Fake choreo[4], choreoBase[4];
    Fake handlerOwn[2], handlerBase[2], answerBase[2];
    Fake resourceOwn[2], resource[2];
    Fake entry[2], entryBase[2];
};
Fakes gF;

void InitVb(VbObj &o, Fake *own, void *b1, void *b2)
{
    o.vbptr = o.vbt;
    o.vbt[0] = -4;
    o.vbt[1] = b1 ? int32_t(P(b1) - P(&o.vbptr)) : 0;
    o.vbt[2] = b2 ? int32_t(P(b2) - P(&o.vbptr)) : 0;
    own->Embed(&o);
}
void InitFirst(VbFirst &o, Fake *b1)
{
    o.vbptr = o.vbt;
    o.vbt[0] = 0;
    o.vbt[1] = int32_t(P(b1) - P(&o));
    o.vbt[2] = 0;
}

// ---- draws, set per call ----
struct Draw {
    unsigned made[4];      // per class kind: which object GetClassObject answers next (0 / 1)
    uint32_t findAnim;     // the scene graph system's FindAnimation: bool answer; written when its low byte is set
    uint32_t queueMode;    // FindExtension for the custom queue: 0 found, 1 false (nothing written), 2 false, written
    uint32_t queryMask;    // QueryInterface answers: bit k for the k-th query asked
    uint32_t queryJunk;    // the bool answer's high bits
    unsigned queries;      // queries asked so far
    uint32_t ownerMode;    // ChannelOwnerOf: 0 null, else the owner
    bool chain;            // ReadListedRequest: the real readers under it
    unsigned readerPick[2];// ReadListedRequest's fake readers: 0 null, else 1 + the face
};
Draw gD;

// ---- the tape ----
struct Token {
    uint32_t word;
    std::string text;
};
std::vector<Token> gTape;
size_t gPosition;
void Put(uint32_t word) { gTape.push_back({word, std::string()}); }
const Token *Take()
{
    if (gPosition >= gTape.size()) {
        ++gPosition;
        return nullptr;
    }
    return &gTape[gPosition++];
}
uint32_t GetWord(Fake &, const uint32_t *a)
{
    const Token *t = Take();
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = t ? t->word : 0u; // the narrowing: past the end, 0
    return t != nullptr;
}
// The string's FromChar (slot 4 of the cRZString table it points at).
uint32_t GetText(Fake &, const uint32_t *a)
{
    const Token *t = Take();
    if (t) {
        using FromChar = void(__thiscall *)(void *, const char *);
        void *const s = reinterpret_cast<void *>(uintptr_t(a[0]));
        (*reinterpret_cast<FromChar *const *>(s))[4](s, t->text.c_str());
    }
    return t != nullptr;
}
void Cut(std::mt19937 &rng)
{
    if (rng() % 10 == 0 && !gTape.empty()) gTape.resize(rng() % gTape.size());
}
const char *const kNames[] = {"", "a2o-sit", "walk-loop-long-name-past-sixteen", "x"};
// The reader's part of the tape (0x275640): the animation's name and the handler's kind.
void PutRequest(std::mt19937 &rng)
{
    gTape.push_back({0, kNames[rng() % std::size(kNames)]});
    static const uint32_t kKinds[] = {0, 0, 1, 2, 3, 0xffffffffu};
    Put(kKinds[rng() % std::size(kKinds)]);
}
// The look-at reader's (0x275890): whether it has a handler.
void PutLookAt(std::mt19937 &rng) { Put(rng() % 3 ? uint32_t(rng() % 2) : AnyWord(rng)); }

// ---- handlers ----
// cIGZCOM::GetClassObject(class, iid, out) (the framework's, as GZCOM answers it): the next drawn
// object of the class, counted through its virtual base.
uint32_t GetClassObject(Fake &, const uint32_t *a)
{
    void *object = nullptr;
    Fake *counted = nullptr;
    switch (a[0]) {
    case kChoreoAnimClass: {
        const unsigned k = gD.made[0]++ % 2;
        object = &gO.animFace[k], counted = &gF.animBase[k];
        break;
    }
    case kChoreoLookAtClass: {
        const unsigned k = gD.made[1]++ % 2;
        object = &gO.lookFace[k], counted = &gF.lookBase[k];
        break;
    }
    case kHandlerClass:
    case kCustomHandlerClass: {
        const unsigned k = a[0] == kCustomHandlerClass;
        object = &gO.handlers[k], counted = &gF.handlerBase[k];
        break;
    }
    case kAnimRequestClass: {
        const unsigned k = gD.made[3]++ % 2;
        object = &gO.entries[k], counted = &gF.entryBase[k];
        break;
    }
    default: return 0;
    }
    ++counted->refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = object;
    return 1;
}
// QueryInterface(iid, out) on a handler's or a choreography request's unknown: per the drawn mask, the answer (vbptr at
// +0) written and counted, for the face's own interfaces; a look-at or animation face for a request's.
uint32_t Query(Fake &self, const uint32_t *a)
{
    const unsigned k = gD.queries++;
    const bool yes = (gD.queryMask >> (k % 32)) & 1;
    if (!yes) return gD.queryJunk;
    void *answer = nullptr;
    Fake *counted = nullptr;
    unsigned index = 0;
    for (unsigned i = 0; i < 4; ++i)
        if (&self == &gF.choreoBase[i]) index = i % 2;
    if (a[0] == kIidChoreoLookAt) answer = &gO.lookFace[index], counted = &gF.lookBase[index];
    else if (a[0] == kIidChoreoAnim) answer = &gO.animFace[index], counted = &gF.animBase[index];
    else answer = &gO.answers[k % 2], counted = &gF.answerBase[k % 2];
    ++counted->refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = answer;
    return gD.queryJunk | 1;
}
// The scene graph system's FindAnimation(name, out, 0): the resource written (counted) when the answer says so.
uint32_t FindAnimation(Fake &, const uint32_t *a)
{
    if (gD.findAnim & 0xff) {
        ++gF.resource[gD.findAnim >> 8 & 1].refs;
        *reinterpret_cast<void **>(uintptr_t(a[1])) = &gO.resources[gD.findAnim >> 8 & 1];
    }
    return gD.findAnim;
}
// cIObject::FindExtension(iid, out, start): the custom queue per queueMode; the choreography queue (AnimatedFaceOf's)
// per the fixture's findMode.
uint32_t FindExtension(Fake &self, const uint32_t *a)
{
    if (a[0] == kAnimatedIid) return animfx::FindExtension(self, a);
    if (a[0] != kIidCustomQueue || gD.queueMode == 1) return 0;
    ++gF.queueBase.refs;
    *reinterpret_cast<void **>(uintptr_t(a[1])) = &gO.queue;
    return gD.queueMode == 0;
}
uint32_t WorldTransform(Fake &, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gO.world, sizeof gO.world);
    return a[0];
}
uint32_t RequestPair(Fake &self, const uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = self.value[0];
    return self.ret[55];
}

// The readers under ReadListedRequest: the real bodies (at their RVAs, ours patched on ours' side) or fakes writing a
// drawn face.
using Reader = void(__thiscall *)(void *, void *, uint32_t, void **);
Reader gReadRequest, gReadLookAt;
unsigned gReaderCalls;
uint32_t FakeReader(void **out, bool lookAt)
{
    // Narrowing (beyond what the game reaches): the look-at reader never answers null. The real ReadLookAtRequest
    // 0x275890 reads through *out before returning, so a null never comes back from it, and ReadListedRequest (both
    // sides) reads the look-at state through it once a channel owner is found.
    unsigned pick = gD.readerPick[gReaderCalls++ % 2];
    if (lookAt && !pick) pick = 1;
    if (!pick) return 0;
    VbObj *const face = lookAt ? &gO.lookFace[pick - 1] : &gO.animFace[pick - 1];
    ++(lookAt ? gF.lookBase : gF.animBase)[pick - 1].refs;
    *out = face;
    return 0;
}
uint32_t PrimaryRead(Fake &, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    if (!gD.chain) return FakeReader(out, false);
    gReadRequest(gw.block, reinterpret_cast<void *>(uintptr_t(a[0])), a[1], out);
    return 0;
}
uint32_t PrimaryReadLookAt(Fake &, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[2]));
    if (!gD.chain) return FakeReader(out, true);
    gReadLookAt(gw.block, reinterpret_cast<void *>(uintptr_t(a[0])), a[1], out);
    return 0;
}

// ---- the stand-ins (both sides) ----
uint8_t gObjectAnswer, gScaleAnswer;
uint8_t __fastcall StandObjectWrite(nTSSG::cObjectMembers *self, void *, ifaces::cIGZOStream *stream)
{
    drawfx::Note("cObject WriteToStream", {drawfx::Ptr(self), drawfx::Ptr(stream)});
    return gObjectAnswer;
}
bool StandScale(void *skeleton, float scale, uint32_t skipModel)
{
    drawfx::Note("ScaleSkeleton", {drawfx::Ptr(skeleton), Bits(scale), skipModel});
    return gScaleAnswer & 1;
}
void *StandChannelOwner(void *animated)
{
    drawfx::Note("ChannelOwnerOf", drawfx::Ptr(animated));
    return gD.ownerMode ? &gF.owner : nullptr;
}

struct Stands {
    using ObjectWrite = uint8_t(__fastcall *)(nTSSG::cObjectMembers *, void *, ifaces::cIGZOStream *);
    shape::StandIn framework{0x1ae18du, &GZCOM, &animfx::StandFramework};
    shape::StandIn owner{0xae42c0u, &nGZSceneGraph::ChannelOwnerOf, &StandChannelOwner};
    shape::StandIn scale{0xae3cd0u, &nGZSceneGraph::ScaleSkeleton, &StandScale};
    shape::StandIn objectWrite{0x264930u, static_cast<ObjectWrite>(&nTSSG::cObjectStreamAdapters::WriteToStream), &StandObjectWrite};
};

void FillFloats(std::mt19937 &rng, float *f, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) f[i] = AnyFloat(rng);
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    static constexpr animfx::Thunk kNoThunk[] = {{0, 0}};
    animfx::BuildWorld(seed, cells, kNoThunk, 1, animfx::kAnimFace);
    gw.primary.Reset<kPrimary>(300);
    gw.primary.Embed(gw.block);
    gw.primary.On(13, &PrimaryRead);
    gw.primary.On(15, &PrimaryReadLookAt);
    gw.com.On(3, &GetClassObject);
    gw.object.On(24, &FindExtension);
    gw.state.Reset<kState>(394);
    gw.state.On(26, &FindAnimation);
    gw.foundQueue.Reset<kQueue>(360);
    gw.foundQueue.Embed(&gw.objs.found);

    std::mt19937 rng(seed * 69069u + 5u);
    std::memset(&gO, 0, sizeof gO);
    gF.in.Reset<kIn>(500);
    gF.in.On(8, &GetWord);
    gF.in.On(9, &GetWord);
    gF.in.On(12, &GetWord);
    gF.in.On(15, &GetText);
    gF.out.Reset<kOut>(501);
    gF.state.Reset<kState>(502); // unused: the cell holds gw.state
    gF.app.Reset<kApp>(503);
    gF.table.Reset<kTable>(504);
    gF.app.Returns(26, &gF.table);
    gF.placed.Reset<kPlaced>(505);
    gF.placed.On(54, &WorldTransform);
    gF.owner.Reset<kOwnerLook>(506);
    gF.queueOwn.Reset<animfx::kOpaque>(507);
    gF.queueBase.Reset<animfx::kUnknown>(508);
    gF.queue.Reset<kQueue>(509);
    InitVb(gO.queue, &gF.queueOwn, &gF.queueBase, &gF.queue);
    for (unsigned k = 0; k < 4; ++k) {
        gF.choreo[k].Reset<kChoreo>(510 + k);
        gF.choreoBase[k].Reset<animfx::kUnknown>(514 + k);
        gF.choreoBase[k].On(0, &Query);
        InitVb(gO.choreo[k], &gF.choreo[k], &gF.choreoBase[k], nullptr);
        gF.choreo[k].Returns(51, gO.placement[k]);
        FillFloats(rng, gO.placement[k], 7);
    }
    for (unsigned k = 0; k < 2; ++k) {
        gF.animOwn[k].Reset<animfx::kOpaque>(520 + k);
        gF.animBase[k].Reset<animfx::kUnknown>(522 + k);
        InitVb(gO.animFace[k], &gF.animOwn[k], &gF.animBase[k], &gO.choreo[k]);
        gF.lookOwn[k].Reset<kLookAt>(524 + k);
        gF.lookBase[k].Reset<animfx::kUnknown>(526 + k);
        InitVb(gO.lookFace[k], &gF.lookOwn[k], &gF.lookBase[k], &gO.choreo[2 + k]);
        gF.handlerOwn[k].Reset<animfx::kOpaque>(528 + k);
        gF.handlerBase[k].Reset<animfx::kUnknown>(530 + k);
        gF.handlerBase[k].On(0, &Query);
        InitVb(gO.handlers[k], &gF.handlerOwn[k], &gF.handlerBase[k], nullptr);
        gF.answerBase[k].Reset<animfx::kUnknown>(532 + k);
        InitFirst(gO.answers[k], &gF.answerBase[k]);
        gF.resourceOwn[k].Reset<animfx::kOpaque>(534 + k);
        gF.resource[k].Reset<kResource>(536 + k);
        InitVb(gO.resources[k], &gF.resourceOwn[k], &gF.resource[k], nullptr);
        gF.entry[k].Reset<kRequest>(538 + k);
        gF.entryBase[k].Reset<animfx::kUnknown>(540 + k);
        InitVb(gO.entries[k], &gF.entry[k], &gF.entryBase[k], nullptr);
        gF.entry[k].On(55, &RequestPair);
    }
    FillFloats(rng, gO.world, 7);
    FillFloats(rng, gO.local, 7);
    FillFloats(rng, gO.worldT, 7);
    FillFloats(rng, gO.angles, 3);
    drawfx::AddRange(&gO, sizeof gO, kRangeTag);

    gD = Draw{};
    gTape.clear();
    gPosition = 0;
    gReaderCalls = 0;
    cells.Set(kAppCell, &gF.app);
    cells.Set(kTrackCounter, uint32_t(rng()));
    cells.Set(kReachCounter, uint32_t(rng()));
}

// Draws the queries' and the services' answers.
void DrawAnswers(std::mt19937 &rng)
{
    gD.made[0] = rng() % 2, gD.made[1] = rng() % 2, gD.made[3] = rng() % 2;
    gD.findAnim = rng() % 3 ? (rng() % 2 ? 1u : 0x101u) : AnyBool(rng);
    gD.queryMask = rng() % 4 ? uint32_t(rng()) : (rng() % 2 ? 0u : ~0u);
    gD.queryJunk = rng() % 2 ? 0u : (rng() % 2 ? 0x100u : 0xabcd0000u);
    gD.ownerMode = rng() % 4 != 0;
    gw.state.Returns(69, AnyBool(rng) | (rng() % 2 ? 0x5a00u : 0u));
}

void Finish()
{
    drawfx::Note("tape", uint32_t(gPosition));
    drawfx::Note("counters", {*GameAddress<uint32_t>(kTrackCounter), *GameAddress<uint32_t>(kReachCounter)});
    animfx::NoteState();
}

template <class Fn, class... Args> void CallBody(difftest::Context &ctx, bool original, uint32_t rva, const void *ours,
                                                 Args... args)
{
    std::optional<shape::CodePatch> patch;
    if (!original) patch.emplace(rva, ours);
    ctx.Original<Fn>(rva)(gw.block, args...);
}

void *Ours(auto fn) { return reinterpret_cast<void *>(fn); }

} // namespace

// 0x275640 ReadRequest: the handler's kind 0, 1, 2 and others; the animation found (written) or not, and an answer
// with junk above al; the tape cut short.
DIFF_TEST(SG_AnimatableRequestStream_ReadRequest, 0x275640)
{
    Stands stands;
    using Fn = void(__thiscall *)(void *, void *, uint32_t, void **);
    sgfx::CheckSides(ctx, "ReadRequest", kSeeds, &Build, [&](bool original, std::mt19937 &rng) {
        DrawAnswers(rng);
        PutRequest(rng);
        Cut(rng);
        void *out = nullptr;
        const uint32_t version = AnyWord(rng);
        CallBody<Fn>(ctx, original, 0x275640, Ours(&A::ReadRequest), &gF.in, version, &out);
        drawfx::Note("out", drawfx::Ptr(out));
        Finish();
    });
}

// 0x275890 ReadLookAtRequest: with or without a handler (0, 1, others); the system's flag with junk; the look-at's
// state and word drawn.
DIFF_TEST(SG_AnimatableRequestStream_ReadLookAtRequest, 0x275890)
{
    Stands stands;
    using Fn = void(__thiscall *)(void *, void *, uint32_t, void **);
    sgfx::CheckSides(ctx, "ReadLookAtRequest", kSeeds, &Build, [&](bool original, std::mt19937 &rng) {
        DrawAnswers(rng);
        gD.queueMode = 0; // the narrowing: the original does not test the queue
        for (Fake &f : gF.lookOwn) f.Returns(14, AnyWord(rng)), f.Returns(15, AnyWord(rng));
        PutLookAt(rng);
        Cut(rng);
        void *out = nullptr;
        CallBody<Fn>(ctx, original, 0x275890, Ours(&A::ReadLookAtRequest), &gF.in, AnyWord(rng), &out);
        drawfx::Note("out", drawfx::Ptr(out));
        Finish();
    });
}

// 0x275df0 WriteRequest and 0x275f80 WriteLookAtRequest: the handler present or not, each query answered or not (and
// false with junk above al), the animation's name.
DIFF_TEST(SG_AnimatableRequestStream_WriteRequests, 0x275df0)
{
    Stands stands;
    using Fn = void(__thiscall *)(void *, void *, void *);
    static const char *const kTexts[] = {"", "a2o-sit", "walk"};
    sgfx::CheckSides(ctx, "WriteRequests", kSeeds, &Build, [&](bool original, std::mt19937 &rng) {
        DrawAnswers(rng);
        const unsigned k = rng() % 2;
        Fake &choreo = gF.choreo[k];
        choreo.Returns(34, &gO.resources[rng() % 2]);
        for (Fake &r : gF.resource) r.Returns(17, kTexts[rng() % std::size(kTexts)]);
        choreo.Returns(55, rng() % 4 ? &gO.handlers[rng() % 2] : nullptr);
        if (rng() % 2)
            CallBody<Fn>(ctx, original, 0x275df0, Ours(&A::WriteRequest), &gF.out, &gO.animFace[k]);
        else
            CallBody<Fn>(ctx, original, 0x275f80, Ours(&A::WriteLookAtRequest), &gF.out, &gO.animFace[k]);
        drawfx::Note("queries", gD.queries);
        Finish();
    });
}

// 0x2753d0 ReadListedRequest: the kind 0, 1, 2 and others; the readers real (ReadRequest / ReadLookAtRequest at their
// RVAs) or fakes answering null or a face; the custom queue found, declined, or declined with it written; the channel
// owner or none.
DIFF_TEST(SG_AnimatableRequestStream_ReadListedRequest, 0x2753d0)
{
    Stands stands;
    using Fn = void(__thiscall *)(void *, void *, uint32_t);
    sgfx::CheckSides(ctx, "ReadListedRequest", kSeeds, &Build, [&](bool original, std::mt19937 &rng) {
        DrawAnswers(rng);
        const uint32_t queueMode = rng() % 3;
        gD.chain = rng() % 2;
        gD.readerPick[0] = rng() % 3;
        gD.readerPick[1] = rng() % 3;
        for (Fake &f : gF.lookOwn) f.Returns(14, AnyWord(rng)), f.Returns(15, AnyWord(rng));
        // The readers under the chain: ours patched on ours' side, the original's own on the original's.
        std::optional<shape::CodePatch> reader, lookReader;
        if (!original) {
            reader.emplace(0x275640u, Ours(&A::ReadRequest));
            lookReader.emplace(0x275890u, Ours(&A::ReadLookAtRequest));
        }
        gReadRequest = ctx.Original<Reader>(0x275640);
        gReadLookAt = ctx.Original<Reader>(0x275890);
        const unsigned calls = 1 + rng() % 2;
        for (unsigned c = 0; c < calls; ++c) {
            gTape.clear();
            gPosition = 0;
            static const uint32_t kKinds[] = {0, 1, 1, 2, 2, 2, 3, 0xffffffffu};
            const uint32_t kind = kKinds[rng() % std::size(kKinds)];
            Put(kind);
            // The narrowing of the ReadLookAtRequest test: the real look-at reader (0x275890) uses the custom queue
            // without testing it, so under it the queue is found. ReadListedRequest's own query (it tests the answer)
            // sees all three modes in the other calls.
            gD.queueMode = gD.chain && kind == 2 ? 0 : queueMode;
            if (gD.chain) kind == 1 ? PutRequest(rng) : PutLookAt(rng);
            for (unsigned i = 0; i < 3; ++i) Put(Bits(AnyFloat(rng)));
            Put(AnyWord(rng));
            Put(Bits(AnyFloat(rng)));
            Cut(rng);
            CallBody<Fn>(ctx, original, 0x2753d0, Ours(&A::ReadListedRequest), &gF.in, AnyWord(rng));
            drawfx::Note("tape", uint32_t(gPosition));
        }
        Finish();
    });
}

// 0x275a80 WriteListedRequest: no choreography request, cancelled (and false with junk); placed on an object or not,
// the pair's first word at the boundary (-1, 0, 1, INT_MIN); the look-at query answered or not, the node and its owner,
// the owner's target this look-at or another, the id 0, -1 or another, the state either side of 0x26b1 (and negative),
// the object found or not; else the animation present and its query answered or not.
DIFF_TEST(SG_AnimatableRequestStream_WriteListedRequest, 0x275a80)
{
    Stands stands;
    using Fn = void(__thiscall *)(void *, void *, void *);
    sgfx::CheckSides(ctx, "WriteListedRequest", kSeeds, &Build, [&](bool original, std::mt19937 &rng) {
        DrawAnswers(rng);
        const unsigned e = rng() % 2, k = rng() % 2;
        Fake &entry = gF.entry[e];
        Fake &choreo = gF.choreo[k];
        entry.Returns(33, rng() % 8 ? &gO.choreo[k] : nullptr);
        static const uint32_t kPairs[] = {0xffffffffu, 0, 1, 0x80000000u, 2};
        entry.Returns(55, kPairs[rng() % std::size(kPairs)]);
        entry.value[0] = uint32_t(rng());
        static const uint32_t kIds[] = {0, 0xffffffffu, 1, 0x1234, 0xfffffffeu};
        entry.Returns(48, kIds[rng() % std::size(kIds)]);
        choreo.Returns(29, rng() % 5 ? (rng() % 2 ? 0u : 0x100u) : AnyBool(rng));
        choreo.Returns(52, rng() % 2 ? &gF.placed : nullptr);
        choreo.Returns(28, rng() % 5 ? &gw.node[rng() % 2] : nullptr);
        choreo.Returns(34, rng() % 3 ? &gO.resources[rng() % 2] : nullptr);
        static const uint32_t kStates[] = {0x26b0, 0x26b1, 0x26b2, 0, 0xffffffffu, 0x80000000u};
        for (Fake &f : gF.lookOwn) f.Returns(14, kStates[rng() % std::size(kStates)]);
        gF.owner.Returns(8, rng() % 4 ? &gO.lookFace[rng() % 3 ? k : 1 - k] : nullptr);
        gF.owner.Returns(7, AnyWord(rng));
        gF.owner.ReturnsFloat(9, AnyFloat(rng));
        gF.owner.Returns(11, gO.angles);
        gF.table.Returns(29, rng() % 3 ? &gF.placed : nullptr);
        gw.object.Returns(32, rng() % 2 ? &gF.placed : nullptr);
        CallBody<Fn>(ctx, original, 0x275a80, Ours(&A::WriteListedRequest), &gF.out, &gO.entries[e]);
        drawfx::Note("queries", gD.queries);
        drawfx::Note("pair", {entry.ret[55], entry.value[0]});
        Finish();
    });
}

// 0x274520 WriteToStream: the choreography queue present or not, its scale 1, others, -0, NaN; cObject's part written
// or failed; the members and placement drawn; the list empty or with entries.
DIFF_TEST(SG_AnimatableRequestStream_WriteToStream, 0x274520)
{
    Stands stands;
    using Fn = uint32_t(__thiscall *)(void *, void *);
    sgfx::CheckSides(ctx, "WriteToStream", kSeeds, &Build, [&](bool original, std::mt19937 &rng) {
        DrawAnswers(rng);
        gw.findMode = rng() % 4 ? 0 : 1 + rng() % 2;
        static const float kScales[] = {1.0f, 1.0f, -0.0f, 0.0f, 2.0f, 0.5f, kNaN, 1.0000001f};
        gw.foundQueue.ReturnsFloat(67, kScales[rng() % std::size(kScales)]);
        gw.foundQueue.Returns(71, gO.local);
        gw.foundQueue.Returns(72, gO.worldT);
        gObjectAnswer = rng() % 6 ? uint8_t(1 + rng() % 255) : 0;
        gScaleAnswer = uint8_t(rng());
        for (uint32_t at = 0x144; at < 0x158; at += 4) {
            const uint32_t w = at == 0x14c ? Bits(AnyFloat(rng)) : AnyWord(rng);
            std::memcpy(gw.block + at, &w, 4);
        }
        float placed[7];
        FillFloats(rng, placed, 7);
        std::memcpy(gw.block + 0x17c, placed, sizeof placed);
        gw.listCount = rng() % 4;
        for (unsigned i = 0; i < gw.listCount; ++i) gw.list[i] = &gO.entries[rng() % 2];
        uint32_t answer = 0;
        {
            std::optional<shape::CodePatch> patch;
            if (!original) patch.emplace(0x274520u, Ours(&A::WriteToStream));
            answer = ctx.Original<Fn>(0x274520)(gw.block, &gF.out);
        }
        drawfx::Note("answer", answer & 0xff);
        Finish();
    });
}
