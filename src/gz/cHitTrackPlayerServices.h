#pragma once
// The services a HIT track player uses, and their getters in the image (lane 261223c).
#include "game/owned.h"
#include "gz/cGZSndMgr.h"
#include "gz/cGZSndSys.h"
#include "gz/cIHit.h"
#include "rz/ServiceGetters.h"

// 0x22b0b2 (__thiscall on a ScopedRef, ret 0): clears *holder, then asks the framework (when there is one) for the HIT
// manager; returns holder.
__declspec(noinline) ScopedRef *__fastcall GetHitManService(ScopedRef *holder);
// 0x212e8c: the same for the sound manager (cIGZSndMgr).
__declspec(noinline) ScopedRef *__fastcall GetSoundManagerService(ScopedRef *holder);

// 0x9c5a31 (__cdecl, no arguments): the HIT manager, cached uncounted in the cell 0x10f51bc.
TS2_OWNED_STATIC(cIHitMan *, 10f51bc);
__declspec(noinline) cIHitMan *__cdecl GetCachedHitMan();
// 0x9c5b52: the same for the sound manager, in the cell 0x10f51b8.
TS2_OWNED_STATIC(cIGZSndMgr *, 10f51b8);
__declspec(noinline) cIGZSndMgr *__cdecl GetCachedSoundManager();

// The sound system (0x9c5b7e hands it out untyped).
inline cIGZSndSys *GetCachedSoundSystem() { return static_cast<cIGZSndSys *>(GetCachedSoundProbe()); }

// A service asked for and held for the length of a scope.
template <class Iface, ScopedRef *(__fastcall *Query)(ScopedRef *)> class ScopedService {
public:
    ScopedService() { Query(&mHeld); }
    ~ScopedService() noexcept(false) { mHeld.ReleaseObject(); }
    ScopedService(const ScopedService &) = delete;
    ScopedService &operator=(const ScopedService &) = delete;
    Iface *Get() const { return static_cast<Iface *>(mHeld.mObject); }
    Iface *operator->() const { return Get(); }

private:
    ScopedRef mHeld;
};
using HitManRef = ScopedService<cIHitMan, &GetHitManService>;
using SoundManagerRef = ScopedService<cIGZSndMgr, &GetSoundManagerService>;
using SoundSystemRef = ScopedService<cIGZSndSys, &GetSoundRendererService>;
