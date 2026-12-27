// nGZSceneGraph::cExplicitBoundNode (lane OB). See the header.
#include "sg/cExplicitBoundNode.h"

#include "sg/cTransformNode.h" // node_family

#include <new>

namespace nGZSceneGraph {

static_assert(sizeof(cExplicitBoundNode) == cExplicitBoundNode::kSize, "cExplicitBoundNode size");

// (The original's operator new throws on failure, so its null branch is dead.)
cExplicitBoundNode *__cdecl cExplicitBoundNode::Create() { return new cExplicitBoundNode; }

void *cExplicitBoundNode::MakeIterator43(void *out, uint32_t a, const void *filter)
{
    return node_family::BuildIterator43(&mImpl, out, this, a, filter);
}
void *cExplicitBoundNode::MakeIterator44(void *out, uint32_t a, const void *filter)
{
    return node_family::BuildIterator44(&mImpl, out, this, a, filter);
}
void *cExplicitBoundNode::MakeIterator51(void *out, uint32_t a) { return node_family::BuildIterator51(&mImpl, out, a); }

void cExplicitBoundNode::Clone(uint32_t mode, uint32_t iid, void **out, cINodeCloneContext *context)
{
    cICompositionTreeNode *clone = nullptr;
    if (context) {
        context->FindClone(this, cIExplicitBoundNode::kIid, &clone);
    } else {
        clone = new cExplicitBoundNode;
        clone->AddRef();
    }
    if (mode != 2) {
        // `clone` is a cExplicitBoundNode: made above, or what FindClone holds for one under its interface id.
        mImpl.CloneInto(this, clone, &static_cast<cExplicitBoundNode *>(clone)->mImpl, mode, context);
    }
    clone->QueryInterface(iid, out);
    if (clone) clone->Release();
}

} // namespace nGZSceneGraph
