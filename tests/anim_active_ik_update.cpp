// Differential tests for cActiveAnimIK's updates (src/sg/cActiveAnimIKUpdate.cpp, lane 261123s): UpdateWithoutOwner
// (primary slot 12, 0xa012f0). Fixture: tests/anim_ik_strategy_fx.h (anfx sides) with this file's own fakes; the
// framework getter (0x1ae18d and our GZCOM) stood in on both sides.
//
// The object is gBuf with a vbtable whose word 2 leads to kFace (the cIActiveAnim face) and word 4 to kIkFace (the
// cIActiveAnimIK face); word 1 is unused here. The owner list (+0xc) is kList, the chain (+0x3c) kChain, the joints
// (+0x4c root, +0x50 end) the old joints (a node fake or null). cActiveAnim::FindOwnerIndexFrom (0xa28cd0, verified)
// runs as it is on each side. The fakes, each from the real object it stands for:
//   kFace       cActiveAnim's cIActiveAnim face: slot 13 OwnerList answers kList (cActiveAnim::OwnerList, +0xc); slot 8
//               InsertChannelFront (the channel) logged.
//   kIkFace     the object's cIActiveAnimIK face: slot 8 Chain answers kChain (cActiveAnimIK::Chain, +0x3c).
//   kChain      cIKChain's face (src/sg/cIKChain.h): 26 GetName (unused), 37 GetName3Crc the root's CRC, 38 GetName5Crc the
//               end's; 45 GetRef the strategy.
//   kStrategy   the chain's strategy (cIIKStrategy): slot 2 SetupJoints(ik) logged.
//   kList       the animation list (as tests/anim_ik_strategy_fx.h's): 10 the skeleton, 14 the count, 5 element i
//               (gElems: kElem or kFace, which FindOwnerIndexFrom skips).
//   kElem       an owner animation (cActiveAnim's primary view): 18 HeldAnims answers gHeld ({begin, end} into gHeldArr,
//               cActiveAnim::HeldAnims); its vbptr (+4) word 1 leads to kElemUnk.
//   kElemUnk    its cIGZUnknown: QueryInterface (look-at iid, out) answers a draw, writing the look-at block gLookAt (whose
//               vbptr at +0 leads, word 1, to kLookAtUnk: counted) or nothing.
//   kSkeleton   the skeleton (the list's slot 10, cIChoreoHandler::Owner: a cIChoreoQueue): 52 the joint node of a CRC (gNodeOf), 25 / 28
//               an outlet logged; its vbptr (+4) word 1 leads to kSkelExt (its extension, cExtension::GetOwner slot 18).
//   kSkelExt    slot 18 answers kSkelOwner.
//   kSkelOwner  the extension's owner: QueryInterface (joint-node iid, out) answers a draw, writing itself (counted) or not.
//   kFramework  the framework (cIGZCOM): slot 3 GetClassObject(clsid, iid, out) writes the next outlet (A or B, counted on
//               kOutletUnk) for the outlet's class, the next gUber block for the channel's (never null: the image
//               dereferences both).
//   kNode0..4   the joints' nodes (cICompositionTreeNode): QueryInterface writes the node itself (counted) or nothing,
//               26 GetTag, 21 GetFirstExtension, 22 AddExtension logged, 34 GetParent (the path from end to root).
//   kExt0/1     the nodes' extensions (cIExtension): QueryInterface (outlet iid, out) writes outlet A or B (counted on
//               kOutletUnk) or nothing; 20 GetNext (kExt0 to kExt1 or null; kExt1 null: no cycles).
//   kOutletA/B  the outlets (cIChannelUberOutletQ): primary slot 0 (switch on) logged; their vbptr (+4) words 1 and 2 lead
//               to kOutletUnk and their faces.
//   kOutletAFace/BFace  the outlets' cIChannelUberOutlet faces: 18 GetTag (the skeleton or another word), 4 SetNodeDepth,
//               1 GetExtension (an extension: the face itself), 11 AddChannel, 13 AddAdditiveChannel, all logged.
//   kOutletUnk  the outlets' shared cIGZUnknown (counted).
// The channels (cChannelUberQ) are raw gUber blocks: +0 a table whose slots log (Release is 2), +0x10 the mode, +0x150
// the counted node (an old node fake or null).
#include "anim_ik_strategy_fx.h"
#include "rz/StaticGetters.h"
#include "sg/cActiveAnimIK.h"
#include "vtable_faces.h"

