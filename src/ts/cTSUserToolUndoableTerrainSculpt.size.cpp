// Sculpting the terrain with undo (src/ts/cTSUserToolUndoableTerrainSculpt.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableTerrainSculpt.h"

#include "game/vtable.h"
#include "ifaces/cIGZMessageServer.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SgSystemService.h"
#include "sg/cFloorManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTerrain.h"
#include "ts/TerrainRects.h"
#include "ts/TerrainToolMath.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimulator.h"
#include "world/FloorElevationRules.h"
#include "world/SnapState.h"
#include "world/WorldMessageData.h"

#include <cmath>
#include <utility>

using nTSWorld::cTerrainRectElevationChange;
using nTSWorld::TerrainHeightChange;
using nTSWorld::TerrainList;
using nTSWorld::TerrainPoint;
using nTSWorld::TerrainRect;
using nTSWorld::WorldTile;

namespace {

constexpr uint32_t kMsgTerrainChanged = 0x4ba817c2;
constexpr uint32_t kFloorsChanged = 3; // what the world-changed message says

// What a ground corner has to satisfy to be moved.
constexpr uint32_t kSculptChecks =
    floorelevation::kTilesInLot | floorelevation::kHeightRange | floorelevation::kFloors | floorelevation::kLevelAbove |
    floorelevation::kLevelBelow | floorelevation::kStructuresNearby | floorelevation::kObjects |
    floorelevation::kFlatWalls | floorelevation::kDeckFoundations | floorelevation::kSteepFences |
    floorelevation::kAwnings;
static_assert(kSculptChecks == 0x2bf7);

} // namespace

// 0x6b8ec7
cTSUserToolUndoableTerrainSculpt::cTSUserToolUndoableTerrainSculpt() : mCostPerUnit(1.0f), mHeightMoved(0.0f), mCost(0)
{
    mWorld = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    mTerrain = mWorld->GetTerrain();
    mInnerCorners.x0 = mWorld->GetMinX() + 1;
    mInnerCorners.y0 = mWorld->GetMinY() + 1;
    mInnerCorners.x1 = mWorld->GetMaxX();
    mInnerCorners.y1 = mWorld->GetMaxY();
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    mSceneTerrain = static_cast<nTSSG::cITerrain *>(scene->GetTerrain());
    mFloorManager = static_cast<nTSSG::cIFloorManager *>(scene->GetFloorManager());
    mSimulator = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator());
}

// 0x6b9035
cTSUserToolUndoableTerrainSculpt::~cTSUserToolUndoableTerrainSculpt() noexcept = default;

// 0x6b934e
cIGZUnknown *__cdecl cTSUserToolUndoableTerrainSculpt::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableTerrainSculpt);
}

// 0x6b9383
uint32_t __cdecl cTSUserToolUndoableTerrainSculpt::ClassId() { return kClassId; }

// 0x6b96d2
uint32_t cTSUserToolUndoableTerrainSculpt::UndoSelf()
{
    ReverseAll();
    AdjustFunds(-mCost);
    return 0;
}

// 0x6b958c
uint32_t cTSUserToolUndoableTerrainSculpt::RedoSelf()
{
    ReverseAll();
    AdjustFunds(mCost);
    return 0;
}

// 0x6b95a5
uint32_t cTSUserToolUndoableTerrainSculpt::CommitSelf()
{
    ReverseAll();
    mVertices.clear();
    mMoved.clear();
    return 0;
}

// 0x6b55bd
void cTSUserToolUndoableTerrainSculpt::SetCostPerUnit(float cost) { mCostPerUnit = cost; }

// 0x6b925d
bool cTSUserToolUndoableTerrainSculpt::SetHeight(int32_t x, int32_t y, float height, bool *ok,
                                                 ObjectPlacement::SnapState *errors)
{
    const WorldTile corner{x, y, 0};
    *ok = true;
    if (!floorelevation::CanSetElevation(&corner, height, kSculptChecks, errors)) return false;
    if (!Charge(height - mWorld->GetGroundElevation(x, y))) {
        *ok = false;
        return false;
    }
    Vertex *const vertex = VertexAt(x, y, true);
    vertex->mHeightAfter = height;
    MoveLevels(&corner, height, false, 0);
    if (!(vertex->mFlags & Vertex::kPending)) {
        vertex->mFlags |= Vertex::kPending;
        mMoved.push_back({x, y});
    }
    return true;
}

