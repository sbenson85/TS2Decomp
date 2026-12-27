#include "hook/hooks.h"
#include "ui/cTSWinSceneGraph.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinSceneGraph_Create", 0x5b9972, 32, 0x0f2bc7ed, reinterpret_cast<void *>(&cTSWinSceneGraph::Create)},
    {"LoadAcceleratorResource", 0x74376f, 32, 0x06faa40d, reinterpret_cast<void *>(&LoadAcceleratorResource)},
    {"UIMakeMoneyString", 0x743c47, 32, 0x7bebd1da, reinterpret_cast<void *>(&UIMakeMoneyString)},
};
REGISTER_HOOKS(kHooks);

} // namespace
