// cTSUIThumbnailFactoryDeckFoundation: one tile of the deck, foundation or pool, built here: a floor, the four walls under
// (or, in a pool, around) it when the product has walls, water for a pool, and the product's own model.
#include "ts/cTSCatalog.h"
#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "misc/Quaternion.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/Singleton_20ddfb.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cWallManager.h"
#include "simantics/cTSBehavior.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cTSUIThumbnailFactoryObjPhoto.h"
#include "ui/cTSUIThumbnailFactoryObjPhotoInternal.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryDeckFoundation_vftable=??_7cTSUIThumbnailFactoryDeckFoundation@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryDeckFoundation_factory_vftable=??_7cTSUIThumbnailFactoryDeckFoundation@@6BcITSUIThumbnailFactory@@@")

extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryDeckFoundation_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryDeckFoundation_factory_vftable;

using math::Quaternion;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cITransformNode;
using nGZSceneGraph::ShapeMaterialHandle;
using thumbfactory::CreateObject;
using thumbfactory::StateService;

namespace {

constexpr uint32_t kShapeClassId = 0xfc6eb1f7;
constexpr uint32_t kGeometryNodeClassId = 0x7ba3838c;
constexpr uint32_t kMeshBuilderClassId = 0x9bffc10d;

constexpr char kDeckLightRig[] = "UIDeckFoundationThumbnails";
constexpr char kWallMask[] = "wallSolid_mask";
constexpr char kFloorSubset[] = "floorSubset";
constexpr char kWallSubset[] = "wallSubset";
constexpr char kWaterMaterial[] = "poolWater-1";
constexpr char kWaterSubset[] = "layer";

constexpr uint32_t kWallpaperPattern = 0; // cITSCatalog::FindPattern's types
constexpr uint32_t kFloorPattern = 1;

constexpr uint32_t kModelNameStrings = 0x85;   // the string list with an object's model names
constexpr uint32_t kGraphicIndexField = 0xcc;  // the definition's field with the one it starts with

// Heights, in tiles.
constexpr float kDeckTop = 0.5f;
constexpr float kDeckBottom = -2.5f;
constexpr float kPoolBottom = -0.25f;
constexpr float kWaterLevel = 0.26999998f;

constexpr double kHalfTilt = 0.3141592741012573; // about x: 36 degrees
constexpr float kQuarterTurn = 0.7853982f;       // a diagonal tile is turned by 45 degrees

// A deck foundation product's own slots up to its shape. ts/cITSCatalogProduct.h types the first fourteen.
class DeckProduct : public cIDeckFoundationEntry {
public:
    virtual uint32_t WallKey() = 0;              // 14: its walls, for cITSCatalog::FindWallByKey
    virtual const char *FloorPatternName() = 0;  // 15
    virtual void UnidentifiedDeckSlot16() = 0;
    virtual uint32_t ModelObjectId() = 0;        // 17: the object whose model goes with the tile; 0: none
    virtual void UnidentifiedDeckSlot18() = 0;
    virtual void UnidentifiedDeckSlot19() = 0;
    // UNKNOWN: slot 20 (0x262980, the word at product -0x30): only tested here, and only when ModelFlags has bit 0 or 1:
    // 0 then means there is no model.
    virtual uint32_t UnidentifiedDeckSlot20() = 0;
    virtual uint32_t ModelFlags() = 0;           // 21: 0: no model (TENTATIVE)
    virtual uint32_t TileShape() = 0;            // 22: cTSUIThumbnailFactoryDeckFoundation::Shape
};

// A wall product with its wall part face, the fourth virtual base.
class WallProduct : public cIWallPatternDefault,
                    public virtual cIProductMaterial,
                    public virtual cIProductIdentity<uint32_t>,
                    public virtual cIWallPartEntry {};

bool IsEmpty(const char *text) { return text == nullptr || *text == '\0'; }

// The material a pattern is drawn with, or null when the catalogue has none.
const char *FindPatternMaterial(cITSCatalog *catalog, uint32_t type, const char *patternName)
{
    if (IsEmpty(patternName)) return nullptr;
    auto *const pattern = static_cast<cIPatternProduct *>(catalog->FindPattern(type, patternName, true));
    if (pattern == nullptr) return nullptr;
    const char *const material = pattern->MaterialName();
    return IsEmpty(material) ? nullptr : material;
}

using Corner = float[3];

// The tile as a mesh: its floor and, when it has them, its walls. The deck is seen from outside; a pool from inside, so its
// walls run the other way round.
void BuildTile(cIIndexedMeshBuilder *mesh, bool pool, bool diagonal, bool hasWalls)
{
    mesh->Reset(false);
    const float low = pool ? kPoolBottom : kDeckBottom;
    constexpr float kTile[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}}; // counter-clockwise seen from above

