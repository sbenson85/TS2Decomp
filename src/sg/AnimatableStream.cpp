// nTSSG::cAnimatable's ReadFromStream (primary 3, lane 261127l): cObject's part (sg/cObjectStream.h), then the
// animation's: the skeleton's scale, the queue's transforms, the old format's two requests, the clip counters, the
// ticks and the placed transform, then the request list's entries (each read by primary 17). See sg/cAnimatableFaces.h.
#include "sg/cAnimatableFaces.h"

#include "compgeom/CompGeom.h"
#include "compgeom/VecStream.h"
#include "ifaces/cIGZIStream.h"
#include "rz/RZAutoRef.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SGLocalString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cObjectStream.h"

namespace nTSSG {
namespace animatable_faces {
namespace {

using nGZSceneDBAnim::cIChoreoQueue;

// The stream's record: its kind, and the versions read (8-16).
constexpr uint32_t kStreamKind = 0x7d4f2bb8;
constexpr uint32_t kFirstVersion = 8;
constexpr uint32_t kLastVersion = 16;
// The versions each part came in (or went out) with.
constexpr uint32_t kLastStartTickFrom = 9;    // +0x144 (mLastEndTick)
constexpr uint32_t kOldWordUntil = 10;        // a word dropped before 10
constexpr uint32_t kLastEventTickFrom = 11;   // +0x148 (mLastSyncTick)
constexpr uint32_t kReachCounterFrom = 12;
constexpr uint32_t kWalkEndPhaseFrom = 13;    // +0x14c
constexpr uint32_t kPairWordFrom = 14;        // one word dropped for 14 and 15
constexpr uint32_t kOldRequestsUntil = 15;
constexpr uint32_t kEventPairFrom = 16;       // +0x150, +0x154
// The queue's scale (its slots 67 / 31) is reset to 1, and the skeleton scaled by the old value when it was not 1.
constexpr float kUnitScale = 1.0f;

// A transform read as a position then a rotation, through the caller's scratch (as the original, which reuses them).
nGZCompGeom::RigidTransform3 ReadTransform(ifaces::cIGZIStream *stream, nGZCompGeom::Vec3 &position,
                                           math::Quaternion &rotation)
{
    nGZCompGeom::ReadRotation(nGZCompGeom::ReadVec3(stream, &position), &rotation);
    return {position, {rotation.x, rotation.y, rotation.z, rotation.w}};
}

} // namespace

// 0x271dc0 (primary 3)
uint8_t __fastcall cAnimatableAdapters::ReadFromStream(void *object, void *, ifaces::cIGZIStream *stream)
{
    cAnimatableMembers *const self = static_cast<cAnimatableMembers *>(object);
    uint32_t kind = 0, version = 0; // our stream locals start at 0 (the original's are uninitialised)
    stream->GetUint32(&kind);
    stream->GetUint32(&version);
    SGLocalString name; // read and dropped
    stream->GetGZStr(&name.value);
    if (kind != kStreamKind || version - kFirstVersion > kLastVersion - kFirstVersion) return 0;
    if (!nTSSG::cObjectStreamAdapters::ReadFromStream(&self->mObject, nullptr, stream)) return 0;

    float unusedFloat = 0.0f;
    stream->GetFloat32(&unusedFloat);
    cIChoreoQueue *const queue = self->AnimatedQueue();
    if (queue) {
        const float scale = queue->Scale();
        queue->SetScale(kUnitScale);
        if (!(scale == kUnitScale)) nGZSceneGraph::ScaleSkeleton(queue, scale, 1);
    }

    nGZCompGeom::Vec3 position;
    math::Quaternion rotation;
    int32_t flag = 0;
    stream->GetSint32(&flag);
    if (flag) {
        const nGZCompGeom::RigidTransform3 local = ReadTransform(stream, position, rotation);
        const nGZCompGeom::RigidTransform3 world = ReadTransform(stream, position, rotation);
        if (queue) queue->SetTransforms(&local, &world);
    }

    if (version < kOldRequestsUntil) {
        for (int i = 0; i < 2; ++i) {
            stream->GetSint32(&flag);
            if (!flag) continue;
            RZAutoRef request{nullptr}; // read and dropped
            self->Primary()->ReadRequest(stream, version, &request.mObject);
            request.ReleaseVirtualBase();
        }
        int32_t unused = 0;
        stream->GetSint32(&unused);
        stream->GetSint32(&flag);
    }

    stream->GetUint32(&playback::PlayTrackIdCounter());
    if (version >= kReachCounterFrom) stream->GetUint32(&playback::ReachTrackIdCounter());
    uint32_t unusedWord = 0;
    if (version < kOldWordUntil) stream->GetUint32(&unusedWord);
    if (version >= kLastStartTickFrom) stream->GetSint32(&self->mLastEndTick);
    if (version >= kLastEventTickFrom) stream->GetSint32(&self->mLastSyncTick);
    if (version >= kWalkEndPhaseFrom) stream->GetFloat32(&self->mWalkEndPhase);
    if (version >= kPairWordFrom) {
        if (version < kEventPairFrom) {
            stream->GetUint32(&unusedWord);
        } else {
            stream->GetUint32(&self->mEventPair[0]);
            stream->GetUint32(&self->mEventPair[1]);
        }
    }
    const nGZCompGeom::RigidTransform3 placed = ReadTransform(stream, position, rotation);
    self->mPlacedTransform = {{placed.translation.x, placed.translation.y, placed.translation.z, placed.rotation[0],
                               placed.rotation[1], placed.rotation[2], placed.rotation[3]}};

    uint32_t count = 0;
    stream->GetUint32(&count);
    for (uint32_t i = 0; i < count; ++i) self->Primary()->ReadListedRequest(stream, version);
    return 1;
}

} // namespace animatable_faces
} // namespace nTSSG
