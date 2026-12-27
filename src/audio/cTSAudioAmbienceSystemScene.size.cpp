// cTSAudioAmbienceSystem: the loading of the property sets, the layers and the scene (see cTSAudioAmbienceSystem.h).
#include "audio/cTSAudioAmbienceSystem.h"

#include "audio/cTSAudioAmbienceLayer.h"
#include "audio/cTSAudioAmbienceLog.h"
#include "audio/cTSAudioAmbienceNames.h"
#include "audio/cTSAudioAmbienceProperties.h"
#include "audio/cTSAudioAmbienceSceneNode.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TokenStringOwner.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cRZIniFile.h" // SplitOff
#include "simantics/ServiceRefVector.h"
#include "simantics/SimGeometry.h" // TileCentre
#include "simantics/cEdithObjectModule.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNHoodOccupant.h"
#include "ts/cTSNHoodOccupantManager.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "world/WorldHeights.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <algorithm>

using namespace audioambience;
using nGZCompGeom::BoundBox;
using nGZCompGeom::Vec3;
using nTSWorld::WorldPoint;
using nTSWorld::WorldTile;

namespace {

// The type bits of the scene's nodes the system makes itself. An object's node has those its names stand for in the
// "AmbienceSceneNodeConstants" set.
enum NodeType : uint32_t {
    kLand = 0x1, // in the neighbourhood
    kTree = 0x2, // in the neighbourhood
    kWater = 0x80,
    kIndoors = 0x100,
    kLot = 0x400, // in the neighbourhood
    kRoad = 0x800,
};

constexpr uint8_t kFloraOccupant = 1; // cITSNHoodOccupant::GetOccupantType, and its bit in a type mask

// The string an object names its ambience in.
constexpr uint16_t kObjectSoundTable = 0x94, kAmbienceNamesEntry = 4;

constexpr float kDefaultLotPartitionSize = 4.0f;
constexpr float kDefaultNeighborhoodPartitionSize = 64.0f;

constexpr char kSourceFile[] = "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioAmbienceSystem.cpp";

template <class... A> void Log(uint32_t line, LogLevel level, const char *format, A... args)
{
    Report(kSourceFile, line, AudioLogChannel(), level, format, args...);
}

void AddNode(cITSAudioAmbienceSceneCache &scene, const Vec3 &position, uint32_t typeId, bool mergeIfDuplicate)
{
    const cRZAutoRefCount<cTSAudioAmbienceSceneNode> node(new cTSAudioAmbienceSceneNode);
    node->SetPosition(&position);
    node->SetTypeId(typeId);
    scene.AddNode(node.Get(), mergeIfDuplicate);
}

WorldPoint CentreOf(const WorldTile &tile)
{
    WorldPoint centre;
    simgeom::TileCentre(&centre.x, &tile.x);
    return centre;
}

Vec3 OnGround(const WorldPoint &point)
{
    Vec3 position;
    worldmath::WithGroundHeight(&position.x, &point.x);
    return position;
}

Vec3 CentreOnGround(const WorldTile &tile)
{
    Vec3 position;
    worldmath::TileCentreOnGround(&position.x, &tile.x);
    return position;
}

WorldTile FirstTile(nTSWorld::cIWorldDB &world) { return {world.GetMinX(), world.GetMinY(), world.GetMinLevel()}; }
WorldTile LastTile(nTSWorld::cIWorldDB &world) { return {world.GetMaxX(), world.GetMaxY(), world.GetMaxLevel()}; }

// Calls visit(tile) for every tile of the world.
template <class Visit> void ForEachTile(nTSWorld::cIWorldDB &world, Visit visit)
{
    const WorldTile first = FirstTile(world), last = LastTile(world);
    for (int32_t x = first.x; x <= last.x; ++x)
        for (int32_t y = first.y; y <= last.y; ++y)
            for (int32_t level = first.level; level <= last.level; ++level) visit(WorldTile{x, y, level});
}

struct Rect {
    int32_t left, top, right, bottom;
};

Rect GetTerrainRect(cITSNeighborhood &neighborhood)
{
    return {0, 0, static_cast<int32_t>(neighborhood.GetWidth()), static_cast<int32_t>(neighborhood.GetHeight())};
}

bool LoadAmbienceNames(ifaces::TokenStringOwner &owner, cRZString &names)
{
    cTSString text;
    text.Construct(kObjectSoundTable, kAmbienceNamesEntry, owner.GetPrivateGroup(), 1, cTSString::kStringTableType);
    if (text.mString.IsEmpty()) return false;
    names.mString = text.mString.mString;
    return true;
}

} // namespace

// ---- property sets and layers ---------------------------------------------------------------------------------------------

