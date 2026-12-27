// The object lookups of nTSWorld's helper module (lane 261126e): src/world/WorldObjectQueries.h.
#include "world/WorldObjectQueries.h"

#include "game/game.h"
#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cTSObject.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSGlobals.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/cLightingManager.h" // SegmentLess
#include "simantics/SimGeometry.h" // PositionToFloats
#include "world/WorldService.h"
#include "world/WorldTileRects.h" // OffsetRect

#include <cstring>

namespace worldobjects {

namespace {

// The globals' object table (the app singleton's slot 26).
ifaces::GscObjectTable *ObjectTable()
{
    return TSGlobals()->GetObjectTable();
}

// The id passed on as the full word the world DB answered (the table's slot 29 takes it as an int).
void *FindObject(ifaces::GscObjectTable *table, int32_t id) { return table->FindObject(id); }

constexpr uint32_t kTrackerIid = 0x5a6216f6; // the multi-tile tracker of an object that forwards its primitives

// cTSObject slot 161 (0x5433f0, no arguments): the set bits of the low byte of the word at +0x130.
int32_t PlacedCount(ifaces::cTSObject *subject) { return As<ifaces::cTSObject>(subject)->GetFootprintTileCount(); }
// ObjectTrackerHost slot 7 (no arguments): the host after this one (not counted), null at the end.
ifaces::ObjectTrackerHost *NextHost(ifaces::ObjectTrackerHost *host)
{
    return reinterpret_cast<ifaces::ObjectTrackerHost *>(As<ifaces::ObjectTrackerHost>(host)->GetNextHost()); // receiver: ObjectTrackerHost
}

// An object as the table hands it out.
ifaces::cTSObject *AsObject(void *found) { return static_cast<ifaces::cTSObject *>(found); }

// A host's tile (y, x, level) as the 16.16 position PositionToFloats turns into (x, y, level as int bits).
void HostPosition(ifaces::ObjectTrackerHost *host, float *out)
{
    int32_t y = 0, x = 0, level = 0;
    host->GetTilePosition(&y, &x, &level);
    const int32_t tile[2] = {x << 16, y << 16};
    simgeom::PositionToFloats(out, tile, level + 1);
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

// The object `index` of the tile's list, counted (the scans release it before they go on), or null.
ifaces::cTSObject *CountedObjectAt(nTSWorld::cIWorldDB *world, ifaces::GscObjectTable *table, int32_t index,
                                   const nTSWorld::WorldTile *tile, bool footprints)
{
    ifaces::cTSObject *const found = AsObject(FindObject(table, world->GetObjectAt(index, tile, footprints)));
    if (found) found->AddRef();
    return found;
}

// Attribute 0x3b of a tile object: the kind of thing it is to the outside and snow checks.
constexpr uint32_t kOutsideKindAttribute = 0x3b;
constexpr uint32_t kHiddenFlag = 0x10000; // cTSObject slot 25 mask the tile object lookups skip

// Whether the object covers its tile from the sky (0x7dee60's test).
bool CoversTile(ifaces::cTSObject *found)
{
    const uint16_t kind = found->GetAttribute(kOutsideKindAttribute);
    if (kind == 0xa0 || kind == 0xae || kind == 0x68) return true;
    return found->IsAttribute62Bit5Set() && !found->IsAttribute62Bit4Set();
}

// Whether the object lets the sky test pass its tile (0x7dff80's test).
bool IsSkyExempt(ifaces::cTSObject *found)
{
    const uint16_t kind = found->GetAttribute(kOutsideKindAttribute);
    if (kind == 0x76) return true;
    if (kind != 0x3d) return found->IsAttribute62Bit4Set();
    ifaces::TokenObjectInfo *const info = found->GetObjectInfo();
    if (info == nullptr) return false;
    ifaces::TokenObjectInfo *const linked = info->GetLinkedInfo();
    if (linked == nullptr) return false;
    const uint32_t dataId = linked->GetDataId();
    return dataId != 0x4c8da668 && dataId != 0x2dba063d;
}

// The world DB scans that fetch the table first and do not check the world DB: whether an object on the tile (footprints
// included) passes `test`.
template <class Test> bool AnyObjectOnTile(const nTSWorld::WorldTile *tile, Test test)
{
    ifaces::GscObjectTable *const table = ObjectTable();
    // ORIGINAL-BUG: the world DB is not checked after it is fetched (null when the framework has no world service).
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const int32_t count = world->CountObjects(tile);
    for (int32_t i = 0; i < count; ++i) {
        ifaces::cTSObject *const found = CountedObjectAt(world, table, i, tile, true);
        if (found == nullptr) continue;
        const bool passes = test(found);
        found->Release();
        if (passes) return true;
    }
    return false;
}

// 0x7deff0 / 0x7e2790: the first object without the hidden flag met walking the tile's list forwards (backwards).
ifaces::cTSObject *UnhiddenObjectOnTile(const nTSWorld::WorldTile *tile, int32_t footprints, bool backwards)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (world == nullptr) return nullptr;
    if (!world->IsInside(tile)) return nullptr;
    ifaces::GscObjectTable *const table = ObjectTable();
    const int32_t count = world->CountObjects(tile);
    for (int32_t n = 0; n < count; ++n) {
        const int32_t i = backwards ? count - 1 - n : n;
        ifaces::cTSObject *const found = CountedObjectAt(world, table, i, tile, footprints != 0);
        if (found == nullptr) continue;
        const bool hidden = found->TestFlags(kHiddenFlag) != 0;
        found->Release();
        if (!hidden) return found;
    }
    return nullptr;
}

} // namespace

bool FootprintSegmentOrder::operator()(const FootprintSegment &a, const FootprintSegment &b) const
{
    return nTSSG::cLightingManager::SegmentLess(a.v, b.v);
}

// 0x7dfdd0
bool __cdecl HasTileCorners(ifaces::cTSObject *part)
{
    return part->CountAttribute67LowBits() > 0;
}

// 0x7e3520
bool __cdecl IsPlaced(ifaces::cTSObject *candidate)
{
    if (candidate == nullptr) return false;
    if (PlacedCount(candidate) > 0) return true;
    if (!candidate->ForwardsPrimitives()) return false;
    bool placed = false;
    void *raw = nullptr;
    if (candidate->QueryInterface(kTrackerIid, &raw)) {
        ifaces::ObjectTracker *const tracker = static_cast<ifaces::ObjectTracker *>(raw);
        ifaces::ObjectTrackerHost *const first = tracker->GetHost();
        if (first) first->AddRef(); // held for the walk
        ifaces::ObjectTrackerHost *host = first;
        if (host) host->AddRef(); // the host being asked
        while (host) {
            if (PlacedCount(host->GetMainObject()) > 0) {
                host->Release();
                first->Release();
                placed = true;
                break;
            }
            ifaces::ObjectTrackerHost *const next = NextHost(host);
            // ORIGINAL-BUG: a host whose next host is itself is asked again forever.
            if (next != host) {
                if (next) next->AddRef();
                host->Release();
                host = next;
            }
        }
        if (!placed && first) first->Release();
    }
    if (raw) static_cast<ifaces::ObjectTracker *>(raw)->Release();
    return placed;
}

// 0x7e3730
// noinline: the tests stand in on this function's address, and its callers in this unit must reach the stand-in.
__declspec(noinline) void *__cdecl ObjectAtVertex(const nTSWorld::LayerVertex *vertex)
{
    // ORIGINAL-BUG: the world DB is not checked after it is fetched (null when the framework has no world service).
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    ifaces::GscObjectTable *const table = ObjectTable(); // asked for before the world DB
    const int32_t id = world->ObjectAtVertex(vertex);
    if (id == -1) return nullptr;
    return FindObject(table, id);
}

// 0x7e3690
void *__cdecl TileObject(int32_t index, const nTSWorld::WorldTile *tile, int32_t footprints)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (world == nullptr) return nullptr;
    if (!world->IsInside(tile)) return nullptr;
    ifaces::GscObjectTable *const table = ObjectTable();
    const int32_t id = world->GetObjectAt(index, tile, footprints != 0);
    return FindObject(table, id);
}

