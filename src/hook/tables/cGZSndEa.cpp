#include "hook/hooks.h"
#include "gz/cGZSndEa3d.h"

namespace {

// Every sound comes from the two factories, so every sound carries our vtables.
const HookSpec kHooks[] = {
    {"cGZSndEa_Create", 0xb12bcd, 25, 0x2604eca4, reinterpret_cast<void *>(&cGZSndEa::Create)},
    {"cGZSndEa3d_Create", 0xb12bb4, 25, 0x8a4ec45a, reinterpret_cast<void *>(&cGZSndEa3d::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
