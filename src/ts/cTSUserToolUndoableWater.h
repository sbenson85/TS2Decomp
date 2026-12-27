#pragma once
// The undo record of the water tool: ground corners dug out, and the water that fills them. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolUndoableFloorElevation.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

class cITSSimulator;
namespace nTSSG {
class cIFloorManager;
class cITerrain;
} // namespace nTSSG
namespace ObjectPlacement {
class SnapState;
}

// cTSUserToolUndoableWater (vtables 0xdebecc +0, 25 slots, and 0xdebf34 +4; 0xcc bytes).
class cTSUserToolUndoableWater : public cTSUserToolUndoableFloorElevation {
public:
    static constexpr uint32_t kClassId = 0xec167805;
    static constexpr uint32_t kVTable = 0xdebecc;
    static constexpr uint32_t kMessageVTable = 0xdebf34;

    struct Vertex {
        static constexpr uint8_t kPending = 1; // the water has not been settled since it moved

        nTSWorld::WorldCell mCorner;       // +0x00: of the ground level
        float mHeightBefore, mWaterBefore; // +0x0c
        float mHeightAfter, mWaterAfter;   // +0x14
        uint8_t mFlags;                    // +0x1c
    };

    cTSUserToolUndoableWater();                    // 0x6ba35f
    ~cTSUserToolUndoableWater() noexcept override; // 0x6ba4f7 (deleting 0x6ba60a)

    static cIGZUnknown *__cdecl Create(); // 0x6ba822: the COM director's factory: new, uncounted
    static uint32_t __cdecl ClassId();    // 0x6ba857

    int32_t GetTotalCost() override { return mCost; } // 13: folded 0x24bdb0
    uint32_t UndoSelf() override;                     // 21: 0x6baa2e
    uint32_t RedoSelf() override;                     // 22: 0x6ba958
    uint32_t CommitSelf() override;                   // 23: 0x6ba971: takes the changes back and forgets them

    // ---- for the tool ----

    // 0x6ba73c (ret 0x14): moves the ground corner, when the rules and the family's funds allow it. *ok becomes false when
    // the funds do not; what the rules say goes into `errors`.
    bool SetHeight(int32_t x, int32_t y, float height, bool *ok, ObjectPlacement::SnapState *errors);
    // 0x6ba62c: the terrain's water is made level round the corners moved since the last call.
    void UpdateWater();
    // 0x6ba7fd
    bool HasChanges() const { return !mVertices.empty(); }

    std::vector<Vertex> mVertices;                        // +0x68: in the order they were first changed
    std::unordered_map<uint32_t, int32_t> mVertexIndices; // +0x74: into mVertices, by VertexKey
    cRZAutoRefCount<nTSWorld::cIWorldDB> mWorld;          // +0x94
    cRZAutoRefCount<nTSWorld::cIWorldTerrain> mTerrain;   // +0x98
    cRZAutoRefCount<nTSSG::cITerrain> mSceneTerrain;      // +0x9c: only held
    cRZAutoRefCount<nTSSG::cIFloorManager> mFloorManager; // +0xa0: only held
    cRZAutoRefCount<cITSSimulator> mSimulator;            // +0xa4
    nTSWorld::TerrainRect mLotCorners;                    // +0xa8: only held
    float mCornersCharged;                                // +0xb8: a corner counts each time it is moved
    int32_t mCost;                                        // +0xbc: what has been paid for those
    nTSWorld::TerrainList<nTSWorld::TerrainPoint> mMoved; // +0xc0: since the last UpdateWater

private:
    static uint32_t VertexKey(int32_t x, int32_t y) { return (static_cast<uint32_t>(x) << 16) + static_cast<uint32_t>(y); }

    // 0x6ba85d (ret 0xc): the corner's entry; without one, null, or with `create` a new one that holds the terrain as it is.
    Vertex *VertexAt(int32_t x, int32_t y, bool create);
    bool Charge();                 // 0x6baa4a: pays for one more corner; false when the family cannot
    bool CanAfford(int32_t cost);  // 0x6ba714 (ret 4)
    void ClearFlags(uint8_t flags); // 0x6ba807 (ret 4): of every vertex
    void ReverseAll();             // 0x6ba997
};
static_assert(sizeof(cTSUserToolUndoableWater::Vertex) == 0x20, "Vertex size");
static_assert(offsetof(cTSUserToolUndoableWater::Vertex, mHeightBefore) == 0x0c, "mHeightBefore offset");
static_assert(offsetof(cTSUserToolUndoableWater::Vertex, mFlags) == 0x1c, "mFlags offset");
static_assert(offsetof(cTSUserToolUndoableWater, mVertices) == 0x68, "mVertices offset");
static_assert(offsetof(cTSUserToolUndoableWater, mVertexIndices) == 0x74, "mVertexIndices offset");
static_assert(offsetof(cTSUserToolUndoableWater, mWorld) == 0x94, "mWorld offset");
static_assert(offsetof(cTSUserToolUndoableWater, mSimulator) == 0xa4, "mSimulator offset");
static_assert(offsetof(cTSUserToolUndoableWater, mLotCorners) == 0xa8, "mLotCorners offset");
static_assert(offsetof(cTSUserToolUndoableWater, mCornersCharged) == 0xb8, "mCornersCharged offset");
static_assert(offsetof(cTSUserToolUndoableWater, mMoved) == 0xc0, "mMoved offset");
static_assert(sizeof(cTSUserToolUndoableWater) == 0xcc, "cTSUserToolUndoableWater size");
