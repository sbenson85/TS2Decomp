#pragma once
#include "game/owned.h"
#include "rz/Singleton_20ddfb.h"

#include <cstddef>
#include <cstdint>

class cITSUINotificationService; // ui/cTSUINotificationService.h
class cITSUIPaintingService;     // ui/cTSUIPaintingService.h
class cITSUIServiceManager;      // ui/cTSUIServiceManager.h
namespace ifaces {
class cITSUIDialogManager;
} // namespace ifaces
namespace nGZSceneGraph {
class cISceneGraphSystem; // sg/cSceneGraphSystem.h
class cITextureManager;   // sg/cTextureManager.h
} // namespace nGZSceneGraph

// Cached service objects (RVAs are 1.18.0.187). These are plain caches in game globals, not
// thread-safe statics: the first call acquires the object from the service object (RZFramework,
// 0x1427b5, reached through the thunk 0x14323f) and stores it; later calls return the stored value.
//
//   0x20dcb6  ScopedRef::AcquireServiceRefB: acquire with identifiers 0xe92db716 / 0x292db38c
//   0x20dd00  ScopedRef::AcquireServiceRefC: acquire with identifiers 0xdae3783f / 0xdae3783e
//   0x20dd25  ScopedRef::AcquirePaintingServiceRef: acquire with identifiers 0x1835d96f / 0x6834ba24
//   0x20e006  GetCachedPaintingService: cache at 0x10cc2a4, filled through AcquirePaintingServiceRef
//   0x20dd4a  ScopedRef::AcquireUIServiceManagerRef: acquire with identifiers 0x0bd09b0b / 0xebd09b07
//   0x20e031  GetUIServiceManager: cache at 0x10cc2a0, filled through AcquireUIServiceManagerRef
//   0x20de51  GetCachedSingletonB: cache at 0x10cc28c, filled through AcquireServiceRefB
//   0x20df6f  GetCachedSingletonC: cache at 0x10cc290, filled through AcquireServiceRefC
//   0x20df9a  GetCachedSimulator: the object cached at 0x10cc2ac, from TSGlobals() slot 3 (cITSGlobals::GetSimulator)
//   0x20dde0  GetGameStateController: the cached cITSGameStateController at 0x10cc2a8, from TSGlobals() slot 23
//   0xaeb820  GetCachedObjectB: cache at 0x10f9070, filled with slot 8 of the object acquired with
//             identifiers 0xe5074b6b / 0x25074b4d
//   0xaeb800  ServiceCell::GetText: slot 8 of GetCachedObjectB() with the cell's dword as its argument
//   0xaeb730, 0xaeb790, 0xaeb7e0, 0xaeb760: the other one-dword cell operations of ServiceCell

// 0x20dcb6 and 0x20dd00 are ScopedRef::AcquireServiceRefB / AcquireServiceRefC (rz/Singleton_20ddfb.h): the holder
// cleared, then the service asked for an object through slot 5.

// 0x20de51 (__cdecl, no arguments): returns the object cached at 0x10cc28c, acquiring it first.
void *GetCachedSingletonB();

// 0x20e006 (__cdecl, no arguments): returns the painting service cached at 0x10cc2a4, acquiring it first (the holder is
// released after the store).
cITSUIPaintingService *GetCachedPaintingService();

// 0x20e031 (__cdecl, no arguments): returns the UI service manager cached at 0x10cc2a0 (it hands out the dialog,
// notification and thumbnail services), acquiring it first (the holder is released after the store).
cITSUIServiceManager *GetUIServiceManager();

// 0x20dfeb and 0x20dfd0 (__cdecl, no arguments): return the notification service cached at 0x10cc2bc and the dialog manager
// cached at 0x10cc2c0, asking the UI service manager first (slots 3 and 5; stored and returned unchanged, null included).
cITSUINotificationService *GetCachedNotificationService();
ifaces::cITSUIDialogManager *GetCachedDialogManager();

