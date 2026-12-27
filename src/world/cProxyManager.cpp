#include "world/cProxyManager.h"

#include <map>
#include <new>
#include <set>
#include <vector>

#include "game/game.h"
#include "ifaces/cIWorldRoof.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSPersistSystem.h"
#include "world/WorldIterators.h"
#include "world/WorldWallEdits.h"
#include "world/cPartitionManager.h"
#include "world/cStringMap.h" // PatternNameLess

namespace nTSWorld {
namespace {

cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

template <class Map> cIGZSerializable *Serializable(const WorldRef<Map> &map) { return map.Get(); }

constexpr uint32_t kWallPatterns = 0, kFloorPatterns = 1; // cITSCatalog::FindPattern's types

cITSCatalog *Catalog() { return TSGlobals()->GetCatalog(); }

cIPartitionManager *PartitionsOf(cIWorldDB *world) { return static_cast<cIPartitionManager *>(world->GetPartitions()); }

ifaces::cIWorldRoof *RoofsOf(cIWorldDB *world) { return As<ifaces::cIWorldRoof>(world->GetRoofs()); }

cIPatternProduct *Pattern(cITSCatalog *catalog, uint32_t type, const char *name, bool orDefault)
{
    return static_cast<cIPatternProduct *>(catalog->FindPattern(type, name, orDefault));
}

cIRoofPatternProduct *RoofPattern(cITSCatalog *catalog, uint32_t key, bool orDefault)
{
    return static_cast<cIRoofPatternProduct *>(catalog->FindRoofPattern(key, orDefault));
}

cIWallPartProduct *WallPart(cITSCatalog *catalog, uint32_t key)
{
    return static_cast<cIWallPartProduct *>(catalog->FindWallPartByKey(key));
}

void RememberStandIns(cITSCatalog *catalog, uint32_t type, const PatternNameSet &names, cStringPairMap::Tree &standIns)
{
    for (const char *const name : names) {
        cIPatternProduct *const pattern = Pattern(catalog, type, name, true);
        if (pattern && pattern->HasOwnDefault()) standIns[cRZString(name)] = pattern->GetDefaultKey();
    }
}

using Replacements = std::map<const char *, WorldName, PatternNameLess>;

// The saved names the catalog lacks (or only has a placeholder for), each with its stand-in's name.
Replacements MissingPatterns(cITSCatalog *catalog, uint32_t type, const cStringPairMap::Tree &standIns)
{
    Replacements replacements;
    for (const auto &[saved, standIn] : standIns) {
        const char *const name = saved.ToChar();
        cIPatternProduct *const pattern = Pattern(catalog, type, name, false);
        if (pattern && !pattern->IsSubstitute()) continue;
        cIPatternProduct *const other = Pattern(catalog, type, standIn.ToChar(), true);
        replacements[name] = {other ? other->PatternName() : nullptr};
    }
    return replacements;
}

} // namespace

bool cProxyManager::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid != kInterfaceId) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cIWorldProxies *>(this);
    AddRef();
    return true;
}

bool cProxyManager::Init()
{
    // A map there is no memory for is left empty.
    for (auto &map : mNameMaps) map.Assign(new (std::nothrow) cStringPairMap);
    for (auto &map : mGuidMaps) map.Assign(new (std::nothrow) cGuidMap);
    return true;
}

bool cProxyManager::Shutdown()
{
    for (auto &map : mNameMaps) map.Clear();
    for (auto &map : mGuidMaps) map.Clear();
    return true;
}

uint16_t cProxyManager::NameMapInstance(int32_t index)
{
    if (index == 0) return 0;
    return index == 1 ? 1 : 0xffff;
}

uint16_t cProxyManager::GuidMapInstance(int32_t index)
{
    if (index == 0) return 2;
    return index == 1 ? 3 : 0xffff;
}

bool cProxyManager::Write(void *writer)
{
    cITSPersistSystem *const persist = PersistSystem();
    for (int32_t i = 0; i < kMapsPerKind; ++i) {
        if (!mNameMaps[i].Get()->mMap.empty())
            persist->WriteResourceToFileRef(Serializable(mNameMaps[i]), writer, NameMapInstance(i));
    }
    for (int32_t i = 0; i < kMapsPerKind; ++i) {
        if (!mGuidMaps[i].Get()->mMap.empty())
            persist->WriteResourceToFileRef(Serializable(mGuidMaps[i]), writer, GuidMapInstance(i));
    }
    return true;
}