    // The walls at x = 0, y = 0, x = 1 and y = 1: positions 4 * side to 4 * side + 3, starting at a lower corner.
    for (uint32_t side = 0; side < 4; ++side) {
        const float *const from = kTile[(side + 3) % 4];
        const float *const to = kTile[side];
        const Corner corners[4] = {
            {from[0], from[1], low}, {to[0], to[1], low}, {to[0], to[1], kDeckTop}, {from[0], from[1], kDeckTop}};
        for (uint32_t i = 0; i < 4; ++i) mesh->AddPosition(corners[pool ? (4 - i) % 4 : i]);
    }
    // The floor, positions 16 to 19.
    for (const float *const corner : kTile) {
        const Corner position = {corner[0], corner[1], pool ? low : kDeckTop};
        mesh->AddPosition(position);
    }

    // Texture coordinates 0 to 3 are the walls' and 4 to 7 the floor's, in three sets: the pattern, the wall's mask and
    // the wall's light map.
    constexpr float kEdge = 0.999f;
    constexpr float kInset = 0.001f;
    constexpr float kDeckWall[4][2] = {{0, 1}, {2, 1}, {2, 0}, {0, 0}};
    constexpr float kPoolWall[4][2] = {{0, 1}, {0, 0}, {2, 0}, {2, 1}};
    constexpr float kWallMaskCoords[4][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    constexpr float kWallLight[4][2] = {{kEdge, 1}, {1, 1}, {1, kEdge}, {kEdge, kEdge}};
    constexpr float kPoolFloor[4][2] = {{0, 0.3f}, {0.3f, 0.3f}, {0.3f, 0.75f}, {0, 0.75f}};
    constexpr float kSquareFloor[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};
    constexpr float kDiagonalFloor[4][2] = {{-0.5f, 0.5f}, {0.5f, -0.5f}, {1.5f, 0.5f}, {0.5f, 1.5f}};
    constexpr float kFloorMask[4][2] = {{kInset, 0}, {0, 0}, {0, kInset}, {kInset, kInset}};
    for (const float *const uv : pool ? kPoolWall : kDeckWall) mesh->AddTexCoord(uv, 0);
    for (const float *const uv : kWallMaskCoords) mesh->AddTexCoord(uv, 1);
    for (const float *const uv : kWallLight) mesh->AddTexCoord(uv, 2);
    for (const float *const uv : pool ? kPoolFloor : diagonal ? kDiagonalFloor : kSquareFloor) mesh->AddTexCoord(uv, 0);
    for (const float *const uv : kFloorMask) mesh->AddTexCoord(uv, 1);

    // Each side's normal, then the floor's.
    constexpr float kAxes[2][3] = {{1, 0, 0}, {0, 1, 0}};
    for (uint32_t side = 0; side < 4; ++side) {
        const float *const axis = kAxes[side % 2];
        const float reverse[3] = {-axis[0], -axis[1], -axis[2]};
        const bool facesBack = (side < 2) != pool;
        mesh->AddNormal(facesBack ? reverse : axis);
    }
    constexpr float kUp[3] = {0, 0, 1};
    mesh->AddNormal(kUp);

    mesh->SetGroupName(kFloorSubset);
    mesh->MarkUnknown();
    for (uint32_t i = 4; i < 8; ++i) {
        mesh->AddPositionIndex(i + 12);
        mesh->AddNormalIndex(4);
        mesh->AddTexCoordIndex(i, 0);
        mesh->AddTexCoordIndex(i, 1);
        if (pool) mesh->AddTexCoordIndex(i, 2);
    }
    mesh->CommitGroup();
    if (hasWalls) {
        mesh->SetGroupName(kWallSubset);
        for (uint32_t side = 0; side < 4; ++side) {
            mesh->MarkUnknown();
            for (uint32_t i = 0; i < 4; ++i) {
                mesh->AddPositionIndex(i + side * 4);
                mesh->AddNormalIndex(side);
                mesh->AddTexCoordIndex(i, 0);
                mesh->AddTexCoordIndex(i, 1);
                mesh->AddTexCoordIndex(i, 2);
            }
            mesh->CommitGroup();
        }
    }
    mesh->Finish();
}

// The water of a pool: its surface, and the side of it one sees through the cut at y = 0.
void AddWater(cIShapeRefNode *tile)
{
    constexpr float kLow[2] = {0.0f, 0.0f};
    constexpr float kHigh[2] = {1.0f, 1.0f};

    const float surfaceCenter[3] = {0.5f, 0.5f, kWaterLevel};
    const float surfaceSize[2] = {1.0f, 1.0f};
    cRZAutoRefCount<cIGeometryNode> surface;
    nGZSceneGraph::MakeQuadMesh(surface.AsOut(), surfaceCenter, surfaceSize, kLow, kHigh);
    cRZAutoRefCount<cIShape> surfaceShape;
    CreateObject(kShapeClassId, cIShape::kIid, surfaceShape);
    tile->AddShape(surfaceShape.Get());
    surfaceShape->AddPart(surface.Get(), 0);
    surfaceShape->BindMaterial(kWaterMaterial, kWaterSubset);

    const float sideCenter[3] = {0.5f, 0.0f, static_cast<float>(static_cast<double>(kPoolBottom + kWaterLevel) * 0.5)};
    const float sideSize[2] = {1.0f, kWaterLevel - kPoolBottom};
    cRZAutoRefCount<cIGeometryNode> side;
    nGZSceneGraph::MakeQuadMeshXZ(side.AsOut(), sideCenter, sideSize, kLow, kHigh);
    cRZAutoRefCount<cIShape> sideShape;
    CreateObject(kShapeClassId, cIShape::kIid, sideShape);
    tile->AddShape(sideShape.Get());
    sideShape->AddPart(side.Get(), 0);
    sideShape->BindMaterial(kWaterMaterial, kWaterSubset);
}

} // namespace

