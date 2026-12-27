// Shared fixture of the IK tests (lane 261123f, row AN-IKSTRAT: tests/anim_ik_strategy_*.cpp; meant for AN-IK's
// cActiveAnimIK too): an IK animation as its cIActiveAnimIK face, its joints, and the skeleton owner's transform node,
// all svcfx fakes (tests/ts_services_fixture.h) on the anfx sides (tests/anim_channels_fixture.h: operator new and the
// deletes recorded, StartSide / EndSide).
//
// What each fake does is what the real object it stands for does, as its producer or its consumer reads it:
//   kIk        the cIActiveAnimIK face (cActiveAnimIK + 0xa8, table 0xe65138). Its id word is its vbptr (the face's +4):
//              word 1 leads to kIkUnknown (cIGZUnknown), word 2 to kAnim (cIActiveAnim), word 3 to kSkeletal, the
//              order of cActiveAnimIK's virtual bases. Slot 6 SetSolvedJoints stores its argument in value[6]
//              (0xa018b0, behind the thunk 0x9f6674: [face - 0x20], the cActiveAnimIK +0x88 field), slot 14
//              SolvedJoints answers it (0x9d6290, behind 0x9d6284: the same field), slot 9 RootJoint answers value[1]
//              (0x25f0b0, behind 0x25f094: [face - 0x5c], uncounted), slot 10 EndJoint value[2] (0x25b800, behind
//              0x25b7e4: [face - 0x58], the cActiveAnimIK +0x50 field, uncounted).
//   kAnim      the cIActiveAnim face (src/sg/cActiveAnim.h): slot 6 ChannelAtConst(i) the channel fake kChannel0 + i
//              (cActiveAnim::ChannelAtConst: the channel vector's element, uncounted), slot 12 Owner value[4]
//              (cActiveAnim::Owner), slot 13 OwnerList value[5] (the list at cActiveAnim +0xc), slot 16 ChannelCount
//              value[0] (cActiveAnim::ChannelCount, shared 0x2b7530).
//   kList      the owner list: slot 10 answers value[2], the skeleton (read so by the strategies, 0x9e98f0 and
//              0x9e9cb0, and by cActiveAnimSkeletal; the list's class is not known yet: docs/subsystems/animation.md).
//   kSkeleton  the skeleton: its id word is a vbptr whose word 1 leads to kExtension (fwfx::VirtualBaseFace), the
//              cIExtension the strategies convert it to. Slot 78 answers value[6], a joint count (read so by the look-at's
//              AlignEnd 0x9eac10, which needs it equal to the animation's channel count; the class is not known yet).
//   kExtension the skeleton's cIExtension: slot 18 (GetOwner, cExtension::GetOwner 0x9e8850) answers value[2], the
//              owner (uncounted).
//   kOwner     the object the skeleton extends: slot 0, its QueryInterface (iid, &out), answers value[2] (a bool in al;
//              the high bits garbage: the strategies read al), and writes value[0] to the out unless value[1] is
//              kLeaveOut; a node written is counted on it, as a QueryInterface does.
//   kNode0..   transform nodes (cICompositionTreeNode, src/sg/SGNodeInterfaces.h): slot 34 GetParent answers value[0]
//              (SGNodeTemplates' GetParent: the parent, uncounted), slot 53 GetLocalTransform and 54
//              GetWorldTransform copy the node's gLocal / gWorld (7 floats) to the hidden out and answer it
//              (0xa3b220 the node's own transform, 0xa3a730 its world's: both `ret 4` with the out in eax). AddRef and
//              Release count.
//   kChannel0..  the joints' channels: slot 4 answers value[4], the joint (cChannelUberQ::ReturnThis 0x1413e0: the
//              channel itself), here a block of gJoints: +0x150 the node, +0x154 the kind, +0x158 the angles, the rest
//              filled (src/sg/AnimChannels.h).
// The joint blocks are registered ranges, cleared and filled again at each side's start (Apply).
#pragma once

#include "anim_channels_fixture.h"
#include "sg_framework_factory_fakes.h"

#include <cstdint>
#include <cstring>
#include <random>

