// nTSSG::cTerrain (lane 261211p, world-lot WL-Ta): the class, its lifecycle and its clean slots; see the header.
#include "sg/cTerrain.h"

#include "app/AppInit.h" // HasOptionBits
#include "game/original.h"
#include "gz/CommandParser.h" // FormatDecimal
#include "gz/cDraw2D.h"       // Intersect
#include "gz/cIGZBuffer.h"    // cGZRect
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "misc/ClassesRound4.h"  // BitMask
#include "misc/UtilitiesE.h"     // GetCachedQueriedObject (the material manager)
#include "rz/Singleton_20ddfb.h" // TSGlobals, RZFramework
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StringKeyParser.h"  // rzstring::EndsWith
#include "sg/SGTreeCode.h"       // NodeTransformChanged
#include "sg/SGUtilities.h"      // SetFlagInTree
#include "sg/SgSystemService.h"  // GetCachedStateService
#include "sg/cCompactorBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cLightingManager.h" // SkySampleKey
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cOverlayNode.h"
#include "sg/cProceduralTexture.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTerrainGeometryNode.h"
#include "sg/cTerrainOverlayGeometry.h"
#include "sg/cTextureManager.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCatalog.h"
#include "world/WorldMessageData.h"
#include "world/WorldObjectQueries.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h"

#include <cfloat>
#include <cmath>

namespace nTSSG {

using nGZSceneGraph::cICompositionTreeNode;

static_assert(sizeof(cTerrain) == cTerrain::kSize, "terrain size");
static_assert(offsetof(cTerrain, mRefCount) == 0x08 && offsetof(cTerrain, mInitialized) == 0x0c &&
                  offsetof(cTerrain, mGroundInScene) == 0x0d && offsetof(cTerrain, mLayerShown) == 0x0e &&
                  offsetof(cTerrain, mOverlayShown) == 0x11 && offsetof(cTerrain, mMessageIds) == 0x14,
              "flags");
static_assert(offsetof(cTerrain, mWorld) == 0x1c && offsetof(cTerrain, mSystem) == 0x20 &&
                  offsetof(cTerrain, mWorldTerrain) == 0x24 && offsetof(cTerrain, mGround) == 0x28 &&
                  offsetof(cTerrain, mLayerShapes) == 0x2c && offsetof(cTerrain, mOverlayShape) == 0x38 &&
                  offsetof(cTerrain, mGeometry) == 0x3c && offsetof(cTerrain, mLayerNodes) == 0x40 &&
                  offsetof(cTerrain, mWater) == 0x4c && offsetof(cTerrain, mCompactor) == 0x50 &&
                  offsetof(cTerrain, mOverlayNodes) == 0x54,
              "references");
static_assert(offsetof(cTerrain, mLoaded) == 0x5c && offsetof(cTerrain, mWidth) == 0x60 &&
                  offsetof(cTerrain, mLotMinX) == 0x68 && offsetof(cTerrain, mLotMaxY) == 0x74 &&
                  offsetof(cTerrain, mVertexMinX) == 0x78 && offsetof(cTerrain, mVertexMaxY) == 0x84 &&
                  offsetof(cTerrain, mPaintWidth) == 0x88 && offsetof(cTerrain, mPaintTextureHeight) == 0x94,
              "sizes");
static_assert(offsetof(cTerrain, mLayerSubsets) == 0x98 && offsetof(cTerrain, mPaints) == 0xb0 &&
                  offsetof(cTerrain, mPaintTextures) == 0xbc && offsetof(cTerrain, mPaintNames) == 0xc8 &&
                  offsetof(cTerrain, mCanvasMaterialName) == 0xd4 &&
                  offsetof(cTerrain, mCutoutCanvasMaterialName) == 0xf4,
              "containers");

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kEffectMapIid = 0x2c2a7106; // the geometry data's cITSEffectMap face

// The messages the terrain takes (the constructor's order).
constexpr uint32_t kTerrainElevationChanged = 0xcb6afc7c;
constexpr uint32_t kWaterElevationChanged = 0xcb7042a4;
constexpr uint32_t kCurvedPoolAdded = 0xec910cbc;
constexpr uint32_t kCurvedPoolRemoved = 0xec910cc2;
constexpr uint32_t kCutoutRemoved = 0x118ad189;
constexpr uint32_t kCutoutAdded = 0x118853d9;

constexpr uint32_t kCompactorIid = 0x1cdda073;
constexpr uint32_t kTrackerIid = 0x5a6216f6; // the multi-tile tracker of an object that forwards its primitives

// The cutout objects: attribute 0x3b of 0x9c names the kind that cuts the terrain only with option bit 6 or 10 on.
constexpr uint32_t kCutoutKindAttribute = 0x3b;
constexpr uint16_t kOptionalCutoutKind = 0x9c;
constexpr uint32_t kCutoutOptionBitA = 6;
constexpr uint32_t kCutoutOptionBitB = 10;
// An object flagged so never cuts (TileHasCutout); a multi-tile host's main object flagged with either does not.
constexpr uint32_t kCutoutExempt = 0x20000;
constexpr uint32_t kHostCutoutExempt = 0x10000;

// The world database service (Load asks the framework for it).
constexpr uint32_t kWorldDBService = 0x4a037ee3;
constexpr uint32_t kWorldDBIid = 0x49ff7d6f;

// The scene: the "Ground" shape-ref node's class and flags, its tree flag, the alpha textures' director.
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kGroundShapeFlags = 0x81;
constexpr uint32_t kGroundTreeFlag = 0x16;
constexpr uint32_t kProceduralTextureClass = 0x6b81dfe9;
constexpr uint8_t kHiddenPaintFlag = 1; // a catalogue paint with no material

// A triangle's quadrant bit of its tile (WorldTile::segments), by triangle index.
constexpr uint8_t kQuadrantOfTriangle[4] = {1, 2, 4, 8};

// The smallest power of two at or above `size` (1 for 0 and 1).
uint32_t PowerOfTwoAtLeast(uint32_t size)
{
    uint32_t bits = size - 1;
    bits |= bits >> 16;
    bits |= bits >> 8;
    bits |= bits >> 4;
    bits |= bits >> 2;
    bits |= bits >> 1;
    return bits + 1;
}

// The centre of a triangle's quadrant of its tile (level 0).
void QuadrantCentre(const cTerrainGeometryData::TriangleCoord *coord, float *centre)
{
    const worldmath::TileQuadrant quadrant{static_cast<int32_t>(coord->x), static_cast<int32_t>(coord->y), 0,
                                           kQuadrantOfTriangle[coord->k]};
    worldmath::QuadrantCentre(centre, &quadrant);
}

// Whether the game option bit is set: HasOptionBits(BitMask(bit)), its answer in al.
bool OptionBitSet(uint32_t bit)
{
    return static_cast<uint8_t>(appinit::HasOptionBits(BitMask(bit))) != 0;
}

// The tile rectangle around a set of positions: the low corner floored, the high one raised to the next whole tile.
class PositionExtents {
public:
    void Add(float x, float y)
    {
        if (y <= mMinY) mMinY = y;
        if (x <= mMinX) mMinX = x;
        if (mMaxY <= y) mMaxY = y;
        if (mMaxX <= x) mMaxX = x;
        mEmpty = false;
    }
    TerrainTileRect Tiles() const
    {
        // With no position the original converts the unset extents (FLT_MAX, -FLT_MAX) with cvttss2si, which answers
        // the integer-indefinite 0x80000000 for every corner; that rectangle is passed on as is.
        if (mEmpty) return {INT32_MIN, INT32_MIN, INT32_MIN, INT32_MIN};
        return {static_cast<int32_t>(std::floor(mMinX)), static_cast<int32_t>(std::floor(mMinY)),
                static_cast<int32_t>(std::ceil(mMaxX)), static_cast<int32_t>(std::ceil(mMaxY))};
    }

private:
    float mMinX = FLT_MAX, mMinY = FLT_MAX;
    float mMaxX = -FLT_MAX, mMaxY = -FLT_MAX;
    bool mEmpty = true;
};

// cTSObject slot 42 (db name GetDefinitionKey): the object's world position (x, y, z) into the buffer.
void AddPosition(ifaces::cTSObject *placed, PositionExtents *extents)
{
    float position[3];
    placed->GetDefinitionKey(position);
    extents->Add(position[0], position[1]);
}

// The tiles an object covers: its own position, or, when it forwards its primitives, every tracked host's main object.
TerrainTileRect CutoutTiles(ifaces::cTSObject *cutout)
{
    PositionExtents extents;
    if (!cutout->ForwardsPrimitives()) {
        AddPosition(cutout, &extents);
        return extents.Tiles();
    }
    cRZAutoRefCount<ifaces::ObjectTracker> tracker;
    if (cutout->QueryInterface(kTrackerIid, tracker.AsPPVoid())) {
        cRZAutoRefCount<ifaces::ObjectTrackerHost> host(tracker->GetHost());
        while (host) {
            AddPosition(host->GetMainObject(), &extents);
            host = host->GetNextHost();
        }
    }
    return extents.Tiles();
}

} // namespace

