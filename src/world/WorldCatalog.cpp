// The catalog accessors of nTSWorld's helper module (lane RY): src/world/WorldCatalog.h. Built for speed (/O2).
#include "world/WorldCatalog.h"

#include "game/vtable.h"
#include "ts/cITSProductPartition.h"
#include "ts/cTSCatalog.h"
#include "world/cPartitionManager.h"
#include "rz/Singleton_20ddfb.h"
#include "world/WorldService.h"
#include "ifaces/cITSGlobals.h"

namespace worldcatalog {

namespace {

constexpr uint32_t kDefaultWallId = 0x2d0ea907; // 0x7ef470's stand-in for an id without an entry

// The fence face of a half wall as the catalogue hands one out: a virtual base, found through the object's virtual base
// table (its pointer at +4; entry 6 is the face's displacement from that pointer). The receiver's class (a catalog
// product with virtual bases) is not typed yet, so the offset is read by hand until cTSCatalogProduct has a base to cast to.
cIFenceFace *HalfWallFence(void *halfWall)
{
    auto *const vbptr = static_cast<const int32_t **>(halfWall) + 1;
    return As<cIFenceFace>(reinterpret_cast<uint8_t *>(vbptr) + (*vbptr)[6]);
}

cITSCatalog *Catalog() { return As<cITSCatalog>(TSGlobals()->GetCatalog()); }

// The entry for an id, by the interface of the products.
cITSProductPartition *Partition(const uint32_t *id)
{
    return static_cast<cITSProductPartition *>(Catalog()->FindWallPartByKey(*id));
}

cIFenceFace *FenceByKey(cITSCatalog *catalog, uint32_t id)
{
    return static_cast<cIFenceFace *>(catalog->FindFenceByKey(id, false));
}

template <uint8_t (cIWallPartEntry::*Query)()> uint8_t QueryOr(const uint32_t *id, uint8_t missing)
{
    cIWallPartEntry *const entry = Entry(id);
    return entry ? (entry->*Query)() : missing;
}

} // namespace

cIWallPartEntry *__cdecl Entry(const uint32_t *id)
{
    return static_cast<cIWallPartEntry *>(Catalog()->FindWallPartByKey(*id));
}

uint8_t __cdecl DividesRoomKind1(const uint32_t *id) { return QueryOr<&cIWallPartEntry::DividesRoomKind1>(id, 1); }
uint8_t __cdecl DividesRoomKind0(const uint32_t *id) { return QueryOr<&cIWallPartEntry::DividesRoomKind0>(id, 1); }
uint8_t __cdecl IsSolidWall(const uint32_t *id) { return QueryOr<&cIWallPartEntry::IsSolid>(id, 1); }
uint8_t __cdecl DividesRoomKind2(const uint32_t *id) { return QueryOr<&cIWallPartEntry::DividesRoomKind2>(id, 1); }

bool __cdecl Exists(const uint32_t *id) { return Entry(id) != nullptr; }

bool __cdecl IsKind1Or3DividingRooms(const uint32_t *id)
{
    cIWallPartEntry *const entry = Entry(id);
    if (!entry || !IsKind1Or3(id)) return false;
    return entry->DividesRoomKind1() != 0;
}

bool __cdecl IsKind1Or3(const uint32_t *id) { return Kind(id) == 1 || Kind(id) == 3; }
bool __cdecl IsKind2(const uint32_t *id) { return Kind(id) == 2; }
bool __cdecl IsKind3(const uint32_t *id) { return Kind(id) == 3; }
bool __cdecl IsUnidentifiedWallId(const uint32_t *id) { return *id == 0x1d; }
bool __cdecl IsFenceId(const uint32_t *id) { return *id == 0x12d; }
bool __cdecl IsKind0Or3(const uint32_t *id) { return Kind(id) == 0 || Kind(id) == 3; }

uint8_t __cdecl UsesRoleGraphs(const uint32_t *id) { return QueryOr<&cIWallPartEntry::UsesRoleGraphs>(id, 0); }
uint8_t __cdecl UnidentifiedQueryD(const uint32_t *id) { return QueryOr<&cIWallPartEntry::UnidentifiedQueryD>(id, 0); }
uint8_t __cdecl UnidentifiedQueryE(const uint32_t *id) { return QueryOr<&cIWallPartEntry::UnidentifiedQueryE>(id, 0); }
uint8_t __cdecl IsSubmersible(const uint32_t *id)
{
    auto *const partition = static_cast<cITSProductPartition *>(Catalog()->FindWallPartByKey(*id));
    return partition ? partition->IsSubmersible() : false;
}
uint8_t __cdecl UnidentifiedQueryB(const uint32_t *id) { return QueryOr<&cIWallPartEntry::UnidentifiedQueryB>(id, 0); }
uint8_t __cdecl UnidentifiedQueryC(const uint32_t *id) { return QueryOr<&cIWallPartEntry::UnidentifiedQueryC>(id, 0); }
uint8_t __cdecl UnidentifiedQueryA(const uint32_t *id) { return QueryOr<&cIWallPartEntry::UnidentifiedQueryA>(id, 0); }

int32_t __cdecl GraphRole(const uint32_t *id)
{
    cIWallPartEntry *const entry = Entry(id);
    return entry ? entry->GraphRole() : 0;
}

bool __cdecl HasGraphRole1(const uint32_t *id) { return GraphRole(id) == 1; }
bool __cdecl HasGraphRole4(const uint32_t *id) { return GraphRole(id) == 4; }
bool __cdecl HasGraphRole2(const uint32_t *id) { return GraphRole(id) == 2; }

int32_t __cdecl Kind(const uint32_t *id)
{
    cIWallPartEntry *const entry = Entry(id);
    return entry ? entry->Kind() : -1;
}

bool __cdecl RequiresSupportUnderneath(const uint32_t *id)
{
    cITSProductPartition *const partition = Partition(id);
    return !partition || partition->RequiresSupportUnderneath();
}

bool __cdecl MayPlaceDiagonally(const uint32_t *id)
{
    cITSProductPartition *const partition = Partition(id);
    return !partition || partition->MayPlaceDiagonally();
}

uint32_t __cdecl KindsExcludedOnEdge(const uint32_t *id)
{
    constexpr auto bit = [](PartitionKind kind) { return 1u << static_cast<uint32_t>(kind); };
    cITSProductPartition *const partition = Partition(id);
    return partition ? partition->GetUnidentifiedBits()
                     : bit(PartitionKind::Wall) | bit(PartitionKind::Fence) | bit(PartitionKind::FenceArch);
}

uint32_t __cdecl KindsExcludedAtEnds(const uint32_t *id)
{
    cITSProductPartition *const partition = Partition(id);
    return partition ? partition->GetUnidentifiedNumber() : 0;
}

bool __cdecl DeckFoundationHasKind(const uint32_t *key, uint32_t kind)
{
    auto *const deck = static_cast<cIDeckFoundationEntry *>(Catalog()->FindDeckFoundationByKey(*key));
    return deck && deck->DeckKind() == kind;
}

bool __cdecl IsDeckFoundation(const uint32_t *key) { return DeckFoundationHasKind(key, 3) || DeckFoundationHasKind(key, 5); }

bool __cdecl IsDeckFoundationKind4(const uint32_t *key) { return DeckFoundationHasKind(key, 4); }

uint8_t __cdecl FenceHasNoSunHeight(const uint32_t *id)
{
    if (!IsKind1Or3(id)) return 0;
    cIFenceFace *const fence = FenceByKey(Catalog(), *id);
    return fence ? fence->HasNoSunHeight() : 0;
}

uint8_t __cdecl FenceDividesRoomKind1(const uint32_t *id)
{
    if (!IsKind1Or3(id)) return 0;
    cIFenceFace *const fence = FenceByKey(Catalog(), *id);
    return fence ? fence->DividesRoomKind1() : 0;
}

float __cdecl FenceRegionHeight(const uint32_t *id)
{
    uint32_t key = Kind(id) == -1 ? kDefaultWallId : *id;
    if (!IsKind1Or3(&key)) return 0.0f;
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(worldsvc::CachedWorldDB()->GetPartitions());
    return partitions->RegionHeight(key);
}

cIFenceFace *FenceFace(uint32_t id)
{
    cITSCatalog *const catalog = Catalog();
    if (cIFenceFace *const fence = FenceByKey(catalog, id)) return fence;
    if (void *const halfWall = catalog->FindHalfWallByKey(id)) {
        if (cIFenceFace *const fence = HalfWallFence(halfWall)) return fence;
    }
    return static_cast<cIFenceFace *>(catalog->GetDefaultFence());
}

cIFenceArchFace *FenceArchFace(uint32_t id)
{
    return static_cast<cIFenceArchFace *>(Catalog()->FindFenceArchByKey(id, true));
}

uint32_t __cdecl FenceResource(const uint32_t *id)
{
    if (!IsKind1Or3(id)) return 0;
    cIFenceFace *const fence = FenceFace(*id);
    if (!fence) return 0;
    // The original checks both the face above and the name pointer here.
    const char *const name = fence->Name();
    const uint32_t resource = fence->Resource();
    return (name && *name && resource) ? resource : 0;
}

bool __cdecl AnyWallUses(const uint32_t *id)
{
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(worldsvc::CachedWorldDB()->GetPartitions());
    if (!partitions) return false;
    const uint32_t count = partitions->SegmentCount();
    for (uint32_t i = 0; i < count; ++i) {
        const worldstructure::WallSegment segment = partitions->GetSegment(i);
        if (partitions->GetWallId(&segment) == *id) return true;
    }
    return false;
}

} // namespace worldcatalog