// 0x7de9f0
// noinline: the tests stand in on this function's address, and its callers must reach the stand-in.
__declspec(noinline) void __cdecl CollectFootprintSegments(ifaces::cTSObject *object, FootprintSegmentSet *out)
{
    if (object == nullptr || out == nullptr || object->GetFootprintTileCount() == 0) return;
    void *raw = nullptr;
    object->QueryInterface(kTrackerIid, &raw);
    // ORIGINAL-BUG: the answer is not checked; an object without the tracker interface is read through null.
    ifaces::ObjectTracker *const tracker = static_cast<ifaces::ObjectTracker *>(raw);
    ifaces::ObjectTrackerHost *const first = tracker->GetHost();
    if (first) first->AddRef();
    float base[3];
    // ORIGINAL-BUG: a tracker without a host is read through null here.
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
            const float delta[3] = {at[0] - base[0], at[1] - base[1], FloatBits(IntBits(at[2]) - IntBits(base[2]))};
            FootprintSegment segment;
            worldrect::OffsetRect(segment.v, tileRect, delta);
            out->insert(segment);
        }
        ifaces::ObjectTrackerHost *const next = NextHost(host);
        // ORIGINAL-BUG: a host that answers itself as the next one is walked forever.
        if (next != host) {
            if (next) next->AddRef();
            host->Release();
            host = next;
        }
    }
    if (first) first->Release();
    if (tracker) tracker->Release();
}

