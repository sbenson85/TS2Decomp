#pragma once
// nTSSG::cFenceDataExtension (lane 261211t, world-lot WL-F2b): the extension the fence manager attaches to each fence
// segment's explicit shear bound node, remembering the segment and the node.
//
// Object layout (0x40 bytes):
//   +0x00 cExtensionBehavior vtable (0xdb793c)     +0x04 vbptr (0xdb79ec)
//   +0x08 mRefCount                                +0x0c cIGZPersistSerializableReferent vtable (0xdb7944)
//   +0x10 mOwner                                   +0x14 mNext
//   +0x18 cIFenceDataExtension vtable (0xdb7964)   +0x1c mSegment (FloorEdge, 24 bytes)
//   +0x34 mNode (uncounted)                        +0x38 vtordisp
//   +0x3c cIExtension virtual base vtable (0xdb7980)
//
// Only cFenceManager::CreateExtension constructs cFenceDataExtension, so once cFenceManager is ours every instance
// carries our vtables and all non-folded slots are in effect through callers.
#include "sg/cExtension.h"
#include "sg/cFloorThicknessGeometryNode.h" // FloorEdge

#include <cstdint>

namespace nTSSG {

class cIFenceDataExtension : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xef273056;

    virtual nGZSceneGraph::cIExtension *AsExtension() = 0;                                       // 3 (folded 0x2a56a0)
    virtual nGZSceneGraph::cIObjectGraphNode *GetData(FloorEdge *segment) = 0;                   // 4 (folded 0x307c20)
    virtual void SetData(const FloorEdge &segment, nGZSceneGraph::cIObjectGraphNode *node) = 0;  // 5 (folded 0x309690)
};

#pragma warning(push)
#pragma warning(disable : 4250) // cExtension's bodies override cIExtension's slots through the virtual base
class cFenceDataExtension : public nGZSceneGraph::cExtension, public cIFenceDataExtension {
public:
    static constexpr size_t kSize = 0x40;

    cFenceDataExtension() = default;
    cFenceDataExtension(const cFenceDataExtension &) = delete;
    cFenceDataExtension &operator=(const cFenceDataExtension &) = delete;
    ~cFenceDataExtension() override = default; // deleting 0x304de0

    bool QueryInterface(uint32_t iid, void **out) override; // 0x308b70 (+24 thunk 0x308bb7, +60 thunk 0x308b60)
    uint32_t AddRef() override;
    uint32_t Release() override;

    // ---- cIFenceDataExtension (+0x18) ----
    nGZSceneGraph::cIExtension *AsExtension() override;                                        // 3 (folded 0x2a56a0)
    nGZSceneGraph::cIObjectGraphNode *GetData(FloorEdge *segment) override;                    // 4 (folded 0x307c20)
    void SetData(const FloorEdge &segment, nGZSceneGraph::cIObjectGraphNode *node) override;   // 5 (folded 0x309690)

    // ---- cIExtension (+0x3c) ----
    nGZSceneGraph::cIExtension *Clone() override; // 15: no copy (folded 0x6c6b0)
    bool IsKindOf(uint32_t iid) override;         // 23: 0x30a2d0 (vtordisp thunk 0x30a2c6)
    bool IsPersistent() override;                 // 24: not written with the node (folded 0x147480 over base 0x144910)
    const char *GetTypeName() override;           // 25: 0x307950 (vtordisp thunk 0x307946)

    FloorEdge mSegment{{{-1.0f, -1.0f, 0}, {-1.0f, -1.0f, 0}}}; // +0x1c
    nGZSceneGraph::cIObjectGraphNode *mNode = nullptr;          // +0x34 (uncounted)
};
#pragma warning(pop)

} // namespace nTSSG
