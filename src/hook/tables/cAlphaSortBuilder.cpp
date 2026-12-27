// nGZSceneGraph::cAlphaSortBuilder (lane 261127p): the factory is the only hook; the other bodies are in effect through
// our vtables and our members' calls.
#include "hook/hooks.h"
#include "sg/cAlphaSortBuilder.h"

namespace {

const HookSpec kHooks[] = {
    {"nGZSceneGraph_cAlphaSortBuilder_Create", 0xa92550, 32, 0x91a533a6,
     reinterpret_cast<void *>(&nGZSceneGraph::cAlphaSortBuilder::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
