#pragma once
#include "rz/cRZRandom.h"

#include <cstddef>
#include <cstdint>

// The path planner's search heuristics and the interfaces of its game-side filters (lane 261211q, row WL-P1a). RVAs are
// 1.18.0.187. The planner's search slot 18 (0x201b40) builds one heuristic of each kind on its stack (the plain one at
// ebp-0x18, the noisy one's table at ebp-0x90 and its generator at ebp-0x88) and hands the A* search one of them, which
// calls slot 0 per node (calls 0x20ae95 and 0x20b082; fstp 0x20ae9b and 0x20b088 store the result as a float). The filters are built by the game (cTSPathFilter.h).
namespace nPathPlanner {

struct cPortalSideWords;

// A search heuristic: the estimated cost from (x, y) on `level` to `goal` ({x, y}), given the cost so far. No table of
// its own in the image (pure).
class cPathHeuristic {
public:
    virtual float Estimate(float x, float y, float level, float costSoFar, const float *goal) = 0; // 0 (ret 0x14)
};

// The straight-line distance (table 0xda74d4).
class cDistancePathHeuristic : public cPathHeuristic {
public:
    float Estimate(float x, float y, float level, float costSoFar, const float *goal) override; // 0, 0x20d380
};
static_assert(sizeof(cDistancePathHeuristic) == 4, "cDistancePathHeuristic: the table only");

// The straight-line distance with noise past 3 units, up to a tenth of the cost so far (at most 3), faded in up to 6
// units (table 0xda74dc).
class cNoisyDistancePathHeuristic : public cPathHeuristic {
public:
    cNoisyDistancePathHeuristic();

    float Estimate(float x, float y, float level, float costSoFar, const float *goal) override; // 0, 0x20d3f0

    // Unused: neither the planner's inline construction (0x201ba0) nor slot 0 touches it.
    uint32_t mUnused04 = 0;
    cRZRandom mRandom; // +0x08, seeded from the clock (UINT32_MAX)
};
static_assert(offsetof(cNoisyDistancePathHeuristic, mRandom) == 8 && sizeof(cNoisyDistancePathHeuristic) == 0x14,
              "cNoisyDistancePathHeuristic layout");

// The game's say on where a planned path may go (pure).
class cPathFilter {
public:
    // 0: the object the path is planned for (its id; null for none).
    virtual void SetObject(const int16_t *objectId) = 0;
    // 1: the clearance kept around the path.
    virtual float Clearance() = 0;
    // 2: whether the path's turns are restricted (true while snapping to an object's facing).
    virtual bool IsRestricted() = 0;
    // Endpoint mode passed to SnapAngle by BendToFacings (0x200c70).
    // kSnapStart snaps relative to the object's facing; the other three snap to the nearest eighth-turn.
    enum SnapAngleMode : int32_t {
        kSnapStart = 0,
        kSnapGoal = 1,
        kSnapPortalEntry = 2,
        kSnapPortalExit = 3,
    };

    // 3: an angle snapped to the eighth-turns; kSnapStart (0) snaps relative to the object's facing.
    virtual float SnapAngle(float angle, int32_t mode) = 0;
};

// The game's say on where a path meets a portal (pure).
class cPortalPointFilter {
public:
    // 0: the object the path is planned for (its id; null for none).
    virtual void SetObject(const int16_t *objectId) = 0;
    // 1: the point (*x, *y) moved for a portal side approached at `angle`; `words` are that side's words (cPortal
    // 0x204ff0 passes &mSideWords[side]).
    virtual void AdjustPoint(float *x, float *y, float angle, const cPortalSideWords *words) = 0;
};

// The hook entries of the heuristics' bodies (the planner builds them inline, under the image's tables).
struct cPathHeuristicAdapters {
    static float __fastcall Distance(cDistancePathHeuristic *self, void *, float x, float y, float level,
                                     float costSoFar, const float *goal);
    static float __fastcall NoisyDistance(cNoisyDistancePathHeuristic *self, void *, float x, float y, float level,
                                          float costSoFar, const float *goal);
};

} // namespace nPathPlanner
