// nGZSceneGraph's free helpers, part 5 (lane 261111f): tree walks and lookups. Declarations in sg/SGUtilities.h.
#include "sg/SGUtilities.h"

#include "game/vtable.h"
#include <string.h>

#include "rz/StaticGetters.h" // GZCOM
#include "misc/UtilitiesE.h"   // GetCachedQueriedObject
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cDataListExtension.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSubsetBindingIterator.h"
#include "sg/cGeometryNode.h"
#include "sg/cGeometryNodeIterators.h"
#include "sg/cFindAttributeNodesTraversal.h"
#include "sg/cNullArrayAttributeEntryIterator.h"
#include "ifaces/cIGZCOM.h"
#include "sg/cIChoreoQueue.h"

namespace nGZSceneGraph {

namespace {

bool HasFlagBit(cICompositionTreeNode *node, int32_t flag) { return flag >= 0 && node->TestFlag(static_cast<uint32_t>(flag)); }

// The face's virtual base cIExtension (vbptr at +4, the base's offset in its second entry).
cIExtension *ExtensionOf(void *face)
{
    char *p = static_cast<char *>(face) + 4;
    return reinterpret_cast<cIExtension *>(p + (*reinterpret_cast<int32_t **>(p))[1]);
}

constexpr uint32_t kBoundedFlag = 1, kShapeRefFlag = 4, kRenderableFlag = 5;
constexpr uint32_t kDefaultLookAtClass = 0x2fa18737; // the queue's look-at animation class unless set otherwise

} // namespace

// 0xae6870
uint32_t NameCrc(const char *name)
{
    if (!name || !*name) return 0;
    return StringKeyParser::Crc32(name, 1);
}

// 0xae4470
bool LookAtClassIsNotDefault(nGZSceneDBAnim::cIChoreoQueue *queue) { return queue->LookAtClassId() != kDefaultLookAtClass; }

// 0xaeb6a0
void RemoveDataLists(cICompositionTreeNode *node, const char *name)
{
    cIDataListExtension *list = FindDataList(node, name, nullptr);
    while (list) {
        cIDataListExtension *next = FindDataList(node, name, list);
        node->RemoveExtension(ExtensionOf(list));
        list = next;
    }
}

// 0xaeb520
cIDataListExtension *FindDataListInTree(cICompositionTreeNode *node, const char *name, int32_t skipFlag)
{
    if (cIDataListExtension *found = FindDataList(node, name, nullptr)) return found;
    const cChildRange children = node->GetChildrenConst();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSiblingConst()) {
        if (HasFlagBit(child, skipFlag)) continue;
        if (cIDataListExtension *found = FindDataListInTree(child, name, skipFlag)) return found;
    }
    return nullptr;
}

// 0xaeb070
void SetLayerTagInTree(cICompositionTreeNode *node, uint32_t tag)
{
    if (node->TestFlag(kRenderableFlag)) static_cast<cIRenderableNode *>(node)->SetLayerTag(tag);
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        SetLayerTagInTree(child, tag);
}

// 0xaeb190
void SetLayerBitsInTree(cICompositionTreeNode *node, uint32_t add, uint32_t remove)
{
    if (node->TestFlag(kRenderableFlag)) {
        auto *renderable = static_cast<cIRenderableNode *>(node);
        renderable->AddLayerBits(add);
        renderable->RemoveLayerBits(remove);
    }
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        SetLayerBitsInTree(child, add, remove);
}

// 0xaeb210
void SetBoundFlagInTree(cICompositionTreeNode *node, uint32_t value, uint32_t skipMask, uint32_t pruneMask,
                        uint32_t requireMask, uint32_t keepMask)
{
    const uint32_t flags = node->GetFlags();
    if ((pruneMask & flags) && !(keepMask & flags)) return;
    if (!(skipMask & flags) && (requireMask & flags) && node->TestFlag(kBoundedFlag)) static_cast<cIBoundedNode *>(node)->SetBoundFlag(static_cast<uint8_t>(value) != 0); // the word's low byte is the bool
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        SetBoundFlagInTree(child, value, skipMask, pruneMask, requireMask, keepMask);
}

