#pragma once
#include "game/game.h"
#include "game/owned.h"
#include "game/vtable.h" // not used here any more; several includers outside src/rz still reach VirtualCall through it
#include "gz/cIGZFrameWork.h"
#include "rz/Singleton_20ddfb.h"

#include <cstdint>

// Cached service getters. Each one returns a game global that caches an object from the service
// object (RZFramework, game global 0x10c9378). Eight getters of this shape exist (RVAs
// 0xb390c0, 0xb39110, 0xb38ea0, 0xb38e50, 0xb38fb0, 0xb8bcb0, 0xb9a990, 0xb9a940); they differ only
// in the cache global and the two identifiers. Purposes are unknown; the names say what they do.
//
// Original shape (0xb390c0, __cdecl, no arguments):
//   if (cache == null) {
//       held = null;                      // the local in the stack frame
//       service = RZFramework();     // 0x14323f -> 0x1427b5
//       if (service) service->Query(FirstId, SecondId, &held);   // vtable slot 5, args pushed in
//                                                                // the order: &held, SecondId, FirstId
//       cache = held;
//       ReleaseHeldObject(held);          // 0x1466e0, inline here
//   }
//   return cache;                         // re-read after the release
//
// The identifiers are the arguments the callee sees: FirstId is the first parameter (the last one
// pushed).

// Releases a temporary holder: if object is non-null, calls its Release (vtable slot 2) inside
// try/catch(...) as 0x1466e0 does (FuncInfo flags 5, EHs): C++ exceptions are swallowed, SEH
// exceptions propagate (RZAutoRef::ReleaseObject, 0x1466e0).
void ReleaseHeldObject(void *held);

// The cache cells of the getters below (game globals, owned statics: game/owned.h). Each holds the object the framework
// answered for its identifiers, uncounted; all start null.
TS2_OWNED_STATIC(void *, 10c95dc); // the draw system (cDraw2D)
TS2_OWNED_STATIC(void *, 10cc2d8); // the persist resource manager
TS2_OWNED_STATIC(void *, 10cc2dc); // the language service, second cache (TokenExpander)
TS2_OWNED_STATIC(void *, 10cc458); // the scene graph system (cTSSGSystem)
TS2_OWNED_STATIC(void *, 10cc45c); // the world DB (world/WorldService.h)
TS2_OWNED_STATIC(void *, 10cc8ec);
TS2_OWNED_STATIC(void *, 10f51a8); // the string resource manager (cTSString)
TS2_OWNED_STATIC(void *, 10f51c8); // the language service (AppInit)
TS2_OWNED_STATIC(void *, 10faf68);
TS2_OWNED_STATIC(void *, 10faf6c); // the persist system (system service 0x056b906e, iid 0x9af5e924)
TS2_OWNED_STATIC(void *, 10faf70);
TS2_OWNED_STATIC(void *, 10faf74);
TS2_OWNED_STATIC(void *, 10faf78);
TS2_OWNED_STATIC(void *, 10faf7c);
TS2_OWNED_STATIC(void *, 10faf80);
TS2_OWNED_STATIC(void *, 10faf8c); // the game tip service
TS2_OWNED_STATIC(void *, 10faf90); // the tradeable rewards service
TS2_OWNED_STATIC(void *, 10fc684);
TS2_OWNED_STATIC(void *, 10fc6bc);
TS2_OWNED_STATIC(void *, 10fc6c0);

// The getter for the cell Cache, with the identifiers of the original.
template <void *&Cache, uint32_t FirstId, uint32_t SecondId> void *CachedServiceGetter()
{
    if (Cache == nullptr) {
        void *held = nullptr;
        if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(FirstId, SecondId, &held);
        Cache = held;
        ReleaseHeldObject(held);
    }
    return Cache;
}

// A getter's type, to name one instantiation explicitly (hook tables:
// reinterpret_cast<void *>(static_cast<CachedServiceGetterFn>(&CachedServiceGetter<...>))).
using CachedServiceGetterFn = void *(*)();

// The same getter for callers that know the service's interface: the cell holds the object the framework answered for
// SecondId, so it is an Iface. The hooked bodies stay the untyped template above (one body per cell and identifier pair,
// shared by callers that have no named interface for it yet).
template <class Iface, void *&Cache, uint32_t FirstId, uint32_t SecondId> Iface *CachedService()
{
    return static_cast<Iface *>(CachedServiceGetter<Cache, FirstId, SecondId>());
}

// The uncached shape (lane 261201n; 0x20db69 for the persist resource manager): __thiscall on a one-pointer holder, which
// is cleared, then filled by the framework's GetSystemService(FirstId, SecondId, holder) when there is a framework; the
// holder is returned. A __fastcall function with one argument takes the same registers and stack. The caller owns the
// reference left in the holder.
template <uint32_t FirstId, uint32_t SecondId> void **__fastcall QueryServiceInto(void **holder)
{
    *holder = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(FirstId, SecondId, holder);
    return holder;
}

