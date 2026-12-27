// nTSSG::cAnimatable's reach primitive (primary slot 34, 0x27aae0). See sg/AnimatableReach.h.
#include "sg/AnimatableReach.h"

#include "compgeom/CompGeom.h"
#include "compgeom/Matrix4.h"
#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TokenStringOwner.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "misc/Quaternion.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGUtilities.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SgSystemService.h"
#include "sg/cAnimResourceConst.h"
#include "ifaces/cIAnimFadeCurve.h"
#include "ifaces/cIAnimTarget.h"
#include "ifaces/cIEventKeyList.h"
#include "ifaces/cIStringPool.h"
#include "ifaces/cITimingValue.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObjectSlotEntry.h"
#include "ifaces/cTSSlotObject.h"
#include "sg/cEventKey.h"
#include "sg/cEventKeyList.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cObject.h"
#include "simantics/PrimMid.h"
#include "simantics/SimGeometry.h"
#include "ts/cTSString.h"
#include "world/WorldTileMath.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace nTSSG {
namespace {

using namespace playback;
using nGZCompGeom::RigidTransform3;
using Op = ReachOperands;
using Members = AnimatableReachMembers;

// Interface and class ids.
constexpr uint32_t kSceneNodeClass = 0xfa1c39f7;  // with kModelIid: the sim's model; with kNodeIid: a container's node
constexpr uint32_t kModelIid = 0x1a34f3f4;
constexpr uint32_t kNodeIid = 0xfa1c39ed;
constexpr uint32_t kCurveClass = 0x8b969d64, kCurveIid = 0x8b969d59;
constexpr uint32_t kIkBlenderClass = 0xeba2bdec, kBlenderClass = 0x29d10617, kBlenderIid = 0x3b4265f2;
constexpr uint32_t kTrackClass = 0x09d0ce69, kIidTrack = cIAnimRequest::kIid; // nTSSG::cAnimRequest
constexpr uint32_t kTimingIid = 0x4c47e8b2, kTimingIid2 = 0xfb5b3383, kTimingValueIid = 0x7d35d70a;

// String tables (cTSString): the reset poses' fallback table, the approaches' table and its default group.
constexpr uint16_t kPoseTable = 0x86, kApproachTable = 0x92;
constexpr uint32_t kApproachGroup = 0x7fd46cd0, kStringResource = 0x2026960b;

// Thrown codes and track states.
constexpr int16_t kErrorNoSimObject = 0x69, kErrorNoModel = 0x42, kErrorNoAnimated = 0x41, kErrorBadSlot = 0x1b,
                  kErrorNameRefused = 0x73, kErrorNoApproach = 0x71, kErrorNoEvent = 0x6e;
constexpr int32_t kTrackObjectGone = -0x63, kTrackLost = -0x95, kStateTaking = 0x65, kStatePutting = 0x66;

// The reach's track kinds and the follow-through's endless length.
constexpr uint32_t kKindApproach = 2, kKindReach = 3, kKindFollow = 5;
constexpr float kEndless = 2147483392.0f;

// An interface's virtual-base word 2 (the model's scene node, an attached animation's controller).
uint8_t *Vb2(void *face) { return ThroughVbTable(Bytes(face) + 4, 2); }

// The faces the reach asks: simulator objects (the target, its container, the owner), the tree's stack frame, the
// object table, the model's scene node, a container's cIObject node and the animations found.
ifaces::cTSObject *Obj(void *p) { return As<ifaces::cTSObject>(p); }
ifaces::cTSTreeStackElem *Frame(void *sim) { return As<ifaces::cTSTreeStackElem>(sim); }
ifaces::GscObjectTable *Table(void *objects) { return As<ifaces::GscObjectTable>(objects); }
nGZSceneGraph::cICompositionTreeNode *ModelNode(void *model) { return As<nGZSceneGraph::cICompositionTreeNode>(Vb2(model)); }
cIObject *NodeObject(void *node) { return As<cIObject>(node); }
nGZSceneDBAnim::cIAnimResource *Anim(void *anim) { return As<nGZSceneDBAnim::cIAnimResource>(anim); }
nGZSceneDBAnim::cIEventKeyList *Events(void *events) { return As<nGZSceneDBAnim::cIEventKeyList>(events); }

// A node's world transform (cRigidTransform, by value) as the reach's RigidTransform3.
static_assert(sizeof(RigidTransform3) == sizeof(nGZSceneGraph::cRigidTransform), "transform layouts");
void WorldOf(nGZSceneGraph::cICompositionTreeNode *node, RigidTransform3 *out)
{
    const nGZSceneGraph::cRigidTransform world = node->GetWorldTransform();
    std::memcpy(out, &world, sizeof *out);
}

// The sim's two target ids (its person face keeps the low words), cleared.
void ClearTargets(void *simObject)
{
    As<ifaces::cITSPerson>(simObject)->SetTargetObjectId(0xffffu);
    As<ifaces::cITSPerson>(simObject)->SetTargetContainerId(0xffffu);
}

// The frame's three identifying words (`sim` is the cTSTreeStackElem the primitive runs on: GetWord1a, GetTreeId and
// GetNodeIndex, asked in that order). The track report and track slot 57 take them as their last three arguments, node
// index first; the first two are widened from their low 16 bits (cwde), the node index zero-extended.
struct FrameKey {
    uint32_t callerFrame, treeId, node;
};
FrameKey FrameKeyOf(void *sim)
{
    FrameKey k;
    k.callerFrame = uint32_t(int32_t(int16_t(Frame(sim)->GetWord1a())));
    k.treeId = uint32_t(int32_t(int16_t(Frame(sim)->GetTreeId())));
    k.node = Frame(sim)->GetNodeIndex();
    return k;
}

// A string table entry (cTSString) assigned to `to`.
void AssignTableString(cRZString &to, uint32_t table, uint32_t entry, uint32_t group)
{
    Unconstructed<cTSString> s;
    s.mValue.Construct(uint16_t(table), uint16_t(entry), group, 1, kStringResource);
    to.mString = s.mValue.mString.mString;
    s.mValue.Destruct();
}

// An object definition's string group (its string owner or semi-global owner, then GetPrivateGroup).
uint32_t GroupOf(ifaces::TokenStringOwner *source) { return source->GetPrivateGroup(); }

// `name` appended to `look`, without its three-letter prefix and dash when it has one.
void AppendStageName(cRZString &look, cRZString &name)
{
    if (name.Find("-", 0, true) == 3)
        look.Append(name.ToChar() + 4, name.Strlen() - 4);
    else
        look.Append(*name.AsInterface());
}

} // namespace

