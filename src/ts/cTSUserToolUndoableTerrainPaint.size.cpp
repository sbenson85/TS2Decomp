// Painting the terrain with undo (src/ts/cTSUserToolUndoableTerrainPaint.h). Built for size, as the original is.
#include "ts/cTSUserToolUndoableTerrainPaint.h"

#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTerrain.h"
#include "ts/TerrainRects.h"
#include "ts/TerrainToolMath.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimulator.h"

using nTSWorld::TerrainList;
using nTSWorld::TerrainRect;

namespace {

constexpr uint8_t kNoLayer = 0xff;

} // namespace

// 0x6b9c7d
void cTSUserToolUndoableTerrainPaint::VertexPaint::Assign(const VertexPaint &other)
{
    mCount = other.mCount;
    for (int32_t i = 0; i < mCount; ++i) mLayers[i] = other.mLayers[i];
}

// 0x6b9add
cTSUserToolUndoableTerrainPaint::cTSUserToolUndoableTerrainPaint()
    : mTiles{}, mCostPerVertex(0.0f), mPainted(0.0f), mCost(0)
{
    mTerrain = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB())->GetTerrain();
    mVerticesPerTile = mTerrain->GetVerticesPerTile();
    auto *const scene = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService());
    mSceneTerrain = static_cast<nTSSG::cITerrain *>(scene->GetTerrain());
    mSimulator = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator());
}

// 0x6b9bc6
cTSUserToolUndoableTerrainPaint::~cTSUserToolUndoableTerrainPaint() noexcept = default;

// 0x6b9e09
cIGZUnknown *__cdecl cTSUserToolUndoableTerrainPaint::Create()
{
    return static_cast<cITSUserToolUndoable *>(new cTSUserToolUndoableTerrainPaint);
}

// 0x6b9e3e
uint32_t __cdecl cTSUserToolUndoableTerrainPaint::ClassId() { return kClassId; }

// 0x6ba03e
uint32_t cTSUserToolUndoableTerrainPaint::UndoSelf()
{
    ReverseAll();
    AdjustFunds(-mCost);
    return 0;
}

// 0x6b9f4f
uint32_t cTSUserToolUndoableTerrainPaint::RedoSelf()
{
    ReverseAll();
    AdjustFunds(mCost);
    return 0;
}

// 0x6b9cc8
bool cTSUserToolUndoableTerrainPaint::AddPaint(uint8_t layer, int32_t x, int32_t y, uint8_t amount,
                                               uint8_t reduceOthers, bool *ok)
{
    *ok = Charge();
    if (*ok) {
        Remember(x, y);
        mTerrain->AddPaint(layer, x, y, amount, reduceOthers);
    }
    return *ok;
}

// 0x6b9d29
bool cTSUserToolUndoableTerrainPaint::ReducePaint(int32_t x, int32_t y, uint8_t amount, bool *ok)
{
    TerrainList<uint8_t> layers;
    mTerrain->GetVertexLayers(x, y, layers);
    for (const uint8_t layer : layers) {
        if (layer == kNoLayer) break;
        if (mTerrain->GetPaintWeight(layer, x, y) == 0) continue;
        *ok = Charge();
        if (*ok) {
            Remember(x, y);
            mTerrain->ReducePaint(x, y, amount);
        }
        return *ok;
    }
    *ok = true;
    return true;
}

// 0x6ba11f
void cTSUserToolUndoableTerrainPaint::UpdateScene(const TerrainRect *vertices)
{
    if (vertices->y0 > vertices->y1 || vertices->x0 > vertices->x1) return;
    const auto tileOf = [this](int32_t vertex) {
        return static_cast<int32_t>(static_cast<uint32_t>(vertex) / mVerticesPerTile);
    };
    const TerrainRect around{tileOf(vertices->x0) - 1, tileOf(vertices->y0) - 1, tileOf(vertices->x1) + 1,
                             tileOf(vertices->y1) + 1};
    TerrainRect tiles;
    if (!terraintools::Overlap(&tiles, around, mTiles)) return;
    const nTSSG::TerrainTileRect redrawn{tiles.x0, tiles.y0, tiles.x1, tiles.y1};
    mSceneTerrain->RedrawRegion(&redrawn, vertices);
}

// 0x6b9e44
void cTSUserToolUndoableTerrainPaint::ReadVertex(int32_t x, int32_t y, VertexPaint *paint)
{
    TerrainList<uint8_t> layers;
    mTerrain->GetVertexLayers(x, y, layers);
    paint->mCount = static_cast<int32_t>(layers.size());
    for (int32_t i = 0; i < paint->mCount; ++i) {
        paint->mLayers[i] = {layers[i], mTerrain->GetPaintWeight(layers[i], x, y)};
    }
}

// 0x6b9f68
void cTSUserToolUndoableTerrainPaint::WriteVertex(int32_t x, int32_t y, const VertexPaint *paint)
{
    mTerrain->ClearPaint(x, y);
    for (int32_t i = 0; i < paint->mCount; ++i) {
        mTerrain->SetPaint(paint->mLayers[i].mLayer, x, y, paint->mLayers[i].mWeight);
    }
}

// 0x6b9eed (the map's own steps are the library's 0x5cdac9 and 0x6b9a0b)
void cTSUserToolUndoableTerrainPaint::Remember(int32_t x, int32_t y)
{
    const uint32_t key = VertexKey(x, y);
    if (mVertices.find(key) != mVertices.end()) return;
    VertexPaint paint;
    ReadVertex(x, y, &paint);
    mVertices[key].Assign(paint);
}

// 0x6ba05a
bool cTSUserToolUndoableTerrainPaint::Charge()
{
    mPainted += 1.0f;
    const float costPerVertex = UnidentifiedFlag() ? 0.0f : mCostPerVertex;
    const int32_t cost = terraintools::RoundUp(costPerVertex * mPainted);
    if (cost == mCost) return true;
    const int32_t more = cost - mCost;
    if (!CanAfford(more)) {
        mPainted -= 1.0f;
        return false;
    }
    AdjustFunds(more);
    mCost = cost;
    return true;
}

// 0x6b9d0c
bool cTSUserToolUndoableTerrainPaint::CanAfford(int32_t cost)
{
    return mSimulator && cost <= mSimulator->GetFamilyFunds();
}

// 0x6b9fb9
void cTSUserToolUndoableTerrainPaint::ReverseAll()
{
    TerrainRect changed = terraintools::kNoVertices;
    for (auto &entry : mVertices) {
        const auto x = static_cast<int32_t>(entry.first & 0xffff);
        const auto y = static_cast<int32_t>(entry.first >> 16);
        VertexPaint now;
        ReadVertex(x, y, &now);
        WriteVertex(x, y, &entry.second);
        entry.second.Assign(now);
        terraintools::Grow(&changed, x, y);
    }
    UpdateScene(&changed);
}
