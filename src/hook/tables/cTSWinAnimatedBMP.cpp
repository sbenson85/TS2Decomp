#include "hook/hooks.h"
#include "ui/cTSWinAnimatedBMP.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinAnimatedBMP_Create", 0x62963d, 32, 0x5c45959f, reinterpret_cast<void *>(&cTSWinAnimatedBMP::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