// The reach's strings, in the original's construction order: the track report, the looked-up name (and the sim
// object's name for it), the reach's first and second animation names, the reset pose, the reset pose's refusal
// scratch and the approach track's name.
struct ReachNames {
    cRZString report, name, aux, first, second, reset, resetScratch, keptName;
};

// Plain data shared across the phases of starting a reach.
struct ReachState {
    enum Found { kFound, kNoTarget, kInHand };

    void *sim;
    const uint8_t *op;
    void *simObject;
    void *model;
    void *animated;
    FaceRef &track; // the newest track made (the caller's kept track)
    void *objects;  // the object table (the cached singleton's slot 26)
    uint32_t id;
    uint32_t side;

    // FindTarget.
    void *targetObj = nullptr;
    void *container = nullptr;
    int32_t slotIndex = 0;
    bool isFrom = false;
    void *slotObj = nullptr;
    void *namedNode = nullptr;
    cRZString where;
    FaceRef node;

    // PlaceTarget: the target relative to the sim.
    RigidTransform3 composed{};
    RigidTransform3 rel{};
    float yaw = 0, height = 0, dist = 0;

    // ChooseNames and the stages.
    uint32_t firstId = 0, secondId = 0;
    bool hasSecond = false;
    uint32_t event[2] = {0, 0};
    float hold = 0.0f;
    float approachLength = 0.0f;
    float eventTime = -1.0f;
    uint32_t animId = 1;
    uint32_t tick = 0;

    ReachState(void *s, const uint8_t *p, void *so, void *m, void *a, FaceRef &t, void *objs, uint32_t i, uint32_t sd)
        : sim(s), op(p), simObject(so), model(m), animated(a), track(t), objects(objs), id(i), side(sd)
    {
    }
};

uint32_t cAnimatable::ReachNameId(const char *name, cRZString &parsed)
{
    return uint32_t(OwnFace()->ParseAnimSpec(name, parsed.AsInterface()));
}