// The persist resource manager's identifiers: system service 0x056b906e, cIGZPersistResourceManager iid 0x656b8efc. The
// game caches it in the cell 0x10cc2d8 (0x20deb5, CachedServiceGetter above: the original fills the cell through 0x20db69
// into a frame local, then releases the local) and fetches a counted reference with 0x20db69.
constexpr uint32_t kPersistResourceManagerService = 0x056b906e, kPersistResourceManagerIid = 0x656b8efc;
constexpr uint32_t kPersistResourceManagerCell = 0x10cc2d8;

// 0x20deb5 (__cdecl, no arguments): the persist resource manager, cached in the cell 0x10cc2d8 (CachedServiceGetter with
// the identifiers above). Out of line, as the original is called, so callers' tests can stand in for it on both sides
// (shape::StandIn). Untyped: callers view it through the interface they use. src/rz/ServiceGetters.cpp.
__declspec(noinline) void *__cdecl GetCachedPersistResourceManager();

// 0x9c5afa (__cdecl, no arguments): the realtime debug display (system service 0x8414a2c2, iid 0x6054a2fb), cached in
// the game cell 0x10f51a0: while the cell is null, asked for into a holder (0x9c5954, QueryServiceInto), stored, and the
// holder released with C++ and structured exceptions swallowed (0x1be5d1); the cell re-read.
class cIGZRealtimeDebugDisplay;
TS2_OWNED_STATIC(cIGZRealtimeDebugDisplay *, 10f51a0);
constexpr uint32_t kRealtimeDebugDisplayService = 0x8414a2c2, kRealtimeDebugDisplayIid = 0x6054a2fb;
__declspec(noinline) cIGZRealtimeDebugDisplay *__cdecl GetCachedRealtimeDebugDisplay();

// The common system's cached getters (lane 261126e). The same shape, with the holder released out of line.
class cITSCommonSystem;
class cIGZUnknown;

// 0xb38f60 (__cdecl, no arguments): the common system service (system service id 0x8af76dc8, cITSCommonSystem iid
// 0x4af76d8c; src/ts/cTSCommonSystem.h), cached in the game cell 0x10faf64. While the cell is null, asked for as above,
// stored, and the holder released by ScopedRef::ReleaseObject (0x1cbd79: exceptions from Release propagate); the cell
// re-read. src/rz/ServiceGetters.cpp.
__declspec(noinline) cITSCommonSystem *__cdecl GetCachedCommonSystem();

// 0xb39000 (__cdecl, no arguments): the effects manager, cached in the game cell 0x10faf84: while the cell is null, the
// common system's (GetCachedCommonSystem) GetEffectsManager (cITSCommonSystem slot 4), stored. No null check on the
// common system.
__declspec(noinline) cIGZUnknown *__cdecl GetCachedEffectsManager();

// 0xb38ef0 (__cdecl, no arguments): the camera controller manager, cached in the game cell 0x10faf88: while the cell is
// null, the common system's (GetCachedCommonSystem) GetCameraControllerManager (cITSCommonSystem slot 3), stored. No
// null check on the common system.
TS2_OWNED_STATIC(void *, 10faf88);
__declspec(noinline) void *__cdecl GetCachedCameraControllerManager();

// 0xb38f10 (__cdecl, no arguments): the cheat system (service 0x2a4915ea, iid 0x4a490e00), cached in the game cell
// 0x10faf68; holder released via ScopedRef::ReleaseObject (0x1cbd79).
__declspec(noinline) void *__cdecl GetCachedCheatSystem();

// 0x20de7c (__cdecl, no arguments): the material manager, cached in the game cell 0x10cc2cc: while the cell is null,
// GetCachedSceneGraphSystem()->GetMaterialManager() (slot 5), stored. No null check on the scene graph system.
TS2_OWNED_STATIC(void *, 10cc2cc);
__declspec(noinline) void *__cdecl GetCachedMaterialManager();

// 0x20db8e (__thiscall on a ScopedRef, ret 0): clears *holder, then queries system service 0x23cecba0 / iid 0x106077d2
// (the sound renderer / cIGZSndSys) into holder when RZFramework() is non-null; returns holder.
__declspec(noinline) ScopedRef *__fastcall GetSoundRendererService(ScopedRef *holder);

// 0x9c5b7e (__cdecl, no arguments): the sound renderer (cIGZSndSys), cached in the game cell 0x10f51b4; acquired via
// GetSoundRendererService (0x20db8e) and holder released via ScopedRef::ReleaseObject (0x1cbd79).
TS2_OWNED_STATIC(void *, 10f51b4);
__declspec(noinline) void *__cdecl GetCachedSoundProbe();

// 0x2365be (__thiscall on a ScopedRef, ret 0): clears *holder, then queries system service 0x4bb90be0 / iid 0xabb90bdb
// (cITSAudioMusicManager) into holder when RZFramework() is non-null; returns holder.
constexpr uint32_t kAudioMusicManagerServiceId = 0x4bb90be0, kAudioMusicManagerIid = 0xabb90bdb;
__declspec(noinline) ScopedRef *__fastcall AcquireAudioMusicManager(ScopedRef *holder);
