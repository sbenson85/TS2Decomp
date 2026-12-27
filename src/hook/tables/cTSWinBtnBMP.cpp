#include "hook/hooks.h"
#include "ui/cTSWinBMP.h"
#include "ui/cTSWinBtn.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinBtn_Create", 0x628905, 32, 0x39a6ff55, reinterpret_cast<void *>(&cTSWinBtn::Create)},
    {"cTSWinBMP_Create", 0x6291e1, 32, 0xcc9c7b92, reinterpret_cast<void *>(&cTSWinBMP::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
