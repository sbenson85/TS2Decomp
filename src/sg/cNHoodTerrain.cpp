// nTSSG::cNHoodTerrain (lanes 261212s & 261212u, world-lot WL-NTc/WL-NTd): class layout, lifecycle, all 5 vtables,
// and public/scene helpers (mesh/paint/water/skirt/outline builders live in src/sg/cNHoodTerrainBuild.cpp).
#include "sg/cNHoodTerrain.h"

#include "app/AppDebugger.h" // AllocateListNodes, ListHeader, DestroyStringListNodes
#include "app/AppInit.h"     // GetAppOptionList
#include "compgeom/Rigid.h" // Dot87
#include "gz/CommandParser.h" // FormatDecimal
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZString.h"
#include "ifaces/cILotImposterDisplay.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighborhood.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject (material manager), GetMaterialParserCached
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cGZAllocatorService.h" // FreeThroughAllocatorService
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "sg/SGTreeCode.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/TerrainIniFiles.h" // terrainini::PathNode, terrainini::ReadText
#include "sg/cBoundingVolumeBuilder.h"
#include "sg/cCompactorBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cLotImposterDisplay.h" // LotEntry
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cMaterialParser.h"
#include "sg/cOverlayNode.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSSGSystem.h"            // cITSSGSystem
#include "sg/cTerrainOverlayGeometry.h" // cNHoodTerrainOverlayGeometry
#include "ts/cTSNHoodTerrain.h"
#include "ts/nTSSGNHoodOccupantManagerTerrain.h" // BuildNHoodTerrainMesh

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <new>

