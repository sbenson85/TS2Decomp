// The diagonal roofs' mesh builders and slot 19 bodies (lane 261117b, row LT3j2 of docs/subsystems/scenegraph.md;
// src/sg/cDiagonalGableRoof.h). Built for speed (/O2), as the originals; the floats in the image's SSE operand order
// (world/RoofMath.h).
#include "sg/cDiagonalGableRoof.h"
#include "sg/cGableRoof.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIShape.h"
#include "ifaces/cIShapeRefNode.h"
#include "ifaces/cIIndexedMeshBuilder.h"
#include "ifaces/cRoofManager.h"
#include "ifaces/cTSSGSystem.h"
#include "sg/RoofGlobals.h"
#include "sg/cShape.h"
#include "misc/ClassesRound3.h"
#include "sg/SgSystemService.h"
#include "world/RoofMath.h"
#include "world/cBaseDiagonalRoof.h"
#include "world/cBaseRoofType.h"

#include <cstddef>
#include <cstdint>
#include "ifaces/tRoofObject.h"

namespace nTSSG {

namespace {

using nGZSceneGraph::cIIndexedMeshBuilder;
using nTSWorld::tRoofObject;
using nTSWorld::roof::SubS;

ifaces::cIIndexedMeshBuilder *Builder(cIIndexedMeshBuilder *mesh) { return As<ifaces::cIIndexedMeshBuilder>(mesh); }

constexpr float kTopOffset = 0.42f;            // 0xdb1dc4
constexpr float kUnderOffset = 0.5075f;        // 0xdc1f30
constexpr float kEdgeOffset = 0.669999957f;    // 0xdc1f34: 0x3f2b851e, an ulp under 0.67f
constexpr float kCorner = 0.57735026f;         // 0x3f13cd3a: 1 / sqrt(3)
constexpr float kSide = 0.70710677f;           // 0x3f3504f3: 1 / sqrt(2)

const tRoofObject &InlineRoof(const DiagonalRoofGeometry *diagonal)
{
    return diagonal->type;
}

float BaseElevation(const DiagonalRoofGeometry *diagonal)
{
    return diagonal->type.mBaseElevation;
}

// The diamond's origin corner (cBaseDiagonalRoof::mCorner[1], this + 0x6c).
const float *Origin(const DiagonalRoofGeometry *diagonal)
{
    return diagonal->type.mCorner[1];
}

// One normal into the mesh from the one local the original rewrites for each.
void AddNormal(cIIndexedMeshBuilder *mesh, float *n, float x, float y, float z)
{
    n[0] = x;
    n[1] = y;
    n[2] = z;
    Builder(mesh)->AddNormal(n);
}

// Slot 19's tail for the snow classes: AttachGableSubsets with the one snow subset.
void AttachSnowSubset(DiagonalRoofGeometry *diagonal)
{
    const tRoofObject *object = static_cast<const tRoofObject *>(diagonal->scene.GetRoofObject());
    void *manager = As<ifaces::cTSSGSystem>(GetCachedStateService())->GetRoofManager();
    void *node = As<ifaces::cRoofManager>(manager)->GetLevelNode(object->mLevel);
    if (node) As<cIGZUnknown>(node)->AddRef();
    // ORIGINAL-BUG: 0x3ee7bf hands the shape over without testing the node it has just tested for its AddRef.
    As<ifaces::cIShapeRefNode>(node)->HookAddShape(As<ifaces::cIShape>(diagonal->scene.mShape));
    // The shape: its state copied out, its flag cleared when the copy's part count is set, the geometry node set, the
    // snow subset bound.
    auto shape = [diagonal] { return As<ifaces::cIShape>(diagonal->scene.mShape); }; // read again for each call
    nGZSceneGraph::cShapeLodInfo state;
    const auto *info = static_cast<const nGZSceneGraph::cShapeLodInfo *>(shape()->GetRenderInfo(&state));
    if (info->mPartCount) shape()->RemovePart(0);
    shape()->AddPart(diagonal->scene.mGeometryNode, 0);
    shape()->BindMaterial(roofdata::kRoofSnowMaterial, roofdata::kFirstSubset);
    if (node) As<cIGZUnknown>(node)->Release();
}

// The three position rings every class mesh starts with (the base read before the reset by the caller).
void AddPositionRings(DiagonalRoofGeometry *diagonal, cIIndexedMeshBuilder *mesh, float base)
{
    diagonal->scene.AddDiagonalGridPositions(&diagonal->type, mesh, 0.0f, 0.0f, SubS(kTopOffset, base));
    diagonal->scene.AddDiagonalGridPositions(&diagonal->type, mesh, 0.0f, 0.0f, SubS(kUnderOffset, base));
    diagonal->scene.AddDiagonalGridPositions(&diagonal->type, mesh, 0.0f, 0.0f, SubS(kEdgeOffset, base));
}

// The four sides' normals, the last of every class's.
void AddSideNormals(cIIndexedMeshBuilder *mesh, float *n)
{
    AddNormal(mesh, n, -kSide, -kSide, 0.0f);
    AddNormal(mesh, n, kSide, -kSide, 0.0f);
    AddNormal(mesh, n, kSide, kSide, 0.0f);
    AddNormal(mesh, n, -kSide, kSide, 0.0f);
}

// The edge positions (slot 11), the top's group and faces (slot 14 from position 0, normal 0), then the under side's
// group and faces (from position 2 * count, normal underNormal); returns count, the inline roof object's x * y.
uint32_t AddTopAndUnder(DiagonalRoofGeometry *diagonal, cIIndexedMeshBuilder *mesh, uint32_t underNormal)
{
    diagonal->scene.AddGridTexCoords(mesh);
    Builder(mesh)->SetGroupName(roofdata::kFirstSubset);
    diagonal->scene.AddTopFaces(mesh, 0u, 0u);
    const tRoofObject &roof = InlineRoof(diagonal);
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->YVertexCount());
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->XVertexCount());
    const uint32_t count = xs * ys;
    Builder(mesh)->SetGroupName(roofdata::kLowerSubset);
    diagonal->scene.AddTopFaces(mesh, 2 * count, underNormal);
    return count;
}

