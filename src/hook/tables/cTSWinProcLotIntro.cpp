#include "hook/hooks.h"
#include "ui/cTSWinProcLotIntro.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinProcLotIntro_Create", 0x5be7e4, 32, 0x1b9dc9e1, reinterpret_cast<void *>(&cTSWinProcLotIntro::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