#include <algorithm>
#include <cstring>

#define AIKU_TABLES(X) X(AikuVt, "??_7cActiveAnimIK@nGZSceneDBAnim@@6BcActiveAnimSkeletal@1@@", 0xe65094)
VTFACES_TABLES(AIKU_TABLES);

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned {
    kFace = 0, kIkFace = 1, kChain = 2, kStrategy = 3, kList = 4, kSkeleton = 5, kSkelExt = 6, kSkelOwner = 7, kElem = 8,
    kElemUnk = 9, kLookAtUnk = 10, kFramework = 11, kNode0 = 12, kExt0 = 17, kExt1 = 18, kOutletA = 19, kOutletAFace = 20,
    kOutletB = 21, kOutletBFace = 22, kOutletUnk = 23,
};
constexpr unsigned kNodes = 5, kUbers = 6;
static_assert(kOutletUnk + 1 == svcfx::kFakes);

constexpr uint32_t kBufTag = 0x0c000000, kUberTag = 0x0f000000, kLookAtTag = 0x0b000000;
constexpr uint32_t evPrimary = 0xe1, evUber = 0xe2, evFramework = 0xe3;
constexpr uint32_t kIidJointNode = 0xe51c10f5, kIidOutletQ = 0xebb6bf80, kClsidOutletQ = 0x2bb6bfb3;
constexpr uint32_t kClsidUberQ = 0x0bb543a3, kIidLookAt = 0x2fa18730;
constexpr uint32_t kSwitchedJoint = 0x42cd1793, kAdditiveJoint = 0xe446cac7;

alignas(16) uint8_t gBuf[0x100];
alignas(16) uint8_t gUber[kUbers][0x160];
alignas(16) uint32_t gLookAt[4];

bool gOwnTables;
void *Ours(void *adapter, uint32_t tableRva, unsigned slot)
{
    if (!gOwnTables) return adapter;
    if (tableRva != 0xe65094) std::abort(); // a test bug
    return static_cast<void *const *>(static_cast<const void *>(&VTF_AikuVt))[slot];
}
template <class T> void *Code(T fn) { return reinterpret_cast<void *>(fn); }

void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i < bytes; i += 4) Put(p + i, rng());
}

// ---- a scene, drawn once per seed and laid on each side ----
struct NodeDraw {
    bool answer, write;  // QueryInterface's answer and whether it writes the node
    uint32_t tag;        // GetTag (zero: the joint skipped)
    int firstExt;        // -1 none, 0 kExt0, 1 kExt1
};
struct ExtDraw {
    bool answer;
    int writes; // -1 nothing, 0 outlet A, 1 outlet B
};
struct Scene {
    uint32_t fill;
    bool ownerAnswer, ownerWrite;
    uint32_t rootCrc, endCrc;
    bool noRoot, noEnd;
    unsigned length;           // the joints from end to root
    unsigned path[kNodes];     // node indices, end first
    NodeDraw node[kNodes];
    ExtDraw ext[2];
    bool ext0Next;             // kExt0's GetNext is kExt1
    bool outletTagSkeleton[2]; // each outlet face's GetTag answers the skeleton
    uint32_t otherTag[2];
    uint32_t outletPicks;      // bit k: the k-th outlet the framework hands out is B
    int oldRoot, oldEnd;       // -1 null, else a node index
    int uberOld[kUbers];       // the channel's old node: -1 null, else a node index
    unsigned count;            // the list's count
    bool elemIsFace[3];
    unsigned held;             // the element's held animations
    bool heldIsFace[3];
    bool lookAtAnswer, lookAtWrite;
};

