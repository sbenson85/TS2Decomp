// Fixture of nGZSceneDBAnim::cActiveAnimSkeletal's difftests (lane 261121d, row AN-6d; src/sg/cActiveAnimSkeletal.h). It
// builds on tests/anim_active_fixture.h (aafx: the sides, the allocators, the evfx fakes) and adds:
//   - its own fakes, gK (ids 0x600 + i), and shells (gSh: an object whose vtable forwards each slot to one fake, the
//     fake's slot named per shell slot, so slots past the fake's 32 can be logged; its +4, or with `atZero` its +0, a
//     vbptr to its own row gShRow);
//   - the callees stood in on both sides (the image's and ours, tests/code_patch.h): cActiveAnim's constructor and
//     destructor, cChannelData's pool and constructor, the Q / XYZ / F1 type singletons' Instance, cActiveAnim's
//     QueryInterface and FindIKTargetNode. Each logs its call; those that may throw count toward evfx::gThrowAt.
//   - the update's objects (the request, the rig, the queue, the resource, its targets, their channels, the chains and
//     their IK targets) as shells answering from per-fake lists (gList), and the object's primary slot 9 (the per-channel
//     step 0x9f8610) a recorder of its 15 arguments.
// FindIKTargetNode is stood in (not run): it writes the id only on some paths, and the original update then reads an
// uninitialised stack word (an ORIGINAL-BUG in src/sg/cActiveAnimSkeletal.cpp); the stand-in writes the id on its first
// call, so both sides read a defined id. The skeleton builder (bones laid by name over tests/sgfx.h) is left to the step
// (0x9f8610, row AN-6d part b / AN-7), the first code that reads the node and bone it hands on.
#pragma once
#include "anim_active_fixture.h"
#include "code_patch.h"
#include "sg/SGUtilities.h"
#include "sg/cActiveAnimSkeletal.h"
#include "sg/cChannelData.h"
#include "sg/cChannelType.h"

// The base's destructor and QueryInterface as our derived class calls them (directly, not through cActiveAnimAdapters):
// the stand-ins patch these bodies on our side.
#pragma comment(linker, "/alternatename:_SKFX_cActiveAnim_Destructor=??1cActiveAnim@nGZSceneDBAnim@@UAE@XZ")
#pragma comment(linker, "/alternatename:_SKFX_cActiveAnim_QueryInterface=?QueryInterface@cActiveAnim@nGZSceneDBAnim@@UAE_NIPAPAX@Z")
extern "C" const uint8_t SKFX_cActiveAnim_Destructor, SKFX_cActiveAnim_QueryInterface;

