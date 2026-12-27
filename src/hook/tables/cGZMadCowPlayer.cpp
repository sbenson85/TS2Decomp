#include "hook/hooks.h"
#include "gz/cGZMadCowPlayer.h"

namespace {

// The game's MadCow players are made only here, so everything behind the two factories is unreachable and trapped.
const HookSpec kHooks[] = {
    {"cGZMadCowPlayer_Create", 0xc5a150, 27, 0x3b1daf95, reinterpret_cast<void *>(&cGZMadCowPlayer::Create)},
    {"cGZMadCowPlayerWin_Create", 0xc5a170, 32, 0xbab32ec7, reinterpret_cast<void *>(&cGZMadCowPlayerWin::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