cTerrain::cTerrain()
{
    mMessageIds.insert(kTerrainElevationChanged);
    mMessageIds.insert(kWaterElevationChanged);
    mMessageIds.insert(kCurvedPoolAdded);
    mMessageIds.insert(kCurvedPoolRemoved);
    mMessageIds.insert(kCutoutRemoved);
    mMessageIds.insert(kCutoutAdded);
}

cTerrain::~cTerrain() noexcept { Shutdown(); }

cTerrain *__cdecl cTerrain::Create() { return new cTerrain; }

bool cTerrain::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kMessageTargetIid) {
        cIGZMessageTarget2 *const target = this;
        *out = target;
    } else if (iid == kUnknownIid || iid == cITerrain::kIid) {
        cITerrain *const terrain = this;
        *out = terrain;
    } else if (iid == kEffectMapIid) {
        if (!mGeometry) return false;
        cITSEffectMap *const effects = mGeometry.Get();
        *out = effects;
        effects->AddRef();
        return true;
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTerrain::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

bool cTerrain::Init()
{
    LoadTunables(); // once: it keeps its own flag
    mSystem = static_cast<cITSSGSystem *>(GetCachedStateService());
    mGeometry = new cTerrainGeometryData;
    if (!mWater) mWater = new cWaterGeometryBuilder;
    if (!mCompactor) {
        GZCOM()->GetClassObject(nGZSceneGraph::cCompactorBuilder::kClassId, kCompactorIid, mCompactor.AsPPVoid());
        mCompactor->SetPerGroupReset(false);
    }
    for (std::set<TerrainGene> &subsets : mLayerSubsets) subsets.clear();
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    mInitialized = true;
    return true;
}

void cTerrain::Shutdown()
{
    if (!mInitialized) return;
    mInitialized = false;
    if (mLoaded) Unload();
    cIGZMessageTarget2 *const target = this;
    mMessageIds.RemoveNotifications(target, nullptr);
    mWorld = nullptr;
    mSystem = nullptr;
    mWorldTerrain = nullptr;
    mGround = nullptr;
    for (int32_t layer = 0; layer < kLayerCount; ++layer) {
        mLayerSubsets[layer].clear();
        mLayerShapes[layer] = nullptr;
        mLayerNodes[layer] = nullptr;
    }
    mOverlayShape = nullptr;
    mGeometry = nullptr;
    mWater = nullptr;
    mCompactor = nullptr;
    mOverlayNodes[0] = nullptr;
    mOverlayNodes[1] = nullptr;
}

void cTerrain::RebuildAll()
{
    UpdateGeometryHeights();
    UpdateWaterHeights();
    RebuildTriangleMarks();
    AssignLotSubsets();
}

void cTerrain::UpdateGeometryHeights()
{
    for (uint32_t x = mVertexMinX; x <= mVertexMaxX; ++x)
        for (uint32_t y = mVertexMinY; y <= mVertexMaxY; ++y)
            mGeometry->SetVertexHeight(x, y, mWorld->GetGroundElevation(x, y));
}

void cTerrain::UpdateWaterHeights()
{
    for (uint32_t x = mVertexMinX; x <= mVertexMaxX; ++x)
        for (uint32_t y = mVertexMinY; y <= mVertexMaxY; ++y) mWater->SetVertexHeight(x, y, mWorldTerrain->GetHeight(x, y));
}

void cTerrain::ClearTileTriangles(const nTSWorld::WorldTile *tile)
{
    const uint32_t x = tile->x, y = tile->y;
    if (x < mLotMinX || y < mLotMinY || x > mLotMaxX || y > mLotMaxY || !mGeometry) return;
    for (uint32_t k = 0; k < 4; ++k) {
        if (!(tile->segments & (1 << k))) continue;
        const cTerrainGeometryData::TriangleCoord ground = {x, y, k};
        const cWaterGeometryBuilder::TriangleCoord water = {x, y, k};
        mGeometry->ClearTriangleSubsets(&ground);
        mGeometry->MarkTriangle(&ground);
        mWater->RemoveTriangle(&water);
    }
}

void cTerrain::SetVertexHeight(uint32_t x, uint32_t y, float height)
{
    if (x < mVertexMinX || y < mVertexMinY || x > mVertexMaxX || y > mVertexMaxY) return;
    if (mGeometry->SetVertexHeight(x, y, height)) mWater->GrowDirtyRect(x, y);
}

void cTerrain::SetWaterVertexHeight(uint32_t x, uint32_t y, float height)
{
    if (x < mVertexMinX || y < mVertexMinY || x > mVertexMaxX || y > mVertexMaxY) return;
    mWater->SetVertexHeight(x, y, height);
}

void cTerrain::SetCollisionEnabled(bool enabled) { mGeometry->SetCollisionEnabled(enabled); }

nGZCompGeom::Vec3 cTerrain::GetVertexNormal(uint32_t x, uint32_t y)
{
    return mGeometry->mNormals[mGeometry->mStride * x + 2 * y];
}

float cTerrain::GetWaterHeight(uint32_t x, uint32_t y)
{
    if (x < mVertexMinX || y < mVertexMinY || x > mVertexMaxX || y > mVertexMaxY) return 0.0f;
    return mWater->GetVertexHeight(x, y);
}

void cTerrain::ShowLayer(int32_t layer, bool show)
{
    if (mLayerShown[layer] == show) return;
    mLayerShown[layer] = show;
    if (!mLayerShapes[layer] || !mGround) return;
    if (show)
        mGround->AddShape(mLayerShapes[layer].Get());
    else
        mGround->RemoveShape(mLayerShapes[layer].Get());
}

void cTerrain::ShowOverlay(bool show)
{
    if (mOverlayShown == show) return;
    mOverlayShown = show;
    if (!mOverlayShape || !mGround) return;
    if (show)
        mGround->AddShape(mOverlayShape.Get());
    else
        mGround->RemoveShape(mOverlayShape.Get());
}

bool cTerrain::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid());
    if (!data) return false;
    const uint32_t type = data->GetType();

    if (type == kWaterElevationChanged) {
        cRZAutoRefCount<nTSWorld::cWaterElevationChange> change;
        data->GetIGZUnknown()->QueryInterface(nTSWorld::cWaterElevationChange::kIid, change.AsPPVoid());
        SetWaterVertexHeight(change->mX, change->mY, change->mHeight);
        return true;
    }
    if (type == kTerrainElevationChanged) {
        cRZAutoRefCount<nTSWorld::cTerrainElevationChange> change;
        data->GetIGZUnknown()->QueryInterface(nTSWorld::cTerrainElevationChange::kIid, change.AsPPVoid());
        SetVertexHeight(change->mX, change->mY, change->mHeight);
        return true;
    }
    if (type == kCutoutAdded || type == kCutoutRemoved) {
        const int16_t id = static_cast<int16_t>(data->GetData1());
        auto *const object = static_cast<ifaces::cTSObject *>(TSGlobals()->GetObjectTable()->FindObject(id));
        if (!object) return true;
        if (object->GetAttribute(kCutoutKindAttribute) == kOptionalCutoutKind &&
            !OptionBitSet(kCutoutOptionBitA) && !OptionBitSet(kCutoutOptionBitB))
            return true;
        const TerrainTileRect tiles = CutoutTiles(object);
        InvalidateRegion(&tiles);
        return true;
    }
    if (type == kCurvedPoolAdded || type == kCurvedPoolRemoved) {
        auto *const pools = static_cast<nTSWorld::cIWorldCurvedPool *>(mWorld->GetCurvedPools());
        if (const CurvedPoolRecord *const pool = pools->GetPool(data->GetData1())) {
            const TerrainTileRect tiles = {pool->mTile[0] - 1, pool->mTile[1] - 1, pool->mTile[0] + 1, pool->mTile[1] + 1};
            InvalidateRegion(&tiles);
        }
        return true;
    }
    return false;
}

