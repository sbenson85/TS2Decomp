#include "hook/hooks.h"
#include "sg/cCompositionTreeNodeImpl.h"

namespace {

const HookSpec kHooks[] = {
    {"nGZSceneGraph_cCompositionTreeNodeImpl_CloneInto", 0xa384f0, 32, 0xdf275749, MemberAddress(&nGZSceneGraph::cCompositionTreeNodeImpl::CloneInto)},
};
REGISTER_HOOKS(kHooks);

} // namespace
