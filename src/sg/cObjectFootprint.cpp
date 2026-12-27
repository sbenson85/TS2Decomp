// nTSSG::cObject's footprint (sg/cObjectFootprint.h), lane 261126s.
#include "sg/cObjectFootprint.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZString.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/DNAOwnedString.h" // cRZString slot 33
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cIFenceManager.h"
#include "ifaces/cIPartitionManager.h"
#include "ifaces/cIWallManager.h"
#include "ifaces/cTSObject.h"
#include "rz/cRZCmdLine.h" // cRZStringVector
#include "rz/cRZString.h"
#include "sg/SGLocalString.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cLightingManager.h" // SegmentLess
#include "sg/cITSSGSystem.h"     // cITSSGSystem
#include "simantics/SimGeometry.h" // PositionToFloats
#include "ts/cTSString.h"
#include "world/WorldCatalog.h"     // IsKind1Or3, IsKind3
#include "world/WorldObjectQueries.h" // IsPlaced
#include "world/WorldService.h"     // CachedWorldDB
#include "world/WorldTileRects.h"   // RotateRect, OffsetRect, CanonicalSegment
#include "world/cWorldDB.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace nTSSG {

namespace {

constexpr uint32_t kMultiTileIid = 0x5a6216f6; // the owner's multi-tile face (ifaces ObjectTracker)
constexpr uint16_t kNameTable = 0x85;          // the string table of the objects' segment names
constexpr uint32_t kNameEntryFlag = 0xcc;      // the main object's flag holding the entry (less one)

cITSSGSystem *System() { return static_cast<cITSSGSystem *>(GetCachedStateService()); }
ifaces::cIWallManager *WallManager() { return As<ifaces::cIWallManager>(System()->GetWallManager()); }
ifaces::cIFenceManager *FenceManager() { return As<ifaces::cIFenceManager>(System()->GetFenceManager()); }

ifaces::cIPartitionManager *WorldPartitions(nTSWorld::cIWorldDB *world)
{
    return As<ifaces::cIPartitionManager>(world->GetPartitions());
}

int32_t IntBits(float value)
{
    int32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}
float FloatBits(int32_t bits)
{
    float value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

// The whole tile at or below `v` (FormatSegmentName's rounding): v - 0.5 rounded to nearest through the 1.5 * 2^23
// float trick, plus one when that lands exactly one below v. Only meaningful for |v| < 2^22; larger values give the
// trick's garbage, as in the game.
int32_t TileFloor(float v)
{
    const float shifted = (v - 0.5f) + 12582912.0f;
    const int32_t i = int32_t(uint32_t(IntBits(shifted)) - 0x4b400000u);
    const int32_t up = int32_t(uint32_t(i) + 1u);
    return float(up) == v ? up : i;
}
// The whole tile at or above `v`: v + 0.5 rounded the same way, less one when that lands exactly one above v.
int32_t TileCeil(float v)
{
    const float shifted = (v + 0.5f) + 12582912.0f;
    const int32_t i = int32_t(uint32_t(IntBits(shifted)) - 0x4b400000u);
    const int32_t down = int32_t(uint32_t(i) - 1u);
    return float(down) == v ? down : i;
}

// FormatSegmentName's direction names, by the way the segment runs (the game's table at 0xdaf138).
const char *const kSegmentDirections[8] = {"S", "W", "N", "E", "NW", "SE", "SW", "NE"};

// A host's position as BuildSegments reads it: its tile (y, x, level) as the 16.16 position PositionToFloats turns
// into (x, y, level as int bits).
void HostPosition(ifaces::ObjectTrackerHost *host, float *out)
{
    int32_t y = 0, x = 0, level = 0;
    host->GetTilePosition(&y, &x, &level);
    const int32_t tile[2] = {x << 16, y << 16};
    simgeom::PositionToFloats(out, tile, level + 1);
}

// The segment's rect turned by `facing` and moved to `position`, as both footprint bodies place it.
void PlacedRect(float *out, const cObjectMembers::Segment &segment, const int32_t *facing, const float *position)
{
    float local[6];
    std::memcpy(local, segment.rect, sizeof local);
    float turned[6];
    worldrect::RotateRect(turned, local, facing);
    worldrect::OffsetRect(out, turned, position);
}

// ConnectPoints' end points: (x, y) and the level as int bits, ordered by level, then x, then y.
struct EndPoint {
    float x, y;
    int32_t level;
};
struct EndPointOrder {
    bool operator()(const EndPoint &a, const EndPoint &b) const
    {
        if (a.level != b.level) return a.level < b.level;
        if (a.x == b.x) return a.y < b.y;
        return a.x < b.x;
    }
};

EndPoint EndPointAt(const float *p) { return {p[0], p[1], IntBits(p[2])}; }

} // namespace

bool cObjectFootprintBodies::SegmentOrder::operator()(const Segment &a, const Segment &b) const
{
    return cLightingManager::SegmentLess(a.rect, b.rect);
}

// 0x266b50
void __fastcall cObjectFootprintBodies::SetWallCutout(void *, void *, char *name, float *rect, uint32_t flags)
{
    WallManager()->SetSegmentCutout(rect, name, flags);
}

// 0x25d4c0
void __fastcall cObjectFootprintBodies::RemoveFenceSegment(void *object, void *, float *rect, uint32_t)
{
    if (!static_cast<cObjectMembers *>(object)->Face()->GetOwner()) return;
    FenceManager()->RemoveFenceSegment(rect);
}

// 0x266ed0
void __fastcall cObjectFootprintBodies::RestoreFenceSegment(void *object, void *, float *rect)
{
    if (!static_cast<cObjectMembers *>(object)->Face()->GetOwner()) return;
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!world) return;
    ifaces::cIPartitionManager *const partitions = WorldPartitions(world);
    if (!partitions) return;
    if (!partitions->HasWallSegment(rect)) return;
    int32_t id = int32_t(partitions->GetWallId(rect));
    if (worldcatalog::IsKind1Or3(reinterpret_cast<const uint32_t *>(&id)))
        FenceManager()->RestoreFenceSegment(rect, &id);
}