bool cProxyManager::Read(void *segment)
{
    cITSPersistSystem *const persist = PersistSystem();
    for (int32_t i = 0; i < kMapsPerKind; ++i)
        persist->ReadResourceFromSegment(Serializable(mNameMaps[i]), segment, NameMapInstance(i), 0);
    for (int32_t i = 0; i < kMapsPerKind; ++i)
        persist->ReadResourceFromSegment(Serializable(mGuidMaps[i]), segment, GuidMapInstance(i), 0);
    return true;
}

cIWorldProxies *__cdecl cProxyManager::Create() { return new (std::nothrow) cProxyManager; }

uint32_t __cdecl cProxyManager::ClassId() { return kClassId; }

void cProxyManager::CollectFrom(cIWorldDB *world)
{
    if (world == nullptr) return;
    CollectFloorPatterns(world);
    CollectWallPatterns(world);
    CollectWallParts(world);
    CollectRoofPattern(world);
}

bool cProxyManager::ApplyTo(cIWorldDB *world)
{
    if (world == nullptr) return false;
    bool changed = false;
    if (!mNameMaps[1].Get()->mMap.empty()) changed |= ApplyWallPatterns(world);
    if (!mNameMaps[0].Get()->mMap.empty()) changed |= ApplyFloorPatterns(world);
    if (!mGuidMaps[0].Get()->mMap.empty()) changed |= ApplyWallParts(world);
    if (!mGuidMaps[1].Get()->mMap.empty()) changed |= ApplyRoofPattern(world);
    return changed;
}

void cProxyManager::CollectFloorPatterns(cIWorldDB *world)
{
    cITSCatalog *const catalog = Catalog();
    PatternNameSet names;
    world->GetPatternNames(&names);
    RememberStandIns(catalog, kFloorPatterns, names, mNameMaps[0].Get()->mMap);
}

void cProxyManager::CollectWallPatterns(cIWorldDB *world)
{
    cIPartitionManager *const partitions = PartitionsOf(world);
    cITSCatalog *const catalog = Catalog();
    PatternNameSet names;
    partitions->WallPatternNames(&names);
    RememberStandIns(catalog, kWallPatterns, names, mNameMaps[1].Get()->mMap);
}

void cProxyManager::CollectWallParts(cIWorldDB *world)
{
    cIPartitionManager *const partitions = PartitionsOf(world);
    cITSCatalog *const catalog = Catalog();
    std::set<uint32_t> ids;
    const int32_t walls = partitions->SegmentCount();
    for (int32_t i = 0; i < walls; ++i) {
        const WallSegment segment = partitions->GetSegment(i);
        ids.insert(partitions->GetWallId(&segment));
    }
    const int32_t unnamed = partitions->UnnamedWallCount();
    for (int32_t i = 0; i < unnamed; ++i) {
        const WallSegment segment = partitions->GetUnnamedWall(i);
        ids.insert(partitions->UnnamedWallId(&segment));
    }
    for (const uint32_t id : ids) {
        cIWallPartProduct *const part = WallPart(catalog, id);
        if (!part || !part->HasOwnDefault()) continue;
        auto *const standIn = static_cast<cIWallPartEntry *>(catalog->FindWallPart(part->GetDefaultKey()));
        if (standIn) mGuidMaps[0].Get()->mMap[id] = standIn->PartKey();
    }
}

void cProxyManager::CollectRoofPattern(cIWorldDB *world)
{
    cITSCatalog *const catalog = Catalog();
    const uint32_t key = RoofsOf(world)->GetRoofPattern();
    cIRoofPatternProduct *const pattern = RoofPattern(catalog, key, true);
    if (pattern && pattern->HasOwnDefault()) mGuidMaps[1].Get()->mMap[key] = pattern->GetDefaultKey();
}

bool cProxyManager::ApplyWallPatterns(cIWorldDB *world)
{
    cITSCatalog *const catalog = Catalog();
    const Replacements replacements = MissingPatterns(catalog, kWallPatterns, mNameMaps[1].Get()->mMap);
    if (replacements.empty()) return false;

    cIPartitionManager *const partitions = PartitionsOf(world);
    const int32_t walls = partitions->SegmentCount();
    for (int32_t i = 0; i < walls; ++i) {
        // A wall's pattern is stored per side: the segment, then the segment reversed.
        const WallSegment segment = partitions->GetSegment(i);
        const WallSegment sides[2] = {segment, {segment.to, segment.from}};
        for (const WallSegment &side : sides) {
            const WorldName name = partitions->GetWallRecord(&side);
            if (!name.text) continue;
            const auto found = replacements.find(name.text);
            if (found != replacements.end()) partitions->SetWallPattern(&found->second, &side);
        }
    }
    return true;
}