// 0x7dee60
// noinline: the tests stand in on this function's address, and its callers must reach the stand-in.
__declspec(noinline) bool __cdecl TileHasCoveringObject(const nTSWorld::WorldTile *tile)
{
    return AnyObjectOnTile(tile, CoversTile);
}

// 0x7deff0
// noinline: the tests stand in on this function's address, and its callers must reach the stand-in.
__declspec(noinline) ifaces::cTSObject *__cdecl FirstObjectOnTile(const nTSWorld::WorldTile *tile, int32_t footprints)
{
    return UnhiddenObjectOnTile(tile, footprints, false);
}

// 0x7e2790
// noinline: the tests stand in on this function's address, and its callers must reach the stand-in.
__declspec(noinline) ifaces::cTSObject *__cdecl LastObjectOnTile(const nTSWorld::WorldTile *tile, int32_t footprints)
{
    return UnhiddenObjectOnTile(tile, footprints, true);
}

// 0x7dfad0
bool __cdecl TileHasKind68Object(const nTSWorld::WorldTile *tile)
{
    return AnyObjectOnTile(tile, [](ifaces::cTSObject *found) {
        return found->GetAttribute(kOutsideKindAttribute) == 0x68;
    });
}

// 0x7dfc60
bool __cdecl TileHasBlockingObject(const nTSWorld::WorldTile *tile, bool checkFlag)
{
    // ORIGINAL-BUG: the world DB is not checked after it is fetched (null when the framework has no world service).
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB(); // fetched before the table here
    ifaces::GscObjectTable *const table = ObjectTable();
    const int32_t count = world->CountObjects(tile);
    for (int32_t i = 0; i < count; ++i) {
        ifaces::cTSObject *const found = CountedObjectAt(world, table, i, tile, true);
        if (found == nullptr) continue;
        const bool blocks = found->ObjectKind() == 2
            || (!((found->GetAttribute(0x2a) >> 8) & 1) && (!checkFlag || !found->IsAttribute28Bit11Set()));
        found->Release();
        if (blocks) return true;
    }
    return false;
}

// 0x7dfdf0
bool __cdecl TileHasPlainObject(const nTSWorld::WorldTile *tile)
{
    // ORIGINAL-BUG: the world DB is not checked after it is fetched (null when the framework has no world service).
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB(); // fetched before the tables here
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const table = globals->GetObjectTable();
    ifaces::GscObjectDefTable *const definitions = globals->GetObjectDefTable();
    const int32_t count = world->CountObjects(tile);
    for (int32_t i = 0; i < count; ++i) {
        ifaces::cTSObject *const found = CountedObjectAt(world, table, i, tile, true);
        if (found == nullptr) continue;
        ifaces::TokenObjectInfo *const info = found->GetObjectInfo();
        const bool plain = !definitions->IsSelected(info) && !definitions->Unidentified49(info)
            && !definitions->Unidentified51(info) && !found->HasPostTransform();
        found->Release();
        if (plain) return true;
    }
    return false;
}

// 0x7dff80
// noinline: the tests stand in on this function's address, and its callers must reach the stand-in.
__declspec(noinline) bool __cdecl TileHasSkyExemptObject(const nTSWorld::WorldTile *tile)
{
    return AnyObjectOnTile(tile, IsSkyExempt);
}

// 0x7e33d0
ifaces::cTSObject *__cdecl ObjectOnTileAfter(const nTSWorld::WorldTile *tile, ifaces::cTSObject *object,
                                             int32_t footprints)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (world == nullptr || !world->IsInside(tile)) return nullptr;
    ifaces::GscObjectTable *const table = ObjectTable();
    const int32_t at = world->FindObject(static_cast<int16_t>(object->GetObjectId()), tile, footprints != 0);
    const int32_t count = world->CountObjects(tile);
    if (at == -1) return nullptr;
    for (int32_t i = at + 1; i < count; ++i) {
        ifaces::cTSObject *const found = CountedObjectAt(world, table, i, tile, footprints != 0);
        if (found == nullptr) continue;
        const bool other = found != object;
        found->Release();
        if (other) return found;
    }
    return nullptr;
}

// 0x7e3e50
ifaces::cTSObject *__cdecl ObjectOnTileBefore(const nTSWorld::WorldTile *tile, ifaces::cTSObject *object,
                                              int32_t footprints)
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    if (world == nullptr || !world->IsInside(tile)) return nullptr;
    ifaces::GscObjectTable *const table = ObjectTable();
    const int32_t at = world->FindObject(static_cast<int16_t>(object->GetObjectId()), tile, footprints != 0);
    if (at == -1) return nullptr;
    for (int32_t i = at - 1; i >= 0; --i) {
        ifaces::cTSObject *const found = CountedObjectAt(world, table, i, tile, footprints != 0);
        if (found == nullptr) continue;
        found->Release();
        return found;
    }
    return nullptr;
}

} // namespace worldobjects