// 0xae7e60
void ResetShapesInTree(cICompositionTreeNode *node)
{
    if (node->TestFlag(kShapeRefFlag)) {
        const cShapeRange range = static_cast<cIShapeRefNode *>(node)->GetShapes();
        for (cIShape **shape = range.mCurrent; shape != range.mEnd; ++shape) (*shape)->PrepareSubsetVariants(nullptr);
    }
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        ResetShapesInTree(child);
}

namespace {
constexpr uint32_t kShapeRefIid = 0xa516cd10, kTransformIid = 0xe51c10f5;

// The held pointer of a QueryInterface cell: stored null before its Release, as the original does.
void ReleaseCell(cIGZUnknown *&cell)
{
    if (cIGZUnknown *old = cell) {
        cell = nullptr;
        old->Release();
    }
}
} // namespace

// 0xaeb8a0
cIGZUnknown *ShapeRefOfNodeOrChild(cICompositionTreeNode *node)
{
    if (!node) return nullptr;
    cIGZUnknown *held = nullptr;
    if (node->QueryInterface(kShapeRefIid, reinterpret_cast<void **>(&held))) {
        cIGZUnknown *found = held;
        if (found) found->Release();
        return found;
    }
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        ReleaseCell(held);
        if (child->QueryInterface(kShapeRefIid, reinterpret_cast<void **>(&held))) {
            cIGZUnknown *found = held;
            if (found) found->Release();
            return found;
        }
    }
    if (held) held->Release();
    return nullptr;
}

// 0xaeb9a0
cIGZUnknown *TransformOfChild(cICompositionTreeNode *node)
{
    if (!node) return nullptr;
    cIGZUnknown *held = nullptr;
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        ReleaseCell(held);
        child->QueryInterface(kTransformIid, reinterpret_cast<void **>(&held)); // the answer is not looked at, only the cell
        if (held) {
            cIGZUnknown *found = held;
            found->Release();
            return found;
        }
    }
    if (held) held->Release();
    return nullptr;
}

// 0xaebb00
cIGZUnknown *ShapeRefInSubtree(cICompositionTreeNode *node)
{
    if (!node) return nullptr;
    cIGZUnknown *held = nullptr;
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        ReleaseCell(held);
        child->QueryInterface(kShapeRefIid, reinterpret_cast<void **>(&held));
        if (held) {
            cIGZUnknown *found = held;
            found->Release();
            return found;
        }
    }
    const cChildRange again = node->GetChildren();
    for (cICompositionTreeNode *child = again.mCurrent; child != again.mEnd; child = child->GetNextSibling()) {
        cIGZUnknown *const found = ShapeRefInSubtree(child);
        if (found != held) {
            cIGZUnknown *const previous = held;
            if (found) found->AddRef();
            held = found;
            if (previous) previous->Release();
        }
        if (held) {
            cIGZUnknown *result = held;
            result->Release();
            return result;
        }
    }
    if (held) held->Release();
    return nullptr;
}

// 0xaeba70
cIGZUnknown *ShapeRefOfNodeOrSubtree(cICompositionTreeNode *node)
{
    if (!node) return nullptr;
    cIGZUnknown *held = nullptr;
    node->QueryInterface(kShapeRefIid, reinterpret_cast<void **>(&held));
    cIGZUnknown *result = held ? held : ShapeRefInSubtree(node);
    if (held) held->Release();
    return result;
}

// 0xaebc70
bool FillGeometryContainer(cICompositionTreeNode *node, void *out)
{
    if (!node) return false;
    // Every caller hands a shape: its first part's geometry node.
    auto *const target = static_cast<cIGeometryNode *>(As<cIShape>(node)->FirstPartObject2());
    if (target) target->AddRef();
    bool done = false;
    if (target) {
        target->GetContainer(static_cast<cIGeometryDataContainer **>(out));
        done = true;
    }
    if (target) target->Release();
    return done;
}

