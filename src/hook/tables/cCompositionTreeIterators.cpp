#include "hook/hooks.h"
#include "sg/cCompositionTreeNodeImpl.h"

namespace {

const HookSpec kHooks[] = {
    {"nGZSceneGraph_cCompositionTreeNodeImpl_MakeConstTreeIterators", 0xa37fd0, 32, 0x8f34e504, MemberAddress(&nGZSceneGraph::cCompositionTreeNodeImpl::MakeConstTreeIterators)},
    {"nGZSceneGraph_cCompositionTreeNodeImpl_MakeTreeIterators", 0xa37e40, 32, 0xf876c6ca, MemberAddress(&nGZSceneGraph::cCompositionTreeNodeImpl::MakeTreeIterators)},
};
REGISTER_HOOKS(kHooks);

} // namespace
