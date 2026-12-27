// The site and neighbour rules of object placement (lane 261214s): src/world/ObjectPlacementRules.h.
#include "world/ObjectPlacementRules.h"

#include <bit>

#include "compgeom/CompGeom.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "world/ObjectPlacementChecks.h"
#include "world/ObjectPlacementRects.h"
#include "world/ObjectPlacementValidate.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/cPartitionManager.h"
#include "world/cVertexLayer.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldOutsideSupport.h"

namespace ObjectPlacement {

namespace {

using ifaces::cTSObject;
using nTSWorld::LayerVertex;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using worldmath::TileQuadrant;

// The snap error codes these rules record (SnapErrorReport::mCode).
constexpr int32_t kErrorOutsideLot = 2;
constexpr int32_t kErrorLevelOutOfRange = 3;
constexpr int32_t kErrorRoomKind0 = 10;
constexpr int32_t kErrorNoRoomKind1 = 0xb;
constexpr int32_t kErrorObjectInTheWay = 0xc;
constexpr int32_t kErrorNotFlat = 0x12;
constexpr int32_t kErrorFootprintUnsupported = 0x13;
constexpr int32_t kErrorStackedSameKind = 0x17;
constexpr int32_t kErrorRoofInTheWay = 0x2f;
constexpr int32_t kErrorCeilingTooHigh = 0x30;
constexpr int32_t kErrorNeedsSnow = 0x3c;
constexpr int32_t kErrorNeedsRaisedTile = 0x3e;
constexpr int32_t kErrorNoSnowAllowed = 0x3f;
constexpr int32_t kErrorNeedsPost = 0x7a;
constexpr int32_t kErrorSharedSegmentEnd = 0x86;
constexpr int32_t kErrorNotOnFloor = 0x8d;
constexpr int32_t kErrorNotOnGround = 0x8e;
constexpr int32_t kErrorUnsupported = 0x8f;
constexpr int32_t kErrorOnDeck = 0x90;
constexpr int32_t kErrorOnRaisedGround = 0x91;
constexpr int32_t kErrorDeckKind4 = 0x9a;
constexpr int32_t kErrorOnRoad = 0x9f;
constexpr int32_t kErrorOnRoadZone2 = 0xa0;
constexpr int32_t kErrorOnRoadZone1 = 0xa1;
constexpr int32_t kErrorOffRoadOnFloor = 0xa6;

// The report kind the site rules' object reports carry.
constexpr uint32_t kReportAboutObject = 2;

// The object attributes these rules read (cTSObject::GetAttribute).
constexpr uint32_t kRoomAttribute = 0x1e;      // the room rule (kRoomRule*)
constexpr uint32_t kSiteAttribute = 0x2a;      // the site flags below
constexpr uint32_t kPlacementTypeAttribute = 0x3b;
constexpr uint32_t kStackingAttribute = 0x3f;  // the sharing flags below
constexpr uint32_t kSurfaceAttribute = 0x52;   // the surface flags below
constexpr uint32_t kDeckAttribute = 0xd;       // non-zero: may not stand on a deck over a pool

// Attribute 0x2a.
constexpr uint16_t kSiteAnyFloor = 1u << 0;        // may stand on a floor without ground under it
constexpr uint16_t kSiteAnyGround = 1u << 1;       // may stand on ground without a floor
constexpr uint16_t kSiteAnyLevel = 1u << 8;        // need not stand level
constexpr uint16_t kSiteUnsupported = 1u << 9;     // need not be supported
constexpr uint16_t kSiteOnDeck = 1u << 11;         // may stand on a deck
constexpr uint16_t kSiteOnPost = 1u << 13;         // stands on a fence post
constexpr uint16_t kSiteIgnoresRoofs = 1u << 15;
constexpr uint16_t kSiteRaisedGroundMask = 0x4004; // either bit: may stand on raised ground

// Attribute 0x3f.
constexpr uint16_t kStackNever = 9;     // either object of the pair with both: never shares
constexpr uint16_t kStackOverlap = 2;   // both: overlapping footprints never share
constexpr uint16_t kStackSameSpot = 4;  // either: identical objects at the same spot never share

// Attribute 0x52.
constexpr uint16_t kSurfaceIgnoresOverlap = 1u << 0;
constexpr uint16_t kSurfaceNeedsSnow = 1u << 1;
constexpr uint16_t kSurfaceHangs = 1u << 2; // needs no support or roof clearance; overlapping objects stack only alike in it
constexpr uint16_t kSurfaceNeedsRaisedTile = 1u << 3;
constexpr uint16_t kSurfaceNoSnow = 1u << 4;
constexpr uint16_t kSurfaceIgnoresCeiling = 1u << 5;
constexpr uint16_t kSurfaceOnRoad = 1u << 6;
constexpr uint16_t kSurfaceOnRoadZone2 = 1u << 7;
constexpr uint16_t kSurfaceOnRoadZone1 = 1u << 8;

// The placement type 0x67c160 looks for, and the definition entry and value 0x7e7180 does.
constexpr int16_t kPlacementType76 = 0x76;
constexpr uint32_t kDefinitionTypeEntry = 0x4b;
constexpr uint32_t kDefinitionType93 = 0x93;
// The placement types that may not stand on a deck over a pool.
constexpr uint16_t kPoolDeckType4b = 0x4b;
constexpr uint16_t kPoolDeckType4d = 0x4d;

// Object kinds (cTSObject::ObjectKind).
constexpr int32_t kKindPerson = 2;
constexpr int32_t kKind8 = 8;
constexpr int32_t kKind9 = 9;
constexpr int32_t kKind10 = 10;

// cTSObject::GetStateFlags: the object only stacks on kind 8 and 9 objects.
constexpr uint32_t kStateKind8Or9Stacking = 1u << 19;
// cTSObject::GetPlacementFlags: the object's footprint tiles are edge segments (CollectTileEdgeSegments).
constexpr uint16_t kPlacementTileEdges = 1u << 12;

// The two room kinds cIPartitionManager::GetRoomAtPosition answers for, and attribute 0x1e's rules about them: rule 1
// wants no room of kind 0 at the point, rule 2 a room of kind 1.
constexpr int32_t kRoomKind0 = 0;
constexpr int32_t kRoomKind1 = 1;
constexpr int16_t kRoomRuleNoKind0 = 1;
constexpr int16_t kRoomRuleNeedsKind1 = 2;

// The road zone flags of worldheights::IsPointInLotRoadZone.
constexpr uint32_t kRoadZone1 = 1;
constexpr uint32_t kRoadZone2 = 2;
constexpr uint32_t kRoadZone4 = 4;

// cIWorldOutsideSupport::SnowAt's answer for snow.
constexpr int32_t kSnow = 2;
// cIWorldDB::ObjectAtVertex's answer for no object.
constexpr int32_t kNoObject = -1;
// The tile segments the floor tests look at: all four.
constexpr int8_t kAllSegments = 0xf;
// The footprint layers CollectFootprintRects fills: the ground, then layer 2.
constexpr int32_t kGroundLayer = 0;
constexpr int32_t kUpperLayer = 2;

using rects::CircleTouches;
using rects::ExtentOf;
using rects::IsNonEmpty;
using rects::Rect;
using rects::RectAt;
using rects::TruncateToInt32;
using rects::WithinMargin;

// The layer's footprint rectangles of every cell (CollectFootprintRects' allCells).
constexpr uint32_t kAllCells = 1;

// A FootprintCache filled in for a RectBuffer (cTSObjectFootprint.h): the buffer's vector and extent are copied in, and
// copied back when the call ends, normally or by an exception, so the buffer frees what the call allocated.
struct BufferAsCache {
    RectBuffer *buffer;
    FootprintCache cache;