// 0x295eb0: the lot's size, the world database and terrain, the paint grid and its texture size, the paint and canvas
// materials, the geometry and water set up, the scene built.
void cTerrain::Load(int32_t width, int32_t height)
{
    if (mLoaded) Unload();
    mWidth = width;
    mHeight = height;
    mLotMinX = 0;
    mLotMinY = 0;
    mLotMaxX = width - 1;
    mLotMaxY = height - 1;
    mVertexMinX = 0;
    mVertexMinY = 0;
    mVertexMaxX = width;
    mVertexMaxY = height;

    cRZAutoRefCount<nTSWorld::cIWorldDB> world;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kWorldDBService, kWorldDBIid, world.AsPPVoid());
    mWorld = world.Get();
    mWorldTerrain = mWorld->GetTerrain();

    const uint32_t verticesPerTile = mWorldTerrain->GetVerticesPerTile();
    mPaintWidth = mWorld->GetWidth() * verticesPerTile + 1;
    mPaintHeight = mWorld->GetHeight() * verticesPerTile + 1;
    mPaintTextureWidth = PowerOfTwoAtLeast(mPaintWidth);
    mPaintTextureHeight = PowerOfTwoAtLeast(mPaintHeight);

    BuildPaintMaterials();
    const uint32_t paints = TSGlobals()->GetCatalog()->GetTerrainPaintCount();
    mPaints.resize(paints);
    mPaintTextures.resize(paints);
    mPaintNames.resize(paints);
    BuildCanvasMaterials();

    mGeometry->Setup(static_cast<cITerrain *>(this), width, height);
    mWater->Setup(width, height, static_cast<cITerrain *>(this));
    BuildScene();
    mLoaded = true;
}

