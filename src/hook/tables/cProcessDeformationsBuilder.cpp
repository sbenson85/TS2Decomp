// nGZSceneGraph::cProcessDeformationsBuilder (lane 261127u): the factory is the only hook; the other bodies are in effect
// through our vtables and our members' calls.
#include "hook/hooks.h"
#include "sg/cProcessDeformationsBuilder.h"

namespace {

const HookSpec kHooks[] = {
    {"nGZSceneGraph_cProcessDeformationsBuilder_Create", 0xa8f280, 32, 0x0c1fea0d,
     reinterpret_cast<void *>(&nGZSceneGraph::cProcessDeformationsBuilder::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
