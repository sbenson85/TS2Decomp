#pragma once
// nTSSG::cPoolWaterGeometryNode (lane 261127x, scenegraph pool water; docs/subsystems/scenegraph/pool-water.md): the
// geometry node of the pool's rippling surface. It holds the pool water's current height field (cHeightField,
// src/sg/cTSCommonPoolWater.h) and, every draw, copies its static vertex buffer into the context's dynamic one with each
// vertex's height and normal taken from the field. Two meshes use it: the grid (one vertex per field sample) and the
// lattice (the grid plus a vertex at the centre of each cell). Standalone shape:
//
//   class cPoolWaterGeometryNode final : public nGZSceneGraph::cGeometryNode
//
//   +0x000 .. +0x12b the cGeometryNode part (sg/cGeometryNode.h; node vtable 0xeb7ee8, faces +8 0xeb7fb8, +0x14 0xeb7fd8,
//   +0x40 0xeb8010)
//   +0x12c the height field (counted), +0x130 the kind (1 the grid, 2 the lattice)
//   +0x134 the vtordisp, +0x138 the virtual base cISGResource (vtable 0xeb8038)
//
// The vbtable (+0x30, 0xeb809c) is cGeometryNode's (the one virtual base). It adds no interface of its own: its own slots
// are the deleting destructor (node slot 50, 0xcbb9f0, and the +0x14 face's slot 12 thunk 0xcbb96d) and Render (the
// +0x40 face's slot 8, 0xcbda00); every other slot is cGeometryNode's. It has no factory: the grid and lattice makers
// below construct it inline (the constructor has no body of its own), and the deleting destructor is the destructor's
// only caller, so the class is final.
//
// The makers are cTSCommonPoolWater::Build's (src/sg/cTSCommonPoolWater.cpp), with the layers quad that goes with them.
#include "sg/cGeometryNode.h"
#include "sg/cTSCommonPoolWater.h" // cHeightField

#include <cstddef>
#include <cstdint>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nGZGraphic4 {
class cIVertexFormat;
}

namespace nTSSG {

class cPoolWaterGeometryNode : public nGZSceneGraph::cGeometryNode {
public:
    static constexpr size_t kSize = 0x13c;
    static constexpr int32_t kGrid = 1;    // mKind: one vertex per height sample
    static constexpr int32_t kLattice = 2; // the samples and the cells' centres

    // Inline in the grid and lattice makers: the cGeometryNode part, then the field (counted, when not null) and the
    // kind. Both user-provided: defaulted ones lose the virtual base's vtordisp.
    cPoolWaterGeometryNode(cHeightField *field, int32_t kind);
    // Inside the deleting destructor 0xcbb9f0: the field released (when not null), then ~cGeometryNode (0xa3e320).
    ~cPoolWaterGeometryNode() override;

    // ---- the makers (cdecl, plain ret) ----
    // 0xcbc4d0: a node of kind 1 over `field`, and its mesh: (width + 1) x (height + 1) vertices a cell apart, each with
    // the up normal and the texture coordinates (column / width, 1 - row / height), two triangles per cell. *out the node,
    // counted.
    static void __cdecl MakeGrid(int32_t width, int32_t height, float cell, cHeightField *field, cIGZUnknown **out);
    // 0xcbc800: a node of kind 2 over `field`, and its mesh: the grid's vertices, each (but the last row's and column's)
    // followed by its cell's centre; four triangles per cell, fanned around the centre.
    static void __cdecl MakeLattice(int32_t width, int32_t height, float cell, cHeightField *field, cIGZUnknown **out);

    // ---- cIGeometryRender (+0x40) ----
    // 8 (0xcbda00): the element's static vertices copied into the context's dynamic array (mVertices with `hardware`,
    // else mVerticesB, which is set up with the element's declaration and the node's index buffer) and their heights and
    // normals written from the field; drawn. The first vertex's base (mStateBlockBaseVertex with `hardware`, else mBaseVertex); 0 and no
    // draw when the dynamic array cannot hold the vertices. `flag` is not read.
    uint32_t Render(uint32_t index, nGZSceneGraph::cGeometryRenderContext *context, uint8_t hardware,
                    uint32_t flag) override;

    // ---- the height writers (thiscall, ret 0x14; Render's) ----
    // `count` vertices of `stride` bytes: `dst` (a copy of `src`) gets each position's height raised by the field's
    // sample and its normal from the neighbouring samples (edges clamped). Nothing when `count` does not match the field.
    // 0xcbcde0: one vertex per sample.
    void WriteGridHeights(const uint8_t *src, uint8_t *dst, uint32_t stride, uint32_t count,
                          nGZGraphic4::cIVertexFormat *format);
    // 0xcbd070: per sample its vertex, then (but on the last row and column) its cell's centre.
    void WriteLatticeHeights(const uint8_t *src, uint8_t *dst, uint32_t stride, uint32_t count,
                             nGZGraphic4::cIVertexFormat *format);

    cHeightField *mField; // +0x12c
    int32_t mKind;        // +0x130
};

// 0xcbc120 (cdecl, plain ret): the pool water's layers quad, `morphs` copies of a width x height cell rectangle (each
// 3 / (morphs + 1) lower than the last), one group "layer_<i>" per copy, a geometry node with the mesh and a bounding
// volume named "layer_0". *out the node, counted. Not cPoolWaterGeometryNode's, but it is made beside it.
void __cdecl MakePoolWaterLayers(int32_t width, int32_t height, float cell, int32_t morphs, cIGZUnknown **out);

// The RVA hooks' entry points (src/hook/tables/cPoolWaterGeometryNode.cpp): `this` as the game's bodies take it (the
// object; +0x40 for the render face).
struct cPoolWaterGeometryNodeAdapters {
    using Self = cPoolWaterGeometryNode;
    static constexpr int kRenderOffset = 0x40;
    static Self *FromFace(void *face, int offset)
    {
        return static_cast<Self *>(reinterpret_cast<nGZSceneGraph::cGeometryNode *>(static_cast<uint8_t *>(face) - offset));
    }

    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags); // 0xcbb9f0
    static uint32_t __fastcall Render(void *face, void *, uint32_t index, nGZSceneGraph::cGeometryRenderContext *context,
                                      uint32_t hardware, uint32_t flag);          // 0xcbda00
    static void __fastcall WriteGridHeights(Self *self, void *, const uint8_t *src, uint8_t *dst, uint32_t stride,
                                            uint32_t count, nGZGraphic4::cIVertexFormat *format); // 0xcbcde0
    static void __fastcall WriteLatticeHeights(Self *self, void *, const uint8_t *src, uint8_t *dst, uint32_t stride,
                                               uint32_t count, nGZGraphic4::cIVertexFormat *format); // 0xcbd070
};

} // namespace nTSSG

#pragma warning(pop)