// 0x2980d0
void cTerrain::Unload()
{
    if (!mLoaded) return;
    TearDownScene();
    for (std::set<TerrainGene> &subsets : mLayerSubsets) subsets.clear();
    mPaints.clear();
    mPaintTextures.clear();
    mPaintNames.clear();
    mLoaded = false;
}

// 0x295d60: cliffs repainted and the dirty layers rebuilt, their render groups reapplied when their subsets changed.
// ORIGINAL-BUG: 0x295d87 the overlay nodes are not checked for null (a system without overlay managers has none).
void cTerrain::Update()
{
    if (!mLoaded) return;
    cTerrainGeometryData *const geometry = mGeometry.Get();
    const bool cliffs = geometry->mCliffsDirty != 0;
    if (cliffs) {
        geometry->UpdateCliffs();
        MoveOverlayNodes();
    }
    const bool baseChanged = geometry->mSubsetsChanged[cTerrainGeometryData::kBaseKind] != 0;
    if (cliffs || baseChanged) {
        mLayerNodes[kBaseLayer]->Rebuild();
        if (baseChanged) {
            ApplyRenderGroups(kBaseLayer);
            ApplyOverlayGroups();
        }
        geometry->ClearSubsetsChanged(cTerrainGeometryData::kBaseKind);
        MoveOverlayNodes();
    }

    const bool paintChanged = geometry->mSubsetsChanged[cTerrainGeometryData::kLayerKind] != 0;
    if (cliffs || paintChanged) {
        mLayerNodes[kPaintLayer]->Rebuild();
        if (paintChanged) ApplyRenderGroups(kPaintLayer);
        geometry->ClearSubsetsChanged(cTerrainGeometryData::kLayerKind);
    }

    if (mWater->mDirty)
        mWater->Update();
    else if (!mWater->mSubsetsChanged)
        return;
    const bool waterChanged = mWater->mSubsetsChanged != 0;
    mLayerNodes[kWaterLayer]->Rebuild();
    if (waterChanged) ApplyRenderGroups(kWaterLayer);
    mWater->ClearSubsetsChanged();
}

// The two overlay nodes told their geometry moved (Update's, twice).
void cTerrain::MoveOverlayNodes()
{
    nGZSceneGraph::NodeTransformChanged(static_cast<cICompositionTreeNode *>(mOverlayNodes[0]->GetNode()));
    nGZSceneGraph::NodeTransformChanged(static_cast<cICompositionTreeNode *>(mOverlayNodes[1]->GetNode()));
}

// 0x296330: every lot triangle marked unless its floor is visible, the base and paint subsets of every lot tile, then
// every paint layer redrawn whole.
void cTerrain::RebuildTriangleMarks()
{
    for (uint32_t x = mLotMinX; x <= mLotMaxX; ++x) {
        for (uint32_t y = mLotMinY; y <= mLotMaxY; ++y) {
            for (uint32_t k = 0; k < 4; ++k) {
                const nTSWorld::WorldTile tile{static_cast<int32_t>(x), static_cast<int32_t>(y), 0,
                                               static_cast<int8_t>(kQuadrantOfTriangle[k])};
                const cTerrainGeometryData::TriangleCoord triangle{x, y, k};
                if (mWorld->GetFloorVisibility(&tile, nullptr))
                    mGeometry->UnmarkTriangle(&triangle);
                else
                    mGeometry->MarkTriangle(&triangle);
            }
            const nTSWorld::TerrainPoint point{static_cast<int32_t>(x), static_cast<int32_t>(y)};
            AssignTileBaseSubsets(&point);
            UpdateTilePaintSubsets(&point);
        }
    }
    const uint8_t layers = static_cast<uint8_t>(mWorldTerrain->GetPaintLayerCount());
    const nTSWorld::TerrainRect whole{0, 0, static_cast<int32_t>(mPaintWidth - 1), static_cast<int32_t>(mPaintHeight - 1)};
    for (uint8_t layer = 0; layer < layers; ++layer) RedrawPaintLayer(layer, &whole);
}

