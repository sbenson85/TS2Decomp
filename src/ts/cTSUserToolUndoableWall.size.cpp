// Walls, fences and posts built and taken down with undo (src/ts/cTSUserToolUndoableWall.h). Built for size, as the original
// is.
#include "ts/cTSUserToolUndoableWall.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "sg/cPoolManager.h"
#include "ts/ObjectParts.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductPartition.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ts/cTSUserToolUndoableObject.h"
#include "ui/cTSMainToolbar.h"
#include "world/WallPlacementRules.h"
#include "world/WorldCatalog.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileRects.h"
#include "world/WorldWallEdits.h"
#include "world/cPartitionManager.h"

#include <list>
#include <ranges>

using Object = ifaces::cTSObject;
using nTSWorld::cIPartitionManager;
using nTSWorld::cIWorldDB;
using nTSWorld::LayerVertex;
using nTSWorld::WorldName;
using nTSWorld::WorldTile;

namespace {

constexpr uint32_t kFenceId = 0x12d; // the catalogue's entry for every fence (worldcatalog::IsFenceId)

// PostWorldChangedMessage's kinds.
constexpr uint32_t kWallsChanged = 1;
constexpr uint32_t kFencesChanged = 2;

constexpr uint32_t kPlacementTypeAttribute = 0x3b;
constexpr int16_t kSaunaPlacementType = 0x7d; // compared at 0x6bb1aa

cIPartitionManager *Partitions() { return worldsvc::GetWorldDB()->GetPartitions(); }

cITSCatalog *Catalog() { return TSGlobals()->GetCatalog(); }

// What is paid back for something that cost the price.
int32_t ResaleValue(uint32_t price)
{
    return static_cast<int32_t>(static_cast<float>(static_cast<int32_t>(price)) * Catalog()->GetValueScale());
}

PartitionKind KindOf(const cTSUserToolUndoableWall::Wall &wall)
{
    return static_cast<PartitionKind>(worldcatalog::Kind(&wall.mWallId));
}

} // namespace

// 0x6baf7e
cTSUserToolUndoableWall::Wall::Wall(const WallSegment *segment, const uint32_t *wallId, const WorldName *pattern,
                                    const WorldName *otherPattern)
    : mSegment(*segment), mWallId(*wallId), mPattern(*pattern), mOtherPattern(*otherPattern)
{
}

// 0x6baf1e
cTSUserToolUndoableWall::cTSUserToolUndoableWall() : mMode(kModeNone), mRefundsFullPrice(false) {}

// 0x6bafab
cTSUserToolUndoableWall::~cTSUserToolUndoableWall() noexcept = default;

// 0x6bb219
cIGZUnknown *__cdecl cTSUserToolUndoableWall::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableWall);
}

// 0x6baff2
uint32_t cTSUserToolUndoableWall::DoSelf()
{
    AnnounceChanges();
    return 0;
}

// 0x6bb2a4
uint32_t cTSUserToolUndoableWall::UndoSelf()
{
    ReverseChanges();
    AnnounceChanges();
    return 0;
}

// 0x6bb2a4
uint32_t cTSUserToolUndoableWall::RedoSelf()
{
    ReverseChanges();
    AnnounceChanges();
    return 0;
}

// 0x6bb2b7
uint32_t cTSUserToolUndoableWall::CommitSelf()
{
    ReverseChanges();
    mWalls.clear();
    mPosts.clear();
    mMode = kModeNone;
    return 0;
}

// ---- building ----

// 0x6bb57b
bool cTSUserToolUndoableWall::BuildWall(const WallSegment *segment, const uint32_t *wallId)
{
    if (!wallplacement::CanPlaceWall(segment, wallId, nullptr)) return false;
    const cRZAutoRefCount<cITSProductPartition> product(
        static_cast<cITSProductPartition *>(Catalog()->FindWallPartByKey(*wallId)));
    if (!product) return false;

    WorldName pattern{nullptr};
    cRZAutoRefCount<cITSProductWall> wall;
    if (product->QueryInterface(cITSProductWall::kIid, wall.AsPPVoid())) pattern.text = wall->GetDefaultPatternName();
    const int32_t price = static_cast<int32_t>(product->GetPrice());
    worldwalls::AddWallOfKind(wallId, segment, &pattern, &pattern);
    mWalls.push_back(Wall(segment, wallId, &pattern, &pattern));
    SetCost(UnidentifiedFlooredValue() + price);
    mMode = kModeBuild;
    return true;
}

// 0x6bb444
void cTSUserToolUndoableWall::PlacePost(const LayerVertex *vertex, const uint32_t *wallId)
{
    mMode = kModeBuild;
    Partitions()->PlacePost(vertex, *wallId);
    mPosts.push_back({*vertex, *wallId, kPostSet});
}

