#pragma once
// The audio services a sound instance asks the framework for (lane 261222zq; bodies in
// cTSAudioSoundInstanceServices.size.cpp). RVAs are 1.18.0.187.
//
// Each cached getter keeps its service in a game cell without a reference of its own: while the cell is null, the
// framework is asked (GetSystemService) through the Acquire function into a local holder, the answer stored (null too)
// and the holder released (ScopedRef::ReleaseObject: exceptions propagate). Out of line, as the original calls them, so
// callers' tests can stand in for them.
#include "game/owned.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "rz/Singleton_20ddfb.h" // ScopedRef

#include <cstdint>

class cIGZString;
class cITSAudioAmbienceSystem;
class cITSAudioListener;
class cITSAudioResourceManager;

TS2_OWNED_STATIC(cITSAudioListener *, 10cc644);
TS2_OWNED_STATIC(cITSAudioAmbienceSystem *, 10cc650);
TS2_OWNED_STATIC(cITSAudioResourceManager *, 10cc654);

// 0x236660 (service 0x2ba80390, iid 0x4b8d3d02) and the uncached fetch 0x236599 (__thiscall on the holder: cleared, then
// filled when there is a framework; the holder is returned and owns the reference).
__declspec(noinline) cITSAudioListener *__cdecl GetCachedAudioListener();
__declspec(noinline) ScopedRef *__fastcall AcquireAudioListener(ScopedRef *holder);

// 0x236634 (service 0x0c1e612a, iid 0x6c1a7e3d) and the uncached fetch 0x236574.
__declspec(noinline) cITSAudioAmbienceSystem *__cdecl GetCachedAudioAmbienceSystem();
__declspec(noinline) ScopedRef *__fastcall AcquireAudioAmbienceSystem(ScopedRef *holder);

// 0x23668c (service 0x6d92870d, iid 0xcce5d62f) and the uncached fetch 0x213f5c.
__declspec(noinline) cITSAudioResourceManager *__cdecl GetCachedAudioResourceManager();
__declspec(noinline) ScopedRef *__fastcall AcquireAudioResourceManager(ScopedRef *holder);

// The Esper statistics service as the sound instance tells it of sounds (service 0x8d127822, iid 0x6d1922a7; the slots the
// scene graph uses are cIUnidentifiedEsperStats, sg/SceneStatisticsInterfaces.h). No class in the image answers it.
class cIEsperSoundStatistics : public padslots::PadAfter<cIGZUnknown, 18> {
public:
    virtual void MissingSound(const cIGZString *name) = 0; // 21: no definition and no decoder (0x22fe6f)
    virtual void LoadedSound(const cIGZString *name) = 0;  // 22: the definition is in place (0x2300f4)
    virtual void MissingSoundString(const cIGZString *text) = 0; // 23: an object without a string an event modifier asks for
};

// 0x22ee3a: the uncached fetch of the Esper statistics.
__declspec(noinline) ScopedRef *__fastcall AcquireEsperStatistics(ScopedRef *holder);
