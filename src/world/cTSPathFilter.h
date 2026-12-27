#pragma once
#include "world/PathHeuristics.h"

#include <cstddef>
#include <cstdint>

// The game's path filters (lane 261211q, row WL-P1a): the routing code (0x452a30) news one of each, with their tables
// written inline (0x452aac and 0x452ad8), and hands them to the path planner. RVAs are 1.18.0.187.

// The path filter (table 0xdc879c, 0xc bytes): for a non-human object, paths snap to the eighth-turns of its facing.
class cTSPathFilter : public nPathPlanner::cPathFilter {
public:
    void SetObject(const int16_t *objectId) override;  // 0, 0x457840
    float Clearance() override;                        // 1, 0x4564e0
    bool IsRestricted() override;                      // 2, 0x4582f0 (true unless the object turns freely)
    float SnapAngle(float angle, int32_t mode) override; // 3, 0x457560

    int16_t mObjectId = 0;     // +0x04
    bool mSnaps = false;       // +0x06
    bool mTurnsFreely = true;  // +0x07
    float mFacing = 0.0f;      // +0x08 (radians, the object's notch angle negated)
};
static_assert(offsetof(cTSPathFilter, mObjectId) == 4 && offsetof(cTSPathFilter, mSnaps) == 6 &&
                  offsetof(cTSPathFilter, mTurnsFreely) == 7 && offsetof(cTSPathFilter, mFacing) == 8 &&
                  sizeof(cTSPathFilter) == 0xc,
              "cTSPathFilter layout");

// The portal point filter (table 0xdc87b0, 0xc bytes): a path's point at a portal is moved back along the approach by
// the object's portal offset (cTSObject slot 46).
class cTSPortalPointFilter : public nPathPlanner::cPortalPointFilter {
public:
    void SetObject(const int16_t *objectId) override;                                         // 0, 0x457940
    void AdjustPoint(float *x, float *y, float angle, const nPathPlanner::cPortalSideWords *words) override; // 1, 0x4574d0

    int16_t mObjectId = 0;          // +0x04
    uint8_t mUnidentified06[2] = {}; // padding before the float, never written or read
    float mOffset = 0.0f;           // +0x08
};
static_assert(offsetof(cTSPortalPointFilter, mObjectId) == 4 && offsetof(cTSPortalPointFilter, mOffset) == 8 &&
                  sizeof(cTSPortalPointFilter) == 0xc,
              "cTSPortalPointFilter layout");

// The hook entries (the filters are built inline under the image's tables).
struct cTSPathFilterAdapters {
    static void __fastcall SetObject(cTSPathFilter *self, void *, const int16_t *objectId);
    static float __fastcall Clearance(cTSPathFilter *self, void *);
    static bool __fastcall IsRestricted(cTSPathFilter *self, void *);
    static float __fastcall SnapAngle(cTSPathFilter *self, void *, float angle, int32_t mode);
    static void __fastcall PortalSetObject(cTSPortalPointFilter *self, void *, const int16_t *objectId);
    static void __fastcall AdjustPoint(cTSPortalPointFilter *self, void *, float *x, float *y, float angle,
                                       const nPathPlanner::cPortalSideWords *words);
};
