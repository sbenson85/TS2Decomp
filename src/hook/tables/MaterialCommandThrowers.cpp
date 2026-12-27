#include "hook/hooks.h"
#include "gz/MaterialCommandThrowers.h"

namespace {

const HookSpec kHooks[] = {
    {"nGZSceneGraph_ThrowIfNullTexture", 0xace6b0, 32, 0xea2dfaf5, reinterpret_cast<void *>(&nGZSceneGraph::ThrowIfNullTexture)},
    {"nGZSceneGraph_ThrowIfNullReleasing", 0xace750, 32, 0xf4056c73, reinterpret_cast<void *>(&nGZSceneGraph::ThrowIfNullReleasing)},
};

REGISTER_HOOKS(kHooks);

} // namespace
