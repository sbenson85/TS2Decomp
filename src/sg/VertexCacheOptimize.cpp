// The scene graph's vertex cache optimisers (lane 261127k): see VertexCacheOptimize.h.
#include "sg/VertexCacheOptimize.h"

#include "game/vtable.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGraphicSystemDX.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h" // RZFramework

#include <cstring>

namespace nGZSceneGraph {

namespace {
constexpr uint32_t kGraphicServiceId = 0x85522803, kGraphicServiceIid = 0xc55289ba;
constexpr int32_t kMaxTriangles = 50000;
constexpr uint32_t kMaxVertices = 50000;
} // namespace

bool __cdecl OptimizeTriangleListRange(uint32_t vertexCount, uint32_t /*lowest*/, int32_t triangles, uint16_t *indices,
                                       std::vector<int32_t> *vertexTable, int32_t *outTriangles, uint32_t *outVertices)
{
    RZAutoRef graphics{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kGraphicServiceId, kGraphicServiceIid, &graphics.mObject);
    // ORIGINAL-BUG: the graphic service is used without a check (it exists whenever the scene graph builds geometry).
    auto *const dx = As<ifaces::cIGraphicSystemDX>(graphics.mObject);

    std::vector<int32_t> faceTable(static_cast<size_t>(triangles));
    if (dx->OptimizeFaces(indices, triangles, vertexCount, 0, reinterpret_cast<uint32_t *>(faceTable.data())) != 0) {
        graphics.ReleaseObject();
        return false;
    }
    // The faces in their new order (new face i is old face faceTable[i]).
    std::vector<uint16_t> reordered(static_cast<size_t>(triangles) * 3);
    uint16_t *out = reordered.data();
    for (const int32_t face : faceTable) {
        out[0] = indices[face * 3];
        out[1] = indices[face * 3 + 1];
        out[2] = indices[face * 3 + 2];
        out += 3;
    }
    std::memcpy(indices, reordered.data(), static_cast<size_t>(triangles) * 6);

    if (vertexTable) {
        vertexTable->resize(vertexCount);
        if (dx->OptimizeVertices(indices, triangles, vertexCount, 0,
                                 reinterpret_cast<uint32_t *>(vertexTable->data())) != 0) {
            graphics.ReleaseObject();
            return false;
        }
        // The indices renumbered: old vertex table[i] becomes i.
        std::vector<int32_t> newIndex(vertexCount);
        for (int32_t i = 0; i < static_cast<int32_t>(vertexCount); ++i) newIndex[(*vertexTable)[i]] = i;
        // ORIGINAL-BUG: the indices are not rebased to the lowest one, so a list whose lowest index is not 0 reads past
        // the table (the one caller passes lists rebased to 0).
        for (uint16_t *p = indices; p != indices + triangles * 3; ++p) *p = static_cast<uint16_t>(newIndex.data()[*p]);
    }
    *outTriangles = triangles;
    *outVertices = vertexCount;
    graphics.ReleaseObject();
    return true;
}

bool __cdecl OptimizeTriangleList(int32_t triangles, uint16_t *indices, std::vector<int32_t> *vertexTable,
                                  int32_t *outTriangles, uint32_t *outVertices)
{
    if (triangles <= 3 || triangles > kMaxTriangles) return false;
    uint32_t lowest = 0x7fffffff;
    int32_t highest = -1;
    for (int32_t i = 0; i < triangles * 3; ++i) {
        const uint32_t index = indices[i];
        if (index < lowest) lowest = index;
        if (highest < static_cast<int32_t>(index)) highest = static_cast<int32_t>(index);
    }
    const uint32_t span = static_cast<uint32_t>(highest) - lowest + 1;
    if (static_cast<int32_t>(span) > static_cast<int32_t>(kMaxVertices)) return false;
    return OptimizeTriangleListRange(span, lowest, triangles, indices, vertexTable, outTriangles, outVertices);
}

void __cdecl OptimizeTriangleOrder(int32_t triangles, uint16_t *indices)
{
    int32_t outTriangles;
    uint32_t outVertices;
    OptimizeTriangleList(triangles, indices, nullptr, &outTriangles, &outVertices);
}

} // namespace nGZSceneGraph