// 0x296520: every lot triangle given its room's water subset.
void cTerrain::AssignLotSubsets()
{
    cRZString base;
    GetLotSubsetBaseName(&base);
    for (uint32_t x = mLotMinX; x <= mLotMaxX; ++x)
        for (uint32_t y = mLotMinY; y <= mLotMaxY; ++y)
            for (uint32_t k = 0; k < 4; ++k) {
                const cWaterGeometryBuilder::TriangleCoord triangle{x, y, k};
                AssignLotSubset(&triangle, base.ToChar());
            }
}

// 0x298390: the paint of `paintRect` normalised, the paint subsets of the lot tiles in `tiles` reassigned and every
// paint layer's alpha texture redrawn over `paintRect`. Nothing when the tiles miss the lot.
void cTerrain::RedrawRegion(const TerrainTileRect *tiles, const nTSWorld::TerrainRect *paintRect)
{
    cGZRect lot{static_cast<int32_t>(mLotMinX), static_cast<int32_t>(mLotMinY), static_cast<int32_t>(mLotMaxX),
                static_cast<int32_t>(mLotMaxY)};
    const cGZRect area{tiles->minX, tiles->minY, tiles->maxX, tiles->maxY};
    if (!nGZGraphic4::cDraw2D::Intersect(&lot, &area, &lot)) return;
    mWorldTerrain->NormalizePaint(*paintRect);
    for (int32_t x = lot.left; x <= lot.right; ++x)
        for (int32_t y = lot.top; y <= lot.bottom; ++y) {
            const nTSWorld::TerrainPoint point{x, y};
            UpdateTilePaintSubsets(&point);
        }
    const uint8_t layers = static_cast<uint8_t>(mWorldTerrain->GetPaintLayerCount());
    const nTSWorld::TerrainRect rect = *paintRect;
    for (uint8_t layer = 0; layer < layers; ++layer) RedrawPaintLayer(layer, &rect);
}

// 0x2982c0: the base subsets of the lot tiles in `rect` reassigned and the base layer's render groups reapplied.
void cTerrain::InvalidateRegion(const TerrainTileRect *rect)
{
    cGZRect lot{static_cast<int32_t>(mLotMinX), static_cast<int32_t>(mLotMinY), static_cast<int32_t>(mLotMaxX),
                static_cast<int32_t>(mLotMaxY)};
    const cGZRect area{rect->minX, rect->minY, rect->maxX, rect->maxY};
    if (!nGZGraphic4::cDraw2D::Intersect(&lot, &area, &lot)) return;
    for (int32_t x = lot.left; x <= lot.right; ++x)
        for (int32_t y = lot.top; y <= lot.bottom; ++y) {
            const nTSWorld::TerrainPoint point{x, y};
            AssignTileBaseSubsets(&point);
        }
    ApplyRenderGroups(kBaseLayer);
}

// 0x297cf0: the tile's segments unmarked and given their base, paint and water subsets again.
void cTerrain::UpdateTileTriangles(const nTSWorld::WorldTile *tile)
{
    const uint32_t x = tile->x, y = tile->y;
    if (x < mLotMinX || y < mLotMinY || x > mLotMaxX || y > mLotMaxY) return;
    nTSWorld::TerrainList<uint8_t> layers;
    for (uint32_t k = 0; k < 4; ++k) {
        if (!(tile->segments & kQuadrantOfTriangle[k])) continue;
        const cTerrainGeometryData::TriangleCoord triangle{x, y, k};
        mGeometry->UnmarkTriangle(&triangle);
        AssignTileBaseSubset(&triangle);
        const nTSWorld::TerrainPoint point{tile->x, tile->y};
        mWorldTerrain->GetTileLayers(point, layers);
        AssignTilePaintSubsets(&triangle, &layers);
        cRZString base;
        GetLotSubsetBaseName(&base);
        const cWaterGeometryBuilder::TriangleCoord water{x, y, k};
        AssignLotSubset(&water, base.ToChar());
    }
}

// 0x294e90: the "Ground" shape-ref node with a shape per layer (two terrain geometry nodes and the water's geometry
// node with the water and compactor builders) and the overlay shape over the base node, in the scene's frame 0; then
// an overlay node per overlay manager the system has, drawing a terrain overlay geometry.
// ORIGINAL-BUG: 0x2950fa the scene manager is not checked for null.
void cTerrain::BuildScene()
{
    GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, mGround.AsPPVoid());
    mGround->SetShapeFlags(kGroundShapeFlags);
    mGround->RemoveLayerBits(0xffffffff);
    mGround->AddLayer("Ground");

    for (int32_t layer = 0; layer < kLayerCount; ++layer) {
        GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid,
                                mLayerShapes[layer].AsPPVoid());
        if (layer == kWaterLayer) {
            GZCOM()->GetClassObject(nGZSceneGraph::cGeometryNode::kTypeId, nGZSceneGraph::cIGeometryNode::kIid,
                                    mLayerNodes[layer].AsPPVoid());
            mLayerNodes[layer]->ClearParts();
            mLayerNodes[layer]->AddPart(mWater.Get());
            mLayerNodes[layer]->AddPart(mCompactor.Get());
        } else {
            mLayerNodes[layer] = cTerrainGeometryNode::Create(layer, mGeometry.Get());
        }
        mLayerShapes[layer]->AddPart(mLayerNodes[layer].Get(), 0);
        if (mLayerShown[layer]) mGround->AddShape(mLayerShapes[layer].Get());
    }

    GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, mOverlayShape.AsPPVoid());
    mOverlayShape->AddPart(mLayerNodes[kBaseLayer].Get(), 0);
    if (mOverlayShown) mGround->AddShape(mOverlayShape.Get());

    nGZSceneGraph::SetFlagInTree(mGround.Get(), kGroundTreeFlag, 1);
    TSGlobals()->GetGameStateController(); // asked for and not used
    cRZAutoRefCount<cISceneManager> scene(static_cast<cISceneManager *>(mSystem->GetSceneManager()));
    scene->AddNodeToFrame(mGround.Get(), 0);
    mGroundInScene = true;

    for (int32_t index = 0; index < 2; ++index) {
        void *const manager = mSystem->GetOverlayManager(index);
        if (!manager) continue;
        // Constructed through the hooked constructor's entry, as cFloor's is, so the tests can stand it in.
        void *const nodeMemory = ::operator new(cOverlayNode::kSize);
        mOverlayNodes[index] = static_cast<cIOverlayNode *>(
            nodeMemory ? cOverlayNodeAdapters::Construct(static_cast<cOverlayNode *>(nodeMemory), nullptr) : nullptr);
        auto *const geometry = new cTerrainOverlayGeometry;
        geometry->SetHelper(mGeometry.Get());
        geometry->BuildMasks();
        cIOverlayNode *const node = mOverlayNodes[index].Get();
        node->Init();
        if (index == 1) node->UnidentifiedSlot7(1); // the unidentified +0x84 word documented in cOverlayNode.h
        node->SetGeometry(geometry);
        node->SetGenerator(static_cast<cIOverlayGenerator *>(manager));
        scene->AddNodeToFrame(static_cast<cICompositionTreeNode *>(node->GetNode()), 0);
    }
}