// 0x25d530
void __fastcall cObjectFootprintBodies::RemovePost(void *object, void *, float *point)
{
    if (!static_cast<cObjectMembers *>(object)->Face()->GetOwner()) return;
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!world) return;
    ifaces::cIPartitionManager *const partitions = WorldPartitions(world);
    if (!partitions) return;
    if (!partitions->HasPost(point)) return;
    uint32_t id = partitions->GetPostId(point);
    if (worldcatalog::IsKind1Or3(&id)) FenceManager()->RemoveFencePost(point);
}

// 0x266fa0
void __fastcall cObjectFootprintBodies::RestorePost(void *object, void *, float *point)
{
    if (!static_cast<cObjectMembers *>(object)->Face()->GetOwner()) return;
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!world) return;
    ifaces::cIPartitionManager *const partitions = WorldPartitions(world);
    if (!partitions) return;
    if (!partitions->HasPost(point)) return;
    int32_t id = int32_t(partitions->GetPostId(point));
    if (worldcatalog::IsKind1Or3(reinterpret_cast<const uint32_t *>(&id)))
        FenceManager()->RestoreFencePost(point, &id);
}

// 0x269d90
void __fastcall cObjectFootprintBodies::ConnectPoints(void *object, void *, SegmentSet *segments, uint8_t unplace)
{
    if (segments->size() <= 1) return;
    std::set<EndPoint, EndPointOrder> seen;
    for (const Segment &segment : *segments) {
        for (int end = 0; end < 2; ++end) {
            float *const point = const_cast<float *>(segment.rect + end * 3);
            const EndPoint key = EndPointAt(point);
            if (seen.find(key) != seen.end()) {
                if (unplace) RestorePost(object, nullptr, point);
                else RemovePost(object, nullptr, point);
            } else {
                seen.insert(key);
            }
        }
    }
}

