#pragma once
// The scene graph's vertex cache optimisers (lane 261127k): a 16-bit triangle list reordered for the vertex cache through
// the graphic system's D3DX wrappers (cIGraphicSystemDX slots 32 OptimizeFaces and 33 OptimizeVertices; the service
// 0x85522803, interface 0xc55289ba, asked of the framework on each call). Their one caller is
// cOptimizedGeometryBuilder::OptimizeElement (0xa93fe0). All cdecl. RVAs are 1.18.0.187.
#include <cstdint>
#include <vector>

namespace nGZSceneGraph {

// 0xc62b10: the work of 0xc62a80 once the list is checked. The faces are reordered (D3DXOptimizeFaces' face table: new
// face i is old face table[i]) in place. With `vertexTable`, it is sized to `vertexCount` and filled by
// D3DXOptimizeVertices (new vertex i is old vertex table[i]), and the indices are renumbered by its inverse. False when
// a D3DX call fails (the faces then stay reordered if only the second did); otherwise the counts are written and true.
// `lowest` (the list's lowest index) is not used: the indices are not rebased to it.
bool __cdecl OptimizeTriangleListRange(uint32_t vertexCount, uint32_t lowest, int32_t triangles, uint16_t *indices,
                                       std::vector<int32_t> *vertexTable, int32_t *outTriangles, uint32_t *outVertices);

// 0xc62a80: false unless the list has 4 to 50000 triangles and spans at most 50000 vertices (highest index - lowest + 1);
// otherwise OptimizeTriangleListRange's answer over that span.
bool __cdecl OptimizeTriangleList(int32_t triangles, uint16_t *indices, std::vector<int32_t> *vertexTable,
                                  int32_t *outTriangles, uint32_t *outVertices);

// 0xc62a60: the triangles reordered only (OptimizeTriangleList without a vertex table; the answer dropped).
void __cdecl OptimizeTriangleOrder(int32_t triangles, uint16_t *indices);

} // namespace nGZSceneGraph