// 0x6bb519
void cTSUserToolUndoableWall::SetPost(const LayerVertex *vertex, const uint32_t *wallId)
{
    Partitions()->SetPost(vertex, *wallId);
    mPosts.push_back({*vertex, *wallId, kPostSet});
}

// ---- taking down ----

// 0x6bb975
bool cTSUserToolUndoableWall::RemoveWall(const WallSegment *segment, ObjectPlacement::SnapState *report)
{
    if (!wallplacement::CanRemoveWall(segment, report)) return false;
    cIPartitionManager *const partitions = Partitions();
    const WallSegment wall = partitions->WallSegmentOf(segment);
    const WallSegment otherSide{wall.to, wall.from};
    const uint32_t wallId = partitions->GetWallId(&wall);
    const WorldName pattern = partitions->GetWallRecord(&wall);
    const WorldName otherPattern = partitions->GetWallRecord(&otherSide);
    if (wallId == 0) return false;
    auto *const product = static_cast<cITSProductPartition *>(Catalog()->FindWallPartByKey(wallId));
    if (!product || product->GetKind() == PartitionKind::FenceArch) return false;

    RemoveObjectsOnWall(&wall);
    RemoveObjectsOnWall(&otherSide);
    if (worldcatalog::IsKind1Or3(&wallId)) {
        RemoveObjectOnPost(&segment->from);
        RemoveObjectOnPost(&segment->to);
    }
    worldwalls::RemoveWall(&wall);
    const uint32_t price = product->GetPrice();
    RecordRemoval(&wall, &wallId, &pattern, &otherPattern,
                  mRefundsFullPrice ? static_cast<int32_t>(price) : ResaleValue(price));
    return true;
}

// 0x6bb870
bool cTSUserToolUndoableWall::RemoveFence(const WallSegment *segment)
{
    cIPartitionManager *const partitions = Partitions();
    if (!partitions->HasFenceSegment(segment)) return false;
    const WallSegment fence = partitions->FenceSegment(segment);
    const WallSegment otherSide{fence.to, fence.from};
    const WorldName pattern = partitions->GetFenceRecord(&fence);
    const WorldName otherPattern = partitions->GetFenceRecord(&otherSide);
    auto *const product = static_cast<cITSProductPartition *>(Catalog()->FindWallPartByKey(kFenceId));
    if (!product) return false;

    worldwalls::RemoveFence(&fence);
    RecordRemoval(&fence, &kFenceId, &pattern, &otherPattern, ResaleValue(product->GetPrice()));
    return true;
}

// 0x6bb6c7
bool cTSUserToolUndoableWall::RemoveFenceArch(const WallSegment *segment)
{
    if (!wallplacement::CanRemoveFenceArch(segment, nullptr)) return false;
    // The partition manager's "unnamed" walls are the fence arches.
    cIPartitionManager *const partitions = Partitions();
    const WallSegment arch = partitions->UnnamedSegment(segment);
    const uint32_t archId = partitions->UnnamedWallId(&arch);
    if (archId == 0) return false;
    auto *const product = static_cast<cITSProductFenceArch *>(Catalog()->FindFenceArchByKey(archId, true));
    if (!product) return false;

    worldwalls::RemoveUnnamedWall(&arch);
    const WorldName noPattern{nullptr};
    RecordRemoval(&arch, &archId, &noPattern, &noPattern, ResaleValue(product->GetPrice()));
    return true;
}

// 0x6bb4b4
void cTSUserToolUndoableWall::PlacePostBetweenWalls(const LayerVertex *vertex, const uint32_t *wallId)
{
    Partitions()->PlacePost(vertex, *wallId);
    mPosts.push_back({*vertex, *wallId, kPostPlacedBetweenWalls});
}

// 0x6bb822
void cTSUserToolUndoableWall::RemovePost(const LayerVertex *vertex, const uint32_t *wallId)
{
    worldwalls::RemovePostAt(vertex);
    mPosts.push_back({*vertex, *wallId, kPostRemoved});
}

// 0x6bbb09
void cTSUserToolUndoableWall::UpdatePost(const LayerVertex *vertex)
{
    Partitions()->UpdatePost(vertex);
    mPosts.push_back({*vertex, 0, kPostUpdated});
}

// ---- the steps of those ----

// 0x6bb251
void cTSUserToolUndoableWall::RecordRemoval(const WallSegment *segment, const uint32_t *wallId, const WorldName *pattern,
                                            const WorldName *otherPattern, int32_t refund)
{
    mWalls.push_back(Wall(segment, wallId, pattern, otherPattern));
    SetCost(UnidentifiedFlooredValue() - refund);
    mMode = kModeRemove;
}