namespace nTSSG {

using nGZSceneGraph::cIBoundingVolumeBuilder;
using nGZSceneGraph::cICompactorBuilder;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIMaterialManager;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cIViewerRefNodeRecursive;
using nGZSceneGraph::ShapeMaterialHandle;

// ---- Layout static_asserts (every member and shared cNHoodTerrainGeometry offset) ----
static_assert(sizeof(cNHoodTerrain) == cNHoodTerrain::kSize, "cNHoodTerrain size (0x20c)");
static_assert(offsetof(cNHoodTerrain, mInitialized) == 0x18 && offsetof(cNHoodTerrain, mCellSize) == 0x1c &&
                  offsetof(cNHoodTerrain, mWaterLevel) == 0x20 && offsetof(cNHoodTerrain, mVertexWidth) == 0x24 &&
                  offsetof(cNHoodTerrain, mVertexHeight) == 0x28 && offsetof(cNHoodTerrain, mTileWidth) == 0x2c &&
                  offsetof(cNHoodTerrain, mTileHeight) == 0x30 && offsetof(cNHoodTerrain, mRowTriangleStride) == 0x34 &&
                  offsetof(cNHoodTerrain, mChunkWidth) == 0x38 && offsetof(cNHoodTerrain, mChunkHeight) == 0x3c &&
                  offsetof(cNHoodTerrain, mLevelSubsetCount) == 0x40 &&
                  offsetof(cNHoodTerrain, mTriVertexOffsets) == 0x44 &&
                  offsetof(cNHoodTerrain, mPaintTextureWidth) == 0x5c &&
                  offsetof(cNHoodTerrain, mPaintTextureHeight) == 0x60,
              "cNHoodTerrain grid metrics");
static_assert(offsetof(cNHoodTerrain, mSceneInFrame) == 0x64 && offsetof(cNHoodTerrain, mDirty) == 0x65 &&
                  offsetof(cNHoodTerrain, mWaterVisible) == 0x66 &&
                  offsetof(cNHoodTerrain, mReflectionEnabled) == 0x67 &&
                  offsetof(cNHoodTerrain, mRegisteredReflectionListener) == 0x68 &&
                  offsetof(cNHoodTerrain, mMessageIds) == 0x6c && offsetof(cNHoodTerrain, mTerrain) == 0x74,
              "cNHoodTerrain flags and terrain ref");
static_assert(offsetof(cNHoodTerrain, mPositions) == 0x78 && offsetof(cNHoodTerrain, mNormals) == 0x84 &&
                  offsetof(cNHoodTerrain, mTexCoords) == 0x90 && offsetof(cNHoodTerrain, mSubsets) == 0x9c &&
                  offsetof(cNHoodTerrain, mSubsetNames) == 0xa8 && offsetof(cNHoodTerrain, mLevelSubsets) == 0xc8 &&
                  offsetof(cNHoodTerrain, mSubsetMap) == 0xec && offsetof(cNHoodTerrain, mTriangleSubsets) == 0x10c &&
                  offsetof(cNHoodTerrain, mTriangleFlags) == 0x118 && offsetof(cNHoodTerrain, mVariantGrid) == 0x124 &&
                  offsetof(cNHoodTerrain, mVariantGridWidth) == 0x130 &&
                  offsetof(cNHoodTerrain, mVariantGridHeight) == 0x134,
              "cNHoodTerrain geometry containers");
static_assert(offsetof(cNHoodTerrain, mPaintMaterials) == 0x138 &&
                  offsetof(cNHoodTerrain, mPaintStrategies) == 0x158 &&
                  offsetof(cNHoodTerrain, mPaintTextures) == 0x164 &&
                  offsetof(cNHoodTerrain, mWaterMaterial) == 0x170 && offsetof(cNHoodTerrain, mBuilders) == 0x174 &&
                  offsetof(cNHoodTerrain, mCompactor) == 0x184 && offsetof(cNHoodTerrain, mTerrainNode) == 0x188 &&
                  offsetof(cNHoodTerrain, mLevelShapeRefNodes) == 0x18c &&
                  offsetof(cNHoodTerrain, mLightingNode) == 0x19c &&
                  offsetof(cNHoodTerrain, mLightingImposterNode) == 0x1a0 &&
                  offsetof(cNHoodTerrain, mLevelGeometryNodes) == 0x1a4 &&
                  offsetof(cNHoodTerrain, mWaterNode) == 0x1b4 &&
                  offsetof(cNHoodTerrain, mWaterShapeRefNode) == 0x1b8 &&
                  offsetof(cNHoodTerrain, mReflectionNode) == 0x1bc &&
                  offsetof(cNHoodTerrain, mLotTerrainNodes) == 0x1c0 &&
                  offsetof(cNHoodTerrain, mOverlayNodes) == 0x1e0 &&
                  offsetof(cNHoodTerrain, mOutlineMaterials) == 0x1e8 && offsetof(cNHoodTerrain, mBound) == 0x1f4,
              "cNHoodTerrain scene and material members");

// Unify cNHoodTerrain offsets with cNHoodTerrainGeometry (src/sg/cNHoodTerrainGeometryBuilder.h).
static_assert(offsetof(cNHoodTerrain, mLevelSubsetCount) == offsetof(cNHoodTerrainGeometry, mLevelSubsetCount) &&
                  offsetof(cNHoodTerrain, mPositions) == offsetof(cNHoodTerrainGeometry, mPositions) &&
                  offsetof(cNHoodTerrain, mNormals) == offsetof(cNHoodTerrainGeometry, mNormals) &&
                  offsetof(cNHoodTerrain, mTexCoords) == offsetof(cNHoodTerrainGeometry, mTexCoords) &&
                  offsetof(cNHoodTerrain, mSubsets) == offsetof(cNHoodTerrainGeometry, mSubsets) &&
                  offsetof(cNHoodTerrain, mLevelSubsets) == offsetof(cNHoodTerrainGeometry, mLevelSubsets) &&
                  offsetof(cNHoodTerrain, mSubsetMap) == offsetof(cNHoodTerrainGeometry, mSubsetMap),
              "cNHoodTerrain matches cNHoodTerrainGeometry view");

namespace {

// Message IDs handled by DoMessage (registered in ctor).
constexpr uint32_t kMsgVertexHeightChanged = 0x6c09445c;
constexpr uint32_t kMsgHideTriangle = 0x2bfb06fa;
constexpr uint32_t kMsgShowTriangle = 0x0bfb0707;
constexpr uint32_t kMsgTerrainTypeChanged = 0xac3a02d9;
constexpr uint32_t kMsgWaterReflectionOption = 0xccbb504f;

// COM class / service / interface IDs.
constexpr uint32_t kMessageTargetIid = 0x452294aa;
constexpr uint32_t kSettingsServiceId = 0x0ac1887e;
constexpr uint32_t kMessage2StandardIid = 0x65297976;
constexpr uint32_t kTransformNodeClass = 0x65246462;
constexpr uint32_t kTransformNodeIid = 0xe51c10f5;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kShapeClass = 0xfc6eb1f7;
constexpr uint32_t kGeometryNodeClass = 0x7ba3838c;
constexpr uint32_t kGeometryNodeIid = 0x5ba38381;
constexpr uint32_t kIndexedMeshBuilderClass = 0x9bffc10d;
constexpr uint32_t kBoundingVolumeBuilderClass = 0x1cfeceb8;
constexpr uint32_t kCompactorBuilderClass = 0xdcdda078;
constexpr uint32_t kMaterialDefClass = 0x49596978;
constexpr uint32_t kReflectionViewerClass = 0x0c152b8e;
constexpr uint32_t kReflectionViewerIid = 0x0c152b84;
constexpr uint32_t kRenderTunablesOptionId = 0x4c4f2aeb;

constexpr uint32_t kDefaultVariantGridSize = 4;
constexpr uint32_t kOutlineTreeFlag = 0x15;
constexpr uint32_t kTerrainTreeFlag = 0x16;
constexpr uint16_t kTerrainShapeFlags = 0x80;
constexpr uint32_t kWaterPriority = 999;
constexpr uint32_t kReflectionPlaneFlags = 5;
constexpr uint32_t kReflectionRenderType = 2;
constexpr uint32_t kOverlayManagerIndexA = 5;
constexpr uint32_t kOverlayManagerIndexB = 6;
constexpr uint32_t kHighlightSubsetCount = 12;

constexpr float kHalf = 0.5f;
constexpr float kRoundBias = 12582912.0f; // 1.5 * 2^23
constexpr uint32_t kRoundBiasBits = 0x4b400000u;

constexpr nGZCompGeom::Vec3 kDefaultUpNormal{0.0f, 0.0f, 1.0f};

constexpr const char *kHighlightSubsetNames[kHighlightSubsetCount] = {
    "subset0", "subset1", "subset2", "subset3", "subset4",  "subset5",
    "subset6", "subset7", "subset8", "subset9", "subset10", "subset11",
};

constexpr float kHighlightCornerU[4] = {0.0f, 0.0f, 1.0f, 1.0f};
constexpr float kHighlightCornerV[4] = {0.0f, 1.0f, 1.0f, 0.0f};

// Matches the original floor-to-uint32 rounding in GetHeight (0x2a0660) and GetNormal (0x2a1ac0).
uint32_t FloorToGridIndex(float value)
{
    const float biased = (value - kHalf) + kRoundBias;
    uint32_t bits = 0;
    std::memcpy(&bits, &biased, sizeof(bits));
    int32_t index = static_cast<int32_t>(bits - kRoundBiasBits);
    const int32_t next = index + 1;
    if (static_cast<float>(next) == value) index = next;
    return static_cast<uint32_t>(index);
}

cISceneManager *AcquireSceneManager()
{
    auto *const system = static_cast<cITSSGSystem *>(GetCachedStateService());
    auto *const scene = static_cast<cISceneManager *>(system->GetSceneManager());
    if (scene) scene->AddRef();
    return scene;
}

} // namespace

// 0x2a00c0 (__cdecl): COM director factory; returns the cINHoodTerrain face (+8), uncounted.
cINHoodTerrain *__cdecl cNHoodTerrain::Create()
{
    cNHoodTerrain *const terrain = ::new (std::nothrow) cNHoodTerrain();
    return terrain ? static_cast<cINHoodTerrain *>(terrain) : nullptr;
}

// 0x29a5f0: initializes all members and registers the 4 message IDs.
cNHoodTerrain::cNHoodTerrain()
{
    mMessageIds.insert(kMsgVertexHeightChanged);
    mMessageIds.insert(kMsgHideTriangle);
    mMessageIds.insert(kMsgShowTriangle);
    mMessageIds.insert(kMsgTerrainTypeChanged);
}

// 0x29b400 (deleting 0x29bb00): shuts down, then destroys all members in reverse order.
cNHoodTerrain::~cNHoodTerrain() noexcept
{
    cNHoodTerrain::Shutdown();
    for (cSubset *subset : mSubsets) {
        if (subset) subset->Release();
    }
    mSubsets.clear();
    for (NHoodPaintStrategyBase *strategy : mPaintStrategies) {
        if (strategy) strategy->Release();
    }
    mPaintStrategies.clear();
}

// 0x2a1ef0 (+8/+12/+16/+20 adjustor thunks 0x2a1f47, 0x2a1f5f, 0x2a1f4f, 0x2a1f57).
bool cNHoodTerrain::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cITSEffectMap::kIid) {
        *out = static_cast<cITSEffectMap *>(this);
    } else if (riid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else if (riid == cINHoodTerrain::kIid) {
        *out = static_cast<cINHoodTerrain *>(this);
    } else {
        return cRZUnknown::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

// 0x2a1f70 (__cdecl): reads TextureVariantGridSize from [NHoodTerrainRenderTunables] in app option ini paths.
void __cdecl cNHoodTerrain::LoadRenderTunables()
{
    cRZString value;
    cRZIniFile ini;
    cRZString path;
    bool loadedAny = false;

    appdebugger::ListHeader list{nullptr, 0};
    auto *const sentinel = static_cast<terrainini::PathNode *>(appdebugger::AllocateListNodes(1, 0));
    sentinel->mNext = sentinel;
    sentinel->mPrev = sentinel;
    list.mHead = sentinel;
    appinit::GetAppOptionList(kRenderTunablesOptionId, &list, 1, 0, 0xffffffffu);

    if (sentinel->mNext != sentinel) {
        terrainini::PathNode *cursor = sentinel;
        do {
            terrainini::PathNode *const node = cursor->mPrev;
            path.mString.assign(node->mText.c_str());
            if (cRZFile::PathExists(*path.AsInterface())) {
                loadedAny = true;
                ini.SetPath(*path.AsInterface());
                if (terrainini::ReadText(&ini, "NHoodTerrainRenderTunables", "TextureVariantGridSize", value)) {
                    ts2_rva_ffa400 = static_cast<uint32_t>(StringKeyParser::ParseNumber(value.ToChar()));
                } else {
                    ts2_rva_ffa400 = kDefaultVariantGridSize;
                }
            }
            cursor = node;
        } while (cursor != sentinel->mNext);
        if (loadedAny) ts2_rva_10d8e20 = 1;
    }

    appdebugger::DestroyStringListNodes(&list, list.mHead);
    FreeThroughAllocatorService(list.mHead, 1);
}

// 0x2a0880 (slot 3): loads render tunables once, subscribes messages, marks initialized.
bool cNHoodTerrain::Init()
{
    if (!ts2_rva_10d8e20) LoadRenderTunables();
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mInitialized = true;
    return true;
}

// 0x2a2930: removes all lot terrain nodes from the scene manager and clears mLotTerrainNodes.
void cNHoodTerrain::ClearLotTerrainNodes()
{
    auto *const scene = static_cast<cISceneManager *>(GetCachedSceneManager());
    if (!scene) return;
    for (auto &entry : mLotTerrainNodes) {
        scene->RemoveNode(entry.second.Get());
    }
    mLotTerrainNodes.clear();
}

// 0x2a2ed0: removes terrain/water/overlay nodes from the scene frame, tears down shapes, builders, and overlays.
void cNHoodTerrain::TearDownScene()
{
    if (mSceneInFrame) {
        cRZAutoRefCount<cISceneManager> scene;
        *scene.AsPPVoid() = AcquireSceneManager();
        scene->RemoveNodeFromFrame(mTerrainNode.Get(), 0);
        if (mWaterNode) scene->RemoveNodeFromFrame(mWaterNode.Get(), 0);
        if (mOverlayNodes[0]) {
            scene->RemoveNodeFromFrame(static_cast<cICompositionTreeNode *>(mOverlayNodes[0]->GetNode()), 0);
        }
        if (mOverlayNodes[1]) {
            scene->RemoveNodeFromFrame(static_cast<cICompositionTreeNode *>(mOverlayNodes[1]->GetNode()), 0);
        }
        mSceneInFrame = false;
    }

    for (uint32_t i = 0; i < kLevelCount; ++i) {
        if (mLevelGeometryNodes[i]) {
            mLevelGeometryNodes[i]->ClearParts();
        }
        mLevelShapeRefNodes[i].Assign(nullptr);
        mLevelGeometryNodes[i].Assign(nullptr);
        mBuilders[i].Assign(nullptr);
    }
    mLightingNode.Assign(nullptr);
    mLightingImposterNode.Assign(nullptr);
    mTerrainNode.Assign(nullptr);
    mCompactor.Assign(nullptr);
    mWaterNode.Assign(nullptr);
    for (uint32_t i = 0; i < 2; ++i) {
        if (mOverlayNodes[i]) {
            mOverlayNodes[i]->Shutdown();
            mOverlayNodes[i].Assign(nullptr);
        }
    }
}

// 0x2a2c50 (slot 4): unregisters reflection listener & messages, clears scene, geometry, subsets, paints, terrain ref.
bool cNHoodTerrain::Shutdown()
{
    if (!mInitialized) return true;

    if (mRegisteredReflectionListener) {
        cRZAutoRefCount<cIGZPropertyManagerString> settings;
        if (cIGZFrameWork *const fw = RZFramework()) {
            fw->GetSystemService(kSettingsServiceId, cIGZPropertyManagerString::kIid, settings.AsPPVoid());
        }
        // ORIGINAL-BUG: settings is dereferenced without a null check (0x2a2cc0).
        settings->RemoveAllNotifications(static_cast<cIGZMessageTarget2 *>(this));
        mRegisteredReflectionListener = false;
    }

    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    ClearLotTerrainNodes();
    TearDownScene();

    mPositions.clear();
    mNormals.clear();
    mTexCoords.clear();
    mSubsetMap.clear();

    for (cSubset *subset : mSubsets) {
        if (subset) subset->Release();
    }
    mSubsets.clear();
    mSubsetNames.clear();
    mTriangleFlags.clear();
    mTriangleSubsets.clear();
    mPaintMaterials.clear();

    for (NHoodPaintStrategyBase *strategy : mPaintStrategies) {
        if (strategy) strategy->ReleaseRefs();
    }
    for (NHoodPaintStrategyBase *strategy : mPaintStrategies) {
        if (strategy) strategy->Release();
    }
    mPaintStrategies.clear();
    mPaintTextures.clear();
    mWaterMaterial.Release();
    mTerrain.Assign(nullptr);
    mInitialized = false;
    return true;
}

// 0x2a1df0 (slot 5): fetches neighborhood & terrain, sets up grid, updates heights, builds paint materials & scene.
void cNHoodTerrain::Load()
{
    auto *const globals = TSGlobals();
    cRZAutoRefCount<ifaces::cITSNeighborhood> neighborhood;
    neighborhood.Assign(As<ifaces::cITSNeighborhood>(globals->GetNeighborhood()));
    mTerrain.Assign(static_cast<cITSNHoodTerrain *>(globals->GetNeighborhoodTerrain()));

    // ORIGINAL-BUG: mTerrain and neighborhood are dereferenced without null checks (0x2a1e67..0x2a1e95).
    mTerrain->RebuildDerivedMaps();
    mCellSize = neighborhood->GetTerrainCellSize();
    mWaterLevel = mTerrain->GetWaterLevel();
    const uint32_t width = neighborhood->GetTerrainWidth();
    const uint32_t height = neighborhood->GetTerrainHeight();

    SetupGrid(width + 1, height + 1);
    cNHoodTerrain::UpdateHeights();
    BuildPaintMaterials();
    BuildScene();
}

// 0x2a23e0 (slot 6): copies every vertex height from mTerrain into mPositions and marks dirty.
void cNHoodTerrain::UpdateHeights()
{
    for (uint32_t y = 0; y < mVertexHeight; ++y) {
        for (uint32_t x = 0; x < mVertexWidth; ++x) {
            const float h = mTerrain->GetHeightAt(x, y);
            cNHoodTerrain::SetVertexHeight(x, y, h);
        }
    }
}

// 0x2a0640 (slot 7) eax-ignored: returns width and height in vertices.
void cNHoodTerrain::GetGridSize(uint32_t *width, uint32_t *height)
{
    *width = mVertexWidth;
    *height = mVertexHeight;
}

// 0x2a0410 (slot 8) eax-ignored: returns position vector at vertex (x, y).
void cNHoodTerrain::GetPoint(uint32_t x, uint32_t y, nGZCompGeom::Vec3 *out)
{
    // ORIGINAL-BUG: x/y are not bounds-checked against mVertexWidth/mVertexHeight (0x2a0410).
    const Vec3 &p = mPositions[mVertexWidth * y + x];
    out->x = p.v[0];
    out->y = p.v[1];
    out->z = p.v[2];
}

// 0x2a0330 (slot 9) eax-ignored: returns normal at vertex (x, y), or {0, 0, 1} if out of range.
void cNHoodTerrain::GetNormal(uint32_t x, uint32_t y, nGZCompGeom::Vec3 *out)
{
    if (x < mVertexWidth && y < mVertexHeight) {
        const Vec3 &n = mNormals[mVertexWidth * y + x];
        out->x = n.v[0];
        out->y = n.v[1];
        out->z = n.v[2];
        return;
    }
    *out = kDefaultUpNormal;
}

// 0x2a2b70 (slot 10): sets vertex height at (x, y) and marks terrain dirty.
void cNHoodTerrain::SetVertexHeight(uint32_t x, uint32_t y, float height)
{
    // ORIGINAL-BUG: x/y are not bounds-checked against mVertexWidth/mVertexHeight (0x2a2b70).
    mPositions[mVertexWidth * y + x].v[2] = height;
    mDirty = true;
}

// 0x29bd30 (slot 11): adds a lot's terrain mesh (from lot imposter display or fallback outline) to the scene.
uint32_t cNHoodTerrain::AddLotTerrain(const NHoodTerrainRect *rect, float heightOffset, const cIGZString *materialName,
                                      uint32_t lotId)
{
    const int32_t maxW = static_cast<int32_t>(mTileWidth);
    const int32_t maxH = static_cast<int32_t>(mTileHeight);
    if (rect->maxX < 0 || rect->minX > maxW || rect->maxY < 0 || rect->minY > maxH) return 0;

    NHoodTerrainRect clamped;
    clamped.minX = rect->minX > 0 ? rect->minX : 0;
    clamped.minY = rect->minY > 0 ? rect->minY : 0;
    clamped.maxX = rect->maxX < maxW ? rect->maxX : maxW;
    clamped.maxY = rect->maxY < maxH ? rect->maxY : maxH;
    if (clamped.minX > clamped.maxX || clamped.minY > clamped.maxY) return 0;

    uint32_t key = 1;
    while (mLotTerrainNodes.find(key) != mLotTerrainNodes.end()) {
        ++key;
    }

    cRZAutoRefCount<cIShapeRefNode> node;
    LotEntry entry{};
    entry.m21 = 1; // byte +0x20 = 0, byte +0x21 = 1 (matches 0x29be73)

    auto *const sg = static_cast<cITSSGSystem *>(GetCachedStateService());
    auto *const imposterDisplay = static_cast<ifaces::cILotImposterDisplay *>(sg->GetLotImposterDisplay());
    if (imposterDisplay->FindLot(lotId, &entry)) {
        cRZString matCopy(*materialName);
        cIGZUnknown *built = nullptr;
        BuildNHoodTerrainMesh(matCopy.AsInterface(), &entry, &built);
        *node.AsPPVoid() = built;
    }

    if (!node) {
        cIShapeRefNode *outlineNode = nullptr;
        if (!BuildLotOutline(&clamped, heightOffset, false, materialName, &outlineNode)) {
            return 0;
        }
        *node.AsPPVoid() = outlineNode;
    }

    if (auto *const scene = static_cast<cISceneManager *>(GetCachedSceneManager())) {
        scene->AddNode(node.Get());
    }
    mLotTerrainNodes[key].Assign(node.Get());
    return key;
}

// 0x2a2a60 (slot 12): removes a lot terrain node by key if initialized and key != 0.
void cNHoodTerrain::RemoveLotTerrain(uint32_t lotKey)
{
    if (!mInitialized || lotKey == 0) return;
    auto it = mLotTerrainNodes.find(lotKey);
    if (it == mLotTerrainNodes.end()) return;
    if (auto *const scene = static_cast<cISceneManager *>(GetCachedSceneManager())) {
        scene->RemoveNode(it->second.Get());
    }
    mLotTerrainNodes.erase(it);
}

// 0x29f940 (slot 13): builds a lot outline shape-reference node over rect.
bool cNHoodTerrain::BuildLotOutline(const NHoodTerrainRect *rect, float heightOffset, uint8_t rotation,
                                    const cIGZString *materialName, cIShapeRefNode **outNode)
{
    if (static_cast<uint32_t>(rect->minX) >= mVertexWidth || static_cast<uint32_t>(rect->minY) >= mVertexHeight ||
        static_cast<uint32_t>(rect->maxX) >= mVertexWidth || static_cast<uint32_t>(rect->maxY) >= mVertexHeight) {
        return false;
    }

    *outNode = nullptr;
    cRZAutoRefCount<cIGeometryNode> geomNode;
    GZCOM()->GetClassObject(kGeometryNodeClass, kGeometryNodeIid, geomNode.AsPPVoid());
    if (!geomNode) return false;

    cRZAutoRefCount<cIIndexedMeshBuilder> meshBuilder;
    GZCOM()->GetClassObject(kIndexedMeshBuilderClass, cIIndexedMeshBuilder::kIid, meshBuilder.AsPPVoid());
    if (!meshBuilder) return false;

    cRZAutoRefCount<cIBoundingVolumeBuilder> boundBuilder;
    GZCOM()->GetClassObject(kBoundingVolumeBuilderClass, cIBoundingVolumeBuilder::kIid, boundBuilder.AsPPVoid());

    geomNode->AddPart(static_cast<nGZSceneGraph::cIGeometryBuilder *>(meshBuilder.Get()));
    geomNode->AddPart(static_cast<nGZSceneGraph::cIGeometryBuilder *>(boundBuilder.Get()));

    if (rect->minX == rect->maxX && rect->minY == rect->maxY) {
        BuildOutlinePoint(meshBuilder.Get(), static_cast<uint32_t>(rect->minX), static_cast<uint32_t>(rect->maxY),
                          heightOffset + kHalf, rotation);
    } else if (rect->minX == rect->maxX || rect->minY == rect->maxY) {
        BuildOutlineLine(meshBuilder.Get(), rect, heightOffset + kHalf, rotation);
    } else {
        BuildOutlineRect(meshBuilder.Get(), rect, heightOffset, rotation);
    }

    cRZAutoRefCount<cIShape> shape;
    GZCOM()->GetClassObject(kShapeClass, cIShape::kIid, shape.AsPPVoid());
    shape->AddPart(geomNode.Get(), 0);
    nGZSceneGraph::BindNamedBuilderItems(materialName->ToChar(), geomNode.Get(), shape.Get());

    void *rawNode = nullptr;
    GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, &rawNode);
    *outNode = static_cast<cIShapeRefNode *>(rawNode);
    (*outNode)->AddShape(shape.Get());
    (*outNode)->SetFlag(kOutlineTreeFlag, true);
    return true;
}

// 0x29e780 (slot 14): builds a 12-subset lot highlight shape-reference node over rect.
bool cNHoodTerrain::BuildLotHighlight(const NHoodTerrainRect *rect, float heightOffset, const cIGZString *materialName,
                                      cIShapeRefNode **outNode)
{
    if (static_cast<uint32_t>(rect->minX) >= mVertexWidth || static_cast<uint32_t>(rect->minY) >= mVertexHeight ||
        static_cast<uint32_t>(rect->maxX) >= mVertexWidth || static_cast<uint32_t>(rect->maxY) >= mVertexHeight ||
        (rect->maxX - rect->minX) < 1 || (rect->maxY - rect->minY) < 1) {
        return false;
    }

    cRZString baseName(*materialName);
    const int32_t setIndex = FindOrCreateOutlineMaterialSet(&baseName);
    if (setIndex < 0) return false;

    *outNode = nullptr;
    cRZAutoRefCount<cIGeometryNode> geomNode;
    GZCOM()->GetClassObject(kGeometryNodeClass, kGeometryNodeIid, geomNode.AsPPVoid());
    if (!geomNode) return false;

    cRZAutoRefCount<cIIndexedMeshBuilder> meshBuilder;
    GZCOM()->GetClassObject(kIndexedMeshBuilderClass, cIIndexedMeshBuilder::kIid, meshBuilder.AsPPVoid());
    if (!meshBuilder) return false;

    cRZAutoRefCount<cIBoundingVolumeBuilder> boundBuilder;
    GZCOM()->GetClassObject(kBoundingVolumeBuilderClass, cIBoundingVolumeBuilder::kIid, boundBuilder.AsPPVoid());

    geomNode->AddPart(static_cast<nGZSceneGraph::cIGeometryBuilder *>(meshBuilder.Get()));
    // Note: boundBuilder is created by the original (0x29e8ef) and released at scope exit without being added to geomNode.

    uint32_t vertexCount = 0;
    meshBuilder->Reset(false);
    for (uint32_t i = 0; i < 4; ++i) {
        const float uv[2] = {kHighlightCornerU[i], kHighlightCornerV[i]};
        meshBuilder->AddTexCoord(uv, 0);
    }

    const uint32_t x0 = static_cast<uint32_t>(rect->minX);
    const uint32_t y0 = static_cast<uint32_t>(rect->minY);
    const uint32_t x1 = static_cast<uint32_t>(rect->maxX);
    const uint32_t y1 = static_cast<uint32_t>(rect->maxY);

    if ((rect->maxX - rect->minX) < 2) {
        meshBuilder->SetGroupName(kHighlightSubsetNames[11]);
        AppendHighlightQuad(x0, y0, heightOffset, &vertexCount, meshBuilder.Get());
        meshBuilder->SetGroupName(kHighlightSubsetNames[9]);
        AppendHighlightQuad(x1 - 1, y1 - 1, heightOffset, &vertexCount, meshBuilder.Get());
    } else if ((rect->maxY - rect->minY) < 2) {
        meshBuilder->SetGroupName(kHighlightSubsetNames[8]);
        AppendHighlightQuad(x0, y0, heightOffset, &vertexCount, meshBuilder.Get());
        meshBuilder->SetGroupName(kHighlightSubsetNames[10]);
        AppendHighlightQuad(x1 - 1, y1 - 1, heightOffset, &vertexCount, meshBuilder.Get());
    } else {
        meshBuilder->SetGroupName(kHighlightSubsetNames[0]);
        AppendHighlightQuad(x0, y0, heightOffset, &vertexCount, meshBuilder.Get());
        meshBuilder->SetGroupName(kHighlightSubsetNames[1]);
        AppendHighlightQuad(x0, y1 - 1, heightOffset, &vertexCount, meshBuilder.Get());
        meshBuilder->SetGroupName(kHighlightSubsetNames[2]);
        AppendHighlightQuad(x1 - 1, y1 - 1, heightOffset, &vertexCount, meshBuilder.Get());
        meshBuilder->SetGroupName(kHighlightSubsetNames[3]);
        AppendHighlightQuad(x1 - 1, y0, heightOffset, &vertexCount, meshBuilder.Get());
    }

    meshBuilder->SetGroupName(kHighlightSubsetNames[4]);
    for (int32_t y = rect->minY + 1; y < rect->maxY - 1; ++y) {
        AppendHighlightQuad(x0, static_cast<uint32_t>(y), heightOffset, &vertexCount, meshBuilder.Get());
    }
    meshBuilder->SetGroupName(kHighlightSubsetNames[5]);
    for (int32_t x = rect->minX + 1; x < rect->maxX - 1; ++x) {
        AppendHighlightQuad(static_cast<uint32_t>(x), y1 - 1, heightOffset, &vertexCount, meshBuilder.Get());
    }
    meshBuilder->SetGroupName(kHighlightSubsetNames[6]);
    for (int32_t y = rect->minY + 1; y < rect->maxY - 1; ++y) {
        AppendHighlightQuad(x1 - 1, static_cast<uint32_t>(y), heightOffset, &vertexCount, meshBuilder.Get());
    }
    meshBuilder->SetGroupName(kHighlightSubsetNames[7]);
    for (int32_t x = rect->minX + 1; x < rect->maxX - 1; ++x) {
        AppendHighlightQuad(static_cast<uint32_t>(x), y0, heightOffset, &vertexCount, meshBuilder.Get());
    }
    meshBuilder->Finish();

    cRZAutoRefCount<cIShape> shape;
    GZCOM()->GetClassObject(kShapeClass, cIShape::kIid, shape.AsPPVoid());
    shape->AddPart(geomNode.Get(), 0);

    const NHoodOutlineMaterialSet &matSet = mOutlineMaterials[static_cast<size_t>(setIndex)];
    for (uint32_t i = 0; i < kHighlightSubsetCount; ++i) {
        shape->BindMaterial(matSet.mMaterialNames[i].ToChar(), kHighlightSubsetNames[i]);
    }

    void *rawNode = nullptr;
    GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, &rawNode);
    *outNode = static_cast<cIShapeRefNode *>(rawNode);
    (*outNode)->AddShape(shape.Get());
    (*outNode)->SetFlag(kOutlineTreeFlag, true);
    return true;
}

