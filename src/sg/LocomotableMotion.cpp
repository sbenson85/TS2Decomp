// nTSSG::cLocomotable's motion queries (lane 261127a): see sg/LocomotableMotion.h.
#include "sg/LocomotableMotion.h"

#include "compgeom/CompGeom.h"
#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectModule.h"
#include "ifaces/cIPath.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/LocomotableFollow.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cAnimatableFaces.h"
#include "sg/cIChoreoRequestLoco.h"

#include <cmath>
#include <xmmintrin.h>

namespace nTSSG {
namespace {

using nGZSceneDBAnim::cIBlendFunction2;
using nGZSceneDBAnim::cIChoreoRequestLoco;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cRigidTransform;

constexpr int32_t kNoEndTick = 0x7fffff00; // EndTickEstimate's "no end"
constexpr float kNegPi = -3.14159274f;     // 0xdb1dfc
constexpr float kTwoPi = 6.28318548f;      // 0xda20f0
constexpr float kWrapAbove = 2.98451304f;  // 0xdb1dd8: 0.95 pi, the top of the wrapped turn

// A walk record's path (mSteps) and choreography request (mRequest) by their faces.
ifaces::cIPath *WalkPath(const LocoWalkState &walk) { return static_cast<ifaces::cIPath *>(walk.mSteps); }
cIChoreoRequestLoco *WalkRequest(const LocoWalkState &walk) { return static_cast<cIChoreoRequestLoco *>(walk.mRequest); }

struct Footprint;

// The walking object behind its primary face, as these bodies are handed it: its other faces and its walk records.
class MotionObject {
public:
    explicit MotionObject(cLocomotableOwnVirtuals *loco) : mLoco(loco) {}

    cAnimatableMembers *Members() const { return reinterpret_cast<cAnimatableMembers *>(mLoco); }
    cIObject *ObjectFace() const { return Members()->Object(); }
    LocoWalkState *LiveWalk() const { return &reinterpret_cast<cLocomotableMembers *>(mLoco)->mWalk; }
    LocoWalkState *SavedWalk() const { return &reinterpret_cast<cLocomotableMembers *>(mLoco)->mSaved; }

    // The object's cILocomotable face, through the vbptr (word 4).
    cILocomotable *LocomotableFace() const { return Members()->mObject.FaceAt<cILocomotable>(4); }

    // The frame a walk's path lies in: the parent's world transform, or the identity without a parent (the parent
    // asked for twice, as the original does).
    cRigidTransform PathFrame() const
    {
        cRigidTransform frame = {{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f}};
        if (ObjectFace()->GetParentConst()) frame = ObjectFace()->GetParentConst()->GetWorldTransform();
        return frame;
    }

    // The walk has a path to measure: a walk record, a path, and a length that is not 0 (NaN counts as non-zero).
    bool HasPathLength(LocoWalkState *walk, float *length) const
    {
        if (!mLoco->IsWalking(walk) || !WalkPath(*walk)) return false;
        *length = WalkPath(*walk)->Length();
        return !(*length == 0.0f);
    }

