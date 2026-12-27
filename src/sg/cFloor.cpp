#include "sg/cFloor.h"
#include "sg/FloorReflection.h"

#include "gz/cFloatEvents.h"
#include "gz/cGZEventReflector.h"
#include "gz/cIGZCOM.h"
#include "misc/UtilitiesE.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/RoofFaces.h"
#include "sg/SGLightingReceivers.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cFloorGeometryNode.h"
#include "sg/cFloorThicknessGeometryNode.h"
#include "sg/cLightMapManager.h"
#include "sg/cLightingManager.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cOverlayNode.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTerrainOverlayGeometry.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSOverlayManager.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWorldCurvedPool.h"

#include <bit>
#include <cstring>
#include <new>

namespace nTSSG {
namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIMaterialManager;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::ShapeMaterialHandle;
using nTSWorld::cIWorldDB;
using nTSWorld::WorldTile;

constexpr uint32_t kCompositionNodeClsid = 0xfc700d40, kCompositionNodeIid = 0x4512dd13;
constexpr uint32_t kShapeNodeClsid = 0x65245517, kShapeClsid = 0xfc6eb1f7, kShapeIid = 0x3c6eb1f0;
constexpr uint32_t kFloorGeometryClsid = 0x8bcf8334, kThicknessGeometryClsid = 0x6c4c96b3;
constexpr uint32_t kGeometryNodeIid = 0x5ba38381;
constexpr uint32_t kReflectionCameraClsid = 0x0c152b8e, kReflectionCameraIid = 0x0c152b84;
constexpr uint32_t kOverlayManagerClsid = 0xac22fa8d;
// The water canvas material's two animated attributes.
constexpr uint32_t kAlphaScaleEvent = 0x09f5fdb0, kAlphaOffsetEvent = 0x09f5fdb6;

// Flags set down each node tree, and the mask of all four quadrants of a tile.
constexpr uint32_t kFloorTreeFlag = 0x12, kThicknessTreeFlag = 0x1e, kCeilingTreeFlag = 0x1d;
constexpr uint32_t kAllQuadrants = 0xf;

constexpr const char *kFloorSubset = "floorTile_%s_room_%d_sector_%d_%d_grid_%s_p%d%s";
constexpr const char *kStageSubset = "stageTile_%s_room_%d_sector_%d_%d_grid_%s_p%d%s";
constexpr const char *kThicknessSubset = "floorTile_%s_room_%d_sector_%d_%d_grid_%s";
constexpr const char *kCeilingSubset = "ceilingTile_%s_room_%d_sector_%d_%d";
constexpr const char *kThicknessMaterial = "FloorThickness";
constexpr const char *kEmptyShader = "tileshaderempty"; // a surface with nothing drawn

// An interface of a held geometry node, released when it goes.
template <class T> cRZAutoRefCount<T> Query(const cRZAutoRefCount<cIGZUnknown> &object)
{
    cRZAutoRefCount<T> face;
    object->QueryInterface(T::kIid, face.AsPPVoid());
    return face;
}

cIWorldDB *RzWorldDB() { return static_cast<cIWorldDB *>(GetWorldDB()); }

// The tile's three coordinates and quadrants, the form the geometry nodes take.
FloorTileMask AsMask(const WorldTile *tile) { return std::bit_cast<FloorTileMask>(*tile); }

FloorUse AsUse(const WorldTile *tile)
{
    FloorUse use = {};
    use.key = {tile->x, tile->y, tile->level};
    use.flags = static_cast<uint8_t>(tile->segments);
    return use;
}

// The centre of the tile's quadrant, and the room number there (as the lighting keys it).
void QuadrantCentreOf(float (&centre)[3], const WorldTile &tile)
{
    const worldmath::TileQuadrant quadrant = std::bit_cast<worldmath::TileQuadrant>(tile);
    worldmath::QuadrantCentre(centre, &quadrant);
}

uint32_t RoomAt(cIWorldDB *db, const float (&centre)[3])
{
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(db->GetPartitions());
    return SkySampleKey(static_cast<uint16_t>(partitions->GetRoomAtPosition(centre, 0, false)));
}

bool SameName(const char *a, const char *b)
{
    if (!a || !b) return a == b;
    return _stricmp(a, b) == 0;
}

} // namespace

