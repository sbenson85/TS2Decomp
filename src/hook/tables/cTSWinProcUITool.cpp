#include "hook/hooks.h"
#include "ui/cTSWinProcUITool.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcUITool_Create", 0x675df2, 32, 0x403d734f, reinterpret_cast<void *>(&cTSWinProcUITool::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
