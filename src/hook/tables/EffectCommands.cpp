#include "hook/hooks.h"
#include "gz/EffectCommands.h"

namespace {

// The commands' and blocks' virtuals have no rows: only our tables reach them (db/status, in_effect callers).
const HookSpec kHooks[] = {
    {"FUN_a0bf6300", 0xbf6300, 32, 0x1c93b68a, reinterpret_cast<void *>(&RegisterCameraEffectBlocks)},
    {"FUN_a0bf6420", 0xbf6420, 32, 0xd5adf461, reinterpret_cast<void *>(&RegisterCameraGroupCommands)},
    {"FUN_a0bf5f20", 0xbf5f20, 32, 0x0438448a, reinterpret_cast<void *>(&ParseCameraControl)},
    {"FUN_a0bf6ff0", 0xbf6ff0, 32, 0x6b832807, reinterpret_cast<void *>(&RegisterWaterEffectBlock)},
    {"FUN_a0bf70d0", 0xbf70d0, 32, 0xc7bf31e3, reinterpret_cast<void *>(&RegisterWaterGroupCommand)},
    {"FUN_a0bf83e0", 0xbf83e0, 32, 0xf0b2e1c9, reinterpret_cast<void *>(&RegisterScreenEffectBlock)},
    {"FUN_a0bf8480", 0xbf8480, 32, 0x5c5d2081, reinterpret_cast<void *>(&RegisterScreenGroupCommand)},
    {"RegisterModelEffectBlock", 0xbf30b0, 32, 0x804a19bb, reinterpret_cast<void *>(&RegisterModelEffectBlock)},
    {"RegisterSequenceEffectBlock", 0xbf43f0, 32, 0xd3a39dd1, reinterpret_cast<void *>(&RegisterSequenceEffectBlock)},
    {"RegisterLightEffectBlock", 0xbf93d0, 32, 0x8989375a, reinterpret_cast<void *>(&RegisterLightEffectBlock)},
    {"RegisterDecalEffectBlock", 0xbecba0, 32, 0xeeb1c68b, reinterpret_cast<void *>(&RegisterDecalEffectBlock)},
    {"RegisterDecalGroupCommand", 0xbecc40, 32, 0x699e543a, reinterpret_cast<void *>(&RegisterDecalGroupCommand)},
    {"RegisterModelGroupCommand", 0xbf3190, 32, 0xe026148b, reinterpret_cast<void *>(&RegisterModelGroupCommand)},
    {"RegisterSequenceGroupCommand", 0xbf4480, 32, 0xc739e231, reinterpret_cast<void *>(&RegisterSequenceGroupCommand)},
    {"RegisterLightGroupCommand", 0xbf94c0, 32, 0xc7a286f3, reinterpret_cast<void *>(&RegisterLightGroupCommand)},
};
REGISTER_HOOKS(kHooks);

} // namespace