// 0x20df26 (__cdecl, no arguments): returns the scene graph system cached at 0x10cc2c8, acquiring it first through
// ScopedRef::AcquireSceneGraphSystemRef (0x20dc6c; the holder is released after the store).
nGZSceneGraph::cISceneGraphSystem *GetCachedSceneGraphSystem();

// 0x20dfb5 (__cdecl, no arguments): returns the texture manager cached at 0x10cc2d0. When the cache is null, it is
// slot 6 (GetTextureManager) of GetCachedSceneGraphSystem()'s object (stored, and returned unchanged, null included).
nGZSceneGraph::cITextureManager *GetCachedTextureManager();

// 0x20df6f (__cdecl, no arguments): returns the object cached at 0x10cc290, acquiring it first.
void *GetCachedSingletonC();

// 0x20dde0 (__cdecl, no arguments): returns the cached cITSGameStateController (cache 0x10cc2a8). When it is null, the
// value is slot 23 of TSGlobals()'s object (which is returned unchanged, null included).
void *GetGameStateController();

// 0x20df9a (__cdecl, no arguments): returns the object cached at 0x10cc2ac (the callers' live household, clock and
// app options: the simulator object, class not identified). When the cache is null, the value is slot 3 of
// TSGlobals()'s object (stored, and returned unchanged, null included).
void *GetCachedSimulator();

// 0xaeb820 (__cdecl, no arguments): returns the object cached at 0x10f9070: when that is null, the
// object is acquired from the service (slot 5) and slot 8 of it is cached. The reference that
// holds the acquired object is released after the store, and also when slot 8 throws.
void *GetCachedObjectB();

// GetCachedObjectB's cache (owned.h): the image's global in the hooked game, standalone/owned_statics.cpp's otherwise.
TS2_OWNED_STATIC(void *, 10f9070);

// 0xa3c4b0 (this - 0x10, then 0xaeb800) is cSGSecondary::GetName (sg/SGResourceHelpers.h): the name cell's text,
// reached through cSGResource's virtual base.

// A one-dword cell (0xffffffff when empty) holding a handle of the scene graph's string pool (the cached
// object, nGZSceneGraph::cIStringPool): slot 5 is Intern, 6 AddRefHandle, 7 ReleaseHandle.
struct ServiceCell {
    uint32_t mValue;

    // 0xaeb710 (__thiscall, one stack argument, ret 4; lane VS): the cell made to hold `value`, which is then counted
    // (slot 6 of the cached object called with the stored value). Returns this.
    ServiceCell *ConstructFrom(uint32_t value);

    // 0xaeb6f0 (__thiscall, one stack argument, ret 4; lane VS): the copy constructor: *src's value stored, then counted
    // as ConstructFrom. Returns this.
    ServiceCell *ConstructCopy(const ServiceCell *src);

    // 0xaeb730 (__thiscall, two stack arguments, ret 8). Stores the pool's handle for `text` (Intern, called
    // with text and caseSensitive) into the cell, then counts it (slot 6 with the new value). Returns this.
    ServiceCell *Open(const char *text, bool caseSensitive);

    // 0xaeb790 (__thiscall, one stack argument, ret 4): calls slot 6 with *src, then slot 7 with the
    // old cell value, then stores *src in the cell. Returns this.
    ServiceCell *Assign(const uint32_t *src);

    // 0xaeb7e0 (__thiscall, no arguments): when the cell is not empty, calls slot 7 with its value
    // and empties the cell (0xffffffff).
    void Reset();

    // 0xaeb760 (__thiscall, no arguments, noexcept frame): Reset.
    void Close() noexcept;

    // 0xaeb800 (__thiscall, no arguments, ret 0): the handle's text, slot 8 (GetText) of GetCachedObjectB()'s string
    // pool called with the cell's value.
    const char *GetText() const;
};

static_assert(sizeof(ServiceCell) == 4, "ServiceCell layout");