// 0xaed340
void BindNamedBuilderItems(const char *name, cIGZUnknown *builder, cIGZUnknown *part)
{
    if (!builder || !part) return;
    cGeometrySubsetRange range; // builder: a geometry node
    As<cIGeometryNode>(builder)->GetSubsetNames(&range);
    auto *const cursor = static_cast<cIGeometryNameIterator *>(range.mCursor);
    while (!cursor->IsEqual(static_cast<cIGeometryNameIterator *>(range.mEnd))) {
        As<cIShape>(part)->BindMaterial(name, cursor->Get()); // part: a shape
        cursor->Next();
    }
    if (range.mEnd) range.mEnd->Release();
    if (range.mBegin) range.mBegin->Release();
    if (range.mCursor) range.mCursor->Release();
}

// 0xaea980
void CollectNodes(cICompositionTreeNode *node, std::vector<cICompositionTreeNode *> &out)
{
    if (!node) return;
    out.push_back(node);
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        CollectNodes(child, out);
}

// 0xaea9f0
void CollectShapes(cICompositionTreeNode *node, std::vector<cIShape *> &out)
{
    if (!node) return;
    cIGZUnknown *held = nullptr;
    node->QueryInterface(kShapeRefIid, reinterpret_cast<void **>(&held)); // the answer is not looked at, only the cell
    if (held) {
        const cShapeRange range = static_cast<cIShapeRefNode *>(static_cast<cIGZUnknown *>(held))->GetShapes();
        for (cIShape **shape = range.mCurrent; shape != range.mEnd; ++shape) out.push_back(*shape);
    }
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        CollectShapes(child, out);
    if (held) held->Release();
}

// 0xae6900
void AppendSideSwappedName(const char *name, cIGZUnknown *builder)
{
    auto *const string = As<cIGZString>(builder);
    const char *const kLeft = "l_", *const kRight = "r_";
    size_t length = 0;
    while (name[length]) ++length;
    if (length >= 2) {
        const bool left = name[0] == kLeft[0] && name[1] == kLeft[1];
        const bool right = name[0] == kRight[0] && name[1] == kRight[1];
        if (left || right) {
            string->FromChar(left ? kRight : kLeft);
            string->Append(name + 2, static_cast<uint32_t>(length - 2));
            return;
        }
    }
    string->FromChar(name);
}

// 0xaea840
int32_t IndexOfNamedPair(cIGZUnknown *owner, uint32_t key, const char *first, const char *second)
{
    cArrayAttributeEntryRange range; // owner: a node; the entries are {group, name} text pairs
    As<cICompositionTreeNode>(owner)->MakeIterator51(&range, key);
    int32_t index = 0;
    int32_t result = -1;
    while (!range.mCurrent->IsEqual(range.mEnd)) {
        if (_stricmp(second, range.mCurrent->Get().mName) == 0) {
            if (_stricmp(first, range.mCurrent->Get().mGroup) == 0) {
                result = index;
                break;
            }
        }
        range.mCurrent->Next();
        ++index;
    }
    if (range.mEnd) range.mEnd->Release();
    if (range.mBegin) range.mBegin->Release();
    if (range.mCurrent) range.mCurrent->Release();
    return result;
}

// 0xaeab90
bool ApplyNamedPairs(cICompositionTreeNode *root, uint32_t filter, uint32_t mode, const char *first, const char *second,
                     const nGZEvent::cAttributeValue *value, cIGZUnknown **cell)
{
    constexpr uint32_t kClass = 0x9d054f52, kIid = 0xfd054f4b;
    if (!*cell) {
        GZCOM()->GetClassObject(kClass, kIid, cell);
        As<cIFindAttributeNodesTraversal>(*cell)->SetFilter(static_cast<int32_t>(filter));
    }
    // Re-read from the cell at each use, as the original does.
    const auto traversal = [cell] { return As<cIFindAttributeNodesTraversal>(*cell); };
    if (traversal()->GetAttributeId() != mode) {
        traversal()->Clear();
        traversal()->SetAttributeId(mode);
        traversal()->Traverse(root);
    }
    bool applied = false;
    const uint32_t count = traversal()->Count();
    for (uint32_t i = 0; i < count; ++i) {
        cICompositionTreeNode *const entry = traversal()->At(i);
        const int32_t index = IndexOfNamedPair(reinterpret_cast<cIGZUnknown *>(entry), mode, first, second);
        if (index != -1) {
            entry->SetAttribute(mode, static_cast<uint32_t>(index), value);
            applied = true;
        }
    }
    return applied;
}

