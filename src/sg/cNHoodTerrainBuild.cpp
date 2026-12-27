// nTSSG::cNHoodTerrain mesh, paint, subset, water, skirt, outline, and paint-alpha texture strategy builders
// (lane 261212u, world-lot WL-NTd; completes 100% of nTSSG::cNHoodTerrain and
// nTSSG::cNHoodTerrainPaintAlphaTextureUpdateStrategy).
#include "sg/cNHoodTerrain.h"

#include "gz/CommandParser.h" // FormatDecimal
#include "gz/GraphicServices.h"
#include "gz/cIGZCOM.h"
#include "gz/cIPixelFormatsManager.h"
#include "gz/cImageManipDX.h"
#include "gz/cSurfaceDX.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject (cIMaterialManager)
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZRandom.h"
#include "sg/SGUtilities.h" // BindNamedBuilderItems
#include "sg/cGeometryNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cProceduralTexture.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTextureManager.h"
#include "ts/cTSNHoodTerrain.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZGraphic4::cILockableSurface;
using nGZGraphic4::cSurfaceLock;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIMaterialManager;
using nGZSceneGraph::cIProceduralTexture;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cProceduralTexture;
using nGZSceneGraph::cTextureHandle;
using nGZSceneGraph::ShapeMaterialHandle;

// ---- cNHoodTerrainPaintAlphaTextureUpdateStrategy layout static_asserts ----
static_assert(sizeof(cNHoodTerrainPaintAlphaTextureUpdateStrategy) ==
                  cNHoodTerrainPaintAlphaTextureUpdateStrategy::kSize,
              "cNHoodTerrainPaintAlphaTextureUpdateStrategy size (0x28)");
static_assert(offsetof(cNHoodTerrainPaintAlphaTextureUpdateStrategy, mTypeId) == 0x08 &&
                  offsetof(cNHoodTerrainPaintAlphaTextureUpdateStrategy, mOwner) == 0x0c &&
                  offsetof(cNHoodTerrainPaintAlphaTextureUpdateStrategy, mTerrain) == 0x10 &&
                  offsetof(cNHoodTerrainPaintAlphaTextureUpdateStrategy, mDirtyRect) == 0x14 &&
                  offsetof(cNHoodTerrainPaintAlphaTextureUpdateStrategy, mDirty) == 0x24 &&
                  offsetof(cNHoodTerrainPaintAlphaTextureUpdateStrategy, mClear) == 0x25,
              "cNHoodTerrainPaintAlphaTextureUpdateStrategy layout");

namespace {

constexpr uint32_t kMaterialDefClass = 0x49596978;
constexpr uint32_t kShapeClass = 0xfc6eb1f7;
constexpr uint32_t kGeometryNodeClass = 0x7ba3838c;
constexpr uint32_t kGeometryNodeIid = 0x5ba38381;
constexpr uint32_t kIndexedMeshBuilderClass = 0x9bffc10d;
constexpr uint32_t kSkirtLayerTag = 999;

// 0xffa428: default +Z up normal.
constexpr float kDefaultUpNormal[3] = {0.0f, 0.0f, 1.0f};

// Static initializers verified in src/app/StaticInitRZStrings.cpp (slots 143..145):
//   0x10d8e2c -> "neighborhood-canvas-outOfWater"
//   0x10d8e4c -> "neighborhood-canvas-underWater"
//   0x10d8e6c -> "neighborhood-canvas-straddle"
constexpr const char *kBaseLevelMaterials[3] = {
    "neighborhood-canvas-outOfWater",
    "neighborhood-canvas-underWater",
    "neighborhood-canvas-straddle",
};

// 0xffa818: the 12 lot highlight material suffixes (m_<base><suffix>, texture <base>-<suffix>).
constexpr const char *kOutlineMaterialSuffixes[12] = {
    "corner1", "corner4", "corner3", "corner2", "edge4",  "edge3",
    "edge2",   "edge1",   "short4",  "short3",  "short2", "short1",
};

// 0xdb2e18: per-side UV axis selector in BuildSkirtNode (0 => use y, nonzero => use x).
constexpr int32_t kSkirtUseXAxis[4] = {0, 1, 0, -1};

// 0xdb2e28 / 0xdb2e38: per-corner (dx, dy) offsets in AppendHighlightQuad.
constexpr uint32_t kHighlightQuadDx[4] = {0, 0, 1, 1};
constexpr uint32_t kHighlightQuadDy[4] = {0, 1, 1, 0};

// 0xdb32d0 + {3, 2}: triangle corner indices in AppendHighlightQuad.
constexpr uint32_t kHighlightQuadTris[2][3] = {{0, 2, 1}, {0, 3, 2}};

uint32_t NextPowerOfTwoStrict(uint32_t v)
{
    v |= v >> 16;
    v |= v >> 8;
    v |= v >> 4;
    v |= v >> 2;
    v |= v >> 1;
    return v + 1;
}

cNHoodTerrain::Vec3 MakeVec3(float x, float y, float z)
{
    cNHoodTerrain::Vec3 out{};
    out.v[0] = x;
    out.v[1] = y;
    out.v[2] = z;
    return out;
}

cNHoodTerrain::Vec2 MakeVec2(float u, float v)
{
    cNHoodTerrain::Vec2 out{};
    out.v[0] = u;
    out.v[1] = v;
    return out;
}

} // namespace

// ============================================================================
// cNHoodTerrainPaintAlphaTextureUpdateStrategy (vtable 0xdb306c, 0x28 bytes)
// ============================================================================

// 0x29ac70: constructor; stores typeId, takes counted refs on owner (+0) and terrain, sets mDirty=false, mClear=true.
cNHoodTerrainPaintAlphaTextureUpdateStrategy::cNHoodTerrainPaintAlphaTextureUpdateStrategy(uint8_t typeId,
                                                                                         cITSNHoodTerrain *terrain,
                                                                                         cNHoodTerrain *owner)
    : mTypeId(typeId), mOwner(static_cast<cIGZUnknown *>(static_cast<rz::cRZUnknown *>(owner))), mTerrain(terrain),
      mDirty(false), mClear(true)
{
}

// 0x29bb60 (slot 6 deleting dtor): releases mTerrain, then mOwner, then cTextureUpdateStrategy base.
cNHoodTerrainPaintAlphaTextureUpdateStrategy::~cNHoodTerrainPaintAlphaTextureUpdateStrategy() noexcept = default;