namespace skfx {

using namespace aafx;
using nGZSceneDBAnim::cActiveAnimSkeletal;
using nGZSceneDBAnim::cActiveAnimSkeletalAdapters;
using nGZSceneDBAnim::cChannelData;

constexpr uint32_t kVbTable = 0xe64d04;      // the class's vbtable (word 1 0x3c, word 2 0x44, word 3 the part)
constexpr uint32_t kRootId = 0x6e80a11a;     // FindIKTargetNode's root name id
constexpr uint32_t kChannelEvent = 0x7af75043; // a channel's kind (slot 21) that takes the rig's value
constexpr uint32_t kIidSkeletal = 0x5c15462c;

enum : uint32_t { evStep = 0xe5, evStand = 0xea };

// ---- the fakes ----
enum : unsigned {
    kFaceR = 0,   // the real face (where the object's vbtable word 2 leads): 12 the request
    kReq,         // the request: 34 resource, 28 queue, 2 Release
    kReqU,        // the request's cIGZUnknown: 0 QueryInterface (the rig)
    kRig,         // the rig: 5, 7
    kRigU,        // the rig's cIGZUnknown: 2 Release
    kRigFace,     // the rig's word-2 face: 46 (as 14) the flag
    kQueue,       // the queue: 51 (as 19)
    kQueueU,      // the queue's cIGZUnknown: 1, 2, 18 the source
    kSource,      // the queue's source: 0 QueryInterface (the node)
    kNode,        // the node: 2 Release
    kRes,         // the resource: 51 (as 19) count, 20 target
    kTarget0,     // 3 targets: 29, 31, 12, 32 (as 0), 16, 36 (as 4), 20
    kChan0 = kTarget0 + 3, // 6 channels: 15 type, 25 item, 21 kind
    kChain0 = kChan0 + 6,  // 4 chains (also the channels' items): 26, 44 (12), 43 (11), 42 (10), 47 (15), 23, 41 (9)
    kIK0 = kChain0 + 4,    // 4 IK targets: 27, 26, 24, 25
    kF1Face = kIK0 + 4,    // the F1 singleton's cIChannelType face: 0, 4
    kType0,                // 3 other type faces: 0, 4
    kUnk = kType0 + 3,     // the object's cIGZUnknown (QueryInterface's AddRef)
    kDataU0,               // 3 data faces' cIGZUnknowns (1 AddRef, 2 Release)
    kData0 = kDataU0 + 3,  // 3 data faces: 0 SetType
    kTypeFace0 = kData0 + 3, // 2 type faces handed to SetType (logged only as pointers)
    kK = kTypeFace0 + 2
};
constexpr unsigned kTargets = 3, kChans = 6, kChains = 4, kIKs = 4, kDatas = 3;
inline Fake gK[kK];
inline uint32_t gList[kK][32][8]; // a fake's answers by slot and argument (see List1 / List2)

// ---- the shells ----
enum : unsigned {
    sFaceR = 0, sReq, sRig, sRigFace, sQueue, sRes, sTarget0, sChan0 = sTarget0 + kTargets, sChain0 = sChan0 + kChans,
    sIK0 = sChain0 + kChains, sF1Part = sIK0 + kIKs, sPart0, sData0 = sPart0 + 2, kSh = sData0 + kDatas
};
constexpr unsigned kShSlots = 72;
alignas(16) inline uint8_t gShArea[kSh * 16];
inline void *gShVt[kSh][kShSlots];
inline unsigned gShFake[kSh];
inline int32_t gShRow[kSh][4];
inline uint8_t *Sh(unsigned s) { return gShArea + 16 * s; }

inline Fake *KFakeOf(const void *p)
{
    const uintptr_t at = uintptr_t(p) - uintptr_t(gShArea);
    if (at >= sizeof(gShArea) || at % 16) {
        std::fprintf(stderr, "skfx: a call on %p, not a shell\n", p);
        std::abort();
    }
    return &gK[gShFake[at / 16]];
}
template <unsigned T> struct KFwd {
    static uint32_t __fastcall F0(void *s, void *) { return Slot(KFakeOf(s), T); }
    static uint32_t __fastcall F1(void *s, void *, uint32_t a) { return Slot(KFakeOf(s), T, a); }
    static uint32_t __fastcall F2(void *s, void *, uint32_t a, uint32_t b) { return Slot(KFakeOf(s), T, a, b); }
};
#define SKFX_0(S, T) ShellSlot{S, reinterpret_cast<void *>(&KFwd<T>::F0)}
#define SKFX_1(S, T) ShellSlot{S, reinterpret_cast<void *>(&KFwd<T>::F1)}
#define SKFX_2(S, T) ShellSlot{S, reinterpret_cast<void *>(&KFwd<T>::F2)}

// Shell s forwarding to fake f: the slots given, the rest unset (a call there faults).
inline void KShell(unsigned s, unsigned f, std::initializer_list<ShellSlot> slots)
{
    gShFake[s] = f;
    for (unsigned i = 0; i < kShSlots; ++i) gShVt[s][i] = nullptr;
    for (const ShellSlot &x : slots) gShVt[s][x.slot] = x.fn;
    PutP(Sh(s), gShVt[s]);
}
// Shell s's vbptr (at +4, or +0 with `atZero`): word 1 to `one`, word 2 to `two`, measured from the vbptr.
inline void KRow(unsigned s, const void *one, const void *two = nullptr, bool atZero = false)
{
    uint8_t *const vbptr = Sh(s) + (atZero ? 0 : 4);
    gShRow[s][0] = atZero ? 0 : -4;
    gShRow[s][1] = one ? int32_t(P(one) - P(vbptr)) : 0;
    gShRow[s][2] = two ? int32_t(P(two) - P(vbptr)) : 0;
    gShRow[s][3] = 0;
    PutP(vbptr, gShRow[s]);
}

// ---- answers ----
// A fake's list answer: by its first argument (List1), or by both (List2), each kept to 8 entries.
inline uint32_t List1(Fake *self, unsigned slot, const uint32_t *a) { return gList[self - gK][slot][a[0] & 7]; }
inline uint32_t List2(Fake *self, unsigned slot, const uint32_t *a)
{
    return gList[self - gK][slot][(a[0] * 5 + (a[1] >> 3) + a[1]) & 7];
}
// A QueryInterface: word 1 into *ppv (word 2 set), word 0 returned.
inline uint32_t KQuery(Fake *self, unsigned, const uint32_t *a)
{
    if (self->word[2]) Put(Ptr(a[1]), self->word[1]);
    return self->word[0];
}
// The queue's slot 51 (id, &out): the answer from list 19, the out word from list 20 (written when word 0 is set).
inline uint32_t QueueAsk(Fake *self, unsigned, const uint32_t *a)
{
    const unsigned i = unsigned(self - gK);
    if (self->word[0]) Put(Ptr(a[1]), gList[i][20][a[0] & 7]);
    return gList[i][19][a[0] & 7];
}
// A Release that stores word 4 into the object at word 3 (+0x34 or +0x38) when word 3 is set: a release that hands the
// destructor a member again.
inline uint32_t StoringRelease(Fake *self, unsigned, const uint32_t *)
{
    if (self->word[3]) Put(gSelf + self->word[3], self->word[4]);
    self->word[3] = 0;
    return uint32_t(--self->refs);
}

// ---- the stand-ins (both sides) ----
inline void Stand(uint32_t what) { Ev(evStand), Ev(what); }
inline void Counted()
{
    if (++gCalls == gThrowAt) {
        Ev(evThrow);
        throw 7;
    }
}
// cActiveAnim::Construct (0xa288f0) and Destruct (0xa289f0): logged, with the object's vbptr row as they see it; they
// write marker words (the base's vtables and members) so what the class writes after them shows. The words they log
// pass through VtWord: our class's tables (the compiler's) are recorded as the image's of the same face.
inline uint32_t gBaseMark = 0;
inline void BaseMarks(void *self, uint32_t mark)
{
    uint8_t *const obj = static_cast<uint8_t *>(self);
    Put(obj, mark);
    for (uint32_t i = 8; i < 0x34; i += 4) Put(obj + i, mark + i);
    const int32_t *const row = static_cast<const int32_t *>(Ptr(Word(obj + 4)));
    Put(obj + 4 + row[1], mark + 1), Put(obj + 4 + row[2], mark + 2);
}
inline void *__fastcall StandBaseConstruct(void *self, void *, uint32_t flag)
{
    Stand(1), Ev(Rec(P(self))), Ev(flag);
    // what the base sees: the vbptrs and the virtual bases' interface vtables the class stored before it
    for (uint32_t i = 0; i < 0x54; i += 4) Ev(Rec(VtWord(Word(static_cast<uint8_t *>(self) + i))));
    Counted();
    BaseMarks(self, 0xba5e0000);
    return self;
}
inline void __fastcall StandBaseDestruct(void *self, void *)
{
    // the deletes so far: the deleting destructor destructs before it deletes
    Stand(2), Ev(Rec(P(self))), Ev(gDeletes ? uint32_t(gDeletes->Count()) : 0xffffffffu);
    for (uint32_t i = 0; i < 0x40; i += 4) Ev(Rec(VtWord(Word(static_cast<uint8_t *>(self) + i))));
    BaseMarks(self, 0xdead0000);
}
// The pool (0x9e0bb0 PoolAlloc, 0x9e0c30 PoolFree) and cChannelData's constructor (0x9e0a80): blocks in gArea (0x200 +
// 0x40 i), each laid by the constructor with a vbptr whose word 2 leads to data face shell i. (A null block is not
// drawn: both constructors then type a null member, a fault.)
inline unsigned gPoolNext = 0;
inline uint8_t *DataBlock(unsigned i) { return gArea + 0x200 + 0x40 * i; }
inline void *__cdecl StandPoolAlloc(uint32_t size)
{
    Stand(3), Ev(size);
    Counted();
    return DataBlock(gPoolNext++ % kDatas);
}
inline void __cdecl StandPoolFree(void *block) { Stand(4), Ev(Rec(P(block))); }
inline int32_t gDataRow[kDatas][4];
inline void *__fastcall StandDataConstruct(void *self, void *, uint32_t flag)
{
    Stand(5), Ev(Rec(P(self))), Ev(flag);
    Counted();
    uint8_t *const block = static_cast<uint8_t *>(self);
    const unsigned i = unsigned(block - DataBlock(0)) / 0x40;
    gDataRow[i][0] = -4, gDataRow[i][1] = 0, gDataRow[i][2] = int32_t(P(Sh(sData0 + i)) - P(block + 4)), gDataRow[i][3] = 0;
    PutP(block + 4, gDataRow[i]);
    return self;
}
// The type singletons' Instance (Q 0x9dd9a0, XYZ 0x9dd510, F1 0x9dc160): a part shell (its vbptr at +0, word 2 the
// type face), or null (gInstanceNull bit 0 Q, 1 XYZ).
inline uint32_t gInstanceNull = 0;
inline void *__cdecl StandInstanceQ()
{
    Stand(6);
    Counted();
    return gInstanceNull & 1 ? nullptr : Sh(sPart0);
}
inline void *__cdecl StandInstanceXYZ()
{
    Stand(7);
    Counted();
    return gInstanceNull & 2 ? nullptr : Sh(sPart0 + 1);
}
inline void *__cdecl StandInstanceF1()
{
    Stand(8);
    return Sh(sF1Part);
}
// cActiveAnim's QueryInterface (0xa28d90, ret 8): logged; answers gQueryAnswer.
inline uint32_t gQueryAnswer = 0;
inline bool __fastcall StandQuery(void *self, void *, uint32_t riid, void **ppv)
{
    Stand(9), Ev(Rec(P(self))), Ev(riid), Ev(Rec(P(ppv)));
    Counted();
    return gQueryAnswer & 1;
}
// FindIKTargetNode (0xae37c0): node and bone zeroed as the image's are; then by the call's script (gFind[n]: bit 0
// found, bit 1 the id written, bit 2 the id the root's, bit 3 a node, bit 4 a bone). The first call always writes the
// id (see the header).
inline uint32_t gFind[16];
inline unsigned gFindN = 0, gFound = 0, gNotFound = 0;
inline bool gLastFound = false;
inline bool __cdecl StandFind(void *self, void *rig, void *target, uint32_t *id, void **node, void **bone)
{
    Stand(10), Ev(Rec(P(self))), Ev(Rec(P(rig))), Ev(Rec(P(target)));
    Counted();
    *node = nullptr, *bone = nullptr;
    const unsigned n = gFindN++;
    const uint32_t s = gFind[n & 15];
    if (n == 0 || s & 2) *id = s & 4 ? kRootId : 0x1d000000 | n;
    if (s & 8) *node = &gK[kNode];
    if (s & 16) *bone = gArea + 0x3f0;
    Ev(*id);
    ++(s & 1 ? gFound : gNotFound);
    gLastFound = s & 1;
    return s & 1;
}

// The object's primary slot 9 (0x9f8610, __thiscall, 15 arguments): every argument logged (the rig's flag, argument 10,
// and the root flag, argument 14, by their low byte: they are pushed as words whose upper bytes are not set). gStepSeen
// collects the kinds of step for the paths: bit 0 an event channel, 1 a plain one, 2 an IK pair (a second channel), 3 an
// IK rotation, 4 a chain's rotation (no IK channel, IK set), 5 the root id, 6 a not-found target's channel.
inline uint32_t gStepSeen = 0;
inline void __fastcall StepRecorder(void *self, void *, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5,
                                    uint32_t a6, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10, uint32_t a11,
                                    uint32_t a12, uint32_t a13, uint32_t a14, uint32_t a15)
{
    Ev(evStep), Ev(Rec(P(self)));
    for (uint32_t w : {a1, a2, a3, a4, a5, a6, a7, a8, a9}) Ev(Rec(w));
    Ev(a10 & 0xff), Ev(a11), Ev(Rec(a12)), Ev(Rec(a13)), Ev(a14 & 0xff), Ev(a15);
    if (a15) gStepSeen |= 1;
    else if (!a11) gStepSeen |= 2;
    else if (a7) gStepSeen |= 4;
    else if (a12 >> 24 == 0x0a) gStepSeen |= 16; // the queue's answers are drawn 0x0a......
    else gStepSeen |= gLastFound ? 8 : 64;
    if (a14 & 0xff) gStepSeen |= 32;
    Counted();
}
inline void *gPrimary[12]; // the object's primary vtable: slot 9 the recorder

// The stand-ins of one test (constructed before the side runs, removed after).
struct Stands {
    shape::StandIn baseConstruct{0xa288f0, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnim_Constructor), &StandBaseConstruct};
    shape::StandIn baseDestruct{0xa289f0, const_cast<uint8_t *>(&SKFX_cActiveAnim_Destructor), &StandBaseDestruct};
    shape::StandIn poolAlloc{0x9e0bb0, &cChannelData::PoolAlloc, &StandPoolAlloc};
    shape::StandIn poolFree{0x9e0c30, &cChannelData::PoolFree, &StandPoolFree};
    shape::StandIn dataConstruct{0x9e0a80, const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cChannelData_Constructor), &StandDataConstruct};
    shape::StandIn instanceQ{0x9dd9a0, &nGZSceneDBAnim::cChannelTypeQ::Instance, &StandInstanceQ};
    shape::StandIn instanceXYZ{0x9dd510, &nGZSceneDBAnim::cChannelTypeXYZ::Instance, &StandInstanceXYZ};
    shape::StandIn instanceF1{0x9dc160, &nGZSceneDBAnim::cChannelTypeF1::Instance, &StandInstanceF1};
    shape::StandIn query{0xa28d90, const_cast<uint8_t *>(&SKFX_cActiveAnim_QueryInterface), &StandQuery};
    shape::StandIn find{0xae37c0, &nGZSceneGraph::FindIKTargetNode, &StandFind};
};