namespace ikstratfx {

using namespace anfx;

enum : unsigned {
    kIk = 0, kIkUnknown = 1, kAnim = 2, kSkeletal = 3, kList = 4, kSkeleton = 5, kExtension = 6, kOwner = 7, kSpare = 8,
    kNode0 = 9, kNodes = 8, kChannel0 = 17, kMaxJoints = 7,
};
static_assert(kChannel0 + kMaxJoints == svcfx::kFakes);

constexpr uint32_t kJointBytes = 0x164;
constexpr uint32_t kJointTag = 0x0a000000; // joint i: kJointTag + i * 0x1000
constexpr uint32_t kLeaveOut = 0xffffffffu;

alignas(16) inline uint8_t gJoints[kMaxJoints][0x170];
inline float gLocal[kNodes][7], gWorld[kNodes][7];
inline int32_t gIkVbt[4];

inline svcfx::Obj &Node(unsigned n) { return F(kNode0 + n); }
inline void *Joint(unsigned i) { return gJoints[i]; }

// ---- the fakes' slots ----
inline uint32_t StoreSolved(svcfx::Obj *self, uint32_t *a)
{
    self->value[6] = a[0];
    return 0;
}
inline uint32_t Channel(svcfx::Obj *, uint32_t *a)
{
    if (a[0] >= kMaxJoints) std::abort(); // a test bug: the strategies ask for channels below the count only
    return P(&F(kChannel0 + a[0]));
}
inline uint32_t OwnerQuery(svcfx::Obj *self, uint32_t *a)
{
    if (self->value[1] != kLeaveOut) {
        *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = self->value[0];
        for (unsigned i = 0; i < svcfx::kFakes; ++i)
            if (self->value[0] == P(&F(i))) ++F(i).refs;
    }
    return self->value[2];
}
inline unsigned NodeIndex(const svcfx::Obj *self) { return unsigned(self - &F(kNode0)); }
inline uint32_t LocalTransform(svcfx::Obj *self, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gLocal[NodeIndex(self)], 28);
    return a[0];
}
inline uint32_t WorldTransform(svcfx::Obj *self, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gWorld[NodeIndex(self)], 28);
    return a[0];
}

// ---- a world: the animation, its chain and the skeleton's owner, drawn once per seed and applied on each side ----
struct World {
    // The chain to the owner's transform node: a missing list, skeleton or owner; the owner's answer and what it
    // writes (a node index, -1 null, -2 nothing).
    bool noList, noSkeleton, noOwner;
    uint32_t qiAnswer;
    int qiNode;
    uint32_t animOwner; // cIActiveAnim's Owner (the request): 0 or not
    int32_t count;      // ChannelCount, up to kMaxJoints
    int32_t solved;     // the ik's solved joints
    int32_t kind[kMaxJoints];
    unsigned jointNode[kMaxJoints];
    int nullJoint; // the joint whose channel answers null, or -1
    unsigned root; // RootJoint's node
    int parent[kNodes];
    float local[kNodes][7], world[kNodes][7];
    uint32_t fillSeed;
    unsigned endNode;       // EndJoint's node
    uint32_t skeletonJoints; // the skeleton's slot 78: mostly the channel count
};

// A coordinate: mostly ordinary, sometimes a float of every class (anfx::SomeFloat).
inline float Coord(std::mt19937 &rng, bool special)
{
    if (special && rng() % 24 == 0) return SomeFloat(rng);
    return float(int32_t(rng() % 2001) - 1000) / 100.0f;
}
// A rigid transform (translation, quaternion x y z w): identity, a pure turn, or anything (an unnormalised quaternion
// included). `clean`: no turn, and a translation along y only (a joint's length) or none.
inline void Transform(std::mt19937 &rng, float *t, bool clean, bool special)
{
    if (clean) {
        t[0] = t[2] = t[3] = t[4] = t[5] = 0.0f, t[6] = 1.0f;
        t[1] = special ? Coord(rng, false) : 0.0f;
        return;
    }
    const unsigned pick = rng() % 6;
    for (int k = 0; k < 3; ++k) t[k] = pick == 0 ? 0.0f : Coord(rng, special);
    if (pick <= 1) {
        t[3] = t[4] = t[5] = 0.0f, t[6] = 1.0f;
        return;
    }
    for (int k = 3; k < 7; ++k) t[k] = special && rng() % 24 == 0 ? SomeFloat(rng) : float(int32_t(rng() % 2001) - 1000) / 1000.0f;
}

