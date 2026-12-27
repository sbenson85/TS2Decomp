// The queries around the heights of nTSWorld's helper module (lane RZ): src/world/WorldHeights.h. Built for speed (/O2).
#include "world/WorldHeights.h"

#include "game/vtable.h"
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cIGZUnknown.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cTSObject.h"
#include "misc/X87.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/PrimS.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSObjectSelector.h"
#include "world/WorldCatalog.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/cWorldOutsideSupport.h"
#include "world/cWorldRoof.h"
#include "world/WorldTileMath.h"
#include "world/WorldTileRects.h"
#include "world/WorldWallSnap.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallSection.h"
#include "world/cWallVertex.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldPool.h"
#include "world/cWorldRoof.h"

#include <cstring>
#include <string>

#include <xmmintrin.h>

namespace worldheights {

namespace {

using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;
using ifaces::cTSObject;

constexpr float kQuarter = 0.25f;        // 0xda03e0
constexpr float kThreeQuarters = 0.75f;  // 0xdac534
constexpr float kPoolDeckRaise = 2.75f;  // 0xe037b8

// The attribute indices (cTSObject::GetAttribute) these queries read.
constexpr uint32_t kObjectTypeAttribute = 0x3b;      // 8 marks a raised object
constexpr uint32_t kPlacementFlagsAttribute = 0x2a;  // bit 12 surface, 13 deck-aligned, 14 terrain-placed
constexpr uint32_t kSurfaceKindAttribute = 0x3f;     // 8 marks a surface object
constexpr uint32_t kHeightOffsetAttribute = 0x52;    // bit 9 adds GetHeightOffset to the height
constexpr uint32_t kFlaggedAttribute = 0x62;         // bit 0 flags the object
constexpr uint32_t kDefinitionFlagsEntry = 0x4a;     // the attribute table's flags entry and the definition's field of it: 8
constexpr uint32_t kObjectTypeField = 9;             // the definition's ObjType field

// Object kinds (cTSObject::ObjectKind) IsRaisedObject sorts on; the raised ones answer true without further questions.
constexpr int32_t kKind5 = 5;
constexpr int32_t kKind8 = 8;
constexpr int32_t kKind9 = 9;
constexpr int32_t kKind10 = 10;
constexpr int32_t kKind11 = 11;
constexpr int32_t kKind12 = 12;
// Attribute 0x3b values: 8 is a raised object; these others never are (when the object has placement corners).
constexpr int32_t kRaisedObjectType = 8;
constexpr uint32_t kObjectGuidNeverRaised = 0xb0860d98u;

bool IsGroundedObjectType(int32_t type)
{
    switch (type) {
    case 1: case 4: case 5: case 6: case 28: case 70: case 148:
        return true;
    default:
        return false;
    }
}

// The multi-tile tracker of an object that forwards its primitives (cIEdithMTObject).
constexpr uint32_t kTrackerIid = 0x5a6216f6;

// A float's bits as a sign-magnitude integer (as WorldHeights.cpp's): the 31-ulp test against a and b.
int32_t Ordered(float v)
{
    uint32_t bits;
    std::memcpy(&bits, &v, sizeof(bits));
    const uint32_t sign = bits >> 31;
    return static_cast<int32_t>((((0u - sign) >> 1) ^ bits) + sign);
}
bool Near(float a, float b)
{
    const int32_t d = static_cast<int32_t>(static_cast<uint32_t>(Ordered(a)) - static_cast<uint32_t>(Ordered(b)));
    return ((d >> 26 ^ d) & ~31) == 0;
}

// An object held by AddRef for as long as it is looked at (the object manager's objects are not counted for the caller).
class Held {
public:
    explicit Held(cTSObject *subject) : mObject(subject)
    {
        if (mObject) As<cIGZUnknown>(mObject)->AddRef();
    }
    ~Held()
    {
        if (mObject) As<cIGZUnknown>(mObject)->Release();
    }
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    cTSObject *get() const { return mObject; }

private:
    cTSObject *mObject;
};

// The selector an object's object info is.
::cITSObjectSelector *SelectorOf(cTSObject *subject)
{
    return As<::cITSObjectSelector>(subject->GetObjectInfo());
}

nTSWorld::cIPartitionManager *Partitions()
{
    return static_cast<nTSWorld::cIPartitionManager *>(worldsvc::CachedWorldDB()->GetPartitions());
}

// The object is a surface one: its attribute 0x3f is 8 or its placement flags have bit 12.
bool HasSurfaceAttribute(cTSObject *subject)
{
    const bool surfaceKind = subject->GetAttribute(kSurfaceKindAttribute) == 8;
    const bool surfaceFlag = (subject->GetAttribute(kPlacementFlagsAttribute) >> 12 & 1) != 0;
    return surfaceKind || surfaceFlag;
}

// A wall segment as the segment set of 0x7de9f0 keeps it, ordered as the lighting manager orders segments.
using SegmentSet = worldobjects::FootprintSegmentSet;

} // namespace

__declspec(noinline) bool __cdecl IsAtGroundLevel(const WorldTile *tile)
{
    return tile->level < 1;
}

__declspec(noinline) bool __cdecl TileHasDeckKind1(const WorldTile *tile)
{
    // ORIGINAL-BUG: 0x7dfa70 and 0x7dfc00 call slot 58 of the cached world database as it is (0x7dfab2 / 0x7dfc42 load its
    // vtable unchecked): no null check and no IsInside check.
    const uint32_t deck = worldsvc::CachedWorldDB()->GetDeckFoundation(tile);
    return worldcatalog::DeckFoundationHasKind(&deck, 1);
}

__declspec(noinline) bool __cdecl TileHasDeckKind2(const WorldTile *tile)
{
    const uint32_t deck = worldsvc::CachedWorldDB()->GetDeckFoundation(tile);
    return worldcatalog::DeckFoundationHasKind(&deck, 2);
}

__declspec(noinline) bool __cdecl IsKind8Definition(cTSObject *subject)
{
    // ORIGINAL-BUG: 0x7e1d40: the object's info is not checked for null (0x7e1d4e loads its vtable straight after the call at
    // 0x7e1d46).
    ::cITSObjectSelector *const master = SelectorOf(subject)->GetMaster();
    if (!master) return false;
    ifaces::cITSObjectDefinition *const definition = master->GetDefinition();
    if (!definition) return false;
    int32_t flags;
    return definition->TryGetField(kDefinitionFlagsEntry, &flags) && flags == 8;
}

__declspec(noinline) bool __cdecl IsDefinitionType5(cTSObject *subject)
{
    if (!subject) return false;
    ::cITSObjectSelector *const info = As<::cITSObjectSelector>(subject->GetObjectInfo());
    if (!info) return false;
    ::cITSObjectSelector *const master = info->GetMaster();
    if (!master) return false;
    ifaces::cITSObjectDefinition *const definition = master->GetDefinition();
    if (!definition) return false;
    return definition->GetField(kObjectTypeField) == 5;
}

__declspec(noinline) bool __cdecl IsKind8Object(cTSObject *subject)
{
    if (subject->ObjectKind() != kKind8) return false;
    return !IsKind8Definition(subject);
}

__declspec(noinline) bool __cdecl IsSurfaceObject(cTSObject *subject)
{
    if (!subject) return false;
    if (!subject->ForwardsPrimitives()) return HasSurfaceAttribute(subject);

    void *raw = nullptr;
    subject->QueryInterface(kTrackerIid, &raw);
    // ORIGINAL-BUG: 0x7e15a0 does not look at QueryInterface's answer (0x7e15f8; 0x7e15fd uses the out pointer at once); an
    // object that forwards its primitives has a tracker.
    ifaces::ObjectTracker *const tracker = static_cast<ifaces::ObjectTracker *>(raw);
    ifaces::ObjectTrackerHost *const first = tracker->GetHost();
    if (first) first->AddRef(); // held for the walk
    ifaces::ObjectTrackerHost *host = first;
    if (host) host->AddRef(); // the host being asked
    bool surface = false;
    while (host) {
        if (cTSObject *const main = host->GetMainObject()) {
            surface = HasSurfaceAttribute(main);
            host->Release();
            first->Release();
            tracker->Release();
            return surface;
        }
        ifaces::ObjectTrackerHost *const next = host->GetNextHost();
        // ORIGINAL-BUG: a host whose next host is itself is asked again forever (0x7e1649 equal jumps to 0x7e166d, then back
        // to 0x7e1630 at 0x7e166f).
        if (next != host) {
            if (next) next->AddRef();
            host->Release();
            host = next;
        }
    }
    if (first) first->Release();
    tracker->Release();
    return false;
}

__declspec(noinline) bool __cdecl ObjectOnDeckFoundation(cTSObject *subject, const float *position)
{
    if (subject->GetAttribute(kPlacementFlagsAttribute) >> 13 & 1) {
        int32_t vertex[3];
        return VertexTouchesDeckFoundation(worldmath::RoundPositionToTileB(vertex, position));
    }
    worldmath::TileQuadrant quadrant;
    return IsDeckFoundationKind4Tile(worldmath::PositionToTileQuadrant(&quadrant, position));
}

__declspec(noinline) bool __cdecl AnyCornerAboveGround(const WorldTile *tile)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    worlditer::TileCornerIterator around{0, {tile->x, tile->y, tile->level}};
    for (; !around.Done(); ++around.index) {
        worlditer::TileCoord corner;
        around.Get(&corner);
        const WorldTile at{corner.x, corner.y, corner.level, 0, {}};
        if (db->IsAboveGround(&at)) return true;
    }
    return false;
}

