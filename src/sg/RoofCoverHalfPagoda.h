#pragma once
// The half pagoda's roof cover test (lane 261117i, scenegraph row LT3j6): the third pagoda variant of the cover tests in
// sg/RoofCover.h (lane 261116e's IsRoofPointCovered and lane 261116k's IsPagodaPointCovered are its models).
#include <cstdint>

namespace nTSSG {

// 0x3eda60 (__cdecl, 804 B; callers the diagonal pagoda half gable's (0x3deed0) and pagoda hipped's (0x3dfb30, 0x3e07b0)
// slot 14): whether a roof covers the point of the roof with this id. False when the roof manager says the roof does
// not hold the point (slot 32); else true for the first other roof of the level's list (slot 26, all) that stands more
// than 0.01 above this one there (its height less this roof's offset, unless it is a diagonal kind on the same level
// with the same offset), is not on the point's edge at a higher level, passes IsRoofPointCovered's gable-kind test (10,
// 11, 13: both such kinds with the same flag25 and not both on an edge), is not on an edge (slot 35 asked again) and
// stands on a higher level than this roof. The fourth word is unused; nothing is written.
bool __cdecl IsHalfPagodaPointCovered(uint32_t roofId, const float *point, int32_t level, uint32_t unused);

} // namespace nTSSG
