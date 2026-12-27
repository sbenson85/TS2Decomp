// nTSSG::cAnimatable's look-at primitive (lane 261126z). See sg/AnimatableLookAt.h.
#include "sg/AnimatableLookAt.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "sg/AnimPathsCommon.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cIAnimRequest.h"

#include <cstring>
#include "ifaces/cIGZCOM.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIObject.h"
#include "ifaces/cIStringPool.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cSceneManager.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSMultiTile.h"
#include "ifaces/cTSMultiTileChain.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSObjectSlotEntry.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "sg/cActiveAnimLookAt.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoRequestLookAt.h"

namespace nTSSG {
namespace {

using nGZSceneDBAnim::paths::Bytes;
using nGZSceneDBAnim::paths::ReleaseThrough;
using nGZSceneDBAnim::paths::ThroughVbTable;
using nGZSceneGraph::cICompositionTreeNode;
using Op = LookAtOperands;

// Internal engine tokens for look-at track names and types.
constexpr char kCameraSuffix[] = "camera";
constexpr char kTargetFormat[] = "%s (%d)";
constexpr char kBoxSuffix[] = " (bbox)";
constexpr char kPointOpen[] = " (";
constexpr char kPointClose[] = ")";
constexpr char kTrackType[] = "lat";
constexpr char kLookAtPrefix[] = "look at ";
constexpr uint32_t kAllNodes = 0xf;
constexpr float kHalfDegreesToRadians = 0.017453292f; // per unit after the doubling
constexpr uint32_t kMaxStartsPerTick = 25;
constexpr int32_t kHoldForever = 0x7fffff00;

// Interface and class ids.
constexpr uint32_t kIidSimObject = 0x5a69d3d5;     // the owner's sim object: its slot 11 sets the look's stack words
constexpr uint32_t kIidAnimated = 0x1aff3bd4;      // the animated face (ChannelOwnerOf, CanLookAt, the controller)
constexpr uint32_t kIidTaggedNode = 0xe51c10f5;    // a composition node whose tag names the report's subject
constexpr uint32_t kIidMultiTile = 0x5a6216f6;     // a multi-tile object's host chain
constexpr uint32_t kIidModel = 0xfa1c39f7, kIidModelNode = 0xfa1c39ed;
constexpr uint32_t kIidChannelControl = 0xa6f2e8d;
constexpr uint32_t kClsTrackParams = 0x29d10617, kIidTrackParams = 0x3b4265f2;
constexpr uint32_t kClsTrack = 0x9d0ce69, kIidTrack = 0x9d0ce60;

using playback::FaceRef;
using playback::Fail;
using playback::Load16;
using playback::PlainRef;

// The angles are half-degree counts (or stack values) read as unsigned.
float Radians(int32_t count)
{
    return static_cast<float>(static_cast<double>(static_cast<uint32_t>(count))) * kHalfDegreesToRadians;
}

void Append(SGLocalString &s, const char *text) { s.value.mString.append(text); }

} // namespace

// The track list's report (slot 1) of a look: `started` 1 for a look that starts, 0 for one that cannot.
void cAnimatable::ReportLookAt(void *sim, const cRZString &name, const cRZString &subject, uint32_t tick,
                               uint32_t started)
{
    const playback::FrameTriple frame = playback::TripleOf(sim);
    Tracks()->QueueEvent(name.ToChar(), subject.ToChar(), As<ifaces::cTSTreeStackElem>(sim), OwnerSim(),
                         static_cast<int32_t>(tick), 0, started, 1u, 0u, kTrackType, 2, 1u, 1u, 1u, 1u, 0u, 0u, 0u,
                         0u, 0u, 0u, 0u, 0u, 0u, 0u, started ^ 1u, -1, frame.nodeIndex, frame.treeId,
                         frame.callerFrame);
}

uint32_t __fastcall cAnimatableLookAtBodies::StartLookAt(void *object, void *, void *sim, const uint8_t *op)
{
    cAnimatable *const self = static_cast<cAnimatable *>(object);

    PlainRef simObject;
    if (!self->OwnerSim()->QueryInterface(kIidSimObject, simObject.Out())) Fail(0x42);
    FaceRef animated;
    if (!self->OwnerObject()->FindExtension(kIidAnimated, &animated.p, nullptr)) Fail(0x41);

    SGLocalString subject;
    PlainRef taggedNode;
    {
        nGZSceneGraph::cIObjectGraphNode *const unknown =
            As<nGZSceneGraph::cIExtension>(ThroughVbTable(Bytes(animated.p) + 4, 1))->GetOwner();
        if (unknown->QueryInterface(kIidTaggedNode, taggedNode.Out()) &&
            nGZSceneGraph::GetNodeTag(static_cast<cICompositionTreeNode *>(taggedNode.p)) != nullptr)
            subject.value.mString.assign(
                nGZSceneGraph::GetNodeTag(static_cast<cICompositionTreeNode *>(taggedNode.p)));
    }

    SGLocalString name(kLookAtPrefix, 8);

    ifaces::cTSObject *target = nullptr; // the target object (operand mode)
    uint32_t pointKind = 0;
    uint32_t targetId = 0;        // the target's stack id; -1 for the camera
    FaceRef model;                // the target's model node
    void *frame = nullptr;        // the node looked at (relative to which the point is)

    ifaces::cITSSGSystem *const state = As<ifaces::cITSSGSystem>(GetCachedStateService());
    void *const clock = state->GetAnimTimer();
    const uint32_t tick =
        static_cast<uint32_t>(As<nGZSceneDBAnim::cIAnimTimer>(ThroughVbTable(Bytes(clock) + 4, 2))->GetTicks());
    uint32_t &lastTick = self->mLookAtTick;
    uint32_t &startsThisTick = self->mLookAtStarts;
    if (tick == lastTick) {
        if (++startsThisTick > kMaxStartsPerTick) Fail(0x95);
    } else {
        lastTick = tick;
        startsThisTick = 1;
    }
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();

    const uint8_t flags = op[Op::kFlags];
    const bool channelMode = (flags & 1) != 0;
    if (flags & 0x80) {
        targetId = 0xffffffffu;
        Append(name, kCameraSuffix);
        frame = As<ifaces::cSceneManager>(state->GetSceneManager())->GetCameraNode();
    } else if (!channelMode) {
        const uint32_t slot = op[Op::kStackSlot];
        const uint32_t index = Load16(op + Op::kStackIndex);
        const uint16_t id = self->OwnerSim()->GetTreeSim()->ReadOperand(slot, index, nullptr, nullptr, nullptr, 0u, 0u);
        targetId = id;
        target = static_cast<ifaces::cTSObject *>(objects->FindObject(int32_t(int16_t(id))));
        if (!target) Fail(0x17);
        const int32_t targetNumber = static_cast<int16_t>(target->GetObjectId());
        const char *const targetName = target->GetName();
        name.value.Sprintf(kTargetFormat, targetName, targetNumber);
        ifaces::cTSObject *modelOwner = target;
        if (target->ForwardsPrimitives()) {
            // A multi-tile object: the model is its host's (the host chain's slot 6, then slot 11).
            {
                PlainRef multiTile;
                target->QueryInterface(kIidMultiTile, &multiTile.p);
                modelOwner = As<ifaces::cTSMultiTile>(multiTile.p)->GetHostChain()->GetHostObject();
            }
            if (!modelOwner) Fail(0x4b);
        }
        if (!modelOwner->FindModelInterface(kIidModel, kIidModelNode, model.Out())) Fail(0x4b);
        frame = model.p;
        pointKind = op[Op::kPointKind];
    }

    int32_t count = int32_t(op[Op::kAngle1]) * 2;
    if (flags & 8) count = self->StackShort(1);
    const float angle1 = Radians(count);
    if (!(angle1 > 0.0f)) Fail(0x51);
    const uint8_t flags2 = op[Op::kFlags2];
    count = int32_t(op[Op::kAngle2]) * 2;
    if (flags2 & 2)
        count = self->StackShort(1);
    else if (flags2 & 1)
        count = self->StackShort(2);
    const float angle2 = Radians(count);
    if (!(angle2 > 0.0f)) Fail(0x51);

    if (channelMode) {
        // Retimes the look-at channels already playing.
        if (auto *const channelOwner = static_cast<nGZSceneDBAnim::cIActiveAnimLookAt *>(
                nGZSceneGraph::ChannelOwnerOf(animated.p))) {
            const uint32_t channels = self->Tracks()->Count();
            if (channels != 0) {
                uint32_t i = 0;
                do {
                    cIAnimRequest *const channel = self->Tracks()->RequestAt(static_cast<int32_t>(i));
                    if (channel->GetRequestKind() == 7 && channel->GetChoreoRequest() != nullptr) {
                        FaceRef control;
                        void *const inner = channel->GetChoreoRequest();
                        As<cIGZUnknown>(ThroughVbTable(Bytes(inner) + 4, 1))
                            ->QueryInterface(kIidChannelControl, control.Out());
                        auto *const lookAt = static_cast<nGZSceneDBAnim::cIChoreoRequestLookAt *>(control.p);
                        const int32_t kind = static_cast<int32_t>(lookAt->LookState());
                        if (kind < 0x26b0) {
                            uint32_t code = 0x26b0;
                            uint32_t time = tick;
                            if (kind == 0x26ac) {
                                time = static_cast<uint32_t>(
                                    As<nGZSceneDBAnim::cIChoreoRequest>(ThroughVbTable(Bytes(control.p) + 4, 2))
                                        ->StartTick());
                                code = 0x26b2;
                            }
                            lookAt->SetReturnSpeed(angle2);
                            channelOwner->SetState(lookAt, static_cast<int32_t>(code), static_cast<int32_t>(time), 0,
                                                   0);
                        }
                    }
                } while (++i < channels);
            }
        }
        return 1;
    }
    if (As<ifaces::cIObject>(self->OwnerObject())->LogsToStateService()) return 0;

    int32_t holdTime = int16_t(Load16(op + Op::kHoldTime));
    if (flags & 0x10) holdTime = self->StackShort(0);
    uint32_t pointWord = 0;
    const uint32_t lookAtFlag = (flags >> 2) & 1;
    float point[3] = {0.0f, 0.0f, 0.0f};

    if (int16_t(targetId) != -1) {
        if (pointKind == 0) {
            float box[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
            auto *const node = static_cast<cICompositionTreeNode *>(model.p);
            nGZSceneGraph::GrowByShapeBounds(box, kAllNodes, node, node);
            point[0] = (box[0] + box[3]) * 0.5f;
            point[1] = (box[1] + box[4]) * 0.5f;
            const float z = (box[2] + box[5]) * 0.5f;
            point[2] = z * 0.5f + z;
            Append(name, kBoxSuffix);
        } else {
            const uint32_t index = op[Op::kPointIndex];
            pointWord = index;
            FaceRef targetModel;
            target->QueryModelInterface(kIidModel, kIidModelNode, &targetModel.p);
            const char *pointName = nullptr;
            SGLocalString text;
            // Kind 1: the model's slots (count 253, entry 254, position 80); kind 2 its bones (250, 251, 79); kind 3
            // its joints (66, 68, 78).
            if (pointKind >= 1 && pointKind <= 3) {
                int32_t points;
                if (pointKind == 1)
                    points = static_cast<int32_t>(target->GetModelSlotCount());
                else if (pointKind == 2)
                    points = static_cast<int32_t>(target->GetRoutingSlotCount());
                else
                    points = static_cast<int32_t>(target->GetSlotCount());
                if (points <= int32_t(index)) Fail(0x1b);
                void *entry;
                if (pointKind == 1)
                    entry = target->GetModelSlot(index);
                else if (pointKind == 2)
                    entry = target->GetRoutingSlot(index);
                else
                    entry = target->GetSlot(index);
                void *const key = As<ifaces::cTSObjectSlotEntry>(entry)->GetKey();
                if (target->GetSlotName(key, 0u, &text.value,
                                        pointKind == 1 ? 0u : 1u))
                    pointName = text.Text();
                frame = static_cast<cIObject *>(targetModel.p)->FindNamedNode(pointName);
                float scratch[3];
                const float *position;
                if (pointKind == 1)
                    position = target->GetModelSlotPosition(scratch, index);
                else if (pointKind == 2)
                    position = target->GetBonePosition(scratch, index, 0u);
                else
                    position = target->GetSlotPosition(scratch, static_cast<int32_t>(index));
                std::memcpy(point, position, 12);
                if (pointName) {
                    Append(name, kPointOpen);
                    Append(name, pointName);
                    Append(name, kPointClose);
                }
            }
            if (!frame) {
                self->ReportLookAt(sim, name.value, subject.value, tick, 0);
                return 0;
            }
        }
    }

    pointWord |= pointKind << 12;
    const uint32_t trackWord = Load16(op + Op::kTrackWord);
    FaceRef params;
    GZCOM()->GetClassObject(kClsTrackParams, kIidTrackParams, params.Out());
    const uint32_t allowHeadTurn = (flags >> 1) & 1;
    const uint32_t checkLevel = (flags & 0x20) ? 0u : 1u;
    if (checkLevel && target) {
        const int16_t ownerLevel = static_cast<int16_t>(self->OwnerSim()->GetOwnerId());
        if (ownerLevel != static_cast<int16_t>(target->GetOwnerId())) {
            self->ReportLookAt(sim, name.value, subject.value, tick, 0);
            return 0;
        }
    }
    if (!(flags & 0x40) &&
        !nGZSceneGraph::CanLookAt(static_cast<nGZSceneDBAnim::cIChoreoQueue *>(animated.p),
            static_cast<cICompositionTreeNode *>(frame), point)) {
        self->ReportLookAt(sim, name.value, subject.value, tick, 0);
        return 0;
    }

    self->ReportLookAt(sim, name.value, subject.value, tick, 1);
    FaceRef controller;
    const uint32_t mode = state->GetShowLookAtBoxes() & 0xff;
    nGZSceneGraph::MakeControllerInstance(&controller.p, animated.p, name.Text(),
                                          static_cast<cIGZUnknown *>(frame), point, angle1, angle2,
                                          holdTime == -1 ? uint32_t(kHoldForever) : uint32_t(holdTime),
                                          allowHeadTurn, tick, 3, params.p, lookAtFlag, mode, 1);
    self->OwnerSim()->SetWalkPending(1u);

    FaceRef track;
    track.p = self->Tracks()->FindByName(name.Text(), 0x80000000u, 0u, 1u, 0u);
    if (track.p) As<cIGZUnknown>(ThroughVbTable(Bytes(track.p) + 4, 1))->AddRef();
    // The found track is only counted and let go again: a new one is always made.
    GZCOM()->GetClassObject(kClsTrack, kIidTrack, track.Out());
    cIAnimRequest *const t = cAnimatable::Track(track.p);
    t->SetFlags(0x80000000u);
    t->SetAnimName(name.Text());
    t->SetTag(kTrackType);
    t->SetRequestKind(7);
    t->SetAnimType(2);
    t->SetChoreoRequest(controller.p ? As<nGZSceneDBAnim::cIChoreoRequest>(ThroughVbTable(Bytes(controller.p) + 4, 2))
                                     : nullptr);
    t->SetStackObjectId(static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(sim)->GetStackObjectId()));
    t->SetBehaviorGuid(static_cast<int32_t>(As<ifaces::cTSBehavior>(As<ifaces::cTSTreeStackElem>(sim)->GetOwner())->GetOwner()));
    t->SetEventTree(static_cast<int16_t>(trackWord));
    t->SetInterruptible(true);
    t->SetSpeedFactor(static_cast<float>((flags2 & 4) ? 0 : 1));
    t->SetBlendIn(false);
    t->SetBlendOut(false);
    t->SetTargetId(int32_t(int16_t(targetId)));
    const AnimRequestTransform placement = {{point[0], point[1], point[2]}, {0.0f, 0.0f, 0.0f, 1.0f}};
    t->SetTransform(&placement);
    t->SetTargetSlot(int32_t(int16_t(pointWord)));
    t->SetSameFamilyOnly(checkLevel != 0);
    {
        const playback::FrameTriple at = playback::TripleOf(sim);
        t->SetTreeFrame(at.nodeIndex, at.treeId, at.callerFrame);
    }
    if (ifaces::cTSObject *const routed = self->OwnerSim()->GetLinkedObject()) {
        const int32_t routeId = static_cast<int16_t>(routed->GetObjectId());
        if (routeId != 0 && self->OwnerObject()->GetParent() != nullptr) {
            nGZSceneGraph::cICompositionTreeNode *const route = self->OwnerObject()->GetParent();
            void *const routes = GetCachedObjectB();
            if (const uint32_t entry = As<ifaces::cIStringPool>(routes)->GetCrc(route->GetTagHandle()))
                t->SetAnchor(routeId, entry);
        }
    }
    self->Tracks()->PushBack(t);
    auto *const person = static_cast<ifaces::cITSPerson *>(simObject.p);
    person->SetPersonData(0x29u, targetId, 1u);
    person->SetPersonData(0x2au, pointWord, 1u);
    person->SetPersonData(0x2bu, 0x26adu, 1u);
    person->SetPersonData(0x2cu, static_cast<uint32_t>(holdTime), 1u);
    return 1;
}

} // namespace nTSSG