bool FloorTileGroupLess::operator()(const FloorTileGroup &a, const FloorTileGroup &b) const
{
    if (const int c = std::strcmp(a.floorMaterial.ToChar(), b.floorMaterial.ToChar())) return c < 0;
    if (const int c = std::strcmp(a.ceilingMaterial.ToChar(), b.ceilingMaterial.ToChar())) return c < 0;
    if (a.floorRoom != b.floorRoom) return a.floorRoom < b.floorRoom;
    if (a.ceilingRoom != b.ceilingRoom) return a.ceilingRoom < b.ceilingRoom;
    if (a.sectorX != b.sectorX) return a.sectorX < b.sectorX;
    if (a.sectorY != b.sectorY) return a.sectorY < b.sectorY;
    if (a.floorLight != b.floorLight) return a.floorLight < b.floorLight;
    if (a.ceilingLight != b.ceilingLight) return a.ceilingLight < b.ceilingLight;
    if (a.pool != b.pool) return a.pool < b.pool;
    if (a.stage != b.stage) return a.stage < b.stage;
    if (a.noCeiling != b.noCeiling) return a.noCeiling < b.noCeiling;
    return !a.cutout && b.cutout;
}

cFloor::cFloor()
{
    static_assert(offsetof(cFloor, mRootNode) == 0x14 && offsetof(cFloor, mFloorGeometry) == 0x34 &&
                  offsetof(cFloor, mTileGroups) == 0x40 && offsetof(cFloor, mPendingGroups) == 0x48 &&
                  offsetof(cFloor, mWaterCanvasMaterial) == 0x50 && offsetof(cFloor, mDirty) == 0x70 &&
                  offsetof(cFloor, mAlphaScaleIndex) == 0x74 && offsetof(cFloor, mWaterCanvasScale) == 0x7c &&
                  offsetof(cFloor, mLightMaps) == 0x80 && offsetof(cFloor, mReflectionCamera) == 0x88 &&
                  offsetof(cFloor, mOverlayNode) == 0x90,
                  "cFloor layout");
}

cFloor::~cFloor() = default;

cFloor *__cdecl CreateFloor() { return new cFloor; }

uint32_t __cdecl FloorClassId() { return cFloor::kClassId; }

