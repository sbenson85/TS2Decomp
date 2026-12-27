#include "hook/hooks.h"
#include "rz/cRZStringResourceFactory.h"

namespace {

using FactoryAdapters = cRZStringResourceFactoryAdapters;

const HookSpec kHooks[] = {
    {"cRZStringResourceFactory_vf9", 0x9b6330, 32, 0x5499161e, reinterpret_cast<void *>(&FactoryAdapters::CreateResource)},
    {"cRZStringResourceFactory_vf10", 0x9b6400, 32, 0x0e652c2c, reinterpret_cast<void *>(&FactoryAdapters::ReadRecord)},
    {"cRZStringResourceFactory_vf11", 0x9b6450, 32, 0x0e652c2c, reinterpret_cast<void *>(&FactoryAdapters::WriteRecord)},
    {"cRZStringResourceFactory_Create", 0x9b3140, 32, 0xf5282bfa, reinterpret_cast<void *>(&cRZStringResourceFactory::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
