#include "hook/hooks.h"
#include "ts/cTSBadge.h"

// A Sim's talent badges.
namespace {

const HookSpec kHooks[] = {
    {"cTSBadge_ctor", 0x5b0ca0, 32, 0x8c74fcb9, reinterpret_cast<void *>(&cTSBadgeAdapters::Construct)},
    {"cTSBadge_DeletingDestructor", 0x5b0e80, 32, 0x709a5f8d,
     reinterpret_cast<void *>(&cTSBadgeAdapters::DeletingDestructor)},
    {"cTSBadge_QueryInterface", 0x5b1090, 32, 0xf40be17b, reinterpret_cast<void *>(&cTSBadgeAdapters::QueryInterface)},
    {"cTSBadge_GetName", 0x5b0fc0, 32, 0xd545d365, reinterpret_cast<void *>(&cTSBadgeAdapters::GetName)},
    {"cTSBadge_GetDescription", 0x5b0f90, 32, 0xc2144a18, reinterpret_cast<void *>(&cTSBadgeAdapters::GetDescription)},
    {"cTSBadge_IsEqual", 0x5b0e10, 32, 0xa89252fa, reinterpret_cast<void *>(&cTSBadgeAdapters::IsEqual)},
    {"cTSBadge_IsNotEqual", 0x5b0e60, 19, 0x47ee5bf8, reinterpret_cast<void *>(&cTSBadgeAdapters::IsNotEqual)},
    {"cTSBadge_IsBadgeGuid", 0x5b0ff0, 9, 0x4e276edc, reinterpret_cast<void *>(&cTSBadge::IsBadgeGuid)},
    {"cTSBadge_Create", 0x5b0ef0, 32, 0xa1043eec, reinterpret_cast<void *>(&cTSBadge::Create)},
    {"CollectBadges", 0x54c610, 32, 0x524e8d93, reinterpret_cast<void *>(&CollectBadges)},
    {"CollectBadgesOf", 0x54c7e0, 32, 0xb1d2515c, reinterpret_cast<void *>(&CollectBadgesOf)},
};
REGISTER_HOOKS(kHooks);

} // namespace