// 0x6bb108
void cTSUserToolUndoableWall::RemoveObjectsOnWall(const WallSegment *segment)
{
    worldmath::TileQuadrant side;
    worldrect::SegmentToQuadrants(&side, &segment->from.x);
    const WorldTile tile{side.x, side.y, side.level, static_cast<int8_t>(side.quadrant)};
    cIWorldDB *const world = worldsvc::GetWorldDB();
    if (!world->IsInside(&tile)) return;

    // Listed first: selling one takes it from the tile's list.
    std::list<Object *> objects;
    const int32_t count = world->CountObjects(&tile);
    for (int32_t index = 0; index < count; ++index) {
        auto *const object = static_cast<Object *>(worldobjects::TileObject(index, &tile, 1));
        if (!object || !object->OwnsWallSegment(const_cast<WallSegment *>(segment))) continue;
        const auto placementType = static_cast<int16_t>(object->GetAttribute(kPlacementTypeAttribute));
        if (placementType == kSaunaPlacementType && object->IsBeingPlaced()) continue;
        objects.push_back(object);
    }
    for (Object *const object : objects) RemoveObject(object);
}

// 0x6baffa
void cTSUserToolUndoableWall::RemoveObjectOnPost(const LayerVertex *vertex)
{
    auto *const object = static_cast<Object *>(worldobjects::ObjectAtVertex(vertex));
    if (object && Partitions()->WallsAtVertex(vertex, nullptr) <= 1) RemoveObject(object);
}

// 0x6bb03f
void cTSUserToolUndoableWall::RemoveObject(Object *object)
{
    cRZAutoRefCount<cTSUserToolUndoableObject> record;
    cITSUserToolUndoable *created = nullptr;
    static_cast<cITSMainToolbar *>(GetCachedSingletonB())
        ->GetUndoManager()
        ->CreateUndoable(cTSUserToolUndoableObject::kClassId, &created);
    *record.AsPPVoid() = static_cast<cTSUserToolUndoableObject *>(created);

    objectparts::PartRef part;
    if (object->QueryInterface(objectparts::kTrackerIid, part.AsPPVoid())) {
        if (ifaces::ObjectTrackerHost *const lead = part->GetLeadHost()) object = lead->GetMainObject();
    }
    if (record->PickUpObject(object) && record->DeleteObject()) {
        UserToolBuyBuildHelpers::AddPreChild(this, record.Get());
    } else {
        record->Shutdown();
    }
}

// 0x6bb2dd
void cTSUserToolUndoableWall::ReverseChanges()
{
    cIPartitionManager *const partitions = Partitions();
    // Each kind is taken down as worldwalls::AddWallOfKind puts it up.
    for (const Wall &wall : mWalls | std::views::reverse) {
        if (mMode != kModeBuild) {
            worldwalls::AddWallOfKind(&wall.mWallId, &wall.mSegment, &wall.mPattern, &wall.mOtherPattern);
        } else if (worldcatalog::IsKind2(&wall.mWallId)) {
            worldwalls::RemoveUnnamedWall(&wall.mSegment);
        } else if (KindOf(wall) == PartitionKind::InvisibleWall) {
            worldwalls::RemoveBareSegment(&wall.mSegment);
        } else if (KindOf(wall) == PartitionKind::StageWall) {
            worldwalls::RemoveFence(&wall.mSegment);
        } else {
            worldwalls::RemoveWall(&wall.mSegment);
        }
    }

    for (const Post &post : mPosts) {
        if (mMode == kModeNone) break;
        const bool isBuilt = mMode == kModeBuild;
        switch (post.mChange) {
        case kPostSet:
        case kPostRemoved:
            if (isBuilt) worldwalls::RemovePostAt(&post.mVertex);
            else partitions->SetPost(&post.mVertex, post.mWallId);
            break;
        case kPostPlacedBetweenWalls:
            if (isBuilt) partitions->SetPost(&post.mVertex, post.mWallId);
            else worldwalls::RemovePostAt(&post.mVertex);
            break;
        case kPostUpdated: partitions->UpdatePost(&post.mVertex); break;
        }
    }

    mMode = mMode == kModeBuild ? kModeRemove : kModeBuild;
}

// 0x6bbb66
void cTSUserToolUndoableWall::AnnounceChanges()
{
    bool hasPoolWall = false;
    bool onlyFences = true;
    for (const Wall &wall : mWalls) {
        hasPoolWall = hasPoolWall || worldcatalog::IsUnidentifiedWallId(&wall.mWallId);
        const bool isFence = worldcatalog::IsKind1Or3(&wall.mWallId) || worldcatalog::IsKind2(&wall.mWallId);
        if (!isFence || worldcatalog::IsKind3(&wall.mWallId)) {
            onlyFences = false;
            break;
        }
    }
    mWorldDB->GetPartitions()->BroadcastRoomChanges();
    if (onlyFences) {
        PostWorldChangedMessage(kFencesChanged);
        return;
    }
    PostWorldChangedMessage(kWallsChanged);
    if (hasPoolWall) {
        auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
        static_cast<nTSSG::cIPoolManager *>(scene->GetPoolManager())->MarkDirty();
    }
}
