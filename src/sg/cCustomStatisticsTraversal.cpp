#include "sg/cCustomStatisticsTraversal.h"

#include "ifaces/cTSObject.h"
#include "sg/cGeometryNode.h"
#include "sg/cIGeometryRender.h"
#include "sg/cLightRefNode.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

#include <new>

namespace nTSSG {

namespace {

struct EdithObjectHolder {
    cIGZUnknown *ptr = nullptr;
    ~EdithObjectHolder()
    {
        if (ptr) ptr->Release();
    }
};

} // namespace

// 0x2b5880
cCustomStatisticsTraversal::cCustomStatisticsTraversal()
    : mRefCount(0), mTotal(0), mVisible(0), mDrawn(0), mPeople(0), mPeopleVisible(0), mPeopleDrawn(0),
      mPeopleRendered(0), mShapeRefs(0), mShapes(0), mGeoms(0), mParts(0), mLightRefs(0), mLights(0), mVertices(0)
{
}

// 0x2b5990
cCustomStatisticsTraversal *__cdecl cCustomStatisticsTraversal::Create()
{
    return new cCustomStatisticsTraversal();
}

// slot 0, 0x2b5aa0 (inlines base 0x2b5a60 and folded 0x2b5a30)
bool cCustomStatisticsTraversal::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid != kIid && riid != kCustomTraversalIid && riid != kReadOnlyTraversalIid && riid != kIidUnknown)
        return false;
    *out = this;
    AddRef();
    return true;
}

// slot 2, 0x2b5ae0
uint32_t cCustomStatisticsTraversal::Release()
{
    uint32_t count = --mRefCount;
    if (count == 0) {
        delete this;
        return 0;
    }
    return count;
}

// slot 3, folded 0x2b5c00
uint32_t cCustomStatisticsTraversal::Traverse(nGZSceneGraph::cICompositionTreeNode *node)
{
    node->AcceptReadOnly(this);
    nGZSceneGraph::cChildRange range = node->GetChildrenConst();
    while (range.mCurrent != range.mEnd) {
        Traverse(range.mCurrent);
        range.mCurrent = range.mCurrent->GetNextSiblingConst();
    }
    return 0;
}

// slot 5, folded 0x2b5d40
uint32_t cCustomStatisticsTraversal::VisitTransform(nGZSceneGraph::cICompositionTreeNode *node)
{
    return Visit(node);
}

// slot 6, folded 0x2b5b00
uint32_t cCustomStatisticsTraversal::VisitBounded(nGZSceneGraph::cICompositionTreeNode *node)
{
    return VisitTransform(node);
}

// slot 7, folded 0x1a9f00
uint32_t cCustomStatisticsTraversal::VisitRenderable(nGZSceneGraph::cICompositionTreeNode *node)
{
    return VisitBounded(node);
}

// slot 8, 0x2b5d60
uint32_t cCustomStatisticsTraversal::VisitShapeRef(nGZSceneGraph::cICompositionTreeNode *node)
{
    auto *shapeRef = static_cast<nGZSceneGraph::cIShapeRefNode *>(node);
    ++mShapeRefs;
    mShapes += static_cast<int32_t>(shapeRef->ShapeCount());
    nGZSceneGraph::cShapeRange range = shapeRef->GetShapesConst();
    for (nGZSceneGraph::cIShape **it = range.mFirst; it != range.mEnd; ++it) {
        nGZSceneGraph::cIShape *shape = *it;
        nGZSceneGraph::cShapeLodInfo info{};
        shape->GetRenderInfo(&info);
        mGeoms += static_cast<int32_t>(info.mPartCount);
        auto *geom = static_cast<nGZSceneGraph::cIGeometryNode *>(shape->FirstPartObject());
        if (geom != nullptr) {
            // cIGeometryRender::GetFlags() returns a pointer to the GeometryInfo part count.
            mParts += static_cast<int32_t>(*geom->GetRenderConst()->GetFlags());
            for (uint32_t i = 0; i < *geom->GetRenderConst()->GetFlags(); ++i) {
                mVertices += static_cast<int32_t>(*geom->GetRenderConst()->GetDrawInfo(i));
            }
        }
    }
    return VisitRenderable(node);
}

// slot 9, 0x2b5b20 (VisitLightRef)
uint32_t cCustomStatisticsTraversal::VisitLightRef(nGZSceneGraph::cICompositionTreeNode *node)
{
    auto *lightRef = static_cast<nGZSceneGraph::cILightRefNode *>(node);
    ++mLightRefs;
    if (lightRef->GetLightConst() != nullptr) ++mLights;
    return VisitRenderable(node);
}