// 0x2a2ea0: releases both counted refs (+0x0c mOwner, +0x10 mTerrain) to break the ref cycle on Shutdown.
void cNHoodTerrainPaintAlphaTextureUpdateStrategy::ReleaseRefs()
{
    mOwner.Assign(nullptr);
    mTerrain.Assign(nullptr);
}

// 0x2a2ba0: sets or expands mDirtyRect to cover rect and marks mDirty = true.
void cNHoodTerrainPaintAlphaTextureUpdateStrategy::GrowDirty(const NHoodTerrainRect *rect)
{
    if (!mDirty) {
        mDirtyRect = *rect;
        mDirty = true;
        return;
    }
    if (rect->minX <= mDirtyRect.minX) mDirtyRect.minX = rect->minX;
    if (rect->minY <= mDirtyRect.minY) mDirtyRect.minY = rect->minY;
    if (mDirtyRect.maxX <= rect->maxX) mDirtyRect.maxX = rect->maxX;
    if (mDirtyRect.maxY <= rect->maxY) mDirtyRect.maxY = rect->maxY;
}

// 0x2a3620 (slot 4): clears the procedural A8 surface when mClear/first, then uploads the dirty paint-weight rect.
void cNHoodTerrainPaintAlphaTextureUpdateStrategy::Update(cILockableSurface *surface, uint32_t, bool first)
{
    auto *const owner = static_cast<cNHoodTerrain *>(static_cast<rz::cRZUnknown *>(mOwner.Get()));
    if (first) {
        mClear = true;
        const NHoodTerrainRect whole{0, 0, static_cast<int32_t>(owner->mVertexWidth) - 1,
                                     static_cast<int32_t>(owner->mVertexHeight) - 1};
        GrowDirty(&whole);
    }

    if (mClear) {
        cSurfaceLock lock{};
        surface->Lock(&lock, false);
        auto *const bits = static_cast<uint8_t *>(lock.bits);
        for (int32_t row = 0; row < static_cast<int32_t>(lock.rows); ++row) {
            std::memset(bits + lock.pitch * row, 0, lock.rowBytes);
        }
        if (lock.surface) {
            lock.surface->Unlock(&lock);
            if (cILockableSurface *const held = lock.surface) {
                lock.surface = nullptr;
                held->Release();
            }
        }
        mClear = false;
    }

    if (!mDirty) return;

    const uint8_t *const weights = mTerrain->GetTypeWeightMap(mTypeId);
    if (!weights) return;

    auto *const formats = static_cast<nGZGraphic4::cIPixelFormatsManager *>(nGZGraphic4::GetPixelFormatsManagerCached());
    void *const alpha8 = formats->GetARGB(8, 8, 0, 0, 0);
    if (!alpha8) return;

    const RECT target{mDirtyRect.minX, mDirtyRect.minY, mDirtyRect.maxX + 1, mDirtyRect.maxY + 1};
    const uint32_t pitch = owner->mVertexWidth;
    const uint8_t *const source = weights + pitch * static_cast<uint32_t>(mDirtyRect.minY) + mDirtyRect.minX;
    const uint32_t noColorKey = 0;
    auto *const manip = static_cast<nGZGraphic4::cIImageManip *>(nGZGraphic4::GetImageManipCached());
    manip->LoadSurfaceFromMemoryRect(source, alpha8, target.right - target.left, target.bottom - target.top, pitch,
                                     surface, &target, &noColorKey);
    mDirty = false;
}

// ============================================================================
// Core Grid, Normals, Subsets & Level Rebuilds
// ============================================================================

// 0x2a1300: allocates and fills mVariantGrid with uniform random bytes [0..255] when the variant-cell count changes.
void cNHoodTerrain::InitVariantGrid()
{
    const uint32_t gridSize = ts2_rva_ffa400;
    mVariantGridWidth = (mTileWidth + gridSize - 1) / gridSize;
    mVariantGridHeight = (mTileHeight + gridSize - 1) / gridSize;
    const uint32_t total = mVariantGridHeight * mVariantGridWidth;
    if (mVariantGrid.size() != total) {
        cRZRandom rng{};
        rng.ConstructAt(0xffffffffu, 0x2a1358);
        mVariantGrid.resize(total);
        for (int32_t i = 0; i < static_cast<int32_t>(total); ++i) {
            mVariantGrid[static_cast<size_t>(i)] = static_cast<uint8_t>(rng.RandomUint32Uniform(0x100));
        }
    }
}

// 0x2a13c0: initializes grid dimensions, chunk counts, paint texture dimensions, variant grid, vertex buffers,
// triangle offsets, and per-triangle subset/flag tables.
void cNHoodTerrain::SetupGrid(uint32_t width, uint32_t height)
{
    mVertexWidth = width;
    mVertexHeight = height;
    mTileWidth = width - 1;
    mTileHeight = height - 1;
    mRowTriangleStride = mTileWidth * 2;
    mChunkWidth = (mTileWidth >> 3) + 1;
    mChunkHeight = (mTileHeight >> 3) + 1;
    mLevelSubsetCount = mChunkHeight * mChunkWidth;

    mPaintTextureWidth = NextPowerOfTwoStrict(mTileWidth);
    mPaintTextureHeight = NextPowerOfTwoStrict(mTileHeight);

    InitVariantGrid();

    mPositions.clear();
    mNormals.clear();
    mTexCoords.clear();

    const uint32_t vertexCount = width * height;
    mPositions.resize(vertexCount);
    mNormals.resize(vertexCount, MakeVec3(0.0f, 0.0f, 1.0f));
    mTexCoords.resize(vertexCount);

    for (uint32_t y = 0; y < mVertexHeight; ++y) {
        const float wy = static_cast<float>(y) * mCellSize;
        for (uint32_t x = 0; x < mVertexWidth; ++x) {
            const uint32_t idx = mVertexWidth * y + x;
            mPositions[idx] = MakeVec3(static_cast<float>(x) * mCellSize, wy, 0.0f);
            mTexCoords[idx] = MakeVec2(static_cast<float>(x), static_cast<float>(y));
        }
    }

    mTriVertexOffsets[0][0] = 0;
    mTriVertexOffsets[0][1] = mVertexWidth + 1;
    mTriVertexOffsets[0][2] = mVertexWidth;
    mTriVertexOffsets[1][0] = 0;
    mTriVertexOffsets[1][1] = 1;
    mTriVertexOffsets[1][2] = mVertexWidth + 1;

    const uint32_t triCount = mTileHeight * mTileWidth * 2;
    mTriangleSubsets.clear();
    mTriangleSubsets.resize(triCount);
    mTriangleFlags.clear();
    mTriangleFlags.resize(triCount, 0);
}