// Phase 1: the target (from the operands), the container (or none for the floor), the slot, and `where`.
int32_t cAnimatable::ReachFindTarget(ReachState &r)
{
    ifaces::cTSObject *const ownerSim = OwnerSim();
    const int32_t target = int16_t(ownerSim->GetTreeSim()->ReadOperand(
        uint32_t(r.op[Op::kTargetScope]), uint32_t(Load16(r.op + Op::kTargetId)), nullptr, nullptr, nullptr, 0u, 0u));
    const uint8_t mode = r.op[Op::kMode];
    r.isFrom = mode == 0;
    if (r.isFrom) {
        // Taking: the target where it lies, in its container's slot.
        r.targetObj = Table(r.objects)->FindObject(target);
        if (!r.targetObj) {
            ClearTargets(r.simObject);
            return ReachState::kNoTarget;
        }
        r.container = Obj(r.targetObj)->GetLinkedObject();
        r.slotIndex = Obj(r.targetObj)->GetContainerSlot();
        r.where.Sprintf("from ");
        if (r.container == OwnerSim() && uint32_t(r.slotIndex) == r.side) {
            ClearTargets(r.simObject);
            return ReachState::kInHand;
        }
    } else {
        // Putting: the held object into a container's slot (mode 1) or on the floor.
        r.targetObj = OwnerSim()->GetSlotObject(int32_t(r.side));
        if (!r.targetObj) {
            ClearTargets(r.simObject);
            return ReachState::kNoTarget;
        }
        if (mode == 1) r.container = Table(r.objects)->FindObject(target);
        r.slotIndex = (r.op[Op::kFlags] & 1) ? StackShort(0) : int32_t(r.op[Op::kSlotIndex]);
        r.where.Sprintf("on ");
    }
    As<ifaces::cITSPerson>(r.simObject)->SetTargetObjectId(uint32_t(Obj(r.targetObj)->GetObjectId()));
    if (r.container) As<ifaces::cITSPerson>(r.simObject)->SetTargetContainerId(uint32_t(Obj(r.container)->GetObjectId()));

    if (!r.container) {
        r.where.mString.append("floor");
        return ReachState::kFound;
    }
    Obj(r.container)->QueryModelInterface(kSceneNodeClass, kNodeIid, r.node.Out());
    if (r.slotIndex < 0 || r.slotIndex >= int32_t(Obj(r.container)->GetSlotCount())) {
        ClearTargets(r.simObject);
        Fail(kErrorBadSlot);
    }
    r.slotObj = As<ifaces::cTSObjectSlotEntry>(Obj(r.container)->GetSlot(r.slotIndex))->GetKey();
    cRZString slotName;
    if (As<ifaces::cTSSlotObject>(r.slotObj)->GetFlags() & 0x20000) {
        // A named slot: its node in the container's model.
        Obj(r.container)->GetSlotName(r.slotObj, 0u, &slotName, 1u);
        r.namedNode = NodeObject(r.node.p)->FindNamedNode(slotName.ToChar());
    }
    cRZString text;
    text.Sprintf("s#%1d (%s) in %s", r.slotIndex, slotName.ToChar(), Obj(r.container)->GetName());
    r.where.mString.append(text.ToChar());
    return ReachState::kFound;
}

// Phase 2: where the target lies (a named slot's node, a slot's offset, the target itself, or a floor tile ahead of
// the sim), relative to the sim: the composed transform, its yaw, height and planar distance.
void cAnimatable::ReachPlaceTarget(ReachState &r)
{
    RigidTransform3 actor;
    WorldOf(ModelNode(r.model), &actor);
    RigidTransform3 placement;
    if (r.namedNode) {
        const nGZSceneGraph::cRigidTransform world = As<cIObject>(r.namedNode)->GetWorldTransform();
        std::memcpy(&placement, &world, sizeof(placement));
    } else if (r.slotObj) {
        RigidTransform3 frame;
        WorldOf(NodeObject(r.node.p), &frame);
        float offset[3];
        Obj(r.container)->GetSlotOffset(offset, uint32_t(r.slotIndex));
        frame.RotateVector(offset);
        placement.translation.x = frame.translation.x + offset[0];
        placement.translation.y = frame.translation.y + offset[1];
        placement.translation.z = frame.translation.z + offset[2];
        const int32_t facing = Obj(r.container)->GetSlotFacing(r.slotObj, 0u);
        const uint16_t notch =
            uint16_t(uint16_t(worldmath::FacingPtrToNotch(&facing)) + int16_t(Obj(r.container)->GetAttribute(1u)));
        simgeom::NotchQuaternion(placement.rotation, notch);
    } else if (r.isFrom) {
        float at[3];
        worldmath::WithGroundHeight(&placement.translation.x,
                                    static_cast<float *>(Obj(r.targetObj)->GetDefinitionKey(at)));
        simgeom::NotchQuaternion(placement.rotation, Obj(r.targetObj)->GetAttribute(1u));
    } else {
        // The floor: the tile 0.7 ahead of the sim, the object turned to the nearest notch the object allows.
        float ahead[3] = {0.0f, 0.7f, 0.0f};
        simgeom::RotateByQuaternion(ahead, actor.rotation);
        float position[3];
        position[0] = actor.translation.x + ahead[0];
        position[1] = ahead[1] + actor.translation.y;
        // ORIGINAL-BUG: the level (the sim object's slot 36, less one) is stored as integer bits in the float z.
        const int32_t level = int32_t(OwnerSim()->GetCategory()) - 1;
        std::memcpy(&position[2], &level, 4);
        float centre[3];
        worldmath::PositionToTileCentre(centre, position);
        worldmath::WithGroundHeight(&placement.translation.x, centre);
        const int32_t angle = worldmath::AngleToNotch(Atan2Float(-ahead[0], ahead[1]));
        uint16_t notch = uint16_t(angle - 4);
        const int32_t step = int16_t(Obj(r.targetObj)->GetAttribute(0x17u));
        if (step != 0 && int32_t(int16_t(angle - 4)) % step != 0) notch = uint16_t(angle - 3);
        simgeom::NotchQuaternion(placement.rotation, notch);
    }

    RigidTransform3 inverse = actor;
    inverse.Invert();
    r.composed = placement;
    r.composed.Compose(&inverse);
    r.rel = r.composed;
    float euler[3];
    nGZCompGeom::QuaternionToEulerAngles(euler, r.rel.rotation);
    r.yaw = euler[2];
    r.height = r.rel.translation.z;
    r.dist = float(std::sqrt(double(r.rel.translation.y * r.rel.translation.y + r.rel.translation.x * r.rel.translation.x + 0.0f)));
}

