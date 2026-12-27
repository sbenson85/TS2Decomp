#pragma once
// Two classes of this name:
// - nTSSG::cCustomStatisticsTraversal (COM 0xfa2e6efa, vtable 0xdb3c0c, 0x40 bytes): scene-graph read-only traversal that
//   counts objects, people, shapes, geometries, parts, lights, and vertices.
// - nTSCommon::cCustomStatisticsTraversal (COM 0x2ba6a6fc, vtable 0xeb8b7c, 0x24 bytes): the same without the objects and
//   people. Lane 261226i.
#include "sg/SceneStatisticsInterfaces.h"
#include "sg/cCompositionTreeReadOnlyTraversalT.h"
#include "sg/cIPerson.h"
#include "sg/cObject.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

class cCustomStatisticsTraversal : public cICustomStatisticsTraversal {
public:
    static constexpr uint32_t kVTable = 0xdb3c0c;
    static constexpr uint32_t kClassId = 0xfa2e6efa;
    static constexpr uint32_t kIidUnknown = 1;
    static constexpr uint32_t kReadOnlyTraversalIid = 0x0518693b;
    static constexpr uint32_t kCustomTraversalIid = 0x5a355ad5;
    static constexpr uint32_t kEdithObjectIid = 0x9b25d761;
    static constexpr uint32_t kDrawnAttributeIndex = 0x38;
    static constexpr uint32_t kSize = 0x40;

    cCustomStatisticsTraversal();                        // 0x2b5880
    static cCustomStatisticsTraversal *__cdecl Create(); // 0x2b5990 (COM 0xfa2e6efa)

    // cIGZUnknown (slots 0-2)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x2b5aa0
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, 0x2b5ae0

    // cICompositionTreeTraversal (slots 3-15)
    uint32_t Traverse(nGZSceneGraph::cICompositionTreeNode *node) override;          // slot 3, folded 0x2b5c00
    uint32_t Visit(nGZSceneGraph::cICompositionTreeNode *) override { return 0; }    // slot 4, folded 0x300a0
    uint32_t VisitTransform(nGZSceneGraph::cICompositionTreeNode *node) override;    // slot 5, folded 0x2b5d40
    // 6, 7, 10 and 11 visit the node as the kind it derives from.
    uint32_t VisitBounded(nGZSceneGraph::cICompositionTreeNode *node) override;  // slot 6, folded 0x2b5b00 -> VisitTransform
    uint32_t VisitRenderable(nGZSceneGraph::cICompositionTreeNode *node) override;  // slot 7, folded 0x1a9f00 -> slot 6
    uint32_t VisitShapeRef(nGZSceneGraph::cICompositionTreeNode *node) override;  // slot 8, 0x2b5d60
    uint32_t VisitLightRef(nGZSceneGraph::cICompositionTreeNode *node) override;      // slot 9, 0x2b5b20
    uint32_t VisitViewerRefBase(nGZSceneGraph::cICompositionTreeNode *node) override; // slot 10, folded 0x2b5b10 -> slot 7
    uint32_t VisitViewerRef(nGZSceneGraph::cICompositionTreeNode *node) override; // slot 11, folded 0x1ae2f0 -> slot 10
    uint32_t VisitResource(nGZSceneGraph::cICompositionTreeNode *node) override;     // slot 12, folded 0x2b5d40
    uint32_t VisitPartition(nGZSceneGraph::cICompositionTreeNode *node) override;    // slot 13, folded 0x2b5b00
    uint32_t VisitScene(nGZSceneGraph::cICompositionTreeNode *node) override;        // slot 14, folded 0x2b5d50
    uint32_t VisitExplicitBound(nGZSceneGraph::cICompositionTreeNode *node) override; // slot 15, folded 0x1a9f00

    // cICustomStatisticsTraversal (slots 16-32)
    void VisitObject(cIObject *node) override;                       // slot 16, 0x2b5b50
    void VisitPerson(cIPerson *node) override;                       // slot 17, 0x2b5c80
    void Count(nGZSceneGraph::cICompositionTreeNode *root) override; // slot 18, 0x2b59c0
    int32_t Total() override { return mTotal; }                      // slot 19
    int32_t Visible() override { return mVisible; }                  // slot 20
    int32_t Drawn() override { return mDrawn; }                      // slot 21
    int32_t People() override { return mPeople; }                    // slot 22
    int32_t PeopleVisible() override { return mPeopleVisible; }      // slot 23
    int32_t PeopleDrawn() override { return mPeopleDrawn; }          // slot 24
    int32_t PeopleRendered() override { return mPeopleRendered; }    // slot 25
    int32_t ShapeRefs() override { return mShapeRefs; }              // slot 26
    int32_t Shapes() override { return mShapes; }                    // slot 27
    int32_t Geoms() override { return mGeoms; }                      // slot 28
    int32_t Parts() override { return mParts; }                      // slot 29
    int32_t LightRefs() override { return mLightRefs; }              // slot 30
    int32_t Lights() override { return mLights; }                    // slot 31
    int32_t Vertices() override { return mVertices; }                // slot 32

    virtual ~cCustomStatisticsTraversal() = default; // slot 33, 0x2b5970

    cCustomStatisticsTraversal *DeletingDestructor(uint32_t flags); // scalar deleting destructor helper for 0x2b5970 hook

    uint32_t mRefCount;      // +0x04
    int32_t mTotal;          // +0x08
    int32_t mVisible;        // +0x0c
    int32_t mDrawn;          // +0x10
    int32_t mPeople;         // +0x14
    int32_t mPeopleVisible;  // +0x18
    int32_t mPeopleDrawn;    // +0x1c
    int32_t mPeopleRendered; // +0x20
    int32_t mShapeRefs;      // +0x24
    int32_t mShapes;         // +0x28
    int32_t mGeoms;          // +0x2c
    int32_t mParts;          // +0x30
    int32_t mLightRefs;      // +0x34
    int32_t mLights;         // +0x38
    int32_t mVertices;       // +0x3c
};

