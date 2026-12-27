// The rules for putting up and taking down walls (src/world/WallPlacementRules.h). Built for size, as the original is.
#include "world/WallPlacementRules.h"

#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h" // GetWallPartitions
#include "rz/StaticGetters2.h" // GetCachedSingletonB
#include "sg/SgSystemService.h"
#include "sg/cFenceManager.h"
#include "sg/cITSSGSystem.h"
#include "ts/ObjectParts.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ui/cTSMainToolbar.h"
#include "world/ObjectPlacementRules.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallVertex.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

using Object = ifaces::cTSObject;
using nTSWorld::cIWorldDB;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using objectparts::PartRef;
using ObjectPlacement::BoundBox;
using ObjectPlacement::kOnGround;
using ObjectPlacement::SnapErrorReport;
using ObjectPlacement::Vec3;

namespace wallplacement {
namespace {

// Attributes of an object.
constexpr uint32_t kHiddenAttribute = 0x22; // not 0: not shown, and it does not count here
constexpr uint32_t kPlacementAttribute = 0x2a;
constexpr uint16_t kIgnoredByArches = 0x400; // of kPlacementAttribute
constexpr uint32_t kUserCountAttribute = 0x3e;

constexpr int32_t kPersonKind = 2;

// cIPartitionManager::GraphForKind
constexpr int32_t kSolidWallGraph = 5;
constexpr int32_t kUnnamedWallGraph = 6; // the fence arches
constexpr int32_t kWallGraph = 7;

constexpr PartitionKind kKinds[] = {PartitionKind::Wall,     PartitionKind::Fence,         PartitionKind::FenceArch,
                                    PartitionKind::HalfWall, PartitionKind::InvisibleWall, PartitionKind::StageWall};

constexpr uint32_t kRoad = 7;          // worldheights::IsPointInLotRoadZone: the lot's whole street side
constexpr uint32_t kNone = 0xffffffff; // no deck foundation or awning on a tile
constexpr int32_t kNoObject = -1;
constexpr float kSteepest = 1.7320508f; // 60 degrees

constexpr uint32_t kUnidentifiedWallId12C = 0x12c; // UNKNOWN: which wall; 0x7947da lets it stand wherever nothing is in the way

// Positions carry the level as the bits of their third number.
Vec3 PositionOf(const LayerVertex &vertex) { return {vertex.x, vertex.y, std::bit_cast<float>(vertex.level)}; }

void File(SnapState *report, Fault fault, const LayerVertex &vertex)
{
    report->Add(SnapErrorReport(fault, kOnGround, PositionOf(vertex)));
}
void File(SnapState *report, Fault fault, const WallSegment &wall)
{
    report->Add(SnapErrorReport(fault, kOnGround, BoundBox{PositionOf(wall.from), PositionOf(wall.to)}));
}
void File(SnapState *report, Fault fault, Object *object) { report->Add(SnapErrorReport(fault, object, 0)); }
void File(SnapState *report, Fault fault, const WorldTile &tile) { report->Add(SnapErrorReport(fault, kOnGround, tile)); }
void File(SnapState *report, Fault fault, const worldmath::TileQuadrant &quarters)
{
    report->Add(SnapErrorReport(fault, kOnGround, quarters));
}

WorldTile AsTile(const worldmath::TileQuadrant &tile)
{
    return {tile.x, tile.y, tile.level, static_cast<int8_t>(tile.quadrant)};
}

// The quarters of a tile on the two sides of the wall.
WorldTile TileOnSide(const WallSegment &wall)
{
    worldmath::TileQuadrant tile;
    worldrect::SegmentToQuadrants(&tile, &wall.from.x);
    return AsTile(tile);
}
WorldTile TileOnOtherSide(const WallSegment &wall)
{
    worldmath::TileQuadrant tile;
    worldrect::ReversedSegmentToQuadrants(&tile, &wall.from.x);
    return AsTile(tile);
}

bool IsDiagonal(const WallSegment &wall) { return wall.from.x != wall.to.x && wall.from.y != wall.to.y; }

float HeightAt(const LayerVertex &vertex)
{
    const WorldPoint point{vertex.x, vertex.y, vertex.level};
    return static_cast<float>(worldheights::GroundHeightAt(&point));
}

// Where the object is now.
const FootprintCache &FootprintOf(Object *placed, WorldPoint *position)
{
    int32_t facing = placed->GetFacingNotch();
    placed->GetDefinitionKey(position);
    return ObjectPlacement::ObjectTraits::Footprint(placed, &position->x, &facing);
}

// The object `index` of the tile, footprints counted. Null for one that is hidden.
Object *ShownObject(int32_t index, const WorldTile &tile)
{
    auto *const object = static_cast<Object *>(worldobjects::TileObject(index, &tile, 1));
    return object && object->GetAttribute(kHiddenAttribute) == 0 ? object : nullptr;
}

// Something hangs on the wall. The interface takes a pointer to what it does not change.
bool HangsOn(Object *hanging, const WallSegment *wall) { return hanging->OwnsWallSegment(const_cast<WallSegment *>(wall)); }

// The object lets no wall stand there.
bool KeepsOff(Object *obstacle, const WallSegment *wall)
{
    return obstacle->MatchesPlacementSegmentB(const_cast<WallSegment *>(wall));
}

bool HasUsers(Object *used) { return static_cast<int16_t>(used->GetAttribute(kUserCountAttribute)) > 0; }

// The space a post takes at the end of a wall.
struct PostArea {
    explicit PostArea(const LayerVertex &end)
        : left(end.x - kReach), right(end.x + kReach), bottom(end.y - kReach), top(end.y + kReach)
    {
    }
    bool Overlaps(const FootprintRect &rect) const
    {
        return rect.x1 < rect.x2 && rect.y1 < rect.y2 && left < rect.x2 && rect.x1 < right && bottom < rect.y2 &&
               rect.y1 < top;
    }
    bool Overlaps(const FootprintCache &footprint) const
    {
        const FootprintRects &rects = RectsOf(&footprint);
        return Overlaps(FootprintRect{footprint.mMinX, footprint.mMinY, footprint.mMaxX, footprint.mMaxY}) &&
               std::any_of(rects.begin(), rects.end(), [this](const FootprintRect &rect) { return Overlaps(rect); });
    }

