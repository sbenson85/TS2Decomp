#include "gz/cGZPersistBinaryResourceFactory.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZPersistBinaryResourceFactory_Construct", 0x9beb30, 18, 0x23a367c9,
     reinterpret_cast<void *>(&cGZPersistBinaryResourceFactoryAdapters::Construct)},
    {"cGZPersistBinaryResourceFactory_Create", 0x9b3050, 24, 0x3d35f2f0, reinterpret_cast<void *>(&cGZPersistBinaryResourceFactory::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
