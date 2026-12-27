// Hooks for nGZSceneGraph::cShaderDynamicRectPreRenderStrategy (src/sg/cShaderDynamicRectPreRenderStrategy.h): the
// factory, which makes ours. The image's constructors, destructor and slot bodies are in effect through it (only the
// factory constructs the class, so only our objects, with our vtable, exist).
#include "hook/hooks.h"
#include "sg/cShaderDynamicRectPreRenderStrategy.h"

using namespace nGZSceneGraph;

namespace {

const HookSpec kHooks[] = {
    {"nGZSceneGraph_cShaderDynamicRectPreRenderStrategy_Create", 0xaa8b30, 32, 0x3ec034da,
     reinterpret_cast<void *>(&cShaderDynamicRectPreRenderStrategy::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
