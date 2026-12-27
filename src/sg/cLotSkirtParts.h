#pragma once
// The pieces cLotSkirt's mesh stages share (src/sg/cLotSkirtStages.cpp, cLotSkirtStrips.cpp): the framework's geometry
// node with its two builders, and the shape-reference node a finished shape goes into.
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/TerrainMeshParts.h"
#include "sg/cBoundingVolumeBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

#include <cstdint>

namespace nTSSG {
namespace skirtparts {

using nGZSceneGraph::cIBoundingVolumeBuilder;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cIShape;
using terrainmesh::Call;
using terrainmesh::MakeObject;

constexpr uint32_t kGeometryNodeClass = 0x7ba3838c;
constexpr uint32_t kIndexedMeshBuilderClass = 0x9bffc10d;
constexpr uint32_t kBoundingVolumeBuilderClass = 0x1cfeceb8;
constexpr uint32_t kShapeClass = 0xfc6eb1f7;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kShapeRefIid = 0xa516cd10;
constexpr char kFirstSubsetText[] = "subset0"; // verified 0xdb30fc

// The three framework objects the meshes start from: the geometry node, its indexed mesh builder and its bounding
// volume builder (both added to the node as parts; the bounds may be refused, then null is added), the builder reset.
// False (everything made released) when the node or the mesh builder is refused.
struct MeshParts {
    cIGeometryNode *node = nullptr;
    cIIndexedMeshBuilder *mesh = nullptr;
    cIBoundingVolumeBuilder *bounds = nullptr;

    bool Make()
    {
        MakeObject(kGeometryNodeClass, &node);
        if (!node) return false;
        MakeObject(kIndexedMeshBuilderClass, &mesh);
        if (!mesh) {
            node->Release();
            node = nullptr;
            return false;
        }
        node->AddPart(mesh); // by its cIGeometryBuilder face
        MakeObject(kBoundingVolumeBuilderClass, &bounds);
        node->AddPart(bounds); // its cIGeometryBuilder face, or null
        mesh->Reset(false);
        return true;
    }
    // Released bounds, mesh, node.
    void Release()
    {
        if (bounds) bounds->Release();
        if (mesh) mesh->Release();
        if (node) node->Release();
    }
};

// A new shape-reference node holding `shape`, added to the render group (left counted for the caller).
inline cIGZUnknown *AddShapeNode(nGZSceneGraph::cICompositionTreeNode *renderGroup, cIShape *shape)
{
    void *raw = nullptr;
    GZCOM()->GetClassObject(kShapeRefNodeClass, kShapeRefIid, &raw);
    auto *const node = static_cast<nGZSceneGraph::cIShapeRefNode *>(raw);
    // ORIGINAL-BUG: the node is not checked (0x2f9c0c in the tile mesh, 0x2faa76 in the road mesh, 0x2f8cb9 in the
    // boundary clip): a refused create faults here.
    node->AddShape(shape);
    renderGroup->AddChild(node);
    return node;
}

} // namespace skirtparts
} // namespace nTSSG
