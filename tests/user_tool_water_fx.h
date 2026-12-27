#pragma once
// The pond tool's undo record in the world of tests/user_tool_terrain_fx.h, as its two test files compare it.
#include "user_tool_terrain_fx.h"

#include "ts/cTSUserToolUndoableWater.h"

namespace waterfx {

using namespace terrainfx;

inline void LogWater(cTSUserToolUndoableWater *record)
{
    LogElevation(record);
    for (const cTSUserToolUndoableWater::Vertex &vertex : record->mVertices) {
        Log("vertex %d %d %d height %08x %08x water %08x %08x flags %u", vertex.mCorner.x, vertex.mCorner.y,
            vertex.mCorner.level, Bits(vertex.mHeightBefore), Bits(vertex.mHeightAfter), Bits(vertex.mWaterBefore),
            Bits(vertex.mWaterAfter), vertex.mFlags);
    }
    for (const auto &[key, index] : record->mVertexIndices) Log("index of %#x: %d", key, index);
    for (const nTSWorld::TerrainPoint &point : record->mMoved) Log("moved %d %d", point.x, point.y);
    Log("world %s terrain %s scene %s floors %s simulator %s", Name(record->mWorld.Get()).c_str(),
        Name(record->mTerrain.Get()).c_str(), Name(record->mSceneTerrain.Get()).c_str(),
        Name(record->mFloorManager.Get()).c_str(), Name(record->mSimulator.Get()).c_str());
    Log("corners %s, %08x charged, %d", Words(&record->mLotCorners, 4).c_str(), Bits(record->mCornersCharged), record->mCost);
}

} // namespace waterfx
