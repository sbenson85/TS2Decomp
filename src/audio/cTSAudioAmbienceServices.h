#pragma once
// The ambience manager as the ambience layers ask for it (as the audio services of audio/cTSAudioSoundInstanceServices.h).
#include "game/owned.h"
#include "rz/Singleton_20ddfb.h" // ScopedRef

class cITSAudioAmbienceManager;

TS2_OWNED_STATIC(cITSAudioAmbienceManager *, 10cc64c);

// 0x236608 (service 0xabb90bd5, iid 0x8bb90bcc): kept in the game's cell without a reference of its own; asked for again
// while there is none. And the uncached fetch 0x23654f (__thiscall on the holder).
__declspec(noinline) cITSAudioAmbienceManager *__cdecl GetCachedAudioAmbienceManager();
__declspec(noinline) ScopedRef *__fastcall AcquireAudioAmbienceManager(ScopedRef *holder);
