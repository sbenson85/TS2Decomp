#pragma once
// nTSSG::cLocomotable's motion queries (lane 261127a, cluster AN-LOCO-3): where a walking object is, which way it faces
// and how far along its path it has gone at a given tick, and two distance tests built on them. Primary-vtable slots
// 62-67 (sg/cILocomotable.h names them). Hooks: src/hook/tables/LocomotableMotion.cpp, tests:
// tests/sg_locomotable_motion.cpp, status: db/status/cLocomotable.jsonl.
//
// The walk record they read is lane 261127b's LocoWalkState (sg/LocomotableFollow.h): the live one at object +0x1a4.
// The words used here: +0 the kind, +4 the path (a cIPath face), +0x1c the request (a cIChoreoRequestLoco face, the
// walk's choreography), +0x24 the walk's start tick, +0x50 its speed (distance per tick without a request), +0xa4 the
// fraction of the path already behind it when the walk started.
#include "sg/cILocomotable.h"

#include <cstdint>

namespace nTSSG {

// The hooks' entry points (thiscall bodies as __fastcall: the object's primary face in ecx, edx unused).
struct cLocomotableMotionBodies {
    // 62 (0x285740, ret 8): the object's position at `time`: on a walk with a path of non-zero length, the path's point
    // at DistanceAt(time) carried into the parent's world frame (identity without a parent); otherwise the object's own
    // world translation. Three floats to `out`; returns out.
    static float *__fastcall PositionAt(cLocomotableOwnVirtuals *self, void *, float *out, int32_t time);
    // 63 (0x285080, ret 12): the unit direction (x, y, 0) the walk `walk` faces at `time`: a turn in place turns from
    // its start heading to its end heading over the request's ticks; a path walk takes the path's direction at the
    // distance walked, rotated into the parent's frame, or the request's end heading once past the path's end; with no
    // walk, the object's own heading. A heading h gives (-sin h, cos h, 0). Returns out.
    static float *__fastcall DirectionAt(cLocomotableOwnVirtuals *self, void *, float *out, LocoWalkState *walk,
                                         int32_t time);
    // 64 (0x282430, ret 4): the distance along the live walk's path at `time`, at most the path's length: from the
    // request's animation time plus the speed blend's integral (or the request's speed) over the ticks since it
    // started, or without a request from the walk's speed. 0 before the walk's tick or with no walk. x87 return; a
    // turning walk (kind 7) answers fraction * length unrounded.
    static double __fastcall DistanceAt(cLocomotableOwnVirtuals *self, void *, int32_t time);
    // 65 (0x283830, ret 16): whether two points moving in a straight line over the same interval come within
    // `radius` (2D, x and y): `a` and `b` are each a start point and an end point (six floats, z not read). On true,
    // `t` is the fraction of the interval at which they first meet (0 when they start within reach). `this` is not
    // read.
    static uint8_t __fastcall PointsMeet(cLocomotableOwnVirtuals *self, void *, const float *a, const float *b,
                                         float radius, float *t);
    // 67 (0x282a30, ret 12): the 2D distance at `time` from this object to the object `objectId` of the object
    // table, into `out`, when both are usable (available, not flagged, not in a linked object), distinct and of one
    // category; false otherwise (out untouched).
    static uint8_t __fastcall DistanceToObject(cLocomotableOwnVirtuals *self, void *, int32_t time, int16_t objectId,
                                               float *out);
    // 66 (0x282c20, ret 20): the first person this one's walk runs into between `time0` and `time1`. Each person of
    // the lot (the object module's list) that is usable, not `ignoreId`, not this object and of its category is
    // tested on its live walk and, when this object has a saved walk, its saved one: its footprint (position and a
    // back point by body) against this one's (position, front and back points), by PointsMeet (65) at radii by body
    // and posture. On a meeting: the earliest person's id to *outId and the tick of the meeting to *outTick, true.
    // *outId is cleared once this object is usable; nothing is written when it is not.
    static uint8_t __fastcall FirstCollision(cLocomotableOwnVirtuals *self, void *, int32_t time0, int32_t time1,
                                             int16_t *outId, int32_t *outTick, int16_t ignoreId);
};

} // namespace nTSSG