Scene DrawScene(std::mt19937 &rng)
{
    Scene s{};
    s.fill = rng();
    // A QueryInterface that answers writes its out pointer (cIGZUnknown's contract); a failing one may still write.
    s.ownerAnswer = rng() % 12 != 0, s.ownerWrite = s.ownerAnswer || rng() % 2 == 0;
    const unsigned crcPick = rng() % 4;
    s.rootCrc = crcPick == 0 ? kSwitchedJoint : crcPick == 1 ? kAdditiveJoint : rng();
    do s.endCrc = rng();
    while (s.endCrc == s.rootCrc);
    s.noRoot = rng() % 12 == 0, s.noEnd = rng() % 12 == 0;
    s.length = 1 + rng() % kNodes;
    unsigned order[kNodes] = {0, 1, 2, 3, 4};
    std::shuffle(std::begin(order), std::end(order), rng);
    std::copy(std::begin(order), std::end(order), s.path);
    for (NodeDraw &n : s.node) {
        n.answer = rng() % 6 != 0;
        n.write = n.answer || rng() % 3 == 0;
        n.tag = rng() % 6 == 0 ? 0 : rng() | 1;
        n.firstExt = int(rng() % 3) - 1;
    }
    // The root (the walk's last) answers with itself and a tag: the walk ends only there.
    NodeDraw &root = s.node[s.path[s.length - 1]];
    root.answer = root.write = true;
    if (!root.tag) root.tag = 1 + rng() % 0xffff;
    for (ExtDraw &e : s.ext) {
        e.answer = rng() % 4 != 0;
        e.writes = !e.answer && rng() % 5 == 0 ? -1 : int(rng() % 2);
    }
    s.ext0Next = rng() % 2;
    for (int i = 0; i < 2; ++i) s.outletTagSkeleton[i] = rng() % 3 != 0, s.otherTag[i] = rng();
    s.outletPicks = rng();
    s.oldRoot = int(rng() % (kNodes + 1)) - 1, s.oldEnd = int(rng() % (kNodes + 1)) - 1;
    for (int &u : s.uberOld) u = int(rng() % (kNodes + 1)) - 1;
    s.count = rng() % 4;
    for (bool &f : s.elemIsFace) f = rng() % 3 == 0;
    s.held = rng() % 4;
    for (bool &f : s.heldIsFace) f = rng() % 2;
    s.lookAtAnswer = rng() % 2, s.lookAtWrite = rng() % 4 != 0;
    return s;
}

const Scene *gScene;

// ---- what each side saw (the paths, from the original side's handlers) ----
enum Seen : unsigned {
    kSeenOwnerFails, kSeenNoRoot, kSeenNoEnd, kSeenMade, kSeenFound, kSeenKept, kSeenSwitched, kSeenAdditive,
    kSeenFollows, kSeenNotFollows, kSeenLookAtAsked, kSeenSeveral, kSeenTagZero, kSeenNodeFails, kSeenCount
};
uint32_t gSeen;
bool gMadeHere, gFoundHere, gFollowedHere;
unsigned gUbersOut, gOutletsOut;
void See(Seen s) { gSeen |= 1u << s; }

// ---- the handlers ----
void *gUberVt[4];
template <unsigned S> void __fastcall UberSlot(void *self, void *) { Ev(evUber), Ev(S), Ev(Norm(P(self))); }
void *gPrimary[20];
template <unsigned S> void __fastcall RecordPrimary(void *self, void *) { Ev(evPrimary), Ev(S), Ev(Norm(P(self))); }
template <size_t... S> void FillPrimary(std::index_sequence<S...>) { ((gPrimary[S] = Code(&RecordPrimary<unsigned(S)>)), ...); }

void *NodePtr(int i) { return i < 0 ? nullptr : &F(kNode0 + unsigned(i)); }
void Write(uint32_t out, const void *what) { std::memcpy(reinterpret_cast<void *>(uintptr_t(out)), &what, 4); }