    static constexpr float kReach = 0.05f;
    float left, right, bottom, top;
};

} // namespace

// 0x79425a
bool __cdecl CanRemoveFenceArch(const WallSegment *wall, SnapState *report)
{
    // The partition manager's "unnamed" walls are the fence arches.
    if (worldsvc::GetWorldDB()->GetPartitions()->HasUnnamedSegment(wall)) return true;
    if (report) File(report, kNothingThere, *wall);
    return false;
}

// 0x7942c4
bool __cdecl CanRemoveWall(const WallSegment *wall, SnapState *report)
{
    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    bool allowed = true;
    if (!partitions->HasWallSegment(wall) && !partitions->HasFenceSegment(wall)) {
        if (!report) return false;
        File(report, kNothingThere, *wall);
        allowed = false;
    }
    if (!IsWallSideFree(wall, report)) {
        if (!report) return false;
        allowed = false;
    }
    const WallSegment otherSide{wall->to, wall->from};
    return IsWallSideFree(&otherSide, report) && allowed;
}

// 0x79195e
bool __cdecl IsWallSideFree(const WallSegment *wall, SnapState *report)
{
    const WorldTile tile = TileOnSide(*wall);
    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!world->IsInside(&tile)) return true;

    bool free = true;
    const int32_t count = world->CountObjects(&tile);
    for (int32_t index = 0; index < count; ++index) {
        Object *const object = ShownObject(index, tile);
        if (!object) continue;
        if (object->ObjectKind() == kPersonKind) {
            if (!report) return false;
            File(report, kPersonInTheWay, object);
            free = false;
        }

        PartRef part;
        if (!object->QueryInterface(objectparts::kTrackerIid, part.AsPPVoid())) {
            if (HangsOn(object, wall) && IsInUse(object, report)) {
                if (!report) return false;
                free = false;
            }
            continue;
        }
        // From the first part on the wall on, one that is in use holds it.
        bool onWall = false;
        bool inUse = false;
        for (part = part->GetLeadHost(); part; part = part->GetNextHost()) {
            Object *const main = part->GetMainObject();
            onWall = onWall || HangsOn(main, wall);
            if (!onWall) continue;
            inUse = inUse || IsInUse(main, report);
            if (!inUse) continue;
            if (!report) return false;
            free = false;
        }
    }
    return free;
}