// 0x296ce0: the scene's nodes taken out of its frame and every scene reference dropped, the overlay nodes shut down.
// ORIGINAL-BUG: 0x296d2f the scene manager is not checked for null.
void cTerrain::TearDownScene()
{
    if (mGroundInScene) {
        cRZAutoRefCount<cISceneManager> scene(static_cast<cISceneManager *>(mSystem->GetSceneManager()));
        scene->RemoveNodeFromFrame(mGround.Get(), 0);
        for (const cRZAutoRefCount<cIOverlayNode> &node : mOverlayNodes)
            if (node) scene->RemoveNodeFromFrame(static_cast<cICompositionTreeNode *>(node->GetNode()), 0);
        mGroundInScene = false;
    }
    mOverlayShape = nullptr;
    for (int32_t layer = 0; layer < kLayerCount; ++layer) {
        mLayerShapes[layer] = nullptr;
        mLayerNodes[layer] = nullptr;
    }
    mGround = nullptr;
    for (cRZAutoRefCount<cIOverlayNode> &node : mOverlayNodes) {
        if (!node) continue;
        node->Shutdown();
        node = nullptr;
    }
}

// 0x296920: a "TerrainPaint" material for every catalogue paint not flagged 1, its alpha map "alpha_<paint>" scaled
// to the paint grid's share of its texture.
// ORIGINAL-BUG: 0x2969a6 the catalogue's product is not checked for null.
void cTerrain::BuildPaintMaterials()
{
    nGZSceneGraph::cIMaterialManager *const materials = GetCachedQueriedObject();
    cITSCatalog *const catalog = TSGlobals()->GetCatalog();
    const uint32_t paints = catalog->GetTerrainPaintCount();
    for (uint32_t index = 0; index < paints; ++index) {
        cRZAutoRefCount<cITSProductTerrainPaint> paint(
            static_cast<cITSProductTerrainPaint *>(catalog->GetTerrainPaintAt(index)));
        if (paint->TestFlags(kHiddenPaintFlag)) continue;

        const cRZString name(paint->GetName());
        cRZAutoRefCount<nGZSceneGraph::cIMaterialDefinition> material;
        GZCOM()->GetClassObject(nGZSceneGraph::cMaterialDefinition::kClassId, nGZSceneGraph::cIMaterialDefinition::kIid,
                                material.AsPPVoid());
        material->SetMaterialName(name.ToChar());
        material->SetMaterialType("TerrainPaint");
        material->SetProperty("paintTexture", name.ToChar());
        cRZString alphaMap;
        alphaMap.Sprintf("alpha_%s", name.ToChar());
        material->SetProperty("alphaMap", alphaMap.ToChar());

        const float verticesPerTile = static_cast<float>(static_cast<uint32_t>(mWorldTerrain->GetVerticesPerTile()));
        char scale[0x40];
        nGZCommandParser::FormatDecimal(verticesPerTile / static_cast<float>(mPaintTextureWidth), scale, sizeof(scale), 6);
        material->SetProperty("alphaMapScaleU", scale);
        nGZCommandParser::FormatDecimal(verticesPerTile / static_cast<float>(mPaintTextureHeight), scale, sizeof(scale), 6);
        material->SetProperty("alphaMapScaleV", scale);
        if (materials) materials->AddMaterial(material.Get(), 0);
    }
}

// 0x296640: the two canvas materials over the world's base paint, the plain one and the one with cutouts.
void cTerrain::BuildCanvasMaterials()
{
    cRZString base;
    mWorldTerrain->GetBasePaintName(base);
    nGZSceneGraph::cIMaterialManager *const materials = GetCachedQueriedObject();
    cRZAutoRefCount<nGZSceneGraph::cIMaterialDefinition> canvas, cutoutCanvas;
    GZCOM()->GetClassObject(nGZSceneGraph::cMaterialDefinition::kClassId, nGZSceneGraph::cIMaterialDefinition::kIid,
                            canvas.AsPPVoid());
    GZCOM()->GetClassObject(nGZSceneGraph::cMaterialDefinition::kClassId, nGZSceneGraph::cIMaterialDefinition::kIid,
                            cutoutCanvas.AsPPVoid());

    mCanvasMaterialName.mString = "ter_canvas_" + base.mString;
    canvas->SetMaterialName(mCanvasMaterialName.ToChar());
    canvas->SetMaterialType("TerrainCanvasShader");
    canvas->SetProperty("texture", base.ToChar());

    mCutoutCanvasMaterialName.mString = "ter_canvas_cutout" + base.mString;
    cutoutCanvas->SetMaterialName(mCutoutCanvasMaterialName.ToChar());
    cutoutCanvas->SetMaterialType("TerrainCanvasShader");
    cutoutCanvas->SetProperty("texture", base.ToChar());
    cutoutCanvas->SetProperty("hasCutout", "true");

    if (materials) {
        materials->AddMaterial(canvas.Get(), 0);
        materials->AddMaterial(cutoutCanvas.Get(), 0);
    }
}

