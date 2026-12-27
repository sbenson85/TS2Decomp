// Differential tests for cActiveAnimIK's chain set-up (src/sg/cActiveAnimIKUpdate.cpp, lane 261123s): SetupChain
// (primary slot 11, 0xa002c0). Fixture: tests/anim_ik_strategy_fx.h (anfx sides) with this file's own fakes; the
// framework getter (0x1ae18d and our GZCOM) and FindIKTargetNode (0xae37c0 and ours) stood in on
// both sides.
//
// The object is gBuf with a vbtable whose word 2 leads to kFace (the cIActiveAnim face); its primary table's slots are
// loggers (13-15 the Apply*Target calls). The fakes, each from the real object it stands for:
//   kFace        cActiveAnim's cIActiveAnim face: 13 OwnerList kList (cActiveAnim::OwnerList), 7 AddChannel logged.
//   kList        the animation list: 10 the skeleton (kSkel or null).
//   kSkel        the skeleton: 52 the joint node of a name CRC (kChainNode or null); its vbptr (+4) word 1 leads to
//                kSkelExt.
//   kSkelExt     its extension: 18 its owner (kSkelOwner or null; asked twice).
//   kSkelOwner   the owner's cIGZUnknown: QueryInterface (joint node iid, out) writes kSkelNode (counted) or nothing.
//   kSkelNode    the skeleton's joint node (cICompositionTreeNode; counted).
//   kRig         the request (cChoreoRequestAnim's primary view, what UpdateWithOwner passes): 6 (0) a 28-byte block
//                (gRootBlock), 8 a word; its vbptr (+4) word 2 leads to kRequest.
//   kRequest     its cIChoreoRequest face (no virtual base): 43 Rank, 46 IsMirrored (a byte: the draw puts other bits above
//                it), 50 Angle (a float).
//   kTarget      the resource's animation target (cIAnimTarget): 16 the channel of a name CRC and kind (kChanA, kChanB or
//                null by a hash of the two), 26 Owner kResource, 28 Kind.
//   kResource    the animation resource (cIAnimResourceConst): 37 RecordFloat1C, 46 RecordFloat38 (floats).
//   kChain       the chain (cIKChain's cIIKChain face, src/sg/cIKChain.h): 47 GetTargetCount, 23 GetTargetAt (kLink0/1),
//                32 GetName7 (unused), 41-44 the name 7, 8, swapped 8 and 9 CRCs.
//   kLink0/1     its IK targets (cIKTarget's cIIKTarget face, src/sg/cIKTarget.h): 18-20 names (unused), 24-27 the CRCs
//                3, 4, 5 and 6.
//   kIk          the IK animation (cActiveAnimIK's cIActiveAnimIK view): 3-5 Set*Target logged, 11-13 the targets (an
//                outlet or null).
//   kOutFace0/1  the two outlets' cIChannelUberOutlet faces: 11 AddChannel, 13 AddAdditiveChannel logged; vbptr word 1
//                their unknown. The outlets themselves are gOutlet blocks (cChannelUberOutletQ / XYZ: vt, vbptr) whose
//                vbtable word 1 leads to kOutUnk0/1 and word 2 to kOutFace0/1.
//   kOutUnk0/1   their cIGZUnknown (counted).
//   kFramework   the framework (cIGZCOM): 3 GetClassObject writes an outlet (by the draw) or a new uber channel from the
//                pools by class (counted).
//   kChanA/B     the target's channels (cChannelData): 27 a byte (layer or additive; bits above drawn too), counted.
//   kNode        the joint node FindIKTargetNode finds (counted).
//   kBone        its bone data (cIBoneDataExtension): 6 GetAxisM.
//   kChainNode   the chain's joint node (the skeleton's slot 52; counted).
// The new uber channels (cChannelUberQ 0x164 bytes, cChannelUberXYZ 0xd4) are pool blocks filled from the seed, their
// counted references null as cChannelUber::Construct leaves them, refCount_ 1 when handed out; their vtable gUberVt
// (slots 1 and 2 count refCount_ and log).
#include "anim_ik_strategy_fx.h"
#include "rz/StaticGetters.h"
#include "sg/AnimChannels.h"
#include "sg/SGUtilities.h"
#include "sg/cActiveAnimIK.h"
#include "vtable_faces.h"

#include <algorithm>
#include <cstring>