    explicit BufferAsCache(RectBuffer *b)
        : buffer(b), cache{b->mBegin, b->mEnd, b->mCapacity, b->mMinX, b->mMinY, b->mMaxX, b->mMaxY}
    {
    }
    BufferAsCache(const BufferAsCache &) = delete;
    BufferAsCache &operator=(const BufferAsCache &) = delete;
    ~BufferAsCache()
    {
        buffer->mBegin = cache.mBegin;
        buffer->mEnd = cache.mEnd;
        buffer->mCapacity = cache.mCapacity;
        buffer->mMinX = cache.mMinX;
        buffer->mMinY = cache.mMinY;
        buffer->mMaxX = cache.mMaxX;
        buffer->mMaxY = cache.mMaxY;
    }
};

bool CollectLayerRects(cTSObject *subject, const float *position, const int32_t *facing, int32_t layer, RectBuffer *out)
{
    BufferAsCache filled(out);
    return CollectFootprintRects(subject, position, facing, layer, kAllCells, &filled.cache);
}

// The object's footprint rectangles at the position, as the object caches them (slot 65).
const FootprintCache &FootprintAt(cTSObject *subject, const WorldPoint *point, const int32_t *facing)
{
    return *static_cast<const FootprintCache *>(
        subject->GetFootprintRects(const_cast<float *>(&point->x), const_cast<int32_t *>(facing)));
}

// A point or vertex as the report constructors take it: the level's bits in z.
Vec3 ReportPosition(float x, float y, int32_t level) { return Vec3{x, y, std::bit_cast<float>(level)}; }
Vec3 ReportPosition(const WorldPoint &p) { return ReportPosition(p.x, p.y, p.level); }
Vec3 ReportPosition(const LayerVertex &v) { return ReportPosition(v.x, v.y, v.level); }

WorldTile TileOf(float x, float y, int32_t level)
{
    const float position[3] = {x, y, std::bit_cast<float>(level)};
    WorldTile tile{};
    worldmath::PositionToTile(&tile.x, position);
    return tile;
}

TileQuadrant QuadrantOf(float x, float y, int32_t level)
{
    const float position[3] = {x, y, std::bit_cast<float>(level)};
    TileQuadrant quadrant{};
    worldmath::PositionToTileQuadrant(&quadrant, position);
    return quadrant;
}

} // namespace

bool __cdecl ObjectTraits::IsPlacementType76(cTSObject *object)
{
    return object && static_cast<int16_t>(object->GetAttribute(kPlacementTypeAttribute)) == kPlacementType76;
}

bool __cdecl ObjectTraits::IsKind9DefinitionType93(cTSObject *object)
{
    return object->ObjectKind() == kKind9 &&
           object->GetAttributeTable()->GetFlags(kDefinitionTypeEntry) == kDefinitionType93;
}

int32_t __cdecl ObjectConflictCode(cTSObject *subject, cTSObject *other, const WorldPoint *point, const int32_t *facing,
                                   float height)
{
    const uint16_t subjectStacking = subject->GetAttribute(kStackingAttribute);
    const uint16_t otherStacking = other->GetAttribute(kStackingAttribute);
    if (subjectStacking & otherStacking & kStackNever) return kErrorObjectInTheWay;

    if ((subjectStacking | otherStacking) & kStackSameSpot) {
        WorldPoint where;
        const WorldPoint *const at = static_cast<const WorldPoint *>(other->GetDefinitionKey(&where));
        if (at->level == point->level && nGZCompGeom::NearlyEqual(at->x, point->x) &&
            nGZCompGeom::NearlyEqual(at->y, point->y) && other->GetStandingHeight() == height) {
            ifaces::TokenObjectInfo *const subjectInfo = subject->GetObjectInfo();
            ifaces::TokenObjectInfo *const otherInfo = subjectInfo ? other->GetObjectInfo() : nullptr;
            if (otherInfo) {
                const uint32_t otherId = otherInfo->GetDataId(); // the original asks the other object first
                if (subjectInfo->GetDataId() == otherId) return kErrorObjectInTheWay;
            }
        }
    }

    if (!FootprintsOverlap(subject, other, facing)) return 0;
    if (subject->GetAttribute(kSurfaceAttribute) & kSurfaceIgnoresOverlap) return 0;
    if (other->GetAttribute(kSurfaceAttribute) & kSurfaceIgnoresOverlap) return 0;
    const uint16_t subjectSide = subject->GetAttribute(kSurfaceAttribute) & kSurfaceHangs;
    const uint16_t otherSide = other->GetAttribute(kSurfaceAttribute) & kSurfaceHangs;
    if (subjectSide != otherSide) return 0;

    if (subject->GetStateFlags() & kStateKind8Or9Stacking) {
        if (subject->ObjectKind() != kKind9 && subject->ObjectKind() != kKind8) return 0;
        if (other->ObjectKind() != kKind9 && other->ObjectKind() != kKind8) return 0;
    }
    const bool subjectKind8Or9 = subject->IsKind8Or9B();
    const bool otherKind8Or9 = other->IsKind8Or9B();
    if (subjectKind8Or9 && subjectKind8Or9 == otherKind8Or9) return kErrorStackedSameKind;
    if (subjectStacking & otherStacking & kStackOverlap) return kErrorObjectInTheWay;
    return 0;
}

void __cdecl CollectTileEdgeSegments(cTSObject *subject, const int32_t *facing, const float *offset,
                                     TileEdgeSegmentSet *out)
{
    if (!subject->IsKind8Or9() || !(subject->GetPlacementFlags() & kPlacementTileEdges)) return;
    const int32_t count = subject->GetFootprintTileCount();
    for (int32_t i = 0; i < count; ++i) {
        float tileRect[6];
        float turned[6];
        float moved[6];
        float canonical[6];
        subject->GetFootprintTileRect(tileRect, i);
        worldrect::RotateRect(turned, tileRect, facing);
        worldrect::OffsetRect(moved, turned, offset);
        worldrect::CanonicalSegment(canonical, moved);
        const worldstructure::WallSegment segment = {
            {canonical[0], canonical[1], std::bit_cast<int32_t>(canonical[2])},
            {canonical[3], canonical[4], std::bit_cast<int32_t>(canonical[5])},
        };
        out->insert(segment);
    }
}

bool __cdecl FootprintsOverlapWithin(const FootprintCache *other, cTSObject *subject, const float *position,
                                     const int32_t *facing, float margin)
{
    const Rect otherExtent = ExtentOf(*other);
    RectBuffer ground;
    RectBuffer upper;
    for (int32_t layer : {kGroundLayer, kUpperLayer}) {
        RectBuffer &rects = layer == kGroundLayer ? ground : upper;
        if (!CollectLayerRects(subject, position, facing, layer, &rects)) continue;
        const Rect extent = ExtentOf(rects);
        if (!IsNonEmpty(otherExtent) || !IsNonEmpty(extent) || !WithinMargin(extent, otherExtent, margin)) continue;
        for (const float *r = other->mBegin; r != other->mEnd; r += 4) {
            const Rect theirs = RectAt(r);
            for (const float *s = rects.mBegin; s != rects.mEnd; s += 4) {
                const Rect ours = RectAt(s);
                if (IsNonEmpty(theirs) && IsNonEmpty(ours) && WithinMargin(ours, theirs, margin)) return true;
            }
        }
    }
    return false;
}

bool __cdecl FootprintTouchesCircle(const float *centre, float radius, cTSObject *subject, const float *position,
                                    const int32_t *facing, float margin)
{
    RectBuffer ground;
    RectBuffer upper;
    for (int32_t layer : {kGroundLayer, kUpperLayer}) {
        RectBuffer &rects = layer == kGroundLayer ? ground : upper;
        if (!CollectLayerRects(subject, position, facing, layer, &rects)) continue;
        if (!CircleTouches(ExtentOf(rects), centre, radius, margin)) continue;
        for (const float *r = rects.mBegin; r != rects.mEnd; r += 4) {
            if (CircleTouches(RectAt(r), centre, radius, margin)) return true;
        }
    }
    return false;
}

bool __cdecl ReportSharedSegmentEnds(const TileEdgeSegmentSet *segments, SnapState *state)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    nTSWorld::cIPartitionManager *const partitions = world->GetPartitions();
    bool result = true;
    if (segments->size() <= 1) return result;

