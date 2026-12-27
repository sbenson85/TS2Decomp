// nTSCASCore::cTSCASBodyPartSystem: the archetypes, named shapes of a part that faces are morphed towards, made from the skin
// catalog's entries the first time (lane 261224s).
//   0xcec500  cTSCASBodyPartSystem::GetOrLoadArchetype
//   0xce34b0  cTSCASBodyPartSystem::LoadArchetypeShape
//   0xce3580  LoadPointsByUv
//   0xce3f40  LoadPointsByVertexId
#include "cas/AgeBits.h"
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemMesh.h" // PartIdentity
#include "cas/cTSCASBodyPartSystemRanges.h"
#include "cas/cTSCASBodyPartSystemResources.h"
#include "cas/cTSCASBodyPartSystemVertexMaps.h"
#include "cas/cTSPartArchetypeEntry.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cGeometryNode.h"
#include "sg/cShape.h"

#include <cstdint>
#include <cstring>

namespace nTSCASCore {

using namespace parts;

namespace {

using nGZSceneGraph::cGeometryElementHeader;
using nGZSceneGraph::cGeometryGroupInfo;
using nGZSceneGraph::cGeometryVector;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIShape;

PartPoint PointOf(const float (&xyz)[3])
{
    return {xyz[0], xyz[1], xyz[2]};
}
PartPoint PointOf(const cGeometryVector<3> &xyz)
{
    return PointOf(xyz.v);
}

// Gives `points` the mesh's own positions and normals; `visit(vertex, i)` learns where the vertex's two start.
template <class Visit> void ResetPoints(PartPointVector &points, const PartMeshEntry &mesh, Visit visit)
{
    points.clear();
    for (const PartMeshGroup &group : mesh.mGroups) {
        for (const PartMeshVertex &vertex : group) {
            const auto index = static_cast<uint32_t>(points.size());
            points.push_back(PointOf(vertex.mPosition));
            points.push_back(PointOf(vertex.mNormal));
            visit(vertex, index);
        }
    }
}

void SetPoints(PartPointVector &points, const IdVector &indices, const cGeometryVector<3> &position, const cGeometryVector<3> &normal)
{
    for (const uint32_t index : indices) {
        points[index] = PointOf(position);
        points[index + 1] = PointOf(normal);
    }
}

} // namespace

void LoadPointsByUv(Archetype *archetype, const PartMeshEntry &mesh, cIGeometryDataContainer *container)
{
    PartPointVector &points = archetype->mPoints;
    UvMap<IdVector> vertices;
    ResetPoints(points, mesh, [&](const PartMeshVertex &vertex, uint32_t index) {
        vertices[vertex.mUv[0]][vertex.mUv[1]].push_back(index);
    });

    for (uint32_t i = 0; i < container->CountGroups(); ++i) {
        cGeometryGroupInfo info;
        container->GetGroupInfo(&info, i);
        if (info.mIndexCount == 0) continue;
        const uint32_t linkage = info.mLinkIndex;
        const cGeometryElementHeader uvElement = FindElement(container, linkage, kElementUv, kBlockFormatUv);
        const cGeometryElementHeader position = FindElement(container, linkage, kElementPosition, kBlockFormatPoint);
        const cGeometryElementHeader normal = FindElement(container, linkage, kElementNormal, kBlockFormatPoint);
        if (!FoundElement(uvElement) || !FoundElement(position) || !FoundElement(normal)) continue;

        ScopedRange<uint16_t> corner, positionAlias, normalAlias, uvAlias;
        ScopedRange<cGeometryVector<3>> positions, normals;
        ScopedRange<cGeometryVector<2>> uvs;
        container->GetGroupVertexIndices(&corner.mRange, i);
        container->GetLinkageAliases(&positionAlias.mRange, linkage, position.mSetFormat);
        container->GetLinkageAliases(&normalAlias.mRange, linkage, normal.mSetFormat);
        container->GetLinkageAliases(&uvAlias.mRange, linkage, uvElement.mSetFormat);
        container->GetElementVectors3(&positions.mRange, position.mIndex);
        container->GetElementVectors3(&normals.mRange, normal.mIndex);
        container->GetElementVectors2(&uvs.mRange, uvElement.mIndex);
        for (; !corner.AtEnd(); corner.Next()) {
            const uint16_t vertex = corner.Get();
            const cGeometryVector<3> shapePosition = positions.At(positionAlias.At(vertex));
            const cGeometryVector<3> shapeNormal = normals.At(normalAlias.At(vertex));
            const IdVector *const indices = Find(vertices, uvs.At(uvAlias.At(vertex)));
            if (indices != nullptr) SetPoints(points, *indices, shapePosition, shapeNormal);
        }
    }
}

void LoadPointsByVertexId(Archetype *archetype, const PartMeshEntry &mesh, cIGeometryDataContainer *container)
{
    PartPointVector &points = archetype->mPoints;
    VertexMap<uint32_t, IdVector> vertices;
    ResetPoints(points, mesh, [&](const PartMeshVertex &vertex, uint32_t index) {
        if (vertex.mVertexId != 0) vertices[vertex.mVertexId].push_back(index);
    });

    uint32_t totalIndices = 0, nonZeroVertexIds = 0, matchedVertexIds = 0;
    for (uint32_t i = 0; i < container->CountGroups(); ++i) {
        cGeometryGroupInfo info;
        container->GetGroupInfo(&info, i);
        if (info.mIndexCount == 0) continue;
        const uint32_t linkage = info.mLinkIndex;
        const cGeometryElementHeader position = FindElement(container, linkage, kElementPosition, kBlockFormatPoint);
        const cGeometryElementHeader normal = FindElement(container, linkage, kElementNormal, kBlockFormatPoint);
        const cGeometryElementHeader vertexId = FindElement(container, linkage, kElementVertexId, kBlockFormatWord);
        if (!FoundElement(position)) continue;
        totalIndices += info.mIndexCount;
        if (!FoundElement(vertexId) || !FoundElement(normal)) continue;

        ScopedRange<uint16_t> corner, positionAlias, normalAlias;
        ScopedRange<cGeometryVector<3>> positions, normals;
        ScopedRange<uint32_t> vertexIds;
        container->GetGroupVertexIndices(&corner.mRange, i);
        container->GetLinkageAliases(&positionAlias.mRange, linkage, position.mSetFormat);
        container->GetLinkageAliases(&normalAlias.mRange, linkage, normal.mSetFormat);
        container->GetElementVectors3(&positions.mRange, position.mIndex);
        container->GetElementVectors3(&normals.mRange, normal.mIndex);
        container->GetElementWords(&vertexIds.mRange, vertexId.mIndex);
        for (; !corner.AtEnd(); corner.Next()) {
            const uint16_t vertex = corner.Get();
            const uint16_t positionIndex = positionAlias.At(vertex);
            const cGeometryVector<3> shapePosition = positions.At(positionIndex);
            const cGeometryVector<3> shapeNormal = normals.At(normalAlias.At(vertex));
            const uint32_t id = vertexIds.At(positionIndex); // a vertex id goes with the position
            if (id == 0) continue;
            ++nonZeroVertexIds;
            const IdVector *const indices = Find(vertices, id);
            if (indices == nullptr) continue;
            ++matchedVertexIds;
            SetPoints(points, *indices, shapePosition, shapeNormal);
        }
    }
    archetype->mTotalIndices = totalIndices;
    archetype->mNonZeroVertexIds = nonZeroVertexIds;
    archetype->mMatchedVertexIds = matchedVertexIds;
}

void cTSCASBodyPartSystem::LoadArchetypeShape(Archetype *archetype, cIGeometryNode *level)
{
    if (level == nullptr) return;
    const PartMeshEntry *const mesh = GetOrLoadPartMesh(archetype->mKind, archetype->mKey, archetype->mId, archetype->mPartId);
    if (mesh->mGroups.empty()) return;
    cRZAutoRefCount<cIGeometryDataContainer> container;
    level->GetContainer(container.AsOut());
    if (!container) return;
    archetype->mHasVertexIdElement = HasVertexIdElement(container.Get());
    archetype->mTotalIndices = archetype->mNonZeroVertexIds = archetype->mMatchedVertexIds = 0;
    if (mAge == 0) LoadPointsByUv(archetype, *mesh, container.Get());
    else LoadPointsByVertexId(archetype, *mesh, container.Get());
}

Archetype *cTSCASBodyPartSystem::GetOrLoadArchetype(const char *name, uint32_t kind, uint32_t key, uint32_t id, uint32_t partId,
                                                    bool load, bool imported)
{
    const PartIdentity part(kind, key, id);
    const auto tableKey = static_cast<uint32_t>(part.TableKey());
    const SurfaceName text(name, std::strlen(name));
    const bool named = *name != '\0';
    ArchetypeTable &archetypes = mArchetypes[mAge];
    if (named) {
        if (const auto parts = archetypes.find(text); parts != archetypes.end()) {
            if (const auto levels = parts->second.find(tableKey); levels != parts->second.end()) {
                if (const auto known = levels->second.find(partId); known != levels->second.end()) return &known->second;
            }
        }
    }

    Archetype &archetype = archetypes[text][tableKey][partId];
    archetype.mName.mString = text.mText.mString;
    archetype.mKind = part.mKind;
    archetype.mKey = part.mKey;
    archetype.mId = id;
    archetype.mPartId = partId;
    archetype.mImported = imported;
    archetype.mHasVertexIdElement = 0;
    archetype.mTotalIndices = archetype.mNonZeroVertexIds = archetype.mMatchedVertexIds = 0;
    archetype.mPoints.clear();
    archetype.mBones.clear();
    if (!load || !named) return &archetype;

    // An archetype's name is the text of the family its catalog entry is in.
    mSkinBaseFilter->Reset();
    mSkinBaseFilter->SetParts(PartIdCategoryMask(id) & mCategoryMask);
    mSkinBaseFilter->SetSpecies(AgeIndexBit(mAge));
    mSkinBaseFilter->SetAges(PartKindBit(part.mKind));
    mSkinBaseFilter->SetGenders(PartSubKindCode(part.mKey));
    mSkinBaseFilter->SetFamily(GuidOf(name));
    SkinPtrVector found;
    SkinCatalog()->FindType8Matching(&found, static_cast<cITSSkinBaseFilter *>(mSkinBaseFilter), false, -1);
    if (found.empty()) {
        const PartMeshEntry *const mesh = GetOrLoadPartMesh(part.mKind, part.mKey, id, partId);
        for (const PartMeshGroup &group : mesh->mGroups) {
            for (const PartMeshVertex &vertex : group) {
                archetype.mPoints.push_back(PointOf(vertex.mOrigin));
                archetype.mPoints.push_back(PointOf(vertex.mLoadedNormal));
            }
        }
        archetype.mBones = mesh->mBaseBones;
        return &archetype;
    }

    // Only the first entry counts.
    auto *const entry = static_cast<cITSPartArchetypeEntry *>(found.front());
    cITSPersistSystem *const persist = PersistSystem();
    const cRZAutoRefCount<cIShape> shape = LoadResource<cIShape>(persist, *entry->GetShapeKey());
    if (!shape) return &archetype;
    shape->LoadNamedParts();
    auto *const level = static_cast<cIGeometryNode *>(shape->PartObjectAtLod2(partId));
    if (level == nullptr) return &archetype;
    LoadArchetypeShape(&archetype, level);

    // Only level 0 has bones.
    if (partId != 0 || archetype.mPoints.empty() || mSurfaceSets[id].empty()) return &archetype;
    if (const cGZPersistResourceKey skeleton = *entry->GetSkelKey(); !IsZero(skeleton)) {
        const auto resource = LoadResource<cICompositionTreeNode>(persist, skeleton);
        if (resource) CollectBoneAdjusts(id, resource.Get(), &archetype.mBones);
    }
    return &archetype;
}

} // namespace nTSCASCore