static_assert(sizeof(cCustomStatisticsTraversal) == cCustomStatisticsTraversal::kSize,
              "cCustomStatisticsTraversal size");
static_assert(offsetof(cCustomStatisticsTraversal, mRefCount) == 0x04, "mRefCount offset");
static_assert(offsetof(cCustomStatisticsTraversal, mTotal) == 0x08, "mTotal offset");
static_assert(offsetof(cCustomStatisticsTraversal, mVertices) == 0x3c, "mVertices offset");

struct cCustomStatisticsTraversalAdapters {
    static cCustomStatisticsTraversal *__fastcall Construct(cCustomStatisticsTraversal *self, void *);
    static bool __fastcall QueryInterface(cCustomStatisticsTraversal *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(cCustomStatisticsTraversal *self, void *);
    // Hook adapter for slot 8 (0x2b5d60), which overrides cICompositionTreeTraversal::VisitShapeRef for cIShapeRefNode.
    static uint32_t __fastcall VisitShapeRef(cCustomStatisticsTraversal *self, void *,
                                             nGZSceneGraph::cICompositionTreeNode *node);
    static uint32_t __fastcall VisitLightRef(cCustomStatisticsTraversal *self, void *,
                                             nGZSceneGraph::cICompositionTreeNode *node);
    static void __fastcall VisitObject(cCustomStatisticsTraversal *self, void *, cIObject *node);
    static void __fastcall VisitPerson(cCustomStatisticsTraversal *self, void *, cIPerson *node);
    static void __fastcall Count(cCustomStatisticsTraversal *self, void *,
                                 nGZSceneGraph::cICompositionTreeNode *root);
    static cCustomStatisticsTraversal *__fastcall DeletingDestructor(cCustomStatisticsTraversal *self, void *,
                                                                     uint32_t flags);
};

} // namespace nTSSG

namespace nTSCommon {

// nTSCommon::cICustomStatisticsTraversal (interface id 0x2ba6a6f2). Slots 17-23 read the counts of the last Count.
class cICustomStatisticsTraversal : public nGZSceneGraph::cICompositionTreeTraversal {
public:
    static constexpr uint32_t kIid = 0x2ba6a6f2;

    virtual void Count(nGZSceneGraph::cICompositionTreeNode *root) = 0; // 16: from zero, the whole tree under root
    virtual int32_t ShapeRefs() = 0;                                    // 17
    virtual int32_t Shapes() = 0;                                       // 18
    virtual int32_t Geoms() = 0;                                        // 19
    virtual int32_t Parts() = 0;                                        // 20
    virtual int32_t LightRefs() = 0;                                    // 21
    virtual int32_t Lights() = 0;                                       // 22
    virtual int32_t Vertices() = 0;                                     // 23
};

// Made only by the class factory 0xcc4b30, and its table is stored by its constructor and destructor alone: every slot is
// ours in effect through the factory. No code in the image asks for the class.
class cCustomStatisticsTraversal : public nGZSceneGraph::cCompositionTreeReadOnlyTraversalT<cICustomStatisticsTraversal> {
public:
    static constexpr uint32_t kVTable = 0xeb8b7c; // the game's
    static constexpr uint32_t kClassId = 0x2ba6a6fc;

    static cICustomStatisticsTraversal *__cdecl Create(); // 0xcc4b30

    cCustomStatisticsTraversal();           // 0xcc4a80
    ~cCustomStatisticsTraversal() override; // 24: 0xcc4ae0; deleting 0xcc4b10

    bool QueryInterface(uint32_t riid, void **out) override; // 0, 0xcc4ba0

    uint32_t VisitShapeRef(nGZSceneGraph::cICompositionTreeNode *node) override; // 8, 0xcc4c30: a shape reference
    uint32_t VisitLightRef(nGZSceneGraph::cICompositionTreeNode *node) override;     // 9, 0xcc4c00

    void Count(nGZSceneGraph::cICompositionTreeNode *root) override; // 16, 0xcc4b60
    int32_t ShapeRefs() override { return mCounts.mShapeRefs; }      // 17 (folded 0x46390)
    int32_t Shapes() override { return mCounts.mShapes; }            // 18 (folded 0x145770)
    int32_t Geoms() override { return mCounts.mGeoms; }              // 19 (folded 0x149cf0)
    int32_t Parts() override { return mCounts.mParts; }              // 20 (folded 0x149d00)
    int32_t LightRefs() override { return mCounts.mLightRefs; }      // 21 (folded 0x148ba0)
    int32_t Lights() override { return mCounts.mLights; }            // 22 (folded 0x147d00)
    int32_t Vertices() override { return mCounts.mVertices; }        // 23 (folded 0x15e550)

private:
    using Base = nGZSceneGraph::cCompositionTreeReadOnlyTraversalT<cICustomStatisticsTraversal>;

    struct Counts {
        int32_t mShapeRefs = 0; // +8
        int32_t mShapes = 0;    // +0xc
        int32_t mGeoms = 0;     // +0x10
        int32_t mParts = 0;     // +0x14
        int32_t mLightRefs = 0; // +0x18
        int32_t mLights = 0;    // +0x1c
        int32_t mVertices = 0;  // +0x20
    } mCounts;

    static void CheckLayout();
};
static_assert(sizeof(cCustomStatisticsTraversal) == 0x24, "what its deleting destructor frees");

} // namespace nTSCommon