__declspec(noinline) bool __cdecl RoomUnderTile(const WorldTile *tile)
{
    nTSWorld::cIPartitionManager *const partitions = Partitions();
    for (int32_t i = 0; i < 4; ++i) {
        const int32_t bit = 1 << i;
        if (!(tile->segments & bit)) continue;
        const worldmath::TileQuadrant below{tile->x, tile->y, tile->level - 1, static_cast<uint8_t>(bit)};
        float centre[3];
        worldmath::QuadrantCentre(centre, &below);
        if (partitions->GetRoomAtPosition(centre, 1, false) != 0) return true;
    }
    return false;
}

__declspec(noinline) bool __cdecl HasFloorOrStructureAt(const WorldPoint *position, bool structureCounts, bool skipVisibility, bool allowPool)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    worldmath::TileQuadrant quadrant;
    worldmath::PositionToTileQuadrant(&quadrant, &position->x);
    const WorldTile tile{quadrant.x, quadrant.y, quadrant.level, static_cast<int8_t>(quadrant.quadrant), {}};
    if (!db->HasFloor(&tile, tile.segments, true)) {
        if (!structureCounts) return false;
        if (!worldstructure::StructureNear(&tile, nullptr)) return false;
    }
    if (position->level != 0 && !worldstructure::IsTileFlat(&tile)) return false;
    if (!skipVisibility) {
        if (!allowPool && position->level == 0) {
            auto *const curved = static_cast<nTSWorld::cIWorldCurvedPool *>(db->GetCurvedPools());
            if (curved->IsInPool(position->x, position->y)) return false;
        }
        if (!db->GetFloorVisibility(&tile, nullptr)) return false;
    }
    return true;
}