// cIGZUnknown::QueryInterface of the skeleton extension's owner: itself (counted) as the joint-node view.
uint32_t OwnerQuery(svcfx::Obj *self, uint32_t *a)
{
    if (gScene->ownerWrite) ++self->refs, Write(a[1], self);
    if (!gScene->ownerAnswer) See(kSeenOwnerFails);
    return gScene->ownerAnswer;
}
// The skeleton's slot 52: the joint node of a CRC (uncounted).
uint32_t NodeOfCrc(svcfx::Obj *, uint32_t *a)
{
    const Scene &s = *gScene;
    if (a[0] == s.rootCrc) {
        if (s.noRoot) return See(kSeenNoRoot), 0;
        return P(NodePtr(int(s.path[s.length - 1])));
    }
    if (a[0] == s.endCrc) {
        if (s.noEnd) return See(kSeenNoEnd), 0;
        return P(NodePtr(int(s.path[0])));
    }
    return 0;
}
// The skeleton's slot 28: the outlet the look-at follows.
uint32_t Follow(svcfx::Obj *, uint32_t *)
{
    gFollowedHere = true;
    return 0;
}
// A node's QueryInterface: itself (counted), as cICompositionTreeNode's QueryInterface answers its own iid.
uint32_t NodeQuery(svcfx::Obj *self, uint32_t *a)
{
    const NodeDraw &n = gScene->node[self - &F(kNode0)];
    gMadeHere = gFoundHere = gFollowedHere = false;
    if (n.write) ++self->refs, Write(a[1], self);
    if (!n.answer) See(kSeenNodeFails);
    return n.answer;
}
uint32_t NodeTag(svcfx::Obj *self, uint32_t *)
{
    const uint32_t tag = gScene->node[self - &F(kNode0)].tag;
    if (!tag) See(kSeenTagZero);
    return tag;
}
// An extension's QueryInterface: an outlet (counted on the outlets' unknown) or nothing.
unsigned gLastOutlet; // the outlet the last extension wrote (0 A, 1 B, 2 none)
bool gLastAnswer;     // and its answer
uint32_t ExtQuery(svcfx::Obj *self, uint32_t *a)
{
    const ExtDraw &e = gScene->ext[self == &F(kExt0) ? 0 : 1];
    gLastOutlet = 2, gLastAnswer = e.answer;
    if (e.writes >= 0) {
        ++F(kOutletUnk).refs, gLastOutlet = unsigned(e.writes);
        Write(a[1], &F(e.writes ? kOutletB : kOutletA));
    }
    return e.answer;
}
// An outlet face's GetTag: the skeleton or another word.
uint32_t OutletTag(svcfx::Obj *self, uint32_t *)
{
    const int i = self == &F(kOutletAFace) ? 0 : 1;
    if (gScene->outletTagSkeleton[i]) {
        if (!gMadeHere && gLastOutlet == unsigned(i) && gLastAnswer) gFoundHere = true;
        return P(&F(kSkeleton));
    }
    return gScene->otherTag[i];
}
// AddChannel / AddAdditiveChannel: where the outlet came from.
uint32_t AddedChannel(svcfx::Obj *, uint32_t *)
{
    if (gMadeHere) See(kSeenMade);
    else if (gFoundHere) See(kSeenFound);
    else See(kSeenKept);
    See(gFollowedHere ? kSeenFollows : kSeenNotFollows);
    return 0;
}
uint32_t AddedAdditive(svcfx::Obj *self, uint32_t *a)
{
    See(kSeenAdditive);
    return AddedChannel(self, a);
}
uint32_t SwitchedOn(svcfx::Obj *, uint32_t *)
{
    See(kSeenSwitched);
    return 0;
}
// The framework's GetClassObject (cIGZCOM slot 3): the next outlet or channel; the outlet counted on its unknown.
uint32_t ClassObject(svcfx::Obj *, uint32_t *a)
{
    if (a[0] == kClsidOutletQ) {
        const bool b = gScene->outletPicks >> (gOutletsOut++ & 31) & 1;
        ++F(kOutletUnk).refs;
        gMadeHere = true;
        Write(a[2], &F(b ? kOutletB : kOutletA));
        return 1;
    }
    if (gUbersOut == kUbers) std::abort(); // a test bug: more channels than joints
    if (gUbersOut == 1) See(kSeenSeveral);
    Write(a[2], gUber[gUbersOut++]);
    return 1;
}
// The list's element i.
void *gElems[3];
uint32_t Element(svcfx::Obj *, uint32_t *a) { return a[0] < 3 ? P(gElems[a[0]]) : 0; }
// The element's look-at query: the look-at block or nothing.
uint32_t LookAtQuery(svcfx::Obj *, uint32_t *a)
{
    See(kSeenLookAtAsked);
    if (gScene->lookAtWrite) Write(a[1], gLookAt);
    return gScene->lookAtAnswer;
}