bool cTSAudioAmbienceSystem::LoadNodeConstants()
{
    const cRZAutoRefCount<cIGZPersistResourceManager> manager = GetResourceManager();
    if (!manager) return false;
    if (LoadPropertySet(*manager.Get(), PropertySetKey(ts2_rva_10cc540), mNodeConstants)) return true;
    Log(0x479, kProblem, "Failed to load scene node constants property set.\n");
    return false;
}

bool cTSAudioAmbienceSystem::LoadPrimitiveClassIds()
{
    if (mPrimitiveClassIds) return false;
    const cRZAutoRefCount<cIGZPersistResourceManager> manager = GetResourceManager();
    // ORIGINAL-BUG: <0x2250a2> the manager is not checked. Init loads the node constants first, which fails without one.
    if (LoadPropertySet(*manager.Get(), PropertySetKey(ts2_rva_10cc548), mPrimitiveClassIds)) return true;
    Log(0x48e, kProblem,
        "cTSAudioAmbienceLayer::LoadStaticPrimitiveClassIdsPropertySet : Failed to load primitive class ids property set.\n");
    return false;
}

bool cTSAudioAmbienceSystem::LoadLayers()
{
    const cRZAutoRefCount<cIGZPersistResourceManager> manager = GetResourceManager();
    if (!manager) return false;
    if (!LoadPropertySet(*manager.Get(), PropertySetKey(ts2_rva_10cc550), mTuning)) {
        Log(0x433, kProblem, "Failed to load layer description property set.\n");
        return false;
    }
    mNeighborhoodRadiusCurve = "0,100,1,100";
    GetString(*mTuning.Get(), "NHAmbienceZoomRadiusCurve", mNeighborhoodRadiusCurve);
    LoadCurve(&mNeighborhoodRadiusCurve);
    mLotRadiusCurve = "0,30,1,15";
    GetString(*mTuning.Get(), "LotAmbienceZoomRadiusCurve", mLotRadiusCurve);

    cRZString layerIds;
    if (!GetString(*mTuning.Get(), "LayerIds", layerIds)) Log(0x44a, kProblem, "Failed to get layer ids property string.\n");

    uint32_t loaded = 0;
    for (const cRZString &name : SplitNames(layerIds)) {
        const NameHash hash = HashName(name);
        const cRZAutoRefCount<cITSAudioAmbienceLayer> layer(new cTSAudioAmbienceLayer(PropertySetKey(hash)));
        if (!layer->Init()) {
            Log(0x45f, kProblem, "Failed to initialize layer instance %08x.\n", hash.instance);
            continue;
        }
        mLayers.push_back(layer);
        ++loaded;
    }
    Log(0x467, kDetail, "Loaded %d ambient layers.\n", loaded);
    ResetCursors();
    return true;
}

// ---- a lot's scene --------------------------------------------------------------------------------------------------------

bool cTSAudioAmbienceSystem::SetupLotPartitions()
{
    Log(0x2d9, kDetail, "Creating lot partitions.\n");
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!world) {
        Log(0x2de, kProblem, "Failed to get WorldDB pointer.\n");
        return false;
    }
    // From the first tile's corner to the last's, and from the lowest ground to a wall above the highest.
    const float halfTile = world->GetTileSize() * 0.5f;
    const Vec3 first = CentreOnGround(FirstTile(*world));
    const Vec3 last = CentreOnGround(LastTile(*world));
    BoundBox bounds{{first.x - halfTile, first.y - halfTile, first.z},
                    {last.x + halfTile, last.y + halfTile, last.z + world->GetWallHeight()}};
    ForEachTile(*world, [&](const WorldTile &tile) {
        const float floor = OnGround(CentreOf(tile)).z;
        const float ground = world->GetGroundElevation(tile.x, tile.y);
        bounds.min.z = std::min({bounds.min.z, ground, floor});
        bounds.max.z = std::max({bounds.max.z, ground, floor});
    });
    const float size = GetFloat(*mTuning.Get(), "LotPartitionSize", kDefaultLotPartitionSize);
    mScene->SetupPartitions(&bounds, size);
    Log(0x316, kDetail, "Lot partitioned space [%.2f,%.2f,%.2f] - [%.2f,%.2f,%.2f].\n", bounds.min.x, bounds.min.y,
        bounds.min.z, bounds.max.x, bounds.max.y, bounds.max.z);
    Log(0x317, kDetail, "Lot partition size %.2f.\n", size);
    Log(0x318, kDetail, "...Created lot partitions.\n");
    return true;
}

bool cTSAudioAmbienceSystem::AddObjectNodes()
{
    const auto &objects = *static_cast<const cEdithObjectModule::ObjectList *>(TSGlobals()->GetObjectTable()->GetObjectList());
    for (ifaces::cTSObject *const object : objects) AddObjectNode(object);
    return true;
}

