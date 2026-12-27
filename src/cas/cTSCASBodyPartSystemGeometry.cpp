// nTSCASCore::cTSCASBodyPartSystem: slot 31, which writes a part entry's vertices back into the part's
// geometry mesh. The face's `this` is the subobject at +0x1c; see cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemRanges.h"

#include "sg/cGeometryNode.h"
#include "sg/cShape.h"

#include <cstring>

namespace nTSCASCore {

namespace {

using nGZSceneGraph::cGeometryElementHeader;
using nGZSceneGraph::cGeometryGroupInfo;
using nGZSceneGraph::cGeometryVector;
using nGZSceneGraph::cIGeometryDataContainer;
using nGZSceneGraph::cIGeometryNode;

// One counted reference, released at the end of its scope.
template <typename T> struct HeldRef {
    T *mObject = nullptr;
    HeldRef() = default;
    HeldRef(const HeldRef &) = delete;
    ~HeldRef()
    {
        if (mObject != nullptr) mObject->Release();
    }
};

} // namespace

void BodyPartSystemIface::RefreshGeometry(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId)
{
    nGZSceneGraph::cIShape *const part = ShapeOf(kind, key, id);
    if (part == nullptr) return;
    const PartMeshEntry *const entry = System()->GetOrLoadPartMesh(kind, key, id, partId);
    if (entry->mGroups.empty()) return;
    cIGeometryNode *const geometry = static_cast<cIGeometryNode *>(part->PartObjectAtLod2(partId));
    if (geometry == nullptr) return;
    HeldRef<cIGeometryDataContainer> mesh;
    geometry->GetContainer(&mesh.mObject);
    if (mesh.mObject == nullptr) return;
    if (static_cast<uint32_t>(entry->mGroups.size()) != mesh.mObject->CountGroups()) return;
    for (uint32_t i = 0; i < mesh.mObject->CountGroups(); ++i) {
        cGeometryGroupInfo info;
        mesh.mObject->GetGroupInfo(&info, i);
        if (info.mIndexCount == 0) continue;
        const cGeometryElementHeader position = FindElement(mesh.mObject, info.mLinkIndex, kElementPosition, kBlockFormatPoint);
        const cGeometryElementHeader normal = FindElement(mesh.mObject, info.mLinkIndex, kElementNormal, kBlockFormatPoint);
        if (!FoundElement(position) || !FoundElement(normal)) continue;

        IndexList positionIndices, normalIndices;
        ScopedRange<uint16_t> indexIt;
        mesh.mObject->GetElementIndices(&indexIt.mRange, position.mIndex);
        ReadIndices(indexIt, positionIndices);
        {
            ScopedRange<uint16_t> next;
            mesh.mObject->GetElementIndices(&next.mRange, normal.mIndex);
            indexIt.Assign(next);
        }
        ReadIndices(indexIt, normalIndices);

        PartPointVector positions, normals;
        ScopedRange<cGeometryVector<3>> pointIt;
        mesh.mObject->GetElementVectors3(&pointIt.mRange, position.mIndex);
        ReadPoints(pointIt, positions);
        {
            ScopedRange<cGeometryVector<3>> next;
            mesh.mObject->GetElementVectors3(&next.mRange, normal.mIndex);
            pointIt.Assign(next);
        }
        ReadPoints(pointIt, normals);

        // The group's vertices, mapped through the two elements' alias maps (slot 42) to the slots they fill.
        // Bounds-checked against positions/normals (the original omits these checks).
        ScopedRange<uint16_t> vertexIt;
        mesh.mObject->GetGroupVertexIndices(&vertexIt.mRange, i);
        const PartMeshGroup &group = entry->mGroups[i];
        ScopedRange<uint16_t> positionMap, normalMap;
        mesh.mObject->GetLinkageAliases(&positionMap.mRange, info.mLinkIndex, position.mSetFormat);
        mesh.mObject->GetLinkageAliases(&normalMap.mRange, info.mLinkIndex, normal.mSetFormat);
        for (uint32_t j = 0; !vertexIt.AtEnd(); vertexIt.Next(), ++j) {
            const uint16_t vertex = vertexIt.Get();
            const uint16_t at = positionMap.At(vertex);
            const uint16_t normalAt = normalMap.At(vertex);
            if (j < group.size()) {
                const PartMeshVertex &v = group[j];
                if (at < positions.size()) std::memcpy(positions[at].mXyz, v.mPosition, sizeof(v.mPosition));
                if (normalAt < normals.size()) std::memcpy(normals[normalAt].mXyz, v.mNormal, sizeof(v.mNormal));
            }
        }
        Upload(mesh.mObject, position.mIndex, positions, positionIndices);
        Upload(mesh.mObject, normal.mIndex, normals, normalIndices);
    }
    geometry->SetContainer(mesh.mObject);
}

} // namespace nTSCASCore
