#include "world/WorldWallEdits.h"

#include "world/WorldCatalog.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"

namespace worldwalls {
namespace {

nTSWorld::cIPartitionManager *Partitions()
{
    return static_cast<nTSWorld::cIPartitionManager *>(worldsvc::CachedWorldDB()->GetPartitions());
}

} // namespace

void __cdecl RemoveWall(const WallSegment *segment)
{
    if (auto *const partitions = Partitions()) partitions->RemoveWall(segment);
}

void __cdecl RemoveUnnamedWall(const WallSegment *segment)
{
    if (auto *const partitions = Partitions()) partitions->RemoveUnnamedWall(segment);
}

void __cdecl RemoveBareSegment(const WallSegment *segment)
{
    if (auto *const partitions = Partitions()) partitions->RemoveBareSegment(segment);
}

void __cdecl RemoveFence(const WallSegment *segment)
{
    if (auto *const partitions = Partitions()) partitions->RemoveFence(segment);
}

void __cdecl RemovePostAt(const nTSWorld::LayerVertex *vertex)
{
    auto *const partitions = Partitions(); // ORIGINAL-BUG: not checked for null
    if (!partitions->HasPost(vertex)) return;
    const uint32_t id = partitions->GetPostId(vertex);
    if (!worldcatalog::Exists(&id)) {
        partitions->RemovePost(vertex);
    } else if (worldcatalog::IsKind1Or3(&id) || worldcatalog::IsKind2(&id)) {
        partitions->RemovePostAs(vertex, id);
    }
}

void __cdecl AddWallOfKind(const uint32_t *id, const WallSegment *segment, const nTSWorld::WorldName *nameA,
                           const nTSWorld::WorldName *nameB)
{
    auto *const partitions = Partitions();
    if (partitions == nullptr) return;
    // The kind is asked again for the second test.
    if (worldcatalog::Kind(id) == 4)
        partitions->AddBareSegment(*id, segment);
    else if (worldcatalog::Kind(id) == 5)
        partitions->AddFence(*id, nameA, nameB, segment);
    else if (worldcatalog::IsKind2(id))
        partitions->AddUnnamedWall(*id, segment);
    else
        partitions->AddWall(*id, nameA, nameB, segment);
}

bool __cdecl NeedsPost(const nTSWorld::LayerVertex *vertex, uint32_t *postId)
{
    auto *const partitions = Partitions();
    if (partitions == nullptr) return false;
    uint32_t products = 0; // how many different ones the walls are of
    const uint32_t walls = partitions->WallsAtVertex(vertex, &products);
    const bool needed = walls == 1 || walls > 2 || products > 1 || (walls == 2 && !partitions->IsStraightPost(vertex)) ||
                        partitions->UnnamedEdgeCount(vertex) != 0 || (partitions->HasPost(vertex) && products > 0);
    if (needed && postId) *postId = partitions->BestPostFor(vertex);
    return needed;
}

} // namespace worldwalls
