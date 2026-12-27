// Digging for water with undo (src/ts/cTSUserToolUndoableWater.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableWater.h"

#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/SgSystemService.h"
#include "sg/cFloorManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTerrain.h"
#include "ts/TerrainToolMath.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimulator.h"
#include "world/FloorElevationRules.h"
#include "world/SnapState.h"

#include <utility>

using nTSWorld::TerrainHeightChange;
using nTSWorld::TerrainList;
using nTSWorld::WorldTile;

namespace {

constexpr uint32_t kFloorsChanged = 3; // what the world-changed message says
constexpr float kCostPerCorner = 0.1f;

// What a ground corner has to satisfy to be moved: as for sculpting, and the walls at it must bear to stand in water.
constexpr uint32_t kDigChecks =
    floorelevation::kTilesInLot | floorelevation::kHeightRange | floorelevation::kFloors | floorelevation::kLevelAbove |
    floorelevation::kLevelBelow | floorelevation::kStructuresNearby | floorelevation::kObjects |
    floorelevation::kFlatWalls | floorelevation::kDeckFoundations | floorelevation::kSubmersibleWalls |
    floorelevation::kSteepFences | floorelevation::kAwnings;
static_assert(kDigChecks == 0x2ff7);

} // namespace

// 0x6ba35f
cTSUserToolUndoableWater::cTSUserToolUndoableWater() : mCornersCharged(0.0f), mCost(0)
{
    mWorld = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    mLotCorners.x0 = mWorld->GetMinX();
    mLotCorners.y0 = mWorld->GetMinY();
    mLotCorners.x1 = mWorld->GetMaxX() + 1;
    mLotCorners.y1 = mWorld->GetMaxY() + 1;
    mTerrain = mWorld->GetTerrain();
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    mSceneTerrain = static_cast<nTSSG::cITerrain *>(scene->GetTerrain());
    mFloorManager = static_cast<nTSSG::cIFloorManager *>(scene->GetFloorManager());
    mSimulator = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator());
}

// 0x6ba4f7
cTSUserToolUndoableWater::~cTSUserToolUndoableWater() noexcept = default;

// 0x6ba822
cIGZUnknown *__cdecl cTSUserToolUndoableWater::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableWater);
}

// 0x6ba857
uint32_t __cdecl cTSUserToolUndoableWater::ClassId() { return kClassId; }

// 0x6baa2e
uint32_t cTSUserToolUndoableWater::UndoSelf()
{
    ReverseAll();
    AdjustFunds(-mCost);
    return 0;
}

// 0x6ba958
uint32_t cTSUserToolUndoableWater::RedoSelf()
{
    ReverseAll();
    AdjustFunds(mCost);
    return 0;
}

// 0x6ba971
uint32_t cTSUserToolUndoableWater::CommitSelf()
{
    ReverseAll();
    mVertices.clear();
    mVertexIndices.clear();
    mCost = 0;
    return 0;
}

// 0x6ba73c
bool cTSUserToolUndoableWater::SetHeight(int32_t x, int32_t y, float height, bool *ok,
                                         ObjectPlacement::SnapState *errors)
{
    const WorldTile corner{x, y, 0};
    *ok = true;
    if (!floorelevation::CanSetElevation(&corner, height, kDigChecks, errors)) return false;
    *ok = Charge();
    if (!*ok) return false;
    Vertex *const vertex = VertexAt(x, y, true);
    vertex->mHeightAfter = height;
    MoveLevels(&corner, height, false, 0);
    if (!(vertex->mFlags & Vertex::kPending)) {
        vertex->mFlags |= Vertex::kPending;
        mMoved.push_back({x, y});
    }
    return true;
}

// 0x6ba62c
void cTSUserToolUndoableWater::UpdateWater()
{
    if (mMoved.empty()) return;
    TerrainList<TerrainHeightChange> changes;
    mTerrain->UpdateWater(mMoved, false, changes);
    for (const TerrainHeightChange &change : changes) {
        Vertex *vertex = VertexAt(change.x, change.y, false);
        if (!vertex) {
            vertex = VertexAt(change.x, change.y, true);
            vertex->mWaterBefore = change.previous; // the terrain has the new one already
        }
        vertex->mWaterAfter = change.current;
    }
    mMoved.clear();
    ClearFlags(Vertex::kPending);
}

// 0x6ba85d (the map's own steps are the library's 0x5cdac9 and 0x6ba268)
cTSUserToolUndoableWater::Vertex *cTSUserToolUndoableWater::VertexAt(int32_t x, int32_t y, bool create)
{
    const uint32_t key = VertexKey(x, y);
    const auto known = mVertexIndices.find(key);
    if (known != mVertexIndices.end()) return &mVertices[known->second];
    if (!create) return nullptr;
    const auto index = static_cast<int32_t>(mVertices.size());
    mVertexIndices[key] = index;
    const float height = mWorld->GetGroundElevation(x, y);
    const float water = mTerrain->GetHeight(x, y);
    mVertices.push_back(Vertex{{x, y, 0}, height, water, height, water, 0});
    return &mVertices[index];
}

// 0x6baa4a
bool cTSUserToolUndoableWater::Charge()
{
    mCornersCharged += 1.0f;
    const float costPerCorner = UnidentifiedFlag() ? 0.0f : kCostPerCorner;
    const int32_t cost = terraintools::RoundUp(costPerCorner * mCornersCharged);
    if (cost == mCost) return true;
    const int32_t more = cost - mCost;
    if (!CanAfford(more)) {
        mCornersCharged -= 1.0f;
        return false;
    }
    AdjustFunds(more);
    mCost = cost;
    return true;
}

// 0x6ba714
bool cTSUserToolUndoableWater::CanAfford(int32_t cost)
{
    return mSimulator && (cost <= 0 || cost <= mSimulator->GetFamilyFunds());
}

// 0x6ba807
void cTSUserToolUndoableWater::ClearFlags(uint8_t flags)
{
    for (Vertex &vertex : mVertices) vertex.mFlags &= static_cast<uint8_t>(~flags);
}

// 0x6ba997
void cTSUserToolUndoableWater::ReverseAll()
{
    for (Vertex &vertex : mVertices) {
        if (vertex.mHeightBefore != vertex.mHeightAfter) {
            const WorldTile corner{vertex.mCorner.x, vertex.mCorner.y, 0};
            MoveLevels(&corner, vertex.mHeightBefore, false, 0);
            std::swap(vertex.mHeightBefore, vertex.mHeightAfter);
        }
        if (vertex.mWaterBefore != vertex.mWaterAfter) {
            mTerrain->SetHeight(vertex.mCorner.x, vertex.mCorner.y, vertex.mWaterBefore);
            std::swap(vertex.mWaterBefore, vertex.mWaterAfter);
        }
    }
    if (!mVertices.empty()) PostWorldChangedMessage(kFloorsChanged);
}