// The reset pose's name: the generic pose (flag 0x10), else the target definition's table entry, tried in its own
// string table and then the pose table, through its group and then its fallback definition's group.
void cAnimatable::ReachResetPoseName(ReachState &r, cRZString &resetName)
{
    if (r.op[Op::kFlags] & 0x10) {
        resetName.mString.assign("o-generic-resettozero-pose");
        return;
    }
    ifaces::TokenObjectInfo *const def = Obj(r.targetObj)->GetObjectInfo();
    void *const tableOwner = (r.op[Op::kFlags] & 4) ? r.simObject : nullptr;
    const uint32_t entry = uint32_t(Load16(r.op + Op::kResetEntry)) + 1;
    uint32_t group = GroupOf(def->GetStringOwner());
    AssignTableString(resetName, def->GetAnimTableFor(tableOwner), entry, group);
    if (resetName.Strlen() != 0) return;
    group = GroupOf(def->GetStringOwner());
    AssignTableString(resetName, kPoseTable, entry, group);
    if (resetName.Strlen() != 0 || !def->GetSemiGlobalOwner()) return;
    group = GroupOf(def->GetSemiGlobalOwner());
    AssignTableString(resetName, def->GetAnimTableFor(tableOwner), entry, group);
    if (resetName.Strlen() != 0) return;
    group = GroupOf(def->GetSemiGlobalOwner());
    AssignTableString(resetName, kPoseTable, entry, group);
}

// The approach stage's animation: its table entry (chosen by own slot 35 from the target's height, distance and
// direction, or the operand), in the container definition's groups or the approaches' default group.
void cAnimatable::ReachApproachName(ReachState &r, cRZString &stageName)
{
    uint32_t entry;
    float nextHold = 0.0f;
    if (!(r.op[Op::kFlags] & 8)) {
        entry = OwnFace()->BandCode(r.height, r.dist, uint8_t(r.isFrom));
        nextHold = r.hold - 0.125f;
    } else {
        entry = r.op[Op::kApproachEntry];
    }
    entry += 1;
    r.hold = nextHold;
    cRZString approach;
    cRZString &name = approach;
    if (!r.container) {
        AssignTableString(name, kApproachTable, entry, kApproachGroup);
    } else {
        ifaces::TokenObjectInfo *const def = Obj(r.container)->GetObjectInfo();
        AssignTableString(name, kApproachTable, entry, GroupOf(def->GetStringOwner()));
        if (name.Strlen() == 0) {
            if (def->GetSemiGlobalOwner())
                AssignTableString(name, kApproachTable, entry, GroupOf(def->GetSemiGlobalOwner()));
            if (name.Strlen() == 0) AssignTableString(name, kApproachTable, entry, kApproachGroup);
        }
    }
    r.animId = ReachNameId(name.ToChar(), stageName);
}

