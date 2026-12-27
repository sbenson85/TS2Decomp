// nTSSG::cLotSkirt's mesh builder 0x2f7b70 (lane 261112p, row LT1a1b): the lot's own terrain geometry put into the
// skirt's indexed mesh. See sg/cLotSkirt.h.
#include "sg/cLotSkirt.h"

#include "compgeom/CompGeom.h"
#include "compgeom/Frames.h"        // InverseMatrix3, TransposeMatrix
#include "ifaces/cILotSkirt.h"
#include "misc/UtilitiesE.h"        // GetCachedQueriedObject
#include "sg/SGNodeInterfaces.h"    // cITransformNode
#include "sg/SGUtilities.h"         // FindLinkedElementPosition
#include "sg/TerrainMeshParts.h"
#include "sg/cIndexedIterator.h"    // LinkedVectors3
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cLotImposterDisplay.h" // LotEntry, ContainerOfSubtree, FirstShapeOfSubtree
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"              // ShapeMaterialHandle

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace nTSSG {
namespace {

using namespace terrainmesh;
using nGZSceneGraph::cGeometryGroupInfo;
using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::GeometrySelection;

constexpr char kTerrainText[] = "terrain"; // verified 0xdb30f4: the selection's group and the shape's subset
constexpr uint32_t kTrianglePrim = 2;
constexpr uint32_t kPositionIdentity = 0x5b830781;
constexpr uint32_t kNormalIdentity = 0x3b83078b;
constexpr uint32_t kVectorFormat = 2;
constexpr float kPlaneScale = 0.1f;        // image 0xda74f0
constexpr int32_t kQuadVertices = 4;

} // namespace

bool cLotSkirt::BuildMesh(const LotEntry *entry, nGZSceneGraph::cIIndexedMeshBuilder *mesh, const float *origin,
                          std::vector<uint32_t> *positionIndices, std::vector<uint32_t> *normalIndices,
                          int32_t *positionBase, int32_t *normalBase)
{
    if (!entry->refs[3].Get()) return false;
    cIGZUnknown *containerRaw = nullptr;
    if (!ContainerOfSubtree(entry->refs[3].Get(), &containerRaw)) {
        if (containerRaw) containerRaw->Release();
        return false;
    }
    auto *const container = static_cast<cIGeometryDataContainer *>(containerRaw);
    bool result;
    {
        // Positions go through the imposter node's placement as a 4x4; normals through its rotation's inverse transpose.
        const nGZSceneGraph::cRigidTransform placement =
            static_cast<nGZSceneGraph::cITransformNode *>(entry->refs[1].Get())->GetLocalTransform();
        nGZCompGeom::RigidTransform3 transform;
        std::memcpy(&transform, &placement, sizeof(transform));
        float full[16];
        transform.ToMatrix4(full);
        float rotation[9];
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 3; ++column) std::memcpy(&rotation[row * 3 + column], &full[row * 4 + column], 4);
        SkirtMatrix4 positionMatrix;
        std::memcpy(positionMatrix.m, full, sizeof(full));
        float inverse[9], transposed[9];
        SkirtMatrix3 normalMatrix;
        std::memcpy(normalMatrix.m, nGZCompGeom::TransposeMatrix(transposed, nGZCompGeom::InverseMatrix3(inverse, rotation)),
                    sizeof(normalMatrix.m));

        HeldSelection selection(container, GeometrySelection::kAny, kTerrainText, kTrianglePrim);
        cGeometryGroupInfo group;
        selection.s.GroupInfo(&group, 0);
        HeldRange<uint16_t> indices, positionAliases, normalAliases;
        container->GetGroupVertexIndices(&indices.r, group.mIndex);
        container->GetLinkageAliases(&positionAliases.r, group.mLinkIndex, 0);
        container->GetLinkageAliases(&normalAliases.r, group.mLinkIndex, 1);
        const uint32_t positionAt = nGZSceneGraph::FindLinkedElementPosition(container, group.mLinkIndex,
                                                                             kPositionIdentity, 0, kVectorFormat);
        const uint32_t normalAt = nGZSceneGraph::FindLinkedElementPosition(container, group.mLinkIndex, kNormalIdentity,
                                                                           0, kVectorFormat);
        HeldRange<SkirtVector3> positionRange, normalRange;
        nGZSceneGraph::LinkedVectors3(&positionRange.r, container, group.mLinkIndex, positionAt);
        nGZSceneGraph::LinkedVectors3(&normalRange.r, container, group.mLinkIndex, normalAt);
        // The original holds these in a LotGeometryBuffers (eight vectors) and clears it first: a no-op on new vectors.
        std::vector<SkirtVector3> positions, normals;
        AppendTransformedRange(*reinterpret_cast<const SkirtRangeArg *>(&positionRange.r), &positions, kPositionIdentity,
                               &positionMatrix, &normalMatrix);
        AppendTransformedRange(*reinterpret_cast<const SkirtRangeArg *>(&normalRange.r), &normals, kNormalIdentity,
                               &positionMatrix, &normalMatrix);
        std::unordered_map<int32_t, int32_t> positionOf, normalOf; // alias -> the vertex's place in the builder
        const float colour[4] = {1.0f, 1.0f, 1.0f, 1.0f};

        // The position range's length, walked on a copy.
        int32_t steps = 0;
        {
            SkirtRangeArg walk(*reinterpret_cast<const SkirtRangeArg *>(&positionRange.r));
            while (!walk.r.mCurrent->IsEqual(walk.r.mEnd)) {
                walk.r.mCurrent->Next();
                ++steps;
            }
        }

        if (steps == kQuadVertices) {
            // A flat lot's quad: no geometry; its terrain material is copied as a quad one.
            cIGZUnknown *shape = nullptr;
            if (FirstShapeOfSubtree(entry->refs[3].Get(), &shape)) {
                const char *const name =
                    static_cast<nGZSceneGraph::cIShape *>(shape)->MaterialNameOf(kTerrainText);
                // ORIGINAL-BUG: a shape with no terrain material (null) faults in strchr, and a name with no '!' gives a
                // length from a null pointer (a huge string).
                const std::string prefix(name, static_cast<size_t>(std::strchr(name, '!') - name + 1));
                const std::string lightMap = prefix + "terrainLmap";
                const std::string terrain = prefix + "terrain";
                auto *const manager = static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
                if (manager->IsLoaded(name)) {
                    nGZSceneGraph::ShapeMaterialHandle handle(name);
                    const nGZSceneGraph::MaterialInfo info = manager->GetInfo(handle.mIndex);
                    auto *const clone = static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material)->Clone();
                    if (clone) clone->AddRef();
                    // ORIGINAL-BUG: the clone is used without a null check.
                    clone->SetProperty("isQuad", "true");
                    clone->SetProperty("lmapTexture", lightMap.c_str());
                    clone->SetProperty("terrainTexture", terrain.c_str());
                    manager->AddMaterial(reinterpret_cast<cIGZUnknown *>(clone), 2u);
                    if (clone) clone->Release();
                }
            }
            if (shape) shape->Release();
            result = false;
        } else {
            // Zero-initialized (safe: BuildLotsMesh dereferences mLotTerrain before BuildMesh runs, and LotToWorldTile
            // always writes both outs for valid orientations 0..3).
            int32_t lotX = 0;
            int32_t lotZ = 0;
            const uint32_t positionCount = static_cast<uint32_t>(positions.size());
            for (uint32_t i = 0; i < positionCount; ++i) {
                const SkirtVector3 &p = positions[i];
                mesh->AddPosition(p.v);
                const float plane[2] = {(p.v[0] - origin[0]) * kPlaneScale, (p.v[1] - origin[1]) * kPlaneScale};
                mesh->AddTexCoord(plane, 0);
                As<ifaces::cILotSkirt>(static_cast<cILotSkirt *>(this))->LotToWorldTile(static_cast<int32_t>(p.v[0]), static_cast<int32_t>(p.v[1]), &lotX, &lotZ);
                Position at;
                std::memcpy(&at, p.v, sizeof(at));
                float shallow[2];
                ShallowWeights(at, shallow, lotX, lotZ);
                mesh->AddTexCoord(shallow, 1);
                std::memcpy(&at, p.v, sizeof(at));
                float deep[2];
                DeepWeights(at, deep, lotX, lotZ);
                mesh->AddTexCoord(deep, 2);
                mesh->AddColour(colour, 0);
                positionOf[positionAliases.r.mCurrent->At(static_cast<int32_t>(i))] = static_cast<int32_t>(i);
            }
            const uint32_t normalCount = static_cast<uint32_t>(normals.size());
            for (uint32_t i = 0; i < normalCount; ++i) {
                mesh->AddNormal(normals[i].v);
                normalOf[normalAliases.r.mCurrent->At(static_cast<int32_t>(i))] = static_cast<int32_t>(i);
            }
            uint32_t j = 0;
            if (group.mIndexCount != 0) {
                // ORIGINAL-BUG: whole triangles are read, so an index count that is not a multiple of 3 reads past it.
                do {
                    for (int corner = 0; corner < 3; ++corner) {
                        const uint16_t forPosition = indices.r.mCurrent->At(static_cast<int32_t>(j));
                        const int32_t position = positionOf[positionAliases.r.mCurrent->At(forPosition)] + *positionBase;
                        const uint16_t forNormal = indices.r.mCurrent->At(static_cast<int32_t>(j));
                        const int32_t normal = normalOf[normalAliases.r.mCurrent->At(forNormal)] + *normalBase;
                        positionIndices->push_back(static_cast<uint32_t>(position));
                        normalIndices->push_back(static_cast<uint32_t>(normal));
                        ++j;
                    }
                } while (j < group.mIndexCount);
            }
            *positionBase += static_cast<int32_t>(positionCount);
            *normalBase += static_cast<int32_t>(normalCount);
            result = true;
        }
    }
    if (container) container->Release();
    return result;
}

} // namespace nTSSG
