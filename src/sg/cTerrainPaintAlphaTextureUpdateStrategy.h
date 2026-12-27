#pragma once
// nTSSG::cTerrainPaintAlphaTextureUpdateStrategy (lane 261211s, world-lot WL-Tb; vtable 0xdb2d44, 0x24 bytes): the
// strategy behind one terrain paint's alpha texture ("alpha_<paint>"). cTerrain makes one per paint layer the first
// time the layer is redrawn (0x294c90), grows its dirty rectangle with every redraw (0x298200), and the procedural
// texture calls Update, which clears the texture the first time and then copies the dirty texels of the world
// terrain's paint weights into it.
//
// Ours: the constructor 0x2948a0, Update (slot 4, 0x2984b0), the deleting destructor (slot 6, 0x294c30) and GrowDirty
// 0x297a30, all reached only through cTerrain (ours), so in effect through their callers. Slots 0-3 and 5 are the
// base's (sg/cTextureUpdateStrategy.h).
#include "gz/cRZAutoRefCount.h"
#include "sg/cTextureUpdateStrategy.h"
#include "world/cWorldDB.h" // nTSWorld::TerrainRect

#include <cstddef>
#include <cstdint>

namespace nTSSG {

class cTerrain;

class cTerrainPaintAlphaTextureUpdateStrategy : public nRZSceneGraph::cTextureUpdateStrategy {
public:
    static constexpr size_t kSize = 0x24;

    cTerrainPaintAlphaTextureUpdateStrategy(uint8_t layer, cTerrain *terrain); // 0x2948a0 (thiscall, ret 8)
    ~cTerrainPaintAlphaTextureUpdateStrategy() noexcept override;              // the deleting destructor 0x294c30

    // 4 (0x2984b0): on the first fill the whole paint grid is dirty and the texture is cleared to 0; the dirty texels
    // of the layer's paint weights (one byte each, an A8 surface) are then loaded into the surface.
    void Update(nGZGraphic4::cILockableSurface *surface, uint32_t face, bool first) override;

    // 0x297a30 (thiscall, ret 4): the dirty rectangle set to `rect`, or grown to cover it (signed corners).
    void GrowDirty(const nTSWorld::TerrainRect *rect);

    uint8_t mLayer = 0;                // +0x08: the world terrain's paint layer
    cRZAutoRefCount<cTerrain> mTerrain; // +0x0c
    nTSWorld::TerrainRect mDirtyRect{}; // +0x10: texels, both corners included; read only while mDirty
    bool mDirty = false;               // +0x20
    bool mClear = true;                // +0x21: the next Update clears the surface first
};

} // namespace nTSSG