// slot 10, folded 0x2b5b10
uint32_t cCustomStatisticsTraversal::VisitViewerRefBase(nGZSceneGraph::cICompositionTreeNode *node)
{
    return VisitRenderable(node);
}

// slot 11, folded 0x1ae2f0
uint32_t cCustomStatisticsTraversal::VisitViewerRef(nGZSceneGraph::cICompositionTreeNode *node)
{
    return VisitViewerRefBase(node);
}

// slot 12, folded 0x2b5d40
uint32_t cCustomStatisticsTraversal::VisitResource(nGZSceneGraph::cICompositionTreeNode *node)
{
    return Visit(node);
}

// slot 13, folded 0x2b5b00
uint32_t cCustomStatisticsTraversal::VisitPartition(nGZSceneGraph::cICompositionTreeNode *node)
{
    return VisitTransform(node);
}

// slot 14, folded 0x2b5d50
uint32_t cCustomStatisticsTraversal::VisitScene(nGZSceneGraph::cICompositionTreeNode *node)
{
    return VisitPartition(node);
}

// slot 15, folded 0x1a9f00
uint32_t cCustomStatisticsTraversal::VisitExplicitBound(nGZSceneGraph::cICompositionTreeNode *node)
{
    return VisitBounded(node);
}

// slot 16, 0x2b5b50
void cCustomStatisticsTraversal::VisitObject(cIObject *node)
{
    EdithObjectHolder owner;
    ++mTotal;
    void *rawOwner = nullptr;
    if (static_cast<cIEdithObjectAggregate *>(node)->QueryEdithObject(kEdithObjectIid, &rawOwner)) {
        owner.ptr = static_cast<cIGZUnknown *>(rawOwner);
        if (static_cast<int16_t>(As<ifaces::cTSObject>(owner.ptr)->GetAttribute(kDrawnAttributeIndex)) == 1) ++mDrawn;
    }
    if (node->GetAllOptionsShown() != 0) ++mVisible;
    VisitBounded(node);
}

// slot 17, 0x2b5c80
void cCustomStatisticsTraversal::VisitPerson(cIPerson *node)
{
    EdithObjectHolder owner;
    ++mPeople;
    void *rawOwner = nullptr;
    if (static_cast<cIEdithObjectAggregate *>(node)->QueryEdithObject(kEdithObjectIid, &rawOwner)) {
        owner.ptr = static_cast<cIGZUnknown *>(rawOwner);
        if (static_cast<int16_t>(As<ifaces::cTSObject>(owner.ptr)->GetAttribute(kDrawnAttributeIndex)) == 1)
            ++mPeopleDrawn;
    }
    if (node->GetAllOptionsShown() != 0) ++mPeopleVisible;
    if (node->IsRendered()) ++mPeopleRendered;
    VisitObject(node);
}

// slot 18, 0x2b59c0
void cCustomStatisticsTraversal::Count(nGZSceneGraph::cICompositionTreeNode *root)
{
    mTotal = 0;
    mVisible = 0;
    mDrawn = 0;
    mPeople = 0;
    mPeopleVisible = 0;
    mPeopleDrawn = 0;
    mPeopleRendered = 0;
    mShapeRefs = 0;
    mShapes = 0;
    mGeoms = 0;
    mParts = 0;
    mLightRefs = 0;
    mLights = 0;
    mVertices = 0;
    Traverse(root);
}

// slot 33, 0x2b5970
cCustomStatisticsTraversal *cCustomStatisticsTraversal::DeletingDestructor(uint32_t flags)
{
    this->cCustomStatisticsTraversal::~cCustomStatisticsTraversal();
    if (flags & 1) ::operator delete(this, sizeof(*this));
    return this;
}

cCustomStatisticsTraversal *__fastcall cCustomStatisticsTraversalAdapters::Construct(cCustomStatisticsTraversal *self,
                                                                                     void *)
{
    return ::new (self) cCustomStatisticsTraversal();
}

bool __fastcall cCustomStatisticsTraversalAdapters::QueryInterface(cCustomStatisticsTraversal *self, void *,
                                                                   uint32_t riid, void **out)
{
    return self->cCustomStatisticsTraversal::QueryInterface(riid, out);
}

uint32_t __fastcall cCustomStatisticsTraversalAdapters::Release(cCustomStatisticsTraversal *self, void *)
{
    return self->cCustomStatisticsTraversal::Release();
}

