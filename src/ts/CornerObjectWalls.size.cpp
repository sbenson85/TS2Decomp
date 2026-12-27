// The walls an elevator brings (src/ts/CornerObjectWalls.h). Built for size, as the original is.
#include "ts/CornerObjectWalls.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/cTSObject.h"
#include "ts/ObjectParts.h"
#include "ts/cTSUserToolUndoableWall.h"
#include "world/ObjectPlacementValidate.h" // PartOffsetFromLead
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileRects.h"
#include "world/WorldWallEdits.h"
#include "world/cPartitionManager.h"

using ifaces::ObjectTrackerHost;
using nTSWorld::cIWorldDB;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;

namespace cornerwalls {
namespace {

constexpr uint32_t kBareWallId = 0x12c;

WorldTile TileOf(const worldmath::TileQuadrant &side)
{
    return {side.x, side.y, side.level, static_cast<int8_t>(side.quadrant)};
}

// Both sides of the wall have an object that needs it.
bool IsShared(const WallSegment &wall, cIWorldDB *world)
{
    worldmath::TileQuadrant quadrants;
    const WorldTile front = TileOf(*worldrect::SegmentToQuadrants(&quadrants, &wall.from.x));
    const bool isFrontUsed = HasObjectWithWalls(&front, world);
    const WorldTile back = TileOf(*worldrect::ReversedSegmentToQuadrants(&quadrants, &wall.from.x));
    const bool isBackUsed = HasObjectWithWalls(&back, world);
    return isFrontUsed && isBackUsed;
}

} // namespace

// 0x6b04ff
void __cdecl RemoveWallsOf(cTSObject *wallOwner, cTSUserToolUndoableWall *record)
{
    TileEdgeSegmentSet walls;
    const int32_t facing = wallOwner->GetFacingNotch();
    WorldPoint position;
    wallOwner->GetDefinitionKey(&position);
    ListWallsOf(wallOwner, &facing, &position.x, &walls);
    if (!record) return;

    // Which are shared is settled before the first one goes.
    cIWorldDB *const world = worldsvc::GetWorldDB();
    std::vector<WallSegment> removed;
    for (const WallSegment &wall : walls) {
        if (!IsShared(wall, world)) removed.push_back(wall);
    }
    for (const WallSegment &wall : removed) RemoveBareWall(record, &wall);
}

// 0x6a010d
bool __cdecl ListWallsOf(cTSObject *wallOwner, const int32_t *facing, const float *position, TileEdgeSegmentSet *out)
{
    cRZAutoRefCount<ObjectTrackerHost> tracker;
    if (!wallOwner->QueryInterface(objectparts::kTrackerIid, tracker.AsPPVoid())) return false;
    ObjectTrackerHost *const lead = tracker->GetLeadHost();

    const WorldPoint &at = *reinterpret_cast<const WorldPoint *>(position);
    WorldPoint offset;
    ObjectPlacement::PartOffsetFromLead(&offset.x, tracker.Get(), facing);
    const WorldPoint leadPosition{at.x - offset.x, at.y - offset.y, at.level - offset.level};

    for (ObjectTrackerHost *part = lead; part; part = part->GetNextHost()) {
        ObjectPlacement::PartOffsetFromLead(&offset.x, part, facing);
        const WorldPoint partPosition{leadPosition.x + offset.x, leadPosition.y + offset.y,
                                      leadPosition.level + offset.level};
        const int32_t count = part->GetMainObject()->CountAttribute67LowBits();
        for (int32_t i = 0; i < count; ++i) {
            float side[6];
            part->GetMainObject()->GetAttribute67CornerRect(side, i);
            float turned[6];
            worldrect::RotateRect(turned, side, facing);
            WallSegment moved;
            worldrect::OffsetRect(&moved.from.x, turned, &partPosition.x);
            WallSegment wall;
            worldrect::CanonicalSegment(&wall.from.x, &moved.from.x);
            if (out) out->insert(wall);
        }
    }
    return true;
}

// 0x6bb7ae
bool RemoveBareWall(cTSUserToolUndoableWall *record, const WallSegment *segment)
{
    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    if (!partitions->HasBareSegment(segment)) return false;
    const WallSegment wall = partitions->BareSegment(segment); // as it was put up, which may be the other way round
    worldwalls::RemoveBareSegment(&wall);
    const nTSWorld::WorldName noPattern{};
    record->RecordRemoval(&wall, &kBareWallId, &noPattern, &noPattern, 0);
    return true;
}

// ---- hook entry points ----

bool __fastcall Adapters::RemoveBareWall(cTSUserToolUndoableWall *record, void *, const WallSegment *segment)
{
    return cornerwalls::RemoveBareWall(record, segment);
}

} // namespace cornerwalls
