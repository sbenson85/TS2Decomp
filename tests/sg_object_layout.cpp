// Layout probe for the node templates on nTSSG::cIObjectV (lane 261125g; src/sg/cObject.h has the game's layouts).
// Compile-time only: our cAbstractBehaviorTypeST and the node templates, instantiated with cIObjectV, must give the
// sizes and the non-virtual offsets of the game's instances (their constructors 0x256da0, 0x256f10, 0x256eb0, 0x256fa0,
// 0x256e10). The sizes pin the virtual part: aggregate and cIObject after a vtordisp each (0x10 + 0x60 Impl, then
// 4 + 4 + 4 + 8). No status rests on this file; it is the fixture the template-body lane starts from.
#include "sg/SGNodeTemplates.h"
#include "sg/cObject.h"

#include <cstdint>

namespace {

using nGZSceneGraph::cBoundedNodeImpl;
using Traits = nGZSceneGraph::cCompositionTreeNodeBehaviorTraits; // the probe's; the family's cells are still open
using Iface = nTSSG::cIObjectV;

using Behavior = nGZEvent::cAbstractBehaviorTypeST<Iface, Traits>;
using GraphNode = nGZSceneGraph::cObjectGraphNodeT<Iface, cBoundedNodeImpl, Traits>;
using TreeNode = nGZSceneGraph::cCompositionTreeNodeT<Iface, cBoundedNodeImpl, Traits>;
using TransformNode = nGZSceneGraph::cTransformNodeT<Iface, cBoundedNodeImpl, Traits>;
using BoundedNode = nGZSceneGraph::cBoundedNodeT<Iface, cBoundedNodeImpl, Traits>;

static_assert(sizeof(nTSSG::cIObjectV) == 0x10, "cIObjectV: vbptr, aggregate (vfptr), cIObject (vfptr, vbptr)");
// The game's behaviour template as a complete object is 0x20, with vtordisps at +0xc and +0x14 (its out-of-line
// constructor 0x256da0 writes them): cAbstractBehaviorTypeMT's constructor is user-provided, as the game's is (lane
// 261125h; an Iface without virtual bases gets no vtordisps either way).
static_assert(sizeof(Behavior) == 0x20, "cAbstractBehaviorTypeT<cIObjectV>: 0x20 with the vtordisps");
static_assert(sizeof(GraphNode) == 0x84, "cObjectGraphNodeT<cIObjectV, cBoundedNodeImpl>: size");
static_assert(sizeof(TreeNode) == 0x84, "cCompositionTreeNodeT<cIObjectV, cBoundedNodeImpl>: size");
static_assert(sizeof(TransformNode) == 0x84, "cTransformNodeT<cIObjectV, cBoundedNodeImpl>: size");
static_assert(sizeof(BoundedNode) == 0x84, "cBoundedNodeT<cIObjectV, cBoundedNodeImpl>: size");

// Non-virtual offsets, through a pointer that is never dereferenced (a non-virtual base cast is a constant offset).
constexpr uintptr_t kAt = 0x10000;
uintptr_t PersistFaceOffset()
{
    auto *node = reinterpret_cast<BoundedNode *>(kAt);
    return reinterpret_cast<uintptr_t>(static_cast<cIGZPersistSerializableReferent *>(node)) - kAt;
}
uintptr_t ImplOffset()
{
    auto *node = reinterpret_cast<BoundedNode *>(kAt);
    return reinterpret_cast<uintptr_t>(&node->mImpl) - kAt;
}

} // namespace

// Called by nothing at run time; kept so the offsets are compiled and can be read in a debugger. The sizes above are
// the check.
uintptr_t SgObjectLayoutProbe()
{
    return PersistFaceOffset() * 0x100 + ImplOffset(); // expect 0x0c10
}