    bool PassMeets(const Footprint &own, const float *at, const float *back, float reach, float bodyHalf,
                   uint8_t ownFlag, uint8_t otherFlag, float best, float *t) const;

private:
    cLocomotableOwnVirtuals *mLoco;
};

const nGZCompGeom::RigidTransform3 &AsRigid(const cRigidTransform &frame)
{
    return *reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(&frame);
}

// A heading as a direction in the ground plane: (-sin h, cos h, 0).
float *HeadingDirection(float *out, double heading)
{
    out[0] = -static_cast<float>(std::sin(heading));
    out[1] = static_cast<float>(std::cos(heading));
    out[2] = 0.0f;
    return out;
}

// A turn in place's heading at `time`: the turn from the start heading to the end heading, wrapped into
// (-pi, 0.95 pi], covered in proportion to the ticks gone of the request's (held to [0, 1]; NaN kept).
float TurnHeading(cIChoreoRequestLoco *request, int32_t time)
{
    float heading = request->EndHeading();
    const int32_t end = request->EndTickEstimate(false);
    if (end == kNoEndTick) return heading;

    float turn = heading - request->StartHeading();
    while (kNegPi > turn) turn += kTwoPi;
    while (turn > kWrapAbove) turn -= kTwoPi;
    const int32_t start = request->StartTick();
    const float ratio = static_cast<float>(time - start) / static_cast<float>(end - start);
    float done = 0.0f;
    if (!(0.0f > ratio)) done = 1.0f < ratio ? 1.0f : ratio;
    return request->StartHeading() + done * turn;
}

// The distance a request has carried the walk by `time` (ticks since the request's start): the speed blend's integral
// from the ticks already run, or the request's speed over the rest.
float RequestDistance(cIChoreoRequestLoco *request, int32_t time)
{
    const int32_t since = time - request->StartTick();
    float ran = 0.0f;
    if (request->HasStarted()) {
        const int32_t start = request->StartTick();
        ran = static_cast<float>(request->CurrentTick() - start);
    }
    RZAutoRef blend = {request->SpeedBlend()};
    cIBlendFunction2 *const function = static_cast<cIBlendFunction2 *>(blend.mObject);
    if (function) function->AddRef();
    const float distance = function ? function->Integral(ran, static_cast<float>(since))
                                    : request->Speed() * (static_cast<float>(since) - ran);
    blend.ReleaseVirtualBase();
    return distance;
}

} // namespace

float *__fastcall cLocomotableMotionBodies::PositionAt(cLocomotableOwnVirtuals *self, void *, float *out, int32_t time)
{
    const MotionObject object(self);
    LocoWalkState *const walk = object.LiveWalk();
    float length;
    if (object.HasPathLength(walk, &length)) {
        const cRigidTransform frame = object.PathFrame();
        const float distance = static_cast<float>(self->DistanceAt(time));
        float point[3];
        const float *const at = WalkPath(*walk)->PositionAt(point, distance, true);
        out[0] = at[0];
        out[1] = at[1];
        out[2] = at[2];
        AsRigid(frame).TransformPoint(reinterpret_cast<nGZCompGeom::Vec3 *>(out));
        return out;
    }
    const cRigidTransform world = object.ObjectFace()->GetWorldTransform();
    out[0] = world.mValues[0];
    out[1] = world.mValues[1];
    out[2] = world.mValues[2];
    return out;
}

float *__fastcall cLocomotableMotionBodies::DirectionAt(cLocomotableOwnVirtuals *self, void *, float *out,
                                                         LocoWalkState *walk, int32_t time)
{
    const MotionObject object(self);
    float length = 0.0f;
    if (WalkPath(*walk)) length = WalkPath(*walk)->Length();
    const bool turnInPlace = WalkRequest(*walk) && WalkRequest(*walk)->LocoState() == cIChoreoRequestLoco::kTurnInPlace;

    if (!self->IsWalking(walk) || (!turnInPlace && length == 0.0f))
        return HeadingDirection(out, object.ObjectFace()->GetWorldHeading());

    if (WalkRequest(*walk) && turnInPlace) return HeadingDirection(out, TurnHeading(WalkRequest(*walk), time));

    const float distance = static_cast<float>(self->DistanceAt(time));
    if (distance >= length && WalkRequest(*walk)) return HeadingDirection(out, WalkRequest(*walk)->EndHeading());

    const cRigidTransform frame = object.PathFrame();
    float direction[3];
    const float *const along = WalkPath(*walk)->StrategyDirection(direction, distance);
    out[0] = along[0];
    out[1] = along[1];
    out[2] = along[2];
    AsRigid(frame).RotateVector(out);
    return out;
}

double __fastcall cLocomotableMotionBodies::DistanceAt(cLocomotableOwnVirtuals *self, void *, int32_t time)
{
    LocoWalkState *const walk = MotionObject(self).LiveWalk();
    if (!self->IsWalking(walk) || !WalkPath(*walk) || !(time > walk->mTick)) return 0.0;
    const float length = WalkPath(*walk)->Length();
    if (length == 0.0f) return 0.0;

    if (self->NotAdvancing(walk)) {
        // A turning walk stands at its start fraction of the path; the product is returned unrounded (x87).
        if (walk->mKind == LocoWalkState::kTurning) return static_cast<double>(walk->mScale) * static_cast<double>(length);
        return length;
    }

    const float behind = length * walk->mScale;
    cIChoreoRequestLoco *const request = WalkRequest(*walk);
    if (!request) {
        const float walked = static_cast<float>(time - walk->mTick) * walk->mStride + behind;
        return length < walked ? length : walked;
    }

    const float animTime = request->AnimTime();
    if (time < request->StartTick() || time < request->CurrentTick()) return length < animTime ? length : animTime;
    const float walked = RequestDistance(request, time) + animTime;
    return length < walked ? length : walked;
}

uint8_t __fastcall cLocomotableMotionBodies::PointsMeet(cLocomotableOwnVirtuals *, void *, const float *a,
                                                         const float *b, float radius, float *t)
{
    // The second point's motion relative to the first: start offset (dx, dy) and change over the interval (ex, ey).
    const float reach2 = radius * radius;
    const float dx = a[0] - b[0];
    const float dy = a[1] - b[1];
    const float start2 = dy * dy + dx * dx;
    const float ey = (a[4] - b[4]) - dy;
    const float ex = (a[3] - b[3]) - dx;
    const float change2 = ey * ey + ex * ex;

    if (1e-05 > static_cast<double>(change2)) { // no relative motion: they meet only if they start within reach
        if (!(reach2 >= start2)) return 0;
        *t = 0.0f;
        return 1;
    }

    // |d + e t|^2 = r^2: change2 t^2 + 2 (d.e) t + (start2 - reach2) = 0.
    float half = dx * ex + dy * ey;
    half = half + half;
    const float discriminant = half * half - (start2 - reach2) * (change2 * 4.0f);
    if (0.0f > discriminant) return 0;
    const float root = static_cast<float>(std::sqrt(static_cast<double>(discriminant)));
    const float twice = change2 + change2;

    const float first = change2 >= 0.0f ? (-half - root) / twice : (root - half) / twice;
    if (first > 1.0f) return 0;
    if (first >= 0.0f) {
        *t = first;
        return 1;
    }
    const float second = change2 >= 0.0f ? (root - half) / twice : (-half - root) / twice;
    if (0.0f > second) return 0;
    *t = 0.0f; // the interval starts inside the reach
    return 1;
}

uint8_t __fastcall cLocomotableMotionBodies::DistanceToObject(cLocomotableOwnVirtuals *self, void *, int32_t time,
                                                              int16_t objectId, float *out)
{
    const MotionObject object(self);
    ifaces::cTSObject *const owner = object.ObjectFace()->GetOwner();
    if (owner->HasStateFlags14() || !owner->IsAvailable() || owner->HasLinkedObject()) return 0;

    ifaces::GscObjectTable *const table = TSGlobals()->GetObjectTable();
    ifaces::cTSObject *const other = static_cast<ifaces::cTSObject *>(table->FindObject(objectId));
    if (other) other->AddRef();

    uint8_t found = 0;
    if (other && other->IsAvailable() && !other->HasStateFlags14() && !other->HasLinkedObject() && other != owner) {
        const int16_t category = owner->GetCategory();
        if (other->GetCategory() == category) {
            cILocomotable *walker = nullptr;
            other->FindModelInterface(cILocomotable::kModelClassId, cILocomotable::kIid,
                                      reinterpret_cast<void **>(&walker));
            float here[3];
            float there[3];
            object.LocomotableFace()->PositionAt(here, time);
            // ORIGINAL-BUG: the model's answer is not checked; an object without a cILocomotable model reads through
            // a null face.
            walker->PositionAt(there, time);
            const float dy = here[1] - there[1];
            const float dx = here[0] - there[0];
            *out = static_cast<float>(std::sqrt(static_cast<double>(dy * dy + dx * dx)));
            found = 1;
            if (walker) static_cast<cIEdithObjectAggregate *>(walker)->Release(); // through the vbtable's word 1
        }
    }
    if (other) other->Release();
    return found;
}

// ---- 66 FirstCollision ----
namespace {

// A walker's footprint along its walk: its position at the two ticks, and two points on its heading line, one ahead
// of it (`front`) and one behind (`back`), with z cleared. Six floats each (start, end).
struct Footprint {
    float mAt[6];
    float mFront[6];
    float mBack[6];
};

// A person's body from cITSPerson slot 21 (tentative: its species; the values below are the ones the footprint knows):
// how far ahead of its position the front point lies, and how far behind the back point.
constexpr uint32_t kBodyLarge = 2;  // 0.3125 ahead, 0.5 behind
constexpr uint32_t kBodySmall = 4;  // 0.125 ahead, 0.25 behind
constexpr uint32_t kBodyMedium = 8; // 0.1875 ahead, 0.25 behind
constexpr float kAheadDefault = 0.35f; // 0xda74fc: anyone else, with no back point (0 behind)
constexpr float kBodyRadius = 0.283f;  // 0xdb1db8: a body's reach around its position
constexpr float kPartRadius = 0.204f;  // 0x3e50e560: the reach around a front or back point
constexpr uint32_t kPersonIid = 0x5a69d3d5; // ifaces::cITSPerson

void AheadBehind(uint32_t body, float *ahead, float *behind)
{
    *ahead = kAheadDefault;
    *behind = 0.0f;
    if (body == kBodyLarge) *ahead = 0.3125f, *behind = 0.5f;      // 0xdb1dbc, 0xd9c694
    else if (body == kBodySmall) *ahead = 0.125f, *behind = 0.25f; // 0xda74f4, 0xda03e0
    else if (body == kBodyMedium) *ahead = 0.1875f, *behind = 0.25f; // 0xdb1db4
}

float Length3(const float *v)
{
    return static_cast<float>(std::sqrt(static_cast<double>(v[1] * v[1] + v[0] * v[0] + v[2] * v[2])));
}

// The person face of an object (cITSPerson, by QueryInterface) and what the footprint needs of it: the body (slot 21)
// and whether it walks upright among others (slot 38, IsHuman' slot: a bool here). No face: body 0, flag 0.
struct PersonBody {
    ifaces::cITSPerson *mFace = nullptr;
    uint32_t mBody = 0;
    uint8_t mFlag = 0;