// 0x2971a0: each of the layer's subsets bound to its gene's material and put in "Ground" and in "GroundCanvas" or
// "GroundNoCanvas": the base layer's always canvas, a paint "lottexture..." one unless it is a beach or a cliff paint.
// A cutout's base subset is in "GroundNoCanvas" too. Runs loaded: the layer's shape is used unchecked (0x2971a7).
void cTerrain::ApplyRenderGroups(int32_t layer)
{
    nGZSceneGraph::cIShape *const shape = mLayerShapes[layer].Get();
    for (const TerrainGene &gene : mLayerSubsets[layer]) {
        const char *const subset = gene.mName.ToChar();
        shape->BindMaterial(gene.mBase.ToChar(), subset);
        shape->SetSubsetWord(gene.mWeight, subset);
        shape->ClearRenderGroupMask(0xffffffff, subset);
        shape->AddRenderGroup("Ground", subset);
        const bool canvas = layer == kBaseLayer ||
                            (layer != kWaterLayer && gene.mName.StartsWith("lottexture", 10, true) &&
                             !rzstring::EndsWith(gene.mName, "beach", 5, true) &&
                             !rzstring::EndsWith(gene.mName, "cliff", 5, true));
        shape->AddRenderGroup(canvas ? "GroundCanvas" : "GroundNoCanvas", subset);
        if (gene.mFlag) shape->AddRenderGroup("GroundNoCanvas", subset);
    }
}

// 0x297330: the overlay shape's subsets (the base layer's) lit by "terrainLightingMaterial" in all three groups.
void cTerrain::ApplyOverlayGroups()
{
    if (!mOverlayShape) return;
    for (const TerrainGene &gene : mLayerSubsets[kBaseLayer]) {
        const char *const subset = gene.mName.ToChar();
        mOverlayShape->BindMaterial("terrainLightingMaterial", subset);
        mOverlayShape->SetSubsetWord(gene.mWeight, subset);
        mOverlayShape->ClearRenderGroupMask(0xffffffff, subset);
        mOverlayShape->AddRenderGroup("Ground", subset);
        mOverlayShape->AddRenderGroup("GroundCanvas", subset);
        mOverlayShape->AddRenderGroup("GroundNoCanvas", subset);
    }
}

// 0x2970f0: the four base subsets of a lot tile.
void cTerrain::AssignTileBaseSubsets(const nTSWorld::TerrainPoint *tile)
{
    const uint32_t x = tile->x, y = tile->y;
    if (x < mLotMinX || y < mLotMinY || x > mLotMaxX || y > mLotMaxY) return;
    for (uint32_t k = 0; k < 4; ++k) {
        const cTerrainGeometryData::TriangleCoord triangle{x, y, k};
        AssignTileBaseSubset(&triangle);
    }
}

// 0x296e60: an unmarked lot triangle's base subset "<canvas>_<sky key>_<x/8>_<y/8>", over the cutout canvas when a
// curved pool or a cutout object covers it; the subset recorded in the base layer's genes.
// ORIGINAL-BUG: 0x296f3f, 0x296f82 the world's partitions and curved pools are not checked for null.
void cTerrain::AssignTileBaseSubset(const cTerrainGeometryData::TriangleCoord *coord)
{
    if (coord->x < mLotMinX || coord->y < mLotMinY || coord->x > mLotMaxX || coord->y > mLotMaxY) return;
    if (mGeometry->IsMarked(coord)) return;

    const nTSWorld::WorldTile tile{static_cast<int32_t>(coord->x), static_cast<int32_t>(coord->y), 0,
                                   static_cast<int8_t>(kQuadrantOfTriangle[coord->k])};
    const int32_t key = QuadrantSkyKey(coord);
    auto *const pools = static_cast<nTSWorld::cIWorldCurvedPool *>(mWorld->GetCurvedPools());
    float centre[3];
    QuadrantCentre(coord, centre);
    const bool cutout = pools->FindPoolAt(centre[0], centre[1], nullptr) || TileHasCutout(&tile);
    const cRZString &base = cutout ? mCutoutCanvasMaterialName : mCanvasMaterialName;

    cRZString name;
    name.Sprintf("%s_%d_%d_%d", base.ToChar(), key, coord->x >> 3, coord->y >> 3);
    mGeometry->SetBaseSubsetByName(coord, name.ToChar());

    TerrainGene gene;
    gene.mName.mString = name.mString;
    gene.mBase.mString = base.mString;
    gene.mWeight = key;
    gene.mFlag = cutout;
    mLayerSubsets[kBaseLayer].insert(gene);
}

// 0x297910: the paint subsets of a lot tile's four triangles, from the paint layers on the tile.
void cTerrain::UpdateTilePaintSubsets(const nTSWorld::TerrainPoint *tile)
{
    const uint32_t x = tile->x, y = tile->y;
    if (x < mLotMinX || y < mLotMinY || x > mLotMaxX || y > mLotMaxY) return;
    nTSWorld::TerrainList<uint8_t> layers;
    for (uint32_t k = 0; k < 4; ++k) {
        mWorldTerrain->GetTileLayers(*tile, layers);
        const cTerrainGeometryData::TriangleCoord triangle{x, y, k};
        AssignTilePaintSubsets(&triangle, &layers);
    }
}

