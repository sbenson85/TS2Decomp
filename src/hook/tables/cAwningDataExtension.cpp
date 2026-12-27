#include "hook/hooks.h"
#include "sg/cAwningDataExtension.h"

namespace {

using Adapters = nTSSG::cAwningDataExtensionAdapters;

const HookSpec kHooks[] = {
    {"nTSSG_cAwningDataExtension_DeletingDestruct", 0x3338b0, 32, 0xcfdec97b,
     reinterpret_cast<void *>(&Adapters::DeletingDestruct)},
    {"nTSSG_cAwningDataExtension_QueryInterface", 0x3349f0, 32, 0xe311cdec,
     reinterpret_cast<void *>(&Adapters::QueryInterface)},
    {"nTSSG_cAwningDataExtension_GetData", 0x334380, 25, 0xdf3b14c9, reinterpret_cast<void *>(&Adapters::GetData)},
    {"nTSSG_cAwningDataExtension_SetData", 0x334c10, 29, 0xd86de6bb, reinterpret_cast<void *>(&Adapters::SetData)},
    {"nTSSG_cAwningDataExtension_IsKindOf", 0x335077, 32, 0x6b3df106, reinterpret_cast<void *>(&Adapters::IsKindOf)},
    {"nTSSG_cAwningDataExtension_GetTypeName", 0x3342e2, 14, 0x62621c17,
     reinterpret_cast<void *>(&Adapters::GetTypeName)},
};
REGISTER_HOOKS(kHooks);

} // namespace
