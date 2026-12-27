#pragma once
// What the IK strategies' bodies share (lane 261123f): the skeleton owner's transform node each solve works relative to,
// the joints' access, and the clamped arc cosine. Internal to src/sg/cIKStrategy*.cpp.
#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "sg/AnimChannels.h"
#include "sg/SGUtilities.h"
#include "sg/cIKStrategy.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include "ifaces/cIChoreoHandler.h"
#include "ifaces/cIActiveAnimJointChannel.h"
#include "sg/SGNodeInterfaces.h"

namespace nGZSceneDBAnim::ikstrategy {

constexpr uint32_t kIidUnknown = 1;
constexpr uint32_t kIidSerializable2 = 0x5b0aaa74; // cIGZPersistSerializable2

template <typename T> T *At(void *p, ptrdiff_t offset)
{
    return reinterpret_cast<T *>(static_cast<char *>(p) + offset);
}

// The skeleton's cIExtension: its X's first virtual base (word 1 of the vbptr at +4).
inline nGZSceneGraph::cIExtension *SkeletonExtension(void *skeleton)
{
    char *const vbptr = static_cast<char *>(skeleton) + 4;
    return reinterpret_cast<nGZSceneGraph::cIExtension *>(vbptr + (*reinterpret_cast<int32_t **>(vbptr))[1]);
}

// The animation list's skeleton (the list's slot 10).
inline void *Skeleton(cIActiveAnimIK *ik)
{
    return As<ifaces::cIChoreoHandler>(ik->OwnerList())->Owner(); // receiver: the animation list
}

// The transform node of the object the skeleton extends (its owner as cITransformNode, counted), held for one solve and
// released at its end (also when the QueryInterface says no but wrote one). The image asks each link of the chain afresh
// at every step: the list, the list's skeleton, the skeleton's owner, then the whole chain again for the QueryInterface.
// Found() is false when a link is missing or the owner is no transform node.
class OwnerTransform {
public:
    explicit OwnerTransform(cIActiveAnimIK *ik)
    {
        if (!ik->OwnerList()) return;
        if (!Skeleton(ik)) return;
        if (!SkeletonExtension(Skeleton(ik))->GetOwner()) return;
        mSkeleton = Skeleton(ik);
        nGZSceneGraph::cIObjectGraphNode *const owner = SkeletonExtension(mSkeleton)->GetOwner();
        mFound = owner->QueryInterface(nGZSceneGraph::cITransformNode::kIid, reinterpret_cast<void **>(&mNode));
    }
    ~OwnerTransform()
    {
        if (mNode) mNode->Release();
    }
    OwnerTransform(const OwnerTransform &) = delete;
    OwnerTransform &operator=(const OwnerTransform &) = delete;

    bool Found() const { return mFound; }
    nGZSceneGraph::cICompositionTreeNode *Get() const { return mNode; }
    void *LastSkeleton() const { return mSkeleton; } // the skeleton of the last ask (set once the owner is asked for)

private:
    nGZSceneGraph::cITransformNode *mNode = nullptr;
    void *mSkeleton = nullptr;
    bool mFound = false;
};

// A node counted for one solve (null stays null).
class HeldNode {
public:
    explicit HeldNode(nGZSceneGraph::cICompositionTreeNode *node) : mNode(node)
    {
        if (mNode) mNode->AddRef();
    }
    ~HeldNode()
    {
        if (mNode) mNode->Release();
    }
    HeldNode(const HeldNode &) = delete;
    HeldNode &operator=(const HeldNode &) = delete;
    nGZSceneGraph::cICompositionTreeNode *Get() const { return mNode; }

private:
    nGZSceneGraph::cICompositionTreeNode *mNode;
};

// Joint i: the animation's channel i as its cChannelUberQ (the channel's slot 4).
inline cChannelUberQ *JointAt(cIActiveAnimIK *ik, int32_t i)
{
    return static_cast<cChannelUberQ *>(
        As<ifaces::cIActiveAnimJointChannel>(ik->ChannelAtConst(static_cast<uint32_t>(i)))->AsUberQ());
}

inline nGZSceneGraph::cICompositionTreeNode *JointNode(cChannelUberQ *joint)
{
    return static_cast<nGZSceneGraph::cICompositionTreeNode *>(joint->ref150_);
}

inline void SetAngles(cChannelUberQ *joint, float x, float y, float z)
{
    joint->newAngles_[0] = x;
    joint->newAngles_[1] = y;
    joint->newAngles_[2] = z;
}

// The node's parent's place relative to `base` (identity for a node without a parent). The parent is asked twice.
inline nGZCompGeom::RigidTransform3 ParentFrame(nGZSceneGraph::cICompositionTreeNode *node,
                                                nGZSceneGraph::cICompositionTreeNode *base)
{
    nGZCompGeom::RigidTransform3 frame = {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};
    if (node->GetParent()) {
        float relative[7];
        const float *const r = nGZSceneGraph::RelativeTransform(relative, node->GetParent(), base);
        frame.translation = {r[0], r[1], r[2]};
        for (int k = 0; k < 4; ++k) frame.rotation[k] = r[3 + k];
    }
    return frame;
}

// v held to [-1, 1] (a NaN v stays NaN).
inline float Clamp1(float v)
{
    const float low = -1.0f > v ? -1.0f : v;
    return 1.0f < low ? 1.0f : low;
}

inline float AcosClamped(float v)
{
    return static_cast<float>(std::acos(static_cast<double>(Clamp1(v))));
}

} // namespace nGZSceneDBAnim::ikstrategy