#define AIKS_TABLES(X) X(AiksVt, "??_7cActiveAnimIK@nGZSceneDBAnim@@6BcActiveAnimSkeletal@1@@", 0xe65094)
VTFACES_TABLES(AIKS_TABLES);

namespace {

using namespace nGZSceneDBAnim;
using namespace anfx;

enum : unsigned {
    kFace = 0, kList = 1, kSkel = 2, kSkelExt = 3, kSkelOwner = 4, kSkelNode = 5, kRig = 6, kRequest = 7, kTarget = 8,
    kResource = 9, kChain = 10, kLink0 = 11, kIk = 13, kOutFace0 = 14, kOutUnk0 = 16, kFramework = 18, kChanA = 19,
    kChanB = 20, kNode = 21, kBone = 22, kChainNode = 23,
};
static_assert(kChainNode + 1 == svcfx::kFakes);

constexpr uint32_t kBufTag = 0x0c000000, kOutletTag = 0x0d000000, kRootTag = 0x0d100000, kQTag = 0x0e000000,
                   kXTag = 0x0f000000;
constexpr uint32_t evPrimary = 0xe1, evFind = 0xe2, evFramework = 0xe3, evUber = 0xe4, evFloat = 0xe5;
constexpr uint32_t kClsidOutletQ = 0x2bb6bfb3, kClsidOutletXYZ = 0x4bb92ff3, kClsidUberQ = 0x0bb543a3,
                   kClsidUberXYZ = 0x6bb93007;
constexpr uint32_t kRootId = 0x6e80a11a;
constexpr unsigned kQs = 3, kXs = 6, kFinds = 3;

alignas(16) uint8_t gBuf[0x100];
alignas(16) uint8_t gQ[kQs][cChannelUberQ::kSize];
alignas(16) uint8_t gX[kXs][cChannelUberXYZ::kSize];
alignas(16) uint32_t gRootBlock[8];
struct OutletBlock {
    uint32_t vt;
    const int32_t *vbptr;
};
alignas(16) OutletBlock gOutlet[2];
int32_t gOutletVbt[2][3], gRigVbt[3];

bool gOwnTables;
void *Ours(void *adapter, uint32_t tableRva, unsigned slot)
{
    if (!gOwnTables) return adapter;
    if (tableRva != 0xe65094) std::abort(); // a test bug
    return static_cast<void *const *>(static_cast<const void *>(&VTF_AiksVt))[slot];
}
template <class T> void *Code(T fn) { return reinterpret_cast<void *>(fn); }

void FillBuffer(std::mt19937 &rng, uint8_t *p, size_t bytes)
{
    for (size_t i = 0; i + 4 <= bytes; i += 4) Put(p + i, rng());
}

// ---- a scene, drawn once per seed and laid on each side ----
struct Scene {
    uint32_t fill;
    bool skeleton, skelOwner, skelAnswer;
    uint32_t mirrored, word38;
    float float50, float1c, float38;
    uint32_t rig8;
    uint32_t kind;
    uint32_t crc7, crc8, swapped8, crc9;
    bool jointFound;
    uint32_t links;
    unsigned linkOf[3];
    uint32_t linkCrc[2][4]; // 3, 4, 5, 6
    unsigned ikOutlet[3];   // the IK animation's position, orientation, pole targets: 0 none, 1 / 2 an outlet
    uint32_t madePicks;     // bit n: the n-th made outlet is outlet 1, else 0
    uint32_t salt;
    uint32_t chanByte[2];
    bool found[kFinds];
    bool node[kFinds], bone[kFinds];
    unsigned idWrite[kFinds]; // 0 none, 1 the root id, 2 another id
    uint32_t otherId;
    uint32_t axis;
};

constexpr uint32_t kNamePool[] = {0, 0x51515151, 0x52525252, 0x53535353};
uint32_t DrawName(std::mt19937 &rng, unsigned zeroIn) { return rng() % zeroIn == 0 ? 0u : kNamePool[1 + rng() % 3]; }
constexpr float kAngles[] = {0.0f, 1.5f, -1.5f, 0.25f};

Scene DrawScene(std::mt19937 &rng)
{
    Scene s{};
    s.fill = rng();
    s.skeleton = rng() % 8 != 0;
    s.skelOwner = rng() % 6 != 0;
    s.skelAnswer = rng() % 6 != 0;
    s.mirrored = (rng() % 2) | (rng() % 3 == 0 ? (rng() & 0xff00) : 0u);
    s.word38 = rng() % 2 ? rng() % 16 : rng();
    s.float50 = kAngles[rng() % 4];
    s.float1c = rng() % 3 == 0 ? -s.float50 : kAngles[rng() % 4];
    s.float38 = float(rng() % 100) / 8.0f;
    s.rig8 = rng() % 2 ? 0u : rng();
    s.kind = rng() % 5 < 2 ? 5u : rng() % 8;
    s.crc7 = DrawName(rng, 4);
    s.crc8 = rng() % 5 < 3 ? 0u : DrawName(rng, 1000);
    s.swapped8 = rng() % 5 < 3 ? 0u : DrawName(rng, 1000);
    s.crc9 = DrawName(rng, 3);
    s.jointFound = rng() % 6 != 0;
    s.links = rng() % 10 == 0 ? 0 : 1 + rng() % 3;
    for (unsigned &l : s.linkOf) l = rng() % 2;
    for (auto &row : s.linkCrc)
        for (uint32_t &c : row) c = DrawName(rng, 4);
    for (unsigned &o : s.ikOutlet) o = rng() % 2 ? 0u : 1 + rng() % 2;
    s.madePicks = rng();
    s.salt = rng();
    for (uint32_t &b : s.chanByte) b = (rng() % 2) | (rng() % 3 == 0 ? (rng() & 0xff00) : 0u);
    for (unsigned i = 0; i < kFinds; ++i) {
        s.found[i] = rng() % 6 != 0;
        s.node[i] = rng() % 5 >= 2;
        s.bone[i] = rng() % 2 != 0;
        const unsigned w = rng() % 20;
        s.idWrite[i] = w < 7 ? 0u : w < 15 ? 1u : 2u;
    }
    s.otherId = rng();
    s.axis = rng() % 3;
    return s;
}

const Scene *gScene;

// ---- what each side saw (the paths, from the original side's handlers) ----
enum Seen : unsigned {
    kSeenNoSkeleton, kSeenNoSkeletonNode, kSeenSkeletonNode, kSeenNoJoint, kSeenNotFound, kSeenMadeQ, kSeenMadeXYZ,
    kSeenApplied, kSeenLayer, kSeenAdditive, kSeenKindFive, kSeenMirrorAxis, kSeenAtRoot, kSeenNoChannel, kSeenCount
};
uint32_t gSeen;
void See(Seen s) { gSeen |= 1u << s; }
unsigned gFinds, gMade, gQUsed, gXUsed;
bool gIdWritten;

// ---- the handlers ----
void *gPrimary[20];
template <unsigned S> void __fastcall RecordPrimary(void *self, void *)
{
    if constexpr (S >= 13 && S <= 15) See(kSeenApplied);
    Ev(evPrimary), Ev(S), Ev(Norm(P(self)));
}
template <size_t... S> void FillPrimary(std::index_sequence<S...>) { ((gPrimary[S] = Code(&RecordPrimary<unsigned(S)>)), ...); }

void Write(uint32_t out, const void *what) { std::memcpy(reinterpret_cast<void *>(uintptr_t(out)), &what, 4); }

// The skeleton owner's QueryInterface (joint node view): kSkelNode, counted, or nothing.
uint32_t SkelQuery(svcfx::Obj *, uint32_t *a)
{
    if (!gScene->skelAnswer) return See(kSeenNoSkeletonNode), 0;
    See(kSeenSkeletonNode);
    ++F(kSkelNode).refs;
    Write(a[1], &F(kSkelNode));
    return 1;
}
uint32_t SkelOwner(svcfx::Obj *, uint32_t *)
{
    if (!gScene->skelOwner) return See(kSeenNoSkeletonNode), 0;
    return P(&F(kSkelOwner));
}
uint32_t Joint(svcfx::Obj *, uint32_t *)
{
    if (!gScene->jointFound) return See(kSeenNoJoint), 0;
    return P(&F(kChainNode));
}
// The target's channel of (name, kind): by a hash of the two and the scene's salt.
uint32_t Channel(svcfx::Obj *, uint32_t *a)
{
    const uint32_t h = (a[0] ^ a[1] * 0x9e3779b1u ^ gScene->salt) * 0x85ebca6bu >> 29;
    if (h < 3) return See(kSeenNoChannel), 0;
    return P(&F(h < 6 ? kChanA : kChanB));
}
uint32_t LinkAt(svcfx::Obj *, uint32_t *a) { return a[0] < 3 ? P(&F(kLink0 + gScene->linkOf[a[0]])) : 0; }
template <unsigned Which> uint32_t IkOutlet(svcfx::Obj *, uint32_t *)
{
    const unsigned o = gScene->ikOutlet[Which];
    return o ? P(&gOutlet[o - 1]) : 0;
}
uint32_t Layer(svcfx::Obj *, uint32_t *) { return See(kSeenLayer), 0; }
uint32_t Additive(svcfx::Obj *, uint32_t *) { return See(kSeenAdditive), 0; }
uint32_t AtRoot(svcfx::Obj *, uint32_t *) { return See(kSeenAtRoot), P(gRootBlock); }
uint32_t Axis(svcfx::Obj *, uint32_t *) { return See(kSeenMirrorAxis), gScene->axis; }

float __fastcall Angle(svcfx::Obj *self, void *) { return Ev(evFloat), Ev(self->id), Ev(50), gScene->float50; }
float __fastcall Float1c(svcfx::Obj *self, void *) { return Ev(evFloat), Ev(self->id), Ev(37), gScene->float1c; }
float __fastcall Float38(svcfx::Obj *self, void *)
{
    See(kSeenKindFive);
    return Ev(evFloat), Ev(self->id), Ev(46), gScene->float38;
}

// The new uber channels' vtable: slots 1 and 2 count refCount_ (+4) and log; the others are not called.
uint32_t __fastcall UberTrap(void *self, void *) { return Ev(evUber), Ev(0xbad), Ev(Norm(P(self))), 0; }
uint32_t __fastcall UberAddRef(cChannelUber *self, void *) { return Ev(evUber), Ev(1), Ev(Norm(P(self))), ++self->refCount_; }
uint32_t __fastcall UberRelease(cChannelUber *self, void *) { return Ev(evUber), Ev(2), Ev(Norm(P(self))), --self->refCount_; }
void *gUberVt[9];

// The framework's GetClassObject (cIGZCOM slot 3): an outlet (the drawn one, counted on its unknown) or a new uber
// channel (the next pool block, refCount_ 1).
uint32_t ClassObject(svcfx::Obj *, uint32_t *a)
{
    if (a[0] == kClsidOutletQ || a[0] == kClsidOutletXYZ) {
        See(a[0] == kClsidOutletQ ? kSeenMadeQ : kSeenMadeXYZ);
        const unsigned o = gScene->madePicks >> (gMade++ & 31) & 1;
        ++F(kOutUnk0 + o).refs;
        Write(a[2], &gOutlet[o]);
    } else if (a[0] == kClsidUberQ || a[0] == kClsidUberXYZ) {
        uint8_t *block;
        if (a[0] == kClsidUberQ) {
            if (gQUsed == kQs) std::abort(); // a test bug: the pool is too small
            block = gQ[gQUsed++];
        } else {
            if (gXUsed == kXs) std::abort();
            block = gX[gXUsed++];
        }
        reinterpret_cast<cChannelUber *>(block)->refCount_ = 1;
        Write(a[2], block);
    } else {
        std::abort(); // a class the set-up does not ask for
    }
    return 1;
}

void *__cdecl StandFramework()
{
    Ev(evFramework);
    return &F(kFramework);
}

// FindIKTargetNode (0xae37c0, nGZSceneGraph::FindIKTargetNode): the arguments logged; node and bone written (null
// first, as it does), found or not by the draw; the id written by the draw, and always by the first found call when no
// call wrote it before (the original reads it uninitialised otherwise: a narrowing of the inputs).
uint32_t __cdecl StandFind(void *self, void *rig, void *target, uint32_t *id, void **node, void **bone)
{
    const unsigned i = gFinds++;
    Ev(evFind), Ev(Norm(P(self))), Ev(Norm(P(rig))), Ev(Norm(P(target)));
    *node = nullptr, *bone = nullptr;
    if (i >= kFinds) std::abort(); // a test bug
    const bool found = gScene->found[i];
    unsigned write = gScene->idWrite[i];
    if (found && !gIdWritten && !write) write = 1 + (gScene->otherId & 1);
    if (write) *id = write == 1 ? kRootId : gScene->otherId, gIdWritten = true;
    if (!found) return See(kSeenNotFound), 0;
    if (gScene->node[i]) *node = &F(kNode);
    if (gScene->bone[i]) *bone = &F(kBone);
    return 1;
}

void BuildFakes(const Scene &s)
{
    F(kFace).Set(13, "", P(&F(kList)));
    F(kFace).Set(7, "p");
    F(kList).Set(10, "", s.skeleton ? P(&F(kSkel)) : 0u);
    F(kSkel).Set(52, "d", 0u, &Joint);
    fwfx::VirtualBaseFace(kSkel, kSkelExt);
    F(kSkelExt).Set(18, "", 0u, &SkelOwner);
    F(kSkelOwner).Set(0, "dp", 0u, &SkelQuery);
    F(kRig).Set(6, "d", 0u, &AtRoot);
    F(kRig).Set(8, "", s.rig8);
    gRigVbt[0] = -4;
    gRigVbt[1] = int32_t(s.fill & 0xfff0);
    gRigVbt[2] = int32_t(P(&F(kRequest)) - P(&F(kRig).id));
    F(kRig).id = P(gRigVbt);
    F(kRequest).Set(43, "", s.word38);
    F(kRequest).Set(46, "", s.mirrored);
    F(kRequest).Set(50, ""), F(kRequest).table[50] = Code(&Angle);
    F(kTarget).Set(16, "dd", 0u, &Channel);
    F(kTarget).Set(26, "", P(&F(kResource)));
    F(kTarget).Set(28, "", s.kind);
    F(kResource).Set(37, ""), F(kResource).table[37] = Code(&Float1c);
    F(kResource).Set(46, ""), F(kResource).table[46] = Code(&Float38);
    svcfx::Obj &chain = F(kChain);
    chain.Set(47, "", s.links);
    chain.Set(23, "d", 0u, &LinkAt);
    chain.Set(32, "");
    chain.Set(41, "", s.crc7), chain.Set(42, "", s.crc8), chain.Set(43, "", s.swapped8), chain.Set(44, "", s.crc9);
    for (unsigned l = 0; l < 2; ++l) {
        svcfx::Obj &link = F(kLink0 + l);
        for (unsigned k = 18; k <= 20; ++k) link.Set(k, "");
        for (unsigned k = 0; k < 4; ++k) link.Set(24 + k, "", s.linkCrc[l][k]);
    }
    svcfx::Obj &ik = F(kIk);
    for (unsigned k = 3; k <= 5; ++k) ik.Set(k, "p");
    ik.Set(11, "", 0u, &IkOutlet<0>), ik.Set(12, "", 0u, &IkOutlet<1>), ik.Set(13, "", 0u, &IkOutlet<2>);
    for (unsigned o = 0; o < 2; ++o) {
        F(kOutFace0 + o).Set(11, "pdd", 0u, &Layer);
        F(kOutFace0 + o).Set(13, "pd", 0u, &Additive);
        fwfx::VirtualBaseFace(kOutFace0 + o, kOutUnk0 + o);
    }
    F(kFramework).Set(3, "ddp", 0u, &ClassObject);
    F(kChanA).Set(27, "", s.chanByte[0]);
    F(kChanB).Set(27, "", s.chanByte[1]);
    F(kBone).Set(6, "", 0u, &Axis);
}

void LayScene(const Scene &s)
{
    std::mt19937 fill(s.fill);
    svcfx::AddRange(gBuf, sizeof(gBuf), kBufTag);
    FillBuffer(fill, gBuf, sizeof(gBuf));
    FillPrimary(std::make_index_sequence<20>());
    PutP(gBuf, gPrimary);
    static int32_t vbt[3];
    vbt[0] = -4;
    vbt[1] = int32_t(fill() & 0xfff0);
    vbt[2] = int32_t(P(&F(kFace)) - P(gBuf + 4));
    PutP(gBuf + 4, vbt);
    // The outlets: their vbtables lead to their unknown (word 1) and face (word 2).
    svcfx::AddRange(gOutlet, sizeof(gOutlet), kOutletTag);
    for (unsigned o = 0; o < 2; ++o) {
        gOutlet[o].vt = fill();
        gOutletVbt[o][0] = -4;
        gOutletVbt[o][1] = int32_t(P(&F(kOutUnk0 + o)) - P(&gOutlet[o].vbptr));
        gOutletVbt[o][2] = int32_t(P(&F(kOutFace0 + o)) - P(&gOutlet[o].vbptr));
        gOutlet[o].vbptr = gOutletVbt[o];
    }
    svcfx::AddRange(gRootBlock, sizeof(gRootBlock), kRootTag);
    FillBuffer(fill, reinterpret_cast<uint8_t *>(gRootBlock), sizeof(gRootBlock));
    // The uber channel pools: filled, the counted references null (cChannelUber::Construct's state).
    gUberVt[0] = Code(&UberTrap), gUberVt[1] = Code(&UberAddRef), gUberVt[2] = Code(&UberRelease);
    for (unsigned k = 3; k < 9; ++k) gUberVt[k] = Code(&UberTrap);
    auto layUber = [&](uint8_t *block, size_t bytes, uint32_t tag) {
        svcfx::AddRange(block, bytes, tag);
        FillBuffer(fill, block, bytes);
        auto *const u = reinterpret_cast<cChannelUber *>(block);
        const void *vt = gUberVt;
        std::memcpy(u, &vt, sizeof(vt));
        u->ref20_ = u->ref2c_ = u->ref48_ = u->ref4c_ = u->ref64_ = u->ref68_ = nullptr;
    };
    for (unsigned i = 0; i < kQs; ++i) layUber(gQ[i], sizeof(gQ[i]), kQTag | i << 16);
    for (unsigned i = 0; i < kXs; ++i) layUber(gX[i], sizeof(gX[i]), kXTag | i << 16);
}

void StartScene(const Scene &s)
{
    StartSide();
    gScene = &s;
    gSeen = 0, gFinds = 0, gMade = 0, gQUsed = 0, gXUsed = 0, gIdWritten = false;
    BuildFakes(s);
    LayScene(s);
}

// A pool block's words: the counted references and raw88_ (fakes or null; raw88_ may still hold the fill) by fake
// identity, the rest as they are (the vtable the same static on both sides).
void UberWords(Blob &b, const uint8_t *block, size_t bytes)
{
    for (size_t at = 0; at < bytes; at += 4) {
        uint32_t w;
        std::memcpy(&w, block + at, 4);
        const bool pointer =
            at == 0x20 || at == 0x2c || at == 0x48 || at == 0x4c || at == 0x64 || at == 0x68 || at == 0x88;
        if (pointer) svcfx::FakeOrData(b, w);
        else b.push_back(w);
    }
}

void Outcome(Blob &b)
{
    Words(b, gBuf, sizeof(gBuf));
    for (unsigned i = 0; i < kQs; ++i) UberWords(b, gQ[i], sizeof(gQ[i]));
    for (unsigned i = 0; i < kXs; ++i) UberWords(b, gX[i], sizeof(gX[i]));
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    b.push_back(gFinds), b.push_back(gMade), b.push_back(gQUsed), b.push_back(gXUsed);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

void TestSetupChain(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, void *, void *, void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa002c0),
                       reinterpret_cast<Fn>(Ours(Code(&cActiveAnimIKAdapters::SetupChain), 0xe65094, 11))};
    Scope scope;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    shape::StandIn find{0xae37c0, &nGZSceneGraph::FindIKTargetNode, &StandFind};
    static const char *const names[] = {"no skeleton", "a skeleton without a node", "a skeleton node",
                                        "the chain's joint missing", "an IK target not found", "an orientation outlet made",
                                        "a position or pole outlet made", "a target applied", "a layer channel",
                                        "an additive channel", "the kind-five set-up", "a mirrored bone's axis",
                                        "a target at the root", "a target channel missing"};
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
            const int how = Ended([&] { fns[side](gBuf, &F(kRig), &F(kTarget), &F(kChain), &F(kIk)); });
            b.push_back(uint32_t(how));
            if (side == 0) {
                if (!s.skeleton) See(kSeenNoSkeleton);
                seen = gSeen;
            }
            Outcome(b);
            EndSide(b);
        }
        gScene = nullptr;
        for (unsigned i = 0; i < kSeenCount; ++i)
            if (seen >> i & 1) paths.Hit(i);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "setup chain", seed)) return;
    }
    paths.Check(ctx, "setup chain", 30);
}

} // namespace

DIFF_TEST(ActiveAnimIK_SetupChain, 0xa002c0) { TestSetupChain(ctx); }

// Our side through our compiler's primary table (slot 11).
DIFF_TEST(ActiveAnimIK_SetupSlots, 0xa002c0)
{
    struct Own {
        Own() { gOwnTables = true; }
        ~Own() { gOwnTables = false; }
    } own;
    DiffTest_ActiveAnimIK_SetupChain(ctx);
}