void *__cdecl StandFramework()
{
    Ev(evFramework);
    return &F(kFramework);
}

void *gHeldArr[3];
void *gHeld[2];
int32_t gOutletVbt[2][3], gLookAtVbt[2];

void BuildFakes(const Scene &s)
{
    F(kFace).Set(13, "", P(&F(kList)));
    F(kFace).Set(8, "p");
    F(kIkFace).Set(8, "", P(&F(kChain)));
    F(kChain).Set(26, "", 0x12345u);
    F(kChain).Set(37, "", s.rootCrc);
    F(kChain).Set(38, "", s.endCrc);
    F(kChain).Set(45, "", P(&F(kStrategy)));
    F(kStrategy).Set(2, "p");
    F(kList).Set(10, "", P(&F(kSkeleton)));
    F(kList).Set(14, "", s.count);
    F(kList).Set(5, "d", 0u, &Element);
    for (unsigned i = 0; i < 3; ++i) gElems[i] = s.elemIsFace[i] ? &F(kFace) : &F(kElem);
    for (unsigned i = 0; i < 3; ++i) gHeldArr[i] = s.heldIsFace[i] ? &F(kFace) : &F(kList);
    gHeld[0] = gHeldArr, gHeld[1] = gHeldArr + s.held;
    F(kElem).Set(18, "", P(gHeld));
    fwfx::VirtualBaseFace(kElem, kElemUnk);
    F(kElemUnk).Set(0, "dp", 0u, &LookAtQuery);
    gLookAtVbt[0] = 0, gLookAtVbt[1] = int32_t(P(&F(kLookAtUnk)) - P(gLookAt));
    gLookAt[0] = P(gLookAtVbt), gLookAt[1] = gLookAt[2] = gLookAt[3] = 0x10c0a7u;
    fwfx::VirtualBaseFace(kSkeleton, kSkelExt);
    F(kSkeleton).Set(52, "d", 0u, &NodeOfCrc);
    F(kSkeleton).Set(25, "p");
    F(kSkeleton).Set(28, "p", 0u, &Follow);
    F(kSkelExt).Set(18, "", P(&F(kSkelOwner)));
    F(kSkelOwner).Set(0, "dp", 0u, &OwnerQuery);
    F(kFramework).Set(3, "ddp", 0u, &ClassObject);
    for (unsigned i = 0; i < kNodes; ++i) {
        svcfx::Obj &n = F(kNode0 + i);
        n.Set(0, "dp", 0u, &NodeQuery);
        n.Set(26, "", 0u, &NodeTag);
        n.Set(21, "", s.node[i].firstExt < 0 ? 0u : P(&F(kExt0 + unsigned(s.node[i].firstExt))));
        n.Set(22, "p");
        n.Set(34, "", 0u);
    }
    for (unsigned k = 0; k + 1 < s.length; ++k) F(kNode0 + s.path[k]).ret[34] = P(&F(kNode0 + s.path[k + 1]));
    for (unsigned e : {kExt0, kExt1}) F(e).Set(0, "dp", 0u, &ExtQuery);
    F(kExt0).Set(20, "", s.ext0Next ? P(&F(kExt1)) : 0u);
    F(kExt1).Set(20, "", 0u);
    const unsigned outlets[2] = {kOutletA, kOutletB}, faces[2] = {kOutletAFace, kOutletBFace};
    for (unsigned i = 0; i < 2; ++i) {
        svcfx::Obj &o = F(outlets[i]);
        o.Set(0, "d", 0u, &SwitchedOn);
        gOutletVbt[i][0] = -4;
        gOutletVbt[i][1] = int32_t(P(&F(kOutletUnk)) - P(&o.id));
        gOutletVbt[i][2] = int32_t(P(&F(faces[i])) - P(&o.id));
        o.id = P(gOutletVbt[i]);
        svcfx::Obj &f = F(faces[i]);
        f.Set(18, "", 0u, &OutletTag);
        f.Set(4, "pp");
        // GetExtension (the face's slot 1 is not AddRef: a custom, as the fixture counts a plain slot 1)
        f.Set(1, "", 0u, [](svcfx::Obj *self, uint32_t *) -> uint32_t { return P(self); });
        f.Set(11, "pdd", 0u, &AddedChannel);
        f.Set(13, "pd", 0u, &AddedAdditive);
    }
}