// Adapter for slot 8 (0x2b5d60).
uint32_t __fastcall cCustomStatisticsTraversalAdapters::VisitShapeRef(cCustomStatisticsTraversal *self, void *,
                                                                      nGZSceneGraph::cICompositionTreeNode *node)
{
    return self->cCustomStatisticsTraversal::VisitShapeRef(node);
}

uint32_t __fastcall cCustomStatisticsTraversalAdapters::VisitLightRef(cCustomStatisticsTraversal *self, void *,
                                                                      nGZSceneGraph::cICompositionTreeNode *node)
{
    return self->cCustomStatisticsTraversal::VisitLightRef(node);
}

void __fastcall cCustomStatisticsTraversalAdapters::VisitObject(cCustomStatisticsTraversal *self, void *,
                                                                cIObject *node)
{
    self->cCustomStatisticsTraversal::VisitObject(node);
}

void __fastcall cCustomStatisticsTraversalAdapters::VisitPerson(cCustomStatisticsTraversal *self, void *,
                                                                cIPerson *node)
{
    self->cCustomStatisticsTraversal::VisitPerson(node);
}

void __fastcall cCustomStatisticsTraversalAdapters::Count(cCustomStatisticsTraversal *self, void *,
                                                          nGZSceneGraph::cICompositionTreeNode *root)
{
    self->cCustomStatisticsTraversal::Count(root);
}

cCustomStatisticsTraversal *__fastcall cCustomStatisticsTraversalAdapters::DeletingDestructor(
    cCustomStatisticsTraversal *self, void *, uint32_t flags)
{
    return self->cCustomStatisticsTraversal::DeletingDestructor(flags);
}

} // namespace nTSSG

namespace nTSCommon {

void cCustomStatisticsTraversal::CheckLayout()
{
    static_assert(offsetof(cCustomStatisticsTraversal, mRefCount) == 0x04);
    static_assert(offsetof(cCustomStatisticsTraversal, mCounts) == 0x08);
    static_assert(offsetof(cCustomStatisticsTraversal, mCounts.mVertices) == 0x20);
}

cCustomStatisticsTraversal::cCustomStatisticsTraversal() = default;
cCustomStatisticsTraversal::~cCustomStatisticsTraversal() = default;

cICustomStatisticsTraversal *__cdecl cCustomStatisticsTraversal::Create()
{
    return new cCustomStatisticsTraversal;
}

bool cCustomStatisticsTraversal::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != kIid) return Base::QueryInterface(riid, out);
    *out = static_cast<cICustomStatisticsTraversal *>(this);
    AddRef();
    return true;
}

uint32_t cCustomStatisticsTraversal::VisitShapeRef(nGZSceneGraph::cICompositionTreeNode *node)
{
    auto *const shapeRef = static_cast<nGZSceneGraph::cIShapeRefNode *>(node);
    ++mCounts.mShapeRefs;
    mCounts.mShapes += static_cast<int32_t>(shapeRef->ShapeCount());
    const nGZSceneGraph::cShapeRange shapes = shapeRef->GetShapesConst();
    for (auto *shape = shapes.mFirst; shape != shapes.mEnd; ++shape) {
        nGZSceneGraph::cShapeLodInfo info{};
        (*shape)->GetRenderInfo(&info);
        mCounts.mGeoms += static_cast<int32_t>(info.mPartCount);
        auto *const geometry = static_cast<nGZSceneGraph::cIGeometryNode *>((*shape)->FirstPartObject());
        if (!geometry) continue;
        // GetFlags points at the part count, GetDrawInfo at a part's vertex count.
        const uint32_t parts = *geometry->GetRenderConst()->GetFlags();
        mCounts.mParts += static_cast<int32_t>(parts);
        for (uint32_t i = 0; i < parts; ++i)
            mCounts.mVertices += static_cast<int32_t>(*geometry->GetRenderConst()->GetDrawInfo(i));
    }
    return Base::VisitShapeRef(node);
}

uint32_t cCustomStatisticsTraversal::VisitLightRef(nGZSceneGraph::cICompositionTreeNode *node)
{
    ++mCounts.mLightRefs;
    if (static_cast<nGZSceneGraph::cILightRefNode *>(node)->GetLightConst()) ++mCounts.mLights;
    return Base::VisitLightRef(node);
}

void cCustomStatisticsTraversal::Count(nGZSceneGraph::cICompositionTreeNode *root)
{
    mCounts = {};
    Traverse(root);
}

} // namespace nTSCommon
