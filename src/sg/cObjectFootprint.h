#pragma once
// nTSSG::cObject's footprint: its wall segments (mSegments, one rect each, relative to the owner's position
// and facing, with a wall-cutout name each in mSegmentNames) put into the world (PlaceFootprint, primary slot 9) and taken
// out again (UnplaceFootprint, slot 10), with their helpers. Lane 261126s; layout and member names: sg/cObject.h
// (cObjectMembers). As in sg/cObjectBones.h the class itself is not declared yet, so the bodies are the hooks' entry
// points, each taking the object as the game hands it (`this` = the object base). Hooked at their RVAs
// (src/hook/tables/cObjectFootprint.cpp).
//
// Each segment the wall partitions know is either a wall (its wall id not of catalog kind 1 or 3, or of kind 3): the
// wall manager cuts it out under the segment's name; or a fence (kind 1): the fence segment comes down while the
// object stands there, and the fence posts where two of the object's fence segments meet go with it.
#include "sg/cObject.h"

#include <cstdint>
#include <set>

class cIGZString;

namespace nTSSG {

struct cObjectFootprintBodies {
    using Segment = cObjectMembers::Segment;
    // The local sets PlaceFootprint and UnplaceFootprint gather the fence segments in (each canonical, once), in
    // cLightingManager::SegmentLess order.
    struct SegmentOrder {
        bool operator()(const Segment &a, const Segment &b) const;
    };
    using SegmentSet = std::set<Segment, SegmentOrder>;

    // 0x25abc0 (ret 0): the segments and their names rebuilt from the owner's multi-tile object (its 0x5a6216f6
    // face): for each host from the tracker's first (GetNextHost), each footprint tile rect of its main object, moved
    // by the host's position less the first host's, with the name FormatSegmentName builds from
    // the object's string-table name (table 0x85, entry: the first host's main object's flag 0xcc + 1). Nothing
    // when the owner is not placed; the vectors are only emptied when it has no multi-tile face or the name is empty.
    static __declspec(noinline) void __fastcall BuildSegments(void *object, void *);
    // 0x258300 (ret 0x10): see cObject.h (PlaceFootprint). Builds the segments on first use (mSegmentsBuilt); stores the
    // position and facing as the last placed ones and clears mFootprintLifted.
    static __declspec(noinline) void __fastcall PlaceFootprint(void *object, void *, const float *position,
                                                               const int32_t *facing, uint32_t fenceArg,
                                                               uint32_t cutoutFlags);
    // 0x264350 (ret 0xc): see cObject.h (UnplaceFootprint). Sets mFootprintLifted.
    static __declspec(noinline) void __fastcall UnplaceFootprint(void *object, void *, const float *position,
                                                                 const int32_t *facing, uint32_t cutoutFlags);

    // 0x266b50 (ret 0xc): the wall manager's cutout for `rect` (system slot: GetWallManager), named `name`.
    static __declspec(noinline) void __fastcall SetWallCutout(void *object, void *, char *name, float *rect,
                                                              uint32_t flags);
    // 0x25d4c0 (ret 8): the fence segment at `rect` taken down (fence manager slot 9), when the object has an owner.
    // `unused` is PlaceFootprint's fenceArg.
    static __declspec(noinline) void __fastcall RemoveFenceSegment(void *object, void *, float *rect, uint32_t unused);
    // 0x266ed0 (ret 4): the fence segment at `rect` put back with its wall id (fence manager slot 8), when the object
    // has an owner and the world's partitions know a segment there whose id is of catalog kind 1 or 3.
    static __declspec(noinline) void __fastcall RestoreFenceSegment(void *object, void *, float *rect);
    // 0x25d530 (ret 4): the fence post at `point` taken down (fence manager slot 11), as RestorePost asks.
    static __declspec(noinline) void __fastcall RemovePost(void *object, void *, float *point);
    // 0x266fa0 (ret 4): the fence post at `point` put back with its post id (slot 10), when the object has an owner
    // and the world's partitions know a post there whose id is of catalog kind 1 or 3.
    static __declspec(noinline) void __fastcall RestorePost(void *object, void *, float *point);
    // 0x269d90 (ret 8): every end point two of the segments in `segments` share (each segment's first end, then its
    // second, against the ends seen before: level, then x, then y) gets RestorePost (`unplace`) or RemovePost, once
    // for each repeat. Nothing for fewer than two segments.
    static __declspec(noinline) void __fastcall ConnectPoints(void *object, void *, SegmentSet *segments,
                                                              uint8_t unplace);
    // 0x26b190 (ret 0xc; lane 261126ab): a segment's wall-cutout name: `out` = `prefix` then
    // "_<east/west>_<north/south>_<level>_<direction>_wallMask". The x and y are whole tiles taken from the rect's
    // ends (x0 = rect[0], x1 = rect[3], y0 = rect[1], y1 = rect[4]; rounded down, or up on the axis the segment does
    // not run along), the level is rect[2]'s raw word printed as an integer, and the direction (S, W, N, E, NW, SE,
    // SW, NE) says which way the segment runs. y > 0 prints "<y>E", y < 0 "<-y>W"; -x > 0 prints "<-x>N", -x < 0
    // "<x>S"; zero prints "0". `object` is not used.
    static __declspec(noinline) void __fastcall FormatSegmentName(void *object, void *, const float *rect,
                                                                  const char *prefix, cIGZString *out);
};

} // namespace nTSSG
