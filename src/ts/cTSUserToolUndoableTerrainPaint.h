#pragma once
// The undo record of the terrain paint tool. RVAs are 1.18.0.187.
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolUndoable.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

class cITSSimulator;
namespace nTSSG {
class cITerrain;
}

// cTSUserToolUndoableTerrainPaint (vtables 0xdebe3c +0, 25 slots, and 0xdebea4 +4; 0xa0 bytes). Its vertices are the paint's,
// of which a tile has several each way.
class cTSUserToolUndoableTerrainPaint : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0xec6b0dd1;
    static constexpr uint32_t kVTable = 0xdebe3c;
    static constexpr uint32_t kMessageVTable = 0xdebea4;

    // The paint of one vertex (the terrain keeps up to three layers for each).
    struct VertexPaint {
        struct Layer {
            uint8_t mLayer;
            uint8_t mWeight;
        };
        static constexpr int32_t kMaxLayers = 4;

        void Assign(const VertexPaint &other); // 0x6b9c7d (ret 4): the layers in use only

        int32_t mCount;            // +0x00
        Layer mLayers[kMaxLayers]; // +0x04
    };

    cTSUserToolUndoableTerrainPaint();           // 0x6b9add
    ~cTSUserToolUndoableTerrainPaint() noexcept override; // 0x6b9bc6 (deleting 0x6b9ca6)

    static cIGZUnknown *__cdecl Create(); // 0x6b9e09: the COM director's factory: new, uncounted
    static uint32_t __cdecl ClassId();    // 0x6b9e3e

    int32_t GetTotalCost() override { return mCost; } // 13: folded 0x24b400
    uint32_t UndoSelf() override;                     // 21: 0x6ba03e
    uint32_t RedoSelf() override;                     // 22: 0x6b9f4f

    // ---- for the tool ----

    // 0x6b9cc8 (ret 0x18): paints the vertex. False, and *ok with it, when the family cannot pay.
    bool AddPaint(uint8_t layer, int32_t x, int32_t y, uint8_t amount, uint8_t reduceOthers, bool *ok);
    // 0x6b9d29 (ret 0x10): takes paint off the vertex, when it has any. False, and *ok with it, when the family cannot pay.
    bool ReducePaint(int32_t x, int32_t y, uint8_t amount, bool *ok);
    // 0x6ba11f (ret 4): the scene draws the tiles round these vertices again.
    void UpdateScene(const nTSWorld::TerrainRect *vertices);

    std::unordered_map<uint32_t, VertexPaint> mVertices; // +0x54: the paint before (or, undone, after), by VertexKey
    nTSWorld::TerrainRect mTiles;                        // +0x74: that may be painted; the tool sets it
    uint32_t mVerticesPerTile;                           // +0x84
    cRZAutoRefCount<nTSWorld::cIWorldTerrain> mTerrain;  // +0x88
    cRZAutoRefCount<nTSSG::cITerrain> mSceneTerrain;     // +0x8c
    cRZAutoRefCount<cITSSimulator> mSimulator;           // +0x90
    float mCostPerVertex;                                // +0x94: the tool sets it
    float mPainted;                                      // +0x98: vertices, each as often as it was painted
    int32_t mCost;                                       // +0x9c: what has been paid for that

private:
    static uint32_t VertexKey(int32_t x, int32_t y) { return (static_cast<uint32_t>(y) << 16) + static_cast<uint32_t>(x); }

    void ReadVertex(int32_t x, int32_t y, VertexPaint *paint);        // 0x6b9e44 (ret 0xc)
    void WriteVertex(int32_t x, int32_t y, const VertexPaint *paint); // 0x6b9f68 (ret 0xc)
    void Remember(int32_t x, int32_t y);                              // 0x6b9eed (ret 8): the first time only
    bool Charge();                                                    // 0x6ba05a: pays for one more vertex
    bool CanAfford(int32_t cost);                                     // 0x6b9d0c (ret 4)
    void ReverseAll();                                                // 0x6b9fb9
};
static_assert(sizeof(cTSUserToolUndoableTerrainPaint::VertexPaint) == 0xc, "VertexPaint size");
static_assert(offsetof(cTSUserToolUndoableTerrainPaint, mVertices) == 0x54, "mVertices offset");
static_assert(offsetof(cTSUserToolUndoableTerrainPaint, mTiles) == 0x74, "mTiles offset");
static_assert(offsetof(cTSUserToolUndoableTerrainPaint, mTerrain) == 0x88, "mTerrain offset");
static_assert(offsetof(cTSUserToolUndoableTerrainPaint, mCostPerVertex) == 0x94, "mCostPerVertex offset");
static_assert(sizeof(cTSUserToolUndoableTerrainPaint) == 0xa0, "cTSUserToolUndoableTerrainPaint size");
