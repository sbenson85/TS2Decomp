#pragma once
// nGZSceneGraph::cCompositionTreeReadOnlyTraversalT<I> (shared by cCustomStatisticsTraversal and cPrintCompositionTree):
// reference count and read-only composition-tree traversal forwarders (AcceptReadOnly walk). The virtual destructor
// lands after I's slots.
#include "sg/SGNodeInterfaces.h"

#include <cstdint>

namespace nGZSceneGraph {

template <class I> class cCompositionTreeReadOnlyTraversalT : public I {
public:
    static constexpr uint32_t kReadOnlyTraversalIid = 0x0518693b;

    cCompositionTreeReadOnlyTraversalT() {} // 0xcc4a70, 0xa74760
    cCompositionTreeReadOnlyTraversalT(const cCompositionTreeReadOnlyTraversalT &) = delete;
    cCompositionTreeReadOnlyTraversalT &operator=(const cCompositionTreeReadOnlyTraversalT &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override // 0, folded 0x2b5a30
    {
        if (!out || (riid != 1 && riid != kReadOnlyTraversalIid)) return false;
        *out = static_cast<cICompositionTreeTraversal *>(this);
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++mRefCount; } // 1, folded 0x148fb0
    uint32_t Release() override                        // 2, 0xcc4be0 / folded 0x80bed0
    {
        if (--mRefCount != 0) return mRefCount;
        delete this;
        return 0;
    }

    // The node, then everything below it. 3, folded 0x2b5c00
    uint32_t Traverse(cICompositionTreeNode *node) override
    {
        node->AcceptReadOnly(this);
        const cChildRange children = node->GetChildrenConst();
        for (auto *child = children.mCurrent; child != children.mEnd; child = child->GetNextSiblingConst()) Traverse(child);
        return 0;
    }

    // A node kind the traversal has no visit of its own for is visited as the kind it derives from.
    uint32_t Visit(cICompositionTreeNode *) override { return 0; }                                              // 4, 0x300a0
    uint32_t VisitTransform(cICompositionTreeNode *node) override { return this->Visit(node); }                 // 5, 0x2b5d40
    uint32_t VisitBounded(cICompositionTreeNode *node) override { return this->VisitTransform(node); }     // 6, 0x2b5b00
    uint32_t VisitRenderable(cICompositionTreeNode *node) override { return this->VisitBounded(node); }  // 7, 0x1a9f00
    uint32_t VisitShapeRef(cICompositionTreeNode *node) override { return this->VisitRenderable(node); }  // 8, 0x2b5b10
    uint32_t VisitLightRef(cICompositionTreeNode *node) override { return this->VisitRenderable(node); }      // 9, 0x2b5b10
    uint32_t VisitViewerRefBase(cICompositionTreeNode *node) override { return this->VisitRenderable(node); } // 10, 0x2b5b10
    uint32_t VisitViewerRef(cICompositionTreeNode *node) override { return this->VisitViewerRefBase(node); } // 11, 0x1ae2f0
    uint32_t VisitResource(cICompositionTreeNode *node) override { return this->Visit(node); }                  // 12, 0x2b5d40
    uint32_t VisitPartition(cICompositionTreeNode *node) override { return this->VisitTransform(node); }        // 13, 0x2b5b00
    uint32_t VisitScene(cICompositionTreeNode *node) override { return this->VisitPartition(node); }            // 14, 0x2b5d50
    uint32_t VisitExplicitBound(cICompositionTreeNode *node) override { return this->VisitBounded(node); } // 15, 0x1a9f00

    // After I's slots: 0xcc4ad0 / 0xa747d0 (deleting 0xcc4af0 / 0xa74850). noexcept(false) for cRZAutoRefCount members.
    virtual ~cCompositionTreeReadOnlyTraversalT() noexcept(false) {}

protected:
    uint32_t mRefCount = 0; // +4
};

} // namespace nGZSceneGraph