// ---- lane 261111l ----

// 0xae68a0
void SwapSidePrefix(cRZString *name)
{
    const char *const kLeft = "l_", *const kRight = "r_";
    if (name->mString.size() < 2) return;
    if (name->StartsWith(kLeft, 2, true))
        As<cIGZString>(name)->Replace(0u, kRight, 2u);
    else if (name->StartsWith(kRight, 2, true))
        As<cIGZString>(name)->Replace(0u, kLeft, 2u);
}

// 0xaeaae0
bool IsAncestorOf(cICompositionTreeNode *ancestor, cICompositionTreeNode *node)
{
    cICompositionTreeNode *parent = node;
    do parent = parent->GetParentConst();
    while (parent && parent != ancestor);
    return parent == ancestor;
}

// 0x256d10. The original also releases a held pointer before the QueryInterface, which never runs: the holder was
// just emptied.
NodeInterfaceRef *NodeInterfaceRef::AssignNearestOfKind(cICompositionTreeNode *node, uint32_t iid)
{
    pointer = nullptr;
    if (!node) return this;
    cICompositionTreeNode *current;
    do {
        current = node;
        node = current->GetParent();
        if (current->IsKindOf(iid)) break;
    } while (node);
    current->QueryInterface(iid, &pointer);
    return this;
}

// 0xaeab10
const char *NodeKindName(uint32_t kind)
{
    static const char *const kNames[] = {"TransformNode", "BoundedNode",   "LightRefNode",      "ResourceNode",
                                         "ShapeRefNode",  "RenderableNode", "PartitionNode",    "SceneNode",
                                         "ViewerRefNodeBase", "ExplicitBoundNode"};
    return kind < sizeof(kNames) / sizeof(kNames[0]) ? kNames[kind] : "UNKNOWN";
}

// 0xaeac50
void SetFlagInTree(cICompositionTreeNode *node, uint32_t bit, uint32_t value)
{
    node->SetFlag(bit, static_cast<uint8_t>(value) != 0); // the word's low byte is the bool
    const cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling())
        SetFlagInTree(child, bit, value);
}

CountedServiceCell::CountedServiceCell(const char *text)
{
    Open(text, 0);
}

namespace {

void ReleaseCursor(cISubsetBindingIterator *cursor)
{
    if (cursor) cursor->Release();
}

} // namespace

// 0xae8090
void CollectTextureNames(std::vector<CountedServiceCell> *out, cICompositionTreeNode *node)
{
    if (node->TestFlag(kShapeRefFlag)) {
        const cShapeRange shapes = static_cast<cIShapeRefNode *>(node)->GetShapesConst();
        for (cIShape **shape = shapes.mFirst; shape != shapes.mEnd; ++shape) {
            SubsetBindingRange range;
            (*shape)->GetSubsetBindings(&range, nullptr);
            while (!range.mCursor->IsEqual(range.mEnd)) {
                cIMaterialManager *manager = static_cast<cIMaterialManager *>(GetCachedQueriedObject());
                cSubsetBinding binding;
                range.mCursor->Get(&binding);
                const MaterialInfo info = manager->GetInfo(static_cast<int32_t>(binding.mMaterial));
                // ORIGINAL-BUG: a binding whose index has no material (GetInfo's null) is read through.
                cIMaterialDefinition *material = static_cast<cIMaterialDefinition *>(info.material);
                const uint32_t count = material->CountTextures();
                for (uint32_t i = 0; i < count; ++i) {
                    const CountedServiceCell name(material->GetTextureName(i));
                    out->push_back(name);
                }
                range.mCursor->Next();
            }
            ReleaseCursor(range.mEnd);
            ReleaseCursor(range.mBegin);
            ReleaseCursor(range.mCursor);
        }
    }
    const cChildRange children = node->GetChildrenConst();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSiblingConst())
        CollectTextureNames(out, child);
}

} // namespace nGZSceneGraph