// 0x2a35b0: refreshes mNormals over the inclusive vertex rectangle rect from mTerrain->GetVertexNormal.
void cNHoodTerrain::RebuildNormals(const NHoodTerrainRect *rect)
{
    for (int32_t y = rect->minY; y <= rect->maxY; ++y) {
        for (int32_t x = rect->minX; x <= rect->maxX; ++x) {
            cTSNHoodTerrainVec3 normal{};
            mTerrain->GetVertexNormal(static_cast<uint32_t>(x), static_cast<uint32_t>(y), &normal);
            const uint32_t idx = mVertexWidth * static_cast<uint32_t>(y) + static_cast<uint32_t>(x);
            mNormals[idx] = MakeVec3(normal.x, normal.y, normal.z);
        }
    }
}

// 0x2a0060: expands rect by margin on all four sides and clamps to [0, mTileWidth] x [0, mTileHeight].
void cNHoodTerrain::ExpandRect(NHoodTerrainRect *rect, int32_t margin)
{
    rect->minX -= margin;
    rect->minY -= margin;
    rect->maxX += margin;
    rect->maxY += margin;
    if (rect->minX < 0) rect->minX = 0;
    if (rect->minY < 0) rect->minY = 0;
    if (static_cast<uint32_t>(rect->maxX) > mTileWidth) rect->maxX = static_cast<int32_t>(mTileWidth);
    if (static_cast<uint32_t>(rect->maxY) > mTileHeight) rect->maxY = static_cast<int32_t>(mTileHeight);
}

// 0x2a05a0: classifies a triangle's 3 vertices against mWaterLevel (using comiss/setae >= so NaN behaves identically):
//   *outAllUnder = true iff all 3 vertices have mWaterLevel >= z
//   *outAllAbove = true iff no vertex has mWaterLevel >= z
void cNHoodTerrain::ClassifyTriangleWater(const NHoodTriangleCoord *coord, bool *outAllUnder, bool *outAllAbove)
{
    const uint32_t base = mVertexWidth * coord->y + coord->x;
    const uint32_t tri = coord->triangle;
    const bool under0 = mWaterLevel >= mPositions[base + mTriVertexOffsets[tri][0]].v[2];
    const bool under1 = mWaterLevel >= mPositions[base + mTriVertexOffsets[tri][1]].v[2];
    const bool under2 = mWaterLevel >= mPositions[base + mTriVertexOffsets[tri][2]].v[2];

    if (under0 && under1 && under2) {
        *outAllUnder = true;
        *outAllAbove = false;
        return;
    }
    *outAllUnder = false;
    *outAllAbove = !(under0 || under1 || under2);
}

// 0x29bc10: registers subsetName -> mSubsets.size() in mSubsetNames and appends a new counted cSubset.
void cNHoodTerrain::CreateSubset(const cRZString *subsetName, const cRZString *materialName)
{
    const uint32_t idx = static_cast<uint32_t>(mSubsets.size());
    mSubsetNames[*subsetName] = idx;

    auto *const subset = ::new (std::nothrow) cSubset();
    if (subset) subset->AddRef();
    // ORIGINAL-BUG: subset is dereferenced without a null check on string assignment (0x29bc9f).
    subset->mName.value.mString = subsetName->mString;
    subset->mMaterialName.value.mString = materialName->mString;
    mSubsets.push_back(subset);
}

// 0x2a3120: returns the 16-bit subset index for subsetName, creating a new cSubset if not yet present.
uint16_t cNHoodTerrain::FindOrCreateSubset(const cRZString *subsetName, const cRZString *materialName)
{
    auto it = mSubsetNames.find(*subsetName);
    if (it == mSubsetNames.end()) {
        const uint16_t idx = static_cast<uint16_t>(mSubsets.size());
        CreateSubset(subsetName, materialName);
        return idx;
    }
    return static_cast<uint16_t>(it->second);
}

// 0x29c770: inserts a triangle and its 3 vertex indices into subset in sorted triangle-index order.
void cNHoodTerrain::AddTriangleToSubset(cSubset *subset, const NHoodTriangleCoord *coord)
{
    const uint32_t triIdx = mRowTriangleStride * coord->y + coord->x * 2 + coord->triangle;
    auto it = std::lower_bound(subset->mTriangles.begin(), subset->mTriangles.end(), triIdx);
    const size_t pos = static_cast<size_t>(it - subset->mTriangles.begin());
    subset->mTriangles.insert(it, triIdx);

    const uint32_t base = mVertexWidth * coord->y + coord->x;
    const uint32_t tri = coord->triangle;
    const uint16_t verts[3] = {
        static_cast<uint16_t>(base + mTriVertexOffsets[tri][0]),
        static_cast<uint16_t>(base + mTriVertexOffsets[tri][1]),
        static_cast<uint16_t>(base + mTriVertexOffsets[tri][2]),
    };
    subset->mIndices.insert(subset->mIndices.begin() + static_cast<ptrdiff_t>(pos * 3), verts, verts + 3);
}

// 0x29c2f0: assigns a triangle to its chunk's level 0 (above water), level 1 (under water), or level 2 (straddle) subset.
void cNHoodTerrain::AssignTriangleBaseSubset(const NHoodTriangleCoord *coord)
{
    bool allUnder = false;
    bool allAbove = false;
    ClassifyTriangleWater(coord, &allUnder, &allAbove);

    uint32_t level = 2;
    if (allUnder) {
        level = 1;
    } else if (allAbove) {
        level = 0;
    }

    const uint32_t chunkIdx = (coord->y >> 3) * mChunkWidth + (coord->x >> 3);
    const uint16_t subsetIdx = mLevelSubsets[level][chunkIdx];
    AddTriangleToSubset(mSubsets[subsetIdx], coord);
}

