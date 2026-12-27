// Fixture of cActiveAnimSkeletal::Step's difftests (lane 261121i, row AN-6d2 part b; the body 0x9f8610, primary slot 9;
// src/sg/cActiveAnimSkeletalStep*.cpp). It extends tests/anim_active_skel_fx.h (skfx: the sides, the Q type singleton's
// stand-in, the object's vbptr row) with:
//   - its own evfx fakes (gT, ids 0x700 + i) and shells (gB: 0x180-byte objects whose 80-slot vtables forward each slot
//     to a fake's slot, arguments 0 to 3 or a float return; their +4 a vbptr to their own row gBRow where the object
//     has a virtual base). Objects whose vtable is at +0 and whose slots fit a fake are plain fakes.
//   - GZCOM (0x1ae18d) stood in on both sides: the framework fake, whose slot 3 hands out the
//     outlets, ubers and the shared function's instance (never null: the image dereferences them).
//   - a skeleton (LaySkeleton): node fakes with bone ids (a name's NameCrc, or a raw id), found by the queue's slot 50.
//     The step reads only a node's slots 1, 2, 21 (its outlets) and 22 (attach), so the nodes are evfx fakes, not
//     tests/sgfx.h's drawfx nodes (a separate logging world); AN-7 can lay its bones with the same builder.
//   - the order probes: a fake that changes a word during a named call (gMut bits) so a read moved across it shows:
//     bit 0 records sMutFw during the shared function's slot 0 (narrowed: no longer swaps fFw's vtable), bit 1 the nodes'
//     vtables during the outlet face's slot 1, bit 2 the outlet faces' vtables during the rig face's slot 43, bit 3 the
//     object's data members (+0x34, +0x38) during the channel's slot 18. The changed vtables (gAlt) send the slots to
//     other fake slots, so the log shows which table was read.
#pragma once
#include "anim_active_skel_fx.h"
#include "fp_mode_draw.h"
#include "rz/StaticGetters.h"
#include "sg/SGUtilities.h"

#include <cstring>

#include <utility>