// The two edge rings through the square grid's slot 12 (the half gable and half hipped classes), then Finish.
void AddSquareEdgeRings(DiagonalRoofGeometry *diagonal, cIIndexedMeshBuilder *mesh, uint32_t count, uint32_t normal)
{
    Builder(mesh)->SetGroupName(roofdata::kRoofUpperStripSubset);
    diagonal->scene.AddEdgeFaces(mesh, count, normal, 0u);
    Builder(mesh)->SetGroupName(roofdata::kRoofStripSubset);
    diagonal->scene.AddEdgeFaces(mesh, count, normal, count);
    Builder(mesh)->Finish();
}

// The hipped classes' upper slopes' four normals (the half hipped's too).
void AddUpperSlopeNormals(cIIndexedMeshBuilder *mesh, float *n)
{
    constexpr float c = kCorner;
    AddNormal(mesh, n, c, -c, c);
    AddNormal(mesh, n, -c, c, c);
    AddNormal(mesh, n, -c, -c, c);
    AddNormal(mesh, n, c, c, c);
}

} // namespace

void DiagonalRoofGeometry::BuildMesh(cIIndexedMeshBuilder *mesh)
{
    // The base elevation and the along-y byte are read before the mesh is reset.
    const float base = BaseElevation(this);
    const bool alongY = InlineRoof(this).mRidgeAlongX != 0;
    Builder(mesh)->Reset(false);
    scene.AddDiagonalGridPositions(&type, mesh, 0.0f, 0.0f, SubS(kTopOffset, base));
    scene.AddDiagonalGridPositions(&type, mesh, 0.0f, 0.0f, SubS(kUnderOffset, base));
    scene.AddDiagonalGridPositions(&type, mesh, 0.0f, 0.0f, SubS(kEdgeOffset, base));

    // The slopes' normals (the top's two halves, then the under side's), then the four sides'.
    constexpr float c = kCorner, s = kSide;
    float n[3];
    if (alongY) {
        AddNormal(mesh, n, c, -c, c);
        AddNormal(mesh, n, -c, c, c);
        AddNormal(mesh, n, -c, -c, c);
        AddNormal(mesh, n, c, c, c);
    } else {
        AddNormal(mesh, n, -c, -c, c);
        AddNormal(mesh, n, c, c, c);
        AddNormal(mesh, n, c, -c, c);
        AddNormal(mesh, n, -c, c, c);
    }
    AddNormal(mesh, n, -s, -s, 0.0f);
    AddNormal(mesh, n, s, -s, 0.0f);
    AddNormal(mesh, n, s, s, 0.0f);
    AddNormal(mesh, n, -s, s, 0.0f);
    scene.AddGridTexCoords(mesh);

    Builder(mesh)->SetGroupName(roofdata::kFirstSubset);
    scene.AddTopFaces(mesh, 0u, 0u);
    const tRoofObject &roof = InlineRoof(this);
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->YVertexCount());
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->XVertexCount());
    const uint32_t count = xs * ys;
    Builder(mesh)->SetGroupName(roofdata::kLowerSubset);
    scene.AddTopFaces(mesh, 2 * count, 2u);
    Builder(mesh)->SetGroupName(roofdata::kRoofUpperStripSubset);
    scene.AddDiagonalEdgeFaces(mesh, count, 4u, 0u, Origin(this));
    Builder(mesh)->SetGroupName(roofdata::kRoofStripSubset);
    scene.AddDiagonalEdgeFaces(mesh, count, 4u, count, Origin(this));
    Builder(mesh)->Finish();
}

void DiagonalRoofGeometry::BuildSnowMesh(cIIndexedMeshBuilder *mesh)
{
    Builder(mesh)->Reset(false);
    // The base elevation is read after the reset; receiver (slots 10, 14): nTSSG::cBaseSGRoof (the class's vtable).
    scene.AddDiagonalGridPositions(&type, mesh, 0.0f, 0.0f, SubS(kTopOffset, BaseElevation(this)));
    Builder(mesh)->SetGroupName(roofdata::kFirstSubset);
    scene.AddTopFaces(mesh, 0u, 0u);
    Builder(mesh)->Finish();
}

