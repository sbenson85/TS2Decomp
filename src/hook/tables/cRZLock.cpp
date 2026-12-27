// cRZLock (lane FD): src/rz/cRZLock.h.
#include "hook/hooks.h"
#include "rz/cRZLock.h"

namespace {

using A = cRZLockAdapters;

const HookSpec kHooks[] = {
    {"cRZLock_Construct", 0x1d8af0, 27, 0x0a0badfb, reinterpret_cast<void *>(&A::Construct)},
    {"cRZLock_vf0", 0x142248, 32, 0x60016cd3, reinterpret_cast<void *>(&A::DeletingDestructor)},
};

} // namespace

REGISTER_HOOKS(kHooks);
