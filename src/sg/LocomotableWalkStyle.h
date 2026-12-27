#pragma once
// nTSSG::cLocomotable's walk styles and route points (lane 261127o, cluster AN-LOCO-3): the loco sets a walker's
// choreography handler animates from (primary slot 56 LoadWalkStyles, through ParseWalkStyle, which reads one style
// spec into a set) and the two helpers face slot 0 (BeginFollow, 0x27f720, not yet ours) reads its route points with.
// Hooks: src/hook/tables/LocomotableWalkStyle.cpp, tests: tests/sg_locomotable_walk_style.cpp, status:
// db/status/LocomotableWalkStyle.jsonl. docs/subsystems/animation.md (lane 261127o) has BeginFollow's phases.
#include "sg/LocomotableFollow.h"

#include <cstdint>

struct cRZStringVector; // rz/cRZCmdLine.h
namespace nGZSceneDBAnim {
class cILocoSet; // sg/cLocoSet.h
} // namespace nGZSceneDBAnim

namespace nPathPlanner {
class cIPath; // world/PathPlannerPath.h
} // namespace nPathPlanner

namespace nTSSG {

struct cLocomotableWalkStyleBodies {
    // 0x27dc00 (cdecl): the style spec `spec` (lowercased) read into `sink`. The spec is a "," separated list of items
    // `name` or `name(fallback)`; a name may carry a scale, `name@scale` (read with atof, unless `prefix` starts with
    // 'p'; 1.0 otherwise), and a ")" ends it. For each item the name is tried, then (when it found nothing) the
    // fallback. A name not already containing `suffix` gets it appended to the prefix and the age part. The animation
    // looked up (the scene graph system `system`, slot 26):
    //   - a name containing "turn", or "step" but not "stepinplace": `<prefix><name>-<angle>_anim` for the angles 0, 45,
    //     90, 135 and 180 (five lookups);
    //   - one containing neither "pose" nor "stepinplace": `<prefix><gender><name>_anim`;
    //   - otherwise `<prefix><name>_anim`;
    // each retried with the age part in place of the prefix when not found and the age part is not empty. A resource
    // counts when its kind (slot 38) is not 0 and, for a time-based cycle (kind 100), its Time() is above 0 (NaN is not):
    // its name goes to `names` (when given) and it is added to `sink` (when given) with the scale.
    static void __cdecl ParseWalkStyle(void *system, nGZSceneDBAnim::cILocoSet *sink, const char *spec,
                                       const char *prefix, const char *gender, const char *age, const char *suffix,
                                       cRZStringVector *names);

    // Primary slot 56 (0x27ec20, ret 4; cLocomotable's and cPerson's): the walker's loco sets. Without `allCategories`:
    // the choreo queue's (FindExtension 0x1aff3bd4) loco handler (FindHandler 0xdc152dbf) is needed (false without one)
    // and the sets are for the walker's own name parts (primary 25); with it, for each of the 12 fixed categories (e-
    // female/male with a-, a- female/male, t- female/male with a-, then c-, p-, d-, w-, f-, k-). Per category and each of
    // walk and run (k 0, 1): a new loco set (class 0xcb05b68b), given k and pushed on the handler and made its set (no
    // handler: neither); the three style specs of string table 0x84, instance species * 6 + k * 3 + j + 1 (species 1
    // for the person data 0xba values 1-3, else the value; 0 for no person), read into it with the suffix "walk" or
    // "run" for a 'p' prefix (empty otherwise). True.
    static uint8_t __fastcall LoadWalkStyles(cLocomotableMembers *self, void *, uint8_t allCategories);

    // 0x2875c0 (cdecl): the route point `index`: route A's (slot 4) while below its count (slot 3, unsigned; no route A
    // counts as none), else route B's point baseB + index. The routes are the path planner's paths.
    static uint8_t *__cdecl RoutePointAt(uint32_t index, nPathPlanner::cIPath *routeA,
                                         nPathPlanner::cIPath *routeB, int32_t baseB);

    // 0x287520 (cdecl): the route point's world position: its x and y as 16.16 (truncated, the pair stored y first),
    // its level word + 1 (to *outLevel), the ground position, and the surface height (0x7e4c00) as z. *outWord40 gets
    // the point's +0x40 word, *outShort its +0x44 short. Returns out.
    static float *__cdecl RoutePointPosition(float *out, uint32_t index, void *routeA, void *routeB, int32_t baseB,
                                             int32_t *outLevel, uint32_t *outWord40, int32_t *outShort);
};

} // namespace nTSSG
