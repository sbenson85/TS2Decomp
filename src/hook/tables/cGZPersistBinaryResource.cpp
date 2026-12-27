#include "gz/cGZPersistBinaryResource.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZPersistBinaryResource_Create", 0x9bec60, 32, 0xa14bd3fa, reinterpret_cast<void *>(&cGZPersistBinaryResource::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