// ---- the bodies under test ----
struct SkBodies {
    void *construct, *destruct, *deleting, *create, *release, *update, *qi;
};
inline SkBodies gSk[2];
inline void LoadSk(difftest::Context &ctx)
{
    SkBodies &o = gSk[0];
    o.construct = ctx.Original<void *>(0x9f7ab0), o.destruct = ctx.Original<void *>(0x9f7cb0);
    o.deleting = ctx.Original<void *>(0x9f7d90), o.create = ctx.Original<void *>(0x9f7e20);
    o.release = ctx.Original<void *>(0x9f7df0), o.update = ctx.Original<void *>(0x9f7eb0);
    o.qi = ctx.Original<void *>(0x9f8580);
    // Ours: the compiler's constructor (the hook's alias), the class's Create, and the hooks' adapters (the face's and the
    // unknown's bodies take `this` at the face / the unknown, as after the image's vtordisp thunks).
    using A = cActiveAnimSkeletalAdapters;
    SkBodies &u = gSk[1];
    u.construct = const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimSkeletal_Constructor);
    u.destruct = reinterpret_cast<void *>(&A::Destruct), u.deleting = reinterpret_cast<void *>(&A::DeletingDestructor);
    u.create = reinterpret_cast<void *>(&cActiveAnimSkeletal::Create);
    u.release = reinterpret_cast<void *>(&A::Advance), u.update = reinterpret_cast<void *>(&A::Update);
    u.qi = reinterpret_cast<void *>(&A::QueryInterface);
}
inline const SkBodies &Sk() { return gSk[gSide]; }

