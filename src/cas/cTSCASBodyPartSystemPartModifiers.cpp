// nTSCASCore::cTSCASBodyPartSystem: the part modifiers, from their shapes' geometry to the meshes they move (lanes 261222v,
// 261222y).
//   0xce6ba0  cTSCASBodyPartSystem::LoadModifierOffsetsByVertexId
//   0xce5cf0  cTSCASBodyPartSystem::LoadModifierOffsetsByUv
//   0xce5bf0  cTSCASBodyPartSystem::LoadModifierOffsets
//   0xce1280  cTSCASBodyPartSystem::ApplyModifier
//   0xce1150  cTSCASBodyPartSystem::ChangeModifierWeight
//   0xce1550  cTSCASBodyPartSystem::ChangeNamedModifierWeight
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemRanges.h"
#include "cas/cTSCASBodyPartSystemVertexMaps.h"
#include "sg/cGeometryNode.h"

#include <cmath>
#include <cstdint>

namespace nTSCASCore {

namespace {

using nGZSceneGraph::cGeometryElementHeader;
using nGZSceneGraph::cGeometryGroupInfo;
using nGZSceneGraph::cGeometryVector;
using nGZSceneGraph::cIGeometryDataContainer;

PartPoint Origin(const PartMeshVertex &vertex)
{
    return {vertex.mOrigin[0], vertex.mOrigin[1], vertex.mOrigin[2]};
}

// ---- The offsets ----

// Gives `offsets` a zero for each vertex of the mesh; `visit(vertex, i)` learns which vertex the i-th is for.
template <class Visit> void ResetOffsets(PartPointVector &offsets, const PartMeshEntry &mesh, Visit visit)
{
    offsets.clear();
    for (const PartMeshGroup &group : mesh.mGroups) {
        for (const PartMeshVertex &vertex : group) {
            const auto index = static_cast<uint32_t>(offsets.size());
            offsets.push_back({0.0f, 0.0f, 0.0f});
            visit(vertex, index);
        }
    }
}

float WithoutNoise(float value)
{
    return IsNegligible(value) ? 0.0f : value;
}

// The way back from a shape's vertex to where it was before the shape was made.
PartPoint OffsetFrom(const cGeometryVector<3> &shape, const PartPoint &original)
{
    return {WithoutNoise(original.mXyz[0] - shape.v[0]), WithoutNoise(original.mXyz[1] - shape.v[1]),
            WithoutNoise(original.mXyz[2] - shape.v[2])};
}
float Length(const PartPoint &offset)
{
    const auto &[x, y, z] = offset.mXyz;
    return std::sqrt(x * x + y * y + z * z);
}

// Sets the offsets of the mesh's vertices that correspond to one the shape moved from `original` to `shape`.
template <class Vertices, class Key>
void SetOffsets(PartPointVector &offsets, const Vertices &vertices, const Key &key, const cGeometryVector<3> &shape,
                const PartPoint &original)
{
    const PartPoint offset = OffsetFrom(shape, original);
    if (Length(offset) < kTolerance) return;
    const IdVector *const indices = Find(vertices, key);
    if (indices == nullptr) return;
    for (const uint32_t index : *indices) offsets[index] = offset;
}

} // namespace

void cTSCASBodyPartSystem::LoadModifierOffsetsByVertexId(PartModifier *modifier, const PartMeshEntry *shapeMesh,
                                                         const PartMeshEntry *mesh, cIGeometryDataContainer *container,
                                                         uint32_t side)
{
    PartPointVector &offsets = modifier->mOffsets[side];
    VertexMap<uint32_t, IdVector> vertices;
    ResetOffsets(offsets, *mesh, [&](const PartMeshVertex &vertex, uint32_t index) {
        if (vertex.mVertexId != 0) vertices[vertex.mVertexId].push_back(index);
    });
    VertexMap<uint32_t, PartPoint> originals;
    for (const PartMeshGroup &group : shapeMesh->mGroups) {
        for (const PartMeshVertex &vertex : group) {
            if (vertex.mVertexId != 0) originals[vertex.mVertexId] = Origin(vertex);
        }
    }

    PartModifier::MatchCounts counts = {};
    for (uint32_t i = 0; i < container->CountGroups(); ++i) {
        cGeometryGroupInfo info;
        container->GetGroupInfo(&info, i);
        if (info.mIndexCount == 0) continue;
        const uint32_t linkage = info.mLinkIndex;
        const cGeometryElementHeader position = FindElement(container, linkage, kElementPosition, kBlockFormatPoint);
        const cGeometryElementHeader vertexId = FindElement(container, linkage, kElementVertexId, kBlockFormatWord);
        if (!FoundElement(position)) continue;
        counts.mTotalIndices += info.mIndexCount;
        if (!FoundElement(vertexId)) continue;

        ScopedRange<uint16_t> corner, positionAlias;
        ScopedRange<cGeometryVector<3>> positions;
        ScopedRange<uint32_t> vertexIds;
        container->GetGroupVertexIndices(&corner.mRange, i);
        container->GetLinkageAliases(&positionAlias.mRange, linkage, position.mSetFormat);
        container->GetElementVectors3(&positions.mRange, position.mIndex);
        container->GetElementWords(&vertexIds.mRange, vertexId.mIndex);
        for (; !corner.AtEnd(); corner.Next()) {
            const uint16_t positionIndex = positionAlias.At(corner.Get());
            const cGeometryVector<3> shape = positions.At(positionIndex);
            const uint32_t id = vertexIds.At(positionIndex);
            if (id == 0) continue;
            ++counts.mNonZeroVertexIds;
            const PartPoint *const original = Find(originals, id);
            if (original == nullptr) continue;
            ++counts.mMatchedVertexIds;
            SetOffsets(offsets, vertices, id, shape, *original);
        }
    }
    modifier->mCounts[side] = counts;
}

void cTSCASBodyPartSystem::LoadModifierOffsetsByUv(PartModifier *modifier, const PartMeshEntry *shapeMesh,
                                                   const PartMeshEntry *mesh, cIGeometryDataContainer *container, uint32_t side)
{
    UvMap<PartPoint> originals;
    UvMap<IdVector> vertices;
    PartPointVector &offsets = modifier->mOffsets[side];
    ResetOffsets(offsets, *mesh, [&](const PartMeshVertex &vertex, uint32_t index) {
        vertices[vertex.mUv[0]][vertex.mUv[1]].push_back(index);
    });
    for (const PartMeshGroup &group : shapeMesh->mGroups) {
        for (const PartMeshVertex &vertex : group) originals[vertex.mUv[0]][vertex.mUv[1]] = Origin(vertex);
    }

    for (uint32_t i = 0; i < container->CountGroups(); ++i) {
        cGeometryGroupInfo info;
        container->GetGroupInfo(&info, i);
        if (info.mIndexCount == 0) continue;
        const uint32_t linkage = info.mLinkIndex;
        const cGeometryElementHeader uvElement = FindElement(container, linkage, kElementUv, kBlockFormatUv);
        const cGeometryElementHeader position = FindElement(container, linkage, kElementPosition, kBlockFormatPoint);
        if (!FoundElement(uvElement) || !FoundElement(position)) continue;

        ScopedRange<uint16_t> corner, positionAlias, uvAlias;
        ScopedRange<cGeometryVector<3>> positions;
        ScopedRange<cGeometryVector<2>> uvs;
        container->GetGroupVertexIndices(&corner.mRange, i);
        container->GetLinkageAliases(&positionAlias.mRange, linkage, position.mSetFormat);
        container->GetLinkageAliases(&uvAlias.mRange, linkage, uvElement.mSetFormat);
        container->GetElementVectors3(&positions.mRange, position.mIndex);
        container->GetElementVectors2(&uvs.mRange, uvElement.mIndex);
        for (; !corner.AtEnd(); corner.Next()) {
            const uint16_t vertex = corner.Get();
            const cGeometryVector<3> shape = positions.At(positionAlias.At(vertex));
            const cGeometryVector<2> uv = uvs.At(uvAlias.At(vertex));
            if (const PartPoint *const original = Find(originals, uv)) SetOffsets(offsets, vertices, uv, shape, *original);
        }
    }
}

void cTSCASBodyPartSystem::LoadModifierOffsets(PartModifier *modifier, nGZSceneGraph::cIGeometryNode *level, uint32_t side)
{
    const PartMeshEntry *const shapeMesh =
        GetOrLoadPartMesh(modifier->mShapeKind, modifier->mShapeKey, modifier->mId, modifier->mPartId);
    if (shapeMesh->mGroups.empty()) return;
    const PartMeshEntry *const mesh = GetOrLoadPartMesh(modifier->mKind, modifier->mKey, modifier->mId, modifier->mPartId);
    if (mesh->mGroups.empty()) return;

    cRZAutoRefCount<cIGeometryDataContainer> container;
    level->GetContainer(container.AsOut());
    if (!container) return;
    modifier->mHasVertexIdElement[side] = HasVertexIdElement(container.Get());
    modifier->mCounts[side] = {};
    if (mAge == 0) LoadModifierOffsetsByUv(modifier, shapeMesh, mesh, container.Get(), side);
    else LoadModifierOffsetsByVertexId(modifier, shapeMesh, mesh, container.Get(), side);
}

void cTSCASBodyPartSystem::ApplyModifier(const PartModifier *modifier, float weight, uint32_t side, PartMeshEntry *mesh)
{
    const PartPointVector &offsets = modifier->mOffsets[side];
    if (mesh->mGroups.empty() || weight == 0.0f || offsets.empty()) return;

    size_t next = 0;
    for (PartMeshGroup &group : mesh->mGroups) {
        for (PartMeshVertex &vertex : group) {
            const PartPoint &offset = offsets[next++];
            for (int axis = 0; axis < 3; ++axis) {
                vertex.mPosition[axis] += offset.mXyz[axis] * weight;
                vertex.mBase[axis] = vertex.mPosition[axis];
            }
        }
    }

    if (mesh->mPartId != 0) return;
    for (BoneAdjust &bone : mesh->mBones) {
        for (const BoneAdjust &change : modifier->mBones[side]) {
            if (bone.mBoneName.mString != change.mBoneName.mString) continue;
            MoveBone(bone, change, weight);
            break;
        }
    }
}

void cTSCASBodyPartSystem::ChangeModifierWeight(PartMeshEntry *mesh, const PartModifier *modifier, float from, float to,
                                                bool positiveFirst)
{
    // Side 1's own weights are the negated ones. (NaN weights are unreachable from UI sliders and excluded by the test;
    // the original's setb/setbe at 0xce119b/0xce11b0/0xce120b/0xce1220 maps NaN to side 1, ours to side 0.)
    const auto sideOf = [&](float weight) -> uint32_t { return positiveFirst ? weight < 0.0f : weight >= 0.0f; };

    float change = to - from;
    uint32_t side = 0;
    if (modifier->mTwoSided) {
        side = sideOf(to);
        const uint32_t oldSide = sideOf(from);
        if (from != 0.0f && oldSide != side) { // the old weight is taken off on its own side first
            ApplyModifier(modifier, oldSide != 0 ? from : -from, oldSide, mesh);
            change += from;
        }
        if (side != 0) change = -change;
    }
    ApplyModifier(modifier, change, side, mesh);
}

void cTSCASBodyPartSystem::ChangeNamedModifierWeight(const BodyPartEntry *record, PartMeshEntry *mesh, float from, float to)
{
    if (from == to || mesh->mGroups.empty()) return;
    const PartModifier *const modifier =
        GetOrLoadPartModifier(record->Name(), mesh->mKind, mesh->mKey, mesh->mId, mesh->mPartId, true);
    ChangeModifierWeight(mesh, modifier, modifier->ScaledWeight(from), modifier->ScaledWeight(to), record->mKind == 2);
}

} // namespace nTSCASCore
