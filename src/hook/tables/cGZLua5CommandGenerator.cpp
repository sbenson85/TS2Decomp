#include "hook/hooks.h"

#include "gz/cGZLua5CommandGenerator.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZLua5CommandGenerator_Create", 0xc76d90, 32, 0x3078a82d, &cGZLua5CommandGenerator::Create},
};
REGISTER_HOOKS(kHooks);

} // namespace