__declspec(noinline) void __cdecl QuadrantEdgeCorners(float *out, uint32_t bit, const int32_t *tile, const int32_t *facing)
{
    // The two corners of the quadrant's edge, as indices of the tile's eight corners before the facing turns them.
    int32_t first = static_cast<int32_t>(bit), second = static_cast<int32_t>(bit);
    switch (bit) {
    case 0x1: case 0x100: first = 3; second = 1; break;
    case 0x2: case 0x200: first = 1; second = 7; break;
    case 0x4: case 0x400: first = 7; second = 5; break;
    case 0x8: case 0x800: first = 5; second = 3; break;
    case 0x10: case 0x20: first = 7; second = 3; break;
    case 0x40: case 0x80: first = 1; second = 5; break;
    default: break;
    }
    const int32_t turn = *facing;
    const int32_t quarterTurns = turn / 2 * 2;
    worldmath::CornerPosition(out, tile, (first + 6 + quarterTurns) % 8);
    worldmath::CornerPosition(out + 3, tile, (second + 6 + quarterTurns) % 8);
}

__declspec(noinline) bool __cdecl ObjectBelowTile(const WorldTile *above, cTSObject *other)
{
    const WorldTile tile{above->x, above->y, above->level - 1, 0, {}};
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable(); // asked before the count
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    const int32_t count = db->CountObjects(&tile);
    for (int32_t i = 0; i < count; ++i) {
        const Held held(static_cast<cTSObject *>(objects->FindObject(db->GetObjectAt(i, &tile, true))));
        cTSObject *const found = held.get();
        if (!found) continue;
        if (other && other->SharesGroupWith(found)) continue;
        if (!found->IsKind5Object()) continue;
        float scratch[3];
        const auto *key = static_cast<const WorldPoint *>(found->GetDefinitionKey(scratch));
        if (tile.level != key->level) return true;
        if (!Near(static_cast<float>(tile.x), key->x)) return true;
        if (!Near(static_cast<float>(tile.y), key->y)) return true;
        if (found->GetAttributeTable()->GetFlags(kDefinitionFlagsEntry) == 8) return true;
    }
    return false;
}