    std::set<LayerVertex, nTSWorld::LayerVertexLess> seen;
    // An end already seen is shared: report it when an object stands there or it is a post of catalog kind 2.
    auto checkEnd = [&](const LayerVertex &end, int32_t objectCode) {
        if (seen.insert(end).second) return;
        int32_t code;
        if (world->ObjectAtVertex(&end) != kNoObject) {
            code = objectCode;
        } else {
            if (!partitions->HasPost(&end)) return;
            const uint32_t post = partitions->GetPostId(&end);
            if (!worldcatalog::IsKind2(&post)) return;
            code = kErrorSharedSegmentEnd;
        }
        if (state) state->Add(SnapErrorReport(code, kOnGround, ReportPosition(end)));
        result = false;
    };
    for (const worldstructure::WallSegment &segment : *segments) {
        checkEnd(segment.from, kErrorObjectInTheWay);
        checkEnd(segment.to, kErrorSharedSegmentEnd);
    }
    return result;
}

bool __cdecl ValidateGroundAndSite(cTSObject *subject, const WorldPoint *point, const int32_t *facing, SnapState *state)
{
    const int32_t level = point->level;
    const WorldTile tile = TileOf(point->x, point->y, level);
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    nTSWorld::cIPartitionManager *const partitions = world->GetPartitions();
    const int32_t kind = subject->ObjectKind();
    const Vec3 at = ReportPosition(*point);
    bool result = true;

    // Each report: with no state the answer is false at the first failure.
    auto report = [&](int32_t code) {
        if (!state) return false;
        state->Add(SnapErrorReport(code, kOnGround, at));
        result = false;
        return true;
    };
    auto reportAbout = [&](int32_t code) {
        if (!state) return false;
        state->Add(SnapErrorReport(code, kOnGround, at, subject, kReportAboutObject));
        result = false;
        return true;
    };

    if (!world->IsInWorld(point->x, point->y)) {
        report(kErrorOutsideLot);
        return false;
    }
    const uint16_t site = subject->GetAttribute(kSiteAttribute);
    const uint16_t surface = subject->GetAttribute(kSurfaceAttribute);

    // Slot 107 (unnamed): when set, validate the footprint rectangles returned via slot 65 — the tiles just around the
    // extent must lie inside the lot, every rectangle corner must be in-world, and (unless unsupported is allowed) each
    // rectangle's first corner must be supported.
    if (subject->UnidentifiedSlot107()) {
        const FootprintCache &footprint = FootprintAt(subject, point, facing);
        const WorldTile low = {TruncateToInt32(footprint.mMinX - 1.0f), TruncateToInt32(footprint.mMinY - 1.0f), level, 0, {}};
        const WorldTile high = {TruncateToInt32(footprint.mMaxX), TruncateToInt32(footprint.mMaxY), level, 0, {}};
        const bool lowInside = world->IsInside(&low);
        const bool highInside = world->IsInside(&high);
        bool inside = lowInside && highInside;
        bool supported = true;
        for (const float *r = footprint.mBegin; inside && r != footprint.mEnd; r += 4) {
            const Rect rect = RectAt(r);
            const bool corner1 = world->IsInWorld(rect.x1, rect.y1);
            const bool corner2 = world->IsInWorld(rect.x1, rect.y2);
            const bool corner3 = world->IsInWorld(rect.x2, rect.y1);
            const bool corner4 = world->IsInWorld(rect.x2, rect.y2);
            inside = inside && corner1 && corner2 && corner3 && corner4;
            const TileQuadrant first = QuadrantOf(rect.x1, rect.y1, level);
            const bool held = worldlot::IsTileSupported(&first, false, false, true, true, true);
            supported = supported && held;
        }
        if (!inside) {
            report(kErrorOutsideLot);
            return false;
        }
        if (!supported && !(site & kSiteUnsupported)) {
            report(kErrorFootprintUnsupported);
            return false;
        }
    }

    if (level < world->GetMinLevel() || level > world->GetMaxLevel()) {
        report(kErrorLevelOutOfRange);
        return false;
    }

    // Support under the object.
    if (kind == kKindPerson) {
        const TileQuadrant quadrant = QuadrantOf(point->x, point->y, level);
        if (!(site & kSiteUnsupported) && !worldlot::IsTileSupported(&quadrant, false, false, true, true, false) &&
            !IsDeckFoundationInsideCurvedPool(point)) {
            if (!reportAbout(kErrorUnsupported)) return false;
        }
    } else {
        const TileQuadrant quadrant = {tile.x, tile.y, tile.level, 0xf};
        if (!(site & kSiteUnsupported) && !(surface & kSurfaceHangs)) {
            const bool visibleOnly = !subject->NotifiesWorldOnUnplace();
            if (!worldlot::IsTileSupported(&quadrant, false, false, visibleOnly, true, true)) {
                if (!reportAbout(kErrorUnsupported)) return false;
            }
        }
    }

    // Posts, raised ground and decks.
    const LayerVertex vertex = {point->x, point->y, level};
    const bool onPost = (site & kSiteOnPost) && partitions->HasPost(&vertex);
    const bool allCornersAbove = AllCornersAboveGround(&tile.x);
    const bool anyCornerAbove = worldheights::AnyCornerAboveGround(&tile);
    if (!onPost && anyCornerAbove && !(site & kSiteRaisedGroundMask)) {
        if (!reportAbout(kErrorOnRaisedGround)) return false;
    }
    const bool onDeck = IsWholeTileDeckFoundation(&tile.x);
    if (onDeck) {
        if (!onPost && !(site & kSiteOnDeck)) {
            if (!reportAbout(kErrorOnDeck)) return false;
        }
        auto *const pools = static_cast<nTSWorld::cIWorldCurvedPool *>(world->GetCurvedPools());
        if (pools->FindPoolAt(point->x, point->y, nullptr) && (site & kSiteOnDeck)) {
            const uint16_t type = subject->GetAttribute(kPlacementTypeAttribute);
            const uint16_t deck = subject->GetAttribute(kDeckAttribute);
            if (type == kPoolDeckType4b || type == kPoolDeckType4d || deck != 0) {
                if (!reportAbout(kErrorOnDeck)) return false;
            }
        }
    }

    // Standing level.
    if (!(site & kSiteAnyLevel)) {
        if (!worldstructure::IsTileFlat(&tile)) {
            if (!report(kErrorNotFlat)) return false;
        } else if (subject->UnidentifiedSlot107()) {
            const FootprintCache &footprint = FootprintAt(subject, point, facing);
            bool flat = true;
            for (const float *r = footprint.mBegin; flat && r != footprint.mEnd; r += 4) {
                const Rect rect = RectAt(r);
                const WorldTile c1 = TileOf(rect.x1, rect.y1, level);
                const WorldTile c2 = TileOf(rect.x1, rect.y2, level);
                const WorldTile c3 = TileOf(rect.x2, rect.y1, level);
                const WorldTile c4 = TileOf(rect.x2, rect.y2, level);
                const bool flat1 = worldstructure::IsTileFlat(&c1);
                const bool flat2 = worldstructure::IsTileFlat(&c2);
                const bool flat3 = worldstructure::IsTileFlat(&c3);
                const bool flat4 = worldstructure::IsTileFlat(&c4);
                flat = flat1 && flat2 && flat3 && flat4;
            }
            if (!flat) {
                if (!report(kErrorNotFlat)) return false;
            }
        }
    }

    // Floors, ground and road zones.
    if (!onPost) {
        const bool onRoad = worldheights::IsPointInLotRoadZone(point, kRoadZone4);
        if (!(site & kSiteAnyFloor)) {
            const bool sunken = worldheights::IsSunkenTile(&tile.x);
            if (!allCornersAbove && !onDeck && !sunken && world->HasAnyFloor(&tile, kAllSegments, true) && !onRoad) {
                const bool reported = (surface & kSurfaceOnRoad) && !(site & kSiteAnyGround) ? report(kErrorOffRoadOnFloor)
                                                                                              : reportAbout(kErrorNotOnFloor);
                if (!reported) return false;
            }
        }
        if (!(site & kSiteAnyGround)) {
            const bool sunken = worldheights::IsSunkenTile(&tile.x);
            if (!allCornersAbove && !onDeck && !sunken && world->HasFloorOrGround(&tile, kAllSegments, true) &&
                !world->HasFloor(&tile, kAllSegments, true) && !onRoad) {
                const bool reported =
                    (surface & kSurfaceOnRoad) ? report(kErrorOffRoadOnFloor) : reportAbout(kErrorNotOnGround);
                if (!reported) return false;
            }
        }
        if (!(surface & kSurfaceOnRoad) && onRoad) {
            if (!reportAbout(kErrorOnRoad)) return false;
        }
        if (!(surface & kSurfaceOnRoadZone2) && worldheights::IsPointInLotRoadZone(point, kRoadZone2)) {
            if (!reportAbout(kErrorOnRoadZone2)) return false;
        }
        if (!(surface & kSurfaceOnRoadZone1) && worldheights::IsPointInLotRoadZone(point, kRoadZone1)) {
            if (!reportAbout(kErrorOnRoadZone1)) return false;
        }
    }

    // Rooms.
    const int16_t room = static_cast<int16_t>(subject->GetAttribute(kRoomAttribute));
    if (room != 0) {
        const int16_t kind0 = partitions->GetRoomAtPosition(&point->x, kRoomKind0, false);
        const int16_t kind1 = partitions->GetRoomAtPosition(&point->x, kRoomKind1, false);
        if (room == kRoomRuleNoKind0) {
            if (kind0 != 0 && !report(kErrorRoomKind0)) return false;
        } else if (room == kRoomRuleNeedsKind1 && kind1 == 0) {
            if (!report(kErrorNoRoomKind1)) return false;
        }
    }

    // A post to stand on.
    if (site & kSiteOnPost) {
        bool postOk = partitions->HasPost(&vertex);
        if (postOk) {
            const uint32_t post = partitions->GetPostId(&vertex);
            postOk = worldcatalog::IsKind1Or3(&post);
        }
        if (!postOk && !report(kErrorNeedsPost)) return false;
    }

    // Roofs and ceilings.
    if (!(site & kSiteIgnoresRoofs) && !(surface & kSurfaceHangs) && !ObjectClearOfRoofs(subject, &point->x, facing)) {
        if (!report(kErrorRoofInTheWay)) return false;
    }
    if (!(surface & kSurfaceIgnoresCeiling)) {
        if (IsCeilingTooLowAt(subject, &point->x) && !report(kErrorRoofInTheWay)) return false;
        if (IsCeilingTooHighAt(subject, &point->x)) {
            if (!state) return false;
            state->Add(SnapErrorReport(kErrorCeilingTooHigh, kOnGround, ReportPosition(point->x, point->y, level + 1)));
            result = false;
        }
    }

    // Awnings and deck foundations of kind 4.
    if (FootprintTouchesAwning(subject, &point->x) && !report(kErrorObjectInTheWay)) return false;
    const TileQuadrant quadrant = QuadrantOf(point->x, point->y, level);
    if (worldheights::IsDeckFoundationKind4Tile(&quadrant) &&
        (subject->ObjectKind() == kKind10 || ObjectTraits::IsPlacementType76(subject))) {
        if (!report(kErrorDeckKind4)) return false;
    }

    // Snow.
    if (surface & kSurfaceNeedsSnow) {
        nTSWorld::cIWorldOutsideSupport *const outside = worldsvc::CachedWorldDB()->GetOutsideSupport();
        if ((!outside || outside->SnowAt(point) != kSnow) && !report(kErrorNeedsSnow)) return false;
    }
    if (surface & kSurfaceNoSnow) {
        nTSWorld::cIWorldOutsideSupport *const outside = worldsvc::CachedWorldDB()->GetOutsideSupport();
        if ((!outside || outside->SnowAt(point) == kSnow) && !report(kErrorNoSnowAllowed)) return false;
    }

    if ((surface & kSurfaceNeedsRaisedTile) && !IsBesideRaisedTile(&tile)) {
        if (!report(kErrorNeedsRaisedTile)) return false;
    }
    return result;
}

} // namespace ObjectPlacement