bool cFloor::QueryInterface(uint32_t iid, void **out)
{
    if (out && (iid == 1 || iid == kIid)) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

void cFloor::Init(int32_t width, int32_t height, int32_t level)
{
    cIGZCOM *const com = GZCOM();
    com->GetClassObject(kCompositionNodeClsid, kCompositionNodeIid, mRootNode.AsPPVoid());
    GZCOM()->GetClassObject(kShapeNodeClsid, cIShapeRefNode::kIid, mFloorNode.AsPPVoid());
    GZCOM()->GetClassObject(kShapeNodeClsid, cIShapeRefNode::kIid, mThicknessNode.AsPPVoid());
    GZCOM()->GetClassObject(kShapeNodeClsid, cIShapeRefNode::kIid, mWaterCanvasNode.AsPPVoid());
    GZCOM()->GetClassObject(kShapeNodeClsid, cIShapeRefNode::kIid, mCeilingNode.AsPPVoid());
    cRZAutoRefCount<cIShape> canvasShape;
    GZCOM()->GetClassObject(kShapeClsid, kShapeIid, canvasShape.AsPPVoid());
    GZCOM()->GetClassObject(kShapeClsid, kShapeIid, mFloorShape.AsPPVoid());
    GZCOM()->GetClassObject(kShapeClsid, kShapeIid, mThicknessShape.AsPPVoid());
    GZCOM()->GetClassObject(kShapeClsid, kShapeIid, mCeilingShape.AsPPVoid());

    mFloorNode->AddShape(mFloorShape.Get());
    mFloorNode->AddChild(mThicknessNode.Get());
    mThicknessNode->AddShape(mThicknessShape.Get());
    mCeilingNode->AddShape(mCeilingShape.Get());
    mWaterCanvasNode->AddShape(canvasShape.Get());
    mRootNode->AddChild(mFloorNode.Get());
    mRootNode->AddChild(mCeilingNode.Get());
    mFloorNode->SetShapeFlags(0x82);
    nGZSceneGraph::SetFlagInTree(mRootNode.Get(), kFloorTreeFlag, 1);
    nGZSceneGraph::SetFlagInTree(mThicknessNode.Get(), kThicknessTreeFlag, 1);
    mCeilingNode->SetShapeFlags(0x82);
    nGZSceneGraph::SetFlagInTree(mCeilingNode.Get(), kCeilingTreeFlag, 1);
    mRootNode->RemoveChild(mCeilingNode.Get()); // the ceiling starts hidden
    nGZSceneGraph::SetFlagInTree(mWaterCanvasNode.Get(), kFloorTreeFlag, 1);

    GZCOM()->GetClassObject(kFloorGeometryClsid, kGeometryNodeIid, mFloorGeometry.AsPPVoid());
    mFloorShape->AddPart(mFloorGeometry.Get(), 0);
    canvasShape->AddPart(mFloorGeometry.Get(), 0);
    GZCOM()->GetClassObject(kThicknessGeometryClsid, kGeometryNodeIid, mThicknessGeometry.AsPPVoid());
    mThicknessShape->AddPart(mThicknessGeometry.Get(), 0);
    GZCOM()->GetClassObject(kFloorGeometryClsid, kGeometryNodeIid, mCeilingGeometry.AsPPVoid());
    mCeilingShape->AddPart(mCeilingGeometry.Get(), 0);

    const auto floorGeometry = Query<cIFloorGeometryNode>(mFloorGeometry);
    floorGeometry->Initialize(false);
    floorGeometry->SetGrid(level, width, height);
    const auto ceilingGeometry = Query<cIFloorGeometryNode>(mCeilingGeometry);
    ceilingGeometry->Initialize(true);
    ceilingGeometry->SetGrid(level, width, height);
    const auto thicknessGeometry = Query<cIFloorThicknessGeometryNode>(mThicknessGeometry);
    thicknessGeometry->Initialize();
    thicknessGeometry->SetLevel(level);

    mLevel = level;
    mWidth = width;
    mHeight = height;
    mTileGroups.clear();
    mPendingGroups.clear();
    cRZString floorTag;
    floorTag.Sprintf("floor%08x", level);
    nGZSceneGraph::SetNodeTag(mFloorNode.Get(), floorTag.ToChar());
    cRZString ceilingTag;
    ceilingTag.Sprintf("ceiling%08x", level);
    nGZSceneGraph::SetNodeTag(mCeilingNode.Get(), ceilingTag.ToChar());

    mLightMaps = static_cast<cITSSGSystemLightMapSlot *>(GetCachedStateService())->GetLightMapManager();
    GZCOM()->GetClassObject(kReflectionCameraClsid, kReflectionCameraIid, mReflectionCamera.AsPPVoid());

    if (level != 0) {
        GZCOM()->GetClassObject(kOverlayManagerClsid, cITSOverlayManager::kIid, mOverlayManager.AsPPVoid());
        if (mOverlayManager) {
            mOverlayManager->Init();
            mOverlayManager->SetGridSize(RzWorldDB()->GetTileSize(), width, height);
            // Constructed through the hooked constructor's entry, as the lot skirt's is, so the tests can stand it in.
            void *const nodeMemory = ::operator new(cOverlayNode::kSize);
            mOverlayNode = static_cast<cIOverlayNode *>(
                nodeMemory ? cOverlayNodeAdapters::Construct(static_cast<cOverlayNode *>(nodeMemory), nullptr) : nullptr);
            auto *const geometry = new cFloorOverlayGeometry;
            geometry->mLevel = level;
            geometry->SetHelper(floorGeometry->GetTerrainData());
            geometry->BuildMasks();
            mOverlayNode->Init();
            mOverlayNode->SetMaterial(5, "OverlayShadowFloorMaterial");
            mOverlayNode->UnidentifiedSlot7(1);
            mOverlayNode->SetGeometry(geometry);
            mOverlayNode->SetGenerator(reinterpret_cast<cIOverlayGenerator *>(mOverlayManager.Get()));
            static_cast<cISceneManager *>(GetCachedLevelService())
                ->AddNodeToFrame(static_cast<cICompositionTreeNode *>(mOverlayNode->GetNode()), level);
        }
    }
}

void cFloor::Shutdown()
{
    mFloorNode = nullptr;
    mWaterCanvasNode = nullptr;
    mRootNode = nullptr;
    mFloorShape = nullptr;
    mThicknessShape = nullptr;
    mCeilingShape = nullptr;
    mReflectionCamera = nullptr;
    if (mOverlayNode) {
        auto *const node = static_cast<cICompositionTreeNode *>(mOverlayNode->GetNode());
        if (node && node->GetParent()) node->GetParent()->RemoveChild(node);
        mOverlayNode->Shutdown();
        mOverlayNode = nullptr;
    }
    if (mOverlayManager) {
        mOverlayManager->Shutdown();
        mOverlayManager = nullptr;
    }
}

void cFloor::SetTileSide(bool floorSide, const char *material, const WorldTile *tile, uint16_t rotation, bool pool)
{
    cIWorldDB *const db = worldsvc::CachedWorldDB();
    // ORIGINAL-BUG: 0x293c70 a pattern the catalogue does not have passes a null material to SetTile, which reads it.
    if (floorSide) {
        nTSWorld::WorldName name = db->GetFloorPatternNameB(tile);
        if (SameName(name.text, db->GetEmptyPatternName().text)) name = db->GetUnderlayPatternName();
        const char *const ceiling = FloorPatternMaterial(&name.text);
        const auto ceilingRotation = static_cast<uint16_t>(db->GetFloorRotationB(tile));
        SetTile(material, ceiling, rotation, ceilingRotation, tile, pool);
    } else {
        nTSWorld::WorldName name = db->GetFloorPatternName(tile);
        if (SameName(name.text, db->GetEmptyPatternName().text)) name = db->GetDefaultPatternName();
        const char *const floor = FloorPatternMaterial(&name.text);
        const auto floorRotation = static_cast<uint16_t>(db->GetFloorRotation(tile));
        SetTile(floor, material, floorRotation, rotation, tile, pool);
    }
}

void cFloor::SetTile(const char *floorMaterial, const char *ceilingMaterial, uint16_t floorRotation,
                     uint16_t ceilingRotation, const WorldTile *tile, bool pool)
{
    if (!mFloorGeometry) return;
    cIWorldDB *const db = worldsvc::CachedWorldDB();
    cRZString subset;
    float centre[3];
    QuadrantCentreOf(centre, *tile);
    const uint32_t room = RoomAt(db, centre);
    const char *const grid = pool ? "yes" : "no";
    const uint32_t sectorX = static_cast<uint32_t>(tile->x) >> 3;
    const uint32_t sectorY = static_cast<uint32_t>(tile->y) >> 3;
    uint32_t ceilingRoom = 0;
    const FloorUse use = AsUse(tile);
    const int32_t floorLight = mLightMaps->AcquireFloor(&use);
    const bool stage = db->GetDeckFoundation(tile) == 4;
    auto *const curvedPools = static_cast<nTSWorld::cIWorldCurvedPool *>(db->GetCurvedPools());
    const bool cutout = curvedPools->FindPoolAt(centre[0], centre[1], nullptr) && centre[2] == 0.0f;
    subset.Sprintf(stage ? kStageSubset : kFloorSubset, floorMaterial, room, sectorX, sectorY, grid, floorLight,
                   cutout ? "hasCutout" : "no");
    const FloorTileMask mask = AsMask(tile);
    const auto floorGeometry = Query<cIFloorGeometryNode>(mFloorGeometry);
    floorGeometry->AddTiles(&mask, subset.ToChar(), floorRotation);

    if (mThicknessGeometry && mLevel > 0) {
        const auto thickness = Query<cIFloorThicknessGeometryNode>(mThicknessGeometry);
        if (!pool && std::strcmp(kEmptyShader, floorMaterial) != 0) {
            subset.Sprintf(kThicknessSubset, kThicknessMaterial, room, sectorX, sectorY, "no");
            thickness->AddTiles(&mask, subset.ToChar());
        } else {
            thickness->RemoveTiles(&mask);
        }
    }

    int32_t ceilingLight = -1;
    bool noCeiling = false;
    if (mCeilingGeometry && mLevel > 0) {
        const auto ceilingGeometry = Query<cIFloorGeometryNode>(mCeilingGeometry);
        if (!pool && std::strcmp(kEmptyShader, ceilingMaterial) != 0) {
            // The ceiling is lit and roomed from the level below.
            WorldTile below = *tile;
            --below.level;
            float belowCentre[3];
            QuadrantCentreOf(belowCentre, below);
            const FloorUse belowUse = AsUse(&below);
            ceilingLight = mLightMaps->AcquireFloor(&belowUse);
            ceilingRoom = RoomAt(db, belowCentre);
            cRZString ceilingSubset;
            ceilingSubset.Sprintf(kCeilingSubset, ceilingMaterial, ceilingRoom, sectorX, sectorY);
            ceilingGeometry->AddTiles(&mask, ceilingSubset.ToChar(), ceilingRotation);
        } else {
            ceilingGeometry->RemoveTiles(&mask);
        }
    } else {
        noCeiling = true;
    }

    const FloorTileGroup group{cRZString(floorMaterial), cRZString(ceilingMaterial), room,
                               ceilingRoom,              sectorX,                    sectorY,
                               floorLight,               ceilingLight,               pool,
                               stage,                    cutout,                     noCeiling};
    if (mTileGroups.find(group) == mTileGroups.end()) {
        mTileGroups.insert(group);
        mPendingGroups.insert(group);
    }
    mDirty = true;
}

void cFloor::SetFloor(const char *material, const WorldTile *tile, uint16_t rotation, bool pool)
{
    SetTileSide(true, material, tile, rotation, pool);
}

void cFloor::SetCeiling(const char *material, const WorldTile *tile, uint16_t rotation, bool pool)
{
    SetTileSide(false, material, tile, rotation, pool);
}

void cFloor::RemoveTile(const WorldTile *tile)
{
    cIWorldDB *const db = RzWorldDB();
    const FloorTileMask mask = AsMask(tile);
    if (mFloorGeometry) {
        const auto floorGeometry = Query<cIFloorGeometryNode>(mFloorGeometry);
        floorGeometry->RemoveTiles(&mask);
        if (!db->HasAnyFloorAbove(tile, kAllQuadrants, true)) {
            const FloorUse use = AsUse(tile);
            mLightMaps->ReleaseFloor(&use);
        }
        mDirty = true;
    }
    if (mThicknessGeometry && tile->level > 0) Query<cIFloorThicknessGeometryNode>(mThicknessGeometry)->RemoveTiles(&mask);
    if (mCeilingGeometry && tile->level > 0) Query<cIFloorGeometryNode>(mCeilingGeometry)->RemoveTiles(&mask);
}

void cFloor::SetCornerHeight(int32_t x, int32_t y, float height)
{
    const int32_t corner[3] = {x, y, mLevel};
    const auto floorGeometry = Query<cIFloorGeometryNode>(mFloorGeometry);
    floorGeometry->SetTileHeight(corner, height);
    const auto ceilingGeometry = Query<cIFloorGeometryNode>(mCeilingGeometry);
    ceilingGeometry->SetTileHeight(corner, height);
    mDirty = true;
}

void cFloor::SetThickness(bool thick, bool deferred)
{
    if (deferred) {
        mThicknessPending = true;
        return;
    }
    const auto floorGeometry = Query<cIFloorGeometryNode>(mFloorGeometry);
    floorGeometry->SetThickness(thick);
    const auto ceilingGeometry = Query<cIFloorGeometryNode>(mCeilingGeometry);
    ceilingGeometry->SetThickness(thick);
}

void cFloor::ShowCeiling(bool show)
{
    if (!mCeilingNode) return;
    cICompositionTreeNode *const parent = mCeilingNode->GetParent();
    if (show) {
        if (!parent)
            static_cast<cISceneManager *>(GetCachedSceneManager())->AddChildNode(mRootNode.Get(), mCeilingNode.Get());
    } else if (parent) {
        mRootNode->RemoveChild(mCeilingNode.Get());
    }
    mDirty = true;
}

void cFloor::ShowWaterCanvas(bool show)
{
    cICompositionTreeNode *const parent = mWaterCanvasNode->GetParent();
    if (show) {
        if (!parent)
            static_cast<cISceneManager *>(GetCachedSceneManager())
                ->AddChildNode(mRootNode.Get(), mWaterCanvasNode.Get());
    } else if (parent) {
        mRootNode->RemoveChild(mWaterCanvasNode.Get());
    }
}

void cFloor::SetWaterCanvasMaterial(const char *name)
{
    mWaterCanvasMaterial = name ? name : "";
    for (const FloorTileGroup &group : mTileGroups)
        if (group.pool) mPendingGroups.insert(group);
    mDirty = true;
}

void cFloor::SetWaterCanvasScale(float scale) { mWaterCanvasScale = scale; }

void cFloor::SetWaterCanvasOffset(float x, float y)
{
    if (mAlphaScaleIndex >= 0) {
        const auto attribute = mWaterCanvasNode->GetEventAttribute(kAlphaScaleEvent);
        if (static_cast<uint32_t>(mAlphaScaleIndex) < attribute.mCount) {
            nGZEvent::cFloatEvent value(1.0f / mWaterCanvasScale);
            mWaterCanvasNode->SetAttribute(kAlphaScaleEvent, mAlphaScaleIndex, nGZEvent::AsAttributeValue(&value));
        }
    }
    if (mAlphaOffsetIndex >= 0) {
        const auto attribute = mWaterCanvasNode->GetEventAttribute(kAlphaOffsetEvent);
        if (static_cast<uint32_t>(mAlphaOffsetIndex) < attribute.mCount) {
            nGZEvent::cVector2fEvent value(-(y / mWaterCanvasScale - 0.5f), -(x / mWaterCanvasScale - 0.5f));
            mWaterCanvasNode->SetAttribute(kAlphaOffsetEvent, mAlphaOffsetIndex, nGZEvent::AsAttributeValue(&value));
        }
    }
}

void cFloor::Update()
{
    if (mDirty) {
        if (mFloorGeometry) {
            const auto floorGeometry = Query<cIFloorGeometryNode>(mFloorGeometry);
            floorGeometry->Update();
            if (mThicknessGeometry && mLevel > 0) Query<cIFloorThicknessGeometryNode>(mThicknessGeometry)->Update();
            if (mCeilingGeometry && mLevel > 0) Query<cIFloorGeometryNode>(mCeilingGeometry)->Update();
            ApplyTileGroups();
            mPendingGroups.clear();
            mDirty = false;
            mTilesMarked = false;
        }
    } else if (mTilesMarked) {
        cRZAutoRefCount<cIFloorGeometryNode> floorGeometry, ceilingGeometry;
        if (mFloorGeometry && mFloorGeometry->QueryInterface(cIFloorGeometryNode::kIid, floorGeometry.AsPPVoid()))
            floorGeometry->ClearChanged();
        if (mCeilingGeometry && mCeilingGeometry->QueryInterface(cIFloorGeometryNode::kIid, ceilingGeometry.AsPPVoid()))
            ceilingGeometry->ClearChanged();
        mTilesMarked = false;
    }
    if (mThicknessPending) {
        const auto floorGeometry = Query<cIFloorGeometryNode>(mFloorGeometry);
        floorGeometry->SetThickness(true);
        const auto ceilingGeometry = Query<cIFloorGeometryNode>(mCeilingGeometry);
        ceilingGeometry->SetThickness(true);
        mThicknessPending = false;
    }
}

void cFloor::ApplyTileGroups()
{
    mFloorNode->RemoveLayerBits(0xffffffff);
    mCeilingNode->RemoveLayerBits(0xffffffff);
    if (mLevel == 0) {
        mFloorNode->AddLayer("Ground");
        mFloorNode->AddLayer("Floors");
    } else {
        mFloorNode->AddLayer("Floors");
        mCeilingNode->AddLayer("Ceilings");
    }
    if (mLevel < 0) mFloorNode->AddLayer("ShadowMap");

    cIShape *const canvasShape = *mWaterCanvasNode->GetShapes().mFirst;
    for (const FloorTileGroup &group : mPendingGroups) {
        cRZString subset;
        subset.Sprintf(group.stage ? kStageSubset : kFloorSubset, group.floorMaterial.ToChar(), group.floorRoom,
                       group.sectorX, group.sectorY, group.pool ? "yes" : "no", group.floorLight,
                       group.cutout ? "hasCutout" : "no");
        const ShapeMaterialHandle floorMaterial(
            FloorSurfaceMaterial(group.floorMaterial.ToChar(), group.floorLight, mLevel < 0, group.cutout));
        const char *material = "MissingMaterial0xcb65dc11";
        if (floorMaterial.mIndex != -1) material = GetCachedQueriedObject()->GetInfo(floorMaterial.mIndex).name;
        mFloorShape->BindMaterial(material, subset.ToChar());
        mFloorShape->SetSubsetWord(group.floorRoom, subset.ToChar());
        mFloorShape->ClearRenderGroupMask(0xffffffff, subset.ToChar());
        if (mLevel == 0 && !group.stage) {
            mFloorShape->AddRenderGroup("Ground", subset.ToChar());
            mFloorShape->AddRenderGroup("GroundNoCanvas", subset.ToChar());
        } else {
            mFloorShape->AddRenderGroup("Floors", subset.ToChar());
        }
        if (mLevel < 0) mFloorShape->AddRenderGroup("ShadowMap", subset.ToChar());

        if (mLevel > 0 && !group.pool) {
            cRZString edges;
            edges.Sprintf(kThicknessSubset, kThicknessMaterial, group.floorRoom, group.sectorX, group.sectorY, "no");
            mThicknessShape->BindMaterial(kThicknessMaterial, edges.ToChar());
            mThicknessShape->SetSubsetWord(group.floorRoom, edges.ToChar());
            mThicknessShape->ClearRenderGroupMask(0xffffffff, edges.ToChar());
            mThicknessShape->AddRenderGroup("Props", edges.ToChar());
        }

        if (group.pool) {
            nGZSceneGraph::cShapeLodInfo info = {};
            canvasShape->GetRenderInfo(&info);
            if (info.mPartCount == 0) canvasShape->AddPart(mFloorGeometry.Get(), 0);
            const char *const canvas = mWaterCanvasMaterial.ToChar();
            if (std::strlen(canvas) != 0) {
                canvasShape->BindMaterial(canvas, subset.ToChar());
                auto *const node = static_cast<cIGZUnknown *>(mWaterCanvasNode.Get());
                mAlphaScaleIndex = nGZSceneGraph::IndexOfNamedPair(node, kAlphaScaleEvent, canvas, "alphaScale");
                mAlphaOffsetIndex = nGZSceneGraph::IndexOfNamedPair(node, kAlphaOffsetEvent, canvas, "alphaTrans");
            } else {
                canvasShape->BindMaterial(nullptr, subset.ToChar());
            }
            SetWaterCanvasOffset(0.0f, 0.0f);
        }

        if (mLevel > 0 && !group.pool && !group.noCeiling) {
            cRZString ceiling;
            ceiling.Sprintf(kCeilingSubset, group.ceilingMaterial.ToChar(), group.ceilingRoom, group.sectorX,
                            group.sectorY);
            const ShapeMaterialHandle ceilingMaterial(
                FloorSurfaceMaterial(group.ceilingMaterial.ToChar(), group.ceilingLight, mLevel < 0, false));
            const char *name = "MissingMaterial0xcb65dc11";
            if (ceilingMaterial.mIndex != -1) name = GetCachedQueriedObject()->GetInfo(ceilingMaterial.mIndex).name;
            mCeilingShape->BindMaterial(name, ceiling.ToChar());
            mCeilingShape->SetSubsetWord(group.ceilingRoom, ceiling.ToChar());
            mCeilingShape->ClearRenderGroupMask(0xffffffff, ceiling.ToChar());
            mCeilingShape->AddRenderGroup("Ceilings", ceiling.ToChar());
        }
    }
}

void cFloor::ShowReflection(bool show)
{
    if (mUnidentified84 == 0) return;
    cICompositionTreeNode *const parent = mReflectionCamera->GetParent();
    if (show && !parent)
        AttachReflectionCamera(this);
    else if (!show && parent)
        DetachReflectionCamera(this);
}

void cFloor::MarkTilesChanged(const std::vector<FloorTileMask> *tiles)
{
    cRZAutoRefCount<cIFloorGeometryNode> floorGeometry, ceilingGeometry;
    if (mFloorGeometry && mFloorGeometry->QueryInterface(cIFloorGeometryNode::kIid, floorGeometry.AsPPVoid())) {
        mTilesMarked = true;
        floorGeometry->MarkTilesChanged(tiles);
    }
    if (mCeilingGeometry && mCeilingGeometry->QueryInterface(cIFloorGeometryNode::kIid, ceilingGeometry.AsPPVoid()))
        ceilingGeometry->MarkTilesChanged(tiles);
}

int32_t __cdecl FloorSurfaceMaterial(const char *name, int32_t lightPage, bool belowGround, bool cutout)
{
    if (!name || !*name) return -1;
    cIMaterialManager *const materials = GetCachedQueriedObject();
    cRZString variant;
    variant.Sprintf("%s_%d%s_%s", name, lightPage, belowGround ? "PoolTile" : "", cutout ? "hasCutout" : "");
    if (materials->IsLoaded(variant.ToChar())) return materials->FindOrLoad(variant.ToChar());

    const ShapeMaterialHandle base(name);
    auto *const source = static_cast<cIMaterialDefinition *>(materials->GetInfo(base.mIndex).material);
    cRZAutoRefCount<cIMaterialDefinition> definition;
    definition = source->Clone();
    definition->SetMaterialName(variant.ToChar());
    if (lightPage >= 0) {
        cRZString page;
        page.Sprintf("%d", lightPage);
        definition->SetProperty("page", page.ToChar());
    }
    if (belowGround) definition->SetProperty("floorCausticsPass", "true");
    if (cutout) definition->SetProperty("hasCutout", "true");
    return materials->AddMaterial(definition.Get(), 2);
}

const char *__cdecl FloorPatternMaterial(const char *const *name)
{
    auto *const found = static_cast<cIPatternProduct *>(TSGlobals()->GetCatalog()->FindPattern(1, *name, true));
    return found ? found->MaterialName() : nullptr;
}

cFloor * __fastcall cFloorAdapters::Construct(cFloor *self, void *)
{
    return ::new (self) cFloor;
}
void __fastcall cFloorAdapters::Destruct(cFloor *self, void *)
{
    self->cFloor::~cFloor();
}
void __fastcall cFloorAdapters::ApplyTileGroups(cFloor *self, void *)
{
    self->ApplyTileGroups();
}
bool __fastcall cFloorAdapters::Less(const FloorTileGroupLess *self, void *, const FloorTileGroup &a, const FloorTileGroup &b)
{
    return (*self)(a, b);
}

} // namespace nTSSG