// 0x7923ce
bool __cdecl IsInUse(Object *used, SnapState *report)
{
    if (HasUsers(used) || used->IsAttribute8Bit5Set()) {
        if (report) File(report, kObjectInUse, used);
        return true;
    }
    if (!used->ForwardsPrimitives()) return false;
    for (PartRef part = objectparts::LeadPart(used); part; part = part->GetNextHost()) {
        if (!part->GetMainObject()->IsAttribute8Bit5Set() && !HasUsers(part->GetMainObject())) continue;
        if (report) File(report, kObjectInUse, part->GetMainObject());
        return true;
    }
    return false;
}

// 0x794e95
bool __cdecl IsDeletableWith(uint32_t tools, const uint32_t *wallId)
{
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    if (!catalog) return true;
    auto *const wall = static_cast<cITSProductPartition *>(catalog->FindWallPartByKey(*wallId));
    return !wall || wall->HasDeleteTools(tools);
}

// 0x79479e
bool __cdecl CanPlaceWall(const WallSegment *wall, const uint32_t *wallId, SnapState *report)
{
    if (!FitsSite(wall, wallId, report)) return false;
    if (worldcatalog::IsKind2(wallId)) return CanPlaceFenceArch(wall, wallId, report);
    if (*wallId == kUnidentifiedWallId12C) return true;
    if (!IsClearOfObjects(wall, wallId, report)) return false;
    if (worldcatalog::IsKind3(wallId)) return IsOffLotEdge(wall, wallId, report) && SuitsGround(wall, wallId, report);
    if (worldcatalog::IsKind0Or3(wallId) || worldcatalog::IsFenceId(wallId)) return IsOffLotEdge(wall, wallId, report);
    return SuitsGround(wall, wallId, report);
}

// 0x79460d
bool __cdecl CanPlaceFenceArch(const WallSegment *wall, const uint32_t *, SnapState *report)
{
    // Unlike a wall (IsOffLotEdge) it may stand along the lot's edge: one tile beside it is enough.
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const WorldTile side = TileOnSide(*wall);
    const WorldTile otherSide = TileOnOtherSide(*wall);
    bool allowed = world->IsInterior(&side) || world->IsInterior(&otherSide);
    if (!allowed) {
        if (!report) return false;
        File(report, kTooNearLotEdge, *wall);
    }

    const bool hasObjectAtFrom = worldobjects::ObjectAtVertex(&wall->from) != nullptr;
    const bool hasObjectAtTo = worldobjects::ObjectAtVertex(&wall->to) != nullptr;
    if (hasObjectAtFrom || hasObjectAtTo) {
        if (!report) return false;
        if (hasObjectAtFrom) File(report, kPostObjectInTheWay, wall->from);
        if (hasObjectAtTo) File(report, kPostObjectInTheWay, wall->to);
        allowed = false;
    }

    if (HasRoomForArchPosts(wall)) return allowed;
    if (report) File(report, kObjectInTheWay, *wall);
    return false;
}

// 0x791b4b
bool __cdecl HasRoomForArchPosts(const WallSegment *wall)
{
    const PostArea posts[] = {PostArea(wall->from), PostArea(wall->to)};
    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService())) {
        auto *const fences = static_cast<nTSSG::cIFenceManager *>(system->GetFenceManager());
        if (fences && (fences->HasPost(&wall->from) || fences->HasPost(&wall->to))) return false;
    }

    // The arch, and the segment that goes on from it at each end.
    const int32_t level = wall->from.level;
    const auto [minX, maxX] = std::minmax(wall->from.x, wall->to.x);
    const auto [minY, maxY] = std::minmax(wall->from.y, wall->to.y);
    const bool alongX = nGZCompGeom::NearlyEqual(std::fabs(wall->from.x - wall->to.x), 1.0f);
    const WallSegment before = alongX ? WallSegment{{minX - 1.0f, minY, level}, {minX, minY, level}}
                                      : WallSegment{{minX, minY, level}, {minX, minY - 1.0f, level}};
    const WallSegment after = alongX ? WallSegment{{maxX, minY, level}, {maxX + 1.0f, minY, level}}
                                     : WallSegment{{minX, maxY, level}, {minX, maxY + 1.0f, level}};

    for (const WallSegment &segment : {*wall, before, after}) {
        for (const WorldTile &tile : {TileOnSide(segment), TileOnOtherSide(segment)}) {
            const int32_t count = world->CountObjects(&tile);
            for (int32_t index = 0; index < count; ++index) {
                Object *const object = ShownObject(index, tile);
                if (!object || (object->GetAttribute(kPlacementAttribute) & kIgnoredByArches)) continue;
                WorldPoint position;
                const FootprintCache &footprint = FootprintOf(object, &position);
                if (posts[0].Overlaps(footprint) || posts[1].Overlaps(footprint)) return false;
            }
        }
    }
    return true;
}

