#pragma once
// nGZSceneGraph::cPrintCompositionTree (lane 261226k; vtable 0xe7361c, 21 slots, 0x44 bytes): a debugging traversal that
// writes a composition tree as indented text: a line per node with its kind, then what the detail flags ask for (tag,
// bounds, transforms, render groups, shapes and their geometry, lights, views). A stream takes the text; without one it
// goes to the debugger's output. Class id 0xbbf93bbe, interface cIPrintCompositionTree 0xdbf9676a.
//
// Standalone shape (docs/standalone-shape.md): the COM director's factory 0xa74890 is hooked and answers ours; every
// other body is reached only through our objects.
#include "gz/cIGZOStream.h"
#include "gz/cRZAutoRefCount.h"
#include "sg/cCompositionTreeReadOnlyTraversalT.h"
#include "sg/SGNodeInterfaces.h"

#include <cstdint>
#include <optional>

namespace nGZSceneGraph {

class cIGeometryNode;
class cIShape;
class cIShapeRefNode;
class cILightRefNode;
class cIViewerRefNodeBase;

// UNKNOWN: the class of the filter slot 18 takes. Its slot 3 is called with each node and the node printed when it
// answers true (0xa74d70); no class with this shape was found in the image, so the names are ours.
class cICompositionTreeNodeFilter : public cIGZUnknown {
public:
    virtual bool Accept(cICompositionTreeNode *node) = 0; // 3
};

class cIPrintCompositionTree : public cICompositionTreeTraversal {
public:
    static constexpr uint32_t kIid = 0xdbf9676a;
    // What is printed besides each node's kind.
    enum Detail : uint32_t {
        kNodeFlags = 1,                // the node's flag word, and the name of each flag that is set
        kAddresses = 2,
        kReferenceCounts = 4,
        kExtensions = 8,               // their type names
        kExtensionDescriptions = 0x10, // and what each says about itself
        kAttributes = 0x20,            // the values of the shape, light and viewer references' array attributes
        kPartitioning = 0x40,
        kRenderGroups = 0x80,
        kTransforms = 0x100,
        kGeometryParts = 0x200,
        kMaterialBindings = 0x400,
        kTags = 0x800,
        kBoneIds = 0x1000,
        kBoundingBoxes = 0x2000,
        kShapeFlags = 0x4000,
        kViews = 0x8000,
        kLights = 0x10000,
        kShapes = 0x20000,
        kGeometryStorage = 0x40000, // the vertex and index bytes of each geometry
        kDefaultDetails = kGeometryStorage | kShapes | kLights | kViews | kShapeFlags | kBoneIds | kTags | kGeometryParts |
                          kRenderGroups,
    };

    virtual void SetStream(cIGZOStream *stream) = 0;                 // 16: counted
    virtual void SetDetails(uint32_t details) = 0;                   // 17: Detail bits
    virtual void SetFilter(cICompositionTreeNodeFilter *filter) = 0; // 18: counted; a node it refuses is not printed (its children are asked)
    virtual uint32_t GetDetails() = 0;                               // 19
};

class cPrintCompositionTree : public cCompositionTreeReadOnlyTraversalT<cIPrintCompositionTree> {
public:
    static constexpr uint32_t kClassId = 0xbbf93bbe;
    static cIGZUnknown *__cdecl Create(); // 0xa74890: the COM director's factory

    cPrintCompositionTree();           // 0xa74770
    ~cPrintCompositionTree() override; // 0xa747e0; deleting 0xa74870 (slot 20)

    bool QueryInterface(uint32_t iid, void **out) override;            // 0: 0xa76d00
    uint32_t Traverse(cICompositionTreeNode *root) override;           // 3: 0xa76ed0, the whole tree and the totals
    // The visits print one node; the answer (no caller reads it) is 0.
    uint32_t Visit(cICompositionTreeNode *node) override;              // 4: 0xa76d70
    uint32_t VisitTransform(cICompositionTreeNode *node) override;     // 5: 0xa771c0
    uint32_t VisitShapeRef(cICompositionTreeNode *node) override;  // 8: 0xa77100, a cIShapeRefNode
    uint32_t VisitLightRef(cICompositionTreeNode *node) override;      // 9: 0xa76df0
    uint32_t VisitViewerRefBase(cICompositionTreeNode *node) override; // 10: 0xa775e0, a cIViewerRefNodeBase
    uint32_t VisitViewerRef(cICompositionTreeNode *node) override; // 11: 0xa77200, a cIViewerRefNode
    uint32_t VisitResource(cICompositionTreeNode *node) override;      // 12: 0xa77080
    uint32_t VisitPartition(cICompositionTreeNode *node) override;     // 13: 0xa77040
    uint32_t VisitScene(cICompositionTreeNode *node) override;         // 14: 0xa770c0
    uint32_t VisitExplicitBound(cICompositionTreeNode *node) override; // 15: 0xa76db0

