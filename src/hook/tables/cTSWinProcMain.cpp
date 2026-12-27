#include "hook/hooks.h"
#include "ui/cTSWinProcMain.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcMain_Create", 0x6144be, 32, 0xb51a37fa, reinterpret_cast<void *>(&cTSWinProcMain::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