// 0x794c3b
bool __cdecl IsOffLotEdge(const WallSegment *wall, const uint32_t *, SnapState *report)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    const WorldTile side = TileOnSide(*wall);
    const WorldTile otherSide = TileOnOtherSide(*wall);
    if (world->IsInterior(&side) && world->IsInterior(&otherSide)) return true;
    if (report) File(report, kTooNearLotEdge, *wall);
    return false;
}

// 0x79438f
bool __cdecl SuitsGround(const WallSegment *wall, const uint32_t *wallId, SnapState *report)
{
    bool allowed = true;
    if (worldcatalog::FenceDividesRoomKind1(wallId) && worldheights::SegmentOnDeckFoundation(&wall->from.x)) {
        // ORIGINAL-BUG: files it without asking whether there is a report (0x7943d1).
        File(report, kFenceOnFoundation, *wall);
        allowed = false;
    }

    Vec3 from, to;
    worldmath::WithGroundHeight(&from.x, &wall->from.x);
    worldmath::WithGroundHeight(&to.x, &wall->to.x);
    const float acrossX = to.x - from.x;
    const float acrossY = to.y - from.y;
    const float rise = std::fabs(to.z - from.z);
    const auto run = static_cast<float>(std::sqrt(static_cast<double>(acrossY * acrossY + acrossX * acrossX)));
    if (rise / run > kSteepest) {
        if (!report) return false;
        File(report, kTooSteep, *wall);
        allowed = false;
    }

    cIWorldDB *const world = worldsvc::GetWorldDB();
    const WorldTile side = TileOnSide(*wall);
    const WorldTile otherSide = TileOnOtherSide(*wall);
    if (world->IsInside(&side) && world->IsInside(&otherSide) && wall->from.level < 1) {
        const auto hasDeck = [world](const WorldTile &tile) {
            const uint32_t deck = world->GetDeckFoundation(&tile);
            return deck != kNone && !worldcatalog::IsDeckFoundationKind4(&deck); // a stage is no obstacle
        };
        if (hasDeck(side) || hasDeck(otherSide)) {
            if (!report) return false;
            File(report, kObjectInTheWay, *wall);
            allowed = false;
        }
    }

    if (wall->from.level < 0) {
        if (!report) return false;
        File(report, kBelowGround, *wall);
        allowed = false;
    }
    return allowed;
}

// ==== the site ====

