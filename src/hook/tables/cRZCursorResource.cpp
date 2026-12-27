#include "hook/hooks.h"
#include "rz/cRZCursorResource.h"
#include "rz/cRZCursorResourceFactory.h"

namespace {

using ResAdapters = cRZCursorResourceAdapters;
using FactoryAdapters = cRZCursorResourceFactoryAdapters;

const HookSpec kHooks[] = {
    // cRZCursorResource
    {"cRZCursorResource_QueryInterface", 0x9c5060, 32, 0x8b358770, reinterpret_cast<void *>(&ResAdapters::QueryInterface)},
    {"cRZCursorResource_vf12", 0x9c49a0, 32, 0xf4e11aa2, reinterpret_cast<void *>(&ResAdapters::DeletingDestructor)},
    {"cRZCursorResource_GetCursor", 0x9c4ad0, 30, 0x3d1370e0, reinterpret_cast<void *>(&ResAdapters::GetCursor)},
    {"cRZCursorResource_LoadFromSerialRecord", 0x9c4af0, 32, 0x6820f1dc,
     reinterpret_cast<void *>(&ResAdapters::LoadFromSerialRecord)},

    // cRZCursorResourceFactory
    {"cRZCursorResourceFactory_QueryInterface", 0x9c50d0, 32, 0x5ead1c52,
     reinterpret_cast<void *>(&FactoryAdapters::QueryInterface)},
    {"cRZCursorResourceFactory_vf7", 0x9c49f0, 32, 0x994ae525, reinterpret_cast<void *>(&FactoryAdapters::DeletingDestructor)},
    {"cRZCursorResourceFactory_vf9", 0x9c4a10, 32, 0x5d3c4351, reinterpret_cast<void *>(&FactoryAdapters::CreateResource)},
    {"cRZCursorResourceFactory_vf10", 0x9c5110, 32, 0x92fdd0a1, reinterpret_cast<void *>(&FactoryAdapters::ReadRecord)},
    {"cRZCursorResourceFactory_LoadFromSerialRecord", 0x9c4fb0, 32, 0xa18a9ac2,
     reinterpret_cast<void *>(&FactoryAdapters::LoadFromSerialRecord)},
    {"cRZCursorResourceFactory_Create", 0x9b3480, 24, 0x8a82a24d, reinterpret_cast<void *>(&cRZCursorResourceFactory::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
