#include "world/PathHeuristics.h"

#include <algorithm>
#include <cmath>

namespace nPathPlanner {

namespace {

constexpr float kNoiseStart = 3.0f;   // 0xd9ff30: no noise nearer than this, and the most noise
constexpr float kNoiseFull = 6.0f;    // 0xda7868: the noise fades in up to this distance
constexpr float kNoisePerCost = 0.1f; // 0xda74f0: the noise's range per unit of cost so far

// The 2D distance: the squares summed in float, the root taken in double.
float Distance(float x, float y, const float *goal)
{
    const float dx = x - goal[0];
    const float dy = y - goal[1];
    return float(std::sqrt(double(dx * dx + dy * dy)));
}

} // namespace

// 0x20d380: level and cost unused.
float cDistancePathHeuristic::Estimate(float x, float y, float, float, const float *goal) { return Distance(x, y, goal); }

// The planner's inline construction (0x201ba0): the generator seeded from the clock (its call returns to 0x201baf).
cNoisyDistancePathHeuristic::cNoisyDistancePathHeuristic() { mRandom.ConstructAt(UINT32_MAX, 0x201baf); }

// 0x20d3f0: the noise drawn in [0, range) and rounded to float. The original leaves the faded sum on the x87 stack in
// extended precision, and its callers round it to float when they store it (fstp 0x20ae9b / 0x20b088, after the
// calls at 0x20ae95 / 0x20b082). Ours works the fade in double and rounds to float here: the two can differ only when
// the double result lies within half a double ulp of a float rounding boundary, which the 4,000-case test never met.
float cNoisyDistancePathHeuristic::Estimate(float x, float y, float, float costSoFar, const float *goal)
{
    const float distance = Distance(x, y, goal);
    if (kNoiseStart > distance) return distance;
    const float range = std::min(costSoFar * kNoisePerCost, kNoiseStart);
    if (kNoiseFull > distance) {
        const float noise = float(mRandom.RandomDoubleRangeUniform(0.0, range));
        return float(double(distance) + double(noise) * ((double(distance) - kNoiseStart) / kNoiseStart));
    }
    const float noise = float(mRandom.RandomDoubleRangeUniform(0.0, range));
    return noise + distance;
}

float __fastcall cPathHeuristicAdapters::Distance(cDistancePathHeuristic *self, void *, float x, float y, float level,
                                                  float costSoFar, const float *goal)
{
    return self->cDistancePathHeuristic::Estimate(x, y, level, costSoFar, goal);
}

float __fastcall cPathHeuristicAdapters::NoisyDistance(cNoisyDistancePathHeuristic *self, void *, float x, float y,
                                                       float level, float costSoFar, const float *goal)
{
    return self->cNoisyDistancePathHeuristic::Estimate(x, y, level, costSoFar, goal);
}

} // namespace nPathPlanner