// 0x79484c
bool __cdecl FitsSite(const WallSegment *wall, const uint32_t *wallId, SnapState *report)
{
    cIWorldDB *const world = worldsvc::GetWorldDB();
    worldmath::TileQuadrant quarters, otherQuarters;
    worldrect::SegmentToQuadrants(&quarters, &wall->from.x);
    worldrect::ReversedSegmentToQuadrants(&otherQuarters, &wall->from.x);
    const WorldTile side = AsTile(quarters);
    const WorldTile otherSide = AsTile(otherQuarters);

    // A fence may stand on the lot's edge, where only one side is inside.
    const bool isFence = worldcatalog::IsKind1Or3(wallId);
    const bool isSideInside = world->IsInside(&side);
    if (!isSideInside && !isFence) {
        if (report) File(report, kOutsideLot, side);
        return false;
    }
    const bool isOtherInside = world->IsInside(&otherSide);
    if (!isOtherInside && !(isFence && isSideInside)) {
        if (report) File(report, kOutsideLot, otherSide);
        return false;
    }

    bool fits = true;
    if (ConflictsWithWalls(wall, wallId, report)) {
        if (!report) return false;
        fits = false;
    }
    if (!worldcatalog::MayPlaceDiagonally(wallId) && IsDiagonal(*wall)) {
        if (!report) return false;
        File(report, kDiagonal, *wall);
        fits = false;
    }
    if (!static_cast<cITSMainToolbar *>(GetCachedSingletonB())->AreTilesUnlocked()) {
        const bool isSideLocked = !isSideInside || world->GetByteTile(&side);
        const bool isOtherLocked = !isOtherInside || world->GetByteTile(&otherSide);
        if (isFence ? isSideLocked && isOtherLocked : isSideLocked || isOtherLocked) {
            if (!report) return false;
            File(report, kTooNearLotEdge, side);
            fits = false;
        }
    }
    if (worldcatalog::UnidentifiedQueryD(wallId)) { // it needs a level bottom
        const float fromHeight = HeightAt(wall->from);
        const float toHeight = HeightAt(wall->to);
        if (fromHeight != toHeight) {
            if (!report) return false;
            File(report, kGroundNotLevel, *wall);
            fits = false;
        }
    }
    if (worldcatalog::RequiresSupportUnderneath(wallId) && !worldstructure::IsSegmentSupported(&wall->from.x)) {
        if (!report) return false;
        File(report, kNoSupport, *wall);
        fits = false;
    }
    if ((!isSideInside || worldheights::IsLevelBelowDeckFoundation(&quarters)) &&
        (!isOtherInside || worldheights::IsLevelBelowDeckFoundation(&otherQuarters))) {
        if (!report) return false;
        File(report, kInsideFoundation, quarters);
        fits = false;
    }
    if (!worldcatalog::IsSubmersible(wallId) && (!isSideInside || worldheights::AnyCornerAboveGround(&side)) &&
        (!isOtherInside || worldheights::AnyCornerAboveGround(&otherSide))) {
        if (!report) return false;
        File(report, kInWater, side);
        fits = false;
    }
    if (worldheights::IsSegmentInLotRoadZone(&wall->from.x, kRoad)) {
        if (!report) return false;
        File(report, kOnRoad, side);
        fits = false;
    }
    return fits;
}

// 0x792539
bool __cdecl ConflictsWithWalls(const WallSegment *wall, const uint32_t *wallId, SnapState *report)
{
    bool conflicts = false;
    if (worldcatalog::MayPlaceDiagonally(wallId) && CrossesDiagonal(wall, report, worldcatalog::IsFenceId(wallId))) {
        if (!report) return true;
        conflicts = true;
    }
    const uint32_t excludedOnEdge = worldcatalog::KindsExcludedOnEdge(wallId);
    const uint32_t excludedAtEnds = worldcatalog::KindsExcludedAtEnds(wallId);
    for (const PartitionKind kind : kKinds) {
        const uint32_t bit = 1u << static_cast<uint32_t>(kind);
        if ((excludedOnEdge & bit) && HasKindOnSegment(kind, wall)) {
            if (!report) return true;
            File(report, kAlreadyBuilt, *wall);
            conflicts = true;
        }
        WallSegment found;
        if ((excludedAtEnds & bit) &&
            (HasKindAtVertex(kind, &wall->from, &found) || HasKindAtVertex(kind, &wall->to, &found))) {
            if (!report) return true;
            Fault fault = kUnreported;
            if (kind == PartitionKind::FenceArch && worldcatalog::IsKind0Or3(wallId)) {
                fault = kFenceArchAtEnd;
            } else if (kind == PartitionKind::Wall && worldcatalog::IsKind2(wallId)) {
                fault = kWallAtArchEnd;
            }
            File(report, fault, found);
            conflicts = true;
        }
    }
    return conflicts;
}

// 0x794ecd
bool __cdecl CrossesDiagonal(const WallSegment *wall, SnapState *report, bool isFence)
{
    worldmath::TileQuadrant quarters;
    worldrect::SegmentToQuadrants(&quarters, &wall->from.x);
    const worlditer::TileCoord tile{quarters.x, quarters.y, quarters.level};
    nTSWorld::cIPartitionManager *const partitions = static_cast<nTSWorld::cIPartitionManager *>(GetWallPartitions());
    const bool hasDiagonal = isFence ? partitions->FenceOnDiagonal(&tile) : partitions->WallOnDiagonal(&tile);
    if (!IsDiagonal(*wall) || !hasDiagonal) return false;
    if (report) {
        const int32_t level = wall->from.level;
        File(report, kDiagonal, WallSegment{{wall->from.x, wall->to.y, level}, {wall->to.x, wall->from.y, level}});
    }
    return true;
}