__declspec(noinline) float *__cdecl ObjectDeckPosition(float *out, cTSObject *subject, int32_t deck, const float *position, int32_t rotation)
{
    std::memcpy(out, position, 3 * sizeof(float));
    if (deck != -1 || !IsKind8Definition(subject)) return out;

    // The segments of the object's footprint (0x7de9f0).
    SegmentSet segments;
    worldobjects::CollectFootprintSegments(subject, &segments);
    if (segments.empty()) return out;

    float turned[6], moved[6];
    worldmath::TileQuadrant quadrant;
    worldrect::OffsetRect(moved, worldrect::RotateRect(turned, segments.begin()->v, &rotation), position);
    worldrect::SegmentToQuadrants(&quadrant, moved);
    if (IsDeckFoundationKind4Tile(&quadrant)) {
        float centre[3];
        worldmath::QuadrantCentre(centre, &quadrant);
        std::memcpy(out, centre, sizeof(centre));
    }
    return out;
}

int32_t __cdecl RoomAreaInTiles(int32_t room, int32_t level)
{
    nTSWorld::QuadrantList tiles;
    Partitions()->GetTiles(static_cast<int16_t>(room), &tiles, level);
    int32_t quarters = 0;
    for (const worldmath::TileQuadrant &tile : tiles) {
        const uint8_t q = tile.quadrant;
        if (q == 0xf) {
            quarters += 4;
            continue;
        }
        quarters += (q & 1) != 0;
        quarters += (q & 2) != 0;
        quarters += (q & 4) != 0;
        quarters += (q & 8) != 0;
    }
    return quarters / 4;
}

bool __cdecl RoomMostlyFlagged(int32_t room)
{
    nTSWorld::cIPartitionManager *const partitions = Partitions();
    const worldmath::TileQuadrant first = partitions->FirstTile(static_cast<int16_t>(room), 2);
    float centre[3];
    worldmath::QuadrantCentre(centre, &first);
    float snapped[6] = {-1.0f, -1.0f, 0.0f, -1.0f, -1.0f, 0.0f};
    worldwalls::NearestWallSegment(centre, snapped);

    nTSWorld::cIWallGraph *const graph = partitions->GraphForKind(7);
    if (!graph) return false;
    nTSWorld::cIWallSection *const wall = graph->FindWall(snapped);
    if (!wall) return false;
    nTSWorld::cIWallEdge *start = wall->EdgeAtC(0);
    if (!start) return false;

    const float *origin = start->Vertex()->Position();
    int32_t originLevel, snappedLevel;
    std::memcpy(&originLevel, &origin[2], 4);
    std::memcpy(&snappedLevel, &snapped[2], 4);
    if (originLevel != snappedLevel || !Near(origin[0], snapped[0]) || !Near(origin[1], snapped[1]))
        start = start->SymC();

    int32_t flagged = 0, total = 0;
    nTSWorld::cIWallEdge *edge = start;
    do {
        nTSWorld::cIWallVertex *const from = edge->Vertex();
        nTSWorld::cIWallVertex *const to = edge->DestVertex();
        const float *a = from->Position();
        const float fx = a[0], fy = a[1];
        int32_t fromLevel, toLevel;
        std::memcpy(&fromLevel, &a[2], 4);
        const float *b = to->Position();
        std::memcpy(&toLevel, &b[2], 4);
        const worldstructure::WallSegment segment{{fx, fy, fromLevel}, {b[0], b[1], toLevel}};
        const uint32_t id = partitions->GetWallId(&segment);
        if (worldcatalog::FenceDividesRoomKind1(&id)) ++flagged;
        ++total;
        edge = edge->RotOnextInvRotC();
    } while (edge != start);
    return flagged > total / 2;
}

