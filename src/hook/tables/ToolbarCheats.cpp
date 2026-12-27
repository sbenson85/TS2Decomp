// The user interface's cheats. The game makes them in the registrar alone, so its hook puts ours in effect; two of the
// questions about Sims have callers in the original elsewhere.
#include "hook/hooks.h"
#include "ui/ToolbarCheats.h"

namespace {

const HookSpec kHooks[] = {
    {"ToolbarCheats_Register", 0x7731f6, 32, 0x61c01bc1, reinterpret_cast<void *>(&toolbarcheats::RegisterCheats)},
    {"ToolbarCheats_GetPersonName", 0x54a670, 32, 0xdd76f638, reinterpret_cast<void *>(&toolbarcheats::GetPersonName)},
    {"ToolbarCheats_IsWorkOutfitKey", 0x54d830, 27, 0x3e0f4274, reinterpret_cast<void *>(&toolbarcheats::IsWorkOutfitKey)},
};
REGISTER_HOOKS(kHooks);

} // namespace
