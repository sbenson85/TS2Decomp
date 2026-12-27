#pragma once
// nGZSceneGraph::cIFindAttributeNodesTraversal (interface id 0xfd054f4b, class 0x9d054f52): the visitor that collects
// the nodes of a tree answering an array attribute. Its own slots, 16-21, as its callers use them; names are ours.
#include "sg/SGNodeInterfaces.h"
#include "sg/cFindBonesTraversal.h" // cCompositionTreeTraversalT, cNodeRef

#include <cstdint>
#include <vector>

namespace nGZSceneGraph {

class cIFindAttributeNodesTraversal : public cICompositionTreeTraversal {
public:
    static constexpr uint32_t kIid = 0xfd054f4b;

    virtual void SetFilter(int32_t flagBit) = 0;       // 16
    virtual void SetAttributeId(uint32_t id) = 0;      // 17
    virtual void Clear() = 0;                          // 18
    virtual uint32_t GetAttributeId() = 0;             // 19
    virtual uint32_t Count() = 0;                      // 20
    virtual cICompositionTreeNode *At(uint32_t i) = 0; // 21
};

// nGZSceneGraph::cFindAttributeNodesTraversal (lane 261226h; vtable 0xe74b0c, 0x1c bytes): cFindBonesTraversal's sibling,
// which collects by an event attribute instead of a tag. A node is collected when the attribute it answers for the id has
// a count (cEventAttribute::mCount: the id names an array the node keeps). The factory is hooked to Create; the other
// bodies are reached only through our objects.
class cFindAttributeNodesTraversal : public cCompositionTreeTraversalT<cIFindAttributeNodesTraversal> {
public:
    static constexpr uint32_t kClassId = 0x9d054f52;
    static cIGZUnknown *__cdecl Create(); // 0xa96050

    cFindAttributeNodesTraversal() = default;           // 0xa95f80 (the template's 0xa95f70)
    ~cFindAttributeNodesTraversal() override = default; // 0xa95fd0 (the template's 0xa95fc0); deleting 0xa96020

    bool QueryInterface(uint32_t iid, void **out) override; // 0: 0xa96080
    // 3 is the template's Traverse (0xa95eb0).
    uint32_t Visit(cICompositionTreeNode *node) override; // 4: 0xa960e0
    uint32_t VisitTransform(cICompositionTreeNode *node) override { return Visit(node); } // 5 (folded 0x2b5d40)

    void SetFilter(int32_t flagBit) override { mFilter = flagBit; } // 16 (folded 0x14a260)
    void SetAttributeId(uint32_t id) override { mAttributeId = id; } // 17 (folded 0x149c60)
    void Clear() override { mNodes.clear(); }                        // 18 (0x176f00, folded): the storage is kept
    uint32_t GetAttributeId() override { return mAttributeId; }      // 19 (folded 0x145770)
    uint32_t Count() override { return uint32_t(mNodes.size()); }    // 20 (folded 0x806c60)
    cICompositionTreeNode *At(uint32_t i) override                   // 21 (folded 0x808d30): uncounted
    {
        return static_cast<cICompositionTreeNode *>(mNodes[i].Get());
    }

private:
    int32_t mFilter = -1;         // +8: a node flag bit; children with it set are skipped (negative: none)
    uint32_t mAttributeId = 0;    // +0xc
    std::vector<cNodeRef> mNodes; // +0x10: in tree order, a node before its children
};
static_assert(sizeof(cFindAttributeNodesTraversal) == 0x1c, "the size the factory allocates");

} // namespace nGZSceneGraph