float __cdecl SurfaceHeightAt(const float *point)
{
    WorldPoint at;
    std::memcpy(&at, point, sizeof(at));
    float height = static_cast<float>(GroundHeightAt(&at));
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    worldmath::TileQuadrant quadrant;
    worldmath::PositionToTileQuadrant(&quadrant, point);
    const WorldTile tile{quadrant.x, quadrant.y, quadrant.level, static_cast<int8_t>(quadrant.quadrant), {}};
    const uint32_t deck = db->GetDeckFoundation(&tile);
    if (worldcatalog::IsDeckFoundation(&deck)) {
        const float surface = static_cast<nTSWorld::cIWorldPool *>(db->GetPools())->DepthAt(point);
        return static_cast<float>(x87::Rounded(static_cast<double>(surface) + height));
    }
    if (worldcatalog::IsDeckFoundationKind4(&deck)) height += kThreeQuarters;
    return height;
}

double __cdecl HighestSurfaceAt(float x, float y, bool includeEaves, bool *onRoof, int32_t *level, bool *sunken)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(db->GetRoofs());
    const int32_t top = db->GetMaxLevel();
    const float roof = roofs->TopRoofHeight(x, y, level, includeEaves);
    if (sunken) *sunken = false;
    if (onRoof) *onRoof = false;
    if (!Near(roof, 0.0f)) {
        if (onRoof) *onRoof = true;
        return roof;
    }
    for (int32_t l = top; l > 0; --l) {
        const WorldPoint at{x, y, l};
        if (HasFloorOrStructureAt(&at, false, false, false)) {
            if (level) *level = l;
            return GroundHeightAt(&at);
        }
    }
    const WorldPoint at{x, y, 0};
    const float ground = static_cast<float>(GroundHeightAt(&at));
    worldmath::TileQuadrant cell;
    if (IsLevelBelowDeckFoundation(worldmath::PositionToTileQuadrant(&cell, &at.x))) {
        if (sunken) *sunken = true;
        // A float (the original's subss): MSVC would return `ground - kQuarter` as an unrounded x87 fsub, even assigned.
        return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(ground), _mm_set_ss(kQuarter)));
    }
    float result = ground;
    int32_t home[3];
    worldmath::PositionToTile(home, &at.x);
    const WorldTile cellTile{home[0], home[1], home[2], 0, {}};
    if (AnyCornerAboveGround(&cellTile)) {
        if (nTSWorld::cIWorldTerrain *const terrain = db->GetTerrain()) {
            const float t = terrain->GetHeightAt(x, y);
            result = t > ground ? t : ground;
        }
    }
    if (level) *level = 0;
    return result;
}

void __cdecl ObjectQueryAt(const nTSWorld::LayerVertex *vertex, float value)
{
    cTSObject *const subject = static_cast<cTSObject *>(worldobjects::ObjectAtVertex(vertex)); // 0x7e3730 (ours since lane 261126e)
    if (!subject) return;
    float scratch[3];
    subject->NoteWorldPosition(static_cast<const float *>(subject->GetDefinitionKey(scratch)), value);
}

bool __cdecl IsRaisedObject(cTSObject *subject)
{
    if (!subject) return false;
    const int32_t kind = subject->ObjectKind();
    if (kind == kKind9) return true;
    if (IsKind8Object(subject)) return true;
    if (kind == kKind10 || kind == kKind11 || kind == kKind12 || kind == kKind5) return true;
    if (subject->GetAttribute(kObjectTypeAttribute) == kRaisedObjectType) return true;
    if (IsDefinitionType5(subject)) return true;
    if (IsSurfaceObject(subject)) return true;
    if (subject->CountPlacementCorners() > 0) {
        if (IsGroundedObjectType(subject->GetAttribute(kObjectTypeAttribute))) return false;
        if (static_cast<uint32_t>(SelectorOf(subject)->GetGUID()) == kObjectGuidNeverRaised) return false;
        if (!IsKind8Definition(subject)) return true;
    }
    ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
    ifaces::TokenObjectInfo *const info = subject->GetObjectInfo();
    if (!definitions) return false;
    return definitions->IsSelected(info) || definitions->Unidentified49(info) || definitions->Unidentified51(info);
}

