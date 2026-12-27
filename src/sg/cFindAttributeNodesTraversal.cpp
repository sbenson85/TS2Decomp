// nGZSceneGraph::cFindAttributeNodesTraversal (lane 261226h): see cFindAttributeNodesTraversal.h.
#include "sg/cFindAttributeNodesTraversal.h"

#include <bit>

namespace nGZSceneGraph {

// The compiler makes the constructor (0xa95f80) and the destructor (0xa95fd0), which drops the list.
cIGZUnknown *__cdecl cFindAttributeNodesTraversal::Create() { return new cFindAttributeNodesTraversal; }

bool cFindAttributeNodesTraversal::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cIFindAttributeNodesTraversal::kIid) return cCompositionTreeTraversalT::QueryInterface(iid, out);
    *out = static_cast<cIGZUnknown *>(this);
    AddRef();
    return true;
}

// The node itself when it has the array, then its children (cFindBonesTraversal::Visit's walk). The
// answer is the cursor where it stopped; nobody reads it.
uint32_t cFindAttributeNodesTraversal::Visit(cICompositionTreeNode *node)
{
    if (node->GetEventAttribute(mAttributeId).mCount != 0) mNodes.push_back(cNodeRef(node));

    const cChildRange range = node->GetChildren();
    cICompositionTreeNode *child = range.mCurrent;
    while (child != range.mEnd) {
        if (mFilter < 0 || !child->TestFlag(uint32_t(mFilter))) Traverse(child);
        child = child->GetNextSibling();
    }
    return std::bit_cast<uint32_t>(child);
}

} // namespace nGZSceneGraph