bool cProxyManager::ApplyFloorPatterns(cIWorldDB *world)
{
    cITSCatalog *const catalog = Catalog();
    const Replacements replacements = MissingPatterns(catalog, kFloorPatterns, mNameMaps[0].Get()->mMap);
    if (replacements.empty()) return false;

    worlditer::TileBoxIterator tiles;
    for (tiles.ConstructAllQuadrants(world); !tiles.Done(); tiles.NextQuadrant()) {
        worlditer::TileCoordQuadrant at;
        tiles.GetQuadrant(&at);
        // WorldTile::segments carries the iterator's quadrant (TileCoordQuadrant) here.
        const WorldTile tile{at.x, at.y, at.level, static_cast<int8_t>(at.quadrant)};
        const WorldName name = world->GetFloorPatternName(&tile);
        const auto found = replacements.find(name.text);
        if (found != replacements.end()) world->SetFloorPattern(&found->second, &tile);
    }
    return true;
}

bool cProxyManager::ApplyWallParts(cIWorldDB *world)
{
    cITSCatalog *const catalog = Catalog();
    std::map<uint32_t, uint32_t> replacements; // missing part -> stand-in
    std::map<uint32_t, WorldName> patterns;    // stand-in -> the pattern its walls get
    for (const auto &[missing, standIn] : mGuidMaps[0].Get()->mMap) {
        if (WallPart(catalog, missing)) continue;
        cIWallPartProduct *const part = WallPart(catalog, standIn);
        if (!part) continue;
        replacements[missing] = standIn;
        WorldName pattern{};
        void *face = nullptr;
        const bool has = part->QueryInterface(cIWallPatternDefault::kInterfaceId, &face);
        auto *const answer = static_cast<cIWallPatternDefault *>(face);
        if (has) pattern.text = answer->DefaultPatternName();
        patterns[standIn] = pattern;
        if (answer) answer->Release();
    }
    if (replacements.empty()) return false;

    struct Replaced {
        WallSegment segment;
        uint32_t id;
    };
    cIPartitionManager *const partitions = PartitionsOf(world);
    std::vector<Replaced> walls;
    // The walls are listed first: replacing them changes the manager's lists.
    const auto replaceAll = [&](void(__cdecl *remove)(const WallSegment *)) {
        for (const Replaced &wall : walls) {
            const Replaced copy = wall;
            remove(&copy.segment);
            const WorldName pattern = patterns[copy.id];
            worldwalls::AddWallOfKind(&copy.id, &copy.segment, &pattern, &pattern);
        }
    };

    const int32_t named = partitions->SegmentCount();
    for (int32_t i = 0; i < named; ++i) {
        const WallSegment segment = partitions->GetSegment(i);
        const auto found = replacements.find(partitions->GetWallId(&segment));
        if (found != replacements.end()) walls.push_back({segment, found->second});
    }
    replaceAll(&worldwalls::RemoveWall);

    walls.clear();
    const int32_t unnamed = partitions->UnnamedWallCount();
    for (int32_t i = 0; i < unnamed; ++i) {
        const WallSegment segment = partitions->GetUnnamedWall(i);
        const auto found = replacements.find(partitions->UnnamedWallId(&segment));
        if (found != replacements.end()) walls.push_back({segment, found->second});
    }
    replaceAll(&worldwalls::RemoveUnnamedWall);
    return true;
}

bool cProxyManager::ApplyRoofPattern(cIWorldDB *world)
{
    ifaces::cIWorldRoof *const roofs = RoofsOf(world);
    const uint32_t key = roofs->GetRoofPattern();
    cITSCatalog *const catalog = Catalog();
    if (RoofPattern(catalog, key, false)) return false;
    const cGuidMap::Tree &standIns = mGuidMaps[1].Get()->mMap;
    const auto found = standIns.find(key);
    cIRoofPatternProduct *const pattern = found != standIns.end()
        ? RoofPattern(catalog, found->second, true)
        : static_cast<cIRoofPatternProduct *>(catalog->GetDefaultRoofPattern());
    if (!pattern) return false;
    roofs->SetRoofPattern(pattern->GetKey());
    return true;
}

} // namespace nTSWorld
