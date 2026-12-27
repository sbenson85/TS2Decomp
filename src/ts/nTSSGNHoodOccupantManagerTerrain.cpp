// cNHoodTerrain's terrain mesh and its range copies (lane 261112m, row LT2c3d).
#include "ts/nTSSGNHoodOccupantManagerTerrain.h"

#include "gz/cIGZString.h"
#include "rz/StaticGetters.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"         // FindLinkedElementPosition, BindNamedBuilderItems
#include "sg/TerrainMeshParts.h"
#include "sg/cBoundingVolumeBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedIterator.h"    // LinkedVectors3, LinkedVectors2
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "ts/cTSLotInfo.h"

#include <unordered_map>
#include <vector>

namespace nGZSceneGraph {

// 0x2987e0 (__cdecl, ret): positions and normals.
__declspec(noinline) void __cdecl AppendVector3Range(cGeometryRange<cGeometryVector<3>> *range,
                                                     std::vector<cGeometryVector<3>> *out)
{
    AppendGeometryRange<3>(range, out);
}

// 0x298730 (__cdecl, ret): texture coordinates (also the world lot's 0x3bbf30).
__declspec(noinline) void __cdecl AppendVector2Range(cGeometryRange<cGeometryVector<2>> *range,
                                                     std::vector<cGeometryVector<2>> *out)
{
    AppendGeometryRange<2>(range, out);
}

} // namespace nGZSceneGraph