bool cTSAudioAmbienceSystem::AddObjectNode(ifaces::cTSObject *object)
{
    if (!object) return false;
    WorldPoint place;
    if (!worldsvc::GetWorldDB()->IsInWorldPoint(static_cast<const WorldPoint *>(object->GetDefinitionKey(&place)))) return false;
    cRZString names;
    if (!GetObjectNodeNames(object, &names) || names.IsEmpty()) return false;
    uint32_t typeId = 0, flags = 0;
    if (!ParseNodeNames(&names, &typeId, &flags)) return false;

    const cRZAutoRefCount<cTSAudioAmbienceSceneNode> node(new cTSAudioAmbienceSceneNode);
    Vec3 position;
    worldmath::FixedToPosition(&position.x, static_cast<const int32_t *>(object->GetFixedPosition()), object->GetCategory());
    node->SetPosition(&position);
    node->SetTypeId(typeId);
    node->SetFlags(flags);
    mScene->AddNode(node.Get(), false);
    return true;
}

bool cTSAudioAmbienceSystem::GetObjectNodeNames(ifaces::cTSObject *object, cRZString *names)
{
    if (!object) return false;
    ifaces::TokenObjectInfo *const info = object->GetObjectInfo();
    const cRZAutoRefCount<cITSObjectSelector> held(reinterpret_cast<cITSObjectSelector *>(info)); // the same object
    if (!info) return false;
    ifaces::TokenStringOwner *const own = info->GetStringOwner();
    if (own && LoadAmbienceNames(*own, *names)) return true;
    ifaces::TokenStringOwner *const semiGlobal = info->GetSemiGlobalOwner();
    return semiGlobal && LoadAmbienceNames(*semiGlobal, *names);
}

bool cTSAudioAmbienceSystem::ParseNodeNames(const cRZString *names, uint32_t *typeId, uint32_t *flags)
{
    for (cRZString &entry : SplitNames(*names)) {
        cRZString typeName;
        rzini::SplitOff(entry, ":", typeName);
        // ORIGINAL-BUG: <0x223abd> without a ":" the entry is still whole, so the type's name is looked up, and added, as
        // the flags' too.
        const cRZString &flagName = entry;
        if (typeName.IsEmpty()) typeName.mString = entry.mString;

        gz::AnyUint32 value(0);
        const GZServiceString typeKey(typeName.ToChar());
        if (!mNodeConstants->GetPropertyValue(&typeKey, &value)) {
            Log(0x506, kProblem, "Found unknown ambience node constant (%s)\n", typeName.ToChar());
            continue;
        }
        *typeId |= value.mValue;
        if (flagName.IsEmpty()) continue;
        const GZServiceString flagKey(flagName.ToChar());
        if (!mNodeConstants->GetPropertyValue(&flagKey, &value)) {
            Log(0x513, kProblem, "Found unknown ambience node sub type constant (%s)\n", flagName.ToChar());
            continue;
        }
        *flags |= value.mValue;
    }
    return true;
}

bool cTSAudioAmbienceSystem::AddTileNodes()
{
    mRoomTileCounts.clear();
    nTSWorld::cIWorldDB &world = *worldsvc::GetWorldDB();
    ForEachTile(world, [&](const WorldTile &tile) {
        const WorldPoint centre = CentreOf(tile);
        if (worldheights::AnyCornerAboveGround(&tile)) {
            Vec3 surface = OnGround(centre);
            surface.z = world.GetTerrain()->GetHeightAt(centre.x, centre.y);
            AddNode(*mScene.Get(), surface, kWater, true);
        }
        const int16_t room = world.GetPartitions()->GetRoomAtPosition(&centre.x, 0, false);
        if (room != 0) AddNode(*mScene.Get(), OnGround(centre), kIndoors, true);
        if (worldheights::IsPointInLotRoadZone(&centre, 1)) {
            Vec3 road = OnGround(centre);
            road.z = 0.0f;
            AddNode(*mScene.Get(), road, kRoad, true);
        }
        ++mRoomTileCounts[static_cast<uint32_t>(room)];
    });
    mLargestRoom = 0.0f;
    for (const auto &[room, tiles] : mRoomTileCounts) {
        if (room != 0) mLargestRoom = std::max(mLargestRoom, static_cast<float>(tiles));
        Log(0x3fb, kDetail, "Room %08x tile count %d\n", room, tiles);
    }
    return true;
}

// ---- the neighbourhood's scene --------------------------------------------------------------------------------------------