    void SetStream(cIGZOStream *stream) override { mStream = stream; }                 // 16 (folded 0x4043a0)
    void SetDetails(uint32_t details) override { mDetails = details; }                 // 17 (folded 0x20c6f0)
    void SetFilter(cICompositionTreeNodeFilter *filter) override { mFilter = filter; } // 18: 0xa76d40
    uint32_t GetDetails() override { return mDetails; }                                // 19 (folded 0x1674b0)

private:
    static constexpr uint32_t kNodeKinds = 10; // the node flags 0-9, a kind each (NodeKindName)

    bool Shows(uint32_t details) const { return (mDetails & details) != 0; }
    cIGZOStream &Out() const { return *mStream.Get(); }

    void PrintTree(cICompositionTreeNode *node, int32_t depth); // 0xa74d70
    void NewLine(int32_t extraDepth, bool lineBreak = true);    // 0xa749b0, the indentation too
    void CountNode(cICompositionTreeNode *node);                // 0xa77640

    // What every node has, on its first line and below it (0xa758b0), and its parts.
    void PrintNode(cICompositionTreeNode *node);
    void PrintAddress(cIObjectGraphNode *node);        // 0xa75450
    void PrintReferenceCount(cIObjectGraphNode *node); // 0xa75900
    void PrintTag(cIObjectGraphNode *node);            // 0xa75990
    void PrintExtensions(cIObjectGraphNode *node);     // 0xa74e90
    void PrintBoneId(cICompositionTreeNode *node);     // 0xa74a20
    void PrintBoundingBox(cICompositionTreeNode *node); // 0xa74a80
    void PrintTransforms(cICompositionTreeNode *node); // 0xa75a00
    void PrintTransform(const char *title, const cRigidTransform &transform);
    void PrintNodeFlags(cICompositionTreeNode *node);  // 0xa75340

    void PrintPartitioning(cIBoundedNode *node); // 0xa75ca0
    // 0xa75de0. `tagMatch`: how the node matches layer tags (cIViewerRefNodeBase::GetLayerTagMatch), for the nodes that do.
    void PrintRenderGroups(cIRenderableNode *node, uint32_t lastModifiedFrame, std::optional<uint8_t> tagMatch = {});
    void PrintTagMatch(uint8_t tagMatch);
    // 0xa754e0: the entries of one array attribute and their values.
    void PrintAttributes(cICompositionTreeNode *node, uint32_t attribute, const char *title);
    void PrintAttributeValue(cICompositionTreeNode *node, uint32_t attribute, uint32_t index);

    void PrintLight(cILightRefNode *node);          // 0xa74fe0
    void PrintClearInfo(cIViewerRefNodeBase *node); // 0xa76bc0
    void PrintShapeFlags(cIShapeRefNode *node);     // 0xa74df0

    void PrintShapes(cIShapeRefNode *node); // 0xa76100, with the four below
    void PrintGeometry(cIShape *shape, cIGeometryNode *geometry, int32_t lod, int32_t lodIndex);
    // These two answer the storage of what they print, in bytes (0 unless kGeometryStorage or kGeometryParts asks for it).
    int32_t PrintSubsets(cIShape *shape, cIGeometryNode *geometry);
    int32_t PrintGeometryPart(cIGeometryNode *geometry, uint32_t part);
    void PrintMaterialBindings(cIShape *shape, cIGeometryNode *geometry);
    void PrintSubsetRenderGroups(cIShape *shape, const char *subset, uint8_t tagMatch = 0,
                                 bool showTagMatch = false); // 0xa75f90
    void PrintSize(int32_t bytes, const char *bytesUnit, const char *kilobytesUnit);

    cRZAutoRefCount<cIGZOStream> mStream;                 // +8
    uint32_t mTotalNodes = 0;                             // +0xc
    uint32_t mNodesByKind[kNodeKinds] = {};               // +0x10 (not set by the original until a traversal starts)
    int32_t mDepth = 0;                                   // +0x38: of the node being printed
    uint32_t mDetails = kDefaultDetails;                  // +0x3c
    cRZAutoRefCount<cICompositionTreeNodeFilter> mFilter; // +0x40
};
static_assert(cIPrintCompositionTree::kDefaultDetails == 0x7da80, "what the constructor stores");
static_assert(sizeof(cPrintCompositionTree) == 0x44, "the size the factory allocates");

} // namespace nGZSceneGraph
