// Raising and lowering floor corners with undo (src/ts/cTSUserToolUndoableFloorElevation.h). Built for size, as the original
// is.
#include "ts/cTSUserToolUndoableFloorElevation.h"

#include "world/FloorElevationRules.h"

#include <new>
#include <tuple>
#include <utility>

using nTSWorld::WorldTile;

namespace {

// What a corner above has to satisfy to come along.
constexpr uint32_t kMoveAlongChecks =
    floorelevation::kTilesInLot | floorelevation::kHeightRange | floorelevation::kFloors | floorelevation::kLevelAbove |
    floorelevation::kLevelBelow | floorelevation::kObjects | floorelevation::kFlatWalls | floorelevation::kDeckFoundations |
    floorelevation::kSteepFences | floorelevation::kAwnings;

cTSUserToolUndoableFloorElevation::Corner CornerOf(const WorldTile &tile) { return {tile.x, tile.y, tile.level}; }

WorldTile OnLevel(const WorldTile &tile, int32_t level) { return {tile.x, tile.y, level}; }

constexpr uint32_t kFloorsChanged = 3; // what the world-changed message says

} // namespace

// 0x6b82e6
cTSUserToolUndoableFloorElevation::cTSUserToolUndoableFloorElevation() : mGroundChanged(false) {}

// 0x6b835b
cTSUserToolUndoableFloorElevation::~cTSUserToolUndoableFloorElevation() = default;

// 0x6b87d1
cIGZUnknown *__cdecl cTSUserToolUndoableFloorElevation::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableFloorElevation);
}

// 0x6b8803
uint32_t __cdecl cTSUserToolUndoableFloorElevation::ClassId() { return kClassId; }

void cTSUserToolUndoableFloorElevation::AnnounceElevations()
{
    if (!mElevations.empty()) PostWorldChangedMessage(kFloorsChanged);
}

// 0x6b87c1
uint32_t cTSUserToolUndoableFloorElevation::DoSelf()
{
    AnnounceElevations();
    return 0;
}

// 0x6b897e
uint32_t cTSUserToolUndoableFloorElevation::UndoSelf()
{
    ReverseAll();
    AnnounceElevations();
    return 0;
}

uint32_t cTSUserToolUndoableFloorElevation::RedoSelf()
{
    ReverseAll();
    AnnounceElevations();
    return 0;
}

// 0x6b8999
uint32_t cTSUserToolUndoableFloorElevation::CommitSelf()
{
    ReverseAll();
    mElevations.clear();
    mWaterHeights.clear();
    return 0;
}

// 0x6b8a5d
void cTSUserToolUndoableFloorElevation::ReverseAll()
{
    for (auto &elevation : mElevations) {
        ReverseElevation(&elevation.second);
        if (elevation.second.mCorner.level == 0) mGroundChanged = true;
    }
    for (auto &height : mWaterHeights) ReverseWater(&height.second);
}

// 0x6b89b5
void cTSUserToolUndoableFloorElevation::ReverseElevation(Change *change)
{
    const WorldTile corner{change->mCorner.x, change->mCorner.y, change->mCorner.level};
    mWorldDB->SetFloorElevation(change->mBefore, &corner);
    std::swap(change->mBefore, change->mAfter);
}

// 0x6b8a02
void cTSUserToolUndoableFloorElevation::ReverseWater(Change *change)
{
    mWorldDB->GetTerrain()->SetHeight(change->mCorner.x, change->mCorner.y, change->mBefore);
    std::swap(change->mBefore, change->mAfter);
}

// 0x6b8385
bool cTSUserToolUndoableFloorElevation::CornerLess::operator()(const Corner &a, const Corner &b) const
{
    return std::tie(a.level, a.x, a.y) < std::tie(b.level, b.x, b.y);
}

// 0x6b8419
void cTSUserToolUndoableFloorElevation::MoveCorner(const WorldTile *corner, float elevation, bool nearStructures,
                                                   int32_t cost)
{
    if (mWorldDB->GetElevation(corner) == elevation) return;
    MoveLevels(corner, elevation, nearStructures, cost);
    const WorldTile ground = OnLevel(*corner, 0);
    SettleWater(&ground);
}

// 0x6b8480
void cTSUserToolUndoableFloorElevation::SetCorner(const WorldTile *corner, float elevation, int32_t cost)
{
    if (mWorldDB->GetElevation(corner) == elevation) return;
    ChangeElevation(corner, elevation, cost);
    PushNeighbours(corner, elevation);
}

