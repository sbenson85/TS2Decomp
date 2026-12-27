#include "hook/hooks.h"
#include "rz/ServiceGetters.h"

namespace {

// Cached service getters (see rz/ServiceGetters.h). Each replacement is the instantiation with the
// cache global and identifiers of that getter.
const HookSpec kHooks[] = {
    {"FUN_a0b390c0", 0xb390c0, 32, 0x5d8cae23, reinterpret_cast<void *>(static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>))},
    {"FUN_a0b39110", 0xb39110, 32, 0x85cd257f, reinterpret_cast<void *>(static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>))},
    {"FUN_a0b38ea0", 0xb38ea0, 32, 0xf66c20e9, reinterpret_cast<void *>(static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>))},
    {"FUN_a0b38e50", 0xb38e50, 32, 0x8554fd53, reinterpret_cast<void *>(static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10faf78, 0x0c4f252f, 0x2c4f2954>))},
    {"FUN_a0b39070", 0xb39070, 32, 0xcf287302, reinterpret_cast<void *>(static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10faf7c, 0xac6965bc, 0x6c69658c>))},
    {"FUN_a0b38fb0", 0xb38fb0, 32, 0x2cb7337f, reinterpret_cast<void *>(static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10faf80, 0x0dc7057a, 0xcdb467ae>))},
    {"FUN_a0b8bcb0", 0xb8bcb0, 32, 0xc619ce0f, reinterpret_cast<void *>(static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10fc684, 0x056b906e, 0x9af5e924>))},
    {"FUN_a0b9a990", 0xb9a990, 32, 0x5da690b8, reinterpret_cast<void *>(static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10fc6c0, 0x4bcf1bb0, 0x0bcf1b58>))},
    {"FUN_a0b9a940", 0xb9a940, 32, 0x8d7d1989, reinterpret_cast<void *>(static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10fc6bc, 0x056b906e, 0x9af5e924>))},
    {"FUN_a0259c20", 0x259c20, 32, 0xe5ecc469, reinterpret_cast<void *>(static_cast<CachedServiceGetterFn>(&CachedServiceGetter<ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>))},
    // Lane 261201n: the persist resource manager, cached (0x20deb5) and as a fresh reference into a holder (0x20db69).
    {"GetCachedPersistResourceManager", 0x20deb5, 32, 0x5db4b5d1, reinterpret_cast<void *>(&GetCachedPersistResourceManager)},
    {"GetResourceManagerService", 0x20db69, 32, 0xda48a494,
     reinterpret_cast<void *>(&QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>)},
    // Lane 261126e: the common system (holder released out of line) and the effects manager it hands out.
    {"GetCachedCommonSystem", 0xb38f60, 32, 0x1d409ecd, reinterpret_cast<void *>(&GetCachedCommonSystem)},
    {"GetCachedEffectsManager", 0xb39000, 27, 0x87a21a41, reinterpret_cast<void *>(&GetCachedEffectsManager)},
    {"GetCachedRealtimeDebugDisplay", 0x9c5afa, 32, 0x62f97d5c, reinterpret_cast<void *>(&GetCachedRealtimeDebugDisplay)},
    {"GetRealtimeDebugDisplayService", 0x9c5954, 32, 0xf467cb6f, reinterpret_cast<void *>(&QueryServiceInto<kRealtimeDebugDisplayService, kRealtimeDebugDisplayIid>)},
    {"AcquireAudioMusicManager", 0x2365be, 32, 0x2c0420d6, reinterpret_cast<void *>(&AcquireAudioMusicManager)},
};
REGISTER_HOOKS(kHooks);

} // namespace