// 0x29c360: updates the level-3 paint subsets for a single triangle based on its neighborhood's terrain types.
void cNHoodTerrain::AssignTrianglePaintSubsets(const NHoodTriangleCoord *coord)
{
    NHoodTerrainRect rect{static_cast<int32_t>(coord->x), static_cast<int32_t>(coord->y),
                          static_cast<int32_t>(coord->x + 1), static_cast<int32_t>(coord->y + 1)};
    ExpandRect(&rect, 1);

    TerrainTypeIdVector types;
    const uint32_t tsRect[4] = {static_cast<uint32_t>(rect.minX), static_cast<uint32_t>(rect.minY),
                                static_cast<uint32_t>(rect.maxX), static_cast<uint32_t>(rect.maxY)};
    mTerrain->GetRectTerrainTypes(tsRect, &types);

    const uint32_t variantGridSize = ts2_rva_ffa400;
    // ORIGINAL-BUG: mVariantGrid is indexed without a bounds check (0x29c409).
    const uint32_t variantVal =
        mVariantGrid[mVariantGridWidth * (coord->y / variantGridSize) + (coord->x / variantGridSize)];
    const uint32_t chunkIdx = mChunkWidth * (coord->y >> 3) + (coord->x >> 3);

    std::vector<uint16_t> desired;
    for (size_t i = 0; i < types.size(); ++i) {
        const uint8_t typeId = types[i];
        const uint8_t variantCount = mTerrain->GetTypeFlag(typeId);
        const uint32_t variant = variantVal % static_cast<uint32_t>(variantCount);
        const int32_t subsetMapKey = static_cast<int32_t>((chunkIdx * 0x400u + typeId) * 0x40u + variant);

        uint16_t subsetIdx = 0;
        auto subIt = mSubsetMap.find(subsetMapKey);
        if (subIt == mSubsetMap.end()) {
            const uint32_t paintKey = (static_cast<uint32_t>(typeId) << 16) + variant;
            auto matIt = mPaintMaterials.find(paintKey);
            if (matIt == mPaintMaterials.end()) continue;

            cRZString subsetName;
            subsetName.Sprintf("%d_%s", chunkIdx, matIt->second.mMaterialName.ToChar());
            subsetIdx = static_cast<uint16_t>(FindOrCreateSubset(&subsetName, &matIt->second.mMaterialName));
            mSubsetMap[subsetMapKey] = subsetIdx;
        } else {
            subsetIdx = subIt->second;
        }
        desired.push_back(subsetIdx);
    }

    const uint32_t triIdx = mRowTriangleStride * coord->y + coord->x * 2 + coord->triangle;
    std::vector<uint16_t> &current = mTriangleSubsets[triIdx];
    for (uint16_t oldIdx : current) {
        if (std::find(desired.begin(), desired.end(), oldIdx) == desired.end()) {
            RemoveTriangleFromSubset(mSubsets[oldIdx], triIdx);
        }
    }
    for (uint16_t newIdx : desired) {
        if (std::find(current.begin(), current.end(), newIdx) == current.end()) {
            AddTriangleToSubset(mSubsets[newIdx], coord);
        }
    }
    current = desired;
}

// 0x2a17f0: creates per-chunk subsets for levels 0..2, clears mSubsetMap, and assigns every non-hidden triangle.
void cNHoodTerrain::AssignAllSubsets()
{
    cRZString matName;
    for (uint32_t level = 0; level < 3; ++level) {
        matName.mString.assign(kBaseLevelMaterials[level]);
        mLevelSubsets[level].resize(mLevelSubsetCount, 0);
        for (uint32_t chunk = 0; chunk < mLevelSubsetCount; ++chunk) {
            cRZString subsetName;
            subsetName.Sprintf("%d_%s", chunk, matName.ToChar());
            mLevelSubsets[level][chunk] = static_cast<uint16_t>(FindOrCreateSubset(&subsetName, &matName));
        }
    }

    mSubsetMap.clear();
    for (uint32_t y = 0; y < mTileHeight; ++y) {
        for (uint32_t x = 0; x < mTileWidth; ++x) {
            for (uint32_t tri = 0; tri < 2; ++tri) {
                const uint32_t triIdx = mRowTriangleStride * y + x * 2 + tri;
                const NHoodTriangleCoord coord{x, y, tri};
                const uint32_t vertex[3] = {x, y, tri};
                if (!mTerrain->GetVertexFlag(vertex)) {
                    mTriangleFlags[triIdx] &= static_cast<uint8_t>(~1u);
                    AssignTriangleBaseSubset(&coord);
                    AssignTrianglePaintSubsets(&coord);
                } else {
                    mTriangleFlags[triIdx] |= 1u;
                }
            }
        }
    }
}

// 0x2a3340: rebuilds level's geometry node and binds materials on its first shape for every active subset.
void cNHoodTerrain::RebuildLevel(int32_t level)
{
    if (!mLevelGeometryNodes[level]) return;

    mLevelGeometryNodes[level]->Rebuild();
    // ORIGINAL-BUG: mLevelShapeRefNodes[level] and shapes.mFirst[0] are dereferenced without null/empty checks (0x2a3368, 0x2a337e).
    const nGZSceneGraph::cShapeRange shapes = mLevelShapeRefNodes[level]->GetShapes();
    cIShape *const shape = shapes.mFirst[0];

    if (level < 3) {
        for (uint32_t i = 0; i < mLevelSubsetCount; ++i) {
            cSubset *const subset = mSubsets[mLevelSubsets[level][i]];
            if (!subset->mTriangles.empty()) {
                shape->BindMaterial(subset->mMaterialName.value.ToChar(), subset->mName.value.ToChar());
            }
        }
    } else if (level == 3) {
        for (const auto &kv : mSubsetMap) {
            cSubset *const subset = mSubsets[kv.second];
            shape->BindMaterial(subset->mMaterialName.value.ToChar(), subset->mName.value.ToChar());
        }
    }
}

// ============================================================================
// Paint Materials & Paint Alpha Textures
// ============================================================================

