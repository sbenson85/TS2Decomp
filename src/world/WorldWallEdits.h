#pragma once
// nTSWorld's helper module: walls, fences and posts added and removed through the cached world database's partition
// manager. All but RemovePostAt do nothing when the database has no partition manager; the database itself is not
// checked.
#include <cstdint>

#include "world/WorldStructureQueries.h" // WallSegment
#include "world/cWorldDB.h"

namespace worldwalls {

using worldstructure::WallSegment;

void __cdecl RemoveWall(const WallSegment *segment);        // 0x7f2200
void __cdecl RemoveUnnamedWall(const WallSegment *segment); // 0x7f2010
void __cdecl RemoveBareSegment(const WallSegment *segment); // 0x7f2140
void __cdecl RemoveFence(const WallSegment *segment);       // 0x7f21a0
// 0x7f2070: the post at the vertex, if any, removed: as its id when the catalog has the id and its kind is 1, 2 or 3,
// plainly when the catalog does not have it, and not at all for a catalog entry of another kind. The partition manager
// is not checked for null.
void __cdecl RemovePostAt(const nTSWorld::LayerVertex *vertex);
// 0x7f1df0: added the way the part's kind calls for; the pattern names are used for walls and fences only.
void __cdecl AddWallOfKind(const uint32_t *id, const WallSegment *segment, const nTSWorld::WorldName *nameA,
                           const nTSWorld::WorldName *nameB);

// 0x7f2410: a post belongs at the vertex: walls end, meet, turn or change there, a fence arch stands there, or a post
// already does. `postId` (may be null) then gets the one that fits best.
bool __cdecl NeedsPost(const nTSWorld::LayerVertex *vertex, uint32_t *postId);

} // namespace worldwalls