    explicit PersonBody(ifaces::cTSObject *person)
    {
        void *face = mFace;
        const bool answered = person->QueryInterface(kPersonIid, &face);
        mFace = static_cast<ifaces::cITSPerson *>(face);
        if (answered) {
            mBody = mFace->BodyKind(); // receiver: cITSPerson (BodyKind, 0x51b0f0, plain ret)
            mFlag = mFace->IsHuman();
        }
    }
    void Release()
    {
        if (mFace) mFace->Release();
    }
};

// This walker's footprint: positions (cILocomotable 6) and directions (8) at time0 then time1; the front and back
// points along the direction, or at the position when the direction has no length (NaN counts as a length).
void OwnFootprint(cILocomotable *face, int32_t time0, int32_t time1, float ahead, float behind, Footprint *out)
{
    for (int i = 0; i < 2; ++i) {
        const int32_t time = i == 0 ? time0 : time1;
        float tmp[3];
        const float *const at = face->PositionAt(tmp, time);
        float *const p = out->mAt + 3 * i;
        p[0] = at[0], p[1] = at[1], p[2] = at[2];
        float d[3];
        const float *const dir = face->DirectionAt(tmp, time);
        d[0] = dir[0], d[1] = dir[1], d[2] = dir[2];
        const float length = Length3(d);
        float *const front = out->mFront + 3 * i;
        float *const back = out->mBack + 3 * i;
        if (length == 0.0f) {
            front[0] = p[0], front[1] = p[1];
            back[0] = p[0], back[1] = p[1];
        } else {
            front[0] = (d[0] * ahead) / length + p[0];
            front[1] = (d[1] * ahead) / length + p[1];
            back[0] = p[0] - (d[0] * behind) / length;
            back[1] = p[1] - (d[1] * behind) / length;
        }
        front[2] = 0.0f;
        back[2] = 0.0f;
    }
}

// The point `behind` back from `at` along `direction` (all three axes), or `at` itself when the direction has no
// length.
void BackPoint(const float *at, const float *direction, float behind, float *out)
{
    const float length = Length3(direction);
    if (length == 0.0f) {
        out[0] = at[0], out[1] = at[1], out[2] = at[2];
        return;
    }
    out[0] = at[0] - (direction[0] * behind) / length;
    out[1] = at[1] - (direction[1] * behind) / length;
    out[2] = at[2] - (direction[2] * behind) / length;
}

// minss: the new time when it is smaller, otherwise (and on NaN) the old one.
float Earlier(float candidate, float current) { return candidate < current ? candidate : current; }

// One pass of the other walker against this one's footprint `own`: `at` and `back` are its positions and back points
// (six floats each), `reach` the coarse test's radius. True when they meet, with the earliest fraction in *t (which
// starts as `best`).
bool MotionObject::PassMeets(const Footprint &own, const float *at, const float *back, float reach, float bodyHalf,
                             uint8_t ownFlag, uint8_t otherFlag, float best, float *t) const
{
    cLocomotableOwnVirtuals *const self = mLoco;
    float coarse;
    if (!self->PointsMeet(own.mAt, at, reach, &coarse)) return false;
    *t = best;

    if (ownFlag && otherFlag) { // two upright walkers: body to body, then front to body
        float tFront;
        if (self->PointsMeet(own.mAt, at, kBodyRadius, t)) {
            if (self->PointsMeet(own.mFront, at, kBodyRadius, &tFront)) *t = Earlier(tFront, *t);
            return true;
        }
        if (!self->PointsMeet(own.mFront, at, kBodyRadius, &tFront)) return false;
        *t = tFront;
        return true;
    }

    // Body to body at half this walker's reach, then the parts: each meeting may lower the time; the last test
    // decides alone when none before it met.
    bool hit = false;
    float tPart;
    auto test = [&](const float *a, const float *b, float radius) {
        if (self->PointsMeet(a, b, radius, &tPart)) {
            *t = Earlier(tPart, *t);
            hit = true;
        }
    };
    auto last = [&](const float *a, const float *b) {
        if (self->PointsMeet(a, b, kPartRadius, &tPart)) {
            *t = Earlier(tPart, *t);
            return true;
        }
        return hit;
    };
    test(own.mAt, at, bodyHalf);
    if (ownFlag) { // this one upright, the other not: its back counts
        test(own.mAt, back, kPartRadius);
        test(own.mFront, at, kPartRadius);
        return last(own.mFront, back);
    }
    if (otherFlag) { // the other upright: this one's back counts
        test(own.mFront, at, kPartRadius);
        return last(own.mBack, at);
    }
    test(own.mAt, back, kPartRadius);
    test(own.mFront, at, kPartRadius);
    test(own.mFront, back, kPartRadius);
    test(own.mBack, at, kPartRadius);
    return last(own.mBack, back);
}

} // namespace

uint8_t __fastcall cLocomotableMotionBodies::FirstCollision(cLocomotableOwnVirtuals *self, void *, int32_t time0,
                                                            int32_t time1, int16_t *outId, int32_t *outTick,
                                                            int16_t ignoreId)
{
    const MotionObject object(self);
    ifaces::cTSObject *const owner = object.ObjectFace()->GetOwner();
    if (!owner->IsAvailable() || owner->HasStateFlags14() || owner->HasLinkedObject()) return 0;

    // This walker's footprint.
    PersonBody own(owner);
    float ahead;
    float behind;
    AheadBehind(own.mBody, &ahead, &behind);
    const float reach = ahead + kBodyRadius;
    // maxss; every footprint's `ahead` is positive, so this is always `reach` (kept as the original computes it).
    const float widest = kBodyRadius > reach ? kBodyRadius : reach;
    Footprint footprint;
    OwnFootprint(object.LocomotableFace(), time0, time1, ahead, behind, &footprint);

    // Every person on the lot (the object module's list of cITSPerson faces) that is usable, not `ignoreId`, not
    // this one, and of this one's category, on its live walk and then its saved one when it has one.
    *outId = 0;
    void **const persons = reinterpret_cast<void **>(As<ifaces::ObjectModule>(owner->GetObjectModule())->GetPersons()); // receiver: cEdithObjectModule (GetPersons, 0x4283e0); {begin, end}
    float best = 1.0f;
    uint32_t bestId = 0;
    bool found = false;
    for (void **it = static_cast<void **>(persons[0]); it != static_cast<void **>(persons[1]); ++it) {
        ifaces::cTSObject *const other = As<ifaces::cITSPerson>(*it)->GetSimObject();
        if (!other || !other->IsAvailable() || other->HasStateFlags14() || other->HasLinkedObject()) continue;
        if (static_cast<int16_t>(other->GetObjectId()) == ignoreId || other == owner) continue;
        const int16_t category = owner->GetCategory();
        if (other->GetCategory() != category) continue;

        cILocomotable *walker = nullptr;
        other->FindModelInterface(cILocomotable::kModelClassId, cILocomotable::kIid, reinterpret_cast<void **>(&walker));
        PersonBody body(other);
        for (int pass = 0; pass < 2; ++pass) {
            // ORIGINAL-BUG: the model's answer is not checked; a person without a cILocomotable model reads through a
            // null face.
            float at[6];
            float tmp[3];
            if (pass == 0) {
                const float *p = walker->PositionAt(tmp, time0);
                at[0] = p[0], at[1] = p[1], at[2] = p[2];
                p = walker->PositionAt(tmp, time1);
                at[3] = p[0], at[4] = p[1], at[5] = p[2];
            } else {
                // Whether the other person's saved walk is tested is decided by this walker's own saved walk (slot 46
                // on this object, +0x278), not the other's; possibly a slip in the original, kept.
                if (!self->IsWalking(object.SavedWalk())) continue;
                const float *p = walker->SavedPositionAt(tmp, time0);
                at[0] = p[0], at[1] = p[1], at[2] = p[2];
                p = walker->SavedPositionAt(tmp, time1);
                at[3] = p[0], at[4] = p[1], at[5] = p[2];
            }
            float otherBehind = 0.0f;
            if (body.mBody == kBodyLarge) otherBehind = 0.5f;
            else if (body.mBody == kBodySmall || body.mBody == kBodyMedium) otherBehind = 0.25f;
            const float otherReach = otherBehind + widest;

            float d0[3];
            float d1[3];
            const float *d = pass == 0 ? walker->DirectionAt(tmp, time0) : walker->SavedDirectionAt(tmp, time0);
            d0[0] = d[0], d0[1] = d[1], d0[2] = d[2];
            d = pass == 0 ? walker->DirectionAt(tmp, time1) : walker->SavedDirectionAt(tmp, time1);
            d1[0] = d[0], d1[1] = d[1], d1[2] = d[2];
            float back[6];
            BackPoint(at, d0, otherBehind, back);
            BackPoint(at + 3, d1, otherBehind, back + 3);

            float t;
            if (!object.PassMeets(footprint, at, back, otherReach, reach * 0.5f, own.mFlag, body.mFlag, best, &t))
                continue;
            if (found && !(best > t)) continue;
            found = true;
            best = t;
            bestId = other->GetObjectId();
        }
        body.Release();
        if (walker) static_cast<cIEdithObjectAggregate *>(walker)->Release(); // through the vbtable's word 1
    }

    uint8_t result = 0;
    if (found) {
        *outId = static_cast<int16_t>(bestId);
        const float tick = (1.0f - best) * static_cast<float>(time0) + static_cast<float>(time1) * best;
        *outTick = _mm_cvtt_ss2si(_mm_set_ss(tick));
        result = 1;
    }
    own.Release();
    return result;
}

} // namespace nTSSG
