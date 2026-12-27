// nGZSceneGraph::cOptimizedGeometryBuilder (lane 261127k): the factory is the only hook; the other bodies are in effect
// through our vtables, the cGeometryNode helpers 0xa3d110 / 0xa3db00 / 0xa3e200 through their callers.
#include "hook/hooks.h"
#include "sg/cOptimizedGeometryBuilder.h"

namespace {

const HookSpec kHooks[] = {
    {"nGZSceneGraph_cOptimizedGeometryBuilder_Create", 0xa93ee0, 32, 0xe8a30335,
     reinterpret_cast<void *>(&nGZSceneGraph::cOptimizedGeometryBuilder::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
