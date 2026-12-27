#include "sg/cActiveAnimIK.h"

#include "ifaces/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "sg/AnimChannels.h"
#include "sg/SGUtilities.h"
#include "sg/cChannelUberOutlet.h"
#include "sg/cChannelUberOutletQ.h"
#include "sg/cIKChain.h"
#include "sg/cIKTarget.h"
#include "ifaces/cIAnimResourceConst.h"
#include "ifaces/cIAnimTarget.h"
#include "sg/cChoreoHandler.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIChoreoRequest.h"
#include "sg/cIChoreoRequestAnim.h"
#include "sg/cBoneDataExtension.h"
#include "sg/cSharedChannel.h"

#include <cstring>
#include <string>

// cActiveAnimIK's updates (lane 261123s).
//
// With a request (primary slot 10, 0xa00b60): for each IK chain of each valid target of the request's resource, the IK
// animation of the list that already drives a chain of that name (one without a request of its own, with channels) is
// held; else a new IK animation with a copy of the chain (names swapped when the request mirrors) is made, held and
// added to the list. Either way the animation is held once more and its chain set up from the target (SetupChain).
//
// Without a request (primary slot 12, 0xa012f0): the chain's joints found on the skeleton, then each joint from the end
// up to the root given its rotation outlet (found on the joint's node, or made) and a new rotation channel feeding it;
// then the chain's strategy sets the joints up.
//
// The request (Owner()) is a choreography request (cChoreoRequestAnim) reached through raw slots: 34 its resource, 46
// whether it mirrors (the chains' swapped names), and its cIGZUnknown (vbptr at +4, word 1). The animation list (the
// owner list) is reached through raw slots too: 14 the count, 5 element i (a cIActiveAnim face), 6 an animation added,
// 10 the skeleton.
//
// The skeleton (the animation list's slot 10) is an object of a class not identified yet; it is reached through raw
// slots, each naming its receiver: 52 the joint node of a name CRC, 25 an outlet handed to it, 28 the outlet the look-at
// follows, and its extension (the vbptr at +4, word 1) slot 18 its owner.
namespace nGZSceneDBAnim {

using nGZSceneGraph::cICompositionTreeNode;

namespace {
// The view of a joint node the update asks for (its cICompositionTreeNode slots are called on it).
constexpr uint32_t kIidJointNode = 0xe51c10f5;
constexpr uint32_t kIidOutletQ = 0xebb6bf80, kClsidOutletQ = 0x2bb6bfb3;
constexpr uint32_t kClsidUberQ = 0x0bb543a3, kIidUberQ = 0xac704952;
constexpr uint32_t kIidLookAt = 0x2fa18730; // the look-at animation's interface
constexpr uint32_t kSwitchedJoint = 0x42cd1793; // the joint whose new outlet is switched on (its slot 0 with 1)
constexpr uint32_t kAdditiveJoint = 0xe446cac7; // the joint whose channel is added as an additive layer
constexpr uint32_t kLayer = 8, kMode = 2;      // the channel's layer on the outlet, and its mode there
constexpr uint32_t kIidChoreoRequestAnim = 0xc9de69ad;               // the request's cIChoreoRequestAnim view
constexpr uint32_t kClsidActiveAnimIK = 0x3d558ff8;                  // cActiveAnimIK's class (made as cIActiveAnimIK)
constexpr uint32_t kClsidIKChain = 0x7d55b13e, kIidIKChain = 0x1d55b138;   // cIKChain, cIIKChain
constexpr uint32_t kClsidIKTarget = 0xeb2a8e03, kIidIKTarget = 0xeb2a8dfb; // cIKTarget, cIIKTarget
constexpr uint32_t kHeadChain = 0x833d8054; // the chain name CRC whose new chain gets the head's IK target and pole
constexpr uint32_t kClsidOutletXYZ = 0x4bb92ff3, kIidOutletXYZ = 0x4bb92fef; // cChannelUberOutletXYZ, its interface
constexpr uint32_t kClsidUberXYZ = 0x6bb93007, kIidUberXYZ = 0xcc70496e;     // cChannelUberXYZ, its interface
// The resource target channels' kinds SetupChain asks for (the target's slot 16): the chain's (by its name 9), the IK
// target's (by its name 6), the orientation's (a pair: names 3 and 4) and the position's and pole's.
constexpr uint32_t kKindItem = 0xe9c7f1ad, kKindIKTarget = 0xe9c7f1a6;
constexpr uint32_t kKindPair = 0x9b5b3506, kKindRotation = 0xfb5b3383;
constexpr uint32_t kRootTargetId = 0x6e80a11a; // FindIKTargetNode's id for a target at the node itself
constexpr int32_t kIkMode = 6;                 // the IK channels' mode (and their mode on the outlet)
constexpr uint32_t kKindFive = 5;              // the animation target kind whose position and pole channels follow
                                               // the skeleton

uint8_t *Bytes(void *p) { return static_cast<uint8_t *>(p); }
int32_t VbWord(const void *vbptr, int index) { return (*static_cast<const int32_t *const *>(vbptr))[index]; }

cIChannelUberOutlet *OutletFace(void *outlet)
{
    return static_cast<cIChannelUberOutlet *>(AsChoreoFace(outlet)->Base(2));
}

// A reference held by the update, released when it goes (its holder zeroed first by Drop).
struct NodeRef { // a joint node, released through its own slot 2
    cICompositionTreeNode *p = nullptr;
    NodeRef() = default;
    NodeRef(const NodeRef &) = delete;
    NodeRef &operator=(const NodeRef &) = delete;
    ~NodeRef()
    {
        if (p) p->Release();
    }
    void Drop()
    {
        if (cICompositionTreeNode *const old = p) {
            p = nullptr;
            old->Release();
        }
    }
};
// An object counted through its virtual base (its vbptr at +4, word 1: the cIGZUnknown): an outlet
// (cIChannelUberOutletQ), or the request's cIChoreoRequest view.
struct VirtualBaseRef {
    void *p = nullptr;
    VirtualBaseRef() = default;
    VirtualBaseRef(const VirtualBaseRef &) = delete;
    VirtualBaseRef &operator=(const VirtualBaseRef &) = delete;
    ~VirtualBaseRef()
    {
        if (p) Release();
    }
    void Drop()
    {
        if (p) {
            void *const old = p;
            p = nullptr;
            AsChoreoFace(old)->Unknown()->Release();
        }
    }
    void Release()
    {
        AsChoreoFace(p)->Unknown()->Release();
    }
};
// An IK animation's cIActiveAnimIK face, counted through its cIGZUnknown (a virtual base).
struct IkRef {
    cIActiveAnimIK *p = nullptr;
    IkRef() = default;
    IkRef(const IkRef &) = delete;
    IkRef &operator=(const IkRef &) = delete;
    ~IkRef()
    {
        if (p) static_cast<cIGZUnknown *>(p)->Release();
    }
    void Drop()
    {
        if (cIActiveAnimIK *const old = p) {
            p = nullptr;
            static_cast<cIGZUnknown *>(old)->Release();
        }
    }
};
// A chain or a chain target, counted through its own primary slots.
template <class T> struct PlainRef {
    T *p = nullptr;
    PlainRef() = default;
    PlainRef(const PlainRef &) = delete;
    PlainRef &operator=(const PlainRef &) = delete;
    ~PlainRef()
    {
        if (p) p->Release();
    }
    void Drop()
    {
        if (T *const old = p) {
            p = nullptr;
            old->Release();
        }
    }
};
template <class T> struct ChannelRef { // a new channel, released through its own slot 2
    T *p = nullptr;
    ChannelRef() = default;
    ChannelRef(const ChannelRef &) = delete;
    ChannelRef &operator=(const ChannelRef &) = delete;
    ~ChannelRef()
    {
        if (p) p->Release();
    }
    void Drop()
    {
        if (T *const old = p) {
            p = nullptr;
            old->Release();
        }
    }
};
using UberRef = ChannelRef<cChannelUberQ>; // a rotation channel

// A counted member of a new channel set: unchanged when it holds `value` already; else `value` counted (its slot 1),
// stored, and the old one released (its slot 2). The values are a resource target's channels and joint nodes.
void SetCounted(void *&member, void *value)
{
    void *const old = member;
    if (value == old) return;
    if (value) As<cIGZUnknown>(value)->AddRef();
    member = value;
    if (old) As<cIGZUnknown>(old)->Release();
}

// An outlet's word-2 face (cIChannelUberOutlet), counted for the caller (through its cIGZUnknown); null for none.
cIChannelUberOutlet *HeldFace(void *outlet)
{
    if (!outlet) return nullptr;
    cIChannelUberOutlet *const face = OutletFace(outlet);
    if (face) static_cast<cIGZUnknown *>(face)->AddRef();
    return face;
}

// A resource target's channel of a name CRC and kind, uncounted; null for none.
cISharedChannel *TargetChannel(ifaces::cIAnimTarget *target, uint32_t name, uint32_t kind)
{
    return static_cast<cISharedChannel *>(target->FindChannel(name, kind));
}
// The resource an animation target belongs to (its Owner()).
ifaces::cIAnimResourceConst *ResourceOf(ifaces::cIAnimTarget *target)
{
    return static_cast<ifaces::cIAnimResourceConst *>(target->Owner());
}

// A counted joint member set: unchanged when it holds `node` already; else `node` counted, stored, the old released.
void SetJoint(cICompositionTreeNode *&member, cICompositionTreeNode *node)
{
    cICompositionTreeNode *const old = member;
    if (node == old) return;
    if (node) node->AddRef();
    member = node;
    if (old) old->Release();
}

// Whether the animation drives the look-at outlet of the skeleton: true unless the one owner the animation has (the
// first from 0, with none after it) answers the look-at interface.
bool FollowsLookAt(cActiveAnimIK *ik)
{
    const int32_t index = ik->FindOwnerIndexFrom(0);
    if (index < 0 || ik->FindOwnerIndexFrom(index + 1) >= 0) return true;
    void *const owner = ik->OwnerList()->AtConst(index); // receiver: the animation list (element i)
    void *lookAt = nullptr;
    const bool isLookAt =
        AsChoreoFace(owner)->Unknown()->QueryInterface(kIidLookAt, &lookAt);
    if (lookAt) reinterpret_cast<cIGZUnknown *>(Bytes(lookAt) + VbWord(lookAt, 1))->Release(); // (vbptr at +0)
    return !isLookAt;
}

// A new chain's names: the resource chain's, each with its swapped twin exchanged when the request mirrors (in the
// image's order: the name, its twin, name 3, name 3's twin, name 5, name 5's twin).
void CopyChainNames(cIIKChain *to, cIIKChain *from, bool swapped)
{
    if (swapped) {
        to->SetNameCrc(from->GetSwappedNameCrc());
        to->SetSwappedNameCrc(from->GetNameCrc());
        to->SetName3Crc(from->GetSwappedName3Crc());
        to->SetSwappedName3Crc(from->GetName3Crc());
        to->SetName5Crc(from->GetSwappedName5Crc());
        to->SetSwappedName5Crc(from->GetName5Crc());
    } else {
        to->SetNameCrc(from->GetNameCrc());
        to->SetSwappedNameCrc(from->GetSwappedNameCrc());
        to->SetName3Crc(from->GetName3Crc());
        to->SetSwappedName3Crc(from->GetSwappedName3Crc());
        to->SetName5Crc(from->GetName5Crc());
        to->SetSwappedName5Crc(from->GetSwappedName5Crc());
    }
}
} // namespace

void cActiveAnimIK::UpdateWithOwner()
{
    auto *const resource =
        static_cast<ifaces::cIAnimResourceConst *>(static_cast<cIChoreoRequest *>(Owner())->Animation());
    if (!resource || !resource->TargetCount()) return;
    // The request's cIChoreoRequest view (the answer not checked) and whether it mirrors.
    VirtualBaseRef request;
    AsChoreoFace(Owner())->Unknown()->QueryInterface(kIidChoreoRequestAnim, &request.p);
    const bool swapped = static_cast<cIChoreoRequest *>(Owner())->IsMirrored(); // receiver: the request

    const int32_t targets = int32_t(resource->TargetCount());
    for (int32_t i = 0; i < targets; ++i) {
        ifaces::cIAnimTarget *const target = resource->GetTarget(i);
        if (!target->IsValidKind()) continue;
        const int32_t chains = int32_t(target->ChainsCount());
        for (int32_t j = 0; j < chains; ++j) {
            cIIKChain *const chain = static_cast<cIIKChain *>(target->ChainsAt(j));
            const uint32_t name = swapped ? chain->GetSwappedNameCrc() : chain->GetNameCrc();

            // An animation of the list without a request that drives a chain of this name and has channels. (The
            // last one asked stays held when none is.)
            IkRef ik;
            bool found = false;
            const int32_t count = OwnerList()->Count(); // receiver: the animation list
            for (int32_t k = 0; k < count; ++k) {
                if (OwnerList()->AtConst(k)->Owner()) continue;
                cIActiveAnim *const anim = OwnerList()->AtConst(k);
                ik.Drop();
                // The answer is not checked: an animation without a request in the list is an IK animation.
                static_cast<cIGZUnknown *>(anim)->QueryInterface(cIActiveAnimIK::kIid, reinterpret_cast<void **>(&ik.p));
                if (ik.p->Chain() && ik.p->Chain()->GetNameCrc() == name &&
                    static_cast<cIActiveAnim *>(ik.p)->ChannelCount() > 0) {
                    found = true;
                    break;
                }
            }

            if (found) {
                HeldRef held(static_cast<cIActiveAnim *>(ik.p));
                Held().push_back(held);
            } else {
                // None: a new IK animation, with a new chain named as the resource's.
                cIGZCOM *fw = GZCOM();
                ik.Drop();
                fw->GetClassObject(kClsidActiveAnimIK, cIActiveAnimIK::kIid,
                                                        reinterpret_cast<void **>(&ik.p)); // receiver: framework
                PlainRef<cIIKChain> newChain;
                fw = GZCOM();
                newChain.Drop();
                fw->GetClassObject(kClsidIKChain, kIidIKChain,
                                                        reinterpret_cast<void **>(&newChain.p)); // receiver: framework
                newChain.p->SetOwner(nullptr);
                newChain.p->SetRef(chain->GetRef());
                CopyChainNames(newChain.p, chain, swapped);
                if (chain->GetNameCrc() == kHeadChain) {
                    // The head's chain: a target named "head_ikctr", and the pole "head_ikpole". (The image builds
                    // both names in one cRZString: short enough for its own buffer.)
                    PlainRef<cIIKTarget> ikTarget;
                    fw = GZCOM();
                    ikTarget.Drop();
                    fw->GetClassObject(kClsidIKTarget, kIidIKTarget,
                                                            reinterpret_cast<void **>(&ikTarget.p)); // receiver: ditto
                    ikTarget.p->SetFlag(0);
                    std::string text = "head";
                    text += "_ikctr";
                    ikTarget.p->SetName5(text.c_str());
                    text = "head";
                    text += "_ikpole";
                    newChain.p->SetName7(text.c_str());
                    newChain.p->AddTarget(ikTarget.p);
                }
                ik.p->SetChain(newChain.p);
                {
                    HeldRef held(static_cast<cIActiveAnim *>(ik.p));
                    Held().push_back(held);
                }
                OwnerList()->Insert(static_cast<cIActiveAnim *>(ik.p), nullptr); // receiver: the animation list (add)
            }

            // Held once more, and its chain set up from the target.
            cIActiveAnim *const anim = static_cast<cIActiveAnim *>(ik.p);
            anim->SetHold(anim->IsActive() + 1);
            SetupChain(static_cast<cIChoreoRequestAnim *>(request.p), target, chain, ik.p);
        }
    }
}

void cActiveAnimIK::SetupChain(cIChoreoRequestAnim *rig, ifaces::cIAnimTarget *target, cIIKChain *chain,
                               cIActiveAnimIK *ik)
{
    // The request's cIChoreoRequest face: whether it mirrors, and its angle added to the resource's.
    auto *const request = static_cast<cIChoreoRequest *>(rig);
    const bool mirrored = request->IsMirrored() != 0;
    ifaces::cIAnimResourceConst *const resource = ResourceOf(target);
    const float requestAngle = request->Angle();
    const float angle = resource->RecordFloat1C() + requestAngle;
    // The chain's own channel of the target (by its name 9), when it has one.
    cISharedChannel *chainChannel = nullptr;
    if (chain->GetName9Crc()) chainChannel = TargetChannel(target, chain->GetName9Crc(), kKindItem);

    // The skeleton's node (its owner's joint node view), when the skeleton has an owner.
    NodeRef skeletonNode;
    // The animation list's owner is the choreography queue (cChoreoQueue attaches its handlers to its own face).
    cIChoreoQueue *const skeleton = static_cast<cIChoreoQueue *>(OwnerList()->Owner());
    if (skeleton && skeleton->GetOwner()) {
        cIGZUnknown *const owner = skeleton->GetOwner(); // asked again
        skeletonNode.Drop();
        owner->QueryInterface(kIidJointNode, reinterpret_cast<void **>(&skeletonNode.p));
    }
    // The chain's joint (by its name 8, swapped when mirrored): the pole's node. A chain naming a joint the skeleton
    // has not got (or with no skeleton) sets nothing up.
    cICompositionTreeNode *chainNode = nullptr;
    if (const uint32_t name = mirrored ? chain->GetSwappedName8Crc() : chain->GetName8Crc()) {
        if (!skeleton) return;
        chainNode = skeleton->IKTargetNode(static_cast<int32_t>(name));
        if (!chainNode) return;
    }

    bool poleDone = false; // the pole is set up once, from the first IK target with its channel
    // ORIGINAL-BUG: FindIKTargetNode writes the id only on some paths (no node, or a target whose name id is 0, leaves
    // it), and every found target reads it: the original then sees the last call's id, or, before any write, an
    // uninitialised stack word. Ours starts at 0 and keeps the last id the same way.
    uint32_t id = 0;
    cICompositionTreeNode *node = nullptr;
    nGZSceneGraph::cIBoneDataExtension *bone = nullptr;
    const int32_t links = int32_t(chain->GetTargetCount());
    for (int32_t i = 0; i < links; ++i) {
        cIIKTarget *const link = chain->GetTargetAt(i);
        void *boneRaw = nullptr;
        if (!nGZSceneGraph::FindIKTargetNode(skeletonNode.p, rig, link, &id, &node, &boneRaw)) continue;
        bone = static_cast<nGZSceneGraph::cIBoneDataExtension *>(boneRaw);
        // The IK target's own channel of the target (by its name 6), when it has one.
        cISharedChannel *linkChannel = nullptr;
        if (link->GetCrc6()) linkChannel = TargetChannel(target, link->GetCrc6(), kKindIKTarget);
        const bool atRoot = id == kRootTargetId;

        // Three passes: the orientation target (names 3 and 4), the position target (name 5), the pole (the chain's
        // name 7, on the chain's joint). Each: `ik`'s outlet, or a new one; then a new channel feeding it.
        for (int32_t pass = 0; pass < 3; ++pass) {
            cIChannelUberOutlet *outlet = nullptr; // counted
            uint32_t name = 0, second = 0, kind = 0;
            if (pass == 0) {
                link->GetName3(); // the names asked, not used
                link->GetName4();
                name = link->GetCrc3();
                second = link->GetCrc4();
                kind = kKindPair;
                outlet = HeldFace(ik->OrientationTarget());
            } else if (pass == 1) {
                link->GetName5();
                name = link->GetCrc5();
                kind = kKindRotation;
                outlet = HeldFace(ik->PositionTarget());
            } else {
                if (!poleDone) {
                    chain->GetName7();
                    name = chain->GetName7Crc();
                    kind = kKindRotation;
                    outlet = HeldFace(ik->PoleTarget());
                }
                node = chainNode; // (FindIKTargetNode sets it again for the next IK target)
            }
            if (name) {
                if (!outlet) {
                    // None yet: a new outlet from the framework, handed to `ik` as its target.
                    VirtualBaseRef made;
                    cIGZCOM *const fw = GZCOM();
                    made.Drop();
                    if (pass == 0) {
                        fw->GetClassObject(kClsidOutletQ, kIidOutletQ, &made.p); // receiver: framework
                        ik->SetOrientationTarget(made.p);
                    } else {
                        fw->GetClassObject(kClsidOutletXYZ, kIidOutletXYZ, &made.p); // ditto
                        if (pass == 1)
                            ik->SetPositionTarget(made.p);
                        else
                            ik->SetPoleTarget(made.p);
                    }
                    outlet = HeldFace(made.p);
                } else if (pass == 0) {
                    // `ik` has one: this animation's (not `ik`'s) target value applied to its channels.
                    ApplyOrientationTarget();
                } else if (pass == 1) {
                    ApplyPositionTarget();
                } else {
                    ApplyPoleTarget();
                }

                if (cISharedChannel *const channel = TargetChannel(target, name, kind)) {
                    // The target channel's flag (its slot 27): a layer of the outlet, else additive.
                    const bool asLayer = static_cast<uint8_t>(channel->ReplacesBase()) != 0;
                    ChannelRef<cChannelUberQ> rotation;
                    ChannelRef<cChannelUberXYZ> position;
                    cIGZCOM *const fw = GZCOM();
                    cChannelUber *uber;
                    if (pass == 0) {
                        rotation.Drop();
                        fw->GetClassObject(kClsidUberQ, kIidUberQ,
                                                                reinterpret_cast<void **>(&rotation.p)); // framework
                        uber = rotation.p;
                    } else {
                        position.Drop();
                        fw->GetClassObject(kClsidUberXYZ, kIidUberXYZ,
                                                                reinterpret_cast<void **>(&position.p)); // framework
                        uber = position.p;
                    }
                    uber->mode_ = kIkMode;
                    AddChannel(reinterpret_cast<cIGZUnknown *>(uber));
                    if (asLayer)
                        outlet->AddChannel(uber, request->Rank(), kIkMode);
                    else
                        outlet->AddAdditiveChannel(uber, request->Rank());
                    SetCounted(uber->ref20_, channel);
                    if (second) SetCounted(uber->ref48_, TargetChannel(target, second, kind));
                    // receiver of slot 8: the request (its primary vtable)
                    if (!node && (angle != 0.0f || rig->LocoRequest() != 0)) uber->axis24_ = 2;
                    SetCounted(uber->ref2c_, chainChannel);
                    uber->flag30_ = 1;
                    if (pass == 2)
                        poleDone = true;
                    else
                        SetCounted(uber->ref4c_, linkChannel);
                    if (target->Kind() == kKindFive && pass != 0 && !node && asLayer) {
                        uber->raw88_ = skeleton;
                        uber->i94_ = 2;
                        uber->i98_ = 1;
                        uber->f9c_ = 1.0f;
                        uber->fa0_ = -1.0f;
                        uber->fa4_ = ResourceOf(target)->RecordFloat38();
                    }
                    if (mirrored) {
                        // The bone's mirror axis (none without a node or bone data).
                        int32_t axis = 0;
                        if (node && bone) axis = bone->GetAxisM();
                        uber->flag8c_ = 1;
                        uber->index90_ = axis;
                    }
                    if (node) {
                        SetCounted(uber->ref68_, node);
                        SetCounted(uber->ref64_, skeletonNode.p);
                        // At the root: the request's slot 6 (0) block, 28 bytes (receiver: the request).
                        if (atRoot) std::memcpy(&uber->placement_, rig->TargetTransform(0), sizeof(uber->placement_));
                    }
                    if ((!node || atRoot) && asLayer) {
                        uber->flagAC_ = 1;
                        uber->flagAD_ = 1;
                        const uint32_t rawA8 = rig->LocoRequest();
                        std::memcpy(&uber->rawA8_, &rawA8, sizeof(uber->rawA8_));
                    }
                } // (the position channel released, then the rotation channel)
            }
            if (outlet) static_cast<cIGZUnknown *>(outlet)->Release();
        }
    }
}

void cActiveAnimIK::UpdateWithoutOwner()
{
    // The animation list's owner is the choreography queue.
    cIChoreoQueue *const skeleton = static_cast<cIChoreoQueue *>(OwnerList()->Owner());
    NodeRef skeletonNode;
    cIGZUnknown *const owner = skeleton->GetOwner();
    if (!owner->QueryInterface(kIidJointNode, reinterpret_cast<void **>(&skeletonNode.p))) return;

    // The chain's root and end joints, by their name CRCs (the chain's name is asked first and not used). The root's
    // CRC also picks how every joint's new outlet and channel are set up below.
    mChain->GetName();
    const uint32_t rootCrc = mChain->GetName3Crc();
    SetJoint(mRootJoint, skeleton->IKTargetNode(static_cast<int32_t>(rootCrc)));
    if (!mRootJoint) return;
    SetJoint(mEndJoint, skeleton->IKTargetNode(static_cast<int32_t>(mChain->GetName5Crc())));
    if (!mEndJoint) return;

    const bool followsLookAt = FollowsLookAt(this);

    // From the end joint up to the root (each joint's parent, asked before the joint's node is let go; no other way
    // out of the loop).
    for (cICompositionTreeNode *joint = mEndJoint;;) {
        NodeRef node;
        if (joint->QueryInterface(kIidJointNode, reinterpret_cast<void **>(&node.p)) &&
            nGZSceneGraph::GetNodeTag(node.p)) {
            // The node's rotation outlet the skeleton made (its tag the skeleton).
            VirtualBaseRef outlet;
            for (nGZSceneGraph::cIExtension *e = node.p->GetFirstExtension(); e; e = e->GetNext()) {
                outlet.Drop();
                if (e->QueryInterface(kIidOutletQ, &outlet.p) &&
                    OutletFace(outlet.p)->GetTag() == skeleton)
                    break;
            }
            // ORIGINAL-BUG: a last extension that answers the outlet's interface but is the wrong skeleton's leaves
            // its outlet held, and the update uses it as if it were found.
            if (!outlet.p) {
                // None: a new outlet from the framework, at the node's depth under the skeleton's node, handed to the
                // skeleton and attached to the node.
                cIGZCOM *const fw = GZCOM();
                outlet.Drop();
                fw->GetClassObject(kClsidOutletQ, kIidOutletQ, &outlet.p); // receiver: framework
                OutletFace(outlet.p)->SetNodeDepth(node.p, skeletonNode.p);
                if (rootCrc == kSwitchedJoint) static_cast<cIChannelUberOutletQ *>(outlet.p)->SetApplyAdditiveWithoutSample(1);
                skeleton->AddQueued(OutletFace(outlet.p));
                node.p->AddExtension(OutletFace(outlet.p)->GetExtension());
            }
            if (followsLookAt) skeleton->InsertRaw(OutletFace(outlet.p));

            // A new rotation channel (mode 2) at the front of the animation's channels, feeding the outlet.
            UberRef uber;
            cIGZCOM *const fw = GZCOM();
            uber.Drop();
            fw->GetClassObject(kClsidUberQ, kIidUberQ, reinterpret_cast<void **>(&uber.p));
            uber.p->mode_ = 2;
            InsertChannelFront(reinterpret_cast<cIGZUnknown *>(uber.p));
            cIChannelUberOutlet *const face = OutletFace(outlet.p);
            if (rootCrc == kAdditiveJoint)
                face->AddAdditiveChannel(uber.p, kLayer);
            else
                face->AddChannel(uber.p, kLayer, kMode);
            // The channel's node (counted).
            cChannelUberQ *const channel = uber.p;
            void *const old = channel->ref150_;
            if (node.p != old) {
                if (node.p) node.p->AddRef();
                channel->ref150_ = node.p;
                if (old) As<cIGZUnknown>(old)->Release();
            }
            // At the root: the channel, the outlet and the node let go, in that order, and the loop ends.
            if (node.p == mRootJoint) break;
        }
        joint = joint->GetParent();
    }

    // The strategy sets the joints up (through the cIActiveAnimIK face, as the image asks it).
    cIActiveAnimIK *const ik = this;
    static_cast<cIIKStrategy *>(ik->Chain()->GetRef())->SetupJoints(ik);
}

} // namespace nGZSceneDBAnim
