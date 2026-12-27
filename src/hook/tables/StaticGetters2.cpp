#include "hook/hooks.h"
#include "rz/StaticGetters2.h"

namespace {

// 0x20df6f is also patched by TS2-Extender (GetNodeTextInputField, at 0x20df74); native mod DLLs are
// no longer a compatibility target (CLAUDE.md), so it's hooked like any other.
const HookSpec kHooks[] = {
    {"FUN_a020df6f", 0x20df6f, 32, 0xd5dde591, reinterpret_cast<void *>(&GetCachedSingletonC)},
    {"StaticGetters2_AcquireServiceRefB", 0x20dcb6, 32, 0xa3f12b81, MemberAddress(&ScopedRef::AcquireServiceRefB)},
    {"StaticGetters2_AcquireServiceRefC", 0x20dd00, 32, 0xd9b115fd, MemberAddress(&ScopedRef::AcquireServiceRefC)},
    {"StaticGetters2_GetCachedSingletonB", 0x20de51, 32, 0x3c2b3b29, reinterpret_cast<void *>(&GetCachedSingletonB)},
    {"StaticGetters2_GetCachedSlot23", 0x20dde0, 27, 0xb8459f02, reinterpret_cast<void *>(&GetGameStateController)},
    {"StaticGetters2_AcquirePaintingServiceRef", 0x20dd25, 32, 0x2c15fce8, MemberAddress(&ScopedRef::AcquirePaintingServiceRef)},
    {"StaticGetters2_GetCachedPaintingService", 0x20e006, 32, 0x26066333, reinterpret_cast<void *>(&GetCachedPaintingService)},
    {"StaticGetters2_AcquireUIServiceManagerRef", 0x20dd4a, 32, 0x1e379e0c, MemberAddress(&ScopedRef::AcquireUIServiceManagerRef)},
    {"StaticGetters2_GetUIServiceManager", 0x20e031, 32, 0x5fb4b6c3, reinterpret_cast<void *>(&GetUIServiceManager)},
    {"StaticGetters2_AcquireSceneGraphSystemRef", 0x20dc6c, 32, 0x521828f4, MemberAddress(&ScopedRef::AcquireSceneGraphSystemRef)},
    {"StaticGetters2_GetCachedSceneGraphSystem", 0x20df26, 32, 0xd51ebe20, reinterpret_cast<void *>(&GetCachedSceneGraphSystem)},
    {"StaticGetters2_GetCachedTextureManager", 0x20dfb5, 27, 0x69bc53a4, reinterpret_cast<void *>(&GetCachedTextureManager)},
    {"StaticGetters2_GetCachedSimulator", 0x20df9a, 27, 0xcf75eb29, reinterpret_cast<void *>(&GetCachedSimulator)},
    {"StaticGetters2_GetCachedObjectB", 0xaeb820, 32, 0x87a98565, reinterpret_cast<void *>(&GetCachedObjectB)},
    {"StaticGetters2_ServiceCellGetText", 0xaeb800, 19, 0x80d2585e, MemberAddress(&ServiceCell::GetText)},
    {"StaticGetters2_ServiceCellConstructFrom", 0xaeb710, 29, 0x151ce8e7, MemberAddress(&ServiceCell::ConstructFrom)},
    {"StaticGetters2_ServiceCellConstructCopy", 0xaeb6f0, 31, 0xbbb4595a, MemberAddress(&ServiceCell::ConstructCopy)},
    {"StaticGetters2_ServiceCellOpen", 0xaeb730, 32, 0xbdb31004, MemberAddress(&ServiceCell::Open)},
    {"StaticGetters2_ServiceCellAssign", 0xaeb790, 32, 0x27fa2719, MemberAddress(&ServiceCell::Assign)},
    {"StaticGetters2_ServiceCellReset", 0xaeb7e0, 30, 0x3827cfa5, MemberAddress(&ServiceCell::Reset)},
    {"StaticGetters2_ServiceCellClose", 0xaeb760, 32, 0x4c0e615e, MemberAddress(&ServiceCell::Close)},
};
REGISTER_HOOKS(kHooks);

} // namespace
