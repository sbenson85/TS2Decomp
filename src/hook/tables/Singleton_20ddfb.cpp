#include "hook/hooks.h"
#include "rz/Singleton_20ddfb.h"

namespace {

const HookSpec kHooks[] = {
    {"Singleton_20ddfb_GetService", 0x1427b5, 6, 0xb9be616a, reinterpret_cast<void *>(&RZFramework)},
    {"ScopedRef_ReleaseObject", 0x1cbd79, 32, 0x0dee69db, MemberAddress(&ScopedRef::ReleaseObject)},
    {"ScopedRef_AcquireFromService", 0x20dc91, 32, 0x8d17888c, MemberAddress(&ScopedRef::AcquireFromService)},
    {"ScopedRef_AcquireLanguageManagerRef", 0x20db44, 32, 0xd6536dd7, MemberAddress(&ScopedRef::AcquireLanguageManagerRef)},
    {"Singleton_20ddfb_Get", 0x20ddfb, 32, 0xd10f39cd, reinterpret_cast<void *>(&TSGlobals)},
    {"Singleton_20ddfb_CachedRouteManager", 0x20dee0, 27, 0xcfccd329, reinterpret_cast<void *>(&CachedRouteManager)},
    {"Singleton_20ddfb_GetCachedCatalog", 0x20ddbf, 27, 0xc7c03a80, reinterpret_cast<void *>(&GetCachedCatalog)},
};
REGISTER_HOOKS(kHooks);

} // namespace