namespace stfx {

using namespace skfx;

constexpr uint32_t kIdBaseBone = 0xe6e97a71, kIdBaseBoneQ = 0x6c918d88;
constexpr uint32_t kKindIKTarget = 0xe9c7f1a6, kKindOrient = 0xb73235d7;
constexpr uint32_t kIidShared = 0xac1eb603;
constexpr uint32_t kClsidOutletQ = 0x2bb6bfb3, kClsidOutletXYZ = 0x4bb92ff3;
constexpr uint32_t kClsidUberQ = 0x0bb543a3, kClsidUberXYZ = 0x6bb93007;
constexpr uint32_t kSwitched[] = {0x42cd1793, 0xe446cac7, 0xe087d770, 0xedc4f1a9, 0x1a9f50fd};

enum : uint32_t { evStepStand = 0xe7, evOutWords = 0xe8, evModes = 0xe9 };

// ---- the fakes ----
constexpr unsigned kNodes = 4, kEntries = 4, kOutlets = 3, kUbers = 2, kOlds = 2, kTypes = 3, kOuts = 2;
enum : unsigned {
    fSelfFace = 0, // the object's cIActiveAnim face (vbtable word 2): 7 the uber
    fChan,         // the channel: 0 QueryInterface, 15 type, 18 value at time 0, 19 / 20 name, 21 / 22 id, 27, 28
    fSecond,       // the pair's second channel, the item's channel, the IK target's channel, word 1: counted only
    fChanOf,
    fIkChan,
    fWord1,
    fOut0,                 // the out pointers (the queue's, word 2): 5 axis, 6 index, 7 kind, 8 weight, 9 rest
    fNode0 = fOut0 + kOuts, // the skeleton's nodes: 21 outlets, 22 attach
    fEntry0 = fNode0 + kNodes, // a node's outlet entries: 0 QueryInterface, 20 next
    fFw = fEntry0 + kEntries,  // the framework: 3 create (9 through the changed vtable)
    fQueue,                    // shells' fakes: the queue (25 as 25, 50 as 20, 52 as 21, 73 as 23)
    fRig,                      // the rig (6, 8)
    fRigFace,                  // its word-2 face (43 as 13, 50 as 14)
    fRes,                      // the resource (37 as 17, 46 as 16, 47 as 15)
    fTarget,                   // the target: 16 find, 28
    fOutFace0,                 // the outlets' faces: 1, 4, 5, 7, 11, 13, 18 (11 as 24, 13 as 25 changed)
    fOutletU0 = fOutFace0 + kOutlets, // the outlets' unknowns (word 1): 2
    fOutlet0 = fOutletU0 + kOutlets,  // the outlets (primary): 0 switch on
    fUber0 = fOutlet0 + kOutlets,     // the ubers: 1, 2
    fInst = fUber0 + kUbers,          // the shared function's instance: 0, 1, 6; its unknown
    fInstU,
    fShared, // the shared function face: 0 class id; its unknown
    fSharedU,
    fLink, // an uber's old instance (+0x14): 6; its unknown
    fLinkU,
    fData0,                    // the object's data members (+0x34, +0x38): 6 value (float)
    fType0 = fData0 + 2,       // other channel types: 0, 4
    fOld0 = fType0 + kTypes,   // the ubers' old field values: counted only
    fOrient = fOld0 + kOlds,   // the target's "_orient" channel, its IK target channel: counted only
    fIkTarget,
    kT
};
inline Fake gT[kT];
inline void *gAlt[kT][kFakeSlots]; // the changed vtables (gMut)
inline Fake &T(unsigned i) { return gT[i]; }
inline void *PT(unsigned i) { return &gT[i]; }

// ---- the shells ----
enum : unsigned { bQueue = 0, bRig, bRigFace, bRes, bOutlet0, bUber0 = bOutlet0 + kOutlets, bInst = bUber0 + kUbers,
                  bShared, bLink, kB };
constexpr unsigned kBSize = 0x180, kBSlots = 80;
alignas(16) inline uint8_t gB[kB][kBSize];
inline void *gBVt[kB][kBSlots];
inline uint8_t gBMap[kB][kBSlots];
inline unsigned gBFake[kB];
inline int32_t gBRow[kB][4];
inline uint8_t *B(unsigned b) { return gB[b]; }

inline uint32_t BGo(const void *s, unsigned t, const uint32_t *a, unsigned n)
{
    const uintptr_t at = uintptr_t(s) - uintptr_t(gB);
    if (at >= sizeof(gB) || at % kBSize) {
        std::fprintf(stderr, "stfx: slot %u called on %p, not a shell\n", t, s);
        std::abort();
    }
    const unsigned b = unsigned(at / kBSize);
    return Dispatch(&gT[gBFake[b]], gBMap[b][t], a, n);
}
template <unsigned S> struct BFwd {
    static uint32_t __fastcall F0(void *s, void *) { return BGo(s, S, nullptr, 0); }
    static uint32_t __fastcall F1(void *s, void *, uint32_t a)
    {
        const uint32_t v[] = {a};
        return BGo(s, S, v, 1);
    }
    static uint32_t __fastcall F2(void *s, void *, uint32_t a, uint32_t b)
    {
        const uint32_t v[] = {a, b};
        return BGo(s, S, v, 2);
    }
    static uint32_t __fastcall F3(void *s, void *, uint32_t a, uint32_t b, uint32_t c)
    {
        const uint32_t v[] = {a, b, c};
        return BGo(s, S, v, 3);
    }
    static float __fastcall FF(void *s, void *) { return Float(BGo(s, S, nullptr, 0)); }
    static void __fastcall Bad(void *s, void *)
    {
        std::fprintf(stderr, "stfx: unexpected call of shell %p slot %u\n", s, S);
        std::abort();
    }
};
enum Ar : unsigned { A0, A1, A2, A3, AF };
inline void *gBFn[kBSlots][6];
template <size_t... S> void FillB(std::index_sequence<S...>)
{
    ((gBFn[S][0] = reinterpret_cast<void *>(&BFwd<S>::F0), gBFn[S][1] = reinterpret_cast<void *>(&BFwd<S>::F1),
      gBFn[S][2] = reinterpret_cast<void *>(&BFwd<S>::F2), gBFn[S][3] = reinterpret_cast<void *>(&BFwd<S>::F3),
      gBFn[S][4] = reinterpret_cast<void *>(&BFwd<S>::FF), gBFn[S][5] = reinterpret_cast<void *>(&BFwd<S>::Bad)),
     ...);
}
struct BSlot {
    unsigned slot, fakeSlot;
    Ar ar;
};
// Shell b forwarding to fake `fake`: each slot given to its fake slot, the rest a fault with a message.
inline void BShell(unsigned b, unsigned fake, std::initializer_list<BSlot> slots)
{
    if (!gBFn[0][0]) FillB(std::make_index_sequence<kBSlots>());
    gBFake[b] = fake;
    for (unsigned i = 0; i < kBSlots; ++i) gBVt[b][i] = gBFn[i][5], gBMap[b][i] = 0;
    for (const BSlot &x : slots) gBVt[b][x.slot] = gBFn[x.slot][x.ar], gBMap[b][x.slot] = uint8_t(x.fakeSlot);
    PutP(gB[b], gBVt[b]);
}
// Shell b's vbptr at +4: word 1 to `one`, word 2 to `two` (measured from the vbptr).
inline void BRow(unsigned b, const void *one, const void *two = nullptr)
{
    uint8_t *const vbptr = gB[b] + 4;
    gBRow[b][0] = -4;
    gBRow[b][1] = one ? int32_t(P(one) - P(vbptr)) : 0;
    gBRow[b][2] = two ? int32_t(P(two) - P(vbptr)) : 0;
    gBRow[b][3] = 0;
    PutP(vbptr, gBRow[b]);
}

// ---- the skeleton ----
// The nodes as bones: node i's id (a bone name's NameCrc, or a raw id). The queue's slot 50 answers the first node
// with the asked id (none: null), unless gQueueMiss.
inline uint32_t gBoneId[kNodes];
inline uint32_t BoneId(const char *name) { return nGZSceneGraph::NameCrc(name); }
inline void LaySkeleton(std::initializer_list<uint32_t> ids)
{
    unsigned i = 0;
    for (uint32_t id : ids)
        if (i < kNodes) gBoneId[i++] = id;
    for (; i < kNodes; ++i) gBoneId[i] = 0xb0e00000u | i;
}
inline int BoneOf(uint32_t id)
{
    for (unsigned i = 0; i < kNodes; ++i)
        if (gBoneId[i] == id) return int(i);
    return -1;
}

// ---- the case's answers ----
struct Answers {
    bool queueMiss = false; // the queue's slot 50 answers null
    uint32_t outPtr = 0, outWord = 0; // what slot 50 writes (the out pointer always: the image leaves it uninitialised)
    bool writeOutWord = true;
    uint32_t rig8[4] = {};  // the rig's slot 8, by call
    uint32_t data[2][4] = {}; // the data members' slot 6 answers (float bits)
    uint32_t ikTarget = 0, orient = 0; // the target's slot 16 answers by kind
    uint32_t nextOutlet = 0, nextUber = 0;
    uint32_t mut = 0; // the order probes (see the header)
    const char *name = ""; // the channel's name (slot 19, or written by slot 20)
};
inline Answers gA;
inline uint32_t gRig8N = 0;
inline uint32_t gSeen = 0; // the paths a side reached (bits: see Seen)
enum Seen : uint32_t {
    sQueue52 = 1u << 0, sQueue50 = 1u << 1, sShared = 1u << 2, sInstFail = 1u << 3, sBaseBone = 1u << 4,
    sBlocked = 1u << 5, sNewOutlet = 1u << 6, sSwitched = 1u << 7, sOrient = 1u << 8, sStripped = 1u << 9,
    sRest = 1u << 10, sOutPtr = 1u << 11, sRotQ = 1u << 12, sRotXYZ = 1u << 13, s11 = 1u << 14, s13 = 1u << 15,
    sTwoNodes = 1u << 16, sRigBlock = 1u << 17, sXYZBlock = 1u << 18, sFound = 1u << 19, sEntryAsked = 1u << 20,
    sMutFw = 1u << 21, sMutNode = 1u << 22, sMutFace = 1u << 23, sMutData = 1u << 24, sRig8 = 1u << 25,
    sFace43 = 1u << 26, sAngle = 1u << 27, sSumUnits = 1u << 28,
};
inline unsigned gFace43N = 0;

// rest quaternions (the out pointers' slot 9) and the rig's block (its slot 6)
alignas(16) inline uint32_t gRest[kOuts][4];
alignas(16) inline uint32_t gRigBlock[8];

// ---- handlers ----
inline void SwapVt(unsigned i) { gT[i].vt = gT[i].vt == gT[i].table ? gAlt[i] : gT[i].table; }

// The queue's slot 50 (id, &outPtr, &outWord): what the out word holds as it is called (the out pointer is
// uninitialised in the image: not logged), then both written and the bone answered.
inline uint32_t QueueFind(Fake *, unsigned, const uint32_t *a)
{
    gSeen |= sQueue50;
    Ev(evOutWords), Ev(Word(Ptr(a[2])));
    Put(Ptr(a[1]), gA.outPtr);
    if (gA.writeOutWord) Put(Ptr(a[2]), gA.outWord);
    const int bone = gA.queueMiss ? -1 : BoneOf(a[0]);
    return bone < 0 ? 0 : P(&gT[fNode0 + unsigned(bone)]);
}
inline uint32_t QueueName(Fake *self, unsigned slot, const uint32_t *)
{
    gSeen |= sQueue52;
    return self->ret[slot];
}
// A QueryInterface writing word 1 when its answer's low byte is set (word 2: write anyway): what *ppv held first.
inline uint32_t Query(Fake *self, unsigned, const uint32_t *a)
{
    Ev(evOutWords), Ev(Rec(Word(Ptr(a[1]))));
    if ((self->word[0] & 0xff) || self->word[2]) Put(Ptr(a[1]), self->word[1]);
    return self->word[0];
}
inline uint32_t EntryQuery(Fake *self, unsigned slot, const uint32_t *a)
{
    gSeen |= sEntryAsked;
    return Query(self, slot, a);
}
// The channel's slot 20: the name written through the string's own slot 4 (FromChar).
inline uint32_t ChanName(Fake *, unsigned, const uint32_t *a)
{
    Slot<uint32_t>(Ptr(a[0]), 4, gA.name);
    return 0;
}
inline uint32_t ChanText(Fake *, unsigned, const uint32_t *) { return P(gA.name); }
// The channel's slot 18 (time, &zero, data): what the value vector holds; then (bit 3) the data members swapped.
inline uint32_t ChanValue(Fake *self, unsigned slot, const uint32_t *a)
{
    const uint8_t *const v = static_cast<const uint8_t *>(Ptr(a[1]));
    Ev(Word(v)), Ev(Word(v + 4)), Ev(Word(v + 8));
    // the rig's angle applied (an axis below 3 on an uber, a sum not zero): the sum's rounding shows in the rotation
    // (summed on the x87, in its modes, as the step sums them); sSumUnits: SSE's sum in MXCSR's modes differs
    float x = Float(gT[fRes].ret[17]), y = Float(gT[fRigFace].ret[14]), sum;
    // Test-only x87 reference calculation (not original code) to detect rounding differences vs SSE.
    __asm {
        fld x
        fadd y
        fstp sum
    }
    const float sse = x + y;
    for (unsigned i = 0; i < kUbers; ++i)
        if (Word(B(bUber0 + i) + 0x24) < 3 && sum != 0.0f) {
            gSeen |= sAngle;
            if (Bits(sse) != Bits(sum)) gSeen |= sSumUnits;
        }
    if (gA.mut & 8) {
        gSeen |= sMutData;
        const uint32_t q = Word(gObj + 0x34);
        Put(gObj + 0x34, Word(gObj + 0x38)), Put(gObj + 0x38, q);
    }
    return self->ret[slot];
}
// The framework's slot 3 (clsid, iid, &out): what *out held, then an outlet, an uber or the instance by class id.
inline uint32_t FwCreate(Fake *, unsigned, const uint32_t *a)
{
    Ev(evOutWords), Ev(Rec(Word(Ptr(a[2]))));
    void *made;
    if (a[0] == kClsidOutletQ || a[0] == kClsidOutletXYZ) {
        gSeen |= sNewOutlet;
        made = B(bOutlet0 + gA.nextOutlet++ % kOutlets);
    } else if (a[0] == kClsidUberQ || a[0] == kClsidUberXYZ) {
        made = B(bUber0 + gA.nextUber++ % kUbers);
    } else {
        gSeen |= sShared;
        made = B(bInst);
    }
    PutP(Ptr(a[2]), made);
    return 0;
}
// The shared function's class id (its slot 0). Narrowed (docs/verification.md): in the original (0x9f8610),
// cISharedChannelFunction::FunctionId() (0x2bd090 / 0x9e6df0) is a pure getter returning a constant or field and never
// mutates cIGZCOM's vtable, so caching slot 3 across FunctionId() is an unobservable compiler artifact.
inline uint32_t SharedClass(Fake *self, unsigned slot, const uint32_t *)
{
    if (gA.mut & 1) gSeen |= sMutFw;
    return self->ret[slot];
}
inline uint32_t InstAttach(Fake *self, unsigned slot, const uint32_t *)
{
    if (!(self->ret[slot] & 0xff)) gSeen |= sInstFail;
    return self->ret[slot];
}
// The outlet face's slot 1: bit 1 changes the nodes' vtables meanwhile.
inline uint32_t FaceOne(Fake *self, unsigned slot, const uint32_t *)
{
    if (gA.mut & 2) {
        gSeen |= sMutNode;
        for (unsigned i = 0; i < kNodes; ++i) SwapVt(fNode0 + i);
    }
    return self->ret[slot];
}
// The rig face's slot 43: bit 2 changes the outlet faces' vtables meanwhile.
inline uint32_t RigFace43(Fake *self, unsigned slot, const uint32_t *)
{
    if (++gFace43N == 2) gSeen |= sTwoNodes;
    gSeen |= sFace43;
    if (gA.mut & 4) {
        gSeen |= sMutFace;
        for (unsigned i = 0; i < kOutlets; ++i) SwapVt(fOutFace0 + i);
    }
    return self->ret[slot];
}
inline uint32_t FaceQueue(Fake *self, unsigned slot, const uint32_t *)
{
    if (self->ret[slot] == P(B(bQueue))) gSeen |= sFound;
    return self->ret[slot];
}
inline uint32_t Rig8(Fake *, unsigned, const uint32_t *)
{
    gSeen |= sRig8;
    return gA.rig8[gRig8N++ & 3];
}
inline uint32_t RigBlock(Fake *, unsigned, const uint32_t *)
{
    gSeen |= sRigBlock;
    return P(gRigBlock);
}
inline uint32_t TargetFind(Fake *, unsigned, const uint32_t *a)
{
    if (a[1] == kKindIKTarget) gSeen |= sBaseBone;
    else gSeen |= sStripped;
    return a[1] == kKindIKTarget ? gA.ikTarget : gA.orient;
}
inline uint32_t TargetKind(Fake *self, unsigned slot, const uint32_t *)
{
    if (self->ret[slot] == 5) gSeen |= sBlocked;
    return self->ret[slot];
}
inline uint32_t Seeing(Fake *self, unsigned slot, const uint32_t *)
{
    static constexpr struct {
        unsigned fake, slot;
        uint32_t bit;
    } kBits[] = {{fRes, 16, sXYZBlock}, {fOutlet0, 0, sSwitched}, {fOutlet0 + 1, 0, sSwitched},
                 {fOutlet0 + 2, 0, sSwitched}, {fOut0, 9, sRest}, {fOut0 + 1, 9, sRest}, {fOut0, 6, sOutPtr},
                 {fOut0 + 1, 6, sOutPtr}};
    for (const auto &k : kBits)
        if (self == &gT[k.fake] && slot == k.slot) gSeen |= k.bit;
    for (unsigned i = 0; i < kOutlets; ++i)
        if (self == &gT[fOutFace0 + i]) {
            if (slot == 5) gSeen |= sOrient;
            if (slot == 11 || slot == 24) gSeen |= s11;
            if (slot == 13 || slot == 25) gSeen |= s13;
        }
    return self->ret[slot];
}
// The data members' slot 6 (index): a float by index.
inline uint32_t DataAt(Fake *self, unsigned, const uint32_t *a)
{
    const unsigned d = self == &gT[fData0] ? 0 : 1;
    gSeen |= d == 0 ? sRotQ : sRotXYZ;
    return gA.data[d][a[0] & 3];
}
inline float __fastcall DataSlot(Fake *s, void *, uint32_t i)
{
    const uint32_t v[] = {i};
    return Float(Dispatch(s, 6, v, 1));
}
// a float slot of no arguments through a handler (Fake::SetFloat's has none)
inline float __fastcall FloatSeen(Fake *s, void *)
{
    return Float(Dispatch(s, 8, nullptr, 0));
}

// GZCOM (0x1ae18d): logged, counted toward the throws; the framework fake.
inline void *__cdecl StandFramework()
{
    Ev(evStepStand), Ev(1);
    Counted();
    return &gT[fFw];
}
struct StepStands {
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
};

// ---- the side's start ----
inline void StartStep(int side)
{
    StartSkeletal(side);
    for (unsigned i = 0; i < kT; ++i) gT[i].Reset(0x700 + i);
    std::memset(gB, 0, sizeof(gB));
    svcfx::AddRange(gT, sizeof(gT), 0x2a000000);
    svcfx::AddRange(gB, sizeof(gB), 0x2b000000);
    svcfx::AddRange(gBVt, sizeof(gBVt), 0x2c000000);
    svcfx::AddRange(gBRow, sizeof(gBRow), 0x2d000000);
    svcfx::AddRange(gAlt, sizeof(gAlt), 0x2e000000);
    svcfx::AddRange(gRest, sizeof(gRest), 0x2f000000);
    svcfx::AddRange(gRigBlock, sizeof(gRigBlock), 0x30000000);
    gA = Answers{};
    gRig8N = 0, gSeen = 0, gFace43N = 0;

    // the Q type's face (skfx's part shell 0 leads to it): its identity words
    gK[kTypeFace0].Set(0, "", 0x51), gK[kTypeFace0].Set(4, "", 0x54);
    for (unsigned i = 0; i < kTypes; ++i) T(fType0 + i).Set(0, ""), T(fType0 + i).Set(4, "");

    T(fSelfFace).Set(7, "p");
    Fake &c = T(fChan);
    c.Set(0, "dp", 0, &Query), c.Set(15, ""), c.Set(18, "dpp", 0, &ChanValue), c.Set(19, "", 0, &ChanText);
    c.Set(20, "p", 0, &ChanName), c.Set(21, ""), c.Set(22, ""), c.Set(27, ""), c.Set(28, "");
    for (unsigned i = 0; i < kOuts; ++i) {
        Fake &o = T(fOut0 + i);
        o.Set(5, "", 0, &Seeing), o.Set(6, "", 0, &Seeing), o.Set(7, ""), o.Set(9, "", P(gRest[i]), &Seeing);
        o.Set(8, "", 0, nullptr), o.table[8] = reinterpret_cast<void *>(&FloatSeen);
    }
    for (unsigned i = 0; i < kNodes; ++i) T(fNode0 + i).Set(21, ""), T(fNode0 + i).Set(22, "d");
    for (unsigned i = 0; i < kEntries; ++i) T(fEntry0 + i).Set(0, "dp", 0, &EntryQuery), T(fEntry0 + i).Set(20, "");
    T(fFw).Set(3, "ddp", 0, &FwCreate);
    T(fTarget).Set(16, "dd", 0, &TargetFind), T(fTarget).Set(28, "", 0, &TargetKind);
    for (unsigned i = 0; i < kOutlets; ++i) {
        Fake &f = T(fOutFace0 + i);
        f.Set(1, "", 0, &FaceOne), f.Set(4, "pp"), f.Set(5, "d", 0, &Seeing), f.Set(7, "d"),
            f.Set(11, "pdd", 0, &Seeing), f.Set(13, "pd", 0, &Seeing), f.Set(18, "", 0, &FaceQueue);
        f.noThrow[1] = false;
        T(fOutlet0 + i).Set(0, "d", 0, &Seeing);
    }
    T(fInst).Set(0, "pp", 0, &InstAttach), T(fInst).Set(1, ""), T(fInst).Set(6, "p");
    T(fInst).noThrow[1] = false;
    T(fShared).Set(0, "", 0, &SharedClass);
    T(fLink).Set(6, "d");
    for (unsigned i = 0; i < 2; ++i) {
        T(fData0 + i).Set(6, "d", 0, &DataAt);
        T(fData0 + i).table[6] = reinterpret_cast<void *>(&DataSlot);
    }
    // the shells
    T(fQueue).Set(25, "p"), T(fQueue).Set(20, "dpp", 0, &QueueFind), T(fQueue).Set(21, "d", 0, &QueueName);
    T(fQueue).Set(23, "");
    BShell(bQueue, fQueue, {{25, 25, A1}, {50, 20, A3}, {52, 21, A1}, {73, 23, A0}});
    T(fRig).Set(6, "d", 0, &RigBlock), T(fRig).Set(8, "", 0, &Rig8);
    BShell(bRig, fRig, {{6, 6, A1}, {8, 8, A0}});
    BRow(bRig, nullptr, B(bRigFace));
    T(fRigFace).Set(13, "", 0, &RigFace43), T(fRigFace).Set(14, "");
    BShell(bRigFace, fRigFace, {{43, 13, A0}, {50, 14, AF}});
    T(fRes).Set(15, ""), T(fRes).Set(16, "", 0, &Seeing), T(fRes).Set(17, "");
    BShell(bRes, fRes, {{37, 17, AF}, {46, 16, AF}, {47, 15, AF}});
    for (unsigned i = 0; i < kOutlets; ++i) {
        BShell(bOutlet0 + i, fOutlet0 + i, {{0, 0, A1}});
        BRow(bOutlet0 + i, PT(fOutletU0 + i), PT(fOutFace0 + i));
    }
    for (unsigned i = 0; i < kUbers; ++i) BShell(bUber0 + i, fUber0 + i, {{1, 1, A0}, {2, 2, A0}});
    BShell(bInst, fInst, {{0, 0, A2}, {1, 1, A0}, {6, 6, A1}});
    BRow(bInst, PT(fInstU));
    BShell(bShared, fShared, {{0, 0, A0}});
    BRow(bShared, PT(fSharedU));
    BShell(bLink, fLink, {{6, 6, A1}});
    BRow(bLink, PT(fLinkU));
}

// The changed vtables (gMut): copies of the tables as laid, with the probed slots sent elsewhere. Call after the case's
// fakes are set.
inline void LayAlt()
{
    for (unsigned i = 0; i < kT; ++i) std::memcpy(gAlt[i], gT[i].table, sizeof(gAlt[i]));
    using evfx::detail::gGen;
    Fake &fw = T(fFw);
    fw.Set(9, "ddp", 0, &FwCreate), gAlt[fFw][3] = gGen[9][3], fw.table[9] = gGen[9][5];
    for (unsigned i = 0; i < kNodes; ++i) {
        Fake &n = T(fNode0 + i);
        n.Set(23, "d", n.ret[22]), gAlt[fNode0 + i][22] = gGen[23][1], n.table[23] = gGen[23][5];
    }
    for (unsigned i = 0; i < kOutlets; ++i) {
        Fake &f = T(fOutFace0 + i);
        f.Set(24, "pdd", 0, &Seeing), gAlt[fOutFace0 + i][11] = gGen[24][3], f.table[24] = gGen[24][5];
        f.Set(25, "pd", 0, &Seeing), gAlt[fOutFace0 + i][13] = gGen[25][2], f.table[25] = gGen[25][5];
    }
}

// ---- the call ----
struct StepArgs {
    uint32_t w[15];
};
// The body per side: the hook's entry (the image's 0x9f8610, our adapter), or, with gStepViaTable, primary slot 9 of the
// class's vtable (the image's 0xe64c7c, ours the compiler's): the route Update's calls take.
inline void *gStep[2], *gStepSlot[2];
inline bool gStepViaTable = false;
inline void LoadStep(difftest::Context &ctx)
{
    LoadSk(ctx);
    gStep[0] = ctx.Original<void *>(0x9f8610);
    gStep[1] = reinterpret_cast<void *>(&nGZSceneDBAnim::cActiveAnimSkeletalAdapters::Step);
    gStepSlot[0] = GameAddress<void *const>(0xe64c7c)[9];
    gStepSlot[1] = reinterpret_cast<void *const *>(&VTF_SkelVt)[9];
}
inline void CallStep(const StepArgs &a)
{
    using Fn = void(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                  uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
    void *const body = gStepViaTable ? gStepSlot[gSide] : gStep[gSide];
    reinterpret_cast<Fn>(body)(gObj, nullptr, a.w[0], a.w[1], a.w[2], a.w[3], a.w[4], a.w[5], a.w[6], a.w[7], a.w[8],
                               a.w[9], a.w[10], a.w[11], a.w[12], a.w[13], a.w[14]);
}

// ---- dumps ----
inline void DumpStep(Blob &b)
{
    for (uint32_t i = 0; i < 0x80; i += 4) b.push_back(Rec(Word(gObj + i)));
    for (unsigned s = 0; s < kB; ++s)
        for (uint32_t i = 0; i < kBSize; i += 4) b.push_back(Rec(Word(gB[s] + i)));
    for (unsigned i = 0; i < kT; ++i) b.push_back(uint32_t(gT[i].refs)), b.push_back(Rec(P(gT[i].vt)));
    b.push_back(uint32_t(gK[kTypeFace0].refs));
}
inline void PushModes(Blob &b)
{
    unsigned x87 = 0;
    __control87_2(0, 0, &x87, nullptr);
    b.push_back(evModes), b.push_back(uint32_t(x87)), b.push_back(uint32_t(_mm_getcsr() & ~0x3fu));
}

} // namespace stfx
