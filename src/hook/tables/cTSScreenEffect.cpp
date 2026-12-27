#include "hook/hooks.h"
#include "ts/cTSScreenEffect.h"

namespace {

// Create is the only builder of a screen effect (its one caller is cTSScreenDescription::CreateEffect, ours), so every
// screen effect has our vtables and the slots are ours through them; nothing else needs a hook.
const HookSpec kHooks[] = {
    {"cTSScreenEffect_Create", 0xc09ee0, 32, 0x87dc76c0, &cTSScreenEffect::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
