#include "hook/hooks.h"
#include "simantics/GscObjectFlags.h"

namespace {

const HookSpec kHooks[] = {
    {"gscflags_ObjectFlags", 0x57d860, 32, 0x14306610, reinterpret_cast<void *>(&gscflags::GscObjectFlagsAdapters::ObjectFlags)},
    {"gscflags_LoadSimOutfit", 0x54ac80, 32, 0xaed7e3b3, reinterpret_cast<void *>(&gscflags::LoadSimOutfit)},
    {"RZAutoRef_ConstructVirtualBase", 0x57c290, 32, 0x3910093c, reinterpret_cast<void *>(&gscflags::GscObjectFlagsAdapters::ConstructVirtualBaseRef)},
    {"RefHolder_Construct", 0x57c2f0, 32, 0xa908fc30, reinterpret_cast<void *>(&gscflags::GscObjectFlagsAdapters::ConstructRefHolder)},
    {"HolderGet", 0x57cc80, 16, 0x1f900f31, reinterpret_cast<void *>(&gscflags::GscObjectFlagsAdapters::HolderGet)},
    {"ResourceKeysDiffer", 0x500450, 32, 0xb2b15492, reinterpret_cast<void *>(&gscflags::GscObjectFlagsAdapters::ResourceKeysDiffer)},
    {"GZServiceAllocator_Deallocate", 0x5a9ab0, 32, 0xc85aa727, reinterpret_cast<void *>(&gscflags::GscObjectFlagsAdapters::DeallocateViaAllocatorService)},
};
REGISTER_HOOKS(kHooks);

} // namespace
