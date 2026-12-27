#include "hook/hooks.h"
#include "ui/cTSWinProcSceneGraph.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcSceneGraph_Create", 0x5bdf32, 32, 0x8ce4839d, reinterpret_cast<void *>(&cTSWinProcSceneGraph::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