// 0x26b190
void __fastcall cObjectFootprintBodies::FormatSegmentName(void *, void *, const float *rect, const char *prefix,
                                                          cIGZString *out)
{
    out->FromChar(prefix);
    const float x0 = rect[0], y0 = rect[1], x1 = rect[3], y1 = rect[4];
    const int32_t level = IntBits(rect[2]);
    int32_t x, y, direction;
    if (x0 > x1) {
        x = TileFloor(x0);
        if (y0 > y1) {
            y = TileFloor(y0), direction = 7;
        } else if (y1 > y0) {
            y = TileFloor(y1), direction = 5;
        } else {
            y = TileCeil(y0), direction = 3;
        }
    } else if (x1 > x0) {
        x = TileFloor(x1);
        if (y0 > y1) {
            y = TileFloor(y0), direction = 4;
        } else if (y1 > y0) {
            y = TileFloor(y1), direction = 6;
        } else {
            y = TileCeil(y0), direction = 1;
        }
    } else if (y0 > y1) { // the same x (or a NaN one)
        x = TileFloor(x0), y = TileFloor(y0), direction = 2;
    } else {
        x = TileCeil(x0), y = TileFloor(y1), direction = 0;
    }

    SGLocalString eastWest;
    if (y > 0)
        eastWest.value.Sprintf("%dE", y);
    else if (y < 0)
        eastWest.value.Sprintf("%dW", int32_t(0u - uint32_t(y)));
    else
        eastWest.value.FromChar("0");
    SGLocalString northSouth;
    const int32_t north = int32_t(0u - uint32_t(x));
    if (north > 0)
        northSouth.value.Sprintf("%dN", north);
    else if (north < 0)
        northSouth.value.Sprintf("%dS", x);
    else
        northSouth.value.FromChar("0");
    SGLocalString suffix;
    suffix.value.Sprintf("_%s_%s_%d_%s_%s", eastWest.value.ToChar(), northSouth.value.ToChar(), level,
                         kSegmentDirections[direction], "wallMask");
    out->Append(*suffix.value.AsInterface());
}

void __fastcall cObjectFootprintBodies::BuildSegments(void *object, void *)
{
    cObjectMembers *const self = static_cast<cObjectMembers *>(object);
    ifaces::cTSObject *const owner = self->Face()->GetOwner();
    if (!worldobjects::IsPlaced(owner)) return;

    self->mSegments.clear();
    self->mSegmentNames.Clear(); // each name destroyed through cRZString slot 33, not freed

    ifaces::ObjectTracker *tracker = nullptr;
    if (owner->QueryInterface(kMultiTileIid, reinterpret_cast<void **>(&tracker))) {
        ifaces::ObjectTrackerHost *const first = tracker->GetHost();
        if (first) first->AddRef();
        // ORIGINAL-BUG: a tracker without a host is used anyway.
        const uint32_t entry = first->GetMainObject()->GetAttributeTable()->GetFlags(kNameEntryFlag);
        const uint32_t group = owner->GetTreeOwner()->GetGroupId();
        union NameText {
            cTSString value;
            NameText() {}
            ~NameText() {}
        } name;
        name.value.Construct(kNameTable, uint16_t(entry + 1), group, 1, cTSString::kStringTableType);
        if (name.value.mString.Strlen() == 0) {
            name.value.Destruct();
        } else {
            float base[3];
            HostPosition(first, base);
            ifaces::ObjectTrackerHost *host = first;
            if (host) host->AddRef();
            while (host) {
                const int32_t tiles = host->GetMainObject()->GetFootprintTileCount();
                for (int32_t j = 0; j < tiles; ++j) {
                    float tileRect[6];
                    host->GetMainObject()->GetFootprintTileRect(tileRect, j);
                    float at[3];
                    HostPosition(host, at);
                    const float delta[3] = {at[0] - base[0], at[1] - base[1],
                                            FloatBits(IntBits(at[2]) - IntBits(base[2]))};
                    Segment segment;
                    worldrect::OffsetRect(segment.rect, tileRect, delta);
                    SGLocalString segmentName;
                    FormatSegmentName(object, nullptr, segment.rect, name.value.mString.ToChar(),
                                      segmentName.value.AsInterface());
                    self->mSegmentNames.PushBackAny(segmentName.value);
                    self->mSegments.push_back(segment);
                }
                ifaces::ObjectTrackerHost *const next = host->GetNextHost();
                // ORIGINAL-BUG: a host that answers itself as the next one is walked forever.
                if (next != host) {
                    if (next) next->AddRef();
                    ifaces::ObjectTrackerHost *const old = host;
                    host = next;
                    if (old) old->Release();
                }
            }
            name.value.Destruct();
        }
        if (first) first->Release();
    }
    if (tracker) tracker->Release();
}

