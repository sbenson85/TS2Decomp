#pragma once
// The prefix an animation name starts with for a sim of a given species and age (lane 261127c): "a-" for an adult
// human's own animations ("a-idle"), "a2" before the other party's letter for one done to someone ("a2a-", "a2o-").
// cAnimatable's slots 25 (0x26d150) and 40 (0x26e5d0) append them to the names they build.
//
// Both read the sim object (the interface 0x5a69d3d5, playback::kIidSimObject) through its slot 10, the attribute read
// (index, 1) that StartAnimation (sg/AnimatableStartAnimation.cpp) also uses: attribute 0xba the species, 0x3a the age.
#include <cstdint>

namespace nTSSG {

// 0x270660 (cdecl): the species' letter for the age band, then '-'; null for an unknown species.
const char *__cdecl AnimPrefixFor(void *simObject);
// 0x270750 (cdecl): the same letter, then '2'.
const char *__cdecl AnimPrefixToFor(void *simObject);

} // namespace nTSSG