int32_t gVbt[5];
void LayScene(const Scene &s)
{
    std::mt19937 fill(s.fill);
    svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
    svcfx::AddRange(gUber, sizeof(gUber), kUberTag);
    svcfx::AddRange(gLookAt, sizeof(gLookAt), kLookAtTag);
    FillBuffer(fill, gBuf, sizeof(gBuf));
    FillPrimary(std::make_index_sequence<20>());
    PutP(gBuf, gPrimary);
    gVbt[0] = -4;
    gVbt[1] = int32_t(fill() & 0xfff0);
    gVbt[2] = int32_t(P(&F(kFace)) - P(gBuf + 4));
    gVbt[3] = int32_t(fill() & 0xfff0);
    gVbt[4] = int32_t(P(&F(kIkFace)) - P(gBuf + 4));
    PutP(gBuf + 4, gVbt);
    PutP(gBuf + 0xc, &F(kList));
    PutP(gBuf + 0x3c, &F(kChain));
    PutP(gBuf + 0x4c, NodePtr(s.oldRoot)), PutP(gBuf + 0x50, NodePtr(s.oldEnd));
    gUberVt[0] = Code(&UberSlot<0>), gUberVt[1] = Code(&UberSlot<1>), gUberVt[2] = Code(&UberSlot<2>);
    gUberVt[3] = Code(&UberSlot<3>);
    FillBuffer(fill, &gUber[0][0], sizeof(gUber));
    for (unsigned i = 0; i < kUbers; ++i) {
        PutP(gUber[i], gUberVt);
        PutP(gUber[i] + 0x150, NodePtr(s.uberOld[i]));
    }
}

void StartScene(const Scene &s)
{
    StartSide();
    gScene = &s;
    gSeen = 0, gUbersOut = gOutletsOut = 0, gLastOutlet = 2;
    gMadeHere = gFoundHere = gFollowedHere = false;
    BuildFakes(s);
    LayScene(s);
}

void Outcome(Blob &b)
{
    Words(b, gBuf, sizeof(gBuf));
    Words(b, gUber, sizeof(gUber));
    b.push_back(gUbersOut), b.push_back(gOutletsOut);
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

void TestUpdateWithoutOwner(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa012f0),
                       reinterpret_cast<Fn>(Ours(Code(&cActiveAnimIKAdapters::UpdateWithoutOwner), 0xe65094, 12))};
    Scope scope;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    static const char *const names[] = {"the owner's query fails", "no root joint", "no end joint", "an outlet made",
                                        "an outlet found", "a wrong skeleton's outlet kept", "switched on", "additive",
                                        "follows the look-at", "does not follow", "a look-at owner asked",
                                        "several joints", "a joint's tag zero", "a joint's query fails"};
    static_assert(std::size(names) == kSeenCount);
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        Blob outcome[2];
        uint32_t seen = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf); })));
            Outcome(b);
            EndSide(b);
            if (side == 0) seen = gSeen;
        }
        gScene = nullptr;
        for (unsigned i = 0; i < kSeenCount; ++i)
            if (seen >> i & 1) paths.Hit(i);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "update without owner", seed)) return;
    }
    paths.Check(ctx, "update without owner", 30);
}

} // namespace

DIFF_TEST(ActiveAnimIK_UpdateWithoutOwner, 0xa012f0) { TestUpdateWithoutOwner(ctx); }

// Our side through our compiler's primary table (slot 12).
DIFF_TEST(ActiveAnimIK_UpdateSlots, 0xa012f0)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_ActiveAnimIK_UpdateWithoutOwner(ctx);
}
