#pragma once
// nGZSceneGraph::cOptimizedGeometryBuilder (lane 261127k, scenegraph SG-OPTGEOM): the geometry builder that packs each
// triangle or line group's vertices into one run per group (the group's own vertex range, its index list rebased to
// it), reorders a triangle list's triangles (and, from mode 2, its vertices) for the vertex cache through the graphics
// system's optimiser, and writes the result back into the container: each group's indices, and each linkage's
// elements replaced by new ones holding the packed vertices (class 0x4d87df09 of the scene graph's COM director).
// Standalone shape (docs/standalone-shape.md), on our cGeometryBuilder (src/sg/cGeometryBuilder.h), as
// cCompactorBuilder:
//
//   class cOptimizedGeometryBuilder : public cGeometryBuilder, public virtual cIOptimizedGeometryBuilder
//
//   +0x00 the behaviour template's vtable (0xe748fc: the deleting destructor 0xa93ea0)
//   +0x04 the vbptr, +0x08 the count, +0x0c cIGZPersistSerializable2 (vtable 0xe74904), +0x10 the extra listener
//   +0x14 mMode           the optimisation level (2 at first; cIOptimizedGeometryBuilder slots 0 / 1, persisted)
//   +0x18 the vtordisp, +0x1c the virtual base cIGeometryBuilder (vtable 0xe74920, 18 slots)
//   +0x20 the vtordisp, +0x24 the virtual base cIOptimizedGeometryBuilder (vtable 0xe7496c, 2 slots), vbptr at +0x28
//
// The factory 0xa93ee0 (new 0x2c, the constructor 0xa93db0) is the only hook: every other body is reached through the
// vtables our objects carry (db/status/cOptimizedGeometryBuilder.jsonl).
#include "sg/cGeometryBuilder.h"
#include "sg/cGeometryNode.h"

#include <cstdint>
#include <vector>

namespace nGZSceneGraph {

// nGZSceneGraph::cIOptimizedGeometryBuilder (interface id 0x4d87defa).
class cIOptimizedGeometryBuilder : public virtual cIGeometryBuilder {
public:
    static constexpr uint32_t kIid = 0x4d87defa;
    virtual void SetMode(int32_t mode) = 0; // 0 (folded 0x9d8f10 behind the vtordisp thunk 0x9d8ef9)
    virtual int32_t GetMode() = 0;          // 1 (folded 0x7d8120 behind the vtordisp thunk 0x9d5513)
};

// C4250: intended, as cCompactorBuilder's (cGeometryBuilder's bodies are the final overriders of the shared base).
#pragma warning(push)
#pragma warning(disable : 4250)
class cOptimizedGeometryBuilder : public cGeometryBuilder, public virtual cIOptimizedGeometryBuilder {
public:
    static constexpr uint32_t kClassId = 0x4d87df09;
    static constexpr uint32_t kVersion = 1; // the type-info record's version (0xa95aa0)

    // 0xa93ee0 (__cdecl): the COM director's factory for kClassId: a new builder (count 0), as its cIGeometryBuilder.
    static cIGZUnknown *__cdecl Create();

    cOptimizedGeometryBuilder();                    // 0xa93db0
    cOptimizedGeometryBuilder(const cOptimizedGeometryBuilder &) = delete;
    cOptimizedGeometryBuilder &operator=(const cOptimizedGeometryBuilder &) = delete;
    ~cOptimizedGeometryBuilder() override;          // 0xa93e50 (deleting 0xa93ea0)

    // ---- the persist face (+0xc) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xa959e0 (thunk 0xa959d0): kIid, else cGeometryBuilder's
    void Read(ifaces::cIGZPersistReader *reader) override;  // 0xa95a30: its record, the base's, then the mode
    cPersistTypeInfo GetTypeInfo() override;                // 0xa95aa0: {"cOptimizedGeometryBuilder", kClassId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 0xa95b80: its record, the base's, then the mode

    // ---- cIGeometryBuilder ----
    void Build(cIGeometryDataContainer *container) override; // 16: the thunk 0xa941b5, the body 0xa941c0
    const char *GetName() override;                          // 17: 0xa93ec0, "OptimizedGeometryBuilder"

    // ---- cIOptimizedGeometryBuilder ----
    void SetMode(int32_t mode) override; // 0x9d8f10
    int32_t GetMode() override;          // 0x7d8120

    // 0xa93f70 (ret 4): whether no two elements with vertices share any vertex of the packed buffer (each element's
    // byte span: from its first vertex times its stride, its vertex count times its stride long).
    static bool __stdcall ElementsDisjoint(const std::vector<cGeometryNodeElement> *elements);

    // 0xa93fe0 (ret 0x18): a triangle list's indices (count of them, rebased to the element's run) reordered for the
    // vertex cache: mode 1 the triangles only (0xc62a60); mode 2 and up the vertices too (0xc62a80 hands back the
    // new-to-old vertex table), both streams' vertices of the run moved to match. Nothing for mode 0 or below, no
    // indices or another kind of list.
    static void __stdcall OptimizeElement(int32_t mode, cGeometryNodeElement *element, uint16_t *indices, int32_t count,
                                          uint8_t *stream0, uint8_t *stream1);

    int32_t mMode = 2; // +0x14
};
#pragma warning(pop)

} // namespace nGZSceneGraph