// 0x2a29f0 (__stdcall): removes a triangle entry and its 3 vertex indices from a subset.
void __stdcall cNHoodTerrain::RemoveTriangleFromSubset(cSubset *subset, uint32_t triIdx)
{
    auto it = std::find(subset->mTriangles.begin(), subset->mTriangles.end(), triIdx);
    if (it != subset->mTriangles.end()) {
        const size_t pos = static_cast<size_t>(it - subset->mTriangles.begin());
        subset->mTriangles.erase(it);
        subset->mIndices.erase(subset->mIndices.begin() + static_cast<ptrdiff_t>(pos * 3),
                               subset->mIndices.begin() + static_cast<ptrdiff_t>(pos * 3 + 3));
    }
}

// 0x2a0790 (slot 15): marks triangle hidden and removes it from its 3 base-level subsets and all paint subsets.
void cNHoodTerrain::HideTriangle(const NHoodTriangleCoord *coord)
{
    const uint32_t triIdx = mRowTriangleStride * coord->y + coord->x * 2 + coord->triangle;
    if ((mTriangleFlags[triIdx] & 1u) != 0) return;

    mTriangleFlags[triIdx] |= 1u;
    const uint32_t chunkIdx = (coord->y >> 3) * mChunkWidth + (coord->x >> 3);
    RemoveTriangleFromSubset(mSubsets[mLevelSubsets[0][chunkIdx]], triIdx);
    RemoveTriangleFromSubset(mSubsets[mLevelSubsets[1][chunkIdx]], triIdx);
    RemoveTriangleFromSubset(mSubsets[mLevelSubsets[2][chunkIdx]], triIdx);

    std::vector<uint16_t> &extra = mTriangleSubsets[triIdx];
    for (uint16_t subsetIdx : extra) {
        RemoveTriangleFromSubset(mSubsets[subsetIdx], triIdx);
    }
    extra.clear();
    mDirty = true;
}