// 0x2a08b0: builds mPaintMaterials for every (terrain type, variant) pair and resets paint texture/strategy arrays.
void cNHoodTerrain::BuildPaintMaterials()
{
    auto *const matMgr = static_cast<cIMaterialManager *>(GetCachedQueriedObject());
    mPaintMaterials.clear();

    uint8_t maxTypeId = 0;
    if (mTerrain) {
        maxTypeId = mTerrain->GetMaxTypeId();
    }

    mPaintTextures.clear();
    for (cNHoodTerrainPaintAlphaTextureUpdateStrategy *strategy : mPaintStrategies) {
        if (strategy) strategy->Release();
    }
    mPaintStrategies.clear();

    const size_t arrayLen = static_cast<size_t>(maxTypeId) + 1;
    mPaintTextures.resize(arrayLen);
    mPaintStrategies.resize(arrayLen, nullptr);
    mWaterMaterial.Release();

    TerrainTypeIdVector types;
    mTerrain->GetTerrainTypeIds(&types);

    for (size_t i = 0; i < types.size(); ++i) {
        const uint8_t typeId = types[i];
        cRZString typeName;
        mTerrain->GetTypeName(typeId, typeName.AsInterface());
        const uint8_t variantCount = mTerrain->GetTypeFlag(typeId);

        for (uint8_t variant = 0; variant < variantCount; ++variant) {
            cRZAutoRefCount<cIMaterialDefinition> matDef;
            GZCOM()->GetClassObject(kMaterialDefClass, cIMaterialDefinition::kIid, matDef.AsPPVoid());

            cRZString paintTexName;
            if (variantCount < 2) {
                paintTexName.mString = typeName.mString;
            } else {
                paintTexName.Sprintf("%s-%02d", typeName.ToChar(), static_cast<uint32_t>(variant));
            }

            // Static initializers verified in src/app/StaticInitRZStrings.cpp (slots 141..142):
            //   0xffa7a8 -> "NPaint"
            //   0xffa7c8 -> "Alpha_N_"
            NHoodPaintMaterialEntry entry;
            entry.mMaterialName.mString = "NPaint" + paintTexName.mString;
            entry.mAlphaTextureName.mString = "Alpha_N_" + typeName.mString;

            // ORIGINAL-BUG: matDef is dereferenced without a null check after GetClassObject (0x2a0f71).
            matDef->SetMaterialName(entry.mMaterialName.ToChar());
            matDef->SetMaterialType("NeighborhoodTerrainPaint");
            matDef->SetProperty("paintTexture", paintTexName.ToChar());
            matDef->SetProperty("alphaMap", entry.mAlphaTextureName.ToChar());

            char buf[64];
            nGZCommandParser::FormatDecimal(static_cast<double>(1.0f / static_cast<float>(mPaintTextureWidth)), buf,
                                            sizeof(buf), 6);
            matDef->SetProperty("alphaMapScaleU", buf);
            nGZCommandParser::FormatDecimal(static_cast<double>(1.0f / static_cast<float>(mPaintTextureHeight)), buf,
                                            sizeof(buf), 6);
            matDef->SetProperty("alphaMapScaleV", buf);

            if (matMgr) {
                const uint32_t handle = matMgr->AddMaterial(matDef.Get(), 2);
                ShapeMaterialHandle next(handle);
                entry.mMaterial.Assign(next);
            }

            const uint32_t key = (static_cast<uint32_t>(typeId) << 16) + static_cast<uint32_t>(variant);
            NHoodPaintMaterialEntry &slot = mPaintMaterials[key];
            slot.mMaterialName.mString = entry.mMaterialName.mString;
            slot.mAlphaTextureName.mString = entry.mAlphaTextureName.mString;
            slot.mMaterial.Assign(entry.mMaterial);
        }
    }
}

// 0x2a0390: looks up the alpha texture name ("Alpha_N_<type>") for (typeId, variant 0) in mPaintMaterials.
void cNHoodTerrain::GetPaintAlphaTextureName(uint8_t typeId, cRZString *outName)
{
    const uint32_t key = static_cast<uint32_t>(typeId) << 16;
    auto it = mPaintMaterials.find(key);
    if (it != mPaintMaterials.end()) {
        outName->mString = it->second.mAlphaTextureName.mString;
    }
}

// 0x29dc70: lazily creates the procedural alpha texture and update strategy for paint typeId.
void cNHoodTerrain::CreatePaintTextureForType(uint8_t typeId)
{
    if (typeId >= mPaintStrategies.size() || mPaintStrategies[typeId] != nullptr) return;

    cRZString alphaName;
    GetPaintAlphaTextureName(typeId, &alphaName);

    auto *const strategy =
        ::new (std::nothrow) cNHoodTerrainPaintAlphaTextureUpdateStrategy(typeId, mTerrain.Get(), this);
    if (strategy) strategy->AddRef();
    mPaintStrategies[typeId] = strategy;

    cRZAutoRefCount<cIProceduralTexture> procTex;
    GZCOM()->GetClassObject(cProceduralTexture::kDirectorClassId, cIProceduralTexture::kIid, procTex.AsPPVoid());
    // ORIGINAL-BUG: procTex is dereferenced without a null check after GetClassObject (0x29dda8).
    procTex->CreateClosest(mPaintStrategies[typeId], mPaintTextureWidth, mPaintTextureHeight, 1, 8, 8, 1.0f);

    const uint32_t texId = nGZSceneGraph::TextureManager()->Add(procTex.Get(), alphaName.ToChar(), 1);
    cTextureHandle handle;
    handle.InitFromId(texId);
    mPaintTextures[typeId].Assign(&handle);
}

// 0x2a3290: ensures typeId's paint texture exists, expands its dirty rect, and triggers Redraw on its procedural texture.
void cNHoodTerrain::UpdatePaintTextureForType(uint8_t typeId, const NHoodTerrainRect *rect)
{
    if (!mPaintStrategies[typeId]) {
        CreatePaintTextureForType(typeId);
    }
    // ORIGINAL-BUG: mPaintStrategies[typeId] is dereferenced without bounds/null check (0x2a32d5).
    mPaintStrategies[typeId]->GrowDirty(rect);

    if (cIGZUnknown *const tex = mPaintTextures[typeId].Get()) {
        cRZAutoRefCount<cIProceduralTexture> procTex;
        tex->QueryInterface(cIProceduralTexture::kIid, procTex.AsPPVoid());
        // ORIGINAL-BUG: procTex is dereferenced without a null check after QueryInterface (0x2a3310).
        procTex->Redraw();
    }
}

// 0x2a31a0: updates every registered terrain paint type's alpha texture over rect.
void cNHoodTerrain::UpdatePaintTextures(const NHoodTerrainRect *rect)
{
    TerrainTypeIdVector types;
    mTerrain->GetTerrainTypeIds(&types);
    for (size_t i = 0; i < types.size(); ++i) {
        UpdatePaintTextureForType(types[i], rect);
    }
}

// ============================================================================
// Water & Skirt Scene Nodes
// ============================================================================