// 0x7926af
bool __cdecl HasKindOnSegment(PartitionKind kind, const WallSegment *wall)
{
    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    if (kind == PartitionKind::FenceArch) return partitions->HasUnnamedSegment(wall);
    if (kind == PartitionKind::StageWall) return partitions->HasFenceSegment(wall);
    if (!partitions->HasWallSegment(wall)) return false;
    const uint32_t wallId = partitions->GetWallId(wall);
    return worldcatalog::Kind(&wallId) == static_cast<int32_t>(kind);
}

// 0x791393
bool __cdecl HasKindAtVertex(PartitionKind kind, const LayerVertex *vertex, WallSegment *found)
{
    const bool isArch = kind == PartitionKind::FenceArch;
    nTSWorld::cIPartitionManager *const partitions = worldsvc::GetWorldDB()->GetPartitions();
    nTSWorld::cIWallGraph *const graph = partitions->GraphForKind(isArch ? kUnnamedWallGraph : kWallGraph);
    nTSWorld::cIWallVertex *const post = graph->FindVertex(&vertex->x);
    if (!post) return false;
    nTSWorld::cIWallEdge *const first = post->FirstEdge();
    nTSWorld::cIWallEdge *edge = first;
    do {
        const WallSegment wall{*vertex, *reinterpret_cast<const LayerVertex *>(edge->DestVertex()->Position())};
        const uint32_t wallId = isArch ? partitions->UnnamedWallId(&wall) : partitions->GetWallId(&wall);
        if (worldcatalog::Kind(&wallId) == static_cast<int32_t>(kind)) {
            if (found) *found = wall;
            return true;
        }
        edge = edge->OnextC();
    } while (edge != first);
    return false;
}

// ==== the objects round it ====

// 0x794cf4
bool __cdecl IsClearOfObjects(const WallSegment *wall, const uint32_t *wallId, SnapState *report)
{
    bool clear = true;
    if (!IsWallSideClear(wall, wallId, report)) {
        if (!report) return false;
        clear = false;
    }
    const WallSegment otherSide{wall->to, wall->from};
    if (!IsWallSideClear(&otherSide, wallId, report)) {
        if (!report) return false;
        clear = false;
    }
    return IsClearOfAwnings(wall) && clear;
}

// 0x7920cf
bool __cdecl IsWallSideClear(const WallSegment *wall, const uint32_t *wallId, SnapState *report)
{
    const WorldTile tile = TileOnSide(*wall);
    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!world->IsInside(&tile)) return true;

    const bool isHalfWall = worldcatalog::IsKind3(wallId);
    const bool isSolid = worldcatalog::IsSolidWall(wallId) != 0;
    nTSWorld::cIWallGraph *const solidWalls = world->GetPartitions()->GraphForKind(kSolidWallGraph);
    // The object goes through a wall that stands already.
    const auto reachesOverWall = [&](Object *object) {
        if (object->CountPlacementSegmentsB() == 0 || !object->UnidentifiedSlot107()) return false;
        WorldPoint position;
        const FootprintCache &footprint = FootprintOf(object, &position);
        const FootprintRect bounds{footprint.mMinX, footprint.mMinY, footprint.mMaxX, footprint.mMaxY};
        if (!(bounds.x1 < bounds.x2 && bounds.y1 < bounds.y2)) return false;
        // ORIGINAL-BUG: the graph writes the wall it finds there over the one that is being checked, which is the
        // caller's (0x792278).
        return solidWalls->WallInRect(&bounds.x1, position.level, const_cast<float *>(&wall->from.x));
    };

    bool clear = true;
    const int32_t count = world->CountObjects(&tile);
    for (int32_t index = 0; index < count; ++index) {
        Object *const object = ShownObject(index, tile);
        if (!object) continue;
        if (object->ObjectKind() == kPersonKind) {
            if (report) File(report, kPersonInTheWay, object);
            return false;
        }
        if (isHalfWall && object->HasSiteFlag12()) continue;
        if (!KeepsOff(object, wall) && !CutsThroughObject(wall, object) && !(isSolid && reachesOverWall(object))) continue;
        if (!report) return false;
        File(report, kObjectInTheWay, object);
        clear = false;
    }

    for (const LayerVertex *const post : {&wall->from, &wall->to}) {
        if (world->ObjectAtVertex(post) == kNoObject) continue;
        if (!report) return false;
        File(report, kObjectInTheWay, *post);
        clear = false;
    }
    return clear;
}