// 0x2a2c00 (slot 16): clears hidden bit on triangle and reassigns its base and paint subsets.
void cNHoodTerrain::ShowTriangle(const NHoodTriangleCoord *coord)
{
    const uint32_t triIdx = mRowTriangleStride * coord->y + coord->x * 2 + coord->triangle;
    if ((mTriangleFlags[triIdx] & 1u) == 0) return;

    mTriangleFlags[triIdx] &= static_cast<uint8_t>(~1u);
    AssignTriangleBaseSubset(coord);
    AssignTrianglePaintSubsets(coord);
    mDirty = true;
}

// 0x2a3460: rebuilds all 4 levels, recomputes mBound from level shapes 0..2, binds lighting materials, clears mDirty.
void cNHoodTerrain::RebuildDirtyLevels()
{
    for (int32_t level = 0; level < static_cast<int32_t>(kLevelCount); ++level) {
        RebuildLevel(level);
    }

    mBound.min = {FLT_MAX, FLT_MAX, FLT_MAX};
    mBound.max = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    struct GeometryBoundsView {
        uint32_t mFlags;
        const nGZCompGeom::BoundBox *mBound;
    };
    for (uint32_t i = 0; i < 3; ++i) {
        if (mLevelGeometryNodes[i]) {
            const auto *const info = static_cast<const GeometryBoundsView *>(mLevelGeometryNodes[i]->GetBoundsInfo());
            mBound.Grow(*info->mBound);
        }
    }

    // ORIGINAL-BUG: mLightingNode and mLightingImposterNode are dereferenced without null checks (0x2a3504, 0x2a3554).
    // Static initializers: 0x1389a0 -> 0x10d8e8c ("nhoodTerrainLightingMaterial"),
    // 0x138a10 -> 0x10d8eac ("neighborhood-underwater-terrain").
    const uint32_t lightCount = mLightingNode->ShapeCount();
    for (uint32_t i = 0; i < lightCount; ++i) {
        const nGZSceneGraph::cShapeRange shapes = mLightingNode->GetShapes();
        shapes.mFirst[i]->BindMaterialToAllSubsets("nhoodTerrainLightingMaterial");
    }

    const uint32_t imposterCount = mLightingImposterNode->ShapeCount();
    for (uint32_t i = 0; i < imposterCount; ++i) {
        const nGZSceneGraph::cShapeRange shapes = mLightingImposterNode->GetShapes();
        shapes.mFirst[i]->BindMaterialToAllSubsets("neighborhood-underwater-terrain");
    }

    mDirty = false;
}

