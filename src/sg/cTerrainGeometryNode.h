#pragma once
// nTSSG::cTerrainGeometryNode (lane 261207i, world-lot row WL-4a): the scene-graph geometry node that draws one kind of
// the terrain data's subsets (sg/cTerrainGeometryData.h): one draw element per subset with triangles, in one vertex and
// one index buffer, and (for the base kind) the triangle-set shape the node is picked against.
//
//   class cTerrainGeometryNode : public nGZSceneGraph::cGeometryNode
//
//   +0x000 .. +0x12b the cGeometryNode part (node vtable 0xdbe784: only slot 34 and the destructor differ)
//   +0x12c the members below, then the vtordisp and the virtual base cISGResource; size 0x16c
//
// The compiler's thunks: the persist faces' adjustors and the virtual base's vtordisp thunks (0x3b9a7c .. 0x3bad81)
// reach cGeometryNode's overriders and this class's destructor.
#include "sg/cGeometryNode.h"
#include "sg/cTerrainGeometryData.h"

#include <cstdint>
#include <unordered_map>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nGZGraphic4 {
class cIVertexFormat;
}

namespace nTSSG {

class cTerrainGeometryNode : public nGZSceneGraph::cGeometryNode {
public:
    static constexpr size_t kSize = 0x16c;

    // 0x3b97f0 (ret 0xc: kind, data, the most-derived flag): `data` counted, everything else empty.
    cTerrainGeometryNode(int32_t kind, cTerrainGeometryData *data);
    // A new node for one terrain layer (cTerrain::BuildScene's `new`; one out-of-line place to build it).
    static cTerrainGeometryNode *Create(int32_t kind, cTerrainGeometryData *data);
    // 0x3b99c0 (deleting 0x3b9a90): the shape, the format and the data released.
    ~cTerrainGeometryNode() override;

    // 34 (0x3ba340): elements remade when the subsets changed, the shape, the device buffers; listeners told and asked.
    void Rebuild() override;

    // ---- helpers ----
    void EnsureVertexFormat();                              // 0x3babf0: position, normal, texture coordinates
    void BuildElements();                                   // 0x3b9dd0
    void BuildVertices(cTerrainGeometryData::cSubset *subset); // 0x3baa40: its vertex and index lists
    void BuildShape();                                      // 0x3b9ad0
    void MakeDeviceBuffers();                               // 0x3ba520

    int32_t mKind;                                   // +0x12c
    std::unordered_map<int32_t, int32_t> mVertexMap; // +0x130: BuildVertices' grid vertex -> subset vertex
    uint32_t mVertexCount = 0;                       // +0x150: over all the elements
    uint32_t mIndexCount = 0;                        // +0x154
    cTerrainGeometryData *mData;                     // +0x158 counted
    nGZGraphic4::cIVertexFormat *mFormat = nullptr;  // +0x15c counted
    nGZCompGeom::cITriangleSetShape *mShape = nullptr; // +0x160 counted
};

} // namespace nTSSG

#pragma warning(pop)