// 0x2974c0: an unmarked lot triangle's paint subsets, one "<paint>_<sky key>_<x/8>_<y/8>" per layer on it, each
// recorded in the paint layer's genes.
// ORIGINAL-BUG: 0x29758c the world's partitions are not checked for null.
void cTerrain::AssignTilePaintSubsets(const cTerrainGeometryData::TriangleCoord *coord,
                                      const nTSWorld::TerrainList<uint8_t> *layers)
{
    if (coord->x < mLotMinX || coord->y < mLotMinY || coord->x > mLotMaxX || coord->y > mLotMaxY) return;
    if (mGeometry->IsMarked(coord)) return;

    const int32_t key = QuadrantSkyKey(coord);
    std::vector<cRZString> names;
    cRZString paint;
    const int32_t count = static_cast<int32_t>(layers->size());
    for (int32_t index = 0; index < count; ++index) {
        GetPaintLayerName((*layers)[index], &paint);
        names.emplace_back();
        cRZString &name = names.back();
        name.Sprintf("%s_%d_%d_%d", paint.ToChar(), key, coord->x >> 3, coord->y >> 3);

        TerrainGene gene;
        gene.mName.mString = name.mString;
        gene.mBase.mString = paint.mString;
        gene.mWeight = key;
        mLayerSubsets[kPaintLayer].insert(gene);
    }
    mGeometry->SetLayerSubsetsByNames(coord, &names);
}

// 0x295ea0
void cTerrain::GetPaintLayerName(uint8_t layer, cRZString *out) { mWorldTerrain->GetPaintLayerName(layer, out); }

// 0x298200: the paint layer's alpha texture (made on first use) dirtied over `rect` and redrawn.
// ORIGINAL-BUG: 0x29828a the texture's procedural face is not checked for null.
void cTerrain::RedrawPaintLayer(uint8_t layer, const nTSWorld::TerrainRect *rect)
{
    if (layer >= mPaints.size()) return;
    if (!mPaints[layer]) BuildPaintTexture(layer);
    mPaints[layer]->GrowDirty(rect);
    if (cIGZUnknown *const texture = mPaintTextures[layer].Get()) {
        cRZAutoRefCount<nGZSceneGraph::cIProceduralTexture> procedural;
        texture->QueryInterface(nGZSceneGraph::cIProceduralTexture::kIid, procedural.AsPPVoid());
        procedural->Redraw();
    }
}

// 0x294c90: the paint layer's alpha texture "alpha_<paint>": a procedural A8 texture of the paint texture size drawn
// by a new strategy, added to the texture manager.
// ORIGINAL-BUG: 0x294de7 the procedural texture the director makes is not checked for null.
void cTerrain::BuildPaintTexture(uint8_t layer)
{
    if (layer >= mPaints.size() || mPaints[layer]) return;
    cRZString paint;
    GetPaintLayerName(layer, &paint);
    mPaintNames[layer].Sprintf("alpha_%s", paint.ToChar());
    mPaints[layer] = new cTerrainPaintAlphaTextureUpdateStrategy(layer, this);

    cRZAutoRefCount<nGZSceneGraph::cIProceduralTexture> texture;
    GZCOM()->GetClassObject(kProceduralTextureClass, nGZSceneGraph::cIProceduralTexture::kIid, texture.AsPPVoid());
    texture->CreateClosest(mPaints[layer].Get(), mPaintTextureWidth, mPaintTextureHeight, 1, 8, 8, 1.0f);
    mPaintTextures[layer] =
        nGZSceneGraph::cTextureHandle(nGZSceneGraph::TextureManager()->Add(texture.Get(), mPaintNames[layer].ToChar(), 1));
}

// 0x295870 (__cdecl): whether an object on the tile cuts the terrain: a cutout-kind object (attribute 0x3b of 0x9c)
// not flagged 0x20000, or a multi-tile one whose tracker's first host's main object is of that kind (only the first
// host's kind is checked, 0x295961..0x295975) and none of whose hosts' main objects is flagged 0x20000 or 0x10000
// (the flag loop walks every host).
// ORIGINAL-BUG: 0x295959 the tracker's first host is not checked for null; a host chain that loops never ends.
bool __cdecl cTerrain::TileHasCutout(const nTSWorld::WorldTile *tile)
{
    const int32_t count = worldsvc::CachedWorldDB()->CountObjects(tile);
    for (int32_t index = 0; index < count; ++index) {
        auto *const object = static_cast<ifaces::cTSObject *>(worldobjects::TileObject(index, tile, 1));
        if (!object) continue;
        if (!object->ForwardsPrimitives()) {
            if (object->GetAttribute(kCutoutKindAttribute) == kOptionalCutoutKind && !object->TestFlags(kCutoutExempt))
                return true;
            continue;
        }
        cRZAutoRefCount<ifaces::ObjectTracker> tracker;
        if (!object->QueryInterface(kTrackerIid, tracker.AsPPVoid())) continue;
        cRZAutoRefCount<ifaces::ObjectTrackerHost> host(tracker->GetHost());
        if (host->GetMainObject()->GetAttribute(kCutoutKindAttribute) != kOptionalCutoutKind) continue;
        bool cuts = true;
        while (host && cuts) {
            if (host->GetMainObject()->TestFlags(kCutoutExempt) || host->GetMainObject()->TestFlags(kHostCutoutExempt))
                cuts = false;
            host = host->GetNextHost();
        }
        if (cuts) return true;
    }
    return false;
}

// The sky sample key of the room at a triangle's quadrant centre.
int32_t cTerrain::QuadrantSkyKey(const cTerrainGeometryData::TriangleCoord *coord)
{
    float centre[3];
    QuadrantCentre(coord, centre);
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(mWorld->GetPartitions());
    return SkySampleKey(static_cast<uint16_t>(partitions->GetRoomAtPosition(centre, 0, false)));
}

} // namespace nTSSG