// The kinds SetupJoints (0x9ea8d0) gives a 3-joint arm and a longer one; or, sometimes, any kinds.
inline void Kinds(std::mt19937 &rng, World &w)
{
    static constexpr int32_t kShort[3] = {1, 4, 6}, kLong[5] = {2, 3, 4, 7, 8};
    const unsigned pick = rng() % 6;
    for (int32_t i = 0; i < int32_t(kMaxJoints); ++i) {
        if (pick == 0) w.kind[i] = int32_t(rng() % 10);
        else if (w.count == 3) w.kind[i] = i < 3 ? kShort[i] : 0;
        else w.kind[i] = i < 5 ? kLong[i] : 0;
    }
    if (pick == 1) w.kind[rng() % kMaxJoints] = int32_t(rng() % 10);
}

// Draws a world. `clean` gives every node no turn, the world transforms the identity and the joints' local ones a length
// along y but the root's (axis-aligned targets then reach the solver's degenerate cases).
inline World Draw(std::mt19937 &rng, bool clean)
{
    World w{};
    const unsigned chain = rng() % 16;
    w.noList = chain == 0, w.noSkeleton = chain == 1, w.noOwner = chain == 2;
    w.qiAnswer = (rng() & 0xffffff00u) | (chain == 3 ? 0u : 1u + rng() % 0xff);
    w.qiNode = chain == 3 ? (rng() % 2 ? -2 : int(rng() % kNodes)) : int(rng() % kNodes);
    if (chain == 3 && rng() % 3 == 0) w.qiNode = -1;
    w.animOwner = rng() % 4 == 0 ? rng() | 1 : 0;
    const unsigned counts = rng() % 8;
    w.count = counts < 3 ? 3 : counts < 5 ? 5 + int32_t(rng() % 3) : int32_t(rng() % (kMaxJoints + 1));
    Kinds(rng, w);
    // What SetupJoints sets, or (sometimes) any count up to the joints' (the solvers ask for the channels below it).
    w.solved = w.count == 3 ? 2 : 3;
    if (w.solved > w.count || rng() % 5 == 0) w.solved = int32_t(rng() % (w.count + 1));
    for (unsigned i = 0; i < kMaxJoints; ++i) w.jointNode[i] = rng() % kNodes;
    w.nullJoint = -1;
    w.root = rng() % kNodes;
    for (unsigned n = 0; n < kNodes; ++n) {
        w.parent[n] = rng() % 3 == 0 ? -1 : int(rng() % kNodes);
        Transform(rng, w.local[n], clean, !clean || n != w.root);
        Transform(rng, w.world[n], clean, !clean);
    }
    w.fillSeed = rng();
    w.endNode = rng() % kNodes;
    w.skeletonJoints = rng() % 4 == 0 ? rng() % (kMaxJoints + 1) : uint32_t(w.count);
    return w;
}

// A point to reach and a pole (world space): anything; or, in a clean world, the target on x and the pole on y, or the
// pole in line with the target.
inline void TargetPole(std::mt19937 &rng, bool clean, float *target, float *pole)
{
    for (int k = 0; k < 3; ++k) target[k] = Coord(rng, true), pole[k] = Coord(rng, true);
    const unsigned pick = rng() % 4;
    if (clean && pick < 2) {
        target[1] = target[2] = 0.0f;
        pole[0] = pole[2] = 0.0f;
    } else if (pick == 2) {
        const float k = float(int32_t(rng() % 7) - 3);
        for (int c = 0; c < 3; ++c) pole[c] = target[c] * k;
    }
}

