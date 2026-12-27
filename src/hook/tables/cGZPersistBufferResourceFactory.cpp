#include "hook/hooks.h"
#include "gz/cGZPersistBufferResourceFactory.h"

namespace {

using Self = cGZPersistBufferResourceFactory;
using Adapters = cGZPersistBufferResourceFactoryAdapters;

const HookSpec kHooks[] = {
    {"cGZPersistBufferResourceFactory_QueryInterface", 0x9b7d00, 32, 0x7b88e666, reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cGZPersistBufferResourceFactory_CreateInstance_2", 0x9b6740, 32, 0x333d5910, reinterpret_cast<void *>(&Adapters::CreateInstanceByType)},
    {"cGZPersistBufferResourceFactory_vf7", 0x9b6650, 32, 0x736a6b79, reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
    {"cGZPersistBufferResourceFactory_vf9", 0x9b6710, 32, 0xa05431a8, reinterpret_cast<void *>(&Adapters::CreateResource)},
    {"cGZPersistBufferResourceFactory_vf10", 0x9b7fa0, 32, 0xcaaae4a2, reinterpret_cast<void *>(&Adapters::ReadRecord)},
    {"cGZPersistBufferResourceFactory_vf16_3", 0x9b6f60, 32, 0xa370d472, reinterpret_cast<void *>(&Adapters::NewBufferFromFile)},
    {"cGZPersistBufferResourceFactory_vf16_5", 0x9b7060, 32, 0xa0373ed2, reinterpret_cast<void *>(&Adapters::NewBufferFromBitmap)},
    {"cGZPersistBufferResourceFactory_vf16_6", 0x9b7280, 32, 0x7ed5e48a, reinterpret_cast<void *>(&Adapters::ReadBuffer)},
    {"cGZPersistBufferResourceFactory_vf16_7", 0x9b7d40, 32, 0xab65c8b5, reinterpret_cast<void *>(&Adapters::WriteBuffer)},
    {"cGZPersistBufferResourceFactory_vf16_8", 0x9b8120, 17, 0x02fb1464, reinterpret_cast<void *>(&Adapters::SetColorType)},
    {"cGZPersistBufferResourceFactory_Create", 0x9b3430, 32, 0x91545445, reinterpret_cast<void *>(&cGZPersistBufferResourceFactory::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