const void *cTSUIThumbnailFactoryDeckFoundation::OwnVTable() { return &ts2_cTSUIThumbnailFactoryDeckFoundation_vftable; }
const void *cTSUIThumbnailFactoryDeckFoundation::OwnFactoryVTable()
{
    return &ts2_cTSUIThumbnailFactoryDeckFoundation_factory_vftable;
}

cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryDeckFoundation::Create()
{
    return new cTSUIThumbnailFactoryDeckFoundation;
}

cTSUIThumbnailFactoryDeckFoundation::cTSUIThumbnailFactoryDeckFoundation() {}

cTSUIThumbnailFactoryDeckFoundation::~cTSUIThumbnailFactoryDeckFoundation() noexcept {}

__declspec(noinline) bool __cdecl cTSUIThumbnailFactoryDeckFoundation::GetDeckInfo(uint32_t productId,
                                                                                    cRZString *wallMaterial,
                                                                                    cRZString *floorMaterial,
                                                                                    cRZString *modelName, uint32_t *shape,
                                                                                    uint32_t *kind, bool *hasWalls)
{
    cITSGlobals *const globals = TSGlobals();
    if (globals == nullptr) return false;
    cITSCatalog *const catalog = globals->GetCatalog();
    if (catalog == nullptr) return false;
    auto *const deck = static_cast<DeckProduct *>(catalog->FindDeckFoundation(productId));
    if (deck == nullptr) return false;
    auto *const wall = static_cast<WallProduct *>(catalog->FindWallByKey(deck->WallKey()));
    if (wall == nullptr) return false;

    *hasWalls = wall->UsesRoleGraphs() != 0;
    if (*hasWalls) {
        const char *const material = FindPatternMaterial(catalog, kWallpaperPattern, wall->DefaultPatternName());
        if (material == nullptr) return false;
        wallMaterial->FromChar(material);
    }
    const char *const material = FindPatternMaterial(catalog, kFloorPattern, deck->FloorPatternName());
    if (material == nullptr) return false;
    floorMaterial->FromChar(material);
    *shape = deck->TileShape();
    *kind = deck->DeckKind();

    const uint32_t objectId = deck->ModelObjectId();
    if (objectId == 0) return true;
    const uint32_t flags = deck->ModelFlags();
    if (flags == 0 || ((flags & 3) != 0 && deck->UnidentifiedDeckSlot20() == 0)) return true;
    auto *const folder = As<cITSObjectFolder>(globals->GetObjectDefTable());
    if (folder == nullptr) return false;
    auto *object = static_cast<cITSObjectSelector *>(folder->FindObject(objectId));
    if (object == nullptr) return false;
    // An object of several tiles has its model names with the leading tile.
    if (auto *const lead = static_cast<cITSObjectSelector *>(folder->FindLeadContained(object))) object = lead;
    cITSBehavior *const behavior = object->GetBehavior();
    if (behavior == nullptr) return false;
    ifaces::cITSObjectDefinition *const definition = object->GetDefinition();
    if (definition == nullptr) return false;
    return behavior->CheckFramework(kModelNameStrings, static_cast<uint32_t>(definition->GetField(kGraphicIndexField)),
                                    modelName);
}