// One stage: 0 the positioning pass (its hold time only), 1 the approach, 2 the transition, 3 the reach, 4 the
// follow-through (the second name).
void cAnimatable::ReachStage(ReachState &r, int stage, ReachNames &names)
{
    cRZString stageNameLocal;
    cRZString &stageName = stageNameLocal;
    uint32_t kind = kKindReach;
    switch (stage) {
    case 0:
        stageName.Copy(*names.first.AsInterface());
        stageName.mString.append("-iktransjig");
        break;
    case 1:
        kind = kKindApproach;
        ReachApproachName(r, stageName);
        break;
    case 2:
        stageName.Copy(*names.first.AsInterface());
        stageName.mString.append("-iktransjig");
        r.animId = r.firstId;
        break;
    case 3:
        stageName.Copy(*names.first.AsInterface());
        r.animId = r.firstId;
        break;
    default:
        kind = kKindFollow;
        stageName.Copy(*names.second.AsInterface());
        r.animId = r.secondId;
        break;
    }
    if (r.animId == 0) {
        ClearTargets(r.simObject);
        Fail(kErrorNameRefused);
    }

    // The animation: looked up by the prefixed name, then by the fallback prefix.
    cRZString prefix, fallback, look;
    FaceRef anim;
    OwnFace()->InteractionPrefixes(0, prefix.AsInterface(), fallback.AsInterface());
    look.mString = prefix.mString;
    AppendStageName(look, stageName);
    As<ifaces::cITSSGSystem>(GetCachedStateService())
        ->FindAnimation(const_cast<char *>(look.ToChar()), anim.Out(), 0);
    if (!anim.p && fallback.Strlen() != 0) {
        look.Copy(*fallback.AsInterface());
        AppendStageName(look, stageName);
        As<ifaces::cITSSGSystem>(GetCachedStateService())
            ->FindAnimation(const_cast<char *>(look.ToChar()), anim.Out(), 0);
    }

    const char *trackType = nullptr;
    if (stage > 0) {
        // The track list's record of the stage.
        cRZString &report = names.report;
        report.Sprintf("%s: %s %s", look.ToChar(), Obj(r.targetObj)->GetName(), r.where.ToChar());
        trackType = kind == kKindApproach ? "rsm" : kind == kKindReach ? "rom" : "roh";
        if (r.animId == 1) r.animId = (stage == 4 || (anim.p && Anim(anim.p)->FindTargetByKindConst(2u, 0))) ? 3 : 2;
        const char *tag = nGZSceneGraph::GetNodeTag(r.model ? ModelNode(r.model) : nullptr);
        if (!tag) tag = "";
        uint8_t validTargets = 0, kind8Targets = 0, kind7Targets = 0, kind9Targets = 0;
        uint8_t chainMatch0 = 0, chainMatch1 = 0, chainMatch2 = 0, headerFlag0 = 0;
        uint32_t animEventCount = 0;
        if (void *const a = anim.p) {
            validTargets = uint8_t(Anim(a)->CountValidTargets());
            kind8Targets = uint8_t(Anim(a)->CountTargetsOfKind(8u));
            kind7Targets = uint8_t(Anim(a)->CountTargetsOfKind(7u));
            kind9Targets = uint8_t(Anim(a)->CountTargetsOfKind(9u));
            chainMatch0 = Anim(a)->AnyTargetChainMatches(0u);
            chainMatch1 = Anim(a)->AnyTargetChainMatches(1u);
            chainMatch2 = Anim(a)->AnyTargetChainMatches(2u);
            headerFlag0 = Anim(a)->HeaderFlagBit0();
            if (Anim(a)->EventChannelConst()) animEventCount = Events(Anim(a)->EventChannelConst())->Count();
        }
        const FrameKey key = FrameKeyOf(r.sim);
        Tracks()->QueueEvent(report.ToChar(), tag, Frame(r.sim), OwnerSim(), int32_t(r.tick), 0,
                             uint32_t(anim.p != nullptr), 1u, r.side, trackType, int32_t(r.animId), 1u, 1u, 0u, 1u,
                             uint32_t(validTargets), uint32_t(kind8Targets), uint32_t(kind7Targets),
                             uint32_t(kind9Targets), uint32_t(headerFlag0), uint32_t(chainMatch0),
                             uint32_t(chainMatch1), uint32_t(chainMatch2), animEventCount, 0u, 0u, -1,
                             int32_t(key.node), int32_t(key.treeId), int32_t(key.callerFrame));
    }
    if (!anim.p) {
        if (stage == 1) {
            ClearTargets(r.simObject);
            Fail(kErrorNoApproach);
        }
        return;
    }

    // The placement: the target's transform turned by the animation's own yaw against the target's.
    float fadeIn = 0.0f, fadeOut = 0.0f, length = 0.0f;
    int32_t start = 0;
    int32_t end = 1;
    const RigidTransform3 *ik = nullptr;
    RigidTransform3 xf = r.rel;
    {
        const float angle = Anim(anim.p)->TurnAngle() - r.yaw;
        const double half = double(angle * 0.5f);
        const float s = float(std::sin(half));
        const float c = float(std::cos(half));
        math::Quaternion turn{s * 0.0f, s * 0.0f, s * 1.0f, c};
        math::Quaternion relRot{};
        std::memcpy(&relRot, r.rel.rotation, sizeof(relRot));
        turn.PreMultiplyNormalised(&relRot);
        std::memcpy(xf.rotation, &turn, sizeof xf.rotation);
    }

    switch (stage) {
    case 0: {
        if (void *const p = Anim(anim.p)->FindTargetByKindConst(3u, 0)) {
            if (void *const timing = As<ifaces::cIAnimTarget>(p)->FindChannelConst(kTimingIid, kTimingIid2)) {
                PlainRef value;
                if (As<cIGZUnknown>(timing)->QueryInterface(kTimingValueIid, &value.p) &&
                    As<ifaces::cITimingValue>(value.p)->HasChannel(2u) != 0)
                    r.hold = As<ifaces::cITimingValue>(value.p)->GetValue(0u, 2u);
            }
        }
        return;
    }
    case 1: {
        length = Anim(anim.p)->Word0AsFloat();
        r.approachLength = length;
        if (void *const events = Anim(anim.p)->EventChannelConst()) {
            const int32_t i = As<ifaces::cIEventKeyList>(events)->FindEventIndex(0x3edu, "event", 0u, 0u, 0u);
            if (i != -1) r.eventTime = As<nGZSceneDBAnim::cIEventKey>(Events(events)->GetAt(uint32_t(i)))->GetTime();
        }
        if (r.eventTime < 0.0f) {
            ClearTargets(r.simObject);
            Fail(kErrorNoEvent);
        }
        start = 0;
        fadeIn = kShortFade;
        if (length < 466.66666f) fadeIn = length * 0.5f;
        fadeOut = fadeIn;
        ik = &xf;
        break;
    }
    case 2: {
        const float h = 0.0f > r.hold ? 0.0f : (0.2f < r.hold ? 0.2f : r.hold);
        r.hold = h;
        const float f = (h / 0.2f) * 0.33f + 0.17f;
        fadeIn = f * r.eventTime - 25.0f;
        start = int32_t((1.0f - f) * r.eventTime);
        fadeOut = (r.approachLength - r.eventTime) * f - 25.0f;
        length = fadeOut + fadeIn + 50.0f;
        end = int32_t(int64_t(length));
        ik = &xf;
        break;
    }
    case 3: {
        if (!r.isFrom) {
            start = 0;
            fadeIn = kShortFade;
            fadeOut = (r.approachLength - r.eventTime) * 0.23f;
            length = fadeOut + r.eventTime;
            if (fadeOut + kShortFade > length) {
                fadeIn = length * 0.5f;
                fadeOut = fadeIn;
            }
        } else {
            start = int32_t(r.eventTime * 0.6f);
            fadeIn = r.eventTime * 0.4f - 50.0f;
            fadeOut = kShortFade;
            length = (r.approachLength - float(start)) - kShortFade;
            if (!r.hasSecond) length += kShortFade;
            if (fadeIn + 50.0f + kShortFade > length) fadeOut = (length - fadeIn) - 25.0f;
        }
        end = int32_t(int64_t(length));
        ik = &xf;
        break;
    }
    default: {
        if (!r.isFrom) {
            // Putting down: the side's held-object tracks fade out instead.
            cIAnimatable *const list = Tracks();
            for (cIAnimRequest *p = list->Find(3, int32_t(r.side), 0); p;) {
                const int32_t i = list->IndexOf(p);
                if (p->GetChoreoRequest())
                    nGZSceneGraph::StartControllerBlend(r.tick, p->GetChoreoRequest(), 2, kShortFade, 0, 0.0f);
                p = list->Find(3, int32_t(r.side), i + 1);
            }
            return;
        }
        fadeIn = kShortFade;
        end = -1;
        start = int32_t((r.approachLength - kShortFade) - kShortFade);
        fadeOut = 0.0f;
        length = kEndless;
        ik = nullptr;
        break;
    }
    }

    // The fade curve, the blender and the attached animation.
    FaceRef curve, blender, attached;
    GZCOM()->GetClassObject(kCurveClass, kCurveIid, curve.Out());
    As<ifaces::cIAnimFadeCurve>(curve.p)->Setup(1u, 0u, 0u, 1.0f, 0.001f, fadeIn, fadeOut, length, 0u, 0u, 0u, 0u, 0u);
    GZCOM()->GetClassObject(stage == 1 ? kIkBlenderClass : kBlenderClass, kBlenderIid, blender.Out());
    {
        cIGZUnknown *const parentNode = OwnerObject()->GetParent();
        const auto localTransform = std::bit_cast<RigidTransform3>(OwnerObject()->GetLocalTransform());
        nGZSceneGraph::AttachAnimation(&attached.p, r.animated, r.model ? Vb2(r.model) : nullptr, ik, anim.p,
                                       int32_t(r.tick), int32_t(r.tick) + start, 0.0f, 1.0f, 5, kind, 0.001f, curve.p,
                                       r.side, uint32_t(end), 1.0f, 0.0f, &localTransform, parentNode,
                                       blender.p, 0, 1);
    }
    OwnerSim()->SetWalkPending(1);

    // The stage's track.
    GZCOM()->GetClassObject(kTrackClass, kIidTrack, r.track.Out());
    // The track is the director's animation request (nTSSG::cIAnimRequest, sg/cIAnimRequest.h).
    cIAnimRequest *const t = static_cast<cIAnimRequest *>(r.track.p);
    t->SetFlags(r.id + uint32_t(stage) * 2 - 2);
    t->SetAnimName(names.report.ToChar());
    t->SetTag(trackType);
    t->SetRequestKind(8);
    t->SetAnimType(int32_t(r.animId));
    t->SetChoreoRequest(
        reinterpret_cast<nGZSceneDBAnim::cIChoreoRequest *>(attached.p ? Vb2(attached.p) : nullptr));
    t->SetStackObjectId(int16_t(Frame(r.sim)->GetStackObjectId()));
    t->SetBehaviorGuid(int32_t(As<ifaces::cTSBehavior>(Frame(r.sim)->GetOwner())->GetOwner()));
    t->SetEventTree(0);
    t->SetInterruptible(false);
    t->SetSpeedFactor(0.0f);
    t->SetBlendIn(true);
    t->SetBlendOut(true);
    const int32_t containerId = r.container ? int16_t(Obj(r.container)->GetObjectId()) : 0;
    t->SetContainerId(containerId);
    t->SetTargetId(containerId);
    const FrameKey key = FrameKeyOf(r.sim);
    t->SetTreeFrame(int32_t(key.node), int32_t(key.treeId), int32_t(key.callerFrame));
    if (ik) {
        AnimRequestTransform reqTransform{};
        std::memcpy(&reqTransform, ik, sizeof(reqTransform));
        t->SetTransform(&reqTransform);
    }
    t->SetTargetSlot(int32_t(r.slotIndex));
    t->SetStatus(int32_t(!r.isFrom) + kStateTaking);
    t->SetObjectId(int32_t(int16_t(Obj(r.targetObj)->GetObjectId())));
    if (stage == 1) t->SetAnimSpec(names.reset.ToChar());
    if (ifaces::cTSObject *const p = OwnerSim()->GetLinkedObject()) {
        const int32_t lotObject = int16_t(p->GetObjectId());
        if (lotObject != 0 && ModelNode(r.model)->GetParent()) {
            nGZSceneGraph::cICompositionTreeNode *const lot = ModelNode(r.model)->GetParent();
            void *const pool = GetCachedObjectB();
            if (const uint32_t q = As<ifaces::cIStringPool>(pool)->GetCrc(lot->GetTagHandle()))
                t->SetAnchor(lotObject, q);
        }
    }
    cIAnimatable *const list = Tracks();
    list->PushBack(t);
    uint32_t queued[2];
    list->AnimationKeyFor(queued, t);
    if (stage == 1) {
        r.event[0] = queued[0];
        r.event[1] = queued[1];
        names.keptName.mString.assign(t->GetAnimName());
    }
}