// Starts a side (anfx::StartSide) and builds the fakes of `w`.
inline void Apply(const World &w)
{
    StartSide();
    std::mt19937 fill(w.fillSeed);
    for (unsigned i = 0; i < kMaxJoints; ++i) {
        svcfx::AddRange(gJoints[i], kJointBytes, kJointTag + i * 0x1000);
        std::memset(gJoints[i], 0, sizeof(gJoints[i]));
        for (uint32_t k = 0; k < kJointBytes; k += 4) Put(gJoints[i] + k, fill());
        PutP(gJoints[i] + 0x150, &Node(w.jointNode[i]));
        Put(gJoints[i] + 0x154, uint32_t(w.kind[i]));
        for (uint32_t k = 0; k < 3; ++k) Put(gJoints[i] + 0x158 + 4 * k, Bits(Coord(fill, true)));
    }
    std::memcpy(gLocal, w.local, sizeof(gLocal));
    std::memcpy(gWorld, w.world, sizeof(gWorld));

    svcfx::Obj &ik = F(kIk);
    ik.Set(6, "d", 0u, &StoreSolved);
    ik.Set(9, "", 0u, &Answer<9>);
    ik.Set(10, "", 0u, &Answer<10>);
    ik.Set(14, "", 0u, &Answer<14>);
    ik.value[1] = P(&Node(w.root));
    ik.value[2] = P(&Node(w.endNode));
    ik.value[6] = uint32_t(w.solved);
    gIkVbt[0] = -4;
    gIkVbt[1] = int32_t(P(&F(kIkUnknown)) - P(&ik.id));
    gIkVbt[2] = int32_t(P(&F(kAnim)) - P(&ik.id));
    gIkVbt[3] = int32_t(P(&F(kSkeletal)) - P(&ik.id));
    ik.id = P(gIkVbt);

    svcfx::Obj &anim = F(kAnim);
    anim.Set(6, "d", 0u, &Channel);
    anim.Set(12, "", 0u, &Answer<12>);
    anim.Set(13, "", 0u, &Answer<13>);
    anim.Set(16, "", 0u, &Answer<16>);
    anim.value[0] = uint32_t(w.count);
    anim.value[4] = w.animOwner;
    anim.value[5] = w.noList ? 0 : P(&F(kList));

    F(kList).Set(10, "", 0u, &Answer<10>);
    F(kList).value[2] = w.noSkeleton ? 0 : P(&F(kSkeleton));
    fwfx::VirtualBaseFace(kSkeleton, kExtension);
    F(kSkeleton).Set(78, "", 0u, &Answer<78>);
    F(kSkeleton).value[6] = w.skeletonJoints;
    F(kExtension).Set(18, "", 0u, &Answer<18>);
    F(kExtension).value[2] = w.noOwner ? 0 : P(&F(kOwner));
    svcfx::Obj &owner = F(kOwner);
    owner.Set(0, "dx", 0u, &OwnerQuery); // the out is the caller's local: what it receives is compared downstream
    owner.value[0] = w.qiNode >= 0 ? P(&Node(unsigned(w.qiNode))) : 0;
    owner.value[1] = w.qiNode == -2 ? kLeaveOut : 0;
    owner.value[2] = w.qiAnswer;

    for (unsigned n = 0; n < kNodes; ++n) {
        svcfx::Obj &node = Node(n);
        node.Set(34, "", 0u, &Answer<34>);
        node.Set(53, "x", 0u, &LocalTransform); // the hidden out: a local of the caller's
        node.Set(54, "x", 0u, &WorldTransform);
        node.value[2] = w.parent[n] >= 0 ? P(&Node(unsigned(w.parent[n]))) : 0;
    }
    for (unsigned i = 0; i < kMaxJoints; ++i) {
        svcfx::Obj &channel = F(kChannel0 + i);
        channel.Set(4, "", 0u, &Answer<4>);
        channel.value[4] = int(i) == w.nullJoint ? 0 : P(gJoints[i]);
    }
}

// What a call left: the joints, the ik's solved count, every fake's count and the calls made. A NaN angle (+0x158..
// +0x160) is logged as one value: which of two NaNs survives the solve's arithmetic is not required (notes/decisions.md,
// 2026-11-21 float modes: no caller can tell a NaN angle's sign or payload; the joint's transform is NaN either way).
inline void Outcome(Blob &b)
{
    for (unsigned i = 0; i < kMaxJoints; ++i) {
        const size_t at = b.size();
        Words(b, gJoints[i], kJointBytes);
        for (size_t k = 0x158 / 4; k < 0x164 / 4; ++k)
            if ((b[at + k] & 0x7fffffffu) > 0x7f800000u) b[at + k] = 0x7fc00000u;
    }
    b.push_back(F(kIk).value[6]);
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
}

} // namespace ikstratfx