// 0x6b84dc
void cTSUserToolUndoableFloorElevation::MoveLevels(const WorldTile *corner, float elevation, bool nearStructures,
                                                   int32_t cost)
{
    if (mWorldDB->GetElevation(corner) == elevation) return;
    const float wallHeight = mWorldDB->GetWallHeight();
    const int32_t maxLevel = mWorldDB->GetMaxLevel();
    const int32_t minLevel = mWorldDB->GetMinLevel();
    const float rise = elevation - mWorldDB->GetElevation(corner);

    // The cellar's floor goes with the ground.
    if (corner->level == 0 && minLevel < 0) {
        const WorldTile cellar = OnLevel(*corner, -1);
        ChangeElevation(&cellar, elevation - wallHeight, 0);
    }

    std::map<int32_t, float> heights; // of the levels above, before anything pushes them
    for (int32_t level = corner->level + 1; level <= maxLevel; ++level) {
        const WorldTile above = OnLevel(*corner, level);
        heights[level] = mWorldDB->GetElevation(&above);
    }
    ChangeElevation(corner, elevation, cost);
    PushNeighbours(corner, elevation);

    const uint32_t checks = nearStructures ? kMoveAlongChecks : kMoveAlongChecks | floorelevation::kStructures;
    for (int32_t level = corner->level + 1; level <= maxLevel; ++level) {
        if (level == 0) break; // the ground does not go with the cellar
        const WorldTile above = OnLevel(*corner, level);
        const float height = rise + heights[level];
        if (!floorelevation::CanSetElevation(&above, height, checks, nullptr)) break;
        ChangeElevation(&above, height, 0);
        PushNeighbours(&above, height);
    }
}

// 0x6b86fa
void cTSUserToolUndoableFloorElevation::ChangeElevation(const WorldTile *corner, float elevation, int32_t cost)
{
    const Corner key = CornerOf(*corner);
    const float before = mWorldDB->GetElevation(corner);
    const auto known = mElevations.find(key);
    if (known != mElevations.end()) {
        known->second.mAfter = elevation;
    } else {
        mElevations[key] = {key, before, elevation};
        SetCost(UnidentifiedFlooredValue() + cost);
    }
    mWorldDB->SetFloorElevation(elevation, corner);
    if (corner->level == 0) mGroundChanged = true;
}

// 0x6b8809
void cTSUserToolUndoableFloorElevation::PushNeighbours(const WorldTile *corner, float elevation)
{
    const float slack = mWorldDB->GetLevelHeight() * 0.25f;
    const float gap = mWorldDB->GetFoundationHeight();
    if (corner->level < mWorldDB->GetMaxLevel()) {
        const WorldTile above = OnLevel(*corner, corner->level + 1);
        const float pushedTo = gap + elevation;
        if (pushedTo - slack >= mWorldDB->GetElevation(&above)) {
            ChangeElevation(&above, pushedTo, 0);
            PushNeighbours(&above, pushedTo);
        }
    }
    if (corner->level > mWorldDB->GetMinLevel()) {
        const WorldTile below = OnLevel(*corner, corner->level - 1);
        const float pushedTo = elevation - gap;
        if (mWorldDB->GetElevation(&below) >= pushedTo + slack) {
            ChangeElevation(&below, pushedTo, 0);
            PushNeighbours(&below, pushedTo);
        }
    }
}

// 0x6b8ac1
void cTSUserToolUndoableFloorElevation::SettleWater(const WorldTile *corner)
{
    if (corner->level != 0) return;
    nTSWorld::cIWorldTerrain *const terrain = mWorldDB->GetTerrain();
    if (!terrain) return;

    nTSWorld::TerrainList<nTSWorld::TerrainPoint> points;
    points.push_back({corner->x, corner->y});
    nTSWorld::TerrainList<nTSWorld::TerrainHeightChange> changes;
    terrain->UpdateWater(points, true, changes);
    for (const nTSWorld::TerrainHeightChange &change : changes) {
        const Corner key{change.x, change.y, 0};
        const auto known = mWaterHeights.find(key);
        if (known != mWaterHeights.end()) {
            known->second.mAfter = change.current;
        } else {
            mWaterHeights[key] = {key, change.previous, change.current};
        }
    }
}

// ---- Adapters ----

cTSUserToolUndoableFloorElevation *__fastcall cTSUserToolUndoableFloorElevationAdapters::Construct(Self *self, void *)
{
    return new (self) cTSUserToolUndoableFloorElevation;
}

void __fastcall cTSUserToolUndoableFloorElevationAdapters::Destruct(Self *self, void *)
{
    self->cTSUserToolUndoableFloorElevation::~cTSUserToolUndoableFloorElevation();
}

uint32_t __fastcall cTSUserToolUndoableFloorElevationAdapters::DoSelf(Self *self, void *)
{
    return self->cTSUserToolUndoableFloorElevation::DoSelf();
}