// 0x29d750: builds the neighbourhood water plane mesh (10-unit cells, culled to underwater tiles) and attaches it to node.
bool cNHoodTerrain::BuildWaterNode(cIShapeRefNode *node)
{
    cRZAutoRefCount<cIGeometryNode> geomNode;
    GZCOM()->GetClassObject(kGeometryNodeClass, kGeometryNodeIid, geomNode.AsPPVoid());
    if (!geomNode) return false;

    cRZAutoRefCount<cIIndexedMeshBuilder> meshBuilder;
    GZCOM()->GetClassObject(kIndexedMeshBuilderClass, cIIndexedMeshBuilder::kIid, meshBuilder.AsPPVoid());
    if (!meshBuilder) return false;

    geomNode->AddPart(static_cast<nGZSceneGraph::cIGeometryBuilder *>(meshBuilder.Get()));

    const float worldW = static_cast<float>(mTileWidth) * mCellSize;
    const float worldH = static_cast<float>(mTileHeight) * mCellSize;
    const int32_t cellsX = static_cast<int32_t>(std::floor((worldW + 10.0f - 1.0f) / 10.0f));
    const int32_t cellsY = static_cast<int32_t>(std::floor((worldH + 10.0f - 1.0f) / 10.0f));
    const int32_t vertsX = cellsX + 1;
    const int32_t vertsY = cellsY + 1;

    meshBuilder->Reset(false);
    meshBuilder->AddNormal(kDefaultUpNormal);

    for (int32_t row = 0; row < vertsY; ++row) {
        float yPos = static_cast<float>(row * 10);
        if (yPos > worldH) yPos = worldH;
        for (int32_t col = 0; col < vertsX; ++col) {
            float xPos = static_cast<float>(col * 10);
            if (xPos > worldW) xPos = worldW;
            const float pos[3] = {xPos, yPos, mWaterLevel};
            meshBuilder->AddPosition(pos);
            const float uv[2] = {xPos / mCellSize, yPos / mCellSize};
            meshBuilder->AddTexCoord(uv, 0);
        }
    }

    const int32_t triOffsets[2][3] = {{0, cellsX + 2, cellsX + 1}, {0, 1, cellsX + 2}};
    meshBuilder->SetGroupName("subset-NHoodWater");

    for (int32_t cy = 0; cy < cellsY; ++cy) {
        for (int32_t cx = 0; cx < cellsX; ++cx) {
            bool hasWater = false;
            for (uint32_t dx = 0; dx < 2; ++dx) {
                for (uint32_t dy = 0; dy < 2; ++dy) {
                    if (mTerrain->IsVertexUnderWater(static_cast<uint32_t>(cx) + dx, static_cast<uint32_t>(cy) + dy)) {
                        hasWater = true;
                        break;
                    }
                }
            }
            if (hasWater) {
                const int32_t base = cy * vertsX + cx;
                for (int32_t t = 0; t < 2; ++t) {
                    const uint32_t v0 = static_cast<uint32_t>(base + triOffsets[t][0]);
                    const uint32_t v1 = static_cast<uint32_t>(base + triOffsets[t][1]);
                    const uint32_t v2 = static_cast<uint32_t>(base + triOffsets[t][2]);
                    meshBuilder->MarkUnknown();
                    meshBuilder->AddPositionIndex(v0);
                    meshBuilder->AddPositionIndex(v1);
                    meshBuilder->AddPositionIndex(v2);
                    meshBuilder->AddNormalIndex(0);
                    meshBuilder->AddNormalIndex(0);
                    meshBuilder->AddNormalIndex(0);
                    meshBuilder->AddTexCoordIndex(v0, 0);
                    meshBuilder->AddTexCoordIndex(v1, 0);
                    meshBuilder->AddTexCoordIndex(v2, 0);
                    meshBuilder->CommitGroup();
                }
            }
        }
    }

    meshBuilder->Finish();

    cRZAutoRefCount<cIShape> shape;
    GZCOM()->GetClassObject(kShapeClass, cIShape::kIid, shape.AsPPVoid());
    if (!shape) return false;

    shape->AddPart(geomNode.Get(), 0);
    UpdateWaterMaterial();
    nGZSceneGraph::BindNamedBuilderItems("nhoodWaterMaterial", geomNode.Get(), shape.Get());
    node->AddShape(shape.Get());
    return true;
}

// 0x29d200: builds the 4-sided water-edge skirt box around the neighbourhood perimeter and attaches it to node.
bool cNHoodTerrain::BuildSkirtNode(cIShapeRefNode *node)
{
    cRZAutoRefCount<cIGeometryNode> geomNode;
    GZCOM()->GetClassObject(kGeometryNodeClass, kGeometryNodeIid, geomNode.AsPPVoid());
    if (!geomNode) return false;

    cRZAutoRefCount<cIIndexedMeshBuilder> meshBuilder;
    GZCOM()->GetClassObject(kIndexedMeshBuilderClass, cIIndexedMeshBuilder::kIid, meshBuilder.AsPPVoid());
    if (!meshBuilder) return false;

    geomNode->AddPart(static_cast<nGZSceneGraph::cIGeometryBuilder *>(meshBuilder.Get()));

    const float worldW = static_cast<float>(mTileWidth) * mCellSize;
    const float worldH = static_cast<float>(mTileHeight) * mCellSize;
    const float corners[4][3] = {
        {0.0f, 0.0f, mWaterLevel},
        {0.0f, worldH, mWaterLevel},
        {worldW, worldH, mWaterLevel},
        {worldW, 0.0f, mWaterLevel},
    };

    meshBuilder->Reset(false);
    meshBuilder->SetGroupName("subset0");

    for (uint32_t side = 0; side < 4; ++side) {
        const uint32_t base = side * 4;
        for (uint32_t j = 0; j < 2; ++j) {
            const uint32_t cornerIdx = (side + j) & 3u;
            const float topPos[3] = {corners[cornerIdx][0], corners[cornerIdx][1], corners[cornerIdx][2]};
            const float u = (kSkirtUseXAxis[side] == 0) ? topPos[1] : topPos[0];
            const float topUv[2] = {u, topPos[2]};
            meshBuilder->AddPosition(topPos);
            meshBuilder->AddTexCoord(topUv, 0);

            const float botPos[3] = {topPos[0], topPos[1], 0.0f};
            const float botUv[2] = {u, 0.0f};
            meshBuilder->AddPosition(botPos);
            meshBuilder->AddTexCoord(botUv, 0);
        }

        meshBuilder->MarkUnknown();
        meshBuilder->AddPositionIndex(base);
        meshBuilder->AddPositionIndex(base + 3);
        meshBuilder->AddPositionIndex(base + 1);
        meshBuilder->AddTexCoordIndex(base, 0);
        meshBuilder->AddTexCoordIndex(base + 3, 0);
        meshBuilder->AddTexCoordIndex(base + 1, 0);
        meshBuilder->CommitGroup();

        meshBuilder->MarkUnknown();
        meshBuilder->AddPositionIndex(base);
        meshBuilder->AddPositionIndex(base + 2);
        meshBuilder->AddPositionIndex(base + 3);
        meshBuilder->AddTexCoordIndex(base, 0);
        meshBuilder->AddTexCoordIndex(base + 2, 0);
        meshBuilder->AddTexCoordIndex(base + 3, 0);
        meshBuilder->CommitGroup();
    }

    meshBuilder->Finish();

    cRZAutoRefCount<cIShape> shape;
    GZCOM()->GetClassObject(kShapeClass, cIShape::kIid, shape.AsPPVoid());
    if (!shape) return false;

    shape->AddPart(geomNode.Get(), 0);
    nGZSceneGraph::BindNamedBuilderItems("waterEdgeBoxMaterial", geomNode.Get(), shape.Get());
    node->AddShape(shape.Get());
    node->SetLayerTag(kSkirtLayerTag);
    return true;
}