// 0x2a1d50 (slot 17): when dirty, rebuilds all levels and notifies overlay node 0's scene node.
void cNHoodTerrain::Update()
{
    if (!mDirty) return;
    RebuildDirtyLevels();
    // ORIGINAL-BUG: mOverlayNodes[0] is dereferenced without a null check (0x2a1d61).
    nGZSceneGraph::NodeTransformChanged(static_cast<cICompositionTreeNode *>(mOverlayNodes[0]->GetNode()));
}

// 0x2a0020 (slot 18): toggles visibility of mWaterShapeRefNode under mTerrainNode.
void cNHoodTerrain::SetWaterVisible(bool visible)
{
    if (mWaterVisible == visible) return;
    mWaterVisible = visible;
    if (mTerrainNode && mWaterShapeRefNode) {
        if (visible) {
            mTerrainNode->AddChild(mWaterShapeRefNode.Get());
        } else {
            mTerrainNode->RemoveChild(mWaterShapeRefNode.Get());
        }
    }
}

// 0x29d600: creates and configures mReflectionNode for waterNode at z = mWaterLevel.
void cNHoodTerrain::CreateReflectionNode(cIShapeRefNode *waterNode)
{
    GZCOM()->GetClassObject(kReflectionViewerClass, kReflectionViewerIid, mReflectionNode.AsPPVoid());

    mReflectionNode->SetBoundFlag(true);
    const float origin[3] = {0.0f, 0.0f, mWaterLevel};
    const float normal[3] = {kDefaultUpNormal.x, kDefaultUpNormal.y, kDefaultUpNormal.z};
    const float d = -static_cast<float>(nGZCompGeom::Dot87(normal, origin));
    const float plane[4] = {normal[0], normal[1], normal[2], d};
    mReflectionNode->SetBoundAndPlane(waterNode, plane, kReflectionPlaneFlags);
    mReflectionNode->SetLayerTag(kWaterPriority);
    mReflectionNode->SetLayerTagMatch(1);
    waterNode->SetLayerTag(kWaterPriority);
    mReflectionNode->SetRenderType(kReflectionRenderType);
    mReflectionNode->SetMaterialCount(1);
    mReflectionNode->SetMaterial(0, "nhoodReflectionSkybox");
}