// ---- the side's start ----
// aafx's start, then this file's fakes, shells and stand-in state. The object's vbptr row is gRow[0] (LayObjectRow).
inline void StartSkeletal(int side)
{
    StartActive(side);
    for (unsigned i = 0; i < kK; ++i) gK[i].Reset(0x600 + i);
    std::memset(gList, 0, sizeof(gList));
    std::memset(gShArea, 0, sizeof(gShArea));
    svcfx::AddRange(gK, sizeof(gK), 0x18000000);
    svcfx::AddRange(gShArea, sizeof(gShArea), 0x19000000);
    svcfx::AddRange(gShVt, sizeof(gShVt), 0x1a000000);
    svcfx::AddRange(gShRow, sizeof(gShRow), 0x1b000000);
    svcfx::AddRange(gPrimary, sizeof(gPrimary), 0x1c000000);
    svcfx::AddRange(gDataRow, sizeof(gDataRow), 0x1d000000);
    gPoolNext = 0, gInstanceNull = 0, gQueryAnswer = 0, gFindN = 0;
    std::memset(gFind, 0, sizeof(gFind));
    gFound = gNotFound = gStepSeen = 0, gLastFound = false;
    for (unsigned i = 0; i < 12; ++i) gPrimary[i] = nullptr;
    gPrimary[9] = reinterpret_cast<void *>(&StepRecorder);

    // the update's objects
    KShell(sFaceR, kFaceR, {SKFX_0(12, 12)});
    gK[kFaceR].Set(12, "", P(Sh(sReq)));
    KShell(sReq, kReq, {SKFX_1(2, 2), SKFX_0(28, 28), SKFX_0(34, 2 + 1)}); // slot 2: the request's Update(now), one word
    KRow(sReq, &gK[kReqU]);
    gK[kReq].Set(28, "", P(Sh(sQueue))), gK[kReq].Set(3, ""), gK[kReq].Set(2, "d"), gK[kReq].noThrow[2] = false;
    gK[kReqU].Set(0, "dp", 0, &KQuery);
    gK[kReqU].word[1] = P(Sh(sRig)), gK[kReqU].word[2] = 1;
    KShell(sRig, kRig, {SKFX_1(5, 5), SKFX_0(7, 7)});
    KRow(sRig, &gK[kRigU], Sh(sRigFace));
    gK[kRig].Set(5, "d"), gK[kRig].Set(7, "");
    KShell(sRigFace, kRigFace, {SKFX_0(46, 14)});
    gK[kRigFace].Set(14, "");
    KShell(sQueue, kQueue, {SKFX_2(51, 19)});
    KRow(sQueue, &gK[kQueueU]);
    gK[kQueue].Set(19, "dp", 0, &QueueAsk), gK[kQueue].word[0] = 1;
    gK[kQueueU].Set(18, "", P(&gK[kSource]));
    gK[kSource].Set(0, "dp", 0, &KQuery);
    gK[kSource].word[1] = P(&gK[kNode]), gK[kSource].word[2] = 1;
    KShell(sRes, kRes, {SKFX_0(51, 19), SKFX_1(20, 20)});
    gK[kRes].Set(19, ""), gK[kRes].Set(20, "d", 0, &List1);
    for (unsigned t = 0; t < kTargets; ++t) {
        KShell(sTarget0 + t, kTarget0 + t,
               {SKFX_0(29, 29), SKFX_0(31, 31), SKFX_1(12, 12), SKFX_1(32, 0), SKFX_2(16, 16), SKFX_0(36, 4),
                SKFX_1(20, 20)});
        Fake &f = gK[kTarget0 + t];
        f.Set(29, ""), f.Set(31, ""), f.Set(12, "d", 0, &List1), f.Set(0, "d", 0, &List1), f.Set(16, "dd", 0, &List2);
        f.Set(4, ""), f.Set(20, "d", 0, &List1);
    }
    for (unsigned c = 0; c < kChans; ++c) {
        KShell(sChan0 + c, kChan0 + c, {SKFX_0(15, 15), SKFX_0(25, 25), SKFX_0(21, 21)});
        Fake &f = gK[kChan0 + c];
        f.Set(15, ""), f.Set(25, ""), f.Set(21, "");
    }
    for (unsigned c = 0; c < kChains; ++c) {
        KShell(sChain0 + c, kChain0 + c,
               {SKFX_0(26, 26), SKFX_0(44, 12), SKFX_0(43, 11), SKFX_0(42, 10), SKFX_0(47, 15), SKFX_1(23, 23),
                SKFX_0(41, 9)});
        Fake &f = gK[kChain0 + c];
        f.Set(26, ""), f.Set(12, ""), f.Set(11, ""), f.Set(10, ""), f.Set(15, ""), f.Set(23, "d", 0, &List1), f.Set(9, "");
    }
    for (unsigned k = 0; k < kIKs; ++k) {
        KShell(sIK0 + k, kIK0 + k, {SKFX_0(27, 27), SKFX_0(26, 26), SKFX_0(24, 24), SKFX_0(25, 25)});
        Fake &f = gK[kIK0 + k];
        f.Set(27, ""), f.Set(26, ""), f.Set(24, ""), f.Set(25, "");
    }
    KShell(sF1Part, kF1Face, {});
    KRow(sF1Part, nullptr, &gK[kF1Face], true);
    for (unsigned f : {unsigned(kF1Face), kType0 + 0u, kType0 + 1u, kType0 + 2u}) gK[f].Set(0, ""), gK[f].Set(4, "");

    // the constructor's objects: the type parts and the data faces
    for (unsigned i = 0; i < 2; ++i) {
        KShell(sPart0 + i, kTypeFace0 + i, {});
        KRow(sPart0 + i, nullptr, &gK[kTypeFace0 + i], true);
    }
    for (unsigned i = 0; i < kDatas; ++i) {
        KShell(sData0 + i, kData0 + i, {SKFX_1(0, 0)});
        KRow(sData0 + i, &gK[kDataU0 + i]);
        gK[kData0 + i].Set(0, "p");
        gK[kDataU0 + i].Set(2, "", 0, &StoringRelease), gK[kDataU0 + i].noThrow[2] = true;
    }
}

// The object's vbptr row (gRow[0], at gSelf + 4): word 1 to the unknown at `unknown`, word 2 to `face`, word 3 to the
// part at `part` (offsets from the object; the face may be a shell, given as a pointer).
inline void LayObjectRow(int32_t unknown, const void *face, int32_t part)
{
    gRow[0][0] = -4;
    gRow[0][1] = unknown - 4;
    gRow[0][2] = int32_t(P(face) - P(gSelf + 4));
    gRow[0][3] = part - 4;
    PutP(gSelf + 4, gRow[0]);
}

// Every fake's count and words, the shells' first words (their vtables may not move), the data blocks.
inline void DumpSkeletal(Blob &b)
{
    for (unsigned i = 0; i < kK; ++i) b.push_back(uint32_t(gK[i].refs));
    for (unsigned s = 0; s < kSh; ++s) b.push_back(Rec(Word(Sh(s)))), b.push_back(Rec(Word(Sh(s) + 4)));
    for (unsigned i = 0; i < kDatas; ++i)
        for (uint32_t w = 0; w < 0x10; w += 4) b.push_back(Rec(Word(DataBlock(i) + w)));
}

} // namespace skfx