// ============================================================================
// Lot Outlines & Highlights
// ============================================================================

// 0x29cf20: builds a 2x2 unit quad outline centered at vertex (x, y) elevated by heightOffset.
void cNHoodTerrain::BuildOutlinePoint(cIIndexedMeshBuilder *mesh, uint32_t x, uint32_t y, float heightOffset, uint8_t)
{
    mesh->Reset(false);
    mesh->SetGroupName("subset0");

    // Original writes {0,0}, {1,0}, {0,1}, {1,0} (note: fourth UV is {1,0} at 0x29cfa5).
    const float uvs[4][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 0.0f}};
    for (uint32_t i = 0; i < 4; ++i) {
        mesh->AddTexCoord(uvs[i], 0);
    }

    const uint32_t idx = mVertexWidth * y + x;
    const Vec3 &pt = mPositions[idx];
    const Vec3 &norm = mNormals[idx];
    const float z = pt.v[2] + heightOffset;

    const float p0[3] = {pt.v[0] - 1.0f, pt.v[1] - 1.0f, z};
    mesh->AddPosition(p0);
    // Original omits AddNormal after vertex 0 (0x29d00f..0x29d012) and calls AddNormal after vertices 1, 2, 3.
    const float p1[3] = {pt.v[0] + 1.0f, pt.v[1] - 1.0f, z};
    mesh->AddPosition(p1);
    mesh->AddNormal(norm.v);
    const float p2[3] = {pt.v[0] - 1.0f, pt.v[1] + 1.0f, z};
    mesh->AddPosition(p2);
    mesh->AddNormal(norm.v);
    const float p3[3] = {pt.v[0] + 1.0f, pt.v[1] + 1.0f, z};
    mesh->AddPosition(p3);
    mesh->AddNormal(norm.v);

    mesh->MarkUnknown();
    mesh->AddPositionIndex(0);
    mesh->AddPositionIndex(1);
    mesh->AddPositionIndex(2);
    mesh->AddNormalIndex(0);
    mesh->AddNormalIndex(0);
    mesh->AddNormalIndex(0);
    mesh->AddTexCoordIndex(0, 0);
    mesh->AddTexCoordIndex(1, 0);
    mesh->AddTexCoordIndex(2, 0);
    mesh->CommitGroup();

    mesh->MarkUnknown();
    mesh->AddPositionIndex(3);
    mesh->AddPositionIndex(2);
    mesh->AddPositionIndex(1);
    mesh->AddNormalIndex(0);
    mesh->AddNormalIndex(0);
    mesh->AddNormalIndex(0);
    mesh->AddTexCoordIndex(3, 0);
    mesh->AddTexCoordIndex(2, 0);
    mesh->AddTexCoordIndex(1, 0);
    mesh->CommitGroup();

    mesh->Finish();
}

// 0x29c8d0: builds a 2-unit-wide ribbon outline along a degenerate horizontal or vertical line rect.
void cNHoodTerrain::BuildOutlineLine(cIIndexedMeshBuilder *mesh, const NHoodTerrainRect *rect, float heightOffset,
                                     uint8_t)
{
    mesh->Reset(false);
    mesh->SetGroupName("subset0");

    const float dx = (rect->maxX == rect->minX) ? 1.0f : 0.0f;
    const float dy = (rect->maxY == rect->minY) ? 1.0f : 0.0f;
    const float uv[2] = {0.5f, 0.5f};
    mesh->AddTexCoord(uv, 0);

    const uint32_t minX = static_cast<uint32_t>(rect->minX);
    const uint32_t minY = static_cast<uint32_t>(rect->minY);
    const uint32_t maxX = static_cast<uint32_t>(rect->maxX);
    const uint32_t maxY = static_cast<uint32_t>(rect->maxY);

    for (uint32_t y = minY; y <= maxY; ++y) {
        for (uint32_t x = minX; x <= maxX; ++x) {
            const uint32_t idx = mVertexWidth * y + x;
            const Vec3 &pt = mPositions[idx];
            const Vec3 &norm = mNormals[idx];
            const float z = pt.v[2] + heightOffset;

            const float p0[3] = {pt.v[0] - dx, pt.v[1] + dy, z};
            mesh->AddPosition(p0);
            mesh->AddNormal(norm.v);

            const float p1[3] = {pt.v[0] + dx, pt.v[1] - dy, z};
            mesh->AddPosition(p1);
            mesh->AddNormal(norm.v);
        }
    }

    uint32_t step = 0;
    for (uint32_t y = minY; y <= maxY; ++y) {
        for (uint32_t x = minX; x <= maxX; ++x) {
            if (x < maxX || y < maxY) {
                const uint32_t base = step * 2;
                mesh->MarkUnknown();
                mesh->AddPositionIndex(base);
                mesh->AddPositionIndex(base + 1);
                mesh->AddPositionIndex(base + 2);
                mesh->AddNormalIndex(base);
                mesh->AddNormalIndex(base + 1);
                mesh->AddNormalIndex(base + 2);
                mesh->AddTexCoordIndex(0, 0);
                mesh->AddTexCoordIndex(0, 0);
                mesh->AddTexCoordIndex(0, 0);
                mesh->CommitGroup();

                mesh->MarkUnknown();
                mesh->AddPositionIndex(base + 3);
                mesh->AddPositionIndex(base + 2);
                mesh->AddPositionIndex(base + 1);
                mesh->AddNormalIndex(base + 3);
                mesh->AddNormalIndex(base + 2);
                mesh->AddNormalIndex(base + 1);
                mesh->AddTexCoordIndex(0, 0);
                mesh->AddTexCoordIndex(0, 0);
                mesh->AddTexCoordIndex(0, 0);
                mesh->CommitGroup();
            }
            ++step;
        }
    }

    mesh->Finish();
}

