// nTSSG::cAnimatable's play slot (lane 261126ac): slot 30 PlayAnimation. See sg/AnimatablePlayback.h.
#include "sg/AnimatablePlayback.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cTSTreeSim.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SgSystemService.h"
#include "sg/cEventKey.h"
#include "sg/cIAnimRequest.h"
#include "sg/cIAnimTimer.h"
#include "world/WorldTileMath.h"

#include <cstdint>
#include "ifaces/cAnimDefSource.h"
#include "ifaces/cIStringPool.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSBehavior.h"

namespace nTSSG {
namespace {

using namespace playback;
using Op = PlayAnimationOperands;
using Members = AnimatablePlaybackMembers;

// The track list's class and interface for a new track (the framework's slot 3).
constexpr uint32_t kTrackClass = 0x9d0ce69, kIidTrack = 0x9d0ce60;

// The thrown shorts.
constexpr int16_t kErrorNoAnimated = 0x41, kErrorNoSimObject = 0x42, kErrorListIndex = 8, kErrorNameRefused = 0x73,
                  kErrorEmptyName = 0x43, kErrorNoObject = 0x17;

constexpr uint8_t kKindSimList = 0x80;
constexpr int32_t kMaxOffset = 0x8c;   // ticks a start may lag or lead
constexpr float kPercent = 100.0f;     // 0xd9fac4
constexpr float kOne = 1.0f;           // 0xd9c698
constexpr float kSpeedUnit = 0.03125f; // 0xdb13d4

// State words on cAnimatable (offsets matching AnimatablePlaybackMembers).
struct PlayMembers {
    uint8_t *base;
    uint32_t &LastStartTick() const { return *reinterpret_cast<uint32_t *>(base + Members::kLastStartTick); }
    uint32_t &LastEventTick() const { return *reinterpret_cast<uint32_t *>(base + Members::kLastEventTick); }
    uint32_t &LastEvent() const { return *reinterpret_cast<uint32_t *>(base + Members::kLastEvent); }
    uint32_t &LastEvent2() const { return *reinterpret_cast<uint32_t *>(base + Members::kLastEvent2); }
    cRZString &LastTrackName() const { return *reinterpret_cast<cRZString *>(base + Members::kLastTrackName); }
};

// The state service's tick: its GetAnimTimer object's word-2 virtual base (cIAnimTimer::GetTicks).
uint32_t StateTick(void *state)
{
    void *const timer = As<ifaces::cITSSGSystem>(state)->GetAnimTimer();
    return static_cast<uint32_t>(As<nGZSceneDBAnim::cIAnimTimer>(ThroughVbTable(Bytes(timer) + 4, 2))->GetTicks());
}

// The start offset from a kept tick: how far it is ahead of now, 0 beyond kMaxOffset either way.
int32_t OffsetFrom(uint32_t kept, void *state)
{
    const int32_t offset = int32_t(kept - StateTick(state));
    return (offset < -kMaxOffset || offset > kMaxOffset) ? 0 : offset;
}

// The end of a wait or a start: 2 once the track has ended, else 1.
uint32_t Ended(cIAnimRequest *track)
{
    return static_cast<uint32_t>(track->GetSyncTick()) == Members::kNoTick ? 2u : 1u;
}

} // namespace

// The track name the operand picks, into `name` (the second sim object's way of StopAnimations, with slot 43 last).
void cAnimatable::ChoosePlayName(void *sim, const uint8_t *op, void *simObject, cRZString &name)
{
    ifaces::cTSTreeStackElem *const frame = As<ifaces::cTSTreeStackElem>(sim);
    cAnimatableOwnVirtuals *const self = OwnFace();
    uint32_t index = Load16(op + Op::kNameIndex);
    if (op[Op::kFlags] & 4) {
        const uint8_t count = frame->GetArgCount();
        if (static_cast<uint16_t>(index) >= count) Fail(kErrorListIndex);
        index = frame->GetArg(index);
    }
    const uint8_t kind = op[Op::kTrackKind];
    cRZString aux;
    if (kind == kKindSimList) {
        self->LookUpSimAnimation(name.AsInterface(), index);
        return;
    }
    uint32_t table = TableWordFor(simObject, kind, aux.AsInterface(), 0u, 0u);
    ifaces::GscObjectDefTable *const tables = TSGlobals()->GetObjectDefTable();
    void *source = tables->FindRecord(As<ifaces::cTSBehavior>(frame->GetOwner())->GetOwner());
    auto *const person = As<ifaces::cITSPerson>(simObject);
    if ((op[Op::kFlags2] & 0x10) && person->GetAnimDefSource())
        source = As<ifaces::cAnimDefSource>(person->GetAnimDefSource())->GetSelector();
    if (LookUpByTableWord(index, name.AsInterface(), aux.AsInterface(), table, source)) return;
    table = TableWordFor(simObject, kind, aux.AsInterface(), 1u, 0u);
    if (LookUpByTableWord(index, name.AsInterface(), aux.AsInterface(), table, source)) return;
    self->LookUpPersonAnimation(kind, aux.AsInterface(), person, index, name.AsInterface(),
                                As<ifaces::cITSObjectSelector>(source));
}

uint32_t __fastcall cAnimatablePlaybackBodies::PlayAnimation(void *object, void *, void *sim, const uint8_t *op)
{
    cAnimatable *const self = static_cast<cAnimatable *>(object);
    ifaces::cTSTreeStackElem *const frame = As<ifaces::cTSTreeStackElem>(sim);
    FaceRef animated;
    if (!self->OwnerObject()->FindExtension(kIidAnimated, &animated.p, nullptr)) Fail(kErrorNoAnimated);
    PlainRef simObject;
    ifaces::cTSObject *const ownerSim = self->OwnerSim();
    if (!ownerSim->QueryInterface(kIidSimObject, simObject.Out())) Fail(kErrorNoSimObject);
    void *const state = GetCachedStateService();
    ifaces::cITSSGSystem *const system = As<ifaces::cITSSGSystem>(state);
    FaceRef track;
    cRZString name;
    bool side = false;
    int32_t chosen = 0;

    uint32_t id = frame->GetResumeState();
    const uint32_t keptId = id;
    auto *const person = static_cast<ifaces::cITSPerson *>(simObject.p);
    if (id == 0) {
        // A new start: the name, the side, and a new id kept in the sim.
        person->SetUnidentified5B6(0u);
        self->ChoosePlayName(sim, op, person, name);
        chosen = self->OwnFace()->ParseAnimSpec(name.ToChar(), name.AsInterface());
        if (!chosen) Fail(kErrorNameRefused);
        if (name.Strlen() == 0) Fail(kErrorEmptyName);
        side = (op[Op::kFlags2] & 1) ? self->StackShort(3) != 0 : (op[Op::kFlags] & 1) != 0;
        ++PlayTrackIdCounter();
        id = ((PlayTrackIdCounter() & 0xff) << 21) | (uint32_t(side) + 0x40000000u);
        frame->SetResumeState(static_cast<int32_t>(id));
    } else {
        track.Reset(self->Tracks()->FindByFlags(keptId));
    }

    if (person->GetUnidentified2EC() && track.p) {
        if (cAnimatable::Track(track.p)->GetInterruptible()) {
            // The sim object wants the track stopped: faded out unless its controller is done or already stopping.
            nGZSceneDBAnim::cIChoreoRequest *const controller = cAnimatable::Controller(track.p);
            if (!controller->IsRunning() && !cAnimatable::Stopping(controller))
                self->StopTrack(cAnimatable::Track(track.p), StateTick(state), kShortFade);
            return 0;
        }
    }
    if (track.p) {
        // Waiting on the kept track: its object must still be there.
        const int32_t owner = cAnimatable::Track(track.p)->GetTargetId();
        if (owner > 0 && !TSGlobals()->GetObjectTable()->FindObject(owner))
            Fail(kErrorNoObject);
        return Ended(cAnimatable::Track(track.p));
    }
    if (keptId != 0) return 0;

    // The start's settings.
    uint32_t target = 0;
    const uint8_t scope = op[Op::kTargetScope];
    const uint16_t targetId = Load16(op + Op::kTargetId);
    if (scope || targetId)
        target = self->OwnerSim()->GetTreeSim()->ReadOperand(uint32_t(scope), uint32_t(targetId), nullptr, nullptr,
                                                             nullptr, 0u, 0u);
    int32_t channel = static_cast<int8_t>(op[Op::kChannel]);
    channel = channel < 0 ? 0 : channel > 3 ? 3 : channel;
    float weight = float(static_cast<int8_t>(op[Op::kWeight])) / kPercent;
    if (0.0f > weight || weight > kOne || weight == 0.0f) weight = kOne;
    const int32_t speedValue =
        (op[Op::kFlags] & 2) ? self->StackShort(2) : int32_t(static_cast<int8_t>(op[Op::kSpeed]));
    const float speed = float(speedValue) * kSpeedUnit;
    float facing = 0.0f;
    if (op[Op::kFlags2] & 4) facing = worldmath::FacingAngle(self->OwnerSim()->GetArgument(4));
    int32_t priority = int32_t(0x80000000u);
    if (op[Op::kFlags] & 0x10) priority = self->StackShort(0);
    int32_t started = 0;
    const uint32_t tag = Load16(op + Op::kTag);
    const uint8_t flags = op[Op::kFlags];
    const bool passed7 = !(flags & 0x80);
    const bool matchSpeed = !(flags & 0x40);
    const bool passed5 = !(op[Op::kFlags2] & 0x20);
    const bool passed3 = (flags >> 3) & 1;
    int32_t offset = 0;
    const uint32_t mode = uint32_t(matchSpeed) * 2 + 3;
    if ((op[Op::kFlags2] & 2) && static_cast<uint32_t>(self->mLastEndTick) != Members::kNoTick)
        offset = OffsetFrom(static_cast<uint32_t>(self->mLastEndTick), state);
    if ((op[Op::kFlags2] & 8) && static_cast<uint32_t>(self->mLastSyncTick) != Members::kNoTick)
        offset = OffsetFrom(static_cast<uint32_t>(self->mLastSyncTick), state);
    person->SetUnidentified5B6(target);

    cRZString settings;
    cIAnimatable *const list = self->Tracks();
    const char *const text = name.ToChar();
    int16_t targetShort = static_cast<int16_t>(target);
    nGZSceneDBAnim::ChoreoFace *const node = list->MakeRequest(
        2u, static_cast<nGZSceneDBAnim::cIChoreoQueue *>(animated.p), As<ifaces::cTSTreeStackElem>(sim),
        self->OwnerSim(), &targetShort, text, nullptr, 1u, offset, int32_t(mode), channel * 2, weight,
        uint32_t(side), 1u, speed, &chosen, facing, uint32_t(int32_t(static_cast<int16_t>(tag))), uint32_t(priority),
        uint32_t(passed7), uint32_t(matchSpeed), uint32_t(passed3), &started, settings.AsInterface(), 1u, 1u);
    target = static_cast<uint16_t>(targetShort);
    void *const face = node ? ThroughVbTable(Bytes(node) + 4, 2) : nullptr;
    if (!face) {
        // No animation tree: the state service told (when the owner logs), the owner's sim object warned.
        if (self->OwnerObject()->GetFlagBit0() && system->IsCinematicActive()) system->EndCinematic(1);
        self->OwnerSim()->ReportAnimError("missing animation tree", 0u);
        return 1;
    }
    nGZSceneDBAnim::cIChoreoRequest *const request = As<nGZSceneDBAnim::cIChoreoRequest>(face);

    // The new track, made by the framework and set up from the settings.
    GZCOM()->GetClassObject(kTrackClass, kIidTrack, track.Out());
    cIAnimRequest *const t = cAnimatable::Track(track.p);
    t->SetFlags(id);
    t->SetAnimName(name.ToChar());
    t->SetTag(settings.ToChar());
    t->SetRequestKind(started);
    t->SetAnimType(chosen);
    t->SetChoreoRequest(request);
    t->SetStackObjectId(static_cast<int16_t>(frame->GetStackObjectId()));
    t->SetBehaviorGuid(static_cast<int32_t>(As<ifaces::cTSBehavior>(frame->GetOwner())->GetOwner()));
    t->SetEventTree(static_cast<int16_t>(tag));
    t->SetInterruptible(passed3);
    t->SetSpeedFactor(float(uint32_t(passed5)));
    t->SetBlendIn(passed7);
    t->SetBlendOut(matchSpeed);
    {
        const FrameTriple triple = TripleOf(sim);
        t->SetTreeFrame(triple.nodeIndex, triple.treeId, triple.callerFrame);
    }
    if (matchSpeed) {
        // The request's Progress and the track's GetAnimation take no arguments; the image pushes `speed` and 0 before
        // them and their results after, all four the arguments of the track list's FindActionEvent: the animation's
        // "action" event from the request's position, looked for towards the end or (speed below 0) the beginning.
        const float position = request->Progress();
        nGZSceneDBAnim::cIAnimResource *const animation = t->GetAnimation();
        if (nGZSceneDBAnim::cIEventKey *const match = list->FindActionEvent(animation, position, speed, 0))
            t->SetSyncTime(match->GetTime());
    }
    t->SetTargetId(int32_t(targetShort));
    if (ifaces::cTSObject *const p = self->OwnerSim()->GetLinkedObject()) {
        const int32_t s = static_cast<int16_t>(p->GetObjectId());
        if (s != 0 && self->OwnerObject()->GetParent()) {
            nGZSceneGraph::cICompositionTreeNode *const lot = self->OwnerObject()->GetParent();
            void *const pool = GetCachedObjectB();
            const uint32_t k = lot->GetTagHandle();
            if (const uint32_t q = As<ifaces::cIStringPool>(pool)->GetCrc(k))
                t->SetAnchor(s, q);
        }
    }
    list->PushBack(t);
    self->mLastEndTick = static_cast<int32_t>(Members::kNoTick);
    self->mLastSyncTick = static_cast<int32_t>(Members::kNoTick);
    uint32_t event[2];
    list->AnimationKeyFor(event, t);
    if (event[0]) {
        list->PreloadAnimation(event);
        self->mEventPair[1] = event[1];
        self->mEventPair[0] = event[0];
        self->mLastName.mString.assign(t->GetAnimName());
    }
    if (self->OwnerObject()->GetFlagBit0() && system->IsCinematicActive()) {
        // PlayCinematic writes the code before reading it; the original leaves whatever its reused stack word held
        // (the sim, or the pool's vtable entry address).
        int32_t code = -1;
        system->PlayCinematic(offset, &code);
        if (code >= 0) Fail(int16_t(code));
    }
    return Ended(t);
}

} // namespace nTSSG
