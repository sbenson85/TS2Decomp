#include "hook/hooks.h"
#include "ui/cTSWinProcGameLoad.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcGameLoad_Create", 0x5c0777, 32, 0xa668c83b, reinterpret_cast<void *>(&cTSWinProcGameLoad::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