// 0x29fc50: rebuilds the "nhoodWaterMaterial" definition and assigns mWaterMaterial.
void cNHoodTerrain::UpdateWaterMaterial()
{
    cRZAutoRefCount<cIMaterialDefinition> matDef;
    GZCOM()->GetClassObject(kMaterialDefClass, cIMaterialDefinition::kIid, matDef.AsPPVoid());

    matDef->SetMaterialName("nhoodWaterMaterial");
    matDef->SetMaterialType("NeighborhoodWater");

    char buf[64];
    nGZCommandParser::FormatDecimal(1.0, buf, sizeof(buf), 6);
    matDef->SetProperty("ratioW", buf);
    nGZCommandParser::FormatDecimal(1.0, buf, sizeof(buf), 6);
    matDef->SetProperty("ratioH", buf);
    matDef->SetProperty("useReflection", mReflectionEnabled ? "1" : "0");

    auto *const matMgr = static_cast<cIMaterialManager *>(GetCachedQueriedObject());
    const uint32_t handle = matMgr->AddMaterial(matDef.Get(), 2);
    ShapeMaterialHandle next(handle);
    mWaterMaterial.Assign(next);
}

// 0x29ff60 (slot 19): enables or disables water reflection node and updates the water material.
void cNHoodTerrain::SetReflectionEnabled(bool enabled)
{
    if (mReflectionEnabled == enabled) return;
    mReflectionEnabled = enabled;
    if (mTerrainNode) {
        if (enabled) {
            if (mWaterShapeRefNode) {
                if (!mReflectionNode) CreateReflectionNode(mWaterShapeRefNode.Get());
                mTerrainNode->AddChild(mReflectionNode.Get());
                UpdateWaterMaterial();
                return;
            }
        } else {
            mTerrainNode->RemoveChild(mReflectionNode.Get());
            mReflectionNode->SetTextureByName(nullptr, nullptr);
            mReflectionNode->SetMaterialCount(0);
            mReflectionNode.Assign(nullptr);
        }
    }
    UpdateWaterMaterial();
}

// 0x2a01a0 (slot 20): populates outMaterials with the canvas and paint material names covering rect.
void cNHoodTerrain::GetRectTerrainMaterials(const NHoodTerrainRect *rect, std::vector<cRZString> *outMaterials)
{
    outMaterials->clear();
    if (static_cast<uint32_t>(rect->minX) >= mVertexWidth || static_cast<uint32_t>(rect->minY) >= mVertexHeight ||
        static_cast<uint32_t>(rect->maxX) >= mVertexWidth || static_cast<uint32_t>(rect->maxY) >= mVertexHeight) {
        return;
    }

    outMaterials->emplace_back("neighborhood-canvas-outOfWater");

    TerrainTypeIdVector types;
    const uint32_t tsRect[4] = {static_cast<uint32_t>(rect->minX), static_cast<uint32_t>(rect->minY),
                                static_cast<uint32_t>(rect->maxX), static_cast<uint32_t>(rect->maxY)};
    mTerrain->GetRectTerrainTypes(tsRect, &types);

    const uint32_t variantGridSize = ts2_rva_ffa400;
    const uint32_t variantCell =
        (static_cast<uint32_t>(rect->minY) / variantGridSize) * mVariantGridWidth +
        (static_cast<uint32_t>(rect->minX) / variantGridSize);
    const uint32_t variantVal = mVariantGrid[variantCell];

    for (size_t i = 0; i < types.size(); ++i) {
        const uint8_t typeId = types[i];
        const uint8_t variantCount = mTerrain->GetTypeFlag(typeId);
        const uint32_t key = (static_cast<uint32_t>(typeId) << 16) + (variantVal % static_cast<uint32_t>(variantCount));
        auto it = mPaintMaterials.find(key);
        if (it != mPaintMaterials.end()) {
            outMaterials->push_back(it->second.mMaterialName);
        }
    }
}

// 0x2a2320: clears mSubsetMap, reassigns paint subsets for every visible triangle, and updates paint textures.
void cNHoodTerrain::RebuildTriangleSubsets()
{
    mSubsetMap.clear();
    for (uint32_t y = 0; y < mTileHeight; ++y) {
        for (uint32_t x = 0; x < mTileWidth; ++x) {
            for (uint32_t tri = 0; tri < 2; ++tri) {
                const uint32_t triIdx = mRowTriangleStride * y + x * 2 + tri;
                if ((mTriangleFlags[triIdx] & 1u) == 0) {
                    const NHoodTriangleCoord coord{x, y, tri};
                    AssignTrianglePaintSubsets(&coord);
                }
            }
        }
    }
    const NHoodTerrainRect full{0, 0, static_cast<int32_t>(mVertexWidth) - 1, static_cast<int32_t>(mVertexHeight) - 1};
    UpdatePaintTextures(&full);
}

// 0x29ff40: handles terrain-type-changed message.
void cNHoodTerrain::HandleTerrainTypeChanged()
{
    mTerrain->RebuildDerivedMaps();
    RebuildTriangleSubsets();
    mDirty = true;
}

// 0x29fda0 (cIGZMessageTarget2::DoMessage): handles height, hide/show triangle, terrain type, and reflection messages.
bool cNHoodTerrain::DoMessage(void *message)
{
    if (!message) return false;

    cRZAutoRefCount<cIGZMessage2Standard> msg;
    bool handled = false;
    if (static_cast<cIGZUnknown *>(message)->QueryInterface(kMessage2StandardIid, msg.AsPPVoid())) {
        const uint32_t type = msg->GetType();
        if (type == kMsgVertexHeightChanged) {
            const uint32_t x = static_cast<uint32_t>(msg->GetData1());
            const uint32_t y = static_cast<uint32_t>(msg->GetData2());
            const float h = mTerrain->GetHeightAt(x, y);
            SetVertexHeight(x, y, h);
            handled = true;
        } else if (type == kMsgHideTriangle) {
            const NHoodTriangleCoord coord{static_cast<uint32_t>(msg->GetData1()),
                                           static_cast<uint32_t>(msg->GetData2()),
                                           static_cast<uint32_t>(msg->GetData3())};
            cNHoodTerrain::HideTriangle(&coord);
            handled = true;
        } else if (type == kMsgShowTriangle) {
            const NHoodTriangleCoord coord{static_cast<uint32_t>(msg->GetData1()),
                                           static_cast<uint32_t>(msg->GetData2()),
                                           static_cast<uint32_t>(msg->GetData3())};
            ShowTriangle(&coord);
            handled = true;
        } else if (type == kMsgTerrainTypeChanged) {
            HandleTerrainTypeChanged();
            handled = true;
        } else if (type == kMsgWaterReflectionOption) {
            if (msg && msg->HasData2()) {
                const auto *const val = static_cast<const gz::AnyBoolean *>(msg->GetVoid2());
                cNHoodTerrain::SetReflectionEnabled(val->mValue != 0);
            }
            handled = true;
        }
    }
    return handled;
}

