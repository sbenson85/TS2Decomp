#include "hook/hooks.h"
#include "ui/cTSWinReiaPlayer.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSWinReiaPlayer_Create", 0x74107c, 32, 0x7d98ba67, reinterpret_cast<void *>(&cTSWinReiaPlayer::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
