// nTSCASCore::cTSCASBodyPartSystem: the normals of a part's mesh and the leaves of the region masks (lanes 261221ap, 261222r).
//   0xce7430  cTSCASBodyPartSystem::RecomputeNormals
//   0xb5fc80  PartKindBit
//   0xb5fd20  PartSubKindCode
//   0xb5fd30  PartIdCategoryMask
//   0xcec420  HasVertexIdElement
//   0xcf2fd0  cTSCASBodyPartSystem::GetOrCreateRegionMaskMap
//   0xce89b0  FillRegionMaskWeightsByUv
//   0xce8d90  FillRegionMaskWeightsByVertexId
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemRanges.h"

#include <cmath>
#include <cstdint>
#include <map>

namespace nTSCASCore {

namespace {

using nGZSceneGraph::cGeometryElementHeader;
using nGZSceneGraph::cGeometryGroupInfo;
using nGZSceneGraph::cGeometryVector;
using nGZSceneGraph::cIGeometryDataContainer;

constexpr float kMinWeight = 0.0001f;
constexpr double kUvTolerance = 0.0001;

float AlphaWeight(uint32_t maskWord)
{
    // Original converts the high byte to double, then float, then divides by 255.0f.
    return static_cast<float>(static_cast<double>(maskWord >> 24)) / 255.0f;
}

int32_t MakeRegionTableKey(uint32_t kind, uint32_t key, uint32_t id)
{
    if (kind == 7) kind = 3;
    const uint32_t effectiveKey = (id == 0) ? key : 0;
    return static_cast<int32_t>((((id & 0xffu) << 7) | (kind & 0x7fu)) * 2u | (effectiveKey & 1u));
}

using VertexIdIndexMap =
    std::map<uint32_t, IdVector, std::less<uint32_t>, CasAlloc<std::pair<const uint32_t, IdVector>>>;
static_assert(sizeof(std::_Tree_node<VertexIdIndexMap::value_type, void *>) == 0x20, "VertexIdIndexMap node size");

// ---- The normals ----

struct Vector3 {
    float x, y, z;
};
float LengthSquared(const Vector3 &v)
{
    return v.x * v.x + v.y * v.y + v.z * v.z;
}
// `v`, whose squared length is known, at unit length.
Vector3 Normalized(const Vector3 &v, float lengthSquared)
{
    const float scale = 1.0f / std::sqrt(lengthSquared);
    return {v.x * scale, v.y * scale, v.z * scale};
}
void SetNormal(float (&normal)[3], const Vector3 &v)
{
    normal[0] = v.x;
    normal[1] = v.y;
    normal[2] = v.z;
}

constexpr uint8_t kNoMainAxis = 0xff;

uint8_t MainAxis(const Vector3 &normal)
{
    const float x = std::fabs(normal.x), y = std::fabs(normal.y), z = std::fabs(normal.z);
    if (x > y && x > z) return 0;
    return y > z ? 1 : 2;
}

// Sets the face's plane from its corners and returns its normal (zero for a face without area).
Vector3 ComputePlane(PartMeshFace &face, const PartMeshVertex &a, const PartMeshVertex &b, const PartMeshVertex &c)
{
    const Vector3 ab = {b.mPosition[0] - a.mPosition[0], b.mPosition[1] - a.mPosition[1], b.mPosition[2] - a.mPosition[2]};
    const Vector3 cb = {b.mPosition[0] - c.mPosition[0], b.mPosition[1] - c.mPosition[1], b.mPosition[2] - c.mPosition[2]};
    const Vector3 cross = {ab.z * cb.y - cb.z * ab.y, ab.x * cb.z - cb.x * ab.z, cb.x * ab.y - ab.x * cb.y};
    const float lengthSquared = LengthSquared(cross);
    Vector3 normal = {0.0f, 0.0f, 0.0f};
    face.mMainAxis = kNoMainAxis;
    face.mPlaneDistance = 0.0f;
    if (lengthSquared != 0.0f) {
        normal = Normalized(cross, lengthSquared);
        face.mMainAxis = MainAxis(normal);
        face.mPlaneDistance = normal.x * a.mPosition[0] + normal.y * a.mPosition[1] + normal.z * a.mPosition[2];
    }
    SetNormal(face.mNormal, normal);
    return normal;
}

// The vertices of a group that get one normal between them: those of one vertex id, as its negative, or without an id those
// loaded with the same normal.
using SharedNormalMap = std::map<int32_t, std::vector<PartMeshVertex *, CasAlloc<PartMeshVertex *>>, std::less<int32_t>,
                                 CasAlloc<std::pair<const int32_t, std::vector<PartMeshVertex *, CasAlloc<PartMeshVertex *>>>>>;
static_assert(sizeof(std::_Tree_node<SharedNormalMap::value_type, void *>) == 0x20, "SharedNormalMap node size");

int32_t SharedNormalKey(const PartMeshVertex &vertex)
{
    return vertex.mVertexId != 0 ? static_cast<int32_t>(0u - vertex.mVertexId) : vertex.mNormalIndex;
}

// Gives the vertices the direction of the sum of their normals, but for those that keep the loaded one (which counts in the
// sum). Normals that cancel out are left alone.
void ShareNormal(const std::vector<PartMeshVertex *, CasAlloc<PartMeshVertex *>> &vertices)
{
    if (vertices.size() <= 1) return;
    Vector3 sum = {0.0f, 0.0f, 0.0f};
    for (const PartMeshVertex *vertex : vertices) {
        sum.x += vertex->mNormal[0];
        sum.y += vertex->mNormal[1];
        sum.z += vertex->mNormal[2];
    }
    const float lengthSquared = LengthSquared(sum);
    if (lengthSquared <= 0.0f) return;
    const Vector3 normal = Normalized(sum, lengthSquared);
    for (PartMeshVertex *vertex : vertices) {
        if (vertex->mNormalComputed != 0) SetNormal(vertex->mNormal, normal);
    }
}

} // namespace

uint32_t __cdecl PartKindBit(uint32_t kind)
{
    switch (kind) {
    case 0: return 0x01;
    case 1: return 0x02;
    case 2: return 0x04;
    case 4: return 0x10;
    case 5: return 0x20;
    case 7: return 0x40;
    default: return 0x08;
    }
}

uint32_t __cdecl PartSubKindCode(uint32_t value)
{
    return value != 1 ? 2u : 1u;
}

uint32_t __cdecl PartIdCategoryMask(uint32_t id)
{
    switch (id) {
    case 0:
    case 2: return 0x0002;
    case 1: return 0x0008;
    case 3: return 0x0280;
    case 4: return 0x3d40;
    default: return 0x0000;
    }
}

bool __cdecl HasVertexIdElement(cIGeometryDataContainer *container)
{
    if (container == nullptr) return false;
    if (container->CountLinkages() == 0) return false;
    for (uint32_t i = 0; i < container->CountLinkages(); ++i) {
        if (FoundElement(FindElement(container, i, kElementVertexId, kBlockFormatWord))) return true;
    }
    return false;
}

RegionMaskMap *cTSCASBodyPartSystem::GetOrCreateRegionMaskMap(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId)
{
    const int32_t outerKey = MakeRegionTableKey(kind, key, id);
    return &(*mRegionMasks)[outerKey][partId];
}

void cTSCASBodyPartSystem::RecomputeNormals(PartMeshEntry *mesh)
{
    if (mesh->mGroups.empty()) return;
    // Where the mask has a weight, the vertex keeps the normal it has. A mask has a weight per corner of each face, in order.
    const auto &kept = GetRegionMask(mesh->mKind, mesh->mKey, mesh->mId, mesh->mPartId, "normals")->mWeights;
    size_t corner = 0;
    SharedNormalMap shared;
    for (size_t g = 0; g < mesh->mFaceGroups.size(); ++g) {
        PartMeshGroup &vertices = mesh->mGroups[g];
        shared.clear();
        for (PartMeshFace &face : mesh->mFaceGroups[g]) {
            PartMeshVertex *const corners[3] = {&vertices[face.mCorners[0]], &vertices[face.mCorners[1]],
                                                &vertices[face.mCorners[2]]};
            const Vector3 normal = ComputePlane(face, *corners[0], *corners[1], *corners[2]);
            for (PartMeshVertex *vertex : corners) {
                const bool keep = corner < kept.size() && kept[corner] > 0.0f;
                if (!keep) SetNormal(vertex->mNormal, normal);
                vertex->mNormalComputed = !keep;
                ++corner;
            }
            for (PartMeshVertex *vertex : corners) shared[SharedNormalKey(*vertex)].push_back(vertex);
        }
        for (const auto &[key, sharing] : shared) ShareNormal(sharing);
    }
}

bool __stdcall FillRegionMaskWeightsByUv(RegionMaskEntry *entry, const PartMeshEntry *meshEntry,
                                         cIGeometryDataContainer *container)
{
    if (container == nullptr) return false;
    for (uint32_t groupIndex = 0; groupIndex < container->CountGroups(); ++groupIndex) {
        cGeometryGroupInfo info;
        container->GetGroupInfo(&info, groupIndex);
        if (info.mIndexCount == 0) continue;
        const cGeometryElementHeader uvHeader = FindElement(container, info.mLinkIndex, kElementUv, kBlockFormatUv);
        const cGeometryElementHeader maskHeader = FindElement(container, info.mLinkIndex, kElementMask, kBlockFormatWord);
        if (!FoundElement(uvHeader) || !FoundElement(maskHeader)) continue;

        ScopedRange<uint16_t> vertexIt;
        container->GetGroupVertexIndices(&vertexIt.mRange, groupIndex);
        ScopedRange<uint16_t> uvAliasIt;
        container->GetLinkageAliases(&uvAliasIt.mRange, info.mLinkIndex, uvHeader.mSetFormat);
        ScopedRange<uint16_t> maskAliasIt;
        container->GetLinkageAliases(&maskAliasIt.mRange, info.mLinkIndex, maskHeader.mSetFormat);
        ScopedRange<cGeometryVector<2>> uvDataIt;
        container->GetElementVectors2(&uvDataIt.mRange, uvHeader.mIndex);
        ScopedRange<uint32_t> maskDataIt;
        container->GetElementWords(&maskDataIt.mRange, maskHeader.mIndex);

        while (!vertexIt.AtEnd()) {
            const uint16_t vertexRef = vertexIt.Get();
            const uint16_t uvIndex = uvAliasIt.At(vertexRef);
            const uint16_t maskIndex = maskAliasIt.At(vertexRef);
            const cGeometryVector<2> uv = uvDataIt.At(uvIndex);
            const uint32_t maskWord = maskDataIt.At(maskIndex);
            const float weight = AlphaWeight(maskWord);
            if (weight >= kMinWeight) {
                uint32_t flatIndex = 0;
                for (const PartMeshGroup &group : meshEntry->mGroups) {
                    for (const PartMeshVertex &vertex : group) {
                        const double du = static_cast<double>(std::fabs(vertex.mUv[0] - uv.v[0]));
                        const double dv = static_cast<double>(std::fabs(vertex.mUv[1] - uv.v[1]));
                        if (du < kUvTolerance && dv < kUvTolerance) {
                            entry->mWeights[flatIndex] = weight;
                        }
                        ++flatIndex;
                    }
                }
            }
            vertexIt.Next();
        }
    }
    return true;
}

bool __stdcall FillRegionMaskWeightsByVertexId(RegionMaskEntry *entry, const PartMeshEntry *meshEntry,
                                               cIGeometryDataContainer *container)
{
    if (container == nullptr) return false;

    VertexIdIndexMap idToFlatIndices;
    uint32_t flatIndex = 0;
    for (const PartMeshGroup &group : meshEntry->mGroups) {
        for (const PartMeshVertex &vertex : group) {
            if (vertex.mVertexId != 0) {
                idToFlatIndices[vertex.mVertexId].push_back(flatIndex);
            }
            ++flatIndex;
        }
    }

    uint32_t totalIndices = 0;
    uint32_t nonZeroVertexIds = 0;
    uint32_t matchedVertexIds = 0;
    for (uint32_t groupIndex = 0; groupIndex < container->CountGroups(); ++groupIndex) {
        cGeometryGroupInfo info;
        container->GetGroupInfo(&info, groupIndex);
        if (info.mIndexCount == 0) continue;
        const cGeometryElementHeader posHeader =
            FindElement(container, info.mLinkIndex, kElementPosition, kBlockFormatPoint);
        const cGeometryElementHeader maskHeader =
            FindElement(container, info.mLinkIndex, kElementMask, kBlockFormatWord);
        const cGeometryElementHeader vidHeader =
            FindElement(container, info.mLinkIndex, kElementVertexId, kBlockFormatWord);
        if (!FoundElement(posHeader)) continue;
        totalIndices += info.mIndexCount;
        if (!FoundElement(vidHeader) || !FoundElement(maskHeader)) continue;

        ScopedRange<uint16_t> vertexIt;
        container->GetGroupVertexIndices(&vertexIt.mRange, groupIndex);
        ScopedRange<uint16_t> posAliasIt;
        container->GetLinkageAliases(&posAliasIt.mRange, info.mLinkIndex, posHeader.mSetFormat);
        ScopedRange<uint32_t> vidDataIt;
        container->GetElementWords(&vidDataIt.mRange, vidHeader.mIndex);
        ScopedRange<uint16_t> maskAliasIt;
        container->GetLinkageAliases(&maskAliasIt.mRange, info.mLinkIndex, maskHeader.mSetFormat);
        ScopedRange<uint32_t> maskDataIt;
        container->GetElementWords(&maskDataIt.mRange, maskHeader.mIndex);

        while (!vertexIt.AtEnd()) {
            const uint16_t vertexRef = vertexIt.Get();
            const uint16_t posIndex = posAliasIt.At(vertexRef);
            const uint16_t maskIndex = maskAliasIt.At(vertexRef);
            const uint32_t vertexId = vidDataIt.At(posIndex);
            if (vertexId != 0) {
                ++nonZeroVertexIds;
                const auto found = idToFlatIndices.find(vertexId);
                if (found != idToFlatIndices.end()) ++matchedVertexIds;
                const uint32_t maskWord = maskDataIt.At(maskIndex);
                const float weight = AlphaWeight(maskWord);
                if (weight >= kMinWeight && found != idToFlatIndices.end()) {
                    for (const uint32_t idx : found->second) {
                        entry->mWeights[idx] = weight;
                    }
                }
            }
            vertexIt.Next();
        }
    }
    entry->mTotalIndices = totalIndices;
    entry->mNonZeroVertexIds = nonZeroVertexIds;
    entry->mMatchedVertexIds = matchedVertexIds;
    return true;
}

} // namespace nTSCASCore