bool __cdecl TileClaimsObject(const float *point, SString *other)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    worldmath::TileQuadrant quadrant;
    worldmath::PositionToTileQuadrant(&quadrant, point);
    const WorldTile tile{quadrant.x, quadrant.y, quadrant.level, static_cast<int8_t>(quadrant.quadrant), {}};
    if (!db->IsInside(&tile)) return false;
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable(); // asked after the bounds check, before the count
    const int32_t count = db->CountObjects(&tile);
    for (int32_t i = 0; i < count; ++i) {
        const Held held(static_cast<cTSObject *>(objects->FindObject(db->GetObjectAt(i, &tile, true))));
        if (held.get() && held.get()->GetClaimLabel(other)) return true;
    }
    const nTSWorld::WorldName pattern = db->GetFloorPatternName(&tile);
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    if (!catalog) return false;
    auto *const entry = static_cast<cIPatternProduct *>(catalog->FindPattern(1, pattern.text, true));
    if (!entry) return false;
    const char *name = entry->DisplayName();
    if (!*name) return false;
    other->mString.assign(name);
    return true;
}

bool __cdecl AnyStructureAt(const WorldTile *tile, cTSObject *subject)
{
    if (IsAtGroundLevel(tile)) return true;
    if (RoomUnderTile(tile)) return true;
    return ObjectBelowTile(tile, subject);
}

float __cdecl ObjectHeightAt(cTSObject *subject, const float *point, const int32_t *facing)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    WorldPoint at;
    std::memcpy(&at, point, sizeof(at));
    if ((subject->GetAttribute(kPlacementFlagsAttribute) >> 14 & 1) != 0 && at.level == 0) {
        const float ground = db->GetGroundElevation(static_cast<int32_t>(point[0]), static_cast<int32_t>(point[1]));
        nTSWorld::cIWorldTerrain *const terrain = db->GetTerrain();
        if (!terrain) return ground;
        const float t = terrain->GetHeightAt(point[0], point[1]);
        return t > ground ? t : ground;
    }

    // ORIGINAL-BUG: 0x7e5370 (jump at 0x7e54d8 to 0x7e54f9): when none of the allowed quadrants is inside the lot's corners the
    // height is never written and the function returns whatever its stack slot held (the placement flags word, read as a float);
    // ours starts at 0.
    float height = 0.0f;
    const uint32_t flags = subject->GetPlacementFlags();
    if ((flags & 0x5f) != 0) {
        int32_t tile[3];
        worldmath::PositionToTile(tile, point);
        for (int32_t i = 0; i < 16; ++i) {
            const uint32_t bit = 1u << i;
            if ((bit & 0x5f) == 0 || (bit & flags) == 0) continue;
            float edge[6];
            QuadrantEdgeCorners(edge, bit, tile, facing);
            WorldTile corner{};
            corner.x = static_cast<int32_t>(edge[0]);
            corner.y = static_cast<int32_t>(edge[1]);
            std::memcpy(&corner.level, &edge[2], 4);
            if (db->IsInsideCorners(&corner)) {
                height = db->GetElevation(&corner);
                break;
            }
        }
    } else {
        height = static_cast<float>(GroundHeightAt(&at));
    }

    worldmath::TileQuadrant quadrant;
    worldmath::PositionToTileQuadrant(&quadrant, point);
    const WorldTile quadrantTile{quadrant.x, quadrant.y, quadrant.level, static_cast<int8_t>(quadrant.quadrant), {}};
    const uint32_t deck = db->GetDeckFoundation(&quadrantTile);
    float placement[3];
    ObjectDeckPosition(placement, subject, static_cast<int32_t>(deck), point, *facing);
    if (worldcatalog::IsDeckFoundation(&deck)) {
        height += kPoolDeckRaise;
    } else if (ObjectOnDeckFoundation(subject, placement) && !IsRaisedObject(subject)) {
        height += kThreeQuarters;
    }
    if ((subject->GetAttribute(kHeightOffsetAttribute) >> 9 & 1) != 0) {
        const float offset = subject->GetHeightOffset();
        height = static_cast<float>(x87::Rounded(static_cast<double>(offset) + height));
    }
    return height;
}