bool cTSAudioAmbienceSystem::SetupNeighborhoodPartitions()
{
    Log(0x29f, kDetail, "Creating neighborhood partitions...\n");
    cITSGlobals *const globals = TSGlobals();
    cITSNeighborhood *const neighborhood = globals ? globals->GetNeighborhood() : nullptr;
    if (!neighborhood) {
        Log(0x2a5, kProblem, "Failed to get globals or neighborhood pointers.\n");
        return false;
    }
    const float cellSize = neighborhood->GetTerrainCellSize();
    const Rect rect = GetTerrainRect(*neighborhood);
    float lowest = 0.0f, highest = 0.0f;
    cITSNHoodTerrain &terrain = *globals->GetNeighborhoodTerrain();
    terrain.GetHeightRange(reinterpret_cast<const uint32_t *>(&rect), &lowest, &highest);
    const float water = terrain.GetWaterLevel();
    if (!(lowest < highest && water < highest)) {
        Log(0x2bc, kProblem, "Invalid terrain extents found. NH ambience partitions will not be created.\n");
        return false;
    }
    const BoundBox bounds{{0.0f, 0.0f, water},
                          {static_cast<float>(rect.right) * cellSize, static_cast<float>(rect.bottom) * cellSize, highest}};
    const float size = GetFloat(*mTuning.Get(), "NHPartitionSize", kDefaultNeighborhoodPartitionSize);
    mScene->SetupPartitions(&bounds, size);
    Log(0x2cf, kDetail, "NH partitioned space [%.2f,%.2f,%.2f] - [%.2f,%.2f,%.2f].\n", bounds.min.x, bounds.min.y,
        bounds.min.z, bounds.max.x, bounds.max.y, bounds.max.z);
    Log(0x2d0, kDetail, "NH partition size %.2f.\n", size);
    Log(0x2d1, kDetail, "...Created neighborhood partitions.\n");
    return true;
}

bool cTSAudioAmbienceSystem::AddNeighborhoodNodes()
{
    cITSGlobals *const globals = TSGlobals();
    cITSNeighborhood *const neighborhood = globals ? globals->GetNeighborhood() : nullptr;
    if (!neighborhood) {
        Log(0x324, kProblem, "Failed to get globals or neighborhood pointers.\n");
        return false;
    }
    const cRZAutoRefCount<cITSNHoodOccupantManager> occupantManager(
        static_cast<cITSNHoodOccupantManager *>(globals->GetOccupantManager()));
    if (!occupantManager) {
        Log(0x32b, kProblem, "Failed to get neighborhood occupant manager.\n");
        return false;
    }
    const Rect rect = GetTerrainRect(*neighborhood);
    struct OccupantVector : ServiceRefVector {
        OccupantVector() : ServiceRefVector{} {}
        ~OccupantVector() { ReleaseAndFree(); }
    } occupants;
    if (!occupantManager->FindOccupantsInRect(&rect.left, kFloraOccupant, &occupants)) {
        Log(0x336, kProblem, "Failed to get neighborhood occupants.\n");
        return true;
    }

    cITSNHoodTerrain &terrain = *globals->GetNeighborhoodTerrain();
    const float water = terrain.GetWaterLevel();
    for (uint32_t i = 0; i < occupants.Size(); ++i) {
        auto *const occupant = static_cast<cITSNHoodOccupant *>(occupants.mFirst[i]);
        Vec3 position;
        occupant->GetPosition(&position.x);
        if (!(position.z > water)) continue;
        const uint8_t type = occupant->GetOccupantType();
        if (type == kFloraOccupant) AddNode(*mScene.Get(), position, kTree, true);
        else Log(0x352, kProblem, "Found unknown neighborhood occupant type %08x.\n", type);
    }

    const float cellSize = neighborhood->GetTerrainCellSize();
    const auto centreOf = [cellSize](int32_t cell) { return static_cast<float>(cell) * cellSize + cellSize * 0.5f; };
    for (int32_t x = 0; x < rect.right; ++x) {
        for (int32_t y = 0; y < rect.bottom; ++y) {
            const float height = terrain.GetHeightAt(x, y);
            if (height > water) AddNode(*mScene.Get(), {centreOf(x), centreOf(y), height}, kLand, true);
            if (terrain.GetWaterDepthAt(x, y) > 0.0f) AddNode(*mScene.Get(), {centreOf(x), centreOf(y), water}, kWater, true);
        }
    }

    using LotRef = cRZAutoRefCount<ifaces::cITSLotInfo>;
    for (LotRef lot(static_cast<ifaces::cITSLotInfo *>(neighborhood->RewindLots())); lot;
         lot = static_cast<ifaces::cITSLotInfo *>(neighborhood->NextLot())) {
        if (!lot->GetLotFlag()) continue;
        Rect bounds;
        lot->GetBounds(&bounds.left);
        const Vec3 centre{centreOf((bounds.left + bounds.right) / 2), centreOf((bounds.top + bounds.bottom) / 2),
                          terrain.GetHeightAt(bounds.left, bounds.top)};
        AddNode(*mScene.Get(), centre, kLot, false);
    }
    Log(0x393, kDetail, "Added neighborhood occupants to ambience scene cache.\n");
    return true;
}
