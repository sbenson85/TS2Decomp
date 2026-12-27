#pragma once
// nTSSG::cBaseSGRoof (vtable 0xdbff14, 24 slots, 0x14 bytes; lane 261116c, row LT3c2 of docs/subsystems/scenegraph.md):
// the base of the scene graph's roofs (gable, hipped, pagoda, diagonal...). A cRZUnknown holding the roof's mesh builder,
// its shape and its geometry node, made by the director.
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nGZSceneGraph {
class cIIndexedMeshBuilder;
class cIShape;
class cIGeometryNode;
}

namespace nTSWorld {
class cBaseRoofType;
class tRoofObject;
}

namespace nTSSG {

class cBaseSGRoof : public cRZUnknown {
public:
    static constexpr uint32_t kVTable = 0xdbff14;

    __declspec(noinline) cBaseSGRoof();
    ~cBaseSGRoof() override;

    // slot 6, 0x3ec5c0: a new shape (0xfc6eb1f7) and geometry node (0x7ba3838c) from the director, the old ones released
    // first; returns the director's answer for the node.
    virtual __declspec(noinline) uint32_t CreateParts();
    // slot 7, 0x3f2be0: a new indexed mesh builder (the old one released), then it, a compactor builder and a bounding
    // volume builder added to the node.
    virtual __declspec(noinline) void AddBuilders();
    // slot 8, 0x3d9cd0: the node's parts cleared.
    virtual __declspec(noinline) void ClearParts();
    // slot 9, 0x3d5440: a position per roof vertex (half-tile grid, x fastest): the grid point less (x, y), the height
    // (pitch times the vertex's height plus the eaves drop) less z.
    virtual __declspec(noinline) void AddGridPositions(nGZSceneGraph::cIIndexedMeshBuilder *mesh, float x, float y, float z);
    // slot 10, 0x3d4f40: as slot 9 for a diagonal roof type: the grid turned by the 2x2 matrix at 0x100fde0 about the
    // roof type's origin (+0x58, +0x5c), the height its pitch times sqrt 2 / 2 times the vertex's height.
    virtual __declspec(noinline) void AddDiagonalGridPositions(const nTSWorld::cBaseRoofType *roofType,
                                                       nGZSceneGraph::cIIndexedMeshBuilder *mesh, float x, float y,
                                                       float z);
    // slot 11, 0x3d5ce0: 10 x 10 texture coordinates (set 0), rows of columns, in steps of floor(102.4) / 512.
    virtual __declspec(noinline) void AddGridTexCoords(nGZSceneGraph::cIIndexedMeshBuilder *mesh);
    // slot 12, 0x3e89e0 (src/sg/cBaseSGRoof.build.cpp): the grid roof's four edge sides, one quad per grid edge whose
    // midpoint (from the roof object's lower corner, eaves included) is not covered (0x3ecf00), and for a roof of type
    // 6 an inner ring of edges after each side (also tested by 0x3edd90); indices as slot 13's.
    virtual __declspec(noinline) void AddEdgeFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t ringOffset,
                                           uint32_t normalIndex, uint32_t positionBase);
    // slot 13, 0x3e9d20 (src/sg/cBaseSGRoof.build.cpp): the diagonal roof's four edge sides, one quad per grid edge
    // whose midpoint (the grid turned by the matrix at 0x100fde0 about origin) no other roof covers (0x3ed460):
    // positions from positionBase and its copy ringOffset further on, one normal index per side (normalIndex + 0..3),
    // texture coordinate indices 0, 1, 9, 8.
    virtual __declspec(noinline) void AddDiagonalEdgeFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t ringOffset,
                                                   uint32_t normalIndex, uint32_t positionBase, const float *origin);
    virtual void AddTopFaces(nGZSceneGraph::cIIndexedMeshBuilder *mesh, uint32_t positionBase, uint32_t normalIndex) = 0;
    virtual uint8_t GridHipEdges(uint32_t, uint32_t) { return 0; }
    virtual float HeightAt(float x, float y) = 0;
    virtual const std::vector<float> *GetHeights() = 0;
    virtual const nTSWorld::tRoofObject *GetRoofObject() = 0;
    virtual void Rebuild() = 0;
    virtual nGZSceneGraph::cIShape *GetShape() { return mShape; }
    virtual __declspec(noinline) void DetachShape();
    virtual nGZSceneGraph::cIGeometryNode *GetGeometryNode() { return mGeometryNode; }
    virtual float GridHeight(uint32_t, uint32_t) { return 0.0f; }

    void AttachGableSubsets();
    // The round roofs' tail (the cone's, dome's and octagon's slot 19): the level node takes the shape, the geometry
    // node set, the top's items bound by name and the trim, edges and under materials to their subsets; with
    // diagonalStrips (the octagonal roof, type 9) the strips material to the diagonal strip subset too.
    void AttachRoundSubsets(const nTSWorld::tRoofObject &object, bool diagonalStrips);
    void InitializeRoof(nTSWorld::cBaseRoofType &type, uint32_t id, uint8_t hasEaves);

    nGZSceneGraph::cIIndexedMeshBuilder *mMeshBuilder; // +0x08 (released through its virtual base cIGeometryBuilder)
    nGZSceneGraph::cIShape *mShape;                    // +0x0c
    nGZSceneGraph::cIGeometryNode *mGeometryNode;      // +0x10
};

// A line through (x, y) along (dx, dy): the four sides of a neighbouring roof's box that 0x3edd90 (slot 12's inner-ring
// test, still the game's) builds on its stack.
struct RoofEdgeLine {
    // 0x18eb90 (thiscall, its only caller 0x3edd90): whether point (2 floats) lies on the line: the squared dot product
    // of the direction and the offset to the point against the product of their squared lengths, as floats, within 32
    // units in the last place (-32 .. 31) of each other.
    __declspec(noinline) bool IsOnLine(const float *point) const;

    float x, y, dx, dy;
};

} // namespace nTSSG
