#pragma once
// The undo record of the terrain sculpt tool: ground corners raised, lowered and smoothed. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

class cITSSimulator;
namespace nTSSG {
class cIFloorManager;
class cITerrain;
} // namespace nTSSG
namespace ObjectPlacement {
class SnapState;
}

// cTSUserToolUndoableTerrainSculpt (vtables 0xdebda0 +0, 25 slots, and 0xdebe08 +4; 0xc4 bytes).
class cTSUserToolUndoableTerrainSculpt : public cTSUserToolUndoableFloorElevation {
public:
    static constexpr uint32_t kClassId = 0x0c167839;
    static constexpr uint32_t kVTable = 0xdebda0;
    static constexpr uint32_t kMessageVTable = 0xdebe08;

    struct Vertex {
        static constexpr uint8_t kPending = 1; // the water has not been settled since it moved

        int32_t mX, mY;                   // +0x00
        float mHeightBefore, mHeightAfter; // +0x08
        float mWaterBefore, mWaterAfter;   // +0x10
        uint8_t mFlags;                   // +0x18
    };

    cTSUserToolUndoableTerrainSculpt();           // 0x6b8ec7
    ~cTSUserToolUndoableTerrainSculpt() noexcept override; // 0x6b9035 (deleting 0x6b9130)

    static cIGZUnknown *__cdecl Create(); // 0x6b934e: the COM director's factory: new, uncounted
    static uint32_t __cdecl ClassId();    // 0x6b9383

    int32_t GetTotalCost() override { return mCost; } // 13: folded 0x24ad70
    uint32_t UndoSelf() override;                     // 21: 0x6b96d2
    uint32_t RedoSelf() override;                     // 22: 0x6b958c
    uint32_t CommitSelf() override;                   // 23: 0x6b95a5: takes the changes back and forgets them

    // ---- for the tool ----

    // 0x6b55bd (ret 4): what moving a corner by one unit of height costs.
    void SetCostPerUnit(float cost);
    // 0x6b925d (ret 0x14): moves the ground corner, when the rules and the family's funds allow it. *ok becomes false when
    // the funds do not; what the rules say goes into `errors`.
    bool SetHeight(int32_t x, int32_t y, float height, bool *ok, ObjectPlacement::SnapState *errors);
    // 0x6b9152: the terrain's water is made level round the corners moved since the last call.
    void UpdateWater();
    // 0x6b9468 (ret 4): tells the world that the terrain changed there, as far as it is inside the lot's border.
    void PostTerrainChanged(const nTSWorld::TerrainRect *rect);

    std::unordered_map<uint32_t, Vertex> mVertices;       // +0x68: by VertexKey
    cRZAutoRefCount<nTSWorld::cIWorldDB> mWorld;          // +0x88
    cRZAutoRefCount<nTSWorld::cIWorldTerrain> mTerrain;   // +0x8c
    cRZAutoRefCount<nTSSG::cITerrain> mSceneTerrain;      // +0x90: only held
    cRZAutoRefCount<nTSSG::cIFloorManager> mFloorManager; // +0x94: only held
    nTSWorld::TerrainRect mInnerCorners;                  // +0x98: the lot's corners without its border
    float mCostPerUnit;                                   // +0xa8
    float mHeightMoved;                                   // +0xac: all of it, up and down
    int32_t mCost;                                        // +0xb0: what has been paid for that
    cRZAutoRefCount<cITSSimulator> mSimulator;            // +0xb4
    nTSWorld::TerrainList<nTSWorld::TerrainPoint> mMoved; // +0xb8: since the last UpdateWater

private:
    static uint32_t VertexKey(int32_t x, int32_t y) { return (static_cast<uint32_t>(y) << 16) + static_cast<uint32_t>(x); }

    // 0x6b9389 (ret 0xc): the corner's entry; without one, null, or with `create` a new one that holds the terrain as it is.
    Vertex *VertexAt(int32_t x, int32_t y, bool create);
    bool Charge(float rise);         // 0x6b96ee (ret 4): pays for the move; false when the family cannot
    bool CanAfford(int32_t cost);    // 0x6b9240 (ret 4)
    void ReverseAll();               // 0x6b95cd
};
static_assert(sizeof(cTSUserToolUndoableTerrainSculpt::Vertex) == 0x1c, "Vertex size");
static_assert(offsetof(cTSUserToolUndoableTerrainSculpt, mVertices) == 0x68, "mVertices offset");
static_assert(offsetof(cTSUserToolUndoableTerrainSculpt, mWorld) == 0x88, "mWorld offset");
static_assert(offsetof(cTSUserToolUndoableTerrainSculpt, mInnerCorners) == 0x98, "mInnerCorners offset");
static_assert(offsetof(cTSUserToolUndoableTerrainSculpt, mCostPerUnit) == 0xa8, "mCostPerUnit offset");
static_assert(offsetof(cTSUserToolUndoableTerrainSculpt, mSimulator) == 0xb4, "mSimulator offset");
static_assert(offsetof(cTSUserToolUndoableTerrainSculpt, mMoved) == 0xb8, "mMoved offset");
static_assert(sizeof(cTSUserToolUndoableTerrainSculpt) == 0xc4, "cTSUserToolUndoableTerrainSculpt size");
