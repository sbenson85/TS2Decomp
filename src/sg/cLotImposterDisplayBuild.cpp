// nTSSG::cLotImposterDisplay (lane 261112h, scenegraph row LT2c3): building an imposter's scene nodes: a lot node's
// children grouped under a new node and their shapes merged into one, and the counted reference kept in step with its
// source. See sg/cLotImposterDisplay.h.
#include "sg/cLotImposterDisplay.h"

#include "gz/cIGZCOM.h"
#include "misc/SmallVirtuals.h"   // cBranchNodesIIDFilter
#include "rz/StaticGetters.h"     // GZCOM
#include "sg/SGNodeInterfaces.h"  // cICompositionTreeNode, cChildRange
#include "sg/cCompositionTreeIterators.h"
#include "sg/cGeometryNode.h"
#include "sg/cMergedGeometryNode.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "std/StdInstances.h"

namespace nTSSG {
namespace {

using nGZSceneGraph::cCompositionTreeNodeRange;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cICompositionTreeNodeIterator;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIResourceNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;

constexpr uint32_t kGroupClass = 0xe519c933;      // the node the children move under (GroupChildren 0x2b1b40)
constexpr uint32_t kGroupNodeClass = 0x65245517;  // cShapeRefNode (MergeShapes 0x3bbbc0)
constexpr uint32_t kFloraChildClass = 0xfc6eb1f7; // cShape

// A child range of a scene node (MakeIterator44 fills it): cursor, begin, end, each counted; released end, begin, cursor.
struct NodeRange {
    cCompositionTreeNodeRange mRange{};
    NodeRange() = default;
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mRange.mEnd) mRange.mEnd->Release();
        if (mRange.mBegin) mRange.mBegin->Release();
        if (mRange.mCurrent) mRange.mCurrent->Release();
    }
};

template <class T> void QueryInto(cIGZUnknown *source, uint32_t iid, fx::CountedRef<T> &out)
{
    void *raw = nullptr;
    source->QueryInterface(iid, &raw);
    out.Adopt(static_cast<T *>(raw));
}

template <class T> void CreateInto(cIGZCOM *com, uint32_t classId, uint32_t iid, fx::CountedRef<T> &out)
{
    void *raw = nullptr;
    com->GetClassObject(classId, iid, &raw);
    out.Adopt(static_cast<T *>(raw));
}

// The found half of MergeShapes: the group built around the combiner's builder, its shape face into `out`.
bool BuildMerged(cIMergedGeometryNode *combiner, cIGZUnknown **out)
{
    cIGZCOM *const com = GZCOM();
    fx::CountedRef<cIGeometryNode> builder;
    // ORIGINAL-BUG: the combiner's builder face, the group and the part are used without null checks.
    QueryInto(combiner, cIGeometryNode::kIid, builder);
    fx::CountedRef<cIShapeRefNode> group;
    CreateInto(com, kGroupNodeClass, cIShapeRefNode::kIid, group);
    fx::CountedRef<cIShape> part;
    CreateInto(com, kFloraChildClass, cIShape::kIid, part);
    constexpr const char *props = "Props";
    constexpr const char *shade = "Shade";
    group->AddLayer(props);
    group->AddLayer(shade);
    group->AddShape(part.Get());
    group->AddLayer(props);
    group->AddLayer(shade);
    part->AddPart(builder.Get(), 0);
    builder->Rebuild();
    bool result;
    {
        GeometrySubsetNames names;
        combiner->ListSubsetNames(&names);
        for (const GeometrySubsetName &entry : names) {
            part->BindMaterial(entry.mMaterial.c_str(), entry.mName.c_str());
        }
        combiner->Slot4();
        void *outRaw = *out;
        result = group->QueryInterface(cIShapeRefNode::kIid, &outRaw);
        *out = static_cast<cIGZUnknown *>(outRaw);
    }
    return result;
}

} // namespace

// 0x2b1fb0.
void SourcedRef::Sync()
{
    auto *const current = static_cast<cICompositionTreeNodeIterator *>(mObject);
    auto *const source = static_cast<cICompositionTreeNodeIterator *>(mSource);
    if (current->IsEqual(source)) return;
    cIGZUnknown *const next = source->Clone();
    cIGZUnknown *const old = mObject;
    if (next == old) return;
    if (next) next->AddRef();
    mObject = next;
    if (old) old->Release();
}

// 0x3bbbc0.
bool __cdecl cLotImposterDisplay::MergeShapes(cIGZUnknown *node, cIGZUnknown **out)
{
    fx::CountedRef<cIMergedGeometryNode> combiner;
    CreateInto(GZCOM(), cMergedGeometryNode::kTypeId, cIMergedGeometryNode::kIid, combiner);
    nRZSceneGraph::cBranchNodesIIDFilter filter(cIShapeRefNode::kIid);
    bool result = false;
    {
        NodeRange shapes;
        static_cast<cICompositionTreeNode *>(node)->MakeIterator44(&shapes.mRange, 0u, &filter);
        bool found = false;
        while (!shapes.mRange.mCurrent->IsEqual(shapes.mRange.mEnd)) {
            {
                fx::CountedRef<cIShapeRefNode> shape;
                cICompositionTreeNode *const child = shapes.mRange.mCurrent->Get();
                // ORIGINAL-BUG: the child's shape face is used without a null check (a child that does not answer faults).
                QueryInto(child, cIShapeRefNode::kIid, shape);
                if (static_cast<int32_t>(shape->ShapeCount()) > 0) {
                    combiner->AddSource(shape.Get());
                    found = true;
                }
            }
            shapes.mRange.mCurrent->Next();
        }
        if (found) result = BuildMerged(combiner.Get(), out);
    }
    return result;
}

// 0x2b1b40.
void __cdecl cLotImposterDisplay::GroupChildren(cIGZUnknown *node)
{
    auto *const tree = static_cast<cICompositionTreeNode *>(node);
    fx::CountedRef<cIResourceNode> held;
    CreateInto(GZCOM(), kGroupClass, cIResourceNode::kIid, held);
    bool moved = false;
    while (tree->HasChildren()) {
        moved = true;
        cICompositionTreeNode *const child = tree->GetChildren().mCurrent;
        if (child) child->AddRef();
        tree->RemoveChild(child);
        // ORIGINAL-BUG: the new node is used without a null check (no node of that class faults here).
        held->AddChild(child);
        if (child) child->Release();
    }
    cIGZUnknown *mergedRaw = nullptr;
    const bool ok = moved && MergeShapes(held.Get(), &mergedRaw);
    fx::CountedRef<cIShapeRefNode> merged;
    merged.Adopt(static_cast<cIShapeRefNode *>(mergedRaw));
    if (ok) tree->AddChild(merged.Get());
}

} // namespace nTSSG