namespace nTSSG {
namespace {

using namespace terrainmesh;
using nGZSceneGraph::cGeometryGroupInfo;
using nGZSceneGraph::cGeometryVector;
using nGZSceneGraph::cIBoundingVolumeBuilder;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cRigidTransform;
using nGZSceneGraph::GeometrySelection;

constexpr uint32_t kGeometryNodeClass = 0x7ba3838c;
constexpr uint32_t kIndexedMeshBuilderClass = 0x9bffc10d;
constexpr uint32_t kBoundingVolumeBuilderClass = 0x1cfeceb8;
constexpr uint32_t kShapeClass = 0xfc6eb1f7;
constexpr uint32_t kShapeRefNodeClass = 0x65245517; // created by its shape-reference face
constexpr uint32_t kShapeRefIid = cIShapeRefNode::kIid;
constexpr char kSubsetText[] = "subset0";           // verified .rdata 0xdb30fc
constexpr char kTerrainText[] = "terrain";          // verified .rdata 0xdb30f4
constexpr uint32_t kTrianglePrim = 2;
constexpr uint32_t kPositionIdentity = 0x5b830781;
constexpr uint32_t kNormalIdentity = 0x3b83078b;
constexpr uint32_t kTexCoordIdentity = 0xbb8307ab;
constexpr uint32_t kVectorFormat = 2;
constexpr uint32_t kTexCoordFormat = 1;
constexpr uint32_t kImposterFlag = 0x15;
constexpr float kRaise = 1.5f; // image 0xdb32cc, added to the transform's third word

} // namespace

bool __stdcall BuildNHoodTerrainMesh(const cIGZString *name, LotEntry *entry, cIGZUnknown **out)
{
    if (!entry->refs[3].Get()) return false;
    cIGeometryNode *node = nullptr;
    MakeObject(kGeometryNodeClass, &node);
    if (!node) return false;
    cIIndexedMeshBuilder *mesh = nullptr;
    MakeObject(kIndexedMeshBuilderClass, &mesh);
    if (!mesh) {
        node->Release();
        return false;
    }
    node->AddPart(mesh); // by its cIGeometryBuilder face
    cIBoundingVolumeBuilder *bounds = nullptr;
    MakeObject(kBoundingVolumeBuilderClass, &bounds);
    node->AddPart(bounds); // its cIGeometryBuilder face, null when it failed
    mesh->Reset(false);
    mesh->SetGroupName(kSubsetText);
    int32_t rect[4]; // filled, never read
    static_cast<cITSLotInfo *>(entry->refs[0].Get())->GetInnerBounds(rect);

    cIGeometryDataContainer *container = nullptr;
    if (ContainerOfSubtree(entry->refs[3].Get(), reinterpret_cast<cIGZUnknown **>(&container))) {
        HeldSelection selection(container, GeometrySelection::kAny, kTerrainText, kTrianglePrim);
        cGeometryGroupInfo group;
        selection.s.GroupInfo(&group, 0);
        HeldRange<uint16_t> indices, positionAliases, normalAliases, texCoordAliases;
        container->GetGroupVertexIndices(&indices.r, group.mIndex);
        container->GetLinkageAliases(&positionAliases.r, group.mLinkIndex, 0);
        container->GetLinkageAliases(&normalAliases.r, group.mLinkIndex, 1);
        container->GetLinkageAliases(&texCoordAliases.r, group.mLinkIndex, 2);
        const uint32_t positionAt = nGZSceneGraph::FindLinkedElementPosition(container, group.mLinkIndex,
                                                                             kPositionIdentity, 0, kVectorFormat);
        const uint32_t normalAt = nGZSceneGraph::FindLinkedElementPosition(container, group.mLinkIndex, kNormalIdentity,
                                                                           0, kVectorFormat);
        const uint32_t texCoordAt = nGZSceneGraph::FindLinkedElementPosition(container, group.mLinkIndex,
                                                                             kTexCoordIdentity, 0, kTexCoordFormat);
        HeldRange<cGeometryVector<3>> positionRange, normalRange;
        HeldRange<cGeometryVector<2>> texCoordRange;
        nGZSceneGraph::LinkedVectors3(&positionRange.r, container, group.mLinkIndex, positionAt);
        nGZSceneGraph::LinkedVectors3(&normalRange.r, container, group.mLinkIndex, normalAt);
        nGZSceneGraph::LinkedVectors2(&texCoordRange.r, container, group.mLinkIndex, texCoordAt);
        std::vector<cGeometryVector<3>> positions, normals;
        std::vector<cGeometryVector<2>> texCoords;
        nGZSceneGraph::AppendVector3Range(&positionRange.r, &positions);
        nGZSceneGraph::AppendVector3Range(&normalRange.r, &normals);
        nGZSceneGraph::AppendVector2Range(&texCoordRange.r, &texCoords);
        std::unordered_map<int32_t, int32_t> positionOf, normalOf, texCoordOf; // alias -> the vertex's place in the builder
        for (uint32_t i = 0; i < positions.size(); ++i) {
            mesh->AddPosition(positions[i].v);
            positionOf[positionAliases.r.mCurrent->At(static_cast<int32_t>(i))] = static_cast<int32_t>(i);
        }
        for (uint32_t i = 0; i < texCoords.size(); ++i) {
            mesh->AddTexCoord(texCoords[i].v, 0);
            texCoordOf[texCoordAliases.r.mCurrent->At(static_cast<int32_t>(i))] = static_cast<int32_t>(i);
        }
        for (uint32_t i = 0; i < normals.size(); ++i) {
            mesh->AddNormal(normals[i].v);
            normalOf[normalAliases.r.mCurrent->At(static_cast<int32_t>(i))] = static_cast<int32_t>(i);
        }
        uint32_t j = 0;
        if (group.mIndexCount != 0) {
            do {
                mesh->MarkUnknown();
                for (int corner = 0; corner < 3; ++corner) {
                    const uint16_t forPosition = indices.r.mCurrent->At(static_cast<int32_t>(j));
                    const int32_t position = positionOf[positionAliases.r.mCurrent->At(forPosition)];
                    const uint16_t forNormal = indices.r.mCurrent->At(static_cast<int32_t>(j));
                    const int32_t normal = normalOf[normalAliases.r.mCurrent->At(forNormal)];
                    const uint16_t forTexCoord = indices.r.mCurrent->At(static_cast<int32_t>(j));
                    const int32_t texCoord = texCoordOf[texCoordAliases.r.mCurrent->At(forTexCoord)];
                    mesh->AddPositionIndex(static_cast<uint32_t>(position));
                    mesh->AddNormalIndex(static_cast<uint32_t>(normal));
                    mesh->AddTexCoordIndex(static_cast<uint32_t>(texCoord), 0);
                    ++j;
                }
                mesh->CommitGroup();
            } while (j < group.mIndexCount);
        }
    }
    mesh->Finish();
    cIShape *shape = nullptr;
    MakeObject(kShapeClass, &shape);
    // ORIGINAL-BUG: the shape is not checked; a failed create faults here.
    shape->AddPart(reinterpret_cast<cIGZUnknown *>(node), 0);
    nGZSceneGraph::BindNamedBuilderItems(name->ToChar(), reinterpret_cast<cIGZUnknown *>(node),
                                         reinterpret_cast<cIGZUnknown *>(shape));
    cIShapeRefNode *refNode = nullptr;
    MakeObject(kShapeRefNodeClass, &refNode);
    // ORIGINAL-BUG: neither the new shape-reference node nor refs[1] is checked; a failed create or an entry with no
    // imposter node faults here.
    refNode->AddShape(shape);
    cRigidTransform transform = static_cast<cICompositionTreeNode *>(entry->refs[1].Get())->GetLocalTransform();
    transform.mValues[2] = transform.mValues[2] + kRaise;
    refNode->SetTransform(&transform);
    refNode->SetFlag(kImposterFlag, true);
    const bool result = refNode->QueryInterface(kShapeRefIid, reinterpret_cast<void **>(out));
    if (refNode) refNode->Release();
    if (shape) shape->Release();
    if (container) container->Release();
    if (bounds) bounds->Release();
    if (mesh) mesh->Release();
    if (node) node->Release();
    return result;
}

} // namespace nTSSG
