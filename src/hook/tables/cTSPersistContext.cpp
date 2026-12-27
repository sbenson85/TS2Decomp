#include "hook/hooks.h"
#include "ts/cTSPersistContext.h"

namespace {

using Adapters = cTSPersistContextAdapters;

const HookSpec kHooks[] = {
    {"cTSPersistContext_vf9", 0x1fac50, 32, 0x04ae934e, reinterpret_cast<void *>(&Adapters::RemoveGroup)},
    {"cTSPersistContext_QueryInterface", 0x1fabb0, 32, 0xea944a4d, reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"cTSPersistContext_vf3", 0x1faaa0, 32, 0xcf676142, reinterpret_cast<void *>(&Adapters::GetResource)},
    {"cTSPersistContext_vf4", 0x1fa720, 32, 0x0d9ab751, reinterpret_cast<void *>(&Adapters::AddResource)},
    {"cTSPersistContext_vf5", 0x1fabf0, 32, 0xbcfa6eeb, reinterpret_cast<void *>(&Adapters::RemoveResource)},
    {"cTSPersistContext_vf6", 0x1fab80, 32, 0x8393fdf1, reinterpret_cast<void *>(&Adapters::DeleteResource)},
    {"cTSPersistContext_vf7", 0x1faa00, 32, 0xb6361f5e, reinterpret_cast<void *>(&Adapters::FindIndexedResource)},
    {"cTSPersistContext_vf8", 0x1faa60, 32, 0x00f1850c, reinterpret_cast<void *>(&Adapters::HasResource)},
    {"cTSPersistContext_vf10", 0x1faf50, 32, 0xb6361f5e, reinterpret_cast<void *>(&Adapters::SetDirty)},
    {"cTSPersistContext_vf11", 0x1fa990, 32, 0xb6361f5e, reinterpret_cast<void *>(&Adapters::GetDirty)},
    {"cTSPersistContext_vf12", 0x1faf00, 32, 0xb6361f5e, reinterpret_cast<void *>(&Adapters::SetMask)},
    {"cTSPersistContext_vf13", 0x1fa940, 32, 0xb6361f5e, reinterpret_cast<void *>(&Adapters::GetMask)},
    {"cTSPersistContext_vf14", 0x1fad60, 32, 0xd134b173, reinterpret_cast<void *>(&Adapters::Save)},
    {"cTSPersistContext_vf15", 0x1fa7f0, 32, 0x947ff3f5, reinterpret_cast<void *>(&Adapters::Clear)},
    {"cTSPersistContext_vf16", 0x1fafb0, 32, 0x61c320ba, reinterpret_cast<void *>(&Adapters::ReleaseResources)},
    {"FUN_a01fa6e0", 0x1fa6e0, 32, 0xb3d6f9c3, reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
