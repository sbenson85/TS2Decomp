#pragma once
// The cTSSGSystem ("state service") getter and its acquire (lane 261112j, scenegraph row LT2c3b; status entries in
// db/status/cLotImposterDisplay.jsonl, hooks in src/hook/tables/cLotImposterDisplay.cpp). Many subsystems call the getter
// (audio, SimAntics primitives, the lighting manager, the app framework, the occupant manager, the main toolbar): they
// call ours. src/sg/SgSystemService.size.cpp.
#include "game/owned.h"
#include "rz/Singleton_20ddfb.h" // ScopedRef

#include <cstdint>

// The two caches (owned statics; game code reads and fills them too).
TS2_OWNED_STATIC(void *, 10cc458); // the cTSSGSystem
TS2_OWNED_STATIC(void *, 10cc460); // its scene manager

namespace nTSSG {

// 0x20dcdb (__thiscall, returns this): the word cleared, then the framework service's slot 5 (GetSystemService
// 0x9a353ce8, 0xfa353cdb, &word) when there is a service. No destructor: the getter releases it through
// ScopedRef::ReleaseObject (0x1cbd79).
struct SgSystemRef : ScopedRef {
    __declspec(noinline) SgSystemRef *Acquire();
};
static_assert(sizeof(SgSystemRef) == 4);

// 0x211da3 (__cdecl): the system cached in the game cell 0x10cc458, asked for (Acquire, then released) while the cell
// is null; the cell's word returned (not counted).
__declspec(noinline) void *__cdecl GetCachedStateService();

// 0x211ce1 (__cdecl, lane 261126e; status and hook beside 0x211da3's): the scene manager (nTSSG::cSceneManager,
// the system's +0x68), cached in the game cell 0x10cc460. While the cell is null, the system is acquired (Acquire, not
// through 0x211da3's cell) and its slot 33 (cITSSGSystemSceneManager::GetSceneManager) stored, then the holder released
// (0x1cbd79). No null check on the system.
__declspec(noinline) void *__cdecl GetCachedSceneManager();

} // namespace nTSSG