// 0x2a0130 (cITSEffectMap::GetBounds) eax-ignored: writes (0, 0, mTileWidth * mCellSize, mTileHeight * mCellSize).
void cNHoodTerrain::GetBounds(float *minX, float *minY, float *maxX, float *maxY)
{
    *minX = 0.0f;
    *minY = 0.0f;
    *maxX = static_cast<float>(mTileWidth) * mCellSize;
    *maxY = static_cast<float>(mTileHeight) * mCellSize;
}

// 0x2a1d80 (cITSEffectMap::Contains): true when 0 <= x <= mVertexWidth * mCellSize and 0 <= y <= mVertexHeight * mCellSize.
bool cNHoodTerrain::Contains(float x, float y)
{
    return x >= 0.0f && y >= 0.0f && x <= static_cast<float>(mVertexWidth) * mCellSize &&
           y <= static_cast<float>(mVertexHeight) * mCellSize;
}

// 0x2a0660 (cITSEffectMap::GetHeight): bilinear interpolation of vertex heights at world (x, y).
float cNHoodTerrain::GetHeight(float x, float y)
{
    const float gx = x / mCellSize;
    const float gy = y / mCellSize;
    const uint32_t ix = FloorToGridIndex(gx);
    const uint32_t iy = FloorToGridIndex(gy);
    const float fracX = gx - static_cast<float>(ix);
    const float fracY = gy - static_cast<float>(iy);

    const uint32_t row0 = mVertexWidth * iy + ix;
    const float h00 = mPositions[row0].v[2];
    const float h10 = mPositions[row0 + 1].v[2];
    const float top = (h10 - h00) * fracX + h00;

    const uint32_t row1 = mVertexWidth * (iy + 1) + ix;
    const float h01 = mPositions[row1].v[2];
    const float h11 = mPositions[row1 + 1].v[2];
    const float bottom = (h11 - h01) * fracX + h01;

    return (bottom - top) * fracY + top;
}

// 0x2a1ac0 (cITSEffectMap::GetNormal): bilinear interpolation of vertex normals at world (x, y), normalized.
fx::Vector3 *cNHoodTerrain::GetNormal(fx::Vector3 *normal, float x, float y)
{
    const float gx = x / mCellSize;
    const float gy = y / mCellSize;
    const uint32_t ix = FloorToGridIndex(gx);
    const uint32_t iy = FloorToGridIndex(gy);
    const float fracX = gx - static_cast<float>(ix);
    const float fracY = gy - static_cast<float>(iy);

    const uint32_t row0 = mVertexWidth * iy + ix;
    const Vec3 &n00 = mNormals[row0];
    const Vec3 &n10 = mNormals[row0 + 1];
    const float tx = (n10.v[0] - n00.v[0]) * fracX + n00.v[0];
    const float ty = (n10.v[1] - n00.v[1]) * fracX + n00.v[1];
    const float tz = (n10.v[2] - n00.v[2]) * fracX + n00.v[2];

    const uint32_t row1 = mVertexWidth * (iy + 1) + ix;
    const Vec3 &n01 = mNormals[row1];
    const Vec3 &n11 = mNormals[row1 + 1];
    const float bx = (n11.v[0] - n01.v[0]) * fracX + n01.v[0];
    const float by = (n11.v[1] - n01.v[1]) * fracX + n01.v[1];
    const float bz = (n11.v[2] - n01.v[2]) * fracX + n01.v[2];

    const float nx = (bx - tx) * fracY + tx;
    const float ny = (by - ty) * fracY + ty;
    const float nz = (bz - tz) * fracY + tz;

    const float len = static_cast<float>(std::sqrt(static_cast<double>(nx * nx + ny * ny + nz * nz)));
    const float invLen = 1.0f / len;
    normal->x = invLen * nx;
    normal->y = invLen * ny;
    normal->z = nz * invLen;
    return normal;
}

// 0x2a0560 (cITerrainData::GetGrid) eax-ignored: writes vertex/normal/texcoord pointers and strides (1, mVertexWidth).
void cNHoodTerrain::GetGrid(const float **vertices, const float **normals, const float **texcoords,
                            int32_t *columnStride, int32_t *rowStride)
{
    // Original stores each vector's begin pointer unconditionally (non-null even after clear() when capacity > 0).
    if (vertices) *vertices = mPositions.data() ? mPositions.data()->v : nullptr;
    if (normals) *normals = mNormals.data() ? mNormals.data()->v : nullptr;
    if (texcoords) *texcoords = mTexCoords.data() ? mTexCoords.data()->v : nullptr;
    // ORIGINAL-BUG: columnStride and rowStride are dereferenced without null checks (0x2a0587, 0x2a0591).
    *columnStride = 1;
    *rowStride = static_cast<int32_t>(mVertexWidth);
}

// 0x2a0440 (cITerrainData::GetCellsBound) eax-ignored: computes bounding box of grid cells [x0..x1, y0..y1].
void cNHoodTerrain::GetCellsBound(const int32_t *cells, nGZCompGeom::BoundBox *bound)
{
    float minZ = mBound.max.z;
    float maxZ = mBound.min.z;
    for (uint32_t y = static_cast<uint32_t>(cells[1]); y <= static_cast<uint32_t>(cells[3]); ++y) {
        for (uint32_t x = static_cast<uint32_t>(cells[0]); x <= static_cast<uint32_t>(cells[2]); ++x) {
            nGZCompGeom::Vec3 pt;
            GetPoint(x, y, &pt);
            if (pt.z > maxZ) maxZ = pt.z;
            if (pt.z < minZ) minZ = pt.z;
        }
    }
    bound->min.x = static_cast<float>(cells[0]) * mCellSize;
    bound->min.y = static_cast<float>(cells[1]) * mCellSize;
    bound->min.z = minZ;
    bound->max.x = static_cast<float>(cells[2]) * mCellSize;
    bound->max.y = static_cast<float>(cells[3]) * mCellSize;
    bound->max.z = maxZ;
}

// 0x2a0540 (cITerrainData::GetBound) eax-ignored: copies mBound.
void cNHoodTerrain::GetBound(nGZCompGeom::BoundBox *bound)
{
    *bound = mBound;
}

// 0x29c020: rebuilds normals, creates builders/scene, updates paint textures, sets material parser terrainType,
// assigns subsets, rebuilds levels, and resets shapes in tree.
bool cNHoodTerrain::BuildScene()
{
    const NHoodTerrainRect tileRect{0, 0, static_cast<int32_t>(mTileWidth), static_cast<int32_t>(mTileHeight)};
    RebuildNormals(&tileRect);
    CreateBuilders();

    const NHoodTerrainRect vertRect{0, 0, static_cast<int32_t>(mVertexWidth) - 1,
                                    static_cast<int32_t>(mVertexHeight) - 1};
    UpdatePaintTextures(&vertRect);

    cRZString terrainType;
    auto *const terrain = static_cast<cITSNHoodTerrain *>(TSGlobals()->GetNeighborhoodTerrain());
    terrain->GetTerrainTypeName(terrainType.AsInterface());
    GetMaterialParserCached()->SetPair(nullptr, "terrainType", terrainType.ToChar());

    AssignAllSubsets();
    RebuildDirtyLevels();
    if (mTerrainNode) nGZSceneGraph::ResetShapesInTree(mTerrainNode.Get());
    return true;
}