// 0x29cbd0: builds a gridded terrain-conforming outline mesh over rect with UV rotation 0..3.
void cNHoodTerrain::BuildOutlineRect(cIIndexedMeshBuilder *mesh, const NHoodTerrainRect *rect, float heightOffset,
                                     uint8_t rotation)
{
    mesh->Reset(false);
    mesh->SetGroupName("subset0");

    const uint32_t minX = static_cast<uint32_t>(rect->minX);
    const uint32_t minY = static_cast<uint32_t>(rect->minY);
    const uint32_t maxX = static_cast<uint32_t>(rect->maxX);
    const uint32_t maxY = static_cast<uint32_t>(rect->maxY);
    const int32_t spanX = static_cast<int32_t>(maxX - minX);
    const int32_t spanY = static_cast<int32_t>(maxY - minY);
    const uint32_t rowStride = static_cast<uint32_t>(spanX + 1);
    const uint32_t triOffsets[2][3] = {{0, rowStride + 1, rowStride}, {0, 1, rowStride + 1}};

    const float du = 1.0f / static_cast<float>(spanX);
    const float dv = 1.0f / static_cast<float>(spanY);

    float v = 0.0f;
    for (uint32_t y = minY; y <= maxY; ++y) {
        float u = 0.0f;
        for (uint32_t x = minX; x <= maxX; ++x) {
            const uint32_t idx = mVertexWidth * y + x;
            const Vec3 &pt = mPositions[idx];
            const float pos[3] = {pt.v[0], pt.v[1], pt.v[2] + heightOffset};
            mesh->AddPosition(pos);
            mesh->AddNormal(mNormals[idx].v);

            float uv[2] = {0.0f, 0.0f};
            switch (rotation) {
            case 0:
                uv[0] = u;
                uv[1] = v;
                break;
            case 1:
                uv[0] = v;
                uv[1] = u;
                break;
            case 2:
                uv[0] = static_cast<float>(spanX) - u;
                uv[1] = static_cast<float>(spanY) - v;
                break;
            case 3:
                uv[0] = static_cast<float>(spanY) - v;
                uv[1] = static_cast<float>(spanX) - u;
                break;
            default:
                break;
            }
            mesh->AddTexCoord(uv, 0);

            if (x > minX && y > minY) {
                const uint32_t cellBase = (y - minY - 1) * rowStride + (x - minX - 1);
                for (uint32_t t = 0; t < 2; ++t) {
                    const uint32_t v0 = cellBase + triOffsets[t][0];
                    const uint32_t v1 = cellBase + triOffsets[t][1];
                    const uint32_t v2 = cellBase + triOffsets[t][2];
                    mesh->MarkUnknown();
                    mesh->AddPositionIndex(v0);
                    mesh->AddPositionIndex(v1);
                    mesh->AddPositionIndex(v2);
                    mesh->AddNormalIndex(v0);
                    mesh->AddNormalIndex(v1);
                    mesh->AddNormalIndex(v2);
                    mesh->AddTexCoordIndex(v0, 0);
                    mesh->AddTexCoordIndex(v1, 0);
                    mesh->AddTexCoordIndex(v2, 0);
                    mesh->CommitGroup();
                }
            }
            u += du;
        }
        v += dv;
    }

    mesh->Finish();
}

// 0x29c170: appends one 2-triangle highlight quad covering cell (x, y) and advances *vertexCount by 4.
void cNHoodTerrain::AppendHighlightQuad(uint32_t x, uint32_t y, float heightOffset, uint32_t *vertexCount,
                                        cIIndexedMeshBuilder *mesh)
{
    const uint32_t base = *vertexCount;
    for (uint32_t i = 0; i < 4; ++i) {
        const uint32_t idx = (y + kHighlightQuadDy[i]) * mVertexWidth + (x + kHighlightQuadDx[i]);
        const Vec3 &pt = mPositions[idx];
        const float pos[3] = {pt.v[0], pt.v[1], pt.v[2] + heightOffset};
        mesh->AddPosition(pos);
        mesh->AddNormal(mNormals[idx].v);
    }

    for (uint32_t t = 0; t < 2; ++t) {
        const uint32_t c0 = kHighlightQuadTris[t][0];
        const uint32_t c1 = kHighlightQuadTris[t][1];
        const uint32_t c2 = kHighlightQuadTris[t][2];
        mesh->MarkUnknown();
        mesh->AddPositionIndex(base + c0);
        mesh->AddPositionIndex(base + c1);
        mesh->AddPositionIndex(base + c2);
        mesh->AddNormalIndex(base + c0);
        mesh->AddNormalIndex(base + c1);
        mesh->AddNormalIndex(base + c2);
        mesh->AddTexCoordIndex(c0, 0);
        mesh->AddTexCoordIndex(c1, 0);
        mesh->AddTexCoordIndex(c2, 0);
        mesh->CommitGroup();
    }

    *vertexCount += 4;
}

// 0x2a2430: finds or creates a 12-material highlight set in mOutlineMaterials for baseName; returns index or -1.
int32_t cNHoodTerrain::FindOrCreateOutlineMaterialSet(const cRZString *baseName)
{
    for (size_t i = 0; i < mOutlineMaterials.size(); ++i) {
        if (mOutlineMaterials[i].mBaseName.mString == baseName->mString) {
            return static_cast<int32_t>(i);
        }
    }

    mOutlineMaterials.emplace_back();
    NHoodOutlineMaterialSet &matSet = mOutlineMaterials.back();
    matSet.mBaseName.mString = baseName->mString;
    matSet.mMaterialNames.resize(12);
    matSet.mMaterials.resize(12);

    auto *const matMgr = static_cast<cIMaterialManager *>(GetCachedQueriedObject());
    if (!matMgr) return -1;

    for (size_t i = 0; i < 12; ++i) {
        cRZAutoRefCount<cIMaterialDefinition> matDef;
        GZCOM()->GetClassObject(kMaterialDefClass, cIMaterialDefinition::kIid, matDef.AsPPVoid());

        matSet.mMaterialNames[i].mString = "m_" + baseName->mString + kOutlineMaterialSuffixes[i];
        // ORIGINAL-BUG: matDef is dereferenced without a null check after GetClassObject (0x2a2755).
        matDef->SetMaterialName(matSet.mMaterialNames[i].ToChar());
        matDef->SetMaterialType("NHoodTerrainOutlineHighlightMaterial");

        cRZString texName;
        texName.mString = baseName->mString + "-" + kOutlineMaterialSuffixes[i];
        matDef->SetProperty("texture", texName.ToChar());

        const uint32_t handle = matMgr->AddMaterial(matDef.Get(), 2);
        ShapeMaterialHandle next(handle);
        matSet.mMaterials[i].Assign(next);
    }

    return static_cast<int32_t>(mOutlineMaterials.size()) - 1;
}

} // namespace nTSSG