// Phases 3 and 4: the names, then the stages, then the approach's event kept for later primitives.
void cAnimatable::ReachRun(ReachState &r, ReachNames &names)
{
    cRZString &name = names.name;
    const uint32_t nameIndex = Load16(r.op + Op::kNameIndex);
    void *const def = Obj(r.targetObj)->GetObjectInfo();
    const uint32_t which = TableWordFor(r.simObject, 0x81u, names.aux.AsInterface(), 0u, 0u);
    LookUpByTableWord(nameIndex, name.AsInterface(), names.aux.AsInterface(), which, def);
    if (name.Strlen() == 0)
        LookUpByTableWord(nameIndex, name.AsInterface(), names.aux.AsInterface(), 0x81u, def);
    if (name.Find(",", 0, true) != -1) {
        cRZString part;
        rzini::SplitOff(name, ",", part);
        names.first.mString = part.mString;
        names.second.Copy(*name.AsInterface());
    } else {
        names.first.mString = name.mString;
    }
    r.firstId = ReachNameId(names.first.ToChar(), names.first);
    r.secondId = ReachNameId(names.second.ToChar(), names.second);
    r.hasSecond = names.second.Strlen() != 0;

    ReachResetPoseName(r, names.reset);
    if (!ReachNameId(names.reset.ToChar(), names.resetScratch)) {
        ClearTargets(r.simObject);
        Fail(kErrorNameRefused);
    }

    const int stages = r.hasSecond ? 5 : 4;
    r.tick = uint32_t(As<nGZSceneDBAnim::cIChoreoQueue>(r.animated)->GetManager()->Timer()->GetTicks());
    for (int stage = 0; stage < stages; ++stage) ReachStage(r, stage, names);

    if (r.event[0]) {
        Tracks()->PreloadAnimation(r.event);
        mEventPair[1] = r.event[1];
        mEventPair[0] = r.event[0];
        mLastName.mString.assign(names.keptName.ToChar());
    }
    mLastEndTick = static_cast<int32_t>(Members::kNoEnd);
    mLastSyncTick = static_cast<int32_t>(Members::kNoEnd);
}