// 0x258300
void __fastcall cObjectFootprintBodies::PlaceFootprint(void *object, void *, const float *position,
                                                       const int32_t *facing, uint32_t fenceArg,
                                                       uint32_t cutoutFlags)
{
    cObjectMembers *const self = static_cast<cObjectMembers *>(object);
    if (!self->mSegmentsBuilt) {
        BuildSegments(object, nullptr);
        self->mSegmentsBuilt = 1;
    }
    ifaces::cIPartitionManager *const partitions = WorldPartitions(worldsvc::CachedWorldDB());
    const int32_t count = static_cast<int32_t>(self->mSegments.size());
    SegmentSet fences;
    for (int32_t i = 0; i < count; ++i) {
        float rect[6];
        PlacedRect(rect, self->mSegments[i], facing, position);
        if (!partitions->HasWallSegment(rect)) continue;
        uint32_t id = partitions->GetWallId(rect);
        if (!worldcatalog::IsKind1Or3(&id) || worldcatalog::IsKind3(&id)) {
            char *const segName = const_cast<char *>(self->mSegmentNames.mFirst[i].AsInterface()->ToChar());
            SetWallCutout(object, nullptr, segName, rect, cutoutFlags);
        } else {
            Segment canonical;
            worldrect::CanonicalSegment(canonical.rect, rect);
            if (fences.find(canonical) == fences.end()) {
                RemoveFenceSegment(object, nullptr, rect, fenceArg);
                fences.insert(canonical);
            }
        }
    }
    ConnectPoints(object, nullptr, &fences, 0);
    self->mPlacedFacing = *facing;
    self->mPlacedPosition[0] = position[0];
    self->mPlacedPosition[1] = position[1];
    self->mPlacedPosition[2] = position[2];
    self->mFootprintLifted = 0;
}

// 0x264350
void __fastcall cObjectFootprintBodies::UnplaceFootprint(void *object, void *, const float *position,
                                                         const int32_t *facing, uint32_t cutoutFlags)
{
    cObjectMembers *const self = static_cast<cObjectMembers *>(object);
    ifaces::cIPartitionManager *const partitions = WorldPartitions(worldsvc::CachedWorldDB());
    const int32_t count = static_cast<int32_t>(self->mSegments.size());
    SegmentSet fences;
    for (int32_t i = 0; i < count; ++i) {
        float rect[6];
        PlacedRect(rect, self->mSegments[i], facing, position);
        if (!partitions->HasWallSegment(rect)) continue;
        uint32_t id = partitions->GetWallId(rect);
        if (worldcatalog::IsKind1Or3(&id)) {
            Segment canonical;
            worldrect::CanonicalSegment(canonical.rect, rect);
            if (fences.find(canonical) == fences.end()) {
                RestoreFenceSegment(object, nullptr, rect);
                fences.insert(canonical);
            }
        } else {
            SetWallCutout(object, nullptr, nullptr, rect, cutoutFlags);
        }
    }
    ConnectPoints(object, nullptr, &fences, 1);
    self->mFootprintLifted = 1;
}

} // namespace nTSSG
