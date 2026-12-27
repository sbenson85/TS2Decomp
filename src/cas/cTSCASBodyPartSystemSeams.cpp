// nTSCASCore::cTSCASBodyPartSystem: the seams. A sim's body is several meshes (face, body, ears, tail) and the objects worn on
// them; where two of them meet, their vertices share a seam vertex id. After the modifiers have moved each mesh by itself, the
// vertices of a seam are brought together again: all of them get the mean of their positions and normals.
//   0xcfa2d0  cTSCASBodyPartSystem::AverageMeshSeams
//   0xcfa6e0  cTSCASBodyPartSystem::AverageLockedObjectSeams
#include "cas/cTSCASBodyPartSystem.h"

#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

namespace nTSCASCore {

namespace {

// The meshes that make up one body share a level, a kind and a key.
using BodyKey = uint32_t;
BodyKey BodyOf(const PartMeshEntry &mesh) { return ((mesh.mPartId << 15) | (mesh.mKind & 0x7f)) << 1 | (mesh.mKey & 1); }

struct Mean {
    float mPosition[3] = {}, mNormal[3] = {};

    void Add(const float position[3], const float normal[3])
    {
        for (int i = 0; i < 3; ++i) {
            mPosition[i] += position[i];
            mNormal[i] += normal[i];
        }
    }
    void Divide(size_t count)
    {
        const float share = 1.0f / static_cast<float>(count);
        for (int i = 0; i < 3; ++i) {
            mPosition[i] *= share;
            mNormal[i] *= share;
        }
    }
};

// ---- Vertices ----

using MeshSeams = std::map<uint32_t, std::vector<PartMeshVertex *>>; // by seam vertex id

// 0xcec240
void Collect(PartMeshEntry &mesh, MeshSeams &seams)
{
    for (PartMeshGroup &group : mesh.mGroups) {
        for (PartMeshVertex &vertex : group) {
            if (vertex.mSeamVertexId != 0) seams[vertex.mSeamVertexId].push_back(&vertex);
        }
    }
}

// 0xcfa980
void Average(const MeshSeams &seams)
{
    for (const auto &[id, vertices] : seams) {
        Mean mean;
        for (const PartMeshVertex *vertex : vertices) mean.Add(vertex->mPosition, vertex->mNormal);
        mean.Divide(vertices.size());
        for (PartMeshVertex *vertex : vertices) {
            std::memcpy(vertex->mPosition, mean.mPosition, sizeof(mean.mPosition));
            std::memcpy(vertex->mNormal, mean.mNormal, sizeof(mean.mNormal));
        }
    }
}

// ---- Points of locked objects ----

struct ObjectSeamPoint {
    cTSCASLockedObject *mObject;
    LockedSeamPoint mPoint;
};
using ObjectSeams = std::map<uint32_t, std::vector<ObjectSeamPoint>>; // by seam vertex id

// 0xcec040
void Collect(const PartMeshEntry &mesh, ObjectSeams &seams)
{
    for (const auto &link : mesh.mLinks) {
        if (link.Get() == nullptr) continue;
        LockedSeamPointVector points;
        link->AppendSeamPoints(&points);
        for (const LockedSeamPoint &point : points) seams[point.mSeamVertexId].push_back({link.Get(), point});
    }
}

// 0xcfa540
void Average(const ObjectSeams &seams)
{
    for (const auto &[id, points] : seams) {
        Mean mean;
        for (const ObjectSeamPoint &at : points) mean.Add(at.mPoint.mPosition.mXyz, at.mPoint.mNormal.mXyz);
        mean.Divide(points.size());
        for (const ObjectSeamPoint &at : points) {
            LockedSeamPoint moved = at.mPoint;
            std::memcpy(moved.mPosition.mXyz, mean.mPosition, sizeof(mean.mPosition));
            std::memcpy(moved.mNormal.mXyz, mean.mNormal, sizeof(mean.mNormal));
            at.mObject->SetSeamPoint(moved);
        }
    }
}

} // namespace

void cTSCASBodyPartSystem::AverageMeshSeams(uint32_t kind, uint32_t key, bool allKinds, bool allKeys)
{
    if (kind == 7) kind = 3;
    if (mAge != 0) key = 0; // a pet's parts have no key
    std::map<BodyKey, MeshSeams> bodies;
    PartMeshPointers meshes;
    CollectMeshes(&meshes);
    for (PartMeshEntry *mesh : meshes) {
        if (allKinds || (mesh->mKind == kind && (allKeys || mesh->mKey == key))) Collect(*mesh, bodies[BodyOf(*mesh)]);
    }
    for (const auto &[body, seams] : bodies) Average(seams);
}

void cTSCASBodyPartSystem::AverageLockedObjectSeams(uint32_t kind, uint32_t key, bool allKinds, bool allKeys)
{
    if (kind == 7) kind = 3;
    if (mAge != 0) key = 0;
    std::map<BodyKey, ObjectSeams> bodies;
    PartMeshPointers meshes;
    CollectMeshes(&meshes);
    for (const PartMeshEntry *mesh : meshes) {
        if ((allKinds || mesh->mKind == kind) && (allKeys || mesh->mKey == key)) Collect(*mesh, bodies[BodyOf(*mesh)]);
    }
    for (const auto &[body, seams] : bodies) Average(seams);
}

} // namespace nTSCASCore
