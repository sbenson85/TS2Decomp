#include "misc/SmallVirtuals.h"

#include <cstring>
#include <new>
#include <string>
#include <unordered_map>

#include "game/original.h"

// Speed-built small slots (src/misc/SmallVirtuals.h).

uint32_t nGZEvent::cNullEvent::GetEventType() const
{
    return kEventType;
}

nGZEvent::cIEventHeader *nGZEvent::cNullEvent::CloneInto(void *dest) const
{
    return ::new (dest) cNullEvent();
}

uint32_t __fastcall nGZEvent::cNullEventAdapters::GetEventType(const cNullEvent *self)
{
    return self->cNullEvent::GetEventType();
}

nGZEvent::cIEventHeader *__fastcall nGZEvent::cNullEventAdapters::CloneInto(const cNullEvent *self, void *, void *dest)
{
    return self->cNullEvent::CloneInto(dest);
}

uint32_t nTSSG::cTSSGObjectsFilter::Classify(const nGZSceneGraph::cICompositionTreeNode *node)
{
    // The node's flag query is not const (the walk hands its nodes over as const).
    return !const_cast<nGZSceneGraph::cICompositionTreeNode *>(node)->TestFlag(kHiddenFlag);
}

uint32_t nTSSG::cObjectImposterFilter::Classify(const nGZSceneGraph::cICompositionTreeNode *node)
{
    auto *const mutableNode = const_cast<nGZSceneGraph::cICompositionTreeNode *>(node);
    if (!mutableNode || !mutableNode->IsKindOf(nGZSceneGraph::cIResourceNode::kIid)) return kSkipNode;
    return mutableNode->GetTag() == nullptr;
}

uint32_t __fastcall nTSSG::cObjectImposterFilterAdapters::Classify(
    cObjectImposterFilter *self, void *, const nGZSceneGraph::cICompositionTreeNode *node)
{
    return self->cObjectImposterFilter::Classify(node);
}

uint32_t nRZSceneGraph::cBranchNodesIIDFilter::Classify(const nGZSceneGraph::cICompositionTreeNode *node)
{
    return !const_cast<nGZSceneGraph::cICompositionTreeNode *>(node)->IsKindOf(mIID);
}

uint32_t nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter::Classify(const nGZSceneGraph::cICompositionTreeNode *node)
{
    auto *const mutableNode = const_cast<nGZSceneGraph::cICompositionTreeNode *>(node);
    if (mutableNode->TestFlag(mMaskBit)) return kSkipBranch;
    return !mutableNode->IsKindOf(mIID);
}

uint32_t __fastcall nRZSceneGraph::cBranchNodesIIDFilterAdapters::Classify(
    cBranchNodesIIDFilter *self, void *, const nGZSceneGraph::cICompositionTreeNode *node)
{
    return self->cBranchNodesIIDFilter::Classify(node);
}

void __fastcall nRZSceneGraph::cBranchNodesIIDFilterAdapters::Destruct(cBranchNodesIIDFilter *self)
{
    self->cBranchNodesIIDFilter::~cBranchNodesIIDFilter();
}

nRZSceneGraph::cBranchNodesIIDFilter *__fastcall nRZSceneGraph::cBranchNodesIIDFilterAdapters::DeletingDestructor(
    cBranchNodesIIDFilter *self, void *, uint32_t flags)
{
    self->cBranchNodesIIDFilter::~cBranchNodesIIDFilter();
    if (flags & 1) ::operator delete(self, sizeof(cBranchNodesIIDFilter));
    return self;
}

uint32_t __fastcall nRZSceneGraph::cBranchNodesMaskBitAndIIDFilterAdapters::Classify(
    cBranchNodesMaskBitAndIIDFilter *self, void *, const nGZSceneGraph::cICompositionTreeNode *node)
{
    return self->cBranchNodesMaskBitAndIIDFilter::Classify(node);
}

void __fastcall nRZSceneGraph::cBranchNodesMaskBitAndIIDFilterAdapters::Destruct(cBranchNodesMaskBitAndIIDFilter *self)
{
    self->cBranchNodesMaskBitAndIIDFilter::~cBranchNodesMaskBitAndIIDFilter();
}

nRZSceneGraph::cBranchNodesMaskBitAndIIDFilter *__fastcall
nRZSceneGraph::cBranchNodesMaskBitAndIIDFilterAdapters::DeletingDestructor(cBranchNodesMaskBitAndIIDFilter *self, void *,
                                                                          uint32_t flags)
{
    self->cBranchNodesMaskBitAndIIDFilter::~cBranchNodesMaskBitAndIIDFilter();
    if (flags & 1) ::operator delete(self, sizeof(cBranchNodesMaskBitAndIIDFilter));
    return self;
}

// The game's tables for the two filters (the image's 0xe7cf54 / 0xe7cf60 order: Classify, the deleting destructor), what
// ts2_rva_e7cf54 / ts2_rva_e7cf60 stand for in an image-free build (standalone/owned_statics.cpp): the filters still
// built by hand with the image's table (their callers' own inline copies) dispatch through them.
namespace {
template <typename T> const void *Slot(T fn)
{
    static_assert(sizeof(T) == sizeof(void *), "plain function pointers only");
    return reinterpret_cast<const void *>(fn);
}
} // namespace

extern "C" const void *ts2_own_vt_e7cf54[2] = {
    Slot(&nRZSceneGraph::cBranchNodesIIDFilterAdapters::Classify),            // 0 (0xaeacb0)
    Slot(&nRZSceneGraph::cBranchNodesIIDFilterAdapters::DeletingDestructor),  // 1 (0xaea800)
};

extern "C" const void *ts2_own_vt_e7cf60[2] = {
    Slot(&nRZSceneGraph::cBranchNodesMaskBitAndIIDFilterAdapters::Classify),           // 0 (0xaeacd0)
    Slot(&nRZSceneGraph::cBranchNodesMaskBitAndIIDFilterAdapters::DeletingDestructor), // 1 (0xaea820)
};