// 0x79207a
bool __cdecl IsClearOfAwnings(const WallSegment *wall)
{
    if (!worldrect::IsUnitSegment(&wall->from.x)) return true; // not a diagonal
    const WorldTile tile = TileOnSide(*wall);
    return worldsvc::GetWorldDB()->GetAwning(&tile) == kNone;
}

// 0x791537
bool __cdecl CutsThroughObject(const WallSegment *wall, Object *object)
{
    if (!worldrect::IsUnitSegment(&wall->from.x)) return false; // not a diagonal
    WorldPoint position;
    const FootprintRects &rects = RectsOf(&FootprintOf(object, &position));
    TileLine line;
    FindTileLine(wall, &line);
    const auto lines = static_cast<uint8_t>(line);
    return std::any_of(rects.begin(), rects.end(), [&](const FootprintRect &rect) {
        return CoversTileLine(&rect, &lines, wall->from.level);
    });
}

// 0x792c22
void __cdecl FindTileLine(const WallSegment *wall, TileLine *line)
{
    const LayerVertex &from = wall->from;
    const LayerVertex &to = wall->to;
    if (from.x == to.x) {
        *line = TileLine::West;
    } else if (from.y == to.y) {
        *line = TileLine::South;
    } else {
        *line = (from.x < to.x) == (from.y < to.y) ? TileLine::Rising : TileLine::Falling;
    }
}

// 0x791057
bool __cdecl CoversTileLine(const FootprintRect *rect, const uint8_t *lines, int32_t level)
{
    if (!(rect->x1 < rect->x2 && rect->y1 < rect->y2)) return false;
    // A rectangle that only touches a line does not reach over it.
    constexpr float kMargin = 0.001f;
    const LayerVertex low{rect->x1 + kMargin, rect->y1 + kMargin, level};
    const LayerVertex high{rect->x2 - kMargin, rect->y2 - kMargin, level};
    worldmath::TileQuadrant first, last;
    worldmath::PositionToTileQuadrant(&first, &low.x);
    worldmath::PositionToTileQuadrant(&last, &high.x);
    // In the tiles at its corners it may lie wholly on one side of the diagonal.
    const bool startsEast = low.x - static_cast<float>(first.x) > 0.5f;
    const bool startsNorth = low.y - static_cast<float>(first.y) > 0.5f;
    const bool endsWest = high.x - static_cast<float>(last.x) < 0.5f;
    const bool endsSouth = high.y - static_cast<float>(last.y) < 0.5f;

    const worlditer::TileCoord from{first.x, first.y, first.level};
    const worlditer::TileCoord to{last.x, last.y, last.level};
    worlditer::TileBoxIterator box;
    for (box.Construct(&from, &to); !box.Done(); box.Next()) {
        worlditer::TileCoord tile;
        box.Get(&tile);
        const bool isWest = tile.x == first.x;
        const bool isEast = tile.x == last.x;
        const bool isSouth = tile.y == first.y;
        const bool isNorth = tile.y == last.y;
        const bool missesFalling =
            (isWest && isSouth && startsEast && startsNorth) || (isEast && isNorth && endsWest && endsSouth);
        const bool missesRising =
            (isWest && isNorth && startsEast && endsSouth) || (isEast && isSouth && endsWest && startsNorth);

        uint8_t covered = 0;
        if (!isWest) covered |= static_cast<uint8_t>(TileLine::West);
        if (!isSouth) covered |= static_cast<uint8_t>(TileLine::South);
        if (!missesRising) covered |= static_cast<uint8_t>(TileLine::Rising);
        if (!missesFalling) covered |= static_cast<uint8_t>(TileLine::Falling);
        if (*lines & covered) return true;
    }
    return false;
}

} // namespace wallplacement