uint8_t DiagonalRoofGeometry::HalfHipEdges(uint32_t i, uint32_t j)
{
    const tRoofObject &roof = InlineRoof(this);
    const uint8_t risesY = roof.mNoEavesY; // read first, as the original
    const uint8_t risesX = roof.mNoEavesX;
    const uint32_t ys = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->YVertexCount());
    const uint32_t xs = static_cast<uint32_t>(As<ifaces::tRoofObject>(&roof)->XVertexCount());
    return nTSWorld::RoofHalfHipEdges(i, j, xs, ys, risesX, risesY);
}

void DiagonalRoofGeometry::BuildHalfGableMesh(cIIndexedMeshBuilder *mesh)
{
    // The rise-y byte, the base elevation, the rise-x and along-y bytes are read before the mesh is reset.
    const tRoofObject &object = InlineRoof(this);
    const bool risesY = object.mNoEavesY != 0;
    const float base = BaseElevation(this);
    const bool risesX = object.mNoEavesX != 0;
    const bool alongY = object.mRidgeAlongX != 0;
    Builder(mesh)->Reset(false);
    AddPositionRings(this, mesh, base);

    // The one slope's normal and its under side's, by the along-y byte and the matching rise byte.
    constexpr float c = kCorner;
    float n[3];
    if (alongY) {
        if (risesY) {
            AddNormal(mesh, n, c, -c, c);
            AddNormal(mesh, n, -c, c, -c);
        } else {
            AddNormal(mesh, n, -c, c, c);
            AddNormal(mesh, n, c, -c, -c);
        }
    } else if (risesX) {
        AddNormal(mesh, n, -c, -c, c);
        AddNormal(mesh, n, c, c, -c);
    } else {
        AddNormal(mesh, n, c, c, c);
        AddNormal(mesh, n, -c, -c, -c);
    }
    AddSideNormals(mesh, n);
    const uint32_t count = AddTopAndUnder(this, mesh, 1u);
    AddSquareEdgeRings(this, mesh, count, 2u);
}

void DiagonalRoofGeometry::BuildHalfHippedMesh(cIIndexedMeshBuilder *mesh)
{
    const float base = BaseElevation(this); // read before the reset
    Builder(mesh)->Reset(false);
    AddPositionRings(this, mesh, base);
    constexpr float c = kCorner, s = kSide;
    float n[3];
    AddUpperSlopeNormals(mesh, n);
    AddNormal(mesh, n, -c, c, -s);
    AddNormal(mesh, n, c, -c, -s);
    AddNormal(mesh, n, c, c, -s);
    AddNormal(mesh, n, -c, -c, -s);
    AddSideNormals(mesh, n);
    const uint32_t count = AddTopAndUnder(this, mesh, 4u);
    AddSquareEdgeRings(this, mesh, count, 8u);
}

void DiagonalRoofGeometry::BuildHippedMesh(cIIndexedMeshBuilder *mesh)
{
    const float base = BaseElevation(this); // read before the reset
    Builder(mesh)->Reset(false);
    AddPositionRings(this, mesh, base);
    constexpr float c = kCorner;
    float n[3];
    AddUpperSlopeNormals(mesh, n);
    AddNormal(mesh, n, -c, c, -c);
    AddNormal(mesh, n, c, -c, -c);
    AddNormal(mesh, n, c, c, -c);
    AddNormal(mesh, n, -c, -c, -c);
    AddSideNormals(mesh, n);
    const uint32_t count = AddTopAndUnder(this, mesh, 4u);
    Builder(mesh)->SetGroupName(roofdata::kRoofUpperStripSubset);
    scene.AddDiagonalEdgeFaces(mesh, count, 8u, 0u, Origin(this));
    Builder(mesh)->SetGroupName(roofdata::kRoofStripSubset);
    scene.AddDiagonalEdgeFaces(mesh, count, 8u, count, Origin(this));
    Builder(mesh)->Finish();
}

// The non-snow slot 19 bodies: slots 8 and 7, the class's mesh builder, the four subsets.
void DiagonalRoofGeometry::RebuildHalfGable()
{
    scene.ClearParts();
    scene.AddBuilders();
    BuildHalfGableMesh(scene.mMeshBuilder); // 0x3ea7c0, called directly
    scene.AttachGableSubsets();
}

void DiagonalRoofGeometry::RebuildHipped()
{
    scene.ClearParts();
    scene.AddBuilders();
    BuildHippedMesh(scene.mMeshBuilder); // 0x3eadb0, called directly
    scene.AttachGableSubsets();
}

void DiagonalRoofGeometry::RebuildHalfHipped()
{
    scene.ClearParts();
    scene.AddBuilders();
    BuildHalfHippedMesh(scene.mMeshBuilder); // 0x3eaa90, called directly
    scene.AttachGableSubsets();
}

void DiagonalRoofGeometry::RebuildGableSnow()
{
    scene.ClearParts();
    scene.AddBuilders();
    BuildSnowMesh(scene.mMeshBuilder); // 0x3ea750, called directly
    AttachSnowSubset(this);
}

} // namespace nTSSG
