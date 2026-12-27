#include "ui/cTSUIThumbnailFactoryBuildScene.h"

#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "sg/SgSystemService.h"
#include "sg/cITSSGSystem.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"

using buildproduct::cIProductText;
using math::Quaternion;
using nGZCompGeom::Vec3;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cITransformNode;

namespace thumbscene {
namespace {

constexpr uint32_t kShapeRefNodeClassId = 0x65245517;
constexpr uint32_t kTransformNodeClassId = 0x65246462;
constexpr uint32_t kShapeClassId = 0xfc6eb1f7;
constexpr uint32_t kGeometryNodeClassId = 0x7ba3838c;
constexpr uint32_t kIndexedMeshBuilderClassId = 0x9bffc10d;

constexpr uint32_t kCloneSubtree = 1;

constexpr char kHalfWallMaterial[] = "wallthumbnailmat";

constexpr float kAxisX[3] = {1.0f, 0.0f, 0.0f};
constexpr float kAxisZ[3] = {0.0f, 0.0f, 1.0f};

nTSSG::cITSSGSystem *StateService() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }

} // namespace

cITSCatalog *Catalog()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? globals->GetCatalog() : nullptr;
}

bool CreateGroup(GroupRef &group) { return CreateObject(kShapeRefNodeClassId, cIShapeRefNode::kIid, group); }

bool CreateShape(ShapeRef &shape) { return CreateObject(kShapeClassId, cIShape::kIid, shape); }

bool CreateGeometry(GeometryRef &geometry, MeshBuilderRef &mesh)
{
    return CreateObject(kGeometryNodeClassId, cIGeometryNode::kIid, geometry) &&
           CreateObject(kIndexedMeshBuilderClassId, cIIndexedMeshBuilder::kIid, mesh);
}

void FindModel(const char *name, cIProductText *product, NodeRef &model)
{
    if (name == nullptr) return;
    nTSSG::cITSSGSystem *const system = StateService();
    system->FindModel(name, nullptr, nullptr, cICompositionTreeNode::kIid, model.AsPPVoid(),
                      product ? product->GetNameText() : nullptr);
}

void AddCopy(cIShapeRefNode *group, cICompositionTreeNode *model, const Vec3 &position, const Quaternion *rotation)
{
    GroupRef node;
    if (!CreateGroup(node)) return;
    group->AddChild(node.Get());
    node->SetTranslation(&position.x);
    if (rotation) node->SetRotation(&rotation->x);
    NodeRef copy;
    model->Clone(kCloneSubtree, cICompositionTreeNode::kIid, copy.AsPPVoid(), nullptr);
    node->AddChild(copy.Get());
}

void AddAt(cIShapeRefNode *group, cICompositionTreeNode *model, const Vec3 &position)
{
    cRZAutoRefCount<cITransformNode> node;
    CreateObject(kTransformNodeClassId, cITransformNode::kIid, node);
    node->SetTranslation(&position.x);
    node->AddChild(model);
    group->AddChild(node.Get());
}

Quaternion TurnAboutZ(float angle) { return Quaternion::FromAxisHalfAngle(kAxisZ, angle * 0.5f); }

Quaternion ViewRotation(float tilt, float turn)
{
    const Quaternion tilting = Quaternion::FromAxisHalfAngle(kAxisX, tilt * 0.5f);
    Quaternion rotation = TurnAboutZ(turn);
    rotation.PreMultiplyNormalised(&tilting);
    return rotation;
}

// ---- pattern squares ----

void BuildSquare(cIGeometryNode *geometry, cIIndexedMeshBuilder *mesh, const Square &square)
{
    geometry->AddPart(mesh);
    mesh->Reset(false);
    for (const Vec3 &corner : square.corners) mesh->AddPosition(&corner.x);
    for (uint32_t set = 0; set < square.texCoordSetCount; ++set)
        for (const TexCoord &coord : square.texCoordSets[set]) mesh->AddTexCoord(&coord.u, set);
    mesh->AddNormal(&square.normal.x);

    mesh->SetGroupName(kSubsetName);
    mesh->MarkUnknown();
    for (uint32_t i = 0; i < 4; ++i) mesh->AddPositionIndex(square.reversed ? 3 - i : i);
    for (uint32_t i = 0; i < 4; ++i) mesh->AddNormalIndex(0);
    for (uint32_t set = 0; set < square.texCoordSetCount; ++set)
        for (uint32_t i = 0; i < 4; ++i) mesh->AddTexCoordIndex(i, set);
    mesh->CommitGroup();
    mesh->Finish();
}

Square GroundSquare(float halfSize, const CornerTexCoords &texCoords)
{
    const float h = halfSize;
    return {{{-h, -h, 0.0f}, {h, -h, 0.0f}, {h, h, 0.0f}, {-h, h, 0.0f}}, {0.0f, 0.0f, 1.0f}, false, &texCoords, 1};
}

void AddShape(cIShapeRefNode *group, cIShape *shape, cIGeometryNode *geometry)
{
    group->AddShape(shape);
    shape->AddPart(geometry, 0);
}

void __cdecl MakeHalfWallPlate(cIShapeRefNode **wall)
{
    constexpr float kHeight = 1.025f;
    static constexpr CornerTexCoords kTexCoords = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, kHeight}, {0.0f, kHeight}};
    static constexpr Square kPlate = {{{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, kHeight}, {0.0f, 0.0f, kHeight}},
                                      {0.0f, 0.0f, 1.0f}, true, &kTexCoords, 1};

    void *made = *wall;
    const bool ok = static_cast<uint8_t>(GZCOM()->GetClassObject(kShapeRefNodeClassId, cIShapeRefNode::kIid, &made)) != 0;
    *wall = static_cast<cIShapeRefNode *>(made);
    if (!ok) return;
    const GroupRef group(*wall);
    ShapeRef shape, unusedShape; // the wall pattern's second shape is for its mask; here it is made and dropped
    if (!CreateShape(shape) || !CreateShape(unusedShape)) return;
    GeometryRef geometry;
    MeshBuilderRef mesh;
    if (!CreateGeometry(geometry, mesh)) return;
    BuildSquare(geometry.Get(), mesh.Get(), kPlate);
    AddShape(group.Get(), shape.Get(), geometry.Get());
    shape->BindMaterial(kHalfWallMaterial, kSubsetName);
}

} // namespace thumbscene