// 0x29ed20: creates the 4 cNHoodTerrainGeometryBuilders, terrain/level/lighting/water/skirt/overlay scene nodes,
// registers "nhoodWaterReflection" option listener, and adds nodes to the scene manager frame.
void cNHoodTerrain::CreateBuilders()
{
    for (uint32_t level = 0; level < kLevelCount; ++level) {
        if (!mBuilders[level]) {
            auto *const builder =
                ::new (std::nothrow) cNHoodTerrainGeometryBuilder(level, static_cast<cRZUnknown *>(this));
            mBuilders[level].Assign(builder);
        }
    }

    cRZString floorTag;
    floorTag.Sprintf("floor%08x", 0);

    GZCOM()->GetClassObject(kTransformNodeClass, kTransformNodeIid, mTerrainNode.AsPPVoid());

    for (uint32_t level = 0; level < kLevelCount; ++level) {
        GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, mLevelShapeRefNodes[level].AsPPVoid());
        mLevelShapeRefNodes[level]->AddLayer("Props");
        if (level == 1) mLevelShapeRefNodes[1]->SetLayerTag(kWaterPriority);

        cRZAutoRefCount<cIShape> shape;
        GZCOM()->GetClassObject(kShapeClass, cIShape::kIid, shape.AsPPVoid());

        GZCOM()->GetClassObject(kGeometryNodeClass, kGeometryNodeIid, mLevelGeometryNodes[level].AsPPVoid());

        shape->AddPart(mLevelGeometryNodes[level].Get(), 0);
        mLevelShapeRefNodes[level]->AddShape(shape.Get());
        mTerrainNode->AddChild(mLevelShapeRefNodes[level].Get());
        mLevelShapeRefNodes[level]->SetShapeFlags(kTerrainShapeFlags);
        nGZSceneGraph::SetNodeTag(mLevelShapeRefNodes[level].Get(), floorTag.ToChar());
        mLevelGeometryNodes[level]->ClearParts();

        cRZAutoRefCount<cICompactorBuilder> compactor;
        GZCOM()->GetClassObject(kCompactorBuilderClass, cICompactorBuilder::kIid, compactor.AsPPVoid());
        compactor->SetPerGroupReset(true);

        mLevelGeometryNodes[level]->AddPart(
            static_cast<nGZSceneGraph::cIGeometryBuilder *>(mBuilders[level].Get()));
        mLevelGeometryNodes[level]->AddPart(
            static_cast<nGZSceneGraph::cIGeometryBuilder *>(compactor.Get()));

        if (level == 0 || level == 1 || level == 2) {
            cRZAutoRefCount<cIBoundingVolumeBuilder> boundBuilder;
            GZCOM()->GetClassObject(kBoundingVolumeBuilderClass, cIBoundingVolumeBuilder::kIid,
                                    boundBuilder.AsPPVoid());
            mLevelGeometryNodes[level]->AddPart(
                static_cast<nGZSceneGraph::cIGeometryBuilder *>(boundBuilder.Get()));
            nGZSceneGraph::SetFlagInTree(mLevelShapeRefNodes[level].Get(), kTerrainTreeFlag, true);
        }
    }

    // Lighting imposter node (shapes for level 1 and level 2 geometry nodes).
    GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, mLightingImposterNode.AsPPVoid());
    cRZAutoRefCount<cIShape> imposterShapeA;
    GZCOM()->GetClassObject(kShapeClass, cIShape::kIid, imposterShapeA.AsPPVoid());
    cRZAutoRefCount<cIShape> imposterShapeB;
    GZCOM()->GetClassObject(kShapeClass, cIShape::kIid, imposterShapeB.AsPPVoid());
    imposterShapeA->AddPart(mLevelGeometryNodes[1].Get(), 0);
    imposterShapeB->AddPart(mLevelGeometryNodes[2].Get(), 0);
    mLightingImposterNode->AddShape(imposterShapeA.Get());
    mLightingImposterNode->AddShape(imposterShapeB.Get());
    mTerrainNode->AddChild(mLightingImposterNode.Get());
    nGZSceneGraph::SetFlagInTree(mLightingImposterNode.Get(), kTerrainTreeFlag, true);
    mLightingImposterNode->SetShapeFlags(kTerrainShapeFlags);

    // Lighting node (shapes for level 0 and level 2 geometry nodes).
    GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, mLightingNode.AsPPVoid());
    cRZAutoRefCount<cIShape> lightShapeA;
    GZCOM()->GetClassObject(kShapeClass, cIShape::kIid, lightShapeA.AsPPVoid());
    cRZAutoRefCount<cIShape> lightShapeB;
    GZCOM()->GetClassObject(kShapeClass, cIShape::kIid, lightShapeB.AsPPVoid());
    lightShapeA->AddPart(mLevelGeometryNodes[0].Get(), 0);
    lightShapeB->AddPart(mLevelGeometryNodes[2].Get(), 0);
    mLightingNode->AddShape(lightShapeA.Get());
    mLightingNode->AddShape(lightShapeB.Get());
    mTerrainNode->AddChild(mLightingNode.Get());
    nGZSceneGraph::SetFlagInTree(mLightingNode.Get(), kTerrainTreeFlag, true);

    // Water node.
    GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, mWaterShapeRefNode.AsPPVoid());
    if (BuildWaterNode(mWaterShapeRefNode.Get())) {
        nGZSceneGraph::SetNodeTag(mWaterShapeRefNode.Get(), floorTag.ToChar());
        mWaterShapeRefNode->AddLayer("Props");
        if (mWaterVisible) mTerrainNode->AddChild(mWaterShapeRefNode.Get());
    }

    // Skirt node.
    cRZAutoRefCount<cIShapeRefNode> skirtNode;
    GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, skirtNode.AsPPVoid());
    if (BuildSkirtNode(skirtNode.Get())) {
        nGZSceneGraph::SetNodeTag(skirtNode.Get(), floorTag.ToChar());
        skirtNode->AddLayer("Props");
        mTerrainNode->AddChild(skirtNode.Get());
    }

    cRZAutoRefCount<cISceneManager> scene;
    *scene.AsPPVoid() = AcquireSceneManager();

    if (mWaterShapeRefNode) {
        cRZAutoRefCount<cIGZPropertyManagerString> settings;
        if (cIGZFrameWork *const fw = RZFramework()) {
            fw->GetSystemService(kSettingsServiceId, cIGZPropertyManagerString::kIid, settings.AsPPVoid());
        }
        GZServiceString optionName("nhoodWaterReflection");
        gz::AnyBoolean defaultVal(1);
        // ORIGINAL-BUG: settings is dereferenced without a null check (0x29f592).
        settings->AddNotification(static_cast<cIGZMessageTarget2 *>(this), kMsgWaterReflectionOption, &optionName,
                                  &defaultVal);
        mRegisteredReflectionListener = true;
    }

    scene->AddNodeToFrame(mTerrainNode.Get(), 0);

    // Overlay node 0 (overlay manager 5).
    auto *const sg = static_cast<cITSSGSystem *>(GetCachedStateService());
    if (auto *const overlayMgrA = static_cast<cIOverlayGenerator *>(sg->GetOverlayManager(kOverlayManagerIndexA))) {
        auto *const node = ::new (std::nothrow) cOverlayNode();
        mOverlayNodes[0].Assign(node ? static_cast<cIOverlayNode *>(node) : nullptr);
        auto *const geom = ::new (std::nothrow) cNHoodTerrainOverlayGeometry();
        geom->SetHelper(static_cast<cITerrainData *>(this));
        mOverlayNodes[0]->Init();
        mOverlayNodes[0]->SetGeometry(geom);
        mOverlayNodes[0]->SetGenerator(overlayMgrA);
        scene->AddNodeToFrame(static_cast<cICompositionTreeNode *>(mOverlayNodes[0]->GetNode()), 0);
    }

    // Overlay node 1 (overlay manager 6).
    auto *const sgB = static_cast<cITSSGSystem *>(GetCachedStateService());
    if (auto *const overlayMgrB = static_cast<cIOverlayGenerator *>(sgB->GetOverlayManager(kOverlayManagerIndexB))) {
        auto *const node = ::new (std::nothrow) cOverlayNode();
        mOverlayNodes[1].Assign(node ? static_cast<cIOverlayNode *>(node) : nullptr);
        auto *const geom = ::new (std::nothrow) cNHoodTerrainOverlayGeometry();
        geom->SetHelper(static_cast<cITerrainData *>(this));
        mOverlayNodes[1]->Init();
        mOverlayNodes[1]->UnidentifiedSlot7(1);
        mOverlayNodes[1]->SetGeometry(geom);
        mOverlayNodes[1]->SetGenerator(overlayMgrB);
        scene->AddNodeToFrame(static_cast<cICompositionTreeNode *>(mOverlayNodes[1]->GetNode()), 0);
    }

    mSceneInFrame = true;
}

} // namespace nTSSG