// The kept track's answer: 2 once it has ended, else the targets cleared and 1.
uint32_t Ended(void *simObject, void *track)
{
    if (uint32_t(cAnimatable::Track(track)->GetSyncTick()) == Members::kNoEnd) return 2;
    ClearTargets(simObject);
    return 1;
}

// A started reach's kept track: failed when the object it holds or takes from is gone.
uint32_t CheckKeptTrack(void *simObject, void *track, void *objects)
{
    cIAnimRequest *const t = cAnimatable::Track(track);
    const int32_t held = t->GetObjectId();
    if (held > 0 && !Table(objects)->FindObject(held)) t->SetStatus(kTrackObjectGone);
    const int32_t state = t->GetStatus();
    if (state == kStateTaking || state == kStatePutting) {
        const int32_t other = t->GetTargetId();
        if (other > 0 && !Table(objects)->FindObject(other)) t->SetStatus(kTrackObjectGone);
    }
    if (state >= 0) return Ended(simObject, track);
    ClearTargets(simObject);
    if (state == kTrackLost) Fail(kErrorNoAnimated);
    return 0;
}

uint32_t __fastcall cAnimatableReachBodies::Reach(void *object, void *, void *sim, const uint8_t *op)
{
    cAnimatable *const self = static_cast<cAnimatable *>(object);
    cITSGlobals *const globals = TSGlobals();
    globals->GetObjectDefTable(); // asked, the answer unused
    PlainRef simObject;
    ifaces::cTSObject *ownerSim = self->OwnerSim();
    if (!ownerSim->QueryInterface(kIidSimObject, simObject.Out())) Fail(kErrorNoSimObject);
    FaceRef model;
    ownerSim = self->OwnerSim();
    if (!ownerSim->FindModelInterface(kSceneNodeClass, kModelIid, model.Out())) Fail(kErrorNoModel);
    FaceRef animated;
    if (!ModelNode(model.p)->FindExtension(kIidAnimated, &animated.p, nullptr)) Fail(kErrorNoAnimated);

    uint32_t id = uint32_t(Frame(sim)->GetResumeState());
    const uint32_t keptId = id;
    uint32_t side = id & 1;
    if (id == 0) {
        // A new reach: its side and a new id kept in the sim.
        As<ifaces::cITSPerson>(simObject.p)->SetTargetObjectId(0u);
        As<ifaces::cITSPerson>(simObject.p)->SetTargetContainerId(0u);
        uint32_t base = 0xa0000000u;
        if ((op[Op::kFlags] & 2) && self->StackShort(3) != 0) {
            side = 1;
            base = 0xa0000001u;
        }
        ++ReachTrackIdCounter();
        id = base | ((ReachTrackIdCounter() & 0xff) << 21);
        Frame(sim)->SetResumeState(int32_t(id));
    }
    FaceRef track;
    track.Reset(self->Tracks()->FindByFlags(id));
    void *const objects = globals->GetObjectTable();
    if (track.p) return CheckKeptTrack(simObject.p, track.p, objects);
    if (keptId != 0) {
        ClearTargets(simObject.p);
        return 0;
    }

    {
        ReachState reach(sim, op, simObject.p, model.p, animated.p, track, objects, id, side);
        switch (self->ReachFindTarget(reach)) {
        case ReachState::kNoTarget: return 0;
        case ReachState::kInHand: return 1;
        default: break;
        }
        self->ReachPlaceTarget(reach);
        ReachNames names;
        self->ReachRun(reach, names);
    }
    return Ended(simObject.p, track.p);
}

} // namespace nTSSG
