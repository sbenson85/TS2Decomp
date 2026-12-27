// The build mode's cheats. The game makes them in the registrar alone, so its hook puts ours in effect.
#include "hook/hooks.h"
#include "ui/BuildModeCheats.h"

namespace {

const HookSpec kHooks[] = {
    {"BuildModeCheats_Register", 0x7744da, 32, 0xbacd549a, reinterpret_cast<void *>(&buildmodecheats::RegisterCheats)},
};
REGISTER_HOOKS(kHooks);

} // namespace