// 0x6b9152
void cTSUserToolUndoableTerrainSculpt::UpdateWater()
{
    if (mMoved.empty()) return;
    TerrainList<TerrainHeightChange> changes;
    mTerrain->UpdateWater(mMoved, true, changes);
    for (const TerrainHeightChange &change : changes) {
        // ORIGINAL-BUG: a corner that is new to the record takes the water as it already is for its height before, not
        // change.previous, so Undo leaves the water there (0x6b91b6).
        VertexAt(change.x, change.y, true)->mWaterAfter = change.current;
    }
    for (const TerrainPoint &point : mMoved) {
        if (Vertex *const vertex = VertexAt(point.x, point.y, false)) {
            vertex->mFlags &= static_cast<uint8_t>(~Vertex::kPending);
        }
    }
    mMoved.clear();
}

// 0x6b9468
void cTSUserToolUndoableTerrainSculpt::PostTerrainChanged(const TerrainRect *rect)
{
    TerrainRect inside;
    if (!terraintools::Overlap(&inside, *rect, mInnerCorners)) return;
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    const cRZAutoRefCount<cTerrainRectElevationChange> change(new cTerrainRectElevationChange(inside));
    message->SetType(kMsgTerrainChanged);
    message->SetIGZUnknown(change.Get());
    As<ifaces::cIGZMessageServer>(GetCachedMessageServer())->MessageSend(message.Get());
}

// 0x6b9389 (the map's own steps are the library's 0x5cdac9 and 0x6b8d7d)
cTSUserToolUndoableTerrainSculpt::Vertex *cTSUserToolUndoableTerrainSculpt::VertexAt(int32_t x, int32_t y, bool create)
{
    const uint32_t key = VertexKey(x, y);
    const auto known = mVertices.find(key);
    if (known != mVertices.end()) return &known->second;
    if (!create) return nullptr;
    const float height = mWorld->GetGroundElevation(x, y);
    const float water = mTerrain->GetHeight(x, y);
    return &mVertices.insert({key, Vertex{x, y, height, height, water, water, 0}}).first->second;
}

// 0x6b96ee
bool cTSUserToolUndoableTerrainSculpt::Charge(float rise)
{
    mHeightMoved += std::fabs(rise);
    const float costPerUnit = UnidentifiedFlag() ? 0.0f : mCostPerUnit;
    const int32_t cost = terraintools::RoundUp(costPerUnit * mHeightMoved);
    if (cost == mCost) return true;
    const int32_t more = cost - mCost;
    if (!CanAfford(more)) {
        // ORIGINAL-BUG: takes back the signed rise, not its size: a corner that could not be lowered still adds to the
        // height moved, twice (0x6b97af).
        mHeightMoved -= rise;
        return false;
    }
    AdjustFunds(more);
    mCost = cost;
    return true;
}

// 0x6b9240
bool cTSUserToolUndoableTerrainSculpt::CanAfford(int32_t cost)
{
    return mSimulator && cost <= mSimulator->GetFamilyFunds();
}

// 0x6b95cd
void cTSUserToolUndoableTerrainSculpt::ReverseAll()
{
    TerrainRect changed = terraintools::kNoVertices;
    for (auto &entry : mVertices) {
        Vertex &vertex = entry.second;
        const WorldTile corner{vertex.mX, vertex.mY, 0};
        bool moved = false;
        if (vertex.mHeightBefore != vertex.mHeightAfter) {
            MoveLevels(&corner, vertex.mHeightBefore, false, 0);
            std::swap(vertex.mHeightBefore, vertex.mHeightAfter);
            moved = true;
        }
        if (vertex.mWaterBefore != vertex.mWaterAfter) {
            mTerrain->SetHeight(corner.x, corner.y, vertex.mWaterBefore);
            std::swap(vertex.mWaterBefore, vertex.mWaterAfter);
            moved = true;
        }
        if (moved) terraintools::Grow(&changed, corner.x, corner.y);
    }
    if (mVertices.empty()) return;
    PostTerrainChanged(&changed);
    PostWorldChangedMessage(kFloorsChanged);
}
