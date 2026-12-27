#include "hook/hooks.h"
#include "ts/cTSEffectsResourceFactory.h"

namespace {

using A = cTSEffectsResourceFactoryAdapters;

const HookSpec kHooks[] = {
    {"cTSEffectsResourceFactory_Create", 0xbd2ff0, 32, 0xb6d1f865, reinterpret_cast<void *>(&cTSEffectsResourceFactory::Create)},
    {"cTSEffectsResourceFactory_Construct", 0xbd2c50, 24, 0x724c1d57, reinterpret_cast<void *>(&A::Construct)},
    {"cTSEffectsResourceFactory_Destruct", 0xbd2e30, 11, 0xae7978b0, reinterpret_cast<void *>(&A::Destruct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