float *__cdecl ObjectPositionAt(float *out, cTSObject *subject, const float *point, const int32_t *facing)
{
    const float height = ObjectHeightAt(subject, point, facing);
    std::memcpy(&out[0], &point[0], 4);
    std::memcpy(&out[1], &point[1], 4);
    out[2] = height;
    return out;
}

bool __cdecl TileHasStructure(const WorldTile *tile)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    if (!db->IsInside(tile)) return false;
    if (db->GetMaxLevel() < 0) return false;
    for (int32_t l = 0;; ++l) {
        const WorldTile whole{tile->x, tile->y, l, 0xf, {}};
        const worldmath::TileQuadrant wholeQuadrant{tile->x, tile->y, l, 0xf};
        if (TileHasDeckKind2(&whole) || TileHasDeckKind1(&whole) || worldheights::IsDeckFoundationKind4Tile(&wholeQuadrant))
            return true;
        if (l + 1 > db->GetMaxLevel()) return false;
    }
}

bool __cdecl TileHasFlaggedObject(const WorldTile *tile)
{
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable(); // asked first, as the original does
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    const int32_t count = db->CountObjects(tile);
    for (int32_t i = 0; i < count; ++i) {
        const Held held(static_cast<cTSObject *>(objects->FindObject(db->GetObjectAt(i, tile, true))));
        if (held.get() && (held.get()->GetAttribute(kFlaggedAttribute) & 1) != 0) return true;
    }
    return false;
}

uint32_t __cdecl PartitionMaskRotated(const WorldTile *tile, uint32_t rotation)
{
    nTSWorld::cIPartitionManager *const partitions = Partitions();
    uint32_t mask = 0;
    for (uint32_t bit = 1; bit <= 0x20; bit += bit) {
        const worlditer::TileCoordBit edge{tile->x, tile->y, tile->level, bit};
        if (partitions->WallOnCellEdge(&edge)) mask |= bit;
    }
    // Where each of the six bits goes after 1, 2 or 3 quarter turns.
    static constexpr uint8_t kTurned[3][6] = {
        {2, 4, 8, 1, 0x20, 0x10},
        {4, 8, 1, 2, 0x10, 0x20},
        {8, 1, 2, 4, 0x20, 0x10},
    };
    if (rotation == 0) return mask;
    if (rotation > 3) return 0;
    uint32_t turned = 0;
    for (int i = 0; i < 6; ++i)
        if (mask & (1u << i)) turned |= kTurned[rotation - 1][i];
    return turned;
}

float __cdecl SegmentEndHeight(const float *segment, bool first)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(db->GetRoofs());
    const float *end = first ? segment : segment + 3;
    WorldPoint at;
    std::memcpy(&at, end, sizeof(at));
    if (roofs->IsOnAnyGableEnd(&at)) {
        const float roof = roofs->CeilingHeightAt(&at, true);
        return static_cast<float>(x87::Rounded(static_cast<double>(roof) - kQuarter));
    }
    worldstructure::WallSegment wall;
    std::memcpy(&wall, segment, sizeof(wall));
    const uint32_t id = Partitions()->GetWallId(&wall);
    if (worldcatalog::IsKind1Or3(&id) || worldcatalog::IsKind2(&id)) {
        const float ground = static_cast<float>(GroundHeightAt(&at));
        return static_cast<float>(x87::Rounded(static_cast<double>(worldcatalog::FenceRegionHeight(&id)) + ground));
    }
    if (worldcatalog::IsFenceId(&id))
        return static_cast<float>(x87::Rounded(GroundHeightAt(&at) + kThreeQuarters));
    ++at.level;
    return static_cast<float>(GroundHeightAt(&at));
}

int32_t *__cdecl Lookup9(const worlditer::TileCoordBit *side)
{
    return static_cast<int32_t *>(worldstructure::ObjectOfKindAtSide(side, 9));
}