bool cTSUIThumbnailFactoryDeckFoundation::AddSubject(uint32_t instance, uint32_t)
{
    cRZString wallMaterial;
    cRZString floorMaterial;
    cRZString modelName;
    uint32_t tileShape;
    uint32_t kind;
    bool hasWalls;
    if (!GetDeckInfo(instance, &wallMaterial, &floorMaterial, &modelName, &tileShape, &kind, &hasWalls)) return false;
    const bool diagonal = tileShape == kDiagonal;
    const bool pool = kind == kPool;
    if (StateService() == nullptr) return false;
    auto *const walls = static_cast<nTSSG::cIWallManager *>(StateService()->GetWallManager());
    if (walls == nullptr) return false;
    LoadLightRig(kDeckLightRig);

    // The walls are cut out of their pattern by the solid wall's mask; a foundation's are drawn as they are. The handle
    // keeps the material made for that until the picture's shapes hold it.
    ShapeMaterialHandle maskedWall;
    if (hasWalls && kind != kFoundation) {
        maskedWall.Assign(ShapeMaterialHandle(
            static_cast<int32_t>(walls->BuildWallMaterial(wallMaterial.ToChar(), kWallMask, false, -1, false, false))));
        const char *const name = GetCachedQueriedObject()->GetInfo(maskedWall.mIndex).name;
        if (IsEmpty(name)) return false;
        wallMaterial.FromChar(name);
    }

    cRZAutoRefCount<cIShapeRefNode> tile;
    CreateObject(thumbfactory::kShapeRefNodeClassId, cIShapeRefNode::kIid, tile);
    cRZAutoRefCount<cIShape> shape;
    CreateObject(kShapeClassId, cIShape::kIid, shape);
    cRZAutoRefCount<cIGeometryNode> geometry;
    CreateObject(kGeometryNodeClassId, cIGeometryNode::kIid, geometry);
    cRZAutoRefCount<cIIndexedMeshBuilder> mesh;
    CreateObject(kMeshBuilderClassId, cIIndexedMeshBuilder::kIid, mesh);

    if (modelName.Strlen() != 0) {
        cRZAutoRefCount<cICompositionTreeNode> model;
        StateService()->FindModel(modelName.ToChar(), nullptr, nullptr, cICompositionTreeNode::kIid, model.AsPPVoid(),
                                  nullptr);
        if (model) {
            cRZAutoRefCount<cITransformNode> place;
            CreateObject(thumbfactory::kTransformNodeClassId, cITransformNode::kIid, place);
            const float middle[3] = {0.5f, 0.5f, -0.35f};
            place->SetTranslation(middle);
            place->AddChild(model.Get());
            tile->AddChild(place.Get());
        }
    }

    geometry->AddPart(mesh.Get());
    BuildTile(mesh.Get(), pool, diagonal, hasWalls);
    tile->AddShape(shape.Get());
    shape->AddPart(geometry.Get(), 0);
    shape->BindMaterial(pool ? wallMaterial.ToChar() : floorMaterial.ToChar(), kFloorSubset);
    if (hasWalls) shape->BindMaterial(wallMaterial.ToChar(), kWallSubset);
    if (pool) AddWater(tile.Get());

    SetModel(tile.Get(), nullptr);
    const float xAxis[3] = {1.0f, 0.0f, 0.0f};
    const float zAxis[3] = {0.0f, 0.0f, 1.0f};
    const Quaternion tilt = Quaternion::FromAxisHalfAngle(xAxis, kHalfTilt);
    const float turn = diagonal ? kQuarterTurn : 0.0f;
    Quaternion rotation = Quaternion::FromAxisHalfAngle(zAxis, static_cast<double>(turn * 0.5f));
    rotation.PreMultiplyNormalised(&tilt);
    SetModelRotation(&rotation.x);
    FrameModelFrom(1.0f);
    return true;
}