__declspec(noinline) bool __cdecl IsPointOutside(const float *position)
{
    WorldPoint at;
    WithLevelOfGround(&at, position);
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    const float minX = db->GetMinXF();
    const float maxX = db->GetMaxXF() - 1.0f;
    if (at.x < minX) at.x = minX;
    if (at.x > maxX) at.x = maxX;
    const float minY = db->GetMinYF();
    const float maxY = db->GetMaxYF() - 1.0f;
    if (at.y < minY) at.y = minY;
    if (at.y > maxY) at.y = maxY;
    const int32_t maxLevel = db->GetMaxLevel();
    const int32_t minLevel = db->GetMinLevel();
    if (at.level < minLevel) at.level = minLevel;
    if (at.level > maxLevel) at.level = maxLevel;
    bool outside = db->GetOutsideSupport()->IsOutsideAt(&at);
    if (!outside && at.level > 0 && !HasFloorOrStructureAt(&at, false, false, false)) {
        auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(db->GetRoofs());
        const float topRoof = roofs->TopRoofHeight(at.x, at.y, nullptr, true);
        if (position[2] > topRoof) outside = true;
    }
    return outside;
}

__declspec(noinline) bool __cdecl IsPointInLotEdgeBand(const WorldPoint *point, uint32_t orientation, int32_t offset,
                                                       int32_t width)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    float coord = 0.0f;
    int32_t minBound = offset;
    int32_t maxBound = 0;
    switch (orientation) {
    case 0:
        maxBound = static_cast<int32_t>(
            static_cast<float>(x87::Rounded(static_cast<double>(world->GetMaxXF()) - static_cast<float>(offset))));
        minBound = static_cast<int32_t>(static_cast<uint32_t>(maxBound) - static_cast<uint32_t>(width));
        coord = point->x;
        break;
    case 1:
        coord = point->y;
        maxBound = static_cast<int32_t>(static_cast<uint32_t>(offset) + static_cast<uint32_t>(width));
        break;
    case 2:
        coord = point->x;
        maxBound = static_cast<int32_t>(static_cast<uint32_t>(offset) + static_cast<uint32_t>(width));
        break;
    case 3:
        maxBound = static_cast<int32_t>(
            static_cast<float>(x87::Rounded(static_cast<double>(world->GetMaxYF()) - static_cast<float>(offset))));
        minBound = static_cast<int32_t>(static_cast<uint32_t>(maxBound) - static_cast<uint32_t>(width));
        coord = point->y;
        break;
    default:
        return false;
    }
    return static_cast<float>(minBound) <= coord && coord <= static_cast<float>(maxBound);
}

__declspec(noinline) bool __cdecl IsPointInLotRoadZone(const WorldPoint *point, uint32_t flags)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (!world->IsInWorldPoint(point) || point->level != 0) return false;
    cITSLotInfo *const lotInfo =
        static_cast<cITSLotInfo *>(TSGlobals()->GetGameStateController()->GetNeighborhoodSubInfo());
    const uint32_t rotation = static_cast<cITSBaseLotInfo *>(lotInfo->GetBaseLotInfo())->GetRotation();
    if (!static_cast<cITSBaseLotInfo *>(lotInfo->GetBaseLotInfo())->HasFlags(0x80)) return false;

    int32_t offset = 0;
    int32_t width = 0;
    bool matched = false;
    if ((flags & 4u) != 0) {
        offset = 12;
        width = 8;
        matched = IsPointInLotEdgeBand(point, rotation, offset, width);
    }
    if (!matched && (flags & 2u) != 0) {
        offset = 8;
        width = 4;
        matched = IsPointInLotEdgeBand(point, rotation, offset, width);
    }
    if (!matched && (flags & 1u) != 0) {
        offset = 0;
        width = 8;
        // Original evaluates the band here and discards the result before the trailing call (observable on FakeWorldDB).
        IsPointInLotEdgeBand(point, rotation, offset, width);
    }
    return IsPointInLotEdgeBand(point, rotation, offset, width);
}

bool __cdecl IsSegmentInLotRoadZone(const float *segment, uint32_t flags)
{
    const auto *const ends = reinterpret_cast<const WorldPoint *>(segment);
    return IsPointInLotRoadZone(&ends[0], flags) && IsPointInLotRoadZone(&ends[1], flags);
}

} // namespace worldheights
